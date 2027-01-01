// SPDX-License-Identifier: GPL-2.0-or-later
// Private Browser member fragment. There are no foreign child surfaces in the strip.
// Page names and favicons are confined to tab bounds. The origin is drawn separately
// from the parsed URL. A pending HTTPS URL is deliberately not a certificate badge.
#ifndef SAIKO_INLINE
#error This header is only for the isolated Focus tab trial
#endif
    virtual bool coverDocument() { return emptyGlass(); }
    virtual bool emptyGlass() { return false; }
    int firstTab = 0, visibleTabs = 0, slotWidth = 0, tabsX = 0;
    int dragId = 0, dragTarget = 0, wheelStep = 0;
    QPoint dragStart;
    bool dragging = false;

    bool compactEditor() { return false; }
    void alignEditor() {
        // The text never participates in layout. Nearby controls are
        // occluded only for the lifetime of the editor. Nothing moves.
        const int W=width(), fw=qMin(580,W-176);
        const int start=address.x()<=8 && !isFullScreen()?view.left():qMax(8,address.x());
        field=QRect(qMin(start,W-164-fw),6,fw,37);
        edit.setFont(t.font(15,400));
        edit.setGeometry(field.adjusted(38,2,-48,-2));
        visibilityForEdit(true);
        edit.raise();
        update(0, 0, width(), bar);
    }
    int tabMenuLeft(int w) const {
        const auto *button = tools.value("tabs");
        const int right = button ? button->geometry().right() : address.left() - 8;
        return qBound(8, right - w, width() - w - 8);
    }
    void endTabDrag() {
        if (auto *btn = tools.value("tab" + QString::number(dragId))) {
            btn->setDown(false);
            btn->unsetCursor();
        }
        dragId = dragTarget = 0;
        dragging = false;
        update(0, 0, width(), bar);
        for (auto *btn : order)
            if (btn->objectName().startsWith("tab"))
                btn->update();
    }
    bool handleTabPointer(QWidget *w, QEvent *e) {
        const auto type = e->type();
        if (type == QEvent::WindowDeactivate || type == QEvent::Hide || type == QEvent::KeyPress ||
            type == QEvent::UngrabMouse) {
            if (dragId &&
                (w == this || type == QEvent::KeyPress || w == tools.value("tab" + QString::number(dragId)))) {
                const bool cancel = dragging && type == QEvent::KeyPress &&
                                    static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape;
                endTabDrag();
                if (cancel)
                    return true;
            }
            return false;
        }
        if (sheet.isVisible() || (edit.isVisible() && !compactEditor()) || !header() || !slotWidth)
            return false;
        const auto key = w->objectName();
        if (!key.startsWith("tab") || tools.value(key) != w)
            return false;
        if (type == QEvent::Wheel) {
            auto *wheel = static_cast<QWheelEvent *>(e);
            const auto delta = wheel->angleDelta();
            wheelStep += delta.y() ? delta.y() : delta.x();
            if (qAbs(wheelStep) >= 120) {
                const int step = wheelStep > 0 ? -1 : 1;
                wheelStep = 0;
                cycle(step);
            }
            e->accept();
            return true;
        }
        if (type == QEvent::ToolTip && dragging)
            return true;
        // The second press of a quick select-then-drag is a double-click in Qt.
        const bool press = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick;
        if (!press && type != QEvent::MouseMove && type != QEvent::MouseButtonRelease)
            return false;
        auto *m = static_cast<QMouseEvent *>(e);
        const int id = key.mid(3).toInt();
        if (!id)
            return false;
        const auto point = w->mapTo(this, m->position().toPoint());
        if (press && m->button() == Qt::LeftButton) {
            dragId = id;
            dragStart = point;
            dragging = false;
        } else if (id == dragId && type == QEvent::MouseMove && m->buttons().testFlag(Qt::LeftButton)) {
            if (!dragging && (point - dragStart).manhattanLength() < QApplication::startDragDistance())
                return false;
            dragging = true;
            hint.hide();
            w->setCursor(Qt::ClosedHandCursor);
            const int pos = firstTab + qBound(0, (point.x() - tabsX) / slotWidth, visibleTabs - 1);
            const int target = point.y() >= -bar && point.y() <= bar * 2 && pos < state.tabs.size()
                                   ? state.tabs.at(pos).id
                                   : 0;
            if (target != dragTarget) {
                dragTarget = target;
                for (auto *btn : order)
                    if (btn->objectName().startsWith("tab"))
                        btn->update();
            }
            return true;
        } else if (id == dragId && type == QEvent::MouseButtonRelease && m->button() == Qt::LeftButton) {
            if (!dragging) {
                dragId = 0;
                return false;
            }
            const int from = state.index(dragId), to = state.index(dragTarget);
            endTabDrag();
            if (from >= 0 && to >= 0 && from != to) {
                const int current = state.current().id;
                state.tabs.move(from, to);
                state.selected = state.index(current);
                layoutChrome();
                if (!edit.isVisible())
                    focusPage();
            }
            return true;
        }
        return false;
    }
    // The active tab is 35 high. Use one 21 x 21 hover at its midline,
    // with 7 logical pixels of air (7.5 horizontally at the outer edge).
    static QRectF tabGlyphFace(const QRectF &slot) {
        return QRectF(slot.center()-QPointF(10.5,10.5), QSizeF(21,21));
    }
    void stripButton(int index, int x, int w) {
        const auto &tab = state.tabs.at(index);
        const bool active = index == state.selected;
        const int id = tab.id;
        const auto pg = tab.page();
        const QString key = "tab" + QString::number(id);
        const bool site=pg.site==Web;
        const auto origin=trustedOrigin(pg.url,site && failedTab(id));
        const auto identity=origin.valid ? (origin.http ? origin.label : "https://"+origin.label)
                                         : site ? QString("Адрес недоступен") : QString();
        const QString description=(active ? QString("Текущая вкладка. ") : QString("Вкладка. "))+
                                  identity+"  "+pg.title;
        const bool busy=active && loading();
        const bool issue=site && (origin.failed || !origin.valid || origin.http);
        auto *b = control(
            key, {x,6,w,37}, description, [this,id,active] {
                if (active && state.current().id==id) startEdit();
                else if (state.index(id)>=0) select(id);
            },
            [this,id,pg,active,busy,issue,origin](QPainter &p,QRectF r,qreal h) {
                const bool close = active && r.width() >= 48;
                if (dragging && dragId == id)
                    p.setOpacity(.64);
                const auto tab = r.adjusted(0, 1, 0, -1);
                if (active && !t.light)
                    pill(p, tab, t.item + 2, h > 0 ? t.selected : t.over);
                else
                    highlight(p, tab, t, !active && !t.light ? h*.52 : h, active, t.item + 2);
                const auto color = (active || !t.light) ? t.ink : t.chromeSecondary();
                const auto mark = QPointF(r.left() + (r.width() < 52 ? 12 : r.width() < 80 ? 15 : 19), r.center().y());
                if (!busy) pageMark(p,pg,mark,16,color);
                auto room=r.adjusted(35,0,close ? -35 : -8,0);
                if (issue) {
                    const QString status=origin.failed || !origin.valid ? "!" : "HTTP";
                    const int sw=qCeil(QFontMetricsF(t.role("caption")).horizontalAdvance(status))+9;
                    label(p,QRectF(room.x(),room.y(),sw,room.height()),status,t.role("caption"),t.ink);
                    room.adjust(sw,0,0,0);
                }
                if (room.width() >= 24) {
                    p.save();
                    p.setClipRect(room);
                    label(p, room, pg.site == Blank && room.width() < 105 ? QString("Новая") : pg.title,
                          t.role(active ? "action" : "navigation"), color);
                    p.restore();
                }
                if (dragging && dragTarget == id && dragId != id) {
                    const bool before = state.index(dragId) > state.index(id);
                    p.fillRect(before ? 0 : int(r.width()) - 2, 6, 2, 25, t.ink);
                }
            });
        b->setToolTip({});
        b->setAccessibleDescription(active ?
            QStringLiteral("Изменить адрес  Ctrl+L. История и обновление  Shift+F10") :
            QStringLiteral("Перейти на вкладку"));
        b->middle = [this, id] { remove(id); };
        if (active && w >= 48) {
            auto *close = control(
                "closeTab" + QString::number(id), {x + w - 31, 9, 26, 31}, "Закрыть вкладку  Ctrl+W", [this, id] { remove(id); },
                [this](QPainter &p, QRectF r, qreal hover) {
                    highlight(p, tabGlyphFace(r), t, hover, false, t.item);
                    t.icon(p, "window-close", r, 14, t.light ? t.chromeSecondary() : t.ink);
                });
            close->middle = [this, id] { remove(id); };
            close->raise();
        }
    }
#include "title_strip.h"
    int stopOwner = 0;
    void retireStop() {
        // A held QAbstractButton can re-arm on pointer motion after setDown(false).
        // A new tab or load must never inherit either the grab or the callback.
        stopOwner = 0;
        if (auto *old = tools.take("stop")) {
            used.remove("stop");
            order.removeAll(old);
            old->click = {};
            old->setDown(false);
            old->hide();
            old->deleteLater();
        }
    }
    void stopButton(int glyph) {
        const auto id = state.current().id;
        if (stopOwner != id) {
            retireStop();
            stopOwner = id;
        }
        auto *button = control("stop", {address.x() + glyph, address.y(), 32, address.height()},
            "Остановить загрузку  Esc", [this, id] {
                if (state.current().id == id && loading())
                    stop();
            }, [this](QPainter &p, QRectF r, qreal hover) {
                highlight(p, tabGlyphFace(r), t, hover, false, t.item);
                t.icon(p, "window-close", r, 17, t.ink);
            });
        // Keep this a focusable sibling of the address button.
        button->raise();
    }

    bool navigationMenu = false;
    bool navigationInput(QWidget *w, QEvent *e) {
        const auto type = e->type();
        const bool press = type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick;
        if (press || type == QEvent::MouseButtonRelease) {
            const auto button = static_cast<QMouseEvent *>(e)->button();
            if (button == Qt::BackButton || button == Qt::ForwardButton) {
                // Consume both halves here, before WebEngine or a child button.
                // A double-click is the second press in a rapid two-step history jump.
                const int direction = button == Qt::BackButton ? -1 : 1;
                e->accept();
                if (press && canGo(direction))
                    go(direction);
                return true;
            }
        }
        if (sheet.isVisible() || dragging || (edit.isVisible() && !compactEditor()))
            return false;
        if (type == QEvent::KeyPress || type == QEvent::ShortcutOverride) {
            const auto *key = static_cast<QKeyEvent *>(e);
            if ((key->key() != Qt::Key_Menu || key->modifiers() != Qt::NoModifier) &&
                (key->key() != Qt::Key_F10 || key->modifiers() != Qt::ShiftModifier))
                return false;
            e->accept();
            if (type == QEvent::KeyPress && !key->isAutoRepeat())
                showMenu(true, true);
            return true;
        }
        if (type != QEvent::ContextMenu && (!press || static_cast<QMouseEvent *>(e)->button() != Qt::RightButton))
            return false;
        const QString suffix = QString::number(state.current().id);
        if (w != tools.value("tab" + suffix) && w != tools.value("closeTab" + suffix))
            return false;
        e->accept();
        showMenu(true, type == QEvent::ContextMenu &&
                      static_cast<QContextMenuEvent *>(e)->reason() == QContextMenuEvent::Keyboard);
        return true;
    }

    void arrangeNavigation(bool keyboard) {
        const int id = state.current().id;
        auto *anchor = tools.value("tab" + QString::number(id));
        if (!anchor) {
            dismiss();
            return;
        }
        auto execute = [this,id](int step) {
            if (state.current().id != id)
                return dismiss();
            if (step && canGo(step))
                return go(step);
            dismiss();
            if (!step && page().site != Blank)
                load();
        };
        sheet.items = {
            {"Назад", "Alt+←", [execute] { execute(-1); }, blank, -1, "go-previous", canGo(-1)},
            {"Вперёд", "Alt+→", [execute] { execute(1); }, blank, -1, "go-next", canGo(1)},
            {"Обновить", "Ctrl+R / F5", [execute] { execute(0); }, blank, -1, "view-refresh", page().site != Blank}
        };
        constexpr int widthMenu = 260;
        const int x = qBound(8, anchor->x(), width() - widthMenu - 8);
        sheet.arrange(Sheet::Menu, {x, bar + 9, widthMenu, height() - bar - 20}, "");
        if (keyboard)
            sheet.step(1);
    }
