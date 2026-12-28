#version 440
// SPDX-License-Identifier: GPL-2.0-or-later
// Saiko T1 glass profile adapted from Cutefish, copyright 2026 Reion Wong.
// Redistribution conditions are in LICENSE.cutefish.
#extension GL_GOOGLE_include_directive : require
#include "glass.glsl"

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 viewport;
    vec2 paneSize;
    vec2 origin;
    vec4 optics;    // width, displacement, blur, reflections
    vec4 material;  // density, unshaded wallpaper, light variant, text coverage
    float saturation;
    vec4 tuning; // relief, transmission, edge, brightness
} ub;
layout(binding = 1) uniform sampler2D source;
layout(binding = 2) uniform sampler2D wallpaper;

const vec3 weights = vec3(.2126,.7152,.0722);
float luma(vec3 c) { return dot(c,weights); }

// Project the first angular moment of the mask onto the glyph normal.
// For a straight stroke the arc inside the mask is pi + 2*asin(d/r).
vec3 contour(vec2 radius, float lod) {
    vec3 profile = vec3(0.);
    vec2 v = vec2(1.,0.);
    for (int i=0; i<16; ++i) {
        float a = textureLod(source, qt_TexCoord0 + v * radius, lod).a;
        profile += vec3(-v, 1.) * a;
        v = mat2(.92387953,.38268343,-.38268343,.92387953) * v;
    }
    return profile / (16. * max(.001,ub.material.w));
}

float inset(float fraction, float radius) {
    return radius * sin(3.14159265 * clamp(fraction - .5,0.,.5));
}

// Same top veil as the login hosts. No account data is in this texture.
vec3 scene(vec2 at) {
    vec2 uv = clamp(at / ub.viewport, vec2(.001), vec2(.999));
    vec3 c = textureLod(wallpaper,uv,0.).rgb;
    if (ub.material.y < .5) return c;
    vec2 top = mix(vec2(99.,153.),vec2(55.,138.),clamp(uv.y*4.,0.,1.));
    vec2 veil = mix(top,vec2(28.,120.),clamp((uv.y-.25)/.15,0.,1.));
    return c * (1.-mix(veil.x,veil.y,ub.material.z)/255.);
}

vec3 blurredRay(vec2 at, vec2 tap, vec2 bitap) {
    return .25*(scene(at+tap) + scene(at-tap) + scene(at+bitap) + scene(at-bitap));
}

vec3 castRay(vec2 p, vec2 delta, vec3 face, float bevel, float pixel, float footprint, float travel) {
    vec3 n = glassNormal(face.xy,face.z-dot(delta,face.xy)*pixel,bevel,pixel);
    vec3 ray = refract(vec3(0.,0.,-1.),n,256./435.);
    vec2 shift = ray.xy * (travel/max(.45,-ray.z));
    vec2 origin = p + delta*footprint;
    // Average each refracted ray over a small aperture. This keeps fine
    // wallpaper detail from aliasing on the bevel of large glyphs.
    vec2 sampleAt = origin + shift;
    vec2 tap = footprint * vec2(.15,.06);
    vec2 bitap = vec2(-tap.y, tap.x);
    vec2 colourShift = shift * (8./256.);
    vec3 c = blurredRay(sampleAt,tap,bitap);
    if (dot(shift,shift) > .01) {
        c.r = mix(c.r,blurredRay(sampleAt + colourShift,tap,bitap).r,.45);
        c.b = mix(c.b,blurredRay(sampleAt - colourShift,tap,bitap).b,.45);
    }
    return c;
}

float band(float x, float width) { return 1. - smoothstep(0.,width,abs(x)); }

float specular(vec3 eye, vec3 face, float d, float bevel, float pixel) {
    vec3 n = glassNormal(face.xy,max(d,.35*pixel),bevel,pixel);
    vec3 mirror = reflect(eye,n);
    float key = band(mirror.y+.65+mirror.x*.32,.42);
    float side = band(mirror.x-.81+mirror.y*.15,.35);
    float sky = band(mirror.y+.22+mirror.x*.16,.33);
    float glint = band(mirror.x*.76-mirror.y*.65-.10,.32);
    float fresnel = .035+.965*pow(1.-clamp(dot(n,-eye),0.,1.),5.);
    return .31*key + .24*side + .22*sky + .11*glint + fresnel*.65;
}
void main() {
    vec2 uv = qt_TexCoord0;
    vec2 q = uv * ub.paneSize;
    float pixel = max(.25, fwidth(q).y);
    float mask = clamp(texture(source,uv).a/max(.001,ub.material.w),0.,1.);
    if (mask < .002) { fragColor = vec4(0.); return; }
    vec2 p = ub.origin + q;
    float scale = clamp(ub.paneSize.y/176.,.35,2.);
    float bevel = max(1.3*pixel,(2.+15.*ub.optics.x)*.46*scale);
    float lipWidth = min(bevel, max(1.8*pixel, 2.3*scale));
    float samplesPerUnit = float(textureSize(source,0).y)/ub.paneSize.y;
    vec3 outer = contour(bevel/ub.paneSize, max(0.,log2(bevel*.48*samplesPerUnit)));
    vec3 lip = contour(lipWidth/ub.paneSize, max(0.,log2(lipWidth*.55*samplesPerUnit)));
    float combine = smoothstep(.66,.98,lip.z);
    vec2 grad = mix(lip.xy,outer.xy,combine);
    vec2 normal = grad/max(.012,length(grad));
    float d = mix(inset(lip.z,lipWidth),inset(outer.z,bevel),combine);
    // Resolve the inner edge along the local contour. An angular average
    // alone overestimates the rim width at corners and narrow counters.
    float inside = 0.;
    for (int i=0; i<5; ++i) {
        float stepSize = (.25 + .5*float(i))*pixel;
        inside += textureLod(source, uv + normal*stepSize/ub.paneSize, 0.).a;
    }
    float lipDistance = .5*pixel*inside / max(.001,ub.material.w);
    d = max(d, lipDistance);
    vec3 face = vec3(normal,d);
    float travel = 23.*ub.optics.y/.90 * scale;
    float blur = ub.optics.z/.35;
    // One lens spans the whole time display. The glyph normal only adds
    // the bevel. Apply the same diffusion to the body and to the stroke.
    vec2 bent = p + glassBend(q - .5*ub.paneSize, .5*ub.paneSize, travel);
    float footprint = .75*pixel + 10.*blur*scale;
    vec2 a = vec2(.375,-.125);
    vec2 b = vec2(.125, .375);
    vec3 c = .25*(castRay(bent,a,face,bevel,pixel,footprint,travel)
                + castRay(bent,b,face,bevel,pixel,footprint,travel)
                + castRay(bent,-a,face,bevel,pixel,footprint,travel)
                + castRay(bent,-b,face,bevel,pixel,footprint,travel));

    c = glassColor(c, ub.saturation);
    vec3 refracted = c;
    vec3 under = scene(p);
    float incident = luma(under);
    c = glassBody(c, ub.material.x, .32, uv.y, ub.optics.w);
    vec3 tinted = c;
    vec3 eye = normalize(vec3((q-.5*ub.paneSize)/ub.paneSize.y*.24,-1.));
    float light = ub.optics.w/.65;
    float aa = max(.9,pixel);
    float rim = 1.-smoothstep(.32*aa,2.2*aa,d);
    float facing = abs(dot(normal,normalize(vec2(-.52,-.85))));
    float edgeLight = rim*(.33+.48*facing*facing)+.11*exp(-d/2.5)*facing;
    float spec = .25*(specular(eye,face,d-.55*aa,bevel,pixel)
                   + specular(eye,face,d-.18*aa,bevel,pixel)
                   + specular(eye,face,d+.18*aa,bevel,pixel)
                   + specular(eye,face,d+.55*aa,bevel,pixel));
    // Reflect the same wallpaper across the curved face. The four wide
    // taps keep thin details in the scene from turning into sharp stripes.
    vec3 n = glassNormal(normal,max(d,.35*pixel),bevel,pixel);
    vec2 mirror = reflect(eye,n).xy;
    vec2 centre = (.5+.46*mirror)*ub.viewport;
    vec2 spread = .034*ub.viewport;
    vec3 room = .25*(scene(centre+spread)+scene(centre-spread)
                    +scene(centre+vec2(spread.x,-spread.y))+scene(centre+vec2(-spread.x,spread.y)));
    float edge = 1.-smoothstep(.0,bevel,d);
    c += max(glassColor(room, ub.saturation)-incident,vec3(0.)) * light * (.055+.52*edge);
    // Keep the centre clear. Lift the rim where the frost approaches
    // the wallpaper's luminance, instead of filling the glyph with white.
    float lowContrast = 1.-smoothstep(.04,.22,abs(incident-luma(c)));
    c += (.022+.055*lowContrast)*(1.-smoothstep(.08,.30,incident));
    c *= 1.-.20*smoothstep(.22,.40,incident);
    edgeLight += lowContrast*(.14*rim+.09*edge);
    spec *= .18 + .70*edge;
    // Keep an antialiased edge even with scene reflections disabled.
    float outline = (.12 + .09*lowContrast + .39*max(0.,1.-light))*rim;
    c = mix(c,vec3(1.),clamp(light*spec + ub.tuning.z*(light*edgeLight + outline),0.,.95));
    // SPDX-License-Identifier: GPL-2.0-or-later
    // A flat face and a polished edge use the same refracted rays as the
    // original rounded face. (1, 0, 1, .5) leaves the installed result intact.
    float relief = ub.tuning.x;
    float passThrough = ub.tuning.y;
    float polish = ub.tuning.z;
    float exposure = ub.tuning.w - .5;
    float skyY = mix(luma(refracted), incident, .28);
    float slope = clamp(1. - uv.y + .16*(.5-uv.x), 0.,1.);
    float lift = .238 + .048 * ub.material.x + .018 * light
               + .097*slope*light + .34*skyY*skyY
               + .055*light*smoothstep(.35,.68,slope + .08*cos(4.5*uv.x));
    vec3 sheet = mix(tinted, refracted, passThrough) + lift;
    float floorLight = min(.86, .35 + .25*skyY + 1.65*skyY*skyY);
    float delta = floorLight - luma(sheet);
    sheet += .5*(delta + sqrt(delta*delta + .0016));
    float flatRim = 1.-smoothstep(.1*aa,1.78*aa,d);
    float direction = dot(normal,normalize(vec2(-.52,-.85)));
    float shine = .16+.50*max(0.,direction)+.12*max(0.,-direction);
    sheet += polish * light * .06 * exp(-d/1.82) * max(0.,direction);
    sheet = mix(sheet,vec3(1.),clamp(polish * light * flatRim * shine,0.,.9));
    // At full transmission preserve just the reflected light along the cut.
    float clear = smoothstep(.52, 1., passThrough);
    sheet = mix(sheet, refracted + (sheet - refracted)*flatRim, clear);
    vec3 rounded = mix(c, refracted + (c - refracted)*rim, passThrough);
    c = mix(sheet, rounded, relief);
    // Low reflection settings should dim highlights without erasing the time.
    // Follow the transmitted texture so refraction survives this lift. Fade
    // the correction out for deliberately clear, edge-only clock finishes.
    float ambient = min(.91, .383 + .90*luma(refracted) + .122*slope + .04*rim);
    float missing = ambient - luma(c);
    c += .5*(missing + sqrt(missing*missing + .0009))
         * (1. - smoothstep(.72, 1., passThrough)) * .90;
    // Keep a directional reflection on the curved face even when the
    // wallpaper under the clock consists of a single, nearly solid colour.
    float reflection = sqrt(ub.optics.w) * (1. - clear);
    float roll = band(uv.y + .20*(uv.x-.5) - .36, .24);
    c += reflection * (.19 * roll + (.18 + .44*shine) * edge * relief);
    c += exposure*.85;

    fragColor = vec4(clamp(c,0.,1.),1.) * (mask*ub.qt_Opacity);
}
