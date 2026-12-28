// SPDX-License-Identifier: GPL-2.0-or-later
#include "files.h"
#include <KWindowEffects>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainterPath>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QUrl>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 2) return 1;
    const auto path = args.at(1);
    const auto kind = previewKind(path);
    if (kind.isEmpty()) return 2;
    // Keep the text bounded even when a file is replaced during startup.
    QString raw;
    bool truncated = false;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return 3;
    if (kind == "text") {
        const auto text = f.read(256 * 1024);
        if (text.contains('\0')) return 3;
        raw = QString::fromUtf8(text);
        truncated = !f.atEnd();
    } else if (kindForMime(QMimeDatabase().mimeTypeForData(f.peek(16384))) != kind) {
        return 3;
    }
    f.close();
    QSize picture;
    if (kind == "image") {
        QImageReader reader(path);
        picture = reader.size();
        if (reader.transformation().testFlag(QImageIOHandler::TransformationRotate90))
            picture.transpose();
    }
    app.setApplicationDisplayName(QStringLiteral("Saiko T1"));
    QQuickWindow::setDefaultAlphaBuffer(true);
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {"kind", kind}, {"localFile", QUrl::fromLocalFile(path)}, {"title", QFileInfo(path).fileName()},
        {"lightMode", app.palette().windowText().color().lightnessF() < .5},
        {"textBody", raw}, {"truncated", truncated}, {"picture", picture},
    });
    engine.load(QUrl::fromLocalFile(app.applicationDirPath() + QStringLiteral("/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 4;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) return 4;
    const auto blur = [window] {
        QPainterPath rounded;
        rounded.addRoundedRect(QRectF(QPointF(), window->size()), 20, 20);
        KWindowEffects::enableBlurBehind(window, true, QRegion(rounded.toFillPolygon().toPolygon()));
    };
    QObject::connect(window, &QWindow::widthChanged, window, blur);
    QObject::connect(window, &QWindow::heightChanged, window, blur);
    blur();
    return app.exec();
}
