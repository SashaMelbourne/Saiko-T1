// GTK discards stroke paint for symbolic icons. Expand each stroke to a closed
// path at export time, retaining group transforms, opacity and KDE colour roles.
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDirIterator>
#include <QFile>
#include <QPainterPathStroker>
#include <QRegularExpression>
#include <QSaveFile>
#include <private/qguisvg_p.h>

static QString coord(double value) {
    return QString::number(qRound64(value * 10000) / 10000., 'g', 8);
}

static QString outline(const QPainterPath &path) {
    QString text;
    auto point = [](const auto &p){ return coord(p.x) + " " + coord(p.y); };
    for (int i = 0; i < path.elementCount(); ++i) {
        const auto p = path.elementAt(i);
        if (p.isMoveTo()) {
            if (i) text += 'Z';
            text += 'M' + point(p);
        } else if (p.isLineTo()) {
            text += 'L' + point(p);
        } else if (p.isCurveTo()) {
            text += 'C' + point(p);
            text += ' ' + point(path.elementAt(++i));
            text += ' ' + point(path.elementAt(++i));
        }
    }
    return text + 'Z';
}

struct Pen { qreal width = 1.75; bool dashed = false; };

static QString convert(const QString &source) {
    // Only the four primitives emitted by design/outline.mjs are accepted here.
    static const QRegularExpression tag(R"(<(?:/g|g|circle|path|rect)\b[^>]*>)");
    static const QRegularExpression attr(R"rx(([\w-]+)="([^"]*)")rx");
    QList<Pen> pens = {{}};
    QString result;
    qsizetype start = 0;
    for (const auto &match : tag.globalMatch(source)) {
        const auto element = match.captured();
        if (element == "</g>") { pens.removeLast(); continue; }
        if (element.contains("stroke=\"none\"")) continue;
        QMap<QString, QString> values;
        for (const auto &a : attr.globalMatch(element)) values[a.captured(1)] = a.captured(2);
        auto n = [&](const char *name) { return values.value(name).toDouble(); };
        auto pen = pens.last();
        if (values.contains("stroke-width")) pen.width = n("stroke-width");
        if (values.contains("stroke-dasharray")) {
            if (values["stroke-dasharray"] != "2 2") qFatal("Unknown dash pattern");
            pen.dashed = true;
        }
        if (element.startsWith("<g")) { pens.append(pen); continue; }
        QPainterPath path;
        QString role;
        if (element.startsWith("<circle")) {
            path.addEllipse(QPointF(n("cx"), n("cy")), n("r"), n("r"));
        } else if (element.startsWith("<rect")) {
            path.addRoundedRect(QRectF(n("x"), n("y"), n("width"), n("height")), n("rx"), n("rx"));
        } else {
            auto parsed = QGuiSvg::parsePath(values["d"]);
            if (!parsed) qFatal("Invalid path: %s", qPrintable(element));
            path = *parsed;
            // Keep the two small accent marks addressable after expansion.
            if (values["d"] == "M9.5 10l2 2 3.5-4") role = " data-detail=\"connected\"";
            if (values["d"] == "M17 3v5M14.5 5.5h5") role = " data-detail=\"sun\"";
        }
        QPainterPathStroker stroker;
        stroker.setCapStyle(Qt::RoundCap);
        stroker.setJoinStyle(Qt::RoundJoin);
        stroker.setCurveThreshold(.03);
        stroker.setWidth(pen.width);
        if (pen.dashed) stroker.setDashPattern({2/pen.width, 2/pen.width});
        const auto filled = stroker.createStroke(path);
        if (filled.isEmpty()) qFatal("Empty stroke: %s", qPrintable(element));
        result += QStringView(source).mid(start, match.capturedStart() - start);
        result += "<path" + role + " fill=\"currentColor\" stroke=\"none\" fill-rule=\"nonzero\" d=\""
                + outline(filled) + "\"/>";
        start = match.capturedEnd();
    }
    return result + QStringView(source).mid(start);
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 2) qFatal("Pass the generated symbolic directory");
    QDirIterator entries(QString::fromLocal8Bit(argv[1]), {"*.svg"}, QDir::Files | QDir::NoSymLinks,
                        QDirIterator::Subdirectories);
    int count = 0;
    while (entries.hasNext()) {
        QFile input(entries.next());
        if (!input.open(QIODevice::ReadOnly)) qFatal("Cannot open SVG");
        const auto data = QString::fromUtf8(input.readAll());
        if (!data.contains("current-color-scheme") || data.contains("SaikoT1Original="))
            qFatal("Expected an unmodified Saiko T1 source");
        const auto output = convert(data);
        if (data == output) continue;
        QSaveFile file(input.fileName());
        // An upgrade may replace the previous generated file, never a user's edit.
        const auto original = QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256);
        const auto bytes = output.toUtf8() + "<!--SaikoT1Stroke=" + original.toHex() + "-->\n";
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            qFatal("Cannot save SVG");
        ++count;
    }
    qInfo("%d symbolic SVGs converted", count);
}
