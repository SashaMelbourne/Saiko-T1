#pragma once
#include <vector>
#include <algorithm>
using Grid=std::vector<float>;
static float unit(float n) { return std::clamp(n,0.f,1.f); }
static int pixel(float n) { return std::clamp(int(n+.5f),0,255); }
static void blur(Grid &f, int w, int h, int r, int passes=3) {
    if(r<1) return;
    Grid other(f.size());
    const float weight=1.f/(2*r+1);
    while(passes--) {
        for(int y=0;y<h;y++) {
            int k=y*w;
            float v=0;
            for(int j=0;j<r && j<w;j++) v+=f[k+j];
            for(int x=0;x<w;x++){
                if(x+r<w)v+=f[k+x+r];
                if(x>r)v-=f[k+x-r-1];
                other[k+x]=v*weight;
            }
        }
        for(int x=0;x<w;x++){
            float v=0;
            for(int j=0;j<r && j<h;j++)v+=other[x+j*w];
            for(int y=0;y<h;y++) {
                if(y+r<h)v+=other[x+(y+r)*w];
                if(y>r)v-=other[x+(y-r-1)*w];
                f[x+y*w]=v*weight;
            }
        }
    }
}

