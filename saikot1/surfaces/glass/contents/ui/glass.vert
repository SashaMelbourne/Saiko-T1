#version 440
// SPDX-License-Identifier: GPL-2.0-or-later
// Qt Quick's built-in ShaderEffect vertex stage only targets GLES 2.
// Bake this matching stage (including Qt Quick's batchable variant) for
// every glass surface. Only the standard prefix of binding 0 is needed.
layout(location = 0) in vec4 qt_Vertex;
layout(location = 1) in vec2 qt_MultiTexCoord0;
layout(location = 0) out vec2 qt_TexCoord0;
layout(std140, binding = 0) uniform qt_buf {
    mat4 qt_Matrix;
    float qt_Opacity;
} qt_ubuf;

void main() {
    qt_TexCoord0 = qt_MultiTexCoord0;
    gl_Position = qt_ubuf.qt_Matrix * qt_Vertex;
}
