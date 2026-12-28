// SPDX-License-Identifier: GPL-2.0-or-later
// Saiko T1 adaptation of the Cutefish glass model, Copyright 2026 Reion Wong.
// Upstream attribution, conditions and disclaimer in LICENSE.cutefish.
#pragma once

// With the client drawn last, the visible share of the glass is
// weight * (1 - opacity * tint). Scale its resting share by opacity.
static constexpr float windowBackdropWeight(float opacity, float tint)
{
    return opacity * (1.f - tint) / (1.f - opacity * tint);
}

// Both passes operate on the backdrop only. The client is drawn afterwards.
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
uniform bool widgetGlass;
uniform float shoulderLight;
uniform float popoverDensity;
uniform float clientAlpha;
uniform bool searchGlass;
uniform bool clearLens;
uniform bool barContrast;
uniform int bannerMode;    // 0 other surfaces, 1 fixed tint, 2 adaptive contrast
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
uniform float plateInk;
uniform float popupAlpha;
in vec2 p;
out vec4 color;

float valid = 1.;
vec3 readBackdrop(vec2 point) {
    vec2 uv = (point - crop.xy) / crop.zw;
    vec2 safeInset = 1.2 / vec2(textureSize(scene, 0));
    uv = clamp(uv, safeInset, vec2(1.) - safeInset);
    vec4 sampleColor = texture(scene, vec2(uv.x, 1.-uv.y));
    valid = min(valid, sampleColor.a);
    // A clipped edge can contain only part of the Gaussian footprint.
    // Normalize by its covered weight to avoid a dark band at that edge.
    return sampleColor.rgb / (white * max(.001, sampleColor.a));
}

// Signed inset and outward normal of the continuous (cubic) optical profile.
vec3 surface(vec2 here) {
    vec2 halfBox = shape.xy;
    vec2 extent = min(halfBox, vec2(1.5 * shape.z));
    vec2 edge = max(-here - joined.xy, here - joined.zw) - halfBox;
    vec2 uv = (edge + extent) / extent;
    if (min(uv.x, uv.y) <= 0.) {
        vec2 side = edge.x > edge.y ? vec2(1.,0.) : vec2(0.,1.);
        return vec3(side * sign(here), -max(edge.x,edge.y));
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

vec2 deflection(vec2 point) {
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
    float travel = lens.y;
    if (clearLens)
        travel *= mix(.74, min(1., shape.y / 42.), face.y * face.y);
    return ray.xy * (travel / max(.45, -ray.z));
}

// A shallow convex face under the steeper bevel. The optical axis stays
// fixed. Limit magnification on small panes and travel on large displays.
// Use window coordinates so the filter grid cannot move the lens.
vec2 faceBend(vec2 point) {
    vec2 uv = clamp(point / shape.xy, vec2(-1.), vec2(1.));
    vec2 sq = uv * uv;
    if (clearLens) {
        // A short bar needs curvature across its face, even well inside the
        // bevel. Bound the lens power to keep the centre upright. The bend
        // fades towards all four edges, with no change to the specular light.
        vec2 travel = min(vec2(.36, .38) * shape.xy, vec2(72.)) * (lens.y / 36.);
        return -uv * (1. - sq) * (1. - .6 * sq.yx) * travel;
    }
    vec2 travel = min(.25 * shape.xy, vec2(60.)) * (lens.y / 60.);
    return -uv * (1. - sq) * (1. - .4 * sq.yx) * travel;
}

vec3 castRay(vec2 origin, vec2 offset, float footprint) {
    vec2 bend = deflection(p - shape.xy + offset * pixel);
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
vec3 litRim(vec3 ink, vec3 face) {
    if (face.z > 14.) return ink;
    float line = finish.z;
    if (barContrast && plateInk > .5) {
        // Floating bars cast their shadow outside the glass in PanelLight.
        // Only attached panels lose that shadow. Keep a short falloff
        // at their exposed edges, never along the screen join.
        float bright = smoothstep(.75, .97, dot(ink, vec3(.2126,.7152,.0722)));
        if (any(greaterThan(joined, vec4(0.))))
            ink *= 1. - .045 * bright * (1. - smoothstep(0., 3., face.z));
        line *= 1. - .9 * bright;
    }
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
        vec3 reflection = glassColor(readBackdrop(p - face.xy * min(28.,shape.y*1.25)));
        // Reflect available light. A fixed white catchlight makes an outline
        // when there is no illumination behind this part of the glass.
        if (clearLens) {
            // A single, broad reflection. Return the colour of the opposite
            // shoulder without a white stroke or a dark line beneath it.
            float sky = max(0., -face.y);
            float ground = max(0., face.y);
            float diffuse = exp(-z/4.2) * (1. - smoothstep(8.,14.,z));
            float arc = incidence * incidence;
            float light = sqrt(clamp(dot(reflection, vec3(.2126,.7152,.0722)), 0., 1.));
            ink = mix(ink, reflection, weight * (.12 + .14 * arc));
            vec3 highlight = mix(ink, reflection, .35);
            float falloff = exp(-z/1.6);
            float glow = (.30 + .70 * light) * (.38 * sky + .26 * arc);
            ink += (1. - ink) * line * glow * (.6 + .4 * highlight) * (falloff + .62 * diffuse);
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

void main() {
    vec3 face = surface(p-shape.xy);
    float coverage = opacity;
    float edge = 1.;
    float tintCorrection = 0.;
    vec3 rim = face;
    if (smoothPlate) {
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
            if (popoverDensity > 0. && clientAlpha > 0. && inset < 1.65 * span) {
                // Plasma/Qt paint the tint after this pass. At a corner
                // only the covered fraction m receives that tint. Solve
                // its source-over blend for the backdrop weight so that
                // both refraction and lighting fade with the same mask.
                // When a fractional face rounds up, keep the half-pixel
                // excess out of the lit contour. At native sizes m = edge.
                vec2 excess = plateSize - 2. * shape.xy / pixel;
                float guard = .5 * clamp(max(excess.x, excess.y), 0., .5);
                float turn = smoothstep(0., 1., min(corner.x, corner.y));
                float distancePx = inset/span - guard;
                float m = clamp(.5 + distancePx, 0., 1.);
                float aa = smoothstep(-1.25, 1.25, distancePx);
                // KSvg rounds the far edge of a fractional tile. At that
                // edge a full-coverage estimate can overcorrect the tint,
                // leaving a seam one pixel inside the arc. Project only
                // the affected dimension onto the outward normal.
                if (widgetGlass && guard > 0.) {
                    vec2 overhang = max(excess, vec2(0.)) * step(vec2(0.), local);
                    m = mix(m, aa, clamp(2. * dot(overhang, corner/d), 0., 1.));
                }
                float transmission = 1. - m * clientAlpha;
                float weight = aa * (1. - clientAlpha) / transmission;
                edge = mix(edge, weight, turn);
                // Balance the client's narrower coverage so the pigment
                // follows the same filtered arc as the refracted scene.
                tintCorrection = turn * (aa - m) * clientAlpha / transmission;
            }
            rim = vec3(sign(local)*corner/d, inset*pixel);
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
    c = mix(c,vec3(finish.y),finish.x);
    if (clientAlpha > 0.) {
        // Work in the final, composited colour space. The native face is
        // painted afterwards with alpha A. Solve for the scene behind it:
        // result = A * pigment + (1 - A) * scene. Limit contrast smoothly
        // on very bright/dark backgrounds while retaining midtone detail.
        vec3 delta = c - vec3(plateInk);
        vec3 towardInk = plateInk > .5 ? -delta : delta;
        float peak = max(0.,max(towardInk.r,max(towardInk.g,towardInk.b)));
        // Use the panel density for transient surfaces. Preserve the
        // contrast shoulder over high-luminance scenes and the original
        // response of application windows.
        float shoulder = peak / .43;
        float transmission = .485 * inversesqrt(1. + shoulder * shoulder);
        // Avoid applying the full neutral density twice over tinted
        // windows. Leave contrast protection intact on bright wallpapers.
        if (popoverDensity > 0.) {
            float density = clamp((popoverDensity - .8) / 1.067, 0., 1.);
            transmission *= mix(1.38, .77, density);
        }
        if (searchGlass)
            transmission *= 1. + .24 * (1. - smoothstep(.04, .40, peak));
        c = clamp(vec3(plateInk) + delta * (transmission / (1. - clientAlpha)),0.,1.);
    }
    if (barContrast) {
        // The dock and the top bars share a lens. Keep their centres close
        // in tone, including over white (Dark) and black (Light) wallpaper.
        const vec3 weights = vec3(.2126,.7152,.0722);
        // Account for channels clipped by high saturation before
        // measuring the light transmitted to the text.
        c = min(c, vec3(1.));
        vec3 transmitted = c;
        if (plateInk > .5) {
            float luma = dot(c, weights);
            // A hard floor erases detail in a dark sky. Keep a positive
            // slope all the way to black and roll off before white.
            float lift = .525 * pow(max(0., 1. - luma / .79), 1.25);
            c += lift * (1. - c) / max(1. - luma,.001);
        } else {
            // Saturated colours can be much brighter than their mean RGB.
            float level = sqrt(dot(c*c, weights));
            c *= min(1.,(.27 + .135*min(level,1.)) / max(level,.001));
        }
        // Transmit more of the wallpaper at the shoulder. Limit the
        // difference on extreme backgrounds to avoid a bright or dark ring.
        float difference = abs(dot(c - transmitted, weights));
        float reveal = mix(.30, .045, smoothstep(.16, .48, difference));
        c = mix(c, transmitted, reveal * (1. - smoothstep(0., 6., rim.z)));
        // On a very dark wallpaper the face can disappear even though
        // the labels are readable. Separate the glass by lightness only.
        // Spread the change across the shoulder, without a specular line.
        if (plateInk < .5) {
            float shade = 1. - smoothstep(.09, .40, dot(transmitted, weights));
            float shoulder = 1. - smoothstep(0., min(shape.y * .6, 10.), rim.z);
            c += shade * (.067 + shoulder * (.029 - .013 * rim.y));
        }
    }
    if (bannerMode != 0) {
        // PanelBanner uses the thin dock face even under its 72% label.
        // Protect the final colour before restoring the client's KSvg tint
        // below. Keep the same hue and leave the reflected rim independent.
        c = clamp(c, 0., 1.);
        if (bannerMode == 1) {
            c = mix(vec3(plateInk), c, .18);
        } else {
            // Weighted RMS catches saturated colours missed by mean luma.
            vec3 tone = plateInk > .5 ? 1. - c : c;
            float level = sqrt(dot(tone*tone, vec3(.2126,.7152,.0722)));
            float knee = plateInk > .5 ? .14 : .18;
            float excess = max(0., level - knee);
            tone *= (min(level, knee) + excess / (1. + excess / .09)) / max(.001, level);
            c = plateInk > .5 ? 1. - tone : tone;
        }
    }
    c = litRim(c, rim);
    if (shoulderLight > 0. && rim.z < 14.) {
        // Light comes from above. Give the crown a broad shoulder and
        // shade the underside only. Joined edges are outside the contour.
        float z = max(0.,rim.z);
        float sky = max(0., -rim.y);
        float ground = max(0., rim.y);
        float reach = exp(-z/4.7) * (1. - smoothstep(8.,14.,z));
        float crown = .27 * exp(-z/1.65) + .225 * reach;
        // Feather the shorter side faces so the top curves around the
        // ends without leaving a vertical line on tall popup windows.
        sky = sky * .88 + .12 * abs(rim.x) + .12 * sky * sky;
        float gain = shoulderLight * 1.25;
        // Lift the light already transmitted through a dark popup.
        // A white overlay would desaturate its top edge into a grey strip.
        vec3 response = 1. - c;
        if (popoverDensity > 0.)
            response *= plateInk < .5 ? clamp(c + .035, 0., 1.) : vec3(.64);
        c += response * (gain * sky * crown);
        c *= 1. - gain * ground * .145 * reach;
    }
    if (windowFade) {
        // The scene texture is already blurred. Restore the actual pixels
        // beneath this frame, including any moving windows behind it.
        ivec2 tap = ivec2((p - crop.xy) / pixel);
        tap.y = textureSize(original, 0).y - 1 - tap.y;
        vec4 raw = texelFetch(original, tap, 0);
        valid = min(valid, raw.a);
        c = mix(raw.rgb / (white * max(.001, raw.a)), c, materialOpacity);
    } else if (materialOpacity < 1.) {
        vec3 base = readBackdrop(p);
        float weight = materialOpacity;
        if (popupAlpha > 0.) {
            // The client adds its own tint with alpha = popupAlpha * weight.
            // Undo that source-over contribution for a linear fade.
            weight *= (1. - popupAlpha) / (1. - materialOpacity * popupAlpha);
            if (sharedFace.z > sharedFace.x) {
                // In the overlap, keep one fully tinted lens while the new
                // client's opacity rises. Follow the rounded outgoing rim.
                vec2 inset = min(p - sharedFace.xy, sharedFace.zw - p);
                float radius = min(shape.z, .5 * min(sharedFace.z - sharedFace.x, sharedFace.w - sharedFace.y));
                float sharedAmount = smoothstep(-pixel, pixel, radius - length(max(vec2(0.), radius - inset)));
                base = mix(base, mix(c, vec3(plateInk), popupAlpha), sharedAmount);
            }
        }
        c = mix(base, c, weight);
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
        // Aurorae draws its lower shadow only outside the rectangular client.
        // Continue the same decay from windows/decoration.py in the small
        // crescent between that rectangle and KWin's rounded bottom corners.
        if (bottomShadow && p.y > shape.y) {
            float dist = max(0.,-rim.z);
            float shadow = windowFade ? materialOpacity : 1.;
            raw.rgb *= 1. - shadow * .115 * exp(-dist/13.) * pow(max(0.,1. - dist/24.),1.5);
        }
        if (edge == 0.) {
            color = raw * opacity;
            return;
        }
        valid = min(valid,raw.a);
        vec3 behind = raw.rgb / (white * max(.001,raw.a));
        c = mix(behind, c, edge) + tintCorrection * (vec3(plateInk) - behind);
    }
    // Undo just the known neutral face. Plasma adds it once, along with
    // extra contrast protection, the pointer glint and the actual content.
    float plate = widgetGlass ? 0. : finish.w * edge;
    c = clamp((c - plate * plateInk) / (1.-plate),0.,1.);
    coverage *= smoothstep(.02,.48,valid);
    color = vec4(c * white,1.) * coverage;
}
)GLSL";
