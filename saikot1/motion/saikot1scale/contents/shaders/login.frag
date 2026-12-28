// SPDX-License-Identifier: GPL-2.0-or-later
#version 140
uniform sampler2D sampler;
uniform float zoom;
in vec2 texcoord0;
out vec4 fragColor;

void main()
{
    fragColor = texture(sampler, (texcoord0 - 0.5) / clamp(zoom, 1.0, 1.21) + 0.5);
}
