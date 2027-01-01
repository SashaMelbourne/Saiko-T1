// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <KConfigGroup>
#include <KConfigWatcher>
#include <KSharedConfig>
#include <QElapsedTimer>
#include <QTimer>
#include <QJsonArray>

namespace KWin {

// The only data leaving the shader are ink choices. Sample the already
// blurred scene before compositing Plasma (no client pixels or feedback).
static constexpr auto dockInkFragment = R"GLSL(
uniform sampler2D scene;
uniform vec4 bounds;
uniform vec2 stepUV;
uniform float gain;
uniform float exponent;
in vec2 uv;
out vec4 color;
void main() {
    vec2 center = bounds.xy + uv * bounds.zw;
    vec4 sum = vec4(0.);
    for (int j=-1; j<=1; ++j)
        for (int i=-1; i<=1; ++i)
            sum += texture(scene, center + vec2(i,j) * stepUV);
    vec3 rgb = clamp(sum.rgb * gain / max(.001, sum.a), 0., 1.);
    float y = dot(pow(rgb,vec3(exponent)),vec3(.2126,.7152,.0722));
    // Three thresholds let the receiver apply hysteresis even after a
    // resize. An uncovered cell always keeps the normal icon.
    color = vec4(y < .17 ? 1. : 0., y < .215 ? 1. : 0., y < .26 ? 1. : 0., sum.a > 4. ? 1. : 0.);
}
)GLSL";

// One tiny asynchronous transfer per changed dock. Never wait for the GPU
// in the paint chain. Stop scheduling work as soon as the scene is still.
class DockInkProbe final : public QObject
{
    std::unique_ptr<GLTexture> tex;
    std::unique_ptr<GLFramebuffer> fbo;
    GLuint buffer = 0;
    GLsync fence = nullptr;
    QElapsedTimer clock;
    QTimer retry, poll;
    QRect frame;
    QSize grid;
    QByteArray previous;
    std::function<void(const QJsonArray &)> publish;
    void finish()
    {
        if (!effects->makeOpenGLContextCurrent()) {
            poll.start(100);
            return;
        }
        const auto done = qScopeGuard([] { effects->doneOpenGLContextCurrent(); });
        const auto status = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
        if (status == GL_TIMEOUT_EXPIRED) {
            poll.start(8);
            return;
        }
        glDeleteSync(fence);
        fence = nullptr;
        if (status == GL_WAIT_FAILED || effects->isScreenLocked()) return;
        GLint before = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &before);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
        const int count = grid.width()*grid.height();
        const auto pixels = static_cast<const GLubyte *>(glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, count*4, GL_MAP_READ_BIT));
        QByteArray next(count,'0');
        if (pixels) {
            for (int i = 0; i < count; ++i) {
                const auto p = pixels + i*4;
                const int threshold = previous.size() == count ? (previous[i]=='1' ? 2 : 0) : 1;
                if (p[3] && p[threshold]) next[i] = '1';
            }
            if (!glUnmapBuffer(GL_PIXEL_PACK_BUFFER)) next.clear();
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, before);
        if (pixels && !next.isEmpty() && previous != next) {
            previous = next;
            publish({frame.x(), frame.y(), frame.width(), frame.height(),
                     grid.width(), QString::fromLatin1(next)});
        }
    }
public:
    DockInkProbe(EffectWindow *window, std::function<void(const QJsonArray &)> send)
        : publish(std::move(send))
    {
        retry.setSingleShot(true);
        poll.setSingleShot(true);
        connect(&poll,&QTimer::timeout,this,&DockInkProbe::finish);
        connect(&retry,&QTimer::timeout,window,[window] {
            if (!window->isDeleted() && window->isVisible()) effects->addRepaint(window->frameGeometry());
        });
    }
    ~DockInkProbe() override
    {
        if (fence) glDeleteSync(fence);
        if (buffer) glDeleteBuffers(1, &buffer);
    }
    void sample(GLShader *shader, GLTexture *input, const QRect &box, const QVector4D &uv,
                float white, float density, float exponent, bool side)
    {
        if (fence || (clock.isValid() && clock.elapsed() < 65)) {
            if (!retry.isActive()) retry.start(std::max(12, 72 - int(clock.elapsed())));
            return;
        }
        retry.stop();
        clock.start();
        if (frame != box) {
            frame = box;
            previous.clear();
        }
        grid = side ? QSize(3,std::clamp(frame.height()/14,1,256))
                    : QSize(std::clamp(frame.width()/14,1,256),1);
        if (!tex || tex->size() != grid) {
            fbo.reset();
            tex = GLTexture::allocate(GL_RGBA8,grid);
            if (!tex) return;
            fbo = std::make_unique<GLFramebuffer>(tex.get());
        }
        if (!fbo->valid()) return;
        auto *vbo = GLVertexBuffer::streamingBuffer();
        vbo->reset();
        vbo->setAttribLayout(std::span(GLVertexBuffer::GLVertex2DLayout), sizeof(GLVertex2D));
        auto vertices = vbo->map<GLVertex2D>(4);
        if (!vertices) return;
        for (int i=0; i<4; ++i) (*vertices)[i] = {QVector2D(i%2,i/2), {}};
        vbo->unmap();
        GLFramebuffer::pushFramebuffer(fbo.get());
        auto *manager = ShaderManager::instance();
        manager->pushShader(shader);
        shader->setUniform("scene",0);
        shader->setUniform("exponent", exponent);
        shader->setUniform("bounds",uv);
        shader->setUniform("gain",.943f / (white * (1.f+.09f*std::max(0.f,density-.8f))));
        shader->setUniform("stepUV",QVector2D(uv.z()*9/frame.width(),uv.w()*9/frame.height()));
        const bool scissor = glIsEnabled(GL_SCISSOR_TEST);
        const bool blend = glIsEnabled(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        input->bind();
        vbo->bindArrays();
        vbo->draw(GL_TRIANGLE_STRIP,0,4);
        vbo->unbindArrays();
        input->unbind();
        if (scissor) glEnable(GL_SCISSOR_TEST);
        if (blend) glEnable(GL_BLEND);
        manager->popShader();
        if (!buffer) glGenBuffers(1,&buffer);
        GLint before = 0, row = 0, alignment = 0, skipX = 0, skipY = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&before);
        glGetIntegerv(GL_PACK_ROW_LENGTH,&row);
        glGetIntegerv(GL_PACK_ALIGNMENT,&alignment);
        glGetIntegerv(GL_PACK_SKIP_PIXELS,&skipX);
        glGetIntegerv(GL_PACK_SKIP_ROWS,&skipY);
        glPixelStorei(GL_PACK_SKIP_PIXELS,0);
        glPixelStorei(GL_PACK_SKIP_ROWS,0);
        glPixelStorei(GL_PACK_ROW_LENGTH,0);
        glPixelStorei(GL_PACK_ALIGNMENT,4);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER,grid.width()*grid.height()*4,nullptr,GL_STREAM_READ);
        glReadPixels(0,0,grid.width(),grid.height(),GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,before);
        glPixelStorei(GL_PACK_ROW_LENGTH,row);
        glPixelStorei(GL_PACK_ALIGNMENT,alignment);
        glPixelStorei(GL_PACK_SKIP_PIXELS,skipX);
        glPixelStorei(GL_PACK_SKIP_ROWS,skipY);
        fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
        GLFramebuffer::popFramebuffer();
        if (fence) poll.start(8);
    }
};
}
