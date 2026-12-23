#include "HudPerf.h"
#include <limits>
#include "vendor/raknet/RakNetStatistics.h"
#include "game/core/Timer.h"
#include <GLES2/gl2.h>
#include <android/log.h>
#include <android/asset_manager_jni.h>
#include <mutex>
#include <unordered_map>
#include <atomic>
#include "main.h"
#include "vendor/armhook/patch.h"
#include "game.h"
#include "net/netgame.h"
#include "gui/gui.h"
#include "game/core/textures/TextureDatabase.h"
#include "game/core/textures/TextureDatabaseEntry.h"
#include "game/core/textures/TextureDatabaseRuntime.h"
#include "game/control/Scene.h"
#include "game/renderer/sprite2d.h"
#include "game/peds/PlayerPedGta.h"
#include "game/pools/Pools.h"
#include "java/jniutil.h"
#include "game/modelinfo/ModelInfo.h"
#include "game/core/core/MatrixLink.h"
#include "game/core/core/MatrixLinkList.h"
#include "game/collision/Collision.h"
#include "TxdStore.h"
#include "util/CUtil.h"
#include "game/renderer/Coronas.h"
#include "game/control/multitouch.h"
#include "Streaming.h"
#include "References.h"
#include "VisibilityPlugins.h"
#include "game/animation/AnimManager.h"
#include "FileLoader.h"
#include "CachePaths.h"
#include "game/core/RoadBlockData.h"
#include "CdStreamInfo.h"
#include "game/renderer/Renderer.h"
#include "CrossHair.h"
#include "World.h"
#include "Clock.h"
#include "game/renderer/Clouds.h"
#include "game/renderer/Weather.h"
#include "game/weapons/Weapon.h"
#include "game/control/PathFind.h"
#include "RQShader.h"
#include "game/renderer/Sprite.h"
#include "game/core/widgets/TouchInterface.h"
#include "game/core/widgets/WidgetRadar.h"
#include "java/CPauseMenu.h"
#include "game/audio/CAudioSystem.h"
#include "game/renderer/Shadows.h"
#include "game/custom/GPS.h"
#include "game/custom/VehicleNeon.h"
#include "game/renderer/RenderBuffer.hpp"
#include "game/core/fx/Fx.h"
#include "FirstPersonCamera.h"
#include "ES2VertexBuffer.h"
#include "RQ_Commands.h"
#include "game/graphics/nextgen/PostProcess.h"
#include "game/graphics/nextgen/GraphicsSettings.h"
#include "game/control/Pickups.h"
#include "game/renderer/TimeCycle.h"
#include "game/core/pipelines/CustomCar/CustomCarEnvMapPipeline.h"
#include "game/core/pipelines/CustomBuilding/CustomBuildingDNPipeline.h"
#include "game/renderer/Occlusion.h"
#include "game/renderer/RealTimeShadowManager.h"
#include "game/core/widgets/WidgetGta.h"
#include "game/control/CarEnterExit.h"
#include "game/mobilemenu/MobileMenu.h"
#include "game/control/Bridge.h"
#include "game/core/Messages.h"
#include "game/mobilemenu/screens/MainMenuScreen.h"

extern "C" {
#include "game/encryption/aes.h"
}
#include "game/encryption/CTinyEncrypt.h"
#include "game/encryption/encrypt.h"
#include "game/encryption/CGameResourcesDecryptor.cpp"
#include "game/encryption/CGameResourcesDecryptor.h"
#include "game/encryption/str_obfuscator_no_template.hpp"

extern CGUI *pGUI;
extern CGame *pGame;
extern CNetGame *pNetGame;

#define MAX_ENCRYPTED_TXD 2

const cryptor::string_encryptor encrArch[MAX_ENCRYPTED_TXD] = {
        cryptor::create("texdb/gta3/gta3.txt", 21),
        cryptor::create("texdb/gta_int/gta_int.txt", 27),
};

bool isEncrypted(const char* szArch) {
    FILE* f = fopen(szArch, "rb");
    if (!f) return false;

    char header[16] = {0};
    fread(header, 1, 16, f);
    fclose(f);

    if (memcmp(header, "CRMP", 6) == 0) {
        return true;
    }

    return false;
}

void InitCTX(AES_ctx& ctx, const uint8_t* pKey)
{
    uint8_t key[16];
    memcpy(&key[0], &pKey[0], 16);
    for (int i = 0; i < 16; i++)
    {
        key[i] = XOR_UNOBFUSCATE(key[i]);
    }
    uint8_t iv[16];
    memcpy(&iv[0], &g_iIV, 16);
    for (int i = 0; i < 16; i++)
    {
        iv[i] = XOR_UNOBFUSCATE(iv[i]);
    }
    AES_init_ctx_iv(&ctx, &key[0], &iv[0]);
}

uint8_t byteInternalPlayer = 0;
CPed *dwCurPlayerActor = 0;
uint8_t byteCurPlayer = 0;
uint8_t byteCurDriver = 0;

extern "C" uintptr_t get_lib() {
    return g_libGTASA;
}

PLAYERID FindPlayerIDFromGtaPtr(CEntity *pEntity) {
    if (pEntity == nullptr) return INVALID_PLAYER_ID;

    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    CVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();

    PLAYERID PlayerID = pPlayerPool->FindRemotePlayerIDFromGtaPtr((CPed *) pEntity);
    if (PlayerID != INVALID_PLAYER_ID) return PlayerID;

    VEHICLEID VehicleID = pVehiclePool->FindIDFromGtaPtr((CVehicle *) pEntity);
    if (VehicleID != INVALID_VEHICLE_ID) {
        for (PLAYERID i = 0; i < MAX_PLAYERS; i++) {
            CRemotePlayer *pRemotePlayer = pPlayerPool->GetAt(i);
            if (pRemotePlayer && pRemotePlayer->CurrentVehicleID() == VehicleID) {
                return i;
            }
        }
    }

    return INVALID_PLAYER_ID;
}

PLAYERID FindActorIDFromGtaPtr(CPed *pPed) {
    if (pPed) {
        return pNetGame->GetActorPool()->FindIDFromGtaPtr(pPed);
    }

    return INVALID_PLAYER_ID;
}

void RenderEffects() {
    CClouds::MovingFogRender();
    CHook::CallFunction<void>("_ZN13CBrightLights6RenderEv");
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x5D6EC5 : 0x6FC3DC));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x5A23B9 : 0x6C5CD4));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0059DA40 + 1 : 0x6C1D6C));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005BE914 + 1 : 0x6E2FB4));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A6BC8 + 1 : 0x6CA5D0));
    CVisibilityPlugins::RenderReallyDrawLastObjects();
    CCoronas::Render();

    static CCamera &TheCamera = *reinterpret_cast<CCamera *>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));
    auto g_fx = *(uintptr_t *) (g_libGTASA + (VER_x32 ? 0x00820520 : 0xA062A8));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x00363DF0 + 1 : 0x433F54), &g_fx, TheCamera.m_pRwCamera, false);
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005CBBAC + 1 : 0x6F054C));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0059BF84 + 1 : 0x6C0268));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A1C38 + 1 : 0x6C552C));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005E3390 + 1 : 0x708DF0));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005C0B14 + 1 : 0x6E50CC));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005B19D0 + 1 : 0x6D6068));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005B5F78 + 1 : 0x6DA2B8));
}

// The stock alternate render-target grading blows out the game framebuffer on
// this renderer, including pixels written by SkyEngine. Keep the rest of
// CPostEffects::MobileRender intact.
static void DisableBrokenAltRTGrading(const void* red, const void* green, const void* blue) {
    static bool logged = false;
    if (!logged) {
        const auto* r = static_cast<const float*>(red);
        const auto* g = static_cast<const float*>(green);
        const auto* b = static_cast<const float*>(blue);
        __android_log_print(ANDROID_LOG_WARN, "MULTIRIUM_SKYBOX",
            "Disabled AltRT grading: red=(%.3f,%.3f,%.3f,%.3f) green=(%.3f,%.3f,%.3f,%.3f) blue=(%.3f,%.3f,%.3f,%.3f)",
            r[0], r[1], r[2], r[3], g[0], g[1], g[2], g[3], b[0], b[1], b[2], b[3]);
        logged = true;
    }
}

int IsLowSpecDevice(void) {
    return 1;
}

int GetMaxStorage(void) {
    int result;
    if (IsLowSpecDevice())
        result = 0xF00000;
    else
        result = 0x2D00000;
    return result;
}

#include "java/CHud.h"
#include "game/core/widgets/TouchInterface.h"

void Render2dStuff() {
    HudPerf::onHudFrame(CTimer::GetFrameCounter());
    if (HudPerf::debugSampleDue()) {
        float d[8];
        for (float& value : d) value = std::numeric_limits<float>::quiet_NaN();
        if (CStreaming::ms_memoryUsed >= 0) d[1] = CStreaming::ms_memoryUsed / 1048576.f;
        if (CStreaming::ms_memoryAvailable > 0) d[2] = CStreaming::ms_memoryAvailable / 1048576.f;
        d[3] = TextureDatabaseRuntime::storedTexels / 1048576.f;
        if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED) {
            auto* client = pNetGame->GetRakClient();
            if (client && client->IsConnected()) {
                const int ping = client->GetLastPing();
                if (ping >= 0) d[7] = static_cast<float>(ping);
                auto* stats = client->GetStatistics();
                // Legacy RakNet resend ratio, not an independently measured packet-loss rate.
                if (stats && stats->totalBitsSent > 0)
                    d[0] = 100.f * stats->messagesTotalBitsResent / stats->totalBitsSent;
            }
            auto* pool = pNetGame->GetPlayerPool();
            auto* local = pool ? pool->GetLocalPlayer() : nullptr;
            auto* ped = local ? local->GetPlayerPed() : nullptr;
            if (ped && ped->m_pPed) {
                const auto& pos = ped->m_pPed->GetPosition();
                d[4] = pos.x; d[5] = pos.y; d[6] = pos.z;
            }
        }
        HudPerf::publishDebug(d);
    }
    NextGenGraphics::PostProcessBeforeHud();
    if (CHook::CallFunction<bool>(g_libGTASA + (VER_x32 ? 0x001BB7F4 + 1 : 0x24EA90)))
        CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x001BC20C + 1 : 0x24F5B8));

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, RWRSTATE(FALSE));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, RWRSTATE(FALSE));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, RWRSTATE(TRUE));
    RwRenderStateSet(rwRENDERSTATESRCBLEND, RWRSTATE(rwBLENDSRCALPHA));
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, RWRSTATE(rwBLENDINVSRCALPHA));
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, RWRSTATE(rwRENDERSTATENARENDERSTATE));
    RwRenderStateSet(rwRENDERSTATECULLMODE, RWRSTATE(rwCULLMODECULLNONE));

    if (!Weapon::ms_bTakePhoto) {
        if (CHud::bIsShow) {
            CHud::UpdateHudInfo();

            CWidgetGta *v3 = CTouchInterface::m_pWidgets[0xA1];
            CHud::ApplyRadarBounds(v3);
            ((void (*)()) (g_libGTASA + (VER_x32 ? 0x437B0D : 0x51CFF0)))();
        }
    }

    CHook::CallFunction<void>("_ZN4CHud4DrawEv");
    *(uint8_t *) (g_libGTASA + (VER_x32 ? 0x677CF4 : 0x9FF3A8)) = 0;
    ((void (*)(bool)) (g_libGTASA + (VER_x32 ? 0x002B0BD8 + 1 : 0x36FB00)))(false);
    CHook::CallFunction<void>("_Z12emu_GammaSeth", 1);
    ((void (*)(bool)) (g_libGTASA + (VER_x32 ? 0x0054BDD4 + 1 : 0x66B678)))(true);
    ((void (*)(bool)) (g_libGTASA + (VER_x32 ? 0x005A9120 + 1 : 0x6CCEA0)))(true);
    CHook::CallFunction<void>("_Z12emu_GammaSeth", 0);

    if (pNetGame) {
        CTextDrawPool *pTextDrawPool = pNetGame->GetTextDrawPool();
        if (pTextDrawPool) pTextDrawPool->Draw();
    }

    if (pGUI) pGUI->Render();
}

typedef struct {
    CVector vecPosObject;
    CQuaternion m_qRotation;
    int32 wModelIndex;
    union {
        struct {
            uint32 m_nAreaCode: 8;
            uint32 m_bRedundantStream: 1;
            uint32 m_bDontStream: 1;
            uint32 m_bUnderwater: 1;
            uint32 m_bTunnel: 1;
            uint32 m_bTunnelTransition: 1;
            uint32 m_nReserved: 19;
        };
        uint32 m_nInstanceType;
    };
    int32 m_nLodInstanceIndex;
} stLoadObjectInstance;
VALIDATE_SIZE(stLoadObjectInstance, 0x28);

void (*CEntity_Render)(CEntity *pEntity);
int g_iLastRenderedObject;

void CEntity_Render_hook(CEntity *pEntity) {
    g_iLastRenderedObject = pEntity->GetModelId();
    CEntity_Render(pEntity);
}

#include "Radar.h"

#if VER_x32
uint32_t CHudColours__GetIntColour(uint32 colour_id)
{
    return TranslateColorCodeToRGBA(colour_id);
}
#else
uint32_t CHudColours__GetIntColour(uintptr *thiz, uint8 colour_id) {
    return TranslateColorCodeToRGBA(colour_id);
}
#endif

void (*AND_TouchEvent)(int type, int num, int posX, int posY);

void AND_TouchEvent_hook(int type, int num, int posX, int posY) {
    if (CTimer::m_UserPause)
        return AND_TouchEvent(type, num, posX, posY);

    bool bRet = pGUI->OnTouchEvent(type, num, posX, posY);
    if (!bRet) return;

    ImGuiIO &io = ImGui::GetIO();

    if (bRet)
        return AND_TouchEvent(type, num, posX, posY);

    CTouchInterface::lastPosX = posX;
    CTouchInterface::lastPosY = posY;
}

extern CPlayerPed *g_pCurrentFiredPed;
extern BULLET_DATA *g_pCurrentBulletData;
extern int g_iLagCompensationMode;

void SendBulletSync(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CEntity **ppEntity, bool hit) {
    if(!vecOrigin||!vecEnd||!vecPos||!pNetGame||!pGame||!pGame->FindPlayerPed())return;
    if(!hit){vecPos=vecEnd;ppEntity=nullptr;}
    BULLET_DATA bulletData;
    memset(&bulletData, 0, sizeof(BULLET_DATA));

    bulletData.vecOrigin.x = vecOrigin->x;
    bulletData.vecOrigin.y = vecOrigin->y;
    bulletData.vecOrigin.z = vecOrigin->z;

    bulletData.vecPos.x = vecPos->x;
    bulletData.vecPos.y = vecPos->y;
    bulletData.vecPos.z = vecPos->z;

    if (ppEntity) {
        static CEntity *pEntity;
        pEntity = *ppEntity;
        if (pEntity) {
            if (pEntity->m_matrix) {
                if (pNetGame->m_iLagCompensation) {
                    bulletData.vecOffset.x = vecPos->x - pEntity->m_matrix->GetPosition().x;
                    bulletData.vecOffset.y = vecPos->y - pEntity->m_matrix->GetPosition().y;
                    bulletData.vecOffset.z = vecPos->z - pEntity->m_matrix->GetPosition().z;
                } else {
                    static CMatrix mat1;
                    memset(&mat1, 0, sizeof(mat1));
                    static CMatrix mat2;
                    memset(&mat2, 0, sizeof(mat2));
                    auto entMat = pEntity->GetMatrix().ToRwMatrix();
                    RwMatrixOrthoNormalize(reinterpret_cast<RwMatrix *>(&mat2), &entMat);
                    Invert(mat1, mat2);
                    ProjectMatrix(&bulletData.vecOffset, &mat1, vecPos);
                }
            }
            bulletData.pEntity = pEntity;
        }
    }

    pGame->FindPlayerPed()->ProcessBulletData(&bulletData);
}

extern bool g_customFire;

uint32_t (*CWeapon__FireInstantHit)(CWeapon *thiz, CPed *pFiringEntity, CVector *vecOrigin, CVector *muzzlePosn, CEntity *targetEntity, CVector *target, CVector *originForDriveBy, bool arg6, bool muzzle);

uint32_t CWeapon__FireInstantHit_hook(CWeapon *thiz, CPed *pFiringEntity, CVector *vecOrigin, CVector *muzzlePosn, CEntity *targetEntity, CVector *target, CVector *originForDriveBy, bool arg6, bool muzzle) {
    if (pNetGame && pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed()->m_pPed) {
        if (pFiringEntity != GamePool_FindPlayerPed())
            return muzzle;
        if (pNetGame) {
            pNetGame->GetPlayerPool()->ApplyCollisionChecking();
        }
        if (pGame) {
            CPlayerPed *pPlayerPed = pGame->FindPlayerPed();
            if (pPlayerPed)
                pPlayerPed->FireInstant();
        }
        if (pNetGame) {
            pNetGame->GetPlayerPool()->ResetCollisionChecking();
        }
        return muzzle;
    }
    return CWeapon__FireInstantHit(thiz, pFiringEntity, vecOrigin, muzzlePosn, targetEntity, target, originForDriveBy, arg6, muzzle);
}

bool g_bForceWorldProcessLineOfSight = false;

uint32_t (*CWeapon__ProcessLineOfSight)(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CPed **ppEntity, CWeapon *pWeaponSlot, CPed **ppEntity2, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7);

uint32_t CWeapon__ProcessLineOfSight_hook(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CPed **ppEntity, CWeapon *pWeaponSlot, CPed **ppEntity2, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7) {
    uintptr_t dwRetAddr = 0;
    GET_LR(dwRetAddr);
    Log(OBFUSCATE("dwRetAddr CWeapon__ProcessLineOfSight_hook 0x%llx"), dwRetAddr);
#if VER_x32
    if(dwRetAddr >= 0x005DC178 && dwRetAddr <= 0x005DD684)
        g_bForceWorldProcessLineOfSight = true;
#else
    if (dwRetAddr >= 0x701494 && dwRetAddr <= 0x702B18)
        g_bForceWorldProcessLineOfSight = true;
#endif
    return CWeapon__ProcessLineOfSight(vecOrigin, vecEnd, vecPos, ppEntity, pWeaponSlot, ppEntity2, b1, b2, b3, b4, b5, b6, b7);
}

uintptr_t (*CWorld__ProcessLineOfSight)(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CPed **ppEntity, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7, bool b8);

uintptr_t CWorld__ProcessLineOfSight_hook(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CPed **ppEntity, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7, bool b8) {
    uintptr_t dwRetAddr = 0;
    GET_LR(dwRetAddr);
    if (dwRetAddr == (VER_x32 ? 0x005dd0b0 + 1 : 0x70253C) || g_bForceWorldProcessLineOfSight) {
        g_bForceWorldProcessLineOfSight = false;
        CEntity *pEntity = nullptr;
        CVector vecPosPlusOffset;
        if (g_iLagCompensationMode != 2) {
            if (g_pCurrentFiredPed != pGame->FindPlayerPed()) {
                if (g_pCurrentBulletData) {
                    if (g_pCurrentBulletData->pEntity) {
                        if (!IsGameEntityArePlaceable(g_pCurrentBulletData->pEntity)) {
                            auto pMatrix = g_pCurrentBulletData->pEntity->GetMatrix();
                            if (g_iLagCompensationMode) {
                                vecPosPlusOffset.x = pMatrix.GetPosition().x + g_pCurrentBulletData->vecOffset.x;
                                vecPosPlusOffset.y = pMatrix.GetPosition().y + g_pCurrentBulletData->vecOffset.y;
                                vecPosPlusOffset.z = pMatrix.GetPosition().z + g_pCurrentBulletData->vecOffset.z;
                            } else {
                                ProjectMatrix(&vecPosPlusOffset, &pMatrix, &g_pCurrentBulletData->vecOffset);
                            }
                            vecEnd->x = vecPosPlusOffset.x - vecOrigin->x + vecPosPlusOffset.x;
                            vecEnd->y = vecPosPlusOffset.y - vecOrigin->y + vecPosPlusOffset.y;
                            vecEnd->z = vecPosPlusOffset.z - vecOrigin->z + vecPosPlusOffset.z;
                        }
                    }
                }
            }
        }
        uint32_t result = 0;
        result = CWorld__ProcessLineOfSight(vecOrigin, vecEnd, vecPos, ppEntity, b1, b2, b3, b4, b5, b6, b7, b8);
        if (g_iLagCompensationMode == 2) {
            if (g_pCurrentFiredPed) {
                if (g_pCurrentFiredPed == pGame->FindPlayerPed())
                    SendBulletSync(vecOrigin, vecEnd, vecPos, (CEntity **) ppEntity, result != 0);
            }
            return result;
        }
        if (g_pCurrentFiredPed) {
            if (g_pCurrentFiredPed != pGame->FindPlayerPed()) {
                if (g_pCurrentBulletData) {
                    if (!g_pCurrentBulletData->pEntity) {
                        CPed *pLocalPed = GamePool_FindPlayerPed();
                        if (*ppEntity == pLocalPed || (CVehicle *) ppEntity == (CVehicle *) pLocalPed->pVehicle) {
                            *ppEntity = nullptr;
                            vecPos->x = 0.0f;
                            vecPos->y = 0.0f;
                            vecPos->z = 0.0f;
                            return 0;
                        }
                    }
                }
            }
        }
        if (g_pCurrentFiredPed) {
            if (g_pCurrentFiredPed == pGame->FindPlayerPed())
                SendBulletSync(vecOrigin, vecEnd, vecPos, (CEntity **) ppEntity, result != 0);
        }
        return result;
    }
    return CWorld__ProcessLineOfSight(vecOrigin, vecEnd, vecPos, ppEntity, b1, b2, b3, b4, b5, b6, b7, b8);
}

uint32_t (*CWeapon__FireSniper)(CWeapon *thiz, CPed *pFiringEntity, CEntity *victim, CVector *target);

uint32_t CWeapon__FireSniper_hook(CWeapon *thiz, CPed *pFiringEntity, CEntity *victim, CVector *target) {
    if (pFiringEntity == GamePool_FindPlayerPed()) {
        if (pGame) {
            CPlayerPed *pPlayerPed = pGame->FindPlayerPed();
            if (pPlayerPed) {
                pPlayerPed->FireInstant();
            }
        }
    }
    return true;
}

#pragma pack(push, 1)
struct stPedDamageResponse {
    CEntity *pEntity;
    float fDamage;
    int iBodyPart;
    int iWeaponType;
    bool bSpeak;
};
#pragma pack(pop)
extern float m_fWeaponDamages[43 + 1];

void onDamage(CPed *issuer, CPed *damaged) {
    if (!pNetGame) return;
    CPed *pPedPlayer = GamePool_FindPlayerPed();
    if (damaged && (pPedPlayer == issuer)) {
        if (pNetGame->GetPlayerPool()->FindRemotePlayerIDFromGtaPtr((CPed *) damaged) != INVALID_PLAYER_ID) {
            CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
            CAMERA_AIM *caAim = pPlayerPool->GetLocalPlayer()->GetPlayerPed()->GetCurrentAim();
            CVector aim;
            aim.x = caAim->f1x;
            aim.y = caAim->f1y;
            aim.z = caAim->f1z;
            pPlayerPool->GetLocalPlayer()->SendBulletSyncData(pPlayerPool->FindRemotePlayerIDFromGtaPtr((CPed *) damaged), BULLET_HIT_TYPE_PLAYER, aim);
        }
    }
}

void (*CPedDamageResponseCalculator__ComputeDamageResponse)(stPedDamageResponse *thiz, CEntity *pEntity, uintptr_t pDamageResponse, bool bSpeak);

void CPedDamageResponseCalculator__ComputeDamageResponse_hook(stPedDamageResponse *thiz, CEntity *pEntity, uintptr_t pDamageResponse, bool bSpeak) {
    if (thiz && pEntity) onDamage((CPed *) *(uintptr_t *) thiz, (CPed *) pEntity);
    int weaponid = thiz->iWeaponType;
    float fDamage;
    Log("%d", fDamage);
    if (weaponid < 0 || weaponid >= static_cast<int>(std::size(m_fWeaponDamages))) {
        fDamage = thiz->fDamage;
    } else {
        fDamage = m_fWeaponDamages[weaponid];
    }
    int bodypart = thiz->iBodyPart;
    if (pNetGame) {
        CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
        if (pPlayerPool) {
            if (weaponid < 0 || weaponid > 255 || (weaponid > 54 && weaponid < 200) || (weaponid > 201 && weaponid < 255))
                weaponid = 255;
            else if (weaponid == 18)
                weaponid = 37;
            else if (weaponid == 35 || weaponid == 16)
                weaponid = 51;
            PLAYERID damagedid = pPlayerPool->FindRemotePlayerIDFromGtaPtr((CPed *) thiz->pEntity);
            PLAYERID issuerid = pPlayerPool->FindRemotePlayerIDFromGtaPtr((CPed *) pEntity);
            PLAYERID byteLocalId = pPlayerPool->GetLocalPlayerID();
            if ((CPed *) thiz->pEntity == pGame->FindPlayerPed()->m_pPed && issuerid != INVALID_PLAYER_ID) {
                pPlayerPool->GetLocalPlayer()->GiveTakeDamage(false, issuerid, fDamage, weaponid, bodypart);
                Log(OBFUSCATE("GiveDamage Name: %s, weaponid: %d, damage: %f"), pPlayerPool->GetPlayerName(issuerid), weaponid, fDamage);
            }
            else if (damagedid != INVALID_PLAYER_ID && issuerid == INVALID_PLAYER_ID) {
                pPlayerPool->GetLocalPlayer()->GiveTakeDamage(true, damagedid, fDamage, weaponid, bodypart);
                char nick[MAX_PLAYER_NAME];
                strcpy(nick, pPlayerPool->GetPlayerName(damagedid));
                Log(OBFUSCATE("TakeDamage %s, %d, %f"), pPlayerPool->GetPlayerName(damagedid), weaponid, fDamage);
            }
            if ((CPed *) thiz->pEntity == pGame->FindPlayerPed()->m_pPed) {
                CHud::UpdateHudInfo();
            }
            Log(OBFUSCATE("%d, %f, %d, %d"), damagedid, fDamage, weaponid, bodypart);
        }
    }
    CPedDamageResponseCalculator__ComputeDamageResponse(thiz, pEntity, pDamageResponse, bSpeak);
}

int (*CTextureDatabaseRuntime__GetEntry)(uintptr_t thiz, const char *a2, bool *a3);

int CTextureDatabaseRuntime__GetEntry_hook(uintptr_t thiz, const char *a2, bool *a3) {
    int result;
    if (!thiz) {
        Log("CTextureDatabaseRuntime__GetEntry_hook: thiz is NULL");
        return -1;
    }
    if (!a2) {
        Log("CTextureDatabaseRuntime__GetEntry_hook: a2 is NULL");
        return -1;
    }
    if (thiz)
        result = CTextureDatabaseRuntime__GetEntry(thiz, a2, a3);
    else
        result = -1;
    return result;
}

extern CJavaWrapper *pJavaWrapper;

void (*MainMenuScreen__OnExit)();

void MainMenuScreen__OnExit_hook() {
    pGame->bIsGameExiting = true;
    pNetGame->GetRakClient()->Disconnect(0);
    pJavaWrapper->exitGame();
}

void ReadSettingFile();

void (*NvUtilInit)();

void NvUtilInit_hook() {
    Log(OBFUSCATE("NvUtilInit"));
    NvUtilInit();
    g_pszStorage = (char *) (g_libGTASA + (VER_x32 ? 0x6D687C : 0x8B46A8));
    (void)NextGenGraphics::Settings(); // Read persisted menu configuration before shader creation.
    ReadSettingFile();
}

struct stFile {
    int isFileExist;
    FILE *f;
};

char lastFile[123];

// Native NvFOpen ABI verified in ARM64 libGTASA: type=1 FILE*, type=0
// AAsset*. The original OS_FileRead/NvFClose dispatch on this type.
static std::atomic<AAssetManager*> g_packagedAssets{nullptr};
static std::mutex g_packagedMutex;
static jobject g_packagedAssetsRef = nullptr;
static std::unordered_map<std::string,std::string> g_packagedNames;
extern "C" JNIEXPORT void JNICALL
Java_com_wardrumstudios_utils_WarMedia_initAxiomPackagedAssets(JNIEnv* env, jclass, jobject manager) {
    std::lock_guard<std::mutex> lock(g_packagedMutex);
    if (g_packagedAssets.load() || !manager) return;
    jobject ref=env->NewGlobalRef(manager);
    if(!ref) return;
    auto* assets=AAssetManager_fromJava(env,ref);
    if(!assets) {env->DeleteGlobalRef(ref);return;}
    auto* manifest=AAssetManager_open(assets,"assetfile.txt",AASSET_MODE_BUFFER);
    if(manifest) {
        const auto size=AAsset_getLength(manifest);
        if(size>0 && size<=1024*1024) {
            std::string data(static_cast<size_t>(size),'\0');
            size_t pos=0;
            while(pos<data.size()) {int n=AAsset_read(manifest,data.data()+pos,data.size()-pos);if(n<=0)break;pos+=n;}
            if(pos==data.size()) {
                std::istringstream input(data);std::string line;
                std::getline(input,line); // count header
                while(std::getline(input,line)) {
                    if(!line.empty() && line.back()=='\r')line.pop_back();
                    const auto key=CachePaths::PackagedAssetKey(line);
                    if(!key.empty())g_packagedNames.emplace(key,line);
                }
            }
        }
        AAsset_close(manifest);
    }
    // Explicit built-in language assets; independent of the manifest count.
    for(const char* lang:{"american","french","german","italian","japanese","russian","spanish"}) {
        const std::string path=std::string("Text/")+lang+".gxt";
        g_packagedNames.emplace(CachePaths::PackagedAssetKey(path),path);
    }
    g_packagedAssetsRef=ref; // keep the Java owner alive for native AAssetManager
    g_packagedAssets.store(assets);
    __android_log_print(ANDROID_LOG_INFO,"AXIOM","[CACHE][APK] indexed %zu packaged assets",g_packagedNames.size());
}
// ImGui owns its own font atlas; read the exact two bundled UI fallbacks.
bool ReadAxiomGuiFontAsset(const char* name, std::vector<unsigned char>& bytes) {
    if (!name || (strcmp(name,"Manrope-SemiBold.ttf") && strcmp(name,"Manrope-Bold.ttf"))) return false;
    auto* manager = g_packagedAssets.load();
    if (!manager) return false;
    auto* asset = AAssetManager_open(manager,(std::string("Fonts/")+name).c_str(),AASSET_MODE_BUFFER);
    if (!asset) return false;
    const auto length = AAsset_getLength(asset);
    bool ok = false;
    if (length >= 12 && length <= 2 * 1024 * 1024) {
        bytes.resize(static_cast<size_t>(length));
        size_t pos=0;
        while(pos<bytes.size()) {int n=AAsset_read(asset,bytes.data()+pos,bytes.size()-pos);if(n<=0)break;pos+=n;}
        ok=pos==bytes.size();
    }
    AAsset_close(asset);
    if (!ok) bytes.clear();
    return ok;
}
static stFile* OpenPackagedAsset(const std::string& requested) {
    auto* manager=g_packagedAssets.load();
    if(!manager)return nullptr;
    const auto key=CachePaths::PackagedAssetKey(requested);
    if(key.empty())return nullptr;
    const auto it=g_packagedNames.find(key);
    if(it==g_packagedNames.end())return nullptr;
    auto* asset=AAssetManager_open(manager,it->second.c_str(),AASSET_MODE_RANDOM);
    if(!asset)return nullptr;
    auto* st=static_cast<stFile*>(calloc(1,sizeof(stFile)));
    if(!st){AAsset_close(asset);return nullptr;}
    st->isFileExist=0; // native asset discriminator, not a missing file
    st->f=reinterpret_cast<FILE*>(asset);
    Log("[CACHE][APK] opened %s (%lld bytes)",it->second.c_str(),static_cast<long long>(AAsset_getLength(asset)));
    return st;
}
static stFile* (*NvFOpen_original)(const char*,const char*,int,int);

stFile *NvFOpen(const char *r0, const char *r1, int r2, int r3) {
    if (!r1) return nullptr;
    if (!g_pszStorage) return NvFOpen_original ? NvFOpen_original(r0,r1,r2,r3) : nullptr;
    if (CachePaths::NewCache(g_pszStorage)) {
        if(!*r1) {
            Log("[CACHE] empty filename, prefix=%s",r0?r0:"(null)");
            return nullptr;
        }
        std::string requested(r1);
        const std::string root(g_pszStorage);
        const std::string rooted=CachePaths::Absolute(root,".");
        const std::string prefix=rooted.substr(0,rooted.size()-1);
        if(requested.rfind(prefix,0)==0)requested.erase(0,prefix.size());
        auto relative=CachePaths::Resolve(root,requested);
        if (relative.empty() && r0 && *r0) {
            auto combined=std::string(r0)+r1;
            if(combined.rfind(prefix,0)==0)combined.erase(0,prefix.size());
            relative=CachePaths::Resolve(root,combined);
        }
        if(relative.empty()) {
            if(auto* packaged=OpenPackagedAsset(requested))return packaged;
            Log("[CACHE] missing/unresolved resource: %s (prefix=%s)",r1,r0?r0:"(null)");
            return nullptr;
        }
        const auto full = CachePaths::Absolute(root, relative);
        FILE* file = fopen(full.c_str(), "rb");
        if (!file) { Log("[CACHE] open failed: %s", full.c_str()); return nullptr; }
        auto* st = static_cast<stFile*>(calloc(1, sizeof(stFile)));
        if (!st) { fclose(file); return nullptr; }
        st->isFileExist = true; st->f = file;
        std::string ext = relative.substr(relative.find_last_of('.') == std::string::npos ? relative.size() : relative.find_last_of('.'));
        for (auto& ch : ext) if (ch >= 'A' && ch <= 'Z') ch += 'a'-'A';
        const char* tag = ext == ".ide" ? "IDE" : ext == ".ipl" ? "IPL" : ext == ".col" ? "COL" : ext == ".img" ? "IMG" : ext == ".astc_arc" ? "ASTCARC" : "CACHE";
        Log("[%s] opened file: %s", tag, relative.c_str());
        return st;
    }
    char lastFile[512];
    char path[512];
    char actualPath[512]{};
    if (strlen(r1) >= sizeof(lastFile) || strlen(g_pszStorage) + strlen(r1) >= sizeof(path)) return nullptr;

    strncpy(lastFile, r1, sizeof(lastFile) - 1);
    lastFile[sizeof(lastFile) - 1] = '\0';
    snprintf(path, sizeof(path), "%s%s", g_pszStorage, r1);
    
    bool fileReallyExists = false;

    if (strstr(r1, ".idx")) {
        FILE* checkFile = fopen(path, "rb");
        if (!checkFile) {
            checkFile = fopen(path, "wb");
            if (checkFile) {
                uint32_t dummy = 0;
                fwrite(&dummy, 1, sizeof(dummy), checkFile);
                fclose(checkFile);
                Log("NVFOpen hook | Auto-created missing .idx file: %s", path);
                fileReallyExists = true;
            }
        } else {
            fclose(checkFile);
            fileReallyExists = true;
        }
        if (fileReallyExists) {
            strcpy(actualPath, path);
        }
    }
    else if (strstr(r1, ".tmb")) {
        FILE* testFile = fopen(path, "rb");
        if (testFile) {
            fclose(testFile);
            strcpy(actualPath, path);
            fileReallyExists = true;
        } else {
            const char* extensions[] = {".dxt.tmb", ".etc.tmb", ".astc.tmb", ".pvr.tmb"};
            char testPath[512];
            const char* tmbPos = strstr(r1, ".tmb");
            if (tmbPos) {
                size_t baseLen = tmbPos - r1;
                for (int i = 0; i < 4; i++) {
                    snprintf(testPath, sizeof(testPath), "%s%.*s%s", g_pszStorage, (int)baseLen, r1, extensions[i]);
                    FILE* testFile2 = fopen(testPath, "rb");
                    if (testFile2) {
                        fclose(testFile2);
                        strcpy(actualPath, testPath);
                        Log("NVFOpen hook | Auto-selected format: %s -> %s", r1, extensions[i]);
                        fileReallyExists = true;
                        break;
                    }
                }
            }
            if (!fileReallyExists) {
                strcpy(actualPath, path);
                Log("NVFOpen hook | No texture format found for: %s", r1);
                return nullptr;
            }
        }
    }
    else if (strlen(r1) >= 12 && !strncmp(r1 + 12, "mainV1.scm", 10)) {
        snprintf(actualPath, sizeof(actualPath), "%sSAMP/main.scm", g_pszStorage);
        Log("Loading %s", actualPath);
        // Проверим существование
        FILE* test = fopen(actualPath, "rb");
        if (test) {
            fclose(test);
            fileReallyExists = true;
        }
    } else if (strlen(r1) >= 12 && !strncmp(r1 + 12, "SCRIPTV1.IMG", 12)) {
        snprintf(actualPath, sizeof(actualPath), "%sSAMP/script.img", g_pszStorage);
        Log("Loading script.img..");
        FILE* test = fopen(actualPath, "rb");
        if (test) {
            fclose(test);
            fileReallyExists = true;
        }
    } else if (!strncmp(r1, "DATA/PEDS.IDE", 13)) {
        snprintf(actualPath, sizeof(actualPath), "%sSAMP/peds.ide", g_pszStorage);
        Log("[SKIN][IDE] opening %s", actualPath);
        FILE* test = fopen(actualPath, "rb");
        if (test) {
            fclose(test);
            fileReallyExists = true;
        }
    } else if (!strncmp(r1, "DATA/VEHICLES.IDE", 17)) {
        snprintf(actualPath, sizeof(actualPath), "%sSAMP/vehicles.ide", g_pszStorage);
        Log("Loading vehicles.ide..");
        FILE* test = fopen(actualPath, "rb");
        if (test) {
            fclose(test);
            fileReallyExists = true;
        }
    } else if (!strncmp(r1, "DATA/GTA.DAT", 12)) {
        snprintf(actualPath, sizeof(actualPath), "%sSAMP/gta.dat", g_pszStorage);
        Log("Loading gta.dat..");
        FILE* test = fopen(actualPath, "rb");
        if (test) {
            fclose(test);
            fileReallyExists = true;
        }
    } else {
        strcpy(actualPath, path);
        FILE* test = fopen(actualPath, "rb");
        if (test) {
            fclose(test);
            fileReallyExists = true;
        }
    }

    if (!fileReallyExists) {
        Log("NVFOpen hook | File does not exist: %s", actualPath);
        return nullptr;
    }

    FILE *f = fopen(actualPath, "rb");
    if (!f) {
        Log("NVFOpen hook | Failed to open file after existence check: %s", actualPath);
        return nullptr;
    }

    Log("NVFOpen hook | Loaded: %s", actualPath);

    size_t stSize = VER_x32 ? 8 : 16;
    stFile *st = (stFile*)malloc(stSize);
    if (!st) {
        fclose(f);
        Log("NVFOpen hook | malloc failed for %s", r1);
        return nullptr;
    }

    memset(st, 0, stSize);
    st->isFileExist = true;
    st->f = f;

    return st;
}

bool g_bPlaySAMP = false;

void (*MainMenuScreen__Update)(uintptr_t thiz, float deltaTime);

void MainMenuScreen__Update_hook(uintptr_t thiz, float deltaTime) {
    MainMenuScreen__Update(thiz, deltaTime);
    if (g_bPlaySAMP) return;
    pGame->StartGame();
    Log("[STARTUP] StartGame completed; entering OnNewGameCheck");
    ((void (*)()) (g_libGTASA + (VER_x32 ? 0x002A7270 + 1 : 0x365EA0)))();
    g_bPlaySAMP = true;
    Log("[STARTUP] OnNewGameCheck returned");
}

void (*StartGameScreen__OnNewGameCheck)();

void StartGameScreen__OnNewGameCheck_hook() {
    if (g_bPlaySAMP)
        return;
    StartGameScreen__OnNewGameCheck();
}

int (*CCollision__ProcessVerticalLine)(float *a1, float *a2, int a3, int a4, int *a5, int a6, int a7, int a8);

int CCollision__ProcessVerticalLine_hook(float *a1, float *a2, int a3, int a4, int *a5, int a6, int a7, int a8) {
    int result;
    if (a3)
        result = CCollision__ProcessVerticalLine(a1, a2, a3, a4, a5, a6, a7, a8);
    else
        result = 0;
    return result;
}

int (*CUpsideDownCarCheck__IsCarUpsideDown)(int, int);

int CUpsideDownCarCheck__IsCarUpsideDown_hook(int a1, int a2) {
    return 0;
}

int64 getmip() {
    return 1;
}

uint64_t *RQCommand_rqSetAlphaTest(uint64_t *result) {
    *result += 8;
    return result;
}

int64 GetInputType(void) {
    return 0LL;
}

void (*FxEmitterBP_c__Render)(uintptr_t *a1, int a2, int a3, float a4, char a5);

void FxEmitterBP_c__Render_hook(uintptr_t *a1, int a2, int a3, float a4, char a5) {
    if (!a1 || !a2) return;
    uintptr_t *temp = *((uintptr_t **) a1 + 3);
    if (!temp) {
        return;
    }
    FxEmitterBP_c__Render(a1, a2, a3, a4, a5);
}

bool (*RwResourcesFreeResEntry)(void *entry);

bool RwResourcesFreeResEntry_hook(void *entry) {
    bool result;
    if (entry) result = RwResourcesFreeResEntry(entry);
    else result = false;
    return result;
}

// Native CFileMgr::ReadLine(unsigned long long, char*, int) returns bool.
// A missing optional resource must not reach OS_FileGetPosition(nullptr).
// Do not fabricate a file or successful read for missing world data.
using NativeReadLineHandle = std::conditional_t<VER_x32,unsigned int,unsigned long long>;
static bool (*NativeFileReadLine_original)(NativeReadLineHandle, char*, int);
static bool NativeFileReadLine_hook(NativeReadLineHandle handle, char* buffer, int capacity) {
    if (!handle || !buffer || capacity < 2) {
        if (buffer && capacity > 0) buffer[0] = '\0';
        static std::atomic<unsigned> invalidReads{0};
        const auto count = ++invalidReads;
        if (count <= 16) Log("[CACHE][READLINE] rejected invalid native handle/buffer (count=%u)", count);
        return false;
    }
    while (NativeFileReadLine_original(handle, buffer, capacity)) {
        if (CFileLoader::AcceptNativeLine(buffer)) return true;
    }
    return false;
}

static uint32_t dwRLEDecompressSourceSize = 0;
OSFile lastOpenedFile;

size_t (*OS_FileOpen)(uintptr_t a1, OSFile *a2, const char *a3, int a4);
size_t OS_FileOpen_hook(uintptr_t a1, OSFile *a2, const char *a3, int a4)
{
    std::string resolvedName;
    if (a3 && a4 == 0 && CachePaths::NewCache(g_pszStorage)) {
        std::string requested(a3);
        const std::string root(g_pszStorage);
        // Preserve the native data-area routing: only rewrite known relative resource paths.
        auto normalized = CachePaths::Normalise(requested);
        if (!normalized.empty()) {
            std::string prefix = normalized.substr(0, normalized.find('/'));
            for (auto& ch : prefix) if (ch >= 'A' && ch <= 'Z') ch += 'a'-'A';
            if (prefix == "text" || prefix == "data" || prefix == "models" || prefix == "texdb" || prefix == "textures" || prefix == "anim" || prefix == "audio") {
                resolvedName = CachePaths::Resolve(root, normalized);
                if (!resolvedName.empty()) a3 = resolvedName.c_str();
                else if(CachePaths::PackagedAssetKey(normalized).empty()) Log("[CACHE] OS open unresolved: %s", requested.c_str());
            }
        }
    }
    size_t retn = OS_FileOpen(a1, a2, a3, a4);
    ObserveCdStreamFileOpen(retn == 0 && a2 && *a2 != nullptr);
    if (a3 && a2 && isEncrypted(a3))
    {
        lastOpenedFile = *a2;
    }
    return retn;
}

size_t (*OS_FileRead)(FILE *file, void *buffer, size_t numBytes);
size_t OS_FileRead_hook(FILE *file, void *buffer, size_t numBytes)
{
    uintptr_t calledFrom = 0;
    GET_LR(calledFrom);
    dwRLEDecompressSourceSize = numBytes;
    if(!numBytes)
        return 0;
    return OS_FileRead(file, buffer, numBytes);
}

void (*RLEDecompress)(uint8_t *pDest, size_t uiDestSize, uint8_t const *pSrc, size_t uiSegSize, uint32_t uiEscape);

void RLEDecompress_hook(uint8_t *pDest, size_t uiDestSize, const uint8_t *pSrc, size_t uiSegSize, uint32_t uiEscape) {
    if (!pDest || !pSrc || uiDestSize == 0 || uiSegSize == 0)
        return;
    const uint8_t *pTempSrc = pSrc;
    const uint8_t *const pEndOfDest = pDest + uiDestSize;
    const uint8_t *const pEndOfSrc = pSrc + dwRLEDecompressSourceSize;
    try {
        while (pDest < pEndOfDest && pTempSrc < pEndOfSrc) {
            if (*pTempSrc == uiEscape) {
                if (pTempSrc + 1 >= pEndOfSrc || pTempSrc[1] == 0 || pTempSrc + 2 + uiSegSize > pEndOfSrc)
                    throw std::runtime_error(OBFUSCATE("rled error 1"));
                uint8_t ucCurSeg = pTempSrc[1];
                while (ucCurSeg--) {
                    if (pDest + uiSegSize > pEndOfDest)
                        throw std::runtime_error(OBFUSCATE("rled error 2"));
                    memcpy(pDest, pTempSrc + 2, uiSegSize);
                    pDest += uiSegSize;
                }
                pTempSrc += 2 + uiSegSize;
            } else {
                if (pDest + uiSegSize > pEndOfDest || pTempSrc + uiSegSize > pEndOfSrc)
                    throw std::runtime_error(OBFUSCATE("rled error 3"));
                memcpy(pDest, pTempSrc, uiSegSize);
                pDest += uiSegSize;
                pTempSrc += uiSegSize;
            }
        }
        dwRLEDecompressSourceSize = 0;
    } catch (const std::exception &e) {
        Log(OBFUSCATE("%s"), e.what());
    }
}

float (*CDraw__SetFOV)(float fFOV, bool isCinematic);

float CDraw__SetFOV_hook(float fFOV, bool isCinematic) {
    float aspectRatio = *(float *) (g_libGTASA + (VER_x32 ? 0x00A26A90 : 0xCC7F00));
    float result = ((aspectRatio - 1.3333f) * 11.0f) / 0.44444f + fFOV;
    *(float *) (g_libGTASA + (VER_x32 ? 0x006B1CB8 : 0x88E6BC)) = result;
    return result;
}

void (*CCam__Process)(uintptr_t);

void CCam__Process_hook(uintptr_t thiz) {
    CCam__Process(thiz);
    if(!pNetGame||!pNetGame->GetPlayerPool()){CFirstPersonCamera::Reset();return;}
    auto* local=pNetGame->GetPlayerPool()->GetLocalPlayer();
    if(!local||local->IsSpectating()){CFirstPersonCamera::Reset();return;}
    if(reinterpret_cast<CCam*>(thiz)!=&CCamera::GetActiveCamera()) return;
    CFirstPersonCamera::Process(thiz,local->GetPlayerPed());
}
void (*AxiomPedRender)(CPed*);
void AxiomPedRender_hook(CPed* ped){
    if(CFirstPersonCamera::HideLocalPed()&&ped==GamePool_FindPlayerPed()) return;
    AxiomPedRender(ped);
}

void (*CWeapon__Fire)(CWeapon, CEntity *, CVector *, CVector *, CEntity *, CVector *, CVector *);

void CWeapon__Fire_hook(CWeapon thiz, CEntity *a1, CVector *a2, CVector *a3, CEntity *a4, CVector *a5, CVector *a6) {
    if (pNetGame) {
        CLocalPlayer *pLocalPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
        if (pLocalPlayer) {
            CHud::UpdateAmmo();
            pLocalPlayer->ammoUpdated = 1;
        }
    }
    CWeapon__Fire(thiz, a1, a2, a3, a4, a5, a6);
}

void (*CPed__SetCurrentWeapon)(CPed *, int);

void CPed__SetCurrentWeapon_hook(CPed *pPed, int weaponType) {
    CHud::UpdateAmmo();
    CPed__SetCurrentWeapon(pPed, weaponType);
}

extern bool bDisableVehicleCollision;

uint16_t g_usLastProcessedModelIndexAutomobile = 0;
int g_iLastProcessedModelIndexAutoEnt = 0;

int32 (*CAutomobile__ProcessEntityCollision)(CVehicle *thiz, CEntity *ent, CColPoint *aColPoints);

int32 CAutomobile__ProcessEntityCollision_hook(CVehicle *thiz, CEntity *ent, CColPoint *aColPoints) {
    g_usLastProcessedModelIndexAutomobile = thiz->m_nModelIndex;
    g_iLastProcessedModelIndexAutoEnt = thiz->m_nModelIndex;
    auto result = CAutomobile__ProcessEntityCollision(thiz, ent, aColPoints);
    return result;
}

static CVehicle *g_pLastProcessedVehicleMatrix = nullptr;
static int g_iLastProcessedWheelVehicle = -1;

void (*CMatrix__Rotate)(void *thiz, float a1, float a2, float a3);

void CMatrix__Rotate_hook(void *thiz, float a1, float a2, float a3) {
    uintptr_t dwRetAddr = 0;
    GET_LR(dwRetAddr);
    if (dwRetAddr == 0x003A9D76 + 1) {
        CMatrix__Rotate(thiz, a1, a2, a3);
        return;
    }
    CMatrix__Rotate(thiz, a1, a2, a3);
    if (g_pLastProcessedVehicleMatrix && g_iLastProcessedWheelVehicle != -1) {
        if (g_pLastProcessedVehicleMatrix->m_bWheelAlignmentX || g_pLastProcessedVehicleMatrix->m_bWheelAlignmentY) {
            if (g_iLastProcessedWheelVehicle == 2) {
                ((void (*)(void *, float)) (g_libGTASA + 0x003E8BE4 + 1))(thiz, 0.0f - g_pLastProcessedVehicleMatrix->m_fWheelAlignmentX);
            }
            if (g_iLastProcessedWheelVehicle == 4) {
                ((void (*)(void *, float)) (g_libGTASA + 0x003E8BE4 + 1))(thiz, 0.0f - g_pLastProcessedVehicleMatrix->m_fWheelAlignmentY);
            }
            if (g_iLastProcessedWheelVehicle == 5) {
                ((void (*)(void *, float)) (g_libGTASA + 0x003E8BE4 + 1))(thiz, g_pLastProcessedVehicleMatrix->m_fWheelAlignmentX);
            }
            if (g_iLastProcessedWheelVehicle == 7) {
                ((void (*)(void *, float)) (g_libGTASA + 0x003E8BE4 + 1))(thiz, g_pLastProcessedVehicleMatrix->m_fWheelAlignmentY);
            }
        }
    }
}

void (*CMatrix__SetScale)(void *thiz, float x, float y, float z);

void CMatrix__SetScale_hook(void *thiz, float x, float y, float z) {
    if (g_pLastProcessedVehicleMatrix && g_iLastProcessedWheelVehicle != -1) {
        if (g_iLastProcessedWheelVehicle >= 2 || g_iLastProcessedWheelVehicle <= 7) {
            if (g_pLastProcessedVehicleMatrix->m_bWheelSize) {
                y *= g_pLastProcessedVehicleMatrix->m_fWheelSize * 1.3f;
                z *= g_pLastProcessedVehicleMatrix->m_fWheelSize * 1.3f;
            }
            if (g_pLastProcessedVehicleMatrix->m_bWheelWidth) {
                x = g_pLastProcessedVehicleMatrix->m_fWheelWidth;
            }
        }
    }
    CMatrix__SetScale(thiz, x, y, z);
}

void (*CAutomobile__UpdateWheelMatrix)(CVehicle *thiz, int, int);

extern void AxiomWheelBefore(CVehicle*,int);
extern void AxiomWheelAfter(CVehicle*,int);
void CAutomobile__UpdateWheelMatrix_hook(CVehicle *thiz, int nodeIndex, int flags) {
    AxiomWheelBefore(thiz,nodeIndex);
    if (g_pLastProcessedVehicleMatrix) {
        g_iLastProcessedWheelVehicle = nodeIndex;
    }
    CAutomobile__UpdateWheelMatrix(thiz, nodeIndex, flags);
    AxiomWheelAfter(thiz,nodeIndex);
}

int g_iLastProcessedSkinCollision = 228;
int g_iLastProcessedEntityCollision = 228;

int32_t (*CPed__ProcessEntityCollision)(CPed *thiz, CEntity *pEntity, CColPoint *aColPoints);

int32_t CPed__ProcessEntityCollision_hook(CPed *thiz, CEntity *pEntity, CColPoint *aColPoints) {
    g_iLastProcessedSkinCollision = thiz->m_nModelIndex;
    g_iLastProcessedEntityCollision = pEntity->m_nModelIndex;
    return CPed__ProcessEntityCollision(thiz, pEntity, aColPoints);
}

int g_iCounterVehicleCamera = 0;

int (*CPad__CycleCameraModeDownJustDown)(void *);

int CPad__CycleCameraModeDownJustDown_hook(void *thiz) {
    if(CPad__CycleCameraModeDownJustDown(thiz)) CFirstPersonCamera::RequestCycle();
    return 0;
}

bool g_bWeaponHudUpdated = false;

CHud *(*CWeapon__Update)(CWeapon *pWeapon, CPed *pPed);

CHud *CWeapon__Update_hook(CWeapon *pWeapon, CPed *pPed) {
    CHud *result = (CHud *) CWeapon__Update(pWeapon, pPed);
    CLocalPlayer *pLocalPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (!pLocalPlayer) return result;
    CPed *pLocalPed = reinterpret_cast<CPed *>(pLocalPlayer->GetPlayerPed());
    if (pLocalPed == pPed) {
        int weaponState = *((int *) pWeapon + 1);
        if (weaponState != 0) {
            if (weaponState != 2 || (g_bWeaponHudUpdated & 1) != 0)
                return result;
            g_bWeaponHudUpdated = 1;
        } else {
            if (g_bWeaponHudUpdated != 1)
                return result;
            CHud::UpdateAmmo();
            g_bWeaponHudUpdated = 0;
        }
    }
    return result;
}

CHud *(*CPlayerPed__MakeChangesForNewWeapon)(CPed *pPed);

CHud *CPlayerPed__MakeChangesForNewWeapon_hook(CPed *pPed) {
    CLocalPlayer *pLocalPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
    CPed *pLocalPed = reinterpret_cast<CPed *>(pLocalPlayer->GetPlayerPed());
    if (pLocalPed == pPed) {
        CHud::UpdateAmmo();
    }
    return CPlayerPed__MakeChangesForNewWeapon(pPed);
}

uint64_t (*CEventKnockOffBike__AffectsPed)();

uint64_t CEventKnockOffBike__AffectsPed_hook() {
    return 0;
}

void (*CAutomobile__PreRender)(CVehicle *thiz);

void CAutomobile__PreRender_hook(CVehicle *thiz) {
    CVehicleModelInfo *pModelInfoStart = static_cast<CVehicleModelInfo *>(CModelInfo::ms_modelInfoPtrs[thiz->m_nModelIndex]);
    if (pNetGame->GetVehiclePool()) {
        uint16_t vehid = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(thiz);
        auto pVeh = pNetGame->GetVehiclePool()->GetAt(vehid);
        if (pVeh) {
            pVeh->neonColor.r = static_cast<uint8_t>(0);
            pVeh->neonColor.g = static_cast<uint8_t>(0);
            pVeh->neonColor.b = static_cast<uint8_t>(255);
            pVeh->neonType = static_cast<CVehicle::eNeonTypes>(1);
            pVeh->m_bShadow = true;
            pVeh->NeonRender();
        }
    }
    CAutomobile__PreRender(thiz);
}

void (*CStreaming__Init2)();

void CStreaming__Init2_hook() {
    CStreaming__Init2();
    *(uint32_t *) (g_libGTASA + (VER_x32 ? 0x00685FA0 : 0x85EBD8)) = 536870912;
}

bool (*CGame__Init2)(const uint8_t *);

bool CGame__Init2_hook(const uint8_t *pDatFile) {
    CGame__Init2(pDatFile);
    *(float *) (g_libGTASA + 0xCC7EFC) = 500.0f;
}

void InjectHooks() {
    Log("InjectHooks");
    CHook::Write(g_libGTASA + (VER_x32 ? 0x678954 : 0x84F2D0), &Scene);
#if !VER_x32
    CHook::RET("_ZN11CPlayerInfo14LoadPlayerSkinEv");
    CHook::RET("_ZN11CPopulation10InitialiseEv");
#endif
    if (VER_x32) Log("[BOOT32] CCustomCarEnvMapPipeline::InjectHooks();");
    CCustomCarEnvMapPipeline::InjectHooks();
    if (VER_x32) Log("[BOOT32] CCamera::InjectHooks();");
    CCamera::InjectHooks();
    if (VER_x32) Log("[BOOT32] CReferences::InjectHooks();");
    CReferences::InjectHooks();
    if (VER_x32) Log("[BOOT32] CModelInfo::injectHooks();");
    CModelInfo::injectHooks();
    if (VER_x32) Log("[BOOT32] CTimer::InjectHooks();");
    CTimer::InjectHooks();
    if (VER_x32) Log("[BOOT32] CAnimBlendAssociation::InjectHooks();");
    CAnimBlendAssociation::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPools::InjectHooks();");
    CPools::InjectHooks();
    if (VER_x32) Log("[BOOT32] CVehicle::InjectHooks();");
    CVehicle::InjectHooks();
    if (VER_x32) Log("[BOOT32] CMatrixLink::InjectHooks();");
    CMatrixLink::InjectHooks();
    if (VER_x32) Log("[BOOT32] CMatrixLinkList::InjectHooks();");
    CMatrixLinkList::InjectHooks();
    if (VER_x32) Log("[BOOT32] CStreaming::InjectHooks();");
    CStreaming::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPlaceable::InjectHooks();");
    CPlaceable::InjectHooks();
    if (VER_x32) Log("[BOOT32] CMatrix::InjectHooks();");
    CMatrix::InjectHooks();
    if (VER_x32) Log("[BOOT32] CCollision::InjectHooks();");
    CCollision::InjectHooks();
    if (VER_x32) Log("[BOOT32] CTouchInterface::InjectHooks();");
    CTouchInterface::InjectHooks();
    if (VER_x32) Log("[BOOT32] CWidgetGta::InjectHooks();");
    CWidgetGta::InjectHooks();
    if (VER_x32) Log("[BOOT32] CEntity::InjectHooks();");
    CEntity::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPhysical::InjectHooks();");
    CPhysical::InjectHooks();
    if (VER_x32) Log("[BOOT32] CAnimManager::InjectHooks();");
    CAnimManager::InjectHooks();
    if (VER_x32) Log("[BOOT32] CCarEnterExit::InjectHooks();");
    CCarEnterExit::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPlayerPedGta::InjectHooks();");
    CPlayerPedGta::InjectHooks();
    if (VER_x32) Log("[BOOT32] CTaskManager::InjectHooks();");
    CTaskManager::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPedIntelligence::InjectHooks();");
    CPedIntelligence::InjectHooks();
    if (VER_x32) Log("[BOOT32] CWorld::InjectHooks();");
    CWorld::InjectHooks();
    if (VER_x32) Log("[BOOT32] CGame::InjectHooks();");
    CGame::InjectHooks();
    if (VER_x32) Log("[BOOT32] ES2VertexBuffer::InjectHooks();");
    ES2VertexBuffer::InjectHooks();
    if (VER_x32) Log("[BOOT32] CRQ_Commands::InjectHooks();");
    CRQ_Commands::InjectHooks();
    if (VER_x32) Log("[BOOT32] CTxdStore::InjectHooks();");
    CTxdStore::InjectHooks();
    if (VER_x32) Log("[BOOT32] CVisibilityPlugins::InjectHooks();");
    CVisibilityPlugins::InjectHooks();
    if (VER_x32) Log("[BOOT32] CClouds::InjectHooks();");
    CClouds::InjectHooks();
    if (VER_x32) Log("[BOOT32] CWeather::InjectHooks();");
    CWeather::InjectHooks();
    if (VER_x32) Log("[BOOT32] CTimeCycle::InjectHooks();");
    CTimeCycle::InjectHooks();
    if (VER_x32) Log("[BOOT32] CCoronas::InjectHooks();");
    CCoronas::InjectHooks();
    if (VER_x32) Log("[BOOT32] CClock::InjectHooks();");
    CClock::InjectHooks();
    if (VER_x32) Log("[BOOT32] CVehicleModelInfo::InjectHooks();");
    CVehicleModelInfo::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPathFind::InjectHooks();");
    CPathFind::InjectHooks();
    if (VER_x32) Log("[BOOT32] CSprite2d::InjectHooks();");
    CSprite2d::InjectHooks();
    if (VER_x32) Log("[BOOT32] CFileLoader::InjectHooks();");
    CFileLoader::InjectHooks();
    if (VER_x32) Log("[BOOT32] CShadows::InjectHooks();");
    CShadows::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPickups::InjectHooks();");
    CPickups::InjectHooks();
    if (VER_x32) Log("[BOOT32] CRenderer::InjectHooks();");
    CRenderer::InjectHooks();
    if (VER_x32) Log("[BOOT32] CStreamingInfo::InjectHooks();");
    CStreamingInfo::InjectHooks();
    if (VER_x32) Log("[BOOT32] TextureDatabase::InjectHooks();");
    TextureDatabase::InjectHooks();
    if (VER_x32) Log("[BOOT32] TextureDatabaseEntry::InjectHooks();");
    TextureDatabaseEntry::InjectHooks();
    if (VER_x32) Log("[BOOT32] TextureDatabaseRuntime::InjectHooks();");
    TextureDatabaseRuntime::InjectHooks();
    if (VER_x32) Log("[BOOT32] CCustomBuildingDNPipeline::InjectHooks();");
    CCustomBuildingDNPipeline::InjectHooks();
    if (VER_x32) Log("[BOOT32] RQShader::InjectHooks();");
    RQShader::InjectHooks();
    if (VER_x32) Log("[BOOT32] CPauseMenu::InjectHooks();");
    CPauseMenu::InjectHooks();
    if (VER_x32) Log("[BOOT32] Weapon::InjectHooks();");
    Weapon::InjectHooks();
    if (VER_x32) Log("[BOOT32] GPS::injectHooks();");
    GPS::injectHooks();
    if (VER_x32) Log("[BOOT32] CWidgetRadar::InjectHooks();");
    CWidgetRadar::InjectHooks();
    if (VER_x32) Log("[BOOT32] CSprite::InjectHooks();");
    CSprite::InjectHooks();
    if (VER_x32) Log("[BOOT32] Fx_c::InjectHooks();");
    Fx_c::InjectHooks();
    if (VER_x32) Log("[BOOT32] CColourSet::InjectHooks();");
    CColourSet::InjectHooks();
    if (VER_x32) Log("[BOOT32] MobileMenu::InjectHooks();");
    MobileMenu::InjectHooks();
    if (VER_x32) Log("[BOOT32] CRadar::InjectHooks();");
    CRadar::InjectHooks();
    if (VER_x32) Log("[BOOT32] CBridge::InjectHooks();");
    CBridge::InjectHooks();
    if (VER_x32) Log("[BOOT32] MainMenuScreen::InjectHooks();");
    MainMenuScreen::InjectHooks();
    if (VER_x32) Log("[BOOT32] CMessages::InjectHooks();");
    CMessages::InjectHooks();
}

#include "../renderer/WaterShader.h"

uintptr_t *g_WaterShaderClass = nullptr;

void (*emu_glEndInternal)();
void emu_glEndInternal_hook() {
    if (((*(uintptr_t *) (g_libGTASA + (VER_x32 ? 0x006B7094 : 0x8944A8))) & 0x80000) != 0) {
        if (g_WaterShaderClass == nullptr) {
            g_WaterShaderClass = (uintptr_t *) malloc(64);
            memset(g_WaterShaderClass, 1, 64);
        }
    }
    emu_glEndInternal();
}

// CRoadBlocks::Init ARM64 reads 4 + 0x514 bytes unconditionally.
// Preserve native initialization for valid data; initialize an empty SP
// roadblock table for the new cache only.
static void (*RoadBlocksInit_original)();
static void RoadBlocksInit_hook() {
    if (!CachePaths::NewCache(g_pszStorage)) { RoadBlocksInit_original(); return; }
    const std::string root(g_pszStorage);
    const auto relative=CachePaths::Resolve(root,"data/paths/roadblox.dat");
    FILE* f=relative.empty()?nullptr:fopen(CachePaths::Absolute(root,relative).c_str(),"rb");
    const bool valid=RoadBlockData::Valid(f);
    if(f) fclose(f);
    if(valid) { RoadBlocksInit_original(); return; }
    auto* count=reinterpret_cast<uint32_t*>(CHook::getSym("_ZN11CRoadBlocks13NumRoadBlocksE"));
    auto* nodes=reinterpret_cast<void*>(CHook::getSym("_ZN11CRoadBlocks14RoadBlockNodesE"));
    auto* inOut=reinterpret_cast<void*>(CHook::getSym("_ZN11CRoadBlocks7InOrOutE"));
    auto* dynamic=reinterpret_cast<uint8_t*>(CHook::getSym("_ZN11CRoadBlocks26bGenerateDynamicRoadBlocksE"));
    RoadBlockData::Reset(*count,nodes,inOut,*dynamic);
    CHook::CallFunction<void>("_ZN11CRoadBlocks21ClearScriptRoadBlocksEv");
    Log("[WORLD][ROADBLOCKS] %s roadblox.dat; initialized empty native table",relative.empty()?"missing":"invalid/unreadable");
}

void InstallSpecialHooks() {
    Log("ok");
    InjectHooks();
    Log(OBFUSCATE("InstallSpecialHooks"));
    CHook::InlineHook("_Z11OS_FileOpen14OSFileDataAreaPPvPKc16OSFileAccessType", &OS_FileOpen_hook, &OS_FileOpen);
    if (!eglGetProcAddress("glAlphaFuncQCOM")) {
        if (eglGetProcAddress("glAlphaFunc")) {
            *((void **) (g_libGTASA + (VER_x32 ? 0x6BCBF8 : 0x89A1B0))) = (void *) eglGetProcAddress("glAlphaFunc");
        } else {
            CHook::Redirect("_Z25RQ_Command_rqSetAlphaTestRPc", &RQCommand_rqSetAlphaTest);
        }
    }
    CHook::InlineHook("_Z10NvUtilInitv", NvUtilInit_hook, &NvUtilInit);
    CHook::InlineHook("_ZN22TextureDatabaseRuntime8GetEntryEPKcRb", CTextureDatabaseRuntime__GetEntry_hook, &CTextureDatabaseRuntime__GetEntry);
    CHook::InstallPLT(g_libGTASA + (VER_x32 ? 0x6701D4 : 0x840708), &RLEDecompress_hook, &RLEDecompress);
    CHook::InlineHook("_Z11OS_FileReadPvS_i", OS_FileRead_hook, &OS_FileRead);
    CHook::InlineHook(VER_x32 ? "_ZN8CFileMgr8ReadLineEjPci" : "_ZN8CFileMgr8ReadLineEyPci", &NativeFileReadLine_hook, &NativeFileReadLine_original);
    CHook::InlineHook("_ZN11CRoadBlocks4InitEv", &RoadBlocksInit_hook, &RoadBlocksInit_original);
    CHook::InlineHook("_Z7NvFOpenPKcS0_bb", &NvFOpen, &NvFOpen_original);
    CHook::Redirect("_ZN5CGame20InitialiseRenderWareEv", &CGame::InitialiseRenderWare);
    CHook::InstallPLT(g_libGTASA + (VER_x32 ? 0x6785FC : 0x84EC20), &StartGameScreen__OnNewGameCheck_hook, &StartGameScreen__OnNewGameCheck);
    CHook::InlineHook("_ZN14MainMenuScreen6UpdateEf", MainMenuScreen__Update_hook, &MainMenuScreen__Update);
}

void InstallHooks() {
    CHook::Redirect("_Z19emu_SetAltRTGradingRK8RQVectorS1_S1_", &DisableBrokenAltRTGrading);
    CHook::Redirect("_ZN11CHudColours12GetIntColourEh", &CHudColours__GetIntColour);
    CHook::InlineHook("_Z14AND_TouchEventiiii", AND_TouchEvent_hook, &AND_TouchEvent);
    if (*(uint8_t *) (g_libGTASA + (VER_x32 ? 0x6B8B9C : 0x896135))) {
        CHook::Redirect("_ZNK14TextureListing11GetMipCountEv", &getmip);
    }
    CHook::Redirect("_ZN4CHID12GetInputTypeEv", &GetInputType);
    CHook::InlineHook("_ZN7CEntity6RenderEv", CEntity_Render_hook, &CEntity_Render);
    CHook::InlineHook("_ZN4CPed6RenderEv", AxiomPedRender_hook, &AxiomPedRender);
    CHook::Redirect("_Z13RenderEffectsv", &RenderEffects);
    CHook::InlineHook("_ZN7CWeapon4FireEP7CEntityP7CVectorS3_S1_S3_S3_", CWeapon__Fire_hook, &CWeapon__Fire);
    CHook::InlineHook("_ZN4CPed16SetCurrentWeaponE11eWeaponType", CPed__SetCurrentWeapon_hook, &CPed__SetCurrentWeapon);
    CHook::InlineHook("_ZN7CWeapon6UpdateEP4CPed", CWeapon__Update_hook, &CWeapon__Update);
    CHook::InlineHook("_ZN10CPlayerPed23MakeChangesForNewWeaponE11eWeaponType", CPlayerPed__MakeChangesForNewWeapon_hook, &CPlayerPed__MakeChangesForNewWeapon);
    CHook::Redirect("_Z19PlayerIsEnteringCarv", &PlayerIsEnteringCar);
    CHook::InlineHook("_ZNK18CEventKnockOffBike10AffectsPedEP4CPed", CEventKnockOffBike__AffectsPed_hook, &CEventKnockOffBike__AffectsPed);
    CHook::InlineHook("_ZN7CWeapon14FireInstantHitEP7CEntityP7CVectorS3_S1_S3_S3_bb", CWeapon__FireInstantHit_hook, &CWeapon__FireInstantHit);
    CHook::InlineHook("_ZN7CWeapon10FireSniperEP4CPedP7CEntityP7CVector", CWeapon__FireSniper_hook, &CWeapon__FireSniper);
    CHook::InlineHook("_ZN6CWorld18ProcessLineOfSightERK7CVectorS2_R9CColPointRP7CEntitybbbbbbbb", CWorld__ProcessLineOfSight_hook, &CWorld__ProcessLineOfSight);
    CHook::InlineHook("_ZN28CPedDamageResponseCalculator21ComputeDamageResponseEP4CPedR18CPedDamageResponseb", CPedDamageResponseCalculator__ComputeDamageResponse_hook, &CPedDamageResponseCalculator__ComputeDamageResponse);
    CHook::InlineHook("_ZN7CWeapon18ProcessLineOfSightERK7CVectorS2_R9CColPointRP7CEntity11eWeaponTypeS6_bbbbbbb", CWeapon__ProcessLineOfSight_hook, &CWeapon__ProcessLineOfSight);
    CHook::InlineHook("_ZN10CCollision19ProcessVerticalLineERK8CColLineRK7CMatrixR9CColModelR9CColPointRfbbP15CStoredCollPoly", CCollision__ProcessVerticalLine_hook, &CCollision__ProcessVerticalLine);
    CHook::Redirect("_Z13Render2dStuffv", &Render2dStuff);
    CHook::InlineHook("_ZN19CUpsideDownCarCheck15IsCarUpsideDownEPK8CVehicle", CUpsideDownCarCheck__IsCarUpsideDown_hook, &CUpsideDownCarCheck__IsCarUpsideDown);
    CHook::Redirect("_Z10GetTexturePKc", &CUtil::GetTexture);
    CHook::InlineHook("_ZN11CAutomobile22ProcessEntityCollisionEP7CEntityP9CColPoint", CAutomobile__ProcessEntityCollision_hook, &CAutomobile__ProcessEntityCollision);
    CHook::InlineHook("_ZN14MainMenuScreen6OnExitEv", MainMenuScreen__OnExit_hook, &MainMenuScreen__OnExit);
    CHook::InlineHook("_ZN11CAutomobile9PreRenderEv", CAutomobile__PreRender_hook, &CAutomobile__PreRender);
    CHook::InlineHook("_ZN11CAutomobile17UpdateWheelMatrixEii", CAutomobile__UpdateWheelMatrix_hook, &CAutomobile__UpdateWheelMatrix);
    CHook::InlineHook("_ZN7CMatrix6RotateEfff", CMatrix__Rotate_hook, &CMatrix__Rotate);
    CHook::InlineHook("_ZN7CMatrix8SetScaleEfff", CMatrix__SetScale_hook, &CMatrix__SetScale);
    CHook::InlineHook("_ZN4CCam7ProcessEv", CCam__Process_hook, &CCam__Process);
    CHook::InlineHook("_ZN4CPad27CycleCameraModeDownJustDownEv", CPad__CycleCameraModeDownJustDown_hook, &CPad__CycleCameraModeDownJustDown);
    CHook::InlineHook("_ZN13FxEmitterBP_c6RenderEP8RwCamerajfh", FxEmitterBP_c__Render_hook, &FxEmitterBP_c__Render);
    CHook::InlineHook("_ZN4CPed22ProcessEntityCollisionEP7CEntityP9CColPoint", CPed__ProcessEntityCollision_hook, &CPed__ProcessEntityCollision);
    CHook::InlineHook("_Z23RwResourcesFreeResEntryP10RwResEntry", RwResourcesFreeResEntry_hook, &RwResourcesFreeResEntry);
    CHook::InlineHook("_ZN5CDraw6SetFOVEfb", CDraw__SetFOV_hook, &CDraw__SetFOV);
    HookCPad();
}
