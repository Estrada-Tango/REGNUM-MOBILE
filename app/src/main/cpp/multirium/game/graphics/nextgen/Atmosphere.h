#pragma once
#include <algorithm>
#include <cmath>
namespace NextGenGraphics {
struct Atmosphere { float daylight, twilight, wet; };
inline float AtmosphereUnit(float x) { return std::isfinite(x)?std::clamp(x,0.0f,1.0f):0.0f; }
inline float AtmosphereSmooth(float x) { x=AtmosphereUnit(x);return x*x*(3.0f-2.0f*x); }
inline Atmosphere AtmosphereAt(float minutes, float rain, float fog) {
    float h=std::isfinite(minutes)?std::fmod(minutes/60.0f,24.0f):12.0f;
    if(h<0) h+=24.0f;
    const float day=AtmosphereSmooth((h-5.0f)/2.5f)*(1.0f-AtmosphereSmooth((h-18.0f)/2.5f));
    const float dusk=AtmosphereSmooth(1.0f-std::min(std::abs(h-6.0f),std::abs(h-19.0f))/2.5f);
    return {day,dusk,std::max(AtmosphereUnit(rain),AtmosphereUnit(fog))};
}
}
