// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "roundedpanel.h"
#include "tabs.h"

#include <QPainter>
#include <QPainterPath>
#include <QQuickItem>
#include <QStyleOption>

namespace {
// QQC2 Desktop requests a separate QStyle painting pass for each background.
// Keep all measurements, input and text in the original Qt Quick controls.
class QuickControls final
{
    static constexpr bool dark = theme::ink == 255;

    static QColor neutral(int gray, int alpha)
    {
        return QColor(gray, gray, gray, alpha);
    }

    static QColor ink(int alpha)
    {
        return neutral(theme::ink, alpha);
    }

    static bool has(const QStyleOption *o, QStyle::StateFlag flag)
    {
        return o->state.testFlag(flag);
    }

    static bool onPreview(QObject *object)
    {
        for (auto *item = qobject_cast<QQuickItem *>(object); item; item = item->parentItem()) {
            for (auto *meta = item->metaObject(); meta; meta = meta->superClass()) {
                if (QByteArrayView(meta->className()).startsWith("GridDelegate_QMLTYPE_")) return true;
            }
        }
        return false;
    }

    static bool visualFocus(const QStyleOption *o)
    {
        if (!has(o, QStyle::State_Enabled) || !has(o, QStyle::State_HasFocus)) return false;
        // QQC2 passes activeFocus for both pointer and keyboard. Prefer the
        // control's own visualFocus when the desktop style exposes it.
        if (auto *item = qobject_cast<QQuickItem *>(o->styleObject); item && item->parentItem()) {
            const auto focus = item->parentItem()->property("visualFocus");
            if (focus.isValid()) return focus.toBool();
        }
        return keyboardFocus(o);
    }

    static void panel(QPainter *p, const QStyleOption *o, QRectF rect, bool field,
                      qreal radius = theme::radius, bool primary = false)
    {
        const bool enabled = has(o, QStyle::State_Enabled);
        const bool hover = enabled && has(o, QStyle::State_MouseOver);
        const bool checked = has(o, QStyle::State_On);
        const bool pressed = !field && enabled && has(o, QStyle::State_Sunken);
        const bool focus = visualFocus(o);
        const int tint = field ? 255 - theme::ink : theme::ink;
        int alpha = field ? theme::field
                          : pressed || (hover && (checked || primary)) ? theme::field
                          : checked || primary ? theme::layer : hover ? 8 : 5;
        if (!enabled) alpha /= 2;
        const int edge = !enabled ? 16 : focus ? visualFocusAlpha
            : hover || checked || pressed || primary || (field && has(o, QStyle::State_HasFocus))
                ? theme::divider : theme::field;
        roundedPanel(p, rect, radius, neutral(tint, alpha), ink(edge));
    }

    static void arrow(QPainter *p, QRectF r, bool up, QColor color)
    {
        const qreal half = qMin(4.0, qMin(r.width() / 4, r.height() * .36));
        const auto c = r.center();
        const qreal dy = (up ? 1 : -1) * half / 2;
        const QPointF points[] = {c + QPointF(-half,dy), c - QPointF(0,dy), c + QPointF(half,dy)};
        p->setPen(QPen(color, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPolyline(points, 3);
    }

    static void mark(QPainter *p, const QStyleOptionButton *b, bool radio, const QRect &indicator)
    {
        // Union reserves more than the mark's width for the implicit label.
        const int size = qMin(16, qMin(indicator.width(), indicator.height()));
        QRectF box(0, 0, size, size);
        box.moveCenter(QRectF(indicator).center());
        panel(p, b, box, true, radio ? size/2. : size/4.);
        if (!has(b, QStyle::State_On) && !has(b, QStyle::State_NoChange)) return;
        auto color = b->palette.color(QPalette::Link);
        if (!has(b, QStyle::State_Enabled)) color = ink(105);
        const auto pt = [&](qreal x, qreal y) { return box.topLeft() + QPointF(x*size, y*size); };
        if (radio) {
            p->setPen(Qt::NoPen);
            p->setBrush(color);
            p->drawEllipse(box.center(), size*.23, size*.23);
        } else {
            p->setPen(QPen(color, size*.14, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (has(b,QStyle::State_NoChange)) {
                p->drawLine(pt(.26,.5), pt(.74,.5));
            } else {
                const QPointF check[] = {pt(.22,.51), pt(.43,.71), pt(.79,.30)};
                p->drawPolyline(check, 3);
            }
        }
    }

    static bool slider(QPainter *p, const QStyleOptionSlider *s, const QStyle *style)
    {
        if (!s) return false;
        const QRectF groove = style->subControlRect(QStyle::CC_Slider, s, QStyle::SC_SliderGroove);
        const QRectF thumb = style->subControlRect(QStyle::CC_Slider, s, QStyle::SC_SliderHandle);
        if (groove.isEmpty() || thumb.isEmpty()) return false;
        const bool horizontal = s->orientation == Qt::Horizontal;
        const bool enabled = has(s,QStyle::State_Enabled);
        const auto c = thumb.center();
        const qreal half = (horizontal ? thumb.width() : thumb.height()) / 2;
        const qreal first = (horizontal ? s->rect.x() : s->rect.y()) + half;
        const qreal last = (horizontal ? s->rect.width() : s->rect.height()) + first - 2*half;
        const auto point = [=](qreal along, qreal across) {
            return horizontal ? QPointF(along, across) : QPointF(across, along);
        };
        const qreal center = horizontal ? c.y() : c.x();
        const QPointF start = point(s->upsideDown ? last : first,center);
        const QPointF end = point(s->upsideDown ? first : last,center);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const int step = s->tickInterval > 0 ? s->tickInterval : s->singleStep;
        const qint64 range = qint64(s->maximum) - s->minimum;
        if (s->tickPosition && step > 0 && range > 0 && range/step < last-first) {
            p->setPen(QPen(ink(enabled ? 66 : 30), 1));
            for (qint64 pos = 0; pos <= range; pos += step) {
                const qreal x = (horizontal ? start.x() : start.y())
                    + (s->upsideDown ? -1 : 1) * (last-first) * pos/range;
                if (s->tickPosition & QSlider::TicksBelow)
                    p->drawLine(point(x,center+5),point(x,center+9));
                if (s->tickPosition & QSlider::TicksAbove)
                    p->drawLine(point(x,center-5),point(x,center-9));
            }
        }
        QColor accent = enabled ? s->palette.color(QPalette::Link) : ink(92);
        p->setPen(QPen(ink(enabled ? 49 : 28), 4, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(start, end);
        p->setPen(QPen(accent, 4, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(start, c);
        p->setBrush(neutral(dark ? 248 : 26, enabled ? 239 : 155));
        p->setPen(QPen(neutral(255-theme::ink, 144), 1));
        const qreal r = qMax(2., qMin(thumb.width(),thumb.height()) / 2 - 2);
        p->drawEllipse(c, r, r);
        if (enabled && (visualFocus(s) || has(s,QStyle::State_MouseOver))) {
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(accent,1.3));
            p->drawEllipse(c, r+1.3, r+1.3);
        }
        p->restore();
        return true;
    }

public:
    // QQC2 can rasterize its initial native background before Show registers
    // the containing Settings/KCM scene. Repair only pre-existing ordinary
    // Button textures after the exact context becomes authoritative, once.
    static void refreshSecondaryActions(QQuickItem *item)
    {
        if (!item) return;
        auto *control = item->parentItem();
        if (item->inherits("KQuickStyleItem") && control && control->inherits("QQuickButton")
            && item->property("elementType").toString() == QLatin1String("button")
            && control->property("background").value<QObject *>() == item
            && !control->property("highlighted").toBool() && !control->property("flat").toBool()
            && item->property("activeControl").toString() != QLatin1String("default")
            && !item->property("properties").toMap().value(QStringLiteral("menu")).toBool()
            && !onPreview(item)) {
            // No input/focus changes, no periodic work, no repaint of a
            // custom/photo/primary surface just to get a new role applied.
            const auto *palette = control->property("palette").value<QObject *>();
            const auto paint = palette ? palette->property("button").value<QColor>() : QColor{};
            const auto ink = palette ? palette->property("buttonText").value<QColor>() : QColor{};
            if (paint.isValid() && ink.isValid() && paint.saturation()<=32 && ink.saturation()<=32)
                QMetaObject::invokeMethod(item, "updateItem");
        }
        for (auto *child : item->childItems()) refreshSecondaryActions(child);
    }

    static bool desktopTab(const QStyleOption *o)
    {
        if (!o || !o->styleObject || !o->styleObject->inherits("KQuickStyleItem")) return false;
        auto *bg = qobject_cast<QQuickItem *>(o->styleObject);
        return bg && bg->parentItem() && bg->parentItem()->inherits("QQuickTabButton")
            && bg->property("elementType").toString() == QLatin1String("tab") && !onPreview(bg);
    }

    static void comboArrow(QPainter *p, const QRect &rect, bool enabled)
    {
        if (rect.isEmpty()) return;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        arrow(p, rect, false, ink(enabled ? 207 : 94));
        p->restore();
    }

    static bool drawControl(QStyle::ControlElement e, const QStyleOption *o, QPainter *p, const QStyle *style, Tabs &tabs)
    {
        if (e == QStyle::CE_TabBarTab && o->styleObject->property("elementType").toString() == QLatin1String("tab")) {
            const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(o);
            if (!tab || onPreview(o->styleObject)) return false;
            tabs.draw(tab, nullptr, p, style, visualFocus(o), true);
            return true;
        }
        if (e != QStyle::CE_CheckBox && e != QStyle::CE_RadioButton && e != QStyle::CE_PushButton) return false;
        const auto *b = qstyleoption_cast<const QStyleOptionButton *>(o);
        if (!b) return false;
        if (e != QStyle::CE_PushButton) {
            if (!b->text.isEmpty() || !b->icon.isNull()) return false;
            const auto part = e == QStyle::CE_CheckBox ? QStyle::SE_CheckBoxIndicator : QStyle::SE_RadioButtonIndicator;
            const auto indicator = style->subElementRect(part, b);
            if (indicator.isEmpty()) return false;
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            mark(p, b, e == QStyle::CE_RadioButton, indicator);
            p->restore();
            return true;
        }
        // Grid actions can have a native icon or a separate QML icon.
        // Protect either kind against arbitrary photo colours.
        const bool photo = onPreview(b->styleObject);
        const bool custom = b->text.isEmpty() && b->icon.isNull();
        if (b->features & (QStyleOptionButton::Flat | QStyleOptionButton::HasMenu)
            || (!photo && custom && b->rect.width() <= b->rect.height() + 2)) return false;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (photo) {
            p->setPen(Qt::NoPen);
            p->setBrush(neutral(theme::surface, theme::alpha));
            p->drawRoundedRect(b->rect, theme::radius, theme::radius);
        }
        // Desktop Button.qml also maps highlighted buttons to hasFocus.
        // Keep their emphasis in the fill when focus moves elsewhere.
        const auto *item = qobject_cast<QQuickItem *>(b->styleObject);
        const bool primary = has(b, QStyle::State_Enabled)
            && ((b->features & QStyleOptionButton::DefaultButton)
                || (item && item->parentItem() && item->parentItem()->property("highlighted").toBool()));
        if (!primary && !(b->features & (QStyleOptionButton::DefaultButton | QStyleOptionButton::CommandLinkButton))
            && !photo && neutralActionPalette(b))
            drawSecondaryActionSurface(p, b, visualFocus(b));
        else
            panel(p, b, b->rect, false, theme::radius, primary);
        if (!custom) {
            QStyleOptionButton label(*b);
            label.rect = style->subElementRect(QStyle::SE_PushButtonContents, b);
            style->drawControl(QStyle::CE_PushButtonLabel, &label, p);
        }
        p->restore();
        return true;
    }

    // QQC2 Desktop uses this same edit background in standalone dialogs
    // (including Kirigami.PasswordField) and in configuration views.
    static bool drawTextField(QStyle::PrimitiveElement e, const QStyleOption *o, QPainter *p)
    {
        if (e != QStyle::PE_PanelLineEdit && e != QStyle::PE_FrameLineEdit) return false;
        const auto *item = o ? qobject_cast<QQuickItem *>(o->styleObject) : nullptr;
        if (!item || !item->inherits("KQuickStyleItem")
            || item->property("elementType").toString() != QLatin1String("edit")) return false;
        // Text input needs a caret target even on initial or pointer focus.
        const bool enabled = has(o, QStyle::State_Enabled);
        const int edge = !enabled ? 16 : has(o, QStyle::State_HasFocus) ? visualFocusAlpha
            : has(o, QStyle::State_MouseOver) ? theme::pressed : theme::divider;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        roundedPanel(p, o->rect, theme::radius,
                     neutral(255 - theme::ink, enabled ? theme::pressed : theme::field), ink(edge));
        p->restore();
        return true;
    }

    static bool drawComplexControl(QStyle::ComplexControl e, const QStyleOptionComplex *o,
                                   QPainter *p, const QStyle *style)
    {
        if (e == QStyle::CC_Slider) return slider(p, qstyleoption_cast<const QStyleOptionSlider *>(o), style);
        if (e == QStyle::CC_ToolButton) {
            // Custom-content tool buttons (e.g. monitor orientation) draw
            // their icons in QML. Do not cover actions with a native label.
            const auto *t = qstyleoption_cast<const QStyleOptionToolButton *>(o);
            if (!t || !t->text.isEmpty() || !t->icon.isNull() || t->features != QStyleOptionToolButton::None)
                return false;
            if (has(t,QStyle::State_AutoRaise) && !has(t,QStyle::State_On)
                && !has(t,QStyle::State_HasFocus) && !has(t,QStyle::State_Sunken)
                && !has(t,QStyle::State_MouseOver)) return false;
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            panel(p, t, t->rect, false);
            p->restore();
            return true;
        }
        if (e != QStyle::CC_ComboBox && e != QStyle::CC_SpinBox) return false;
        const auto *spin = qstyleoption_cast<const QStyleOptionSpinBox *>(o);
        const auto *combo = qstyleoption_cast<const QStyleOptionComboBox *>(o);
        if ((!spin && !combo) || (combo && !combo->frame)) return false;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        panel(p, o, o->rect, spin || combo->editable);
        const bool enabled = has(o, QStyle::State_Enabled);
        if (combo) {
            const QRect rect = style->subControlRect(e, o, QStyle::SC_ComboBoxArrow);
            comboArrow(p, rect, enabled);
        } else if (spin->buttonSymbols != QAbstractSpinBox::NoButtons) {
            for (const bool up : {false,true}) {
                const auto sc = up ? QStyle::SC_SpinBoxUp : QStyle::SC_SpinBoxDown;
                const QRectF rect = style->subControlRect(e, o, sc);
                const bool active = enabled && spin->stepEnabled.testFlag(up ? QAbstractSpinBox::StepUpEnabled
                                                                            : QAbstractSpinBox::StepDownEnabled);
                const bool over = active && spin->activeSubControls.testFlag(sc)
                    && has(o, QStyle::State_MouseOver);
                if (over) {
                    const QRectF pad = rect.adjusted(1, 0, -1, 0).intersected(QRectF(o->rect).adjusted(2, 2, -2, -2));
                    roundedPanel(p, pad, 4, controlWash(has(o, QStyle::State_Sunken) ? theme::selected : theme::hover));
                }
                const QColor color = ink(!active ? 94 : over ? 255 : 207);
                if (spin->buttonSymbols == QAbstractSpinBox::PlusMinus) {
                    const auto c = rect.center();
                    p->setPen(QPen(color,1.4));
                    p->drawLine(c-QPointF(3,0),c+QPointF(3,0));
                    if (up) p->drawLine(c-QPointF(0,3),c+QPointF(0,3));
                } else {
                    arrow(p, rect, up, color);
                }
            }
        }
        p->restore();
        return true;
    }
};
}
