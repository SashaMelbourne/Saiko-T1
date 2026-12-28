// SPDX-License-Identifier: GPL-2.0-or-later
#include <QDir>
#include <QEventLoop>
#include <QFontDatabase>
#include <QFontInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <cstdio>

static void settle(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc != 3 || app.platformName() != "offscreen")
        return 2;
    if (QFontDatabase::addApplicationFont(QString::fromLocal8Bit(argv[1])) < 0)
        qFatal("Could not register Inter");
    QQmlApplicationEngine engine(QUrl::fromLocalFile(QDir::current().filePath("sample.qml")));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window) return 3;
    auto *combo = window->findChild<QQuickItem *>("combo");
    auto *play = window->findChild<QQuickItem *>("play");
    auto *save = window->findChild<QQuickItem *>("save");
    auto *popup = combo ? combo->property("popup").value<QObject *>() : nullptr;
    auto *bg = popup ? popup->property("background").value<QQuickItem *>() : nullptr;
    if (!bg || !play || !save) qFatal("Missing ComboBox popup or controls");
    const QDir output(QString::fromLocal8Bit(argv[2]));
    const QStringList faces{"Inter","Noto Sans","Adwaita Sans","Cantarell","DejaVu Sans","Liberation Sans"};
    for (const QString &face : faces) {
        for (const int pt : {10,12,14}) {
            if (pt == 14 && face != "Inter" && face != "DejaVu Sans") continue;
            const QFont font(face, pt);
            app.setFont(font);
            window->setProperty("face",face);
            window->setProperty("points",pt);
            settle(60);
            QMetaObject::invokeMethod(window, "showItems");
            settle(360);
            if (!popup->property("opened").toBool() || !bg->isVisible())
                qFatal("Expected an open ComboBox popup");
            const auto inner = bg->mapRectToScene(bg->boundingRect()).adjusted(16, 16, -16, -16);
            auto shot = window->grabWindow();
            const auto scale = qreal(shot.width()) / window->width();
            const QRect rect = QRectF(inner.topLeft()*scale, inner.size()*scale).toRect();
            if (rect.height() < 15 || !shot.rect().contains(rect)) qFatal("Popup outside scene");
            if ((face == "Inter" && pt == 10) || (face == "DejaVu Sans" && pt == 14)) {
                if (!shot.save(output.filePath(QString::number(pt)+".png"))) return 4;
            }
            auto compare = [&](bool show) {
                play->setOpacity(show);
                save->setOpacity(show);
                settle(90);
                const auto other = window->grabWindow();
                int worst = 0;
                for (int y=rect.top(); y<=rect.bottom(); ++y)
                    for (int x=rect.left(); x<=rect.right(); ++x) {
                        auto a = shot.pixel(x,y), b = other.pixel(x,y);
                        worst = std::max({worst, qAbs(qRed(a)-qRed(b)), qAbs(qGreen(a)-qGreen(b)),
                                           qAbs(qBlue(a)-qBlue(b)), qAbs(qAlpha(a)-qAlpha(b))});
                    }
                return worst;
            };
            const int covered = compare(false);
            QMetaObject::invokeMethod(window, "closeItems");
            settle(200);
            shot = window->grabWindow();
            const int exposed = compare(true);
            if (exposed < 60) { fprintf(stderr,"Insufficient control difference %s %dpt %.2f scale diff %d\n",qPrintable(face),pt,scale,exposed); return 5; }
            printf("%s,%d,%g,%d,%d\n",qPrintable(QFontInfo(font).family()),pt,scale,covered,exposed);
        }
    }
}
