// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QJsonObject>
#include <QtGui/QPainterPath>
#include <QtGui/QRegion>
#include <array>
#include <cmath>

// Saiko UI kit reference. No window hooks or application-wide style changes.
namespace SaikoCorners {
inline constexpr qreal exponent = 2.5;
enum class Role { Window, Canvas, Popup, Menu, Tip, Action, Field, Panel, Dock, Search };
enum class Profile { Continuous, Circular };

inline qreal radius(const QJsonObject &tokens, Role role)
{
    // Search is the 72 px launcher, not a generic popup. Keep its KWin contract.
    if (role == Role::Search) return 36.;
    const auto key = [role] {
        switch (role) {
        case Role::Window:
        case Role::Canvas: return "header";
        case Role::Popup: return "popup";
        case Role::Menu: return "menu";
        case Role::Tip: return "tooltip";
        case Role::Action: return "item";
        case Role::Field: return "field";
        case Role::Panel: return "top";
        case Role::Dock: return "dock";
        case Role::Search: break;
        }
        return "";
    }();
    return tokens.value(QStringLiteral("radius")).toObject().value(QLatin1String(key)).toDouble();
}

inline qreal fit(QSizeF size, qreal r)
{
    return qMax(0., qMin(r, .5 * qMin(size.width(), size.height())));
}

inline qreal nested(qreal fittedOuter, qreal inset)
{
    return qMax(0., fittedOuter - qMax(0., inset));
}

namespace detail {
// In the corner unit square, the top half is (1-t, 1-(1-t^n)^(1/n)).
// Hermite cubics meet on the diagonal with slope 1. The first three
// controls on the straight edge give zero curvature there, even in Qt.
struct Cubic { QPointF a, b, c, d; };
inline const auto &half()
{
    static const auto segments = [] {
        std::array<Cubic, 8> out;
        const qreal end = std::pow(.5, 1. / exponent);
        auto at = [](qreal t) {
            return QPointF(1.-t, 1.-std::pow(1.-std::pow(t, exponent), 1./exponent));
        };
        auto derivative = [](QPointF p) {
            return QPointF(-1., std::pow((1.-p.x())/(1.-p.y()), exponent-1.));
        };
        qreal t = 0.;
        for (size_t i = 0; i < out.size(); ++i) {
            const qreal next = end * (i+1) / out.size();
            const auto start = at(t), stop = at(next);
            const qreal step = (next-t)/3.;
            out[i] = {start, start+derivative(start)*step, stop-derivative(stop)*step, stop};
            t = next;
        }
        auto &first = out.front();
        first.c = first.d - derivative(first.d) * (first.d.y()/derivative(first.d).y());
        return out;
    }();
    return segments;
}
} // namespace detail

inline QPainterPath outline(QRectF box, qreal radius, Profile profile = Profile::Continuous)
{
    QPainterPath path;
    if (box.isEmpty()) return path;
    const auto r = fit(box.size(), radius);
    if (!r) { path.addRect(box); return path; }
    if (profile == Profile::Circular) { path.addRoundedRect(box, r, r); return path; }
    const auto &half = detail::half();
    auto corner = [&](QPointF origin, QPointF u, QPointF v) {
        auto xy = [&](QPointF p) { return origin + r * (p.x()*u + p.y()*v); };
        path.lineTo(xy({1.,0.}));
        for (const auto &s : half) path.cubicTo(xy(s.b), xy(s.c), xy(s.d));
        std::swap(u,v);
        for (auto it = half.rbegin(); it != half.rend(); ++it)
            path.cubicTo(xy(it->c), xy(it->b), xy(it->a));
    };
    path.moveTo(box.topLeft()+QPointF(r,0));
    corner(box.topRight(), {-1,0}, {0,1});
    corner(box.bottomRight(), {0,-1}, {-1,0});
    corner(box.bottomLeft(), {1,0}, {0,-1});
    corner(box.topLeft(), {0,1}, {1,0});
    path.closeSubpath();
    return path;
}

// Closed mathematical boundary. Test the centre of each cell for input.
// Ordinary buttons keep their original rectangular interactive target.
inline bool contains(QRectF box, qreal radius, QPointF p, Profile profile = Profile::Continuous)
{
    if (box.isEmpty() || !box.contains(p)) return false;
    const auto r = fit(box.size(), radius);
    const auto dx = r - qMin(p.x()-box.left(), box.right()-p.x());
    const auto dy = r - qMin(p.y()-box.top(), box.bottom()-p.y());
    if (dx <= 0. || dy <= 0.) return true;
    const auto n = profile == Profile::Circular ? 2. : exponent;
    return std::pow(dx/r,n) + std::pow(dy/r,n) <= 1.;
}

enum class Mask { Input, Covered };
inline QRegion mask(QSize size, qreal radius, Mask mode, Profile profile = Profile::Continuous)
{
    if (size.isEmpty()) return {};
    QRegion region(QRect(QPoint(), size));
    const QRectF box(QPointF(), size);
    const auto r = fit(size, radius);
    // Convex and symmetric. At each corner the outermost vertex is the
    // worst case for a cell. Call only on geometry/profile changes.
    const qreal offset = mode == Mask::Input ? .5 : 0.;
    int skip = qCeil(r);
    for (int y = 0; y < qCeil(r); ++y) {
        while (skip && contains(box, r, {skip-1+offset,y+offset}, profile)) --skip;
        if (!skip) break;
        for (int row : {y, size.height()-1-y}) {
            region -= QRect(0,row,skip,1);
            region -= QRect(size.width()-skip,row,skip,1);
        }
    }
    return region;
}
} // namespace SaikoCorners
