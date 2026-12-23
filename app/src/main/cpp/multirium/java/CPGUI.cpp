#include "CHud.h"
#include <jni.h>
#include <thread>
#include <chrono>
#include "main.h"
#include "game/core/game.h"
#include "net/netgame.h"
#include "java/jniutil.h"
#include "settings.h"
#include "CSpeedometr.h"

extern CNetGame* pNetGame;
extern CJavaWrapper *g_pJavaWrapper;
extern CGame *pGame;


extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_Planet_Planetgui_nativeSendClick(JNIEnv *env, jobject thiz,
                                                                    jint id) {
    // TODO: implement nativeSendClick()

    switch (id) {
        case CHud::BUTTON_MENU: {
            pNetGame->SendChatCommand("/google");
            break;
        }
    }
}