// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "paper.h"
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QApplication>
#include <QtGui/QMouseEvent>
#include <QtCore/QVariantAnimation>
#include <QtCore/QTimer>

class Tool final : public QAbstractButton {
  public:
    using Paint = std::function<void(QPainter &, QRectF, qreal)>;
    Theme &t;
    Action click, middle;
    Paint paint;
    QVariantAnimation fade;
    int visualWidth = 0, visualHeight = 0, offset = 0;
    bool atEdge = false, ring = false;
    explicit Tool(QWidget *parent, Theme &theme) : QAbstractButton(parent), t(theme) {
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        fade.setEasingCurve(QEasingCurve::OutCubic);
        connect(&fade, &QVariantAnimation::valueChanged, this, [this] { update(); });
        connect(this, &QAbstractButton::clicked, this, [this] {
            auto f = click;
            if (f)
                f();
        });
    }
    void animate(bool hover) {
        fade.stop();
        fade.setDuration(t.feedback);
        fade.setStartValue(fade.currentValue().toReal());
        fade.setEndValue(hover ? 1. : 0.);
        fade.start();
    }
    void enterEvent(QEnterEvent *e) override {
        animate(true);
        QAbstractButton::enterEvent(e);
    }
    void leaveEvent(QEvent *e) override {
        animate(false);
        QAbstractButton::leaveEvent(e);
    }
    void focusInEvent(QFocusEvent *e) override {
        ring = e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason ||
               e->reason() == Qt::ShortcutFocusReason;
        QAbstractButton::focusInEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::MiddleButton && middle && rect().contains(e->position().toPoint())) {
            auto f = middle;
            f();
            e->accept();
            return;
        }
        QAbstractButton::mouseReleaseEvent(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QRectF target(rect());
        if (visualHeight)
            target = {atEdge ? 0. : (width() - visualWidth) * .5,
                      std::floor((height() - visualHeight) * .5) + offset, qreal(visualWidth),
                      qreal(visualHeight)};
        if (!isEnabled())
            p.setOpacity(.34);
        const qreal level = !isEnabled()                                  ? 0.
                            : isDown()                                    ? 1.7
                            : fade.state() == QAbstractAnimation::Running ? fade.currentValue().toReal()
                            : underMouse()                                ? 1.
                                                                          : 0.;
        paint(p, target, level);
        if (ring && hasFocus())
            pill(p, target.adjusted(.5, .5, -.5, -.5), t.item, Qt::transparent, t.focus);
    }
};

inline void highlight(QPainter &p, QRectF r, Theme &t, qreal hover, bool on = false, int radius = 0) {
    auto c = on ? t.selected : QColor(Qt::transparent);
    auto dest = on ? t.active : t.over;
    dest.setAlphaF(qMin(1., c.alphaF() + (dest.alphaF() - c.alphaF()) * hover));
    if (dest.alpha())
        pill(p, r, radius ? radius : t.item, dest);
}

// A short plain-text hint inside the window keeps untrusted tab names out
// of Qt's rich text tooltips and uses the same palette as our other controls.
class Hint final : public QWidget {
    Theme &t;
    QString text;
    QTimer hideLater;

  public:
    Hint(QWidget *owner, Theme &theme) : QWidget(owner), t(theme) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hideLater.setSingleShot(true);
        connect(&hideLater, &QTimer::timeout, this, &QWidget::hide);
        hide();
    }
    void present(const QWidget *target, int bottom) {
        text = target->toolTip();
        int w = qMin(parentWidget()->width() - 24,
                     qMin(400, QFontMetrics(t.role("caption")).horizontalAdvance(text) + 24));
        int x = qBound(12, target->geometry().center().x() - w / 2, parentWidget()->width() - 12 - w);
        int y = target->y() >= bottom ? target->y() - 38 : bottom + 7;
        setGeometry(x, y, w, 31);
        show();
        raise();
        update();
        hideLater.start(2200);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        pill(p, QRectF(rect()).adjusted(.5, .5, -.5, -.5), t.item, t.sheet, t.line);
        label(p, QRectF(rect()).adjusted(9, 0, -9, 0), text, t.role("caption"), t.ink, Qt::AlignCenter);
    }
};

struct Choice {
    static constexpr int history=-2, google=-3, deepseek=-4;
    QString text, hint;
    Action run;
    Page page = blank;
    int tab = -1;
    QString glyph;
    bool enabled = true;
};
class Sheet final : public QWidget {
  public:
    enum Kind { None, Tabs, Menu, Address };
    Theme &t;
    Artwork &art;
    bool glass = false;
    bool compactTabs = false, embedded=false;
    // The title editor expands in the owner's backing store. It is not a
    // Wayland popup. Menus and the centred new-tab field keep their roles.
    int inputHeight=0;
    bool windowBehind=false;
    bool joined() const { return kind==Address && inputHeight>0; }
    QColor sheetSecondary() const { return joined()?t.chromeSecondary():t.sub; }
    std::function<void(QPainter&)> paintInput;
    Action syncInput;
    Action syncGlass;
    Kind kind = None;
    QList<Choice> items;
    QHash<int, QImage> previews;
    int row = -1, first = 0, count = 0, unit = 0, head = 0;
    int activeId = -1;
    QString caption;
    std::function<void(int)> closeTab;
    QVariantAnimation enter;
    // Saiko Search · expand or contract. Only the lower edge of the
    // integrated address field moves. Never translate the editor or rows.
    QVariantAnimation expansion;
    int expansionMs = 0;
    void setExtent(int h) {
        if (!joined() || height()==h) return;
        resize(width(),h);
        // The QWidget, scene cutout and compositor mask use one rectangle.
        if (syncInput) syncInput();
    }
    void finishExpansion() {
        if (expansion.state()!=QAbstractAnimation::Running) return;
        expansion.stop();
        setExtent(expansion.endValue().toInt());
    }
    int hovered = -1;
    bool closeHover = false, commandHint = false;
    Action commands;
    Sheet(QWidget *parent, Theme &theme, Artwork &artwork) : QWidget(parent), t(theme), art(artwork) {
        setMouseTracking(true);
        setFocusPolicy(Qt::NoFocus);
        hide();
        enter.setEasingCurve(QEasingCurve::OutCubic);
        connect(&enter, &QVariantAnimation::valueChanged, this, [this] { update(); });
        QEasingCurve curve(QEasingCurve::BezierSpline);
        curve.addCubicBezierSegment({.18,.77},{.25,1.},{1.,1.});
        expansion.setEasingCurve(curve);
        connect(&expansion,&QVariantAnimation::valueChanged,this,[this](const QVariant &value) {
            if (expansion.state()==QAbstractAnimation::Running) setExtent(value.toInt());
        });
    }
    void arrange(Kind type, QRect bounds, QString heading, int initial = -1, int input = 0) {
        bool opening = kind != type;
        inputHeight=input;
        if (input) {
            if (isWindow()) {
                setParent(parentWidget(),Qt::Widget);
                setAttribute(Qt::WA_NoSystemBackground,false);
            }
        } else if (glass) {
            // An address suggestion must keep typing and IME on the line edit.
            const auto role = type == Address ? Qt::ToolTip : Qt::Popup;
            if (windowType() != role) {
                // Request the alpha buffer before Qt creates the native surface.
                setAttribute(Qt::WA_TranslucentBackground);
                setAttribute(Qt::WA_NoSystemBackground);
                setWindowFlags(role | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus |
                               Qt::NoDropShadowWindowHint);
                setAttribute(Qt::WA_ShowWithoutActivating);
            }
        }
        kind = type;
        commandHint = false;
        caption = heading;
        head = inputHeight + (heading.isEmpty() ? (joined()?5:7) : 38);
        unit = kind == Tabs ? (compactTabs ? 49 : 63) : kind == Menu ? 35 : 42;
        count = qMin(int(items.size()), qMax(1, (bounds.height() - head - 8) / unit));
        const int rows = qMax(1, count);
        const auto pos = glass && !joined() ? parentWidget()->mapToGlobal(bounds.topLeft()) : bounds.topLeft();
        const int goal = head + unit * rows + 8;
        const bool animate = joined() && expansionMs>0 && t.feedback &&
            (opening || (isVisible() && pos==this->pos() && width()==bounds.width() && height()<=bounds.height()));
        // Show the local action immediately. Grow into the bottom inset or
        // additional matches. Same-size results never restart this track.
        const int from = !animate ? goal : opening ? head+unit : height();
        const bool keep = animate && !opening && expansion.state()==QAbstractAnimation::Running &&
            expansion.endValue().toInt()==goal;
        if (!keep) expansion.stop();
        setGeometry(pos.x(), pos.y(), bounds.width(), from);
        row = initial;
        first = 0;
        hovered = -1;
        closeHover = false;
        ensure();
        show();
        if (joined()) {
            raise();
            if (syncInput) syncInput();
            if (!keep && from!=goal) {
                expansion.setStartValue(from);
                expansion.setEndValue(goal);
                expansion.setDuration(expansionMs);
                expansion.start();
            }
        } else if (!glass)
            raise();
        else if (syncGlass)
            syncGlass();
        update();
        if (opening && t.feedback && !embedded && !joined()) {
            enter.stop();
            enter.setStartValue(-4.);
            enter.setEndValue(0.);
            enter.setDuration(t.feedback + 25);
            enter.start();
        } else
            enter.stop();
    }
    void dismiss() {
        expansion.stop();
        const bool wasJoined=joined();
        // A QWidget popup may otherwise replay a click on its opener or on
        // the embedded browser once it releases its implicit mouse grab.
        if (windowType() == Qt::Popup)
            setAttribute(Qt::WA_NoMouseReplay);
        hide();
        kind = None;
        inputHeight=0;
        items.clear();
        enter.stop();
        if (wasJoined && syncInput) syncInput();
    }
    void ensure() {
        first = qBound(0, first, qMax(0, int(items.size()) - count));
        if (row < 0)
            return;
        if (row < first)
            first = row;
        if (row >= first + count)
            first = row - count + 1;
    }
    void step(int n) {
        if (items.isEmpty())
            return;
        finishExpansion();
        int len = items.size();
        hovered = -1;
        for (int i = 0; i < len; i++) {
            row = row < 0 ? (n > 0 ? 0 : len - 1) : (row + len + n) % len;
            if (items[row].enabled)
                break;
        }
        ensure();
        update();
    }
    void accept(int index) {
        if (index < 0 || index >= items.size() || !items[index].enabled)
            return;
        Action fn = items[index].run;
        if (fn)
            fn();
    }
    int at(QPoint pos) const {
        if (!rect().adjusted(6, head, -6, -8).contains(pos))
            return -1;
        int i = first + (pos.y() - head) / unit;
        return i < first+count && i < items.size() ? i : -1;
    }
    bool overClose(const QPoint &pos) const { return kind == Tabs && pos.x() > width() - 44; }
    void track(QPoint pos) {
        hovered = at(pos);
        if (kind!=Address && hovered >= 0 && items[hovered].enabled)
            row = hovered;
        closeHover = overClose(pos);
        update();
    }
    void enterEvent(QEnterEvent *e) override {
        // Wayland can deliver only an Enter frame when crossing into a popup.
        // Match a subsequent motion without changing the keyboard target.
        if (kind == Address) track(e->position().toPoint());
        QWidget::enterEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override { track(e->position().toPoint()); }
    void leaveEvent(QEvent *) override {
        hovered = -1;
        update();
    }
    void mousePressEvent(QMouseEvent *e) override {
        auto pos = e->position().toPoint();
        if (commandHint && pos.x() > width() - 125 && pos.y() >= inputHeight && pos.y() < head) {
            commands();
            return;
        }
        int i = at(pos);
        if (i < 0)
            return;
        if (kind == Tabs &&
            ((overClose(pos) && e->button() == Qt::LeftButton) || e->button() == Qt::MiddleButton))
            closeTab(items[i].tab);
        else if (e->button() == Qt::LeftButton)
            accept(i);
    }
    void wheelEvent(QWheelEvent *e) override {
        if (!e->angleDelta().y())
            return;
        finishExpansion();
        first = qBound(0, first + (e->angleDelta().y() > 0 ? -1 : 1), qMax(0, int(items.size()) - count));
        if (row >= 0 && (row < first || row >= first + count))
            row = kind==Address ? -1 : qBound(first, row, first + count - 1);
        track(e->position().toPoint());
        e->accept();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF frame = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
        if (joined()) {
            if (paintInput) paintInput(p);
            // Clip the list at the same moving inset used by at(). Never
            // paint a highlighted row over the curved end of the field.
            if (expansion.state()==QAbstractAnimation::Running)
                p.setClipRect(rect().adjusted(0,inputHeight,0,-8),Qt::IntersectClip);
        } else if (glass) {
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.fillRect(rect(), Qt::transparent);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            // Same single frame as Saiko's Union menu, aligned to the KWin
            // blur region. Only interactive rows and thumbnails paint on it.
            const auto opacity = t.tokens["alpha"].toObject()["menu"].toDouble(1.);
            pill(p, QRectF(rect()), t.menu, alpha(t.color("window"), opacity));
        } else if (!embedded)
            pill(p, frame, t.menu, t.sheet);
        if (enter.state() == QAbstractAnimation::Running)
            p.translate(0, enter.currentValue().toReal());
        if (!caption.isEmpty())
            label(p, {19, inputHeight+5., width() - 38., 31}, caption, t.role("section"), sheetSecondary());
        if (commandHint)
            label(p, {width() - 119., inputHeight+5., 100, 31}, ">  Команды", t.role("caption"), sheetSecondary(),
                  Qt::AlignVCenter | Qt::AlignRight);
        if (items.isEmpty())
            label(p, {19, head * 1., width() - 38., unit * 1.}, "Совпадений нет", t.role("navigation"),
                  sheetSecondary());
        const bool darkLanding = kind==Address && embedded && !t.light;
        const QColor landingHover = darkLanding
            ? alpha(t.color("highlight"), t.tokens["button"].toObject()["tertiary"].toObject()
                  ["alpha"].toArray().at(0).toDouble())
            : t.over;
        const QColor selectedInk = kind==Address
            ? QColor(t.tokens["button"].toObject()["selected"].toObject()["ink"].toString(t.ink.name()))
            : t.ink;
        // The first command already identifies the provider. Keep accessible
        // labels and disambiguate any mixed list of sites and search results.
        const bool searchOnly=joined() && first==0 && items.size()>1 &&
            items.front().glyph=="edit-find" &&
            std::all_of(items.cbegin()+1,items.cend(),[](const Choice &c){
                return c.tab==Choice::google || c.tab==Choice::deepseek;
            });
        for (int i = first; i < first + count; i++) {
            const auto &it = items[i];
            constexpr int inset = 7;
            QRectF r(inset, head + (i - first) * unit, width() - inset * 2, unit - 2);
            const bool active = kind == Tabs && it.tab == activeId;
            const bool highlighted = i == row;
            const bool addressed = kind == Address && it.enabled && (highlighted || i == hovered);
            const auto &ink = addressed && (highlighted || (darkLanding && row<0)) ? selectedInk : t.ink;
            const auto &detailInk = addressed || darkLanding ? ink : sheetSecondary();
            p.save();
            if (!it.enabled)
                p.setOpacity(.42);
            if (kind==Address) {
                // A pointer is never a keyboard commitment. Show one selected
                // row. With no selection, pointer motion gives a lighter wash.
                const bool pointing=i==hovered && it.enabled;
                if (highlighted && it.enabled)
                    pill(p,r,t.item,darkLanding ? t.over : (pointing ? t.active : t.selected));
                else if (row<0 && pointing)
                    pill(p,r,t.item,landingHover);
            } else highlight(p, r, t, highlighted && it.enabled ? 1. : 0., active);
            qreal left = 19., y = r.center().y();
            if (kind == Tabs) {
                QRectF thumb(16, y - 21, 68, 42);
                if (compactTabs) {
                    pageMark(p, it.page, {26, y}, 17, sheetSecondary());
                } else if (previews.contains(it.tab)) {
                    p.save();
                    QPainterPath path;
                    path.addRoundedRect(thumb, 6, 6);
                    p.setClipPath(path);
                    p.setRenderHint(QPainter::SmoothPixmapTransform);
                    p.drawImage(thumb, previews.value(it.tab));
                    p.restore();
                } else if (!it.page.art.isEmpty()) {
                    p.save();
                    QPainterPath path;
                    path.addRoundedRect(thumb, 6, 6);
                    p.setClipPath(path);
                    if (it.page.site == Letter) {
                        p.fillRect(thumb, QColor("#f5f0e5"));
                        label(p, thumb, "Аа", t.font(24, 500, -1), QColor("#e54930"), Qt::AlignCenter);
                    } else
                        art.cover(p, thumb, it.page, true);
                    p.restore();
                } else {
                    pill(p, thumb, 6, glass ? t.canvas : t.over);
                    pageMark(p, it.page, thumb.center(), 17, sheetSecondary());
                }
                left = compactTabs ? 46 : (glass ? 102 : 97);
                label(p, {left, y - (it.hint.isEmpty() ? 10. : 20.), width() - left - 51, 21}, it.text,
                      t.role(compactTabs ? "action" : "title"), t.ink);
                const auto detail = it.page.site == Web
                                        ? compactDomain(it.hint, t.role("caption"), width() - left - 51)
                                        : it.hint;
                label(p, {left, y + 1, width() - left - 51, 18}, detail, t.role("caption"), sheetSecondary());
                QRectF x(width() - (glass ? 45 : 41), y - 12, 24, 24);
                if (i == hovered && closeHover)
                    pill(p, x, 12, t.selected);
                t.icon(p, "window-close", x, 15, sheetSecondary());
            } else {
                if (kind == Address || !it.glyph.isEmpty()) {
                    const qreal axis=joined()?22.:27.;
                    if (!it.glyph.isEmpty())
                        t.icon(p, it.glyph, QRectF(axis-11, y - 11, 22, 22), 17, detailInk);
                    else
                        pageMark(p, it.page, {axis, y}, 17, ink);
                    left = joined()?40.:48.;
                }
                const bool hideHint = searchOnly && it.tab==Choice::google;
                qreal hint = hideHint ? 0. :
                    qMin(width() * .42, QFontMetricsF(t.role("caption")).horizontalAdvance(it.hint) + 5.);
                auto displayText=it.text;
                if (kind==Address && (embedded || it.tab==Choice::history) && it.page.site==Web) {
                    const auto face=t.role("action");
                    const qreal room=width()-left-hint-27;
                    if (QFontMetricsF(face).horizontalAdvance(it.text)>room) {
                        const auto host=it.page.domain();
                        displayText=compactDomain(host,face,room);
                    }
                }
                label(p, {left, r.y(), width() - left - hint - 27, r.height()}, displayText, t.role("action"),
                      ink);
                const auto detail = kind == Address && ((it.page.site == Web && it.tab!=Choice::history && !embedded) || it.glyph == "go-next")
                                        ? compactDomain(it.hint, t.role("caption"), hint)
                                        : it.hint;
                if (!hideHint) label(p, {width() - hint - 18, r.y(), hint, r.height()}, detail, t.role("caption"), detailInk,
                      Qt::AlignVCenter | Qt::AlignRight);
            }
            p.restore();
        }
        if (count < items.size()) {
            const auto area = unit * count;
            pill(p,
                 {width() - (glass && !joined() ? 11. : 5.), head + first * area * 1. / items.size(), 3.,
                  area * count * 1. / items.size()},
                 1.5, t.selected);
        }
    }
};
