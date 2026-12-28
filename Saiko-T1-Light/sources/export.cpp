#include <vips/vips8>
#include <filesystem>
#include <iostream>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QGuiApplication>
#include <QPainter>
#include <QSet>
#include <QSvgRenderer>
using vips::VImage;
namespace fs=std::filesystem;
using namespace std;
fs::path root="Saiko-T1-Dark";
const int sizes[]={16,22,24,32,36,40,44,48,50,56,60,64,72,80,96,128,160,192,256,512};
const QSet<int> standard={16,22,24,32,40,48,64,96,128,256,512};
static QJsonObject readJson(QString file){
    QFile f(file);
    if(!f.open(QFile::ReadOnly)) throw runtime_error(file.toStdString());
    auto data=QJsonDocument::fromJson(f.readAll());
    if(!data.isObject())throw runtime_error("invalid manifest");
    return data.object();
}
fs::path location(int s,string section){
    return root/(to_string(s)+"x"+to_string(s))/section;
}
VImage viewport(string name, const fs::path& path) {
    auto src=VImage::new_from_file(path.c_str());
    if(!src.has_alpha())throw runtime_error(path.string());
    // Exclude the faint exterior matte on the bag when sampling its coverage.
    if(name=="plasmadiscover"){
        auto alpha=src[3];
        auto a=(alpha*1.72-172).cast(VIPS_FORMAT_UCHAR);
        src=src.extract_band(0,VImage::option()->set("n",3)).bandjoin(a);
    }
    QImage pix=QImage(QString::fromStdString(path.string())).convertToFormat(QImage::Format_ARGB32);
    int l=pix.width(),r=0,t=pix.height(),b=0;
    for(int y=0;y<pix.height();++y){
        auto row=reinterpret_cast<const QRgb*>(pix.constScanLine(y));
        for(int x=0;x<pix.width();++x) if(qAlpha(row[x])>165){
            l=min(x,l);r=max(x,r);t=min(y,t);b=max(y,b);
        }
    }
    if(l>=r||t>=b)throw runtime_error(name);
    static const map<string,double> optical={
      {"discord",.873},{"kate",.90},{"wine",.95},{"brave-desktop",.95},
      {"Alacritty",.94},{"kdeconnect",.94},{"preferences-system",.894},
      {"code",.94},{"nvidia-settings",.93},{"winetricks",.95}
    };
    double fill=optical.contains(name)?optical.at(name):.915;
    int side=round((max(r-l,b-t)+1)/fill);
    int x=(l+r+1-side)/2,y=(t+b+1-side)/2;
    return src.embed(400,400,src.width()+800,src.height()+800).crop(x+400,y+400,side,side);
}
void writeSizes(const QJsonObject &data,fs::path dir){
    for(auto key:data.keys()){
        auto meta=data[key].toObject();
        auto name=key.toStdString(), section=meta["section"].toString().toStdString(), file=name+".png";
        auto kind=meta["source"].toString();
        VImage src;
        if(kind=="model"||kind=="linux"||kind=="launcher")src=VImage::new_from_file((dir/file).c_str());
        if(kind=="app")src=viewport(name,fs::path("app-masters")/file);
        const auto regular=dir/(name+".optical.png"),compact=dir/(name+".small.png");
        if(fs::exists(regular))src=VImage::new_from_file(regular.c_str());
        const bool hasSmall=fs::exists(compact);
        VImage small;
        if(hasSmall)small=VImage::new_from_file(compact.c_str());
        const bool fullRange=kind=="launcher" || meta["dockSizes"].toBool();
        for(int s:sizes){
            if(kind!="dock"&&!fullRange&&!standard.contains(s)) continue;
            auto folder=location(s,section);
            fs::create_directories(folder);
            if(kind!="dock"){
                // Filter coverage and pigment together. Mitchell avoids a hard
                // fringe on transparent curves, especially at fractional scales.
                const auto &master=s<=32 && hasSmall ? small : src;
                auto scaled=fullRange
                    ?master.premultiply().resize(double(s)/master.width(),VImage::option()->set("kernel",VIPS_KERNEL_MITCHELL))
                        .unpremultiply().rint().cast(VIPS_FORMAT_UCHAR)
                    :master.thumbnail_image(s);
                if(scaled.width()!=s||scaled.height()!=s||!scaled.has_alpha()||fs::is_symlink(folder/file))throw runtime_error(file);
                scaled.pngsave((folder/file).c_str(),VImage::option()->set("compression",6));
            }else if(!fs::is_regular_file(folder/file))throw runtime_error(file);
            for(auto a:meta["aliases"].toArray()){
                auto alias=folder/(a.toString().toStdString()+".png");
                if(fs::is_symlink(alias)&&fs::read_symlink(alias)==file)continue;
                fs::create_symlink(file,alias);
            }
        }
    }
}
QFont font(int sz,int weight){
    QFont f("Noto Sans");
    f.setPixelSize(sz);
    f.setWeight(QFont::Weight(weight));return f;
}
void sheet(const QJsonObject &data, QString title,QString file,QStringList groups,int cols,int tile,int scale){
    QStringList names;
    for(auto g:groups){
        if(g=="apps") names={"cachyos","org.kde.dolphin","utilities-terminal","firefox","EpicGamesLauncher","fortnite","chatgpt","org.telegram.desktop"};
        for(auto key:data.keys())if(data[key]["section"].toString()==g&&!names.contains(key))names<<key;
    }
    int rows=(names.size()+cols-1)/cols;
    int w=cols*tile+64, h=rows*tile+108;
    QImage page(w,h,QImage::Format_RGB32);page.fill(QColor("#191b20"));
    QPainter p(&page);p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
    p.setFont(font(24,550));p.setPen(QColor("#f1f2f4"));p.drawText(46,52,title);
    p.setFont(font(15,450));p.setPen(QColor("#a4a9b5"));p.drawText(QRect(0,27,w-46,34),Qt::AlignRight|Qt::AlignVCenter,"Saiko T1 Dark");
    int i=0;
    for(auto name:names){
        auto path=location(scale,data[name]["section"].toString().toStdString())/(name.toStdString()+".png");
        auto img=QImage(QString::fromStdString(path.string()));
        if(img.isNull())throw runtime_error(path.string());
        int cx=32+(i%cols)*tile+tile/2,cy=75+(i/cols)*tile+tile/2;
        p.drawImage(cx-scale/2,cy-scale/2,img);
        i++;
    }
    p.end();if(!page.save(file))throw runtime_error("preview");
}
int main(int argc,char **argv){
    if(VIPS_INIT(argv[0]))return 1;
    QGuiApplication app(argc,argv);vips_concurrency_set(4);
    if(argc==5 && string(argv[1])=="--clients"){
        root=argv[4];
        writeSizes(readJson(argv[2]),argv[3]);
        return 0;
    }
    auto data=readJson("catalog-dark.json");
    if(argc>=2)writeSizes(data,argv[1]);
    if(argc==3 && string(argv[2])=="--render-only")return 0;
    sheet(data,"Приложения","Apps.png",{"apps"},18,92,64);
    sheet(data,"Папки и места","Places.png",{"places"},9,112,96);
    sheet(data,"Категории и устройства","Devices.png",{"categories","devices"},8,126,96);
    sheet(data,"Типы файлов","Files.png",{"mimetypes"},8,126,96);
}
