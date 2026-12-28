#version 440
// SPDX-License-Identifier: GPL-2.0-or-later
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float phase;
    float pixelWidth;
    float extent;
    float veil;
    float saturation;
    vec2 viewport;
    vec2 origin;
    vec2 crop;
} ub;
layout(binding = 1) uniform sampler2D backdrop;

const float thickness = 0.97;
const float bevel = 0.315;
const float ior = 1.49;

// Official CachyOS silhouette from /usr/share/icons/cachyos.svg, first path,
// in local units (SVG point - vec2(452,298.2)) / 19.8. The third coordinate
// is the elevation shared by adjacent cut faces. No painted facet outlines.
const vec3 A = vec3(-5.621121, -7.872043, .33);
const vec3 B = vec3(3.795977, -7.872043, -.18);
const vec3 C = vec3(1.412049, -3.742955, .35);
const vec3 D = vec3(-3.694972, -3.742955, -.22);
const vec3 E = vec3(-5.822919, -0.057241, .48);
const vec3 F = vec3(-3.665331, 3.679817, -.18);
const vec3 G = vec3(6.296577, 3.679817, .32);
const vec3 H = vec3(3.852059, 7.913854, -.19);
const vec3 I = vec3(-5.823279, 7.913854, .37);
const vec3 J = vec3(-10.491255, -0.171322, -.14);
const vec3 K = vec3(-6.022342, -7.911710, .35);
const vec3 L = vec3(-9.387, 1.73, .31);
const vec2 small = vec2(6.404144, -6.001396);
const vec2 medium = vec2(4.766328, -1.299197);
const vec2 large = vec2(8.887082, 2.079561);

float side(vec3 a, vec3 b, vec2 p)
{
    vec2 d = normalize(b.xy - a.xy);
    return dot(vec2(-d.y, d.x), p - a.xy);
}

float contour(vec2 p)
{
    float sides = max(-side(J,K,p), -side(I,J,p));
    float topBottom = max(min(-side(K,A,p), B.y - p.y), p.y - H.y);
    float top = max(-side(B,C,p), p.y - C.y);
    float bottom = max(-side(G,H,p), F.y - p.y);
    float inside = min(-side(D,E,p), -side(E,F,p));
    float body = max(max(sides,topBottom), min(inside, min(top,bottom)));
    float dots = min(length(p - small) - .62821, length(p - medium) - 1.22000);
    return min(body, min(dots, length(p - large) - 1.60702));
}

// The plane equation is constant for each triangular table or pavilion face.
// Return the height gradient and the z coordinate of the intersection.
vec3 planeAt(vec2 p, vec3 a, vec3 b, vec3 c)
{
    vec3 n = cross(b - a, c - a);
    vec2 slope = -n.xy / n.z;
    return vec3(slope, a.z + dot(slope, p - a.xy));
}

vec3 crown(vec2 p)
{
    if (p.x > 3.05 && p.y < 4.12) {
        vec3 dotShape = p.y < -3.8 ? vec3(small,.62821) :
                        p.x < 6.78 ? vec3(medium,1.22000) : vec3(large,1.60702);
        vec2 d = (p - dotShape.xy) / dotShape.z;
        if (dot(d,d) <= 2.0) return vec3(-.22 * d, .11 * dotShape.z * (1.0 - dot(d,d)));
    }
    if (p.y <= C.y + .8 && side(K,C,p) < 0.0) return planeAt(p,K,B,C);
    if (p.y <= C.y + .8 && side(K,D,p) < 0.0) return planeAt(p,K,C,D);
    if (p.y > F.y - .8 && side(I,F,p) >= 0.0)
        return side(F,H,p) < 0.0 ? planeAt(p,F,G,H) : planeAt(p,F,H,I);
    if (side(J,D,p) < 0.0) return planeAt(p,J,K,D);
    if (side(J,E,p) < 0.0) return planeAt(p,J,D,E);
    if (side(L,E,p) < 0.0) return planeAt(p,L,J,E);
    if (side(L,F,p) < 0.0) return planeAt(p,L,E,F);
    return planeAt(p,I,L,F);
}

float depthAt(vec2 p)
{
    if (length(p - small) < 1.15) return .405;
    if (length(p - medium) < 1.74) return .67;
    if (length(p - large) < 2.12) return .835;
    return thickness;
}

float distanceToGlass(vec3 p)
{
    float edge = contour(p.xy);
    if (edge > .5 || p.z > 2.0) return max(edge, abs(p.z) - thickness - .5);
    float height = p.z > 0.0 ? clamp(crown(p.xy).z, -.26, .5) : 0.0;
    vec2 d = vec2(edge, abs(p.z) - depthAt(p.xy) - height) + bevel;
    return (length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - bevel) * .95;
}

vec3 normalOf(vec3 p)
{
    vec2 h = vec2(0.028, 0.0);
    vec2 g = vec2(contour(p.xy + h) - contour(p.xy - h), contour(p.xy + h.yx) - contour(p.xy - h.yx));
    g /= max(0.001, length(g));
    vec3 face = p.z > 0.0 ? crown(p.xy) : vec3(0);
    vec2 edges = max(vec2(contour(p.xy), abs(p.z) - depthAt(p.xy) - face.z) + bevel, vec2(0.0));
    // A very slight crown bends light across the otherwise flat face.
    edges.x += 0.01 * edges.y * clamp(1.0 + contour(p.xy), 0.0, 1.0);
    return normalize(vec3(g * edges.x - face.xy * edges.y, sign(p.z) * edges.y) + vec3(0,0,.0001));
}

mat2 spin(float a)
{
    float c = cos(a), s = sin(a);
    return mat2(c, s, -s, c);
}

vec3 backdropAt(vec2 xy)
{
    vec2 uv = 0.5 + (ub.origin + xy * ub.extent / 29.0 - ub.viewport * 0.5) / max(vec2(1.0), ub.crop);
    vec3 base = texture(backdrop, clamp(uv, 0.001, 0.999)).rgb;
    return mix(base, vec3(step(0.0, ub.veil)), abs(ub.veil));
}

float band(float x, float width)
{
    return 1.0 - smoothstep(0.0, width, abs(x));
}

vec3 studio(vec3 ref, float t)
{
    float upper = band(ref.y + 0.54 + ref.x * 0.26, 0.31);
    float right = band(ref.x - 0.77 + ref.y * 0.07, 0.12);
    float left = band(ref.x + 0.8 - ref.y * 0.08, 0.25);
    float thin = band(ref.x * 0.78 - ref.y * 0.62 - 0.62 * cos(t), 0.092);
    return vec3(0.055, 0.067, 0.095)
        + vec3(1.18, 1.04, 0.88) * upper
        + vec3(0.84, 0.91, 1.0) * (right + left)
        + vec3(1.0, 0.96, 0.93) * thin * 0.55;
}

vec4 trace(vec2 xy)
{
    float t = ub.phase;
    mat2 yaw = spin(0.245 * sin(t + 0.56) + 0.045);
    mat2 pitch = spin(0.16 * cos(t - 0.74) + 0.074);
    mat2 roll = spin(0.063 * sin(t - 0.8) + 0.060);
    vec3 cameraRay = normalize(vec3(xy, -76.0));
    vec3 rd = cameraRay;
    vec3 p = vec3(xy, 0.0) - rd * 7.0;
    p.xy = roll * p.xy;
    rd.xy = roll * rd.xy;
    p.xz = yaw * p.xz;
    rd.xz = yaw * rd.xz;
    p.yz = pitch * p.yz;
    rd.yz = pitch * rd.yz;

    vec3 middle = p - rd * p.z / rd.z;
    float silhouette = contour(middle.xy);
    if (silhouette > 2.1) return vec4(0.0);
    float shade = 0.068 * (1.0 - smoothstep(-0.11, 1.0, contour(middle.xy - vec2(.06, .29))));
    float aa = max(.009, ub.pixelWidth * .6);
    float d = 100.0;
    // Sphere-trace the actual extrusion. Straight edges and side faces retain
    // their thickness and parallax throughout the rotation.
    for (int i = 0; i < 27; ++i) {
        d = distanceToGlass(p);
        if (d < aa * 0.12 || p.z < -thickness - aa) break;
        p += rd * d;
    }
    float coverage = 1.0 - smoothstep(aa * .13, aa * .8, d);
    if (coverage <= 0.0 || p.z < -thickness - aa) {
        return vec4(0.0, 0.0, 0.0, shade);
    }
    vec3 n = normalOf(p);
    vec3 internal = refract(rd, n, 1.0 / ior);
    vec3 exitPoint = p + internal * 0.046;
    float pathLength = .046;
    for (int i = 0; i < 8; ++i) {
        float stepSize = -distanceToGlass(exitPoint);
        if (stepSize < .003) break;
        exitPoint += internal * stepSize;
        pathLength += stepSize;
    }
    vec3 backNormal = normalOf(exitPoint);
    vec3 leave = refract(internal, -backNormal, ior);
    bool bounce = dot(leave, leave) < 0.01;
    if (bounce) {
        // Trace one real internal reflection. In particular, a ray that hit
        // a cut side enters the image again through the back of the sign.
        vec3 reflectedRay = reflect(internal, backNormal);
        vec3 q = exitPoint + reflectedRay * .035;
        for (int i = 0; i < 7; ++i) {
            float stepSize = -distanceToGlass(q);
            if (stepSize < .004) break;
            q += reflectedRay * stepSize;
        }
        vec3 transmitted = refract(reflectedRay, -normalOf(q), ior);
        leave = dot(transmitted, transmitted) < .01 ? reflectedRay : transmitted;
    }
    vec3 mirror = reflect(rd, n);
    leave.yz = leave.yz * pitch;
    leave.xz = leave.xz * yaw;
    leave.xy = leave.xy * roll;
    mirror.yz = mirror.yz * pitch;
    mirror.xz = mirror.xz * yaw;
    mirror.xy = mirror.xy * roll;

    float edge = 1.0 - abs(n.z);
    float inner = 1.0 - abs(backNormal.z);
    float polish = smoothstep(.032, .48, max(edge, inner));
    float sweep = (xy.x * .82 + xy.y * .57) - 13.7 * sin(t - .24);
    float nearCard = band(sweep, 5.3);
    float farCard = band(xy.x * .36 - xy.y + 8.6 * cos(t + .2), 3.8);

    // Flat facets transmit the scene at almost the original scale. At the
    // polished shoulder the change of angle refracts a much wider view.
    vec2 delta = (leave.xy - cameraRay.xy) * mix(6.5, 12.0, polish)
               + (internal.xy - rd.xy) * pathLength * .7;
    delta += xy * vec2(.09, .14) + vec2(.56 * sin(t), .78 * cos(t - .6));
    vec3 transmitted = backdropAt(xy + delta);
    if (polish > .025) {
        transmitted.r = backdropAt(xy + delta * (1.0 - polish * .035)).r;
        transmitted.b = backdropAt(xy + delta * (1.0 + polish * .048)).b;
    }
    float fresnel = pow(1.0 - clamp(dot(-rd, n), 0.0, 1.0), 5.0);
    float reflectivity = .046 + .31 * edge + .22 * inner + .36 * fresnel + (bounce ? .17 : .0);
    vec3 reflected = studio(mirror, t);
    reflected = mix(reflected, backdropAt(xy + 22.0 * mirror.xy), .21);
    reflected += vec3(.6, .69, .78) * band(mirror.x + .60 * mirror.y + .32 * sin(t), .41);
    reflected *= mix(1.0, .66 + .34 * nearCard, polish);
    vec3 prism = mix(transmitted, reflected, min(.93, reflectivity));
    // A broad softbox on the nine planar cuts, with no opaque colour coat.
    float table = 1.0 - polish;
    prism += table * (vec3(.90,.96,1.0) * (.023 + .041 * nearCard + .023 * band(sweep, .83))
        + vec3(.87,.95,1.0) * dot(n.xy, vec2(-.048, .17)));

    // Front and back shoulders are seen at different positions through
    // glass. The silver core and the chromatic fringe follow those two rays.
    float front = -contour(p.xy);
    float back = -contour(exitPoint.xy);
    float hot = max(nearCard, farCard * .92);
    float light = clamp(dot(n, normalize(vec3(-.25, -.78, .60))), 0.0, 1.0);
    float ridge = band(front - .11, .129);
    float lip = band(front - bevel, .076);
    float heel = band(back - .18, .133);
    float luminance = dot(transmitted, vec3(.2126, .7152, .0722));
    float contrast = 1.22 - .57 * luminance;
    float silver = ridge * (.16 + .26 * light) + .16 * lip + .24 * heel;
    prism += vec3(.91,.97,1.0) * contrast * (silver * (.84 + .53 * hot) + polish * (.025 + .1 * nearCard));

    // Dispersion stays inside a fraction of the bevel and appears only as
    // one of the studio highlights passes over a cut.
    float travel = .068 * sin(.27 * xy.x + .208 * xy.y + t);
    vec3 wavelength = vec3(-.078, 0.0, .095);
    vec3 rainbow = 1.0 - smoothstep(vec3(.006), vec3(.134), abs(vec3(front - .175 + travel) + wavelength));
    vec3 reflectedArc = 1.0 - smoothstep(vec3(0), vec3(.124), abs(vec3(back - .18) - wavelength));
    float sparkle = max(band(sweep, 2.46), band(xy.x * .91 - xy.y * .57 + 8.6 * cos(t + .2), 2.22));
    prism += (rainbow * .34 + reflectedArc * .25) * sparkle;
    float alpha = coverage + (1.0 - coverage) * shade;
    // Soft shoulder avoids clipping a whole polished edge to pure white.
    prism = min(prism, vec3(.73)) + .268 * (1.0 - exp(-max(prism - .73, vec3(0)) / .268));
    return vec4(clamp(prism, 0.0, 1.0) * coverage, alpha);
}

void main()
{
    vec2 xy = (qt_TexCoord0 - 0.5) * 29.0;
    // Rotated-grid coverage also filters the narrow specular highlights.
    vec2 s = vec2(.375, .125) * ub.pixelWidth;
    vec2 r = vec2(-s.y, s.x);
    fragColor = (trace(xy + s) + trace(xy - s) + trace(xy + r) + trace(xy - r)) * (.25 * ub.qt_Opacity);
    float y = dot(fragColor.rgb, vec3(.2126, .7152, .0722));
    fragColor.rgb = clamp(mix(vec3(y), fragColor.rgb, ub.saturation), vec3(0.), vec3(fragColor.a));
}
