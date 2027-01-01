// SPDX-License-Identifier: GPL-2.0-or-later
#include <core/rendertarget.h>
#include <core/output.h>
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
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QTimer>
#include "../kit/menu_lease.h"
#include "../kit/menu_pending.h"
#include "../kit/notification_lease.h"
#include "../kit/focus_lease.h"
#include "../kit/modal_lease.h"
#include <QColor>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "optics.h"
#include "material_registry.h"
#include "dockink.h"
#include "../kit/corners.h"

static_assert(SaikoCorners::exponent == 2.5, "Keep Spotlight's GLSL normal in sync with the kit");

namespace KWin
{
// Only the icon variant (one bit per cell) is published. No image, window
// identity, wallpaper path or sampled colour is sent to Plasma.
class DockInkState final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.saiko.T1.DockInk")
    Q_PROPERTY(QString Bands READ bands)
    QHash<EffectWindow *, QJsonArray> rows;
    const QString path = QStringLiteral("/SaikoT1/DockInk");
public:
    DockInkState()
    {
        QDBusConnection::sessionBus().registerObject(path, this, QDBusConnection::ExportAllProperties);
    }
    QString bands() const
    {
        QJsonArray array;
        for (const auto &row : rows) array.append(row);
        return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
    }
    void update(EffectWindow *window, const QJsonArray &row = {})
    {
        if (!window) {
            if (rows.isEmpty()) return;
            rows.clear();
        } else if (row.isEmpty()) {
            if (!rows.remove(window)) return;
        } else {
            rows.insert(window,row);
        }
        auto msg = QDBusMessage::createTargetedSignal("org.kde.plasmashell", path,
            "org.freedesktop.DBus.Properties", "PropertiesChanged");
        msg << QStringLiteral("org.saiko.T1.DockInk") << QVariantMap{{"Bands",bands()}} << QStringList();
        QDBusConnection::sessionBus().send(msg);
    }
};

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
        int stride, captureStep, cornerSize, halo;
        bool browser;
        Rect sharedFace{};
        float sharedStart = 0.f, revealPeak = 0.f;
        Layer foreground;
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
        float opacity = 0.f;
    } previousPopup;
    QHash<EffectWindow *, RectF> panels;
    // Wayland may destroy a surface before KWin finishes animating it.
    // Keep only its local blur request, never a frozen copy of the scene.
    struct Mask {
        MaskRegion area;
        bool browser;
        bool gtk;
        bool searchLayer;
    };
    QHash<EffectWindow *, Mask> masks;
    Tiles *current = nullptr;
    bool themeGlass = false, iconDock = false, sideIconDock = false, lightInkPass = false;
    bool popupGlass = false;
    bool spotlight = false;
    quint64 spotlightFrames = 0;
    const float spotlightRadius = SaikoCorners::radius({}, SaikoCorners::Role::Search);
    QSize spotlightSize;
    MaskRegion spotlightCovered;
    quint64 themeFrames = 0;
    float white = 1.f;
    std::unique_ptr<GLShader> program, filter;
    std::unique_ptr<GLShader> inkShader;
    DockInkState inkState;
    QHash<EffectWindow *, std::shared_ptr<DockInkProbe>> inkProbes;
    const KConfigWatcher::Ptr iconConfig = KConfigWatcher::create(KSharedConfig::openConfig("kdeglobals"));
    bool glassIcons = false;
    void resetInk()
    {
        inkState.update(nullptr);
        if (!inkProbes.isEmpty() && effects->makeOpenGLContextCurrent()) inkProbes.clear();
    }
    void readIcons()
    {
        const bool glass = iconConfig->config()->group("Icons").readEntry("Theme",QString()) == "Saiko-Liquid-Glass";
        if (glassIcons == glass) return;
        glassIcons = glass;
        resetInk();
        if (isActive()) effects->addRepaintFull();
    }
    QVector4D lens, finish;
    bool fullWindowGlass = true, fullLens = false;
    static constexpr float windowSaturation = 1.f;
    float popupBlur = .5f, windowBlur = .35f, windowRefraction = .9f, frost = 0.f;
    float density = 1.f, plateInk = 0.f;
    float kernelSigma = -1.f;
    quint64 filterPixels = 0, skippedPixels = 0;
    quint64 bannerFrames = 0, movingBannerFrames = 0;
    const QString service = QStringLiteral("org.saiko.T1");
    EffectWindow *pending = nullptr;
    bool enabled = false, failed = false;
    bool leftLayout = false;
    bool slidePanel = false;
    struct Sidebar {
        EffectWindow *column = nullptr, *tray = nullptr;
        MaskRegion dock;
        Rect pager;
        quint64 pagerFrames = 0;
    } sidebar;
    bool clearDock = false, clearLens = false, statusLens = false, adaptive = true;
    quint64 statusFrames = 0, dockFrames = 0, sideDockFrames = 0;
    quint64 widgetFrames = 0, searchFrames = 0, tipFrames = 0, menuFrames = 0, windowFrames = 0;
    bool application = false, banner = false;
    quint64 closingWindowFrames = 0, closingPopupFrames = 0;
    quint64 closingNotificationFrames = 0, closingOsdFrames = 0;
    float clientAlpha = 0.f;
    QVector4D material;
    float width = 0;
    QVector4D shape;
    QMargins joined;
    // Explicit, lifetime-bound registration from the Plasma owner, never
    // inferred from a window size. The only parameter is the compact width.
    QHash<EffectWindow *, int> catalogWidths;
    bool allowClear2 = false;
    int regularPanel = 0;
    static constexpr auto menuPath=SaikoMenuMaterial::path;
    static constexpr auto menuApi=SaikoMenuMaterial::api;
    static constexpr auto menuDigest=SaikoMenuMaterial::digest;
    SaikoMenuMaterial::LeaseBook<EffectWindow *> menuLeases;
    QHash<EffectWindow *,SaikoMenuMaterial::Binding> &menuBindings=menuLeases.rows;
    QDBusServiceWatcher *menuOwners=nullptr;
    QTimer *menuSweep=nullptr;
    QElapsedTimer menuClock;
    bool menuPolicy=SaikoMenuMaterial::defaultEnabled, managedMenu=false;
    quint64 menuRegularDraws=0,menuAccepted=0,menuRejected=0,menuExpired=0,menuDetached=0,menuOwnerGone=0,menuInvalidated=0;
    using PendingMenu=SaikoMenuMaterial::PendingMenu;
    SaikoMenuMaterial::PendingBook pendingMenus;
    quint64 menuQueued=0,menuMapped=0;
    bool menuIdentity(EffectWindow *w) const {
        return w && !w->isDeleted() && w->isWaylandClient() && w->surface() && !w->decoration()
            && w->isPopupWindow() && !w->isAppletPopup() && !w->isNotification() && !w->isCriticalNotification()
            && !w->isTooltip() && !w->isComboBox() && !w->isOnScreenDisplay()
            && w->window() && w->window()->hasPopupGrab();
    }
    void menuBound(EffectWindow *w,int mode) {
        auto it=menuBindings.find(w); if(it==menuBindings.end()||it->ack==mode)return;
        it->ack=mode;
        auto m=QDBusMessage::createTargetedSignal(it->sender,menuPath,menuApi,"Bound");
        m << it->surface << it->epoch << mode << QString::fromLatin1(menuDigest);
        QDBusConnection::sessionBus().send(m);
        if(mode) qInfo("Saiko QMenu: effective R3 mode=%d",mode);
    }
    void dropMenu(EffectWindow *w,bool repaint,bool acknowledge=true) {
        const auto i=menuBindings.constFind(w);if(i==menuBindings.constEnd())return;
        const auto owner=i->sender;
        if(acknowledge)menuBound(w,0);
        menuBindings.remove(w);
        if(menuOwners&&!menuLeases.ownerCount(owner))menuOwners->removeWatchedService(owner);
        if(repaint&&w&&!w->isDeleted())effects->addRepaint(w->frameGeometry());
    }
    void expireMenus() {
        if(!menuClock.isValid())return;
        const auto now=menuClock.elapsed();menuLeases.expireRates(now);
        pendingMenus.expire(now);
        for(auto *w:menuLeases.expired(now)){++menuExpired;dropMenu(w,true);}
        if(!menuPolicy||!isActive())resetMenuBindings();
    }
    void resetMenuBindings(bool repaint=true) {
        pendingMenus.clear();
        for(auto *w:menuBindings.keys()){++menuInvalidated;dropMenu(w,repaint);}
    }
    static constexpr auto noticeService=SaikoNotificationMaterial::service;
    static constexpr auto noticePath=SaikoNotificationMaterial::path;
    static constexpr auto noticeApi=SaikoNotificationMaterial::api;
    static constexpr auto noticeDigest=SaikoNotificationMaterial::digest;
    SaikoNotificationMaterial::LeaseBook<EffectWindow *> noticeLeases;
    QHash<EffectWindow *,SaikoNotificationMaterial::Binding> &noticeBindings=noticeLeases.rows;
    QElapsedTimer noticeClock;
    QTimer *noticeSweep=nullptr;
    QDBusServiceWatcher *noticeOwner=nullptr;
    bool noticePolicy=SaikoNotificationMaterial::defaultEnabled, managedNotice=false;
    quint64 noticeDraws=0,noticeAccepted=0,noticeRejected=0,noticeExpired=0,noticeDetached=0,noticeInvalidated=0;
    bool noticeIdentity(EffectWindow *w) const {
        return w && !w->isDeleted() && w->isWaylandClient() && w->surface() && !w->decoration() && w->screen()
            && (w->isNotification() || w->isCriticalNotification())
            && w->windowClass()==QStringLiteral("plasmashell org.kde.plasmashell")
            && w->screen()->scale()==1.25;
    }
    void noticeBound(EffectWindow *w,int mode) {
        auto i=noticeBindings.find(w);if(i==noticeBindings.end()||i->ack==mode)return;
        i->ack=mode;
        auto m=QDBusMessage::createTargetedSignal(i->sender,noticePath,noticeApi,"Bound");
        m << i->surface << i->epoch << mode << QString::fromLatin1(noticeDigest);
        QDBusConnection::sessionBus().send(m);
    }
    void dropNotice(EffectWindow *w,bool repaint,bool acknowledge=true) {
        if(!noticeBindings.contains(w))return;
        if(acknowledge)noticeBound(w,0);
        noticeBindings.remove(w);
        if(repaint&&w&&!w->isDeleted())effects->addRepaint(w->frameGeometry());
    }
    void resetNoticeBindings(bool repaint=true) {
        for(auto *w:noticeBindings.keys()){++noticeInvalidated;dropNotice(w,repaint);}
    }
    void expireNotices() {
        const auto now=noticeClock.elapsed();noticeLeases.expireRates(now);
        for(auto *w:noticeLeases.expired(now)){++noticeExpired;dropNotice(w,true);}
        if(!noticePolicy||!isActive())resetNoticeBindings();
    }
    static constexpr auto focusPath=SaikoFocusMaterial::path;
    static constexpr auto focusApi=SaikoFocusMaterial::api;
    static constexpr auto focusDigest=SaikoFocusMaterial::digest;
    SaikoFocusMaterial::LeaseBook<EffectWindow *> focusLeases;
    QHash<EffectWindow *,SaikoFocusMaterial::Binding> &focusBindings=focusLeases.rows;
    struct FocusGeometry { Region mask; QSize size; QByteArray wire; };
    QHash<EffectWindow *,FocusGeometry> focusGeometry;
    QDBusServiceWatcher *focusOwner=nullptr;
    QTimer *focusSweep=nullptr;
    QElapsedTimer focusClock;
    bool focusPolicy=SaikoFocusMaterial::defaultEnabled, focusRegular=false, regularSubmitted=false;
    quint64 focusDraws=0,focusAccepted=0,focusRejected=0,focusExpired=0,focusDetached=0,focusInvalidated=0;
    bool focusIdentity(EffectWindow *w) const {
        if(!w||w->isDeleted()||!w->isWaylandClient()||!w->surface()||w->decoration()||!w->isNormalWindow()||w->isFullScreen()
           ||w->surface()->role()==LayerSurfaceV1Interface::role()||w->isPopupWindow()||w->isTooltip())return false;
        return w->windowClass().toLower()==QStringLiteral("saiko-focus org.saiko.focus");
    }
    bool focusCaller(const QString &sender,uint process) {
        if(!sender.startsWith(QLatin1Char(':'))||!process)return false;
        auto bus=QDBusConnection::sessionBus();if(!bus.interface())return false;
        auto owner=bus.interface()->serviceOwner(SaikoFocusMaterial::service);auto pid=bus.interface()->servicePid(sender);
        return owner.isValid()&&owner.value()==sender&&pid.isValid()&&pid.value()==process;
    }
    bool focusMaskMatches(EffectWindow*w) const {
        const auto i=focusGeometry.constFind(w);return focusIdentity(w)&&i!=focusGeometry.constEnd()&&w->surface()->size().toSize()==i->size
            && !i->mask.isEmpty() && scaledMask(surfaceMask(w->surface()),1.)==i->mask;
    }
    void focusBound(EffectWindow *w,int mode) {
        auto i=focusBindings.find(w);if(i==focusBindings.end()||i->ack==mode)return;i->ack=mode;
        auto msg=QDBusMessage::createTargetedSignal(i->sender,focusPath,focusApi,"Bound");
        msg<<i->process<<i->surface<<i->epoch<<mode<<QString::fromLatin1(focusDigest);QDBusConnection::sessionBus().send(msg);
    }
    void dropFocus(EffectWindow*w,bool repaint=true,bool acknowledge=true) {
        if(!focusBindings.contains(w))return;
        if(acknowledge)focusBound(w,0);
        focusBindings.remove(w);focusGeometry.remove(w);if(repaint&&w&&!w->isDeleted())effects->addRepaint(w->frameGeometry());
    }
    void resetFocusBindings(bool repaint=true) {for(auto*w:focusBindings.keys()){++focusInvalidated;dropFocus(w,repaint);}}
    void expireFocus() {
        const auto now=focusClock.elapsed();focusLeases.expireRates(now);
        for(auto*w:focusLeases.expired(now)){++focusExpired;dropFocus(w);}
        if(!focusPolicy||!isActive())resetFocusBindings();
    }
    static bool focusRect(const QJsonValue &value, QRect &r) {
        const auto a=value.toArray();if(a.size()!=4)return false;
        for(const auto &v:a) if(!v.isDouble() || v.toDouble()!=v.toInt() || v.toInt() < 0 || v.toInt() > 8192) return false;
        r=QRect(a[0].toInt(),a[1].toInt(),a[2].toInt(),a[3].toInt());return !r.isEmpty();
    }
    static bool focusRegion(const QJsonValue &value,const QRect &limit,Region &out) {
        if(!value.isArray())return false;
        const auto a=value.toArray();if(a.size()>512)return false;
        for(const auto &v:a){QRect r;if(!focusRect(v,r)||!limit.contains(r))return false;out|=Rect(r.x(),r.y(),r.width(),r.height());}
        return true;
    }

    // One authority for this opt-in experiment. No active timer or alternate shader in ordinary profiles.
    static constexpr auto modalPath=SaikoModalMaterial::path;
    static constexpr auto modalApi=SaikoModalMaterial::api;
    static constexpr auto modalDigest=SaikoModalMaterial::digest;
    SaikoModalMaterial::LeaseBook<EffectWindow*> modalLeases;
    QHash<EffectWindow*,SaikoModalMaterial::Binding> &modalBindings=modalLeases.rows;
    struct ModalGeometry {
        QSize size; QRect cta; QColor tone;
        bool hover=false,press=false;
        uint parent=0;
        QRect discard,cancel;
        int ds=0,cs=0;
        bool operator==(const ModalGeometry &) const =default;
    };
    QHash<EffectWindow*,ModalGeometry> modalGeometry;
    QDBusServiceWatcher *modalOwner=nullptr;
    QTimer *modalSweep=nullptr;
    QElapsedTimer modalClock;
    bool modalPolicy=SaikoModalMaterial::defaultEnabled, managedModal=false, modalSubmitted=false, modalFailed=false;
    QRectF modalCta,modalDiscard,modalCancel;
    QVector4D peerResponse;
    QColor modalTone;
    bool modalHover=false, modalPress=false;
    quint64 modalDraws=0,modalRejected=0,modalAccepted=0,modalAck=0;
    std::unique_ptr<GLShader> modalProgram;
    bool modalIdentity(EffectWindow *w,uint parentId) const {
        if(!parentId||!w||w->isDeleted()||!w->isWaylandClient()||!w->surface()||
           (!w->isDialog()&&!w->isNormalWindow())||!w->window()||!w->window()->isModal()||
           w->isPopupWindow()||w->isFullScreen())return false;
        auto *parent=w->window()->transientFor();
        if(!parent||parent->pid()!=w->pid()||!parent->surface()||parent->surface()->id()!=parentId)return false;
        const auto cls=w->windowClass().toLower();
        return cls==QStringLiteral("systemsettings systemsettings")||cls==QStringLiteral("systemsettings org.kde.systemsettings");
    }
    bool modalCaller(const QString &sender,uint process){
        auto bus=QDBusConnection::sessionBus();
        if(!sender.startsWith(QLatin1Char(':'))||!process||!bus.interface())return false;
        auto app=bus.interface()->serviceOwner(QStringLiteral("org.kde.systemsettings"));
        if(!app.isValid()||app.value()!=sender)return false;
        auto owner=bus.interface()->serviceOwner(SaikoModalMaterial::service);
        auto pid=bus.interface()->servicePid(sender);
        return owner.isValid()&&owner.value()==sender&&pid.isValid()&&pid.value()==process;
    }
    bool modalMaskMatches(EffectWindow *w) const {
        auto g=modalGeometry.constFind(w);
        const auto lease=modalBindings.constFind(w);
        return g!=modalGeometry.constEnd()&&lease!=modalBindings.constEnd()&&modalIdentity(w,g->parent)&&
          w->pid()==qint64(lease->process)&&w->surface()->id()==lease->surface&&
          w->surface()->size().toSize()==g->size&&scaledMask(surfaceMask(w->surface()),1.)==Region(Rect(QPoint(),g->size));
    }
    void modalBound(EffectWindow *w,int mode){
        auto i=modalBindings.find(w);
        if(i==modalBindings.end()||i->ack==mode)return;
        auto msg=QDBusMessage::createTargetedSignal(i->sender,modalPath,modalApi,"Bound");
        msg<<i->process<<i->surface<<i->epoch<<mode<<QString::fromLatin1(modalDigest);
        if(QDBusConnection::sessionBus().send(msg)){
            i->ack=mode;
            if(mode)++modalAck;
        }
    }
    void dropModal(EffectWindow *w,bool repaint=true){
        if(!modalBindings.contains(w))return;
        modalBound(w,0);
        modalLeases.retireDetach(w,modalClock.elapsed());
        modalBindings.remove(w); modalGeometry.remove(w);
        if(modalBindings.isEmpty()&&modalSweep)modalSweep->stop();
        if(repaint&&w&&!w->isDeleted())effects->addRepaint(w->frameGeometry());
    }
    void resetModalBindings(bool repaint=true){for(auto *w:modalBindings.keys())dropModal(w,repaint);}
    void expireModal(){
        auto now=modalClock.elapsed();
        modalLeases.expireRates(now);
        for(auto *w:modalLeases.expired(now))dropModal(w);
        if(!modalPolicy||!isActive())resetModalBindings();
    }
    bool ensureModalProgram(){
        if(modalFailed)return false;
        if(!modalProgram){
            const QByteArray header=epoxy_is_desktop_gl()?"#version 140\n":"#version 300 es\nprecision highp float;\n";
            modalProgram=ShaderManager::instance()->loadShaderFromCode(header+vertexSource,header+"#define SAIKO_SETTINGS_CTA\n"+fragmentSource);
            modalFailed=!modalProgram;
        }
        return !modalFailed;
    }
    static constexpr auto searchMaterialService="org.saiko.SearchMaterial";
    static constexpr auto searchMaterialPath="/SaikoT1/SearchMaterial";
    static constexpr auto searchMaterialApi="org.saiko.T1.SearchMaterial";
    uint searchMaterialPid=0, searchMaterialEpoch=0;
    int searchMaterialMode=0, searchMaterialAck=-1;
    quint64 searchMaterialDraws=0;
    bool ownsSearchMaterial(EffectWindow *w) const {
        if (!searchMaterialPid || !w || w->isDeleted() || !w->surface() || w->decoration() || !w->isNormalWindow()
            || w->pid()!=qint64(searchMaterialPid) || w->surface()->role()!=LayerSurfaceV1Interface::role()
            || w->windowClass()!=QStringLiteral("saiko-search saiko-search")) return false;
        int matching=0;
        for (auto *other:effects->stackingOrder()) {
            if (!other->isDeleted() && other->surface() && !other->decoration() && other->isNormalWindow()
                && other->pid()==qint64(searchMaterialPid) && other->surface()->role()==LayerSurfaceV1Interface::role()
                && other->windowClass()==QStringLiteral("saiko-search saiko-search")) ++matching;
        }
        return matching==1;
    }
    void sendSearchMaterial(int mode) {
        if (!searchMaterialPid || !searchMaterialEpoch || searchMaterialAck==mode) return;
        searchMaterialAck=mode;
        auto message=QDBusMessage::createTargetedSignal(searchMaterialService,searchMaterialPath,searchMaterialApi,"Bound");
        message << searchMaterialPid << searchMaterialEpoch << mode << QString::fromLatin1(SaikoMaterial::digest);
        QDBusConnection::sessionBus().send(message);
    }
    void resetSearchMaterial() {
        sendSearchMaterial(0);
        searchMaterialPid=searchMaterialEpoch=0;
        searchMaterialMode=0;searchMaterialAck=-1;
    }

    bool railClear2 = false;
    quint64 railFrames = 0, railSlides = 0;
    quint64 catalogFrames = 0;
    quint64 catalogMisses = 0;
    static constexpr auto catalogPath = "/SaikoT1/CatalogLens";
    static constexpr auto catalogApi = "org.saiko.T1.CatalogLens1";
    static constexpr auto plasma = "org.kde.plasmashell";
    void catalogState(bool active) {
        auto msg = QDBusMessage::createTargetedSignal(plasma, catalogPath, catalogApi, "State");
        msg << active;
        QDBusConnection::sessionBus().send(msg);
    }
    struct CarouselFrame { uint sequence=0; QRect viewport; QList<QRect> cards; bool active=false; };
    QHash<EffectWindow *,CarouselFrame> carousels;
    QList<Rect> carouselFaces;
    quint64 carouselFrames=0, carouselCards=0, carouselRejected=0;
    QHash<quint64,uint> carouselPending; // bounded initial inactive attach retries only
    static constexpr auto carouselPath="/SaikoT1/Carousel";
    static constexpr auto carouselApi="org.saiko.T1.Carousel";
    bool carouselReady() const { return enabled && clearDock && leftLayout && !failed; }
    void carouselState(bool state) {
        auto message=QDBusMessage::createTargetedSignal(plasma,carouselPath,carouselApi,"CarouselState");
        message << state;
        QDBusConnection::sessionBus().send(message);
    }
    void carouselBound(uint id,uint sequence) {
        auto message=QDBusMessage::createTargetedSignal(plasma,carouselPath,carouselApi,"CarouselBound");
        message << id << sequence;
        QDBusConnection::sessionBus().send(message);
    }
    bool carouselOwner(EffectWindow *w) const {
        if (!w || w->isDeleted() || !w->isDock() || w->decoration() || !w->surface() || !w->screen()
            || w->surface()->role()!=LayerSurfaceV1Interface::role()
            || w->windowClass()!=QStringLiteral("plasmashell plasmashell")) return false;
        const auto output=w->screen()->geometry();
        const auto frame=w->frameGeometry();
        // Never allow a whole-screen layer, tray or arbitrary app to register.
        if (std::abs(frame.x()-output.x())>1 || frame.width()<68 || frame.width()>316
            || frame.height()<68 || frame.height()>1024 || frame.height() >= output.height()) return false;
        for (auto it=catalogWidths.cbegin();it!=catalogWidths.cend();++it) {
            if (it.key()!=w && it.key()->screen()==w->screen() && it.key()->pid()==w->pid()
                && it.value()==qRound(frame.width())-20) return true;
        }
        return false;
    }
    bool activeCarousel(EffectWindow *w) const {
        const auto it=carousels.constFind(w);
        return carouselReady() && it!=carousels.constEnd() && it->active && carouselOwner(w);
    }
    static QRect validCarouselRect(const QJsonValue &value) {
        const QJsonArray a=value.toArray();
        if (a.size()!=4) return {};
        for (const auto &v:a) if (!v.isDouble() || v.toDouble()!=double(v.toInt()) || std::abs(v.toInt())>4096) return {};
        return QRect(a[0].toInt(),a[1].toInt(),a[2].toInt(),a[3].toInt());
    }
    void carouselDamage(EffectWindow *w,const QRect &r) {
        if (r.isValid()) effects->addRepaint(RectF(r.adjusted(-8,-8,8,8)).translated(w->pos()));
    }
    bool smoothPlate = false, roundedClip = false, bottomShadow = false, widget = false;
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
    bool menuSenderValid(const QString &sender,uint process) {
        const auto bus=QDBusConnection::sessionBus();if(!bus.interface())return false;
        const auto pid=bus.interface()->servicePid(sender);
        return pid.isValid()&&pid.value()==process;
    }
    QList<EffectWindow *> menuMatches(uint process,uint surface) {
        QList<EffectWindow *> matches;
        for(auto *w:effects->stackingOrder())if(menuIdentity(w)&&w->pid()==qint64(process)&&w->surface()->id()==surface)matches.append(w);
        return matches;
    }
    bool bindMenu(EffectWindow *w,const PendingMenu &p,qint64 now) {
        // If a previous lease expired between sweep ticks, invalidate it before a new admission.
        if(menuBindings.contains(w)&&!menuLeases.current(w,now)){++menuExpired;dropMenu(w,true);}
        if(!menuLeases.bind(w,p.sender,p.process,p.surface,p.epoch,p.mode,now))return false;
        ++menuAccepted;
        if(!menuOwners->watchedServices().contains(p.sender))menuOwners->addWatchedService(p.sender);
        effects->addRepaint(w->frameGeometry()); // every accepted request proves a new submitted draw
        return true;
    }
    void admitPendingMenu(uint process,uint surface) {
        const auto now=menuClock.elapsed();
        pendingMenus.expire(now);
        if(!menuPolicy||!isActive()||effects->isScreenLocked()){pendingMenus.clear();return;}
        const auto matches=menuMatches(process,surface);if(matches.size()!=1)return;
        for(const auto &p:pendingMenus.take(process,surface,now)) {
            if(p.mode!=SaikoMenuMaterial::mode(material.w()>.5f)||!menuSenderValid(p.sender,p.process)||!bindMenu(matches.first(),p,now)){++menuRejected;continue;}
            ++menuMapped;
        }
    }
    void mapPendingMenu(EffectWindow *w) {
        if(!w||!w->surface()||w->pid()<=0)return;
        const uint process=uint(w->pid()),surface=w->surface()->id();
        if(!pendingMenus.has(process,surface))return;
        admitPendingMenu(process,surface);
        // windowAdded can precede stackingOrder update in the same event.
        // One deferred event-loop admission, never a polling timer.
        if(pendingMenus.has(process,surface))
            QTimer::singleShot(0,this,[this,process,surface]{admitPendingMenu(process,surface);});
    }
    void menuMaterialRequest(uint process,uint surface,uint epoch,int mode,const QString &digest,const QDBusMessage &message) {
        const auto sender=message.service(); const auto now=menuClock.elapsed();
        if(!menuPolicy||!isActive()||effects->isScreenLocked()||!process||!surface||!epoch||mode!=SaikoMenuMaterial::mode(material.w()>.5f)
            ||digest!=QString::fromLatin1(menuDigest)||!menuLeases.allowCaller(sender,now)||!menuSenderValid(sender,process)){++menuRejected;return;}
        const auto matches=menuMatches(process,surface);
        PendingMenu p{sender,process,surface,epoch,mode,now+150};
        if(matches.size()==1){if(!bindMenu(matches.first(),p,now))++menuRejected;return;}
        if(!matches.isEmpty()){++menuRejected;return;}
        // Native QMenu Show sends Request before its first wl_buffer commit.
        // Retain only the authenticated exact surface briefly, and admit on
        // compositor mapping. No ACK or material until the full old checks.
        if(menuLeases.retiredIdentity(sender,process,surface,epoch,now)
            ||!pendingMenus.enqueue(p,menuLeases.ownerCount(sender),menuBindings.size(),now)){++menuRejected;return;}
        ++menuQueued;
    }
    void menuMaterialDetach(uint process,uint surface,uint epoch,const QString &digest,const QDBusMessage &message) {
        if(digest!=QString::fromLatin1(menuDigest))return;
        const auto sender=message.service();
        const auto now=menuClock.elapsed();
        if(pendingMenus.detach(sender,process,surface,epoch,now)){
            menuLeases.retireIdentity(sender,process,surface,epoch,now);++menuDetached;
        }
        // Exact sender from an admitted authenticated request, not the untrusted claimed PID alone.
        for(auto *w:menuBindings.keys())if(menuLeases.matchesDetach(w,sender,process,surface,epoch)){++menuDetached;menuLeases.retireDetach(w,now);dropMenu(w,true);return;}
    }
    void noticeMaterialRequest(uint process,uint surface,uint epoch,int mode,const QString &digest,const QDBusMessage &message) {
        const auto sender=message.service(); const auto now=noticeClock.elapsed();
        if(!noticePolicy||!isActive()||!process||!surface||!epoch||mode!=SaikoNotificationMaterial::mode(material.w()>.5f)
            ||digest!=QString::fromLatin1(noticeDigest)||!noticeLeases.allowCaller(sender,now)){++noticeRejected;return;}
        const auto bus=QDBusConnection::sessionBus();if(!bus.interface()){++noticeRejected;return;}
        const auto owner=bus.interface()->serviceOwner(noticeService);
        const auto pid=bus.interface()->servicePid(sender);
        const auto plasmaPid=bus.interface()->servicePid(plasma);
        if(!owner.isValid()||owner.value()!=sender||!pid.isValid()||pid.value()!=process
            ||!plasmaPid.isValid()||plasmaPid.value()!=process){++noticeRejected;return;}
        QList<EffectWindow *> matches;
        for(auto *w:effects->stackingOrder())if(noticeIdentity(w)&&w->pid()==qint64(process)&&w->surface()->id()==surface)matches.append(w);
        if(matches.size()!=1){++noticeRejected;return;}
        auto *w=matches.first();
        if(noticeBindings.contains(w)&&!noticeLeases.current(w,now)){++noticeExpired;dropNotice(w,true);}
        if(!noticeLeases.bind(w,sender,process,surface,epoch,mode,now)){++noticeRejected;return;}
        ++noticeAccepted;
        effects->addRepaint(w->frameGeometry()); // every accepted request must prove effective draw
    }
    void noticeMaterialDetach(uint process,uint surface,uint epoch,const QString &digest,const QDBusMessage &message) {
        if(digest!=QString::fromLatin1(noticeDigest))return;
        const auto sender=message.service();
        for(auto *w:noticeBindings.keys())if(noticeLeases.matchesDetach(w,sender,process,surface,epoch)){
            ++noticeDetached;noticeLeases.retireDetach(w,noticeClock.elapsed());dropNotice(w,true);return;}
    }
    void focusMaterialRequest(uint process,uint surface,uint epoch,int mode,const QString &digest,const QString &geometry,const QDBusMessage &message) {
        const auto sender=message.service(); const auto now=focusClock.elapsed();
        if(!focusPolicy||!isActive()||!surface||!epoch||mode!=SaikoFocusMaterial::mode(material.w()>.5f)||digest!=QString::fromLatin1(focusDigest)
           ||!focusLeases.allowCaller(sender,now)||!focusCaller(sender,process)||geometry.toUtf8().size()>SaikoFocusMaterial::maxGeometryBytes){++focusRejected;return;}
        const auto obj=QJsonDocument::fromJson(geometry.toUtf8()).object();QRect bounds,doc;
        if(!focusRect(obj.value("bounds"),bounds)||bounds.x()||bounds.y()||bounds.width()<300||bounds.height()<260
            ||!focusRect(obj.value("document"),doc)||!bounds.contains(doc)||doc.y()<32||doc.y()>100||doc.x()>35
            ||doc.width()<bounds.width()-70||doc.bottom()<bounds.bottom()-24){++focusRejected;return;}
        Region mask,overlay;if(!focusRegion(obj.value("mask"),bounds,mask)||mask.isEmpty()||!focusRegion(obj.value("overlay"),bounds,overlay)){++focusRejected;return;}
        if(!overlay.isEmpty()){const auto o=overlay.boundingRect();if(o.y()>90||o.width()>900||o.height()>540){++focusRejected;return;}}
        const auto inner=doc.adjusted(2,2,-2,-2);
        const auto cut=Region(Rect(inner.x()+12,inner.y(),inner.width()-24,inner.height()))|Region(Rect(inner.x(),inner.y()+12,inner.width(),inner.height()-24));
        if(!(mask&(cut-overlay)).isEmpty()){++focusRejected;return;}
        QList<EffectWindow*> matches;for(auto*w:effects->stackingOrder())if(focusIdentity(w)&&w->pid()==qint64(process)&&w->surface()->id()==surface)matches.append(w);
        if(matches.size()!=1){++focusRejected;return;}auto*w=matches.first();
        if(focusBindings.contains(w)&&!focusLeases.current(w,now)){++focusExpired;dropFocus(w);}
        if(focusBindings.contains(w)&&focusBindings[w].epoch==epoch&&focusGeometry[w].wire!=geometry.toUtf8()){++focusRejected;return;}
        if(!focusLeases.bind(w,sender,process,surface,epoch,mode,now)){++focusRejected;return;}
        focusGeometry.insert(w,{mask,bounds.size(),geometry.toUtf8()});++focusAccepted;effects->addRepaint(w->frameGeometry());
    }
    void focusMaterialRenew(uint process,uint surface,uint epoch,const QString &digest,const QDBusMessage&message) {
        const auto sender=message.service();const auto now=focusClock.elapsed();
        if(!focusPolicy||!isActive()||digest!=QString::fromLatin1(focusDigest)||!focusLeases.allowCaller(sender,now)||!focusCaller(sender,process)){++focusRejected;return;}
        for(auto*w:focusBindings.keys())if(focusLeases.matchesDetach(w,sender,process,surface,epoch)){
            if(!focusMaskMatches(w)||!focusLeases.renew(w,sender,process,surface,epoch,now)){++focusRejected;dropFocus(w);return;}
            effects->addRepaint(w->frameGeometry());return;
        }++focusRejected;
    }
    void focusMaterialDetach(uint process,uint surface,uint epoch,const QString &digest,const QDBusMessage&message){
        if(digest!=QString::fromLatin1(focusDigest))return;const auto sender=message.service();
        for(auto*w:focusBindings.keys())if(focusLeases.matchesDetach(w,sender,process,surface,epoch)){++focusDetached;focusLeases.retireDetach(w,focusClock.elapsed());dropFocus(w);return;}
    }
    void modalMaterialRequest(uint process,uint surface,uint epoch,int mode,const QString &digest,const QString &geometry,const QDBusMessage &message){
        const auto sender=message.service();
        const auto now=modalClock.elapsed();
        if(!modalPolicy||!isActive()||effects->isScreenLocked()||mode!=SaikoModalMaterial::mode(material.w()>.5f)||
           digest!=QString::fromLatin1(modalDigest)||geometry.size()>1024||!modalLeases.allowCaller(sender,now)||
           !modalCaller(sender,process)){++modalRejected;return;}
        const auto obj=QJsonDocument::fromJson(geometry.toUtf8()).object();
        QRect bounds,cta,discard,cancel;
        const int ds=obj.value("ds").toInt(-1),cs=obj.value("cs").toInt(-1);
        const auto rgb=obj.value("tone").toString();
        QColor tone(rgb);
        const int parentId=obj.value("parent").toInt();
        const auto L=[](double x){return x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);};
        if(obj.size()!=10||ds<0||ds>2||cs<0||cs>2||parentId<=0||uint(parentId)==surface||!focusRect(obj.value("bounds"),bounds)||
           bounds.x()||bounds.y()||bounds.width()<180||bounds.width()>1400||bounds.height()<80||bounds.height()>1000||
           !focusRect(obj.value("cta"),cta)||!bounds.contains(cta)||cta.y()<bounds.height()/2||
           cta.width()<60||cta.width()>300||cta.height()<22||cta.height()>60||cta.width()<cta.height()||
           !focusRect(obj.value("discard"),discard)||!focusRect(obj.value("cancel"),cancel)||
           !SaikoModalMaterial::validGroup(bounds,cta,discard,cancel)||
           !tone.isValid()||rgb!=tone.name()||!SaikoModalMaterial::eligible(mode==2,.2126*L(tone.redF())+.7152*L(tone.greenF())+.0722*L(tone.blueF()))||
           !obj.value("hover").isBool()||!obj.value("press").isBool()){++modalRejected;return;}
        QList<EffectWindow*> matches;
        for(auto *w:effects->stackingOrder())
            if(modalIdentity(w,parentId)&&w->pid()==qint64(process)&&w->surface()->id()==surface)matches.append(w);
        if(matches.size()!=1){++modalRejected;return;}
        auto *w=matches.first();
        const ModalGeometry next{bounds.size(),cta,tone,obj.value("hover").toBool(),obj.value("press").toBool(),uint(parentId),discard,cancel,ds,cs};
        if(modalBindings.contains(w)&&!modalLeases.current(w,now))dropModal(w);
        const auto prev=modalBindings.constFind(w);
        if(prev!=modalBindings.constEnd()&&prev->epoch==epoch&&modalGeometry.value(w)!=next){++modalRejected;return;}
        if(!modalLeases.bind(w,sender,process,surface,epoch,mode,now)){++modalRejected;return;}
        modalGeometry.insert(w,next);
        if(!modalSweep->isActive())modalSweep->start();
        ++modalAccepted;
        effects->addRepaint(w->frameGeometry());
    }
    void modalMaterialDetach(uint process,uint surface,uint epoch,const QString &digest,const QDBusMessage &message){
        if(digest!=QString::fromLatin1(modalDigest))return;
        for(auto *w:modalBindings.keys())if(modalLeases.matchesDetach(w,message.service(),process,surface,epoch)){
            dropModal(w);return;
        }
    }
    void searchMaterialRequest(uint process,uint epoch,int mode,const QString &digest) {
        if (!process || !epoch || mode<0 || mode>2 || digest!=QString::fromLatin1(SaikoMaterial::digest)) return;
        const auto bus=QDBusConnection::sessionBus();
        if (!bus.interface()) return;
        const auto pid=bus.interface()->servicePid(searchMaterialService);
        if (!pid.isValid() || pid.value()!=process) return;
        if (searchMaterialPid==process && searchMaterialEpoch && qint32(epoch-searchMaterialEpoch)<=0) return;
        searchMaterialPid=process;searchMaterialEpoch=epoch;searchMaterialMode=mode;searchMaterialAck=-1;
        if (!mode || !enabled || failed || effects->isScreenLocked()) sendSearchMaterial(0);
        effects->addRepaintFull();
    }
    void catalogProbe() { catalogState(enabled && clearDock && leftLayout && !failed); }
    void carouselProbe() { carouselState(carouselReady()); }
    void carouselFrame(uint process,uint id,uint sequence,const QString &geometry) {
        const quint64 key=(quint64(process)<<32)|id;
        auto pending=carouselPending.constFind(key);
        if(pending!=carouselPending.constEnd()) {
            if(qint32(sequence-*pending)<=0) return; // older/duplicate cannot replace the retry
            carouselPending.remove(key);
        }
        applyCarouselFrame(process,id,sequence,geometry,true);
    }
    void applyCarouselFrame(uint process,uint id,uint sequence,const QString &geometry,bool allowRetry) {
        const quint64 key=(quint64(process)<<32)|id;
        if (!carouselReady() || !process || !id || !sequence || geometry.size()>512) { ++carouselRejected; return; }
        for (auto *w:effects->stackingOrder()) {
            if (!carouselOwner(w) || w->pid()!=qint64(process) || w->surface()->id()!=id) continue;
            carouselPending.remove(key);
            const auto o=QJsonDocument::fromJson(geometry.toUtf8()).object();
            if (!o.value("active").isBool() || !o.value("cards").isArray()) { ++carouselRejected; return; }
            CarouselFrame next{sequence,validCarouselRect(o.value("viewport")),{},o.value("active").toBool()};
            auto old=carousels.constFind(w);
            const auto a=o.value("cards").toArray();
            if (!next.active && !next.viewport.isValid()) {
                if (!a.isEmpty()) { ++carouselRejected; return; }
                if (old==carousels.constEnd()) { carouselBound(id,sequence); return; }
                next.viewport=old->viewport;
            }
            const auto frame=QRect(QPoint(),w->contentsRect().size().toSize());
            if (!next.viewport.isValid() || !frame.contains(next.viewport) || next.viewport.x()!=10
                || next.viewport.width()!=frame.width()-20 || next.viewport.height()<48
                || next.viewport.height()>1024 || a.size()>2 || (next.active && a.isEmpty())) {
                ++carouselRejected; return;
            }
            for (const auto &value:a) {
                const QRect card=validCarouselRect(value);
                if (!card.isValid() || card.width()!=next.viewport.width() || card.height()<48
                    || card.height()>next.viewport.height() || card.y()<next.viewport.y()
                    || card.bottom()>next.viewport.bottom() || card.x()<next.viewport.x()-card.width()-24
                    || card.x()>next.viewport.x()+next.viewport.width()+24) { ++carouselRejected; return; }
                for (const QRect &previous:next.cards) if (previous.intersects(card)) { ++carouselRejected; return; }
                next.cards.append(card);
            }
            if (old!=carousels.constEnd() && qint32(sequence-old->sequence)<=0) {
                if (sequence==old->sequence) carouselBound(id,sequence);
                return;
            }
            // Require one inactive registration before a frame can suppress the stock path.
            if (next.active && old==carousels.constEnd()) { ++carouselRejected; return; }
            if (old!=carousels.constEnd() && old->active) carouselDamage(w,old->viewport);
            carousels.insert(w,next);
            if (next.active) {
                trackPanel(w,RectF(next.viewport.adjusted(-8,-8,8,8)).translated(w->pos()));
                carouselDamage(w,next.viewport);
            }
            carouselBound(id,sequence);
            return;
        }
        ++carouselRejected;
        // Plasma commits its real catalog and backing surfaces independently
        // during cold login. The first valid inactive attach can arrive before
        // the catalog width proof becomes available. The native sender caches
        // that geometry until it gets an ACK or a layout change. Retry only
        // that one initial request; never register a surface without the
        // unchanged carouselOwner and geometry checks above.
        if (!allowRetry || effects->isScreenLocked() || carouselPending.size()>=8) return;
        const auto o=QJsonDocument::fromJson(geometry.toUtf8()).object();
        const auto viewport=validCarouselRect(o.value("viewport"));
        const auto cards=o.value("cards").toArray();
        if (!o.value("active").isBool() || o.value("active").toBool() || !o.value("cards").isArray()
            || !viewport.isValid() || viewport.x()!=10 || viewport.width()<48 || viewport.width()>296
            || viewport.height()<48 || viewport.height()>1024 || cards.isEmpty() || cards.size()>2) return;
        // Re-evaluate the exact request at bounded intervals; newer frames,
        // detaches and service loss invalidate its token. No active retries.
        carouselPending.insert(key,sequence);
        auto retry=[this,key,process,id,sequence,geometry](bool last) {
            if (carouselPending.value(key)!=sequence) return;
            if (last || !carouselReady() || effects->isScreenLocked()) carouselPending.remove(key);
            if (!carouselReady() || effects->isScreenLocked()) return;
            applyCarouselFrame(process,id,sequence,geometry,false);
        };
        QTimer::singleShot(150,this,[retry]{retry(false);});
        QTimer::singleShot(450,this,[retry]{retry(false);});
        QTimer::singleShot(1200,this,[retry]{retry(true);});
    }
    void catalogAttach(uint process, uint id, int width) {
        if (!id || !process || width < 48 || width > 1024) return;
        for (auto *w : effects->stackingOrder()) {
            if (w->isDeleted() || !w->isDock() || w->decoration() || !w->surface()
                || w->pid() != qint64(process) || w->surface()->id() != id
                || w->surface()->role() != LayerSurfaceV1Interface::role()
                || w->windowClass() != QStringLiteral("plasmashell plasmashell")) continue;
            if (catalogWidths.value(w) != width) {
                catalogWidths.insert(w, width);
                effects->addRepaint(w->frameGeometry());
            }
            auto reply = QDBusMessage::createTargetedSignal(plasma, catalogPath, catalogApi, "Bound");
            reply << id << width;
            QDBusConnection::sessionBus().send(reply);
            return;
        }
    }

    void reloadIcons(int group)
    {
        if (group != 0) return;
        iconConfig->config()->reparseConfiguration();
        readIcons();
    }

    void configure(const QString &json)
    {
        ++generation;
        const auto value = QJsonDocument::fromJson(json.toUtf8()).object();
        const auto theme = value["theme"].toString();
        const bool on = (theme == "light" || theme == "dark") && value["enabled"].toBool()
            && value["opticalGlass"].toBool() && !value["fullscreenGame"].toBool();
        const auto menuPreference=value.value(QString::fromLatin1(SaikoMenuMaterial::preference));
        const bool menuOn=on && menuPreference.isBool() && menuPreference.toBool();
        const auto noticePreference=value.value(QString::fromLatin1(SaikoNotificationMaterial::preference));
        const bool noticeOn=on && noticePreference.isBool() && noticePreference.toBool()
            && value["clearDock"].toBool() && value["panelLayout"].toString()=="left"
            && !value.value("leftBrightText").toBool();
        const auto focusPreference=value.value(QString::fromLatin1(SaikoFocusMaterial::preference));
        const bool focusOn=on && focusPreference.isBool() && focusPreference.toBool();
        const auto modalPreference=value.value(QString::fromLatin1(SaikoModalMaterial::preference));const bool modalOn=on&&modalPreference.isBool()&&modalPreference.toBool()&&value["glassStatus"].toString()==QStringLiteral("ready")&&value["enabled"].toBool();
        auto setting = [&value](const char *key, int fallback) {
            return std::clamp(value[key].toInt(fallback), 0, 100) * .01f;
        };
        const QVector4D next(setting("refraction",90), setting("glassBlur",35),
                             setting("reflections",65), theme == "light" ? 1.f : 0.f);
        const float bevel = 2.f + 15.f * setting("glassDepth",80);
        const float amount = std::clamp(value["glass"].toInt(75), 60, 140) / 75.f;
        const bool full = value["fullWindowGlass"].toBool(true);
        const bool clear = on && value["clearDock"].toBool();
        const bool left = on && value["panelLayout"].toString() == QLatin1String("left");
        const bool guard = value["adaptiveGlass"].toBool(true);
        const bool optIn = left && clear && guard && !value.value("leftBrightText").toBool()
            && value.value("glassVariant").toString("clear") == QStringLiteral("clear");
        const float popupAmount = setting("popupBlur", 50);
        const float windowAmount = setting("windowBlur", value["glassBlur"].toInt(35));
        const float windowBend = setting("windowRefraction", value["refraction"].toInt(90));
        const bool sameOptics=allowClear2 == optIn && enabled == on && next == material && width == bevel && density == amount && clearDock == clear && adaptive == guard && left == leftLayout
            && fullWindowGlass == full && popupBlur == popupAmount && windowBlur == windowAmount
            && windowRefraction == windowBend;
        if(sameOptics){
            // A role-only policy toggle is not a global optics change. Disable
            // repaints currently bound menu rectangles only; enable awaits requests.
            if(menuPolicy!=menuOn){if(!menuOn)resetMenuBindings();menuPolicy=menuOn;}
            if(noticePolicy!=noticeOn){if(!noticeOn)resetNoticeBindings();noticePolicy=noticeOn;}
            if(focusPolicy!=focusOn){if(!focusOn)resetFocusBindings();focusPolicy=focusOn;}
            if(modalPolicy!=modalOn){if(!modalOn)resetModalBindings();modalPolicy=modalOn;}
            return;
        }
        if (!on || !next.w() || !guard || !clear) resetInk();
        allowClear2 = optIn;
        if (!on || material.w()!=next.w()) sendSearchMaterial(0);
        if(!menuOn||material.w()!=next.w())resetMenuBindings();
        menuPolicy=menuOn;
        if(!noticeOn||material.w()!=next.w())resetNoticeBindings();noticePolicy=noticeOn;
        if(!focusOn||material.w()!=next.w())resetFocusBindings();focusPolicy=focusOn;
        if(!modalOn||material.w()!=next.w())resetModalBindings();modalPolicy=modalOn;
        fullWindowGlass = full;
        leftLayout = left;
        clearDock = clear;
        popupBlur = popupAmount;
        windowBlur = windowAmount;
        windowRefraction = windowBend;
        density = amount;
        const bool repaint = enabled || on;
        enabled = on;
        if ((!on || material.w() != next.w()) && !history.isEmpty() && effects->makeOpenGLContextCurrent()) {
            history.clear();
            previousPopup = {};
        }
        width = bevel;
        material = next;
        adaptive = guard;
        catalogProbe();
        if (!carouselReady()) { carousels.clear(); carouselPending.clear(); }
        carouselProbe();
        if (repaint) effects->addRepaintFull();
    }

public:
    SaikoT1Glass()
    {
        readIcons();
        connect(iconConfig.get(), &KConfigWatcher::configChanged, this, &SaikoT1Glass::readIcons);
        auto bus = QDBusConnection::sessionBus();
        menuClock.start();
        bus.connect(QString(),menuPath,menuApi,"Request",this,SLOT(menuMaterialRequest(uint,uint,uint,int,QString,QDBusMessage)));
        bus.connect(QString(),menuPath,menuApi,"Detach",this,SLOT(menuMaterialDetach(uint,uint,uint,QString,QDBusMessage)));
        menuOwners=new QDBusServiceWatcher(QString(),bus,QDBusServiceWatcher::WatchForUnregistration,this);
        connect(menuOwners,&QDBusServiceWatcher::serviceUnregistered,this,[this](const QString &sender){
            for(auto *w:menuLeases.owned(sender)){++menuOwnerGone;dropMenu(w,true,false);}
            menuLeases.forgetRate(sender);
        });
        menuSweep=new QTimer(this);menuSweep->setInterval(SaikoMenuMaterial::sweepMs);
        connect(menuSweep,&QTimer::timeout,this,&SaikoT1Glass::expireMenus);menuSweep->start();
        noticeClock.start();
        bus.connect(noticeService,noticePath,noticeApi,"Request",this,SLOT(noticeMaterialRequest(uint,uint,uint,int,QString,QDBusMessage)));
        bus.connect(noticeService,noticePath,noticeApi,"Detach",this,SLOT(noticeMaterialDetach(uint,uint,uint,QString,QDBusMessage)));
        noticeOwner=new QDBusServiceWatcher(noticeService,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(noticeOwner,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto oldOwner,auto){
            resetNoticeBindings();noticeLeases.forgetRate(oldOwner);
        });
        auto *plasmaOwner=new QDBusServiceWatcher(plasma,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(plasmaOwner,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){resetNoticeBindings();carouselPending.clear();});
        noticeSweep=new QTimer(this);noticeSweep->setInterval(SaikoNotificationMaterial::sweepMs);
        connect(noticeSweep,&QTimer::timeout,this,&SaikoT1Glass::expireNotices);noticeSweep->start();
        focusClock.start();
        bus.connect(QString(),focusPath,focusApi,"Request",this,SLOT(focusMaterialRequest(uint,uint,uint,int,QString,QString,QDBusMessage)));
        bus.connect(QString(),focusPath,focusApi,"Renew",this,SLOT(focusMaterialRenew(uint,uint,uint,QString,QDBusMessage)));
        bus.connect(QString(),focusPath,focusApi,"Detach",this,SLOT(focusMaterialDetach(uint,uint,uint,QString,QDBusMessage)));
        focusOwner=new QDBusServiceWatcher(QString::fromLatin1(SaikoFocusMaterial::service),bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(focusOwner,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){resetFocusBindings();});
        focusSweep=new QTimer(this);focusSweep->setInterval(SaikoFocusMaterial::sweepMs);connect(focusSweep,&QTimer::timeout,this,&SaikoT1Glass::expireFocus);focusSweep->start();
        modalClock.start();bus.connect(QString(),modalPath,modalApi,"Request",this,SLOT(modalMaterialRequest(uint,uint,uint,int,QString,QString,QDBusMessage)));bus.connect(QString(),modalPath,modalApi,"Detach",this,SLOT(modalMaterialDetach(uint,uint,uint,QString,QDBusMessage)));
        modalOwner=new QDBusServiceWatcher(QString::fromLatin1(SaikoModalMaterial::service),bus,QDBusServiceWatcher::WatchForOwnerChange,this);connect(modalOwner,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){resetModalBindings();});modalSweep=new QTimer(this);modalSweep->setInterval(SaikoModalMaterial::sweepMs);connect(modalSweep,&QTimer::timeout,this,&SaikoT1Glass::expireModal);
        bus.connect(searchMaterialService,searchMaterialPath,searchMaterialApi,"Request",this,SLOT(searchMaterialRequest(uint,uint,int,QString)));
        auto *searchOwner=new QDBusServiceWatcher(searchMaterialService,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(searchOwner,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){ resetSearchMaterial(); });
        bus.connect(plasma, catalogPath, catalogApi, "Probe", this, SLOT(catalogProbe()));
        bus.connect(plasma, catalogPath, catalogApi, "Attach", this, SLOT(catalogAttach(uint,uint,int)));
        bus.connect(plasma, carouselPath, carouselApi,"CarouselProbe",this,SLOT(carouselProbe()));
        bus.connect(plasma, carouselPath, carouselApi,"CarouselFrame",this,SLOT(carouselFrame(uint,uint,uint,QString)));
        bus.connect(QString(), "/KIconLoader", "org.kde.KIconLoader", "iconChanged", this, SLOT(reloadIcons(int)));
        bus.connect(service, "/SaikoT1", service, "StateChanged", this, SLOT(configure(QString)));
        auto *watch = new QDBusServiceWatcher(service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
        connect(watch, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](auto,auto,QString owner) {
            configure({});
            if (!owner.isEmpty()) request();
        });
        connect(effects, &EffectsHandler::screenLockingChanged, this, [this](bool locked) {
            if (locked) { sendSearchMaterial(0); resetMenuBindings(); resetNoticeBindings(); resetFocusBindings(); carouselPending.clear(); }
            resetInk();
            masks.clear();
            if (effects->makeOpenGLContextCurrent()) history.clear();
        });
        for (auto *w : effects->stackingOrder()) watchMovement(w);
        connect(effects, &EffectsHandler::windowAdded, this, [this](EffectWindow *w){watchMovement(w);mapPendingMenu(w);});
        connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *window) {
            inkState.update(window);
            if (inkProbes.contains(window) && effects->makeOpenGLContextCurrent()) inkProbes.remove(window);
            carousels.remove(window);
            catalogWidths.remove(window);
            panels.remove(window);
            masks.remove(window);
            if(window->surface() && window->pid()>0)
                carouselPending.remove((quint64(window->pid())<<32)|window->surface()->id());
            if(window->surface()&&window->pid()>0)for(const auto&p:pendingMenus.take(uint(window->pid()),window->surface()->id(),menuClock.elapsed()))
                menuLeases.retireIdentity(p.sender,p.process,p.surface,p.epoch,menuClock.elapsed());
            dropMenu(window,false);
            dropNotice(window,false);
            dropFocus(window,false);dropModal(window,false);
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
        sendSearchMaterial(0);
        if(menuSweep)menuSweep->stop();resetMenuBindings();
        if(noticeSweep)noticeSweep->stop();resetNoticeBindings();
        if(focusSweep)focusSweep->stop();resetFocusBindings();if(modalSweep)modalSweep->stop();resetModalBindings();
        carouselState(false);
        catalogState(false);
        effects->makeOpenGLContextCurrent();
        inkState.update(nullptr);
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
        if(parameter==QLatin1String("settings-modal"))return QStringLiteral("v51=1 enable=%1 bindings=%2 drawn=%3 accepted=%4 rejected=%5").arg(modalPolicy).arg(modalBindings.size()).arg(modalDraws).arg(modalAccepted).arg(modalRejected)+QStringLiteral(" ack=%1 shader=%2").arg(modalAck).arg(modalFailed?-1:modalProgram?1:0);
        if(parameter==QLatin1String("focus-regular"))return QStringLiteral("enable=%1 bindings=%2 drawn=%3 accepted=%4 rejected=%5 expired=%6 detached=%7 invalidated=%8").arg(focusPolicy).arg(focusBindings.size()).arg(focusDraws).arg(focusAccepted).arg(focusRejected).arg(focusExpired).arg(focusDetached).arg(focusInvalidated);
        if (parameter == QLatin1String("spotlight"))
            return QStringLiteral("aa=%1").arg(spotlightFrames);
        if (parameter == QLatin1String("sidebar")) {
            return QStringLiteral("left=%1 pager=%2")
                .arg(leftLayout).arg(sidebar.pagerFrames);
        }
        if (parameter == QLatin1String("material")) {
            return QStringLiteral("lens-v36 active=%1 clear=%2 top=%3 dock=%4 widgets=%5 runner=%6 tips=%7 menus=%8 windows=%9 convex=1 sideDock=%10")
                .arg(isActive()).arg(clearDock).arg(statusFrames).arg(dockFrames)
                .arg(widgetFrames).arg(searchFrames).arg(tipFrames).arg(menuFrames).arg(windowFrames).arg(sideDockFrames);
        }
        if (parameter == QLatin1String("search-regular"))
            return QStringLiteral("r3 mode=%1 ack=%2 drawn=%3").arg(searchMaterialMode).arg(searchMaterialAck).arg(searchMaterialDraws);
        if (parameter == QLatin1String("regular-registry"))
            return QStringLiteral("r2 requested=0 drawn=0");
        if (parameter == QLatin1String("rail-clear2"))
            return QStringLiteral("v1 allow=%1 drawn=%2 slides=%3").arg(allowClear2).arg(railFrames).arg(railSlides);
        if (parameter == QLatin1String("carousel"))
            return QStringLiteral("ready=%1 bound=%2 frames=%3 cards=%4 rejected=%5")
                .arg(carouselReady()).arg(carousels.size()).arg(carouselFrames).arg(carouselCards).arg(carouselRejected);
        if (parameter == QLatin1String("catalog")) {
            return QStringLiteral("v1 bound=%1 width=%2 paints=%3 mismatch=%4")
                .arg(catalogWidths.size()).arg(catalogWidths.isEmpty() ? 0 : catalogWidths.cbegin().value())
                .arg(catalogFrames).arg(catalogMisses);
        }
        if (parameter == QLatin1String("blur")) {
            return QStringLiteral("shell=%1 sigma=%2 popup=%3 sigma=%4 window=%5 sigma=%6")
                .arg(qRound(100 * material.y())).arg(glassBlurSigma(GlassBlurProfile::Shell, material.y()), 0, 'f', 3)
                .arg(qRound(100 * popupBlur)).arg(glassBlurSigma(GlassBlurProfile::Popup, popupBlur), 0, 'f', 3)
                .arg(qRound(100 * windowBlur)).arg(glassBlurSigma(GlassBlurProfile::Window, windowBlur), 0, 'f', 3);
        }
        if (parameter == QLatin1String("search")) {
            return QStringLiteral("lens=panel tint=0 adaptive=%1 frames=%2 themeFrames=%3").arg(adaptive).arg(searchFrames).arg(themeFrames);
        }
        if (parameter == QLatin1String("motion")) {
            return QStringLiteral("closingWindowFrames=%1 closingPopupFrames=%2 closingNotificationFrames=%3 closingOsdFrames=%4")
                .arg(closingWindowFrames).arg(closingPopupFrames).arg(closingNotificationFrames).arg(closingOsdFrames);
        }
        if (parameter == QLatin1String("notification-material")) {
            return QStringLiteral("r3=%1 bound=%2 requested=%3 rejected=%4 expired=%5 detached=%6 invalidated=%7 accepted=%8")
                .arg(noticeDraws).arg(noticeBindings.size()).arg(noticePolicy).arg(noticeRejected).arg(noticeExpired).arg(noticeDetached).arg(noticeInvalidated).arg(noticeAccepted);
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
        if (parameter == QLatin1String("menus")) return QString("regular=%1 bindings=%2 policy=%3 rejected=%4 expired=%5 detached=%6 ownerGone=%7 invalidated=%8 accepted=%9 queued=%10 mapped=%11 pending=%12")
            .arg(menuRegularDraws).arg(menuBindings.size()).arg(menuPolicy).arg(menuRejected).arg(menuExpired).arg(menuDetached).arg(menuOwnerGone).arg(menuInvalidated).arg(menuAccepted).arg(menuQueued).arg(menuMapped).arg(pendingMenus.rows.size());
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
        sidebar.column = sidebar.tray = nullptr;
        sidebar.pager = {};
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
        // Slide moves the workspaces behind stationary panel windows.
        // Other fullscreen effects (overview, lock transitions) own the scene.
        const auto fullscreen = effects->activeFullScreenEffect();
        if (leftLayout && target.framebuffer() && !repaint.isEmpty()
            && ((!fullscreen && !(mask & PAINT_SCREEN_TRANSFORMED))
                || (fullscreen && fullscreen == effects->findEffect(QStringLiteral("slide"))))) {
            findSidebar(view, screen, repaint);
        }
        return effects->paintScreen(target, view, mask, repaint, screen);
    }

    static bool plasmaBanner(EffectWindow *w)
    {
        return (w->isNotification() || w->isCriticalNotification())
            && w->windowClass().startsWith(QStringLiteral("plasmashell "));
    }

    bool leftClearPlate(EffectWindow *w, const RectF &face, bool catalog) const
    {
        if (!allowClear2 || !w->isDock() || w->isDeleted() || !w->surface() || !w->screen()
            || w->surface()->role() != LayerSurfaceV1Interface::role()
            || w->windowClass() != QStringLiteral("plasmashell plasmashell")
            || w->screen()->scale() != 1.25 || !effects->isEffectLoaded("saikopagerclear"))
            return false;
        // Match only the registered Saiko rail on the same output. A revealed
        // catalog owns its entire native mask, including its growing edge.
        const auto output = w->screen()->geometry();
        if (!output.contains(face.rounded()) || std::abs(face.x() - output.x() - 10) > 1)
            return false;
        if (catalog) return catalogWidths.contains(w);
        for (auto it = catalogWidths.cbegin(); it != catalogWidths.cend(); ++it) {
            if (it.key()->screen() == w->screen() && it.key()->pid() == w->pid()
                && it.value() == qRound(face.width())) return true;
        }
        return false;
    }

    bool stationaryPlate(EffectWindow *w) const
    {
        if (!leftLayout || !clearDock || !w->isDock() || w->isDeleted()
            || w->decoration() || !w->surface() || !w->screen()
            || w->surface()->role() != LayerSurfaceV1Interface::role()
            || w->windowClass() != QStringLiteral("plasmashell plasmashell")) return false;
        const auto *full = effects->activeFullScreenEffect();
        if (!full || full != effects->findEffect(QStringLiteral("slide"))) return false;
        const auto mask = scaledMask(surfaceMask(w->surface()), 1.);
        const auto b = mask.boundingRect();
        const auto output = w->screen()->geometry();
        const auto plate = b.translated(w->pos().toPoint());
        if (b.height() < 48 || b.width() > 276 || !output.contains(plate)
            || std::abs(plate.x() - output.x() - 10) > 1) return false;
        for (auto it = catalogWidths.cbegin(); it != catalogWidths.cend(); ++it) {
            if (it.key()->screen() == w->screen() && it.key()->pid() == w->pid()
                && it.value() == b.width())
                return matchesPlate(mask.translated(-b.topLeft()), b.width(), b.height(), 24.f, {}, false, false);
        }
        return false;
    }

    bool fixedSidebar(EffectWindow *w, const WindowPaintData &data) const
    {
        if (data.xTranslation() || data.yTranslation() || data.rotationAngle()
            || data.xScale() != 1 || data.yScale() != 1) return false;
        return (sidebar.column && (w == sidebar.column || w == sidebar.tray))
            || stationaryPlate(w) || (activeCarousel(w) && effects->activeFullScreenEffect()
                                     && effects->activeFullScreenEffect()==effects->findEffect(QStringLiteral("slide")));
    }

    bool supportedTransform(EffectWindow *w, int mask, const WindowPaintData &data) const
    {
        if (fixedSidebar(w, data)) return true;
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
        const bool fixed = fixedSidebar(window, data);
        if (!window->isDesktop() && !window->isFullScreen() && !window->isLockScreen()
            && (fixed || (!effects->activeFullScreenEffect() && supportedTransform(window, mask, data)))
            && target.framebuffer()) {
            if (window->isDeleted() && masks.contains(window)) {
                const auto last = masks.constFind(window);
                prepare(target, view, window, damage, last->area, last->browser, last->gtk, last->searchLayer, data);
            } else if (window->surface()) {
                MaskRegion area = window == sidebar.column ? sidebar.dock : surfaceMask(window->surface());
                bool gtk = false;
                if (area.isEmpty() && window->isPopupWindow() && !window->decoration()) {
                    area = gtkPopover(window);
                    gtk = !area.isEmpty();
                }
                const bool browser = area.isEmpty() && !window->decoration();
                if (browser) area = firefoxChrome(window);
                if (activeCarousel(window)) {
                    const auto &c=carousels[window];
                    if (!c.cards.isEmpty()) prepare(target,view,window,damage,MaskRegion(Region(Rect(c.viewport))),false,false,false,data,&c);
                } else if (!area.isEmpty() || (window->decoration() && window->decorationHasAlpha())) {
                    // Closing frames can outlive the Wayland role. Only
                    // carry eligibility established on the live layer.
                    const bool searchLayer = !window->isDeleted() && !window->decoration()
                        && window->isNormalWindow() && window->surface()->role() == LayerSurfaceV1Interface::role()
                        && window->windowClass() == QStringLiteral("saiko-search saiko-search");
                    if (!window->isDock()) masks.insert(window, Mask{area, browser, gtk, searchLayer});
                    prepare(target, view, window, damage, area, browser, gtk, searchLayer, data);
                } else {
                    masks.remove(window);
                }
            }
        }
        if(menuBindings.contains(window) && !window->isDeleted() && pending!=window
            && !(damage & view.mapToDeviceCoordinatesAligned(window->frameGeometry())).isEmpty())menuBound(window,0);
        if(noticeBindings.contains(window) && !window->isDeleted() && pending!=window
            && !(damage & view.mapToDeviceCoordinatesAligned(window->frameGeometry())).isEmpty())noticeBound(window,0);
        if(focusBindings.contains(window)&&pending!=window&&!(damage & view.mapToDeviceCoordinatesAligned(window->frameGeometry())).isEmpty())focusBound(window,0);
        if (ownsSearchMaterial(window) && pending!=window &&
            !(damage & view.mapToDeviceCoordinatesAligned(window->frameGeometry())).isEmpty())
            sendSearchMaterial(0);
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
            slidePanel = fixedSidebar(window, data) && effects->activeFullScreenEffect();
            const float alpha = std::clamp(float(data.opacity()), 0.f, 1.f);
            if (!carouselFaces.isEmpty()) {
                ++carouselFrames;
                for (const auto &f:std::as_const(carouselFaces)) {
                    shade(view,damage,window->opacity()*alpha,1.f,1.f,{},f);
                    ++carouselCards;
                }
                return effects->drawWindow(target,view,window,mask,damage,data);
            }
            const Rect area(view.mapToDeviceCoordinates(box).rounded().topLeft() + plateOffset, plateSize);
            if (lightInkPass && !drawForeground(target, view, window, mask, data, area)) {
                themeGlass = lightInkPass = false;
            }
            if (themeGlass) ++themeFrames;
            if (window == sidebar.column && sideIconDock && !sidebar.pager.isEmpty()) {
                shade(view, damage, window->opacity() * alpha, 1.f, 1.f, sidebar.pager);
                ++sidebar.pagerFrames;
            }
            const bool closing = window->isDeleted();
            const bool forced = window->data(WindowForceBlurRole).toBool();
            // Native fades (notably the OSD) don't set WindowForceBlurRole.
            // Track the actual animation in both directions, while leaving
            // ordinary changes to a live application's opacity alone.
            bool submitted=false;
            if (alpha < 1.f && (closing || forced || !application)) {
                const float weight = windowBackdropWeight(alpha, clientAlpha);
                if (closing) {
                    if (application) ++closingWindowFrames;
                    else if (window->isOnScreenDisplay()) ++closingOsdFrames;
                    else if (window->isNotification() || window->isCriticalNotification()) ++closingNotificationFrames;
                    else ++closingPopupFrames;
                }
                // A reduced capture lacks full-resolution detail. Fade over
                // KWin's own backdrop instead of upscaling it over sharp text.
                if (current->captureStep == 1)
                    submitted=shade(view, damage, window->opacity(), weight, alpha);
                else
                    submitted=shade(view, damage, window->opacity() * weight, 1.f);
            } else {
                submitted=shade(view, damage, window->opacity() * alpha, 1.f);
            }
            if(menuBindings.contains(window)&&submitted&&!window->isDeleted()) {
                if(managedMenu&&regularSubmitted&&regularPanel) ++menuRegularDraws;
                menuBound(window,managedMenu&&regularSubmitted?regularPanel:0);
            }
            if(noticeBindings.contains(window)&&!window->isDeleted()) {
                if(submitted&&managedNotice&&regularSubmitted&&regularPanel){++noticeDraws;noticeBound(window,regularPanel);}
                else noticeBound(window,0);
            }
            if(modalBindings.contains(window)&&submitted&&!window->isDeleted()){
                if(managedModal&&regularSubmitted&&modalSubmitted){++modalDraws;modalBound(window,regularPanel);}
                else if(!managedModal||!regularSubmitted)modalBound(window,0);
            }
            if(focusBindings.contains(window)&&submitted&&!window->isDeleted()){if(focusRegular&&regularSubmitted)++focusDraws;focusBound(window,focusRegular&&regularSubmitted?regularPanel:0);}
            if (ownsSearchMaterial(window) && submitted) {
                if (spotlight && regularSubmitted && regularPanel) ++searchMaterialDraws;
                sendSearchMaterial(spotlight && regularSubmitted ? regularPanel : 0);
            }
            if (lightInkPass) {
                // Floating panel shadows and controls outside the blur mask
                // still belong to Plasma. Keep the original damage there.
                const Region outside = damage - area;
                if (!outside.isEmpty()) {
                    (void)effects->drawWindow(target, view, window, mask, outside, data);
                }
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
                return;
#else
                return true;
#endif
            }
        }
        return effects->drawWindow(target, view, window, mask, damage, data);
    }

private:
    // Both surfaces belong to plasmashell and can exchange stacking order.
    // Match the native column by its position, height and inset R24 task
    // mask. A normal vertical Plasma bar must never acquire this treatment.
    void findSidebar(const RenderViewport &view, LogicalOutput *screen, Region &repaint)
    {
        const auto output = view.renderRect();
        for (auto *w : effects->stackingOrder()) {
            if (!w->isDock() || w->screen() != screen || w->isDeleted() || !w->isVisible()
                || !w->surface() || !w->windowClass().startsWith(QStringLiteral("plasmashell "))) continue;
            const auto frame = w->frameGeometry();
            if (frame.height() <= 112 && frame.width() > frame.height()
                && std::abs(output.bottom() - frame.bottom() - 10) <= 1) {
                sidebar.tray = w;
                continue;
            }
            // LayerShell rounds the logical size to whole pixels. KWin's
            // viewport can retain the fractional edge (e.g. 563 px at 125%).
            if (frame.topLeft() != output.topLeft() || std::abs(frame.height() - output.height()) > 1
                || frame.width() < 154) continue;
            const Rect rect = view.mapToDeviceCoordinates(frame).rounded() & view.deviceRect();
            if (!repaint.intersects(rect)) continue;
            auto mask = surfaceMask(w->surface());
            // A single optional pager capsule sits above the task plate.
            // Use the two native outlines, never the gap between them.
            const Region region = scaledMask(mask, 1.);
            const auto bounds = region.boundingRect();
            int bottom = bounds.top();
            Rect pager;
            for (const auto &row : region.rects()) {
                if (row.top() > bottom) {
                    const int h = bottom - bounds.top();
                    if (h < 32 || h > 48 || row.top() - bottom > 32) break;
                    const auto top = region.intersected(Rect(bounds.x(),bounds.top(),bounds.width(),h));
                    const Rect r = top.boundingRect();
                    if (!matchesPlate(top.translated(-r.topLeft()),r.width(),h,h*.5f,{},false,false)) break;
                    pager = r.translated(w->pos().toPoint());
                    mask = mask.intersected(Rect(bounds.x(),row.top(),bounds.width(),bounds.bottom()-row.top()));
                    break;
                }
                bottom = row.bottom();
            }
            const auto box = mask.boundingRect();
            const int width = qRound(box.width()), height = qRound(box.height());
            if (width != qMin(276, qRound(frame.width()) - 20) || height >= frame.height()) continue;
            const Region local = scaledMask(mask.translated(-box.topLeft()), 1.);
            if (!matchesPlate(local,width,height,24.f,{},false,false)) continue;
            sidebar.column = w;
            sidebar.dock = mask;
            sidebar.pager = pager;
            if (sidebar.tray && !frame.contains(sidebar.tray->frameGeometry())) sidebar.tray = nullptr;
            // The pager and dock share a capture. Refresh them together
            // when either changes, leaving the rest of the column untouched.
            const auto glass = view.mapToDeviceCoordinatesAligned(RectF(bounds).translated(w->pos()))
                & view.deviceRect();
            if (repaint.intersects(glass)) repaint |= glass;
            break;
        }
    }

    // Capture only the transparent client of a managed bar or KRunner.
    // Keep glyph alpha, animation opacity and the native sampling grid.
    // The theme selects the ink. Composition stays on the GPU.
    bool drawForeground(const RenderTarget &target, const RenderViewport &view, EffectWindow *window,
                        int mask, WindowPaintData &data, const Rect &area)
    {
        auto &layer = current->foreground;
        if ((!layer.tex || layer.tex->size() != plateSize) && !layer.allocate(current->format, plateSize))
            return false;
        const RenderTarget client(layer.fbo.get(), target.colorDescription());
        const RenderViewport viewport(view.mapFromDeviceCoordinates(RectF(area)), view.scale(), client, {});
        // Neighbours used to identify a logo may lie just outside damage.
        const Region local{Rect(QPoint(), plateSize)};
        GLFramebuffer::pushFramebuffer(layer.fbo.get());
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        effects->drawWindow(client, viewport, window, mask, local, data);
        const bool painted = true;
#else
        const bool painted = effects->drawWindow(client, viewport, window, mask, local, data);
#endif
        GLFramebuffer::popFramebuffer();
        return painted;
    }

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
        // Continue copying fresh pixels, but keep the initial overlap and
        // its actual strength even after the outgoing surface disappears.
        if (current->sharedFace.isEmpty()) {
            current->sharedFace = previousPopup.face;
            current->sharedStart = previousPopup.opacity;
        }
    }

    // A Gaussian before refraction, using paired linear taps. Cache weights
    // while drawing a group of lenses with the same physical blur radius.
    void weights(float sigma)
    {
        if (kernelSigma == sigma) return;
        kernelSigma = sigma;
        const auto kernel = glassBlurKernel(sigma);
        filter->setUniform("middle", kernel.middle);
        filter->setUniform("count", kernel.count);
        glUniform2fv(filter->uniformLocation("pairs[0]"), kernel.count, kernel.pairs.data());
    }

    bool soften(Strip &s, GLenum format, float sigma, const QSize &size, const Rect &visible,
                float outputScale, int stride, const Region &focusVisible = {})
    {
        s.input = s.raw.tex.get();
        if (sigma <= 0.f) {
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
        // filtering this frame. Keep the full viewport and UV grid.
        // Allow for travel, dispersion and the matte footprint. Include
        // the seven paired Gaussian taps and the bilinear sampling border.
        const Rect tile(QPoint(), size);
        // A grazing reflection can sample the opposite slope even when
        // refraction is disabled. Refresh that strip on partial repaints.
        const float reach = (smoothPlate || clearLens) && finish.z() > 0.f
            ? std::min(28.f, shape.y()*1.25f) : 0.f;
        // Popup displacement grows with the face. The extra margin covers
        // .46 of each half-axis plus the .075 rim term divided by .45
        // with dispersion. A partial redraw must refresh those samples.
        const float power = popupGlass ? std::min(1.f, .90f * lens.y() / (clearLens ? 31.f : 36.f)) : 0.f;
        const auto padding = [&](float halfAxis) {
            const float distance = 3.f * lens.y() + .5f * frost + .65f * halfAxis * power;
            return qCeil(std::max(reach, distance) * outputScale / stride) + 18;
        };
        const int padX = padding(shape.x()), padY = padding(shape.y());
        const Rect work = visible.scaled(1. / stride).roundedOut()
            .grownBy(QMargins(padX,padY,padX,padY)) & tile;
        const qint64 pixels = qint64(size.width()) * size.height();
        // A validated Focus chrome mask is a ring/strip union. Its bounding
        // rectangle covers the opaque web document and needlessly filters it
        // on every lease heartbeat. Preserve the existing UV, raw capture,
        // conservative sampling padding and two-pass ordering. Only scissor
        // filter work to the padded union; never use a stale source.
        Region workRegion(work);
        if (focusRegular && !focusVisible.isEmpty())
            workRegion = focusVisible.scaledAndRoundedOut(1. / stride)
                .grownBy(QMargins(padX,padY,padX,padY)) & tile;
        qint64 area = 0;
        for (const Rect &r : workRegion.rects()) area += qint64(r.width()) * r.height();
        const bool limit = area > 0 && 4 * area < 3 * pixels && !glIsEnabled(GL_SCISSOR_TEST)
            && workRegion.rects().size() <= 24;
        const int passes = s.input->size() == size ? 2 : 3;
        filterPixels += passes * (limit ? area : pixels);
        GLint previousBox[4];
        if (limit) {
            skippedPixels += passes * (pixels - area);
            glGetIntegerv(GL_SCISSOR_BOX, previousBox);
            glEnable(GL_SCISSOR_TEST);
        }
        auto pass = [&](Layer &dst, QVector2D step) {
            GLFramebuffer::pushFramebuffer(dst.fbo.get());
            filter->setUniform("stepUV",step);
            s.input->bind();
            if (limit) {
                for (const Rect &r : workRegion.rects()) {
                    glScissor(r.x(), size.height() - r.bottom(), r.width(), r.height());
                    vbo->draw(GL_TRIANGLE_STRIP,0,4);
                }
            } else {
                vbo->draw(GL_TRIANGLE_STRIP,0,4);
            }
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

    // GTK popovers do not always request blur. Accept only the asymmetric
    // shadow in gtk_accent.py AND its matching input region. Never expand
    // glass into a parent window, its header or an unrelated CSD shadow.
    static MaskRegion gtkPopover(EffectWindow *w)
    {
        if (!w->isWaylandClient() || !w->surface()->opaque().isEmpty()) return {};
        const auto f = w->frameGeometry();
        const auto b = w->bufferGeometry();
        // One device pixel of rounding is possible at fractional scale.
        if (std::abs(f.left() - b.left() - 11.) > 1. || std::abs(f.top() - b.top() - 9.) > 1.
            || std::abs(b.right() - f.right() - 13.) > 1. || std::abs(b.bottom() - f.bottom() - 15.) > 1.)
            return {};
        const auto input = w->surface()->input();
        const RectF hit(input.boundingRect());
        if (std::abs(hit.width() - f.width()) > 2. || std::abs(hit.height() - f.height()) > 2.
            || std::abs(hit.left() - 11.) > 2. || std::abs(hit.top() - 9.) > 2.) return {};
        RectF body = w->contentsRect();
        // Exclude the narrow arrow. With no arrow the input is a single
        // rectangle. The optical pass supplies the rounded silhouette.
        if (hit.width() > 56 && hit.height() > 32) {
            RectF core;
            for (const auto &row : input.rects()) {
                if (row.width() >= hit.width() / 2)
                    core = core.united(RectF(row));
            }
            if (core.isEmpty()) return {};
            const auto arrow = [](double size) { return size >= 10. && size <= 14.; };
            if (arrow(core.top() - hit.top())) body.setTop(body.top() + 12);
            if (arrow(hit.bottom() - core.bottom())) body.setBottom(body.bottom() - 12);
            if (arrow(core.left() - hit.left())) body.setLeft(body.left() + 12);
            if (arrow(hit.right() - core.right())) body.setRight(body.right() - 12);
        }
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
        return Region(body.rounded());
#else
        return RegionF(body);
#endif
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

    // Accept only the dedicated Search layer and its exact, conservative
    // hint. Never expand a legacy, split or perforated region. The compact
    // 72 px row loses one full cell at each end of its covered mask, so
    // take the width from the client and the visible height from the hint.
    bool matchesSpotlight(const MaskRegion &area, int clientWidth)
    {
        const QSize plate(clientWidth, qRound(area.boundingRect().height()));
        if (plate.width() < 2 * spotlightRadius || plate.width() > 8192
            || plate.height() < 2 * spotlightRadius || plate.height() > 8192) return false;
        if (plate != spotlightSize) {
            spotlightSize = plate;
            spotlightCovered = MaskRegion(SaikoCorners::mask(plate, spotlightRadius,
                                                             SaikoCorners::Mask::Covered));
        }
        return area == spotlightCovered;
    }

    void prepare(const RenderTarget &target, const RenderViewport &view, EffectWindow *w, const Region &damage,
                 MaskRegion area, bool browser, bool gtk, bool searchLayer, const WindowPaintData &data,
                 const CarouselFrame *carousel=nullptr)
    {
        carouselFaces.clear();
        managedMenu=false; managedNotice=false; focusRegular=false; managedModal=false; modalSubmitted=false; regularSubmitted=false;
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
        spotlight = searchLayer && !browser && !popup && !gtk && matchesSpotlight(area, qRound(client.width()));
        if (spotlight) area = MaskRegion(Region(Rect(QPoint(), spotlightSize)));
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
        // The left layout sends one floating R24 mask inside a tall dock.
        // Its height follows the number of task rows. Cache only that small
        // rectangle, leaving the rest of the full-height surface untouched.
        const bool sideDock = carousel || (w->isDock() && !w->decoration() && clearDock && W <= 276
            && w->frameGeometry().height() > w->frameGeometry().width()
            && W < w->frameGeometry().width() && H < w->frameGeometry().height()
            && w->windowClass().startsWith(QStringLiteral("plasmashell "))
            && matchesPlate(logical,W,H,24.f,{},false,false));
        // A registered plate has fixed 10 px margins around its buffer.
        // Match the current rounded mask as a guard, not as the identity.
        const int start = catalogWidths.value(w);
        const int end = qRound(w->frameGeometry().width()) - 20;
        const float reveal = start && start < end ? std::clamp(float(W-start)/(end-start), 0.f, 1.f) : 0.f;
        const float catalogRadius = 24.f - 8.f * reveal;
        // Registration can precede the matching wl_surface.commit by one
        // frame when the column widens. The previous R24 compact mask is
        // still this surface and clamps to zero progress.
        const bool plate = start && clearDock && leftLayout && W <= end
            && matchesPlate(logical,W,H,catalogRadius,{},false,false);
        if (start) {
            if (plate) ++catalogFrames;
            else ++catalogMisses;
        }
        const bool catalog = plate && W > start;
        const bool compact = sideDock || (plate && !catalog);
        const bool dock = w->isDock() && !compact && !catalog && !w->decoration() && std::min(W,H) <= 112;
        if (dock || runner) trackPanel(w, w->frameGeometry());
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
        // notification roles. Only match the managed Qt popup mask below.
        widget = popup && !panel && !menu && !qtMask && !w->decoration()
            && (w->isAppletPopup() || w->windowClass().startsWith(QStringLiteral("plasmashell ")));
        const bool moving = data.xScale() != 1 || data.xTranslation() || data.yTranslation();
        if (moving && panel) return;
        const bool shellGlass = panel || widget;
        const bool roundedWindow = w->window() && w->window()->borderRadius() == BorderRadius(12);
        const bool frame = w->decoration() && roundedWindow;
        // A normal floating dock is 48 px high. Tall top bars and short
        // docks can overlap in size, so also check the actual client mask.
        float radius = spotlight ? spotlightRadius : runner ? runnerRadius : panel ? (shortSide >= 48 ? 24.f : 18.f)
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
        if (plate) radius = catalogRadius;
        smoothPlate = runner || gtk || plate || sideDock || (rounded && accepts(radius));
        if (carousel) { radius=24.f; joined={}; }
        if (panel && !smoothPlate && shortSide <= 112 && !w->decoration()) {
            const float other = radius == 18.f ? 24.f : 18.f;
            if (accepts(other)) {
                radius = other;
                smoothPlate = true;
            }
        }
        if (!smoothPlate) joined = {};
        bottomShadow = smoothPlate && frame && effects->isEffectLoaded("saikot1corners");
        // Only managed surfaces use this lens. Keep window chrome, browsers
        // and third-party popup masks on their own settings.
        const bool plasmaPanel = panel && !runner && clearDock && !w->decoration()
            && w->windowClass().startsWith(QStringLiteral("plasmashell "));
        const auto bar = view.mapToDeviceCoordinatesAligned(w->frameGeometry());
        statusLens = plasmaPanel && !sideDock && W > H && std::abs(bar.top() - view.deviceRect().top()) <= 16 * view.scale();
        const bool textPopup = widget || qtMask || gtk;
        clearLens = runner || plasmaPanel || banner || textPopup;
        application = !panel && !popup;
        // KWin clips the whole window even when a client such as Dolphin
        // draws its own title bar. Clip the backdrop too, without adding
        // decoration lighting. Check the original mask before pixel rounding
        // so a toolbar or a window with a cutout keeps its own blur region.
        roundedClip = spotlight || smoothPlate || (application && roundedWindow && !w->decoration() && !browser
            && area.rects().size() == 1 && bounds.topLeft() == w->pos()
            && size == w->frameGeometry().size().toSize());
        const float rim = application ? width * (1.f + .5f * windowRefraction)
            : clearLens ? 2.f + (width-2.f) * .75f : width;
        const float bevel = tip ? std::min({shortSide / 6.f, width * (4.5f/14.f), 5.f})
                                : std::min(shortSide * .5f, rim);
        const float travel = application ? 60.f * windowRefraction
                                         : material.x() * (tip ? 4.5f : 36.f) / .90f;
        shape = QVector4D(W*.5f, H*.5f, std::min(shortSide*.5f,radius), bevel);
        // All surfaces preserve the backdrop's natural saturation.
        lens = QVector4D(bevel * (tip ? 9.f/8.f : 16.f/14.f), travel,
                         shellGlass || tip ? 0.f : 8.f/256.f, windowSaturation);
        const float reflections = material.z()/.65f;
        finish = QVector4D(0.f, 0.f, .2f*std::max(0.f,reflections-1.f), 0.f);
        if (clearLens) {
            finish.setZ(smoothPlate ? reflections * (tip ? .16f : .54f) : 0.f);
            lens.setY(travel * (31.f / 36.f));
            lens.setZ(tip ? 0.f : 3.f/256.f);
        } else if (smoothPlate) {
            finish.setZ(reflections * (application ? .27f : .12f));
        }
        // Only the window decoration and client still paint a neutral face.
        // Overlap between two menus is independent of the client's opacity.
        plateInk = (light ? 245.f : 32.f) / 255.f;
        clientAlpha = application && frame && !browser ? (light ? .72f : .68f) : 0.f;
        const bool shareablePopup = textPopup && !panel && !w->isNotification()
            && !w->isCriticalNotification() && !w->isOnScreenDisplay();
        // The entire face and its bevel sample the same Gaussian backdrop.
        // KRunner uses a panel-shaped lens but opens like other popups.
        fullLens = travel > 0.f && (!application || fullWindowGlass);
        popupGlass = popup || runner || catalog;
        float blur = catalog
            ? std::lerp(glassBlurSigma(GlassBlurProfile::Shell, material.y()),
                        glassBlurSigma(GlassBlurProfile::Popup, popupBlur),reveal)
            : popupGlass ? glassBlurSigma(GlassBlurProfile::Popup, popupBlur)
            : panel ? glassBlurSigma(GlassBlurProfile::Shell, material.y())
            : glassBlurSigma(browser ? GlassBlurProfile::Firefox : GlassBlurProfile::Window, windowBlur);
        const int halo = shellGlass && !dock ? 8 : 0;
        if (browser) {
            if (rows.size() > 3) return;
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
            area = w->window()->borderRadius().clip(area, RectF(w->frameGeometry()).translated(-w->pos()));
#else
            area = w->window()->borderRadius().clip(area, w->frameGeometry());
#endif
        }
        frost = application && !fullWindowGlass ? std::min(blur * 3.f, 48.f) : 0.f;
        // Scale the mask around the same window-local anchor as KWin blur.
        // Keep the backdrop cache on the output grid, at its final size, so
        // neither the wallpaper nor the sampling phase zooms with the menu.
        const qreal scale = data.xScale();
        RectF face = bounds;
        RectF capture = (dock || catalog) ? RectF(w->frameGeometry()) : bounds;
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
        const Region contour = roundedClip ? Region(Rect(QPoint(),plateSize))
                                           : scaledMask(localMask, view.scale() * scale);
        const Region clip = contour.translated(anchor) & damage & view.deviceRect();
        if (clip.isEmpty()) return;
        if (spotlight) ++spotlightFrames;
        if (tip) ++tipFrames;
        else if (runner) ++searchFrames;
        else if (widget) ++widgetFrames;
        else if (qtMask || menu || gtk) ++menuFrames;
        else if (application) ++windowFrames;
        if (statusLens) ++statusFrames;
        else if (plasmaPanel) ++dockFrames;
        if (sideDock) ++sideDockFrames;
        if (banner) {
            ++bannerFrames;
            if (moving) ++movingBannerFrames;
        }
        if (!program) {
            const QByteArray header = epoxy_is_desktop_gl() ? "#version 140\n" :
                "#version 300 es\nprecision highp float;\n";
            program = ShaderManager::instance()->loadShaderFromCode(header + vertexSource, header + fragmentSource);
            filter = ShaderManager::instance()->loadShaderFromCode(header + filterVertex, header + filterFragment);
            if (!epoxy_is_desktop_gl() || epoxy_gl_version() >= 32 || epoxy_has_gl_extension("GL_ARB_sync"))
                inkShader = ShaderManager::instance()->loadShaderFromCode(header + filterVertex, header + dockInkFragment);
            if (!program || !filter) {
                failed = true;
                resetMenuBindings(false);
                resetNoticeBindings(false);
                resetFocusBindings(false);resetModalBindings(false);
                carouselState(false);
                sendSearchMaterial(0);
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
        // The Search candidate never changes personal Left or another surface,
        // even if a global material preference is present. Require the exact
        // Search mask, dedicated service owner and requested compatible polarity.
        const bool searchOptIn = spotlight && ownsSearchMaterial(w)
            && searchMaterialMode==(light?2:1);
        regularPanel = SaikoMaterial::regularPanel(
            searchOptIn ? SaikoMaterial::Surface::SearchPopup : SaikoMaterial::Surface::Unsupported,
            searchOptIn, !extended, light);
        // Additive menu protocol: same R3 coefficients, separately versioned.
        // Search's pre-existing registry digest remains byte-for-byte unchanged.
        const auto exactMenuMask=[&]{
            if(W<29||H<29)return false;
            Region expected(Rect(0,14,W,H-28));
            for(int y=0;y<14;++y){const int dx=qCeil(14.-std::sqrt(y*(28.-y))+.5);if(W>2*dx){expected+=Rect(dx,y,W-2*dx,1);expected+=Rect(dx,H-1-y,W-2*dx,1);}}
            return logical==expected;
        };
        auto menuRequest=menuBindings.constFind(w);
        if(menuRequest!=menuBindings.constEnd()&&!menuLeases.current(w,menuClock.elapsed())){++menuExpired;dropMenu(w,false);menuRequest=menuBindings.constEnd();}
        const bool ownedMenu=menuRequest!=menuBindings.constEnd() && !spotlight && !browser && !gtk && !tip && !widget
            && !panel && qtMask && smoothPlate && exactMenuMask() && (menuIdentity(w)||w->isDeleted())
            && menuRequest->mode==SaikoMenuMaterial::mode(light);
        const int menuMode=SaikoMenuMaterial::regularPanel(SaikoMenuMaterial::Surface::ManagedQtMenu,menuPolicy,ownedMenu,!extended,light);
        managedMenu=menuMode!=0;
        if(managedMenu)regularPanel=menuMode;
        else if(menuRequest!=menuBindings.constEnd()){++menuInvalidated;dropMenu(w,false);}
        auto noticeRequest=noticeBindings.constFind(w);
        if(noticeRequest!=noticeBindings.constEnd()&&!noticeLeases.current(w,noticeClock.elapsed())){
            ++noticeExpired;dropNotice(w,false);noticeRequest=noticeBindings.constEnd();}
        // Exactly the existing supported native R24 banner mask, not an arbitrary notification window.
        const bool ownedNotice=noticeRequest!=noticeBindings.constEnd() && !spotlight && !managedMenu
            && banner && smoothPlate && !panel && !browser && !gtk && (noticeIdentity(w)||w->isDeleted())
            && noticeRequest->mode==SaikoNotificationMaterial::mode(light);
        const int noticeMode=SaikoNotificationMaterial::regularPanel(SaikoNotificationMaterial::Surface::NotificationBanner,noticePolicy,ownedNotice,!extended,light);
        managedNotice=noticeMode!=0;
        if(managedNotice)regularPanel=noticeMode;
        else if(noticeRequest!=noticeBindings.constEnd()){++noticeInvalidated;dropNotice(w,false);}
        auto focusRequest=focusBindings.constFind(w);
        if(focusRequest!=focusBindings.constEnd()&&!focusLeases.current(w,focusClock.elapsed())){++focusExpired;dropFocus(w,false);focusRequest=focusBindings.constEnd();}
        const bool focusExact=!spotlight&&!managedMenu&&!managedNotice&&focusRequest!=focusBindings.constEnd()&&focusRequest->mode==SaikoFocusMaterial::mode(light)&&!moving&&!roundedClip&&!popup&&!panel&&focusMaskMatches(w);
        const int focusMode=SaikoFocusMaterial::regularPanel(focusPolicy,focusExact,!extended,light);
        focusRegular=focusMode!=0;if(focusRegular)regularPanel=focusMode;
        else if(focusRequest!=focusBindings.constEnd())focusBound(w,0);
        auto modalRequest=modalBindings.constFind(w);if(modalRequest!=modalBindings.constEnd()&&!modalLeases.current(w,modalClock.elapsed())){dropModal(w,false);modalRequest=modalBindings.constEnd();}
        managedModal=modalPolicy&&modalRequest!=modalBindings.constEnd()&&!extended&&!moving&&!popup&&!spotlight&&!managedMenu&&!managedNotice&&!focusRegular&&modalRequest->mode==SaikoModalMaterial::mode(light)&&qAbs(view.scale()-1.25)<.001&&modalMaskMatches(w)&&ensureModalProgram();
        if(managedModal){auto g=modalGeometry.value(w);regularPanel=modalRequest->mode;
            // WA_TranslucentBackground plus transparent Window brush: there
            // is no client wash to compensate once this role is active.
            clientAlpha=0.f;
            const auto offset=w->pos()+QPointF(client.topLeft())-QPointF(bounds.topLeft());
            modalCta=QRectF(g.cta).translated(offset);
            modalDiscard=QRectF(g.discard).translated(offset);
            modalCancel=QRectF(g.cancel).translated(offset);
            peerResponse=QVector4D(SaikoModalMaterial::secondaryAlpha(light,g.ds),
                                    SaikoModalMaterial::secondaryAlpha(light,g.cs),
                                    SaikoModalMaterial::secondaryAlpha(light,2),
                                    SaikoModalMaterial::limit(light));
            modalTone=g.tone;modalHover=g.hover;modalPress=g.press;}else if(modalRequest!=modalBindings.constEnd())modalBound(w,0);
        if (regularPanel) blur = SaikoMaterial::regularSigma(light, material.y());
        const GLenum format = extended ? GL_RGBA16F : GL_RGBA8;
        // Capture just the bounding box of the glass, not a terminal's
        // opaque text area. Firefox already provides disjoint strips.
        Region pieces = browser ? scaledMask(logical, view.scale() * scale)
                              : (widget || dock || catalog || moving) ? Region(Rect(QPoint(), (capture.size() * view.scale()).toSize()))
                                       : Region(contour.boundingRect());
        if (pieces.isEmpty() || pieces.rects().size() > 3) return;
        // Share one scene copy and one filter pass for the pager and the dock.
        // The dock origin stays fixed for icon contrast and input coordinates.
        const bool withPager = sideDock && w == sidebar.column && !sidebar.pager.isEmpty();
        if (withPager) {
            const auto top = view.mapToDeviceCoordinates(sidebar.pager).rounded().top();
            pieces = Region(pieces.boundingRect().grownBy(QMargins(0,anchor.y()-top,0,0)));
        }
        const int extra = qRound(halo * view.scale());
        const auto expand = [extra](Rect r) { return r.grownBy(QMargins(extra,extra,extra,extra)); };

        // Align capture and filtering on one grid, including at joined edges.
        int stride = 1;
        const auto span = [&](int n) { return (n + 2*(stride-1)) & -stride; };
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
        }

        // A 4K or HDR surface can exceed the cache even with small filter
        // targets. Reduce its source on the same grid, retaining the native
        // corner pixels for antialiasing and the decoration shadow.
        const double bytes = pixels() * bpp;
        const double filterCost = 2.*bytes / (stride*stride);
        int captureStep = 1;
        while (captureStep < stride && bytes/(captureStep*captureStep)+filterCost > history.maxCost())
            captureStep *= 2;
        if (carousel && captureStep>1) return; // true-edge antialias needs raw device pixels
        const int cornerSize = roundedClip && captureStep > 1
            ? std::min({int(std::ceil(radius*view.scale())) + 1,plateSize.width()/2,plateSize.height()/2}) : 0;
        // A floating dock can move away from the screen edge and change
        // its SVG mask while resizing. Neither selects a different material.
        sideIconDock = compact;
        iconDock = compact || (plasmaPanel && !catalog && W > H && !statusLens
            && bar.center().y() > view.deviceRect().center().y());
        // The left layout also moves the tray to the bottom. Its short
        // strip is not the task grid. Drop stale results when switching
        // layouts or moving a panel back to the top of a monitor.
        const bool taskDock = !carousel && (compact || (iconDock && W >= 2 * H));
        if (!taskDock && inkProbes.remove(w)) inkState.update(w);
        themeGlass = runner || (plasmaPanel && !catalog);
        // Keep stock registration, sampling, AA, damage and icon handoff.
        // Only the lens transmission and its existing rim change.
        railClear2 = plasmaPanel && smoothPlate && (carousel
                     ? allowClear2 && W<=276 && w->screen()->scale()==1.25 && effects->isEffectLoaded("saikopagerclear")
                     : leftClearPlate(w,bounds,catalog));
        double cost = bytes/(captureStep*captureStep) + filterCost + 4.*cornerSize*cornerSize*bpp;
        const double clientBytes = double(plateSize.width()) * plateSize.height() * bpp;
        // Dark keeps the native client pass. Light remaps its neutral
        // foreground only, without modifying Plasma's shared palette.
        if (light && (captureStep != 1 || cost + clientBytes > history.maxCost())) themeGlass = false;
        lightInkPass = themeGlass && light && !carousel;
        if (lightInkPass) cost += clientBytes;
        if (cost > history.maxCost()) return;
        const Key key(w->internalId(),view.scaledRenderRect().topLeft());
        current = history.object(key);
        if (!current || current->pieces != pieces || current->format != format || current->stride != stride
            || current->captureStep != captureStep || current->cornerSize != cornerSize
            || current->halo != extra || current->browser != browser) {
            current = new Tiles{{},pieces,format,stride,captureStep,cornerSize,extra,browser};
            if (!history.insert(key, current, int(std::ceil(cost)))) return;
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
            const QPoint origin(src.x() & -stride, src.y() & -stride);
            const QSize extent(span(src.width()), span(src.height()));
            s.sample = Rect(origin - anchor, extent);
            const bool init = !s.raw.tex;
            if (init && !s.raw.allocate(format, extent / captureStep)) continue;
            if (cornerSize && !s.corners.tex
                && !s.corners.allocate(format,QSize(2*cornerSize,2*cornerSize))) continue;
            if ((init || s.source != src) && (stride > 1 || !fresh.contains(src))) {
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
            const bool canShare = shareablePopup && captureStep == 1;
            const Rect faceRect(anchor, plateSize);
            const float alpha = std::clamp(float(data.opacity()), 0.f, 1.f);
            const bool opening = canShare && !w->isDeleted() && alpha < 1.f && w->data(WindowForceBlurRole).toBool();
            // A second click can reverse the reveal before the first popup
            // has gone. Keep sharing while both closing surfaces are drawn.
            const bool reversing = canShare && w->isDeleted() && !current->sharedFace.isEmpty();
            // A live parent menu belongs behind its submenu. Applets can
            // replace one another just before the old one gets deleted.
            const bool replacing = previousPopup.closing || (previousPopup.applet && w->isAppletPopup());
            if ((opening || reversing) && replacing && previousPopup.face.intersects(faceRect)) {
                shareBackdrop(s, src, origin);
            }
            if (opening) {
                current->revealPeak = std::max(current->revealPeak, alpha);
            } else if (!reversing || alpha >= 1.f) {
                current->sharedFace = {};
                current->sharedStart = current->revealPeak = 0.f;
            }
            if (!soften(s, format, blur*view.scale()/stride, extent/stride,
                        (withPager ? src : visible.boundingRect()).translated(-origin), view.scale(), stride,
                        focusRegular ? visible.translated(-origin) : Region{})) continue;
            if (glassIcons && taskDock && lightInkPass && adaptive
                && inkShader && !w->isDeleted() && !moving) {
                auto &probe = inkProbes[w];
                if (!probe) probe = std::make_shared<DockInkProbe>(w, [this,w](const QJsonArray &row) {
                    inkState.update(w,row);
                });
                const QVector4D uv(float(anchor.x()-origin.x())/extent.width(),
                    1.f-float(anchor.y()-origin.y())/extent.height(),
                    float(plateSize.width())/extent.width(),-float(plateSize.height())/extent.height());
                // Fit the HDR transfer curve at the decision point, relative
                // to this output's SDR white. A linear render target already
                // contains light levels. The original panel pass is untouched.
                float exponent = curve.type == TransferFunction::linear ? 1.f : 2.f;
                if (curve.type == TransferFunction::PerceptualQuantizer || hlg) {
                    const double grayNits = .215 * cs.referenceLuminance();
#ifdef SAIKOT1_KWIN_LEGACY_BLUR
                    const double gray = curve.nitsToEncoded(grayNits) / white;
#else
                    const double gray = curve.whiteNitsToEncoded(grayNits) / white;
#endif
                    if (gray > 0. && gray < 1.) exponent = std::log(.215) / std::log(gray);
                }
                probe->sample(inkShader.get(),s.input,QRect(box.x(),box.y(),box.width(),box.height()),
                              uv,white,density,exponent,sideDock);
            }
            s.source = src;
            s.draw = visible;
            if (canShare) previousPopup = {key, faceRect, origin, w->isDeleted(), w->isAppletPopup(), alpha};
            pending = w;
        }
        if (pending && carousel) {
            for (const auto &card:carousel->cards) {
                const auto full=RectF(card).translated(w->pos()).rounded();
                if (view.mapToDeviceCoordinatesAligned(full).intersects(clip.boundingRect())) carouselFaces.append(full);
            }
            if (carouselFaces.isEmpty()) pending=nullptr;
        }
    }

    bool shade(const RenderViewport &view, const Region &damage, float opacity, float materialOpacity,
               float clientOpacity = 1.f, const Rect &pager = {}, const Rect &carousel = {})
    {
        const bool windowFade = clientOpacity < 1.f;
        const bool tile = !pager.isEmpty();
        const bool card = !carousel.isEmpty();
        const auto face = card ? carousel : tile ? pager : box;
        const auto dock = view.mapToDeviceCoordinates(box).rounded().translated(plateOffset);
        const Rect native = card ? Rect(view.mapToDeviceCoordinates(face).rounded().topLeft(),
                                        (face.size()*view.scale()))
                           : tile ? view.mapToDeviceCoordinates(pager).rounded() : dock;
        const auto shift = native.topLeft() - dock.topLeft();
        QMatrix4x4 projection = view.projectionMatrix();
        const QPoint origin = face.scaled(view.scale()).rounded().topLeft() + ((tile || card) ? QPoint() : plateOffset);
        projection.translate(origin.x(),origin.y());
        auto *vbo = GLVertexBuffer::streamingBuffer();
        auto *manager = ShaderManager::instance();
        auto &program=managedModal?modalProgram:this->program;
        manager->pushShader(program.get());
        program->setUniform("projection", projection);
        program->setUniform("shape", card ? QVector4D(face.width()*.5f,face.height()*.5f,24.f,shape.w())
                                  : tile ? QVector4D(face.width()*.5f,face.height()*.5f,face.height()*.5f,shape.w()) : shape);
        program->setUniform("joined", QVector4D(joined.left(), joined.top(), joined.right(), joined.bottom()));
        program->setUniform("lens", lens);
        program->setUniform("finish", finish);
        program->setUniform("pixel", float(1./view.scale()));
        program->setUniform("plateInk", plateInk);
        program->setUniform("clientAlpha", clientAlpha);
        program->setUniform("glassDensity", density);
        const int actualRegular=(spotlight||managedMenu||managedNotice||focusRegular||managedModal) && !tile && !card ? regularPanel : 0;
        program->setUniform("regularPanel",actualRegular);
        const bool actualModal=managedModal&&actualRegular>0;
        if(actualModal){
            auto shapeFor=[](const QRectF &r){return QVector4D(r.center().x(),r.center().y(),r.width()/2,r.height()/2);};
            program->setUniform("discardShape",shapeFor(modalDiscard));
            program->setUniform("cancelShape",shapeFor(modalCancel));
            program->setUniform("peerResponse",peerResponse);
            program->setUniform("modalTintBounds",QVector4D(modalCta.center().x(),modalCta.center().y(),modalCta.width()/2,modalCta.height()/2));program->setUniform("modalTintDye",QVector4D(modalTone.redF(),modalTone.greenF(),modalTone.blueF(),actualRegular==2?2.f:3.f));program->setUniform("modalTintInputState",QVector4D(modalHover?1.:0.,modalPress?1.:0.,1.,SaikoModalMaterial::darkTintInk(actualRegular)?1.:0.));}
        program->setUniform("clearLens", int(clearLens));
        program->setUniform("popupGlass", int(popupGlass));
        program->setUniform("white", white);
        program->setUniform("frost", frost);
        program->setUniform("cornerSize", current->cornerSize);
        // Preserve the real R24 face, and attenuate only where its full
        // geometry crosses the stationary carousel viewport. Noncarousel
        // draws reset all four parameters; settled cards are unchanged.
        QVector4D carouselFade;
        if (card) {
            const float viewportLeft=(dock.left()-native.left()) / view.scale();
            const float viewportRight=(dock.right()-native.left()) / view.scale();
            carouselFade=QVector4D(viewportLeft,viewportRight,
                                  std::max(0,box.left()-face.left()),
                                  std::max(0,face.right()-box.right()));
        }
        program->setUniform("carouselFade",carouselFade);
        program->setUniform("opacity", opacity);
        program->setUniform("materialOpacity", materialOpacity);
        program->setUniform("windowFade", int(windowFade));
        program->setUniform("sharedOpacity", popupBackdropShare(current->sharedStart, current->revealPeak, clientOpacity));
        const Rect shared = current->sharedFace.translated(-native.topLeft());
        program->setUniform("sharedFace", QVector4D(shared.left(), shared.top(),
                                                   shared.right(), shared.bottom()) / view.scale());
        program->setUniform("scene", 0);
        program->setUniform("original", 1);
        program->setUniform("foreground", 2);
        program->setUniform("themeGlass", int(themeGlass));
        program->setUniform("compositeClient", int(lightInkPass && !tile));
        program->setUniform("lightTheme", int(material.w() > .5f));
        program->setUniform("iconDock", int(themeGlass && iconDock));
        program->setUniform("sideIconDock", int(sideIconDock));
        const bool useClear2 = railClear2 && (themeGlass || popupGlass);
        if (useClear2) {
            ++railFrames;
            if (slidePanel) ++railSlides;
        }
        program->setUniform("railClear2", int(useClear2));
        program->setUniform("slidePanel", int(slidePanel));
        program->setUniform("panelGlint", int(statusLens || iconDock));
        if (lightInkPass && !tile) {
            glActiveTexture(GL_TEXTURE2);
            current->foreground.tex->bind();
            glActiveTexture(GL_TEXTURE0);
        }
        program->setUniform("smoothPlate", int(smoothPlate));
        program->setUniform("roundedClip", int(roundedClip));
        program->setUniform("spotlight", int(spotlight && !tile));
        program->setUniform("bottomShadow", int(bottomShadow));
        if (roundedClip) {
            const auto size = tile || card ? native.size() : plateSize;
            program->setUniform("plateSize", QVector2D(size.width(),size.height()));
        }
        bool submitted=false;
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        for (auto &s : current->strips) {
            // Only populated strips own a sample texture. The pager uses
            // the dock strip, never the two browser side slots.
            if (s.draw.isEmpty() || !s.input) continue;
            const auto part = card ? s.draw & damage & native : tile ? damage & native & s.source : s.draw & damage;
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
            const QVector4D crop(s.sample.x()-shift.x(),s.sample.y()-shift.y(),s.sample.width(),s.sample.height());
            program->setUniform("crop", crop / view.scale());
            QVector4D limits;
            if (fullLens) {
                const Rect r = s.source.translated(-native.topLeft());
                limits = QVector4D(r.left(), r.top(), r.right(), r.bottom()) / view.scale();
            }
            program->setUniform("faceBounds", limits);
            if (roundedClip || windowFade) {
                glActiveTexture(GL_TEXTURE1);
                (current->cornerSize ? s.corners : s.raw).tex->bind();
                glActiveTexture(GL_TEXTURE0);
            }
            s.input->bind();
            vbo->bindArrays();
            vbo->draw(GL_TRIANGLES, 0, count);
            submitted=true;
            if(actualModal){
                const auto covered=[&](const QRectF &action){
                    auto center=action.center()*view.scale();
                    return part.contains(native.topLeft()+center.toPoint());
                };
                if(covered(modalCta)&&covered(modalDiscard)&&covered(modalCancel))modalSubmitted=true;
            }
            vbo->unbindArrays();
            if (roundedClip || windowFade) {
                glActiveTexture(GL_TEXTURE1);
                (current->cornerSize ? s.corners : s.raw).tex->unbind();
                glActiveTexture(GL_TEXTURE0);
            }
        }
        if (lightInkPass && !tile) {
            glActiveTexture(GL_TEXTURE2);
            current->foreground.tex->unbind();
            glActiveTexture(GL_TEXTURE0);
        }
        glDisable(GL_BLEND);
        manager->popShader();
        if(submitted&&actualRegular>0)regularSubmitted=true;
        return submitted;
    }
};

KWIN_EFFECT_FACTORY_SUPPORTED(SaikoT1Glass, "saikot1glass.json",
    return effects->isOpenGLCompositing() && effects->openglContext()
        && !effects->openglContext()->isSoftwareRenderer() && effects->openglContext()->supportsBlits();)
}
#include "saikot1glass.moc"
