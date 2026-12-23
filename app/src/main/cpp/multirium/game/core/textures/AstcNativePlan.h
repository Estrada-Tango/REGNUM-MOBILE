#pragma once
#include "AstcBudgetPolicy.h"
namespace AstcNativePlan {
constexpr uint64_t General=256*AstcBudget::MiB, Radar=4*AstcBudget::MiB, Sky=20*AstcBudget::MiB;
// A conservative startup tier, only increased when both total and available RAM
// permit it. This is a retained compressed-payload estimate, not measured VRAM.
inline uint64_t GeneralForMemory(uint64_t total,uint64_t available){
 if(total>=7500*AstcBudget::MiB && available>=2500*AstcBudget::MiB)return 384*AstcBudget::MiB;
 if(total>=5500*AstcBudget::MiB && available>=1800*AstcBudget::MiB)return 320*AstcBudget::MiB;
 return General;
}
inline unsigned Format(unsigned block){return block==8?0x93B7:block==10?0x93BB:block==12?0x93BD:0;}
inline unsigned Levels(const AstcArchive::Entry& e){return e.Animated()?1:std::max(1u,unsigned(e.mipCount));}
inline unsigned FullLevels(unsigned w,unsigned h){unsigned n=1;while(w>1||h>1){w=std::max(1u,w>>1);h=std::max(1u,h>>1);++n;}return n;}
struct Choice{unsigned first{},levels{},width{},height{},format{};uint64_t bytes{};bool fits{};};
inline Choice Select(const AstcArchive::Entry& e,const std::string& path,uint64_t used,uint64_t generalCap=General){
 const bool sky=AstcBudget::IsSky(e,path);const auto cap=sky?Sky:AstcBudget::IsRadar(path)?Radar:generalCap; const auto levels=Levels(e); const auto fmt=Format(e.blockX);
 if(!fmt||e.blockX!=e.blockY||!e.width||!e.height||levels>FullLevels(e.width,e.height)||used>cap)return {};
 for(unsigned first=0;first<levels;++first){
  const unsigned w=std::max(1u,unsigned(e.width)>>first),h=std::max(1u,unsigned(e.height)>>first);
  uint64_t bytes=0;for(unsigned i=first;i<levels;++i)bytes+=e.LevelBytes(i);
  if(w<=4096&&h<=4096&&bytes<=cap-used)return {first,levels-first,w,h,fmt,bytes,true};
  if(sky||!AstcBudget::IsWorld(path))break;
 }
 return {};
}
}
