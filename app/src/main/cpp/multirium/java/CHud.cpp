#include "CHud.h"
#include <jni.h>
#include <thread>
#include <chrono>
#include <mutex>
#include <cmath>
#include <atomic>
#include "game/core/FirstPersonCamera.h"
#include "java/CDialog.h"
#include "java/CPauseMenu.h"
#include <cstddef>
#include "game/core/widgets/WidgetGta.h"
#include "vendor/armhook/patch.h"
#include "game/fakerw/RenderWare.h"
#include "main.h"
#include "game/core/game.h"
#include "net/netgame.h"
#include "java/jniutil.h"
#include "settings.h"
#include "CSpeedometr.h"

extern CNetGame* pNetGame;
extern CJavaWrapper *g_pJavaWrapper;
extern CGame *pGame;

bool CHud::bIsShow = false;
jobject CHud::thiz = nullptr;
int CHud::iWantedLevel = 0;
int CHud::iLocalMoney = 0;
namespace {
std::mutex radarBoundsMutex;
float radarBounds[4] = {0.f, 0.f, 0.f, 0.f};
}
static_assert(VER_x32 || offsetof(CWidgetGta, m_RectScreen) == 0x2c, "Radar screen rectangle layout");
bool CHud::ApplyRadarBounds(CWidgetGta* widget) {
    if (!widget || !RsGlobal || RsGlobal->screenWidth <= 0 || RsGlobal->screenHeight <= 0) return false;
    std::lock_guard<std::mutex> lock(radarBoundsMutex);
    if (radarBounds[2] <= radarBounds[0] || radarBounds[3] <= radarBounds[1]) return false;
    const float w = RsGlobal->screenWidth, h = RsGlobal->screenHeight;
    // Android supplies screen-space minY/maxY. GTA CRect stores maxY in top
    // and minY in bottom, even for screen-space rectangles.
    const CRect rect(radarBounds[0] * w, radarBounds[1] * h,
                     radarBounds[2] * w, radarBounds[3] * h);
    // SetScreenRect also updates the origin, scale and padded touch rectangle.
    // CoordsAreInsideWidget uses these fields for circular radar hit testing.
    CHook::CallFunction<void>("_ZN7CWidget13SetScreenRectERK5CRect", widget, &rect);
    return true;
}

static jmethodID jUpdateHudInfo = nullptr;
static jmethodID jUpdateAmmo = nullptr;
static std::thread* ammoThread = nullptr;
static bool ammoThreadRunning = false;

static void AmmoUpdateLoop() {
    while (ammoThreadRunning) {
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        if (CHud::bIsShow) {
            JNIEnv* env = g_pJavaWrapper->GetEnv();
            if (env && jUpdateAmmo) {
                CHud::UpdateAmmo();
            }
        }
    }
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_hud_HudManager_HudInit(JNIEnv *env, jobject thiz) {
    CHud::thiz = env->NewGlobalRef(thiz);
    jUpdateHudInfo = env->GetMethodID(env->GetObjectClass(thiz), "UpdateHudInfo", "(II)V");
    jUpdateAmmo = env->GetMethodID(env->GetObjectClass(thiz), "UpdateAmmo", "(III)V");

    if (!ammoThreadRunning) {
        ammoThreadRunning = true;
        ammoThread = new std::thread(AmmoUpdateLoop);
    }
}


void CHud::toggleAll(bool toggle, bool isChat) {
    if(toggle == bIsShow) return;
    bIsShow = toggle;

    JNIEnv *env = CJavaWrapper::GetEnv();
    if(!env) return;

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID method = env->GetMethodID(clazz, "toggleAll", "(ZZ)V");
    if(method) env->CallVoidMethod(thiz, method, toggle, isChat);
}

void CHud::UpdateHudInfo() {
    if(!bIsShow) return;

    static int tick = 0;
    if(++tick < 20) return;
    tick = 0;

    CPlayerPed* pPed = pGame->FindPlayerPed();
    if(!pPed || !pPed->m_pPed) return;

    JNIEnv* env = CJavaWrapper::GetEnv();
    if(!env || !jUpdateHudInfo) return;

    env->CallVoidMethod(thiz, jUpdateHudInfo, (int)pPed->GetHealth(), (int)pPed->GetArmour());
}

void CHud::UpdateAmmo() {
    if(!bIsShow) return;

    CPlayerPed* pPed = pGame->FindPlayerPed();
    if(!pPed || !pPed->m_pPed) return;

    int activeSlot = pPed->m_pPed->m_nActiveWeaponSlot;
    if(activeSlot < 0 || activeSlot >= 13) return;

    CWeapon* pWeapon = &pPed->m_pPed->m_aWeapons[activeSlot];
    if(!pWeapon) return;

    JNIEnv* env = g_pJavaWrapper->GetEnv();
    if(!env || !jUpdateAmmo) return;

    env->CallVoidMethod(thiz, jUpdateAmmo, (int)pWeapon->dwType, (int)pWeapon->dwAmmo, (int)pWeapon->dwAmmoInClip);
}

void CHud::ForceUpdateAmmo() {
    UpdateAmmo();
}

void CHud::UpdateWanted() {
    JNIEnv* env = CJavaWrapper::GetEnv();
    if(!env) return;

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID method = env->GetMethodID(clazz, "UpdateWanted", "(I)V");
    if(method) env->CallVoidMethod(thiz, method, iWantedLevel);
}

void CHud::UpdateMoney() {
    JNIEnv* env = CJavaWrapper::GetEnv();
    if(!env) return;

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID method = env->GetMethodID(clazz, "updateMoney", "(I)V");
    if(method) env->CallVoidMethod(thiz, method, iLocalMoney);
}

void CHud::toggleGps(bool toggle) {
    JNIEnv* env = CJavaWrapper::GetEnv();
    if(!env) return;

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID method = env->GetMethodID(clazz, "toggleGps", "(Z)V");
    if(method) env->CallVoidMethod(thiz, method, toggle);
}



void CHud::toggleLogo(bool toggle) {
    JNIEnv* env = CJavaWrapper::GetEnv();
    if(!env) return;

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID method = env->GetMethodID(clazz, "toggleLogo", "(Z)V");
    if(method) env->CallVoidMethod(thiz, method, toggle);
}

void CHud::updatePlayerInfo(int id, char *name) {
    if(!name) return;

    JNIEnv* env = g_pJavaWrapper->GetEnv();
    if(!env) return;

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID method = env->GetMethodID(clazz, "updatePlayerInfo", "(Ljava/lang/String;I)V");
    if(!method) return;

    jstring jname = env->NewStringUTF(name);
    env->CallVoidMethod(thiz, method, jname, id);
    env->DeleteLocalRef(jname);
}

extern "C"
JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudManager_alt(JNIEnv *env, jobject thiz) {
    LocalPlayerKeys.bKeys[ePadKeys::KEY_WALK] = true;
}

extern "C"
JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudManager_N(JNIEnv *env, jobject thiz) {
    LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true;
}

extern "C"
JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudManager_SetRadarBgPos(JNIEnv *env, jobject thiz,
                                                                             jfloat x1, jfloat y1, jfloat x2, jfloat y2) {
    if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2)
            || x2 <= x1 || y2 <= y1) return;
    std::lock_guard<std::mutex> lock(radarBoundsMutex);
    radarBounds[0]=x1; radarBounds[1]=y1; radarBounds[2]=x2; radarBounds[3]=y2;
}

extern "C"
JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudManager_nativeBoolShowHud(JNIEnv *env, jobject thiz, jboolean toggle) {
    CHud::bIsShow = toggle;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_hud_HudManager_nativeSendClick(JNIEnv *env, jobject thiz,
                                                                    jint id) {
    // TODO: implement nativeSendClick()

    switch (id) {
        case CHud::BUTTON_MENU: {
            pNetGame->SendChatCommand("/mm");  // не /e
            break;
        }
        case CHud::BUTTON_QUEST: {
            pNetGame->SendChatCommand("/quest");  // не /l
            break;
        }
        case CHud::BUTTON_DROP: {
            pNetGame->SendChatCommand("/cases");  // не /l
            break;
        }
    }
}
namespace {
std::atomic<bool> passengerRequest{false};
VEHICLEID nearestPassengerVehicle(CPlayerPed* ped){
    if(!pNetGame||!ped||!ped->m_pPed||ped->IsDead()||ped->IsInVehicle()||ped->IsInJetpackMode())return INVALID_VEHICLE_ID;
    auto* pool=pNetGame->GetVehiclePool();if(!pool)return INVALID_VEHICLE_ID;
    float best=5.f;VEHICLEID result=INVALID_VEHICLE_ID;
    for(VEHICLEID id=0;id<MAX_VEHICLES;++id){auto* v=pool->GetAt(id);if(!v||!v->m_pVehicle||v->m_bDoorsLocked||!v->m_pVehicle->IsAdded()||v->GetHealth()<=0.f)continue;
        auto* gta=v->m_pVehicle;float d=gta->GetDistanceFromLocalPlayerPed();if(!std::isfinite(d)||d>=best)continue;
        for(unsigned i=0;i<gta->m_nMaxPassengers&&i<8;i++){if(!gta->m_apPassengers[i]){result=id;best=d;break;}}
    }return result;
}
}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudManager_nativePassenger(JNIEnv*,jobject){passengerRequest.store(true);}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudManager_nativeCycleCamera(JNIEnv*,jobject){CFirstPersonCamera::RequestCycle();}
void CHud::ProcessPassenger(CLocalPlayer* local){
    static uint32_t last=0;static bool oldVisible=false;static uint32_t lastEntry=0;
    bool request=passengerRequest.exchange(false);uint32_t now=GetTickCount();
    if(!request&&now-last<90)return;last=now;
    bool allowed=local&&bIsShow&&!local->IsSpectating()&&!CDialog::bIsShow&&!CPauseMenu::bIsShow;
    auto* ped=allowed?local->GetPlayerPed():nullptr;
    VEHICLEID id=nearestPassengerVehicle(ped);bool visible=id!=INVALID_VEHICLE_ID;
    if(visible!=oldVisible&&thiz){JNIEnv* env=CJavaWrapper::GetEnv();if(env){jclass cl=env->GetObjectClass(thiz);jmethodID m=env->GetMethodID(cl,"setPassengerAvailable","(Z)V");if(m)env->CallVoidMethod(thiz,m,(jboolean)visible);env->DeleteLocalRef(cl);oldVisible=visible;}}
    if(request&&visible&&now-lastEntry>1000&&ped->GetActionTrigger()==ACTION_NORMAL){auto* v=pNetGame->GetVehiclePool()->GetAt(id);if(v){lastEntry=now;ped->EnterVehicle(v->m_dwGTAId,true);local->SendEnterVehicleNotification(id,true);}}
}
