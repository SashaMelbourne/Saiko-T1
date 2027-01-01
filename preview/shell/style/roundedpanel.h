// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QPainter>
#include <QPainterPath>
#include <QStyleOption>

namespace {
// Match Union's 44% visual-focus stroke. A pointer can leave active focus
// on a control long after it has moved away.
constexpr int visualFocusAlpha = 112;
bool keyboardFocus(const QStyleOption *option)
{
    return option->state.testFlag(QStyle::State_Enabled)
        && option->state.testFlag(QStyle::State_HasFocus)
        && option->state.testFlag(QStyle::State_KeyboardFocusChange);
}

// Paint once over the parent material. The mask is pure white or black,
// so adjacent controls reveal the same local colour as the glass below.
QColor controlWash(int alpha)
{
    const int limit = theme::ink ? theme::layer : theme::field;
    return QColor(theme::ink, theme::ink, theme::ink, qMin(limit, qRound(alpha * .35)));
}

// A centred pen spills out of the item on hover. Use the same outer curve
// for every state and cut the one-pixel rim entirely out of its interior.
void roundedPanel(QPainter *p, const QRectF &bounds, qreal radius,
                  const QColor &fill, const QColor &rim = Qt::transparent)
{
    if (bounds.isEmpty()) return;
    radius = qMin(radius, qMin(bounds.width(), bounds.height()) / 2);
    QPainterPath path;
    path.addRoundedRect(bounds, radius, radius);
    p->fillPath(path, fill);
    if (!rim.alpha()) return;
    const auto inside = bounds.adjusted(1, 1, -1, -1);
    const qreal inner = qMax(0., radius - 1);
    if (!inside.isEmpty()) path.addRoundedRect(inside, inner, inner);
    p->fillPath(path, rim); // OddEvenFill leaves the centre untouched.
}

// One inherited action surface for standard neutral QPushButton and QQC2
// Desktop Button on managed glass. Caller retains interaction and label;
// primary, destructive/custom-coloured, photo-backed and menu actions retain
// their own existing painting. This does not register a new optical mask.
bool neutralActionPalette(const QStyleOptionButton *button)
{
    const auto palette = button->palette;
    return palette.color(QPalette::Button).saturation() <= 32
        && palette.color(QPalette::ButtonText).saturation() <= 32;
}

void drawSecondaryActionSurface(QPainter *p, const QStyleOptionButton *button,
                                bool focus)
{
    const bool enabled = button->state & QStyle::State_Enabled;
    const bool checked = enabled && (button->state & QStyle::State_On);
    const bool pressed = enabled && (button->state & QStyle::State_Sunken);
    const bool hover = enabled && (button->state & QStyle::State_MouseOver);
    const int paint = !enabled ? theme::actionDisabledPaint
        : checked ? theme::actionSelectedPaint : theme::actionSecondaryPaint;
    const int alpha = !enabled ? theme::actionDisabledNormal
        : checked ? (pressed ? theme::actionSelectedPressed : hover ? theme::actionSelectedHover : theme::actionSelectedNormal)
        : pressed ? theme::actionSecondaryPressed : hover ? theme::actionSecondaryHover : theme::actionSecondaryNormal;
    const QRectF box(button->rect);
    roundedPanel(p, box, theme::radius, QColor(paint, paint, paint, alpha));
    // These dimensions already resolve button.focus from the canonical tokens
    // (legacy name retained for exact managed QMenu ABI/source compatibility).
    if (enabled && focus) {
        const qreal inset = theme::menuButtonFocusInset;
        const QRectF ring = box.adjusted(inset, inset, -inset, -inset);
        if (!ring.isEmpty()) {
            p->setPen(QPen(button->palette.color(QPalette::ButtonText), theme::menuButtonFocusWidth));
            p->setBrush(Qt::NoBrush);
            const qreal radius = qMax(0.,qMin(theme::radius-inset,qMin(ring.width(),ring.height())/2.));
            p->drawRoundedRect(ring, radius, radius);
        }
    }
}

}
