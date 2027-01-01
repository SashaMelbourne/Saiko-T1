// SPDX-License-Identifier: GPL-2.0-or-later
// Saiko T1 adaptation of the Cutefish glass model, Copyright 2026 Reion Wong.
// Upstream attribution, conditions and disclaimer in LICENSE.cutefish.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// Logical pixels, before output scaling. Only the theme controls the filter.
// The shell curve is shared with the panel preview in panel.frag.
enum class GlassBlurProfile { Shell, Popup, Window, Firefox };

static constexpr float glassBlurSigma(GlassBlurProfile profile, float setting)
{
    if (profile == GlassBlurProfile::Popup) return 32.f * setting;
    const float amount = setting / .35f;
    const float scale = amount * (1.f + std::max(0.f, amount - 1.f) * .55f);
    if (profile == GlassBlurProfile::Shell) return .22f * scale;
    // Firefox chrome without a client blur request has its own calibration.
    if (profile == GlassBlurProfile::Firefox) return 4.f * scale + 7.f * std::min(amount, 1.f);
    return 8.f * scale;
}

struct GlassBlurKernel {
    float middle = 1.f;
    int count = 0;
    std::array<float, 14> pairs{};
};

// Each bilinear tap samples two adjacent texels. Below one physical pixel
// a point-sampled Gaussian loses most of its variance. Preserve the requested
// second moment and unit gain, measuring the side weights relative to tap 1
// so that even a very small positive setting has a nonzero denominator.
static inline GlassBlurKernel glassBlurKernel(float sigma)
{
    GlassBlurKernel kernel;
    if (sigma <= 0.f) return kernel;
    const bool subpixel = sigma < 1.f;
    const float variance = sigma * sigma;
    const auto weight = [=](int n) {
        return std::exp(-.5f * (n*n - int(subpixel)) / variance);
    };
    kernel.count = std::clamp(int(std::ceil(sigma * 1.75f)), 1, 7);
    float sum = subpixel ? 0.f : 1.f;
    float moment = 0.f;
    for (int i = 0; i < kernel.count; ++i) {
        const int d = i * 2 + 1;
        const float a = weight(d);
        const float b = d+1 > std::ceil(3.5f*sigma) ? 0.f : weight(d+1);
        const float total = a + b;
        kernel.pairs[2*i] = d + (total > 0 ? b / total : 0);
        kernel.pairs[2*i+1] = total;
        sum += 2.f * total;
        moment += 2.f * (d*d*a + (d+1)*(d+1)*b);
    }
    const float divisor = subpixel ? moment / variance : sum;
    kernel.middle = subpixel ? 1.f - sum / divisor : 1.f / divisor;
    for (int i = 0; i < kernel.count; ++i) kernel.pairs[2*i+1] /= divisor;
    return kernel;
}

// With the client drawn last, the visible share of the glass is
// weight * (1 - opacity * tint). Scale its resting share by opacity.
static constexpr float windowBackdropWeight(float opacity, float tint)
{
    return opacity * (1.f - tint) / (1.f - opacity * tint);
}

// A replacement starts where the previous popup left off. When its own
// reveal reverses, fade the complete overlap from its peak at the same
// rate as the client: t + (1-t)*share = (peak + (1-peak)*start)*t/peak.
static constexpr float popupBackdropShare(float start, float peak, float t)
{
    return t >= peak ? start : start * (t / peak) * ((1.f - peak) / (1.f - t));
}

static constexpr auto vertexSource = R"GLSL(
in vec2 position;
in vec2 texcoord;
uniform mat4 projection;
out vec2 p;
void main() {
    gl_Position = projection * vec4(position, 0., 1.);
    p = texcoord;
}
)GLSL";

static constexpr auto filterVertex = R"GLSL(
in vec2 position;
out vec2 uv;
void main() {
    uv = position;
    gl_Position = vec4(position*2. - 1., 0., 1.);
}
)GLSL";

static constexpr auto filterFragment = R"GLSL(
uniform sampler2D scene;
uniform vec2 stepUV;
uniform vec2 pairs[7];
uniform int count;
uniform float middle;
in vec2 uv;
out vec4 color;
void main() {
    // Both axes are nonzero only during the downsample pass.
    // Average each footprint before the separable Gaussian to prevent
    // individual columns of text from aliasing through the lens.
    if (stepUV.x > 0. && stepUV.y > 0.) {
        vec2 crossStep = vec2(stepUV.x, -stepUV.y);
        color = .25 * (texture(scene, uv + stepUV) + texture(scene, uv - stepUV)
                     + texture(scene, uv + crossStep) + texture(scene, uv - crossStep));
        return;
    }
    vec4 sum = texture(scene, uv) * middle;
    for (int i = 0; i < count; ++i) {
        vec2 delta = stepUV * pairs[i].x;
        sum += pairs[i].y * (texture(scene, uv + delta) + texture(scene, uv - delta));
    }
    color = sum;
}
)GLSL";

static constexpr auto fragmentSource = R"GLSL(
uniform sampler2D scene;
uniform sampler2D original; // unfiltered scene before KWin blur
uniform bool smoothPlate;
uniform bool roundedClip;
uniform bool spotlight;
uniform float clientAlpha;
uniform float glassDensity;
uniform bool clearLens;
uniform bool popupGlass;
uniform bool bottomShadow;
uniform vec2 plateSize;     // rounded device-pixel dimensions
uniform vec4 crop;         // logical origin, size of sampled tile
uniform vec4 faceBounds;   // window-local sample limits, zero for edge-only glass
uniform vec4 shape;        // half size, lens radius, bevel
uniform vec4 joined;       // edge extensions in logical pixels, left/top/right/bottom
uniform vec4 lens;         // depth, displacement, chromatic split, saturation
uniform vec4 finish;       // density, neutral tint, strength of rim, Plasma plate alpha
uniform float pixel;       // logical length of a device pixel
uniform float white;
uniform int cornerSize;    // native corner atlas for large surfaces
uniform float frost;       // optional extra diffusion inside the rim
uniform float opacity;
uniform float materialOpacity;
uniform bool windowFade;
uniform vec4 sharedFace;
uniform float sharedOpacity;
uniform float plateInk;

uniform sampler2D foreground;
uniform bool compositeClient;
uniform bool iconDock;
uniform bool sideIconDock;
uniform bool railClear2;
uniform bool slidePanel;
uniform bool panelGlint;
uniform bool themeGlass;
// Full-face logical coordinates of the viewport's two sides; the last
// two values are the clipped widths. Zero clipped width is an exact no-op.
uniform vec4 carouselFade;
uniform bool lightTheme;
in vec2 p;
out vec4 color;

)GLSL"
#include "regular_body.inc"
R"GLSL(
float valid = 1.;
vec3 readBackdrop(vec2 point) {
    vec2 uv = (point - crop.xy) / crop.zw;
    vec2 safeInset = 1.2 / vec2(textureSize(scene, 0));
    uv = clamp(uv, safeInset, vec2(1.) - safeInset);
    vec4 sampleColor = texture(scene, vec2(uv.x, 1.-uv.y));
    // Slide's gap is part of the composed display, not missing capture
    // coverage. Its zero alpha must not erase the stationary panel client.
    if (slidePanel) sampleColor.a = 1.;
    valid = min(valid, sampleColor.a);
    // A clipped edge can contain only part of the Gaussian footprint.
    // Normalize by its covered weight to avoid a dark band at that edge.
    return sampleColor.rgb / (white * max(.001, sampleColor.a));
}

// Signed inset and outward normal of the continuous (cubic) optical profile.
vec3 surface(vec2 here) {
    vec2 halfBox = shape.xy;
    if (spotlight) {
        halfBox = .5 * plateSize * pixel;
        here += shape.xy - halfBox;
    }
    vec2 extent = min(halfBox, vec2((spotlight ? 1. : 1.5) * shape.z));
    vec2 edge = max(-here - joined.xy, here - joined.zw) - halfBox;
    vec2 uv = (edge + extent) / extent;
    if (min(uv.x, uv.y) <= 0.) {
        vec2 side = edge.x > edge.y ? vec2(1.,0.) : vec2(0.,1.);
        return vec3(side * sign(here), -max(edge.x,edge.y));
    }
    if (spotlight) {
        // SaikoCorners::Continuous, n = 5/2. Normalise the derivative
        // so the inset is in logical pixels, also along the diagonal.
        vec2 power = uv * sqrt(uv);
        float rho = pow(dot(uv,power), .4);
        vec2 gradient = power / extent;
        float inv = inversesqrt(max(dot(gradient, gradient), 1.e-20));
        return vec3(sign(here)*gradient*inv, (1.-rho)*rho*sqrt(rho)*inv);
    }
    float norm = pow(dot(uv,uv*uv), 1./3.);
    vec2 grad = uv * uv / extent;
    float inv = inversesqrt(max(dot(grad,grad), 1.e-20));
    return vec3(sign(here)*grad*inv, (1.-norm)*norm*norm*inv);
}

float profile(float inset) {
    float x = clamp(1. - inset / shape.w, 0., 1.);
    return lens.x * pow(max(1. - x*x*sqrt(x), 0.), .4);
}

// Add travel at the bevel only. Bound each axis so a short lens still
// samples its own half of the scene at maximum refraction.
vec2 rimTravel(float travel, vec2 halfSize) {
    return min(vec2(.68 * travel), .66 * halfSize);
}

// Undo the two travel calibrations at full refraction. Tooltips keep
// their shorter travel. The slider still reaches zero on every surface.
float popupPower() {
    return clamp(.90 * lens.y / (clearLens ? 31. : 36.), 0., 1.);
}

vec2 deflection(vec2 point, bool fullFace) {
    vec3 face = surface(point);
    if (face.z > shape.w + pixel) return vec2(0.);
    if (face.z < 0.) {
        point += face.xy * (face.z - .5 * pixel);
        face = surface(point);
    }
    float outside = surface(point + pixel * face.xy).z;
    float slope = (profile(face.z) - profile(outside)) / pixel;
    float bound = lens.x / max(shape.w * .7, pixel);
    vec3 n = normalize(vec3(face.xy * clamp(slope, -bound, bound), 1.));
    // Cutefish uses a 24.8 fixed-point refractive index.
    vec3 ray = refract(vec3(0.,0.,-1.), n, 256./435.);
    // Scale the reach to the short side. Keep the bend at the rounded
    // ends without folding strips from opposite edges over each other.
    float travel = lens.y * (regularPanel > 0 ? regularTravelScale : 1.);
    if (clearLens)
        travel *= mix(.74, min(1., shape.y / 42.), face.y * face.y);
    vec2 reach = fullFace ? rimTravel(travel, shape.xy) : min(vec2(1.2 * travel), .95 * shape.xy);
    if (popupGlass && fullFace) {
        // A stronger lip on top of the proportional face. Limit each
        // axis separately so short menus never cross the optical centre.
        reach = min(.66 * shape.xy, vec2(1.05 * travel) + .075 * popupPower() * shape.xy);
    }
    return ray.xy * (reach / max(.45, -ray.z));
}

// Along each radius the derivative of t * (1.25 - a*t*t) stays
// positive (a <= .35). The cross term bows straight lines on long
// panels. Cap the gain on short axes and the travel on large panes.
vec2 glassBend(vec2 point, vec2 halfSize, float power) {
    vec2 u = clamp(point / max(halfSize, vec2(.5)), vec2(-1.), vec2(1.));
    vec2 reach = min(.45 * halfSize, vec2(46.)) * power;
    vec2 sq = u * u;
    return -u * (1.25 - .10 * sq - .25 * sq.yx) * reach;
}

vec2 faceBend(vec2 point) {
    if (regularPanel > 0) return glassBend(point,shape.xy,regularBendScale*lens.y/regularBendReference);
    if (popupGlass) {
        // Evaluate the same curve on a unit box to avoid the window's
        // 46 px cap. At 100% the central magnification is 2x on both axes.
        return shape.xy * glassBend(point / shape.xy, vec2(1.), (.40 / .45) * popupPower());
    }
    return glassBend(point, shape.xy, lens.y / (clearLens ? 36. : 60.));
}

vec3 castRay(vec2 origin, vec2 offset, float footprint) {
    vec2 bend = deflection(p - shape.xy + offset * pixel, faceBounds.z > faceBounds.x);
    origin += offset * footprint;
    vec3 c = readBackdrop(origin + bend);
    if (lens.z > 0. && dot(bend,bend) > .00001) {
        c.r = readBackdrop(origin + (1.+lens.z)*bend).r;
        c.b = readBackdrop(origin + (1.-lens.z)*bend).b;
    }
    return c;
}

vec3 glassColor(vec3 sampleColor) {
    float y = dot(sampleColor,vec3(.2126,.7152,.0722));
    return max(mix(vec3(y),sampleColor,lens.w),vec3(0.));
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

// Shared by the compositor, the KCM sample and the sidebar's glyph shader.
float panelTransmission(bool light, bool icons, float y, float relief, float density) {
    float transmission = light ? .955 : (icons ? .94 : .66);
    float crown = 1. - smoothstep(.02, .72, y);
    return (transmission - .048 * crown * relief) / (1. + .09 * max(0., density - .8));
}

// Port of the neutral Clear2 rim a808b3dc to the real AA/W pager silhouette.
// The native tile owns no pixels outside its allocation. Place the side
// shadow on the first covered pixel. Keep RC3 filtering and ray coordinates.
vec3 railRim(vec3 body, vec3 face) {
    float depth=max(0.,face.z);
    float flank=face.x*face.x;
    float spread=sqrt(.0225+.082*pixel*pixel);
    float offset=(depth-max(.282,.5*pixel))/spread;
    float side=(.061/spread)*exp(-.5*offset*offset)*flank*
        smoothstep(.04,.96,dot(body,vec3(.2126,.7152,.0722)));
    float core=max(0.,1.13-depth);
    float shoulder=exp(-depth/2.18)*(1.-smoothstep(6.,9.,depth));
    float energy=(.29*core+.12*shoulder)*(1.-flank);
    float rest=1.-smoothstep(.72,1.,min(body.r,min(body.g,body.b)));
    vec3 reflection=energy*rest*(1.+1.68*body);
    float weight=clamp(finish.z*(.65/(.54*.85)),0.,1.);
    return mix(body,clamp(body+reflection,0.,1.)*(1.-side),weight);
}

vec3 litRim(vec3 ink, vec3 face) {
    if (face.z > 14.) return ink;
    float line = finish.z;
    if (line <= 0.) return ink;
    float lead = max(.5, pixel);
    float thick = max(.75, pixel);
    float facing = abs(face.y) * (.675 - .325 * face.y);
    if (clearLens || smoothPlate) {
        // A grazing reflection of the opposite slope, strongest at the lip.
        // Leave the centre entirely transmissive even on white wallpaper.
        float z = max(0., face.z);
        float incidence = abs(dot(face.xy,vec2(-.52,-.854)));
        float weight = exp(-z/3.) * line;
        float across = (p.x - shape.x) / max(.5, shape.x);
        if (themeGlass || popupGlass) {
            // Fixed neutral optics. No tint or palette picked from the
            // wallpaper, including the reflection along the outer lip.
            vec3 low = rimRelief(vec3(0.), face.xy, z, line, across);
            vec3 high = rimRelief(vec3(1.), face.xy, z, line, across);
            return mix(low, high, ink);
        }
        vec3 reflection = glassColor(readBackdrop(p - face.xy * min(28.,shape.y*1.25)));
        ink = rimRelief(ink, face.xy, z, finish.z, across);
        if (clearLens) {
            // A broad directional reflection without an extra stroke.
            float sky = max(0., -face.y) * (1. - .55 * smoothstep(-.70, .92, across));
            float ground = max(0., face.y);
            float diffuse = exp(-z/4.2) * (1. - smoothstep(8.,14.,z));
            float arc = incidence * incidence;
            float light = sqrt(clamp(dot(reflection, vec3(.2126,.7152,.0722)), 0., 1.));
            ink = mix(ink, reflection, weight * (.10 + .11 * arc));
            vec3 highlight = mix(ink, reflection, .35);
            float falloff = exp(-z * (.5 + .55 * ground));
            float glow = (.26 + .36 * light) * (.36 * sky + .20 * arc);
            ink += (1. - ink) * line * glow * (.6 + .4 * highlight) * (falloff + (.54 - .29 * ground) * diffuse);
            return ink * (1. - line * .16 * ground * diffuse);
        }
        float grazing = exp(-z/1.82) * incidence * incidence;
        float glancing = line * grazing;
        ink = mix(ink,reflection,weight*(.34+.42*incidence));
        ink += glancing * (.23*reflection + .04*ink) * (1.-ink);
        // Two grazing lights catch short opposing arcs. Their footprints
        // fall away along the straight sides and soften at desktop scale.
        float side = face.y < 0. ? -1. : 1.;
        float radius = min(shape.z,min(shape.x,shape.y));
        float end = max(0.,shape.x-radius);
        float u = (p.x-shape.x)*side-end;
        float arc = exp(-pow(abs(u)/max(1.,2.15*radius),2.));
        float facingLight = max(0.,side*dot(face.xy,vec2(.45,.893)));
        float energy = dot(max(ink,reflection),vec3(.2126,.7152,.0722));
        float glint = arc * pow(facingLight,4.) * (side<0. ? 1. : .60);
        float width = max(pixel*.78,.43);
        float ray = exp(-pow(abs(z-.62)/width,2.));
        float haze = exp(-z/2.1);
        float power = line * glint * (.12+sqrt(clamp(energy,0.,1.)));
        ink += (1.-ink)*min(.46,power*(1.01*ray+.22*haze));
        return ink;
    }
    float x = face.z - lead;
    float edge = clamp((thick*.5 + .5*pixel - abs(x-thick*.5)) / pixel, 0., 1.);
    float tail = clamp(.5 + x/pixel, 0., 1.) * exp(-max(x-thick, 0.)/1.7);
    float room = 1. - smoothstep(.88, 1., dot(ink,vec3(.2126,.7152,.0722)));
    ink += .075 * tail * room * line * facing;
    ink = mix(ink, vec3(1.), min(1., .43 * line * facing * edge));
    float shade = (1. - smoothstep(-.5,.5,x/pixel)) * (.3+.7*face.x*face.x);
    return clamp(ink - line * shade * (.1*ink + .05), 0., 1.);
}

// Integrate a tangent half-plane across the device pixel. The middle
// strip is linear and the two triangular caps are quadratic. This is
// coverage, not an extra stroke. Resolve using the pre-blur scene below.
float spotlightCoverage(vec3 face) {
    vec2 g = abs(face.xy);
    float a = max(g.x,g.y);
    float b = min(g.x,g.y);
    float d = face.z / pixel;
    float cap = .5 * (a+b) - abs(d);
    if (cap <= 0.) return step(0., d);
    if (cap >= b) return clamp(.5 + d / max(a,.00001), 0., 1.);
    float t = .5 * cap * cap / max(a*b,1.e-10);
    return d < 0. ? t : 1. - t;
}

float viewportFade() {
    const float d=12.;
    float left=smoothstep(0.,d,carouselFade.z);
    float right=smoothstep(0.,d,carouselFade.w);
    if (left==0. && right==0.) return 1.;
    return (1.-left*(1.-smoothstep(0.,d,p.x-carouselFade.x)))
         * (1.-right*(1.-smoothstep(0.,d,carouselFade.y-p.x)));
}
#ifdef SAIKO_SETTINGS_CTA
)GLSL"
#include "modal_tint_v6.inc"
#include "modal_peers.inc"
R"GLSL(
#endif
void main() {
    vec3 face = surface(p-shape.xy);
    float coverage = opacity;
    float edge = 1.;
    vec3 rim = face;
    if (spotlight) {
        edge = spotlightCoverage(face);
    } else if (roundedClip) {
        // The SVG silhouette is circular even though the lens is cubic.
        // Evaluate it at physical pixel centres so the two ends are symmetric.
        vec2 local = p/pixel - .5*plateSize;
        float radius = min(shape.z/pixel, .5*min(plateSize.x,plateSize.y));
        vec2 sides = max(-local - joined.xy/pixel, local - joined.zw/pixel);
        vec2 corner = max(vec2(0.), sides - .5*plateSize + radius);
        float d = length(corner);
        float inset = radius - d;
        if (d > .001) {
            // Project the pixel square onto the arc normal. This tends to
            // exactly one pixel at the tangent, including the straight runs.
            float span = (corner.x + corner.y)/d;
            edge = clamp(.5 + inset/span, 0., 1.);
            if (smoothPlate) rim = vec3(sign(local)*corner/d, inset*pixel);
        }
    }
    float footprint = pixel*(.75 + 1.75*clamp(1. - face.z/shape.w, 0., 1.));
    vec2 origin = p;
    if (faceBounds.z > faceBounds.x && lens.y > 0.) {
        vec2 shift = faceBend(p - shape.xy);
        // A toolbar or Firefox strip may stop inside the window. Taper
        // towards its cut edge instead of stretching the last texel.
        vec2 room = mix(p - faceBounds.xy, faceBounds.zw - p, step(vec2(0.), shift));
        origin += shift * smoothstep(vec2(0.), max(vec2(pixel), 2. * abs(shift)), room);
    }
    vec3 c;
    if (face.z > shape.w + 1.6 * pixel || lens.y == 0.) {
        // Even in edge-only mode keep the centre on the same stationary
        // sampling grid. Spread the four rays gradually for a matte centre.
        footprint += frost * smoothstep(shape.w + 2. * pixel, shape.w + 28., face.z);
        vec2 a = footprint*vec2(.375,-.125);
        vec2 b = vec2(-a.y,a.x);
        c = .25*(readBackdrop(origin-a)+readBackdrop(origin+a)+readBackdrop(origin-b)+readBackdrop(origin+b));
    } else {
        c  = castRay(origin,vec2(.375,-.125),footprint);
        c += castRay(origin,vec2(.125,.375),footprint);
        c += castRay(origin,vec2(-.375,.125),footprint);
        c += castRay(origin,vec2(-.125,-.375),footprint);
        c *= .25;
    }
    c = glassColor(c);
    if (!clearLens && !popupGlass) c = mix(c,vec3(finish.y),finish.x);
    if (clientAlpha > 0.) {
        // Work in the final, composited colour space. The native face is
        // painted afterwards with alpha A. Solve for the scene behind it:
        // result = A * pigment + (1 - A) * scene. Limit contrast smoothly
        // on very bright/dark backgrounds while retaining midtone detail.
        vec3 delta = c - vec3(plateInk);
        vec3 towardInk = plateInk > .5 ? -delta : delta;
        float peak = max(0.,max(towardInk.r,max(towardInk.g,towardInk.b)));
        float shoulder = peak / .43;
        float transmission = .485 * inversesqrt(1. + shoulder * shoulder);
        c = clamp(vec3(plateInk) + delta * (transmission / (1. - clientAlpha)),0.,1.);
    }
    if (regularPanel > 0) {
        c = regularBody(c, rim);
        c = mix(c, railRim(c, rim), lightTheme ? regularRimBlend.y : regularRimBlend.x);
    } else if (!railClear2 && (themeGlass || popupGlass || clearLens)) {
        // Pop-ups share dock transmission, independently of their blur,
        // the scene brightness and the dock's foreground icon handling.
        c *= panelTransmission(lightTheme, iconDock || popupGlass, p.y / (2. * shape.y), finish.z, glassDensity);
    }
    if (regularPanel == 0) c = railClear2 ? railRim(c, rim) : litRim(c, rim);
    // Both materials sample the same pre-client capture, not each other.
#ifdef SAIKO_SETTINGS_CTA
    if(all(lessThanEqual(abs(p-modalTintBounds.xy),modalTintBounds.zw+vec2(16.)))) {
        vec4 tint=modalV6(p);c=tint.rgb+c*(1.-tint.a);
    }
    c=peerBody(c,p,discardShape,peerResponse.x);
    c=peerBody(c,p,cancelShape,peerResponse.y);
#endif
    vec3 base = vec3(0.);
    if (windowFade) {
        // The scene texture is already blurred. Restore the actual pixels
        // beneath this frame, including any moving windows behind it.
        ivec2 tap = ivec2((p - crop.xy) / pixel);
        tap.y = textureSize(original, 0).y - 1 - tap.y;
        vec4 raw = texelFetch(original, tap, 0);
        if (slidePanel) raw.a = 1.;
        valid = min(valid, raw.a);
        base = raw.rgb / (white * max(.001, raw.a));
        if (sharedOpacity > 0. && sharedFace.z > sharedFace.x) {
            // Only the overlap replaces another popup. Keep one clear
            // lens here, and reveal the sharp scene everywhere else.
            vec2 inset = min(p - sharedFace.xy, sharedFace.zw - p);
            float radius = min(shape.z, .5 * min(sharedFace.z - sharedFace.x, sharedFace.w - sharedFace.y));
            float sharedAmount = smoothstep(-pixel, pixel, radius - length(max(vec2(0.), radius - inset)));
            base = mix(base, c, sharedAmount * sharedOpacity);
        }
        c = mix(base, c, materialOpacity);
    }
    if (edge < 1.) {
        // Fading the fragment alone would expose KWin's stepped blur below
        // the glass. Resolve against the original background instead.
        ivec2 tap = ivec2((p - crop.xy) / pixel);
        if (cornerSize > 0) {
            tap = ivec2(p / pixel);
            if (p.x > shape.x) tap.x -= int(plateSize.x) - 2*cornerSize;
            if (p.y > shape.y) tap.y -= int(plateSize.y) - 2*cornerSize;
        }
        tap.y = textureSize(original,0).y - 1 - tap.y;
        vec4 raw = texelFetch(original, tap, 0);
        if (slidePanel) raw.a = 1.;
#ifdef SAIKO_SETTINGS_CTA
        // Modal outside corners already hold the pre-client scene RGB.
        // Restore it once. Uncaptured (zero coverage) texels stay invalid.
        if (raw.a > 0.) raw.a = 1.;
#endif
        // Aurorae draws its lower shadow only outside the rectangular client.
        // Continue the same decay from windows/decoration.py in the small
        // crescent between that rectangle and KWin's rounded bottom corners.
        if (bottomShadow && p.y > shape.y) {
            float dist = max(0.,-rim.z);
            float shadow = windowFade ? materialOpacity : 1.;
            raw.rgb *= 1. - shadow * .115 * exp(-dist/13.) * pow(max(0.,1. - dist/24.),1.5);
        }
        if (edge == 0. && !compositeClient) {
            color = raw * opacity * viewportFade();
            return;
        }
        valid = min(valid,raw.a);
        vec3 behind = raw.rgb / (white * max(.001,raw.a));
        c = mix(behind, c, edge);
    }
    c = clamp(c,0.,1.);
    if (compositeClient) {
        // Match the native raster exactly. The client is premultiplied and
        // already includes its animation opacity. Only neutral ink changes.
        ivec2 at = ivec2(p / pixel);
        at.y = textureSize(foreground,0).y - 1 - at.y;
        vec4 glyph = texelFetch(foreground, at, 0);
        vec3 rgb = glyph.rgb / white;
        // Recolour the existing glyph only. Never extend its alpha
        // outside the client mask or recolour dock application artwork.
        // The side dock has a search row above the task grid. Treating its
        // height as the width of a launcher would invert every app icon.
        bool control = !iconDock || (sideIconDock ? p.y < 48. : p.x < 2.*shape.y);
        if (control && edge > .5 && glyph.a > .001) {
            vec3 straight = rgb / glyph.a;
            float lo = min(straight.r, min(straight.g, straight.b));
            float hi = max(straight.r, max(straight.g, straight.b));
            float neutral = 1. - smoothstep(.04,.12,hi-lo);
            float text = neutral * smoothstep(.45,.72,lo);
            // PanelLight paints a low-alpha white glint over the icons.
            // Keep it luminous. Only a translucent pixel bordering a solid
            // neutral stroke can be an antialiased edge of that stroke.
            if (panelGlint && text > 0. && glyph.a <= .16 * materialOpacity) {
                ivec2 last = textureSize(foreground,0) - 1;
                float stroke = 0.;
                for (int j = -1; j <= 1; ++j) {
                    for (int i = -1; i <= 1; ++i) {
                        vec4 nearInk = texelFetch(foreground, clamp(at+ivec2(i,j),ivec2(0),last), 0);
                        float low = min(nearInk.r, min(nearInk.g, nearInk.b));
                        float high = max(nearInk.r, max(nearInk.g, nearInk.b));
                        if (high - low <= .12 * white * nearInk.a && low >= .72 * white * nearInk.a)
                            stroke = max(stroke, low / white);
                    }
                }
                if (stroke <= .16 * materialOpacity) text = 0.;
            }
            // A white detail on a coloured or dark tile is part of the app
            // icon, not a standalone symbolic glyph. Keep its original ink.
            // A translucent selection runs behind and around the icon.
            // Ignore it for logo detection, including during a fade.
            float solid = .25 * materialOpacity;
            if (text > 0. && (iconDock || (glyph.a > solid && shape.y > 36. && p.y > 72.))) {
                ivec2 last = textureSize(foreground,0) - 1;
                int stepPx = max(1, int(min(5., .22 * shape.y) / pixel));
                for (int j = -1; j <= 1; ++j) {
                    for (int i = -1; i <= 1; ++i) {
                        ivec2 q = clamp(at + stepPx * ivec2(i,j), ivec2(0), last);
                        vec4 nearInk = texelFetch(foreground,q,0);
                        float low = min(nearInk.r, min(nearInk.g, nearInk.b));
                        if (nearInk.a > solid && low < .60 * nearInk.a * white) text = 0.;
                    }
                }
            }
            rgb = mix(rgb, max(vec3(.045),1.-straight) * glyph.a, text);
        }
        c = rgb + c * (1.-glyph.a);
    }
    coverage *= smoothstep(.02,.48,valid);
    color = vec4(c * white,1.) * coverage * viewportFade();
}
)GLSL";
