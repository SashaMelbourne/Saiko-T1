#pragma once
#include "grid.h"
#include <QImage>
#include <cmath>

namespace saikot1 {
constexpr int N=768;
inline QRect bounds(const QImage &im, int cutoff) {
    int l=N,r=-1,t=N,b=-1;
    for(int y=0;y<N;y++){
        auto row=(const QRgb*)im.constScanLine(y);
        for(int x=0;x<N;x++)if(qAlpha(row[x])>cutoff){
            l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=y;
        }
    }
    return QRect(l,t,r-l+1,b-t+1);
}
// Chamfer distance with subpixel coverage at contour pixels.
inline void relief(Grid &h,int w,int count,float bevel) {
    for(int k=w+1;k<count-w-1;k++)if(h[k]>1)
        h[k]=std::min({h[k],1+h[k-1],1+h[k-w],1.414214f+h[k-w-1],1.414214f+h[k-w+1]});
    for(int k=count-w-2;k>w;k--)if(h[k]>1)
        h[k]=std::min({h[k],1+h[k+1],1+h[k+w],1.414214f+h[k+w+1],1.414214f+h[k+w-1]});
    for(auto &val:h){
        float t=unit(1-val/bevel);val=bevel*(1-t*t)*.5f;
    }
    blur(h,w,count/w,std::max(1,int(bevel*.125f)),2);
}
inline void cast(QImage &out,const QImage &im,bool base,float intensity){
    const auto box=bounds(im,1);
    if(box.isEmpty())return;
    const float span=std::min(box.width(),box.height());
    const float bevel=std::clamp(.060f*span,4.f,base?28.f:16.f);
    const float lift=std::clamp(.047f*span,2.f,base?8.f:10.5f);
    const int pad=55, x0=box.x()-pad,y0=box.y()-pad;
    const int w=box.width()+2*pad,h=box.height()+2*pad;
    Grid height(w*h),shadow(w*h);
    for(int y=box.top();y<=box.bottom();++y){
        auto row=(const QRgb*)im.constScanLine(y);
        for(int x=box.left();x<=box.right();++x){
            int k=x-x0+(y-y0)*w;
            float a=qAlpha(row[x])/255.f;
            height[k]=a>.97f?10000.f:a;
            shadow[k]=a;
        }
    }
    relief(height,w,w*h,bevel);
    blur(shadow,w,h,int(.91f*lift));
    int offset=w*int(lift*1.07f)+int(lift*.29f);
    float darkness=(base?.29f:.49f)*intensity;
    for(int y=std::max(0,y0);y<std::min(N,y0+h);++y){
        auto row=(const QRgb*)im.constScanLine(y);
        auto dest=(QRgb*)out.scanLine(y);
        for(int x=std::max(0,x0);x<std::min(N,x0+w);++x){
            int k=(y-y0)*w+x-x0;
            float a=qAlpha(row[x])/255.f;
            float sh=k>=offset ? shadow[k-offset]*darkness:0;
            if(a==0&&sh<.002f)continue;
            QRgb below=dest[x];
            float behind=(1-a)*(1-sh),alpha=a+behind*qAlpha(below)/255.f+(1-a)*sh;
            float r=behind*qRed(below),g=behind*qGreen(below),b=behind*qBlue(below);
            if(a>0){
                float dx=.5f*(height[k+1]-height[k-1]),dy=.5f*(height[k+w]-height[k-w]);
                float inv=1.f/std::sqrt(1+dx*dx+dy*dy);
                float diff=(.755f+dx*.33f+dy*.566f)*inv-.755f;
                float spec=std::pow(unit((.943f+.155f*dx+.295f*dy)*inv),29.f);
                float u=.68f*x/N+.32f*(x-box.x())/box.width();
                float v=.58f*y/N+.42f*(y-box.y())/box.height();
                float glow=std::exp(-((u-.17f)*(u-.17f)*5+(v-.08f)*(v-.08f)*7));
                float edge=unit(1-2*height[k]/bevel);
                float light=1.f+intensity*(.63f*diff+.13f*glow-.055f*edge-.102f*(u*.32f+v*.68f));
                float polish=intensity*(.205f*spec+.081f*glow+.086f*std::max(diff,0.f));
                QRgb rgb=qUnpremultiply(row[x]);
                float gray=.23f*qRed(rgb)+.65f*qGreen(rgb)+.12f*qBlue(rgb);
                float graphite=unit(1-gray/85);
                auto paint=[&](float c,float cool){
                    float color=(.908f*c+.076f*gray+3.f+(28+cool)*graphite)*light;
                    return a*std::clamp(color+(255-color)*polish,0.f,255.f);
                };
                r+=paint(qRed(rgb),0);g+=paint(qGreen(rgb),3);b+=paint(qBlue(rgb),10);
            }
            dest[x]=qRgba(pixel(r),pixel(g),pixel(b),pixel(alpha*255));
        }
    }
}
}
