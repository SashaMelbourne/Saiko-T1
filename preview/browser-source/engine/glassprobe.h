// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "probe.h"
#include <QtCore/QProcess>

class Scene final : public QWidget {
  public:
    QImage koi;
    QImage night;
    int sample = 0;
    explicit Scene()
        : QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnBottomHint), koi("scene.png") {
        ensure(!koi.isNull(), "Koi wallpaper");
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (sample == 4) {
            p.drawImage(rect(), night);
        } else if (!sample) {
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(rect(), koi);
        } else if (sample == 1)
            p.fillRect(rect(), Qt::black);
        else if (sample == 2)
            p.fillRect(rect(), Qt::white);
        else {
            for (int i = 0; i < width(); i += 44)
                p.fillRect(i, 0, 44, height(), QColor::fromHsv((i / 44 * 71) % 360, 240, 240));
        }
    }
};

inline int glassProbe(WebTrial::Window &b, FixtureOrigin &fixture, Scene &scene) {
    QTextStream log(stdout);
    const auto tag = b.motion ? QString("core-") : QString("core-still-");
    ensure(qEnvironmentVariable("LAB_CHECK") == "glass" && QFile::exists("/test/bus.xml"),
           "virtual output only");
    ensure(QTest::qWaitForWindowActive(&b, 3500), "window active");
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(b.windowHandle(), k, m);
        QApplication::processEvents();
    };
    QProcess seat;
    seat.start("/test/pointer");
    ensure(seat.waitForStarted(1200), "start private pointer");
    auto pointer = [&](QString mode) {
        seat.write(mode.toUtf8() + "\n");
        ensure(QTest::qWaitFor([&] { return seat.canReadLine(); }, 2300) && seat.readLine() == "ok\n",
               "private pointer");
        QTest::qWait(130);
    };
    auto enter = [&](QString path) {
        key(Qt::Key_L, Qt::ControlModifier);
        QTest::keyClicks(&b.edit, fixture.root.resolved(QUrl(path)).toString());
        key(Qt::Key_Return);
        ensure(QTest::qWaitFor(
                   [&] {
                       return b.surface() && !b.loading() && b.surface()->doc()->url().path() == path &&
                              !b.surface()->doc()->isLoading() && b.surface()->error.isEmpty();
                   },
                   4500),
               "HTTP page on glass");
        QTest::qWait(360);
    };
    auto report = [&] {
        auto q = QDBusMessage::createMethodCall("org.kde.KWin", "/Effects", "org.kde.kwin.Effects", "debug");
        q << QStringLiteral("saikot1glass") << QStringLiteral("material");
        const QDBusReply<QString> reply = QDBusConnection::sessionBus().call(q, QDBus::Block, 1800);
        log << reply.value() << Qt::endl;
    };
    auto capture = [&](QString name) {
        QTest::qWait(360);
        const auto path = "/test/" + tag + name + ".png";
        QProcess p;
        p.start("spectacle", {"-b", "-n", "-m", "-o", path});
        ensure(p.waitForStarted(2000), "Spectacle in private KWin");
        ensure(QTest::qWaitFor([&] { return p.state() == QProcess::NotRunning; }, 11000),
               "screenshot deadline");
        auto image = QImage(path);
        ensure(!image.isNull() && p.exitCode() == 0, "composited screenshot");
        log << name << " " << image.width() << "x" << image.height() << "  headerGlass " << b.glass
            << "  menuGlass " << b.sheet.glass << "  sheet " << b.sheet.kind << "  focus "
            << (b.edit.hasFocus()                           ? "field"
                : b.isDocument(QApplication::focusWidget()) ? "web"
                                                            : "controls")
            << Qt::endl;
        return image;
    };
    auto checkLens = [&](const QImage &im, QRect area) {
        ensure(b.sheet.windowHandle() && b.sheet.windowHandle()->format().alphaBufferSize() > 0,
               "transient ARGB");
        // On this fixture all uncovered pixels are blue. A missing alpha
        // channel turns the margin black even if the inner list is correct.
        for (int y = area.top(); y <= area.bottom(); y++)
            for (int x = area.left(); x <= area.right(); x++) {
                const auto c = im.pixelColor(x, y);
                ensure(c.blue() > 55 && c.blue() > c.red() + 30, "visible blue scene through popup edge");
            }
    };
    log << "KWin Wayland  scale " << b.devicePixelRatioF() << "  motion " << b.motion << "  Chromium "
        << qWebEngineChromiumVersion() << Qt::endl;
    report();
    ensure(QTest::qWaitFor([&] { return b.sheet.glass; }, 3800), "native sheet lens detected");
    ensure(!b.glass && b.grab().toImage().pixelColor(284, 32) == b.t.base, "opaque window in normal mode");
    enter("/letter");
    key(Qt::Key_T, Qt::ControlModifier);
    enter("/ice");
    const auto view = b.view;
    ensure(b.surface()->doc()->renderProcessPid() > 0, "renderer live under glass");
    const auto ctrl = Qt::ControlModifier;
    QImage body;
    QList<QImage> frames;
    auto compare = [&](const QImage &frame, bool stripe) {
        ensure(frame.size() == QSize(1920, 1200), "known virtual screen");
        auto roi = frame.copy(238, 220, 1445, 820);
        if (body.isNull())
            body = roi;
        ensure(roi == body, "opaque browser viewport");
        if (stripe)
            frames.append(frame.copy(210, 135, 1500, 928));
        // The compositor clips the outside 12 logical px at the corners.
        for (auto area : {QRect(231, 136, 1458, 6), QRect(231, 190, 1458, 6), QRect(211, 158, 6, 880),
                          QRect(1703, 158, 6, 880), QRect(231, 1056, 1458, 6), QRect(454, 144, 321, 42),
                          QRect(1151, 144, 260, 42)}) {
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x)
                    ensure(frame.pixelColor(x, y) == b.t.base, "all edges and header match current palette");
        }
    };
    auto verifyPanel = [&](const QImage &im, QRect zone, QColor expected, const char *label) {
        int count = 0;
        for (int y = zone.top(); y <= zone.bottom(); y++)
            for (int x = zone.left(); x <= zone.right(); x++)
                if (im.pixelColor(x, y) == expected)
                    ++count;
        if (count * 100 < zone.width() * zone.height() * 12)
            qWarning() << label << zone << count << expected;
        ensure(count * 100 >= zone.width() * zone.height() * 12, label);
    };
    for (bool light : {false, true}) {
        const auto name = QString(light ? "light" : "dark");
        auto q = QDBusMessage::createMethodCall("org.saiko.T1", "/SaikoT1", "org.saiko.T1", "TestTheme");
        q << name;
        ensure(QDBusConnection::sessionBus().call(q).type() == QDBusMessage::ReplyMessage,
               "private theme switch");
        if (light != b.t.light)
            key(Qt::Key_F8);
        scene.sample = 0;
        scene.update();
        pointer("page");
        auto idle = capture(name);
        compare(idle, b.motion);
        if (!light && b.motion)
            benchmark(b, log);
        pointer("count");
        if (b.sheet.kind != Sheet::Tabs) {
            qWarning() << "tab count" << b.tools.value("tabs")->underMouse() << b.sheet.kind
                       << b.sheet.isVisible() << b.isActiveWindow();
            capture(name + "-unexpected");
        }
        ensure(b.sheet.kind == Sheet::Tabs && b.sheet.isWindow(), "native tab list");
        if (b.motion) {
            auto open = capture(name + "-tabs");
            checkLens(open, {370, 218, 272, 18});
            checkLens(open, {231, 265, 5, 132});
            verifyPanel(open, {366, 270, 300, 65}, b.t.sheet, "tab surface palette");
            ensure(open.copy(250, 237, 390, 155) != idle.copy(250, 237, 390, 155),
                   "list is actually composited");
        }
        pointer("row");
        ensure(QTest::qWaitFor([&] { return b.page().title == "Литера" && !b.sheet.isVisible(); }, 1000),
               "native pointer selects first tab");
        key(Qt::Key_Tab, ctrl);
        ensure(b.isDocument(QApplication::focusWidget()) && b.page().title == "Вираж",
               "return to original web document");
        key(Qt::Key_L, ctrl);
        ensure(b.edit.hasFocus() && b.edit.selectedText().endsWith("/ice"), "glass address full URL");
        key(Qt::Key_Greater);
        ensure(b.edit.text() == ">", "typing while native popup open");
        ensure(b.sheet.kind == Sheet::Address && b.sheet.glass && b.edit.hasFocus(), "glass commands");
        if (b.motion) {
            auto command = capture(name + "-commands");
            checkLens(command, {762, 215, 313, 24});
            verifyPanel(command, {616, 371, 676, 193}, b.t.sheet, "command surface palette");
            verifyPanel(command, {623, 151, 675, 31}, b.t.canvas, "address field palette");
        }
        if (light) {
            pointer("command");
            ensure(b.state.tabs.size() == 3 && b.edit.hasFocus() && b.page().site == Blank,
                   "glass command creates real tab");
            key(Qt::Key_W, ctrl);
        } else
            key(Qt::Key_Escape);
        ensure(!b.sheet.isVisible() && b.sheet.kind == Sheet::None && !b.edit.isVisible(),
               "glass commands dismiss");
        pointer("domain");
        if (b.motion) {
            auto hover = capture(name + "-url");
            ensure(hover.copy(874, 156, 60, 22) != idle.copy(874, 156, 60, 22), "URL hover visible");
        }
        pointer("new");
        if (b.motion) {
            ensure(QTest::qWaitFor([&] { return b.hint.isVisible(); }, 1500), "new tab tooltip");
            auto tip = capture(name + "-hover");
            verifyPanel(tip, {1385, 210, 182, 30}, b.t.sheet, "hint palette");
            pointer("more");
            ensure(b.sheet.kind == Sheet::Menu, "menu click");
            auto menu = capture(name + "-menu");
            checkLens(menu, {1286, 236, 4, 235});
            checkLens(menu, {1685, 238, 4, 245});
            verifyPanel(menu, {1318, 226, 340, 270}, b.t.sheet, "menu palette");
            key(Qt::Key_Escape);
        }
        pointer("page");
        if (b.motion) {
            for (int flat = 1; flat <= 3; flat++) {
                scene.sample = flat;
                scene.update();
                auto frame = capture(name + QStringList{"", "-black", "-white", "-color"}[flat]);
                compare(frame, false);
                ensure(frame.copy(856, 159, 204, 26) == idle.copy(856, 159, 204, 26), "opaque host control");
                ensure(frame.pixelColor(654, 168) == b.t.base, "header unaffected by the backdrop");
            }
        }
        ensure(b.view == view && b.surface()->doc()->url().path() == "/ice", "viewport unchanged");
        report();
    }
    if (b.motion) {
        scene.sample = 0;
        scene.update();
        for (int i = 0; i < 8; i++)
            key(Qt::Key_T, ctrl);
        key(Qt::Key_2, ctrl);
        pointer("page");
        pointer("count");
        ensure(b.sheet.count < b.sheet.items.size() && b.sheet.kind == Sheet::Tabs, "glass overflow");
        capture("overflow");
        key(Qt::Key_Escape);
        QImage pair(3000, 928, QImage::Format_RGB32);
        QPainter p(&pair);
        p.drawImage(0, 0, frames[0]);
        p.drawImage(1500, 0, frames[1]);
        p.end();
        ensure(pair.save("/test/core-comparison.png"), "unscaled window crops");
        log << "PASS Dark to Light, frame edges, URL, tabs, commands, tooltip, menu, transparent popup "
               "margins and 1445x820 identical web pixels on Koi/black/white/saturated stripes"
            << Qt::endl;
    }
    seat.closeWriteChannel();
    seat.waitForFinished(1400);
    log << "PASS both palettes, address, native list, commands, focus, constant geometry" << Qt::endl;
    return 0;
}
