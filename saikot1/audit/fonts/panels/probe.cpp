// Loaded only by the disposable KWin session created by run.sh.
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QQuickItem>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QDir>
#include <QTimer>

static QJsonObject typeface(const QFont &font) {
    QFontInfo actual(font);
    return {{"requested",font.family()}, {"family",actual.family()},
            {"pt",font.pointSizeF()}, {"px",actual.pixelSize()}, {"weight",actual.weight()}};
}

static QJsonArray measurements(const QFont &font) {
    QFontMetricsF metrics(font);
    QJsonArray widths;
    for (int d=0; d<10; d++) widths.append(metrics.horizontalAdvance(QString::number(d)));
    return widths;
}

// This experiment affects only the label inside the disposable Plasma instance.
static void clockSample(QQuickItem *item, const QString &sample, bool kerning) {
    if (!item->isVisible()) return;
    if (item->property("text").toString().size()==5
        && item->property("text").toString().at(2)==':'
        && item->property("font").canConvert<QFont>()) {
        auto font=item->property("font").value<QFont>();
        font.setKerning(kerning);
        item->setProperty("font",font);
        item->setProperty("text",sample);
    }
    for (auto *child : item->childItems()) clockSample(child,sample,kerning);
}

static void labels(QQuickItem *item, QJsonArray &output) {
    if (!item->isVisible() || item->opacity() < 0.1) return;
    if (item->metaObject()->indexOfProperty("contentWidth")>=0
        && item->metaObject()->indexOfProperty("text")>=0
        && !item->property("text").toString().isEmpty()
        && item->property("font").canConvert<QFont>()) {
        auto font=item->property("font").value<QFont>();
        auto text=item->property("text").toString();
        QRectF pos=item->mapRectToScene(item->boundingRect());
        QJsonObject entry=typeface(font);
        entry["text"]=text;
        entry["w"]=item->width(); entry["h"]=item->height();
        entry["x"]=pos.x(); entry["y"]=pos.y();
        entry["contentW"]=item->property("contentWidth").toDouble();
        entry["contentH"]=item->property("contentHeight").toDouble();
        entry["truncated"]=item->property("truncated").toBool();
        entry["digits"]=measurements(font);
        if (text.count(':')==1 && text.size()<=5) {
            double lo=1e6,hi=0;
            QFontMetricsF metrics(font);
            for (int t=0;t<1440;t++) {
                QString s=QStringLiteral("%1:%2").arg(t/60,2,10,QChar('0')).arg(t%60,2,10,QChar('0'));
                double width=metrics.horizontalAdvance(s);
                lo=qMin(lo,width); hi=qMax(hi,width);
            }
            entry["kerning"]=font.kerning(); entry["clockMin"]=lo; entry["clockMax"]=hi;
        }
        output.append(entry);
    }
    for (auto *child : item->childItems()) labels(child,output);
}

class FontProbe final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "fontprobe.json")
public:
    QObject *create(const QString &,const QString &) override {
        const QString dir=qEnvironmentVariable("XDG_RUNTIME_DIR");
        if (!dir.startsWith("/tmp/saikot1-fonts.") || qEnvironmentVariable("WAYLAND_DISPLAY")!="private-saikot1") return nullptr;
        QTimer *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[dir](){
            QFile sample(dir+"/sample");
            if (sample.open(QIODevice::ReadOnly)) {
                const auto row=sample.readAll().simplified().split(' ');
                sample.close();
                sample.remove();
                if (row.size()==2) for (auto *w : QGuiApplication::allWindows()) {
                    auto *win=qobject_cast<QQuickWindow*>(w);
                    if (win && win->isVisible() && win->inherits("PanelView"))
                        clockSample(win->contentItem(),QString::fromLatin1(row[0]),row[1]=="on");
                }
            }
            if (!QFile::remove(dir+"/measure")) return;
            QJsonArray panels;
            for (auto *w : QGuiApplication::allWindows()) {
                auto *win=qobject_cast<QQuickWindow*>(w);
                if (!win || !win->isVisible() || !win->inherits("PanelView")) continue;
                QJsonArray texts;
                labels(win->contentItem(),texts);
                panels.append(QJsonObject{{"x",win->x()},{"y",win->y()},{"w",win->width()},
                    {"h",win->height()},{"dpr",win->devicePixelRatio()},{"labels",texts}});
            }
            QSaveFile file(dir+"/fonts.json");
            if(file.open(QIODevice::WriteOnly)) {
                file.write(QJsonDocument(QJsonObject{{"system",typeface(QGuiApplication::font())},{"panels",panels}}).toJson());
                file.commit();
            }
        });
        timer->start(70);
        return new QObject(this);
    }
};
#include "probe.moc"
