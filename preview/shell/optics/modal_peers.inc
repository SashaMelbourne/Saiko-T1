// SPDX-License-Identifier: GPL-2.0-or-later
R"GLSL(
uniform vec4 discardShape;
uniform vec4 cancelShape;
// DS state alphas, maximum state alpha, linear luminance bound for this ink.
uniform vec4 peerResponse;

vec3 peerBody(vec3 r3,vec2 point,vec4 shapePx,float alpha) {
    vec2 d=point-shapePx.xy;
    if(any(greaterThan(abs(d),shapePx.zw+pixel)))return r3;
    float spine=shapePx.z-shapePx.w;
    d.x-=clamp(d.x,-spine,spine);
    float r=length(d);
    float coverage=modalCoverage(shapePx.w-r,d/max(.0001,r),pixel);
    if(coverage<=0.)return r3;

    // Evaluate the same role paint and state as the Qt button over the
    // current R3 pixel. No sampling, new surface or secondary lens.
    vec3 surface=clamp(r3,0.,1.);
    vec3 pigment=vec3(lightTheme?0.:1.);
    vec3 target=mix(surface,pigment,alpha);
    vec3 worst=mix(surface,pigment,peerResponse.z);
    vec3 base=modalLinear(surface);
    float y=dot(base,modalY);
    float room=lightTheme?y-peerResponse.w:peerResponse.w-y;
    float excursion=abs(dot(modalLinear(worst),modalY)-y);
    if(room<=0.){
        // Safe limit even if the R3 role itself is ever out of range.
        vec3 pole=vec3(lightTheme?1.:0.);
        float dist=max(.00001,abs(pole.x-y));
        target=modalGamma(mix(base,pole,clamp(-room/dist,0.,1.)));
    }else if(2.*excursion>room){
        // Continuous value and slope at the knee. Share the same slope
        // across all states, so pressure still produces a visible change.
        float t=room/max(excursion,.00001);
        target=modalGamma(mix(base,modalLinear(target),t*(1.-.25*t)));
    }
    return mix(r3,target,coverage);
}
)GLSL"
