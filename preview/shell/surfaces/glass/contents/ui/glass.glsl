// SPDX-License-Identifier: GPL-2.0-or-later
// Match KWin's colour response on the sampled light only.
vec3 glassColor(vec3 rgb, float saturation) {
    float y = dot(rgb, vec3(.2126, .7152, .0722));
    return max(vec3(0.), mix(vec3(y), rgb, saturation));
}
vec3 glassBody(vec3 base, float density, float emphasis, float height, float reflections) {
    float luma = dot(base, vec3(.2126, .7152, .0722));
    float transmission = mix(.62, .31, density) / (1. + 1.15 * luma);
    vec3 body = base * transmission;
    body += vec3(.104 + .034 * density + .05 * emphasis);
    body += vec3((.5 - height) * .056 * reflections);
    // Roll off bright wallpaper details together to keep hue and depth.
    float peak = max(body.r, max(body.g, body.b));
    float excess = max(0., peak - .31);
    return body * (min(peak,.31) + excess/(1. + excess/.09)) / max(peak,.001);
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

// A broad key light above the left end and a short reflected arc below
// the right end. On a flat backdrop the centre must still transmit black.
vec3 rimRelief(vec3 ink, vec2 normal, float z, float power, float x) {
    float dark = 1. - smoothstep(.015, .20, max(ink.r, max(ink.g, ink.b)));
    float bright = smoothstep(.74, .98, min(ink.r, min(ink.g, ink.b)));
    float ground = max(0., normal.y);
    float facing = dot(normal, vec2(-.52, -.854));
    float key = max(0., facing) * (1. - smoothstep(-.70, .92, x));
    float bounce = max(0., -facing) * smoothstep(.38, .94, x);
    float roll = exp(-z * (.46 + .74 * ground)) * (1. - smoothstep(7., 13., z));
    float glint = .018 + .035 * abs(normal.x) + .17 * key + .19 * ground * bounce;
    float shade = .024 + .060 * normal.x * normal.x + .042 * ground;
    return ink * (1. - power * bright * shade * roll)
           + (1. - ink) * (power * dark * glint * roll);
}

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

#ifdef SAIKOT1_PANE
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float emphasis;
    float density;
    float depth;
    float bend;
    float frost;
    float reflections;
    float glint;
    float saturation;
    vec2 paneSize;
    vec2 viewport;
    vec2 origin;
} ub;
layout(binding = 1) uniform sampler2D wallpaper;

// Only the wallpaper texture is accessible to this shader. Give all
// positions, including the bevel, the same blur footprint.
vec3 frosted(vec2 centre, float radius, vec2 viewportSize) {
    if (radius < .05) {
        vec2 uv = clamp(centre / viewportSize, vec2(0.), vec2(1.));
        return texture(wallpaper, uv).rgb;
    }
    vec2 dir = vec2(1., 0.);
    vec3 sum = vec3(0.);
    for (int i = 0; i < 20; ++i) {
        float r = sqrt((float(i) + .5) / 20.) * radius;
        vec2 uv = clamp((centre + dir * r) / viewportSize, vec2(0.), vec2(1.));
        sum += texture(wallpaper, uv).rgb;
        dir = mat2(-.73737, .67549, -.67549, -.73737) * dir;
    }
    return sum * .05;
}

void main() {
    vec2 q = qt_TexCoord0 * ub.paneSize;
    vec2 halfSize = .5 * ub.paneSize;
    vec2 p = q - halfSize;
    vec2 corner = max(vec2(0.), halfSize - ub.radius);
    vec2 v = abs(p) - corner;
    vec2 arc = max(v, vec2(0.));
    float d = ub.radius - length(arc) - min(0.,max(v.x,v.y));
    float pixel = max(.25, fwidth(q).y);
    float aa = max(.25, fwidth(d));
    float mask = smoothstep(-.5 * aa, .5 * aa, d);
    if (mask <= 0.) { fragColor = vec4(0.); return; }
    vec2 side = v.x > v.y ? vec2(1.,0.) : vec2(0.,1.);
    vec2 n = sign(p) * (length(arc) > .001 ? arc / length(arc) : side);
    float narrow = min(halfSize.x,halfSize.y);
    // Match the narrow, transmitting dock lens in KWin. The wallpaper
    // already includes the greeter veil. Never sample the controls or text.
    float bevel = max(pixel, min(.48*narrow, 2. + 7.8 * ub.depth));
    float travel = min(31.,1.30*narrow) * ub.bend / .90;
    vec3 ray = refract(vec3(0.,0.,-1.),glassNormal(n,d,bevel,pixel),256./435.);
    vec2 reach = rimTravel(travel, halfSize);
    vec2 shift = ray.xy * (reach / max(.45,-ray.z));
    vec2 face = ub.origin + q + glassBend(p,halfSize,travel / 36.);
    float radius = 4. * ub.frost * (1. + 1.1 * ub.frost);
    vec3 ink = frosted(face + shift, radius, ub.viewport);
    if (dot(shift,shift) > .001) {
        ink.r = frosted(face + shift * 1.03125, radius, ub.viewport).r;
        ink.b = frosted(face + shift * .96875, radius, ub.viewport).b;
    }
    ink = glassColor(ink, ub.saturation);
    // Keep dark details transparent. Compress only the brightest parts
    // under white glyphs, smoothly, without a grey or black backing plate.
    float peak = max(ink.r,max(ink.g,ink.b));
    float excess = max(0.,peak-.31);
    float ceiling = .145 - .055*ub.density;
    ink *= (min(.31,peak)+excess/(1.+excess/ceiling))/max(.001,peak);
    ink += (1.-ink)*(.016+.042*ub.emphasis);
    float z = max(0.,d);
    float incidence = abs(dot(n,vec2(-.52,-.854)));
    float power = ub.reflections/.65 * .405;
    if (z < 14. && power > 0.) {
        vec3 reflection = glassColor(frosted(ub.origin+q-n*min(28.,narrow*1.25),radius,ub.viewport), ub.saturation);
        ink = rimRelief(ink, n, z, power, p.x / max(.5, halfSize.x));
        ink = mix(ink,reflection,exp(-z/3.)*power*(.34+.42*incidence));
        ink += power*exp(-z/1.82)*incidence*incidence*(.23*reflection+.04*ink)*(1.-ink);
        float direction = n.y < 0. ? -1. : 1.;
        float u = p.x*direction - corner.x;
        float patchLight = exp(-pow(abs(u)/max(1.,2.15*ub.radius),2.));
        float facing = max(0.,direction*dot(n,normalize(vec2(.45-.12*ub.emphasis,.893))));
        float energy = dot(max(ink,reflection),vec3(.2126,.7152,.0722));
        float spec = patchLight*pow(facing,4.)*(direction<0. ? 1. : .60);
        float line = exp(-pow(abs(z-.62)/max(pixel*.78,.43),2.));
        float gain = power*spec*(.12+sqrt(clamp(energy,0.,1.)));
        ink += (1.-ink)*min(.46,gain*(1.01*line+.22*exp(-z/2.1)))*(.36+.64*ub.glint);
    }
    fragColor = vec4(ink,1.) * (mask * ub.qt_Opacity);
}
#endif
