#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace GpsSectorGrid {
// Verified against CPathFind::UpdateStreaming in the supplied GTA binary.
constexpr int kSide = 8, kAreas = 64;
constexpr float kWorldHalf = 3000.f, kCell = 750.f;
inline int cell(float v) {
    return static_cast<int>(std::clamp(std::floor((v+kWorldHalf)/kCell),0.f,7.f));
}
inline bool inside(float x,float y) {
    return std::isfinite(x) && std::isfinite(y) && x>=-kWorldHalf && x<kWorldHalf && y>=-kWorldHalf && y<kWorldHalf;
}
inline uint64_t mask(float ax,float ay,float bx,float by,float margin=kCell) {
    if (!inside(ax,ay)||!inside(bx,by)||!std::isfinite(margin)||margin<0.f) return 0;
    const int x0=cell(std::min(ax,bx)-margin),x1=cell(std::max(ax,bx)+margin);
    const int y0=cell(std::min(ay,by)-margin),y1=cell(std::max(ay,by)+margin);
    uint64_t result=0;
    for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) result|=uint64_t{1}<<(y*kSide+x);
    return result;
}
}
