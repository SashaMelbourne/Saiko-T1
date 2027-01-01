// SPDX-License-Identifier: GPL-2.0-or-later
// Based on Cutefish by Reion Wong. See LICENSE.cutefish.
static constexpr auto vs=R"GLSL(
in vec2 position;
in vec2 texcoord;
uniform mat4 projection;
out vec2 p;
void main() {
    gl_Position = projection * vec4(position, 0., 1.);
    p = texcoord;
}
)GLSL";
static constexpr auto fs=R"GLSL(in vec2 p;
out vec4 fragColor;
uniform sampler2D source;
uniform sampler2D backdrop;
uniform vec4 hour, minute, optics, material;
uniform vec2 extent;
uniform float pixel;
vec2 paneSize, origin;
vec2 flip(vec2 uv) {return vec2(uv.x,1.-uv.y);}
bool inFace(vec2 point) {
    vec2 q=point-origin;
    return all(greaterThanEqual(q,vec2(0.))) && all(lessThan(q,paneSize));
}
float coverage(vec2 point) {
    if (!inFace(point) || any(lessThan(point,vec2(0.))) || any(greaterThanEqual(point,extent))) return 0.;
    return texture(source,flip(point/extent)).a;
}
vec2 rimTravel(float travel, vec2 halfSize) {
    return min(vec2(.68 * travel), .66 * halfSize);
}

// The same bounded convex face as KWin's faceBend, in logical pixels.
// Shift only the sample point. Geometry, masks and glyphs stay stationary.
vec2 glassBend(vec2 point, vec2 halfSize, float power) {
    vec2 u = clamp(point / max(halfSize, vec2(.5)), vec2(-1.), vec2(1.));
    vec2 reach = min(.45 * halfSize, vec2(46.)) * power;
    vec2 sq = u * u;
    return -u * (1.25 - .10 * sq - .25 * sq.yx) * reach;
}

// A single directional reflection is confined to the inside of the
// existing glyph mask. Text shape and refraction are unchanged.
// Saiko T1 bevel adapted from Cutefish, copyright 2026 Reion Wong.
// Redistribution conditions are in LICENSE.cutefish.
float heightAt(float distance, float bevel) {
    float x = clamp(1. - distance/bevel, 0., 1.);
    return bevel*(16./14.) * pow(max(1. - x*x*sqrt(x),0.), .4);
}
vec3 glassNormal(vec2 outward, float d, float bevel, float pixel) {
    float slope = (heightAt(d,bevel) - heightAt(d-pixel,bevel))/pixel;
    return normalize(vec3(outward * clamp(slope,0.,16./(14.*.7)), 1.));
}

float panelTransmission(bool light, bool icons, float y, float relief, float density) {
    float transmission = light ? .955 : (icons ? .94 : .66);
    float crown = 1. - smoothstep(.02, .72, y);
    return (transmission - .048 * crown * relief) / (1. + .09 * max(0., density - .8));
}
vec3 contour(vec2 at, float radius, out float open) {
    open=0.;
    vec2 v = vec2(1.,0.);
    vec3 profile = vec3(0.);

    for (int i=0; i<16; ++i) {
        float a = coverage(origin + at * paneSize + v*radius);
        profile += vec3(-v, 1.) * a;
        open=max(open,1.-a/max(.001,material.w));
        v = mat2(.92387953,.38268343,-.38268343,.92387953) * v;
    }
    profile /= 16. * max(.001,material.w);
    profile.z = radius * sin(3.14159265 * clamp(profile.z - .5,0.,.5));
    return profile;
}

vec3 scene(vec2 point) {
    return texture(backdrop, flip(clamp(point/extent,vec2(.0001),vec2(.9999)))).rgb;
}

vec3 blur(vec2 p, float r) {
    vec2 a = r*vec2(.37,.91);
    vec2 b = vec2(-a.y,a.x);
    return .25*(scene(p+a)+scene(p-a)+scene(p+b)+scene(p-b));
}

// Keep one polarity for the complete text with the existing theme. Map
// only light that reaches the face from the already refracted scene.
// f(0)=0. One monotonic curve per theme, no paint or backdrop readback.
// Use the hue-preserving gamut limit from Saiko's SDR Regular study.
vec3 clockLight(vec3 ray, vec2 normal, float depth, float reflection) {
    float y=clamp(dot(ray,vec3(.2126,.7152,.0722)),0.,1.);
    float vertical=clamp(p.y/extent.y,0.,1.);
    float level=material.z<.5
        ? .81*sqrt(y) + (.285-.178*vertical)*y/(.047+y)
        : y/(1.+2.45*y);
    vec3 chroma=ray-vec3(y);
    // Resolve the inner facet from the original client coverage at one
    // physical pixel. A directional reflection, not an added outline.
    float facing=dot(normal,vec2(-.26,-.9656));
    float spec=pow(max(0.,facing),3.)+.66*pow(max(0.,-facing),4.);
    float facet=1.-smoothstep(.10,.99,depth);
    float edge=clamp(1.-coverage(p+normal*pixel*1.05)/max(.001,material.w),0.,1.);
    edge*=smoothstep(.1,.8,length(normal));
    float energy=clamp(reflection,0.,1.1)*smoothstep(0.,.024,y);
    float fresnel=(.08+.77*spec)*edge + .17*spec*facet;
    level=mix(level,level*(.83+.18*spec),facet*energy);
    level+=(1.-level)*fresnel*energy;
    level=clamp(level,0.,1.);
    float low=max(.0001,-min(chroma.r,min(chroma.g,chroma.b)));
    float high=max(.0001,max(chroma.r,max(chroma.g,chroma.b)));
    float room=min(1.,min(level/low,(1.-level)/high));
    return vec3(level)+room*chroma;
}

void main() {
    vec4 digit = minute.z > 0. && p.y >= (hour.y+minute.y+hour.w)*.5 ? minute : hour;
    origin=digit.xy;
    paneSize=max(digit.zw,vec2(1.));
    if (!inFace(p)) discard;
    vec2 uv=(p-origin)/paneSize;
    vec2 q = uv*paneSize;
    float px = pixel;
    float mask = clamp(coverage(p)/max(.001,material.w),0.,1.);
    if (mask < .002) discard;

    // Scale just the physical bevel to the thin stroke. The face, rays
    // and finish use the same profile as Saiko T1's icon dock.
    float bevel = max(px,min(.028*paneSize.y,2.+11.25*optics.x));
    float open;
    vec3 profile = contour(uv,bevel,open);
    vec2 n = profile.xy / max(.012,length(profile.xy));
    float d = profile.z;
    vec3 normal = glassNormal(n,d,bevel,px);
    vec3 ray = refract(vec3(0.,0.,-1.),normal,256./435.);
    vec2 halfSize = .5*paneSize;
    float travel = 31.*optics.y/.90;
    float edgeTravel = travel * mix(.74,min(1.,halfSize.y/42.),n.y*n.y);
    vec2 offset = ray.xy*rimTravel(edgeTravel,halfSize)/max(.45,-ray.z);
    vec2 face = origin + q + glassBend(q-halfSize,halfSize,travel/36.);
    float r = px*.35 + 1.27*pow(optics.z,1.65);
    vec3 ink = blur(face+offset,r);
    // Match the dock's constant transmission and directional bevel.
    float density = (.60 + .80*material.x)/.75;
    float reflection = optics.w/.65;
    float power = .54*reflection;
    ink *= panelTransmission(material.z > .5, true, uv.y, power, density);
    ink=clockLight(ink,n,d/bevel,reflection);
    fragColor = mix(texture(backdrop,flip(p/extent)),vec4(clamp(ink,0.,1.),1.),mask);
}
)GLSL";
