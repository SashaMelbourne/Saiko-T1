// SPDX-License-Identifier: GPL-2.0-or-later
#include "src/searchengine.h"
#include "src/deepseekprovider.h"
#include "materialbridge.h"
#include "materialpreference.h"

#include <KSharedConfig>
#include <KConfigGroup>
#include <KConfigWatcher>
#include <KWindowEffects>
#include <LayerShellQt/Window>
#include <QApplication>
#include <KLocalizedString>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include "../kit/corners.h"
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QStandardPaths>

using Layer = LayerShellQt::Window;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("saiko-search");
    app.setApplicationName("saiko-search");
    app.setDesktopFileName("org.saiko.Search");
    app.setApplicationDisplayName("Saiko Search");
    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addOption({"theme", "Override the appearance (dark or light).", "theme"});
    cli.addOption({"bright-text", "Use bright foreground in Light for this search window only."});
    cli.addOption({"query", "Initial local query.", "text"});
    cli.addOption({"material", "Explicit standalone Search material (clear or regular).", "material", "clear"});
    cli.process(app);
    if (cli.value("material")!="clear" && cli.value("material")!="regular") cli.showHelp(2);
    if (cli.isSet("theme") && cli.value("theme") != "dark" && cli.value("theme") != "light")
        cli.showHelp(2);

    QFile file(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
               + "/saiko-t1/desktop.json");
    QJsonObject settings;
    if (file.open(QFile::ReadOnly)) settings = QJsonDocument::fromJson(file.readAll()).object();
    const auto kde = KSharedConfig::openConfig("kdeglobals");
    const auto palette = kde->group("General").readEntry("ColorScheme", QString());
    const bool light = cli.isSet("theme") ? cli.value("theme") == "light"
        : settings["theme"].toString().isEmpty() ? palette == "SaikoT1Light"
                                                 : settings["theme"] == "light";
    // Kirigami scales durations once. Also honour an explicit KDE zero
    // when the process was started without the Plasma platform theme.
    const auto systemMotion = [&] {
        return kde->group("KDE").readEntry("AnimationDurationFactor", 1.0) > 0;
    };
    const int motion = qBound(0, settings["motion"].toInt(100), 150);
    SearchEngine engine(light, motion, cli.value("query"));
    DeepSeekProvider deepSeekProvider;
    const auto chosenMaterial=SearchMaterialPreference::resolve(cli.isSet("material"),cli.value("material"),SearchMaterialPreference::path());
    SearchMaterialBridge material(chosenMaterial=="regular" && !cli.isSet("bright-text"),light);

    QTimer quit;
    quit.setSingleShot(true);
    QObject::connect(&quit, &QTimer::timeout, &app, &QCoreApplication::quit);
    QQuickView view;
    view.setColor(Qt::transparent);
    view.setTitle("Saiko Search");
    view.setFlags(Qt::FramelessWindowHint);
    view.setResizeMode(QQuickView::SizeViewToRootObject);
    Layer *layer = nullptr;
    if (app.platformName().startsWith("wayland")) {
        layer = Layer::get(&view);
        layer->setScope("saiko-search");
        layer->setLayer(Layer::LayerOverlay);
        layer->setWantsToBeOnActiveScreen(true);
        layer->setAnchors(Layer::AnchorTop);
        layer->setExclusiveZone(-1);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
        layer->setActivateOnShow(true);
    }
    view.rootContext()->setContextProperty("searchEngine", &engine);
    view.rootContext()->setContextProperty("searchMaterial", &material);
    view.rootContext()->setContextProperty("deepSeekProvider", &deepSeekProvider);
    const auto typeMode = settings["uiFontMode"].toObject().value(light ? "light" : "dark");
    view.rootContext()->setContextProperty("profile", QVariantMap{
        {"uiFontMode", typeMode.toString("sans")}
    });
    const auto ui = app.applicationDirPath() + "/ui/Overlay.qml";
    if (!QFileInfo::exists(ui)) {
        qCritical("Expected ui/Overlay.qml alongside saiko-search");
        return 2;
    }
    view.setInitialProperties({{"brightText", cli.isSet("bright-text")}, {"systemMotion", systemMotion()}});
    view.setSource(QUrl::fromLocalFile(ui));
    if (!view.rootObject()) return 2;
    auto *panel = view.rootObject()->findChild<QQuickItem *>("saikoSearch");
    if (!panel) return 2;
    const auto watcher = KConfigWatcher::create(kde);
    QObject::connect(watcher.data(), &KConfigWatcher::configChanged, &view,
                     [&](const KConfigGroup &group, const QByteArrayList &keys) {
        if (group.name() == "KDE" && keys.contains("AnimationDurationFactor"))
            view.rootObject()->setProperty("systemMotion", systemMotion());
    });
    QSize lastPlate;
    bool closing = false;
    auto sync = [&] {
        if (closing || !view.screen()) return;
        const auto size = view.rootObject()->size().toSize();
        if (size.isEmpty()) return;
        const auto screen = view.screen()->geometry();
        const int top = qMax(0, qMin(qRound(screen.height() * .22), screen.height() - size.height() - 12));
        if (layer) {
            if (layer->desiredSize() != size) layer->setDesiredSize(size);
            if (layer->margins().top() != top) {
                layer->setMargins({0, top, 0, 0});
                view.update();
            }
        } else {
            view.setPosition(screen.x() + (screen.width() - size.width()) / 2, screen.y() + top);
        }
        const auto plate = panel->size().toSize();
        if (lastPlate == plate) return;
        lastPlate = plate;
        // Keep input at the pixel centre. Only fully covered cells go to
        // native blur. KWin resolves the subpixel edge against the raw scene.
        const auto radius = SaikoCorners::radius({}, SaikoCorners::Role::Search);
        view.setMask(SaikoCorners::mask(plate, radius, SaikoCorners::Mask::Input));
        KWindowEffects::enableBlurBehind(&view, true,
            SaikoCorners::mask(plate, radius, SaikoCorners::Mask::Covered));
        view.update();
    };
    QObject::connect(panel, &QQuickItem::heightChanged, &view, sync);
    QObject::connect(view.rootObject(), &QQuickItem::heightChanged, &view, sync);
    QObject::connect(view.rootObject(), &QQuickItem::widthChanged, &view, sync);
    // Fractional scaling can resize the same QScreen without changing
    // either the result list or the layer surface's logical size.
    QMetaObject::Connection geometryWatch;
    QObject placement;
    auto watchScreen = [&](QScreen *screen) {
        QObject::disconnect(geometryWatch);
        if (!screen) return;
        geometryWatch = QObject::connect(screen, &QScreen::geometryChanged, &placement, sync);
        sync();
    };
    QObject::connect(&view, &QWindow::screenChanged, &placement, watchScreen);
    QObject::connect(&view, &QWindow::screenChanged, &material, [&]{ material.refresh(); });
    bool active = false;
    bool launched = false;
    QObject::connect(view.rootObject(), SIGNAL(dismissed()), &view, SLOT(hide()));
    QObject::connect(&view, &QWindow::visibleChanged, &view, [&](bool visible) {
        // A launched KIO job can outlive its window. Escape needs no grace period.
        if (!visible) quit.start(launched ? 700 : 0);
    });
    QObject::connect(&view, &QWindow::activeChanged, &view, [&] {
        if (view.isActive()) active = true;
        else if (active && view.isVisible() && !closing) view.hide();
    });
    QObject::connect(&engine, &SearchEngine::closeRequested, &view, [&](bool launch) {
        if (launch) launched = true;
        if (!view.isVisible()) {
            if (launch) quit.start(700);
            return;
        }
        if (closing) return;
        if (launch || !layer || !view.isActive() || !panel->property("motion").toBool()) {
            view.hide();
            return;
        }
        // Release input before the trailing frames. A null QRegion would
        // restore the entire window's input region on Wayland.
        closing = true;
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        view.setMask(QRegion(-1, -1, 1, 1));
        if (!QMetaObject::invokeMethod(view.rootObject(), "dismiss")) view.hide();
        view.update();
    });
    QObject::connect(&engine, &SearchEngine::presented, &view, [&] {
        if (!closing) return;
        quit.stop();
        closing = active = false;
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
        lastPlate = {};
        sync();
        if (!view.isVisible()) view.show();
        else view.requestActivate();
    });
    watchScreen(view.screen());
    view.show();
    material.start();
    Q_EMIT engine.presented();
    return app.exec();
}
