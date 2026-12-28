#include <QApplication>
#include <QMenu>
#include <QAction>
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QQuickItem>
#include <QTimer>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QSaveFile>
#include <QDir>

class MenuProbe final : public QGenericPlugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QGenericPluginFactoryInterface" FILE "menuprobe.json")
    static QJsonArray box(QRectF r) {return {r.x(),r.y(),r.width(),r.height()};}
    static void visit(QQuickItem *q,QJsonArray &items,int parent) {
        if(!q->isVisible()||q->opacity()<.02)return;
        QJsonObject rec{{"class",q->metaObject()->className()},{"parent",parent},
            {"clip",q->clip()},{"bounds",box(q->mapRectToScene(q->boundingRect()))},
            {"implicit",QJsonArray{q->implicitWidth(),q->implicitHeight()}}};
        if(q->metaObject()->indexOfProperty("font")!=-1) {
            const QFont font=q->property("font").value<QFont>();
            const QFontInfo info(font);
            const QFontMetricsF m(font);
            const auto text=q->property("text").toString();
            rec["family"]=info.family(); rec["requested"]=font.family();
            rec["points"]=font.pointSizeF(); rec["pixels"]=info.pixelSize();
            rec["advance"]=m.horizontalAdvance(text); rec["lineheight"]=m.height();
        }
        for(const auto key: {"text","placeholderText","truncated","elide","contentWidth","contentHeight","lineCount","maximumLineCount","wrapMode","display","leftPadding","rightPadding","enabled"}) {
            if(q->metaObject()->indexOfProperty(key)!=-1)
                rec[key]=QJsonValue::fromVariant(q->property(key));
        }
        const int row=items.size(); items.append(rec);
        for(auto *child:q->childItems())visit(child,items,row);
    }
    static void inspect() {
        QFile ask("/film/ask");
        if(!ask.open(QIODevice::ReadOnly))return;
        QByteArray key=ask.readAll().trimmed();ask.close();ask.remove();
        if(key.isEmpty()||key.contains('/')||key.contains('.'))return;
        QJsonArray list;
        for(auto *w:QGuiApplication::allWindows()) {
            auto *qw=qobject_cast<QQuickWindow*>(w);
            if(!qw||!qw->isVisible()||qw->height()<53||qw->width()>1400)continue;
            QJsonArray items; visit(qw->contentItem(),items,-1);
            list.append(QJsonObject{{"geometry",box(qw->geometry())},{"dpr",qw->devicePixelRatio()},{"items",items}});
        }
        for(auto *widget:QApplication::topLevelWidgets()) {
            auto *menu=qobject_cast<QMenu*>(widget);
            if(!menu||!menu->isVisible())continue;
            QJsonArray actions;
            for(auto *a:menu->actions())if(a->isVisible()&&!a->isSeparator()){
                auto f=a->font().resolve(menu->font());
                auto text=a->text().remove('&');
                actions.append(QJsonObject{{"class","WidgetMenuAction"},{"bounds",box(menu->actionGeometry(a))},
                    {"text",text},{"points",f.pointSizeF()},{"family",QFontInfo(f).family()},
                    {"lineheight",QFontMetricsF(f).height()},{"advance",QFontMetricsF(f).horizontalAdvance(text)}});
            }
            list.append(QJsonObject{{"geometry",box(menu->geometry())},{"dpr",menu->devicePixelRatioF()},{"items",actions}});
        }
        auto f=QGuiApplication::font();
        QJsonObject data{{"font",QFontInfo(f).family()},{"points",f.pointSizeF()},{"windows",list}};
        QSaveFile out("/film/measured/"+key+".json");
        if(out.open(QIODevice::WriteOnly)) {out.write(QJsonDocument(data).toJson(QJsonDocument::Compact));out.commit();}
    }
public:
    QObject *create(const QString &,const QString &) override {
        if(qgetenv("XDG_RUNTIME_DIR")!="/studio/fonts-menu-unique" || qgetenv("WAYLAND_DISPLAY")!="private-film"
                || qgetenv("HOME")!="/studio/home" || qgetenv("MENU_PROBE")!="test-only")return nullptr;
        QTimer *timer=new QTimer;
        connect(timer,&QTimer::timeout,timer,inspect);
        timer->start(18);
        return timer;
    }
};
#include "menuprobe.moc"
