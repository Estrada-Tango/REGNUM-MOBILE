#include "CSpeedometr.h"
#include "main.h"
#include "game/core/game.h"
#include "net/netgame.h"
#include "java/jniutil.h"

extern CNetGame *pNetGame;

// Called on game thread by the native widget hooks and speedometer.
bool AxiomEngineStartRequired(CPlayerPed* ped) {
    if (!pNetGame || !ped || !ped->IsInVehicle() || ped->IsAPassenger()) return false;
    CVehicle* vehicle = ped->GetCurrentVehicle();
    if (!vehicle || !vehicle->m_pVehicle || vehicle->m_pVehicle->IsSubBMX()) return false;
    return vehicle->m_iEngineState == 0 || (vehicle->m_iEngineState != 1 && !vehicle->m_pVehicle->m_nVehicleFlags.bEngineOn);
}

jclass  CSpeedometr::clazz = nullptr;
jobject CSpeedometr::thiz = nullptr;
bool    CSpeedometr::bIsShow = false;
float   CSpeedometr::fFuel = 0.0f;
int     CSpeedometr::iMilliage = -1;

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_speedometr_Speedometr_nativeInit(JNIEnv *env, jobject thiz) {
    CSpeedometr::thiz = env->NewGlobalRef(thiz);
}

void CSpeedometr::show() {
    if (CSpeedometr::bIsShow) return;

    JNIEnv *env = CJavaWrapper::GetEnv();

    jmethodID method = env->GetMethodID(CSpeedometr::clazz, "show", "()V");
    env->CallVoidMethod(CSpeedometr::thiz, method);
    CSpeedometr::bIsShow = true;
}

void CSpeedometr::tempToggle(bool toggle) {
    if (CSpeedometr::thiz == nullptr) return;
    CSpeedometr::bIsShow = toggle;

    JNIEnv *env = CJavaWrapper::GetEnv();

    jmethodID method = env->GetMethodID(clazz, "tempToggle", "(Z)V");
    env->CallVoidMethod(CSpeedometr::thiz, method, toggle);
}

void CSpeedometr::hide() {
    if (CSpeedometr::thiz == nullptr) return;
    JNIEnv *env = CJavaWrapper::GetEnv();

    jmethodID method = env->GetMethodID(clazz, "hide", "()V");
    env->CallVoidMethod(CSpeedometr::thiz, method);

    CSpeedometr::bIsShow = false;
}

void CSpeedometr::updateFuel(float fuel) {
    CSpeedometr::fFuel = fuel;
}

void CSpeedometr::update() {
    if (CSpeedometr::thiz == nullptr || !pNetGame || !pNetGame->GetPlayerPool()) return;
    JNIEnv *env = CJavaWrapper::GetEnv();

    CLocalPlayer *pPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (!pPlayer) return;

    CPlayerPed *pPed = pPlayer->GetPlayerPed();
    if (!pPed) return;

    if (!pPed->IsInVehicle()) return;

    CVehicle *pVehicle = pPed->GetCurrentVehicle();
    if (!pVehicle || !pVehicle->m_pVehicle) return;
    const bool startRequired = AxiomEngineStartRequired(pPed);
    jmethodID method = env->GetMethodID(clazz, "update", "(IIIIIZ)V");
    env->CallVoidMethod(
            CSpeedometr::thiz,
            method,
            (int)CSpeedometr::fFuel,
            (int)pVehicle->GetHealth(),
            pVehicle->m_iEngineState,
            (int)pVehicle->m_iLightState,
            (int)pVehicle->m_bDoorsLocked,
            (jboolean)startRequired
    );

    jmethodID mileageMethod = env->GetMethodID(clazz, "updateMileage", "(J)V");
    if (mileageMethod) env->CallVoidMethod(CSpeedometr::thiz, mileageMethod, (jlong)CSpeedometr::iMilliage);
    CSpeedometr::updateSpeed();
    CSpeedometr::updateTurn(pVehicle->m_iTurnState != TURN_OFF && pVehicle->m_bIsTurnLight);
}

void CSpeedometr::updateSpeed() {
    if (CSpeedometr::thiz == nullptr) return;
    JNIEnv *env = CJavaWrapper::GetEnv();

    CLocalPlayer *pPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (!pPlayer) return;

    CPlayerPed *pPed = pPlayer->GetPlayerPed();
    if (!pPed) return;

    if (!pPed->IsInVehicle()) return;

    CVehicle *pVehicle = pPed->GetCurrentVehicle();

    jmethodID method = env->GetMethodID(clazz, "updateSpeed", "(I)V");
    if (!pVehicle || !pVehicle->m_pVehicle) return;
    auto vecSpeed = pVehicle->m_pVehicle->GetMoveSpeed();
    auto speed = std::sqrt(vecSpeed.x * vecSpeed.x + vecSpeed.y * vecSpeed.y + vecSpeed.z * vecSpeed.z) * 179.1f;

    env->CallVoidMethod(
            CSpeedometr::thiz,
            method,
            (int)speed
    );
}

void CSpeedometr::updateTurn(bool isTurn) {
    if (CSpeedometr::thiz == nullptr) return;

    JNIEnv *env = CJavaWrapper::GetEnv();

    CLocalPlayer *pPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (!pPlayer) return;

    CPlayerPed *pPed = pPlayer->GetPlayerPed();
    if (!pPed) return;

    if (!pPed->IsInVehicle()) return;

    CVehicle *pVehicle = pPed->GetCurrentVehicle();

    static int lastState = -1;
    static bool lastIsTurn = false;
    static CVehicle* lastVehicle = nullptr;

    if (!pVehicle || !pVehicle->m_pVehicle) return;
    int currentState = pVehicle->m_iTurnState;
    bool currentIsTurn = isTurn;

    if (lastVehicle != pVehicle || lastState != currentState || lastIsTurn != currentIsTurn) {
        lastVehicle = pVehicle;
        jmethodID method = env->GetMethodID(clazz, "updateTurn", "(ZI)V");
        env->CallVoidMethod(
                CSpeedometr::thiz,
                method,
                currentIsTurn,
                currentState
        );
        lastState = currentState;
        lastIsTurn = currentIsTurn;
    }
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_gui_speedometr_Speedometr_nativeSendClick(JNIEnv *env, jobject thiz, jint id) {
    if (!pNetGame || !pNetGame->GetPlayerPool()) return;
    CLocalPlayer *pPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (!pPlayer) return;

    CPlayerPed *pPed = pPlayer->GetPlayerPed();
    if (!pPed) return;

    if (!pPed->IsInVehicle()) return;

    CVehicle *pVehicle = pPed->GetCurrentVehicle();
    if (!pVehicle) return;

    if (pPed->IsAPassenger()) return;
    switch (id) {
        case CSpeedometr::BUTTON_ENGINE: {
            pNetGame->SendChatCommand("/e");

            break;
        }
        case 7: {
            pNetGame->SendChatCommand("/engineon");
            break;
        }
        case CSpeedometr::BUTTON_LIGHT: {
            pVehicle->m_iLightState = (pVehicle->m_iLightState == 1) ? 0 : 1;
            break;
        }
        case CSpeedometr::BUTTON_FAR: {
            pNetGame->SendChatCommand("/l");
            pVehicle->m_iLightState = (pVehicle->m_iLightState == 1) ? 0 : 1;
            break;
        }
        case CSpeedometr::BUTTON_DOOR: {
            pNetGame->SendChatCommand("/lk");
            pVehicle->m_bDoorsLocked = (pVehicle->m_bDoorsLocked == 1) ? 0 : 1;
            break;
        }
        case CSpeedometr::BUTTON_TURN_LEFT: {
            if (pVehicle->m_iTurnState == eTurnState::TURN_LEFT) {
                pVehicle->m_iTurnState = eTurnState::TURN_OFF;
                pVehicle->m_bIsTurnLight = false;
            } else {
                pVehicle->m_iTurnState = eTurnState::TURN_LEFT;
                pVehicle->m_iTickTurnLight = 0;
            }
            break;
        }
        case CSpeedometr::BUTTON_TURN_RIGHT: {
            if (pVehicle->m_iTurnState == eTurnState::TURN_RIGHT) {
                pVehicle->m_iTurnState = eTurnState::TURN_OFF;
                pVehicle->m_bIsTurnLight = false;
            } else {
                pVehicle->m_iTurnState = eTurnState::TURN_RIGHT;
                pVehicle->m_iTickTurnLight = 0;
            }
            break;
        }
        case CSpeedometr::BUTTON_TURN_ALL: {
            if (pVehicle->m_iTurnState == eTurnState::TURN_ALL) {
                pVehicle->m_iTurnState = eTurnState::TURN_OFF;
                pVehicle->m_bIsTurnLight = false;
            } else {
                pVehicle->m_iTurnState = eTurnState::TURN_ALL;
                pVehicle->m_iTickTurnLight = 0;
            }
            break;
        }
    }

    CSpeedometr::update();
}