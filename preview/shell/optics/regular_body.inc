// Generated from kit/glass.json (b165bf5ad42546016fd2d6bd022c6bd8d244753a8622967ceeabb7b2a3511dfe)
R"GLSL(
uniform int regularPanel;
const float regularTravelScale = 0.68;
const float regularBendScale = 0.3;
const float regularBendReference = 36.0;
const vec2 regularRimBlend = vec2(0.48,0.33);
vec3 regularBody(vec3 sceneColor, vec3 face) {
    vec3 field = clamp(sceneColor, 0., 1.);
    const vec3 kY = vec3(0.2126,0.7152,0.0722);
    float y = dot(kY, field);
    bool light = regularPanel == 2;
    float transmission = 1. / (1. + 0.09 * max(0.,glassDensity-0.8));
    float level = light ? (178.0 + transmission * y * (17.0 + 45.0*y)) / 255.
                        : (20.0 + transmission * 63.0 * (5.0*y)/(1.+4.0*y)) / 255.;
    vec3 chroma = (field - vec3(y)) * transmission;
    float low = max(.0001, -min(chroma.r,min(chroma.g,chroma.b)));
    float high = max(.0001, max(chroma.r,max(chroma.g,chroma.b)));
    float room = min(1., min(level/low, (1.-level)/high));
    if (!light) {
        float variance = dot(kY,chroma*chroma);
        float budget = max(0., (85.0*85.0)/(255.*255.) - level*level);
        if (1.7 * variance * room * room > budget)
            room = sqrt(budget/max(1.7 * variance,1.e-8));
    }
    vec3 body = vec3(level) + room * chroma;
    float span = max(0.65, pixel);
    float band = clamp((span-max(0.,face.z))/pixel+.5, 0., 1.);
    if (band <= 0. || finish.z <= 0.) return body;
    float side = face.x * face.x;
    float separation = 1. - 0.32 * smoothstep(0.08,0.58,abs(level-y));
    float horizontal = light ? 0.159 : -0.212;
    float vertical = light ? 0.295 : 0.815;
    float roll = mix(horizontal,vertical,side);
    float gain = 1. - band * finish.z * separation * smoothstep(0.28,0.92,y) * roll;
    return body * gain;
}
)GLSL"
