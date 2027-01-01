// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QtGlobal>
#include <QtGui/QColor>
#include <algorithm>

static QColor transferTint(const QColor &base, bool light, const QColor &c, int level) {
    if (!base.isValid() || !c.isValid() || c.alphaF() != 1.0)
        return base;
    const int hi = std::max({c.red(), c.green(), c.blue()});
    const int lo = std::min({c.red(), c.green(), c.blue()});
    if (hi < 80 || lo > 182 || hi - lo < 80 || c.hsvSaturation() < 130)
        return base;

    const auto rgb = [&](int r, int g, int b) {
        QColor result = base; // Preserve even a non-8-bit source alpha.
        result.setRed(r);
        result.setGreen(g);
        result.setBlue(b);
        return result;
    };
    const qreal luma = .2126 * c.red() + .7152 * c.green() + .0722 * c.blue();
    const int bias = light ? 1 : -2;
    const auto offset = [&](int value, int span) {
        return qRound((value - luma) * span / (hi - lo));
    };

    // Level zero is the original matte. Measure its actual channel range
    // after rounding and clipping, especially near white in the light theme.
    const auto original = [&](int neutral, int value) {
        return qBound(0, neutral + qBound(-15, offset(value, 16) + bias, 12), 255);
    };
    const auto current = rgb(original(base.red(), c.red()), original(base.green(), c.green()),
                             original(base.blue(), c.blue()));
    if (level != 1 && level != 2)
        return current;

    const int range = std::max({current.red(), current.green(), current.blue()}) -
                      std::min({current.red(), current.green(), current.blue()});
    const int desired = qRound(range * (level == 1 ? 1.8 : 2.7));
    // Keep the hue direction. Light may move all three channels down by
    // the same amount, with a luma floor 18 steps below the neutral brush.
    // If a channel still cannot fit, reduce the entire chroma vector.
    for (int span = desired; span > range; --span) {
        const int r = base.red()   + offset(c.red(), span);
        const int g = base.green() + offset(c.green(), span);
        const int b = base.blue()  + offset(c.blue(), span);
        const int shift = std::min(bias, 255 - std::max({r, g, b}));
        if (shift >= (light ? -18 : bias) && std::min({r, g, b}) + shift >= 0)
            return rgb(r + shift, g + shift, b + shift);
    }
    return current;
}
