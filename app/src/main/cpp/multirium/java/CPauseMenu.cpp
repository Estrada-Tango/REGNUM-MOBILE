//
// Created by viski on 31.03.2025.
//
#include "../main.h"
#include <jni.h>
#include "../vendor/armhook/patch.h"
#include "CPauseMenu.h"
#include "game/graphics/nextgen/GraphicsSettings.h"
#include "jniutil.h"
#include "game/core/Timer.h"
#include "game/core/game.h"
#include "net/netgame.h"
#include "CJavaGui.h"
#include "Loader.h"
#include "../game/mobilemenu/MobileMenu.h"
#include "../game/core/widgets/WidgetGta.h"
#include "game/core/widgets/TouchInterface.h"
#include "game/core/World.h"
#include "game/custom/GPS.h"
#include <atomic>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>
#include <cstring>

bool  CPauseMenu::bIsShow = false;

extern CJavaWrapper *pJavaWrapper;
extern CNetGame *pNetGame;
extern CGUI *pGUI;
extern CGame *pGame;

void (*CTouchInterface_LoadFromFile)(const char *a1, int a2);
void CTouchInterface_LoadFromFile_hooked(const char *a1, int a2) {
    JNIEnv *env = CJavaWrapper::GetEnv();

    jmethodID method = env->GetStaticMethodID(CLoader::clazz, "loadSettings", "()V");
    env->CallStaticVoidMethod(CLoader::clazz, method);

    CTouchInterface_LoadFromFile(a1, a2);
}

// The ARM64 engine's Menu_MapRender uses virtual height 448, and radar
// InitFrontEndMap sets range to 2990. ScreenX=(offsetX+worldX*scale/2990)*H/448.
// This overlay does not replace the original map renderer or any HUD widget.
namespace {
struct MapGesture { float dx,dy,focusX,focusY,zoom; };
std::mutex legendMutex;
std::atomic<bool> legendOpen{false};
std::atomic<bool> customPointer{false};
std::vector<MapGesture> legendGestures;
std::vector<float> legendSnapshot;
// Native map markers duplicating server catalogue entries are replaced by the
// filtered Kotlin overlay. Other markers (players, mission points) are retained.
struct CatalogueXY {float x,y;};
std::vector<CatalogueXY> queuedCatalogue, renderCatalogue;
bool catalogueChanged=false;
thread_local bool drawingLegendMap=false;
void (*DrawCoordBlipOriginal)(int,uint8_t,int,float);
const unsigned char* radarTraces=nullptr;
void DrawCoordBlipWithLegend(int index,uint8_t pass,int mode,float alpha){
    // ARM64 libGTASA DrawCoordBlip: trace stride 0x30, XY at +8, +12;
    // ms_RadarTrace symbol size 0x2ee0 (250 traces).
    if(drawingLegendMap&&radarTraces&&index>=0&&index<250&&!renderCatalogue.empty()){
        float x,y;std::memcpy(&x,radarTraces+index*0x30+8,4);std::memcpy(&y,radarTraces+index*0x30+12,4);
        if(std::isfinite(x)&&std::isfinite(y)){
            auto it=std::lower_bound(renderCatalogue.begin(),renderCatalogue.end(),x-3.f,[](const CatalogueXY& p,float v){return p.x<v;});
            for(;it!=renderCatalogue.end()&&it->x<=x+3.f;++it)if(std::hypot(it->x-x,it->y-y)<=3.f)return;
        }
    }
    DrawCoordBlipOriginal(index,pass,mode,alpha);
}
int groundRequest=0, groundResult=0;
float groundX=0,groundY=0,groundZ=0;
bool clearLegacy=false;
void (*MapRenderOriginal)();
void MapRenderWithLegend() {
    if(!legendOpen.load(std::memory_order_acquire)) { MapRenderOriginal();return; }
    // The map is rendered even when the game clock is paused. Poll packets on
    // this same engine thread; shared monotonic throttling prevents double polls.
    if (pNetGame && pGame && !pGame->bIsGameExiting && pNetGame->GetGameState()==GAMESTATE_CONNECTED) pNetGame->PumpNetwork();
    auto& menu=*reinterpret_cast<MobileMenu*>(g_libGTASA+(VER_x32?0x6E0074:0x8BE780));
    std::vector<MapGesture> gestures;
    int query=0;float gx=0,gy=0;bool clear=false;
    {
        std::lock_guard<std::mutex> lock(legendMutex);
        gestures.swap(legendGestures);
        if(catalogueChanged){renderCatalogue.swap(queuedCatalogue);queuedCatalogue.clear();catalogueChanged=false;}
        if(groundRequest!=groundResult){query=groundRequest;gx=groundX;gy=groundY;}
        clear=clearLegacy;clearLegacy=false;
    }
    if(clear) GPS::Set(CVector(0,0,0),false);
    if(RsGlobal && RsGlobal->screenHeight>0 && std::isfinite(menu.NEW_MAP_SCALE) && menu.NEW_MAP_SCALE>0) {
        const float aspect=float(RsGlobal->screenWidth)/float(RsGlobal->screenHeight);
        for(const auto& g:gestures){
            float old=menu.NEW_MAP_SCALE;
            const float scale=std::clamp(old*g.zoom,300.f,3000.f), ratio=scale/old;
            menu.MAP_OFFSET_X=g.focusX*448.f+(menu.MAP_OFFSET_X-g.focusX*448.f)*ratio+g.dx*448.f;
            menu.MAP_OFFSET_Y=g.focusY*448.f+(menu.MAP_OFFSET_Y-g.focusY*448.f)*ratio+g.dy*448.f;
            menu.NEW_MAP_SCALE=scale;
            // Keep at least a strip of the world visible even on ultrawide screens.
            menu.MAP_OFFSET_X=std::clamp(menu.MAP_OFFSET_X,60.f-scale,aspect*448.f-60.f+scale);
            menu.MAP_OFFSET_Y=std::clamp(menu.MAP_OFFSET_Y,60.f-scale,448.f-60.f+scale);
        }
        if(query && std::isfinite(gx)&&std::isfinite(gy)) {
            float z=CWorld::FindGroundZForCoord(gx,gy);
            if(!std::isfinite(z)||z < -100.f||z>300.f)z=0.f;
            std::lock_guard<std::mutex> lock(legendMutex);
            if(groundRequest==query){groundZ=z;groundResult=query;}
        }
    }
    drawingLegendMap=true;MapRenderOriginal();drawingLegendMap=false;
    if(!legendOpen.load(std::memory_order_acquire) || !RsGlobal || RsGlobal->screenHeight<=0 || !std::isfinite(menu.NEW_MAP_SCALE)||menu.NEW_MAP_SCALE<=0) return;
    CVector player{},target{},forward{};bool hasPlayer=false,active=false;
    std::vector<float> road;
    if(pGame&&pNetGame&&pNetGame->GetGameState()==GAMESTATE_CONNECTED){
        auto* pool=pNetGame->GetPlayerPool();auto* local=pool?pool->GetLocalPlayer():nullptr;auto* ped=local?local->GetPlayerPed():nullptr;
        if(local&&local->m_bIsActive&&!local->IsSpectating()&&ped&&ped->m_pPed){player=ped->m_pPed->GetPosition();forward=ped->m_pPed->GetForwardVector();hasPlayer=true;active=GPS::CopyMapRoute(player,target,road);}
    }
    std::lock_guard<std::mutex> lock(legendMutex);
    legendSnapshot={menu.MAP_OFFSET_X/448.f,menu.MAP_OFFSET_Y/448.f,menu.NEW_MAP_SCALE/(448.f*2990.f),player.x,player.y,hasPlayer?1.f:0.f,active?1.f:0.f,target.x,target.y,float(groundResult),groundZ,forward.x,forward.y};
    legendSnapshot.insert(legendSnapshot.end(),road.begin(),road.end());
}
}
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_mapSnapshot(JNIEnv* env,jobject) {
    std::lock_guard<std::mutex> lock(legendMutex);
    auto data=env->NewFloatArray(static_cast<jsize>(legendSnapshot.size()));
    if(data&&!legendSnapshot.empty())env->SetFloatArrayRegion(data,0,static_cast<jsize>(legendSnapshot.size()),legendSnapshot.data());
    return data;
}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_mapGesture(JNIEnv*,jobject,jfloat dx,jfloat dy,jfloat fx,jfloat fy,jfloat zoom) {
    if(!legendOpen.load(std::memory_order_relaxed)||!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(fx)||!std::isfinite(fy)||!std::isfinite(zoom)||zoom<=0)return;
    std::lock_guard<std::mutex> lock(legendMutex);
    if(legendGestures.size()<64)legendGestures.push_back({dx,dy,fx,fy,zoom});
}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_mapGround(JNIEnv*,jobject,jint serial,jfloat x,jfloat y) {
    if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>3000.f||std::abs(y)>3000.f)return;
    std::lock_guard<std::mutex> lock(legendMutex);groundRequest=serial;groundX=x;groundY=y;
}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_syncNativeCatalogue(JNIEnv* env,jobject,jfloatArray data) {
    if(!data)return;
    jsize n=env->GetArrayLength(data);if(n<0||n>8192||n%2)return;
    std::vector<float> xy(n);if(n)env->GetFloatArrayRegion(data,0,n,xy.data());
    std::vector<CatalogueXY> coords;coords.reserve(n/2);
    for(int i=0;i<n;i+=2)if(std::isfinite(xy[i])&&std::isfinite(xy[i+1]))coords.push_back({xy[i],xy[i+1]});
    std::sort(coords.begin(),coords.end(),[](const CatalogueXY& a,const CatalogueXY& b){return a.x<b.x;});
    std::lock_guard<std::mutex> lock(legendMutex);queuedCatalogue.swap(coords);catalogueChanged=true;
}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudMapOverlay_nativeCatalogue(JNIEnv* env,jobject self,jfloatArray data){Java_com_multirium_mobile_gui_main_1menu_MenuMap_syncNativeCatalogue(env,self,data);}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_clearLegacyWaypoint(JNIEnv*,jobject) {
    CGame::PostToMainThread([](){GPS::Set(CVector(0,0,0),false);});
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_nativeCustomPointer(JNIEnv*,jobject){return customPointer.load(std::memory_order_acquire);}
extern "C" JNIEXPORT jboolean JNICALL Java_com_multirium_mobile_gui_hud_HudMapOverlay_nativeCustomPointer(JNIEnv*,jobject){return customPointer.load(std::memory_order_acquire);}

void CPauseMenu::InjectHooks() {
#if !VER_x32
    CHook::InlineHook("_Z14Menu_MapRenderv", MapRenderWithLegend, &MapRenderOriginal);
    radarTraces=reinterpret_cast<const unsigned char*>(CHook::getSym("_ZN6CRadar13ms_RadarTraceE"));
    if(radarTraces)CHook::InlineHook("_ZN6CRadar13DrawCoordBlipEihif", DrawCoordBlipWithLegend, &DrawCoordBlipOriginal);
    // Suppress only the two verified player-sprite call sites. No global
    // radar hooks: custom pointers are drawn by the existing Kotlin overlays.
    const auto here=g_libGTASA+0x52637c, player=g_libGTASA+0x524614;
    if(*reinterpret_cast<const uint32_t*>(here)==0x9400000fu && *reinterpret_cast<const uint32_t*>(player)==0x94000769u){
        CHook::Write(here,uint32_t(0xd503201fu));CHook::Write(player,uint32_t(0xd503201fu));
        customPointer.store(true,std::memory_order_release);
    }else Log("[MAP103] native pointer retained: engine instructions differ");
#endif
    uintptr_t *setting = (uintptr_t *) (g_libGTASA + (VER_x32 ? 0x6E03FC : 0x8BEB38));
    CHook::Write(g_libGTASA + (VER_x32 ? 0x6E03FC : 0x8BEB38), &CPauseMenu::Settings);
    CPauseMenu::Settings = reinterpret_cast<Setting *>(setting);

    CHook::RET(OBFUSCATE("_ZN10MobileMenu10DrawSpriteEP9RwTextureP9CVector2DS3_P5CRGBA")); // MobileMenu::DrawSprite
    CHook::RET(OBFUSCATE("_ZN10MobileMenu10DrawSpriteEP9RwTexture5CRGBA9CVector2DS3_")); // MobileMenu::DrawSprite
    CHook::RET(OBFUSCATE("_ZN10MobileMenu10DrawSpriteEP9RwTexture5CRGBA9CVector2DS3_S3_S3_")); // MobileMenu::DrawSprite
    CHook::RET(OBFUSCATE("_ZN10MenuScreen10DrawSpriteEP9RwTexture5CRGBA9CVector2DS3_S3_S3_")); // MenuScreen::DrawSprite

    CHook::RET(OBFUSCATE("_ZN6CRadar10DrawLegendEiii")); // CRadar::DrawLegend
    CHook::RET(OBFUSCATE("_ZN10MenuScreen6OnBackEv")); // MenuScreen::OnBack
    CHook::RET(OBFUSCATE("_ZN10MenuScreen8DrawBackEb")); // MenuScreen::DrawBack
    CHook::RET(OBFUSCATE("_ZN14MainMenuScreen6OnBackEv")); // MainMenuScreen::OnBack
    CHook::RET(OBFUSCATE("_Z12ScreenToMenuRK9CVector2D")); // ScreenToMenu
    CHook::RET(OBFUSCATE("_ZN10MobileMenu6UnloadEv")); // MobileMenu::Unload
    CHook::RET(OBFUSCATE("_ZN10MobileMenu15PrepareToRenderEv")); // MobileMenu::PrepareToRender
    CHook::RET(OBFUSCATE("_ZN10MenuScreen8DrawQuadE9CVector2DS0_P5CRGBA")); // MobileMenu::DrawQuad
    CHook::RET(OBFUSCATE("_ZN10MenuScreen10DrawSliderE9CVector2DS0_fbhb")); // MobileMenu::DrawSlider
    CHook::RET(OBFUSCATE("_ZN14MainMenuScreen11AddAllItemsEv")); // MainMenuScreen::AddAllItems
#if VER_x32
    CHook::NOP(g_libGTASA + 0x2AB4A6, 2);
#else
    CHook::NOP(g_libGTASA + 0x36A190, 1);

    CHook::NOP(g_libGTASA + 0x36A090, 1); // темный фон снизу (для надписей городов)

    // скорость увелечения карты
    //CHook::WriteMemory(g_libGTASA + 0x368F38, "\x00\x00\xF0\x41", 4);  // 12.0f

    // map zoom max
    // default: 1100.0f
 //   CHook::WriteMemory(g_libGTASA + 0x368F7C, "\x00\x80\xBB\x44", 4); // 1500.0f
  //  CHook::WriteMemory(g_libGTASA + 0x368F88, "\x00\x80\xBB\x44", 4); // 1500.0f
  //  CHook::WriteMemory(g_libGTASA + 0x368F80, "\x00\x80\xBB\x44", 4); // 1500.0f



    uintptr_t viski_addr[] = {
            0x369CF8, 0x369CFC, 0x369D08,
            0x369D4C, 0x369D50, 0x369D5C,
            0x369DB0, 0x369DB4, 0x369DB8,
            0x369DF4, 0x369E10, 0x369E14,
            0x369E3C, 0x369E40, 0x369E50,
            0x369E7C, 0x369E80, 0x369E9C,
            0x369D84, 0x369D90
    };

    const char* viski_src[] = {
            "\x01\x00\x80\x52", // mov w1, #0x0
            "\x62\x13\x80\x52", // mov w2, #0x9b
            "\xC3\x1D\x80\x52", // mov w3, #0xee
            "\x01\x00\x80\x52",
            "\x62\x13\x80\x52",
            "\xC3\x1D\x80\x52",
            "\x01\x00\x80\x52",
            "\x62\x13\x80\x52",
            "\xC3\x1D\x80\x52",
            "\x01\x00\x80\x52",
            "\x62\x13\x80\x52",
            "\xC3\x1D\x80\x52",
            "\x01\x00\x80\x52",
            "\x62\x13\x80\x52",
            "\xC3\x1D\x80\x52",
            "\x01\x00\x80\x52",
            "\x62\x13\x80\x52",
            "\xC3\x1D\x80\x52",
            "\xA1\x00\x80\x52", // mov w1, #0x5
            "\xC1\x00\x80\x52"  // mov w1, #0x6
    };

    for (int i = 0; i < 20; i++) {
        CHook::WriteMemory(g_libGTASA + viski_addr[i], viski_src[i], 4);
    }
#endif

    CHook::RET(OBFUSCATE("_Z11BackPressedv"));

    CHook::InlineHook("_ZN15CTouchInterface12LoadFromFileEPKcb", CTouchInterface_LoadFromFile_hooked, &CTouchInterface_LoadFromFile);
}

void openMap() {
    MobileMenu& gMobileMenu1 = *(MobileMenu*)(g_libGTASA + (VER_x32 ? 0x6E0074 : 0x8BE780));
    gMobileMenu1.isMapMode = true;
    MobileMenu::InitForPause_orig(&gMobileMenu1);
}

void closeMap() {
    MobileMenu& gMobileMenu1 = *(MobileMenu*)(g_libGTASA + (VER_x32 ? 0x6E0074 : 0x8BE780));
    CHook::CallFunction<uint64_t>("_ZN10MobileMenu4ExitEv", &gMobileMenu1);
    CTimer::m_UserPause = false;
    pJavaWrapper->SetPauseState(true);
    pGame->DisplayHUD(true);  // ← ДОБАВИТЬ ЭТУ СТРОЧКУ
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_main_1menu_MainMenu_exit(JNIEnv *env, jclass clazz) {
    // TODO: implement exit()

    if ( pJavaWrapper ) {
        pJavaWrapper->SetPauseState(false);
    }

    CHook::CallFunction<void>(OBFUSCATE("_Z20Menu_SwitchOffToGamev"));
    //pGame->FindPlayerPed()->TogglePlayerControllable(true);
    pGame->FindPlayerPed()->ToggleControllable(true);
    pGame->DisplayHUD(true);
    CTimer::ms_fTimeScale = 1.0f;
    CPauseMenu::bIsShow = false;
    CLocalPlayer::m_bDontSendSync = false;
}

extern "C"
JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_toggleMap(JNIEnv* env, jobject thiz, jboolean toggle) {
    if (toggle) {
        {std::lock_guard<std::mutex> lock(legendMutex);legendSnapshot.clear();legendGestures.clear();groundRequest=groundResult=0;clearLegacy=false;}
        legendOpen.store(true,std::memory_order_release);
        CGame::PostToMainThread(openMap);
    } else {
        legendOpen.store(false,std::memory_order_release);
        CGame::PostToMainThread([]() {
            closeMap();
            if (pGame) {
                pGame->DisplayHUD(true);
            }
        });
    }
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_main_1menu_utils_SettingGameButtonUtil_updateGameButton(JNIEnv *env,
                                                                                 jclass clazz,
                                                                                 jint id, jfloat x,
                                                                                 jfloat y,
                                                                                 jfloat width,
                                                                                 jfloat height) {
    // TODO: implement updateGameButton()

    if(id <= 190) {
    //    Log(OBFUSCATE("new Widget: %d, X: %f, Y: %f, size: %f"), id, x, y, width);

        if (!CTouchInterface::m_pWidgets[id]) return;
        CTouchInterface::m_pWidgets[id]->m_fOriginX = x;
        CTouchInterface::m_pWidgets[id]->m_fOriginY = y;
        CTouchInterface::m_pWidgets[id]->m_fScaleX = width;
        CTouchInterface::m_pWidgets[id]->m_fScaleY = height;

    }
}
void ApplyFPSPatch(uint8_t fps);
extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_main_1menu_utils_SettingMenuUtil_updateMenuParam(JNIEnv *env, jclass clazz,
                                                                          jint id, jint value) {
    // TODO: implement updateMenuParam()

    // Keep the engine in the same visual/material mode as the known-good High
    // option. The user's low/medium choice stays in graphic_settings.json and
    // is used by NextGen's live shader cost tier.
    if (id == 0) {
        if (!NextGenGraphics::ApplyMenuParam(id, value) || !CPauseMenu::Settings) return;
        CPauseMenu::Settings[0].value = 3;
        Log("NextGen visuals: selected=%d native=3 (live cost tier)", value);
        return;
    }
    if (id >= 50) { NextGenGraphics::ApplyMenuParam(id, value); return; }
    if(id >= 0 && id <= 49) {
      //  Log(OBFUSCATE("new settings: id: %d value: %d \n old settings: id: %d value: %d"), id, value, id, CPauseMenu::Settings[id].value);
        CPauseMenu::Settings[id].value = value;
        if(id==1||id==2)Log("[TEXTURE][GFX] native menu %s=%d",id==1?"resolution":"drawDistance",value);

        switch (id) {
            case 2:
                *(float *) (g_libGTASA + (VER_x32 ? 0x6AAD54 : 0x886364)) = (float) ((float) ((float) CPauseMenu::Settings[2].value * 0.875f) * 0.01f) + 0.875f;
                break;
            case 11:
                CHook::CallFunction<void>(OBFUSCATE("_Z23Menu_ApplyAudioSettingsv"));
                break;
            case 39:
                if (value >= 30 && value <= 240) ApplyFPSPatch(static_cast<uint8_t>(value));
                break;
        }
    }
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_multirium_mobile_gui_main_1menu_utils_SettingMenuUtil_isLiveShaderBridgeReady(JNIEnv*, jclass) {
    return NextGenGraphics::LiveShaderBridgeReady() ? JNI_TRUE : JNI_FALSE;
}
