// SPDX-License-Identifier: GPL-2.0-or-later
// Native Qt Widgets style for KDE main windows. Keep Union in charge of the actual controls.
#include <KWindowEffects>
#include <QAbstractItemView>
#include <QApplication>
#include <QDockWidget>
#include <QFile>
#include <QFileSystemWatcher>
#include <QGraphicsItem>
#include <QGraphicsView>
#include <QLabel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLayout>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPlatformSurfaceEvent>
#include <QProxyStyle>
#include <QQuickWidget>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStyleOption>
#include <QStylePlugin>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QWindow>
#include <QDBusConnection>
#include <QElapsedTimer>
#include <QDBusServiceWatcher>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QMenu>
#include <QPushButton>
#include <QWidgetAction>
#include <qpa/qplatformwindow_p.h>
#include <wayland-client.h>
#include "menu_material.generated.h"
#include "theme.h"
#include "managedpalette.h"
#include "roundedpanel.h"
#include "configglass.h"
#include "popupglass.h"
#include "quickcontrols.h"
#include "filecontrols.h"
#include "quicklook.h"

namespace {
bool pageDialog(const QWidget *w)
{
    // KConfigDialog uses KPageDialog. Its page editors are independent views.
    return w->inherits("KPageDialog") || w->inherits("KCMShellMultiDialog");
}

bool pageNavigation(const QWidget *w)
{
    return w && (w->inherits("KDEPrivate::KPageListView") || w->inherits("KDEPrivate::KPageTreeView"))
        && pageDialog(w->window()) && !w->window()->windowFlags().testFlag(Qt::FramelessWindowHint);
}

bool fileDialog(const QWidget *window)
{
    // The portal wraps KFileWidget in its own FileDialog. Avoid matching
    // unrelated apps with this generic class name or Qt's proxy QFileDialog.
    return window->inherits("KDEPlatformFileDialog")
        || (window->inherits("FileDialog")
            && QCoreApplication::applicationName() == QLatin1String("xdg-desktop-portal-kde"));
}

bool fileList(const QWidget *w)
{
    return w && (w->inherits("KDirOperatorDetailView") || w->inherits("KDirOperatorIconView"))
        && fileDialog(w->window());
}

bool fileHeader(const QWidget *w)
{
    return w && w->inherits("QHeaderView") && fileList(w->parentWidget());
}

bool settingsHeader(const QWidget *w)
{
    return w && w->inherits("QHeaderView")
        && (pageDialog(w->window()) || w->window()->inherits("SettingsBase"));
}

bool wantsChrome(const QObject *w)
{
    const auto *window = qobject_cast<const QWidget *>(w);
    if (!window || !window->isWindow()) return false;
    // The optional Dolphin build draws its window controls inside the toolbar.
    // Other frameless clients retain ownership of their background and blur.
    if (window->windowFlags().testFlag(Qt::FramelessWindowHint))
        return window->inherits("DolphinMainWindow") && window->property("_saikot1Header").toBool();
    if (window->inherits("KMainWindow")) return true;
    if (!window->inherits("QDialog")) return false;
    return pageDialog(window) || fileDialog(window);
}

// One region for all translucent layers. Clients with their own alpha buffer
// keep ownership of the central area, including terminal profile settings.
class Chrome : public QObject
{
    Q_OBJECT
    QWidget *const window;
    bool useChromeBlur = false;
    QTimer pending;
    QRegion lastRegion;
    QMetaObject::Connection fileSelection;
private Q_SLOTS:
    void profileBlur(bool enabled)
    {
        // Konsole already applies its own blur to the whole window when enabled.
        useChromeBlur = !enabled;
        lastRegion = {};
        pending.start(0);
    }

private:
    QWidget *centralWidget() const
    {
        auto *main = qobject_cast<QMainWindow *>(window);
        return main ? main->centralWidget() : nullptr;
    }

    void updateBlur()
    {
        if (!useChromeBlur || !window->isVisible() || !window->windowHandle()) return;
        QRegion area(window->rect());
        if (window->property("_saikot1OwnAlpha").toBool()) {
            auto *content = centralWidget();
            if (content && content->isVisible()) area -= content->geometry();
        }
        if (area == lastRegion) return;
        KWindowEffects::enableBlurBehind(window->windowHandle(), !area.isEmpty(), area);
        lastRegion = area;
    }

public:
    explicit Chrome(QWidget *w) : QObject(w), window(w)
    {
        setObjectName(QStringLiteral("SaikoT1Chrome"));
        auto palette = window->palette();
        palette.setColor(QPalette::Window, QColor(theme::surface, theme::surface, theme::surface, theme::alpha));
        setGlassPalette(window, palette);
        useChromeBlur = !window->property("_saikot1OwnAlpha").toBool();
        if (!useChromeBlur) {
            // If this version cannot report the profile preference, leave blur to Konsole.
            for (auto *obj : window->findChildren<QObject *>()) {
                if (obj->metaObject()->indexOfSignal("blurSettingChanged(bool)") >= 0) {
                    connect(obj, SIGNAL(blurSettingChanged(bool)), this, SLOT(profileBlur(bool)));
                    break;
                }
            }
        }
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, [this] { updateBlur(); });
        window->installEventFilter(this);
        if (auto *content = centralWidget()) content->installEventFilter(this);
        pending.start(0);
    }

    void watchFileSelection(QAbstractItemView *view)
    {
        // KIO can select just column zero on startup. When it drops that
        // partial selection Qt invalidates only the name, leaving stale
        // paint on the rest of the row. The style owns only the repaint.
        disconnect(fileSelection);
        if (!view->selectionModel() || view->selectionBehavior() != QAbstractItemView::SelectRows) return;
        fileSelection = connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [viewport = QPointer<QWidget>(view->viewport())](const QItemSelection &added, const QItemSelection &removed) {
                if (!viewport) return;
                for (const auto *changes : {&added, &removed}) {
                    for (const auto &range : *changes) {
                        if (range.left() == 0 && range.right() == 0) {
                            viewport->update();
                            return;
                        }
                    }
                }
            });
    }

    void detach()
    {
        pending.stop();
        if (useChromeBlur && window->windowHandle())
            KWindowEffects::enableBlurBehind(window->windowHandle(), false);
        restoreGlassPalette(window);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::WinIdChange:
            lastRegion = {};
            if (auto *content = centralWidget(); watched == window && content)
                content->installEventFilter(this);
            pending.start(0);
            break;
        case QEvent::Resize:
        case QEvent::Move:
        case QEvent::LayoutRequest:
        case QEvent::WindowStateChange:
            if (!pending.isActive()) pending.start(0);
            break;
        default: break;
        }
        return false;
    }
};

// Dolphin scrolls both icons and details beneath a fixed toolbar. Keep the
// inner corner above the scrolling viewport and its separately drawn header.
class FileCorner final : public QWidget
{
    void place()
    {
        move(isRightToLeft() ? parentWidget()->width() - width() : 0, 0);
    }

    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutDirectionChange)
            place();
        return false;
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto *view = qobject_cast<QGraphicsView *>(parentWidget());
        if (!view || view->viewport()->palette().base().color().alpha() == 255) return;
        const auto chrome = window()->palette().window().color();
        if (!chrome.alpha() || chrome.alpha() == 255) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (isRightToLeft()) {
            p.translate(width(), 0);
            p.scale(-1, 1);
        }
        constexpr int r = theme::headerRadius;
        QPainterPath corner;
        // Let the widget clip the straight edges on fractional scales.
        // Only the arc should receive antialiasing.
        corner.moveTo(-1, -1);
        corner.lineTo(r, -1);
        corner.lineTo(r, 0);
        corner.arcTo(0, 0, 2*r, 2*r, 90, 90);
        corner.lineTo(-1, r);
        corner.closeSubpath();
        // Replace the canvas with the toolbar tint, without stacking two
        // translucent fills at the edge or applying a jagged widget mask.
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillPath(corner, chrome);
    }

public:
    explicit FileCorner(QWidget *view) : QWidget(view)
    {
        setObjectName(QStringLiteral("SaikoT1FileCorner"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFixedSize(theme::headerRadius, theme::headerRadius);
        view->installEventFilter(this);
        place();
        show();
    }
};

// Native menu registration is gated by the authoritative private desktop profile.
// KWin independently validates policy; no broad Qt class or title matching.
class MenuMaterialClient final : public QObject {
    Q_OBJECT
    static constexpr auto path=SaikoMenuMaterial::path;
    static constexpr auto api=SaikoMenuMaterial::api;
    static constexpr auto digest=SaikoMenuMaterial::digest;
    struct State { uint surface=0,epoch=0; int ack=-1; QPointer<QMenu> menu; QPalette original,changed; QElapsedTimer lease; bool applied=false; };
    QHash<QMenu *,State> states;
    uint epoch=0;
    uint authorityEpoch=0;
    bool authority=false;
    uint nextEpoch(){if(!++epoch)++epoch;return epoch;}
    static uint surfaceId(QMenu *w) {
        auto *window=w->windowHandle(); if(!window)return 0;
        auto *native=window->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
        return native&&native->surface()?wl_proxy_get_id(reinterpret_cast<wl_proxy *>(native->surface())):0;
    }
    void restore(State &s) {
        if(!s.applied||!s.menu)return; auto p=s.menu->palette();QPalette restored;
        for(auto g:{QPalette::Active,QPalette::Inactive,QPalette::Disabled})for(auto r:{QPalette::Text,QPalette::WindowText,QPalette::ButtonText})
            if(s.changed.brush(g,r)!=s.original.brush(g,r)&&p.brush(g,r)==s.changed.brush(g,r))restored.setBrush(g,r,s.original.brush(g,r));
        s.applied=false;const auto mask=restored.resolveMask();if(!mask)return;
        const auto flags=(p.resolveMask()&~mask)|(s.original.resolveMask()&mask);p=restored.resolve(p);p.setResolveMask(flags);
        s.menu->setPalette(p);s.menu->update();
    }
    void detach(const State &s) {
        if(!s.surface||!s.epoch)return;
        auto m=QDBusMessage::createSignal(path,api,"Detach");
        m << uint(QCoreApplication::applicationPid()) << s.surface << s.epoch << QString::fromLatin1(digest);
        QDBusConnection::sessionBus().send(m);
    }
    void request(QMenu *w,uint ticket,int tries) {
        auto it=states.find(w);if(it==states.end()||!it->menu||!w->isVisible()||it->epoch!=ticket)return;
        if(it->ack>0&&it->lease.isValid()&&it->lease.elapsed()>SaikoMenuMaterial::expiryMs){it->ack=0;restore(it.value());}
        const uint id=surfaceId(w);
        if(it->surface&&id!=it->surface){detach(it.value());it->ack=0;restore(it.value());it->epoch=nextEpoch();ticket=it->epoch;}
        it->surface=id;
        if(id) {
            auto m=QDBusMessage::createSignal(path,api,"Request");
            m << uint(QCoreApplication::applicationPid()) << it->surface << ticket << SaikoMenuMaterial::mode(theme::text<128) << QString::fromLatin1(digest);
            QDBusConnection::sessionBus().send(m);
        }
        QTimer::singleShot(tries>0?300:900,this,[this,w,ticket,tries]{request(w,ticket,qMax(0,tries-1));});
    }
private Q_SLOTS:
    void profile(const QString &json) {
        ++authorityEpoch;
        const auto v=QJsonDocument::fromJson(json.toUtf8()).object().value(QString::fromLatin1(SaikoMenuMaterial::preference));
        const bool next=v.isBool()&&v.toBool();
        if(!next&&authority)clear();
        authority=next;
    }
    void bound(uint surface,uint ticket,int mode,const QString &token) {
        if(token!=QString::fromLatin1(digest))return;
        for(auto &s:states) {
            if(!s.menu||s.surface!=surface||s.epoch!=ticket||!s.menu->isVisible())continue;
            if(mode!=SaikoMenuMaterial::mode(theme::text<128)){if(s.ack>0)qInfo("Saiko QMenu ACK fallback");s.ack=0;restore(s);return;}
            s.lease.restart();if(s.ack==mode)return; s.ack=mode;
            // Preserve explicit coloured app roles; only neutral inherited ink
            // is adapted once the compositor has actually submitted R3.
            s.original=s.menu->palette();auto p=s.original;
            for(auto g:{QPalette::Active,QPalette::Inactive})for(auto r:{QPalette::Text,QPalette::WindowText,QPalette::ButtonText}){
                auto c=p.color(g,r);if(c.saturation()>32||c.alpha()!=255)continue;
                const int ink=SaikoMenuMaterial::normalInk(theme::text<128); p.setColor(g,r,QColor(ink,ink,ink));
            }
            s.changed=p;s.applied=p!=s.original;if(s.applied)s.menu->setPalette(p);
            s.menu->update(); qInfo("Saiko QMenu ACK mode=%d",mode);return;
        }
    }
public:
    MenuMaterialClient() {
        auto bus=QDBusConnection::sessionBus();
        bus.connect("org.kde.KWin",path,api,"Bound",this,SLOT(bound(uint,uint,int,QString)));
        bus.connect("org.saiko.T1","/SaikoT1","org.saiko.T1","StateChanged",this,SLOT(profile(QString)));
        auto *profileWatch=new QDBusServiceWatcher("org.saiko.T1",bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(profileWatch,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){authority=false;clear();queryProfile();});
        queryProfile();
        auto *watch=new QDBusServiceWatcher("org.kde.KWin",bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(watch,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){clear();});
    }
    void queryProfile() {
        const auto ticket=++authorityEpoch;auto bus=QDBusConnection::sessionBus();
        auto m=QDBusMessage::createMethodCall("org.saiko.T1","/SaikoT1","org.saiko.T1","GetState");
        auto *w=new QDBusPendingCallWatcher(bus.asyncCall(m,1000),this);
        connect(w,&QDBusPendingCallWatcher::finished,this,[this,ticket](QDBusPendingCallWatcher *w){
            QDBusPendingReply<QString> reply=*w;
            if(ticket==authorityEpoch&&!reply.isError())profile(reply.value());
            w->deleteLater();
        });
    }
    ~MenuMaterialClient() override {clear();}
    bool confirmed(const QWidget *w) const {
        auto *m=qobject_cast<const QMenu *>(w);if(!m)return false;
        auto i=states.constFind(const_cast<QMenu *>(m));
        return i!=states.constEnd()&&i->ack==SaikoMenuMaterial::mode(theme::text<128)&&i->lease.isValid()&&i->lease.elapsed()<=SaikoMenuMaterial::expiryMs;
    }
    void clear(){for(auto &s:states){detach(s);restore(s);}states.clear();}
    void event(QObject *object,QEvent *event) {
        // A QWindow may destroy/recreate its Wayland surface while the QMenu
        // remains visible. Even a reused numeric wl_surface id is a new epoch.
        if(event->type()==QEvent::PlatformSurface){
            auto *window=qobject_cast<QWindow *>(object);
            if(window&&static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType()==QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed){
                for(auto it=states.begin();it!=states.end();++it){
                    if(!it->menu||it->menu->windowHandle()!=window)continue;
                    detach(it.value());it->surface=0;it->ack=0;restore(it.value());it->epoch=nextEpoch();
                    auto *menu=it.key();const auto ticket=it->epoch;
                    QTimer::singleShot(0,this,[this,menu,ticket]{request(menu,ticket,6);});
                }
            }
        }
        auto *w=qobject_cast<QMenu *>(object);if(!w)return;
        if(event->type()==QEvent::Hide||event->type()==QEvent::Destroy){auto i=states.find(w);if(i!=states.end()){detach(i.value());if(event->type()==QEvent::Hide)restore(i.value());states.erase(i);}return;}
        if(event->type()!=QEvent::Show || !authority
           || !w->isWindow()||w->windowType()!=Qt::Popup||!w->testAttribute(Qt::WA_TranslucentBackground)
           ||w->testAttribute(Qt::WA_StyleSheetTarget)||w->style()!=QApplication::style()||!w->mask().isEmpty())return;
        if(states.contains(w))return;
        State next; next.menu=w;next.epoch=nextEpoch();
        states.insert(w,next); const uint ticket=next.epoch;
        connect(w,&QObject::destroyed,this,[this,w]{states.remove(w);});
        QTimer::singleShot(0,this,[this,w,ticket]{request(w,ticket,6);});
    }
};

class SaikoT1 : public QProxyStyle
{
    bool leaving = false;
    bool hasOverlayStatus = false;
    const bool baseUnion;
    PopupGlass popups;
    MenuMaterialClient menuMaterial;
    mutable Tabs tabs;
    QHash<QQuickWindow *, ConfigGlass *> configs;
    QFileSystemWatcher *materials = nullptr;
    // Unknown background (early startup or no wallpaper provider).
    static constexpr int paper = 255 - theme::ink;
    static constexpr int fallbackAlpha = 102;
    int canvasAlpha = fallbackAlpha;

    void readMaterial()
    {
        const auto dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        if (dir.isEmpty()) return;
        const QString path = dir + QStringLiteral("/saiko-t1-material.json");
        if (!materials) {
            materials = new QFileSystemWatcher(this);
            connect(materials, &QFileSystemWatcher::fileChanged, this, [this] {
                QTimer::singleShot(30, this, [this] { if (!leaving) readMaterial(); });
            });
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return;
        if (!materials->files().contains(path)) materials->addPath(path);
        const auto root = QJsonDocument::fromJson(file.read(65536)).object();
        const auto levels = root.value(theme::ink ? QStringLiteral("SaikoT1Dark")
                                                  : QStringLiteral("SaikoT1Light")).toObject();
        if (levels.isEmpty()) return;
        // A window can straddle differently scaled displays. Keep its file
        // labels readable on both without repainting while it moves.
        int next = levels.value("contentLayer").toInt(fallbackAlpha);
        for (auto v : levels)
            if (v.isObject()) next = qMax(next, v.toObject().value("contentLayer").toInt(fallbackAlpha));
        // Keep the working area denser than navigation even on a quiet
        // wallpaper. A brighter scene may still request more contrast.
        next = qBound(theme::paperLayer, next, fallbackAlpha);
        if (next == canvasAlpha) return;
        canvasAlpha = next;
        for (auto *config : configs) config->setLayer(next);
        for (auto *w : QApplication::allWidgets()) {
            if (!w->property("_saikot1FileAlpha").isValid()) continue;
            auto palette = w->palette();
            const QColor previous(paper, paper, paper, w->property("_saikot1FileAlpha").toInt());
            for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
                if (palette.brush(group, QPalette::Base) == QBrush(previous))
                    palette.setColor(group, QPalette::Base, QColor(paper, paper, paper, next));
            }
            w->setProperty("_saikot1FileAlpha", next);
            if (palette != w->palette()) setGlassPalette(w, palette);
        }
    }

    static void navigatorSpacing(QWidget *nav, bool restore = false)
    {
        auto *layout = nav->layout();
        if (!layout) return;
        const auto old = nav->property("_saikot1NavInset");
        const QMargins margins = layout->contentsMargins();
        // Only adjust the stock zero-margin layout. The text editor has
        // its own frame and must stay aligned with the file canvas.
        if (old.isValid() ? margins != old.value<QMargins>() : !margins.isNull()) return;
        int lead = restore ? 0 : theme::inset / 2;
        for (auto *child : nav->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)) {
            if (child->inherits("KUrlComboBox") && !child->isHidden()) lead = 0;
        }
        const auto inset = nav->isRightToLeft() ? QMargins(0, 0, lead, 0) : QMargins(lead, 0, 0, 0);
        if (margins == inset) return;
        nav->setProperty("_saikot1NavInset", lead ? QVariant::fromValue(inset) : QVariant());
        layout->setContentsMargins(inset);
    }

    static void fileCorner(QWidget *view, bool remove = false)
    {
        auto *corner = view->findChild<QWidget *>(QStringLiteral("SaikoT1FileCorner"), Qt::FindDirectChildrenOnly);
        if (remove) {
            if (corner) {
                corner->hide();
                corner->setObjectName({});
                corner->deleteLater();
            }
        } else if (!corner && wantsChrome(view->window()) && !view->window()->property("_saikot1OwnAlpha").toBool()) {
            new FileCorner(view);
        }
    }

    static bool paintStatusBacking(QWidget *bar)
    {
        // Dolphin's compact summary floats over its file scene. Its text
        // is a separate child. Full-width bars, custom palettes and unknown
        // scenes keep their own painting.
        auto *host = bar->parentWidget();
        if (!host || !host->inherits("DolphinViewContainer") || !host->layout()
            || host->layout()->indexOf(bar) >= 0 || bar->testAttribute(Qt::WA_SetPalette)
            || !wantsChrome(bar->window())
            || bar->window()->property("_saikot1OwnAlpha").toBool()) return false;
        for (auto *view : host->findChildren<QGraphicsView *>()) {
            if (!view->inherits("KItemListContainerViewport") || !view->isVisible()) continue;
            auto *canvas = view->viewport();
            const QRect rect(bar->mapTo(host, QPoint()) - canvas->mapTo(host, QPoint()), bar->size());
            if (!canvas->rect().contains(rect)) continue;
            const auto objects = view->items(rect, Qt::IntersectsItemBoundingRect);
            if (objects.size() == 1) {
                const auto *background = objects.first()->toGraphicsObject();
                return background && background->inherits("KItemListView");
            }
            auto *label = bar->findChild<QLabel *>();
            if (objects.isEmpty() || !label || !label->isVisible() || label->text().isEmpty()) return false;
            // An icon or a row can scroll behind the text. Cover it fully.
            // Only the inside corner is free, the other three meet an edge.
            const int r = theme::radius;
            const bool rtl = bar->layoutDirection() == Qt::RightToLeft;
            QPainter p(bar);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(theme::canvas, theme::canvas, theme::canvas));
            p.drawRoundedRect(bar->rect().adjusted(rtl ? 0 : -r, 0, rtl ? r : 0, r), r, r);
            return true;
        }
        return false;
    }

    static void skipWindowFill(QWidget *w)
    {
        if (!w || !w->autoFillBackground() || w->backgroundRole() != QPalette::Window) return;
        const auto brush = w->palette().window();
        if (brush.style() == Qt::SolidPattern && brush.color().rgb() == qRgb(theme::surface, theme::surface, theme::surface)) {
            w->setProperty("_saikot1AutoFill", true);
            w->setAutoFillBackground(false);
        }
    }

    // Expose the glass behind native navigation and data views. Documents,
    // popups, custom palettes and model-provided background brushes stay intact.
    static void glassView(QAbstractItemView *view)
    {
        if (!view || !wantsChrome(view->window()) || view->window()->property("_saikot1OwnAlpha").toBool()
            || view->inherits("KFilePlacesView") || pageNavigation(view) || fileList(view)
            || view->testAttribute(Qt::WA_StyleSheetTarget)) return;
        auto *vp = view->viewport();
        if (!vp || vp->testAttribute(Qt::WA_StyleSheetTarget)) return;
        const bool header = view->inherits("QHeaderView") && vp->backgroundRole() == QPalette::Button;
        if (!header && vp->backgroundRole() != QPalette::Base) return;
        const int gray = header ? theme::surface : theme::canvas;
        const auto palette = vp->palette();
        for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
            if (palette.brush(group, vp->backgroundRole()) == QBrush(QColor(gray, gray, gray))) continue;
            // A model or the application may install a new brush after Show.
            if (view->property("_saikot1GlassView").toBool() && vp->property("_saikot1AutoFill").toBool()) {
                view->setProperty("_saikot1GlassView", QVariant());
                vp->setProperty("_saikot1AutoFill", QVariant());
                vp->setAutoFillBackground(true);
                view->update();
            }
            return;
        }
        if (!vp->autoFillBackground()) return;
        vp->setProperty("_saikot1AutoFill", true);
        vp->setAutoFillBackground(false);
        view->setProperty("_saikot1GlassView", true);
    }

    static void watchFileList(QWidget *w)
    {
        if (auto *view = qobject_cast<QTreeView *>(w)) {
            if (auto *chrome = w->window()->findChild<Chrome *>(QStringLiteral("SaikoT1Chrome"), Qt::FindDirectChildrenOnly))
                chrome->watchFileSelection(view);
        }
    }

    static void stylePlaces(QWidget *w)
    {
        const auto *host = w->window();
        if (!(fileDialog(host) || host->inherits("KMainWindow")) || w->autoFillBackground()
            || !wantsChrome(host) || host->property("_saikot1OwnAlpha").toBool()
            || w->testAttribute(Qt::WA_StyleSheetTarget)) return;
        // KIO mixes 40% Window into its group title, ignoring the
        // backdrop. This transparent view only uses Window as a tint.
        // Leave Base transparent and normal item text untouched.
        auto palette = w->palette();
        if (palette.window().style() != Qt::SolidPattern
            || palette.window().color().rgb() != qRgb(theme::surface, theme::surface, theme::surface)) return;
        const int tint = theme::ink == 0 ? 96 : 224;
        palette.setColor(QPalette::Window, QColor(tint, tint, tint));
        setGlassPalette(w, palette);
    }

    static void drawFileField(const QStyleOption *o, QPainter *p)
    {
        const int stroke = !(o->state & State_Enabled) ? 16 : keyboardFocus(o) ? visualFocusAlpha
            : o->state & (State_HasFocus | State_MouseOver | State_On) ? theme::pressed : theme::divider;
        const int fill = 255 - theme::ink;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        roundedPanel(p, o->rect, theme::radius, QColor(fill, fill, fill, theme::field),
                     QColor(theme::ink, theme::ink, theme::ink, stroke));
        p->restore();
    }

    static void drawRow(const QStyleOption *o, QPainter *p, const QRectF &box)
    {
        const bool hover = o->state & State_MouseOver;
        const bool selected = o->state & State_Selected;
        const bool focus = keyboardFocus(o);
        if (!hover && !selected && !focus) return;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const int alpha = selected ? (hover ? theme::both : theme::selected) : theme::hover;
        const int edge = focus ? visualFocusAlpha : 0;
        roundedPanel(p, box, theme::radius, controlWash(alpha),
                     QColor(theme::ink, theme::ink, theme::ink, edge));
        p->restore();
    }

    void showConfig(QObject *object)
    {
        auto *quick = qobject_cast<QQuickWidget *>(object);
        if (quick) {
            auto *host = quick->window();
            if (!wantsChrome(host) || host->property("_saikot1OwnAlpha").toBool()
                || !(host->inherits("SettingsBase") || host->inherits("KCMShellMultiDialog")
                    || (quick->parentWidget() && quick->parentWidget()->inherits("QmlConfigModuleWidget")))) return;
            if (auto *module = quick->parentWidget(); module && module->inherits("QmlConfigModuleWidget"))
                skipWindowFill(module);
        } else if (!object->inherits("PlasmaQuick::ConfigView")) return;
        auto *window = quick ? quick->quickWindow() : qobject_cast<QQuickWindow *>(object);
        if (!window) return;
        auto *&config = configs[window];
        if (!config) {
            config = new ConfigGlass(window, quick);
            config->setLayer(canvasAlpha);
            connect(config, &QObject::destroyed, this, [this, window] { configs.remove(window); });
            // The context map above now contains the exact registered scene.
            // Native QQC2 might already have cached initial Button textures.
            QTimer::singleShot(0, config, [window] { QuickControls::refreshSecondaryActions(window->contentItem()); });
        }
        config->show();
    }
public:
    explicit SaikoT1(QStyle *base, bool useUnion = true) : QProxyStyle(base), baseUnion(useUnion) {}

    void polish(QApplication *app) override
    {
        leaving = false;
        QProxyStyle::polish(app);
        readMaterial();
        app->installEventFilter(this);
        for (auto *w : app->allWindows())
            if (w->isVisible()) showConfig(w);
    }

    void unpolish(QApplication *app) override
    {
        leaving = true;
        delete materials;
        materials = nullptr;
        app->removeEventFilter(this);
        menuMaterial.clear();
        popups.detach();
        tabs.clear();
        for (auto *config : configs.values()) {
            config->detach();
            delete config;
        }
        QProxyStyle::unpolish(app);
    }

    void unpolish(QWidget *w) override
    {
        const bool wasLeaving = leaving;
        leaving = true;
        if (w->inherits("DolphinUrlNavigator")) navigatorSpacing(w, true);
        if (w->inherits("KItemListContainerViewport")) fileCorner(w, true);
        if (w->property("_saikot1SmoothItems").toBool()) {
            if (auto *view = qobject_cast<QGraphicsView *>(w))
                view->setRenderHint(QPainter::SmoothPixmapTransform, false);
            w->setProperty("_saikot1SmoothItems", QVariant());
        }
        if (w->isWindow()) {
            PopupGlass::unpolish(w);
            if (auto *chrome = w->findChild<Chrome *>(QStringLiteral("SaikoT1Chrome"), Qt::FindDirectChildrenOnly)) {
                chrome->detach();
                delete chrome;
            }
        }
        restoreGlassPalette(w);
        const QVariant minimum = w->property("_saikot1DockMinimum");
        if (minimum.isValid()) {
            if (w->minimumWidth() == theme::sidebarMin) w->setMinimumWidth(minimum.toInt());
            w->setProperty("_saikot1DockMinimum", QVariant());
        }
        if (w->property("_saikot1GlassView").isValid()) w->setProperty("_saikot1GlassView", QVariant());
        if (w->property("_saikot1AutoFill").toBool()) {
            w->setAutoFillBackground(true);
            w->setProperty("_saikot1AutoFill", QVariant());
        }
        if (w->property("_saikot1Alternating").toBool()) {
            if (auto *view = qobject_cast<QAbstractItemView *>(w)) view->setAlternatingRowColors(true);
            w->setProperty("_saikot1Alternating", QVariant());
        }
        QProxyStyle::unpolish(w);
        leaving = wasLeaving;
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (leaving) return QProxyStyle::eventFilter(watched, event);
        if ((event->type() == QEvent::Show || event->type() == QEvent::LayoutRequest)
            && watched->inherits("DolphinUrlNavigator"))
            navigatorSpacing(static_cast<QWidget *>(watched));
        if ((event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
            && saikot1Preview::handle(watched, static_cast<QKeyEvent *>(event))) return true;
        // The file picker and Places viewport are deliberately transparent.
        // Paint just one wash behind their delegates, inside Qt's damage clip.
        if (event->type() == QEvent::Paint && watched->isWidgetType() && watched->parent()
            && (watched->parent()->inherits("KFilePlacesView") || watched->parent()->inherits("KDirOperatorDetailView")
                || watched->parent()->inherits("KDirOperatorIconView"))) {
            auto *view = qobject_cast<QAbstractItemView *>(watched->parent());
            if (view && watched == view->viewport() && !view->viewport()->autoFillBackground()
                && wantsChrome(view->window()) && !view->window()->property("_saikot1OwnAlpha").toBool()
                && !view->testAttribute(Qt::WA_StyleSheetTarget)) {
                const bool places = view->inherits("KFilePlacesView");
                if ((places && !view->window()->property("_saikot1Header").toBool()) || fileList(view)) {
                    const int paper = 255 - theme::ink;
                    QPainter brush(view->viewport());
                    brush.fillRect(view->viewport()->rect(), QColor(paper, paper, paper,
                                                        places ? theme::sidebar : canvasAlpha));
                }
            }
        }
        if (hasOverlayStatus && event->type() == QEvent::Paint && watched->inherits("DolphinStatusBar")
            && paintStatusBacking(static_cast<QWidget *>(watched))) return true;
        if (baseUnion) { popups.event(watched, event); menuMaterial.event(watched, event); }
        if (event->type() == QEvent::Show && (watched->isWindowType() || watched->inherits("QQuickWidget")))
            showConfig(watched);
        // A tab, toolbar or dock can request a native handle before Polish.
        // Set the alpha format before that first request. Terminals opt into
        // their own alpha later, when the profile has been read.
        const bool pageSetup = event->type() == QEvent::ChildAdded && watched->isWidgetType()
            && (watched->inherits("SettingsBase") || watched->inherits("KPageDialog")
                || (static_cast<QChildEvent *>(event)->child()->isWidgetType()
                    && watched->inherits("KMainWindow") && !watched->inherits("Konsole::MainWindow")
                    && QCoreApplication::applicationName() != QLatin1String("konsole")));
        if ((pageSetup || event->type() == QEvent::Polish) && wantsChrome(watched)) {
            auto *w = static_cast<QWidget *>(watched);
            if (!w->property("_saikot1OwnAlpha").isValid()) {
                const bool ownsAlpha = w->testAttribute(Qt::WA_TranslucentBackground);
                w->setProperty("_saikot1OwnAlpha", ownsAlpha);
                if (ownsAlpha) return QProxyStyle::eventFilter(watched, event);
                w->setAttribute(Qt::WA_TranslucentBackground);
                w->setAttribute(Qt::WA_NoSystemBackground, false);
            }
        }
        // Change only the navigation viewport in KPageDialog. Previews and
        // graphics or text editors in dialogs keep their own opaque Base.
        if (event->type() == QEvent::Show || event->type() == QEvent::PaletteChange) {
            auto *w = qobject_cast<QWidget *>(watched);
            if (w && event->type() == QEvent::PaletteChange && w->parentWidget()
                && w->parentWidget()->property("_saikot1GlassView").toBool()) {
                auto *view = qobject_cast<QAbstractItemView *>(w->parentWidget());
                if (view && view->viewport() == w) glassView(view);
            }
            if (w && event->type() == QEvent::Show) {
                if (w->inherits("KItemListContainerViewport") && materials && materials->files().isEmpty())
                    readMaterial();
                if (auto *view = qobject_cast<QAbstractItemView *>(w)) glassView(view);
                if (w->inherits("KFilePlacesView")) stylePlaces(w);
                else if (fileList(w)) watchFileList(w);
                else if (w->inherits("KItemListContainerViewport")) fileCorner(w);
            }
            // Dolphin paints alternating rows itself, using AlternateBase
            // from the graphics view *over* the translucent file canvas.
            // Repainting even the same tint would double the opacity.
            const bool dolphinRows = w && w->inherits("KItemListContainerViewport");
            if (w && (w->backgroundRole() == QPalette::Base || dolphinRows)) {
                const bool navigation = pageNavigation(w->parentWidget());
                const bool canvas = (qobject_cast<QGraphicsView *>(w) || qobject_cast<QGraphicsView *>(w->parentWidget()))
                    && w->window()->inherits("KMainWindow");
                if ((!navigation && !canvas) || !wantsChrome(w->window())
                    || w->window()->property("_saikot1OwnAlpha").toBool())
                    return QProxyStyle::eventFilter(watched, event);
                auto palette = w->palette();
                auto color = palette.base().color();
                const bool tintBase = w->backgroundRole() == QPalette::Base && palette.base().style() == Qt::SolidPattern
                    && color.rgb() == qRgb(theme::canvas, theme::canvas, theme::canvas)
                    && color.alpha() == 255;
                const bool clearRows = dolphinRows && palette.alternateBase().color().alpha() != 0
                    && !palette.isBrushSet(QPalette::Active, QPalette::AlternateBase);
                // Dolphin derives paths, dates and hidden names from 70%
                // Text + 30% Base. Compensate only for our neutral palette,
                // leaving disabled text and user-defined colours untouched.
                const bool fileInk = dolphinRows && palette.text() == palette.windowText()
                    && palette.text().style() == Qt::SolidPattern && palette.text().color().alpha() == 255
                    && palette.text().color().rgb() == qRgb(theme::text, theme::text, theme::text);
                if (tintBase || clearRows || fileInk) {
                    if (tintBase) {
                        color = QColor(paper, paper, paper, navigation ? theme::sidebar : canvasAlpha);
                        if (!navigation) w->setProperty("_saikot1FileAlpha", canvasAlpha);
                        palette.setColor(QPalette::Base, color);
                    }
                    if (clearRows) palette.setColor(QPalette::AlternateBase, Qt::transparent);
                    if (fileInk) {
                        const int value = theme::ink ? 255 : 16;
                        for (auto group : {QPalette::Active, QPalette::Inactive})
                            if (palette.color(group, QPalette::Text) == QColor(theme::text, theme::text, theme::text))
                                palette.setColor(group, QPalette::Text, QColor(value, value, value));
                    }
                    setGlassPalette(w, palette);
                }
            }
        }
        return QProxyStyle::eventFilter(watched, event);
    }

    void polish(QWidget *w) override
    {
        QProxyStyle::polish(w);
        if (w->isVisible() && w->inherits("DolphinUrlNavigator")) navigatorSpacing(w);
        if (w->inherits("DolphinStatusBar")) hasOverlayStatus = true;
        // Dolphin caches the hover background in logical pixels. Filter it
        // when the viewport scales it to the output, including after a move
        // between screens. Leave document and image canvases alone.
        if (w->inherits("KItemListContainerViewport")) {
            if (w->isVisible()) fileCorner(w);
            if (auto *view = qobject_cast<QGraphicsView *>(w);
                view && !view->renderHints().testFlag(QPainter::SmoothPixmapTransform)) {
                view->setRenderHint(QPainter::SmoothPixmapTransform);
                view->setProperty("_saikot1SmoothItems", true);
            }
        }
        if (w->isVisible() && w->inherits("QQuickWidget")) showConfig(w);
        if (w->isWindow() && wantsChrome(w)) {
            if (!w->findChild<QObject *>(QStringLiteral("SaikoT1Chrome"), Qt::FindDirectChildrenOnly))
                new Chrome(w);
        } else if (auto *view = qobject_cast<QAbstractItemView *>(w); view && (fileList(w) || fileHeader(w) || settingsHeader(w))) {
            // Expose the one window surface under the file list and its empty
            // space. Leave preview delegates, editors and other views alone.
            if (w->isVisible() && fileList(w)) watchFileList(w);
            if (view->viewport()->autoFillBackground()) {
                view->viewport()->setProperty("_saikot1AutoFill", true);
                view->viewport()->setAutoFillBackground(false);
            }
            if (view->alternatingRowColors()) {
                view->setProperty("_saikot1Alternating", true);
                view->setAlternatingRowColors(false);
            }
        } else if (w->inherits("KFilePlacesView")) {
            if (auto *dock = qobject_cast<QDockWidget *>(w->parentWidget()); dock && dock->minimumWidth() < theme::sidebarMin) {
                dock->setProperty("_saikot1DockMinimum", dock->minimumWidth());
                dock->setMinimumWidth(theme::sidebarMin);
            }
            // Some docks are polished before they join the main window.
            // Recheck the glass host on Show, including after a style change.
            if (w->isVisible()) stylePlaces(w);
        } else if (auto *scroll = qobject_cast<QScrollArea *>(w); scroll && wantsChrome(w->window())
                   && (w->window()->inherits("KMainWindow") || w->inherits("KAdjustingScrollArea"))
                   && scroll->frameShape() == QFrame::NoFrame && scroll->viewport()->backgroundRole() == QPalette::Window) {
            // Avoid painting the window twice under a KPageDialog form.
            skipWindowFill(scroll->viewport());
            skipWindowFill(scroll->widget());
        }
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *o = nullptr,
                    const QWidget *w = nullptr) const override
    {
        if (baseUnion && metric == PM_ToolTipLabelFrameWidth && w && w->inherits("QTipLabel"))
            return 5; // QLabel adds a pixel of its own.
        return QProxyStyle::pixelMetric(metric, o, w);
    }

    QRect subElementRect(SubElement type, const QStyleOption *option,
                         const QWidget *w = nullptr) const override
    {
        if (type == SE_ShapedFrameContents && w && w->inherits("KFilePlacesView")) {
            const int h = theme::gutter;
            const int v = theme::inset;
            return option->rect.adjusted(h, v, -h, -v);
        }
        auto rect = QProxyStyle::subElementRect(type, option, w);
        if ((type == SE_TabBarTabRightButton || type == SE_TabBarTabLeftButton)
            && qobject_cast<const QTabBar *>(w) && !w->testAttribute(Qt::WA_StyleSheetTarget)
            && !rect.isEmpty() && option->rect.width() > option->rect.height()
            && Tabs::horizontal(qstyleoption_cast<const QStyleOptionTab *>(option))) {
            // Inset the actual button, so its native hit target moves with it.
            rect.translate(rect.center().x() < option->rect.center().x() ? 5 : -5, 0);
        }
        if (type == SE_ShapedFrameContents && fileList(w)) {
            // Keep selection and the last column away from the glass edge.
            // Retain the native top/bottom margins and the viewport scrollbars.
            const int inset = qBound(0, option->rect.width() / 2, theme::inset);
            rect.setLeft(qMax(rect.left(), option->rect.left() + inset));
            rect.setRight(qMin(rect.right(), option->rect.right() - inset));
        }
        if (type == SE_ItemViewItemText && fileList(w)
            && FileControls::trailingCell(qstyleoption_cast<const QStyleOptionViewItem *>(option))) {
            const int gap = qBound(0, rect.width(), FileControls::columnGap);
            if (option->direction == Qt::RightToLeft) rect.adjust(gap, 0, 0, 0);
            else rect.adjust(0, 0, -gap, 0);
        }
        return rect;
    }

    QSize sizeFromContents(ContentsType type, const QStyleOption *o, const QSize &contents,
                           const QWidget *w = nullptr) const override
    {
        QSize result = QProxyStyle::sizeFromContents(type, o, contents, w);
        if (type == CT_TabBarTab && !w && QuickControls::desktopTab(o)) {
            result.setHeight(qMax(result.height(), o->fontMetrics.height() + 22));
        }
        if (type == CT_TabBarTab && qobject_cast<const QTabBar *>(w)
            && !w->testAttribute(Qt::WA_StyleSheetTarget)) {
            const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(o);
            if (Tabs::horizontal(tab)) {
                result.rwidth() += 18;
                result.setHeight(qMax(result.height(), o->fontMetrics.height() + 21));
            }
        }
        if (type == CT_ItemViewItem) {
            auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(o);
            const auto *widget = w ? w : item ? item->widget : nullptr;
            if (widget && widget->inherits("KFilePlacesView")) {
                const int icon = item ? item->decorationSize.height() : 0;
                result.setHeight(qMax(qMax(icon, o->fontMetrics.height()) + 14, theme::row));
            } else if (fileList(widget) && item && item->index.column() > 0) {
                // Give auto-sized metadata columns room inside the row's
                // rounded end. Leave name elision and editor geometry to KIO.
                result.rwidth() += FileControls::trailingCell(item) ? FileControls::columnGap : theme::inset;
            }
        }
        return result;
    }

    bool configControl(const QStyleOption *o) const
    {
        if (!o || !o->styleObject || !o->styleObject->inherits("KQuickStyleItem")) return false;
        const auto *quick = qobject_cast<QQuickItem *>(o->styleObject);
        return quick && configs.contains(quick->window());
    }

    void drawScrollBar(const QStyleOptionSlider *bar, QPainter *p, const QWidget *w) const
    {
        // Konsole keeps the scrollbar allocated even without scrollback.
        // Skip all paint without changing the terminal's column count.
        if (bar->maximum <= bar->minimum) return;

        // Ask for individual step buttons in System Settings. Breeze's full
        // scrollbar pass adds a separator even with just the buttons requested.
        if (!baseUnion) {
            auto buttons = *bar;
            buttons.subControls &= SC_ScrollBarAddLine | SC_ScrollBarSubLine;
            if (buttons.subControls) QCommonStyle::drawComplexControl(CC_ScrollBar, &buttons, p, w);
        }
        if (!(bar->subControls & SC_ScrollBarSlider)) return;

        // Union's default sheet paints an opaque thumb and a leading separator.
        // Match our CSS even when that sheet is active. Only inset the paint,
        // keeping native slider travel, hit testing and RTL positioning intact.
        QRectF thumb = subControlRect(CC_ScrollBar, bar, SC_ScrollBarSlider, w);
        if (thumb.isEmpty()) return;
        const auto center = thumb.center();
        if (bar->orientation == Qt::Vertical) thumb.setWidth(qMin(6., thumb.width()));
        else thumb.setHeight(qMin(6., thumb.height()));
        thumb.moveCenter(center);

        const bool active = keyboardFocus(bar) || ((bar->activeSubControls & SC_ScrollBarSlider)
                                                   && (bar->state & (State_MouseOver | State_Sunken)));
        QColor ink = bar->palette.color(QPalette::WindowText);
        ink.setAlphaF(!(bar->state & State_Enabled) ? .11 : active ? .40 : .22);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        roundedPanel(p, thumb, 3, ink);
        p->restore();
    }

    void drawComplexControl(ComplexControl e, const QStyleOptionComplex *o, QPainter *p,
                            const QWidget *w = nullptr) const override
    {
        // Back/forward retain their press-and-hold history menus. A second
        // tiny arrow below each navigation glyph reads as a separate row.
        if (e == CC_ToolButton && w && w->property("_saikoHistoryButton").toBool()) {
            if (const auto *button = qstyleoption_cast<const QStyleOptionToolButton *>(o)) {
                auto flat = *button;
                flat.features &= ~QStyleOptionToolButton::HasMenu;
                QProxyStyle::drawComplexControl(e, &flat, p, w);
                return;
            }
        }
        // Dolphin's add action is a separate tool button in the tab strip.
        if (e == CC_ToolButton && w && w->objectName() == QLatin1String("AddTabButton")
            && w->parentWidget() && w->parentWidget()->inherits("DolphinTabBar")
            && !w->testAttribute(Qt::WA_StyleSheetTarget) && qstyleoption_cast<const QStyleOptionToolButton *>(o)) {
            const bool pressed = o->state & State_Sunken;
            const bool hover = o->state & State_MouseOver;
            const bool focus = keyboardFocus(o);
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            const auto ink = [](int a) { return QColor(theme::ink, theme::ink, theme::ink, a); };
            roundedPanel(p, o->rect.adjusted(5, 5, -5, -5), theme::radius,
                         ink(pressed ? theme::selected : hover ? theme::hover / 2 : 0), ink(focus ? visualFocusAlpha : 0));
            const auto *button = qstyleoption_cast<const QStyleOptionToolButton *>(o);
            if (!hover && !focus) p->setOpacity(.76 * p->opacity());
            const QSize size = button->iconSize.boundedTo(o->rect.size());
            button->icon.paint(p, alignedRect(o->direction, Qt::AlignCenter, size, o->rect),
                               Qt::AlignCenter, (o->state & State_Enabled) ? QIcon::Normal : QIcon::Disabled);
            p->restore();
            return;
        }
        if (e == CC_ScrollBar && (!w || !w->testAttribute(Qt::WA_StyleSheetTarget))) {
            if (auto *bar = qstyleoption_cast<const QStyleOptionSlider *>(o))
                return drawScrollBar(bar, p, w);
        }
        if (w && (e == CC_Slider || e == CC_ToolButton) && fileDialog(w->window())
            && FileControls::draw(e, o, p, w, this)) return;
        if (e == CC_ComboBox && w && (w->inherits("KUrlComboBox") || w->inherits("KFileFilterCombo"))
            && fileDialog(w->window())) {
            drawFileField(o, p);
            if (o->subControls & SC_ComboBoxArrow) {
                QuickControls::comboArrow(p, subControlRect(e, o, SC_ComboBoxArrow, w), o->state & State_Enabled);
            }
            return;
        }
        if (e == CC_ComboBox && w && w->inherits("QComboBox") && wantsChrome(w->window())
            && !w->window()->property("_saikot1OwnAlpha").toBool() && !w->testAttribute(Qt::WA_StyleSheetTarget)) {
            const auto *combo = qstyleoption_cast<const QStyleOptionComboBox *>(o);
            if (combo && !combo->editable && combo->frame && (o->subControls & SC_ComboBoxArrow)
                && QuickControls::drawComplexControl(e, o, p, this)) return;
        }
        if (!w && configControl(o) && QuickControls::drawComplexControl(e, o, p, this)) return;
        QProxyStyle::drawComplexControl(e, o, p, w);
    }

    // Only ordinary native buttons inside a live QWidgetAction of an
    // effectively ACKed QMenu. A dialog, nested popup, custom stylesheet,
    // unrelated child or unregistered menu retains exact previous style.
    bool regularEmbeddedButton(const QWidget *w) const
    {
        if(!w || !qobject_cast<const QPushButton *>(w)
            || w->testAttribute(Qt::WA_StyleSheetTarget))return false;
        const QWidget *root=w;const QMenu *menu=nullptr;
        for(auto *parent=w->parentWidget();parent;parent=parent->parentWidget()){
            if((menu=qobject_cast<const QMenu *>(parent)))break;
            if(parent->isWindow())return false;
            root=parent;
        }
        if(!menu || !menuMaterial.confirmed(menu) || w->window()!=menu)return false;
        const QRect child(w->mapTo(menu,QPoint()),w->size());
        for(auto *action:menu->actions()){
            auto *widgetAction=qobject_cast<QWidgetAction *>(action);
            if(!widgetAction||!action->isVisible())continue;
            const auto occupied=menu->actionGeometry(action);
            if(occupied.isEmpty()||!occupied.adjusted(-1,-1,1,1).contains(child))continue;
            if(widgetAction->defaultWidget() && widgetAction->defaultWidget()!=root
                && !widgetAction->defaultWidget()->isAncestorOf(w))continue;
            return true;
        }
        return false;
    }

    bool drawRegularEmbeddedButton(const QStyleOption *option,QPainter *p,const QWidget *w) const
    {
        const auto *button=qstyleoption_cast<const QStyleOptionButton *>(option);
        if(!button||!regularEmbeddedButton(w)
            || (button->features & (QStyleOptionButton::Flat|QStyleOptionButton::CommandLinkButton|QStyleOptionButton::DefaultButton)))return false;
        const auto custom=button->palette.color(QPalette::Button);
        if(custom.saturation()>32)return false; // Preserve explicit semantic colored fills.
        const bool enabled=button->state&State_Enabled;
        const bool down=enabled&&(button->state&(State_Sunken|State_On));
        const bool over=enabled&&(button->state&State_MouseOver);
        const bool focus=keyboardFocus(button);
        const int paint=theme::menuButtonPaint;
        const int fill=!enabled?theme::menuButtonDisabled:down?theme::menuButtonPressed:over?theme::menuButtonHover:theme::menuButtonNormal;
        const QRectF box(button->rect);
        p->save();p->setRenderHint(QPainter::Antialiasing);
        roundedPanel(p,box,theme::radius,QColor(paint,paint,paint,fill));
        if(focus){
            const int ink=SaikoMenuMaterial::normalInk(theme::text<128);
            const qreal inset=theme::menuButtonFocusInset;
            p->setPen(QPen(QColor(ink,ink,ink),theme::menuButtonFocusWidth));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(box.adjusted(inset,inset,-inset,-inset),qMax(1,theme::radius-int(inset)),qMax(1,theme::radius-int(inset)));
        }
        p->restore();
        // Keep Union's actual label/icon rendering (including native disabled,
        // mnemonic and color-image behavior), and its original hit geometry.
        QStyleOptionButton label(*button);
        QProxyStyle::drawControl(CE_PushButtonLabel,&label,p,w);
        if(button->features&QStyleOptionButton::HasMenu){
            const int indicator=QProxyStyle::pixelMetric(PM_MenuButtonIndicator,button,w);
            QStyleOption arrow;arrow.initFrom(w);arrow.state=button->state;arrow.palette=button->palette;
            const int space=qMax(10,indicator);
            const QRect logical(button->rect.right()-space-theme::inset+1,
                                button->rect.center().y()-space/2,space,space);
            arrow.rect=visualRect(button->direction,button->rect,logical);
            QProxyStyle::drawPrimitive(PE_IndicatorArrowDown,&arrow,p,w);
        }
        return true;
    }

    void drawControl(ControlElement e, const QStyleOption *o, QPainter *p,
                     const QWidget *w = nullptr) const override
    {
        if(e==CE_PushButton && drawRegularEmbeddedButton(o,p,w))return;
        if (baseUnion && popups.drawControl(e, o, p, w)) return;
        // Union's shortcut ink is faded independently of QPalette. R3
        // requires normal/secondary fixed semantic ink: keep menu dimensions,
        // icons, checks, mnemonics and native hit geometry, only replace the
        // shortcut paint and selected-row fill once R3 was acknowledged.
        if(e==CE_MenuItem&&menuMaterial.confirmed(w)){
            const auto *item=qstyleoption_cast<const QStyleOptionMenuItem *>(o);
            if(item && (item->menuItemType==QStyleOptionMenuItem::Normal || item->menuItemType==QStyleOptionMenuItem::DefaultItem
                        || item->menuItemType==QStyleOptionMenuItem::SubMenu)) {
                QStyleOptionMenuItem normal(*item);
                const bool enabled=o->state&State_Enabled;
                const auto group=enabled?QPalette::Active:QPalette::Disabled;
                const auto ink=normal.palette.color(group,QPalette::Text);
                // Application-defined colored labels and widget actions retain native painting.
                if(ink.saturation()<=32){
                    if(enabled&&(o->state&(State_Selected|State_MouseOver))){
                        const int shade=SaikoMenuMaterial::selectionInk(theme::text<128);
                        const int alpha=(o->state & State_MouseOver)?theme::both:theme::selected;
                        p->save();p->setRenderHint(QPainter::Antialiasing);
                        roundedPanel(p,o->rect.adjusted(2,2,-2,-2),theme::radius,QColor(shade,shade,shade,alpha));p->restore();
                        normal.state &= ~(State_Selected|State_MouseOver|State_Sunken|State_HasFocus);
                    }
#ifdef SAIKO_MENU_INK_QA
                    // Paired same-native-window contrast fixture; compiled out of the candidate binaries.
                    if(w->property("_saikoMenuQaHideInk").toBool())return;
#endif
                    const qsizetype tab=normal.text.indexOf(QLatin1Char('\t'));
                    QString shortcut;
                    if(tab>=0){shortcut=normal.text.mid(tab+1);normal.text=normal.text.left(tab);}
                    QProxyStyle::drawControl(e,&normal,p,w);
                    if(!shortcut.isEmpty()){
                        // Same right-hand slot as Union, respecting RTL and the native item's reserved width.
                        QRect target=visualRect(o->direction,o->rect,o->rect.adjusted(0,0,-12,0));
                        p->save();p->setFont(item->font);const int fixed=SaikoMenuMaterial::normalInk(theme::text<128);p->setPen(enabled?QColor(fixed,fixed,fixed):ink);
                        p->drawText(target,Qt::AlignVCenter|(o->direction==Qt::RightToLeft?Qt::AlignLeft:Qt::AlignRight)|Qt::TextSingleLine,shortcut);p->restore();
                    }
                    return;
                }
            }
        }
        if (!w && (configControl(o) || (e == CE_TabBarTab && QuickControls::desktopTab(o)))
            && QuickControls::drawControl(e, o, p, this, tabs)) return;
        if ((e == CE_TabBarTab || e == CE_TabBarTabShape) && w && !w->testAttribute(Qt::WA_StyleSheetTarget)) {
            const auto *bar = qobject_cast<const QTabBar *>(w);
            const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(o);
            if (bar && tab) {
                tabs.draw(tab, bar, p, this, keyboardFocus(o), e == CE_TabBarTab);
                return;
            }
        }
        // The QWidget actions underneath an embedded KCM use Breeze,
        // independent of the Quick controls above. Preserve its label,
        // mnemonic, icon, default action and native hit geometry.
        if (e == CE_PushButton && w && w->inherits("QPushButton")
            && wantsChrome(w->window()) && !w->window()->property("_saikot1OwnAlpha").toBool()
            && !w->testAttribute(Qt::WA_StyleSheetTarget)) {
            const auto *button = qstyleoption_cast<const QStyleOptionButton *>(o);
            if (button && !(button->features & (QStyleOptionButton::Flat | QStyleOptionButton::HasMenu
                                                | QStyleOptionButton::CommandLinkButton))) {
                const bool enabled = o->state & State_Enabled;
                const bool down = enabled && (o->state & (State_Sunken | State_On));
                const bool over = enabled && (o->state & State_MouseOver);
                const bool primary = enabled && (button->features & QStyleOptionButton::DefaultButton);
                const bool focus = keyboardFocus(o);
                const int fill = !enabled ? 9 : down ? theme::both : over || primary ? theme::selected : theme::hover;
                const int stroke = !enabled ? 10 : focus ? visualFocusAlpha : over || primary ? theme::divider : theme::field;
                p->save();
                p->setRenderHint(QPainter::Antialiasing);
                if (!(button->features & QStyleOptionButton::DefaultButton) && neutralActionPalette(button))
                    drawSecondaryActionSurface(p, button, focus);
                else
                    roundedPanel(p, o->rect, theme::radius, controlWash(fill),
                                 QColor(theme::ink, theme::ink, theme::ink, stroke));
                p->restore();
                QStyleOptionButton label(*button);
                if (!enabled) {
                    // Fixed disabled greys can disappear on a bright desktop.
                    // Fade the normal ink instead. Input remains disabled.
                    label.state |= State_Enabled;
                    label.palette.setCurrentColorGroup(QPalette::Active);
                    label.palette.setColor(QPalette::ButtonText, QColor(theme::ink,theme::ink,theme::ink));
                }
                p->save();
                if (!enabled) p->setOpacity(.68 * p->opacity());
                QProxyStyle::drawControl(CE_PushButtonLabel,&label,p,w);
                p->restore();
                return;
            }
        }
        if (e == CE_ToolBar && w && wantsChrome(w->window()) && !pageDialog(w->window())) return;
        if (e == CE_ShapedFrame && w && w->property("_saikot1GlassView").toBool()) {
            if (auto *view = qobject_cast<const QAbstractItemView *>(w); view && view->frameShape() != QFrame::NoFrame) {
                if (qobject_cast<const QDockWidget *>(view->parentWidget()) && !keyboardFocus(o)) return;
                p->save();
                p->setRenderHint(QPainter::Antialiasing);
                roundedPanel(p, o->rect, theme::radius, Qt::transparent,
                             QColor(theme::ink, theme::ink, theme::ink, keyboardFocus(o) ? visualFocusAlpha : theme::divider));
                p->restore();
            }
            return;
        }
        if (e == CE_ShapedFrame && w && fileDialog(w->window())) {
            const auto *frame = qobject_cast<const QFrame *>(w);
            if (fileList(w) || (frame && frame->frameShape() == QFrame::HLine
                && w->parentWidget() && w->parentWidget()->findChild<QWidget *>(
                    QStringLiteral("KFileWidget::ops"), Qt::FindDirectChildrenOnly))) return;
        }
        if (e == CE_Header && w && w->parentWidget() && w->parentWidget()->inherits("KItemListContainerViewport")
            && w->parentWidget()->property("_saikot1Base").isValid()) {
            if (const auto *h = qstyleoption_cast<const QStyleOptionHeader *>(o)) {
                FileControls::dolphinHeading(p, h, w);
                return;
            }
        }
        if ((e == CE_Header || e == CE_HeaderSection || e == CE_HeaderEmptyArea)
            && (fileHeader(w) || settingsHeader(w) || (w && w->property("_saikot1GlassView").toBool()))) {
            if (o->state & (State_MouseOver | State_Sunken)) {
                QStyleOption hover(*o);
                if (o->state & State_Sunken) hover.state |= State_Selected;
                drawRow(&hover, p, o->rect.adjusted(2, 2, -2, -2));
            }
            if (e == CE_Header) {
                const auto *h = qstyleoption_cast<const QStyleOptionHeader *>(o);
                if (!h) return QProxyStyle::drawControl(e, o, p, w);
                if (!fileHeader(w)) {
                    // Keep the native label, icon, sort direction and section geometry.
                    QStyleOptionHeader label(*h);
                    label.rect = subElementRect(SE_HeaderLabel, o, w);
                    QProxyStyle::drawControl(CE_HeaderLabel, &label, p, w);
                    if (label.sortIndicator != QStyleOptionHeader::None) {
                        label.rect = subElementRect(SE_HeaderArrow, o, w);
                        QProxyStyle::drawPrimitive(PE_IndicatorHeaderArrow, &label, p, w);
                    }
                } else {
                    FileControls::heading(p, h, w, this);
                }
            }
            return;
        }
        if (e == CE_ShapedFrame && pageNavigation(w)) {
            // Union otherwise paints an opaque canvas behind the viewport.
            const int edge = o->direction == Qt::RightToLeft ? o->rect.left() : o->rect.right();
            p->fillRect(QRect(edge, o->rect.top(), 1, o->rect.height()),
                        QColor(theme::ink, theme::ink, theme::ink, theme::divider));
            return;
        }
        // A symbol on a photo needs its own backing even on a glass page.
        if (e == CE_PushButton && !w && o->rect.width() <= o->rect.height() + 2) {
            const auto *button = qstyleoption_cast<const QStyleOptionButton *>(o);
            auto *quick = qobject_cast<QQuickItem *>(o->styleObject);
            if (button && quick && configs.contains(quick->window()) && button->text.isEmpty()
                && !(button->features & QStyleOptionButton::Flat)) {
                p->save();
                p->setRenderHint(QPainter::Antialiasing);
                p->setPen(Qt::NoPen);
                p->setBrush(QColor(theme::surface, theme::surface, theme::surface, theme::alpha));
                p->drawRoundedRect(o->rect, theme::radius, theme::radius);
                p->restore();
            }
        }
        // QQC2 paints delegate contents separately. Only replace the empty
        // background pass of an item inside the configuration shell.
        if (e == CE_ItemViewItem && !w && o->styleObject && o->styleObject->inherits("KQuickStyleItem")) {
            const auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(o);
            auto *quick = qobject_cast<QQuickItem *>(o->styleObject);
            if (item && quick && configs.contains(quick->window()) && item->text.isEmpty()
                && item->icon.isNull() && !item->features.testFlag(QStyleOptionViewItem::HasCheckIndicator)) {
                drawRow(o, p, o->rect.adjusted(2, 2, -2, -2));
                return;
            }
        }
        QProxyStyle::drawControl(e, o, p, w);
    }

    void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p,
                       const QWidget *w = nullptr) const override
    {
        if (e == PE_IndicatorTabClose && w && qobject_cast<const QTabBar *>(w->parentWidget())
            && !w->parentWidget()->testAttribute(Qt::WA_StyleSheetTarget)
            && !w->testAttribute(Qt::WA_StyleSheetTarget)) {
            // The base style gives the tab the red window-close hover.
            // Keep the glyph, its full hit area and a neutral surface here.
            const bool enabled = o->state & State_Enabled;
            const bool pressed = enabled && (o->state & State_Sunken);
            const bool focus = keyboardFocus(o);
            const bool hot = enabled && (pressed || focus || (o->state & State_MouseOver));
            const auto ink = [](int a) { return QColor(theme::ink, theme::ink, theme::ink, a); };
            const QRectF rect(o->rect);
            const qreal size = qMin(rect.width(), rect.height());
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            if (hot)
                roundedPanel(p, rect, size / 2, ink(pressed ? theme::both : theme::selected),
                             ink(focus ? visualFocusAlpha : 0));
            p->translate(rect.center());
            const int alpha = !enabled ? 80 : hot ? 245 : (o->state & State_Selected) ? 175 : 135;
            p->setPen(QPen(ink(alpha), 1.25, Qt::SolidLine, Qt::RoundCap));
            const qreal r = size * .225;
            p->drawLine(QPointF(-r, -r), QPointF(r, r));
            p->drawLine(QPointF(-r, r), QPointF(r, -r));
            p->restore();
            return;
        }
        if (baseUnion && popups.drawPrimitive(e, o, p, w)) return;
        if (!w && QuickControls::drawTextField(e, o, p)) return;
        if (w && wantsChrome(w->window()) && !pageDialog(w->window())) {
            if (e == PE_PanelToolBar || e == PE_IndicatorDockWidgetResizeHandle) return;
            // The title and status text are separate passes. Leave floating
            // dock windows and app-defined status backgrounds to the client.
            if (e == PE_PanelStatusBar
                && !w->testAttribute(Qt::WA_SetPalette) && !w->window()->property("_saikot1OwnAlpha").toBool()) return;
            if (e == PE_IndicatorToolBarSeparator && fileDialog(w->window())) return;
            if ((e == PE_PanelLineEdit || e == PE_FrameLineEdit) && w->inherits("KUrlNavigator")) {
                drawFileField(o, p);
                return;
            }
        }
        if (e == PE_PanelItemViewItem) {
            const auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(o);
            if (item && fileList(w)) {
                // KDirOperator paints the details view one column at a time.
                // Clip the joined ends so a selection reads as a single row.
                const auto pos = item->viewItemPosition;
                const bool rtl = item->direction == Qt::RightToLeft;
                const int start = pos == QStyleOptionViewItem::Middle || pos == QStyleOptionViewItem::End ? -theme::radius : 2;
                const int end = pos == QStyleOptionViewItem::Middle || pos == QStyleOptionViewItem::Beginning ? -theme::radius : 2;
                // KFileWidget preselects only the name index when opened
                // with a filename. In row mode carry that background through
                // the metadata cells without changing the selection model.
                QStyleOption row(*o);
                if (item->index.column() > 0 && !(row.state & State_Selected)) {
                    const auto *view = qobject_cast<const QTreeView *>(w);
                    if (view && view->selectionBehavior() == QAbstractItemView::SelectRows
                        && view->selectionModel() && view->selectionModel()->isSelected(item->index.siblingAtColumn(0)))
                        row.state |= State_Selected;
                }
                p->save();
                p->setClipRect(item->rect, Qt::IntersectClip);
                drawRow(&row, p, item->rect.adjusted(rtl ? end : start, 2, rtl ? -start : -end, -2));
                p->restore();
                return;
            }
            if (item && item->widget && (item->widget->inherits("KFilePlacesView") || pageNavigation(item->widget))) {
                const int inset = pageNavigation(item->widget) ? 4 : 0;
                drawRow(o, p, o->rect.adjusted(inset, 2, -inset, -2));
                return;
            }
        }
        // Qt Widgets and the desktop Qt Quick delegates can request
        // alternating rows after polish. Keep selection and model brushes.
        if (e == PE_PanelItemViewRow || e == PE_PanelItemViewItem) {
            const auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(o);
            if (item && item->features.testFlag(QStyleOptionViewItem::Alternate)) {
                QStyleOptionViewItem plain(*item);
                plain.features.setFlag(QStyleOptionViewItem::Alternate, false);
                QProxyStyle::drawPrimitive(e, &plain, p, w);
                return;
            }
        }
        QProxyStyle::drawPrimitive(e, o, p, w);
    }
};
}

class SaikoT1Plugin : public QStylePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QStyleFactoryInterface" FILE "style.json")
public:
    QStyle *create(const QString &key) override
    {
        if (key.compare(QLatin1StringView(theme::key), Qt::CaseInsensitive)) return nullptr;
        // These Qt Quick hosts have incompatible Union delegates. Keep the KDE base there.
        const auto host = QCoreApplication::applicationName();
        if (host == "filelight" || host.startsWith("kwin_"))
            return QStyleFactory::create(QStringLiteral("Breeze"));
        const auto css = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                QStringLiteral("union/styles/breeze/contents/css/style.css"));
        if (host != "systemsettings" && !css.isEmpty()) {
            if (auto *base = QStyleFactory::create(QStringLiteral("Union")))
                return new SaikoT1(base);
        }
        // Keep Saiko window chrome and let Breeze draw standard menus and tooltips.
        auto *base = QStyleFactory::create(QStringLiteral("Breeze"));
        return base ? new SaikoT1(base, false) : nullptr;
    }
};
#include "style.moc"
