// SPDX-License-Identifier: GPL-2.0-or-later
// Render one row of uniform swatches through the production shader.
// The Python test composites the QML tint and the text afterwards.
#include "optics.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static GLuint shader(GLenum type, const char *code)
{
    const char *source[] = {"#version 300 es\nprecision highp float;\n", code};
    GLuint id = glCreateShader(type);
    glShaderSource(id, 2, source, nullptr);
    glCompileShader(id);
    GLint ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(id, sizeof log, nullptr, log);
        std::fprintf(stderr, "%s\n", log);
        std::exit(1);
    }
    return id;
}

int main(int argc, char **argv)
{
    constexpr int size = 6 * 6 * 6;
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(display, nullptr, nullptr)) return 77;
    const EGLint request[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                              EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint count;
    if (!eglChooseConfig(display, request, &config, 1, &count) || !count) return 77;
    const EGLint settings[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, settings);
    const EGLint dims[] = {EGL_WIDTH, size, EGL_HEIGHT, 1, EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display, config, dims);
    if (!eglMakeCurrent(display, surface, surface, context)) return 77;

    GLuint program = glCreateProgram();
    glAttachShader(program, shader(GL_VERTEX_SHADER, R"(
        out vec2 p;
        uniform float sampleY;
        void main() {
            vec2 uv = vec2(gl_VertexID == 1 ? 2. : 0., gl_VertexID == 2 ? 2. : 0.);
            p = vec2(32., sampleY) + uv * vec2(216. * 16., 0.);
            gl_Position = vec4(uv * 2. - 1., 0., 1.);
        })"));
    glAttachShader(program, shader(GL_FRAGMENT_SHADER, fragmentSource));
    glLinkProgram(program);
    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) return 1;
    glUseProgram(program);
    auto uniform = [&](const char *name) { return glGetUniformLocation(program, name); };
    glUniform4f(uniform("shape"), (size + 4) * 8.f, 40.f, 24.f, 7.4f);
    glUniform4f(uniform("faceBounds"), 0.f, 0.f, (size + 4) * 16.f, 80.f);
    glUniform4f(uniform("crop"), 0.f, 38.f, (size + 4) * 16.f, 4.f);
    for (auto key : {"white", "pixel", "opacity", "materialOpacity"}) glUniform1f(uniform(key), 1.f);
    // Guard texels keep the filter's clamp away from the test samples.
    using Pixel = std::array<unsigned char, 4>;
    Pixel pixels[4][size + 4]{};
    for (auto &row : pixels)
        for (int i = 0; i < size; ++i)
            row[i+2] = {static_cast<unsigned char>(i/36*51), static_cast<unsigned char>(i/6%6*51),
                        static_cast<unsigned char>(i%6*51), 255};
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size + 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    if (argc == 2 && std::strcmp(argv[1], "--window-fade") == 0) {
        // One unfiltered swatch per tap behind a uniform grey lens. The
        // unfiltered input shares texture unit zero with the colour chart.
        glUniform1i(uniform("windowFade"), 1);
        glUniform1f(uniform("pixel"), 16.f);
        glUniform1f(uniform("sampleY"), 40.f);
        glUniform4f(uniform("finish"), 1.f, .5f, 0.f, 0.f);
        float opacity, tint;
        while (std::scanf("%f%f", &opacity, &tint) == 2) {
            glUniform1f(uniform("materialOpacity"), windowBackdropWeight(opacity, tint));
            glDrawArrays(GL_TRIANGLES, 0, 3);
            Pixel row[size];
            glReadPixels(0, 0, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
            if (glGetError() || std::fwrite(row, sizeof row, 1, stdout) != 1) return 1;
        }
        return 0;
    }

    int mode, bar;
    float ink, tint, dye, plate, saturation, sampleY, reflections, travel;
    while (std::scanf("%d%d%f%f%f%f%f%f%f%f", &mode, &bar, &ink, &tint, &dye, &plate, &saturation,
                      &sampleY, &reflections, &travel) == 10) {
        glUniform1f(uniform("sampleY"), sampleY);
        glUniform1i(uniform("bannerMode"), mode);
        glUniform1i(uniform("clearLens"), bar);
        glUniform1i(uniform("barContrast"), bar);
        glUniform1f(uniform("plateInk"), ink);
        glUniform4f(uniform("finish"), tint, dye, reflections, plate);
        glUniform4f(uniform("lens"), 8.f, travel, 0.f, saturation);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        Pixel row[size];
        glReadPixels(0, 0, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
        if (glGetError() || std::fwrite(row, sizeof row, 1, stdout) != 1) return 1;
    }
}
