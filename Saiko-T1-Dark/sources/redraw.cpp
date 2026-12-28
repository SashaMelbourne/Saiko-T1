// Convert the local KDE vector sources into single-ink, rounded Saiko T1 masks.
// Supersampling before tracing accounts for SVG transforms, use, clips and holes.
#include <librsvg/rsvg.h>
#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointF>
#include <QLineF>
#include <cmath>
#include <iostream>
#include <algorithm>
#include <vector>
#include <memory>

using std::vector;
using Curve = vector<QPointF>;
constexpr int N=384;
constexpr int step[]={1,N,-1,-N};

static QImage render(const QString &path) {
    QFile f(path);
    if(!f.open(QFile::ReadOnly))qFatal("Missing source %s",qPrintable(path));
    const auto data=f.readAll();
    GError *err=nullptr;
    auto h=std::unique_ptr<RsvgHandle,decltype(&g_object_unref)>(
        rsvg_handle_new_from_data((guint8*)data.data(),data.size(),&err),g_object_unref);
    if(!h)qFatal("Invalid source %s",qPrintable(path));
    QImage im(N,N,QImage::Format_ARGB32_Premultiplied);
    im.fill(0);
    auto surface=cairo_image_surface_create_for_data(im.bits(),CAIRO_FORMAT_ARGB32,N,N,im.bytesPerLine());
    auto cr=cairo_create(surface);
    RsvgRectangle bounds{12,12,N-24,N-24};
    if(!rsvg_handle_render_document(h.get(),cr,&bounds,&err))qFatal("Error rendering %s",qPrintable(path));
    cairo_destroy(cr);cairo_surface_destroy(surface);
    return im;
}

// Ramer-Douglas-Peucker. Close the ring at a contour vertex, not halfway along an edge.
static void simplify(const Curve &loop,int lo,int hi,Curve &out) {
    const auto a=loop[lo],v=loop[hi]-a;
    const double len=std::max(.000001,QPointF::dotProduct(v,v));
    double maxErr=.077*.077;
    int pivot=0;
    for(int i=lo+1;i<hi;i++){
        const auto d=loop[i]-a;
        auto p=d-v*std::clamp(QPointF::dotProduct(d,v)/len,0.,1.);
        const auto err=QPointF::dotProduct(p,p);
        if(err>maxErr){maxErr=err;pivot=i;}
    }
    if(!pivot){out.push_back(a);return;}
    simplify(loop,lo,pivot,out);
    simplify(loop,pivot,hi,out);
}
static QString coord(double x) {
    return QString::number(std::round(x*100)/100,'g',6);
}
static QString pairOf(QPointF a) {
    return coord(a.x())+' '+coord(a.y());
}
static QString corners(Curve &loop,double radius) {
    Curve p;
    simplify(loop,0,int(loop.size())-1,p);
    int n=p.size();
    if(n<3)return {};
    QString d;
    for(int k=0;k<n;k++){
        auto point=p[k];
        auto tangent=[&](QPointF end){
            auto length=QLineF(point,end).length();
            return point+(end-point)*std::min(.48,radius/length);
        };
        auto a=tangent(p[(k+n-1)%n]),b=tangent(p[(k+1)%n]);
        d+=(k?'L':'M')+pairOf(a)+'Q'+pairOf(point)+' '+pairOf(b);
    }
    return d+'Z';
}
static QString trace(const QImage &im,const QString &name, bool background=false) {
    const auto src=reinterpret_cast<const QRgb*>(im.constBits());
    int l=N,t=N,r=0,b=0,maxAlpha=0,ink=0,light=0,dark=0;
    for(int i=0;i<N*N;i++){
        const int a=qAlpha(src[i]);
        maxAlpha=std::max(a,maxAlpha);
        if(a>160){if(qGray(src[i])>.84*a)light++;else dark++;}
    }
    vector<unsigned char> original(N*N),mask(N*N),edges(N*N);
    const int cutoff=std::max(1,int(maxAlpha*.72));
    int semitransparent=0;
    for(int i=0;i<N*N;i++){
        const int a=qAlpha(src[i]);
        if(a<maxAlpha*.19 || !a)continue;
        if(light>80 && dark>300 && qGray(src[i])>.84*a)continue;
        l=std::min(i%N,l);r=std::max(i%N,r);
        t=std::min(i/N,t);b=std::max(i/N,b);
        if(a<cutoff){
            semitransparent++;
            if(!background)continue;
        }
        original[i]=1;ink++;
    }
    if(background&&semitransparent<1800)return {};
    if(!ink)qFatal("Empty %s",qPrintable(name));
    const double w=r-l+1,h=b-t+1,size=std::max(w,h);
    double unit=19.75/size,coverage=ink/(size*size);
    // Expand thin 1 px stems, leaving more negative space in dense symbols.
    double weight=background?.02:std::clamp(.24-(coverage-.24)*.54,.02,.25);
    int grow=std::min(5,int(std::round(weight/unit)));
    vector<int> offsets;
    for(int y=-grow;y<=grow;y++)for(int x=-grow;x<=grow;x++)
        if(x*x+y*y<=grow*grow)offsets.push_back(y*N+x);
    for(int y=t-grow;y<=b+grow;y++)for(int x=l-grow;x<=r+grow;x++){
        int i=y*N+x;
        for(auto delta:offsets)if(original[i+delta]){mask[i]=1;break;}
    }
    for(int i=N+1;i<N*N-N-1;i++)if(mask[i]){
        if(!mask[i-N])edges[i]|=1;
        if(!mask[i+1])edges[i+1]|=2;
        if(!mask[i+N])edges[i+N+1]|=4;
        if(!mask[i-1])edges[i+N]|=8;
    }
    QString path;
    for(int i=0;i<N*N;i++)while(edges[i]){
        int j=i,d=__builtin_ctz(unsigned(edges[i]));
        Curve loop;
        do{
            loop.push_back({12+(j%N-l-w*.5)*unit,12+(j/N-t-h*.5)*unit});
            edges[j]&=~(1<<d);
            j+=step[d];
            if(j==i)break;
            if(!edges[j])qFatal("Open contour %s",qPrintable(name));
            for(auto turn:{1,0,3})if(edges[j]&(1<<((d+turn)%4))){d=(d+turn)%4;break;}
        }while(true);
        if(loop.size()*unit<1.1)continue;
        loop.push_back(loop.front());
        path+=corners(loop,coverage<.46?.66:.43);
    }
    if(path.isEmpty())qFatal("Empty mask %s",qPrintable(name));
    return path;
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    if(argc!=3)return 1;
    QFile f(argv[1]);
    if(!f.open(QFile::ReadOnly))return 2;
    auto jobs=QJsonDocument::fromJson(f.readAll()).object();
    QJsonObject out;
    QDir base(argv[2]);
    for(auto key:jobs.keys())if(key.endsWith(".svg")){
        auto im=render(base.filePath(key));
        out.insert(key,trace(im,key));
        const auto secondary=trace(im,key,true);
        if(!secondary.isEmpty())out.insert(key+"#underlay",secondary);
    }
    std::cout<<QJsonDocument(out).toJson(QJsonDocument::Compact).toStdString()<<'\n';
}
