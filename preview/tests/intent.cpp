// SPDX-License-Identifier: GPL-2.0-or-later
// Build with Qt6Core and Qt6Network. Never touch the user's session.
#include "../search/src/intentclient.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QLocalServer>
#include <QEventLoop>
#include <cassert>
#include <cstdio>
#ifdef NDEBUG
#error Assertions must be enabled
#endif

int main(int argc, char **argv)
{
    QTemporaryDir root;
    assert(root.isValid());
    for (auto k : {"HOME","XDG_CONFIG_HOME","XDG_RUNTIME_DIR"})
        qputenv(k, root.path().toLocal8Bit());
    QCoreApplication app(argc, argv);
    using namespace SaikoIntent;
    QLocalServer server;
    const auto path = socketPath();
    assert(path == root.filePath("saiko-intent.sock"));
    assert(server.listen(path));
    auto mode = [&](int n){ assert(::chmod(path.toLocal8Bit().constData(),n)==0); };
    mode(0600);
    int packets = 0;
    QObject::connect(&server,&QLocalServer::newConnection,[&]{
        auto peer = server.nextPendingConnection();
        QObject::connect(peer,&QLocalSocket::readyRead,peer,[&,peer]{
            if (!peer->canReadLine()) return;
            auto msg = QJsonDocument::fromJson(peer->readLine()).object();
            assert(msg["query"].toString()=="synthetic");
            ++packets;
            peer->write(QJsonDocument(QJsonObject{{"id",msg["id"]},{"ok",true}}).toJson(QJsonDocument::Compact)+'\n');
        });
    });
    auto send = [&](bool allowed){
        assert(available()==allowed);
        QEventLoop loop;
        bool replied = false;
        int before = packets;
        request(&app,{{"query","synthetic"}},[&](QJsonObject result){
            assert(result["ok"].toBool()==allowed);
            replied = true;
            loop.quit();
        },1000);
        if (!replied) loop.exec();
        assert(replied && packets == before + int(allowed));
    };
    send(false);
    assert(QDir().mkpath(root.filePath("saiko-t1")));
    QFile consent(root.filePath("saiko-t1/intent-enabled"));
    QFile placeholder(root.filePath("placeholder"));
    assert(placeholder.open(QIODevice::WriteOnly));
    placeholder.close();
    assert(placeholder.link(consent.fileName()));
    send(false);
    assert(consent.remove() && consent.open(QIODevice::WriteOnly));
    consent.close();
    mode(0660);
    send(false);
    mode(0600);
    send(true);
    assert(consent.remove());
    send(false);
    assert(packets==1);
    puts("PASS intent 5 cases, only one authorized frame");
}
