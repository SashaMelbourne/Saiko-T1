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
}
