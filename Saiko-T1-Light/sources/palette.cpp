// Wallpaper pigments and brand colours have separate paths. Only selected
// system glyphs follow the wallpaper. App logos keep their own hue.
#include <QColor>
#include <QImage>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QCryptographicHash>
#include <algorithm>
#include <array>
#include <cmath>

using namespace std;
static QJsonObject json(const QString &name){
    QFile f(name);
    if(!f.open(QFile::ReadOnly)) qFatal("Missing %s",qPrintable(name));
    auto o=QJsonDocument::fromJson(f.readAll()).object();
    if(o.isEmpty()) qFatal("Invalid %s",qPrintable(name));
    return o;
}

static double luma(double r,double g,double b){return .25*r+.63*g+.12*b;}

// The chroma limit is opt-in for unbranded illustrations. A logo can lose
// its identity at constant OKLab hue (e.g. bright red becoming pink).
struct Lab {
    double L,a,b;
    double chroma() const { return sqrt(a*a+b*b); }
    static Lab fromRgb(QRgb p) {
        static const auto linear=[] {
            array<double,256> v;
            for(int i=0;i<256;++i) {
                double x=i/255.;
                v[i]=x<.04045 ? x/12.92 : pow((x+.055)/1.055,2.4);
            }
            return v;
        }();
        const double r=linear[qRed(p)],g=linear[qGreen(p)],b=linear[qBlue(p)];
        const double l=cbrt(.4122214708*r+.5363325363*g+.0514459929*b);
        const double m=cbrt(.2119034982*r+.6806995451*g+.1073969566*b);
        const double s=cbrt(.0883024619*r+.2817188376*g+.6299787005*b);
        return {.2104542553*l+.793617785*m-.0040720468*s,
                1.9779984951*l-2.428592205*m+.4505937099*s,
                .0259040371*l+.7827717662*m-.808675766*s};
    }
    QRgb toned(double scale,int alpha) const {
        auto cube=[](double x){return x*x*x;};
        const double l=cube(L+scale*(.3963377774*a+.2158037573*b));
        const double m=cube(L-scale*(.1055613458*a+.0638541728*b));
        const double s=cube(L-scale*(.0894841775*a+1.291485548*b));
        auto srgb=[](double x){
            return clamp(qRound(255*(x<.0031308 ? 12.92*x : 1.055*pow(x,1/2.4)-.055)),0,255);
        };
        return qRgba(srgb(4.0767416621*l-3.3077115913*m+.2309699292*s),
                     srgb(-1.2684380046*l+2.6097574011*m-.3413193965*s),
                     srgb(-.0041960863*l-.7034186147*m+1.707614701*s),alpha);
    }
};
struct Tone {
    double gain, knee, peak;
    double map(double c) const {
        double toned=c*(1-(1-gain)*clamp((c-.035)/.05,0.,1.));
        if(toned<=knee)return toned;
        return knee+(peak-knee)*tanh((toned-knee)/(peak-knee));
    }
};
struct Profile {
    array<double,401> hist{};
    double area=0;
    explicit Profile(const QImage &im){
        for(int y=0;y<im.height();++y)for(int x=0;x<im.width();++x){
            auto p=im.pixel(x,y);
            if(qAlpha(p)<=25)continue;
            double c=Lab::fromRgb(p).chroma();
            hist[min(400,qRound(1000*c))]+=qAlpha(p);
            area+=qAlpha(p);
        }
        if(!area)qFatal("Empty reference or logo");
    }
    double percentile(double f) const {
        double count=0;
        for(int i=0;i<=400;i++)if((count+=hist[i])>=f*area)return i*.001;
        return 0.;
    }
    double rms(const Tone &curve={1.,1.,1.}) const {
        double sum=0;
        for(int i=1;i<=400;i++)if(hist[i]){
            double c=curve.map(i*.001);
            sum+=hist[i]*c*c;
        }
        return sqrt(sum/area);
    }
    Tone match(const Profile &reference) const {
        // A tiny specular edge should not mute an entire drawing. Compress
        // the most vivid areas first, then limit full-colour backgrounds.
        Tone t{1.,reference.rms(),reference.percentile(.95)};
        const double target=.963*t.knee;
        if(rms(t)>target) {
            double lo=0,hi=1;
            for(int i=0;i<14;i++){
                t.gain=(lo+hi)*.5;
                if(rms(t)>target)hi=t.gain;else lo=t.gain;
            }
        }
        return t;
    }
};

static void balance(QImage &im, const Tone &curve){
    for(int y=0;y<im.height();++y){
        auto row=reinterpret_cast<QRgb*>(im.scanLine(y));
        for(int x=0;x<im.width();++x){
            const auto p=row[x];
            if(!qAlpha(p))continue;
            const auto lab=Lab::fromRgb(p);
            const double c=lab.chroma(), target=curve.map(c);
            if(c-target>.0001)row[x]=lab.toned(target/c,qAlpha(p));
        }
    }
}

static void paint(QImage &im, const QColor &accent, const QString &name, const QString &mode,
                  bool protectPigment=false) {
    const double ar=accent.red(),ag=accent.green(),ab=accent.blue();
    const double depth=max({ar,ag,ab})-min({ar,ag,ab});
    const double mean=luma(ar,ag,ab);
    const bool shell=mode=="shell", emblem=mode=="emblem";
    const bool settings=name=="preferences-system";
    const bool hardware=name=="hwinfo",terminal=(name=="kgx" || name=="gnome-terminal");
    const bool metal=mode=="metal", monitor=name=="gnome-system-monitor";
    for(int y=0;y<im.height();y++){
        auto row=reinterpret_cast<QRgb*>(im.scanLine(y));
        for(int x=0;x<im.width();x++){
            const auto pixel=row[x];
            if(!qAlpha(pixel)) continue;
            const double r=qRed(pixel),g=qGreen(pixel),b=qBlue(pixel);
            const double range=max({r,g,b})-min({r,g,b});
            const double light=luma(r,g,b);
            if(metal){
                // Remove only the steel-blue cast. Favour the original pigment
                // where a saturated logo meets an antialiased background.
                if(b>r && b>g && g>=r-4){
                    const double pigment=protectPigment ?
                        clamp((Lab::fromRgb(pixel).chroma()-.032)/.014,0.,1.) : 0.;
                    const double mix=name=="gnome-music" ? 0. : max(pigment,clamp((range-32.)/23.,0.,1.));
                    auto channel=[&](double v){return qRound(light+mix*(v-light));};
                    row[x]=qRgba(channel(r),channel(g),channel(b),qAlpha(pixel));
                }
                continue;
            }
            // White paper, ivory keys, metal and graphite retain their material.
            if(range<=6) continue;
            if(settings && b<=r)continue;
            double key=range;
            if(hardware && g>b) key=0;
            if((settings||terminal) && b-r<34) key=0;
            if(name=="accessories-calculator" && b<=r)key=0;
            if(name=="kmenuedit" && r>b)key=0;
            if(name=="gnome-text-editor" && r>b){
                // The pencil keeps its orange, including the red eraser.
                const auto lab=Lab::fromRgb(pixel);
                const double c=lab.chroma();
                if(c>.15)row[x]=lab.toned(.15/c,qAlpha(pixel));
                continue;
            }
            if(name=="qv4l2" && r>b)key=0;
            if(name=="LimineSnapperSync" && g<=r)continue;
            if(name=="nemo" && range<24)key=0;
            // Separate the warm pulse from the violet glass. Blend through
            // edge pixels so the pulse stays smooth even in the 16 px render.
            if(monitor)key=clamp((max(r,g)-b+12)*1.92,0.,128.);
            if(name=="stacer")key=min(125.,range*1.65);
            if(mode=="neutral")key=0;
            const double coverage=clamp((key-8.)/65.,0.,1.);
            double value=light;
            if(shell)value+=min(16.,(172-light)*.21)*coverage;
            if(!shell && !emblem && light<145) value+=min(26.,(146-light)*.42)*coverage;
            if(monitor)value+=clamp(162-value,-46.,68.)*coverage;
            if(name=="stacer")value+=clamp((137-value)*.55,0.,14.)*coverage;
            if(name=="gnome-clocks" && r>b+20)value+=clamp(175-value,0.,44.)*coverage;
            // Keep the tonal modelling, including the small highlight at the rim.
            const double chroma=emblem ? min(key,125.) :
                    shell ? min((key-6)*1.48,108.) : min((key-6)*1.58,name=="krename" ? 114. : 132.);
            const double strength=clamp(chroma,0.,min(value,255-value)*1.24)/depth;
            auto shade=[&](double channel){return qRound(value+strength*(channel-mean));};
            row[x]=qRgba(shade(ar),shade(ag),shade(ab),qAlpha(pixel));
        }
    }
}

int main(int argc, char **argv){
    if(argc!=4)qFatal("Expected theme, roles, tokens");
    const QDir root(QString::fromLocal8Bit(argv[1]));
    auto roles=json(QString::fromLocal8Bit(argv[2]));
    const QColor accent(json(QString::fromLocal8Bit(argv[3]))["color"].toObject()["accent"].toString());
    if(!accent.isValid() || accent.green()-accent.red()<60)qFatal("Expected the turquoise base colour");
    QJsonObject files, gains;
    // Surface cleanup can coexist with illustration grading. Wallpaper
    // materials, however, must never be graded after their digest is recorded.
    const auto illustrations=roles.take("illustrations").toArray();
    QSet<QString> themed, materials;
    const auto sizes=root.entryList({"*x*"},QDir::Dirs|QDir::NoSymLinks|QDir::NoDotAndDotDot);
    for(auto it=roles.constBegin();it!=roles.constEnd();++it)for(auto entry:it.value().toArray()){
        const QString key=entry.toString(), name=key.section('/',1);
        if(themed.contains(key))qFatal("Duplicate role for %s",qPrintable(key));
        const bool adaptive=it.key()!="neutral" && it.key()!="metal";
        themed.insert(key);
        if(adaptive)materials.insert(key);
        int count=0;
        for(auto size:sizes){
            const auto id=size+"/"+key+".png";
            const auto path=root.filePath(id);
            if(!QFileInfo::exists(path))continue;
            if(files.contains(id)||QFileInfo(path).isSymLink())qFatal("Unexpected alias %s",qPrintable(path));
            QImage im=QImage(path).convertToFormat(QImage::Format_ARGB32);
            if(im.isNull()||im.width()!=im.height())qFatal("Bad PNG %s",qPrintable(path));
            // Dolphin is built directly in the theme's neutral/teal material
            // pair. Register the original bytes for the wallpaper service.
            if(it.key()!="silhouette" && it.key()!="native"){
                paint(im,accent,name,it.key(),key.startsWith("apps/") && !illustrations.contains(key));
                if(!im.save(path,"PNG"))qFatal("Write failed");
            }
            QFile f(path);if(!f.open(QFile::ReadOnly))qFatal("Read failed");
            // Only list masters carrying the accent.
            if(adaptive)
                files[id]=QString::fromLatin1(QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256).toHex());
            ++count;
        }
        if(count!=11 && count!=20)qFatal("Incomplete icon %s (%d)",qPrintable(key),count);
    }
    const QDir apps(root.filePath("64x64/apps"));
    const Profile reference(QImage(apps.filePath("fortnite.png")).convertToFormat(QImage::Format_ARGB32));
    if(reference.percentile(.95)<=reference.rms())qFatal("Invalid Fortnite reference");
    for(const auto &entry:illustrations){
        const auto key=entry.toString(),name=key.section('/',1),file=name+".png";
        if(!key.startsWith("apps/") || name.isEmpty() || name.contains('/') ||
           materials.contains(key) || gains.contains(name) || name=="fortnite")
            qFatal("Invalid illustration: %s",qPrintable(key));
        const Profile icon(QImage(apps.filePath(file)).convertToFormat(QImage::Format_ARGB32));
        if(icon.rms()<=.963*reference.rms() && icon.percentile(.99)<=reference.percentile(.99))continue;
        auto curve=icon.match(reference);
        gains[name]=icon.rms(curve)/icon.rms();
        for(auto size:sizes){
            const auto path=root.filePath(size+"/apps/"+file);
            if(!QFileInfo::exists(path))continue;
            if(QFileInfo(path).isSymLink())qFatal("Unexpected alias");
            auto im=QImage(path).convertToFormat(QImage::Format_ARGB32);
            balance(im,curve);
            if(!im.save(path,"PNG"))qFatal("Write failed");
        }
    }
    QFile index(root.filePath("saikot1-palette.json"));
    const auto data=QJsonDocument(QJsonObject{{"base",accent.name()},{"files",files},{"illustrationGain",gains}}).toJson();
    if(!index.open(QFile::WriteOnly)||index.write(data)!=data.size())qFatal("Cannot write palette");
    qInfo("%d themed files",int(files.size()));
}
