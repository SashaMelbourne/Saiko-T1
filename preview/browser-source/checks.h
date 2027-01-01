// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QTextStream>
#include <QtGui/QWheelEvent>
#include <QtGui/QInputMethodEvent>

inline void require(bool value, const char *label) {
    if (!value) {
        qCritical("FAIL %s", label);
        std::exit(2);
    }
}
inline int verify(Browser &b) {
    require(QApplication::platformName() == "offscreen", "offscreen platform for UI checks");
    QTest::qWait(130);
    QTextStream log(stdout);
    const bool capture =
        qFuzzyCompare(b.devicePixelRatioF(), 1.25) && b.motion && !qEnvironmentVariableIsSet("LAB_TEST_ONLY");
    log << "Qt " << qVersion() << "  " << QApplication::platformName() << "  scale " << b.devicePixelRatioF()
        << "  motion " << b.motion << "  capture " << capture << Qt::endl;
    auto save = [&](QString name, QRect area = QRect()) {
        if (!capture)
            return;
        auto pix = area.isEmpty() ? b.grab() : b.grab(area);
        require(!pix.isNull() && pix.save("frames/" + name + ".png"), qPrintable("write " + name));
    };
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        auto *target = b.focusWidget();
        QTest::keyClick(target ? target : static_cast<QWidget *>(&b), k, m);
        QApplication::processEvents();
    };
    auto button = [&](QString name) {
        auto *c = b.tools.value(name);
        require(c && c->isVisible() && c->isEnabled(), qPrintable("Button " + name));
        return c;
    };
    auto click = [&](QString name, Qt::MouseButton which = Qt::LeftButton) {
        QTest::mouseClick(button(name), which);
        QApplication::processEvents();
    };
    auto point = [&](QString name) {
        QTest::mouseMove(b.windowHandle(), button(name)->geometry().center());
        QTest::qWait(120);
    };
    auto rest = [&] {
        QCursor::setPos(b.mapToGlobal(QPoint(300, 290)));
        QTest::mouseMove(b.windowHandle(), QPoint(300, 290));
        QTest::qWait(b.motion ? 165 : 15);
    };
    auto enter = [&](QString s) {
        QInputMethodEvent ime;
        ime.setCommitString(s);
        QApplication::sendEvent(&b.edit, &ime);
        QApplication::processEvents();
        require(b.edit.text() == s, "Unicode input commit");
    };
    auto fresh = [&](bool light, bool focus, int width = 1200, int height = 742) {
        b.dismiss();
        b.stop();
        b.state = Session();
        b.resize(width, height);
        b.themes(light);
        if (b.focusMode != focus)
            key(Qt::Key_F7);
        b.layoutChrome();
        b.setFocus();
        rest();
    };
    const auto ctrl = Qt::ControlModifier;
    const auto shiftCtrl = ctrl | Qt::ShiftModifier;
    QList<QImage> rows;
    // Compare the same live document across chrome changes, before testing
    // unrelated navigations or window resizes. Crop *after* rasterization
    // to avoid a partial pixel at the right edge of a sub-widget grab.
    fresh(false, false);
    const auto viewport = b.view;
    const auto ratio = b.devicePixelRatioF();
    const auto patch =
        QRectF(viewport.x() + 24, viewport.y() + 24, viewport.width() - 48, viewport.height() - 48);
    const auto physical = QRectF(patch.topLeft() * ratio, patch.size() * ratio).toRect();
    const auto unchanged = b.grab().toImage().copy(physical);
    for (auto k : {Qt::Key_F7, Qt::Key_F8, Qt::Key_F7, Qt::Key_F8}) {
        key(k);
        rest();
        require(b.view == viewport && b.grab().toImage().copy(physical) == unchanged,
                "page pixels stay unchanged");
    }
    log << "PASS identical page pixels during F7/F8" << Qt::endl;
    for (bool light : {false, true}) {
        for (bool focus : {false, true}) {
            fresh(light, focus);
            QString name = QString(focus ? "focus-" : "line-") + (light ? "light" : "dark");
            save(name);
            const QRect stripe(0, 0, b.width(), Browser::bar + 20);
            if (capture)
                rows.append(b.grab(stripe).toImage());
            point(focus ? "new" : "closeTab");
            require(button(focus ? "new" : "closeTab")->underMouse(), "under pointer");
            save(name + "-hover", stripe);
            rest();
            const auto dims = b.view;
            if (focus) {
                point("tabs");
                QTest::qWait(260);
                require(b.sheet.kind == Sheet::Tabs && b.peek, "delayed tabs on hover");
                QTest::mouseMove(b.windowHandle(), QPoint(700, 300));
                QTest::qWait(320);
                require(b.sheet.kind == Sheet::None, "dismiss hover");
            }
            click("tabs");
            QTest::qWait(130);
            require(b.sheet.kind == Sheet::Tabs && b.view == dims, "list has no layout side effects");
            if (focus)
                save(name + "-tabs");
            key(Qt::Key_Down);
            key(Qt::Key_Return);
            require(b.state.selected == 2, "arrow and enter");
            key(Qt::Key_Tab, shiftCtrl);
            require(b.state.selected == 1, "reverse tab");
            key(Qt::Key_Tab, ctrl);
            require(b.state.selected == 2, "next tab");
            key(Qt::Key_2, ctrl);
            key(Qt::Key_L, ctrl);
            QTest::qWait(150);
            require(b.edit.hasFocus() && b.edit.selectedText() == "forma.test/ice", "address selected");
            require(button("close")->isVisible() && button("max")->isVisible(),
                    "native window controls during input");
            if (focus)
                save(light ? "address" : "address-dark");
            QTest::mouseMove(b.windowHandle(),
                             b.sheet.pos() + QPoint(32, b.sheet.head + 2 * b.sheet.unit + 8));
            require(b.sheet.row == 2 && b.sheet.row == b.sheet.hovered,
                    "suggestions hover mirrors keyboard target");
            key(Qt::Key_Return);
            require(b.state.selected == 2 && b.page().site == Spectrum, "open highlighted suggestion");
            key(Qt::Key_2, ctrl);
            key(Qt::Key_L, ctrl);
            enter("Рябь");
            require(b.sheet.items.size() == 1 && b.sheet.items[0].text == "Рябь", "local Cyrillic search");
            key(Qt::Key_Return);
            require(b.page().title == "Рябь" && b.loading() && !b.edit.isVisible(), "local result");
            if (focus && !light) {
                QTest::qWait(56);
                save("loading", stripe);
            }
            key(Qt::Key_Escape);
            require(!b.loading(), "stop progress");
            key(Qt::Key_Left, Qt::AltModifier);
            require(b.page().title == "Вираж", "history back");
            key(Qt::Key_Right, Qt::AltModifier);
            require(b.page().title == "Рябь", "history forward");
            key(Qt::Key_W, ctrl);
            require(b.state.tabs.size() == 3, "close current");
            key(Qt::Key_T, shiftCtrl);
            require(b.state.tabs.size() == 4 && b.state.selected == 1 && b.page().title == "Рябь" &&
                        b.state.current().canGo(-1),
                    "undo close with history");
            click("back");
            require(b.page().title == "Вираж", "back action");
            click("nextPic");
            require(b.page().title == "Рябь", "gallery next action");
            key(Qt::Key_T, ctrl);
            require(b.page().site == Blank && b.edit.hasFocus(), "new tab input");
            key(Qt::Key_Escape);
            require(!b.edit.isVisible() && b.page().site == Blank, "cancel input");
            if (focus && !light)
                save("new-tab");
            key(Qt::Key_L, ctrl);
            enter("missing.test");
            key(Qt::Key_Return);
            require(b.page().site == Missing, "unknown URL stays offline");
            if (focus && !light) {
                QTest::qWait(420);
                save("error");
            }
            key(Qt::Key_L, ctrl);
            enter(">");
            require(b.sheet.items.size() >= 5, "commands");
            if (focus && light) {
                QTest::qWait(135);
                save("commands", QRect(0, 0, b.width(), 435));
            }
            key(Qt::Key_Escape);
            key(Qt::Key_W, ctrl);
            key(Qt::Key_2, ctrl);
            click("menu");
            require(b.sheet.kind == Sheet::Menu, "menu");
            key(Qt::Key_Escape);
            require(b.sheet.kind == Sheet::None, "dismiss menu");
            key(Qt::Key_Tab);
            auto first = b.focusWidget();
            require(first && first->objectName() == (focus ? "tabs" : "back"), "keyboard order");
            key(Qt::Key_L, ctrl);
            key(Qt::Key_Escape);
            require(first == b.focusWidget(), "restore focus");
            fresh(light, focus, 520, 430);
            save(name + "-narrow");
            const int minHost =
                QFontMetrics(b.t.role("action")).horizontalAdvance("forma.test") + (focus ? 49 : 73);
            require(b.address.width() >= minHost, "narrow domain");
            key(Qt::Key_L, ctrl);
            require(b.edit.geometry().right() < button("min")->x(), "narrow input metrics");
            key(Qt::Key_Escape);
            for (int i = 0; i < 10; i++)
                b.state.open(pages[i % pages.size()]);
            b.layoutChrome();
            int original = b.state.current().id;
            key(Qt::Key_A, shiftCtrl);
            QTest::qWait(140);
            require(b.sheet.count < b.sheet.items.size() && b.sheet.first > 0,
                    "overflow list scrolls to selection");
            if (!light && focus)
                save("overflow");
            const QPointF point(100, 65);
            QWheelEvent wheel(point, b.sheet.mapToGlobal(point), QPoint(), QPoint(0, 120), Qt::NoButton,
                              Qt::NoModifier, Qt::ScrollUpdate, false);
            QApplication::sendEvent(&b.sheet, &wheel);
            require(b.sheet.row == b.sheet.hovered, "keyboard target matches hovered tab");
            require(b.sheet.row < b.sheet.first + b.sheet.count && b.sheet.row >= b.sheet.first,
                    "keyboard target after scrolling");
            int closeId = b.sheet.items[b.sheet.row].tab;
            key(Qt::Key_Delete);
            require(b.state.index(closeId) < 0 && b.state.current().id == original,
                    "delete visible without changing current");
            key(Qt::Key_Escape);
            key(Qt::Key_T, shiftCtrl);
            require(b.state.current().id == closeId, "restore exact duplicate");
            key(Qt::Key_1, ctrl);
            key(Qt::Key_9, ctrl);
            require(b.state.current().id == original, "last tab");
            if (!focus) {
                click("tab" + QString::number(original), Qt::MiddleButton);
                require(b.state.index(original) < 0, "middle click tab");
            }
            log << "PASS " << name << "  keyboard, pointer, input, history, overflow, narrow, reopen"
                << Qt::endl;
        }
    }
    if (capture) {
        fresh(true, true);
        for (int i = 0; i < pages.size(); i++) {
            b.visit(pages[i]);
            b.stop();
            rest();
            save("study-" + QString::number(i + 1));
        }
        QImage strip(rows[0].width(), rows[0].height() * 4, QImage::Format_RGB32);
        QPainter p(&strip);
        for (int i = 0; i < 4; i++) {
            rows[i].setDevicePixelRatio(1);
            p.drawImage(0, i * rows[i].height(), rows[i]);
        }
        p.end();
        require(strip.save("frames/headers.png"), "header contact sheet");
    }
    fresh(false, true);
    click("max");
    QTest::qWait(160);
    require(b.isMaximized(), "native maximize");
    key(Qt::Key_F11);
    QTest::qWait(160);
    require(b.isFullScreen() && !b.header(), "fullscreen");
    auto fullscreen = b.view;
    save("fullscreen");
    QTest::mouseMove(b.windowHandle(), {100, 1});
    QTest::qWait(130);
    require(b.header() && b.view == fullscreen, "fullscreen edge reveal");
    save("reveal");
    key(Qt::Key_Escape);
    QTest::qWait(140);
    require(b.isMaximized(), "fullscreen restores maximize");
    click("max");
    QTest::qWait(140);
    require(!b.isMaximized() && !b.isFullScreen(), "window restore");
    log << "PASS fullscreen, edge reveal, native window states" << Qt::endl;
    click("close");
    require(!b.isVisible(), "window close");
    return 0;
}

// Exercise actual window state transitions under a private Wayland compositor.
// No synthetic pointer movement or shortcuts are sent to the desktop.
inline int verifyKWin(Browser &b) {
    require(QApplication::platformName().startsWith("wayland") &&
                qEnvironmentVariable("WAYLAND_DISPLAY") == "saiko-lab" &&
                qEnvironmentVariable("XDG_RUNTIME_DIR") == "/test/run",
            "private KWin session");
    require(QTest::qWaitForWindowExposed(&b, 3500), "KWin exposes window");
    QTest::qWait(400);
    auto screen = b.screen()->geometry();
    auto initial = b.size();
    QTextStream log(stdout);
    log << "KWin Wayland Qt " << qVersion() << "  screen " << screen.width() << "x" << screen.height()
        << "  scale " << b.devicePixelRatioF() << "  motion " << b.motion << Qt::endl;
    auto save = [&](QString name) {
        QTest::qWait(220);
        require(b.grab().save("/test/kwin-" + name + ".png"), "KWin client capture");
    };
    auto key = [&](Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) {
        QTest::keyClick(b.focusWidget() ? b.focusWidget() : static_cast<QWidget *>(&b), k, m);
        QApplication::processEvents();
    };
    auto click = [&](QString name) {
        auto *btn = b.tools.value(name);
        require(btn && btn->isVisible(), "visible button");
        QTest::mouseClick(btn, Qt::LeftButton);
    };
    for (bool light : {false, true}) {
        if (light != b.t.light)
            key(Qt::Key_F8);
        const auto color = QString(light ? "light" : "dark");
        save(color);
        auto before = b.view;
        key(Qt::Key_L, Qt::ControlModifier);
        require(b.edit.hasFocus() && before == b.view, "edit overlay");
        key(Qt::Key_Escape);
        click("max");
        require(QTest::qWaitFor([&] { return b.isMaximized() && b.size() == screen.size(); }, 3000),
                "KWin maximize geometry");
        if (!light)
            save("max");
        key(Qt::Key_F11);
        require(QTest::qWaitFor([&] { return b.isFullScreen() && !b.header() && b.view == b.rect(); }, 3000),
                "KWin fullscreen");
        auto full = b.view;
        key(Qt::Key_L, Qt::ControlModifier);
        require(b.header() && b.view == full && b.edit.hasFocus(),
                "fullscreen edit reveal without moving page");
        if (light)
            save("edit");
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        require(QTest::qWaitFor([&] { return b.isMaximized() && !b.isFullScreen(); }, 3000),
                "KWin return to maximize");
        click("max");
        require(QTest::qWaitFor([&] { return !b.isFullScreen() && !b.isMaximized() && initial == b.size(); },
                                3000),
                "KWin restore geometry");
        log << "PASS " << color << "  window " << initial.width() << "x" << initial.height()
            << " -> maximize -> fullscreen -> edit -> maximize -> restore" << Qt::endl;
    }
    click("min");
    require(QTest::qWaitFor([&] { return b.isMinimized() || !b.isActiveWindow(); }, 3000), "KWin minimize");
    log << "PASS minimize" << Qt::endl;
    b.close();
    return 0;
}
