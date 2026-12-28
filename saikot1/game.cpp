// Offline renderer for installed Steam launchers. Uses the pack's own shader.
#include "game.h"
#include <QCoreApplication>
#include <QDir>
#include <iostream>

int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    if(argc<4)return 2;
    try {
        QImageReader::setAllocationLimit(32);
        auto master=saikot1::gameCast(saikot1::gameSource(argv[1]));
        const QDir output(argv[2]);
        for(int i=3;i<argc;i++){
            int side=QString::fromLatin1(argv[i]).toInt();
            if(side<16 || side>512)return 2;
            auto scaled=master.scaled(side,side,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
            if(!scaled.save(output.filePath(QString::number(side)+".png")))return 3;
        }
    } catch(const std::exception &error){
        std::cerr<<error.what()<<"\n";
        return 1;
    }
}
