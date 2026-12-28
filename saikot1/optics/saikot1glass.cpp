// SPDX-License-Identifier: GPL-2.0-or-later
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glutils.h>
#include <wayland/layershell_v1.h>
#include <wayland/surface.h>
#if __has_include(<wayland/blur.h>)
#include <wayland/blur.h>
#define SAIKOT1_KWIN_LEGACY_BLUR
#endif
#include <window.h>
#include <KDecoration3/Decoration>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <QCache>
#include <QHash>
#include <QScopeGuard>
#include <QUuid>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include "optics.h"

namespace KWin
{
class SaikoT1Glass final : public Effect
{
    Q_OBJECT
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
    // Plasma 6.6 stores masks in integer surface coordinates. Keep the
    // fractional window position separate until mapping to output pixels.
    using MaskRegion = Region;
    using PaintResult = void;

    static Region surfaceMask(SurfaceInterface *surface)
    {
        auto *blur = surface->blur();
        if (!blur) return {};
        const Region region = blur->region();
        // An explicitly empty Wayland blur request covers the whole surface.
        return region.isEmpty() ? Region(Rect(QPoint(), surface->size().toSize())) : region;
    }

    static Region scaledMask(const Region &mask, qreal scale)
    {
        Region result;
        for (const Rect &rect : mask.rects()) result |= rect.scaled(scale).rounded();
        return result;
    }
#else
    using MaskRegion = RegionF;
    using PaintResult = bool;

    static RegionF surfaceMask(SurfaceInterface *surface) { return surface->blurRegion(); }
    static Region scaledMask(const auto &mask, qreal scale) { return mask.scaled(scale).rounded(); }
#endif
    struct Layer {
        std::unique_ptr<GLTexture> tex;
        std::unique_ptr<GLFramebuffer> fbo;
        bool allocate(GLenum format, QSize size)
        {
            fbo.reset();
            tex = GLTexture::allocate(format, size);
            if (!tex) return false;
            tex->setFilter(GL_LINEAR);
            tex->setWrapMode(GL_CLAMP_TO_EDGE);
            fbo = std::make_unique<GLFramebuffer>(tex.get());
            if (fbo->valid()) return true;
            fbo.reset();
            tex.reset();
            return false;
        }
    };
    struct Strip {
        Layer raw, horizontal, softened, corners;
        GLTexture *input = nullptr;
        Rect sample;
        Rect source;
        Region draw;
    };
    // Cache only the filter footprint. A small hover repaint must not sample
    // a previous frame of the controls, or another window's backdrop.
    struct Tiles {
        std::array<Strip, 3> strips;
        Region pieces;
        GLenum format;
        int stride, alignment, captureStep, cornerSize, halo;
        bool browser;
        Rect sharedFace{};
    };
    using Key = QPair<QUuid, QPoint>;
    QCache<Key, Tiles> history{32*1024*1024};
    // Only the preceding popup in this output pass can supply a clean
    // backdrop. Look it up by key because allocating the next can evict it.
    struct Popup {
        Key key;
        Rect face;
        QPoint origin;
        bool closing = false, applet = false;
    } previousPopup;
    QHash<EffectWindow *, RectF> panels;
    // Wayland may destroy a surface before KWin finishes animating it.
    // Keep only its local blur request, never a frozen copy of the scene.
    struct Mask {
        MaskRegion area;
        bool browser;
    };
    QHash<EffectWindow *, Mask> masks;
    Tiles *current = nullptr;
    float white = 1.f;
    std::unique_ptr<GLShader> program, filter;
    QVector4D lens, finish;
    bool fullWindowGlass = true, fullLens = false;
    float windowBlur = .35f, windowSaturation = 1.2f, windowRefraction = .9f, frost = 0.f;
    float density = 1.f, plateInk = 0.f, popupAlpha = 0.f;
    float kernelSigma = -1.f;
    quint64 filterPixels = 0, skippedPixels = 0;
    quint64 bannerFrames = 0, movingBannerFrames = 0;
    const QString service = QStringLiteral("org.saiko.T1");
    EffectWindow *pending = nullptr;
    bool enabled = false, failed = false;
    bool clearDock = false, clearLens = false, statusLens = false, adaptive = true;
    quint64 statusFrames = 0, dockFrames = 0;
    quint64 widgetFrames = 0, searchFrames = 0, tipFrames = 0, menuFrames = 0, windowFrames = 0;
    bool application = false, textPlate = false, banner = false;
    quint64 closingWindowFrames = 0;
    bool searchGlass = false;
    float clientAlpha = 0.f;
    QVector4D material;
    float width = 0;
    QVector4D shape;
    QMargins joined;
    bool smoothPlate = false, bottomShadow = false, widget = false;
    QSize plateSize;
    QPoint plateOffset;
    Rect box;
    int generation = 0;

    // A changed icon can damage just a few pixels of the client below it.
    // Request the whole lens before KWin collects damage, so the backdrop,
    // glass and icons come from the same frame. Never repaint from paintWindow.
    void trackPanel(EffectWindow *panel, const RectF &bounds)
    {
        if (!panels.contains(panel)) {
            connect(panel, &EffectWindow::windowDamaged, this, [this](EffectWindow *w) {
                if (isActive() && panels.contains(w)) effects->addRepaint(panels.value(w));
            });
        }
        panels.insert(panel, bounds);
    }

    void watchMovement(EffectWindow *w)
    {
        if (!w->isNormalWindow() && !w->isDialog()) return;
        connect(w, &EffectWindow::windowFrameGeometryChanged, this, [this](EffectWindow *window, const RectF &before) {
            if (panels.isEmpty() || !isActive()) return;
            const auto after = window->frameGeometry();
            for (const auto &panel : std::as_const(panels)) {
                if (panel.intersects(before) || panel.intersects(after)) effects->addRepaint(panel);
            }
        });
    }

    void request()
    {
        const auto call = QDBusMessage::createMethodCall(service, "/SaikoT1", service, "GetState");
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 2000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, ticket = ++generation](auto *reply) {
            const QDBusPendingReply<QString> state = *reply;
            if (ticket == generation && !state.isError()) configure(state.value());
            reply->deleteLater();
        });
    }

private Q_SLOTS:
    void configure(const QString &json)
    {
        ++generation;
        const auto value = QJsonDocument::fromJson(json.toUtf8()).object();
        const auto theme = value["theme"].toString();
        const bool on = (theme == "light" || theme == "dark") && value["enabled"].toBool()
            && value["opticalGlass"].toBool() && !value["fullscreenGame"].toBool();
        auto setting = [&value](const char *key, int fallback) {
            return std::clamp(value[key].toInt(fallback), 0, 100) * .01f;
        };
        const QVector4D next(setting("refraction",90), setting("glassBlur",35),
                             setting("reflections",65), theme == "light" ? 1.f : 0.f);
        const float bevel = 2.f + 15.f * setting("glassDepth",80);
        const float amount = std::clamp(value["glass"].toInt(75), 60, 140) / 75.f;
        const bool full = value["fullWindowGlass"].toBool(true);
        const bool clear = on && value["clearDock"].toBool();
        const bool guard = value["adaptiveGlass"].toBool(true);
        const float windowAmount = setting("windowBlur", value["glassBlur"].toInt(35));
        const float windowBend = setting("windowRefraction", value["refraction"].toInt(90));
        const float saturation = std::clamp(value["windowSaturation"].toInt(120), 0, 160) * .01f;
        if (enabled == on && next == material && width == bevel && density == amount && clearDock == clear && adaptive == guard
            && fullWindowGlass == full && windowBlur == windowAmount && windowSaturation == saturation
            && windowRefraction == windowBend) return;
        fullWindowGlass = full;
        clearDock = clear;
        adaptive = guard;
        windowBlur = windowAmount;
        windowRefraction = windowBend;
        windowSaturation = saturation;
        density = amount;
        const bool repaint = enabled || on;
        enabled = on;
        if (!on && !history.isEmpty() && effects->makeOpenGLContextCurrent()) {
            history.clear();
            previousPopup = {};
        }
        width = bevel;
        material = next;
        if (repaint) effects->addRepaintFull();
    }

public:
    SaikoT1Glass()
    {
        auto bus = QDBusConnection::sessionBus();
        bus.connect(service, "/SaikoT1", service, "StateChanged", this, SLOT(configure(QString)));
        auto *watch = new QDBusServiceWatcher(service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
        connect(watch, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](auto,auto,QString owner) {
            configure({});
            if (!owner.isEmpty()) request();
        });
        connect(effects, &EffectsHandler::screenLockingChanged, this, [this](bool) {
            masks.clear();
            if (effects->makeOpenGLContextCurrent()) history.clear();
        });
        for (auto *w : effects->stackingOrder()) watchMovement(w);
        connect(effects, &EffectsHandler::windowAdded, this, &SaikoT1Glass::watchMovement);
        connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *window) {
            panels.remove(window);
            masks.remove(window);
            if (history.isEmpty()) return;
            for (const auto &key : history.keys()) {
                if (key.first == window->internalId() && effects->makeOpenGLContextCurrent())
                    history.remove(key);
            }
        });
        request();
    }
    ~SaikoT1Glass() override
    {
        effects->makeOpenGLContextCurrent();
        if (enabled) effects->addRepaintFull();
    }
    // Read the final transforms from saikot1launcher (55) and
    // saikot1scale (60), then overlay native blur (20) before the client.
    int requestedEffectChainPosition() const override { return 61; }
    bool blocksDirectScanout() const override { return false; }
    bool isActive() const override
    {
        return enabled && !failed && !effects->isScreenLocked() && effects->isEffectLoaded("blur");
    }

    QString debug(const QString &parameter) const override
    {
        if (parameter == QLatin1String("material")) {
            return QStringLiteral("lens-v20 active=%1 clear=%2 top=%3 dock=%4 widgets=%5 runner=%6 tips=%7 menus=%8 windows=%9")
                .arg(isActive()).arg(clearDock).arg(statusFrames).arg(dockFrames)
                .arg(widgetFrames).arg(searchFrames).arg(tipFrames).arg(menuFrames).arg(windowFrames);
        }
        if (parameter == QLatin1String("motion")) {
            return QStringLiteral("closingWindowFrames=%1").arg(closingWindowFrames);
        }
        if (parameter == QLatin1String("banners")) {
            return QStringLiteral("dock=%1 moving=%2").arg(bannerFrames).arg(movingBannerFrames);
        }
        if (parameter == QLatin1String("filter")) {
            return QStringLiteral("filtered=%1 skipped=%2").arg(filterPixels).arg(skippedPixels);
        }
        if (parameter == QLatin1String("windows")) {
            if (!isActive()) return QStringLiteral("inactive");
            return QStringLiteral("blur=%1 refraction=%2 saturation=%3")
                .arg(qRound(100 * windowBlur)).arg(qRound(100 * windowRefraction)).arg(qRound(100 * windowSaturation));
        }
        if (parameter != QLatin1String("firefox")) return Effect::debug(parameter);
        if (!isActive()) return QStringLiteral("inactive");
        int cached = 0;
        for (const auto &key : history.keys()) {
            if (history.object(key)->browser) ++cached;
        }
        return QStringLiteral("Firefox chrome cached: %1").arg(cached);
    }

    PaintResult paintScreen(const RenderTarget &target, const RenderViewport &view, int mask,
                     const Region &damage, LogicalOutput *screen) override
    {
        previousPopup = {};
        // A popup above the dock or a swapchain repair can expose only a
        // slice of the lens without any damage from the panel itself.
        // Expand before KWin culls the underlying windows. Drawing extra
        // glass in drawWindow alone would sample stale pixels under icons.
        Region repaint = damage;
        if (!(mask & (PAINT_SCREEN_TRANSFORMED | PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS))
            && !effects->activeFullScreenEffect() && !damage.isEmpty() && !damage.contains(view.deviceRect())) {
            for (auto it = panels.cbegin(); it != panels.cend(); ++it) {
                auto *panel = it.key();
                if (!panel->isVisible() || panel->isDeleted() || panel->screen() != screen) continue;
                const Rect rect = view.mapToDeviceCoordinatesAligned(panel->frameGeometry()) & view.deviceRect();
                if (!rect.isEmpty() && damage.intersects(rect) && !damage.contains(rect)) {
                    repaint |= rect;
                }
            }
        }
        return effects->paintScreen(target, view, mask, repaint, screen);
    }

    static bool plasmaBanner(EffectWindow *w)
    {
        return (w->isNotification() || w->isCriticalNotification())
            && w->windowClass().startsWith(QStringLiteral("plasmashell "));
    }

    static bool supportedTransform(EffectWindow *w, int mask, const WindowPaintData &data)
    {
        if (!(mask & PAINT_WINDOW_TRANSFORMED) && !data.xTranslation() && !data.yTranslation()
            && data.xScale() == 1 && data.yScale() == 1) return true;
        // Only uniform panel reveals and the short forced-blur window
        // transition can be mapped to an axis-aligned glass contour.
        if (data.rotationAngle() || data.xScale() != data.yScale()
            || !(data.xScale() > 0 && data.xScale() <= 1)) return false;
        const bool shell = w->isAppletPopup() || (w->isPopupWindow()
            && w->windowClass().startsWith(QStringLiteral("plasmashell ")));
        const bool forced = w->data(WindowForceBlurRole).toBool();
        // Sliding Notifications translates the whole frame beyond its bounds.
        // Follow that translation from the first frame, as KWin blur does.
        if (forced && data.xScale() == 1 && plasmaBanner(w)) return true;
        if (shell && forced) return true;
        if (!shell && (!forced || w->isDock() || w->isMinimized()
            || !(w->isNormalWindow() || w->isDialog() || w->isPopupWindow()))) return false;
        const auto margin = w->frameGeometry().size() * (1. - data.xScale());
        return data.xTranslation() >= -1 && data.xTranslation() <= margin.width() + 1
            && data.yTranslation() >= -1 && data.yTranslation() <= margin.height() + 1;
    }

    // paintWindow wraps the drawWindow chain. Copy the original scene before
    // KWin blur, then blend the optical layer before the client is drawn.
    PaintResult paintWindow(const RenderTarget &target, const RenderViewport &view, EffectWindow *window,
                     int mask, const Region &damage, WindowPaintData &data) override
    {
        pending = nullptr;
        if (!window->isDesktop() && !window->isFullScreen() && !window->isLockScreen()
            && !effects->activeFullScreenEffect() && supportedTransform(window, mask, data)
            && target.framebuffer()) {
            if (window->isDeleted() && masks.contains(window)) {
                const auto last = masks.constFind(window);
                prepare(target, view, window, damage, last->area, last->browser, data);
            } else if (window->surface()) {
                MaskRegion area = surfaceMask(window->surface());
                const bool browser = area.isEmpty() && !window->decoration();
                if (browser) area = firefoxChrome(window);
                if (!area.isEmpty() || (window->decoration() && window->decorationHasAlpha())) {
                    if (!window->isDock()) masks.insert(window, Mask{area, browser});
                    prepare(target, view, window, damage, area, browser, data);
                } else {
                    masks.remove(window);
                }
            }
        }
        // An intervening window must remain in the next popup's backdrop.
        if (!previousPopup.face.isEmpty() && previousPopup.key.first != window->internalId()
            && view.mapToDeviceCoordinatesAligned(window->frameGeometry()).intersects(previousPopup.face)) {
            previousPopup = {};
        }
        const auto clearPending = qScopeGuard([this] { pending = nullptr; });
        return effects->paintWindow(target, view, window, mask, damage, data);
    }

    PaintResult drawWindow(const RenderTarget &target, const RenderViewport &view, EffectWindow *window,
                    int mask, const Region &damage, WindowPaintData &data) override
    {
        if (window == pending && supportedTransform(window, mask, data)) {
            pending = nullptr;
            const float alpha = std::clamp(float(data.opacity()), 0.f, 1.f);
            const bool closing = window->isDeleted();
            const bool forced = window->data(WindowForceBlurRole).toBool();
            if (application && alpha < 1.f && (closing || forced)) {
                // Use the same blend in both directions, including early reversals.
                // The client adds its own tint after this pass. Compensate for it
                // so the complete window fades with the scale animation.
                const float weight = windowBackdropWeight(alpha, clientAlpha);
                if (closing) ++closingWindowFrames;
                // A reduced capture lacks full-resolution detail. Fade over
                // KWin's own backdrop instead of upscaling it over sharp text.
                if (current->captureStep == 1)
                    shade(view, damage, window->opacity(), weight, true);
                else
                    shade(view, damage, window->opacity() * weight, 1.f);
            } else {
                // Keep a filtered backdrop under popup text until it fades.
                const bool reveal = !closing && popupAlpha > 0.f && forced;
                const float cover = closing ? std::min(1.f, alpha / .16f) : (reveal ? 1.f : alpha);
                shade(view, damage, window->opacity() * cover, (closing || reveal) ? alpha : 1.f);
            }
        }
        return effects->drawWindow(target, view, window, mask, damage, data);
    }

private:
    // The incoming popup otherwise filters the outgoing text and tint a
    // second time. Reuse just the common part of the unfiltered scene.
    void shareBackdrop(Strip &dest, const Rect &src, const QPoint &origin)
    {
        const auto *below = history.object(previousPopup.key);
        if (!below || below == current || below->format != current->format) return;
        const auto &lower = below->strips.front();
        const Rect part = src & lower.source;
        if (part.isEmpty()) return;
        const QPoint from = part.topLeft() - previousPopup.origin;
        const QPoint to = part.topLeft() - origin;
        GLFramebuffer::pushFramebuffer(lower.raw.fbo.get());
        dest.raw.tex->bind();
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0,
            to.x(), dest.raw.tex->size().height() - to.y() - part.height(),
            from.x(), lower.raw.tex->size().height() - from.y() - part.height(),
            part.width(), part.height());
        dest.raw.tex->unbind();
        GLFramebuffer::popFramebuffer();
        current->sharedFace = previousPopup.face;
    }

    // A Gaussian before refraction, using paired linear taps. Cache weights
    // while drawing a group of lenses with the same physical blur radius.
    void weights(float sigma)
    {
        if (kernelSigma == sigma) return;
        kernelSigma = sigma;
        std::array<float, 14> pairs{};
        const int count = std::clamp(int(std::ceil(sigma * 1.75f)), 1, 7);
        float sum = 1.f;
        const auto weight = [sigma](int n) {
            return std::exp(-.5f * n * n / (sigma*sigma));
        };
        for (int i = 0; i < count; ++i) {
            const int d = i * 2 + 1;
            const float a = weight(d);
            const float b = d+1 > std::ceil(3.5f*sigma) ? 0.f : weight(d+1);
            const float total = a+b;
            pairs[2*i] = d + (total > 0 ? b / total : 0);
            pairs[2*i+1] = total;
            sum += 2.f * total;
        }
        for (int i = 0; i < count; ++i) pairs[2*i+1] /= sum;
        filter->setUniform("middle", 1.f/sum);
        filter->setUniform("count", count);
        glUniform2fv(filter->uniformLocation("pairs[0]"), count, pairs.data());
    }

    bool soften(Strip &s, GLenum format, float sigma, const QSize &size, const Rect &visible,
                float outputScale, int stride)
    {
        s.input = s.raw.tex.get();
        if (sigma < .18f) {
            s.horizontal = {};
            s.softened = {};
            return true;
        }
        for (auto *layer : {&s.horizontal, &s.softened})
            if ((!layer->tex || layer->tex->size() != size) && !layer->allocate(format,size)) return false;
        auto *vbo = GLVertexBuffer::streamingBuffer();
        vbo->reset();
        vbo->setAttribLayout(std::span(GLVertexBuffer::GLVertex2DLayout), sizeof(GLVertex2D));
        auto vertices = vbo->map<GLVertex2D>(4);
        if (!vertices) return false;
        for (int i=0; i<4; ++i) (*vertices)[i] = {QVector2D(i%2,i/2), {}};
        vbo->unmap();
        auto *manager = ShaderManager::instance();
        manager->pushShader(filter.get());
        weights(sigma);
        filter->setUniform("scene",0);
        vbo->bindArrays();
        // The raw tile persists, but only the part sampled by shade() needs
        // filtering this frame. Keep the full viewport and UV grid. A ray
        // travels at most lens.y / .45, plus chromatic separation, the
        // shallow face bend and the matte footprint. Include both axes of
        // the seven paired Gaussian taps and the bilinear sampling border.
        const Rect tile(QPoint(), size);
        // A grazing reflection can sample the opposite slope even when
        // refraction is disabled. Refresh that strip on partial repaints.
        const float reach = (smoothPlate || clearLens) && finish.z() > 0.f
            ? std::min(28.f, shape.y()*1.25f) : 0.f;
        const int pad = qCeil(std::max(reach, 3.f * lens.y() + .5f * frost) * outputScale / stride) + 18;
        const Rect work = visible.scaled(1. / stride).roundedOut()
            .grownBy(QMargins(pad,pad,pad,pad)) & tile;
        const qint64 pixels = qint64(size.width()) * size.height();
        const qint64 area = qint64(work.width()) * work.height();
        const bool limit = area > 0 && 4 * area < 3 * pixels && !glIsEnabled(GL_SCISSOR_TEST);
        const int passes = s.input->size() == size ? 2 : 3;
        filterPixels += passes * (limit ? area : pixels);
        GLint previousBox[4];
        if (limit) {
            skippedPixels += passes * (pixels - area);
            glGetIntegerv(GL_SCISSOR_BOX, previousBox);
            glEnable(GL_SCISSOR_TEST);
            glScissor(work.x(), size.height() - work.bottom(), work.width(), work.height());
        }
        auto pass = [&](Layer &dst, QVector2D step) {
            GLFramebuffer::pushFramebuffer(dst.fbo.get());
            filter->setUniform("stepUV",step);
            s.input->bind();
            vbo->draw(GL_TRIANGLE_STRIP,0,4);
            GLFramebuffer::popFramebuffer();
            s.input = dst.tex.get();
        };
        // Reuse the final target for a short prefilter. Sampling a sharp
        // framebuffer directly at the reduced Gaussian stride skips texels.
        if (s.input->size() != size)
            pass(s.softened,QVector2D(.25f/size.width(),.25f/size.height()));
        pass(s.horizontal,QVector2D(1.f/size.width(),0));
        pass(s.softened,QVector2D(0,1.f/size.height()));
        if (limit) {
            glDisable(GL_SCISSOR_TEST);
            glScissor(previousBox[0], previousBox[1], previousBox[2], previousBox[3]);
        }
        vbo->unbindArrays();
        manager->popShader();
        return true;
    }

    // Replace a quantised Wayland contour only if it follows the expected
    // arc. Preserve square panels, split panes and client-defined cutouts.
    static bool matchesPlate(const Region &mask, int w, int h, float radius, const QMargins &join, bool frame, bool inset)
    {
        if (radius < 8 || mask.isEmpty() || (!frame && mask.rects().size() < 3) || mask.rects().size() > 128) return false;
        const auto distance2 = [radius](float x, float y) {
            const float dx = std::max(0.f, radius - x);
            const float dy = std::max(0.f, radius - y);
            return dx*dx + dy*dy;
        };
        const float outer = radius + 1.75f, inner = radius - (inset ? 2.25f : 1.75f);
        // KWin clips the composed window, including square client buffers.
        // Preserve holes in that buffer, e.g. terminals with their own opacity.
        if (!frame) {
            for (const Rect &r : mask.rects()) {
                if (distance2(std::min(r.left()+join.left(), w-r.right()+join.right()) + .5f,
                              std::min(r.top()+join.top(), h-r.bottom()+join.bottom()) + .5f) > outer*outer) return false;
            }
        }
        const Region gaps = Region(Rect(0,0,w,h)) - mask;
        for (const Rect &r : gaps.rects()) {
            if (distance2(std::min(r.right()+join.left(), w-r.left()+join.right()) - .5f,
                          std::min(r.bottom()+join.top(), h-r.top()+join.bottom()) - .5f) < inner*inner) return false;
        }
        return true;
    }

    static bool aboveContent(EffectWindow *panel, const RectF &bounds)
    {
        for (auto *other : effects->stackingOrder()) {
            if (other == panel) break;
            if ((other->isNormalWindow() || other->isDialog()) && other->isVisible()
                && other->opacity() > 0 && other->frameGeometry().intersects(bounds)) return true;
        }
        return false;
    }

    // GTK Firefox can paint translucent toolbars without a Wayland blur
    // request. Its opaque page is in surface coordinates, including the CSD
    // shadow. Follow the page when the tab strip moves, resizes or collapses.
    static MaskRegion firefoxChrome(EffectWindow *w)
    {
        if (!w->isWaylandClient() || !w->isNormalWindow() || w->isPopupWindow() || w->isDialog()
            || !w->window() || w->window()->isPictureInPicture()) return {};
        const auto id = w->window()->resourceClass();
        if (id != QLatin1String("firefox") && id != QLatin1String("org.mozilla.firefox")
            && id != QLatin1String("firefox-esr") && id != QLatin1String("firefox-developer-edition")
            && id != QLatin1String("firefox-nightly")) return {};
        const RectF client = w->contentsRect();
        const auto offset = w->bufferGeometry().topLeft() - w->frameGeometry().topLeft();
        auto page = RectF(w->surface()->opaque().boundingRect()).translated(offset).intersected(client);
        if (page.isEmpty()) return {};
        // Ignore small gaps left by rounded corners, and never blur the
        // bottom edge of the page. At most three rectangular strips remain.
        constexpr int margin = 14;
        if (page.left() - client.left() < margin) page.setLeft(client.left());
        if (client.right() - page.right() < margin) page.setRight(client.right());
        if (page.top() - client.top() < margin) page.setTop(client.top());
        page.setBottom(client.bottom());
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        return Region(client.rounded()) - page.rounded();
#else
        return RegionF(client) - page;
#endif
    }

    void prepare(const RenderTarget &target, const RenderViewport &view, EffectWindow *w, const Region &damage,
                 MaskRegion area, bool browser, const WindowPaintData &data)
    {
        const bool popup = w->isPopupWindow() || w->isAppletPopup() || w->isNotification() || w->isCriticalNotification()
            || w->isMenu() || w->isPopupMenu() || w->isDropdownMenu() || w->isTooltip() || w->isOnScreenDisplay() || w->isComboBox();
        if (!w->isDock() && !popup && !w->isDialog() && !w->isNormalWindow()) return;
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        const Rect client = RectF(w->contentsRect()).rounded();
#else
        const RectF client = w->contentsRect();
#endif
        if (w->decoration()) area.translate(client.topLeft());
        area = area.intersected(client);
        if (w->decoration() && w->decorationHasAlpha()) {
            const MaskRegion decoration(w->decoration()->blurRegion());
            area += decoration - client;
        }
        if (area.isEmpty()) return;
        // Bend the outer silhouette, never the seam between a title bar and
        // its client. Keep arbitrary blur masks intact.
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        const QPoint localOrigin = w->decoration() ? QPoint() : area.boundingRect().topLeft();
        const RectF bounds = w->decoration() ? RectF(w->frameGeometry())
                                             : RectF(area.boundingRect()).translated(w->pos());
        const Region logical = area.translated(-localOrigin);
#else
        area.translate(w->pos());
        const RectF bounds = w->decoration() ? w->frameGeometry() : area.boundingRect();
        const Region logical = area.translated(-bounds.topLeft()).rounded();
#endif
        const auto size = bounds.size().toSize();
        const int W = size.width(), H = size.height();
        if (W < 12 || H < 12 || W > 8192 || H > 8192) return;
        // The Saiko T1 KRunner row keeps its dock corners as the results
        // open. Check the actual mask to exclude stock KRunner and dialogs.
        constexpr float runnerRadius = 36.f;
        const bool runner = !browser && !popup && !w->decoration() && H >= 2 * runnerRadius
            && w->windowClass().startsWith(QStringLiteral("krunner "))
            && matchesPlate(logical, W, H, runnerRadius, {}, false, false);
        // A floating layer-shell bar can report Normal. Require the actual
        // shell role and a bar mask so resizing a frameless application never
        // switches it from the window controls to the panel controls.
        const float shortSide = std::min(W,H);
        const bool panel = runner || w->isDock() || (!browser && !popup && !w->decoration()
            && shortSide <= 80 && std::max(W,H) > 2 * shortSide
            && w->surface() && w->surface()->role() == LayerSurfaceV1Interface::role()
            && (matchesPlate(logical, W, H, std::min(shortSide * .5f, 18.f), {}, false, false)
                || matchesPlate(logical, W, H, std::min(shortSide * .5f, 24.f), {}, false, false)));
        // Plasma morphs the blur mask inside a fixed panel window as it
        // docks. Retain the same source texture throughout that transition.
        const bool dock = w->isDock() && !w->decoration() && std::min(W,H) <= 112;
        if (dock) trackPanel(w, w->frameGeometry());
        // Match the native Cutefish dock at its middle tint and FishUI's
        // popup/tooltip profiles at the existing Saiko T1 slider positions.
        // Neither the stock theme nor other clients need a new Wayland protocol.
        const bool light = material.w() > .5f;
        // Qt can report a generic xdg_popup. PopupGlass keeps only fully
        // covered cells, so its first row starts one past the 14 px radius.
        const auto rows = logical.rects();
        // A single-line QTipLabel can be exactly two radii high. With no
        // straight middle row the bounding box loses one cell on each side.
        const auto popupMask = [&] {
            const float r = std::min(14.f, shortSide*.5f);
            const int inset = H <= 28 ? 1 : 0;
            const int first = std::ceil(r + .5f) - inset;
            const int second = std::ceil(r - std::sqrt(2*r - 1.f) + .5f) - inset;
            return rows[0] == Rect(first,0,W-2*first,1) && rows[1].left() == second
                && rows[1].width() == W-2*second;
        };
        const bool qtMask = popup && rows.size() >= 3 && popupMask();
        const bool menu = w->isMenu() || w->isPopupMenu() || w->isDropdownMenu() || w->isComboBox();
        // QTipLabel shares PopupGlass's inset mask with menus and combo
        // lists. Only the passive tooltip has neither a grab nor focus.
        const bool tip = w->isTooltip() || (qtMask && !menu && w->window()
            && !w->window()->hasPopupGrab() && !w->window()->wantsInput());
        // Plasma uses a mix of AppletPopup, plain popup, tooltip and
        // notification roles. Qt menus and other clients own their own tint.
        widget = popup && !panel && !menu && !qtMask && !w->decoration()
            && (w->isAppletPopup() || w->windowClass().startsWith(QStringLiteral("plasmashell ")));
        const bool moving = data.xScale() != 1 || data.xTranslation() || data.yTranslation();
        if (moving && panel) return;
        const bool shellGlass = panel || widget;
        const bool frame = w->decoration() && w->window() && w->window()->borderRadius() == BorderRadius(12);
        // A normal floating dock is 48 px high. Tall top bars and short
        // docks can overlap in size, so also check the actual client mask.
        float radius = runner ? runnerRadius : panel ? (shortSide >= 48 ? 24.f : 18.f)
            : tip || menu || qtMask ? 14.f : popup ? 16.f : 12.f;
        // Plasma removes individual borders when a panel meets the screen
        // or a widget meets a panel, including two borders for the tray.
        // A full outer row/column identifies a joined edge, even on a second
        // output or during a change of scale. Extend only the optical contour
        // past those edges, leaving the capture and actual draw area intact.
        joined = {};
        if ((widget || (panel && shortSide <= 112)) && !w->decoration() && rows.size() >= 3) {
            constexpr int extend = 48;
            joined = QMargins(logical.contains(Rect(0,0,1,H)) ? extend : 0,
                              logical.contains(Rect(0,0,W,1)) ? extend : 0,
                              logical.contains(Rect(W-1,0,1,H)) ? extend : 0,
                              logical.contains(Rect(0,H-1,W,1)) ? extend : 0);
        }
        auto accepts = [&](float r) {
            return matchesPlate(logical,W,H,std::min(shortSide*.5f,r),joined,frame,menu || qtMask);
        };
        const bool rounded = frame || (!w->decoration() && ((panel && shortSide <= 112) || popup));
        // Only a banner with the dock mask uses its thin KSvg face. Native
        // jobs and other notification clients retain their original material.
        banner = widget && plasmaBanner(w) && accepts(24.f);
        if (banner) {
            radius = 24.f;
            widget = false;
        }
        const bool dockMaterial = (panel && !runner) || banner;
        smoothPlate = runner || (rounded && accepts(radius));
        if (panel && !smoothPlate && shortSide <= 112 && !w->decoration()) {
            const float other = radius == 18.f ? 24.f : 18.f;
            if (accepts(other)) {
                radius = other;
                smoothPlate = true;
            }
        }
        if (!smoothPlate) joined = {};
        bottomShadow = smoothPlate && frame && effects->isEffectLoaded("saikot1corners");
        // Share one lens across the horizontal Plasma bars on this output.
        statusLens = clearLens = false;
        if (clearDock && dock && W > H && w->windowClass().startsWith(QStringLiteral("plasmashell "))) {
            const auto bar = view.mapToDeviceCoordinatesAligned(w->frameGeometry());
            statusLens = std::abs(bar.top() - view.deviceRect().top()) <= 16 * view.scale();
            clearLens = statusLens || std::abs(bar.bottom() - view.deviceRect().bottom()) <= 16 * view.scale();
        }
        // Keep the bevel clear of text and constrain it on short tooltips.
        application = !panel && !popup;
        textPlate = runner || widget || qtMask;
        searchGlass = runner;
        const float rim = application ? width * (1.f + .5f * windowRefraction)
            : textPlate ? 2.f + (width-2.f) * (runner ? .60f : .49f)
            : dockMaterial ? 2.f + (width-2.f) * (clearLens ? .75f : .45f) : width;
        const float bevel = tip ? std::min({shortSide / 6.f, width * (4.5f/14.f), 5.f})
                                : std::min(shortSide * .5f, rim);
        const float travel = application ? 60.f * windowRefraction
                                         : material.x() * (tip ? 4.5f : 36.f) / .90f;
        shape = QVector4D(W*.5f, H*.5f, std::min(shortSide*.5f,radius), bevel);
        // All roles use the same user-controlled colour response, including
        // attached panels and text plates. Only the optical geometry differs.
        lens = QVector4D(bevel * (tip ? 9.f/8.f : 16.f/14.f), travel,
                         shellGlass || tip ? 0.f : 8.f/256.f, windowSaturation);
        const float reflections = material.z()/.65f;
        plateInk = light ? 250.f/255.f : 40.f/255.f;
        finish = shellGlass ? QVector4D((light ? 64.f : 74.f)/256.f*density, (light ? 154.f : 97.f)/256.f,
                                    reflections, (light ? .125f : .21f)*density)
                       : QVector4D(0.f,0.f,.2f*std::max(0.f,reflections-1.f),0.f);
        popupAlpha = 0.f;
        if (clearLens) {
            finish = QVector4D(0.f, 0.f, reflections * (light ? .64f : .54f), 0.f);
            lens.setY(travel * (31.f / 36.f));
            lens.setZ(3.f/256.f);
        } else if (smoothPlate) {
            // Same reflected arcs. Keep the existing neutral face above
            // text, and avoid competing with the Qt client's own outline.
            finish.setZ(reflections * (panel || banner ? .30f : application ? .27f : .12f));
            if (dockMaterial) {
                lens.setY(travel * (23.f / 36.f));
            }
        }
        if (textPlate) {
            // Keep the entire face transmissive. The client already draws
            // the neutral pigment. KRunner also supplies its own dock SVG.
            finish = QVector4D(0.f, 0.f, smoothPlate ? reflections * (runner ? .37f : .32f) : 0.f, 0.f);
            lens.setY(travel * (tip ? 1.f : runner ? .86f : widget ? .72f : .54f));
            lens.setZ(tip ? 0.f : .018f);
        }
        if (widget || qtMask) {
            // The client adds one neutral layer after the optical pass.
            // Plasma uses popups/_frame, Qt uses PopupGlass::paint.
            plateInk = (tip ? (light ? 251.f : 40.f) : (light ? 248.f : 25.f))/255.f;
            const float svgAlpha = tip ? (light ? .74f : .70f) : (light ? .76f : .75f);
            if (widget) finish.setW(svgAlpha);
            if (!w->isNotification() && !w->isCriticalNotification() && !w->isOnScreenDisplay()) {
                const float qtAlpha = tip ? (light ? 189.f : 178.f) : (light ? 199.f : 191.f);
                popupAlpha = widget ? svgAlpha : qtAlpha / 255.f;
            }
        }
        // Qt paints its own one-pixel highlight. Plasma's neutral SVG
        // needs just a faint reflection, without a second inner outline.
        if (tip) finish.setZ(widget && smoothPlate ? .16f * reflections : 0.f);
        // All extra colour is placed behind, never over, the client. A
        // decorated frame and KRunner both use the same chrome pigment.
        clientAlpha = 0.f;
        if (runner || (application && frame && !browser)) {
            plateInk = (light ? 245.f : 32.f) / 255.f;
            clientAlpha = light ? .72f : .68f;
        } else if (widget || qtMask) {
            clientAlpha = widget ? finish.w() : popupAlpha;
        }
        // The entire face and its bevel sample the same Gaussian backdrop.
        // Only application windows can opt into a matte centre. Menus,
        // tooltips and panels share the shell slider and their own travel.
        fullLens = travel > 0.f && (!application || fullWindowGlass);
        const float amount = (application ? windowBlur : material.y())/.35f;
        const float sigma = clearLens ? .22f : runner ? 2.85f : (panel || banner) ? 1.65f
            : tip ? 2.85f : widget ? 2.65f : qtMask ? 3.1f : popup ? 5.f : browser ? 4.f : 8.f;
        // Preserve wallpaper detail at normal settings. A bar over text
        // still needs the full diffusion pass, including the overlap guard.
        const float blurScale = amount * (1.f + std::max(0.f,amount-1.f)*.55f);
        float blur = sigma * blurScale;
        const int halo = shellGlass && !dock ? 8 : 0;
        if (browser) {
            if (rows.size() > 3) return;
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
            area = w->window()->borderRadius().clip(area, RectF(w->frameGeometry()).translated(-w->pos()));
#else
            area = w->window()->borderRadius().clip(area, w->frameGeometry());
#endif
            // No compositor blur pass behind this client. Diffuse text even
            // in the middle of a wide sidebar, respecting zero blur.
            blur += 7.f * std::min(amount, 1.f);
        }
        frost = application && !fullWindowGlass ? std::min(blur * 3.f, 48.f) : 0.f;
        // Scale the mask around the same window-local anchor as KWin blur.
        // Keep the backdrop cache on the output grid, at its final size, so
        // neither the wallpaper nor the sampling phase zooms with the menu.
        const qreal scale = data.xScale();
        RectF face = bounds;
        RectF capture = dock ? RectF(w->frameGeometry()) : bounds;
        if (moving) {
            face = bounds.translated(-w->pos()).scaled(scale)
                .translated(data.xTranslation(),data.yTranslation()).translated(w->pos());
            // Fractional Wayland frames can exceed their integer mask by a
            // fraction of a pixel. Only follow a real slide beyond the frame.
            if (browser || !bounds.rounded().contains(face.rounded())) capture = face;
        }
        box = Rect(face.rounded().topLeft(),face.size().toSize());
        shape *= scale;
        // Snap once, in output pixels. Fractional movement must not
        // change the dimensions or the phase of a cached background.
        const auto sourceAnchor = view.mapToDeviceCoordinates(capture).rounded().topLeft();
        const auto anchor = view.mapToDeviceCoordinates(face).rounded().topLeft();
        plateSize = (face.size() * view.scale()).toSize();
        plateOffset = anchor - view.mapToDeviceCoordinates(box).rounded().topLeft();
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        const Region localMask = area.translated(-localOrigin);
#else
        const RegionF localMask = area.translated(-bounds.topLeft());
#endif
        // Cover both sides of the true edge. The shader restores the pre-blur
        // scene where the integer mask extended past it.
        const Region contour = smoothPlate ? Region(Rect(QPoint(),plateSize))
                                           : scaledMask(localMask, view.scale() * scale);
        const Region clip = contour.translated(anchor) & damage & view.deviceRect();
        if (clip.isEmpty()) return;
        if (tip) ++tipFrames;
        else if (runner) ++searchFrames;
        else if (widget) ++widgetFrames;
        else if (qtMask || menu) ++menuFrames;
        else if (application) ++windowFrames;
        if (statusLens) ++statusFrames;
        else if (clearLens) ++dockFrames;
        if (banner) {
            ++bannerFrames;
            if (moving) ++movingBannerFrames;
        }
        // Text refracted through the opposite rim can look like a second
        // set of controls. Diffuse it before bending the background. Keep
        // the sharper wallpaper profile and respect a zero blur setting.
        const float overlapBlur = (tip || widget ? 4.f : 6.f) * std::min(amount, 1.f)
            + (clearLens ? (2.05f - sigma) * blurScale : 0.f);
        const bool diffuse = tip || (shellGlass && amount > 0 && (!joined.isNull() || aboveContent(w,bounds)));
        if (!panel && diffuse) blur += overlapBlur;
        if (!program) {
            const QByteArray header = epoxy_is_desktop_gl() ? "#version 140\n" :
                "#version 300 es\nprecision highp float;\n";
            program = ShaderManager::instance()->loadShaderFromCode(header + vertexSource, header + fragmentSource);
            filter = ShaderManager::instance()->loadShaderFromCode(header + filterVertex, header + filterFragment);
            if (!program || !filter) {
                failed = true;
                qWarning("Saiko T1 Glass: shader unavailable, keeping KWin blur");
                return;
            }
        }
        const RenderViewport sourceView(view.deviceRect(), 1., target, view.renderOffset());
        const Region changed = sourceView.mapFromDeviceCoordinatesContained(damage & view.deviceRect());
        const auto &cs = *target.colorDescription();
        const auto curve = cs.transferFunction();
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        white = curve.nitsToEncoded(cs.referenceLuminance());
        constexpr bool hlg = false;
#else
        white = curve.whiteNitsToEncoded(cs.referenceLuminance());
        const bool hlg = curve.type == TransferFunction::HLG;
#endif
        if (!std::isfinite(white) || white <= 0) return;
        const bool extended = curve.type == TransferFunction::linear || curve.type == TransferFunction::PerceptualQuantizer
            || hlg || white > 1.001;
        const GLenum format = extended ? GL_RGBA16F : GL_RGBA8;
        // Capture just the bounding box of the glass, not a terminal's
        // opaque text area. Firefox already provides disjoint strips.
        const Region pieces = browser ? scaledMask(logical, view.scale() * scale)
                              : (widget || dock || moving) ? Region(Rect(QPoint(), (capture.size() * view.scale()).toSize()))
                                       : Region(contour.boundingRect());
        if (pieces.isEmpty() || pieces.rects().size() > 3) return;
        const int extra = qRound(halo * view.scale());
        const auto expand = [extra](Rect r) { return r.grownBy(QMargins(extra,extra,extra,extra)); };

        // Keep the panel's original pixels on one grid through both blur
        // strengths. Only the two filter targets may resize on overlap.
        // Budget for the sharper (larger) pair even while a window is below.
        int stride = 1;
        int alignment = 1;
        if (panel) {
            while ((blur + overlapBlur) * view.scale() > 4.*alignment) alignment *= 2;
        }
        const auto span = [&](int n) { return (n + 2*(alignment-1)) & -alignment; };
        const auto pixels = [&] {
            double count = 0;
            for (const Rect &r : pieces.rects()) {
                const Rect src = expand(r);
                count += double(span(src.width())) * span(src.height());
            }
            return count;
        };
        const int bpp = extended ? 8 : 4;
        while (blur * view.scale() > 4.*stride || 3.*pixels()*bpp > 20*1024*1024.*stride*stride) {
            stride *= 2;
            alignment = std::max(alignment,stride);
        }

        // A 4K or HDR surface can exceed the cache even with small filter
        // targets. Reduce its source on the same grid, retaining the native
        // corner pixels for antialiasing and the decoration shadow.
        const double bytes = pixels() * bpp;
        const double filterCost = 2.*bytes / (stride*stride);
        int captureStep = 1;
        while (captureStep < stride && bytes/(captureStep*captureStep)+filterCost > history.maxCost())
            captureStep *= 2;
        const int cornerSize = smoothPlate && captureStep > 1
            ? std::min({int(std::ceil(radius*view.scale())) + 1,plateSize.width()/2,plateSize.height()/2}) : 0;
        const double cost = bytes/(captureStep*captureStep) + filterCost + 4.*cornerSize*cornerSize*bpp;
        if (cost > history.maxCost()) return;
        const Key key(w->internalId(),view.scaledRenderRect().topLeft());
        current = history.object(key);
        if (!current || current->pieces != pieces || current->format != format || current->stride != stride
            || current->alignment != alignment
            || current->captureStep != captureStep || current->cornerSize != cornerSize
            || current->halo != extra || current->browser != browser) {
            current = new Tiles{{},pieces,format,stride,alignment,captureStep,cornerSize,extra,browser};
            if (!history.insert(key, current, int(std::ceil(cost)))) return;
        }
        if (panel && diffuse) {
            stride = alignment;
            blur += overlapBlur;
        }
        for (auto &s : current->strips) s.draw = Region();
        const auto clear = [](Layer &layer) {
            GLFramebuffer::pushFramebuffer(layer.fbo.get());
            glClearColor(0,0,0,0);
            glClear(GL_COLOR_BUFFER_BIT);
            GLFramebuffer::popFramebuffer();
        };
        int slot = 0;
        for (const Rect &local : pieces.rects()) {
            auto &s = current->strips[slot++];
            const Region visible = clip & local.translated(sourceAnchor);
            if (visible.isEmpty()) continue;
            const Rect src = expand(local).translated(sourceAnchor);
            const Region fresh = changed & src;
            if (fresh.isEmpty()) continue;
            const QPoint origin(src.x() & -alignment, src.y() & -alignment);
            const QSize extent(span(src.width()), span(src.height()));
            s.sample = Rect(origin - anchor, extent);
            const bool init = !s.raw.tex;
            if (init && !s.raw.allocate(format, extent / captureStep)) continue;
            if (cornerSize && !s.corners.tex
                && !s.corners.allocate(format,QSize(2*cornerSize,2*cornerSize))) continue;
            if ((init || s.source != src) && (alignment > 1 || !fresh.contains(src))) {
                clear(s.raw);
                if (cornerSize) clear(s.corners);
            }
            for (const Rect &r : fresh.rects()) {
                const Rect dest = r.translated(-origin).scaled(1./captureStep).roundedIn();
                // Each destination texel always sees the same screen pixels,
                // even if the damage region changes between frames.
                const Rect from = dest.scaled(captureStep).rounded().translated(origin);
                if (!from.isEmpty() && !s.raw.fbo->blitFromRenderTarget(target,sourceView,from,dest)) return;
            }
            if (cornerSize) {
                for (int i=0; i<4; ++i) {
                    const QPoint offset((i&1) ? plateSize.width()-cornerSize : 0,
                                        (i&2) ? plateSize.height()-cornerSize : 0);
                    const Rect corner(anchor+offset, QSize(cornerSize,cornerSize));
                    const Region updated = fresh & corner;
                    const QPoint dest((i&1)*cornerSize, (i>>1)*cornerSize);
                    for (const Rect &part : updated.rects()) {
                        if (!s.corners.fbo->blitFromRenderTarget(target,sourceView,part,
                                                                 part.translated(dest-corner.topLeft()))) return;
                    }
                }
            }
            const bool canShare = popupAlpha > 0.f && captureStep == 1;
            const Rect faceRect(anchor, plateSize);
            const bool opening = canShare && !w->isDeleted() && w->data(WindowForceBlurRole).toBool();
            // A second click can reverse the reveal before the first popup
            // has gone. Keep sharing while both closing surfaces are drawn.
            const bool reversing = canShare && w->isDeleted() && !current->sharedFace.isEmpty();
            // A live parent menu belongs behind its submenu. Applets can
            // replace one another just before the old one gets deleted.
            const bool replacing = previousPopup.closing || (previousPopup.applet && w->isAppletPopup());
            if ((opening || reversing) && replacing && previousPopup.face.intersects(faceRect)) {
                shareBackdrop(s, src, origin);
            } else if (!opening) {
                current->sharedFace = {};
            }
            if (!soften(s, format, blur*view.scale()/stride, extent/stride,
                        visible.boundingRect().translated(-origin), view.scale(), stride)) continue;
            s.source = src;
            s.draw = visible;
            if (canShare) previousPopup = {key, faceRect, origin, w->isDeleted(), w->isAppletPopup()};
            pending = w;
        }
    }

    void shade(const RenderViewport &view, const Region &damage, float opacity, float materialOpacity,
               bool windowFade = false)
    {
        const Rect native = view.mapToDeviceCoordinates(box).rounded().translated(plateOffset);
        QMatrix4x4 projection = view.projectionMatrix();
        const QPoint origin = box.scaled(view.scale()).rounded().topLeft() + plateOffset;
        projection.translate(origin.x(),origin.y());
        auto *vbo = GLVertexBuffer::streamingBuffer();
        auto *manager = ShaderManager::instance();
        manager->pushShader(program.get());
        program->setUniform("projection", projection);
        program->setUniform("shape", shape);
        program->setUniform("joined", QVector4D(joined.left(), joined.top(), joined.right(), joined.bottom()));
        program->setUniform("lens", lens);
        program->setUniform("finish", finish);
        program->setUniform("pixel", float(1./view.scale()));
        program->setUniform("plateInk", plateInk);
        program->setUniform("popupAlpha", popupAlpha);
        program->setUniform("widgetGlass", int(widget));
        // Popovers have a dense client tint. Clear bars already reflect
        // light in litRim and must not receive this second highlight.
        const bool relief = smoothPlate && textPlate;
        program->setUniform("shoulderLight", relief ? material.x() * .70f + material.z() * .30f : 0.f);
        program->setUniform("popoverDensity", textPlate ? density : 0.f);
        program->setUniform("clientAlpha", clientAlpha);
        program->setUniform("searchGlass", int(searchGlass && adaptive));
        program->setUniform("clearLens", int(clearLens));
        program->setUniform("barContrast", int(clearLens && adaptive));
        program->setUniform("bannerMode", banner ? (adaptive ? 2 : 1) : 0);
        program->setUniform("white", white);
        program->setUniform("frost", frost);
        program->setUniform("cornerSize", current->cornerSize);
        program->setUniform("opacity", opacity);
        program->setUniform("materialOpacity", materialOpacity);
        program->setUniform("windowFade", int(windowFade));
        const Rect shared = current->sharedFace.translated(-native.topLeft());
        program->setUniform("sharedFace", QVector4D(shared.left(), shared.top(),
                                                   shared.right(), shared.bottom()) / view.scale());
        program->setUniform("scene", 0);
        program->setUniform("original", 1);
        program->setUniform("smoothPlate", int(smoothPlate));
        program->setUniform("bottomShadow", int(bottomShadow));
        if (smoothPlate) {
            program->setUniform("plateSize", QVector2D(plateSize.width(),plateSize.height()));
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        for (auto &s : current->strips) {
            const auto part = s.draw & damage;
            if (part.isEmpty()) continue;
            vbo->reset();
            vbo->setAttribLayout(std::span(GLVertexBuffer::GLVertex2DLayout), sizeof(GLVertex2D));
            const int count = 6 * part.rects().size();
            auto buffer = vbo->map<GLVertex2D>(count);
            if (!buffer) continue;
            int k = 0;
            auto emitVertex = [&](int x, int y) {
                const QVector2D pos(x,y);
                (*buffer)[k++] = {pos, pos / view.scale()};
            };
            for (const Rect &rect : part.rects()) {
                const Rect r = rect.translated(-native.topLeft());
                emitVertex(r.left(), r.top()); emitVertex(r.right(), r.top()); emitVertex(r.right(), r.bottom());
                emitVertex(r.left(), r.top()); emitVertex(r.right(), r.bottom()); emitVertex(r.left(), r.bottom());
            }
            vbo->unmap();
            const QVector4D crop(s.sample.x(),s.sample.y(),s.sample.width(),s.sample.height());
            program->setUniform("crop", crop / view.scale());
            QVector4D limits;
            if (fullLens) {
                const Rect r = s.source.translated(-native.topLeft());
                limits = QVector4D(r.left(), r.top(), r.right(), r.bottom()) / view.scale();
            }
            program->setUniform("faceBounds", limits);
            if (smoothPlate || windowFade) {
                glActiveTexture(GL_TEXTURE1);
                (current->cornerSize ? s.corners : s.raw).tex->bind();
                glActiveTexture(GL_TEXTURE0);
            }
            s.input->bind();
            vbo->bindArrays();
            vbo->draw(GL_TRIANGLES, 0, count);
            vbo->unbindArrays();
            if (smoothPlate || windowFade) {
                glActiveTexture(GL_TEXTURE1);
                (current->cornerSize ? s.corners : s.raw).tex->unbind();
                glActiveTexture(GL_TEXTURE0);
            }
        }
        glDisable(GL_BLEND);
        manager->popShader();
    }
};

KWIN_EFFECT_FACTORY_SUPPORTED(SaikoT1Glass, "saikot1glass.json",
    return effects->isOpenGLCompositing() && effects->openglContext()
        && !effects->openglContext()->isSoftwareRenderer() && effects->openglContext()->supportsBlits();)
}
#include "saikot1glass.moc"
