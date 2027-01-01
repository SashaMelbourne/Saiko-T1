// SPDX-License-Identifier: GPL-2.0-or-later
// Loaded only by the Saiko tray helper on Wayland. Never write the layout
// to Plasma's configuration: the standard panels retain all of their applets.
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFileSystemWatcher>
#include <QStandardPaths>
#include <QGuiApplication>
#include <QtGui/qguiapplication_platform.h>
#include <qpa/qplatformwindow_p.h>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <wayland-client.h>
#include <QPainterPath>
#include <QPointer>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <QScopedValueRollback>
#include <QElapsedTimer>
#include <KWindowEffects>
#include <LayerShellQt/Window>
#include <taskmanager/virtualdesktopinfo.h>
#include "shelf.h"
#include "moc_shelf.cpp"
#include "traymodel.h"
#include "moc_traymodel.cpp"

using Layer = LayerShellQt::Window;

namespace {
QUrl wallpaperFile(const QVariantMap &settings, bool light, int targetWidth)
{
    const QString name = settings.value("Image").toString();
    if (name.isEmpty()) return {};
    QString path = QUrl(name).isLocalFile() ? QUrl(name).toLocalFile() : name;
    if (QDir::isRelativePath(path)) {
        if (path.contains('/') || path == "..") return {};
        path = QStandardPaths::locate(QStandardPaths::GenericDataLocation, "wallpapers/"+path, QStandardPaths::LocateDirectory);
    }
    const QFileInfo file(path);
    if (file.isFile()) return QUrl::fromLocalFile(path);
    if (path.isEmpty() || !file.isDir()) return {};
    const QDir package(path);
    QDir images(package.filePath(!light && package.exists("contents/images_dark") ?
                                "contents/images_dark" : "contents/images"));
    const auto files = images.entryInfoList({"*.png","*.webp","*.jpg","*.jpeg","*.avif"}, QDir::Files);
    int best = INT_MAX;
    QUrl url;
    for (const auto &f : files) {
        const int score = qAbs(targetWidth - f.baseName().section('x',0,0).toInt());
        if (score < best) {
            best = score;
            url = QUrl::fromLocalFile(f.absoluteFilePath());
        }
    }
    return url;
}
}

class PanelController : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QQuickItem *thermalSource READ thermalSource NOTIFY thermalSourceChanged)
    Q_PROPERTY(QObject *trayBinding READ trayBinding NOTIFY trayBindingChanged)
    Q_PROPERTY(int backingCount READ backingCount NOTIFY backingCountChanged)
    Q_PROPERTY(bool carouselReady READ carouselReady NOTIFY carouselReadyChanged)
    Q_PROPERTY(bool readingsVisible READ readingsVisible NOTIFY readingsVisibleChanged)
    Q_PROPERTY(bool noticesVisible READ noticesVisible WRITE setNoticesVisible NOTIFY noticesVisibleChanged)
    Q_PROPERTY(bool loadGraphs READ loadGraphs WRITE setLoadGraphs NOTIFY loadGraphsChanged)
    Q_PROPERTY(QUrl uiDirectory MEMBER uiDirectory)
    Q_PROPERTY(QVariantMap preferences READ preferences WRITE setPreferences)
    Q_PROPERTY(int outputIndex READ outputIndex WRITE setOutputIndex)
public:
    QObject *trayBinding() const { return binding; }
    Q_SIGNAL void trayBindingChanged();
    QQuickItem *thermalSource() const { return temperatures; }
    Q_SIGNAL void thermalSourceChanged();
    int backingCount() const { return usableBackings; }
    Q_SIGNAL void backingCountChanged();
    bool carouselReady() const { return carouselBoundReady; }
    Q_SIGNAL void carouselReadyChanged();
    bool readingsVisible() const { return showReadings; }
    Q_SIGNAL void readingsVisibleChanged();
    bool noticesVisible() const { return showNotices; }
    Q_SIGNAL void noticesVisibleChanged();
    void setNoticesVisible(bool enabled)
    {
        if (!active || showNotices==enabled) return;
        showNotices=enabled;
        panelSettings.setValue("Left/Notifications",enabled);
        Q_EMIT noticesVisibleChanged();
    }
    bool loadGraphs() const { return graphs; }
    Q_SIGNAL void loadGraphsChanged();
    void setLoadGraphs(bool enabled)
    {
        if (graphs==enabled) return;
        graphs=enabled;
        panelSettings.setValue("Left/LoadGraphs",graphs);
        Q_EMIT loadGraphsChanged();
    }
    explicit PanelController(QQuickItem *parent=nullptr) : QQuickItem(parent)
    {
        watchBlur();
        auto carouselBus=QDBusConnection::sessionBus();
        carouselBus.connect("org.kde.KWin", "/SaikoT1/Carousel", "org.saiko.T1.Carousel",
                            "CarouselState", this, SLOT(carouselState(bool)));
        carouselBus.connect("org.kde.KWin", "/SaikoT1/Carousel", "org.saiko.T1.Carousel",
                            "CarouselBound", this, SLOT(carouselBound(uint,uint)));
        backingDeadline.setSingleShot(true);
        connect(&backingDeadline,&QTimer::timeout,this,[this] {
            if (!pendingBackings || !active) return;
            // Do not block the rest of Plasma if a render context failed.
            // A late buffer must never blur foreground text.
            for (auto **p : {&gameLayer,&newsLayer}) {
                if (!*p || (*p)->property("saikoReady").toBool()) continue;
                (*p)->hide();
                (*p)->deleteLater();
                *p=nullptr;
            }
            pendingBackings=0;
            qWarning()<<"Saiko panels: glass backing unavailable";
            schedule();
        });
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, this, &PanelController::sync);
        topologyDelay.setSingleShot(true);
        connect(&topologyDelay,&QTimer::timeout,this,[this]{
            if (quitting || releasing || QCoreApplication::closingDown()) return;
            // DPMS and screen reconfiguration emit overlapping Show/Hide and
            // screen signals. An unrelated output or a short reparenting must
            // not tear down a coherent column, or retry against stale windows.
            if (active && !activeCoherent()) { reset(); return; }
            if (window() && index>=0 && !options.isEmpty()) schedule();
        });
        connect(this, &QQuickItem::windowChanged, this, [this] {
            if (window()!=tray) topologyChanged();
        });
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
            // Explicit release before marking the event loop as stopped;
            // do not depend on shutdown-induced visibility events.
            releasePanels(); quitting = true; timer.stop(); topologyDelay.stop();
        });
        qApp->installEventFilter(this);
        connect(qApp, &QGuiApplication::screenAdded, this, &PanelController::topologyChanged);
        connect(qApp, &QGuiApplication::screenRemoved, this, &PanelController::topologyChanged);
        connect(qApp, &QGuiApplication::primaryScreenChanged, this, &PanelController::topologyChanged);
        QDBusConnection::sessionBus().connect("org.kde.plasmashell", "/PlasmaShell",
            "org.kde.PlasmaShell", "wallpaperChanged", this, SLOT(wallpaperChanged(uint)));
        // A switch between existing activities changes the desktop containment
        // without necessarily changing any wallpaper setting on disk.
        QDBusConnection::sessionBus().connect("org.kde.ActivityManager", "/ActivityManager/Activities",
            "org.kde.ActivityManager.Activities", "CurrentActivityChanged", this, SLOT(activityChanged()));
        // Shell scripts can update a containment's Image key directly,
        // without emitting PlasmaShell.setWallpaper's D-Bus signal.
        wallpaperDelay.setSingleShot(true);
        connect(&wallpaperDelay,&QTimer::timeout,this,[this] {
            if (!active) return;
            watchWallpaper();
            refreshWallpaper();
        });
        connect(&configWatcher,&QFileSystemWatcher::fileChanged,this,[this] { wallpaperDelay.start(150); });
    }

    ~PanelController() override {
        if (qApp) qApp->removeEventFilter(this);
        if (registry) wl_registry_destroy(registry);
        disposeManager();
        releasePanels();
    }

    QVariantMap preferences() const { return options; }
    void setPreferences(const QVariantMap &state)
    {
        // Do not forward service data unrelated to this layout to the views.
        QVariantMap next;
        for (auto k : {"theme","uiFontMode","sidePercent","leftBrightText","opticalGlass","glass","glassDepth","glassBlur","refraction",
                       "reflections","glint","playerWheel","dockWheel","motion","gameStats"})
            if (state.contains(k)) next[k] = state[k];
        if (next.value("gameStats").toBool()) next["stats"] = state.value("stats");
        if (next == options) return;
        const bool changed = next["theme"] != options["theme"];
        options = next;
        publishBackings();
        if (changed) refreshWallpaper();
        if (column) column->rootContext()->setContextProperty("profile", options);
        if (readings) readings->rootContext()->setContextProperty("profile", options);
        if (controlGlass) controlGlass->rootContext()->setContextProperty("profile", options);
        if (notices) notices->rootContext()->setContextProperty("profile", options);
        if (shelfView) shelfView->rootContext()->setContextProperty("profile", options);
        if (binding) binding->setProperty("light", options["theme"]=="light" && !options["leftBrightText"].toBool());
        schedule();
    }

    int outputIndex() const { return index; }
    void setOutputIndex(int n) {
        if (index == n) return;
        index = n;
        reset();
    }

    Q_INVOKABLE void releasePanels()
    {
        if (releasing) return;
        QScopedValueRollback<bool> guard(releasing,true);
        timer.stop();
        topologyDelay.stop();
        wallpaperDelay.stop();
        ++generation;
        for (const auto &c : links) disconnect(c);
        links.clear();
        if (quitting || QCoreApplication::closingDown()) return;
        const bool restore = active;
        active = false;
        if (!desktopService.isEmpty()) {
            // StrutManager removes this reservation when the owner leaves.
            QDBusConnection::sessionBus().unregisterService(desktopService);
            desktopService.clear();
            desktopArea = {};
        }
        const auto detach = [](QQuickItem *marker, const char *name) {
            if (marker) marker->setProperty(name, QVariant::fromValue<QQuickItem*>(nullptr));
        };
        detach(pins,"sideLauncher");
        detach(clockPanel,"sideClock");
        detach(clockPanel,"sideWeather");
        detach(statusPanel,"sideReadings");
        detach(trayPanel,"sideNotices");
        trayPanel = nullptr;
        statusPanel = nullptr;
        clockPanel = nullptr;
        detachCarousel();
        for (auto *view : {readings, notices, controlGlass, shelfView, gameLayer, newsLayer}) {
            if (!view) continue;
            view->hide();
            view->deleteLater();
        }
        gameLayer=newsLayer=nullptr;
        gameShape=newsShape=QRect();
        pendingBackings=0;
        preparedBackings=false;
        publishBackings();
        backingDeadline.stop();
        hadGameInput=false;
        readings=notices=controlGlass=shelfView=nullptr;
        shelfMask={};
        if (shelf) shelf->detach(this);
        shelf=nullptr;
        if (column) {
            column->hide();
            column->deleteLater();
        }
        column=nullptr;
        glassRects.clear();
        temperatures=nullptr;
        Q_EMIT thermalSourceChanged();
        if (binding) {
            binding->setProperty("sidebar",false);
            delete binding.data();
            Q_EMIT trayBindingChanged();
        }
        if (restore && tray) {
            auto *layer = Layer::get(tray);
            if (!trayMask.isEmpty() && tray->mask()==trayMask) tray->setMask(original.mask);
            if (layer->layer()==Layer::LayerOverlay) layer->setLayer(oldLayer);
            if (layer->anchors() == leftBottom) {
                layer->setAnchors(original.anchors);
                if (layer->exclusiveEdge()==Layer::AnchorNone) layer->setExclusiveEdge(original.edge);
            }
            if (layer->margins() == lastMargins) layer->setMargins(original.margins);
            if (layer->exclusionZone() == -1) layer->setExclusiveZone(original.zone);
            if (tray->position() == lastPosition && tray->screen()==output)
                tray->setPosition(original.position);
            tray->update();
        }
        trayMask={};
        for (const auto &p : parked) if (restore && p.window) {
            auto *layer = Layer::get(p.window);
            if (layer->margins() == p.applied) layer->setMargins(p.margins);
            if (layer->exclusionZone() == -1) layer->setExclusiveZone(p.zone);
            p.window->update();
        }
        parked.clear();
        tray = nullptr;
        output = nullptr;
        pins = nullptr;
        if (restore) qInfo() << "Saiko panels: base restored";
    }

    Q_INVOKABLE void activateDesktop(QObject *source, const QVariant &id)
    {
        auto *desktops = qobject_cast<TaskManager::VirtualDesktopInfo*>(source);
        if (active && output && desktops && desktops->desktopIds().contains(id))
            desktops->requestActivateOnScreen(id,output->name());
    }

    Q_INVOKABLE void applications(QQuickItem *button)
    {
        if (!active || !column || !button || button->window()!=column || !pins) return;
        QMetaObject::invokeMethod(pins, "toggleLauncher");
    }

    Q_INVOKABLE void sensors()
    {
        if (!active || !column) return;
        showReadings=!showReadings;
        // Only a user action writes the preference. Switching layouts and
        // rebuilding the layer surfaces leave the choice intact.
        panelSettings.setValue("Left/Temperatures",showReadings);
        Q_EMIT readingsVisibleChanged();
        schedule();
    }

    Q_INVOKABLE void settings() {
        QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
            "org.saiko.T1","/SaikoT1","org.saiko.T1","OpenPanels"));
    }
    Q_INVOKABLE void search() {
        // Only the optional, per-user Saiko Search. Never shadow krunner
        // or modify KGlobalAccel. Keep the system launcher as fallback.
        const QString path = QDir::home().filePath(".local/lib/saiko-t1-rc1/saiko-search");
        if (QFileInfo(path).isExecutable() && QProcess::startDetached(path, {})) return;
        QProcess::startDetached("krunner", {});
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override {
        switch (event->type()) {
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::Close:
        case QEvent::ScreenChangeInternal:
            if (auto *w=qobject_cast<QWindow*>(obj);
                w && w->inherits("PanelView") && relevantWindow(w))
                topologyChanged();
            break;
        case QEvent::Destroy:
            if (auto *w=qobject_cast<QWindow*>(obj);
                w && w->inherits("PanelView") && relevantWindow(w))
                QMetaObject::invokeMethod(this, "topologyChanged", Qt::QueuedConnection);
            break;
        default: break;
        }
        if (active && shelf && (obj==column || obj==shelfView || obj==notices || obj==readings)) {
            switch (event->type()) {
            case QEvent::DragEnter:
            case QEvent::DragMove:
            case QEvent::Drop: {
                auto *drop=static_cast<QDropEvent*>(event);
                const auto point=drop->position()+static_cast<QWindow*>(obj)->position()-shelfView->position();
                if (shelf->drag(drop,point)) return true;
                break;
            }
            case QEvent::DragLeave: shelf->leaveLater(); break;
            default: break;
            }
        }
        return false;
    }

private:
    struct Original {
        Layer::Anchors anchors;
        QMargins margins;
        int zone;
        QPoint position;
        QRegion mask;
        Layer::Anchor edge;
    } original;
    QRegion trayMask;
    static constexpr Layer::Anchors leftBottom = Layer::Anchors(Layer::AnchorLeft)|Layer::AnchorBottom;
    const Layer::Anchors leftTop = Layer::Anchors(Layer::AnchorLeft)|Layer::AnchorTop;
    QUrl uiDirectory, wallpaper;
    QTimer timer, topologyDelay, wallpaperDelay;
    QElapsedTimer carrierRepair;
    QFileSystemWatcher configWatcher;
    QList<QMetaObject::Connection> links;
    struct ParkedPanel {
        QPointer<QQuickWindow> window;
        QMargins margins, applied;
        int zone;
    };
    QList<ParkedPanel> parked;
    QPointer<QQuickWindow> tray;
    QPointer<QQuickItem> pins, clockPanel, statusPanel, trayPanel, temperatures;
    QPointer<QObject> binding;
    QRect stackInTray;
    QPointer<QScreen> output;
    QQuickView *gameLayer=nullptr;
    QQuickView *newsLayer=nullptr;
    QRect gameShape, newsShape;
    QTimer backingDeadline;
    bool carouselCapability=false, carouselBoundReady=false, carouselProbeSent=false;
    uint carouselSurface=0, carouselSequence=0;
    QByteArray carouselLast;
    int carouselTargetY=-1;
    uint carouselEpoch=0;
    static uint surfaceId(QQuickView *view) {
        if (!view) return 0;
        auto *native=view->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
        return native && native->surface()
            ? wl_proxy_get_id(reinterpret_cast<wl_proxy *>(native->surface())) : 0;
    }
    void setCarouselReady(bool ready) {
        if (carouselBoundReady==ready) return;
        carouselBoundReady=ready;
        Q_EMIT carouselReadyChanged();
    }
    void carouselProbe() {
        if (carouselProbeSent) return;
        carouselProbeSent=true;
        auto signal=QDBusMessage::createSignal("/SaikoT1/Carousel", "org.saiko.T1.Carousel", "CarouselProbe");
        QDBusConnection::sessionBus().send(signal);
    }
    void sendCarouselFrame(uint surface, const QJsonObject &geometry) {
        if (!surface) return;
        const QByteArray json=QJsonDocument(geometry).toJson(QJsonDocument::Compact);
        if (carouselSurface==surface && carouselLast==json) return;
        carouselSurface=surface;
        carouselLast=json;
        if (++carouselSequence==0) ++carouselSequence;
        auto signal=QDBusMessage::createSignal("/SaikoT1/Carousel", "org.saiko.T1.Carousel", "CarouselFrame");
        signal << uint(QCoreApplication::applicationPid()) << surface << carouselSequence << QString::fromUtf8(json);
        QDBusConnection::sessionBus().send(signal);
    }
    void detachCarousel() {
        if (carouselSurface) sendCarouselFrame(carouselSurface,QJsonObject{
            {"active",false},{"viewport",QJsonArray{0,0,0,0}},{"cards",QJsonArray{}}});
        carouselSurface=0;
        carouselTargetY=-1;
        ++carouselEpoch;
        carouselLast.clear();
        carouselProbeSent=false;
        if (carouselBoundReady) {
            setCarouselReady(false);
            gameShape={};
        }
    }
    static QRect frameRect(const QJsonValue &value) {
        const auto array=value.toArray();
        if (array.size()!=4) return {};
        return QRect(qRound(array[0].toDouble()),qRound(array[1].toDouble()),
                     qRound(array[2].toDouble()),qRound(array[3].toDouble()));
    }
    static QJsonArray jsonRect(const QRect &r) {
        return {r.x(),r.y(),r.width(),r.height()};
    }
    bool updateCarousel() {
        auto *rail=column?column->rootObject():nullptr;
        if (!rail || !rail->property("carouselRequested").toBool() ||
            !gameLayer || pendingBackings || !usableBackings || !gameLayer->property("saikoReady").toBool()) {
            detachCarousel();
            return false;
        }
        carouselProbe();
        if (!carouselCapability) return false;
        const auto id=surfaceId(gameLayer);
        if (!id) return false;
        if (carouselSurface && carouselSurface!=id) detachCarousel();
        const auto raw=QJsonDocument::fromJson(rail->property("carouselGeometry").toString().toUtf8()).object();
        const QRect viewport=frameRect(raw["viewport"]);
        if (viewport.width()<48 || viewport.height()<48) { detachCarousel(); return false; }
        const int y=qMax(0,viewport.y()-8);
        const QSize size(column->width(),qMax(column->width()+12,196));
        auto *layer=Layer::get(gameLayer);
        const QMargins margins(0,y,0,0);
        if (layer->desiredSize()!=size) {
            layer->setDesiredSize(size); gameLayer->resize(size);
        }
        const QPoint pos=output->geometry().topLeft()+QPoint(0,y);
        if (!carouselBoundReady || !column->isExposed()) {
            if (carouselTargetY>=0) { ++carouselEpoch; carouselTargetY=-1; }
            if (layer->margins()!=margins) {
                layer->setMargins(margins);
                gameLayer->update();
            }
            if (gameLayer->position()!=pos) gameLayer->setPosition(pos);
        } else if (carouselTargetY!=y) {
            carouselTargetY=y;
            // Do not publish the next margin into a previous backing commit.
            // Capture this layout at sync, then place the backing on the GUI
            // thread only once its corresponding column frame has been sent.
            auto place=[this,id,margins,epoch=carouselEpoch] {
                if (epoch!=carouselEpoch || !active || !output || !carouselBoundReady ||
                    carouselSurface!=id || surfaceId(gameLayer)!=id) return;
                auto *backing=Layer::get(gameLayer);
                if (backing->margins()!=margins) {
                    backing->setMargins(margins);
                    gameLayer->update();
                }
                const auto point=output->geometry().topLeft()+QPoint(0,margins.top());
                if (gameLayer->position()!=point) gameLayer->setPosition(point);
            };
            connect(column,&QQuickWindow::afterSynchronizing,this,[this,view=column,place] {
                connect(view,&QQuickWindow::frameSwapped,this,place,
                        Qt::ConnectionType(Qt::SingleShotConnection | Qt::QueuedConnection));
            },Qt::ConnectionType(Qt::SingleShotConnection | Qt::DirectConnection));
            column->update();
        } else if (layer->margins()==margins && gameLayer->position()!=pos) {
            gameLayer->setPosition(pos);
        }
        QJsonArray cards;
        for (const auto &value:raw["cards"].toArray()) {
            const QRect r=frameRect(value);
            if (r.width()!=viewport.width() || r.height()<48 || r.height()>viewport.height() || cards.size()>=2) {
                detachCarousel();return false;
            }
            cards.append(jsonRect(r.translated(0,-y)));
        }
        if (cards.isEmpty()) { detachCarousel();return false; }
        if (carouselBoundReady && gameShape.isValid()) {
            KWindowEffects::enableBlurBehind(gameLayer,false);
            gameShape={};
            gameLayer->update();
        }
        sendCarouselFrame(id,QJsonObject{
            {"active",carouselBoundReady},{"viewport",jsonRect(viewport.translated(0,-y))},{"cards",cards}});
        return carouselBoundReady;
    }
    // A mapped surface alone does not imply compositor support. Subscribe
    // only to the manager capability, never bind a second surface effect
    // (KF6 owns that). All objects use the Qt GUI thread Wayland queue.
    wl_registry *registry=nullptr;
    wl_proxy *blurManager=nullptr;
    uint32_t managerId=0;
    bool blurSupported=false;
    int usableBackings=0;
    void publishBackings() {
        const int n=blurSupported && options.value("opticalGlass").toBool()
            && preparedBackings && !pendingBackings && gameLayer
            && gameLayer->property("saikoReady").toBool() ? (newsLayer ? 2 : 1) : 0;
        if (usableBackings==n) return;
        usableBackings=n;
        Q_EMIT backingCountChanged();
        if (active) schedule();
    }
    void disposeManager() {
        if (blurManager)
            wl_proxy_marshal_flags(blurManager,0,nullptr,1,WL_MARSHAL_FLAG_DESTROY);
        managerId=0;
        blurManager=nullptr;
    }
    void watchBlur() {
        auto *platform=qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if (!platform || !platform->display()) return;
        registry=wl_display_get_registry(platform->display());
        if (!registry) return;
        // ext_background_effect_manager_v1 version 1. Only destroy() and
        // capabilities(uint flags) are used. No roundtrip or periodic query.
        static const wl_message requests[]={{"destroy","",nullptr}};
        static const wl_message events[]={{"capabilities","u",nullptr}};
        static const wl_interface api={"ext_background_effect_manager_v1",1,1,requests,1,events};
        static const wl_registry_listener observer={
            [](void *ctx,wl_registry *reg,uint32_t name,const char *type,uint32_t version) {
                auto *self=static_cast<PanelController *>(ctx);
                if (self->blurManager || !version || qstrcmp(type,api.name)) return;
                auto *mgr=static_cast<wl_proxy *>(wl_registry_bind(reg,name,&api,1));
                if (!mgr) return;
                self->blurManager=mgr;
                self->managerId=name;
                const auto capability=[](const void *context,void *,uint32_t op,
                                          const wl_message *,wl_argument *args)->int {
                    auto *panel=static_cast<PanelController *>(const_cast<void *>(context));
                    if (!op) {
                        panel->blurSupported=(args[0].u & 1u)!=0;
                        panel->publishBackings();
                    }
                    return 0;
                };
                if (wl_proxy_add_dispatcher(mgr,capability,self,nullptr)<0) self->disposeManager();
            },
            [](void *ctx,wl_registry *,uint32_t name) {
                auto *self=static_cast<PanelController *>(ctx);
                if (self->managerId!=name) return;
                self->disposeManager();
                self->blurSupported=false;
                self->publishBackings();
            }
        };
        wl_registry_add_listener(registry,&observer,this);
    }
    int pendingBackings=0;
    bool preparedBackings=false;
    bool hadGameInput=false;
    QQuickView *column=nullptr;
    QQuickView *readings=nullptr;
    QQuickView *notices=nullptr;
    QQuickView *controlGlass=nullptr;
    Layer::Layer oldLayer=Layer::LayerTop;
    QQuickView *shelfView=nullptr;
    ShelfStore *shelf=nullptr;
    QRect shelfMask;
    QList<QRect> glassRects;
    QString desktopService;
    QRect desktopArea;
    QSettings panelSettings{QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                            + "/saiko-t1/panels.ini", QSettings::IniFormat};
    bool showReadings=panelSettings.value("Left/Temperatures",true).toBool();
    bool showNotices=panelSettings.value("Left/Notifications",true).toBool();
    bool graphs=panelSettings.value("Left/LoadGraphs",false).toBool();
    QMargins lastMargins;
    QPoint lastPosition;
    QVariantMap options;
    bool active=false, quitting=false, releasing=false;
    int index=-1, attempts=0, generation=0, lastWidth=0;
    bool warned=false;

    bool relevantWindow(QWindow *w) const
    {
        if (!w) return false;
        if (w==tray || w==window()) return true;
        for (const auto &p : parked) if (p.window==w) return true;
        for (auto *marker : {pins.data(), clockPanel.data(), statusPanel.data(), trayPanel.data()})
            if (marker && marker->window()==w) return true;
        if (output && w->screen()==output) return true;
        return !active && window() && w->screen()==window()->screen();
    }

    bool activeCoherent() const
    {
        if (!window() || !tray || tray!=window() || !output || !tray->isVisible()
            || !tray->screen() || tray->screen()!=output)
            return false;
        if (!binding || !column || !column->rootObject())
            return false;
        if (!pins || !clockPanel || !statusPanel || !trayPanel) return false;
        const auto check = [this](QQuickItem *marker, const char *role) {
            if (!marker || marker->property("role").toString()!=QLatin1String(role)) return false;
            auto *carrier=marker->window();
            return carrier && carrier->isVisible() && carrier->screen()==output;
        };
        if (!check(pins,"dock") || !check(clockPanel,"clock")
            || !check(statusPanel,"status") || !check(trayPanel,"tray"))
            return false;
        if (trayPanel->window()!=tray) return false;
        const QQuickWindow *carriers[]={pins->window(),clockPanel->window(),statusPanel->window()};
        for (auto *carrier : carriers) {
            if (!carrier || carrier==tray) return false;
            bool found=false;
            for (const auto &p : parked) if (p.window==carrier) { found=true; break; }
            if (!found) return false;
        }
        for (const auto &p : parked)
            if (!p.window || !p.window->isVisible() || p.window->screen()!=output) return false;
        return true;
    }

    QVariant launchers() const {
        if (!pins) return QStringList{};
        auto value = pins->property("pins");
        return value.metaType()==QMetaType::fromType<QJSValue>() ?
            value.value<QJSValue>().toVariant() : value;
    }

    void watchWallpaper()
    {
        if (configWatcher.files().isEmpty()) {
            auto path=QStandardPaths::locate(QStandardPaths::GenericConfigLocation,
                                             "plasma-org.kde.plasma.desktop-appletsrc");
            if (!path.isEmpty()) configWatcher.addPath(path);
        }
    }

    void refreshWallpaper()
    {
        const int request = ++generation;
        if (index<0 || !output || quitting) return;
        auto msg = QDBusMessage::createMethodCall("org.kde.plasmashell","/PlasmaShell",
                                                 "org.kde.PlasmaShell","wallpaper");
        msg << uint(index);
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg),this);
        connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,request,watcher] {
            const QDBusPendingReply<QVariantMap> reply = *watcher;
            watcher->deleteLater();
            if (request!=generation || !output || !tray || reply.isError()) return;
            const auto next = wallpaperFile(reply.value(), options["theme"]=="light",
                                             qRound(output->geometry().width()*tray->devicePixelRatio()));
            if (next==wallpaper) return;
            wallpaper = next;
            if (column) column->rootContext()->setContextProperty("wallpaperUrl",wallpaper);
        });
    }

    QQuickView *makeView(const QString &name, const QSize &size)
    {
        auto *v=new QQuickView;
        v->setTitle("Saiko T1 · " + name);
        v->setFlags(Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);
        v->setColor(Qt::transparent);
        v->setScreen(output);
        v->setResizeMode(QQuickView::SizeRootObjectToView);
        auto *layer=Layer::get(v);
        layer->setScreen(output);
        layer->setScope("dock");
        layer->setLayer(Layer::LayerTop);
        layer->setAnchors(leftTop);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        if (name=="ShelfView") layer->setActivateOnShow(false);
        layer->setExclusiveZone(-1);
        layer->setDesiredSize(size);
        v->resize(size);
        v->rootContext()->setContextProperty("lab",this);
        v->rootContext()->setContextProperty("profile",options);
        v->rootContext()->setContextProperty("pinned",launchers());
        v->rootContext()->setContextProperty("dockPanel",pins.data());
        v->rootContext()->setContextProperty("clockPanel",clockPanel.data());
        v->rootContext()->setContextProperty("statusPanel",statusPanel.data());
        v->rootContext()->setContextProperty("trayPanel",trayPanel.data());
        v->rootContext()->setContextProperty("fileShelf",shelf);
        // The store is a child of QCoreApplication and outlives the GUI.
        // Unbind it while QML can still lay out text. Otherwise its destroyed
        // signal can trigger a final geometry update after font shutdown.
        if (shelf) connect(qApp, &QCoreApplication::aboutToQuit, v, [v] {
            v->rootContext()->setContextProperty("fileShelf", static_cast<QObject *>(nullptr));
        });
        v->rootContext()->setContextProperty("wallpaperUrl",wallpaper);
        if (name=="ShelfView") v->engine()->addImageProvider("shelfpreview",new ShelfThumbnails);
        v->setSource(uiDirectory.resolved(QUrl(name+".qml")));
        if (!v->rootObject()) {
            qWarning()<<"Saiko panels: could not load"<<name<<v->errors();
            delete v;
            return nullptr;
        }
        return v;
    }

    bool repairPhysicalCarrier() {
        if (active || releasing || quitting || index<0 || !window() || !window()->isVisible()
            || (carrierRepair.isValid() && carrierRepair.elapsed()<5000)) return false;
        auto *target=window(); auto *screen=target->screen();
        if(!screen || !QGuiApplication::screens().contains(screen))return false;
        struct Match { QPointer<QQuickWindow> view; QPointer<QQuickItem> marker; };
        QHash<QString,Match> managed;
        for (auto *w:QGuiApplication::allWindows()) {
            auto *v=qobject_cast<QQuickWindow*>(w);
            if(!v || !v->inherits("PanelView") || !v->isVisible())continue;
            for(auto *m:v->contentItem()->childItems()){
                if(!m || m->objectName()!="saikoPanelRole" || m->window()!=v
                    || !m->property("personalManaged").toBool())continue;
                const auto logical=m->property("logicalScreen");
                if(!logical.isValid() || logical.toInt()!=index)continue;
                const auto role=m->property("role").toString();
                if(role!="dock" && role!="clock" && role!="status" && role!="tray")continue;
                if(managed.contains(role))return false; // ambiguity: leave all carriers alone
                managed.insert(role,{v,m});
            }
        }
        if(managed.size()!=4 || managed.value("tray").view!=target)return false;
        QSet<QQuickWindow*> distinct;
        for(const auto &m:managed){if(!m.view || distinct.contains(m.view))return false;distinct.insert(m.view);}
        // Only repair a carrier which KDE itself still assigns to this
        // logical containment screen. The personal startup gate already
        // parks it and edit/rescue mode disables the marker. Never move a
        // panel explicitly assigned to another screen by the user.
        for(const auto &role:{QStringLiteral("clock"),QStringLiteral("status"),QStringLiteral("dock")}){
            auto m=managed.value(role);
            if(!m.view || m.view->screen()==screen)continue;
            const auto follow=m.view->property("screenToFollow");
            auto *followScreen=follow.value<QScreen*>();
            if(!follow.isValid()||!followScreen)return false;
            carrierRepair.start();
            qInfo()<<"Saiko panels: reconcile physical carrier"<<role<<"logical"<<index
                <<"physical"<<(m.view->screen()?m.view->screen()->name():QStringLiteral("none"))
                <<"follows"<<followScreen->name()<<"target"<<screen->name();
            // Use the supported Plasma method when its own target is stale.
            // If KDE already follows the right output, its setter early-returns;
            // remap the layer surface just like PanelView does on real moves.
            if(followScreen!=screen){
                if(!QMetaObject::invokeMethod(m.view.data(),"moveToScreen",Qt::DirectConnection,Q_ARG(QScreen*,screen)))return false;
            }else{
                m.view->setVisible(false);
                if(!m.view)return false;
                Layer::get(m.view)->setScreen(screen);
                m.view->setScreen(screen);
                if(m.view)m.view->setVisible(true);
            }
            // Rediscover the complete coherent tuple on a later event turn.
            return true;
        }
        return false;
    }

    bool discover() {
        if (!window() || !window()->isVisible() || index < 0 || !window()->screen()) return false;
        auto *target=window();
        auto *screen=target->screen();
        struct Match { QQuickWindow *window=nullptr; QQuickItem *marker=nullptr; };
        QHash<QString,Match> panels;
        for (auto *w : QGuiApplication::allWindows()) {
            auto *view=qobject_cast<QQuickWindow*>(w);
            if (!view || !view->inherits("PanelView") || !view->screen() || view->screen()!=screen || !view->isVisible())
                continue;
            for (auto *marker : view->contentItem()->childItems()) {
                if (!marker || marker->objectName()!="saikoPanelRole") continue;
                const auto kind=marker->property("role").toString();
                if (kind.isEmpty()) continue;
                if (marker->window()!=view || panels.contains(kind)) return false;
                panels.insert(kind,{view,marker});
            }
        }
        const auto dock=panels.value("dock"), clock=panels.value("clock");
        const auto status=panels.value("status"), trayMatch=panels.value("tray");
        if (!dock.window || !clock.window || !status.window || !trayMatch.window
                || trayMatch.window!=target) return false;
        if (dock.window==clock.window || dock.window==status.window || dock.window==trayMatch.window
                || clock.window==status.window || clock.window==trayMatch.window
                || status.window==trayMatch.window) return false;
        // Commit only a complete, coherent topology. Partial scans must leave
        // no stale marker pointers or parked window hooks behind.
        pins=dock.marker;
        clockPanel=clock.marker;
        statusPanel=status.marker;
        trayPanel=trayMatch.marker;
        tray = target;
        oldLayer=Layer::get(tray)->layer();
        output = screen;
        QList<QQuickWindow*> carriers;
        for (const auto &match : panels) {
            auto *w=match.window;
            if (w==tray || carriers.contains(w)) continue;
            carriers.append(w);
            auto *layer = Layer::get(w);
            const int slot = parked.size();
            parked.append({w,layer->margins(),layer->margins(),layer->exclusionZone()});
            links << connect(w,&QWindow::heightChanged,this,&PanelController::schedule);
            links << connect(layer,&Layer::anchorsChanged,this,&PanelController::schedule);
            // A changing clock or task count makes Plasma reassert the
            // original strut. Never commit that strut with parked margins:
            // even one frame can stretch the column across both monitors.
            links << connect(layer,&Layer::exclusionZoneChanged,this,[this,layer,slot] {
                if (!active || layer->exclusionZone()==-1) return;
                parked[slot].zone = layer->exclusionZone();
                layer->setExclusiveZone(-1);
            });
            links << connect(layer,&Layer::marginsChanged,this,[this,layer,slot] {
                auto &p = parked[slot];
                if (!active || layer->margins()==p.applied) return;
                p.margins = layer->margins();
                layer->setMargins(p.applied);
                schedule();
            });
        }
        for (auto *w : carriers) {
            links << connect(w,&QWindow::screenChanged,this,&PanelController::topologyChanged,Qt::QueuedConnection);
            links << connect(w,&QObject::destroyed,this,&PanelController::topologyChanged,Qt::QueuedConnection);
            links << connect(w,&QWindow::visibleChanged,this,&PanelController::schedule);
        }
        links << connect(tray,&QWindow::screenChanged,this,&PanelController::topologyChanged,Qt::QueuedConnection);
        links << connect(tray,&QObject::destroyed,this,&PanelController::topologyChanged,Qt::QueuedConnection);
        links << connect(tray,&QWindow::visibleChanged,this,&PanelController::schedule);
        links << connect(output,&QScreen::geometryChanged,this,&PanelController::schedule);
        links << connect(output,&QScreen::virtualGeometryChanged,this,&PanelController::schedule);
        links << connect(tray,&QWindow::widthChanged,this,&PanelController::schedule);
        links << connect(tray,&QWindow::heightChanged,this,&PanelController::schedule);
        links << connect(pins,SIGNAL(pinsChanged()),this,SLOT(updatePins()));
        auto *layer=Layer::get(tray);
        original={layer->anchors(),layer->margins(),layer->exclusionZone(),tray->position(),tray->mask(),layer->exclusiveEdge()};
        lastMargins={};
        // Plasma can reapply its top-right tray position during output changes.
        // Restore the owned geometry in the same commit, before layout's timer.
        links << connect(layer,&Layer::anchorsChanged,this,[this,layer] {
            if (active && !lastMargins.isNull() && layer->anchors()!=leftBottom)
                layer->setAnchors(leftBottom);
            schedule();
        });
        links << connect(layer,&Layer::marginsChanged,this,[this,layer] {
            if (active && !lastMargins.isNull() && layer->margins()!=lastMargins)
                layer->setMargins(lastMargins);
            schedule();
        });
        links << connect(layer,&Layer::exclusionZoneChanged,this,[this,layer] {
            // Keep the side tray out of the original top panel reservation.
            if (active && layer->exclusionZone()!=-1) layer->setExclusiveZone(-1);
        });
        links << connect(layer,&Layer::exclusiveEdgeChanged,this,[this,layer] {
            if (active && layer->exclusiveEdge()!=Layer::AnchorNone)
                layer->setExclusiveEdge(Layer::AnchorNone);
        });
        return true;
    }

    bool prepare()
    {
        for (auto *root:tray->contentItem()->childItems()) {
            if (!root->property("touchingWindowDirect").isValid()) continue;
            QQmlComponent component(qmlEngine(root),uiDirectory.resolved(QUrl("TrayBinding.qml")));
            binding=component.createWithInitialProperties({{"panel", QVariant::fromValue(root)},
                                                          {"light", options["theme"]=="light" && !options["leftBrightText"].toBool()}});
            if (binding) binding->setParent(this);
            else qWarning()<<"Saiko panels: tray binding failed"<<component.errors();
            break;
        }
        if (!binding) return false;
        links << connect(binding,SIGNAL(fullscreenChanged()),this,SLOT(schedule()));
        shelf=ShelfStore::attach(index,this);
        column=makeView("ColumnView",{200,output->geometry().height()});
        if (!column || !clockPanel) return false;
        shelfView=makeView("ShelfView",{200,112});
        if (shelfView) {
            links << connect(shelfView->rootObject(),SIGNAL(plateChanged()),this,SLOT(updateShelfMask()),Qt::QueuedConnection);
            links << connect(shelf,&ShelfStore::occupiedChanged,this,&PanelController::schedule);
        } else {
            shelf->detach(this);
            shelf=nullptr;
        }
        temperatures=column->rootObject()->findChild<QQuickItem*>("thermalSource");
        Q_EMIT thermalSourceChanged();
        auto *menuAnchor=column->rootObject()->findChild<QQuickItem*>("sideMenuAnchor");
        pins->setProperty("sideLauncher",QVariant::fromValue(menuAnchor));
        clockPanel->setProperty("sideClock",QVariant::fromValue(column->rootObject()->findChild<QQuickItem*>("sideClock")));
        auto *weather=column->rootObject()->findChild<QQuickItem*>("sideWeather");
        clockPanel->setProperty("sideWeather",QVariant::fromValue(weather));
        auto *layer=Layer::get(column);
        layer->setAnchors(leftTop|Layer::AnchorBottom);
        layer->setExclusiveEdge(Layer::AnchorLeft);
        links << connect(column->rootObject(),SIGNAL(metricsChanged()),this,SLOT(schedule()));
        // Follow the QML track directly. The normal 16 ms coalescer would lag by one frame.
        links << connect(column->rootObject(),SIGNAL(gameGlassRectChanged()),this,SLOT(updateFortniteGlass()));
        links << connect(column->rootObject(),SIGNAL(detailGlassRectChanged()),this,SLOT(updateFortniteGlass()));
        links << connect(column->rootObject(),SIGNAL(carouselGeometryChanged()),this,SLOT(updateFortniteGlass()));
        active=true;
        binding->setProperty("sidebar",true);
        Q_EMIT trayBindingChanged();
        watchWallpaper();
        refreshWallpaper();
        return true;
    }

    // KWin's exclusive zone only constrains applications. Let Plasma place
    // files and widgets to the right of this column, including on outputs
    // with a non-zero origin. Do not edit any saved desktop coordinates.
    void reserveDesktop(const QRect &area)
    {
        if (area==desktopArea || !area.isValid()) return;
        auto bus = QDBusConnection::sessionBus();
        if (desktopService.isEmpty()) {
            static quint64 serial = 0;
            const auto name = QStringLiteral("org.saiko.T1.Sidebar.s%1").arg(++serial);
            if (!bus.registerService(name)) return;
            desktopService = name;
        }
        auto msg = QDBusMessage::createMethodCall("org.kde.plasmashell", "/StrutManager",
            "org.kde.PlasmaShell.StrutManager", "setAvailableScreenRect");
        msg << desktopService << output->name() << area;
        if (bus.send(msg)) desktopArea = area;
    }

    // Keep the bottom group in view while the new output height is in flight.
    // Rectangles are output-local, also on offset screens.
    QMargins bottomMargins(const QRect &r) const
    {
        return {r.x(), 0, 0, output->geometry().height() - r.y() - r.height()};
    }

    // The widget masks limit pointer input. One shared surface provides the glass.
    void layoutWidget(QQuickView *&view, const QString &name, const QRect &rect,
                      QQuickItem *panel, const char *anchor, bool followBottom)
    {
        if (!panel || !rect.isValid()) {
            if (view && view->isVisible()) {
                if (panel) panel->setProperty(anchor,QVariant::fromValue<QQuickItem*>(nullptr));
                view->hide();
            }
            return;
        }
        if (!view) {
            view=makeView(name,rect.size());
            if (!view) return;
            // On a scale change an earlier Wayland configure can arrive
            // after the new request. Reconcile only on actual size events.
            links << connect(view,&QWindow::widthChanged,this,&PanelController::schedule);
            links << connect(view,&QWindow::heightChanged,this,&PanelController::schedule);
        }
        auto *layer=Layer::get(view);
        const auto anchors=followBottom ? leftBottom : leftTop;
        if (layer->anchors()!=anchors) layer->setAnchors(anchors);
        const auto margins=followBottom ? bottomMargins(rect) : QMargins(rect.x(),rect.y(),0,0);
        const QPoint pos=output->geometry().topLeft()+rect.topLeft();
        if (layer->margins()!=margins) layer->setMargins(margins);
        if (view->position()!=pos) view->setPosition(pos);
        if (!view->isVisible() || layer->desiredSize()!=rect.size() || view->size()!=rect.size()) {
            layer->setDesiredSize(rect.size());
            view->resize(rect.size());
            QPainterPath shape;
            const int radius=rect.height()>=48 ? 24 : 18;
            shape.addRoundedRect(QRectF(QPointF(),rect.size()),radius,radius);
            const QRegion mask(shape.toFillPolygon().toPolygon());
            view->setMask(mask);
            KWindowEffects::enableBlurBehind(view,false);
            view->update();
        }
        if (!view->isVisible()) {
            panel->setProperty(anchor,QVariant::fromValue(view->rootObject()));
            view->show();
        }
    }

    void controlGlassBehind(const QRect &plate)
    {
        // KWin recognises an inset R24 mask in a vertical Plasma surface.
        // Keep the content and the actual glass region tight to the plate.
        const int top=4*qMax(1,(plate.width()+12-plate.height()+3)/4);
        const auto box=plate.adjusted(-4,-top,4,0);
        if (!controlGlass) {
            controlGlass=makeView("ControlGlass",box.size());
            if (!controlGlass) return;
            controlGlass->setFlag(Qt::WindowTransparentForInput);
            links << connect(controlGlass->rootObject(),SIGNAL(revealChanged()),this,SLOT(updateControlMask()));
            links << connect(controlGlass,&QWindow::widthChanged,this,&PanelController::schedule);
            links << connect(controlGlass,&QWindow::heightChanged,this,&PanelController::schedule);
            if (!binding->property("monitorWindows").toBool())
                Layer::get(controlGlass)->setLayer(Layer::LayerBottom);
        }
        auto *layer=Layer::get(controlGlass);
        if (layer->anchors()!=leftBottom) layer->setAnchors(leftBottom);
        const auto margins=bottomMargins(box);
        const QPoint pos=output->geometry().topLeft()+box.topLeft();
        if (layer->margins()!=margins) layer->setMargins(margins);
        if (controlGlass->position()!=pos) controlGlass->setPosition(pos);
        if (!controlGlass->isVisible() || layer->desiredSize()!=box.size() || controlGlass->size()!=box.size()
            || controlGlass->rootObject()->property("plateTop").toInt()!=top) {
            layer->setDesiredSize(box.size());
            controlGlass->resize(box.size());
            controlGlass->rootObject()->setProperty("plateTop",top);
            controlGlass->show();
        }
    }

    void layout()
    {
        const QRect g=output->geometry();
        // ShellCorona considers a screen unready if any PanelView is hidden.
        // That unloads FolderView, removing desktop icons and menu actions.
        // Keep the native surfaces mapped beyond the entire monitor layout.
        const QRect screens = output->virtualGeometry();
        for (auto &p : parked) if (p.window) {
            auto *layer = Layer::get(p.window);
            p.applied = p.margins;
            // Both task managers publish Wayland minimize geometry. KWin picks
            // the nearer surface, even if it is outside every output. Keep the
            // original dock mapped for Plasma, but farther than any pair of
            // points in the virtual desktop (also for Manhattan distance).
            const bool taskDock = pins && p.window == pins->window();
            const int clearance = p.window->height() + 128
                + (taskDock ? screens.width() + screens.height() : 0);
            if (layer->anchors().testFlag(Layer::AnchorBottom))
                p.applied.setBottom(g.bottom() - screens.bottom() - clearance);
            else
                p.applied.setTop(screens.top() - g.top() - clearance);
            if (layer->exclusionZone() != -1) layer->setExclusiveZone(-1);
            if (layer->margins() != p.applied) {
                layer->setMargins(p.applied);
                p.window->requestUpdate();
                p.window->update();
            }
        }
        const int requested=qRound(g.width()*qBound(6.,options.value("sidePercent",6.6).toDouble(),20.)/100.);
        // Do not feed the tray's own implicit length back into its pitch.
        binding->setProperty("plateWidth",qBound(154,requested,296)-20);
        const int tw=tray->width();
        const int width=qMax(qMax(154,tw+8),requested);
        reserveDesktop(g.adjusted(width,0,0,0));
        const int height=g.height();
        const int body=qMin(264,width-32);
        // A fixed inset leaves the same space at both physical edges
        // regardless of the aspect ratio or the chosen column width.
        constexpr int edge=10;
        const int trayX=(width-tw)/2;
        auto *layer=Layer::get(column);
        if (layer->exclusionZone()!=width) layer->setExclusiveZone(width);
        if (layer->desiredSize()!=QSize(width,height)) {
            layer->setDesiredSize({width,height});
            column->resize(width,height);
        }
        auto *rail=column->rootObject();
        if (column->position()!=g.topLeft()) column->setPosition(g.topLeft());
        const int rowHeight=qMax(36,rail->property("readingsHeight").toInt());
        // Native Plasma already supplies 8 px on each side of its 36 px row.
        const int trayInset=qBound(0,8-(rowHeight-36)/2,8);
        const int trayY=height-tray->height()-edge+trayInset;
        rail->setProperty("viewWidth",g.width());
        rail->setProperty("controlWidth",qMax(1,tw-12));
        rail->setProperty("bottomY",trayY+trayInset);
        // A Top-layer window may first commit after a later show(). Only
        // map the foreground after both input-free backing buffers have
        // actually swapped. No elevated layer, timers or fullscreen override.
        if (!column->isVisible()) {
            if (!preparedBackings) {
                preparedBackings=true;
                const QSize backing(width,qMax(width+12,196));
                for (auto **slot : {&gameLayer,&newsLayer}) {
                    auto *v=makeView("FortniteGlass",backing);
                    if (!v) continue;
                    v->setFlag(Qt::WindowTransparentForInput);
                    Layer::get(v)->setActivateOnShow(false);
                    *slot=v;
                    ++pendingBackings;
                    links << connect(v,&QQuickWindow::frameSwapped,this,[this,v] {
                        if (!active || (v!=gameLayer && v!=newsLayer)) return;
                        if (!pendingBackings) return;
                        v->setProperty("saikoReady",true);
                        if (--pendingBackings==0) {
                            backingDeadline.stop();
                            schedule();
                        }
                    },Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
                    v->show();
                }
                if (pendingBackings) backingDeadline.start(1500);
            }
            if (pendingBackings) return;
            // Keep a single confirmed surface for either Devices or the HUD.
            // No foreground is eligible for an unconfirmed slot.
            if (!gameLayer && newsLayer) std::swap(gameLayer,newsLayer);
            publishBackings();
            column->show();
        }
        QRect controlGlassRect(trayX+6,trayY+trayInset,tw-12,tray->height()-2*trayInset);
        const bool inGame=rail->property("gameReadings").toBool();
        if (showReadings && !inGame) controlGlassRect|=rail->property("readingsRect").toRect();
        updateFortniteGlass();
        controlGlassRect|=rail->property("noticesRect").toRect();
        stackInTray=controlGlassRect.translated(-trayX,-trayY);
        controlGlassBehind(controlGlassRect);
        if (controlGlass) {
            controlGlass->rootObject()->setProperty("rowHeight",rowHeight);
            controlGlass->rootObject()->setProperty("rowsAboveTray",
                qBound(0,(trayY+trayInset-controlGlassRect.top())/rowHeight,2));
        }
        layoutWidget(readings,"Readings",showReadings ? rail->property("readingsRect").toRect() : QRect(),
                     statusPanel,"sideReadings",!inGame);
        if (readings && readings->rootObject()) {
            readings->rootObject()->setProperty("sessionHud",inGame);
            readings->rootObject()->setProperty("attention",rail->property("attention"));
        }

        if (shelfView) {
            const auto host=rail->property("shelfRect").toRect();
            auto *sl=Layer::get(shelfView);
            const QMargins margins(host.x(),host.y(),0,0);
            if (sl->margins()!=margins) sl->setMargins(margins);
            if (sl->desiredSize()!=host.size()) {
                sl->setDesiredSize(host.size());
                shelfView->resize(host.size());
            }
            if (shelfView->position()!=g.topLeft()+host.topLeft())
                shelfView->setPosition(g.topLeft()+host.topLeft());
            updateShelfMask();
        }

        auto *tl=Layer::get(tray);
        // The native tray was mapped before the new glass surface. Raise it
        // above the lens except when KWin has a fullscreen window on top.
        const bool raiseTray = binding->property("monitorWindows").toBool()
            && !binding->property("fullscreen").toBool();
        const auto z=raiseTray ? Layer::LayerOverlay : oldLayer;
        if (tl->layer()!=z) {
            tl->setLayer(z);
            tray->update();
        }
        // Plasma retains the old horizontal input mask after the dedicated
        // strip loses its background. A wider row would otherwise paint
        // buttons which dispatch clicks to FolderView instead of the tray.
        if (tw > 12 && tray->height() > 2*trayInset) {
            QPainterPath row;
            row.addRoundedRect(QRectF(6,trayInset,tw-12,tray->height()-2*trayInset),18,18);
            trayMask=QRegion(row.toFillPolygon().toPolygon());
            if (tray->mask()!=trayMask) tray->setMask(trayMask);
        }
        // A top exclusive edge is invalid on a window anchored at the bottom.
        // The column alone reserves space. Clear the tray edge before its commit.
        if (tl->exclusiveEdge()!=Layer::AnchorNone) tl->setExclusiveEdge(Layer::AnchorNone);
        lastMargins=bottomMargins(QRect(QPoint(trayX,trayY),tray->size()));
        lastPosition=g.topLeft()+QPoint(trayX,trayY);
        if (tl->anchors()!=leftBottom || tl->exclusionZone()!=-1 || tl->margins()!=lastMargins || tray->position()!=lastPosition) {
            tray->setPosition(lastPosition);
            tl->setAnchors(leftBottom);
            tl->setExclusiveZone(-1);
            tl->setMargins(lastMargins);
            tray->update();
        }
        const QRect noticeRect=rail->property("noticesRect").toRect();
        const bool autoHide=noticeRect.isValid() && noticeRect.width()==controlGlassRect.width()
            && rowHeight==44;
        // A separate surface only ever covers the notification row.
        layoutWidget(notices,"Notifications",noticeRect,trayPanel,"sideNotices",true);
        if (notices) notices->rootObject()->setProperty("autoHide",autoHide);
        if (controlGlass) controlGlass->rootObject()->setProperty("autoHide",autoHide);
        updateControlMask();

        // Disjoint masks leave the gaps, clock and player transparent.
        const QRect plate((width-body)/2-6,rail->property("launchY").toInt()-4,
                          body+12,rail->property("dockHeight").toInt());
        const bool covered=rail->property("inMenu").toBool();
        QList<QRect> next;
        if (!covered) next.append(plate);
        const auto pager=rail->property("pagerRect").toRect();
        if (pager.isValid() && pager.bottom()<plate.top()) next.append(pager);
        if (next!=glassRects) {
            glassRects=next;
            QRegion mask;
            for (const auto &r:glassRects) {
                QPainterPath path;
                const int radius=r==plate ? 24 : r.height()/2;
                path.addRoundedRect(QRectF(r),radius,radius);
                mask+=QRegion(path.toFillPolygon().toPolygon());
            }
            KWindowEffects::enableBlurBehind(column,!next.isEmpty(),mask);
            column->update();
        }
        QRegion input;
        // The dock itself and a small landing strip accept drops even
        // before there are files. Leave the rest of the wallpaper alone.
        if (shelf && !covered) input+=plate.adjusted(0,0,0,32);
        for (auto *child:rail->childItems()) if (child->isVisible() && child->height()>0) {
            if (covered && !child->isEnabled() && child->opacity()==0) continue;
            input+=child->mapRectToScene(child->boundingRect()).toAlignedRect();
        }
        // An empty QWindow mask would enable input on the entire rail.
        if (covered && input.isEmpty()) input+=QRect(-1,-1,1,1);
        // The 16 ms coalescer can run after the last QML frame. On
        // Wayland the pending input region needs a surface commit.
        const bool gameInput=rail->property("gameGlassRect").toRect().isValid();
        if (column->mask()!=input) {
            column->setMask(input);
            if (gameInput || hadGameInput) column->update();
        }
        hadGameInput=gameInput;
        if (width!=lastWidth) {
            qInfo()<<"Saiko panels: left"<<width<<"x"<<height<<"tray"<<tw<<"inset"<<edge;
            lastWidth=width;
        }
    }

private slots:
    void carouselState(bool ready) {
        carouselCapability=ready;
        if (!ready) detachCarousel();
        gameShape={};
        QTimer::singleShot(0,this,[this]{ updateFortniteGlass(); });
    }
    void carouselBound(uint surface,uint sequence) {
        if (carouselBoundReady || !carouselCapability || !surface || surface!=carouselSurface ||
            surface!=surfaceId(gameLayer) || !sequence || sequence!=carouselSequence) return;
        auto *rail=column?column->rootObject():nullptr;
        if (!rail || !rail->property("carouselRequested").toBool()) return;
        setCarouselReady(true);
        QTimer::singleShot(0,this,[this]{ updateFortniteGlass(); });
    }
    // Keep the layer surface still. Animate the glass mask into the space
    // reserved above the monitor, without moving the player or the tray.
    void updateFortniteGlass() {
        if (!active || !column || !output || !column->rootObject()) return;
        auto update=[&](QQuickView *&view,QRect &before,const char *property) {
            const QRect plate=column->rootObject()->property(property).toRect();
            const bool show=usableBackings>0 && plate.width()>=12 && plate.height()>=12;
            if (!view || pendingBackings) return;
            if (!show) {
                if (before.isValid()) {
                    // With no region this transparent view has no effect,
                    // input, timer or continuous damage. Do not remap it
                    // above the text on the next reveal.
                    KWindowEffects::enableBlurBehind(view,false);
                    view->update();
                    before={};
                }
                return;
            }
            if (before==plate && view->width()==column->width()) return;
            const int w=column->width();
            // The input-transparent backing needs the same tall R24 convention
            // as ControlGlass. Its geometry stays fixed throughout the reveal.
            const QSize size(w,qMax(w+12,196));
            auto *layer=Layer::get(view);
            if (layer->desiredSize()!=size) {
                layer->setDesiredSize(size);
                view->resize(size);
            }
            int y=qMax(0,plate.y()-8);
            if (view==gameLayer && carouselCapability && column->rootObject()->property("carouselRequested").toBool()) {
                const auto raw=QJsonDocument::fromJson(column->rootObject()->property("carouselGeometry").toString().toUtf8()).object();
                const QRect viewport=frameRect(raw["viewport"]);
                if (viewport.isValid()) y=qMax(0,viewport.y()-8);
            }
            const QMargins margins(0,y,0,0);
            if (layer->margins()!=margins) layer->setMargins(margins);
            const QPoint position=output->geometry().topLeft()+QPoint(0,y);
            if (view->position()!=position) view->setPosition(position);
            const int radius=qMin(24,plate.height()/2);
            QPainterPath edge;
            edge.addRoundedRect(QRectF(plate.translated(0,-y)),radius,radius);
            const QRegion mask(edge.toFillPolygon().toPolygon());
            KWindowEffects::enableBlurBehind(view,!mask.isEmpty(),mask);
            view->update();
            before=plate;
        };
        const bool custom=updateCarousel();
        if (!custom) update(gameLayer,gameShape,"gameGlassRect");
        update(newsLayer,newsShape,"detailGlassRect");
    }
    void updateControlMask() {
        if (!active || !controlGlass) return;
        auto *root=controlGlass->rootObject();
        const int rowHeight=root->property("rowHeight").toInt();
        const auto reveal=root->property("reveal").toDouble();
        const int hidden=qRound((1.-reveal)*rowHeight);
        const int top=root->property("plateTop").toInt()+hidden;
        // The blur surface extends above the visible rows. Use the rows' bounds.
        if (binding && tray) {
            const QRect controls=stackInTray.adjusted(0,hidden,0,0);
            binding->setProperty("popupBounds", controls.united(QRect(QPoint(),tray->size())));
        }
        const QRect rect(4,top,controlGlass->width()-8,controlGlass->height()-top);
        if (rect.height()<=0) return;
        QPainterPath shape;
        const int radius=rect.height()<48 ? 18 : 24;
        shape.addRoundedRect(QRectF(rect),radius,radius);
        KWindowEffects::enableBlurBehind(controlGlass,true,QRegion(shape.toFillPolygon().toPolygon()));
        controlGlass->update();
        if (notices && notices->isVisible()) {
            notices->rootObject()->setProperty("reveal",reveal);
            // An empty QRegion restores whole-window input on Wayland.
            // Exclude the whole row until the glass has revealed it.
            const QRegion mask = reveal > .75 ? QRegion(0,0,notices->width(),notices->height())
                                              : QRegion(-1,-1,1,1);
            if (mask!=notices->mask()) notices->setMask(mask);
        }
    }

    // Animate the optical mask inside a fixed layer surface. No new Wayland
    // windows or size negotiations during the reveal, resize or reversal.
    void updateShelfMask() {
        if (!active || !shelfView) return;
        const auto rect=shelfView->rootObject()->property("plate").toRect();
        if (rect==shelfMask) return;
        shelfMask=rect;
        if (rect.width()<12 || rect.height()<12) {
            // Unmapping and mapping a Wayland surface renegotiates its
            // fractional scale while the last delegates are retiring.
            // Leave an already mapped view inert, with no glass or input.
            // An empty QWindow mask would enable input on the entire view.
            if (shelfView->isVisible()) {
                shelfView->setMask(QRegion(-2,-2,1,1));
                KWindowEffects::enableBlurBehind(shelfView,false);
                shelfView->update();
            }
            return;
        }
        QPainterPath contour;
        const int radius=qMin(24,qMin(rect.width(),rect.height())/2);
        contour.addRoundedRect(QRectF(rect),radius,radius);
        const QRegion mask(contour.toFillPolygon().toPolygon());
        shelfView->setMask(mask);
        KWindowEffects::enableBlurBehind(shelfView,true,mask);
        if (!shelfView->isVisible()) shelfView->show();
        shelfView->update();
    }
    void wallpaperChanged(uint n) { if (index==int(n)) wallpaperDelay.start(120); }
    void activityChanged() {
        if (!active) return;
        ++generation;
        wallpaperDelay.start(150);
    }
    void updatePins() { if (column) column->rootContext()->setContextProperty("pinned",launchers()); }
    void schedule() { if (!timer.isActive() && !topologyDelay.isActive() && !quitting && !releasing) timer.start(16); }
    void topologyChanged() {
        if (quitting || releasing || QCoreApplication::closingDown()) return;
        if (!options.isEmpty() && index>=0) {
            // Stop layout while Qt rebuilds the output/PanelViews. Bound
            // the debounce: an event storm cannot indefinitely postpone retry.
            timer.stop();
            if (!topologyDelay.isActive()) topologyDelay.start(350);
        }
    }
    void reset() {
        timer.stop();
        releasePanels();
        attempts=lastWidth=0;
        if (!quitting) timer.start(250);
    }
    void sync()
    {
        if (quitting || releasing || topologyDelay.isActive() || options.isEmpty() || !window() || index < 0) return;
#ifndef SAIKO_LEFT_TESTING
        if (QGuiApplication::platformName()!="wayland") return;
#endif
        if (active) {
            if (!activeCoherent()) { topologyChanged(); return; }
            layout();
            return;
        }
        if (!discover()) {
            ++attempts;
            if(attempts>=3 && repairPhysicalCarrier()){timer.start(500);return;}
            if (attempts==8) {
                qWarning()<<"Saiko panels: no matching Saiko T1 panel set on this screen";
                QHash<QString,int> visible,hidden,other;
                auto *screen=window()?window()->screen():nullptr;
                for (auto *w:QGuiApplication::allWindows()) {
                    auto *v=qobject_cast<QQuickWindow*>(w);
                    if (!v || !v->inherits("PanelView")) continue;
                    for (auto *marker:v->contentItem()->childItems()) {
                        if (!marker || marker->objectName()!="saikoPanelRole") continue;
                        const auto role=marker->property("role").toString();
                        if (role!="dock" && role!="clock" && role!="status" && role!="tray") continue;
                        if (v->screen()!=screen) ++other[role]; else if(v->isVisible())++visible[role]; else ++hidden[role];
                    }
                }
                qWarning()<<"Saiko panel discovery:"<<"screen"<<(screen?screen->name():QStringLiteral("none"))<<"index"<<index<<"visible roles"<<visible<<"hidden roles"<<hidden<<"other output roles"<<other;
            }
            const int shift=qBound(0,attempts-1,5);
            timer.start(qMin(200<<shift,5000));
            return;
        }
        if (!prepare()) {
            releasePanels();
            ++attempts;
            if (!warned) {
                qWarning()<<"Saiko panels: could not prepare left layout, retrying";
                warned=true;
            }
            const int shift=qBound(0,attempts-1,5);
            timer.start(qMin(200<<shift,5000));
            return;
        }
        attempts=0;
        warned=false;
        layout();
    }
};

class LeftPlugin : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override {
        qmlRegisterType<PanelController>(uri,1,0,"PanelController");
        qmlRegisterType<TrayModel>(uri,1,0,"TrayModel");
    }
};
#include "left.moc"
