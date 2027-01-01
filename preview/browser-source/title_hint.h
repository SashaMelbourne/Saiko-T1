// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "trusted_origin.h"
#include <QPointer>

// Own widget and paint order. No native popup/grab, no rich-text parsing,
// hover does not influence any geometry in the strip.
class OriginHint final : public QWidget {
    Theme &t;
    QString text;
    bool floating=false;
  public:
    OriginHint(QWidget *owner, Theme &theme):QWidget(owner), t(theme) {
        setAttribute(Qt::WA_AcceptTouchEvents);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }
    void present(const QRect &tab, int freeFrom, int bar, const QString &prefix,
                 const TrustedOrigin &origin) {
        const auto font=t.role("caption");
        const QFontMetricsF metrics(font);
        const int W=parentWidget()->width();
        const int limit=W-166;
        const int natural=qCeil(metrics.horizontalAdvance(prefix+origin.label))+32;
        floating=true;
        Q_UNUSED(freeFrom);
        const int w=qMin(W-24,natural);
        const int x=floating?qBound(12,tab.center().x()-w/2,W-w-12):limit-w;
        const int y=floating?bar-5:(bar-32)/2;
        text=prefix+origin.compact(font,w-24-metrics.horizontalAdvance(prefix));
        setGeometry(x,y,w,32);
        setAccessibleName(prefix+origin.label);
        raise();
        show();
        update();
    }
    bool event(QEvent *e) override {
        // A press on a keyboard-owned hint only dismisses it. Never send
        // a click to a different target in the document behind it.
        if (e->type()==QEvent::MouseButtonPress || e->type()==QEvent::MouseButtonRelease ||
            e->type()==QEvent::MouseButtonDblClick || e->type()==QEvent::TouchBegin ||
            e->type()==QEvent::TouchEnd) { e->accept(); return true; }
        return QWidget::event(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (floating) {
            const auto shape=SaikoCorners::outline(QRectF(rect()).adjusted(.5,.5,-.5,-.5),
                SaikoCorners::radius(t.tokens,SaikoCorners::Role::Tip));
            p.fillPath(shape,t.sheet);
            p.setPen(QPen(t.line,1));
            p.drawPath(shape);
        }
        p.setLayoutDirection(Qt::LeftToRight);
        label(p,QRectF(rect()).adjusted(7,0,-7,0),text,t.role("caption"),t.ink,
              Qt::AlignCenter|Qt::TextForceLeftToRight,Qt::ElideNone);
    }
};
