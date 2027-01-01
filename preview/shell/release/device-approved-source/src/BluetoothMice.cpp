// SPDX-License-Identifier: GPL-2.0-or-later
#include "BluetoothMice.h"
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusPendingReply>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <cmath>

namespace {
const QString power = QStringLiteral("org.freedesktop.UPower");
const QString upRoot = QStringLiteral("/org/freedesktop/UPower");
const QString upDevice = power+QStringLiteral(".Device");
const QString blue = QStringLiteral("org.bluez");
const QString btDevice = blue+QStringLiteral(".Device1");
const QString btBattery = blue+QStringLiteral(".Battery1");
const QString props = QStringLiteral("org.freedesktop.DBus.Properties");
bool bluePath(const QString &path) {
    static const QRegularExpression valid(QStringLiteral(R"(^/org/bluez/hci[0-9]+/dev_[A-Fa-f0-9]{2}(?:_[A-Fa-f0-9]{2}){5}$)"));
    return valid.match(path).hasMatch();
}
bool yes(const QVariant &v) { return v.typeId()==QMetaType::Bool && v.toBool(); }
bool integer(const QVariant &v, uint n) { return v.typeId()==QMetaType::UInt && v.toUInt()==n; }
const QStringList fields = {QStringLiteral("NativePath"),QStringLiteral("IsPresent"),QStringLiteral("State"),
    QStringLiteral("Model"),QStringLiteral("Percentage"),QStringLiteral("BatteryLevel")};
}
BluetoothMice::BluetoothMice(QObject *parent) : QObject(parent),bus(QDBusConnection::systemBus()) {
    if (!bus.isConnected()) return;
    settle.setSingleShot(true);
    settle.setInterval(140);
    connect(&settle,&QTimer::timeout,this,&BluetoothMice::scan);
    services.setConnection(bus);
    services.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    services.setWatchedServices({power,blue});
    connect(&services,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](const QString &,const QString &,const QString &owner){
        if (owner.isEmpty() && !rows.isEmpty()) { rows.clear();handles.clear();emit updated(); }
        change();
    });
    for (const auto &name : {QStringLiteral("DeviceAdded"),QStringLiteral("DeviceRemoved")})
        bus.connect(power,upRoot,power,name,this,SLOT(deviceEvent(QDBusObjectPath)));
    for (const auto &iface : {upDevice,btDevice,btBattery})
        bus.connect(iface==upDevice ? power : blue,QString(),props,QStringLiteral("PropertiesChanged"),
            QStringList{iface},QStringLiteral("sa{sv}as"),this,SLOT(properties(QString,QVariantMap,QStringList,QDBusMessage)));
    settle.start(0);
}
void BluetoothMice::deviceEvent(const QDBusObjectPath &) { change(); }
void BluetoothMice::properties(const QString &iface,const QVariantMap &values,const QStringList &invalid,
                               const QDBusMessage &message) {
    auto has=[&](const QString &key){return values.contains(key) || invalid.contains(key);};
    if (iface==upDevice) {
        if (has("Type")) {change();return;}
        if (!pending.contains(message.path()) && !outstanding) return;
        for (const auto &name : fields) if (has(name)) { change();return; }
    } else if (bluePath(message.path()) && ((iface==btDevice && has("Connected")) ||
              (iface==btBattery && has("Percentage")))) {
        if (!handles.contains(message.path()) && iface==btBattery && !outstanding) return;
        change();
    }
}
void BluetoothMice::change() {
    if (outstanding) { again=true;return; }
    if (!settle.isActive()) settle.start(140);
}
void BluetoothMice::scan() {
    pending.clear();
    again=false;
    outstanding=1;
    auto msg=QDBusMessage::createMethodCall(power,upRoot,power,QStringLiteral("EnumerateDevices"));
    msg.setAutoStartService(false);
    auto watch=new QDBusPendingCallWatcher(bus.asyncCall(msg,1200),this);
    connect(watch,&QDBusPendingCallWatcher::finished,this,[this,watch]{
        QDBusPendingReply<QList<QDBusObjectPath>> r=*watch;
        watch->deleteLater();
        if (!r.isError()) {
            const auto paths=r.value();
            for (const auto &path : paths) {
                const auto p=path.path();
                if (!p.startsWith(upRoot+"/devices/") || pending.contains(p)) continue;
                if (pending.size()>=64)break;
                pending.insert(p,QVariantMap());
                get(power,p,upDevice,"Type",[this,p](const QVariant &v){
                    if (integer(v,5)) { pending[p]["Type"]=v;propertyGroup(p); }
                    else pending.remove(p);
                });
            }
        }
        finish();
    });
}
void BluetoothMice::get(const QString &service,const QString &path,const QString &iface,const QString &name,Receiver done) {
    ++outstanding;
    auto msg=QDBusMessage::createMethodCall(service,path,props,QStringLiteral("Get"));
    msg.setAutoStartService(false);msg<<iface<<name;
    auto watcher=new QDBusPendingCallWatcher(bus.asyncCall(msg,1200),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,watcher,done] {
        QDBusPendingReply<QDBusVariant> reply=*watcher;
        watcher->deleteLater();
        if(!reply.isError()) done(reply.value().variant());
        finish();
    });
}
void BluetoothMice::propertyGroup(const QString &path) {
    for (const auto &key : fields)
        get(power,path,upDevice,key,[this,path,key](const QVariant &v){
            pending[path][key]=v;
            if (key=="NativePath" && v.typeId()==QMetaType::QString && bluePath(v.toString())) confirm(path,v.toString());
        });
}
void BluetoothMice::confirm(const QString &path,const QString &native) {
    get(blue,native,btDevice,"Connected",[this,path,native](const QVariant &v){
        pending[path]["Connected"]=v;
        if (yes(v))get(blue,native,btBattery,"Percentage",[this,path](const QVariant &n){pending[path]["BluePercent"]=n;});
    });
}
QVariantMap BluetoothMice::decode(const QVariantMap &v) {
    if (!integer(v.value("Type"),5) || !yes(v.value("IsPresent")) || !yes(v.value("Connected"))
        || !bluePath(v.value("NativePath").toString())) return {};
    int percent=-1;
    const auto direct=v.value("BluePercent");
    const auto reported=v.value("Percentage");
    if (direct.typeId()==QMetaType::UChar && direct.toUInt()<=100) percent=int(direct.toUInt());
    else if (!direct.isValid() && integer(v.value("BatteryLevel"),1) && reported.typeId()==QMetaType::Double) {
        const double n=reported.toDouble();
        // UPower sometimes publishes zero as a placeholder before first data.
        if (std::isfinite(n) && n>0 && n<=100 && std::floor(n)==n) percent=int(n);
    }
    const auto model=v.value("Model").toString();
    const auto state=v.value("State");
    const QString kind=(model=="Logi M650" || model=="Logitech M650") ? "m650" : "btmouse";
    const QString powerState=integer(state,1) ? "charging" : integer(state,2) ? "discharging" :
        (integer(state,4) && percent==100) ? "full" : "unknown";
    return {{"kind",kind},{"battery",percent},{"bus","BT"},{"powerState",powerState}};
}
void BluetoothMice::finish() {
    if (--outstanding) return;
    if (again) {change();return;}
    QVariantList next;
    QMap<QString,int> keep;
    QMap<QString,QVariantMap> byDevice;
    for (const auto &v : std::as_const(pending)) {
        auto row=decode(v);
        if (row.isEmpty()) continue;
        const auto key=v.value("NativePath").toString();
        if (!byDevice.contains(key)) byDevice[key]=row;
        else if (byDevice[key]!=row) {
            byDevice[key]["battery"]=-1;
            byDevice[key]["powerState"]="unknown";
        }
    }
    for (auto i=byDevice.cbegin(); i!=byDevice.cend();++i) {
        const auto key=i.key();
        const int id=handles.contains(key) ? handles.value(key) : ++serial;
        keep[key]=id;
        auto row=i.value();
        row.insert("handle",QStringLiteral("mouse-%1").arg(id));
        next.append(row);
    }
    handles=keep;
    if (rows!=next) {rows=next;emit updated();}
    emit settled();
}
