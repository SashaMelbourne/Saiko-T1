// SPDX-License-Identifier: GPL-2.0-or-later
// The optical profile comes from optics/optics.h. See optics/LICENSE.cutefish.
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 sizePx;
    float pixel;
    vec4 shape;
    vec4 lens;
    float blurAmount;
    float light;
    float matte;
};
const vec4 joined = vec4(0.);
// This preview models the window, not the clear panel lens.
const bool clearLens = false;
// @window-optics

// Gaussian bands let us diffuse the reference scene analytically, without
// capturing the desktop or allocating another full-size blur pyramid.
float band(float distance, float width, float sigma) {
    float variance = width*width + sigma*sigma;
    return width * inversesqrt(variance) * exp(-.5 * distance*distance / variance);
}

vec3 scene(vec2 p, float sigma) {
    float u = p.x / sizePx.x;
    float wave = 8.6*u + .18;
    float d = p.y - sizePx.y * (.46*sin(wave) - .25*u);
    float slope = sizePx.y * (3.956*cos(wave) - .25) / sizePx.x;
    d *= inversesqrt(1. + slope*slope);
    float t = smoothstep(-.26,.24, u);
    vec3 base = mix(vec3(.015,.095,.15),vec3(.16,.055,.16),t) + light*.15;
    vec3 ribbon = mix(vec3(.03,.76,.76),vec3(.99,.33,.23),t);
    vec3 sky = mix(vec3(.07,.22,.52),vec3(.36,.14,.48),t);
    vec3 c = mix(base,sky,band(d+70.,29.,sigma));
    c = mix(c,ribbon,band(d-24.,22.,sigma));
    c = mix(c,vec3(1.,.95,.84),band(d,10.,sigma));
    c += .43*band(d+17.,1.45,sigma) + .25*band(d-40.,1.6,sigma);
    return min(c,vec3(1.));
}

void main() {
    vec2 p = (qt_TexCoord0 - .5) * sizePx;
    vec2 q = abs(p) - sizePx*.5 + 10.;
    float edge = length(max(q,vec2(0.))) + min(0.,max(q.x,q.y)) - 10.;
    float alpha = qt_Opacity * clamp(.5 - edge/pixel,0.,1.);
    vec3 face = surface(p);
    vec3 backdrop = scene(p,0.);
    float shadow = .17 * exp(-max(0.,-face.z) / 5.);
    vec3 c = backdrop * (1.-shadow);
    if (face.z > -.5 * pixel) {
        float sigma = 8. * blurAmount * (1. + max(0.,blurAmount-1.)*.55);
        sigma += matte * min(48.,sigma*3.) * .25 * smoothstep(shape.w+2.,shape.w+28.,face.z);
        vec2 bend = deflection(p);
        if (matte < .5) bend += faceBend(p);
        vec3 glass = scene(p+bend,sigma);
        float y = dot(glass,vec3(.2126,.7152,.0722));
        glass = clamp(mix(vec3(y),glass,lens.w),0.,1.);
        glass = mix(glass,vec3(mix(.055,.99,light)),.28);
        float highlight = .32 * (.75 - .25 * face.y) * exp(-max(0.,face.z)/1.1);
        glass = mix(glass,vec3(1.),highlight);
        c = mix(c,glass,clamp(.5 + face.z/pixel,0.,1.));
    }
    fragColor = vec4(c,1.) * alpha;
}
