#pragma once
#include <algorithm>
#include <cmath>
#include "Atmosphere.h"
namespace NextGenGraphics {
struct Celestial { float daylight, twilight, visibility, moon, phase; };
inline Celestial CelestialAt(float minutes, unsigned day, float rain, float fog, float clouds) {
    const auto a=AtmosphereAt(minutes,rain,fog);
    float h=std::isfinite(minutes)?std::fmod(minutes/60.0f,24.0f):12.0f;
    if(h<0)h+=24;
    const float night=1.0f-AtmosphereSmooth((h-3.0f)/2.5f)* (1.0f-AtmosphereSmooth((h-19.0f)/2.5f));
    const float visibility=(1.0f-0.83f*a.wet)*(1.0f-0.55f*AtmosphereUnit(clouds));
    const float phase=std::fmod(0.5f+float(day>0?day-1:0)/29.53f,1.0f);
    return {a.daylight,a.twilight,visibility,night*visibility,phase};
}
inline bool NormaliseSun(float& x,float& y,float& z) {
    const float len=x*x+y*y+z*z;
    if(!std::isfinite(len)||len<0.0001f||len>100.0f) return false;
    const float inv=1.0f/std::sqrt(len);x*=inv;y*=inv;z*=inv;return true;
}
}
