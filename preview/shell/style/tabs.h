// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "roundedpanel.h"
#include <QQuickItem>
#include <QTabBar>
#include <QVariantAnimation>

namespace {
// Qt paints a QTabBar in bar coordinates. Each desktop TabButton gets
// its own painter instead. Keep a single selection in the row's coordinates
// and paint only the part under each tab, behind the native label.
class Tabs final : public QObject
{
    struct Slide : QVariantAnimation {
        int index = -1;
        int count = 0;
    };
    QHash<const QObject *, Slide *> slides;

    static QQuickItem *item(const QObject *object, const char *name)
    {
        return qobject_cast<QQuickItem *>(object->property(name).value<QObject *>());
    }

    static void invalidate(const QObject *row)
    {
        if (auto *bar = qobject_cast<const QTabBar *>(row)) {
            const_cast<QTabBar *>(bar)->update();
        } else if (auto *button = item(row, "currentItem"); button && button->parentItem()) {
            for (auto *sibling : button->parentItem()->childItems()) {
                if (!sibling->inherits("QQuickTabButton")) continue;
                auto *bg = item(sibling, "background");
                if (bg && bg->inherits("KQuickStyleItem"))
                    QMetaObject::invokeMethod(bg, "updateItem");
            }
        }
    }

    QRectF position(const QObject *row, const QRectF &target, int index, int count,
                    const QStyle *style)
    {
        auto *&slide = slides[row];
        if (!slide) {
            slide = new Slide;
            slide->setParent(this);
            slide->setEasingCurve(QEasingCurve::OutCubic);
            connect(row, &QObject::destroyed, slide, [this, row] { delete slides.take(row); });
            connect(slide, &QVariantAnimation::valueChanged, slide, [row, slide] {
                if (slide->state() == QAbstractAnimation::Running) invalidate(row);
            });
        }
        // Only a change of selection travels. Initial layout, scrolling,
        // resize, opening and closing tabs must not leave the fill behind.
        if (index != slide->index || count != slide->count || target != slide->endValue().toRectF()) {
            const bool move = slide->index >= 0 && index != slide->index && count == slide->count;
            const int duration = move && style->styleHint(QStyle::SH_Widget_Animate)
                ? style->styleHint(QStyle::SH_Widget_Animation_Duration) : 0;
            const auto from = slide->currentValue();
            slide->stop();
            slide->index = index;
            slide->count = count;
            slide->setStartValue(duration > 0 ? from : QVariant(target));
            slide->setEndValue(target);
            slide->setCurrentTime(0);
            if (duration > 0) {
                slide->setDuration(duration);
                slide->start();
            }
        }
        return slide->state() == QAbstractAnimation::Running ? slide->currentValue().toRectF() : target;
    }

    QRectF selection(const QStyleOptionTab *tab, const QTabBar *bar, const QStyle *style)
    {
        const QRectF local = tab->state & QStyle::State_Selected ? QRectF(tab->rect) : QRectF{};
        if (bar) {
            const int index = bar->currentIndex();
            if (index < 0 || tab->position == QStyleOptionTab::Moving) return local;
            return position(bar, bar->tabRect(index), index, bar->count(), style);
        }
        auto *bg = qobject_cast<QQuickItem *>(tab->styleObject);
        auto *button = bg ? bg->parentItem() : nullptr;
        if (!button || !button->inherits("QQuickTabButton")) return local;
        auto *row = button->parentItem();
        while (row && !row->inherits("QQuickTabBar")) row = row->parentItem();
        auto *active = row ? item(row, "currentItem") : nullptr;
        if (!active || active->parentItem() != button->parentItem() || active->size().isEmpty()) return local;
        const auto rect = position(row, QRectF(active->position(), active->size()),
                                   row->property("currentIndex").toInt(), row->property("count").toInt(), style);
        return rect.translated(tab->rect.topLeft() - button->position());
    }

public:
    static bool horizontal(const QStyleOptionTab *tab)
    {
        return tab && tab->shape != QTabBar::RoundedEast && tab->shape != QTabBar::RoundedWest
            && tab->shape != QTabBar::TriangularEast && tab->shape != QTabBar::TriangularWest;
    }

    void clear()
    {
        qDeleteAll(slides);
        slides.clear();
    }

    void draw(const QStyleOptionTab *tab, const QTabBar *bar, QPainter *p, const QStyle *style,
              bool focus, bool label)
    {
        const bool active = tab->state & QStyle::State_Selected;
        const bool enabled = tab->state & QStyle::State_Enabled;
        const bool hover = enabled && (tab->state & QStyle::State_MouseOver);
        const bool pressed = enabled && (tab->state & QStyle::State_Sunken);
        const auto bounds = [bar](QRectF r) {
            const int pad = bar ? 3 : 8;
            return r.adjusted(pad, 4, -pad, -4);
        };
        const QRectF cell = bounds(tab->rect);
        const QRectF fill = bounds(selection(tab, bar, style));
        const auto ink = [](int a) { return QColor(theme::ink, theme::ink, theme::ink, a); };
        constexpr int radius = theme::radius + 2;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setClipRect(tab->rect, Qt::IntersectClip);
        if (!active && (hover || pressed))
            roundedPanel(p, cell, radius, ink(pressed ? theme::hover : theme::hover / 2));
        if (fill.intersects(tab->rect)) {
            const int alpha = theme::selected + (pressed && active ? 6 : 0);
            QLinearGradient glass(fill.topLeft(), fill.bottomLeft());
            glass.setColorAt(0, ink(theme::ink ? alpha + 6 : alpha - 5));
            glass.setColorAt(1, ink(theme::ink ? alpha - 8 : alpha + 2));
            p->setPen(Qt::NoPen);
            p->setBrush(glass);
            p->drawRoundedRect(fill, radius, radius);
        }
        if (focus)
            roundedPanel(p, cell, radius, Qt::transparent, ink(visualFocusAlpha));
        p->restore();
        if (!label) return;
        QStyleOptionTab text(*tab);
        if (bar && horizontal(tab) && text.rect.width() > text.rect.height())
            text.rect.adjust(5, 0, -5, 0);
        // Keep the user's icon and custom tab colours. Geometry, mnemonic,
        // close-button spacing and rotation remain under the base style.
        if (enabled && !active && !hover) {
            for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
                auto color = text.palette.color(role);
                color.setAlphaF(color.alphaF() * .76);
                text.palette.setColor(role, color);
            }
        }
        text.state &= ~QStyle::State_HasFocus;
        style->drawControl(QStyle::CE_TabBarTabLabel, &text, p, bar);
    }
};
}
