// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// A normal, accessible line edit in the window. No HTML page, duplicate
// editor in the title strip or separate native popup on the start page.
class StartField final : public QLineEdit {
    Theme &t;
    bool traversal=false;
public:
    explicit StartField(QWidget *parent,Theme &theme):QLineEdit(parent),t(theme) {
        hide();
        setObjectName("startField");
        setPlaceholderText("Введите адрес или запрос");
        setAccessibleName("Адрес или поисковый запрос");
        setAccessibleDescription("Enter открывает сайт или отправляет запрос в Google. Ctrl+L выделяет текст.");
        setFrame(false);
        setAcceptDrops(false);
        setAutoFillBackground(false);
        setAttribute(Qt::WA_OpaquePaintEvent,false);
        setAttribute(Qt::WA_InputMethodEnabled);
        setAttribute(Qt::WA_Hover);
        setTextMargins(45,0,20,0);
        setFocusPolicy(Qt::StrongFocus);
        setMaxLength(2*1024*1024);
    }
    void align(const QSize &area,QPalette pal) {
        const int width=qMin(536,area.width()-72), height=54;
        const QRect r((area.width()-width)/2,(area.height()-height)/2,width,height);
        if (r!=geometry()) setGeometry(r);
        const auto face=t.font(17,400,-.15);
        if (face!=font()) setFont(face);
        pal.setColor(QPalette::PlaceholderText,t.light ? t.sub : alpha(t.ink,.89));
        if (pal!=palette()) setPalette(pal);
    }
    void paintEvent(QPaintEvent *e) override {
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto field=t.tokens["plasmaField"].toObject();
            const auto state=hasFocus()?field["focus"].toDouble():underMouse()?field["hover"].toDouble():0.;
            // One surface. Light uses its own white field pigment, never
            // the text pigment. A tab stop is distinguishable from autofocus.
            const auto ink=QColor(field["fill"].toString());
            const auto base=t.light ? t.tokens["window"].toObject()["chrome"].toDouble()
                                    : field["base"].toDouble();
            const auto fill=alpha(ink,base+state);
            const bool ring=hasFocus() && traversal;
            if (ring)
                pill(p,QRectF(rect()).adjusted(.5,.5,-.5,-.5),t.menu+2,fill,t.focus);
            else
                pill(p,rect(),t.menu+2,fill);
            t.icon(p,"edit-find",QRectF(11,0,28,height()),18,hasFocus()?t.ink:t.sub);
        }
        QLineEdit::paintEvent(e);
    }
    void focusInEvent(QFocusEvent *e) override {
        traversal=e->reason()==Qt::TabFocusReason || e->reason()==Qt::BacktabFocusReason;
        QLineEdit::focusInEvent(e);
        update();
    }
    void focusOutEvent(QFocusEvent *e) override { QLineEdit::focusOutEvent(e); update(); }
    void mousePressEvent(QMouseEvent *e) override {
        traversal=false;
        QLineEdit::mousePressEvent(e);
        update();
    }
    void keyPressEvent(QKeyEvent *key) override {
        if (key->key()==Qt::Key_Escape && key->modifiers()==Qt::NoModifier) {
            clear();
            key->accept();
            return;
        }
        QLineEdit::keyPressEvent(key);
    }
};
