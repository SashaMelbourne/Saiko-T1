// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "modal_material.generated.h"
#include <QColor>
#include <cmath>

namespace SettingsAccent {
inline double decode(double channel) {
    return channel <= .04045 ? channel / 12.92 : std::pow((channel + .055) / 1.055, 2.4);
}
inline int encode(double linear) {
    const double s = linear <= .0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1. / 2.4) - .055;
    return qRound(255 * s);
}
inline bool allowed(bool light, const QColor &c) {
    auto pass = [light](double r, double g, double b) {
        return SaikoModalMaterial::eligible(light, .2126 * decode(r) + .7152 * decode(g) + .0722 * decode(b));
    };
    return pass(c.red()/255., c.green()/255., c.blue()/255.) && pass(c.redF(), c.greenF(), c.blueF());
}
// Scope: the native Settings Apply role only. Never write the result to kdeglobals.
inline QColor resolve(bool light, const QColor &raw) {
    if (!raw.isValid() || raw.alpha() != 255) return {};
    if (allowed(light, raw)) return raw;
    if (!light) return {};

    // Follow the same linear RGB ray. Test each quantized colour against
    // both representations of the existing modal gate (client and KWin).
    const double r = decode(raw.red()/255.), g = decode(raw.green()/255.), b = decode(raw.blue()/255.);
    double lo = 0., hi = 1.;
    QColor best;
    for (int step = 0; step < 24; ++step) {
        const double scale = (lo + hi) / 2.;
        const QColor c(encode(r * scale), encode(g * scale), encode(b * scale));
        if (allowed(true, c)) {
            best = c;
            lo = scale;
        } else {
            hi = scale;
        }
    }
    return best;
}
}
