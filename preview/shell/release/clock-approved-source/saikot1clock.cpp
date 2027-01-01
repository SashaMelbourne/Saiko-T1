// SPDX-License-Identifier: GPL-2.0-or-later
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glutils.h>
#include <wayland/layershell_v1.h>
#include <wayland/surface.h>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QScopedValueRollback>
#include <cmath>
#include "clock_shader.h"
#include "clock_policy.h"

namespace KWin {
class SaikoClock final : public Effect {
    Q_OBJECT
    static constexpr auto plasma = "org.kde.plasmashell";
    static constexpr auto path = "/SaikoT1/ClockScene";
    static constexpr auto api = "org.saiko.T1.ClockScene1";
    struct Layout {
        uint pid = 0, id = 0, token = 0;
        int width = 0, top = 0, bottom = 0;
        QVector4D hour, minute, optics, material;
        bool operator==(const Layout &) const = default;
        RectF logical(const EffectWindow *w) const {
            auto f=w->frameGeometry();
            return RectF(f.x(),f.y()+top,width,bottom-top);
        }
        bool valid(const QJsonObject &obj) {
            width=obj["width"].toInt(); top=obj["top"].toInt(); bottom=obj["bottom"].toInt();
            auto vec=[&](const char *name,QVector4D &out,bool optional=false) {
                if (!obj[name].isArray()) return false;
                const auto a=obj[name].toArray();
                if (optional && a.isEmpty()) return true;
                if (a.size()!=4) return false;
                for (int i=0;i<4;i++) {
                    if (!a[i].isDouble() || std::abs(a[i].toDouble())>1024) return false;
                    out[i]=a[i].toDouble();
                }
                return true;
            };
            auto line=[&](const QVector4D &r) {
                return r.x()>=0 && r.y()>=0 && r.z()>2 && r.w()>6 && r.x()+r.z()<=width+1
                    && r.y()<bottom && r.y()+r.w()>top && r.w()<260;
            };
            if (width<56 || width>1024 || top<36 || bottom<=top || bottom>380
                || !vec("hour",hour) || !vec("minute",minute,true) || !vec("optics",optics)
                || !vec("material",material) || !line(hour) || material.w()<=0 || material.w()>1)
                return false;
            for (int i=0;i<4;i++) if (optics[i]<0 || optics[i]>1.001) return false;
            return minute.isNull() || (line(minute) && minute.y()>hour.y()+1);
        }
    };
    QHash<EffectWindow *,Layout> registered;
    QList<Layout> pending;
    QSet<EffectWindow *> watched;
    std::unique_ptr<GLShader> shader;
    bool failed = false;
    quint64 frames=0, commits=0, partial=0, errors=0, unsupported=0;
    quint64 slidePasses=0, slideFrames=0, slideRejected=0;
    LogicalOutput *slidePassOutput=nullptr;
    static bool isSlideActive() {
        const auto *effect=effects->activeFullScreenEffect();
        // Exact installed KWin QObject class, not arbitrary fullscreen effects.
        return effect && QByteArray(effect->metaObject()->className())=="KWin::SlideEffect";
    }
    struct Buffer {
        std::unique_ptr<GLTexture> tex;
        std::unique_ptr<GLFramebuffer> fbo;
        bool resize(QSize size) {
            if (fbo && fbo->valid() && tex->size()==size) return true;
            fbo.reset();
            tex=GLTexture::allocate(GL_RGBA8,size);
            if (!tex) return false;
            tex->setFilter(GL_LINEAR);
            tex->setWrapMode(GL_CLAMP_TO_EDGE);
            fbo=std::make_unique<GLFramebuffer>(tex.get());
            return fbo->valid();
        }
    } scene, fg;

    static bool matches(EffectWindow *w,const Layout &c) {
        return !w->isDeleted() && w->isDock() && !w->decoration() && w->surface()
            && w->pid()==qint64(c.pid) && w->surface()->id()==c.id
            && w->surface()->role()==LayerSurfaceV1Interface::role()
            && w->windowClass()==QStringLiteral("plasmashell plasmashell");
    }
    static Rect areaFor(EffectWindow *w, const Layout &c,const RenderViewport &v) {
        const auto f=w->frameGeometry();
        // A viewport can be a cropped repaint, including during recording.
        // Match the registered surface against its actual monitor. Exclude
        // unrelated foreground passes which do not contain the digit strip.
        if (!w->screen() || !w->isVisible()) return {};
        const auto output=w->screen()->geometry();
        const auto strip=c.logical(w);
        if (f.topLeft()!=QPointF(output.topLeft()) || f.height()<c.bottom
            || std::abs(f.width()-c.width)>=1 || std::abs(f.height()-output.height())>1
            || !v.renderRect().contains(strip)) return {};
        return v.mapToDeviceCoordinates(strip).rounded() & v.deviceRect();
    }
    void announce(bool value) {
        auto msg=QDBusMessage::createTargetedSignal(plasma,path,api,"State");
        msg << value;
        QDBusConnection::sessionBus().send(msg);
    }
    void resetBuffers() {
        if ((scene.tex || fg.tex) && effects->makeOpenGLContextCurrent()) {
            scene.fbo.reset();scene.tex.reset();
            fg.fbo.reset();fg.tex.reset();
        }
    }
    void repaintRegistered() {
        for (auto it=registered.cbegin();it!=registered.cend();++it) {
            if (!it.key()->isDeleted()) effects->addRepaint(it->logical(it.key()));
        }
    }
    bool bind(const Layout &c) {
        for (auto *w:effects->stackingOrder()) {
            if (!matches(w,c) || std::abs(w->frameGeometry().width()-c.width)>=1) continue;
            if (registered.value(w)!=c) {
                const auto old=registered.constFind(w);
                if (old!=registered.cend()) effects->addRepaint(old->logical(w));
                registered.insert(w,c);
                effects->addRepaint(c.logical(w));
                ++commits;
            }
            if (!watched.contains(w)) {
                watched.insert(w);
                connect(w,&EffectWindow::windowHiddenChanged,this,[this,w] {
                    if (registered.contains(w) && w->isVisible())
                        effects->addRepaint(registered.value(w).logical(w));
                    retryPending();
                });
                connect(w,&EffectWindow::windowDesktopsChanged,this,[this,w] {
                    if (registered.contains(w) && w->isVisible())
                        effects->addRepaint(registered.value(w).logical(w));
                });
            }
            auto reply=QDBusMessage::createTargetedSignal(plasma,path,api,"Bound");
            reply << c.id << c.token;
            QDBusConnection::sessionBus().send(reply);
            return true;
        }
        return false;
    }
    void retryPending() {
        if (pending.isEmpty()) return;
        SaikoClockPolicy::retryPending(pending,[this](const Layout &c){ return bind(c); });
    }
private Q_SLOTS:
    void probe() { announce(!failed); }
    void attach(uint pid, uint id, uint token, const QString &spec) {
        if (!id || !pid || !token || spec.size()>1200 || failed) return;
        Layout c;
        c.pid=pid; c.id=id; c.token=token;
        if (!c.valid(QJsonDocument::fromJson(spec.toUtf8()).object())) return;
        if (bind(c)) return;
        // Desktop switches or a surface remap can briefly remove the KWin
        // window. Keep the valid request and bind on the next lifecycle
        // signal instead of dropping the clock permanently.
        SaikoClockPolicy::rememberPending(pending,c);
    }
    void detach(uint pid,uint id,uint token) {
        SaikoClockPolicy::removePending(pending,pid,id,token);
        bool removed=false;
        for (auto it=registered.begin();it!=registered.end();) {
            if (it->pid==pid && it->id==id && it->token==token) {
                effects->addRepaint(it->logical(it.key()));
                it=registered.erase(it);
                removed=true;
            } else {
                ++it;
            }
        }
        if (removed && registered.isEmpty()) resetBuffers();
    }
public:
    SaikoClock() {
        auto bus=QDBusConnection::sessionBus();
        bus.connect(plasma,path,api,"Probe",this,SLOT(probe()));
        bus.connect(plasma,path,api,"Attach",this,SLOT(attach(uint,uint,uint,QString)));
        bus.connect(plasma,path,api,"Detach",this,SLOT(detach(uint,uint,uint)));
        auto *owner=new QDBusServiceWatcher(plasma,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(owner,&QDBusServiceWatcher::serviceOwnerChanged,this,[this] {
            registered.clear(); pending.clear(); resetBuffers(); announce(!failed);
        });
        connect(effects,&EffectsHandler::screenLockingChanged,this,[this](bool locked) {
            if (locked) resetBuffers(); else announce(!failed);
        });
        connect(effects,&EffectsHandler::windowClosed,this,[this](EffectWindow *w) {
            if (!registered.remove(w)) return;
            if (registered.isEmpty()) resetBuffers();
            // A live bridge still holds bound=true. Let it republish if KWin
            // recreates the surface window with the same wl_surface id.
            announce(!failed);
        });
        connect(effects,&EffectsHandler::windowDeleted,this,[this](EffectWindow *w) {
            watched.remove(w);
            if (!registered.remove(w)) return;
            if (registered.isEmpty()) resetBuffers();
            // If KWin deletes without a preceding close, still let a live
            // bridge republish instead of keeping bound=true forever.
            announce(!failed);
        });
        connect(effects,&EffectsHandler::windowAdded,this,[this](EffectWindow *) { retryPending(); });
        connect(effects,&EffectsHandler::stackingOrderChanged,this,[this] { retryPending(); });
        connect(effects,&EffectsHandler::desktopChanged,this,[this] {
            repaintRegistered();
            retryPending();
        });
        connect(effects,&EffectsHandler::desktopChangingCancelled,this,[this] { repaintRegistered(); });
        connect(effects,&EffectsHandler::activeFullScreenEffectChanged,this,[this] {
            // Restore glass after Slide or another full-screen effect ends
            // even if no later window damage arrives.
            if (!effects->activeFullScreenEffect()) repaintRegistered();
        });
        announce(true);
    }
    ~SaikoClock() override {
        announce(false);
        for (auto it=registered.cbegin();it!=registered.cend();++it)
            effects->addRepaint(it->logical(it.key()));
        effects->makeOpenGLContextCurrent();
    }
    int requestedEffectChainPosition() const override { return 64; }
    bool blocksDirectScanout() const override { return false; }
    bool isActive() const override {
        return SaikoClockPolicy::effectActive(!registered.isEmpty(),failed,
            effects->isScreenLocked(),effects->activeFullScreenEffect()!=nullptr && !isSlideActive());
    }
    QString debug(const QString &) const override {
        const QSize s=scene.tex ? scene.tex->size() : QSize(0,0);
        return QStringLiteral("v1 workspace-recovery bound=%1 updates=%2 frames=%3 partial=%4 errors=%5 unsupported=%6 width=%7 height=%8 slidePasses=%9 slideFrames=%10 slideRejected=%11")
            .arg(registered.size()).arg(commits).arg(frames).arg(partial).arg(errors).arg(unsupported)
            .arg(s.width()).arg(s.height()).arg(slidePasses).arg(slideFrames).arg(slideRejected);
    }
    bool paintScreen(const RenderTarget &target,const RenderViewport &view,int mask,const Region &damage,LogicalOutput *screen) override {
        // Slide paints the stationary dock after its translated desktops.
        // Never reuse a previous wallpaper frame, and reject cropped/partial
        // output passes: only a complete output is safe as fresh backdrop.
        auto *freshSlideOutput = isSlideActive() && screen
            && target.framebuffer() && damage.contains(view.deviceRect())
            && view.renderRect()==RectF(screen->geometry()) ? screen : nullptr;
        QScopedValueRollback<LogicalOutput *> pass(slidePassOutput,freshSlideOutput);
        if (freshSlideOutput) ++slidePasses;
        Region repaint=damage;
        if (target.framebuffer() && !damage.isEmpty() && !damage.contains(view.deviceRect())
             && !(mask & (PAINT_SCREEN_TRANSFORMED|PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS))
             && SaikoClockPolicy::paintWindowAllowed(effects->activeFullScreenEffect()!=nullptr)) {
            for (auto it=registered.cbegin();it!=registered.cend();++it) {
                auto *w=it.key();
                if (w->screen()!=screen || !matches(w,it.value())) continue;
                const Rect area=areaFor(w,it.value(),view);
                // Refract from neighbours only after KWin has repainted them.
                if (!area.isEmpty() && damage.intersects(area)) repaint|=area;
            }
        }
        return effects->paintScreen(target,view,mask,repaint,screen);
    }
    bool drawWindow(const RenderTarget &t,const RenderViewport &v,EffectWindow *w,int m,const Region &damage,WindowPaintData &data) override {
        const auto it=registered.constFind(w);
        const bool slide=isSlideActive();
        const bool stationarySlide=slide && !effects->isScreenLocked()
            && slidePassOutput && slidePassOutput==w->screen() && w->isOnAllDesktops()
            && w->isDock() && v.renderRect()==RectF(slidePassOutput->geometry());
        if (it!=registered.cend() && slide && !stationarySlide) ++slideRejected;
        if (it!=registered.cend() && t.framebuffer() && matches(w,it.value())
            && (SaikoClockPolicy::paintWindowAllowed(effects->activeFullScreenEffect()!=nullptr) || stationarySlide)
            && data.opacity()==1. && w->opacity()==1. && data.xScale()==1 && data.yScale()==1
            && !data.xTranslation() && !data.yTranslation() && !data.rotationAngle()) {
            const auto &c=it.value();
            const auto area=areaFor(w,c,v);
            if (!area.isEmpty() && damage.intersects(area)) {
                const auto tf=t.colorDescription()->transferFunction().type;
                const auto action=SaikoClockPolicy::classifyDamage(damage.intersects(area),damage.contains(area));
                if (tf==TransferFunction::PerceptualQuantizer || tf==TransferFunction::HLG
                    || tf==TransferFunction::linear || area.width()>2048 || area.height()>1024) ++unsupported;
                else if (action==SaikoClockPolicy::Damage::Partial) {
                    // A secondary/partial pass can lack a fresh backdrop over
                    // the full glyph strip. Keep the native clock this pass;
                    // paintScreen expands real screen damage and lifecycle
                    // signals request a fresh strip after transitions.
                    ++partial;
                } else if (action==SaikoClockPolicy::Damage::Full) {
                    if (render(t,v,w,m,area,damage,data,c)) {
                        if (slide) ++slideFrames;
                        return true;
                    }
                    ++errors;
                }
            }
        }
        return effects->drawWindow(t,v,w,m,damage,data);
    }
private:
    bool render(const RenderTarget &t,const RenderViewport &v,EffectWindow *w,int m,const Rect &area,const Region &damage,WindowPaintData &data,const Layout &cfg) {
        if (!shader) {
            const QByteArray head=epoxy_is_desktop_gl()?"#version 140\n":"#version 300 es\nprecision highp float;\n";
            shader=ShaderManager::instance()->loadShaderFromCode(head+vs,head+fs);
            if (!shader) { failed=true;announce(false);return false; }
        }
        if (!scene.resize(area.size()) || !fg.resize(area.size())) return false;
        const Rect dest(QPoint(),area.size());
        const RenderViewport raw(v.deviceRect(),1.,t,v.renderOffset());
        if (!scene.fbo->blitFromRenderTarget(t,raw,area,dest)) return false;
        const RenderTarget client(fg.fbo.get(),t.colorDescription());
        const RenderViewport local(v.mapFromDeviceCoordinates(RectF(area)),v.scale(),client,{});
        GLFramebuffer::pushFramebuffer(fg.fbo.get());
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        const bool drawn=effects->drawWindow(client,local,w,m,Region(dest),data);
        GLFramebuffer::popFramebuffer();
        if (!drawn) return false;
        // A registered window may be redrawn through KWin's full-screen
        // repair path. Restore the exact previous backdrop under its AA
        // edge rather than mixing a second time with the plain text.
        if (!effects->drawWindow(t,v,w,m,damage,data)) return false;
        auto *vb=GLVertexBuffer::streamingBuffer();
        vb->reset();
        vb->setAttribLayout(std::span(GLVertexBuffer::GLVertex2DLayout),sizeof(GLVertex2D));
        auto vertices=vb->map<GLVertex2D>(6);
        // The native panel, including ordinary digits, is already painted.
        // Consume this frame exactly once on a transient allocation failure.
        if (!vertices) { ++errors; return true; }
        int i=0;
        auto add=[&](int x,int y){QVector2D pos(x,y);(*vertices)[i++]={pos,pos/v.scale()};};
        const int width=area.width(),height=area.height();
        add(0,0);add(width,0);add(width,height);add(0,0);add(width,height);add(0,height);
        vb->unmap();
        auto *mgr=ShaderManager::instance();
        mgr->pushShader(shader.get());
        QMatrix4x4 projection=v.projectionMatrix();
        auto origin=v.renderRect().scaled(v.scale()).rounded().topLeft()+area.topLeft()-v.deviceRect().topLeft();
        projection.translate(origin.x(),origin.y());
        shader->setUniform("projection",projection);
        shader->setUniform("pixel",float(1./v.scale()));
        shader->setUniform("extent",QVector2D(width,height)/v.scale());
        const QVector4D offset(0,cfg.top,0,0);
        shader->setUniform("hour",cfg.hour-offset);
        shader->setUniform("minute",cfg.minute-offset);
        shader->setUniform("material",cfg.material);shader->setUniform("optics",cfg.optics);
        shader->setUniform("source",0);shader->setUniform("backdrop",1);
        glActiveTexture(GL_TEXTURE1);scene.tex->bind();
        glActiveTexture(GL_TEXTURE0);fg.tex->bind();
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        vb->bindArrays();vb->draw(GL_TRIANGLES,0,6);vb->unbindArrays();
        glDisable(GL_BLEND);fg.tex->unbind();
        glActiveTexture(GL_TEXTURE1);scene.tex->unbind();glActiveTexture(GL_TEXTURE0);
        mgr->popShader();
        ++frames;
        return true;
    }
};
KWIN_EFFECT_FACTORY_SUPPORTED(SaikoClock,"saikot1clock.json",
 return effects->isOpenGLCompositing() && effects->openglContext() && effects->openglContext()->supportsBlits();)
}
#include "saikot1clock.moc"
