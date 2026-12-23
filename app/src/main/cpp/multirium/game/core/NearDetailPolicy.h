#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace NearDetail {
constexpr unsigned MaxRequests=6, MaxPriority=16, MaxQueued=40;
constexpr uint64_t MaxBatchBytes=6ull*1024*1024;
constexpr float Radius=110.f;
inline bool CanRun(uint64_t used,uint64_t cap,int queued,unsigned priority){
 return cap>=64ull*1024*1024 && used<=cap*3/4 && queued>=0 && unsigned(queued)<MaxQueued && priority<MaxPriority;
}
inline float DistanceSquared(float x,float y,float z,float px,float py,float pz){
 const float dx=x-px,dy=y-py,dz=z-pz;return dx*dx+dy*dy+dz*dz;
}
inline bool InRange(float distanceSquared,float lodDistance){
 if(!std::isfinite(distanceSquared)||distanceSquared<0||!std::isfinite(lodDistance)||lodDistance<10.f)return false;
 const float radius=std::min(Radius,std::max(20.f,lodDistance));return distanceSquared<=radius*radius;
}
struct Candidate{int id;float distance;uint64_t bytes;bool requested;};
struct Candidates {
 std::array<Candidate,24> data{};unsigned size=0;
 void Add(Candidate c){
  if(c.id<0||!std::isfinite(c.distance)||!c.bytes||c.bytes>MaxBatchBytes)return;
  for(unsigned i=0;i<size;++i)if(data[i].id==c.id){if(c.distance<data[i].distance)data[i]=c;return;}
  if(size<data.size()){data[size++]=c;return;}
  auto worst=std::max_element(data.begin(),data.end(),[](auto a,auto b){return a.distance<b.distance;});
  if(c.distance<worst->distance)*worst=c;
 }
 void Sort(){std::sort(data.begin(),data.begin()+size,[](auto a,auto b){return a.distance<b.distance||(a.distance==b.distance&&a.id<b.id);});}
};
struct Pass {
 unsigned requests=0,priority,queued;uint64_t bytes=0;
 bool Allow(const Candidate& c)const{return requests<MaxRequests&&priority<MaxPriority&&queued<MaxQueued&&c.bytes<=MaxBatchBytes-bytes;}
 void Accept(const Candidate& c){++requests;++priority;if(!c.requested)++queued;bytes+=c.bytes;}
};
}
