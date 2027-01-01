// SPDX-License-Identifier: GPL-2.0-or-later
#version 440
layout(location = 0) in vec2 amount;
layout(location = 0) out vec4 result;
void main() {
    result = vec4(amount.xxx,amount.y);
}
