// Offscreen only. Drive Qt Quick's own animations from a deterministic 30 fps clock.
#include <QAnimationDriver>
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QImageWriter>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QVariantAnimation>

class FrameClock final : public QAnimationDriver
{
public:
    qint64 time = 0;
    qint64 startTime = 0;
    void start() override
    {
        startTime = time;
        QAnimationDriver::start();
    }
    qint64 elapsed() const override { return time - startTime; }
    void tick(int frame)
    {
        time = qRound64(frame * 1000.0 / 30.0);
        advanceAnimation();
        QCoreApplication::sendPostedEvents();
        QCoreApplication::processEvents();
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc != 3 || QGuiApplication::platformName() != "offscreen")
        return 2;
    QDir out(QString::fromLocal8Bit(argv[1]));
    const bool animate = QString::fromLocal8Bit(argv[2]) == "movie";
    FrameClock clock;
    clock.install();
    // Keep Qt’s animation timer active even on a motionless title frame.
    QVariantAnimation heartbeat;
    heartbeat.setStartValue(0);
    heartbeat.setEndValue(1);
    heartbeat.setDuration(300000);
    heartbeat.start();
    QQmlApplicationEngine engine(QUrl::fromLocalFile(QDir::current().filePath(QStringLiteral("film.qml"))));
    if (engine.rootObjects().size() != 1)
        return 3;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 4;
    auto capture = [&](const QString &file) {
        QCoreApplication::processEvents();
        const QImage image = window->grabWindow();
        QImageWriter writer(out.filePath(file), "png");
        writer.setCompression(55);
        if (!writer.write(image))
            qFatal("PNG export failed for %s", qPrintable(file));
    };
    if (!out.mkpath(QStringLiteral(".")))
        return 5;
    window->setProperty("controlsVisible", false);
    for (int i = 0; i < 15; ++i)
        clock.tick(i);
    capture(QStringLiteral("background.png"));
    window->setProperty("controlsVisible", true);
    for (bool panel : {false, true}) {
        const QString layer = panel ? QStringLiteral("panel") : QStringLiteral("controls");
        if (animate && !out.mkpath(layer))
            return 6;
        window->setProperty("backdrop", panel);
        for (int frame = -15; frame < 120; ++frame) {
            window->setProperty("frame", qMax(0, frame));
            clock.tick((panel ? 165 : 30) + frame);
            if (frame < 0)
                continue;
            if (frame == 119)
                capture(layer + ".png");
            if (animate)
                capture(layer + QString("/%1.png").arg(frame, 4, 10, QLatin1Char('0')));
        }
    }
    clock.uninstall();
    return 0;
}
