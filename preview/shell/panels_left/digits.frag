#version 440
// SPDX-License-Identifier: GPL-2.0-or-later
// Saiko T1 glass profile adapted from Cutefish, copyright 2026 Reion Wong.
// Redistribution conditions are in LICENSE.cutefish.
#extension GL_GOOGLE_include_directive : require
#include "glass.glsl"
#include "transmission.glsl"

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 viewport;
    vec2 paneSize;
    vec2 origin;
    vec4 optics;
    vec4 material;
} ub;
layout(binding = 1) uniform sampler2D source;
layout(binding = 2) uniform sampler2D wallpaper;

// Recover the direction and depth of the cut from the same supersampled
// glyph coverage as the clock. Never grow the mask into a counter or a gap.
vec3 contour(vec2 at, float radius) {
    vec2 v = vec2(1.,0.);
    vec3 profile = vec3(0.);
    float lod = max(0.,log2(radius * .42 * float(textureSize(source,0).y)/ub.paneSize.y));
    for (int i=0; i<16; ++i) {
        float a = textureLod(source, at + v * radius / ub.paneSize, lod).a;
        profile += vec3(-v, 1.) * a;
        v = mat2(.92387953,.38268343,-.38268343,.92387953) * v;
    }
    profile /= 16. * max(.001,ub.material.w);
    profile.z = radius * sin(3.14159265 * clamp(profile.z - .5,0.,.5));
    return profile;
}

vec3 scene(vec2 point) {
    return textureLod(wallpaper,clamp(point/ub.viewport,vec2(.0001),vec2(.9999)),0.).rgb;
}

vec3 blur(vec2 p, float r) {
    vec2 a = r*vec2(.37,.91);
    vec2 b = vec2(-a.y,a.x);
    return .25*(scene(p+a)+scene(p-a)+scene(p+b)+scene(p-b));
}

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 q = uv*ub.paneSize;
    float px = max(.25,fwidth(q).y);
    float mask = clamp(texture(source,uv).a/max(.001,ub.material.w),0.,1.);
    if (mask < .002) { fragColor = vec4(0.); return; }

    // Scale just the physical bevel to the thin stroke. The face, rays
    // and finish use the same profile as Saiko T1's icon dock.
    float bevel = max(px,min(.022*ub.paneSize.y,2.+11.25*ub.optics.x));
    vec3 profile = contour(uv,bevel);
    vec2 n = profile.xy / max(.012,length(profile.xy));
    float d = profile.z;
    vec3 normal = glassNormal(n,d,bevel,px);
    vec3 ray = refract(vec3(0.,0.,-1.),normal,256./435.);
    vec2 halfSize = .5*ub.paneSize;
    float travel = 31.*ub.optics.y/.90;
    float edgeTravel = travel * mix(.74,min(1.,halfSize.y/42.),n.y*n.y);
    vec2 offset = ray.xy*rimTravel(edgeTravel,halfSize)/max(.45,-ray.z);
    vec2 face = ub.origin + q + glassBend(q-halfSize,halfSize,travel/36.);
    float r = px*.35 + 1.27*pow(ub.optics.z,1.65);
    vec3 ink = blur(face+offset,r);
    // Match the dock's constant transmission and directional bevel.
    float density = (.60 + .80*ub.material.x)/.75;
    float reflection = ub.optics.w/.65;
    float power = .54*reflection;
    ink *= panelTransmission(ub.material.z > .5, true, uv.y, power, density);
    // The same themeGlass branch of litRim as KWin. No clock-specific
    // highlight, exposure correction, background veil or shadow.
    float across = 2.*uv.x-1.;
    if (d < bevel && power > 0.) {
        vec3 low = rimRelief(vec3(0.), n, d, power, across);
        vec3 high = rimRelief(vec3(1.), n, d, power, across);
        ink = mix(low,high,ink);
    }
    fragColor = vec4(clamp(ink,0.,1.),1.) * (mask*ub.qt_Opacity);
}
