// SPDX-License-Identifier: GPL-2.0-or-later
#include <QQmlExtensionPlugin>
#include <QQuickWindow>
#include <QQuickItem>
#include <QPointer>
#include <QTimer>
#include <QPlatformSurfaceEvent>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <KWayland/Client/surface.h>

// Only the client knows which wl_surface contains the clock. Publish its
// identity together with logical geometry, never a bitmap or the time.
class ClockLink : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QString settings READ settings WRITE setSettings NOTIFY settingsChanged)
    Q_PROPERTY(bool bound READ bound NOTIFY boundChanged)
    static constexpr auto destination = "org.kde.KWin";
    static constexpr auto path = "/SaikoT1/ClockScene";
    static constexpr auto api = "org.saiko.T1.ClockScene1";
    inline static quint32 counter = 0;
    const quint32 token = ++counter;
    const quint32 pid = QCoreApplication::applicationPid();
    QPointer<QQuickWindow> host;
    QTimer pending;
    int attempts = 0;
    bool online = false;
    bool attached = false;
    uint id = 0;
    QString payload;
    void setBound(bool value) {
        if (value == attached) return;
        attached = value;
        Q_EMIT boundChanged();
    }
    void detach() {
        pending.stop();
        if (online && id) {
            auto msg = QDBusMessage::createTargetedSignal(destination,path,api,"Detach");
            msg << pid << id << token;
            QDBusConnection::sessionBus().send(msg);
        }
        id = 0;
        setBound(false);
    }
    void refresh() {
        if (!online || !host || !host->isVisible() || payload.isEmpty()) { detach(); return; }
        attempts = 0;
        pending.start(0);
    }
    void publish() {
        if (!online || !host || !host->isVisible() || payload.isEmpty()) { detach(); return; }
        // The bus and initial surface commit can arrive out of order.
        // No polling after a successful bind, including on an idle desktop.
        static constexpr int retry[] = {64,180,520};
        if (attempts < 3) pending.start(retry[attempts++]);
        auto *native = KWayland::Client::Surface::fromWindow(host);
        if (!native || !native->isValid() || !native->id()) return;
        if (id && id != native->id()) detach();
        id = native->id();
        auto msg = QDBusMessage::createTargetedSignal(destination,path,api,"Attach");
        msg << pid << id << token << payload;
        QDBusConnection::sessionBus().send(msg);
    }
    void useWindow(QQuickWindow *window) {
        if (host == window) return;
        detach();
        if (host) {
            host->removeEventFilter(this);
            disconnect(host,nullptr,this,nullptr);
        }
        host = window;
        if (host) {
            host->installEventFilter(this);
            connect(host,&QWindow::visibleChanged,this,&ClockLink::refresh);
            connect(host,&QWindow::screenChanged,this,&ClockLink::refresh);
            connect(host,&QWindow::widthChanged,this,&ClockLink::refresh);
            connect(host,&QWindow::heightChanged,this,&ClockLink::refresh);
        }
        refresh();
    }
    bool eventFilter(QObject *watched,QEvent *event) override {
        if (watched==host && event->type()==QEvent::PlatformSurface) {
            const auto *e = static_cast<QPlatformSurfaceEvent *>(event);
            if (e->surfaceEventType()==QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed) detach();
            else refresh();
        }
        return false;
    }
private Q_SLOTS:
    void state(bool active) {
        online = active;
        setBound(false);
        refresh();
    }
    void acknowledge(uint surface, uint cookie) {
        if (!online || !surface || id!=surface || token!=cookie) return;
        pending.stop();
        setBound(true);
    }
Q_SIGNALS:
    void settingsChanged();
    void boundChanged();
public:
    ClockLink() {
        pending.setSingleShot(true);
        connect(&pending,&QTimer::timeout,this,&ClockLink::publish);
        connect(this,&QQuickItem::windowChanged,this,&ClockLink::useWindow);
        auto bus = QDBusConnection::sessionBus();
        bus.connect(destination,path,api,"State",this,SLOT(state(bool)));
        bus.connect(destination,path,api,"Bound",this,SLOT(acknowledge(uint,uint)));
        bus.send(QDBusMessage::createTargetedSignal(destination,path,api,"Probe"));
    }
    ~ClockLink() override {
        if (host) host->removeEventFilter(this);
        detach();
    }
    QString settings() const { return payload; }
    bool bound() const { return attached; }
    void setSettings(const QString &spec) {
        if (spec == payload) return;
        payload = spec;
        Q_EMIT settingsChanged();
        refresh();
    }
};
class ScenePlugin final : public QQmlExtensionPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override { qmlRegisterType<ClockLink>(uri,1,0,"ClockLink"); }
};
#include "clocklink.moc"
