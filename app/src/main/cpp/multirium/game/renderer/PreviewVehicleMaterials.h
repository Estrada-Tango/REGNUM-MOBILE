#pragma once
#include <cstdint>
#include <vector>
#include <cstddef>
// LIVE RUSSIA DFF paint and tint selectors, not visible factory paint.
namespace PreviewVehicleMaterials {
struct Color { uint8_t r,g,b,a; };
inline bool Resolve(Color& c, bool lampTexture) {
    if (!c.a) return false;
    auto rgb=[&](int r,int g,int b){return c.r==r&&c.g==g&&c.b==b;};
    if (lampTexture && (rgb(255,175,0)||rgb(0,255,200)||rgb(185,255,0)||rgb(255,60,0))) {
        c.r=c.g=c.b=255; return true;
    }
    if (lampTexture) return false;
    if (rgb(60,255,0)) { c.r=184;c.g=190;c.b=199; return true; }
    if (rgb(255,0,175)) { c.r=115;c.g=123;c.b=135; return true; }
    if (rgb(255,255,0)) { c.r=47;c.g=53;c.b=62; return true; }
    if (rgb(125,100,0)) { c.r=103;c.g=108;c.b=115; return true; }
    return false;
}
}

// 2x supersampling. Weighted straight-alpha colors avoid dark halos from
// transparent pixels when the Android Bitmap later premultiplies them.
inline bool DownsampleGuiCar2x(const std::vector<uint32_t>& src,int dstSize,std::vector<uint32_t>& dst){
    if(dstSize<=0||dstSize>512||src.size()!=std::size_t(dstSize)*dstSize*4)return false;
    int n=dstSize*2;dst.resize(std::size_t(dstSize)*dstSize);
    for(int y=0;y<dstSize;y++)for(int x=0;x<dstSize;x++){
        unsigned a=0,r=0,g=0,b=0;
        for(int dy=0;dy<2;dy++)for(int dx=0;dx<2;dx++){
            uint32_t v=src[std::size_t(y*2+dy)*n+x*2+dx];unsigned alpha=v>>24;
            a+=alpha;r+=((v>>16)&255)*alpha;g+=((v>>8)&255)*alpha;b+=(v&255)*alpha;
        }
        unsigned oa=(a+2)/4;
        dst[std::size_t(y)*dstSize+x]=oa&&a?((oa<<24)|(((r+a/2)/a)<<16)|(((g+a/2)/a)<<8)|((b+a/2)/a)):0;
    }
    return true;
}
