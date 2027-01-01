// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KWindowEffects>
#include <QAbstractItemView>
#include <QApplication>
#include <QCalendarWidget>
#include <QDateTimeEdit>
#include <QLayout>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QStyleOption>
#include <QTextCharFormat>
#include <QWindow>
#include <cmath>
#include "managedpalette.h"

namespace {
// Union supplies alpha surfaces for menus, tips and lists. The date picker
// needs its own request before Qt creates the native popup.
// Keep its layout and delegates. In-scene Quick menus have no separate surface.
class PopupGlass final
{
    enum class Kind { None, Menu, Tip, List, Calendar };
    struct Surface {
        QPointer<QWindow> window;
        QRegion region;
    };
    QList<Surface> active;

    static constexpr QMargins calendarInset{6, 6, 6, 6};
    static void weekendInk(QCalendarWidget *calendar, bool restore)
    {
        // Only Qt's default plain red. Dates, application-specific weekday
        // formats and any changes made while the popup is open stay intact.
        QTextCharFormat stock, toned;
        stock.setForeground(Qt::red);
        toned.setForeground(QColor::fromRgb(theme::weekend));
        int changed = calendar->property("_saikot1Weekend").toInt();
        for (auto day : {Qt::Saturday, Qt::Sunday}) {
            const auto format = calendar->weekdayTextFormat(day);
            if (!restore && format == stock) {
                calendar->setWeekdayTextFormat(day, toned);
                changed |= 1 << day;
            } else if (restore && (changed & (1 << day)) && format == toned) {
                calendar->setWeekdayTextFormat(day, stock);
            }
        }
        calendar->setProperty("_saikot1Weekend", restore ? QVariant() : QVariant(changed));
    }

    static void polishCalendar(QWidget *w)
    {
        if (w->windowType() != Qt::Popup || !w->inherits("QCalendarPopup")
            || !qobject_cast<QDateTimeEdit *>(w->parentWidget())
            || w->testAttribute(Qt::WA_TranslucentBackground) || w->testAttribute(Qt::WA_WState_Created)
            || !w->mask().isEmpty() || !w->layout() || !w->layout()->contentsMargins().isNull()) return;
        auto *calendar = w->findChild<QCalendarWidget *>(Qt::FindDirectChildrenOnly);
        if (!calendar || calendar->metaObject() != &QCalendarWidget::staticMetaObject) return;
        auto *nav = calendar->findChild<QWidget *>(QStringLiteral("qt_calendar_navigationbar"), Qt::FindDirectChildrenOnly);
        auto *view = calendar->findChild<QAbstractItemView *>(QStringLiteral("qt_calendar_calendarview"), Qt::FindDirectChildrenOnly);
        if (!nav || !view || !view->viewport()) return;
        const QList<QWidget *> layers{calendar, nav, view->viewport()};
        for (auto *part : {w->parentWidget(), w, static_cast<QWidget *>(calendar), nav,
                           static_cast<QWidget *>(view), view->viewport()}) {
            if (part->style() != QApplication::style() || part->testAttribute(Qt::WA_StyleSheetTarget)
                || part->testAttribute(Qt::WA_SetPalette)) return;
        }
        for (auto *layer : layers)
            if (!layer->autoFillBackground()) return;
        w->setAttribute(Qt::WA_TranslucentBackground);
        w->setProperty("_saikot1Calendar", true);
        // Keep the entire cell grid and the native previous/next buttons
        // inside the radius, without shrinking their hit areas.
        w->layout()->setContentsMargins(calendarInset);
        for (auto *layer : layers) {
            layer->setProperty("_saikot1AutoFill", true);
            layer->setAutoFillBackground(false);
        }
        // Qt's date delegate fills each cell, even with autoFill disabled.
        // Leave selection and special dates to Qt.
        auto palette = calendar->palette();
        palette.setColor(QPalette::Base, Qt::transparent);
        palette.setColor(QPalette::AlternateBase, Qt::transparent);
        setGlassPalette(calendar, palette);
        weekendInk(calendar, false);
    }

    static Kind kind(const QWidget *w)
    {
        if (!w || !w->isWindow() || !w->testAttribute(Qt::WA_TranslucentBackground)
            || w->testAttribute(Qt::WA_StyleSheetTarget) || w->style() != QApplication::style()
            || !w->windowHandle() || w->windowHandle()->format().alphaBufferSize() <= 0)
            return Kind::None;
        if (w->windowType() == Qt::ToolTip && w->inherits("QTipLabel")) return Kind::Tip;
        if (w->windowType() != Qt::Popup) return Kind::None;
        if (w->property("_saikot1Calendar").toBool()) return Kind::Calendar;
        if (qobject_cast<const QMenu *>(w)) return Kind::Menu;
        // Qt exposes no public popup container type. A custom view keeps its
        // own background and mask, so only handle the default combo list.
        if (w->inherits("QComboBoxPrivateContainer")) {
            const auto *list = w->findChild<QAbstractItemView *>(Qt::FindDirectChildrenOnly);
            if (list && list->inherits("QComboBoxListView")) return Kind::List;
        }
        return Kind::None;
    }

    static qreal radius(QRect rect, Kind type)
    {
        return qMin(qreal(type == Kind::Tip ? theme::tipRadius : theme::menuRadius),
                    qMin(rect.width(), rect.height()) / 2.0);
    }

    // The compositor takes an integer region. A rounded polygon can include
    // pixels outside the antialiased edge, which show up as bright flecks
    // over a contrasting background. Keep only fully covered corner cells.
    static QRegion blurRegion(const QRect &rect, Kind type)
    {
        const qreal r = radius(rect, type);
        const int rows = qCeil(r);
        QRegion region;
        if (rect.height() > 2 * rows) region = rect.adjusted(0, rows, 0, -rows);
        for (int y = 0; y < rows; ++y) {
            // Leave half a pixel for output rounding at fractional scale.
            const int dx = qCeil(r - std::sqrt(y * (2 * r - y)) + .5);
            const int width = rect.width() - 2 * dx;
            if (width <= 0) continue;
            region += QRect(rect.x() + dx, rect.top() + y, width, 1);
            region += QRect(rect.x() + dx, rect.bottom() - y, width, 1);
        }
        return region;
    }

    // Separate popup windows are transparent. Keep application-specific
    // colours intact and restore only the brushes owned by this style.
    static void glassInk(QWidget *w)
    {
        auto palette = w->palette();
        for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
            for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText,
                              QPalette::ToolTipText}) {
                const auto color = palette.color(group, role);
                if (color.lightness() >= 128 || color.saturation() > 32) continue;
                const int ink = group == QPalette::Disabled ? 190 : 243;
                palette.setColor(group, role, QColor(ink, ink, ink, color.alpha()));
            }
        }
        if (palette != w->palette()) setGlassPalette(w, palette);
    }

public:
    static void unpolish(QWidget *w)
    {
        if (!w->property("_saikot1Calendar").toBool()) return;
        w->setProperty("_saikot1Calendar", QVariant());
        if (auto *calendar = w->findChild<QCalendarWidget *>(Qt::FindDirectChildrenOnly))
            weekendInk(calendar, true);
        if (w->layout() && w->layout()->contentsMargins() == calendarInset)
            w->layout()->setContentsMargins(0, 0, 0, 0);
        w->setAttribute(Qt::WA_TranslucentBackground, false);
        w->setAttribute(Qt::WA_NoSystemBackground, false);
    }

    void event(QObject *object, QEvent *event)
    {
        const auto e = event->type();
        if (e != QEvent::Show && e != QEvent::Hide && e != QEvent::Resize && e != QEvent::WinIdChange
            && e != QEvent::Polish)
            return;
        if (!object->isWidgetType()) return;
        auto *w = static_cast<QWidget *>(object);
        if (!w->isWindow()) return;
        if (e == QEvent::Polish) return polishCalendar(w);
        auto *window = w->windowHandle();
        if (!window) return;
        if (e == QEvent::Hide) {
            active.removeIf([window](const Surface &s) {
                if (s.window == window) KWindowEffects::enableBlurBehind(window, false);
                return !s.window || s.window == window;
            });
            return;
        }

        const Kind type = kind(w);
        if (type == Kind::None || !w->isVisible() || w->size().isEmpty()) return;
        // A Light QMenu already inherits the scheme's dark text, disabled
        // colours and application overrides. Preserve them like its icons.
        if (e == QEvent::Show && !(type == Kind::Menu && theme::text < 128))
            glassInk(w);
        QRegion region = blurRegion(w->rect(), type);
        if (!w->mask().isEmpty()) region &= w->mask();
        if (region.isEmpty()) return; // KWin treats an empty region as the entire window.
        active.removeIf([](const Surface &s) { return !s.window; });
        for (auto &s : active) {
            if (s.window != window) continue;
            if (s.region == region && e == QEvent::Resize) return;
            s.region = region;
            KWindowEffects::enableBlurBehind(window, true, region);
            return;
        }
        active.append({window, region});
        KWindowEffects::enableBlurBehind(window, true, region);
    }

    void detach()
    {
        for (const auto &s : active)
            if (s.window) KWindowEffects::enableBlurBehind(s.window, false);
        active.clear();
    }

    bool drawPrimitive(QStyle::PrimitiveElement e, const QStyleOption *, QPainter *,
                       const QWidget *w) const
    {
        // KWin owns the complete contour, including the thin reflection.
        if (e == QStyle::PE_FrameMenu || e == QStyle::PE_PanelMenu) return kind(w) == Kind::Menu;
        return e == QStyle::PE_PanelTipLabel && kind(w) == Kind::Tip;
    }

    bool drawControl(QStyle::ControlElement e, const QStyleOption *, QPainter *,
                     const QWidget *w) const
    {
        return e == QStyle::CE_ShapedFrame && kind(w) == Kind::List;
    }
};
}
