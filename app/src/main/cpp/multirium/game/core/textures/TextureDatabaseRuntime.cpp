//
// Created by x1y2z on 11.01.2023.
//

#include "TextureDatabaseRuntime.h"
#include "AstcCatalog.h"
#include "SkyCacheBridge.h"
#include "AstcPreviewProvider.h"
#include "AstcSamplerBridge.h"
#include "AstcDevicePolicy.h"
#include <sys/system_properties.h>
#include <filesystem>
#include <atomic>
#include <mutex>
#include "TextureLookupPolicy.h"
#include "MenuTextureFallback.h"
#include <cstddef>
#include <unordered_map>
#include "../vendor/armhook/patch.h"

bool AstcSamplerBridge::Restore(const void* rq,const char* command){
#if !VER_x32
    return AstcNative::RestoreSampling(rq,command);
#else
    (void)rq;(void)command;return false;
#endif
}

namespace {
AstcArchive::Catalog g_astcCatalog;
AstcPreview::Provider g_astcProvider;
std::atomic<bool> g_newTextureMode{false};
RwTexture* (*originalGetTexture)(const char*)=nullptr;
TextureDatabaseRuntime* (*originalGetDatabase)(const char*)=nullptr;
std::atomic<unsigned> g_invalidDatabaseNames{0};
void (*originalRegister)(TextureDatabaseRuntime*)=nullptr;
void (*originalUnregister)(TextureDatabaseRuntime*)=nullptr;
std::mutex g_missMutex;
std::set<std::string> g_misses;
std::atomic<unsigned> g_nullRegisters{0};
// Own one reference for each generated UI texture for the lifetime of the client.
// Native MobileMenu::Load increments refCount and Unload destroys its reference.
static_assert(offsetof(RwTexture, refCount) == (VER_x32 ? 0x54 : 0x64));
std::mutex g_menuMutex;
std::unordered_map<std::string,RwTexture*> g_menuTextures;
RwTexture* LookupMenuFallback(const char* name) {
    const auto key=AstcArchive::Key(name);
    const auto* spec=MenuTextureFallback::Find(key);
    if(!spec)return nullptr;
    std::lock_guard<std::mutex> lock(g_menuMutex);
    const auto existing=g_menuTextures.find(key);
    if(existing!=g_menuTextures.end())return existing->second;
    auto fail=[&](){Log("[TEXTURE][MENU] failed to create %s",key.c_str());return static_cast<RwTexture*>(nullptr);};
    auto* image=RwImageCreate(spec->width,spec->height,32);
    if(!image)return fail();
    if(!RwImageAllocatePixels(image)||!image->cpPixels||image->stride<spec->width*4){RwImageDestroy(image);return fail();}
    for(int y=0;y<spec->height;++y)for(int x=0;x<spec->width;++x)
        std::memcpy(image->cpPixels+size_t(y)*image->stride+size_t(x)*4,spec->color.data(),4);
    auto* raster=RwRasterCreate(spec->width,spec->height,32,rwRASTERTYPETEXTURE|rwRASTERFORMAT8888);
    if(!raster||!RwRasterSetFromImage(raster,image)){if(raster)RwRasterDestroy(raster);RwImageDestroy(image);return fail();}
    RwImageDestroy(image);
    auto* texture=RwTextureCreate(raster);
    if(!texture){RwRasterDestroy(raster);return fail();}
    RwTextureSetName(texture,key.c_str());
    RwTextureSetFilterMode(texture,rwFILTERLINEAR);
    RwTextureSetAddressing(texture,rwTEXTUREADDRESSCLAMP);
    g_menuTextures.emplace(key,texture);
    Log("[TEXTURE][MENU] generated UI fallback %s (%dx%d)",key.c_str(),spec->width,spec->height);
    return texture;
}
RwTexture* GetTextureCacheHook(const char* name) {
    const bool newMode=g_newTextureMode.load(std::memory_order_acquire);
    return TextureLookupPolicy::Lookup<RwTexture>(newMode,name,
        [](const char* n){
            if(auto* tex=g_astcProvider.Lookup(g_astcCatalog,n))return tex;
            return LookupMenuFallback(n);
        },
        [](const char* n){return originalGetTexture?originalGetTexture(n):nullptr;},
        [](const char* n){
            std::lock_guard<std::mutex> guard(g_missMutex);
            if(g_misses.size()<512 && g_misses.insert(AstcArchive::Key(n)).second)
                Log("[ASTCARC][MISS] %s (%s; legacy DB lookup disabled; RW dictionary fallback remains)",n,g_astcCatalog.Find(n)?"catalog hit unavailable":"not in catalog");
        });
}
TextureDatabaseRuntime* GetDatabaseCacheHook(const char* name) {
    const bool newMode=g_newTextureMode.load(std::memory_order_acquire);
    // Native ConvertBufferToObject derives a DB name using strchr(path, backslash)+1.
    // Forward slash cache paths can therefore supply address 1, not a string.
    const auto address=reinterpret_cast<std::uintptr_t>(name);
    if(address!=0 && address<4096u) {
        const auto count=++g_invalidDatabaseNames;
        if(count<=8)Log("[TEXTURE][DB] ignored invalid database name pointer=0x%zx (new-cache=%d)",size_t(address),int(newMode));
    }
    return TextureLookupPolicy::DatabaseLookup<TextureDatabaseRuntime>(newMode,name,
        [](const char* n){return originalGetDatabase?originalGetDatabase(n):nullptr;});
}
void (*originalRequestMapSection)(int,int)=nullptr;
void (*originalStreamRadarSections)(int,int)=nullptr;
// The native ARM64 radar uses 12x12 slots, radar%02d, and owns one ref per slot.
// Read the actual relocated native GOT entry, not the client's similarly named array.
RwTexture** NativeRadarSlots(){
#if VER_x32
    // ARM32 ELF exports a 0x240-byte array of 144 pointers.
    return reinterpret_cast<RwTexture**>(CHook::getSym("gRadarTextures"));
#else
    return *reinterpret_cast<RwTexture***>(g_libGTASA+0x84bce8);
#endif
}
void RequestMapSectionCacheHook(int x,int y){
    if(!g_newTextureMode.load(std::memory_order_acquire)){if(originalRequestMapSection)originalRequestMapSection(x,y);return;}
    if(unsigned(x)>=12||unsigned(y)>=12)return;
    auto slots=NativeRadarSlots();if(!slots)return;
    const int id=y*12+x;if(slots[id])return;
    char name[32];std::snprintf(name,sizeof(name),"radar%02d",id);
    if(auto* tex=g_astcProvider.Lookup(g_astcCatalog,name)){++tex->refCount;slots[id]=tex;}
    else {static unsigned missed=0;if(missed++<16)Log("[RADAR] unavailable tile %s; left empty",name);}
}
void StreamRadarSectionsCacheHook(int x,int y){
    if(!g_newTextureMode.load(std::memory_order_acquire)){if(originalStreamRadarSections)originalStreamRadarSections(x,y);return;}
    auto slots=NativeRadarSlots();if(!slots)return;
    for(int i=0;i<12;++i)for(int j=0;j<12;++j){
        const bool near=std::abs(int64_t(i)-x)<=1&&std::abs(int64_t(j)-y)<=1;
        auto& tile=slots[j*12+i];
        if(near)RequestMapSectionCacheHook(i,j);
        else if(tile){RwTextureDestroy(tile);tile=nullptr;}
    }
}
void RegisterCacheHook(TextureDatabaseRuntime* db) {
    if(!db) {
        const auto count=++g_nullRegisters;
        if(count<=8)Log("[TEXTURE][DB] ignored null Register (count=%u)",count);
        return;
    }
    if(originalRegister)originalRegister(db);
}
void UnregisterCacheHook(TextureDatabaseRuntime* db) {
    if(db && originalUnregister)originalUnregister(db);
}
}

TextureDatabaseRuntime* TextureDatabaseRuntime::Load(const char *withName, bool fullyLoad, TextureDatabaseFormat forcedFormat)
{
    return CHook::CallFunction<TextureDatabaseRuntime*>(g_libGTASA + (VER_x32 ? 0x001EA864 + 1 : 0x28771C), withName, fullyLoad, forcedFormat);
}

void TextureDatabaseRuntime::Register(TextureDatabaseRuntime *toRegister) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x1E9B48 + 1 : 0x2865D8), toRegister);
//    if (std::find(registered.dataPtr, registered.dataPtr + registered.numEntries, toRegister) != registered.dataPtr + registered.numEntries) {
//        return; // ��� ���������������, �������
//    }
//
//    if (registered.numAlloced < registered.numEntries + 1) {
//        size_t newAlloc = ((3 * (registered.numEntries + 1)) >> 1) + 3;
//        TextureDatabaseRuntime** newData = static_cast<TextureDatabaseRuntime**>(malloc(sizeof(TextureDatabaseRuntime*) * newAlloc));
//
//        if (registered.dataPtr) {
//            std::memcpy(newData, registered.dataPtr, sizeof(TextureDatabaseRuntime*) * registered.numEntries);
//            free(registered.dataPtr);
//        }
//
//        registered.dataPtr = newData;
//        registered.numAlloced = newAlloc;
//    }
//
//    registered.dataPtr[registered.numEntries++] = toRegister;
}

void TextureDatabaseRuntime::Unregister(TextureDatabaseRuntime *toUnregister) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x1E9C00 + 1 : 0x2866A4), toUnregister);
}

RwTexture* TextureDatabaseRuntime::GetTexture(const char *name) {
    return ((RwTexture*(*)(const char*))(g_libGTASA + (VER_x32 ? 0x001E9C64 + 1 : 0x286718)))(name);
}

void TextureDatabaseRuntime::UpdateStreaming(float deltaTime, bool flush) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x1E9518 + 1 : 0x285DBC), deltaTime, flush);
}

TextureDatabaseRuntime* TextureDatabaseRuntime::GetDatabase(const char *dbName) {
    return CHook::CallFunction<TextureDatabaseRuntime*>(g_libGTASA + (VER_x32 ? 0x1EAC0C + 1 : 0x287AF4), dbName);
//    for (unsigned int i = 0; i < TextureDatabaseRuntime::loaded.numEntries; ++i) {
//        TextureDatabaseRuntime *currentDatabase = TextureDatabaseRuntime::loaded.dataPtr[i];
//        if (strcmp(currentDatabase->name, dbName) == 0) {
//            return currentDatabase;
//        }
//    }
//
//    return nullptr;
}

void TextureDatabaseRuntime::InjectHooks() {
    Log("[ASTCARC][DEVICE] process ABI=%s pointerBits=%u",VER_x32?"armeabi-v7a":"arm64-v8a",unsigned(sizeof(void*)*8));
#if !VER_x32
    const auto readProperty=[](const char* key){char value[PROP_VALUE_MAX]{};__system_property_get(key,value);return std::string(value);};
    const auto* compatibility=AstcDevicePolicy::CompatibilityReason(readProperty);
    if(compatibility){
        AstcNative::enabled.store(false);
        Log("[ASTCARC][DEVICE] emulator/translation detected (%s); native queue hooks not installed; V108.15 RGBA mode",compatibility);
    }else{
        Log("[ASTCARC][DEVICE] no emulator/translation marker; native ASTC eligible");
        AstcNative::Install(AstcPreview::DecodeGpuFallback);
    }
#else
    Log("[ASTCARC][DEVICE] ARM32 experimental RGBA mode; native ASTC queue disabled");
#endif
    CHook::InlineHook("_ZN6CRadar17RequestMapSectionEii", RequestMapSectionCacheHook, &originalRequestMapSection);
    CHook::InlineHook("_ZN6CRadar19StreamRadarSectionsEii", StreamRadarSectionsCacheHook, &originalStreamRadarSections);
    CHook::InlineHook("_ZN22TextureDatabaseRuntime10GetTextureEPKc", GetTextureCacheHook, &originalGetTexture);
    CHook::InlineHook("_ZN22TextureDatabaseRuntime11GetDatabaseEPKc", GetDatabaseCacheHook, &originalGetDatabase);
    CHook::InlineHook("_ZN22TextureDatabaseRuntime8RegisterEPS_", RegisterCacheHook, &originalRegister);
    CHook::InlineHook("_ZN22TextureDatabaseRuntime10UnregisterEPS_", UnregisterCacheHook, &originalUnregister);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x675FCC : 0x84A020), &detailTextures);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x676720 : 0x84AEB0), &storedTexels);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x679768 : 0x850EE8), &loaded);
//    CHook::Write(g_libGTASA + (VER_x32 ? 0x679E70 : 0x851CF8), &registered);
}

RwBool TextureAnnihilate(RwTexture *texture) {
    return CHook::CallFunction<RwBool>(g_libGTASA + (VER_x32 ? 0x1DB33C + 1 : 0x273A1C), texture);
}

void TextureDatabaseRuntime::InspectAstcArchives(const char* root) {
    if (!root || !*root) return;
    // Enable strict routing even if the manifest fails: never fall back to absent legacy DBs.
    g_astcCatalog=AstcArchive::ReadCatalog(root);
    std::error_code detailError;
    g_astcProvider.Start(std::filesystem::exists(std::filesystem::path(root)/"SAMP/astc_quality_log",detailError));
    std::error_code astcOptOutError;
    if(std::filesystem::exists(std::filesystem::path(root)/"SAMP/astc_rgba_fallback",astcOptOutError)){
        AstcNative::enabled.store(false);Log("[ASTCARC][GPU] disabled by SAMP/astc_rgba_fallback; V108.15 path selected");
    }
    g_newTextureMode.store(true,std::memory_order_release);
    Log("[TEXTURE][DB] strict ASTCARC lookup enabled; legacy DB names bypassed; null DB registrations blocked");
    if(!g_astcCatalog.error.empty()) {Log("[ASTCARC] manifest rejected: %s",g_astcCatalog.error.c_str());return;}
    Log("[ASTCARC] V108.36 bounded archive read-ahead, split RGBA budgets and queue diagnostics; near-detail prefetch; batched mip reads; native ASTC queue=%s; source mip0 preferred; adaptive compressed general cap + 4MiB radar + 20MiB sky; bounded RGBA fallback; animated frame0",AstcNative::enabled.load()?"enabled":"unavailable");
    Log("[ASTCARC] manifest indexed archives=%zu entries=%zu animated=%zu unique=%zu duplicates=%zu (last manifest entry wins); ASTC/RGBA hybrid provider",g_astcCatalog.archives,g_astcCatalog.entries,g_astcCatalog.animated,g_astcCatalog.textures.size(),g_astcCatalog.duplicates);
}

bool SkyCacheBridge::NewCacheMode(){return g_newTextureMode.load(std::memory_order_acquire);}
RwTexture* SkyCacheBridge::Lookup(const char* name){
 if(!NewCacheMode()||!name)return nullptr;
 const auto* loc=g_astcCatalog.Find(name);
 if(!loc||!AstcBudget::IsSky(loc->entry,loc->path))return nullptr;
 return g_astcProvider.Lookup(g_astcCatalog,name);
}

void AstcSamplerBridge::LogVisibleMaterial(unsigned modelId,const RwTexture* tex){
    if(!tex||!tex->raster||!g_newTextureMode.load(std::memory_order_acquire))return;
    const std::string name(tex->name,strnlen(tex->name,sizeof(tex->name)));
    const auto* loc=g_astcCatalog.Find(name);
    if(loc){
        const auto archive=std::filesystem::path(loc->path).filename().string();
        Log("[TEXTURE][MATERIAL] model=%u tex=%.32s raster=%dx%d RWfilter=%u catalog=%s src=%ux%u block=%ux%u levels=%u",modelId,name.c_str(),tex->raster->width,tex->raster->height,unsigned(tex->filterAddressing&0xff),archive.c_str(),loc->entry.width,loc->entry.height,loc->entry.blockX,loc->entry.blockY,loc->entry.mipCount);
    }else{
        Log("[TEXTURE][MATERIAL] model=%u tex=%.32s raster=%dx%d RWfilter=%u catalog=not_found",modelId,name.c_str(),tex->raster->width,tex->raster->height,unsigned(tex->filterAddressing&0xff));
    }
}

void TextureDatabaseRuntime::AdoptAstcGameThread() {
    if(g_newTextureMode.load(std::memory_order_acquire)) g_astcProvider.AdoptGameThread();
}

bool TextureDatabaseRuntime::NativeAstcActive(){return g_newTextureMode.load(std::memory_order_acquire)&&AstcNative::enabled.load(std::memory_order_acquire);}

bool TextureDatabaseRuntime::TextureQueueBusy(){return AstcNative::QueueBusy();}
