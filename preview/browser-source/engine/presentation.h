// SPDX-License-Identifier: GPL-2.0-or-later
// Private Window member fragment for the navigation experiment.
// No page snapshots. Qt keeps its normal opaque page background, while a
// renderer without an eligible frame is clipped out of the trusted window.
    static QUrl origin(const QUrl &url) {
        return url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment);
    }
    bool coverDocument() override {
        const auto *s = surface();
        if (!s || !s->waiting || !s->error.isEmpty())
            return emptyGlass();
        // Keep Chromium's native swap on a same-origin transition. Input is
        // blocked until the next eligible frame. A different origin, including
        // one reached by redirect, must not inherit the previous document.
        return s->presentedOrigin.isEmpty() || origin(s->pending) != s->presentedOrigin ||
               origin(s->doc()->url()) != s->presentedOrigin;
    }
    int heldTab = 0;
    quint64 holdTicket = 0;
    void finishCoalescing() {
        if (!heldTab) return;
        heldTab=0;
        ++holdTicket;
        setUpdatesEnabled(true);
    }
    void coalesceSwap(int id, const Surface &s) {
        if (heldTab || !updatesEnabled() || preparing || !s.waiting || !s.error.isEmpty() ||
            s.presentedOrigin.isEmpty() || !s.view->isVisible() || s.view->geometry()!=view ||
            !isActiveWindow() || isFullScreen() || !windowHandle() || !windowHandle()->isExposed() ||
            edit.isVisible() || landing.isVisible() || sheet.isVisible() || hint.isVisible() ||
            QApplication::activeModalWidget() || QApplication::activePopupWidget())
            return;
        // Hold one already submitted window (old page and its matching
        // controls) as a unit. The web view moves out of the input region
        // and disables input now. No pixel capture and no URL handoff.
        heldTab=id;
        const auto token=++holdTicket;
        setUpdatesEnabled(false);
        QTimer::singleShot(145,Qt::PreciseTimer,this,[this,token]{
            if (token==holdTicket) finishCoalescing();
        });
    }
    void cancelPresentation(Surface &s) {
        disconnect(s.frameConnection);
        s.frameConnection = {};
        ++s.generation;
        s.previousEntry = -1;
        s.previousVisit = {};
        s.returnQueued = false;
        s.waiting = s.armed = false;
    }
    void beginPresentation(Surface &s) {
        cancelPresentation(s);
        s.waiting = true;
    }
    static bool returnedDocument(const Surface &s) {
        if (!s.waiting || s.armed || s.previousEntry < 0 || !s.error.isEmpty() ||
            !allowed(s.pending) || !allowed(s.doc()->url()) ||
            origin(s.pending) == s.presentedOrigin || origin(s.doc()->url()) != s.presentedOrigin)
            return false;
        const auto item = s.history()->currentItem();
        if (!item.isValid() || item.url() != s.doc()->url() ||
            !item.originalUrl().matches(s.pending, QUrl::RemoveFragment))
            return false;
        // An earlier entry may itself have returned through this very
        // redirect. Reusing the old entry would expose an unfinished swap.
        return s.history()->currentItemIndex() != s.previousEntry ||
               (s.previousVisit.isValid() && item.lastVisited() > s.previousVisit);
    }
    void checkReturn(int id) {
        auto it = surfaces.find(id);
        if (it == surfaces.end() || it->returnQueued || !returnedDocument(*it))
            return;
        // Exactly the same URL and layout can suppress both change signals.
        // Leave the normal layout path first choice, then check once more.
        it->returnQueued = true;
        QTimer::singleShot(190, this, [this,id,serial=it->generation,guard=QPointer(it->doc())] {
            auto current = surfaces.find(id);
            if (guard && current != surfaces.end() && current->doc() == guard &&
                current->generation == serial && returnedDocument(*current))
                drawWhenReady(id);
        });
    }
    void drawWhenReady(int id) {
        auto it = surfaces.find(id);
        if (it == surfaces.end() || !it->waiting || it->armed || !it->error.isEmpty() ||
            !allowed(it->doc()->url()))
            return;
        auto &s = it.value();
        const QUrl committedSite = origin(s.doc()->url());
        const bool returning = allowed(s.pending) && origin(s.pending) != committedSite;
        if (returning) {
            if (!returnedDocument(s))
                return;
            s.pending = s.doc()->url();
        }
        s.armed = true;
        const auto serial = s.generation;
        const QPointer<QWebEnginePage> document = s.doc();
        const auto showFrame = [this, id, serial, document, committedSite] {
            auto current = surfaces.find(id);
            if (!document || current == surfaces.end() || current->doc() != document ||
                current->generation != serial || !current->waiting || !current->error.isEmpty())
                return;
            if (!allowed(document->url()) || origin(document->url()) != committedSite ||
                (allowed(current->pending) && origin(current->pending) != committedSite))
                return;
            current->presentedOrigin = committedSite;
            cancelPresentation(*current);
            if (state.current().id != id)
                return;
            const bool focus = !edit.isVisible() && !sheet.isVisible() &&
                               (!focusWidget() || focusWidget() == this || isDocument(focusWidget()));
            documentLayout();
            update(view);
            if (focus)
                focusPage();
        };
        // A Quick frame submission is a useful hint, never a promise of FCP.
        // On Qt versions without a public Quick child, or when no new frame
        // is sent for a static document, the timer bounds the wait.
        const bool firstSurface = s.presentedOrigin.isEmpty();
        auto *quick = s.view->findChild<QQuickWidget *>();
        if (quick && quick->quickWindow()) {
            // Initial surfaces can submit a provisional swapchain buffer even
            // after the first scene-graph submission. Keep the outside material
            // until the swapchain settles. Never wait for subresources.
            // Cross-origin replacements can allocate a provisional
            // texture too, including a renderer switch from search results.
            const bool opening = returning || s.presentedOrigin != committedSite;
            // Only a new surface has no previously presented texture.
            // Keep the existing cover briefly past its provisional frame.
            // Never sample the page or wait for all resources to finish.
            const int settleMs = firstSurface ? 100 : (opening ? 52 : 18);
            const auto submit = [this, showFrame, settleMs] {
                QTimer::singleShot(settleMs, Qt::PreciseTimer, this, showFrame);
            };
            s.frameConnection = connect(quick->quickWindow(), &QQuickWindow::afterFrameEnd, this, submit,
                Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
        }
        QTimer::singleShot(firstSurface ? 148 : 100, Qt::PreciseTimer, this, showFrame);
    }

    // When changing already loaded tabs, allow the target to submit a frame
    // before replacing the previous tab and its matching URL as a single unit.
    // The old document cannot receive input in this interval. A new keyboard
    // or pointer command always resolves the pending selection synchronously.
    int preparing = 0, previousId = 0;
    quint64 selectionSerial = 0;
    QMetaObject::Connection firstSubmit;
    void finishSelection() {
        if (!preparing)
            return;
        const int next = std::exchange(preparing,0);
        ++selectionSerial;
        disconnect(firstSubmit);
        if (state.current().id != previousId || state.index(next) < 0 || !surfaces.contains(next)) {
            documentLayout();
            return;
        }
        Browser::select(next);
    }
    void select(int id) override {
        finishSelection();
        auto it = surfaces.find(id);
        if (id == state.current().id || it == surfaces.end() || it->waiting ||
            !it->error.isEmpty() || !it->view->isHidden() || !surface() ||
            !surface()->view->isVisible() || surface()->waiting) {
            Browser::select(id);
            return;
        }
        dismiss();
        const auto token = ++selectionSerial;
        previousId = state.current().id;
        preparing = id;
        surface()->view->setEnabled(false);
        auto *w = it->view;
        w->setEnabled(false);
        w->setGeometry(view.translated(width()+16, 0));
        auto finish = [this, token] {
            if (token == selectionSerial)
                finishSelection();
        };
        if (auto *quick = w->findChild<QQuickWidget *>(); quick && quick->quickWindow()) {
            firstSubmit = connect(quick->quickWindow(), &QQuickWindow::afterFrameEnd, this, [this,finish] {
                QTimer::singleShot(18, Qt::PreciseTimer, this, finish);
            }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
        }
        w->show();
        QTimer::singleShot(65, Qt::PreciseTimer, this, finish);
    }
    bool eventFilter(QObject *watched, QEvent *e) override {
        // The joined address sheet is a native no-focus control. An explicit
        // pointer press on the DeepSeek row must not be discarded when Qt
        // transfers focus during the mouse press. Re-focus the exact editor;
        // the existing row callback still validates its current tab and text.
        if (watched == &sheet && e->type() == QEvent::MouseButtonPress &&
            sheet.isVisible() && sheet.kind == Sheet::Address && edit.isVisible()) {
            auto *mouse = static_cast<QMouseEvent *>(e);
            const int row = sheet.at(mouse->position().toPoint());
            if (mouse->button() == Qt::LeftButton && row >= 0 &&
                row < sheet.items.size() && sheet.items.at(row).tab == Choice::deepseek &&
                sheet.items.at(row).enabled) {
                edit.setFocus(Qt::MouseFocusReason);
                sheet.accept(row);
                e->accept();
                return true;
            }
        }
        auto *panelWidget = qobject_cast<QWidget *>(watched);
        const bool inPanel = panelWidget &&
            (panelWidget == &answerPanel || answerPanel.isAncestorOf(panelWidget));
        if (inPanel) {
            if (e->type() == QEvent::InputMethod) {
                if (panelWidget == &answerPanel.prompt) {
                    auto *ime = static_cast<QInputMethodEvent *>(e);
                    answerPanel.composing = !ime->preeditString().isEmpty();
                }
                return false;
            }
            if ((e->type() == QEvent::FocusOut || e->type() == QEvent::Hide) &&
                panelWidget == &answerPanel.prompt) {
                answerPanel.composing = false;
                return false;
            }
            if (e->type() == QEvent::KeyPress || e->type() == QEvent::ShortcutOverride) {
                auto *key = static_cast<QKeyEvent *>(e);
                if (e->type() == QEvent::KeyPress && key->key() == Qt::Key_Escape &&
                    key->modifiers() == Qt::NoModifier && !key->isAutoRepeat()) {
                    if (panelWidget == &answerPanel.prompt && answerPanel.composing)
                        return false;
                    if (deepSeekBusy())
                        stopDeepSeek();
                    else
                        answerPanel.focusPrompt();
                    e->accept();
                    return true;
                }
                const auto mods = key->modifiers();
                const bool ctrl = mods.testFlag(Qt::ControlModifier) &&
                    !mods.testFlag(Qt::AltModifier);
                bool global = false;
                if (ctrl) {
                    switch (key->key()) {
                    case Qt::Key_L: case Qt::Key_T: case Qt::Key_W: case Qt::Key_R:
                    case Qt::Key_Tab: case Qt::Key_Backtab: global = true; break;
                    case Qt::Key_A: global = mods.testFlag(Qt::ShiftModifier); break;
                    default:
                        if (key->key() >= Qt::Key_1 && key->key() <= Qt::Key_9)
                            global = true;
                        break;
                    }
                } else if (!mods.testFlag(Qt::ControlModifier) &&
                           !mods.testFlag(Qt::AltModifier)) {
                    switch (key->key()) {
                    case Qt::Key_F5: case Qt::Key_F6: case Qt::Key_F7:
                    case Qt::Key_F8: case Qt::Key_F11: global = true; break;
                    default: break;
                    }
                }
                if (global)
                    return Browser::eventFilter(watched, e);
                // Native QLineEdit text editing must not reach Browser's
                // Backspace/Alt+Arrow history handling.
                if (panelWidget == &answerPanel.prompt) {
                    // In the answer editor Alt+Arrow is a word movement,
                    // not the surrounding browser's page-history shortcut.
                    // Linux QLineEdit does not consistently bind Alt+Arrow.
                    if (mods == Qt::AltModifier &&
                        (key->key() == Qt::Key_Left || key->key() == Qt::Key_Right)) {
                        if (e->type() == QEvent::KeyPress) {
                            if (key->key() == Qt::Key_Left)
                                answerPanel.prompt.cursorWordBackward(false);
                            else
                                answerPanel.prompt.cursorWordForward(false);
                        }
                        e->accept();
                        return true;
                    }
                    return false;
                }
                if (qobject_cast<QAbstractButton *>(panelWidget)) {
                    if (e->type() == QEvent::KeyPress &&
                        (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) &&
                        mods == Qt::NoModifier)
                        return Browser::eventFilter(watched, e);
                    if (mods == Qt::NoModifier &&
                        (key->key() == Qt::Key_Space || key->key() == Qt::Key_Return ||
                         key->key() == Qt::Key_Enter))
                        return false;
                    return true;
                }
                if (panelWidget == &answerPanel.transcript) {
                    if (key->key() == Qt::Key_Backspace || key->key() == Qt::Key_Delete ||
                        (mods == Qt::AltModifier &&
                         (key->key() == Qt::Key_Left || key->key() == Qt::Key_Right)))
                        return true;
                    return false;
                }
                return true;
            }
        }
        if (heldTab) {
            switch (e->type()) {
            case QEvent::ShortcutOverride: case QEvent::KeyPress: case QEvent::InputMethod:
            case QEvent::MouseButtonPress: case QEvent::TouchBegin: case QEvent::Wheel:
            case QEvent::DragEnter: case QEvent::ContextMenu: case QEvent::WindowDeactivate:
            case QEvent::ApplicationStateChange: case QEvent::WindowStateChange:
                finishCoalescing();
                break;
            case QEvent::Hide: case QEvent::Resize: case QEvent::Close:
            case QEvent::PaletteChange: case QEvent::ScreenChangeInternal:
                if (watched==this) finishCoalescing();
                break;
            default: break;
            }
        }
        // The native editor paints a single rounded focus cue. Breeze adds
        // a second, square frame beside the child. Ignore only that painting.
        if (e->type()==QEvent::Paint && watched->parent()==this) {
            auto *frame=qobject_cast<QFocusFrame *>(watched);
            if (frame && frame->widget()==&landing) return true;
        }
        if (preparing && (e->type() == QEvent::KeyPress || e->type() == QEvent::MouseButtonPress ||
                          e->type() == QEvent::TouchBegin || e->type() == QEvent::Wheel)) {
            auto *w = qobject_cast<QWidget *>(watched);
            if (w && w->window() == this) {
                // Wayland resends held modifiers when the old view loses
                // focus. A modifier alone is not a second selection command.
                if (e->type() == QEvent::KeyPress) {
                    const auto key = static_cast<QKeyEvent *>(e)->key();
                    if (key == Qt::Key_Control || key == Qt::Key_Shift ||
                        key == Qt::Key_Alt || key == Qt::Key_Meta || key == Qt::Key_AltGr)
                        return Browser::eventFilter(watched, e);
                }
                const bool documentTarget = w == this || isDocument(w);
                finishSelection();
                if (e->type() != QEvent::KeyPress && documentTarget)
                    return true;
            }
        }
        return Browser::eventFilter(watched,e);
    }
