// Test-only Qt plugin. Capture only the applet window in this private process.
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QImage>
#include <QPalette>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <cstdio>

class Capture : public QGenericPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "capture.json")

    static QQuickWindow *view()
    {
        for (auto *w : QGuiApplication::allWindows()) {
            if (w->isVisible() && w->inherits("PlasmaWindowedView"))
                return qobject_cast<QQuickWindow *>(w);
        }
        return nullptr;
    }

    static bool hasApplet(QQuickItem *item, const QString &id)
    {
        if (!item || !item->isVisible()) return false;
        if (auto *applet = item->property("plasmoid").value<QObject *>())
            if (applet->property("pluginName").toString() == id) return true;
        const auto *context = qmlContext(item);
        const QString url = context ? context->baseUrl().toString() : QString();
        if (url.startsWith("qrc:/qt/qml/plasma/applet/" + QString(id).replace('.', '/') + "/")
            || url.startsWith("file:///usr/share/plasma/plasmoids/" + id + "/")) return true;
        for (auto *child : item->childItems())
            if (hasApplet(child, id)) return true;
        return false;
    }

    static int clippedItems(QQuickItem *item, QRectF viewport)
    {
        if (!item->isVisible() || item->opacity() < 0.01) return 0;
        const auto bounds = item->mapRectToScene(item->boundingRect());
        if (item->clip()) viewport = viewport.intersected(bounds);
        if (viewport.isEmpty()) return 0;
        int failures = 0;
        // Check visible labels and icons, ignoring fully offscreen calendar
        // pages and the one-pixel tolerance needed for fractional scaling.
        const bool label = item->inherits("QQuickText") || item->inherits("QQuickTextInput")
            || item->inherits("QQuickTextEdit");
        const bool icon = item->inherits("Icon") || item->inherits("Kirigami::Icon")
            || item->inherits("KSvg::SvgItem");
        if ((label || icon) && bounds.intersects(viewport)
            && (!viewport.adjusted(-1, -1, 1, 1).contains(bounds)
                || (label && item->property("truncated").toBool()))) {
            fprintf(stderr, "Check %s at %.1f,%.1f (%.1f x %.1f)\n", item->metaObject()->className(),
                    bounds.x(), bounds.y(), bounds.width(), bounds.height());
            ++failures;
        }
        for (auto *child : item->childItems()) failures += clippedItems(child, viewport);
        return failures;
    }

public:
    QObject *create(const QString &, const QString &) override
    {
        QTimer::singleShot(450, this, [] {
            if (auto *w = view())
                w->resize(qEnvironmentVariableIntValue("SAMPLE_WIDTH"), qEnvironmentVariableIntValue("SAMPLE_HEIGHT"));
        });
        QTimer::singleShot(1400, this, [] {
            auto *w = view();
            const auto palette = qGuiApp->palette();
            const QString source = qEnvironmentVariable("SAMPLE_ID");
            if (!w || !hasApplet(w->contentItem(), source)
                || palette.window().color().name() != qEnvironmentVariable("SAMPLE_BG")
                || palette.windowText().color().name() != qEnvironmentVariable("SAMPLE_FG")) {
                QCoreApplication::exit(12);
                return;
            }
            const auto image = w->grabWindow();
            if (clippedItems(w->contentItem(), QRectF(QPointF(), w->size()))) {
                QCoreApplication::exit(14);
                return;
            }
            QCoreApplication::exit(!image.isNull() && image.save("sample.png") ? 0 : 13);
        });
        return new QObject(this);
    }
};

#include "capture.moc"
