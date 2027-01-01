#pragma once
#include <QObject>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QCoreApplication>
#include "../optics/material_registry.h"

// One ephemeral Search process, one opt-in owner. No query/history/credentials.
class SearchMaterialBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    static constexpr auto service="org.saiko.SearchMaterial";
    static constexpr auto path="/SaikoT1/SearchMaterial";
    static constexpr auto iface="org.saiko.T1.SearchMaterial";
    uint m_epoch=0;
    int m_mode=0;
    bool m_owned=false, m_started=false, m_eligible=false, m_active=false;
    void setActive(bool on) { if (m_active!=on) { m_active=on; Q_EMIT activeChanged(); } }
    void request() {
        setActive(false);
        if (!m_owned || !m_started) return;
        if (++m_epoch==0) ++m_epoch;
        auto msg=QDBusMessage::createSignal(path,iface,"Request");
        msg << uint(QCoreApplication::applicationPid()) << m_epoch << (m_eligible?m_mode:0)
            << QString::fromLatin1(SaikoMaterial::digest);
        QDBusConnection::sessionBus().send(msg);
    }
public:
    explicit SearchMaterialBridge(bool requested,bool light,QObject *parent=nullptr):QObject(parent),m_mode(light?2:1) {
        if (!requested) return;
        auto bus=QDBusConnection::sessionBus();
        m_owned=bus.registerService(service);
        if (!m_owned) return;
        bus.connect("org.kde.KWin",path,iface,"Bound",this,SLOT(bound(uint,uint,int,QString)));
        auto *watch=new QDBusServiceWatcher("org.kde.KWin",bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        connect(watch,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,QString owner){
            setActive(false);
            if (!owner.isEmpty())request();
        });
    }
    ~SearchMaterialBridge() override {
        if (m_owned) QDBusConnection::sessionBus().unregisterService(service);
    }
    bool active() const { return m_active; }
    Q_SIGNAL void activeChanged();
    Q_INVOKABLE void setEligible(bool eligible) {
        if (m_eligible==eligible) return;
        m_eligible=eligible;request();
    }
    void start() { m_started=true;request(); }
    void refresh() { request(); }
private Q_SLOTS:
    void bound(uint pid,uint epoch,int mode,const QString &digest) {
        if (!m_owned || !m_started || !m_eligible || !epoch || epoch!=m_epoch
            || pid!=uint(QCoreApplication::applicationPid()) || digest!=QString::fromLatin1(SaikoMaterial::digest)) return;
        setActive(mode==m_mode);
    }
};
