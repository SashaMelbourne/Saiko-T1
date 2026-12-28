#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Build an optional CachyOS two-step resource directory. No boot changes.
set -euo pipefail
case ${LC_ALL:-${LC_MESSAGES:-${LANG:-C}}} in
  ru|ru[_@.-]*) readonly russian=1 ;;
  *) readonly russian=0 ;;
esac
export LC_ALL=C
readonly here="$(cd -- "$(dirname -- "$0")" && pwd -P)"
readonly shader="$here/../surfaces/glass/contents/ui/crystal.frag"
readonly stock=/usr/share/plymouth/themes/cachyos-bootanimation
readonly theme="$stock/cachyos-bootanimation.plymouth"
readonly plugin=/usr/lib/plymouth/two-step.so
readonly resources=(bullet.png capslock.png entry.png keyboard.png keymap-render.png lock.png)

fail() {
    if ((russian)); then printf '%s\n' "$2" >&2; else printf '%s\n' "$1" >&2; fi
    exit 1
}
[[ "$EUID" != 0 ]] || fail 'Run as a regular user.' "Запустите от имени обычного пользователя."
case "$#" in
  0) mode=export ;;
  2) [[ "$1" == --verify && -d "$2" ]] || fail 'Expected --verify DIRECTORY' "Ожидается --verify КАТАЛОГ"
     mode=verify ;;
  *) fail 'Usage: export.sh [--verify DIRECTORY]' "Использование: export.sh [--verify КАТАЛОГ]" ;;
esac
[[ -r "$theme" && -r "$plugin" ]] && grep -qx 'ModuleName=two-step' "$theme" ||
    fail 'Expected the installed cachyos-bootanimation two-step theme and renderer.' "Нужны установленная тема cachyos-bootanimation и модуль two-step."
for name in "${resources[@]}"; do
    [[ -s "$stock/$name" ]] || fail "Missing stock resource: $name" "Отсутствует штатный ресурс: $name"
done
pkg-config --exists Qt6Gui epoxy ply-splash-graphics || fail 'Missing Qt6Gui, epoxy or ply-splash-graphics development files.' "Не хватает файлов разработки Qt6Gui, epoxy или ply-splash-graphics."
cache="${XDG_CACHE_HOME:-$HOME/.cache}"
[[ "$cache" == /* ]] || fail 'The cache directory must be absolute.' "Укажите абсолютный путь к каталогу кэша."
mkdir -p -- "$cache"
work="$(mktemp -d "$cache/saikot1-plymouth.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
export TMPDIR="$work"
if [[ "$mode" == export ]]; then
    out="$work/saikot1"
    mkdir "$out"
    for name in "${resources[@]}"; do cp -- "$stock/$name" "$out/$name"; done
else
    out="$(cd -- "$2" && pwd -P)"
fi

# Keep all input, update, message, keyboard and prompt handling from the
# local theme. Only branding and the neutral background colours change.
sed -e 's|^Name=.*|Name=Saiko T1|' \
    -e 's|^Description=.*|Description=Saiko T1 for CachyOS|' \
    -e 's|^ImageDir=.*|ImageDir=/usr/share/plymouth/themes/saikot1|' \
    -e 's|^BackgroundStartColor=.*|BackgroundStartColor=0x202020|' \
    -e 's|^BackgroundEndColor=.*|BackgroundEndColor=0x101010|' \
    "$theme" > "$work/expected"
grep -qx 'ImageDir=/usr/share/plymouth/themes/saikot1' "$work/expected" || fail 'Unexpected image path in the local theme.' "Неверный путь к изображениям в локальной теме."
if [[ "$mode" == export ]]; then cp "$work/expected" "$out/saikot1.plymouth"; fi
cmp "$work/expected" "$out/saikot1.plymouth"
for name in "${resources[@]}"; do cmp "$stock/$name" "$out/$name"; done

# Use Mesa's headless software renderer, with no display or desktop session.
export EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe
export MESA_SHADER_CACHE_DISABLE=true
unset WAYLAND_DISPLAY DISPLAY
read -r -a flags <<< "$(pkg-config --cflags --libs Qt6Gui epoxy ply-splash-graphics)"
c++ -DSAIKOT1_RUSSIAN="$russian" -std=c++17 -O2 -fPIC -DQT_NO_KEYWORDS -x c++ - -o "$work/render" "${flags[@]}" -ldl <<'CPP'
#include <epoxy/egl.h>
#include <epoxy/gl.h>
#include <QDir>
#include <QFile>
#include <QImage>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
extern "C" {
#include <ply-boot-splash-plugin.h>
#include <ply-throbber.h>
}

static constexpr int size = 300, raster = size*2, frames = 60;
static void check(bool ok, const char *english, const char *russian = nullptr) {
    const char *why = SAIKOT1_RUSSIAN && russian ? russian : english;
    if (!ok) { fprintf(stderr, "%s\n", why); exit(1); }
}
static QString name(int i) {
    return QStringLiteral("throbber-%1.png").arg(i, 2, 10, QLatin1Char('0'));
}
static GLuint compile(GLenum type, const char *text) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        check(false, log);
    }
    return shader;
}

// Neutral softboxes for the reflections only. The transparent frame never
// contains the user's wallpaper, a screenshot or a full-screen background.
static QImage studio() {
    QImage image(512, 512, QImage::Format_RGBA8888);
    for (int j=0; j<512; ++j) {
        for (int i=0; i<512; ++i) {
            double x=(i+.5)/512.-.5, y=(j+.5)/512.-.5;
            auto soft = [](double d) { return exp(-d*d); };
            double key = soft((.73*x+.56*y+.115)/.077);
            double fill = soft((.46*x-.85*y-.115)/.14);
            double rim = soft((.76*x+.50*y-.18)/.027);
            int c = qBound(0, qRound(31 - 17*y + 128*key + 54*fill + 130*rim), 255);
            image.setPixelColor(i,j,QColor(c,c,c));
        }
    }
    return image;
}

static void render(const QDir &out, const QString &path) {
    const EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    check(eglInitialize(display,nullptr,nullptr), "Mesa EGL unavailable", "Mesa EGL недоступен");
    check(eglBindAPI(EGL_OPENGL_API), "OpenGL unavailable", "OpenGL недоступен");
    const EGLint options[] = { EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_BIT,
        EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE };
    EGLConfig cfg;
    EGLint found;
    check(eglChooseConfig(display,options,&cfg,1,&found) && found, "No RGBA8 EGL config", "Отсутствует конфигурация EGL RGBA8");
    const EGLint attrs[] = { EGL_CONTEXT_MAJOR_VERSION,4,EGL_CONTEXT_MINOR_VERSION,4,
        EGL_CONTEXT_OPENGL_PROFILE_MASK,EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,EGL_NONE };
    auto ctx = eglCreateContext(display,cfg,EGL_NO_CONTEXT,attrs);
    const EGLint dims[] = { EGL_WIDTH,raster,EGL_HEIGHT,raster,EGL_NONE };
    auto surface = eglCreatePbufferSurface(display,cfg,dims);
    check(ctx && surface && eglMakeCurrent(display,surface,surface,ctx), "Need Mesa OpenGL 4.4 core", "Нужен Mesa OpenGL 4.4 core");
    QFile source(path);
    check(source.open(QIODevice::ReadOnly), "Missing crystal.frag", "Отсутствует crystal.frag");
    auto frag = source.readAll();
    const char *vertex = R"GLSL(#version 440
layout(location=0) out vec2 qt_TexCoord0;
void main() {
    qt_TexCoord0=vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position=vec4(qt_TexCoord0*2.0-1.0,0.0,1.0);
}
)GLSL";
    GLuint program=glCreateProgram();
    glAttachShader(program,compile(GL_VERTEX_SHADER,vertex));
    glAttachShader(program,compile(GL_FRAGMENT_SHADER,frag.constData()));
    glLinkProgram(program);
    GLint linked=0;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    check(linked, "Unable to link crystal shader", "Не удалось скомпоновать шейдер crystal");
    glUseProgram(program);
    GLuint vao,ubo,backdrop;
    glGenVertexArrays(1,&vao); glBindVertexArray(vao);
    glGenBuffers(1,&ubo); glBindBufferBase(GL_UNIFORM_BUFFER,0,ubo);
    glGenTextures(1,&backdrop); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,backdrop);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    auto illumination = studio();
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,512,512,0,GL_RGBA,GL_UNSIGNED_BYTE,illumination.constBits());
    glDisable(GL_DITHER);
    glViewport(0,0,raster,raster);

    // std140 layout from crystal.frag. The texture and readback use the same
    // top-left convention as Qt Quick, so neither the C nor the dots flip.
    std::array<float,28> u{};
    GLint bytes=0;
    glGetActiveUniformBlockiv(program,0,GL_UNIFORM_BLOCK_DATA_SIZE,&bytes);
    check(bytes==sizeof(u), "Unexpected crystal.frag uniform block", "Неизвестный блок uniform в crystal.frag");
    u[0]=u[5]=u[10]=u[15]=u[16]=1.f;
    u[18]=29.f/raster; u[19]=size;
    u[22]=u[23]=u[26]=u[27]=size*1.6f;
    u[24]=u[25]=u[22]/2;
    QImage image(raster,raster,QImage::Format_RGBA8888_Premultiplied);
    for (int i=0; i<frames; ++i) {
        // The local throbber runs for two seconds. Use a short arc of the
        // desktop movement and shift the softboxes in quadrature to close it.
        const double t=6.28318530718*i/frames;
        u[17]=float(3.12 + .48*sin(t));
        u[24]=u[22]/2 + float(.06*size*cos(t));
        glBufferData(GL_UNIFORM_BUFFER,sizeof(u),u.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,3);
        glReadPixels(0,0,raster,raster,GL_RGBA,GL_UNSIGNED_BYTE,image.bits());
        check(glGetError()==GL_NO_ERROR,"Failed to render frame", "Не удалось отрисовать кадр");
        auto frame=image.scaled(size,size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        check(frame.convertToFormat(QImage::Format_RGBA8888).save(out.filePath(name(i))),"Could not write frame", "Не удалось сохранить кадр");
    }
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroySurface(display,surface);
    eglDestroyContext(display,ctx);
    eglTerminate(display);
}

static void verify(const QDir &out, const char *pluginPath) {
    auto images = out.entryList({"throbber-*.png"},QDir::Files,QDir::Name);
    check(images.size()==frames,"Expected 60 frames", "Требуется 60 кадров");
    QImage previous;
    for (int i=0; i<frames; ++i) {
        check(images.at(i)==name(i), "Invalid frame sequence", "Неверная последовательность кадров");
        QImage current(out.filePath(name(i)));
        check(current.size()==QSize(size,size) && current.hasAlphaChannel(),"Expected 300x300 RGBA", "Требуется формат RGBA 300 × 300");
        int opaque=0;
        for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
            const int a=qAlpha(current.pixel(x,y));
            if (a>220) ++opaque;
            if (x==0 || x==size-1 || y==0 || y==size-1) check(a==0,"Cropped frame", "Обрезанный кадр");
        }
        check(opaque>3000 && opaque<60000 && current!=previous,"Blank or repeated frame", "Пустой или повторяющийся кадр");
        previous=current;
    }
    auto dir=out.absolutePath().toUtf8();
    auto throbber=ply_throbber_new(dir.constData(),"throbber-");
    check(throbber && ply_throbber_load(throbber),"Plymouth cannot load frames", "Plymouth не удалось загрузить кадры");
    check(ply_throbber_get_width(throbber)==size && ply_throbber_get_height(throbber)==size,
          "Unexpected Plymouth frame size", "Неожиданный размер кадра Plymouth");
    ply_throbber_free(throbber);
    auto module=dlopen(pluginPath,RTLD_NOW|RTLD_LOCAL);
    check(module,"Cannot load the installed two-step plugin", "Не удалось загрузить установленный модуль two-step");
    auto entry=reinterpret_cast<ply_boot_splash_plugin_interface_t *(*)()>(
        dlsym(module,"ply_boot_splash_plugin_get_interface"));
    auto api=entry ? entry() : nullptr;
    check(api && api->display_password && api->display_message,"Missing password or message handlers", "Не хватает обработчиков паролей или сообщений");
    auto config=out.filePath("saikot1.plymouth").toUtf8();
    auto keyFile=ply_key_file_new(config.constData());
    check(keyFile && ply_key_file_load(keyFile),"Plymouth cannot load theme file", "Plymouth не удалось загрузить файл темы");
    auto plugin=api->create_plugin(keyFile);
    check(plugin,"Plymouth cannot create theme", "Plymouth не удалось создать тему");
    api->destroy_plugin(plugin);
    ply_key_file_free(keyFile);
    dlclose(module);
}

int main(int argc, char **argv) {
    check(argc==5,"Invalid arguments", "Неверные параметры");
    const QDir out(QString::fromLocal8Bit(argv[1]));
    if (QByteArray(argv[2])=="export") render(out,QString::fromLocal8Bit(argv[3]));
    verify(out,argv[4]);
}
CPP
"$work/render" "$out" "$mode" "$shader" "$plugin"
if [[ "$mode" == export ]]; then
    rm -f "$work/render" "$work/expected"
    trap - EXIT
fi
printf '%s\n' "$out"
