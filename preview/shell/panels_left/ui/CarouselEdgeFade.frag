// SPDX-License-Identifier: GPL-2.0-or-later
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float viewportWidth;
    float leftPen;
    float rightPen;
};
layout(binding = 1) uniform sampler2D source;
void main() {
    const float d = 12.0;
    float x = qt_TexCoord0.x * viewportWidth;
    float left = smoothstep(0.0, d, leftPen);
    float right = smoothstep(0.0, d, rightPen);
    float weight = (1.0-left*(1.0-smoothstep(0.0,d,x))) *
                   (1.0-right*(1.0-smoothstep(0.0,d,viewportWidth-x)));
    // Qt Quick textures use premultiplied RGBA. Taper all components.
    fragColor = texture(source, qt_TexCoord0) * (qt_Opacity * weight);
}
