#pragma once
#include "material.h"
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <stdexcept>

namespace saikot1 {
inline QImage gameSource(const QString &path) {
    QImageReader reader(path);
    QImage best;
    const int frames=std::clamp(reader.imageCount(),1,64);
    for(int i=0;i<frames;i++) {
        if(i && !reader.jumpToImage(i))continue;
        const QSize size=reader.size();
        if(size.width()<=best.width() || size.width()>2048 || size.height()>2048)continue;
        QImage image=reader.read();
        if(!image.isNull())best=image;
    }
    if(best.isNull())throw std::runtime_error("No readable game icon");
    return best.convertToFormat(QImage::Format_ARGB32);
}

// A square picture needs a saikot1 edge. A free-standing mark already
// has one. Measure inside the alpha bounds so transparent padding is harmless.
inline QImage gameCast(QImage src) {
    int w=src.width(),h=src.height(),l=w,t=h,r=-1,b=-1;
    int count=0,maxLight=0;
    QSet<QRgb> shades;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        QRgb c=src.pixel(x,y);
        if(qAlpha(c)<144)continue;
        l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
        count++;maxLight=std::max(maxLight,qGray(c));
        if(shades.size()<160)shades.insert(c);
    }
    if(count<4 || l>=r || t>=b)throw std::runtime_error("Empty game icon");
    const QRect bounds(l,t,r-l+1,b-t+1);
    const double coverage=double(count)/(bounds.width()*bounds.height());
    const bool tile=coverage>.89 && std::abs(bounds.width()-bounds.height())<.12*std::max(w,h);
    const bool pixels=shades.size()<=128 && std::max(w,h)<=64;
    const double scale=N*(tile?.876:.904)/std::max(bounds.width(),bounds.height());
    QRectF target(0,0,bounds.width()*scale,bounds.height()*scale);
    target.moveCenter(QPointF(N*.5,N*.493));
    QImage face(N,N,QImage::Format_ARGB32_Premultiplied);
    face.fill(Qt::transparent);
    QPainter p(&face);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform,!pixels);
    if(tile) {
        QPainterPath edge;
        double radius=.22*std::min(target.width(),target.height());
        edge.addRoundedRect(target,radius,radius);
        p.setClipPath(edge);
    }
    // Expand only exceptionally dark art. Keep normal brand colours intact.
    if(maxLight>0 && maxLight<112) {
        const double gain=std::min(3.,164./maxLight);
        for(int y=0;y<h;y++){
            auto row=reinterpret_cast<QRgb*>(src.scanLine(y));
            for(int x=0;x<w;x++){
                QRgb c=row[x];
                row[x]=qRgba(pixel(qRed(c)*gain),pixel(qGreen(c)*gain),pixel(qBlue(c)*gain),qAlpha(c));
            }
        }
    }
    p.drawImage(target,src,bounds);
    p.end();
    QImage out(N,N,QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    cast(out,face,true,tile?.68f:.53f);
    return out;
}
}
