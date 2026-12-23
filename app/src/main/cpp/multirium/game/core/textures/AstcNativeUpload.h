#pragma once
// ARM64 GTA SA RenderQueue bridge. Included after AstcPreview::Worker is defined.
// Preserve the engine's normal command encoding, GL binding, state cache and
// RQTexture lifetime. A tagged RGBA-format RQ object carries ASTC payloads; only
// its mip byte count and the GL upload inside its queued command are overridden.
#include "AstcNativePlan.h"
#include "game/fakerw/RenderWare.h"
#include "vendor/armhook/patch.h"
#include <atomic>
#include <cstddef>
#include <chrono>
#include "game/graphics/nextgen/GraphicsSettings.h"
namespace AstcNative {
#if !VER_x32
using Bytes=std::vector<unsigned char>;
struct Record{
 AstcArchive::Located loc; AstcNativePlan::Choice plan;
 std::vector<std::shared_ptr<Bytes>> pending;
 bool recoveredRGBA=false; // render-queue thread only
 uint32_t uploadedMask=0;
 bool mipModeLogged=false,anisoLogged=false;
 std::chrono::steady_clock::time_point created{},queued{};
 uint64_t readUs=0;
 bool timingLogged=false; // render thread only
 unsigned remaining=0; // protected by recordsMutex
};
inline std::mutex recordsMutex;
inline std::unordered_map<void*,std::shared_ptr<Record>> records;
inline std::atomic<bool> enabled{false};
inline std::atomic<unsigned> uploads{0}, errors{0}, completedChains{0};
inline std::atomic<uint64_t> queuedBytes{0};
inline std::atomic<unsigned> queuedChains{0},failedChains{0},recoveredChains{0};
inline uint64_t Micros(std::chrono::steady_clock::duration d){return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(d).count());}
inline int* rasterOffset=nullptr;
inline void* (*createRQ)(int,unsigned,unsigned,bool)=nullptr;
inline void (*uploadRQ)(void*,unsigned,const void*)=nullptr;
inline void (*mipModeRQ)(void*,int)=nullptr;
inline unsigned (*originalMipSize)(const void*,unsigned)=nullptr;
inline void (*originalCommand)(char*&)=nullptr;
inline void (*originalDeleteCommand)(char*&)=nullptr;
inline void (*originalAnisoCommand)(char*&)=nullptr;
using TexImageFn=void(*)(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void*);
inline TexImageFn originalTexImage=nullptr;
using DecodeFn=Bytes(*)(const AstcArchive::Located&,unsigned);
inline DecodeFn decodeFallback=nullptr;
struct Active{std::shared_ptr<Record> rec;unsigned level{};bool called{};};
inline thread_local Active* active=nullptr;
inline std::shared_ptr<Record> Find(const void* ptr){std::lock_guard<std::mutex> l(recordsMutex);auto it=records.find(const_cast<void*>(ptr));return it==records.end()?nullptr:it->second;}
inline unsigned MipSizeHook(const void* ptr,unsigned level){
 auto r=Find(ptr);if(r&&level<r->plan.levels)return static_cast<unsigned>(r->loc.entry.LevelBytes(r->plan.first+level));
 return originalMipSize(ptr,level);
}
inline bool QueueBusy(){return queuedChains.load()>64||queuedBytes.load()>16*AstcBudget::MiB;}
inline void Disable(const char* reason){if(enabled.exchange(false))Log("[ASTCARC][GPU] compressed path disabled: %s; subsequent textures use RGBA fallback",reason);}
// This runs in the real RQ GL context, never the isolated decode context.
inline void ConfigureSampling(const Record& r,GLenum target){
 const bool complete=r.plan.levels>1&&r.plan.levels==AstcNativePlan::FullLevels(r.plan.width,r.plan.height);
 if(!complete)return;
 const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
 if(version&&(std::strstr(version,"OpenGL ES 3.")||std::strstr(version,"OpenGL ES 4."))){
  glTexParameteri(target,GL_TEXTURE_BASE_LEVEL,0);
  glTexParameteri(target,GL_TEXTURE_MAX_LEVEL,static_cast<GLint>(r.plan.levels-1));
 }
 glTexParameteri(target,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 glTexParameteri(target,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 auto ext=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
 if(AstcPreview::HasExtension(ext,"GL_EXT_texture_filter_anisotropic")||AstcPreview::HasExtension(ext,"GL_ARB_texture_filter_anisotropic")){
  GLfloat maxAniso=1;glGetFloatv(0x84FF,&maxAniso);
  const auto s=NextGenGraphics::Settings();
  const float requested=s.effectsQuality<=1?2.f:s.effectsQuality==2?8.f:16.f;
  if(maxAniso>=1)glTexParameterf(target,0x84FE,std::min(maxAniso,requested));
  static std::once_flag anisoLog;std::call_once(anisoLog,[&]{Log("[ASTCARC][FILTER] trilinear; aniso requested=%.0f max=%.0f applied=%.0f (new textures)",requested,maxAniso,std::min(maxAniso,requested));});
 }
 const auto filterError=glGetError();if(filterError!=GL_NO_ERROR){static std::once_flag filterLog;std::call_once(filterLog,[&]{Log("[ASTCARC][FILTER] optional sampler GL error=0x%x",filterError);});}
}
// Only completely uploaded mip chains are eligible for trilinear sampling.
inline bool RestoreSampling(const void* rq,const char* command){
 auto r=Find(rq);if(!r)return false;
 const auto n=r->plan.levels;
 if(n<=1||n>=32||n!=AstcNativePlan::FullLevels(r->plan.width,r->plan.height)||(!r->recoveredRGBA&&r->uploadedMask!=((uint32_t(1)<<n)-1)))return false;
 ConfigureSampling(*r,GL_TEXTURE_2D);
 bool& already=std::strcmp(command,"aniso")==0?r->anisoLogged:r->mipModeLogged;
 if(!already){already=true;static std::atomic<unsigned> samples{0};const auto i=++samples;
  if(i<=16||i%200==0||AstcPreview::detailedGpuLog){
   GLint minFilter=0,magFilter=0,base=0,maxLevel=0;
   glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,&minFilter);
   glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,&magFilter);
   glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_BASE_LEVEL,&base);
   glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,&maxLevel);
   GLfloat aniso=1,minLod=0,maxLod=0;glGetTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_MIN_LOD,&minLod);glGetTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_MAX_LOD,&maxLod);const auto* ext=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
   if(AstcPreview::HasExtension(ext,"GL_EXT_texture_filter_anisotropic")||AstcPreview::HasExtension(ext,"GL_ARB_texture_filter_anisotropic"))glGetTexParameterfv(GL_TEXTURE_2D,0x84FE,&aniso);
   const auto error=glGetError();
   Log("[ASTCARC][SAMPLER] command=%s %.32s %ux%u sourceMip=%u levels=%u min=0x%x mag=0x%x base=%d max=%d lodClamp=%.1f..%.1f block=%ux%u aniso=%.1f GLerror=0x%x",command,r->loc.entry.name.c_str(),r->plan.width,r->plan.height,r->plan.first,n,minFilter,magFilter,base,maxLevel,minLod,maxLod,r->loc.entry.blockX,r->loc.entry.blockY,aniso,error);
  }
 }
 return true;
}
inline void AnisoCommandHook(char*& cursor){
 void* ptr=nullptr;std::memcpy(&ptr,cursor,sizeof(ptr));
 originalAnisoCommand(cursor);
 RestoreSampling(ptr,"aniso");
}
inline void TexImageHook(GLenum target,GLint level,GLint internal,GLsizei w,GLsizei h,GLint border,GLenum format,GLenum type,const void* data){
 auto* a=active;
 if(!a){originalTexImage(target,level,internal,w,h,border,format,type,data);return;}
 a->called=true;auto& r=*a->rec;
 if(a->level>=r.plan.levels){Disable("invalid tagged mip index");return;}
 if(r.recoveredRGBA)return; // whole chain was already restored
 const auto expected=r.loc.entry.LevelBytes(r.plan.first+a->level);
 if(target!=GL_TEXTURE_2D||level!=static_cast<int>(a->level)||w!=static_cast<int>(std::max(1u,r.plan.width>>a->level))||h!=static_cast<int>(std::max(1u,r.plan.height>>a->level))||border||!data){Disable("unexpected native upload arguments");return;}
 // Do not feed compressed bytes into glTexImage2D on any failure path.
 // Drain pre-existing errors only for this tagged command.
 for(unsigned i=0;i<8&&glGetError()!=GL_NO_ERROR;++i){}
 static std::once_flag gpuLog;std::call_once(gpuLog,[]{AstcPreview::LogGpu("native render");});
 glCompressedTexImage2D(target,level,r.plan.format,w,h,0,static_cast<GLsizei>(expected),data);
 auto err=glGetError();
 if(err==GL_NO_ERROR){if(a->level<32)r.uploadedMask|=uint32_t(1)<<a->level;if(r.plan.levels<32&&r.uploadedMask==((uint32_t(1)<<r.plan.levels)-1)){
  ConfigureSampling(r,target);
  if(!r.timingLogged){r.timingLogged=true;const auto now=std::chrono::steady_clock::now();const auto serial=++completedChains;const auto elapsed=Micros(now-r.created),rq=Micros(now-r.queued);
   if(serial<=16||serial%100==0||(elapsed>100000&&serial%10==0)||AstcPreview::detailedGpuLog)Log("[ASTCARC][LATENCY] %.32s %ux%u sourceMip=%u levels=%u bytes=%llu read_us=%llu queue_to_submit_us=%llu total_us=%llu chains=%u",r.loc.entry.name.c_str(),r.plan.width,r.plan.height,r.plan.first,r.plan.levels,(unsigned long long)r.plan.bytes,(unsigned long long)r.readUs,(unsigned long long)rq,(unsigned long long)elapsed,serial);
  }
 }auto count=++uploads;if(count<=8||count%1000==0||(AstcPreview::detailedGpuLog&&level==0))Log("[ASTCARC][GPU] uploaded %.32s %dx%d source=%ux%u sourceMip=%u mip=%d ASTC=%x bytes=%u total_mips=%u",r.loc.entry.name.c_str(),w,h,r.loc.entry.width,r.loc.entry.height,r.plan.first+a->level,level,r.plan.format,unsigned(expected),count);return;}
 Disable("glCompressedTexImage2D rejected upload");
 const auto count=++errors;if(count<=16)Log("[ASTCARC][GPU] %s mip=%d GL error=0x%x",r.loc.entry.name.c_str(),level,err);
 // Recover the entire mip chain together. Mixing ASTC and RGBA levels
 // on a single texture would make it incomplete. Decode all levels first;
 // cap the total exceptional recovery, then redefine every level in RGBA.
 static std::atomic<uint64_t> recovered{0};uint64_t need=0;
 for(unsigned i=0;i<r.plan.levels;++i)need+=uint64_t(std::max(1u,r.plan.width>>i))*std::max(1u,r.plan.height>>i)*4;
 bool reserved=false;
 if(decodeFallback&&need<=64*AstcBudget::MiB){auto old=recovered.load();while(old<=64*AstcBudget::MiB-need){if(recovered.compare_exchange_weak(old,old+need)){reserved=true;break;}}}
 if(reserved){
  bool attemptedGpuUpload=false;
  try{std::vector<Bytes> rgba;rgba.reserve(r.plan.levels);bool ok=true;
   for(unsigned i=0;i<r.plan.levels;++i){auto pixels=decodeFallback(r.loc,r.plan.first+i);if(pixels.size()!=uint64_t(std::max(1u,r.plan.width>>i))*std::max(1u,r.plan.height>>i)*4){ok=false;break;}rgba.emplace_back(std::move(pixels));}
   if(ok){attemptedGpuUpload=true;for(unsigned i=0;i<r.plan.levels;++i)originalTexImage(target,i,GL_RGBA,std::max(1u,r.plan.width>>i),std::max(1u,r.plan.height>>i),0,GL_RGBA,GL_UNSIGNED_BYTE,rgba[i].data());
    if(glGetError()==GL_NO_ERROR){r.recoveredRGBA=true;++recoveredChains;ConfigureSampling(r,target);Log("[ASTCARC][GPU] recovered full RGBA chain %s levels=%u",r.loc.entry.name.c_str(),r.plan.levels);return;}}
  }catch(...){}
  if(!attemptedGpuUpload)recovered.fetch_sub(need); // partial GPU uploads may still retain memory
 }
 if(count<=16)Log("[ASTCARC][GPU] recovery unavailable for %s mip=%d",r.loc.entry.name.c_str(),level);
}
inline void CommandHook(char*& cursor){
 // Native packet begins with the RQTexture pointer, then uint32 mip level.
 void* ptr=nullptr;unsigned level=0;std::memcpy(&ptr,cursor,sizeof(ptr));std::memcpy(&level,cursor+8,4);
 auto rec=Find(ptr);if(!rec){originalCommand(cursor);return;}
 if(level>=rec->plan.levels){Disable("invalid tagged mip index"); /* native packet still needs consuming */}
 Active state{rec,level,false}; auto* previous=active;active=&state;
 originalCommand(cursor);active=previous;
 if(!state.called)Disable("queued GL upload hook not reached");
 if(level<rec->pending.size()){std::lock_guard<std::mutex> l(recordsMutex);if(rec->pending[level]){rec->pending[level].reset();if(rec->remaining&&!--rec->remaining){queuedBytes.fetch_sub(rec->plan.bytes);queuedChains.fetch_sub(1);const bool ok=rec->recoveredRGBA||(rec->plan.levels<32&&rec->uploadedMask==((uint32_t(1)<<rec->plan.levels)-1));if(!ok)++failedChains;const auto n=completedChains.load();if(!ok||n<=16||n%100==0)Log("[ASTCARC][QUEUE] pending=%u bytes=%llu nativeGPUchains=%u recovered=%u failed=%u GLerrors=%u",queuedChains.load(),(unsigned long long)queuedBytes.load(),n,recoveredChains.load(),failedChains.load(),errors.load());}}}
}
inline void DeleteCommandHook(char*& cursor){
 void* ptr=nullptr;std::memcpy(&ptr,cursor,sizeof(ptr));
 // The native deletion command runs after the earlier upload commands.
 {std::lock_guard<std::mutex> l(recordsMutex);auto it=records.find(ptr);if(it!=records.end()){if(it->second->remaining){queuedBytes.fetch_sub(it->second->plan.bytes);queuedChains.fetch_sub(1);}records.erase(it);}}
 originalDeleteCommand(cursor);
}
inline void Install(DecodeFn fallback){
 // Exact ARM64 libGTASA ABI from V108.15. Check symbols and PLT target before patching.
 auto sym=[](const char* n){return GlossSymbol(CHook::gloslib,n,0);};
 rasterOffset=reinterpret_cast<int*>(sym("RasterExtOffset"));
 createRQ=reinterpret_cast<decltype(createRQ)>(sym("_ZN9RQTexture6CreateE15RQTextureFormatjjb"));
 uploadRQ=reinterpret_cast<decltype(uploadRQ)>(sym("_ZN10ES2Texture9UploadMipEjPKv"));
 mipModeRQ=reinterpret_cast<decltype(mipModeRQ)>(sym("_ZN9RQTexture10SetMipModeE9RQMipMode"));
 auto mip=sym("_ZNK9RQTexture10GetMipSizeEj");auto cmd=sym("_Z23RQ_Command_rqTextureMipRPc");auto del=sym("_Z26RQ_Command_rqDeleteTextureRPc");
 const auto mipSlot=g_libGTASA+0x847570,glSlot=g_libGTASA+0x83f8b8;
 if(!rasterOffset||!createRQ||!uploadRQ||!mipModeRQ||!mip||!cmd||!del||reinterpret_cast<uintptr_t>(del)!=g_libGTASA+0x26580c||reinterpret_cast<uintptr_t>(mip)!=g_libGTASA+0x2695d4||reinterpret_cast<uintptr_t>(cmd)!=g_libGTASA+0x265ad4||*reinterpret_cast<uintptr_t*>(mipSlot)!=reinterpret_cast<uintptr_t>(mip)||!*reinterpret_cast<uintptr_t*>(glSlot)){Log("[ASTCARC][GPU] ABI check failed; using V108.15 RGBA path");return;}
 decodeFallback=fallback;
 CHook::InlineHook(cmd,CommandHook,&originalCommand);
 if(!originalCommand){Log("[ASTCARC][GPU] command hook unavailable; using RGBA path");return;}
 CHook::InlineHook(del,DeleteCommandHook,&originalDeleteCommand);
 if(!originalDeleteCommand){Log("[ASTCARC][GPU] deletion hook unavailable; using RGBA path");return;}
 CHook::InstallPLT(mipSlot,MipSizeHook,&originalMipSize);
 CHook::InstallPLT(glSlot,TexImageHook,&originalTexImage);
 enabled.store(originalMipSize&&originalTexImage);
 Log("[ASTCARC][GPU] native render queue bridge %s",enabled.load()?"installed":"unavailable");
 // The native aniso command otherwise resets sampling to 2x/4x.
 if(enabled.load()){
  const auto aniso=sym("_Z25RQ_Command_rqTextureAnisoRPc");
  if(aniso&&reinterpret_cast<uintptr_t>(aniso)==g_libGTASA+0x26593c){
   CHook::InlineHook(aniso,AnisoCommandHook,&originalAnisoCommand);
   Log("[ASTCARC][SAMPLER] native aniso command hook %s",originalAnisoCommand?"installed":"unavailable");
  }else Log("[ASTCARC][SAMPLER] native aniso command ABI mismatch; left untouched");
 }
}
inline RwTexture* Create(const AstcArchive::Located& loc,const AstcNativePlan::Choice& p){
 if(!enabled.load()||!p.fits||!rasterOffset||*rasterOffset<static_cast<int>(sizeof(RwRaster))||*rasterOffset>4096)return nullptr;
 if(loc.entry.name.size()>=sizeof(RwTexture::name))return nullptr;
 // A complete chain or a single level: never require missing mip levels.
 const bool mipmapped=p.levels>1&&p.levels==AstcNativePlan::FullLevels(p.width,p.height);
 auto record=std::make_shared<Record>();record->loc=loc;record->plan=p;record->created=std::chrono::steady_clock::now();
 auto payload=std::make_shared<Bytes>();std::vector<size_t> offsets;
 if(!AstcArchive::ReadMipChain(loc,p.first,p.levels,*payload,offsets)||payload->size()!=p.bytes||offsets.size()!=p.levels)return nullptr;
 record->readUs=Micros(std::chrono::steady_clock::now()-record->created);
 // Each command owns the same backing allocation until that command consumes
 // its bytes. The local shared_ptr also protects synchronous producer execution.
 record->pending.assign(p.levels,payload);record->remaining=p.levels;
 auto* raster=RwRasterCreate(p.width,p.height,32,rwRASTERTYPETEXTURE|rwRASTERFORMAT8888|(mipmapped?rwRASTERFORMATMIPMAP:0));
 if(!raster)return nullptr;
 auto* ext=reinterpret_cast<unsigned char*>(raster)+*rasterOffset;
 void* existing=nullptr;std::memcpy(&existing,ext,sizeof(existing));if(existing){RwRasterDestroy(raster);return nullptr;}
 auto* texture=RwTextureCreate(raster);if(!texture){RwRasterDestroy(raster);return nullptr;}
 // Native TextureListingContainer::CreateRaster uses this extension layout.
 // Format 0 is the engine's RGBA proxy; actual compressed format is per record.
 void* rq=createRQ(0,p.width,p.height,mipmapped);if(!rq){RwTextureDestroy(texture);return nullptr;}
 std::memcpy(ext,&rq,sizeof(rq));ext[0x18]=5;ext[0x19]=0;ext[0x1a]=1;
 record->queued=std::chrono::steady_clock::now();
 {std::lock_guard<std::mutex> l(recordsMutex);records.emplace(rq,record);queuedBytes.fetch_add(p.bytes);queuedChains.fetch_add(1);}
 // Highest-resolution level is submitted first, then the original chain in order.
 for(unsigned i=0;i<p.levels;++i)uploadRQ(rq,i,payload->data()+offsets[i]);
 mipModeRQ(rq,mipmapped?2:0);
 RwTextureSetName(texture,loc.entry.name.c_str());RwTextureSetFilterMode(texture,mipmapped?rwFILTERLINEARMIPLINEAR:rwFILTERLINEAR);RwTextureSetAddressing(texture,rwTEXTUREADDRESSWRAP);
 return texture;
}
#else
using DecodeFn=std::vector<unsigned char>(*)(const AstcArchive::Located&,unsigned);
inline std::atomic<bool> enabled{false};
inline bool QueueBusy(){return false;}
inline void Install(DecodeFn){}
inline RwTexture* Create(const AstcArchive::Located&,const AstcNativePlan::Choice&){return nullptr;}
#endif
}
