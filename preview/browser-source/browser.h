// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "controls.h"
#include "title_hint.h"
#include <QtGui/QWindow>
#include <QtGui/QScreen>
#include <QtGui/QShortcut>
#include <QtGui/QContextMenuEvent>
#include <QtCore/QSet>

class Browser : public QWidget {
  public:
    Theme t;
    Artwork art;
    Session state;
    bool glass = false, grouped = false, sharedChrome = false;
    bool focusMode = false;
    bool motion = true, restoreMax = false, revealed = false;
    static constexpr int bar = 49;
    Sheet sheet{this, t, art};
    Hint hint{this, t};
    QLineEdit edit{this};
    QHash<QString, Tool *> tools;
    QSet<QString> used;
    QList<Tool *> order;
    QRect view, address, field;
    QVariantAnimation progress, slide;
    QTimer hideHeader, finish, preview, linger, restoreCheck;
    bool peek = false;
    bool consumeTouch = false;
    int busy = -1, previous = -1;
    QString returnTo;
    explicit Browser(bool light, bool focus, bool animate) : focusMode(focus), motion(animate) {
        setWindowFlag(Qt::FramelessWindowHint);
        setMinimumSize(520, 360);
        setMouseTracking(true);
        resize(1200, 742);
        setFocusPolicy(Qt::StrongFocus);
        t.load(light, motion);
        edit.hide();
        edit.setFrame(false);
        edit.setAutoFillBackground(false);
        edit.setAttribute(Qt::WA_OpaquePaintEvent, false);
        edit.setClearButtonEnabled(false);
        edit.setAccessibleName("Адрес, вкладки и команды локального прототипа");
        edit.setObjectName("addressInput");
        edit.setMaxLength(512);
        edit.setPlaceholderText("Адрес или поиск по вкладкам");
        edit.setAttribute(Qt::WA_InputMethodEnabled);
        sheet.paintInput=[this](QPainter &p) { paintEditor(p,true); };
        connect(&edit, &QLineEdit::textEdited, this, [this] { suggest(); });
        sheet.closeTab = [this](int id) { remove(id, true); };
        sheet.commands = [this] {
            edit.setText("> ");
            edit.setFocus();
            suggest();
        };
        originDelay.setSingleShot(true);
        connect(&originDelay,&QTimer::timeout,this,[this]{refreshOrigin();});
        restoreCheck.setSingleShot(true);
        connect(&restoreCheck, &QTimer::timeout, this, [this] {
            // Wayland may acknowledge unfullscreen with a separate normal
            // configure after Qt has already requested maximization.
            if (restoreMax && isVisible() && windowState() == Qt::WindowNoState)
                showMaximized();
        });
        hideHeader.setSingleShot(true);
        preview.setSingleShot(true);
        linger.setSingleShot(true);
        connect(&preview, &QTimer::timeout, this, [this] {
            if (focusMode && isActiveWindow() && !sheet.isVisible() && tools.contains("tabs") &&
                tools["tabs"]->underMouse() && !tools["tabs"]->isDown()) {
                showTabs();
                peek = true;
            }
        });
        connect(&linger, &QTimer::timeout, this, [this] {
            if (peek && !sheet.underMouse() && !(tools.contains("tabs") && tools["tabs"]->underMouse()))
                dismiss();
        });
        connect(&hideHeader, &QTimer::timeout, this, [this] {
            if (isFullScreen() && !sheet.isVisible() && !edit.isVisible()) {
                revealed = false;
                layoutChrome();
            }
        });
        progress.setEasingCurve(QEasingCurve::OutCubic);
        progress.setStartValue(.08);
        progress.setEndValue(1.);
        connect(&progress, &QVariantAnimation::valueChanged, this,
                [this] { update(cueRect()); });
        finish.setSingleShot(true);
        connect(&finish, &QTimer::timeout, this, [this] { stop(); });
        slide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&slide, &QVariantAnimation::valueChanged, this, [this] { update(0, 0, width(), bar); });
        qApp->installEventFilter(this);
        layoutChrome();
    }
    ~Browser() override { qApp->removeEventFilter(this); }
    const Page &page() { return state.current().page(); }
    virtual bool loading() { return busy == state.current().id; }
    bool unified() const { return glass && !grouped && focusMode && !isFullScreen() && width() >= 680; }
    bool header() const { return !isFullScreen() || revealed; }
    virtual bool loadFailed() { return false; }
    virtual bool canGo(int d) { return state.current().canGo(d); }
    virtual void focusPage() { setFocus(); }
    virtual void documentLayout() {}
    virtual bool isDocument(QWidget *) const { return false; }
    virtual void beforeTabChange() {}
    QRect cueRect() const {
        const int span = qBound(0, address.width() - 32, 60);
        return QRect(address.x() + (address.width() - span) / 2, bar - 8, span, 3);
    }
    virtual qreal navigationOpacity() {
        return loading() ? (motion ? progress.currentValue().toReal() : 1.) : 0.;
    }
    virtual QString titleSuffix() const { return " · Локальный прототип"; }
    virtual void documentPaint(QPainter &p) {
#ifdef SAIKO_PREVIEW
        p.fillRect(view, t.canvas);
#else
        paintStudy(p, view, page(), t, art);
#endif
    }
    virtual void submit() { visit(resolve(edit.text())); }
    virtual void themes(bool light) {
        dismiss();
        t.load(light, motion);
        layoutChrome();
    }
    void toggleMode() {
        dismiss();
        slide.stop();
        focusMode = !focusMode;
        layoutChrome();
    }
    void maximize() {
        restoreCheck.stop();
        dismiss();
        if (isFullScreen())
            fullscreen();
        else if (isMaximized())
            showNormal();
        else
            showMaximized();
    }
    void fullscreen() {
        dismiss();
        hideHeader.stop();
        restoreCheck.stop();
        revealed = false;
        if (!isFullScreen()) {
            restoreMax = isMaximized();
            showFullScreen();
        } else if (restoreMax) {
            showMaximized();
            if (QApplication::platformName().startsWith("wayland"))
                restoreCheck.start(160);
        } else
            showNormal();
        layoutChrome();
    }
    void reveal() {
        hideHeader.stop();
        if (!header()) {
            revealed = true;
            layoutChrome();
        }
    }
    void dismiss() {
        resetOrigin();
        hint.hide();
        preview.stop();
        linger.stop();
        peek = false;
        sheet.dismiss();
        edit.hide();
        edit.clear();
        visibilityForEdit(false);
        if (tools.contains(returnTo) && tools[returnTo]->isVisible() && tools[returnTo]->isEnabled())
            tools[returnTo]->setFocus(Qt::TabFocusReason);
        else
            focusPage();
        returnTo.clear();
        if (isFullScreen() && revealed)
            hideHeader.start(740);
        update();
    }
    void remember() {
        resetOrigin();
        hint.hide();
        preview.stop();
        linger.stop();
        peek = false;
        if (!sheet.isVisible())
            returnTo = focusWidget() ? focusWidget()->objectName() : QString();
        setFocus();
        reveal();
    }
    virtual void go(int d) {
        dismiss();
        auto &tab = state.current();
        if (tab.canGo(d)) {
            tab.pos += d;
            load();
        }
    }
    virtual void visit(Page p) {
        dismiss();
        state.current().visit(p);
        load();
    }
    virtual void load() {
        // Only a short visual acknowledgement of local navigation. Page rendering
        // never waits on the indicator and no network request is made.
        progress.stop();
        busy = state.current().id;
        progress.setDuration(motion ? 360 : 0);
        progress.start();
        finish.start(motion ? 380 : 100);
        layoutChrome();
    }
    virtual void stop() {
        progress.stop();
        finish.stop();
        busy = -1;
        layoutChrome();
    }
    virtual void select(int id) {
        const int row = state.index(id);
        if (row < 0)
            return;
        if (row != state.selected)
            beforeTabChange();
        dismiss();
        state.selected = row;
        layoutChrome();
        focusPage();
    }
    void cycle(int d) {
        const int n = state.tabs.size();
        select(state.tabs[(state.selected + n + d) % n].id);
    }
    virtual void plusTab() { newTab(); }
    virtual void newTab() {
        beforeTabChange();
        dismiss();
        state.open();
        layoutChrome();
        startEdit();
    }
    virtual void remove(int id, bool keepList = false) {
        dismiss();
        if (busy == id)
            stop();
        state.remove(id);
        layoutChrome();
        if (keepList && state.tabs.size() > 1)
            showTabs();
    }
    virtual void restore() {
        if (!state.closed.isEmpty())
            beforeTabChange();
        dismiss();
        state.restore();
        layoutChrome();
    }
    QList<Choice> commands() {
        return {
            {"Ввести адрес", "Ctrl+L", [this] { dismiss(); startEdit(); }, blank, -1, "edit-find"},
            {"Новая вкладка", "Ctrl+T", [this] { newTab(); }, blank, -1, "list-add"},
            {"Все вкладки", "Ctrl+Shift+A", [this] { showTabs(); }, blank, -1, "view-grid"},
            {"Закрыть вкладку", "Ctrl+W", [this] { remove(state.current().id); }, blank, -1, "window-close"},
            {"Вернуть вкладку", "Ctrl+Shift+T", [this] { restore(); }, blank, -1, "edit-undo",
             !state.closed.isEmpty()},
            {focusMode ? "Показать вкладки" : "Режим «Фокус»", "F7", [this] { toggleMode(); }, blank, -1, {}},
            {t.light ? "Тёмная тема" : "Светлая тема", "F8", [this] { themes(!t.light); }, blank, -1, {}},
            {isFullScreen() ? "Выйти из полного экрана" : "На весь экран", "F11", [this] { fullscreen(); },
             blank, -1, "view-fullscreen"}};
    }
    virtual void openSuggestionChoices() {}
    void showMenu(bool navigation = false, bool keyboard = false) {
        if (sheet.kind == Sheet::Menu) {
            dismiss();
            return;
        }
        remember();
        edit.hide();
        visibilityForEdit(false);
        navigationMenu = navigation;
        if (navigation)
            return arrangeNavigation(keyboard);
        sheet.items = commands();
        sheet.items.insert(5,Choice{"Подсказки…",">",[this]{openSuggestionChoices();},blank,-1,"view-history"});
        int w = 325;
        sheet.arrange(Sheet::Menu, {width() - w - 15, bar + 9, w, height() - bar - 20}, "");
    }
    virtual void showTabs() {
        if (sheet.kind == Sheet::Tabs) {
            dismiss();
            return;
        }
        remember();
        edit.hide();
        visibilityForEdit(false);
        sheet.items.clear();
        sheet.activeId = state.current().id;
        for (const auto &tab : state.tabs) {
            Page p = tab.page();
            sheet.items.append({p.title,
                                p.site == Web ? p.domain() : p.url,
                                [this, id = tab.id] { select(id); },
                                p,
                                tab.id,
                                {}});
        }
        int w = qMin(354, width() - 16);
        sheet.arrange(Sheet::Tabs,
                      {focusMode ? 15 : tabMenuLeft(w), bar + 9, w, qMin(534, height() - bar - 20)},
                      "Вкладки    " + QString::number(state.tabs.size()), state.selected);
    }
    virtual void suggest() {
        auto q = edit.text().trimmed();
        if (edit.hasSelectedText() && q == page().url)
            q.clear();
        bool onlyCommands = q.startsWith('>');
        if (onlyCommands)
            q = q.mid(1).trimmed();
        auto match = [&](QString text) { return text.contains(q, Qt::CaseInsensitive); };
        sheet.items.clear();
        QSet<QString> listed;
        if (!onlyCommands) {
            for (const auto &tab : state.tabs) {
                auto p = tab.page();
                if (p.site == Blank || p.site == Missing || !match(p.title + " " + p.url))
                    continue;
                sheet.items.append({p.title, p.url, [this, id = tab.id] { select(id); }, p, tab.id, {}});
                listed.insert(p.url);
            }
            if (q.isEmpty() && sheet.items.size() > 4)
                sheet.items.resize(4);
            for (const auto &p : pages)
                if ((!q.isEmpty() || sheet.items.isEmpty()) && !listed.contains(p.url) &&
                    match(p.title + " " + p.url + " " + p.detail)) {
                    sheet.items.append({p.title, p.url, [this, p] { visit(p); }, p, -1, {}});
                }
        }
        if (onlyCommands || !q.isEmpty()) {
            for (const auto &c : commands())
                if (match(c.text))
                    sheet.items.append(c);
        }
        if (!onlyCommands && !q.isEmpty() && (q.contains('.') || sheet.items.isEmpty())) {
            const Page p = resolve(q);
            if (p.site != Missing)
                sheet.items.removeIf(
                    [&](const Choice &entry) { return entry.tab < 0 && entry.page.url == p.url; });
            sheet.items.prepend({p.site == Missing ? "Проверить адрес" : p.title, q, [this, p] { visit(p); },
                                 p, -1, "go-next"});
        }
        sheet.arrange(Sheet::Address, {field.left(), bar + 9, field.width(), qMin(351, height() - bar - 20)},
                      onlyCommands ? "Команды" : "Локальные страницы и вкладки",
                      q.isEmpty() && !onlyCommands ? -1
                      : sheet.items.isEmpty()      ? -1
                                                   : 0);
        sheet.commandHint = !onlyCommands && q.isEmpty();
    }
    virtual void startEdit() {
        remember();
        edit.setPalette(inputPalette());
        edit.setLayoutDirection(Qt::LeftToRight);
        edit.setText(page().url);
        edit.show();
        alignEditor();
        edit.setFocus();
        edit.selectAll();
        suggest();
        update();
    }
    QPalette inputPalette() {
        auto pal = palette();
        // The parent paints the editor once, including its radius and focus.
        pal.setColor(QPalette::Base, Qt::transparent);
        pal.setColor(QPalette::Text, t.ink);
        pal.setColor(QPalette::PlaceholderText, t.light ? t.chromeSecondary() : t.ink);
        pal.setColor(QPalette::Highlight, t.selected);
        pal.setColor(QPalette::HighlightedText, t.ink);
        return pal;
    }
    Tool *control(QString key, QRect bounds, QString description, Action click, Tool::Paint paint) {
        auto *&btn = tools[key];
        if (!btn) {
            btn = new Tool(this, t);
            btn->setObjectName(key);
        }
        btn->visualHeight = btn->visualWidth = 0;
        btn->offset = bounds.y() < bar && unified() ? 7 : 0;
        btn->setGeometry(bounds);
        btn->setAccessibleName(description);
        btn->setToolTip(description);
        btn->click = click;
        btn->paint = paint;
        btn->show();
        btn->update();
        used.insert(key);
        order << btn;
        return btn;
    }
    Tool *iconButton(QString key, int x, QString icon, QString description, Action click, bool enabled = true,
                     int edge = 20, bool last = false) {
        auto *b = control(key, {x, 0, 34 + (last ? 8 : 0), bar}, description, click,
                          [this, icon, edge](QPainter &p, QRectF r, qreal hover) {
                              highlight(p, r, t, hover);
                              t.icon(p, icon, r, edge);
                          });
        b->setEnabled(enabled);
        b->visualWidth = 34;
        b->visualHeight = 32;
        b->atEdge = last;
        return b;
    }
    static QString compactHost(QString host, const QFont &font, qreal room) {
        return compactDomain(host, font, room);
    }
    qreal soloMarkLeft(qreal width, const QString &host, const QString &path) {
        const auto n = QFontMetricsF(t.role("action")).horizontalAdvance(host) +
                       QFontMetricsF(t.role("navigation")).horizontalAdvance(path);
        return qMax(10., (width - n - 26) / 2);
    }
    void renderTab(QPainter &p, QRectF r, qreal hover, Page pg, bool activeTab, bool solo) {
        const bool empty = pg.site == Blank;
        const QString host = empty ? "Новая вкладка" : pg.site == Missing ? "Адрес не найден" : pg.domain();
        if (!activeTab || solo)
            highlight(p, r, t, hover, false, t.item + 2);
        else if (hover > 0)
            highlight(p, r, t, hover * .35, false, t.item + 2);
        qreal size = 17;
        qreal left = 13, cy = r.center().y();
        const auto font = t.role(activeTab ? "action" : "navigation");
        const auto path = activeTab && pg.site != Missing ? pg.path() : QString();
        if (solo)
            left = soloMarkLeft(r.width(), host, path);
        if (!solo || !used.contains("stop"))
            pageMark(p, pg, {left + size * .5, cy}, size, activeTab ? t.ink : t.chromeSecondary());
        auto tx = left + size + 9;
        auto room = r.width() - tx - ((solo || !activeTab) ? 10 : 34);
        auto text = activeTab ? host : pg.title;
        if (activeTab && pg.site == Web)
            text = compactHost(host, font, room);
        label(p, {tx, r.top(), room, r.height()}, text, font, activeTab ? t.ink : t.chromeSecondary(),
              Qt::AlignVCenter | Qt::AlignLeft, activeTab && pg.site == Web ? Qt::ElideNone : Qt::ElideRight);
        auto n = QFontMetricsF(font).horizontalAdvance(text);
        if (room - n > 32 && !path.isEmpty())
            label(p, {tx + n, r.top(), room - n, r.height()}, path, t.role("navigation"), alpha(t.chromeSecondary(), t.regularChrome?1.:.76));
    }
    void tabButton(int index, int x, int w, bool solo = false) {
        const auto &tab = state.tabs.at(index);
        bool activeTab = index == state.selected;
        const int id = tab.id;
        const Page pg = tab.page();
        if (solo && glass && !isFullScreen()) {
            const auto title = pg.site == Blank ? QString("Новая вкладка") : pg.domain();
            const int compact = qMin(w, qCeil(QFontMetricsF(t.role("action")).horizontalAdvance(title)) + 62);
            x += (w - compact) / 2;
            w = compact;
        }
        QRect cell(x, unified() ? 0 : 7, w, unified() ? bar : 35);
        auto *b = control(
            "tab" + QString::number(id), cell,
            activeTab ? "Ввести адрес  Ctrl+L" : pg.title + "  " + (pg.site == Web ? pg.domain() : pg.url),
            [this, id, activeTab] {
                if (activeTab)
                    startEdit();
                else
                    select(id);
            },
            [=, this](QPainter &p, QRectF r, qreal h) { renderTab(p, r, h, pg, activeTab, solo); });
        if (unified()) {
            b->visualHeight = 32;
            b->visualWidth = w;
        }
        b->middle = [this, id] { remove(id); };
        if (!activeTab)
            return;
        address = cell;
        if (solo && loading())
            stopButton(qRound(soloMarkLeft(cell.width(), pg.domain(), pg.path()) + 8.5) - 16);
        if (!solo) {
            auto *close = control(
                "closeTab", {cell.right() - 30, 10, 27, 29}, "Закрыть вкладку  Ctrl+W",
                [this, id] { remove(id); },
                [this](QPainter &p, QRectF r, qreal h) {
                    highlight(p, r.adjusted(3, 4, -3, -4), t, h, false, 11);
                    t.icon(p, "window-close", r, 15, t.chromeSecondary());
                });
            close->raise();
        }
    }
#include "tabs.h"
    void layoutChrome() {
        used.clear();
        order.clear();
        const int W = width(), n = state.tabs.size(), active = state.selected;
        const int inset = isFullScreen() ? 0 :
            t.tokens["window"].toObject()["titleInset"].toInt(6);
        const QRect old = address;
        // Avoid a duplicated first row at a half-pixel view origin. A
        // physical-grid adjustment never depends on the page or tab.
        const qreal position=bar*devicePixelRatioF();
        const int top=bar+int(qFuzzyCompare(position-std::floor(position),.5));
        view = rect().adjusted(inset,isFullScreen()?0:top,-inset,-inset);
        setWindowTitle(page().title + " — " + QGuiApplication::applicationDisplayName() + titleSuffix());
        if (header()) {
            const int end = W - 110;
            // The lone untouched tab is already represented by the native
            // omnibox. Keep the whole left region available as a drag handle.
            // Pending, failed, suspended and background tabs retain their UI.
            if (n == 1 && emptyGlass() && !loading()) {
                firstTab = visibleTabs = slotWidth = wheelStep = 0;
                address = {};
                freeStart = 8;
            } else if (!focusMode)
                inlineTabs(W, n, active);
            else {
                const int listX = 9;
                auto *stack = control(
                    "tabs", {listX, 0, 42, bar}, "Все вкладки  Ctrl+Shift+A", [this] { showTabs(); },
                    [this, n](QPainter &p, QRectF r, qreal h) {
                        highlight(p, r, t, h, sheet.kind == Sheet::Tabs);
                        QRectF square(r.center().x() - 9.5, r.center().y() - 8.5, 19, 17);
                        p.setPen(QPen(t.ink, 1.35));
                        p.setBrush(Qt::NoBrush);
                        p.drawRoundedRect(square, 4.7, 4.7);
                        label(p, square, n > 99 ? "…" : QString::number(n), t.font(n > 9 ? 10 : 11, 550), t.ink,
                              Qt::AlignCenter);
                    });
                stack->visualWidth = 36;
                stack->visualHeight = 32;
                int addX = end - 88;
                const int l = listX + stack->width() + 8, right = addX - 6;
                const int w = qMin(370, right - l);
                tabButton(active, qBound(l, (W - w) / 2, right - w), w, true);
                iconButton("new", addX, "list-add", "Новая вкладка  Ctrl+T", [this] { plusTab(); });
            }
            iconButton("menu", end - 49, "view-more", "Меню", [this] { showMenu(); }, true, 21);
            iconButton("min", end, "pan-down-symbolic", "Свернуть", [this] { showMinimized(); }, true, 18);
            iconButton(
                "max", end + 34, isFullScreen() || isMaximized() ? "window-restore" : "pan-up-symbolic",
                isMaximized() ? "Восстановить" : "Развернуть", [this] { maximize(); }, true, 18);
            iconButton(
                "close", end + 68, "window-close", "Закрыть окно", [this] { close(); }, true, 18, true);
        }
        if (old != address)
            slide.stop();

        if (page().site == Forma) {
            for (int d : {-1, 1}) {
                int margin = int(qBound(24., view.width() * .05, 84.) * .82);
                int x = view.right() - margin - (d == -1 ? 94 : 43);
                int y = view.bottom() - margin - 44;
                control(
                    d == -1 ? "prevPic" : "nextPic", {x, y, 44, 44},
                    d == -1 ? "Предыдущая работа" : "Следующая работа", [this, d] { picture(d); },
                    [this, d](QPainter &p, QRectF r, qreal h) {
                        pill(p, r.adjusted(1, 1, -1, -1), 22, alpha(Qt::white, h * .16),
                             alpha(Qt::white, .55 + h * .24));
                        t.icon(p, d == -1 ? "go-previous" : "go-next", r, 22, Qt::white);
                    });
            }
        } else if (page().site == Missing || loadFailed()) {
            const bool empty = page().site == Blank;
            const bool retry = loadFailed();
            control(
                "choose", {view.center().x() - 108, view.y() + qRound(view.height() * .43) + (retry?92:57), 216, 39},
                retry   ? "Повторить"
                : empty ? "Ввести адрес"
                        : "Выбрать страницу",
                [this, retry] {
                    if (retry)
                        load();
                    else
                        startEdit();
                },
                [this, empty, retry](QPainter &p, QRectF r, qreal h) {
                    highlight(p, r, t, h, true);
                    label(p, r,
                          retry   ? "Повторить    Ctrl+R"
                          : empty ? "Ввести адрес    Ctrl+L"
                                  : "Выбрать страницу",
                          t.role("action"), t.ink, Qt::AlignCenter);
                });
        }
        for (auto it = tools.begin(); it != tools.end();) {
            if (!used.contains(it.key())) {
                it.value()->hide();
                it.value()->deleteLater();
                it = tools.erase(it);
            } else
                ++it;
        }
        std::stable_sort(order.begin(), order.end(), [](Tool *a, Tool *b) {
            if ((a->y() < bar) != (b->y() < bar))
                return a->y() < bar;
            return a->x() < b->x();
        });
        for (int i = 1; i < order.size(); i++)
            QWidget::setTabOrder(order[i - 1], order[i]);
        if (edit.isVisible())
            alignEditor();
        documentLayout();
        if (pointedTab || focusedTab) refreshOrigin();
        if (sheet.isVisible() && !sheet.glass)
            sheet.raise();
        update();
    }
    void picture(int d) {
        for (int i = 0; i < series.size(); i++) {
            if (pages.at(series.at(i)).url == page().url) {
                visit(pages.at(series.at((i + series.size() + d) % series.size())));
                return;
            }
        }
    }
    bool event(QEvent *e) override {
        const auto type=e->type();
        const bool changed=QWidget::event(e);
        if (type==QEvent::DevicePixelRatioChange && isVisible()) layoutChrome();
        return changed;
    }
    void resizeEvent(QResizeEvent *) override {
        const auto kind = sheet.kind;
        if (kind == Sheet::Menu || kind == Sheet::Tabs)
            sheet.dismiss();
        layoutChrome();
        if (kind == Sheet::Address) {
            if (sheet.joined()) {
                const bool commands=sheet.commandHint;
                const int start=sheet.first;
                expandAddress(sheet.caption,sheet.row);
                sheet.commandHint=commands;
                sheet.first=qBound(0,start,qMax(0,int(sheet.items.size())-sheet.count));
                sheet.ensure();
            } else suggest();
        }
        if (kind == Sheet::Menu)
            showMenu(navigationMenu);
        if (kind == Sheet::Tabs)
            showTabs();
    }
    virtual bool holdingAddress() const { return false; }
    void changeEvent(QEvent *e) override {
        QWidget::changeEvent(e);
        if (e->type() == QEvent::WindowStateChange)
            layoutChrome();
        if (e->type() == QEvent::ActivationChange && !isActiveWindow() && isVisible() && !holdingAddress())
            dismiss();
    }
    void expandAddress(const QString &caption,int selected) {
        sheet.arrange(Sheet::Address,{field.x(),field.y(),field.width(),
            qMin(351+field.height(),height()-field.y()-12)},caption,selected,field.height());
    }
    void paintEditor(QPainter &p,bool expanded) {
        // One path for the existing control, at its collapsed or expanded size.
        // Use the window's existing brush exactly once, never a popup layer.
        const QRect top=expanded ? QRect(QPoint(),field.size()) : field;
        QRectF bounds=expanded ? sheet.rect() : top;
        if (expanded) {
            // Snap the actual painter edges, including Qt's fractional
            // child origin, onto the same device grid as the scene cut.
            const auto tx=p.deviceTransform();
            const QRectF px=tx.mapRect(bounds);
            bounds=tx.inverted().mapRect(QRectF(px.topLeft().toPoint(),px.bottomRight().toPoint()));
        }
        const auto shape=FocusCanvas::outline(bounds,t.field+2);
        if (expanded) {
            p.save();
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillPath(shape,sheet.windowBehind?(t.regularChrome?QBrush(Qt::transparent):t.windowSurface):QBrush(t.base));
            p.restore();
        }
        const auto style=t.tokens["plasmaField"].toObject();
        p.fillPath(shape,alpha(QColor(style["fill"].toString()),style["base"].toDouble()));
        t.icon(p,"edit-find",QRectF(top.x()+9,top.y(),26,top.height()),
               compactEditor()?15:17,edit.hasFocus()?t.ink:t.chromeSecondary());
        if (!compactEditor())
            label(p,top.adjusted(0,0,-18,0),"Esc",t.role("caption"),t.chromeSecondary(),
                  Qt::AlignVCenter|Qt::AlignRight);
    }
    void paintEvent(QPaintEvent *e) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool optical = glass && !isFullScreen();
        if (sharedChrome && !isFullScreen()) {
            // Same QPalette::Window role as SaikoT1Chrome in the native widget style.
            // One application surface. The page has a separate opaque backing below it.
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillRect(rect().adjusted(-1, -1, 1, 1), t.regularChrome?QBrush(Qt::transparent):t.windowSurface);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else if (optical) {
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillRect(-1, -1, width() + 2, bar + 1, Qt::transparent);
            p.fillRect(-1, bar, width() + 2, height() - bar + 1, t.base);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else
            p.fillRect(rect().adjusted(-1, -1, 1, 1), t.base);
        if (e->region().intersects(view)) {
            p.save();
            if (!isFullScreen()) {
                p.setClipPath(FocusCanvas::outline(QRectF(view),t.canvasRadius));
            }
            documentPaint(p);
            p.restore();
        }
        if (!header())
            return;
        if (isFullScreen())
            p.fillRect(0, 0, width(), bar, t.base);
        if (unified() && tools.contains("new")) {
            // Same opaque frame as the web viewport. A single contour rises
            // under the controls, with a clear strip across the full width.
            const auto seat = [&](qreal x, qreal end) {
                const qreal bottom = bar, y = 14, r = t.item + 2;
                QPainterPath edge;
                edge.moveTo(x - r, bottom + 1);
                edge.cubicTo(x - 3, bottom + 1, x, bottom - 3, x, bottom - r);
                edge.lineTo(x, y + r);
                edge.quadTo(x, y, x + r, y);
                edge.lineTo(end - r, y);
                edge.quadTo(end, y, end, y + r);
                edge.lineTo(end, bottom - r);
                edge.cubicTo(end, bottom - 3, end + 3, bottom + 1, end + r, bottom + 1);
                edge.closeSubpath();
                p.fillPath(edge, t.base);
            };
            seat(-12, tools["tabs"]->geometry().right() + 4);
            if (!edit.isVisible())
                seat(address.x() + 3, address.x() + address.width() - 3);
            seat(tools["new"]->x() - 3, width() + 12);
        } else if (optical && tools.contains("new")) {
            // Fixed, opaque controls remain readable on both black and white
            // scenes. The gaps between them have zero client alpha.
            auto group = [&](int left, int right) {
                if (right > left)
                    pill(p, {qreal(left), 7., qreal(right - left), 35.}, t.item + 2, t.base);
            };
            if (!edit.isVisible() || width() >= 680) {
                if (focusMode)
                    group(6, tools["tabs"]->geometry().right() + 4);
                if (focusMode && !edit.isVisible()) {
                    group(address.x(), address.x() + address.width());
                }
                if (!focusMode && !edit.isVisible()) {
                    int left = address.x();
                    for (auto *btn : order)
                        if (btn->objectName().startsWith("tab"))
                            left = qMin(left, btn->x());
                    group(left - 2, tools["new"]->geometry().right() + 3);
                }
                group(focusMode ? tools["new"]->x() - 3 : tools["menu"]->x() - 2, width() - 5);
            } else
                group(width() - 115, width() - 5);
        }
        p.fillRect(width() - 118, unified() ? 24 : 17, 1, 15, t.line);
        if (edit.isVisible() && !(sheet.joined() && sheet.isVisible()))
            paintEditor(p,false);
        if (!edit.isVisible()) {
            const auto level = navigationOpacity();
            if (level > 0) {
                const auto mark = cueRect();
                const auto ratio = devicePixelRatioF();
                const qreal y = qRound((mark.top() + 1) * ratio) / ratio;
                p.fillRect(QRectF(mark.left(), y, mark.width(), 1.), alpha(t.chromeSecondary(), .56 * level));
            }
        }
    }
    void visibilityForEdit(bool editing) {
        for (auto *btn : tools) {
            if (btn->objectName() == "choose") {
                btn->setVisible(!editing);
                continue;
            }
            if (btn->y() >= bar)
                continue;
            const auto key = btn->objectName();
            const bool edge = key == "min" || key == "max" || key == "close";
            const bool covered=key=="stop" || key=="tab"+QString::number(state.current().id) ||
                key=="closeTab"+QString::number(state.current().id);
            btn->setVisible(!editing || edge || (!covered && !btn->geometry().intersects(field)));
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (header() && e->position().y() < bar && e->button() == Qt::LeftButton)
            maximize();
    }
    void mousePressEvent(QMouseEvent *e) override {
        // A click on blank glass, the decorative mark, or the drag area
        // must never leave the first typed character on an inert window.
        if (emptyGlass())
            focusPage();
        else
            setFocus(Qt::MouseFocusReason);
        if (e->button() != Qt::LeftButton || !windowHandle())
            return;
        if (!isFullScreen() && header() && e->position().y() < bar)
            windowHandle()->startSystemMove();
    }
    std::function<bool(QWidget*,QEvent*)> completionInput;
    bool eventFilter(QObject *watched, QEvent *event) override {
        auto *w = qobject_cast<QWidget *>(watched);
        if (!w || (w->window() != this && w != &sheet))
            return false;
        const auto type = event->type();
        if (completionInput && completionInput(w,event)) return true;
        if (originInput(w,event)) return true;
        if (navigationInput(w, event))
            return true;
        if (w == &edit && (type == QEvent::FocusIn || type == QEvent::FocusOut))
            update(field);
        const bool touch = type == QEvent::TouchBegin;
        if (w==&sheet && sheet.joined() && (type==QEvent::MouseButtonPress || touch)) {
            const auto *pe=static_cast<QPointerEvent *>(event);
            if (pe->pointCount() && pe->points().front().position().y()<sheet.inputHeight) {
                consumeTouch=touch;
                if (pe->points().front().position().x()>=sheet.width()-48) dismiss();
                else edit.setFocus(Qt::MouseFocusReason);
                event->accept();
                return true;
            }
        }
        if (touch)
            consumeTouch = false;
        if (consumeTouch && (type == QEvent::TouchUpdate || type == QEvent::TouchEnd ||
                             type == QEvent::TouchCancel)) {
            if (type != QEvent::TouchUpdate)
                consumeTouch = false;
            event->accept();
            return true;
        }
        if (sheet.isVisible() && (type == QEvent::MouseButtonPress ||
                                  type == QEvent::MouseButtonDblClick || touch)) {
            const auto *pointer = static_cast<QPointerEvent *>(event);
            if (pointer->pointCount() > 0) {
                // With a Wayland popup grab the outside press can arrive at
                // the popup itself, with local coordinates outside its rect.
                const bool grabbedOutside = w == &sheet &&
                    !QRectF(sheet.rect()).contains(pointer->points().first().position());
                const bool onOwner = w != &sheet && w != &edit &&
                    (sheet.kind == Sheet::Menu || (touch && sheet.kind != Sheet::Address));
                if (grabbedOutside || onOwner) {
                    consumeTouch = touch;
                    event->accept();
                    dismiss();
                    return true;
                }
            }
        }
        if (w == &sheet && event->type() == QEvent::Hide && sheet.glass && !sheet.joined()) {
            sheet.kind = Sheet::None;
            if (edit.isVisible() && !holdingAddress())
                QTimer::singleShot(0, this, [this] {
                    if (!sheet.isVisible() && edit.isVisible() && !holdingAddress() &&
                        !(emptyGlass() && edit.text().isEmpty() && edit.hasFocus()))
                        dismiss();
                });
        }
        if (!focusMode && handleTabPointer(w, event))
            return true;
        if (edit.isVisible() && !sheet.isVisible() && w != &edit &&
            (type == QEvent::MouseButtonPress || touch) && w == this) {
            const auto *pe = static_cast<QPointerEvent *>(event);
            if (pe->pointCount() && field.contains(pe->points().front().position().toPoint()))
                return true;
            dismiss();
            return true;
        }
        const bool onCount = w->objectName() == "tabs";
        if (event->type() == QEvent::ToolTip && tools.value(w->objectName()) == w) {
            if (!sheet.isVisible() && w->isEnabled() && w->underMouse())
                hint.present(w, bar);
            event->accept();
            return true;
        }
        if (event->type() == QEvent::Leave || event->type() == QEvent::KeyPress ||
            event->type() == QEvent::MouseButtonPress || event->type() == QEvent::WindowDeactivate)
            hint.hide();
        if (event->type() == QEvent::Enter && focusMode) {
            if (onCount || w == &sheet)
                linger.stop();
            if (onCount && !sheet.compactTabs && !sheet.isVisible())
                preview.start(290);
        }
        if (event->type() == QEvent::Leave && (onCount || w == &sheet)) {
            preview.stop();
            if (peek)
                linger.start(260);
        }
        if (event->type() == QEvent::MouseMove && isFullScreen()) {
            auto pos = mapFromGlobal(static_cast<QMouseEvent *>(event)->globalPosition().toPoint());
            if (pos.y() <= 3)
                reveal();
            else if (pos.y() <= bar)
                hideHeader.stop();
            else if (revealed && !sheet.isVisible() && !hideHeader.isActive())
                hideHeader.start(350);
        }
        if (event->type() == QEvent::MouseButtonPress) {
            preview.stop();
            auto *mouse = static_cast<QMouseEvent *>(event);
            auto pos = mapFromGlobal(mouse->globalPosition().toPoint());
            if (sheet.isVisible() && w != &sheet && w != &edit) {
                if (edit.isVisible() && field.contains(pos) && pos.x() < field.right() - 39)
                    return true;
                if (peek && onCount) {
                    peek = false;
                    linger.stop();
                    return true;
                }
                auto key = w->objectName();
                const bool toggle = (key == "tabs" && sheet.kind == Sheet::Tabs) ||
                                    (key == "menu" && sheet.kind == Sheet::Menu);
                const bool tool = w != this && pos.y() < bar;
                dismiss();
                return toggle || !tool;
            }
            if (!isFullScreen() && !isMaximized() && mouse->button() == Qt::LeftButton && windowHandle()) {
                Qt::Edges edge;
                if (pos.x() < 4)
                    edge |= Qt::LeftEdge;
                if (pos.y() < 4)
                    edge |= Qt::TopEdge;
                if (pos.x() >= width() - 4)
                    edge |= Qt::RightEdge;
                if (pos.y() >= height() - 4)
                    edge |= Qt::BottomEdge;
                if (edge && windowHandle()->startSystemResize(edge))
                    return true;
            }
        }
        if (event->type() != QEvent::KeyPress)
            return false;
        peek = false;
        linger.stop();
        preview.stop();
        auto *key = static_cast<QKeyEvent *>(event);
        const int code = key->key();
        const auto mods = key->modifiers();
        // A native editor owns text deletion and cancellation. Keep popup
        // dismissal and fullscreen Escape ahead of ordinary field shortcuts.
        if (w!=&edit && w->parentWidget()==this && qobject_cast<QLineEdit*>(w) &&
            !sheet.isVisible() && emptyGlass() &&
            (code==Qt::Key_Backspace || (code==Qt::Key_Escape && !isFullScreen())))
            return false;
        if (code == Qt::Key_Escape) {
            if (sheet.isVisible() || edit.isVisible())
                dismiss();
            else if (loading())
                stop();
            else if (isFullScreen())
                fullscreen();
            else if (isDocument(w))
                return false;
            else
                focusPage();
            return true;
        }
        if (mods.testFlag(Qt::ControlModifier) && !mods.testFlag(Qt::AltModifier)) {
            bool shift = mods.testFlag(Qt::ShiftModifier);
            switch (code) {
            case Qt::Key_L:
                startEdit();
                return true;
            case Qt::Key_Tab:
            case Qt::Key_Backtab:
                cycle(shift || code == Qt::Key_Backtab ? -1 : 1);
                return true;
            case Qt::Key_T:
                if (shift)
                    restore();
                else
                    newTab();
                return true;
            case Qt::Key_W:
                remove(state.current().id);
                return true;
            case Qt::Key_R:
                dismiss();
                load();
                return true;
            case Qt::Key_A:
                if (shift) {
                    showTabs();
                    return true;
                }
                break;
            }
            if (code >= Qt::Key_1 && code <= Qt::Key_9) {
                int index = code == Qt::Key_9 ? int(state.tabs.size() - 1) : code - Qt::Key_1;
                if (index < state.tabs.size())
                    select(state.tabs.at(index).id);
                return true;
            }
        }
        if ((mods == Qt::AltModifier && code == Qt::Key_Left) || code == Qt::Key_Back) {
            go(-1);
            return true;
        }
        if ((mods == Qt::AltModifier && code == Qt::Key_Right) || code == Qt::Key_Forward) {
            go(1);
            return true;
        }
        if (code == Qt::Key_F7) {
            toggleMode();
            return true;
        }
        if (code == Qt::Key_F8) {
            themes(!t.light);
            return true;
        }
        if (code == Qt::Key_F11) {
            fullscreen();
            return true;
        }
        if (code == Qt::Key_F6) {
            startEdit();
            return true;
        }
        if (code == Qt::Key_F5) {
            dismiss();
            load();
            return true;
        }
        if (sheet.isVisible()) {
            if (code == Qt::Key_Up || code == Qt::Key_Down || code == Qt::Key_Tab ||
                code == Qt::Key_Backtab) {
                sheet.step(code == Qt::Key_Up || code == Qt::Key_Backtab || mods.testFlag(Qt::ShiftModifier)
                               ? -1
                               : 1);
                return true;
            }
            if (code == Qt::Key_Return || code == Qt::Key_Enter) {
                if (sheet.row >= 0)
                    sheet.accept(sheet.row);
                else if (edit.isVisible())
                    submit();
                return true;
            }
            if (code == Qt::Key_Delete && sheet.kind == Sheet::Tabs && sheet.row >= 0) {
                remove(sheet.items[sheet.row].tab, true);
                return true;
            }
        } else if (w == &edit) {
            if (code == Qt::Key_Return || code == Qt::Key_Enter) {
                submit();
                return true;
            }
            return false;
        } else if (mods == Qt::NoModifier && !isDocument(w)) {
            if (code == Qt::Key_Return || code == Qt::Key_Enter) {
                if (auto *btn = qobject_cast<QAbstractButton *>(w)) {
                    btn->click();
                    return true;
                }
            }
            if (page().site == Forma && (code == Qt::Key_Left || code == Qt::Key_Right)) {
                picture(code == Qt::Key_Left ? -1 : 1);
                return true;
            }
            if (code == Qt::Key_Backspace) {
                go(-1);
                return true;
            }
        }
        return false;
    }
};
