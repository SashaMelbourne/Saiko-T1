// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "canvas.h"
#include "engine/focus_material_registry.h"
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QFile>
#include <QtCore/QUrl>
#include <QtCore/QDir>
#include <QtCore/QRegularExpression>
#include <QtGui/QFont>
#include <QtGui/QFontDatabase>
#include <QtGui/QIcon>
#include <QtGui/QColor>
#include <QtGui/QImageReader>
#include <QtGui/QPainter>
#include <QIcon>
#include <functional>
#include <algorithm>
#include <cmath>

using Action = std::function<void()>;
#ifdef SAIKO_PREVIEW
inline const QString assetsRoot = QStringLiteral(":/assets/");
#else
inline const QString assetsRoot = QStringLiteral("../");
#endif
inline QString compactDomain(const QString &host, const QFont &font, qreal room) {
    const auto prefix = host.startsWith("http://") ? QString("http://") : QString();
    QFontMetricsF metrics(font);
    return prefix + metrics.elidedText(host.mid(prefix.size()), Qt::ElideLeft,
                                       qMax(0., room - metrics.horizontalAdvance(prefix)));
}
inline QColor alpha(QColor c, qreal opacity) {
    c.setAlphaF(opacity);
    return c;
}
inline QJsonObject readJson(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("Missing %s", qPrintable(path));
    const auto json = QJsonDocument::fromJson(f.readAll());
    if (!json.isObject())
        qFatal("Bad JSON in %s", qPrintable(path));
    return json.object();
}
struct Theme {
    bool light = false;
    bool regularChrome = false;
    QColor chromeSecondary() const {
        if(!regularChrome)return sub;
        const auto v=light?FocusMaterialRegistry::lightSecondary:FocusMaterialRegistry::darkSecondary;
        return QColor(QString::fromLatin1(v.data(),qsizetype(v.size())));
    }
    QJsonObject tokens, colors,
        roles = readJson(assetsRoot + "saikot1/kit/typography.json")["roles"].toObject();
    int feedback = 0, field = 8, item = 8, menu = 14, corner = 12, canvasRadius = 0;
    QColor ink, sub, base, sheet, canvas, over, active, selected, line, focus, accent;
    QBrush windowSurface;
    QString family, symbols;
    QHash<QString, QImage> icons;
    QFont font(int size, int weight = 400, qreal spacing = 0) const {
        QFont f(family);
        f.setPixelSize(size);
        f.setWeight(QFont::Weight(weight));
        if (spacing != 0)
            f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
        return f;
    }
    QFont role(const QString &name) const {
        const auto array = roles.value(name).toArray();
        return font(array.at(0).toInt(), array.at(1).toInt());
    }
    QColor color(const QString &key) const { return QColor(colors[key].toString()); }
    void load(bool isLight, bool motion) {
        light = isLight;
        tokens = readJson(assetsRoot + (light ? "saikot1/light/tokens.json" : "saikot1/tokens.json"));
        colors = tokens["color"].toObject();
        auto layer = [&](const QString &key) {
            return alpha(color("highlight"), tokens["alpha"].toObject()[key].toDouble());
        };
        base = color("header");
        auto window = color("window");
        window.setAlpha(qRound(255 * tokens["window"].toObject()["chrome"].toDouble(1.0)));
        windowSurface = QBrush(window);
        ink = color("text");
        sub = color("secondary");
        canvas = color("canvas");
        sheet = color("popup");
        over = layer("highlight");
        active = layer("selectedHover");
        selected = layer("selected");
        line = layer("divider");
        accent = color("accent");
        focus = QColor(tokens["plasmaField"].toObject()["focusOutline"].toString());
        const auto type = tokens["type"].toObject();
        family = type["label"].toString();
        const auto sans = type["uiSans"].toString(QStringLiteral("Geist"));
        if (QFontDatabase::hasFamily(sans))
            family = sans;
        auto radii = tokens["radius"].toObject();
        field = radii["field"].toInt();
        item = radii["item"].toInt();
        corner = radii["header"].toInt();
        canvasRadius = FocusCanvas::radius(tokens);
        menu = radii["menu"].toInt();
        feedback = motion ? tokens["motion"].toObject()["feedback"].toInt() : 0;
        symbols = assetsRoot + tokens["icons"].toString() + "/symbolic/actions/";
        icons.clear();
    }
    void icon(QPainter &p, const QString &name, const QRectF &cell, qreal edge, QColor tint = {}) {
        if (!tint.isValid())
            tint = ink;
        int n = qRound(edge * p.device()->devicePixelRatioF());
        const auto key = name + QString::number(n) + tint.name(QColor::HexArgb);
        if (!icons.contains(key)) {
            const QString iconName = name.section('/', -1);
            auto glyph = QIcon::fromTheme(iconName);
            if (glyph.isNull() && iconName.endsWith("-symbolic"))
                glyph = QIcon::fromTheme(iconName.chopped(9));
            if (glyph.isNull())
                glyph = QIcon::fromTheme("image-missing");
            QImage bitmap(n, n, QImage::Format_ARGB32_Premultiplied);
            bitmap.fill(Qt::transparent);
            QPainter raster(&bitmap);
            glyph.paint(&raster, bitmap.rect());
            raster.setCompositionMode(QPainter::CompositionMode_SourceIn);
            raster.fillRect(bitmap.rect(), tint);
            raster.end();
            icons.insert(key, bitmap);
        }
        auto topLeft = cell.center() - QPointF(edge / 2, edge / 2);
        const auto ratio = p.device()->devicePixelRatioF();
        topLeft = (topLeft * ratio).toPoint() / ratio;
        p.drawImage(QRectF(topLeft, QSizeF(edge, edge)), icons[key]);
    }
};
enum Site { Atlas, Forma, Spectrum, Letter, Blank, Missing, Web, Answer };
struct Page {
    Site site;
    QString url, title, art, detail;
    QIcon siteIcon = {};
    QString domain() const {
        if (site == Answer)
            return QStringLiteral("DeepSeek");
        if (site != Web)
            return url.section('/', 0, 0);
        const QUrl u(url);
        return (u.scheme() == "http" ? "http://" : "") + u.authority(QUrl::FullyEncoded);
    }
    QString path() const { return site == Web ? QString() : url.mid(domain().size()); }
};

// The UI-only study has no network navigation, URL dispatch, file input or user profile. The only possible
// documents are these local studies, the empty page and the offline error view.
inline const QList<Page> pages = {
#ifndef SAIKO_PREVIEW
    {Atlas, "atlas.test/north", "Атлас", "Mist/Northstar/org.saiko.northstar/contents/media/Dark.jpg",
     "Полярный перевал"},
    {Forma, "forma.test/ice", "Вираж", "Mist/03-Blue.png", "Байкал"},
    {Spectrum, "spectra.test", "Спектр", "Nature/02-Orange.png", "Янтарь"},
    {Letter, "litera.test", "Литера", "Still/01-Silver.png", "Гротеск"},
    {Forma, "forma.test/ripple", "Рябь", "Mist/02-Turquoise.png", "Байкал"},
    {Forma, "forma.test/glow", "Послесвечение", "Mist/01-Orange.png", "Рассвет"},
    {Forma, "forma.test/silence", "Тишина", "Mist/04-Monochrome.png", "Зима"},
#endif
};
inline const Page blank{Blank, "", "Новая вкладка", "", ""};
#ifdef SAIKO_PREVIEW
inline const QList<int> series{};
#else
inline const QList<int> series{1, 4, 5, 6};
#endif
inline Page resolve(QString input) {
    input = input.trimmed();
    input.remove(QRegularExpression("^https?://", QRegularExpression::CaseInsensitiveOption));
    if (input.endsWith('/'))
        input.chop(1);
    if (input.isEmpty())
        return blank;
    for (const auto &p : pages)
        if (p.url.compare(input, Qt::CaseInsensitive) == 0 || p.domain() == input.toLower() ||
            p.title.compare(input, Qt::CaseInsensitive) == 0)
            return p;
    return {Missing, input.left(512), "Нет страницы", "", ""};
}

struct Tab {
    int id;
    QList<Page> history;
    int pos = 0;
    // Keep at most eight small marks in this tab, including while it is closed.
    QList<QPair<QString, QIcon>> recentIcons = {};
    const Page &page() const { return history.at(pos); }
    bool canGo(int d) const { return pos + d >= 0 && pos + d < history.size(); }
    void visit(const Page &p) {
        if (p.site == page().site && p.url == page().url)
            return;
        history.resize(pos + 1);
        history.append(p);
        ++pos;
    }
};
struct Session {
    QList<Tab> tabs;
    struct Closed {
        Tab tab;
        int row;
    };
    QList<Closed> closed;
    int next = 1, selected = 0;
    Session() {
#ifdef SAIKO_PREVIEW
        open();
#else
        for (int i = 0; i < 4; i++)
            open(pages[i]);
        selected = 1;
        tabs[1].history.prepend(pages[4]);
        tabs[1].pos = 1;
#endif
    }
    Tab &current() { return tabs[selected]; }
    int index(int id) const {
        for (int i = 0; i < tabs.size(); ++i)
            if (tabs[i].id == id)
                return i;
        return -1;
    }
    void open(Page p = blank) {
        selected = tabs.size();
        tabs.append(Tab{next++, {p}});
    }
    void remove(int id) {
        int row = index(id);
        if (row < 0)
            return;
        auto old = current().id;
        closed.prepend({tabs.takeAt(row), row});
        if (closed.size() > 16)
            closed.removeLast();
        if (tabs.isEmpty())
            open();
        else
            selected = (old == id ? qMin(row, int(tabs.size() - 1)) : index(old));
    }
    void restore() {
        if (closed.isEmpty())
            return;
        const auto item = closed.takeFirst();
        selected = qMin(item.row, int(tabs.size()));
        tabs.insert(selected, item.tab);
    }
};
