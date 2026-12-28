#include <QApplication>
#include <QFile>
#include <QFontInfo>
#include <QGenericPlugin>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPaintEngine>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QWidget>
#include <cstdlib>

struct Engine : QPaintEngine {
    QJsonArray rows;
    Engine()
        : QPaintEngine(QPaintEngine::AllFeatures) { }
    bool begin(QPaintDevice*) override { return true; }
    bool end() override { return true; }
    Type type() const override { return QPaintEngine::User; }
    void updateState(const QPaintEngineState&) override { }
    void drawPixmap(const QRectF&, const QPixmap&, const QRectF&) override { }
    // Ignore all non-text paths. Qt's default path and polygon fallbacks call each other.
    void drawPath(const QPainterPath&) override { }
    void drawPolygon(const QPointF*, int, PolygonDrawMode) override { }
    void drawPolygon(const QPoint*, int, PolygonDrawMode) override { }
    void drawTextItem(const QPointF& pt, const QTextItem& t) override {
        if (t.text().trimmed().isEmpty())
            return;
        auto r = state->transform().mapRect(
            QRectF(pt.x(), pt.y() - t.ascent(), t.width(), t.ascent() + t.descent()));
        QFontInfo fi(t.font());
        QRectF clip(QPointF(), QSizeF(paintDevice()->width(), paintDevice()->height()));
        if (!systemClip().isEmpty())
            clip = clip.intersected(systemClip().boundingRect());
        if (painter()->hasClipping())
            clip = clip.intersected(state->transform().mapRect(painter()->clipBoundingRect()));
        rows.append(QJsonArray { t.text(), r.x(), r.y(), r.width(), r.height(), fi.family(), fi.pointSize(),
            clip.x(), clip.y(), clip.width(), clip.height() });
    }
};

struct Surface : QPaintDevice {
    QWidget* target;
    explicit Surface(QWidget* w)
        : target(w) { }
    mutable Engine engine;
    QPaintEngine* paintEngine() const override { return &engine; }
    int metric(PaintDeviceMetric which) const override {
        switch (which) {
        case PdmWidth:
            return target->width();
        case PdmHeight:
            return target->height();
        case PdmDpiX:
        case PdmDpiY:
        case PdmPhysicalDpiX:
        case PdmPhysicalDpiY:
            return target->logicalDpiX();
        case PdmDepth:
            return 32;
        case PdmDevicePixelRatio:
            return 1;
        case PdmDevicePixelRatioScaled:
            return 65536;
        default:
            return 0;
        }
    }
};

static void inspect(QWidget* w) {
    auto f = w->font();
    QFontInfo fi(f);
    QTextLayout layout("Документы", f);
    layout.beginLayout();
    layout.createLine();
    layout.endLayout();
    QJsonArray families, controls;
    for (const auto& glyphs : layout.glyphRuns())
        families.append(glyphs.rawFont().familyName());
    for (auto* child : w->findChildren<QWidget*>()) {
        if (!child->isVisible())
            continue;
        QString label;
        int icon = 0;
        if (auto* b = qobject_cast<QAbstractButton*>(child)) {
            auto* tool = qobject_cast<QToolButton*>(b);
            if (tool && tool->toolButtonStyle() == Qt::ToolButtonIconOnly)
                continue;
            label = b->text();
            label.remove('&');
            if (!b->icon().isNull())
                icon = b->iconSize().width() + 4;
        } else if (auto* l = qobject_cast<QLabel*>(child))
            label = l->text().remove('&');
        else if (auto* edit = qobject_cast<QLineEdit*>(child))
            label = edit->text();
        else
            continue;
        if (label.isEmpty())
            continue;
        auto pt = child->mapTo(w, QPoint());
        auto m = child->fontMetrics();
        controls.append(QJsonArray { child->metaObject()->className(), label, pt.x(), pt.y(), child->width(),
            child->height(), m.horizontalAdvance(label) + icon, m.height(), QFontInfo(child->font()).family(),
            child->font().pointSizeF() });
    }
    auto shot = w->grab();
    if (!shot.save("sample.png"))
        std::_Exit(3);
    Surface s(w);
    w->render(&s);
    QJsonObject data { { "class", w->metaObject()->className() }, { "style", w->style()->objectName() },
        { "dpr", w->devicePixelRatioF() }, { "family", fi.family() }, { "pt", f.pointSizeF() },
        { "cyrillic", families }, { "width", w->width() }, { "height", w->height() },
        { "pixels", QJsonArray { shot.width(), shot.height() } }, { "controls", controls },
        { "rows", s.engine.rows } };
    QFile file("probe.json");
    if (!file.open(QIODevice::WriteOnly))
        std::_Exit(4);
    file.write(QJsonDocument(data).toJson());
    file.close();
    std::_Exit(0);
}

class Capture final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "capture.json")
public:
    QObject* create(const QString&, const QString&) override {
        QTimer::singleShot(400, this, [] {
            for (auto* w : QApplication::topLevelWidgets()) {
                if (!w->isVisible()
                    || !(w->inherits("KMainWindow") || w->inherits("KDEPlatformFileDialog")
                        || w->inherits("FileDialog")))
                    continue;
                w->resize(896, 560);
                QTimer::singleShot(850, w, [w] { inspect(w); });
                return;
            }
        });
        QTimer::singleShot(4500, this, [] { std::_Exit(5); });
        return new QObject(this);
    }
};
#include "capture.moc"
