#include <QQmlExtensionPlugin>
#include <QQuickItem>
#include <QQuickWindow>
#include <QPointer>
#include <QTimer>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QPlatformSurfaceEvent>
#include <KWayland/Client/surface.h>
#include "../kit/notification_material.generated.h"

namespace Role=SaikoNotificationMaterial;
class NotificationLink :public QQuickItem {
 Q_OBJECT
 Q_PROPERTY(int requestedMode READ requestedMode WRITE setRequestedMode NOTIFY requestedModeChanged)
 Q_PROPERTY(int effectiveMode READ effectiveMode NOTIFY effectiveModeChanged)
 static constexpr auto dest="org.kde.KWin";
 static inline uint next=0;
 uint token=0,sid=0; const uint pid=QCoreApplication::applicationPid();
 int requestMode=0,ack=0;
 QTimer renew,ackLease;
 QPointer<QQuickWindow> observed;
 QMetaObject::Connection visibility,screen;
 bool ownsService() const {
   if(QCoreApplication::applicationName()!=QStringLiteral("plasmashell"))return false;
   auto bus=QDBusConnection::sessionBus();
   if(!bus.interface())return false;
   const auto plasma=bus.interface()->serviceOwner("org.kde.plasmashell");
   if(!plasma.isValid()||plasma.value()!=bus.baseService())return false;
   auto owner=bus.interface()->serviceOwner(Role::service);
   if(owner.isValid())return owner.value()==bus.baseService();
   return bus.registerService(Role::service);
 }
 void setAck(int mode) {
   if(mode>0)ackLease.start(Role::ackTimeoutMs);else ackLease.stop();
   if(ack==mode)return;ack=mode;qInfo("Saiko NotificationMaterial ACK mode=%d",mode);Q_EMIT effectiveModeChanged();
 }
 void detach(){
   if(sid&&token){
    auto m=QDBusMessage::createTargetedSignal(dest,Role::path,Role::api,"Detach");
    m<<pid<<sid<<token<<QString::fromLatin1(Role::digest);QDBusConnection::sessionBus().send(m);
   }
   sid=token=0;setAck(0);
 }
 bool validWindow() const {
   return requestMode>0 && window() && window()->isVisible() && isVisible();
 }
 void send(){
   if(!validWindow()||!ownsService()){detach();return;}
   auto*s=KWayland::Client::Surface::fromWindow(window());
   if(!s||!s->isValid()||!s->id()){detach();return;}
   if(sid&&sid!=s->id())detach();
   if(!sid){sid=s->id();token=++next;if(!token)token=++next;}
   auto m=QDBusMessage::createTargetedSignal(dest,Role::path,Role::api,"Request");
   m<<pid<<sid<<token<<requestMode<<QString::fromLatin1(Role::digest);
   QDBusConnection::sessionBus().send(m);
 }
 void watchWindow(){
   if(observed){observed->removeEventFilter(this);disconnect(visibility);disconnect(screen);}
   detach();observed=window();
   if(observed){
       observed->installEventFilter(this);
       visibility=connect(observed,&QWindow::visibleChanged,this,[this](bool show){if(!show)detach();else send();});
       // Outputs may be unsupported, never carry prior effective mode across them.
       screen=connect(observed,&QWindow::screenChanged,this,[this]{detach();send();});
   }
   send();
 }
protected:
 bool eventFilter(QObject*obj,QEvent*e)override{
   if(obj==observed && e->type()==QEvent::PlatformSurface){
      auto *event=static_cast<QPlatformSurfaceEvent*>(e);
      if(event->surfaceEventType()==QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed)detach();
      else QTimer::singleShot(0,this,&NotificationLink::send);
   }
   return QQuickItem::eventFilter(obj,e);
 }
private Q_SLOTS:
 void confirmed(uint surface,uint epoch,int mode,const QString&digest){
   if(surface!=sid||epoch!=token||digest!=QString::fromLatin1(Role::digest))return;
   if(mode==requestMode&&mode>0&&validWindow())setAck(mode);else setAck(0);
 }
Q_SIGNALS:
 void requestedModeChanged();void effectiveModeChanged();
public:
 NotificationLink(){
   renew.setInterval(Role::renewMs);connect(&renew,&QTimer::timeout,this,&NotificationLink::send);
   ackLease.setSingleShot(true);connect(&ackLease,&QTimer::timeout,this,[this]{setAck(0);});
   connect(this,&QQuickItem::windowChanged,this,&NotificationLink::watchWindow);
   connect(this,&QQuickItem::visibleChanged,this,[this]{if(!isVisible())detach();else send();});
   auto bus=QDBusConnection::sessionBus();
   bus.connect(dest,Role::path,Role::api,"Bound",this,SLOT(confirmed(uint,uint,int,QString)));
   auto*watch=new QDBusServiceWatcher(dest,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
   connect(watch,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,QString owner){detach();if(!owner.isEmpty())send();});
 }
 ~NotificationLink(){renew.stop();if(observed)observed->removeEventFilter(this);detach();}
 int requestedMode()const{return requestMode;}
 int effectiveMode()const{return ack;}
 void setRequestedMode(int mode){
   if(mode<0||mode>2)mode=0;if(requestMode==mode)return;
   detach();requestMode=mode;Q_EMIT requestedModeChanged();
   if(mode){renew.start();send();}else renew.stop();
 }
};
class NotificationPlugin : public QQmlExtensionPlugin {
 Q_OBJECT
 Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
 public:void registerTypes(const char*uri)override{qmlRegisterType<NotificationLink>(uri,1,0,"NotificationLink");}
};
#include "notificationlink.moc"
