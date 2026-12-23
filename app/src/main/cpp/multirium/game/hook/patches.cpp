#include "../main.h"
#include "../core/game.h"
#include "../vendor/armhook/patch.h"
#include "../settings.h"
#include "java/Loader.h"
#include "java/jniutil.h"
#include <atomic>
extern CSettings* pSettings;

VehicleAudioPropertiesStruct VehicleAudioProperties[20000];
#include "game.h"
#include "World.h"
#include "net/netgame.h"
#include "game/audio/CAudioSystem.h"

extern CGame* pGame;
void readVehiclesAudioSettings()
{
    char vehicleModel[50];
    int16_t pIndex = 0;
    FILE* pFile;
    char line[300];

    memset(VehicleAudioProperties, 0x00, sizeof(VehicleAudioProperties));

    VehicleAudioPropertiesStruct CurrentVehicleAudioProperties;

    memset(&CurrentVehicleAudioProperties, 0x0, sizeof(VehicleAudioPropertiesStruct));

    char buffer[0xFF];
    sprintf(buffer, OBFUSCATE("%sSAMP/vehicleAudioSettings.cfg"), g_pszStorage);
    pFile = fopen(buffer, OBFUSCATE("r"));
    if (!pFile) return;

    while (fgets(line, sizeof(line), pFile))
    {
        if (strncmp(line, OBFUSCATE(";the end"), 8) == 0)
            break;

        if (line[0] == ';')
            continue;

        sscanf(line, OBFUSCATE("%s %d %d %d %d %f %f %d %f %d %d %d %d %f"),
               vehicleModel,
               &CurrentVehicleAudioProperties.VehicleType,
               &CurrentVehicleAudioProperties.EngineOnSound,
               &CurrentVehicleAudioProperties.EngineOffSound,
               &CurrentVehicleAudioProperties.field_4,
               &CurrentVehicleAudioProperties.field_5,
               &CurrentVehicleAudioProperties.field_6,
               &CurrentVehicleAudioProperties.HornTon,
               &CurrentVehicleAudioProperties.HornHigh,
               &CurrentVehicleAudioProperties.DoorSound,
               &CurrentVehicleAudioProperties.RadioNum,
               &CurrentVehicleAudioProperties.RadioType,
               &CurrentVehicleAudioProperties.field_14,
               &CurrentVehicleAudioProperties.field_16);

        ((void (*)(const char* thiz, int16_t* a2))(g_libGTASA + 0x385E38 + 1))(vehicleModel, &pIndex);
        memcpy(&VehicleAudioProperties[pIndex-400], &CurrentVehicleAudioProperties, sizeof(VehicleAudioPropertiesStruct));


    }

    fclose(pFile);
    //CAudioSystem::LoadEngineSoundConfig(reinterpret_cast<uintptr_t>(VehicleAudioProperties));
}
// Run only on the game thread. The offsets are the existing DoGameState sites,
// verified against both supplied libGTASA binaries. Do not touch the loading path.
static int requestedGameFPS = 0;
static std::atomic<int> pendingGameFPS{0};
static int failedGameFPS = 0;
static void NotifyDisplayFPS(int fps, const char* reason) {
    if (!CLoader::clazz) return;
    JNIEnv* env = CJavaWrapper::GetEnv();
    if (!env || env->ExceptionCheck()) return;
    jmethodID method=env->GetStaticMethodID(CLoader::clazz,"onEngineFrameRate","(ILjava/lang/String;)V");
    if (method) {
        jstring why=env->NewStringUTF(reason);
        if (why) { env->CallStaticVoidMethod(CLoader::clazz,method,fps,why); env->DeleteLocalRef(why); }
    }
    if (env->ExceptionCheck()) { env->ExceptionClear(); Log("[FPS] display callback failed"); }
}
extern "C" JNIEXPORT void JNICALL Java_com_nvidia_devtech_NvEventQueueActivity_nativeFrameRateTrace(JNIEnv* env,jclass,jstring text) {
    if (!text) return;
    const char* message=env->GetStringUTFChars(text,nullptr);
    if (message) { Log("%s",message); env->ReleaseStringUTFChars(text,message); }
}
bool ApplyFPSLimitOnGameThread(int fps) {
    if (fps < 30 || fps > 240 || !g_libGTASA || !RsGlobal) return false;
#if VER_x32
    const uintptr_t sites[] = {0x005E49C8, 0x005E49E0, 0x005E49E6};
    for (auto off : sites) {
        const auto* inst = reinterpret_cast<const uint8_t*>(g_libGTASA + off);
        if (inst[1] != 0x20 || (inst[0] != 20 && (inst[0] < 30 || inst[0] > 240))) {
            Log("FPS limit refused: unexpected ARMv7 instruction at 0x%x", (unsigned)off);
            return false;
        }
    }
    const uint8_t limit = static_cast<uint8_t>(fps);
    for (auto off : sites) CHook::WriteMemory(g_libGTASA + off, &limit, sizeof(limit));
#else
    constexpr uintptr_t site = 0x70A474;
    const uint32_t inst = *reinterpret_cast<const uint32_t*>(g_libGTASA + site);
    if (inst != 0xb9001288u && inst != 0xd503201fu) {
        Log("FPS limit refused: unexpected ARM64 instruction 0x%x", inst);
        return false;
    }
    if (inst != 0xd503201fu) CHook::NOP(g_libGTASA + site, 1);
#endif
    requestedGameFPS = fps;
    RsGlobal->maxFPS = fps;
    NotifyDisplayFPS(fps,"engine-cap");
    Log("NEXTGEN FPS limit requested: %d (engine cap, not measured FPS)", fps);
    return true;
}

void MaintainFPSLimitOnGameThread() {
    if (!RsGlobal || !g_libGTASA) return;
    int fps=pendingGameFPS.exchange(0);
    if (!fps && !requestedGameFPS && !failedGameFPS) {
        fps=pSettings?pSettings->Get().iFPSCount:60;
        if (fps<30 || fps>240) fps=60;
    }
    if (fps && fps!=requestedGameFPS) {
        if (!ApplyFPSLimitOnGameThread(fps)) failedGameFPS=fps;
        else failedGameFPS=0;
    }
    if (requestedGameFPS>0 && RsGlobal->maxFPS!=requestedGameFPS) {
        Log("[FPS][ENGINE] restored cap %d -> %d",RsGlobal->maxFPS,requestedGameFPS);
        RsGlobal->maxFPS=requestedGameFPS;
    }
}
void RefreshFPSAtSpawn() {
    MaintainFPSLimitOnGameThread();
    if (requestedGameFPS>0) NotifyDisplayFPS(requestedGameFPS,"spawn");
    Log("[FPS][ENGINE] spawn cap=%d actual=%d",requestedGameFPS,RsGlobal?RsGlobal->maxFPS:0);
}

void ApplyFPSPatch(uint8_t fps) {
    if (fps < 30 || fps > 240) return;
    pendingGameFPS.store(fps);
}

void ApplyInGamePatches()
{
    Log("Installing patches (ingame)..");

    /*                     */
    // CTheZones::ZonesVisited[100]
    memset((void*)(g_libGTASA + (VER_x32 ? 0x0098D252 : 0xC1BF92)), 1, 100);
    // CTheZones::ZonesRevealed
    *(uint32_t*)(g_libGTASA + (VER_x32 ? 0x0098D2B8 : 0xC1BFF8)) = 100;

    // CPlayerPed::CPlayerPed task fix
#if VER_x32
    CHook::WriteMemory(g_libGTASA + 0x004C36E2, (uintptr_t)"\xE0", 1);
#else
    CHook::WriteMemory(g_libGTASA + 0x5C0BC4, (uintptr_t)"\x34\x00\x80\x52", 4);
#endif
    // radar draw blips
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x0043FE5A : 0x52522C), 2);
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x004409AE : 0x525E14), 2);

//	CHook::WriteMemory(g_libGTASA + 0x00341F84, (uintptr_t)"\x00\xF0\x21\xBE", 4);

    CHook::RET("_ZN4CPed31RemoveWeaponWhenEnteringVehicleEi"); // CPed::RemoveWeaponWhenEnteringVehicle

    // no vehicle audio processing
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x00553E96 : 0x674610), 2);
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x00561AC2 : 0x682C1C), 2);
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x0056BED4 : 0x68DD0C), 2);

    // Disable in-game radio
    CHook::RET("_ZN20CAERadioTrackManager7ServiceEi");

    //
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x2ABA08 : 0x36A6E8), 2); //
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x2ABA14 : 0x36A6F8), 2); //
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x2AB4A6 : 0x36A190), 2); //
}

int32_t CWorld__FindPlayerSlotWithPedPointer(CPed* pPlayersPed)
{
    for(int i = 0; i < MAX_PLAYERS; ++i)
    {
        if(CWorld::Players[i].m_pPed == pPlayersPed)
            return i;
    }
    return -1;
}

void DisableAutoAim()
{
    CHook::RET("_ZN10CPlayerPed22FindWeaponLockOnTargetEv"); // CPedSamp::FindWeaponLockOnTarget
    CHook::RET("_ZN10CPlayerPed26FindNextWeaponLockOnTargetEP7CEntityb"); // CPedSamp::FindNextWeaponLockOnTarget
    CHook::RET("_ZN4CPed21SetWeaponLockOnTargetEP7CEntity"); // CPed::SetWeaponLockOnTarget
}

// V41.1: suppress only the stock GTA artwork/bar draw calls.
// Keep LoadSplashes, the black clear, fade/update logic and loading timers.
static void SuppressStockLoadingArtwork()
{
    if (!g_libGTASA) return;
#if VER_x32
    constexpr uintptr_t splashDraw = 0x43B1AC;
    constexpr uintptr_t barDraw = 0x43B57C;
    const unsigned char expectedSplash[4] = {0x62, 0xF5, 0x9A, 0xE9};
    const unsigned char expectedBar[4] = {0x57, 0xF5, 0x46, 0xE9};
    const unsigned char nop[4] = {0x00, 0xBF, 0x00, 0xBF};
#else
    constexpr uintptr_t splashDraw = 0x5205D4;
    constexpr uintptr_t barDraw = 0x5209B8;
    const unsigned char expectedSplash[4] = {0xDB, 0x33, 0xF4, 0x97};
    const unsigned char expectedBar[4] = {0x52, 0x05, 0xF4, 0x97};
    const unsigned char nop[4] = {0x1F, 0x20, 0x03, 0xD5};
#endif
    const auto* splash = reinterpret_cast<const unsigned char*>(g_libGTASA + splashDraw);
    const auto* bar = reinterpret_cast<const unsigned char*>(g_libGTASA + barDraw);
    const bool splashPatched = memcmp(splash, nop, sizeof(nop)) == 0;
    const bool barPatched = memcmp(bar, nop, sizeof(nop)) == 0;
    if ((!splashPatched && memcmp(splash, expectedSplash, sizeof(nop)) != 0) ||
        (!barPatched && memcmp(bar, expectedBar, sizeof(nop)) != 0)) {
        Log("V41.1: stock loading artwork patch skipped (unexpected instructions)");
        return;
    }
    if (!splashPatched) CHook::NOP(g_libGTASA + splashDraw, VER_x32 ? 2 : 1);
    if (!barPatched) CHook::NOP(g_libGTASA + barDraw, VER_x32 ? 2 : 1);
#if VER_x32
    // Thumb branch from the verified first instruction of the unused 16:9
    // splash-name path to the native fallback size calculation.
    constexpr uintptr_t layoutStart=0x43b0aa,layoutEnd=0x43b0d8;
    constexpr uint16_t originalLayout=0x484b,originalTarget=0xed9d;
    constexpr uint16_t skipLayout=0xe000u|((layoutEnd-layoutStart-4u)/2u);
    const uint16_t layoutWord=*reinterpret_cast<const uint16_t*>(g_libGTASA+layoutStart);
    if((layoutWord==originalLayout||layoutWord==skipLayout)&&*reinterpret_cast<const uint16_t*>(g_libGTASA+layoutEnd)==originalTarget){
        if(layoutWord!=skipLayout)CHook::Write(g_libGTASA+layoutStart,skipLayout);
        Log("[LOADING][SPLASH] unused stock artwork layout bypassed (ARM32)");
    }else Log("[LOADING][SPLASH] ARM32 layout bypass skipped: unexpected instructions");
#else
    // Stock sprite draw is already NOPed above. Skip its unused aspect/name
    // calculation, which dereferences a missing mobile splash on 16:9 screens.
    // The black rectangle, splash loading, fade state and render-state setup remain.
    constexpr uintptr_t layoutStart = 0x52048C;
    constexpr uintptr_t layoutEnd = 0x520588;
    constexpr uint32_t originalLayout = 0xB9800269; // ldrsw x9, [x19]
    constexpr uint32_t originalTarget = 0x910023E0; // add x0, sp, #8
    constexpr uint32_t skipLayout = 0x14000000u | ((layoutEnd-layoutStart)/4u);
    const uint32_t layoutWord = *reinterpret_cast<const uint32_t*>(g_libGTASA+layoutStart);
    const uint32_t targetWord = *reinterpret_cast<const uint32_t*>(g_libGTASA+layoutEnd);
    if ((layoutWord == originalLayout || layoutWord == skipLayout) && targetWord == originalTarget) {
        if (layoutWord != skipLayout) CHook::Write(g_libGTASA+layoutStart, skipLayout);
        Log("[LOADING][SPLASH] unused stock artwork layout bypassed (ARM64)");
    } else {
        Log("[LOADING][SPLASH] layout bypass skipped: unexpected instructions");
    }
#endif
    Log("V41.1: stock loading artwork and bar suppressed");
}

void ApplyPatches_level0()
{
    Log("ApplyPatches_level0");
    SuppressStockLoadingArtwork();
    CHook::Write(g_libGTASA + (VER_x32 ? 0x006783C0 : 0x84E7A8), &CWorld::Players);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x00679B5C : 0x8516D8), &CWorld::PlayerInFocus);

    // From CGame::Init2
    CHook::RET("_ZN8CClothes4InitEv"); // CClothes::Init
    CHook::RET("_ZN8CClothes13RebuildPlayerEP10CPlayerPedb"); // CClothes::RebuildPlayer

    CHook::Redirect("_ZN6CWorld28FindPlayerSlotWithPedPointerEPv", &CWorld__FindPlayerSlotWithPedPointer);

    // 3 touch end
#if VER_x32
    CHook::WriteMemory(g_libGTASA + 0x0026B03C, (uintptr_t)"\x03\x20", 2); // OS_PointerGetNumber
	CHook::WriteMemory(g_libGTASA + 0x0026B046, (uintptr_t) "\x03\x28", 2); // OS_PointerGetType
	CHook::WriteMemory(g_libGTASA + 0x002700AC, (uintptr_t) "\x03\x28", 2); // LIB_PointerGetCoordinates
	CHook::WriteMemory(g_libGTASA + 0x00270118, (uintptr_t) "\x03\x28", 2); // LIB_PointerGetWheel
	CHook::WriteMemory(g_libGTASA + 0x00270164, (uintptr_t) "\x03\x28", 2); // LIB_PointerDoubleClicked
	CHook::WriteMemory(g_libGTASA + 0x002700F2, (uintptr_t) "\x03\x2A", 2); // LIB_PointerGetButton
#else
    CHook::WriteMemory(g_libGTASA + 0x320844, (uintptr_t)"\x60\x00\x80\x52", 4); // OS_PointerGetNumber
    CHook::WriteMemory(g_libGTASA + 0x320850, (uintptr_t) "\x1F\x0C\x00\x71", 4); // OS_PointerGetType
    CHook::WriteMemory(g_libGTASA + 0x326FEC, (uintptr_t) "\x1F\x0C\x00\x71", 4); // LIB_PointerGetCoordinates
    CHook::WriteMemory(g_libGTASA + 0x32706C, (uintptr_t) "\x1F\x0C\x00\x71", 4); // LIB_PointerGetWheel
    CHook::WriteMemory(g_libGTASA + 0x3270AC, (uintptr_t) "\x1F\x0C\x00\x71", 4); // LIB_PointerDoubleClicked
    CHook::WriteMemory(g_libGTASA + 0x327040, (uintptr_t) "\x1F\x0D\x00\x71", 4); // LIB_PointerGetButton
#endif

// fix aplha raster
#if VER_x32
    CHook::WriteMemory(g_libGTASA + 0x001AE8DE, (uintptr_t)"\x01\x22", 2);
#else
    CHook::WriteMemory(g_libGTASA + 0x23FDE0, (uintptr_t)"\x22\x00\x80\x52", 4);
#endif
    DisableAutoAim();

    CHook::RET("_ZN6CTrain10InitTrainsEv"); // CTrain::InitTrains

    CHook::RET("_ZN8CClothes4InitEv"); // CClothes::Init()
    CHook::RET("_ZN8CClothes13RebuildPlayerEP10CPlayerPedb"); // CClothes::RebuildPlayer

    CHook::RET("_ZNK35CPedGroupDefaultTaskAllocatorRandom20AllocateDefaultTasksEP9CPedGroupP4CPed"); // AllocateDefaultTasks
    CHook::RET("_ZN6CGlass4InitEv"); // CGlass::Init
    CHook::RET("_ZN8CGarages17Init_AfterRestartEv"); // CGarages::Init_AfterRestart
    CHook::RET("_ZN6CGangs10InitialiseEv"); // CGangs::Initialise
    CHook::RET("_ZN5CHeli9InitHelisEv"); // CHeli::InitHelis(void)
    CHook::RET("_ZN11CFileLoader10LoadPickupEPKc"); // CFileLoader::LoadPickup

    // entryexit
    CHook::RET("_ZN17CEntryExitManager22PostEntryExitsCreationEv");
}

void ApplyPatches()
{
    Log("Installing patches..");

    CHook::RET("_ZN17CVehicleModelInfo17SetCarCustomPlateEv"); // default plate

    CHook::RET("_Z16SaveGameForPause10eSaveTypesPc"); //                              .

#if VER_x32
    //
	CHook::WriteMemory(g_libGTASA + 0x00442120, (uintptr_t)"\x2C\xE0", 2); // B 0x44217c
	CHook::WriteMemory(g_libGTASA + 0x0044217C, (uintptr_t)"\x30\x46", 2); // mov r0, r6
	// CRadar::DrawEntityBlip (translate color)
	CHook::WriteMemory(g_libGTASA + 0x004404C0, (uintptr_t)"\x3A\xE0", 2); // B 0x440538
	CHook::WriteMemory(g_libGTASA + 0x00440538, (uintptr_t)"\x30\x46", 2); // mov r0, r6

	// CRadar::DrawCoordBlip (translate color)
	CHook::WriteMemory(g_libGTASA + 0x0043FB5E, (uintptr_t)"\x12\xE0", 2); // B 0x43fb86
	CHook::WriteMemory(g_libGTASA + 0x0043FB86, (uintptr_t)"\x48\x46", 2); // mov r0, r9
	CHook::WriteMemory(g_libGTASA + 0x002AB5C6, (uintptr_t)"\x00\x21", 2);
#else
    //
    CHook::WriteMemory(g_libGTASA + 0x52737C, (uintptr_t)"\x1E\x00\x00\x14", 4); // B 0x5273F4
    CHook::WriteMemory(g_libGTASA + 0x5273F4, (uintptr_t)"\xE1\x03\x14\x2A", 4); // mov w1, w20

    // CRadar::DrawEntityBlip (translate color)
    CHook::WriteMemory(g_libGTASA + 0x5258D8, (uintptr_t)"\x22\x00\x00\x14", 4); // B 0x525960
    CHook::WriteMemory(g_libGTASA + 0x525960, (uintptr_t)"\xE1\x03\x16\x2A", 4); // mov w1, W22

    // CRadar::DrawCoordBlip (translate color)
    CHook::WriteMemory(g_libGTASA + 0x524F58, (uintptr_t)"\xCC\xFF\xFF\x17", 4); // B 0x524E88
    CHook::WriteMemory(g_libGTASA + 0x524E88, (uintptr_t)"\xE1\x03\x16\x2A", 4); // mov w1, W22
    //CHook::WriteMemory(g_libGTASA + 0x002AB5C6, (uintptr_t)"\x00\x21", 2);

    // crash legend
    CHook::NOP(g_libGTASA + 0x36A690, 1);
#endif

    CHook::RET("_ZN12CAudioEngine16StartLoadingTuneEv"); //

    // DefaultPCSaveFileName
    char* DefaultPCSaveFileName = (char*)(g_libGTASA + (VER_x32 ? 0x006B012C : 0x88CB08));
    memcpy(DefaultPCSaveFileName, "GTASAMP", 8);

#if VER_x32
    CHook::NOP(g_libGTASA + 0x003F61B6, 2);	// CCoronas::RenderSunReflection crash
	CHook::NOP(g_libGTASA + 0x00584884, 2);	//                                   	(       ,          and etc )
	CHook::NOP(g_libGTASA + 0x00584850, 2);	//                                  	(       ,          and etc )
#else
    CHook::NOP(g_libGTASA + 0x004D8700, 1);  // CCoronas::RenderSunReflection crash
    CHook::NOP(g_libGTASA + 0x006A852C, 1);  //                                     (       ,          and etc )
    CHook::NOP(g_libGTASA + 0x006A84E0, 1);  //                                    (       ,          and etc )

#endif

    CHook::RET("_ZN17CVehicleRecording4LoadEP8RwStreamii"); // CVehicleRecording::Load

    CHook::RET("_ZN18CMotionBlurStreaks6UpdateEv");
    CHook::RET("_ZN7CCamera16RenderMotionBlurEv");

    CHook::RET("_ZN11CPlayerInfo17FindObjectToStealEP4CPed"); // Crash
    CHook::RET("_ZN26CAEGlobalWeaponAudioEntity21ServiceAmbientGunFireEv");	// CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire
    CHook::RET("_ZN30CWidgetRegionSteeringSelection4DrawEv"); // CWidgetRegionSteeringSelection::Draw
    CHook::RET("_ZN23CTaskSimplePlayerOnFoot18PlayIdleAnimationsEP10CPlayerPed");	// CTaskSimplePlayerOnFoot::PlayIdleAnimations
    CHook::RET("_ZN13CCarEnterExit17SetPedInCarDirectEP4CPedP8CVehicleib");	// CCarEnterExit::SetPedInCarDirect
    CHook::RET("_ZN6CRadar10DrawLegendEiii"); // CRadar::DrawLgegend
    CHook::RET("_ZN6CRadar19AddBlipToLegendListEhi"); // CRadar::AddBlipToLegendList

    CHook::RET("_ZN11CAutomobile35CustomCarPlate_BeforeRenderingStartEP17CVehicleModelInfo"); // CAutomobile::CustomCarPlate_BeforeRenderingStart
    CHook::RET("_ZN11CAutomobile33CustomCarPlate_AfterRenderingStopEP17CVehicleModelInfo"); // CAutomobile::CustomCarPlate_AfterRenderingStop
    CHook::RET("_ZN7CCamera8CamShakeEffff"); // CCamera::CamShake
    CHook::RET("_ZN7CEntity23PreRenderForGlassWindowEv"); // CEntity::PreRenderForGlassWindow
    CHook::RET("_ZN8CMirrors16RenderReflBufferEb"); // CMirrors::RenderReflBuffer
    CHook::RET("_ZN4CHud23DrawBustedWastedMessageEv"); // CHud::DrawBustedWastedMessage //
    CHook::RET("_ZN4CHud14SetHelpMessageEPKcPtbbbj"); // CHud::SetHelpMessage
    CHook::RET("_ZN4CHud24SetHelpMessageStatUpdateEhtff"); // CHud::SetHelpMessageStatUpdate
    CHook::RET("_ZN6CCheat16ProcessCheatMenuEv"); // CCheat::ProcessCheatMenu
    CHook::RET("_ZN6CCheat13ProcessCheatsEv"); // CCheat::ProcessCheats
    CHook::RET("_ZN6CCheat16AddToCheatStringEc"); // CCheat::AddToCheatString
    CHook::RET("_ZN6CCheat12WeaponCheat1Ev"); // CCheat::WeaponCheat1
    CHook::RET("_ZN6CCheat12WeaponCheat2Ev"); // CCheat::WeaponCheat2
    CHook::RET("_ZN6CCheat12WeaponCheat3Ev"); // CCheat::WeaponCheat3
    CHook::RET("_ZN6CCheat12WeaponCheat4Ev"); // CCheat::WeaponCheat4
    CHook::RET("_ZN8CGarages14TriggerMessageEPcsts"); // CGarages::TriggerMessage

    CHook::RET("_ZN11CPopulation6AddPedE8ePedTypejRK7CVectorb"); // CPopulation::AddPed
    CHook::RET("_ZN6CPlane27DoPlaneGenerationAndRemovalEv"); // CPlane::DoPlaneGenerationAndRemoval

    CHook::RET("_ZN10CEntryExit19GenerateAmbientPedsERK7CVector"); // CEntryExit::GenerateAmbientPeds
    CHook::RET("_ZN8CCarCtrl31GenerateOneEmergencyServicesCarEj7CVector"); // CCarCtrl::GenerateOneEmergencyServicesCar
    CHook::RET("_ZN11CPopulation17AddPedAtAttractorEiP9C2dEffect7CVectorP7CEntityi"); // CPopulation::AddPedAtAttractor crash. wtf stuff?

    CHook::RET("_ZN7CDarkel26RegisterCarBlownUpByPlayerEP8CVehiclei"); // CDarkel__RegisterCarBlownUpByPlayer_hook
    CHook::RET("_ZN7CDarkel25ResetModelsKilledByPlayerEi"); // CDarkel__ResetModelsKilledByPlayer_hook
    CHook::RET("_ZN7CDarkel25QueryModelsKilledByPlayerEii"); // CDarkel__QueryModelsKilledByPlayer_hook
    CHook::RET("_ZN7CDarkel27FindTotalPedsKilledByPlayerEi"); // CDarkel__FindTotalPedsKilledByPlayer_hook
    CHook::RET("_ZN7CDarkel20RegisterKillByPlayerEPK4CPed11eWeaponTypebi"); // CDarkel__RegisterKillByPlayer_hook

    CHook::NOP(g_libGTASA + (VER_x32 ? 0x0046BE88 : 0x55774C), 1);	// CStreaming::ms_memoryAvailable = (int)v24
#if VER_x32
    CHook::NOP(g_libGTASA + (VER_2_1 ? 0x0040BF26 : 0x3AC8B2), 2); 	// CMessages::AddBigMessage from CPlayerInfo::KillPlayer

	CHook::NOP(g_libGTASA + (VER_2_1 ? 0x004C5902 : 0x454A88), 2);  // CCamera::ClearPlayerWeaponMode from CPedSamp::ClearWeaponTarget
	//CHook::NOP(g_libGTASA + 0x2FEE76, 2);	// CGarages::RespraysAreFree = true in CRunningScript::ProcessCommands800To899
	CHook::NOP(g_libGTASA + (VER_2_1 ? 0x003F395E : 0x39840A), 2);	// CStreaming::Shutdown from CGame::Shutdown

	//	CHook::WriteMemory(g_libGTASA + 0x2C3868, "\x00\x20\x70\x47", 4); 					// CGameLogic::IsCoopGameGoingOn
	CHook::WriteMemory(g_libGTASA + 0x001D16EA, "\x4F\xF4\x00\x10\x4F\xF4\x80\x06", 8); 	// RenderQueue::RenderQueue
	CHook::WriteMemory(g_libGTASA + 0x001D193A, "\x4F\xF4\x00\x16", 4); 	// RenderQueue::RenderQueue
#endif
    CHook::RET("_ZN10CPlayerPed14AnnoyPlayerPedEb"); // CPedSamp::AnnoyPlayerPed
    CHook::RET("_ZN11CPopulation15AddToPopulationEffff");	// CPopulation::AddToPopulation

    CHook::RET("_ZN23CAEPedSpeechAudioEntity11AddSayEventEisjfhhh"); // CPed::Say
}

void InstallVehicleEngineLightPatches()
{
    // типо фикс задних фар
    CHook::WriteMemory(g_libGTASA + 0x591272, (const void*)"\x02", 1);
    CHook::WriteMemory(g_libGTASA + 0x59128E, (const void*)"\x02", 1);
}