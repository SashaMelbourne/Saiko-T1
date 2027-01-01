// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QStyleOptionSlider>
// The Qt scrollbar owns native positioning, keyboard, hit testing and capture.
class PickerScroll final : public QScrollBar {
    Theme &t;
    QTimer quiet;
    QVariantAnimation level;
    bool scrolling = false;
    void change() {
        const auto target = hasFocus()       ? .65
                            : isSliderDown() ? .54
                            : underMouse()   ? .4
                            : scrolling      ? .22
                                             : 0.;
        level.stop();
        level.setDuration(
            t.feedback ? target ? t.feedback : t.tokens["motion"].toObject()["popupClose"].toInt() : 0);
        level.setStartValue(level.currentValue().toReal());
        level.setEndValue(target);
        level.start();
    }
    void pulse() {
        scrolling = true;
        quiet.start(650);
        change();
    }

  public:
    explicit PickerScroll(Theme &theme) : QScrollBar(Qt::Vertical), t(theme) {
        setAutoFillBackground(false);
        quiet.setSingleShot(true);
        level.setEasingCurve(QEasingCurve::OutCubic);
        connect(&level, &QVariantAnimation::valueChanged, this, [this] { update(); });
        connect(&quiet, &QTimer::timeout, this, [this] {
            scrolling = false;
            change();
        });
        connect(this, &QScrollBar::valueChanged, this, [this] { pulse(); });
        connect(this, &QScrollBar::sliderPressed, this, [this] { change(); });
        connect(this, &QScrollBar::sliderReleased, this, [this] { pulse(); });
    }
    QSize sizeHint() const override { return QScrollBar::sizeHint().expandedTo(QSize(18, 18)); }
    void enterEvent(QEnterEvent *e) override {
        QScrollBar::enterEvent(e);
        change();
    }
    void leaveEvent(QEvent *e) override {
        QScrollBar::leaveEvent(e);
        pulse();
    }
    void focusInEvent(QFocusEvent *e) override {
        QScrollBar::focusInEvent(e);
        change();
    }
    void focusOutEvent(QFocusEvent *e) override {
        QScrollBar::focusOutEvent(e);
        change();
    }
    void paintEvent(QPaintEvent *) override {
        const qreal value = level.currentValue().toReal();
        if (maximum() <= minimum() || value <= 0)
            return;
        QStyleOptionSlider opt;
        initStyleOption(&opt);
        QRectF bar = style()->subControlRect(QStyle::CC_ScrollBar, &opt, QStyle::SC_ScrollBarSlider, this);
        if (bar.isEmpty())
            return;
        const auto c = bar.center();
        bar.setWidth(hasFocus() || isSliderDown() || underMouse() ? 6. : 4.);
        bar.moveCenter(c);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(alpha(t.ink, value));
        p.drawRoundedRect(bar, bar.width() / 2., bar.width() / 2.);
    }
};
