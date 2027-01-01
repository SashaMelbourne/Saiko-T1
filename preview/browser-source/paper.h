// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "model.h"
#include <QtCore/QCache>
#include <QtGui/QPainterPath>
#include <QtGui/QFontMetrics>

// These illustrations are existing Saiko T1 originals. Cache decoded data only
// for the sheets on screen. Tab rows request cheap, bounded thumbnails.
struct Artwork {
    QCache<QString, QImage> cache{27000};
    const QImage &image(const Page &page, bool thumb = false) {
        const QString key = page.art + (thumb ? "#small" : "");
        if (!cache.contains(key)) {
            QImageReader reader("../wallpapers/" + page.art);
            QSize size = reader.size();
            if (size.width() > (thumb ? 200 : 2060)) {
                size.scale(thumb ? QSize(200, 150) : QSize(2060, 1300), Qt::KeepAspectRatio);
                reader.setScaledSize(size);
            }
            auto *im = new QImage(reader.read().convertToFormat(QImage::Format_RGB32));
            if (im->isNull())
                qFatal("Missing demo artwork %s", qPrintable(page.art));
            cache.insert(key, im, int(im->sizeInBytes() / 1024));
        }
        return *cache.object(key);
    }
    void cover(QPainter &p, const QRectF &r, const Page &page, bool thumb = false) {
        const auto &im = image(page, thumb);
        QSizeF size = im.size();
        size.scale(r.size(), Qt::KeepAspectRatioByExpanding);
        const auto visible = r.size() * (im.width() / size.width());
        qreal align = 0.5;
        if (page.site == Forma)
            align = page.title == "Рябь" ? .16 : .78;
        QRectF src((im.width() - visible.width()) * align, (im.height() - visible.height()) * .5,
                   visible.width(), visible.height());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(r, im, src);
    }
};

inline void pill(QPainter &p, const QRectF &r, qreal radius, QColor fill, QColor stroke = {}) {
    p.setBrush(fill);
    p.setPen(stroke.isValid() ? QPen(stroke, 1) : QPen(Qt::NoPen));
    p.drawRoundedRect(r, radius, radius);
}
inline void label(QPainter &p, const QRectF &r, QString str, QFont f, QColor color,
                  int flags = Qt::AlignVCenter | Qt::AlignLeft, Qt::TextElideMode mode = Qt::ElideRight) {
    if (r.width() < 1 || r.height() < 1)
        return;
    p.setPen(color);
    p.setFont(f);
    if (mode != Qt::ElideNone)
        str = QFontMetricsF(f).elidedText(str, mode, r.width());
    p.drawText(r, flags | Qt::TextSingleLine, str);
}
inline void mark(QPainter &p, Site site, QPointF center, qreal size, QColor ink) {
    p.save();
    p.translate(center);
    p.scale(size / 20, size / 20);
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    switch (site) {
    case Forma:
        for (int i = 0; i < 12; i++) {
            p.drawRoundedRect(QRectF(-1.12, -9.6, 2.24, 8), .6, .6);
            p.rotate(30);
        }
        break;
    case Atlas:
        pill(p, {-9.5, -9.5, 19, 19}, 5, QColor("#6665ef"));
        p.setBrush(Qt::white);
        p.drawPolygon(QPolygonF{{-7, 4.2}, {-2.6, -3.3}, {-.6, .2}, {2.5, -5.7}, {7.4, 4.2}});
        break;
    case Spectrum:
        for (int i = 0; i < 9; ++i) {
            p.setBrush(QColor::fromHsv((i * 40 + 12) % 360, 190, 239));
            p.drawEllipse(QRectF(-3.75, -9.6, 7.5, 7.5));
            p.rotate(40);
        }
        p.setBrush(QColor("#ffe6bd"));
        p.drawEllipse(QPointF(0, 0), 3, 3);
        break;
    case Letter: {
        pill(p, {-9.5, -9.5, 19, 19}, 5, QColor("#fb6248"));
        QFont f("Liberation Serif");
        f.setWeight(QFont::Bold);
        f.setPixelSize(16);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QPointF(-5.6, 5.6), "A");
        break;
    }
    default:
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(ink, 1.55));
        p.drawRoundedRect(QRectF(-8.2, -7, 16.4, 14), 3, 3);
        p.drawLine(QPointF(-7.7, -2.5), QPointF(7.7, -2.5));
    }
    p.restore();
}

inline void pageMark(QPainter &p, const Page &page, QPointF center, qreal size, QColor ink) {
    if (page.siteIcon.isNull())
        return mark(p, page.site, center, size, ink);
    page.siteIcon.paint(&p, QRectF(center - QPointF(size / 2, size / 2), QSizeF(size, size)).toRect());
}

inline void paintStudy(QPainter &p, QRectF rect, const Page &page, Theme &t, Artwork &art) {
    p.save();
    p.translate(rect.topLeft());
    const qreal w = rect.width(), h = rect.height(), margin = qBound(24., w * .05, 84.);
    const QRectF sheet(0, 0, w, h);
    const int big = int(qBound(38., qMin(w * .084, h * .155), 154.));
    if (page.site == Answer) {
        p.fillRect(sheet, t.canvas);
        label(p, {24, h * .30, w - 48, 38}, QStringLiteral("DeepSeek"),
              t.font(24, 500, -.7), t.ink, Qt::AlignCenter);
        label(p, {24, h * .30 + 42, w - 48, 28}, QStringLiteral("Ответ в этой вкладке"),
              t.role("navigation"), t.sub, Qt::AlignCenter);
    } else if (page.site == Blank || page.site == Missing) {
        p.fillRect(sheet, t.canvas);
        const bool blankPage = page.site == Blank;
        const auto y = h * .43;
        t.icon(p, blankPage ? "edit-find" : "view-refresh", QRectF(0, y - 76, w, 42), 31, t.sub);
        label(p, {8, y - 25, w - 16, 38}, blankPage ? "Куда перейдём?" : "Страницы нет в демо",
              t.font(24, 500, -.8), t.ink, Qt::AlignCenter);
        label(p, {24, y + 12, w - 48, 28},
              blankPage ? "Открывайте локальные страницы или ищите по вкладкам."
                        : "Этот прототип работает без интернета.",
              t.role("navigation"), t.sub, Qt::AlignCenter);
    } else if (page.site == Letter) {
        p.fillRect(sheet, QColor("#f5f0e5"));
        const QColor ink("#201d1b");
        label(p, {margin, margin * .6, w / 2, 36}, "Литера", t.font(22, 600, -1), ink);
        label(p, {w / 2, margin * .6, w / 2 - margin, 36}, "01     /     Гротеск", t.font(14, 500), ink,
              Qt::AlignRight | Qt::AlignVCenter);
        label(p, {0, 0, w, h}, "Аа", t.font(int(qMin(h * .61, w * .5)), 500, -w * .026), QColor("#e54930"),
              Qt::AlignCenter);
        label(p, {margin, h - margin - 25, w - 2 * margin, 32}, "Inter Medium", t.font(15, 500), ink);
    } else {
        art.cover(p, sheet, page);
        const bool darkText = page.title == "Рябь" || page.title == "Послесвечение" ||
                              page.title == "Тишина" || page.site == Spectrum;
        const QColor top = darkText ? QColor("#141617") : QColor("#ffffff");
        const auto brand = page.site == Forma ? "forma" : page.site == Atlas ? "atlas" : "spectra";
        mark(p, page.site, {margin + 12, margin * .62 + 17}, 24, top);
        label(p, {margin + 30, margin * .62 - 2, w / 2, 36}, brand, t.font(26, 600, -1.45), top);
        if (page.site == Forma) {
            int n = series.indexOf(int(
                std::find_if(pages.begin(), pages.end(), [&](const auto &a) { return a.url == page.url; }) -
                pages.begin()));
            const qreal bottom = h - margin * .82;
            const auto ink = QColor("#ffffff");
            const QString title = page.title;
            int size = big;
            while (size > 26 && QFontMetricsF(t.font(size, 450, -size * .058)).horizontalAdvance(title) >
                                    w - 2 * margin - 130)
                --size;
            label(p, {margin, bottom - size * 1.23 - 24, w - 2 * margin, 23},
                  "Д Ы М К А      /      0" + QString::number(n + 1), t.font(11, 550, .4), ink);
            label(p, {margin - size * .036, bottom - size * 1.21, w - margin * 2, size * 1.27}, title,
                  t.font(size, 450, -size * .058), ink, Qt::AlignLeft | Qt::AlignVCenter, Qt::ElideNone);
        } else if (page.site == Atlas) {
            label(p, {0, h * .405, w, h * .18}, "Север", t.font(big, 500, -big * .06), Qt::white,
                  Qt::AlignCenter);
            label(p, {0, h * .59, w, 25}, "П О Л Я Р Н Ы Й    П Е Р Е В А Л", t.font(11, 500, 1), Qt::white,
                  Qt::AlignCenter);
        } else {
            label(p, {margin, h - margin - big * 1.2, w - 2 * margin, big * 1.4}, "Янтарь",
                  t.font(big, 500, -big * .05), Qt::white);
        }
    }
    p.restore();
}
