// SPDX-License-Identifier: GPL-2.0-or-later
#include <KWindowEffects>
#include <LayerShellQt/Window>
#include <QFile>
#include <QStandardPaths>
#include <QQmlExtensionPlugin>
#include <QWindow>
#include <qqml.h>

class RunnerMotion : public QObject
{
    Q_OBJECT
public:
    Q_INVOKABLE QString globalTheme() const
    {
        // Same precedence as profile_switch.selected(), including inherited defaults.
        QFile marker(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                     + QStringLiteral("/kdedefaults/package"));
        return marker.open(QIODevice::ReadOnly) ? QString::fromUtf8(marker.readLine().trimmed()) : QString();
    }

    Q_INVOKABLE void prepare(QWindow *window, int width, int height)
    {
        if (!window) return;
        // A centered window has no panel edge to slide behind. Leave the
        // complete surface to KWin's normal open/close animation.
        KWindowEffects::slideWindow(window, KWindowEffects::NoEdge);
        // KRunner measures the native layout before Qt Quick's first polish.
        // Set the final request before the compositor positions frame one.
        auto *layer = LayerShellQt::Window::get(window);
        const QSize initial(width, qMax(height, layer->desiredSize().height()));
        if (layer->desiredSize() != initial) layer->setDesiredSize(initial);
    }

    Q_INVOKABLE void restore(QWindow *window, bool top, const QSize &nativeRow)
    {
        if (!window) return;
        if (top) KWindowEffects::slideWindow(window, KWindowEffects::TopEdge);
        if (!nativeRow.isEmpty()) LayerShellQt::Window::get(window)->setDesiredSize(nativeRow);
    }
};

class RunnerPlugin final : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)
public:
    void registerTypes(const char *uri) override
    {
        qmlRegisterType<RunnerMotion>(uri, 1, 0, "RunnerMotion");
    }
};

#include "motion.moc"
