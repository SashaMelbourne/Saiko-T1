#include <QCoreApplication>
#include <QDir>
#include <QImage>

int main(int argc, char **argv){
    QCoreApplication app(argc,argv);
    if(argc!=2)return 1;
    QDir dir(argv[1]);
    for(auto name:dir.entryList({"*.png"},QDir::Files)){
        QImage icon(dir.filePath(name));
        if(icon.isNull())return 2;
        for(int s:{128,256,512}){
            QString dest=QString::number(s);
            dir.mkpath(dest);
            auto small=icon.scaled(s,s,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            if(!small.save(dir.filePath(dest+"/"+name)))return 3;
        }
    }
}
