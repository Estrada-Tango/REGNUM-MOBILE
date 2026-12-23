#pragma once
#include <cmath>
#include <algorithm>
namespace ConnectionScene {
constexpr float CameraX=451.f, CameraY=-2754.f, CameraZ=43.f;
constexpr float LookX=524.379f, LookY=-2823.29f, LookZ=10.f;
constexpr float PedX=CameraX, PedY=CameraY, PedZ=CameraZ+20.f;
constexpr float Radius=160.f;
inline float Distance(float x,float y,float z,float cx,float cy,float cz){
 const float dx=x-cx,dy=y-cy,dz=z-cz;
 return dx*dx+dy*dy+0.25f*dz*dz;
}
inline bool InRange(float d,float lod){
 if(!std::isfinite(d)||d<0||!std::isfinite(lod)||lod<10.f)return false;
 const float radius=std::min(Radius,std::max(35.f,lod));return d<=radius*radius;
}
}
