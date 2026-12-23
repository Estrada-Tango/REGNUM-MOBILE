#pragma once
#include "AstcArchive.h"
namespace AstcBudget {
constexpr uint64_t MiB=1024ull*1024;
constexpr uint64_t Total=256*MiB, Radar=36*MiB, General=Total-Radar, Sky=14*MiB;
inline bool InArchive(const std::string& path,const char* file){auto pos=path.find_last_of("/\\");return path.compare(pos==std::string::npos?0:pos+1,std::string::npos,file)==0;}
inline bool IsRadar(const std::string& path){return InArchive(path,"lr_radar.astc_arc");}
inline bool IsWorld(const std::string& path){return InArchive(path,"lr_lods.astc_arc")||InArchive(path,"lr_maps.astc_arc")||InArchive(path,"lr_maps02.astc_arc")||InArchive(path,"lr_interiors.astc_arc")||InArchive(path,"lr_island.astc_arc");}
// Exact seven panorama names in the supplied archive; no wildcard matching.
inline bool IsSky(const AstcArchive::Entry& e,const std::string& path){
 if(!InArchive(path,"lr_maps02.astc_arc")||e.name.size()!=8||e.name[7]<'1'||e.name[7]>'7')return false;
 constexpr char prefix[]="skybox_";
 for(unsigned i=0;i<7;++i){char c=e.name[i];if(c>='A'&&c<='Z')c+=32;if(c!=prefix[i])return false;}
 return true;
}
// Keep the V108.14 hard caps; spend a small initial portion on near-world detail.
// LOD, radar and sky retain their own existing policy. No borrowed RW eviction.
inline unsigned WorldTarget(const std::string& path,uint64_t used){
 if(used>=180*MiB)return 64;
 if(used>=128*MiB||InArchive(path,"lr_lods.astc_arc"))return 128;
 return used<96*MiB?512:256;
}
struct Choice{unsigned level{}, width{},height{};uint64_t bytes{};bool fits{};};
inline Choice Select(const AstcArchive::Entry& e,const std::string& path,uint64_t used){
 const bool radar=IsRadar(path),sky=IsSky(e,path),world=IsWorld(path)&&!sky;const uint64_t cap=sky?Sky:radar?Radar:General;
 const unsigned maxLevel=e.Animated()?0:std::max(1u,unsigned(e.mipCount))-1;
 unsigned target=4096;
 if(sky)target=1024; // 1024x512, 2 MiB per panorama on RGBA devices
 if(world)target=WorldTarget(path,used);
 for(unsigned level=0;level<=maxLevel;++level){
  const unsigned w=std::max(1u,unsigned(e.width)>>level),h=std::max(1u,unsigned(e.height)>>level);const auto bytes=uint64_t(w)*h*4;
  const bool fits=used<=cap&&bytes<=cap-used;
  if(std::max(w,h)<=target&&fits)return {level,w,h,bytes,true};
  // Keep HUD, radar, and other non-world textures at full resolution.
  if((!world&&!sky)||std::max(w,h)<=32||level==maxLevel)return {level,w,h,bytes,fits};
 }
 return {};
}
// Keep independent counters and protect a share for other/UI textures.
// The unspent world allowance can be borrowed by full-size non-world textures.
// Radar and sky have dedicated budgets exactly as in V108.35.
struct Pools {uint64_t total=220*MiB, lodLimit=36*MiB, otherReserve=40*MiB; unsigned initialWorldTarget=512;};
inline Pools ForMemory(uint64_t total,uint64_t available){
 if(total>=5500*MiB&&available>=1800*MiB)return {220*MiB,36*MiB,40*MiB,1024};
 if(total&&(total<3500*MiB||available<700*MiB))return {180*MiB,32*MiB,40*MiB,512};
 return {};
}
inline bool IsLod(const std::string& path){return InArchive(path,"lr_lods.astc_arc");}
inline uint64_t Remaining(uint64_t cap,uint64_t used){return used<cap?cap-used:0;}
inline uint64_t PoolCap(const AstcArchive::Entry& e,const std::string& path,const Pools& pools,uint64_t world,uint64_t lod,uint64_t other){
 if(IsSky(e,path))return Sky;if(IsRadar(path))return Radar;
 if(IsLod(path))return std::min(pools.lodLimit,Remaining(pools.total,world+std::max(other,pools.otherReserve)));
 if(IsWorld(path))return Remaining(pools.total,lod+std::max(other,pools.otherReserve));
 return Remaining(pools.total,world+lod);
}
inline Choice SelectRetained(const AstcArchive::Entry& e,const std::string& path,uint64_t used,uint64_t cap,const Pools& pools){
 const bool sky=IsSky(e,path),lod=IsLod(path),world=IsWorld(path)&&!sky;
 unsigned target=4096;
 if(sky)target=1024;
 else if(lod)target=used<cap/2?128:used<cap*3/4?64:32;
 else if(world){target=used<cap/3?pools.initialWorldTarget:used<cap*2/3?512:used<cap*9/10?256:128;}
 const unsigned maxLevel=e.Animated()?0:std::max(1u,unsigned(e.mipCount))-1;
 for(unsigned level=0;level<=maxLevel;++level){
  unsigned w=std::max(1u,unsigned(e.width)>>level),h=std::max(1u,unsigned(e.height)>>level);uint64_t size=uint64_t(w)*h*4;
  bool fits=used<=cap&&size<=cap-used;
  if(std::max(w,h)<=target&&fits)return {level,w,h,size,true};
  if((!world&&!sky)||level==maxLevel||std::max(w,h)<=32)return {level,w,h,size,fits};
 }
 return {};
}
}
