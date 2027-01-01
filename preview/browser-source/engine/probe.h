// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "origin.h"
#include <QtCore/QTextStream>
#include <QtTest/QTest>
#include <QtCore/QElapsedTimer>

inline void ensure(bool value, const char *label) {
    if (!value)
        qFatal("FAIL %s", label);
}

class Recorder final : public QObject {
    QWidget &window;
    QTimer timer;
    QElapsedTimer clock;
    QFile file{"/test/video/frames.txt"};
    QByteArray previous;
    qint64 last = 0;
    int count = 0;
    bool taking = false;

  public:
    Recorder(QWidget &w) : window(w) {
        timer.setTimerType(Qt::PreciseTimer);
        connect(&timer, &QTimer::timeout, this, [this] { capture(); });
    }
    void start() {
        ensure(QDir().mkpath("/test/video") && file.open(QIODevice::WriteOnly), "video workspace");
        clock.start();
        capture();
        timer.start(50);
    }
    void capture() {
        if (taking)
            return;
        taking = true;
        const auto now = clock.elapsed();
        auto name = QByteArray::number(++count) + ".jpg";
        if (!previous.isEmpty())
            file.write("file '" + previous + "'\nduration " +
                       QByteArray::number((now - last) / 1000., 'f', 3) + "\n");
        ensure(window.grab().save("/test/video/" + QString::fromLatin1(name), "JPG", 94), "capture frame");
        previous = name;
        last = now;
        taking = false;
    }
    void stop() {
        timer.stop();
        capture();
        file.write("file '" + previous + "'\n");
        file.close();
    }
};

inline void benchmark(WebTrial::Window &b, QTextStream &log) {
    // Measure the key-to-visible-document round trip. This is deliberately
    // separate from the recording and is not a GPU presentation timestamp.
    const auto focused = [&] { return b.isDocument(QApplication::focusWidget()); };
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m) {
        QTest::keyClick(b.windowHandle(), k, m);
        QApplication::processEvents();
    };
    const auto ctrl = Qt::ControlModifier;
    if (b.motion) {
        QTest::qWait(400);
        QVector<double> ms;
        for (int i = 0; i < 22; i++) {
            const int prior = b.state.current().id;
            QElapsedTimer watch;
            QEventLoop reply;
            QTimer::singleShot(1600, &reply, &QEventLoop::quit);
            watch.start();
            key(Qt::Key_Tab, ctrl);
            ensure(prior != b.state.current().id && focused(), "warm switch focus");
            qint64 elapsed = -1;
            b.surface()->doc()->runJavaScript("document.visibilityState", [&](QVariant result) {
                elapsed = watch.nsecsElapsed();
                reply.quit();
                ensure(result.toString() == "visible" && focused(), "visible switched document");
            });
            if (elapsed < 0)
                reply.exec();
            ensure(elapsed >= 0, "visible callback");
            if (i >= 2)
                ms << double(elapsed) / 1e6;
            QTest::qWait(60);
        }
        std::sort(ms.begin(), ms.end());
        log << (b.glass ? "glass " : "matte ")
            << "Ctrl+Tab to focused visible DOM reply, 1200x742, 2 warmups + 20 samples, ms (sorted)";
        for (double sample : ms)
            log << " " << QString::number(sample, 'f', 2);
        log << Qt::endl
            << "median_ms " << QString::number((ms[9] + ms[10]) * .5, 'f', 2) << " p95_ms "
            << QString::number(ms[18], 'f', 2) << Qt::endl;
    }
}

inline int probe(WebTrial::Window &b, const QUrl &origin, bool site, FixtureOrigin &fixture) {
    using namespace WebTrial;
    QTextStream log(stdout);
    const QString mode = site ? "public" : b.motion ? "engine" : "still";
    ensure(QTest::qWaitForWindowActive(&b, 3500), "window active");
    QTest::qWait(300);
    log << "KWin Wayland  scale " << b.devicePixelRatioF() << "  motion " << b.motion << "  Qt " << qVersion()
        << "  WebEngine " << qWebEngineVersion() << "  Chromium " << qWebEngineChromiumVersion() << "  patch "
        << qWebEngineChromiumSecurityPatchVersion() << Qt::endl;
    ensure(qFuzzyCompare(b.devicePixelRatioF(), 1.25) && b.focusMode && b.profile.isOffTheRecord(),
           "private profile at 125%");
    auto save = [&](QString tag) {
        QTest::qWait(210);
        ensure(b.grab().save("/test/" + mode + "-" + tag + ".png"), "capture");
    };
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(b.windowHandle(), k, m);
        QApplication::processEvents();
    };
    const auto ctrl = Qt::ControlModifier;
    auto type = [&](const QString &url) {
        key(Qt::Key_L, ctrl);
        ensure(b.edit.hasFocus(), "Ctrl+L focuses edit");
        QTest::keyClicks(&b.edit, url);
        ensure(b.edit.text() == url, "entered full address");
        key(Qt::Key_Return);
    };
    auto url = [&](QString path) { return origin.resolved(QUrl(path)).toString(QUrl::FullyEncoded); };
    auto loaded = [&](QString title) {
        const auto ok = QTest::qWaitFor(
            [&] {
                return b.surface() && !b.loading() && b.surface()->error.isEmpty() &&
                       b.surface()->doc()->title() == title && !b.surface()->doc()->isLoading();
            },
            site ? 15500 : 4500);
        if (!ok && b.surface())
            qWarning() << "Current" << b.surface()->doc()->url() << b.surface()->doc()->title()
                       << b.surface()->error << b.loading();
        ensure(ok, "document loaded");
        QTest::qWait(190);
        ensure(b.surface()->doc()->renderProcessPid() > 0 && b.page().url == full(b.surface()->doc()->url()),
               "live renderer and actual URL");
    };
    auto verifyText = [&](QString expected) {
        QString result;
        bool finished = false;
        b.surface()->doc()->toPlainText([&](QString value) {
            result = value;
            finished = true;
        });
        ensure(QTest::qWaitFor([&] { return finished; }, 2200), "renderer text callback");
        ensure(result.simplified().contains(expected, Qt::CaseInsensitive), "renderer text");
    };
    auto focused = [&] { return b.isDocument(QApplication::focusWidget()); };
    auto js = [&](QString expression) {
        QVariant result;
        bool finished = false;
        b.surface()->doc()->runJavaScript(expression, [&](QVariant v) {
            result = v;
            finished = true;
        });
        ensure(QTest::qWaitFor([&] { return finished; }, 1800), "local DOM response");
        return result;
    };
    auto click = [&](QString id) {
        auto pos = js("(()=>{let r=document.getElementById('" + id +
                      "').getBoundingClientRect();return [r.x+r.width/2,r.y+r.height/2]})()")
                       .toList();
        ensure(pos.size() == 2, "link rectangle");
        const auto point = b.view.topLeft() + QPoint(qRound(pos[0].toDouble()), qRound(pos[1].toDouble()));
        QTest::mouseMove(b.windowHandle(), point);
        QTest::qWait(140);
        QTest::mouseClick(b.windowHandle(), Qt::LeftButton, Qt::NoModifier, point, 40);
    };
    if (site) {
        type(origin.toString());
        loaded("Example Domain");
        ensure(b.surface()->doc()->url() == origin, "public URL exact");
        save("dark");
        verifyText("documentation examples");
        key(Qt::Key_L, ctrl);
        ensure(b.edit.selectedText() == origin.toString(), "public Ctrl+L");
        save("address");
        key(Qt::Key_Escape);
        ensure(focused(), "public focus");
        log << "PASS https://example.com/  renderer, title, text, URL and focus" << Qt::endl;
        return 0;
    }

    for (const auto &s : {"file:///tmp/file", "javascript:alert(1)", "data:text/plain,abc",
                          "https://user:pass@example.com/", "about:blank"})
        ensure(!parse(s).isValid(), "unsafe input rejected");
    const auto host =
        b.compactHost("http://a-very-long-host-with-a-long-label.example.com", b.t.role("action"), 149);
    ensure(host.startsWith("http://") && host.endsWith(".com"), "preserve HTTP and domain suffix");
    ensure(parse("example.com").scheme() == "https", "default HTTPS");
    ensure(!b.glass && !b.sheet.glass && b.grab().toImage().pixelColor(284, 32) == b.t.base,
           "automatic matte fallback");
    log << "PASS opaque frame and matte sheet without optical effect" << Qt::endl;
    ensure(b.edit.hasFocus(), "initial URL focus");
    save("start");
    const auto ice = url("/ice?frame=1#study");
    type(ice);
    loaded("Вираж");
    verifyText("Вираж");
    save("dark");
    const auto px = b.grab().toImage();
    const auto c = px.pixelColor(px.width() / 2, px.height() / 3);
    ensure(c.blue() > c.red() + 45, "captured web surface");
    ensure(focused(), "focus after load");
    QFile status("/proc/" + QString::number(b.surface()->doc()->renderProcessPid()) + "/status");
    ensure(status.open(QIODevice::ReadOnly), "renderer security status");
    const auto fields = status.readAll().split('\n');
    ensure(fields.contains("Seccomp:\t2") && fields.contains("NoNewPrivs:\t1"), "sandbox runtime flags");
    log << "PASS local HTTP, renderer PID, Seccomp=2, NoNewPrivs=1, page text, visible pixels and profile"
        << Qt::endl;
    js("setTimeout(()=>{window.open('/letter', '_blank');window.attempted=true},0)");
    ensure(QTest::qWaitFor([&] { return js("window.attempted").toBool(); }, 1500), "local popup requested");
    QTest::qWait(220);
    ensure(b.windowsOpened == 0 && b.state.tabs.size() == 1, "unsolicited window blocked");
    b.maximize();
    ensure(QTest::qWaitFor([&] { return b.isMaximized() && b.size() == b.screen()->size(); }, 2400),
           "maximize before recording");
    QTest::qWait(280);
    Recorder video(b);
    if (b.motion)
        video.start();
    auto pause = [&](int ms) {
        if (b.motion)
            QTest::qWait(ms);
    };
    pause(560);
    key(Qt::Key_L, ctrl);
    ensure(b.edit.hasFocus() && b.edit.selectedText() == ice, "full query and fragment selected");
    save("address");
    pause(680);
    key(Qt::Key_Escape);
    ensure(focused(), "Esc returns to document");
    click("next");
    loaded("Рябь");
    verifyText("Рябь");
    ensure(b.canGo(-1), "engine history");
    pause(510);
    key(Qt::Key_Left, Qt::AltModifier);
    loaded("Вираж");
    ensure(b.page().url == ice && b.canGo(1), "back with query and fragment");
    pause(410);
    key(Qt::Key_Right, Qt::AltModifier);
    loaded("Рябь");
    const int first = b.state.current().id;
    const auto *old = b.surface()->doc();
    pause(400);
    click("letter");
    ensure(QTest::qWaitFor([&] { return b.windowsOpened == 1 && b.state.tabs.size() == 2; }, 2500),
           "user link opens as tab");
    loaded("Литера");
    ensure(b.surface()->doc() != old && !b.canGo(-1), "separate page history");
    ensure(b.surface()->doc()->backgroundColor() == Qt::white, "document restores engine background");
    save("letter");
    click("sample");
    key(Qt::Key_A, ctrl);
    key(Qt::Key_B);
    key(Qt::Key_C);
    key(Qt::Key_Left);
    key(Qt::Key_Backspace);
    auto sample = [&] { return js("document.getElementById('sample').value").toString(); };
    ensure(QTest::qWaitFor([&] { return sample() == "c"; }, 1000), "web form gets arrows and Backspace");
    key(Qt::Key_A, ctrl);
    key(Qt::Key_S, Qt::ShiftModifier);
    key(Qt::Key_A);
    key(Qt::Key_I);
    ensure(QTest::qWaitFor([&] { return sample().toLower() == "sai"; }, 1200), "typed test text");
    const auto text = sample();
    QTest::qWait(130);
    pause(380);
    key(Qt::Key_A, ctrl | Qt::ShiftModifier);
    ensure(b.sheet.kind == Sheet::Tabs, "tab selector");
    save("tabs");
    pause(670);
    key(Qt::Key_Escape);
    key(Qt::Key_Tab, ctrl);
    ensure(focused() && b.state.current().id == first && b.surface()->doc() == old && b.canGo(-1),
           "Ctrl+Tab returns to first renderer");
    pause(560);
    key(Qt::Key_Tab, ctrl | Qt::ShiftModifier);
    ensure(b.state.current().id != first && b.page().title == "Литера", "reverse Ctrl+Tab");
    ensure(QTest::qWaitFor(focused, 500), "focus after reverse Ctrl+Tab");
    ensure(js("document.getElementById('sample').value").toString() == text, "restore form state");
    pause(420);
    key(Qt::Key_Tab, ctrl);
    key(Qt::Key_F8);
    save("light");
    pause(570);
    key(Qt::Key_F11);
    ensure(QTest::qWaitFor([&] { return b.isFullScreen() && !b.header(); }, 1600), "fullscreen");
    auto fullView = b.view;
    pause(340);
    QTest::mouseMove(b.windowHandle(), {130, 1});
    ensure(QTest::qWaitFor([&] { return b.header() && b.view == fullView; }, 800),
           "hover reveal over WebEngine");
    pause(370);
    key(Qt::Key_L, ctrl);
    ensure(b.edit.hasFocus() && b.view == fullView, "overlay keeps viewport");
    save("fullscreen");
    pause(540);
    key(Qt::Key_Escape);
    QTest::qWait(110);
    key(Qt::Key_Escape);
    QTest::qWait(210);
    ensure(QTest::qWaitFor([&] { return !b.isFullScreen() && b.isMaximized(); }, 1800), "fullscreen exit");
    pause(430);
    if (b.motion)
        video.stop();
    b.maximize();
    ensure(QTest::qWaitFor([&] { return !b.isMaximized() && b.width() == 1200; }, 1800),
           "restore after recording");
    log << "PASS full URL, Esc, back/forward, click to new tab, independent renderer and form, Ctrl+Tab, F8, "
           "F11"
        << Qt::endl;
    ensure(QTest::qWaitFor([&] { return qAbs(js("window.innerWidth").toInt() - b.view.width()) <= 1; }, 2200),
           "web viewport restored");
    benchmark(b, log);
    click("download");
    ensure(QTest::qWaitFor([&] { return b.downloadsCancelled == 1 && b.notice.isVisible(); }, 2300),
           "download cancelled");
    save("download");
    const QDir folder(b.profile.downloadPath());
    ensure(folder.absolutePath().startsWith("/test/home/") && (!folder.exists() || folder.isEmpty()),
           "no downloaded file");
    log << "PASS unsolicited popup blocked, download cancelled, private Downloads empty" << Qt::endl;
    key(Qt::Key_W, ctrl);
    ensure(b.state.tabs.size() == 1 && b.page().title == "Литера", "close");
    key(Qt::Key_T, ctrl | Qt::ShiftModifier);
    loaded("Рябь");
    ensure(b.canGo(-1), "restored native history");
    key(Qt::Key_Left, Qt::AltModifier);
    loaded("Вираж");
    key(Qt::Key_T, ctrl);
    ensure(b.edit.hasFocus() && b.state.tabs.size() == 3, "new blank tab");
    QTest::keyClicks(&b.edit, "file:///tmp/local");
    key(Qt::Key_Return);
    ensure(b.edit.hasFocus() && !b.surface(), "blocked scheme opens no page");
    key(Qt::Key_Escape);
    type(url("/slow"));
    ensure(QTest::qWaitFor([&] { return b.loading(); }, 1000), "native loading signal");
    key(Qt::Key_F8);
    QTest::qWait(220);
    ensure(b.t.light == false && b.surface()->doc()->backgroundColor() == b.t.canvas,
           "uncommitted navigation uses dark palette");
    save("pending-dark");
    key(Qt::Key_F8);
    ensure(b.t.light && b.surface()->doc()->backgroundColor() == b.t.canvas,
           "pending page updates on theme change");
    save("loading");
    key(Qt::Key_Escape);
    ensure(QTest::qWaitFor([&] { return !b.loading(); }, 1500), "stop");
    type(url("/error"));
    ensure(
        QTest::qWaitFor([&] { return b.surface() && !b.surface()->error.isEmpty() && !b.loading(); }, 4500),
        "actual connection error");
    save("error");
    fixture.recovered = true;
    QTest::mouseClick(b.windowHandle(), Qt::LeftButton, Qt::NoModifier,
                      b.tools.value("choose")->geometry().center());
    loaded("Вираж");
    ensure(b.page().url == url("/error") && focused(), "retry keeps same URL and restores focus");
    if (!b.motion)
        ensure(!b.profile.settings()->testAttribute(QWebEngineSettings::ScrollAnimatorEnabled) &&
                   !b.t.feedback && b.sheet.enter.state() != QAbstractAnimation::Running &&
                   b.slide.state() != QAbstractAnimation::Running,
               "reduced animation");
    log << "PASS download blocked, close and restore engine history, Ctrl+T, scheme check, loading, stop, "
           "error, recovery"
        << Qt::endl;
    return 0;
}
