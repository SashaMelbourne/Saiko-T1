// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "roundedpanel.h"

#include <QHeaderView>
#include <QSlider>
#include <QToolButton>
#include <QTreeView>

namespace {
// KFileWidget owns the layout, action state and input. Only replace the
// painting of its stock toolbar, zoom control and details heading.
class FileControls final
{
    static QColor ink(int alpha)
    {
        return QColor(theme::ink, theme::ink, theme::ink, alpha);
    }

    static bool toolbarChild(const QWidget *w)
    {
        auto *bar = qobject_cast<const QToolBar *>(w->parentWidget());
        return bar && bar->objectName() == QLatin1String("KFileWidget::toolbar");
    }

    static void zoom(QPainter *p, const QStyleOptionSlider *s, const QStyle *style, const QWidget *w)
    {
        // Use the style's own travel and hit rectangles. KIO still handles
        // wheel, keyboard steps, RTL direction and the real file icon sizes.
        const auto thumb = QRectF(style->subControlRect(QStyle::CC_Slider, s, QStyle::SC_SliderHandle, w));
        const auto center = thumb.center();
        const auto bounds = QRectF(s->rect);
        const qreal left = bounds.left() + thumb.width()/2;
        const qreal right = bounds.right() - thumb.width()/2;
        const bool active = s->state & (QStyle::State_MouseOver | QStyle::State_Sunken);
        p->save();
        if (!(s->state & QStyle::State_Enabled)) p->setOpacity(.5 * p->opacity());
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(QPen(ink(46), 3, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(QPointF(left, center.y()), QPointF(right, center.y()));
        p->setPen(QPen(ink(105), 3, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(QPointF(s->upsideDown ? right : left, center.y()), center);
        p->setPen(Qt::NoPen);
        p->setBrush(ink(active ? 249 : 210));
        const qreal r = active ? 6.5 : 5.5;
        p->drawEllipse(center, r, r);
        if (keyboardFocus(s)) {
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(ink(175), 1.25));
            p->drawEllipse(center, r+2.5, r+2.5);
        }
        p->restore();
    }

    static void tool(QPainter *p, const QStyleOptionToolButton *b)
    {
        const bool enabled = b->state & QStyle::State_Enabled;
        const bool selected = b->state & QStyle::State_On;
        const bool hover = enabled && (b->state & QStyle::State_MouseOver);
        const bool down = enabled && (b->state & QStyle::State_Sunken);
        const bool focus = keyboardFocus(b);
        const auto bounds = QRectF(b->rect);
        const qreal side = qMin(30., qMin(bounds.width(), bounds.height()) - 2);
        QRectF box(0, 0, side, side);
        box.moveCenter(bounds.center());
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (selected || hover || focus || down) {
            const int fill = down || (selected && hover) ? theme::both : selected ? theme::selected : theme::hover;
            roundedPanel(p, box, theme::radius, controlWash(fill), ink(focus ? visualFocusAlpha : 0));
        }
        const int size = b->iconSize.isValid() ? qMin(18, qMin(b->iconSize.width(), b->iconSize.height())) : 18;
        QRect target(0, 0, size, size);
        target.moveCenter(b->rect.center());
        p->setOpacity(p->opacity() * (enabled ? 1. : .46));
        // The unqualified name can resolve to the coloured Places folder.
        const QIcon icon = b->icon.name() == QLatin1String("bookmarks")
            ? QIcon::fromTheme(QStringLiteral("bookmarks-symbolic"), b->icon) : b->icon;
        icon.paint(p, target, Qt::AlignCenter, QIcon::Normal, selected ? QIcon::On : QIcon::Off);
        p->restore();
    }

public:
    // Leave room between right-aligned sizes and the next column. Keep
    // the full cell for selection, hit testing and the rename editor.
    static constexpr int columnGap = 12;

    static bool trailingCell(const QStyleOptionViewItem *item)
    {
        return item && item->index.column() > 0 && (item->displayAlignment & Qt::AlignRight);
    }

    static bool draw(QStyle::ComplexControl e, const QStyleOptionComplex *o, QPainter *p,
                     const QWidget *w, const QStyle *style)
    {
        if (!toolbarChild(w)) return false;
        if (e == QStyle::CC_Slider) {
            const auto *s = qstyleoption_cast<const QStyleOptionSlider *>(o);
            if (!s || s->orientation != Qt::Horizontal) return false;
            zoom(p, s, style, w);
            return true;
        }
        if (e == QStyle::CC_ToolButton) {
            const auto *b = qstyleoption_cast<const QStyleOptionToolButton *>(o);
            if (!b || b->icon.isNull() || b->toolButtonStyle != Qt::ToolButtonIconOnly
                || (b->features & QStyleOptionToolButton::MenuButtonPopup)) return false;
            tool(p, b);
            return true;
        }
        return false;
    }

    static void dolphinHeading(QPainter *p, const QStyleOptionHeader *h, const QWidget *w)
    {
        // The fixed header and the scrolling filenames share a graphics
        // viewport. Replace the pixels under the header with the file
        // canvas itself, otherwise rows can scroll through the labels.
        const auto chrome = w->window()->palette().window().color();
        const auto base = w->palette().base().color();
        const qreal bottom = chrome.alphaF() * (1 - base.alphaF());
        const qreal alpha = base.alphaF() + bottom;
        const auto channel = [&](qreal a, qreal b) {
            return (a * base.alphaF() + b * bottom) / qMax(alpha, .001);
        };
        p->save();
        p->setClipRect(h->rect, Qt::IntersectClip);
        p->setCompositionMode(QPainter::CompositionMode_Source);
        p->fillRect(h->rect, QColor::fromRgbF(channel(base.redF(), chrome.redF()),
                                              channel(base.greenF(), chrome.greenF()),
                                              channel(base.blueF(), chrome.blueF()), alpha));
        p->setCompositionMode(QPainter::CompositionMode_SourceOver);
        if (!h->text.isEmpty()) {
            p->setRenderHint(QPainter::Antialiasing);
            const bool down = h->state & QStyle::State_Sunken;
            if (down || h->state & QStyle::State_MouseOver) {
                p->setPen(Qt::NoPen);
                p->setBrush(controlWash(down ? theme::pressed : theme::hover));
                p->drawRoundedRect(h->rect.adjusted(2, 2, -2, -2), theme::radius, theme::radius);
            }
            const bool sorted = h->sortIndicator != QStyleOptionHeader::None;
            const QRect label = h->rect.adjusted(7, 0, sorted ? -23 : -7, 0);
            p->setPen(h->palette.color(QPalette::WindowText));
            const auto text = p->fontMetrics().elidedText(h->text, Qt::ElideRight, qMax(0, label.width()));
            p->drawText(QStyle::visualRect(h->direction, h->rect, label), Qt::AlignCenter | Qt::TextSingleLine, text);
            if (sorted) {
                const auto area = QRect(h->rect.right() - 19, h->rect.top(), 12, h->rect.height());
                const auto c = QRectF(QStyle::visualRect(h->direction, h->rect, area)).center();
                // Dolphin reports ascending order as SortDown.
                const qreal dy = h->sortIndicator == QStyleOptionHeader::SortDown ? 1.6 : -1.6;
                const QPointF points[] = {c + QPointF(-3.2, dy), c - QPointF(0, dy), c + QPointF(3.2, dy)};
                p->setPen(QPen(ink(215), 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p->drawPolyline(points, 3);
            }
        }
        p->restore();
    }

    static void heading(QPainter *p, const QStyleOptionHeader *h, const QWidget *w, const QStyle *style)
    {
        const auto *view = qobject_cast<const QTreeView *>(w->parentWidget());
        const auto *model = view ? view->model() : nullptr;
        if (!model || !h->icon.isNull()) {
            style->drawControl(QStyle::CE_HeaderLabel, h, p, w);
            return;
        }
        p->save();
        p->setClipRect(h->rect, Qt::IntersectClip);
        QFont font = p->font();
        font.setWeight(QFont::Medium);
        p->setFont(font);
        const QFontMetrics fm(font, p->device());
        const auto cell = model->index(0, h->section, view->rootIndex());
        const auto align = Qt::Alignment(cell.data(Qt::TextAlignmentRole).toInt());
        const bool trailing = h->section != 0 && (align & Qt::AlignRight);
        const bool sorted = h->sortIndicator != QStyleOptionHeader::None;
        const int indent = h->section == 0 && view->rootIsDecorated() ? view->indentation() : 0;
        const int space = sorted ? 18 : 0;
        const int offset = h->section == 0 ? 6 + indent : columnGap;
        auto area = h->rect.adjusted(offset, 0, trailing ? -columnGap : -6, 0);
        const auto text = fm.elidedText(h->text, Qt::ElideRight, qMax(0, area.width() - space));
        const int len = fm.horizontalAdvance(text);
        const int x = trailing ? area.right() + 1 - len : area.left();
        auto visual = [h](const QRect &r) { return QStyle::visualRect(h->direction, h->rect, r); };
        p->setPen(h->palette.color(QPalette::WindowText));
        p->drawText(visual(QRect(x, area.top(), len, area.height())), Qt::AlignCenter | Qt::TextSingleLine, text);
        if (sorted) {
            const auto center = QRectF(visual(QRect(trailing ? x - 17 : x + len + 5,
                                                     area.top(), 12, area.height()))).center();
            const qreal dy = view->header()->sortIndicatorOrder() == Qt::AscendingOrder ? 1.6 : -1.6;
            const QPointF points[] = {center + QPointF(-3.2, dy), center - QPointF(0, dy),
                                      center + QPointF(3.2, dy)};
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(QPen(ink(190), 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->drawPolyline(points, 3);
        }
        p->restore();
    }
};
}
