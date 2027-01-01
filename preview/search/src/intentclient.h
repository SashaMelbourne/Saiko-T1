// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QObject>
#include <QLocalSocket>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDateTime>
#include <QUuid>
#include <QStandardPaths>
#include <QDir>
#include <QTimer>
#include <QElapsedTimer>
#include <QProcess>
#include <QFileInfo>
#include <QPointer>
#include <memory>
#include <functional>
#include <sys/stat.h>
#include <unistd.h>

namespace SaikoIntent {
// Shared client boundary: no remote endpoint, no model tool execution.
inline QString socketPath() { return QDir(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)).filePath("saiko-intent.sock"); }
inline bool optedIn() {
    const QFileInfo marker(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)+"/saiko-t1/intent-enabled");
    return marker.isFile() && !marker.isSymLink() && marker.ownerId()==::getuid();
}
inline bool available() {
    if (!optedIn()) return false;
    struct stat s{};
    const auto p=socketPath().toLocal8Bit();
    return !p.isEmpty() && ::lstat(p.constData(),&s)==0 && S_ISSOCK(s.st_mode) && s.st_uid==::getuid() && (s.st_mode&077)==0;
}
// Installed only after user opt-in. The known systemd unit is started on
// demand, never a command parsed from a query or a configurable executable.
inline void prewarmIfOptedIn() {
    if(available())return;
    static QElapsedTimer attempted;
    if(attempted.isValid() && attempted.elapsed()<2000)return;
    attempted.start();
    const auto config=QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QFileInfo marker(config+"/saiko-t1/intent-enabled"),unit(config+"/systemd/user/saiko-intent.service");
    if(marker.isFile()&&!marker.isSymLink()&&marker.ownerId()==::getuid()&&unit.isFile()&&!unit.isSymLink()&&unit.ownerId()==::getuid())
        QProcess::startDetached("/usr/bin/systemctl",{"--user","start","--no-block","saiko-intent.service"});
}
inline void request(QObject *owner,QJsonObject body,std::function<void(QJsonObject)> callback,int timeout=120) {
    if(!available()) { callback({});return; }
    const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
    body.insert("id",id);body.insert("issued_ms",QDateTime::currentMSecsSinceEpoch());
    const auto frame=QJsonDocument(body).toJson(QJsonDocument::Compact)+'\n';
    if(frame.size()>4096){callback({});return;}
    auto *sock=new QLocalSocket(owner);
    auto *timer=new QTimer(sock);timer->setSingleShot(true);
    auto buffer=std::make_shared<QByteArray>();auto done=std::make_shared<bool>(false);
    auto finish=[sock,timer,done,callback](QJsonObject result){if(*done)return;*done=true;timer->stop();sock->abort();sock->deleteLater();callback(std::move(result));};
    QObject::connect(timer,&QTimer::timeout,sock,[finish]{finish({});});
    QObject::connect(sock,&QLocalSocket::connected,sock,[sock,frame,finish]{ if (!available()) {finish({});return;} sock->write(frame); });
    QObject::connect(sock,&QLocalSocket::errorOccurred,sock,[finish](auto){finish({});});
    QObject::connect(sock,&QLocalSocket::disconnected,sock,[finish]{finish({});});
    QObject::connect(sock,&QLocalSocket::readyRead,sock,[sock,buffer,finish,id]{
        *buffer+=sock->read(4097-buffer->size());
        if(buffer->size()>4096){finish({});return;}
        if(!buffer->contains('\n')) return;
        if(!buffer->endsWith('\n')||buffer->count('\n')!=1){finish({});return;}
        QJsonParseError err;auto doc=QJsonDocument::fromJson(buffer->trimmed(),&err);auto o=doc.object();
        if(err.error!=QJsonParseError::NoError||o.value("id").toString()!=id||o.contains("error")){finish({});return;}
        finish(o);
    });
    timer->start(timeout);sock->connectToServer(socketPath());
}
}
