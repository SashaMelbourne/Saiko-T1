// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
#include <QtCore/QFile>
#include <QtCore/QTimer>

// A private, fixed catalogue served over loopback HTTP. Only used in the test namespace.
class FixtureOrigin final : public QTcpServer {
  public:
    QUrl root;
    bool recovered = false;
    void start() {
        if (!listen(QHostAddress::LocalHost, 0))
            qFatal("Loopback unavailable");
        root = QUrl(QString("http://127.0.0.1:%1").arg(serverPort()));
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (auto *s = nextPendingConnection()) {
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    if (s->bytesAvailable() > 32768) {
                        s->abort();
                        return;
                    }
                    if (!s->peek(32768).contains("\r\n\r\n"))
                        return;
                    auto request = s->readAll();
                    const auto host = "\r\nhost: " + root.authority().toLatin1() + "\r\n";
                    if (!request.startsWith("GET /") || !request.toLower().contains(host)) {
                        s->abort();
                        return;
                    }
                    auto path = request.split(' ').value(1).split('?').first();
                    if (path == "/error") {
                        if (!recovered) {
                            s->disconnectFromHost();
                            return;
                        }
                        path = "/ice";
                    }
                    if (path == "/slow") {
                        QTimer::singleShot(3200, s, [s] { reply(s, "text/html", "<title>Done</title>"); });
                        return;
                    }
                    if (path == "/ice" || path == "/ripple") {
                        const bool blue = path == "/ice";
                        auto content = file("engine/study.html");
                        content.replace("@TITLE@", blue ? "Вираж" : "Рябь")
                            .replace("@IMAGE@", blue ? "ice" : "ripple")
                            .replace("@NUMBER@", blue ? "1" : "2")
                            .replace("@PREV@", blue ? "/ripple" : "/ice")
                            .replace("@NEXT@", blue ? "/ripple" : "/ice");
                        reply(s, "text/html; charset=utf-8", content);
                    } else if (path == "/letter")
                        reply(s, "text/html; charset=utf-8", file("engine/letter.html"));
                    else if (path == "/ice.png")
                        reply(s, "image/png", file("../wallpapers/Mist/03-Blue.png"));
                    else if (path == "/ripple.png")
                        reply(s, "image/png", file("../wallpapers/Mist/02-Turquoise.png"));
                    else if (path == "/mark.svg")
                        reply(s, "image/svg+xml",
                              "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'><circle cx='8' "
                              "cy='8' r='7' fill='#468cff'/></svg>");
                    else if (path == "/note.txt")
                        reply(s, "application/octet-stream", "Local test");
                    else
                        reply(s, "text/plain", "No such page", "404 Not Found");
                });
            }
        });
    }
    static QByteArray file(QString name) {
        QFile f(name);
        if (!f.open(QIODevice::ReadOnly))
            qFatal("Fixture not found");
        return f.readAll();
    }
    static void reply(QTcpSocket *s, QByteArray mime, QByteArray content, QByteArray status = "200 OK") {
        s->write("HTTP/1.1 " + status + "\r\nContent-Type: " + mime +
                 "\r\nContent-Security-Policy: default-src 'none'; img-src 'self'; style-src "
                 "'unsafe-inline'; frame-ancestors 'none'\r\n"
                 "Cache-Control: no-store\r\nConnection: close\r\nContent-Length: " +
                 QByteArray::number(content.size()) + "\r\n\r\n" + content);
        s->disconnectFromHost();
    }
};
