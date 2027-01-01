// SPDX-License-Identifier: GPL-2.0-or-later
#version 440
layout(location = 0) in vec4 position;
layout(location = 1) in vec2 eraseAmount;
layout(location = 0) out vec2 amount;
layout(std140, binding = 0) uniform Block { mat4 matrix; };
void main() {
    gl_Position = matrix * position;
    amount = eraseAmount;
}
