// Rebuild the app artwork one material at a time. SVG paint order determines
// the layering. Keep original gradients, strokes, clipping and negative space.
#include <librsvg/rsvg.h>
#include <QDomDocument>
#include <QFile>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>
#include <iostream>
#include <memory>
#include <cmath>
#include "game.h"

namespace {
using namespace saikot1;
using Svg=std::unique_ptr<RsvgHandle,decltype(&g_object_unref)>;
struct Model {
    QStringList layers;
    Svg svg{nullptr,g_object_unref};
    RsvgRectangle viewport{0,0,N,N};
    void tag(QDomElement e,int depth=0){
        auto name=e.tagName().section(':',-1);
        if(QStringList{"defs","style","metadata","title","desc","namedview","clipPath","mask","pattern","linearGradient","radialGradient","filter","symbol"}.contains(name))return;
        if(e.attribute("display")=="none" || e.attribute("style").contains("display:none"))return;
        static const QRegularExpression opacity("(?:^|;)\\s*opacity:\\s*([.0-9]+)");
        auto m=opacity.match(e.attribute("style"));
        float a=m.hasMatch()?m.captured(1).toFloat():e.attribute("opacity","1").toFloat();
        // Suppress the flat artwork's baked-in shadow and shine passes.
        if(a<=.215f) return;
        if(name=="svg" || (name=="g" && a>.985 && depth<6 && e.childNodes().length()<30)){
            for(auto c=e.firstChildElement();!c.isNull();c=c.nextSiblingElement())tag(c,depth+1);
            return;
        }
        auto id=e.attribute("id");
        if(id.isEmpty()){
            id="saikot1_layer_"+QString::number(layers.size());
            e.setAttribute("id",id);
        }
        layers.append("#"+id);
    }
    void finish(QDomDocument &doc,const QString &key){
        auto svg=doc.documentElement();
        if(key=="unreal-engine")svg.setAttribute("fill","#f6f5f2");
        if(key=="blender"){
            auto ring=doc.createElement("ellipse");
            ring.setAttribute("cx","83.5");ring.setAttribute("cy","70.7");
            ring.setAttribute("rx","27.5");ring.setAttribute("ry","24");
            ring.setAttribute("fill","#f8f6f0");
            svg.insertBefore(ring,svg.firstChildElement());
            ring.nextSiblingElement().setAttribute("fill","#247ab2");
        }
        if(key=="flatpak"){
            // The upstream file is a monochrome vertical lockup. Retain the
            // three faces of the cube alone, in the blue icon palette.
            auto groups=svg.elementsByTagName("g");
            for(int i=groups.count()-1;i>=0;i--){
                auto g=groups.at(i).toElement();
                if(g.attribute("aria-label")=="Flatpak")g.parentNode().removeChild(g);
            }
            auto faces=svg.elementsByTagName("path");
            QStringList colors={"#57a6ee","#b6e2fc","#316bb4"};
            if(faces.count()!=colors.size())throw std::runtime_error("Flatpak artwork changed");
            for(int i=0;i<faces.count();i++){
                auto face=faces.at(i).toElement();
                face.setAttribute("style",face.attribute("style").replace("#000000",colors[i]));
            }
        }
    }
    Model(const QString &path,const QString &key,const QJsonObject &meta){
        QFile f(path);
        if(!f.open(QFile::ReadOnly))throw std::runtime_error("Cannot open SVG");
        QDomDocument doc;
        if(!doc.setContent(f.readAll()))throw std::runtime_error("Invalid source XML");
        finish(doc,key);
        auto svgRoot=doc.documentElement();
        // Keep both sails, the hull and the water from the original mark.
        // Widen its hairlines before rasterisation on small launcher rows.
        if(key=="midjourney" && meta["compact"].toBool()){
            svgRoot.setAttribute("stroke","currentColor");
            svgRoot.setAttribute("stroke-width",".54");
            svgRoot.setAttribute("stroke-linejoin","round");
        }
        if(meta.contains("ink"))svgRoot.setAttribute("color",meta["ink"].toString());
        if(meta.contains("plate")){
            auto plate=doc.createElement("rect");
            for(const auto &attr:{"width","height"})plate.setAttribute(attr,"32");
            for(const auto &attr:{"x","y"})plate.setAttribute(attr,"-4");
            plate.setAttribute("rx","8");
            plate.setAttribute("fill",meta["plate"].toString());
            svgRoot.setAttribute("viewBox","-4 -4 32 32");
            svgRoot.insertBefore(plate,svgRoot.firstChild());
        }
        tag(doc.documentElement());
        // A mask shared across layers must be composited once, before casting.
        if(layers.size()>65 || (meta["dockSizes"].toBool() &&
                (!doc.elementsByTagName("mask").isEmpty() || !doc.elementsByTagName("clipPath").isEmpty())))
            layers={""};
        QByteArray xml=doc.toByteArray(-1);
        GError *err=nullptr;
        svg.reset(rsvg_handle_new_from_data((guint8*)xml.data(),xml.size(),&err));
        if(!svg)throw std::runtime_error(err->message);
    }
    QImage render(const QString &id={}){
        QImage canvas(N,N,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        auto surface=cairo_image_surface_create_for_data(canvas.bits(),CAIRO_FORMAT_ARGB32,N,N,canvas.bytesPerLine());
        auto ctx=cairo_create(surface);
        GError *error=nullptr;
        bool ok=rsvg_handle_render_layer(svg.get(),ctx,id.isEmpty()?nullptr:id.toUtf8().constData(),&viewport,&error);
        cairo_destroy(ctx);cairo_surface_destroy(surface);
        if(!ok)throw std::runtime_error(error->message);
        return canvas;
    }
};
void draw(const QString &name,const QJsonObject &meta,QDir sources,QDir output) {
    const auto path=sources.filePath(meta["artwork"].toString());
    if(name.startsWith("steam_icon_") && !path.endsWith(".svg")){
        if(!gameCast(gameSource(path)).save(output.filePath(name+".png")))
            throw std::runtime_error("Cannot save game icon");
        return;
    }
    if(name=="midjourney" && !meta["compact"].toBool() && !output.exists(name+".small.png")){
        auto small=meta;
        small.insert("compact",true);
        draw(name,small,sources,output);
    }
    Model model(path,name,meta);
    auto box=bounds(model.render(),135);
    if(box.isEmpty())throw std::runtime_error("No opaque shapes");
    float s=N*meta["size"].toDouble(.913)/std::max(box.width(),box.height());
    model.viewport={N*.5-s*(box.x()+box.width()*.5),N*.493-s*(box.y()+box.height()*.5),N*s,N*s};
    QImage canvas(N,N,QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);
    bool base=true;
    for(auto &id:model.layers){
        auto layer=model.render(id);
        if(bounds(layer,1).isEmpty())continue;
        cast(canvas,layer,base,meta["depth"].toDouble(1));
        base=false;
    }
    if(base||bounds(canvas,114).isEmpty())throw std::runtime_error("Empty drawing");
    if(!canvas.save(output.filePath(name+(meta["compact"].toBool()?".small.png":".png"))))throw std::runtime_error("Cannot save");
}
}
int main(int argc,char **argv){
    if(argc!=4)return 1;
    QFile json(argv[1]);
    if(!json.open(QFile::ReadOnly))return 2;
    auto jobs=QJsonDocument::fromJson(json.readAll()).object();
    auto names=jobs.keys();
    QDir sources(argv[2]),output(argv[3]);output.mkpath(".");
    int failures=0;
    #pragma omp parallel for num_threads(6) schedule(dynamic) reduction(+:failures)
    for(int i=0;i<names.size();i++){
        auto key=names.at(i);
        try{draw(key,jobs.value(key).toObject(),sources,output);}
        catch(const std::exception &e){
            #pragma omp critical
            std::cerr<<key.toStdString()<<": "<<e.what()<<"\n";
            ++failures;
        }
    }
    std::cout << names.size()-failures << " app icons rendered\n";
    return failures?1:0;
}
