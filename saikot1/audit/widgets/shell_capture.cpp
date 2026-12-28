// SPDX-License-Identifier: GPL-2.0-or-later
// Private software-rendered test session only. Capture the shell's own
// QQuickWindows, not the compositor, any client or a user's real screen.
#include <QFile>
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

class ShellCapture : public QGenericPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "capture.json")

    static void collect(QQuickItem *item, QJsonArray &nodes, QString owner = {})
    {
        if (!item->isVisible() || item->opacity() < .01) return;
        QString id;
        for (auto key : {"plasmoid", "applet", "containment"}) {
            auto *obj = item->property(key).value<QObject *>();
            if (!obj) continue;
            id = obj->property("pluginName").toString();
            if (!id.isEmpty()) break;
        }
        if (!id.isEmpty()) owner = id;
        const auto bounds = item->mapRectToScene(item->boundingRect());
        const QString cls = item->metaObject()->className();
        if (!owner.isEmpty() && !bounds.isEmpty()) {
            QJsonObject node{{"app", id}, {"owner", owner}, {"class", cls},
                             {"rect", QJsonArray{bounds.x(), bounds.y(), bounds.width(), bounds.height()}}};
            if (item->inherits("QQuickText")) {
                node["label"] = item->property("text").toString();
                node["truncated"] = item->property("truncated").toBool();
            }
            if (cls.startsWith("Icon"))
                node["icon"] = item->property("source").toString();
            nodes.append(node);
        }
        for (auto *child : item->childItems()) collect(child, nodes, owner);
    }

public:
    QObject *create(const QString &, const QString &) override
    {
        if (qEnvironmentVariable("WAYLAND_DISPLAY") != "saikot1-shell-test"
            || qEnvironmentVariable("XDG_RUNTIME_DIR") != "/test/run"
            || QFile::exists("/dev/dri")) return nullptr;
        auto *timer = new QTimer(this);
        connect(timer, &QTimer::timeout, timer, [timer, warmup = 4]() mutable {
            if (QCoreApplication::applicationName() != "plasmashell" || !QFile::exists("/test/request"))
                return;
            // Virtual outputs without a GPU may not receive Wayland frame
            // callbacks. Polish the layouts after fixture and model changes.
            if (warmup-- > 0) {
                for (auto *w : QGuiApplication::allWindows()) {
                    if (auto *v = qobject_cast<QQuickWindow *>(w); v && v->isVisible())
                        v->grabWindow();
                }
                return;
            }
            timer->stop();
            QJsonArray windows;
            int index = 0;
            for (auto *w : QGuiApplication::allWindows()) {
                auto *view = qobject_cast<QQuickWindow *>(w);
                if (!view || !view->isVisible()
                    || (!view->inherits("PanelView") && !view->inherits("DesktopView"))) continue;
                const auto file = QString("/test/window-%1.png").arg(++index);
                QJsonArray nodes;
                collect(view->contentItem(), nodes);
                if (!view->grabWindow().save(file)) return;
                windows.append(QJsonObject{{"file", file}, {"class", view->metaObject()->className()},
                                           {"width", view->width()}, {"height", view->height()}, {"nodes", nodes}});
            }
            QFile f("/test/probe.tmp");
            if (!f.open(QIODevice::WriteOnly)) return;
            const auto background = qGuiApp->palette().window().color().name();
            f.write(QJsonDocument(QJsonObject{{"windows", windows}, {"bg", background}}).toJson());
            f.close();
            f.rename("/test/probe.json");
        });
        timer->start(300);
        return new QObject(this);
    }
};
#include "capture.moc"
