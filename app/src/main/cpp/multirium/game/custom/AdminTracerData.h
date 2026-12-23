#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace AdminTracerData {
constexpr uint32_t Rpc=0x41585452u;
constexpr uint32_t Lifetime=8000;
constexpr size_t Capacity=192;
struct Shot {uint32_t seq=0, tick=0;uint16_t shooter=0;uint8_t kind=0,weapon=0;std::array<float,6> v{};};
inline bool Valid(const Shot& s){
    if(!s.seq||s.shooter>=1000||s.kind>4||!((s.weapon>=22&&s.weapon<=34)||s.weapon==38))return false;
    for(float f:s.v)if(!std::isfinite(f)||std::abs(f)>30000.f)return false;
    float d=0;for(int i=0;i<3;i++){float x=s.v[i+3]-s.v[i];d+=x*x;}return d>=0.0001f&&d<=1000000.f;
}
struct Buffer {
    std::array<Shot,Capacity> shots{};
    size_t cursor=0;
    void Clear(){shots={};cursor=0;}
    bool Push(Shot s,uint32_t now){if(!Valid(s))return false;
        for(auto& e:shots)if(e.seq==s.seq&&e.shooter==s.shooter&&uint32_t(now-e.tick)<Lifetime){
            // Damage corroboration only upgrades a received player report.
            if(e.kind==1&&s.kind==2&&e.weapon==s.weapon&&e.v==s.v)e.kind=2;
            return true;
        }
        if(s.kind==2)return false; // no late confirmation without the original line
        s.tick=now;shots[cursor]=s;cursor=(cursor+1)%Capacity;return true;
    }
};
}
