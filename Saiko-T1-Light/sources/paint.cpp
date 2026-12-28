// Soft relief for the native icon family. Each layer is a vector silhouette
// in a 128-unit viewport. Light and occlusion are computed before downsampling.
#include <QGuiApplication>
#include <QFile>
#include <QDir>
#include <QPainter>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSvgRenderer>
#include <cmath>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <iostream>

#include "grid.h"

static void cast(QImage &out,const QJsonObject& o,bool base) {
    int size=out.width();
    const float s=size/128.f;
    float bevel=o["b"].toDouble(2.4)*s, lift=o["z"].toDouble(1.7)*s;
    const bool recess=bevel<0;
    bevel=std::max(.08f,std::abs(bevel));
    auto fragment=o["svg"].toString();
    QSvgRenderer renderer(("<svg width='128' height='128' viewBox='0 0 128 128' xmlns='http://www.w3.org/2000/svg'>"+fragment+"</svg>").toUtf8());
    if(!renderer.isValid()) throw std::runtime_error(fragment.toStdString());
    QImage mask(size,size,QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    QPainter paint(&mask);
    paint.setRenderHint(QPainter::Antialiasing);
    renderer.render(&paint);
    paint.end();
    int x0=size,x1=-1,y0=size,y1=-1;
    for(int y=0;y<size;y++) {
        const auto row = (const QRgb*)mask.constScanLine(y);
        for(int x=0;x<size;x++)if(qAlpha(row[x])){
            x0=std::min(x0,x); x1=std::max(x1,x);
            y0=std::min(y0,y); y1=std::max(y1,y);
        }
    }
    if(x1<x0)throw std::runtime_error("Empty geometry: "+fragment.toStdString());
    float shade=lift>0 ? unit(o["shadow"].toDouble(base?.24:.40)) : 0;
    int pad=std::max(5,int(5*lift)+5);
    int w=x1-x0+1+2*pad,h=y1-y0+1+2*pad;
    int start=x0-pad,top=y0-pad;
    Grid coverage(w*h),d(w*h);
    for(int y=y0;y<=y1;y++){
        const auto row=(const QRgb*)mask.constScanLine(y);
        for(int x=x0;x<=x1;x++) {
            int k=x-start+(y-top)*w;
            float a=qAlpha(row[x])/255.f;
            coverage[k]=a;
            d[k]=a>.999f ? 10000.f:a;
        }
    }
    // Subpixel chamfer distance. A small Gaussian smooths quantized normals.
    for(int k=w+1;k<w*h-w-1;k++)if(d[k]>1)
        d[k]=std::min({d[k],1+d[k-1],1+d[k-w],1.414214f+d[k-w-1],1.414214f+d[k-w+1]});
    for(int k=w*h-w-2;k>w;k--)if(d[k]>1)
        d[k]=std::min({d[k],1+d[k+1],1+d[k+w],1.414214f+d[k+w+1],1.414214f+d[k+w-1]});
    for(float &v:d) {
        float a=1-unit(v/bevel);
        v=bevel*(1-a*a)*.5f;
    }
    blur(d,w,h,std::max(1,int(s*.34)),2);
    Grid castShadow=coverage;
    if(shade) blur(castShadow,w,h,std::max(1,int(lift*.91f)));
    const QColor a("#"+o["a"].toString()), b("#"+o["c"].toString());
    if(!a.isValid()||!b.isValid())throw std::runtime_error("Unknown material: "+o["a"].toString().toStdString());
    int delta=int(lift*.22f)+w*int(lift*.91f);
    float power=o["power"].toDouble(1);
    for(int y=std::max(0,top);y<=std::min(size-1,y1+pad);y++){
        auto row=(QRgb*)out.scanLine(y);
        for(int x=std::max(0,start);x<=std::min(size-1,x1+pad);x++){
            const int k=x-start+(y-top)*w;
            const float m=coverage[k];
            const float shadow=shade && k>=delta ? shade*castShadow[k-delta]:0;
            if(m<=0 && shadow<.002)continue;
            QRgb below=row[x];
            const float oldA=qAlpha(below)/255.f;
            const float back=(1-m)*(1-shadow);
            float r=back*qRed(below),g=back*qGreen(below),bl=back*qBlue(below);
            float alpha=oldA*back+m+(1-m)*shadow;
            if(m>0){
                const float u=float(x-x0)/std::max(1,x1-x0);
                const float v=float(y-y0)/std::max(1,y1-y0);
                const float grad=unit(.34f*u+.66f*v);
                const float dx=.5f*(d[k+1]-d[k-1]),dy=.5f*(d[k+w]-d[k-w]);
                const float nl=std::sqrt(1+dx*dx+dy*dy);
                float diff=((.79f+(recess?-1:1)*(.33f*dx+.52f*dy))/nl-.79f);
                float shine=std::pow(unit((.954f+(recess?-1:1)*(.168f*dx+.248f*dy))/nl),32.f);
                const float dome=std::exp(-((u-.17f)*(u-.17f)*6+(v-.06f)*(v-.06f)*11));
                const float edge=unit(1-2*d[k]/bevel);
                const float value=(diff*.56f+.065f*dome-.065f*edge)*power;
                const float white=(.14f*shine+.038f*dome+.10f*std::max(0.f,diff))*power;
                auto channel=[&](int from,int to){
                    float t=(from+(to-from)*grad)*(1+value);
                    return m*std::clamp(t+(255-t)*white,0.f,255.f);
                };
                r+=channel(a.red(),b.red());g+=channel(a.green(),b.green());bl+=channel(a.blue(),b.blue());
            }
            row[x]=qRgba(pixel(r),pixel(g),pixel(bl),pixel(alpha*255));
        }
    }
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    if(argc!=3 && argc!=4)return 1;
    const int side=argc==4?QString::fromLocal8Bit(argv[3]).toInt():768;
    if(side<128 || side>4096)return 1;
    QFile input(argv[1]);
    if(!input.open(QFile::ReadOnly))return 2;
    auto scene=QJsonDocument::fromJson(input.readAll()).object();
    if(scene.isEmpty())return 3;
    QDir dir(argv[2]);dir.mkpath(".");
    for(auto it=scene.constBegin();it!=scene.constEnd();it++){
        QImage canvas(side,side,QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        bool base=true;
        for(auto layer:it.value().toArray()){
            cast(canvas,layer.toObject(),base); base=false;
        }
        if(!canvas.save(dir.filePath(it.key()+".png")))return 4;
    }
    std::cout << scene.size() << " relief models rendered\n";
}
