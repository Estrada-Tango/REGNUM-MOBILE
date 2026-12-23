#include "GraphicsSettings.h"
#include "PostProcess.h"
#include "game/graphics/sky/SkyEngine.h"
#include "vendor/json/json.hpp"
#include "main.h"
#include <android/log.h>
#include <algorithm>
#include <atomic>
#include <fstream>
#include <mutex>
#include <string>
#include <cmath>

namespace NextGenGraphics {
namespace {
std::mutex settingsMutex;
GraphicsSettings current;
bool loaded = false;
std::atomic<uint64_t> revision{1}, waterRevision{1};
WaterFrame waterFrame;
std::mutex waterMutex;
// IDs mirror SettingParamId.java; never index the stock GTA settings with these.
bool assign(GraphicsSettings& s, int id, int v) {
    switch (id) {
        case 0: if (v<1 || v>3) return false; s.effectsQuality=v; break;
        case 50: if (v<1 || v>4) return false; s.profile=static_cast<GraphicsProfile>(v); break;
        case 51: s.reflectionStrength=std::clamp(v,0,100); s.vehicleMaterials=s.reflectionStrength>0; break;
        case 52: s.lightingStrength=std::clamp(v,0,100); s.worldLighting=s.lightingStrength>0; break;
        case 53: s.fogStrength=std::clamp(v,0,100); break;
        case 54: s.gradeStrength=std::clamp(v,0,100); break;
        case 55: s.fxaaStrength=std::clamp(v,0,100); break;
        case 56: s.skyEnabled=v!=0; break;
        case 57: s.skySmooth=v!=0; break;
        case 58: if(v!=512 && v!=1024 && v!=2048 && v!=4096) return false; s.skyResolution=v; break;
        case 59: if(v<0 || v>7) return false; s.skyPanorama=v; break;
        case 60: s.textureDetail=std::clamp(v,0,100); break;
        case 61: s.celestialStrength=std::clamp(v,0,100); break;
        case 62: s.waterStrength=std::clamp(v,0,100); s.water=s.waterStrength>0; break;
        default: return false;
    }
    s.colorGrading=s.gradeStrength>0;
    s.fxaa=s.fxaaStrength>0;
    s.postProcess=s.colorGrading || s.fxaa;
    return true;
}
void loadLocked() {
    if (loaded || !g_pszStorage || !*g_pszStorage) return;
    std::string path(g_pszStorage);
    if(path.back()!='/') path+='/';
    path+="SAMP/graphic_settings.json";
    // Same JSON as the Android settings menu; no nextgen INI required.
    try {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if(f && f.tellg()>0 && f.tellg()<1024*1024) {
            f.seekg(0);
            auto doc=nlohmann::json::parse(f,nullptr,false);
            if(doc.is_array()) for(const auto& row:doc) {
                if(!row.is_object() || !row.contains("paramId") || !row["paramId"].is_number_integer() || !row.contains("deeps") || !row["deeps"].is_array()) continue;
                const int id=row["paramId"].get<int>();
                for(const auto& d:row["deeps"]) {
                    if(!d.is_object() || !d.contains("isActive") || !d["isActive"].is_boolean() || !d["isActive"].get<bool>() || !d.contains("value") || !d["value"].is_number_integer()) continue;
                    assign(current,id,d["value"].get<int>()); break;
                }
            }
        }
    } catch (...) { __android_log_print(ANDROID_LOG_WARN,"NEXTGEN_GRAPHICS","Graphics JSON invalid; keeping valid values/defaults"); }
    // Default flags must match the Android defaults even if the file is missing.
    current.colorGrading=current.gradeStrength>0; current.fxaa=current.fxaaStrength>0;
    current.postProcess=current.colorGrading || current.fxaa;
    loaded=true;
    revision.fetch_add(1,std::memory_order_release);
    Log("[TEXTURE][GFX] profile=%d effects=%d detail=%d diffuseBias=%.2f FXAA=%d grade=%d",int(current.profile),current.effectsQuality,current.textureDetail,DiffuseMipBias(current),current.fxaaStrength,current.gradeStrength);
    __android_log_print(ANDROID_LOG_INFO,"NEXTGEN_GRAPHICS","Menu config: %s profile=%d reflections=%d lighting=%d sky=%d fxaa=%d grade=%d",path.c_str(),int(current.profile),current.reflectionStrength,current.lightingStrength,current.skyResolution,current.fxaaStrength,current.gradeStrength);
}
}
GraphicsSettings Settings() { std::lock_guard<std::mutex> lock(settingsMutex); loadLocked(); return current; }
const GraphicsSettings& ShaderSettings() {
    // Frozen startup defaults are used only if the live uniform bridge is unavailable.
    static const GraphicsSettings config = [] { auto s=Settings();
        __android_log_print(ANDROID_LOG_INFO,"NEXTGEN_GRAPHICS","Shader fallback defaults: storage=%d profile=%d reflections=%d light=%d detail=%d effects=%d",int(g_pszStorage && *g_pszStorage),int(s.profile),s.reflectionStrength,s.lightingStrength,s.textureDetail,s.effectsQuality);
        return s; }();
    return config;
}
void PublishWaterFrame(const WaterFrame& frame) {
    // Quantisation suppresses insignificant updates, without altering lighting logic.
    WaterFrame next=frame;
    for(float* v:{next.sky,next.sun}) for(int i=0;i<4;++i)
        v[i]=std::isfinite(v[i])?std::round(std::clamp(v[i],-1.0f,1.0f)*64.0f)/64.0f:0.0f;
    std::lock_guard<std::mutex> lock(waterMutex);
    bool same=true; for(int i=0;i<4;++i) same &= next.sky[i]==waterFrame.sky[i] && next.sun[i]==waterFrame.sun[i];
    if(!same) {waterFrame=next;waterRevision.fetch_add(1,std::memory_order_release);}
}
WaterFrame GetWaterFrame() { std::lock_guard<std::mutex> lock(waterMutex); return waterFrame; }
uint64_t WaterRevision() {return waterRevision.load(std::memory_order_acquire);}
uint64_t LiveRevision() { return revision.load(std::memory_order_acquire); }
bool ApplyMenuParam(int id,int value) {

    {
        std::lock_guard<std::mutex> lock(settingsMutex);
        loadLocked();
        if(!assign(current,id,value)) return false;
        revision.fetch_add(1, std::memory_order_release);
        if(id==0||id==50||id==55||id==60)
            Log("[TEXTURE][GFX] setting=%d value=%d profile=%d effects=%d detail=%d diffuseBias=%.2f FXAA=%d",id,value,int(current.profile),current.effectsQuality,current.textureDetail,DiffuseMipBias(current),current.fxaaStrength);
    }
    if(id==54 || id==55) SetPostProcessMode(-1);
    if(id==57) SkyEngine::SetQualityMode(value!=0?1:0);
    if(id==59) SkyEngine::SetManualTexture(value);
    return true;
}
}
