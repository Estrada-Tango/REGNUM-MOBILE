//
// Created by viski on 28.03.2025.
//
#include "CChat.h"
#include <jni.h>

#include "main.h"

#include "game/core/game.h"
#include "game/graphics/sky/SkyEngine.h"
#include "game/graphics/nextgen/PostProcess.h"
#include "game/renderer/Shadows.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include "net/netgame.h"
#include "java/jniutil.h"
#include "settings.h"
#include "vendor/armhook/patch.h"


extern CNetGame* pNetGame;
extern CJavaWrapper *g_pJavaWrapper;
extern CGame *pGame;
extern CGUI *pGUI;

bool  CChat::bIsShow = false;
jobject CChat::thiz = nullptr;

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_chat_Chat_nativeInit(JNIEnv *env, jobject thiz) {
    // TODO: implement nativeInit()

    CChat::thiz = env->NewGlobalRef(thiz);
}

// -------------- CHAT START -----------------
void CChat::AddChatMessage(const char msg[], uint32_t textcolor)
{
    if(!thiz)return;

    char msg_utf[1024];
    cp1251_to_utf8(msg_utf, msg);

    JNIEnv* env = CJavaWrapper::GetEnv();

    jstring jmsg = env->NewStringUTF(msg_utf);

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID AddChatMessage = env->GetMethodID(clazz, "AddChatMessage", "(Ljava/lang/String;I)V");

    env->CallVoidMethod(thiz, AddChatMessage, jmsg, textcolor);
    env->DeleteLocalRef(jmsg);
}
bool CChat::bIsShowChat = true;
void CChat::ToggleChat(bool toggle){
    bIsShowChat = toggle;

    JNIEnv* env = CJavaWrapper::GetEnv();

    jclass clazz = env->GetObjectClass(thiz);
    jmethodID ToggleChat = env->GetMethodID(clazz, "ToggleChat" , "(Z)V");
    env->CallVoidMethod(thiz, ToggleChat, toggle);
}
extern CJavaWrapper *pJavaWrapper;
bool WebCommands(const char str[])
{
    if (strcmp(str, "/web"));
    {
        if (pJavaWrapper)
            pJavaWrapper->SetInterfaceWebUI("https://bkuzn.ru/");
        return true;
    }
    return false;
}
void ApplyFPSPatch(uint8_t fps);
bool ProcessLocalCommands(const char str[])
{
    if (std::strncmp(str, "/fpslimit", 9) == 0 && (str[9] == '\0' || str[9] == ' ')) {
        char* end = nullptr;
        errno = 0;
        const long fps = std::strtol(str + 9, &end, 10);
        if (errno == ERANGE || end == str + 9 || *end != '\0' || fps < 30 || fps > 240) {
            CChat::AddChatMessage("[Graphics] Usage: /fpslimit 60 (30-240)", 0xFFFFFFFFu);
        } else {
            ApplyFPSPatch(static_cast<uint8_t>(fps));
            CChat::AddChatMessage("[Graphics] FPS cap requested; check HUD / logcat", 0xFFFFFFFFu);
        }
        return true;
    }
    if (std::strcmp(str, "/shadowson") == 0 || std::strcmp(str, "/shadowsoff") == 0 ||
        std::strcmp(str, "/shadowsauto") == 0) {
        const int mode = std::strcmp(str, "/shadowson") == 0 ? 1 :
                         std::strcmp(str, "/shadowsoff") == 0 ? 0 : -1;
        const bool ready = CShadows::SetSoftShadowMode(mode);
        CChat::AddChatMessage(!ready ? "[Graphics] Soft shadow hook unavailable; native shadows unchanged" :
            mode == 0 ? "[Graphics] Soft projected shadows OFF" : mode == 1 ?
            "[Graphics] Soft projected shadows ON (if NextGen enabled)" :
            "[Graphics] Soft shadows INI defaults", 0xFFFFFFFFu);
        return true;
    }
    if (std::strcmp(str, "/gfxon") == 0 || std::strcmp(str, "/gfxoff") == 0 ||
        std::strcmp(str, "/gfxgrade") == 0 || std::strcmp(str, "/gfxaa") == 0 ||
        std::strcmp(str, "/gfxauto") == 0) {
        const int mode = std::strcmp(str, "/gfxon") == 0 ? 3 :
                         std::strcmp(str, "/gfxoff") == 0 ? 0 :
                         std::strcmp(str, "/gfxgrade") == 0 ? 1 :
                         std::strcmp(str, "/gfxaa") == 0 ? 2 : -1;
        NextGenGraphics::SetPostProcessMode(mode);
        CChat::AddChatMessage(mode==0 ? "[Graphics] Postprocess OFF" :
            mode==1 ? "[Graphics] Color grading only" : mode==2 ? "[Graphics] FXAA only" :
            mode==3 ? "[Graphics] Color grading + FXAA" : "[Graphics] INI defaults", 0xFFFFFFFFu);
        return true;
    }
    if (std::strcmp(str, "/skyraw") == 0) {
        SkyEngine::SetQualityMode(0);
        CChat::AddChatMessage("[SkyBox] Raw panorama (no extra smoothing)", 0xFFFFFFFFu);
        return true;
    }
    if (std::strcmp(str, "/skysmooth") == 0) {
        SkyEngine::SetQualityMode(1);
        CChat::AddChatMessage("[SkyBox] Gentle smoothing enabled", 0xFFFFFFFFu);
        return true;
    }
    if (std::strcmp(str, "/skytest") == 0) {
        SkyEngine::SetQualityMode(2);
        CChat::AddChatMessage("[SkyBox] Texture-free gradient test. /skysmooth to restore", 0xFFFFFFFFu);
        return true;
    }
    if (std::strcmp(str, "/skyditheron") == 0 || std::strcmp(str, "/skyditheroff") == 0) {
        const bool on = std::strcmp(str, "/skyditheron") == 0;
        SkyEngine::SetSkyDither(on);
        CChat::AddChatMessage(on ? "[SkyBox] Dithering on (sky only)" : "[SkyBox] Dithering off (sky only)", 0xFFFFFFFFu);
        return true;
    }
    if (std::strcmp(str, "/skyboxauto") == 0 || std::strcmp(str, "/skybox0") == 0) {
        SkyEngine::SetManualTexture(0);
        CChat::AddChatMessage("[SkyBox] Automatic time and weather", 0xFFFFFFFFu);
        return true;
    }
    if (std::strncmp(str, "/skybox", 7) == 0 && std::strlen(str) == 8 &&
        str[7] >= '1' && str[7] <= '7') {
        const int index = str[7] - '0';
        SkyEngine::SetManualTexture(index);
        char message[80]{};
        std::snprintf(message, sizeof(message), "[SkyBox] Panorama %d selected", index);
        CChat::AddChatMessage(message, 0xFFFFFFFFu);
        return true;
    }
    if (strcmp(str, "/neonrgb") == 0)
    {
        CVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
        if(!pVehiclePool) return true;

        auto pVeh = pNetGame->GetVehiclePool()->GetAt(pVehiclePool->FindIDFromGtaPtr(pGame->FindPlayerPed()->GetGtaVehicle()));
        if (!pVeh)
            return true;
        if (!pGame->FindPlayerPed()->IsInVehicle()) {
            pGUI->AddDebugMessage("[NEON] Вы должны находиться в машине!");
            return true;
        }
        //pVeh->neonColor.r = static_cast<uint8_t>(r);
        //pVeh->neonColor.g = static_cast<uint8_t>(g);
        //pVeh->neonColor.b = static_cast<uint8_t>(b);

        pVeh->neonType = static_cast<CVehicle::eNeonTypes>(2);

        pVeh->m_bShadow = true;
        return true;
    }
    /*bool a = true;
    if (strstr(str, "/timecyc"))
    {
        if(a) {
            Log("show");
            a = false;
            st.isShouldBeShown == true;
        } else {
            Log("hide");
            a = true;
            st.isShouldBeShown == false;
        }

        return true;
    }*/
    if (strcmp(str, "/neon") == 0)
    {
        int r, g, b;
        if (sscanf(str, "/neon %d %d %d", &r, &g, &b) != 3)
        {
            pGUI->AddDebugMessage("[NEON] Используйте: /neon [r] [g] [b]");
            return true;
        }
        CVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
        if(!pVehiclePool) return true;

        auto pVeh = pNetGame->GetVehiclePool()->GetAt(pVehiclePool->FindIDFromGtaPtr(pGame->FindPlayerPed()->GetGtaVehicle()));
        if (!pVeh)
            return true;
        if (!pGame->FindPlayerPed()->IsInVehicle()) {
            pGUI->AddDebugMessage("[NEON] Вы должны находиться в машине!");
            return true;
        }
        pVeh->neonColor.r = static_cast<uint8_t>(r);
        pVeh->neonColor.g = static_cast<uint8_t>(g);
        pVeh->neonColor.b = static_cast<uint8_t>(b);

        pVeh->neonType = static_cast<CVehicle::eNeonTypes>(1);

        pVeh->m_bShadow = true;
        return true;
    }
    return false;
}
extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_chat_Chat_nativeSendChatMessage(JNIEnv *env, jobject thiz, jbyteArray str) {
    // TODO: implement nativeSendChatMessage()

    jbyte* pMsg = env->GetByteArrayElements(str, nullptr);
    jsize length = env->GetArrayLength(str);

    if (!pMsg) return;
    std::string szStr((char*)pMsg, length);
    env->ReleaseByteArrayElements(str, pMsg, JNI_ABORT);

    if (pNetGame) {
        if (!szStr.empty()) {
            if (szStr[0] == '/')
                if (ProcessLocalCommands(szStr.c_str())) {
                    return;
                }
            if (szStr[0] == '/')
                pNetGame->SendChatCommand(szStr.c_str());
            else
                pNetGame->SendChatMessage(szStr.c_str());
        }
    }
}
// -------------- CHAT END -----------------
#include <vector>
extern "C" JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_network_TabGui_nativeRefresh(JNIEnv* env,jobject self,jint generation) {
 jobject callback=env->NewGlobalRef(self);if(!callback)return;
 CGame::PostToMainThread([callback,generation](){
 JNIEnv* e=CJavaWrapper::GetEnv();if(!e)return;std::vector<std::string> names;std::vector<jint> data;
 bool connected=pNetGame&&pNetGame->GetGameState()==GAMESTATE_CONNECTED&&pNetGame->GetPlayerPool();
 if(connected){auto pool=pNetGame->GetPlayerPool();pNetGame->UpdatePlayerScoresAndPings();auto add=[&](int id,const char* name,int score,int ping,uint32_t color){char utf[4*(MAX_PLAYER_NAME+1)]={};cp1251_to_utf8(utf,name);names.emplace_back(utf);data.push_back(id);data.push_back(score);data.push_back(ping);data.push_back((jint)(0xff000000u|(color>>8)));};int local=pool->GetLocalPlayerID();if(local>=0&&local<MAX_PLAYERS&&pool->GetLocalPlayer())add(local,pool->GetLocalPlayerName(),pool->GetLocalPlayerScore(),pool->GetLocalPlayerPing(),pool->GetLocalPlayer()->GetPlayerColorAsRGBA());for(int i=0;i<MAX_PLAYERS;i++){if(i==local||!pool->GetSlotState(i))continue;auto remote=pool->GetAt(i);if(remote)add(i,pool->GetPlayerName(i),pool->GetPlayerScore(i),pool->GetPlayerPing(i),remote->GetPlayerColor());}}
 jclass cls=e->GetObjectClass(callback);jmethodID method=e->GetMethodID(cls,"onNativePlayers","(IZ[Ljava/lang/String;[I)V");jclass sc=e->FindClass("java/lang/String");jobjectArray strings=e->NewObjectArray(names.size(),sc,nullptr);jintArray ints=e->NewIntArray(data.size());if(strings&&ints&&method){for(size_t i=0;i<names.size();i++){jstring name=e->NewStringUTF(names[i].c_str());if(!name)break;e->SetObjectArrayElement(strings,i,name);e->DeleteLocalRef(name);}if(!data.empty())e->SetIntArrayRegion(ints,0,data.size(),data.data());if(!e->ExceptionCheck())e->CallVoidMethod(callback,method,generation,(jboolean)connected,strings,ints);}if(e->ExceptionCheck())e->ExceptionClear();if(strings)e->DeleteLocalRef(strings);if(ints)e->DeleteLocalRef(ints);if(sc)e->DeleteLocalRef(sc);if(cls)e->DeleteLocalRef(cls);e->DeleteGlobalRef(callback);
 });
}
