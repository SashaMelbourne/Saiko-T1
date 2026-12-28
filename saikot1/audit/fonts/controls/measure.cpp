#include <QDir>
#include <QEventLoop>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextLayout>
#include <QTimer>
#include <cstdio>

static QQuickItem *descendant(QQuickItem *item, const char *property, const QString &value)
{
    if (!item || !item->isVisible())
        return nullptr;
    if (item->property(property).toString() == value)
        return item;
    for (QQuickItem *child : item->childItems())
        if (auto *match = descendant(child, property, value))
            return match;
    return nullptr;
}

static QQuickItem *part(QQuickItem *item, const char *name)
{
    return qobject_cast<QQuickItem *>(item->property(name).value<QObject *>());
}

static void measure(QQuickItem *control, const QString &family, int pt, bool adaptive)
{
    const QString key = control->objectName();
    const char *label = key == "combo" ? "displayText" : key == "prompt" ? "placeholderText" : "text";
    const QString text = control->property(label).toString();
    auto *node = (key == "field") ? control :
        descendant(key == "prompt" ? control : part(control,"contentItem"), "text", text);
    if (!node || text.isEmpty())
        qFatal("Missing label in %s", qPrintable(key));
    const auto font = node->property("font").value<QFont>();
    const QFontInfo actual(font);
    QTextLayout layout(text, font);
    layout.beginLayout();
    layout.createLine().setLineWidth(10000);
    layout.endLayout();
    QStringList families;
    for (const auto &run : layout.glyphRuns()) {
        families << run.rawFont().familyName();
        if (run.glyphIndexes().contains(0))
            qFatal("Missing glyph in %s", qPrintable(key));
    }
    families.removeDuplicates();

    // TextInput reports its natural contentWidth even when scrolled. A
    // Label can instead be shortened by Qt Quick or wrap to the next line.
    const auto left = node->property("leftPadding").toReal();
    const auto right = node->property("rightPadding").toReal();
    const auto available = node->width() - left - right;
    const auto line = node->property("lineCount").toInt();
    const auto truncated = node->property("truncated").toBool();
    const auto natural = QFontMetricsF(font).horizontalAdvance(text);
    const auto contentWidth = node->property("contentWidth").toReal();
    const auto contentHeight = node->property("contentHeight").toReal();
    const auto origin = node->mapToItem(control, {0, 0});
    const auto baseline = origin.y() + node->baselineOffset();
    const auto tight = QFontMetricsF(font).tightBoundingRect(text);
    const auto topGap = baseline + tight.top();
    const auto bottomGap = control->height() - baseline - tight.bottom();
    qreal firstOffset = 0;
    if (key == "field" || key == "combo") {
        QRectF first;
        if (!QMetaObject::invokeMethod(node, "positionToRectangle",Q_RETURN_ARG(QRectF,first),Q_ARG(int,0)))
            qFatal("TextInput measurement unavailable");
        firstOffset = first.x();
    }
    const auto textBox = QRectF(origin.x()+left, origin.y(), available, node->height());
    auto *indicator = key == "play" ? descendant(control, "source", "audio-volume-high-symbolic") :
                                      part(control,"indicator");
    if (QStringList{"play","combo","stereo","mono","switch","check"}.contains(key) && !indicator)
        qFatal("Indicator absent in %s", qPrintable(key));
    qreal iconGap = -1;
    if (indicator && !indicator->isVisible())
        qFatal("Unexpected invisible indicator");
    if (indicator) {
        const auto bounds = indicator->mapRectToItem(control, indicator->boundingRect());
        iconGap = qMax(bounds.left()-textBox.right(), textBox.left()-bounds.right());
    }
    QJsonObject row{
        {"key",key},{"family",family},{"points",pt},{"actual",actual.family()},
        {"requestedPt",font.pointSizeF()},{"adaptive",adaptive},{"firstOffset",firstOffset},
        {"x",control->x()},{"y",control->y()},
        {"actualPt",actual.pointSizeF()},{"pixels",actual.pixelSize()},{"runs",families.join(",")},
        {"width",control->width()},{"height",control->height()},
        {"implicitWidth",control->implicitWidth()},{"implicitHeight",control->implicitHeight()},
        {"available",available},{"advance",natural},{"contentWidth",contentWidth},
        {"textHeight",contentHeight},{"nodeHeight",node->height()},
        {"top",topGap},{"bottom",bottomGap},{"iconGap",iconGap},{"lines",line},{"truncated",truncated}
    };
    puts(QJsonDocument(row).toJson(QJsonDocument::Compact).constData());
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    if (argc != 4 || app.platformName() != "offscreen")
        return 2;
    if (QFontDatabase::addApplicationFont(QString::fromLocal8Bit(argv[1])) < 0)
        qFatal("Cannot register Inter in temporary profile");
    QDir output(QString::fromLocal8Bit(argv[2]));
    const auto factor = QString::fromLocal8Bit(argv[3]).toDouble();
    QQmlApplicationEngine engine(QUrl::fromLocalFile(QDir::current().filePath("sample.qml")));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (!window)
        return 3;
    const QStringList faces{"Inter","Noto Sans","Adwaita Sans","Cantarell","DejaVu Sans","Liberation Sans"};
    for (const QString &face : faces) {
        for (const int pt : {10,12,14}) {
            if (pt == 14 && face != "Inter" && face != "DejaVu Sans")
                continue;
            app.setFont(QFont(face, pt));
            window->setProperty("face",face);
            window->setProperty("points",pt);
            for (const bool adaptive : {false,true}) {
                window->setProperty("adaptive",adaptive);
                QEventLoop loop;
                QTimer::singleShot(90,&loop,&QEventLoop::quit);
                loop.exec();
                auto frame = window->grabWindow();
                if (frame.size() != QSize(qRound(window->width()*factor),qRound(372*factor)))
                    qFatal("Unexpected output scale");
                const auto file = face.toLower().replace(' ','-') + "-" + QString::number(pt)
                    + (adaptive ? "-auto.png" : ".png");
                if (!frame.save(output.filePath(file)))
                    qFatal("PNG write failed");
                for (const char *name : {"field","combo","prompt","play","save","stereo","mono","switch","check"}) {
                    auto *control = window->findChild<QQuickItem *>(QString::fromLatin1(name));
                    if (!control)
                        qFatal("Missing control %s",name);
                    measure(control,face,pt,adaptive);
                }
                if (!adaptive) {
                    QMetaObject::invokeMethod(window, "showItems");
                    QTimer::singleShot(((face == "Inter" && pt == 10) || (face == "DejaVu Sans" && pt == 14)) ? 800 : 300,&loop,&QEventLoop::quit);
                    loop.exec();
                    window->grabWindow().save(output.filePath("popup-" + file));
                    for (int i = 0; i < 2; ++i) {
                        QVariant item;
                        QMetaObject::invokeMethod(window, "item", Q_RETURN_ARG(QVariant,item),Q_ARG(QVariant,i));
                        auto *control = item.value<QQuickItem *>();
                        if (!control) qFatal("Missing delegate");
                        control->setObjectName("option" + QString::number(i));
                        measure(control,face,pt,false);
                    }
                    QMetaObject::invokeMethod(window,"closeItems");
                }
            }
        }
    }
}
