// Final contact shadows for use over a near-white window. Work on transparent
// pixels behind the artwork. Opaque brand colours survive the pass verbatim.
#include "grid.h"
#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QFileInfo>
#include <QSet>
#include <QTextStream>
#include <cmath>
#include <iostream>

static void illuminate(QImage &image, bool built, const QString &name){
    const int n=image.width();
    const float px=n/128.f;
    // These shared masters use the old cream material on paper or type.
    // Restrict correction to light, low-chroma pixels on the listed artwork.
    static const QSet<QString> ceramic={
        "kalgebra","gvim","io.github.Faugus.faugus-launcher","zen-browser","okular",
        "betterbird","remmina","brave-desktop","haruna","podman-desktop","gwenview",
        "io.github.benjamimgois.goverlay","kphotoalbum","blender","transmission"
    };
    const bool paper=!built && ceramic.contains(name);
    Grid mass(n*n);
    for(int y=0;y<n;y++){
        auto row=reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x=0;x<n;x++){
            QRgb &p=row[x];
            const float a=qAlpha(p)/255.f;
            if(paper && a>0 && qRed(p)>qBlue(p)){
                const int hi=std::max({qRed(p),qGreen(p),qBlue(p)});
                const int lo=std::min({qRed(p),qGreen(p),qBlue(p)});
                const float weight=unit((40.f-hi+lo)/16.f)*unit((lo-112.f)/48.f);
                const float neutral=.2126f*qRed(p)+.7152f*qGreen(p)+.0722f*qBlue(p);
                auto channel=[&](int c){return pixel(c+(neutral-c)*weight);};
                p=qRgba(channel(qRed(p)),channel(qGreen(p)),channel(qBlue(p)),qAlpha(p));
            }
            // Shared launchers already have a cast shadow. Only support the
            // near-white areas which could otherwise vanish on a white panel.
            const float white=unit((qGray(p)-213.f)/36.f);
            // A small pale silhouette needs more separation from a white
            // menu. Reduce the opacity as the icon gets larger.
            const float strength=built ? .18f+white*(.085f+.12f*unit((56-n)/36.f))
                                       : .11f*white;
            mass[y*n+x]=unit((a-.18f)/.74f)*strength;
        }
    }
    blur(mass,n,n,std::max(1,int(std::round(px*2.1f))),n<=48?2:3);
    const float offset=px*.95f;
    const int dy=int(offset);
    for(int y=0;y<n;y++){
        auto row=reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x=0;x<n;x++){
            QRgb &p=row[x];
            if(qAlpha(p)==255)continue;
            const float a=qAlpha(p)/255.f;
            if(y<dy)continue;
            const int k=(y-dy)*n+x;
            const float ground=std::lerp(mass[k],y==dy?0.f:mass[k-n],offset-dy);
            const float shadow=(1-a)*ground;
            if(shadow<.002)continue;
            const float total=a+shadow;
            auto layer=[=](int c){return pixel((c*a+52*shadow)/total);};
            p=qRgba(layer(qRed(p)),layer(qGreen(p)),layer(qBlue(p)),pixel(total*255));
        }
    }
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    if(argc<3)return 1;
    const QDir root(argv[1]),renders(argv[2]);
    QStringList sizes;
    for(const auto &size:root.entryList({"*x*"},QDir::Dirs))
        if(QFileInfo::exists(root.filePath(size+"/places/folder.png")))sizes<<size;
    if(sizes.size()!=11)return 2;
    QSet<QString> dock={"org.kde.dolphin","cachyos","utilities-terminal","firefox","chatgpt",
                             "EpicGamesLauncher","fortnite","org.telegram.desktop"};
    for(int i=3;i<argc;i++)dock.insert(QString::fromUtf8(argv[i]));
    QStringList jobs;
    for(const auto &section:{"places","devices","categories","mimetypes","apps"}){
        QDir dir(root.filePath(QString("64x64/")+section));
        for(const auto &file:dir.entryList({"*.png"},QDir::Files|QDir::NoSymLinks)){
            if(!dock.contains(file.chopped(4)))jobs<<QString(section)+"/"+file;
        }
    }
    int errors=0,models=0;
    #pragma omp parallel for num_threads(6) schedule(dynamic) reduction(+:errors,models)
    for(int i=0;i<jobs.size();i++){
        const auto key=jobs.at(i),file=key.section('/',-1),name=file.chopped(4);
        QImage full,small;
        if(renders.exists(name+".small.png"))small.load(renders.filePath(name+".small.png"));
        if(renders.exists(file)){
            full.load(renders.filePath(file));
            if(full.isNull())qFatal("Missing master %s",qPrintable(key));
            models++;
        }else if(!key.startsWith("apps/"))qFatal("No light artwork for %s",qPrintable(key));
        for(const auto &folder:sizes){
            int s=folder.section('x',0,0).toInt();
            const auto path=root.filePath(folder+"/"+key);
            if(!QFileInfo::exists(path)||QFileInfo(path).isSymLink())qFatal("Invalid output %s",qPrintable(path));
            QImage frame;
            const auto &master=s<=32&&!small.isNull()?small:full;
            if(master.isNull())frame.load(path);
            else frame=master.scaled(s,s,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            if(!frame.hasAlphaChannel() || frame.size()!=QSize(s,s))qFatal("Invalid render %s",qPrintable(key));
            frame=frame.convertToFormat(QImage::Format_ARGB32);
            illuminate(frame,!master.isNull(),name);
            if(!frame.save(path,"PNG"))errors++;
        }
    }
    std::cout<<models<<" native models, "<<jobs.size()-models<<" shared launchers, "<<sizes.size()<<" sizes, "<<errors<<" errors\n";
    return errors?3:0;
}
