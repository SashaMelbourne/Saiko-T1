// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "saiko-corners.h"
namespace FocusCanvas {
// This adapter has no local radius or curvature constants. The shared path
// is used by QPainter and tessellated once per geometry for Qt Quick.
using SaikoCorners::outline;
inline QRegion input(QSize size, int radius) {
    return SaikoCorners::mask(size, radius, SaikoCorners::Mask::Input);
}
inline int radius(const QJsonObject &tokens) {
    return qRound(SaikoCorners::radius(tokens, SaikoCorners::Role::Canvas));
}
}
