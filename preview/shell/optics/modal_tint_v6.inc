R"GLSL(
uniform vec4 modalTintBounds;
uniform vec4 modalTintDye;
uniform vec4 modalTintInputState;
const float modalTintBend=1.;
// SPDX-License-Identifier: GPL-2.0-or-later
// A single curved lens over the prefiltered, pre-client KWin scene. No saved sky.
float modalSq(float x){return x*x;}
vec3 modalSample(vec2 xy){return readBackdrop(xy);}
const vec3 modalY=vec3(.2126,.7152,.0722);
vec3 modalLinear(vec3 rgb){return mix(rgb/12.92,pow((rgb+.055)/1.055,vec3(2.4)),step(vec3(.04045),rgb));}
vec3 modalGamma(vec3 lin){lin=max(lin,vec3(0.));return mix(12.92*lin,1.055*pow(lin,vec3(1./2.4))-.055,step(vec3(.0031308),lin));}
// Keep the DS ink fixed through changing backgrounds, preserving hue as far
// as the SDR gamut allows. Leave the subpixel outer glint outside this bound.
vec3 modalInkRange(vec3 rgb,float darkInk,float sceneValue){
    vec3 lin=modalLinear(clamp(rgb,0.,1.));
    float l=dot(modalY,lin);
    float target=modalTintDye.a>1.?.310:.386;
    if(modalTintDye.a>1.&&modalTintDye.a<3.&&darkInk>.5)target+=0.22*clamp(sceneValue,0.,1.);
    // Preserve a saturated semantic hue when lifting contrast; only add
    // achromatic light if one channel runs out of headroom.
    vec3 lifted=clamp(lin*max(1.,target/max(l,.001)),0.,1.);
    float ll=dot(modalY,lifted);
    lifted=mix(lifted,vec3(1.),clamp((target-ll)/max(.001,1.-ll),0.,1.));
    float dim=min(1.,(modalTintDye.a>1.?.098:.092)/max(l,.0001));
    return modalGamma(mix(lin*dim,lifted,darkInk));
}
// Area of the pixel square on the interior side of the SDF tangent.
// At 45 degrees the projected square is wider than one physical pixel;
// this is geometric coverage, not an extra optical blur.
float modalCoverage(float d,vec2 normal,float footprint){
    vec2 h=.5*footprint*abs(normal);
    float a=max(h.x,h.y), b=min(h.x,h.y);
    if(a<.00001)return d>=0.?1.:0.;
    if(b<.00001)return clamp(.5+d/(2.*a),0.,1.);
    float t=d+a+b;
    if(t<=0.)return 0.;
    if(t>=2.*(a+b))return 1.;
    float u=min(t,2.*(a+b)-t);
    float f=u<2.*b?u*u/(8.*a*b):(u-b)/(2.*a);
    return clamp(t<=a+b?f:1.-f,0.,1.);
}
vec4 modalShadeAt(vec2 point,float footprint){
    vec2 local=point-modalTintBounds.xy;
    float halfSpine=modalTintBounds.z-modalTintBounds.w;
    vec2 q=local-vec2(clamp(local.x,-halfSpine,halfSpine),0.);
    float r=length(q),d=modalTintBounds.w-r;
    vec2 n=q/max(r,.0001);
    float aa=modalCoverage(d,n,footprint);
    float depth=max(0.,d);
    float t=clamp(1.-depth/14.,0.,1.);
    float angle=asin(clamp(.999*t*t,0.,.999));
    float sweep=tan(angle-asin(sin(angle)/1.44));
    vec3 bg=modalSample(point-modalTintBend*n*(7.3*(.72*t*t+.62*sweep)));
    float light=dot(n,normalize(vec2(-.49,-.87)));
    float diagonal=dot(n,normalize(vec2(.72,-.69)));
    float pressed=modalTintInputState.y, over=modalTintInputState.x;
    float sh=max(0.,-d-1.6*n.y);
    float shadow=(.045+.029*n.y)*exp(-sh/2.5)*(1.-smoothstep(6.,10.,-d));
    float core=exp(-.5*modalSq((depth-.38)/(.23+.19*pixel)));
    float edge=exp(-.5*modalSq((d+.35)/(.22+.16*pixel)));
    float sky=pow(max(light,0.),2.3);
    float inverse=pow(max(-light,0.),3.);
    float top=.5-.5*local.y/modalTintBounds.w;
    float caustic=(.08+.22*inverse)*exp(-.5*modalSq((depth-1.55)/1.32));
    float glow=core*(.09+.84*sky+.63*inverse)+caustic;
    vec3 c=bg;
    if(modalTintDye.a>0.){
        vec3 hue=modalTintDye.rgb;
        float gain=.20+.09*(1.-top)+.045*pressed-.04*over;
        vec3 peak=mix(vec3(1.),bg,.52);
        vec3 pale=mix(peak,hue,gain);
        vec3 deep=bg*(.18+.26*hue)+(.16+.075*top+.05*over)*hue;
        c=mix(deep,pale,modalTintInputState.w);
        if(modalTintDye.a>1.) {
            // Calibrated against the two unoccluded colour bands of our own
            // SwiftUI test. No static background or extra outline texture.
            float value=dot(bg,modalY);
            float night=mod(modalTintDye.a,2.);
            vec3 black=mix(hue*.65-clamp((.48-hue)*.095,0.,1.),
                           max(vec3(0.),hue-.21-.17*(1.-hue)),smoothstep(.18,.36,min(hue.r,min(hue.g,hue.b))));
            vec3 transmission=black + .027 + .005*hue + value*(.205+.22*(1.-hue));
            vec3 daylight=hue*(.63+.37*pow(value,.85))+.022;
            if(modalTintDye.a>=4.) {
                transmission=black+hue*(.295*value)+.067*bg;
                daylight=hue*(.63+.37*pow(value,.85));
            }
            c=mix(daylight,transmission,night);
            c+=.035*over-.045*pressed;
            glow=0.;
            shadow*=.37;
        }
        if(modalTintDye.a<4.)c=modalInkRange(c,modalTintInputState.w,dot(bg,modalY));
        c*=1.-.145*pressed*(1.-modalTintInputState.w);
        float sink=modalSq(diagonal)*edge*(.045+.07*modalTintInputState.w);
        c*=1.-sink;
    }
    if(modalTintDye.a>1.) {
        // Vertical-normal highlights on both horizontal edges. Integration
        // over one physical pixel keeps the narrow highlight at fractional DPR.
        float ortho=modalSq(modalSq(abs(n.y)));
        float run=exp(-depth/.75);
        float wing=exp(-depth/2.65);
        float flank=exp(-depth/1.26);
        vec3 hueResponse=.35 + .29*(1.-abs(2.*c-1.));
        float direction=.67+.33*max(light,0.)+.20*max(-light,0.);
        vec3 crest=hueResponse*(.86*run+.105*wing)*direction;
        float leftFacet=(modalTintDye.a>1. && modalTintDye.a<3.) ? 0. : smoothstep(.03,.93,-n.x);
        vec3 scatter=(mix(vec3(.20),vec3(.35),modalTintInputState.w)
                    -c*mix(.66,.79,modalTintInputState.w))*flank*leftFacet;
        if(modalTintDye.a>1. && modalTintDye.a<3.) {
            // Light reference has a dark outer meniscus, then a narrow,
            // chromatic ridge inside. Resolve the two at fractional DPR.
            float rise=smoothstep(-.05,.68,depth);
            float ridgeRun=exp(-max(depth-.42,0.)/.78);
            float facet=exp(-.5*modalSq((depth-.72)/(.24+.27*pixel)));
            vec3 tintFacet=modalTintDye.rgb/max(.001,max(modalTintDye.r,max(modalTintDye.g,modalTintDye.b)));
            crest=hueResponse*(.78*ridgeRun+.15*wing)*direction*rise;
            crest+=mix(vec3(.018),tintFacet*.205,.86)*facet*direction;
            float lip=exp(-.5*modalSq((d-.04)/(.12+.26*pixel)));
            c+=mix(scatter,crest,ortho);
            c*=1.-.19*ortho*lip;
            shadow*=.65;
        } else {
            c+=mix(scatter,crest,ortho);
        }
        // One directional lateral edge, not a bilateral black outline.
        float outer=(1.-modalSq(n.y))*.25*leftFacet*exp(-modalSq((d+.20)/(.17+.22*pixel)));
        shadow+=outer;
    }
    // Current outside scene only. The local reflected color travels inward
    // along the normal, not through the whole tint. A neutral object cannot
    // contaminate the body. Samples at 3/7/11 logical pixel permit a soft gap.
    if(modalTintDye.a>1. && modalTintDye.a<4. && depth<6.) {
        vec2 rim=point+n*depth;
        vec3 r0=modalSample(rim+n*3.);
        vec3 r1=modalSample(rim+n*7.);
        vec3 r2=modalSample(rim+n*11.);
        float c0=max(r0.r,max(r0.g,r0.b))-min(r0.r,min(r0.g,r0.b));
        float c1=max(r1.r,max(r1.g,r1.b))-min(r1.r,min(r1.g,r1.b));
        float c2=max(r2.r,max(r2.g,r2.b))-min(r2.r,min(r2.g,r2.b));
        vec3 weights=vec3(.68,.25,.07)*smoothstep(vec3(.13),vec3(.65),vec3(c0,c1,c2));
        weights*=smoothstep(vec3(.06),vec3(.32),vec3(length(r0-bg),length(r1-bg),length(r2-bg)));
        float strength=dot(weights,vec3(1.));
        vec3 reflection=(r0*weights.x+r1*weights.y+r2*weights.z)/max(strength,.001);
        float edgeWeight=exp(-depth/1.48)*(1.-smoothstep(4.,6.,depth));
        c=mix(c,reflection,.42*strength*edgeWeight);
        c+=.045*strength*edgeWeight*reflection;
    }
    glow+=over*(.28*sky+.05)*exp(-depth/3.)+pressed*.08*core;
    c=mix(c,vec3(1.),min(.96,glow));
    float shade=clamp(shadow+.065*edge*modalSq(diagonal),0.,1.);
    return vec4(clamp(c,0.,1.)*aa,aa+(1.-aa)*shade);
}

vec4 modalV6(vec2 p){
    vec2 local=p-modalTintBounds.xy;
    float halfSpine=modalTintBounds.z-modalTintBounds.w;
    vec2 q=local-vec2(clamp(local.x,-halfSpine,halfSpine),0.);
    float d=modalTintBounds.w-length(q);
    vec4 center=modalShadeAt(p,pixel);
    // Integrate the *premultiplied* optical rim before blending with the
    // scene. Keep the physical pixel in the crest/meniscus widths. Only a
    // narrow edge band is evaluated at subpixel positions, not the body.
    if(abs(d)<3.2){
        vec4 acc=vec4(0.);
        for(int j=0;j<4;j++)for(int i=0;i<4;i++){
            vec2 off=(vec2(i,j)+.5)/4.-.5;
            acc+=modalShadeAt(p+off*pixel,pixel*.25);
        }
        return mix(center,acc/16.,1.-smoothstep(2.4,3.2,abs(d)));
    } else return center;
}
)GLSL"
