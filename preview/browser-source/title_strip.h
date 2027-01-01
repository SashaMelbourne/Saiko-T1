// SPDX-License-Identifier: GPL-2.0-or-later
// Browser members, injected only into the compact title study.
    OriginHint originHint{this,t};
    QTimer originDelay{this};
    int pointedTab=0, focusedTab=0, freeStart=0;
    virtual bool pendingTab(int) { return false; }
    virtual bool failedTab(int id) { return id==state.current().id && loadFailed(); }
    void resetOrigin() {
        focusedTab=pointedTab=0;
        originDelay.stop();
        originHint.hide();
    }
    void refreshOrigin() {
        const auto id=focusedTab ? focusedTab : pointedTab;
        if (!id) { originHint.hide(); return; }
        auto *target=tools.value("tab"+QString::number(id));
        const int index=state.index(id);
        if (!target || index<0 || !isActiveWindow() || !header() || focusMode ||
            !target->isVisible() || sheet.isVisible() || edit.isVisible() || dragId ||
            (focusedTab ? !target->hasFocus() : !target->underMouse())) {
            resetOrigin();
            return;
        }
        if (!focusedTab && originDelay.isActive()) return;
        const auto &pg=state.tabs.at(index).page();
        if (pg.site!=Web) { originHint.hide(); return; }
        const auto o=trustedOrigin(pg.url,failedTab(id));
        QString prefix;
        if (!o.valid) prefix=QStringLiteral("Адрес недоступен");
        else {
            if (o.failed) prefix=QStringLiteral("Ошибка · ");
            else if (pendingTab(id)) prefix=QStringLiteral("Загрузка · ");
            if (!o.http) prefix+=QStringLiteral("https://");
        }
        originHint.present(target->geometry(),freeStart,bar,prefix,o);
    }
    bool originInput(QWidget *widget, QEvent *event) {
        const auto type=event->type();
        if (type==QEvent::WindowDeactivate || type==QEvent::MouseButtonPress ||
            type==QEvent::TouchBegin || (type==QEvent::Hide && widget==this)) {
            resetOrigin();
            return false;
        }
        if (type==QEvent::MouseMove && focusedTab && isDocument(widget)) resetOrigin();
        if (type==QEvent::KeyPress) {
            auto *key=static_cast<QKeyEvent*>(event);
            if (key->key()==Qt::Key_F6 && key->modifiers()==Qt::ShiftModifier && !focusMode) {
                dismiss();
                reveal();
                if (auto *b=tools.value("tab"+QString::number(state.current().id))) {
                    b->setFocus(Qt::ShortcutFocusReason);
                    focusedTab=state.current().id;
                    refreshOrigin();
                }
                return true;
            }
            if (key->key()==Qt::Key_Escape && focusedTab && !sheet.isVisible() && !edit.isVisible()) {
                resetOrigin();
                focusPage();
                if (loading()) stop();
                return true;
            }
        }
        if (focusMode || (type!=QEvent::FocusIn && type!=QEvent::FocusOut &&
            type!=QEvent::Enter && type!=QEvent::Leave && type!=QEvent::Hide &&
            type!=QEvent::ToolTip)) return false;
        const auto key=widget->objectName();
        if (!key.startsWith("tab") || tools.value(key)!=widget) return false;
        const int id=key.mid(3).toInt();
        if (!id) return false;
        if (type==QEvent::ToolTip) return true;
        if (type==QEvent::FocusIn) {
            const auto reason=static_cast<QFocusEvent*>(event)->reason();
            if (reason==Qt::TabFocusReason || reason==Qt::BacktabFocusReason ||
                reason==Qt::ShortcutFocusReason) {
                originDelay.stop();
                pointedTab=0;
                focusedTab=id;
                QTimer::singleShot(0,this,[this]{refreshOrigin();});
            }
        } else if (type==QEvent::Enter && !dragId && !edit.isVisible() && !sheet.isVisible()) {
            hint.hide();
            focusedTab=0;
            pointedTab=id;
            originDelay.start(260);
        } else {
            if (type!=QEvent::Leave && focusedTab==id) focusedTab=0;
            if (type!=QEvent::FocusOut && pointedTab==id) {
                pointedTab=0;
                originDelay.stop();
            }
            if (!pointedTab && !focusedTab) originHint.hide();
        }
        return false;
    }
    void inlineTabs(int W, int n, int active) {
        tabsX=8;
        const int end=W-166;
        const int space=end-tabsX-34;
        const bool overflow=n*132>space && n>1;
        const int available=space-(overflow?34:0);
        visibleTabs=qMin(n,qMax(1,available/132));
        firstTab=qBound(0,firstTab,n-visibleTabs);
        if (active<firstTab) firstTab=active;
        if (active>=firstTab+visibleTabs) firstTab=active-visibleTabs+1;
        slotWidth=qMin(196,available/visibleTabs);
        for (int i=0;i<visibleTabs;++i) {
            const int pos=tabsX+i*slotWidth;
            if (firstTab+i==active) address=QRect(pos,6,slotWidth-4,37);
            stripButton(firstTab+i,pos,slotWidth-4);
        }
        const int addX=tabsX+slotWidth*visibleTabs;
        iconButton("new",addX,"list-add","Новая вкладка  Ctrl+T",[this]{plusTab();},true,19);
        freeStart=addX+42;
        if (overflow) {
            iconButton("tabs",end-34,"pan-down-symbolic",
                "Все вкладки ("+QString::number(n)+")  Ctrl+Shift+A",[this]{showTabs();},true,16);
            freeStart=end;
        }
        if (loading()) stopButton(2);
    }
