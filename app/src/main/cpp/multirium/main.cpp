#include <jni.h>
#include <pthread.h>
#include <syscall.h>
#include <cstdlib>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

#include "main.h"
#include "game/core/game.h"
#include "net/netgame.h"
#include "gui/gui.h"
#include "playertags.h"
#include "audiostream.h"
#include "java/jniutil.h"
#include <dlfcn.h>
#include "StackTrace.h"

#include "game/control/multitouch.h"
#include "armhook/patch.h"
#include "util/CUtil.h"
#include "java/Loader.h"

// voice
#include "voice/Plugin.h"

#include "vendor/armhook/patch.h"
#include "vendor/str_obfuscator/str_obfuscator.hpp"

#include "settings.h"
#include "crashlytics.h"
#include "java/CHud.h"
#include "java/CChat.h"
#include "gui/CFontRenderer.h"

JavaVM* javaVM;

char* g_pszStorage = nullptr;

CGUI* pGUI = nullptr;
CGame *pGame = nullptr;

CNetGame *pNetGame = nullptr;
CPlayerTags* pPlayerTags = nullptr;
CSnapShotHelper* pSnapShotHelper = nullptr;
CAudioStream* pAudioStream = nullptr;
CJavaWrapper* pJavaWrapper = nullptr;
CSettings* pSettings = nullptr;
//CVoice* pVoice = nullptr;

static std::atomic<int>      g_launcherSkinId{34};
static std::atomic<bool>     g_launcherNeedApplySkin{false};
static std::atomic<int>      g_launcherApplyFrameCounter{0};

static std::atomic<bool>     g_launcherNeedSetupScene{true};
static std::atomic<int>      g_launcherSetupFrameCounter{0};

static std::atomic<uint32_t> g_launcherHoldUntilTick{0};
static std::atomic<bool>     g_launcherForceHold{true};

static std::atomic<bool>     g_inLauncherScene{false};
static std::atomic<bool>     g_launcherDidInitialTeleport{false};

static std::atomic<bool>     g_launcherRebuildDone{false};
static std::atomic<bool>     g_launcherControlsLocked{false};

static std::atomic<uint32_t> g_nextReassertControlTick{0};
static std::atomic<uint32_t> g_lastTouchResetTick{0};

static std::atomic<bool> g_launcherDidRespawn{false};
static std::atomic<int>  g_launcherRespawnFrames{0};
static char g_pendingNick[64] = {0};

//CCamera TheCamera;

bool bDebug = false;
bool bGameInited = false;
bool bNetworkInited = false;

void ReadSettingFile()
{
	pSettings = new CSettings();

	firebase::crashlytics::SetUserId(pSettings->Get().szNickName);
}

void DoDebugStuff()
{
	// ...

	RwMatrix mat = pGame->FindPlayerPed()->m_pPed->GetMatrix().ToRwMatrix();
	
	for (int i = 0; i < 100; i++)
	{
		CPlayerPed* ped = pGame->NewPlayer(i, mat.pos.x + i, mat.pos.y, mat.pos.z, 0.0f, false, false);
		//ped->SetCollisionChecking(false);
		//ped->SetGravityProcessing(false);
	}
}

uintptr_t g_libGTASA = 0x00;
uintptr_t g_libMultirium = 0x00;

void DoInitStuff()
{
	if (!bGameInited)
	{
		pPlayerTags = new CPlayerTags();
		pSnapShotHelper = new CSnapShotHelper();
		pAudioStream = new CAudioStream();
		pAudioStream->Initialize();

		//pUI->chat()->setVisible(true);
        CHud::toggleAll(false, true);
        CChat::ToggleChat(true);

		pGame->Initialize();
		pGame->SetMaxStats();
		pGame->ToggleThePassingOfTime(false);

		// voice
		LogVoice(OBFUSCATE("[dbg:multirium:load] : module loading..."));

		for (const auto& loadCallback : Samp::loadCallbacks) {
			if (loadCallback != nullptr) {
				loadCallback();
			}
		}

		Samp::loadStatus = true;

		LogVoice(OBFUSCATE("[dbg:multirium:load] : module loaded"));

        JNIEnv *env = CJavaWrapper::GetEnv();
        jmethodID methods = env->GetStaticMethodID(CLoader::clazz, "loadWidgetSettings", "()V");
        env->CallStaticVoidMethod(CLoader::clazz, methods);

		if (bDebug)
		{
            //TheCamera.Restore();
            CCamera::SetBehindPlayer();
			pGame->DisplayHUD(true);
			pGame->EnableClock(false);

			DoDebugStuff();
		}
        if (!bNetworkInited && !bDebug)
        {
            pNetGame = new CNetGame(OBFUSCATE("185.137.93.28"), 7884, pSettings->Get().szNickName, pSettings->Get().szPassword/*g_pass*/);/*cryptor::create("H0ND4").decrypt()*//*""*/
            bNetworkInited = true;

            Log(OBFUSCATE("DoInitStuff end"));
        }
        //CHook::NOP(g_libGTASA + 0x6DAC88, 2); // CPostEffects::MobileRender: emu_SetAltRTContrast
        //CHook::NOP(g_libGTASA + 0x6DAC9C, 2); // CPostEffects::MobileRender: emu_SetAltRTGrading
        bGameInited = true;
	}
}

static inline int ClampSkin(int s) { if (s < 0) return 0; if (s > 311) return 311; return s; }


extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_launcher_MainScreen_setLauncherSkin(JNIEnv*, jobject, jint skinId)
{
const int s = ClampSkin((int)skinId);
g_launcherSkinId.store(s, std::memory_order_relaxed);

if (bNetworkInited && !bDebug) {
g_launcherNeedApplySkin.store(true, std::memory_order_release);
g_launcherApplyFrameCounter.store(0, std::memory_order_relaxed);
}
}


const char *GetClientNickCStr();

extern "C"
JNIEXPORT jstring JNICALL
Java_com_multirium_mobile_launcher_MainScreen_getClientNick(JNIEnv* env, jobject)
{
    const char* nick = GetClientNickCStr();
    if (!nick) nick = "";
    return env->NewStringUTF(nick);
}

const char *GetClientNickCStr() {
    if (pSettings)
    {
        const char* n = pSettings->Get().szNickName;
        if (n && n[0] != '\0') return n;
    }
    return g_pendingNick;
}

void SetNickToSettings(const char *nick);

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_launcher_MainScreen_setClientNick(JNIEnv* env, jobject, jstring jnick)
{
    const char* nick = (jnick ? env->GetStringUTFChars(jnick, nullptr) : nullptr);
    SetNickToSettings(nick);
    if (jnick && nick) env->ReleaseStringUTFChars(jnick, nick);
}

void SetNickToSettings(const char *nick) {
    if (!nick) nick = "";

    std::strncpy(g_pendingNick, nick, sizeof(g_pendingNick) - 1);
    g_pendingNick[sizeof(g_pendingNick) - 1] = '\0';

    if (!pSettings) return;

    auto& cfg = pSettings->Get();
    size_t cap = sizeof(cfg.szNickName);
    if (cap == 0) return;

    std::strncpy(cfg.szNickName, nick, cap - 1);
    cfg.szNickName[cap - 1] = '\0';
}

#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <errno.h>

CJavaWrapper *g_pJavaWrapper = nullptr;

extern "C" {
JNIEXPORT void JNICALL Java_com_multirium_mobile_core_Samp_initializeSAMP(JNIEnv *pEnv, jobject thiz)
{
    if (pEnv && thiz) {
        pJavaWrapper = new CJavaWrapper(pEnv, thiz);
        g_pJavaWrapper = pJavaWrapper;
    }
}

JNIEXPORT void JNICALL Java_com_multirium_mobile_core_Samp_onInputEnd(JNIEnv *pEnv, jobject thiz, jbyteArray str)
{
}

JNIEXPORT void JNICALL Java_com_multirium_mobile_core_Samp_onEventBackPressed(JNIEnv *pEnv, jobject thiz)
{
}
}
void MainLoop()
{
	if (pGame->bIsGameExiting) return;

	DoInitStuff();

	if (pNetGame) {
		pNetGame->Process();
	}

	if (pAudioStream) {
		pAudioStream->Process();
	}

}

void InitGui()
{
	Plugin::OnPluginLoad();
	Plugin::OnSampLoad();

    pGUI = new CGUI();

    CFontRenderer::Initialise();
}

uint32_t GetTickCount()
{
    return CTimer::m_snTimeInMillisecondsNonClipped;
}

// Early diagnostics must not depend on NvUtilInit, RenderWare or Firebase.
static bool g_bootFirebaseReady = false;
static void BootLine(const char* text) {
#if VER_x32
    const char* path = std::getenv("AXIOM_BOOT_LOG");
    if (path && *path) {
        const int fd = open(path, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
        if (fd >= 0) {
            char line[512];
            const int n = snprintf(line, sizeof(line), "[native32] %s\n", text);
            if (n > 0) (void)write(fd, line, std::min(static_cast<size_t>(n), sizeof(line)-1));
            close(fd);
        }
    }
#endif
}

void Log(const char* fmt, ...)
{
    char buffer[0xFF];
    static FILE* flLog = nullptr;

    if(flLog == nullptr && g_pszStorage != nullptr)
    {
        sprintf(buffer, "%s/samp_log.txt", g_pszStorage);
        flLog = fopen(buffer, "a");
    }
    memset(buffer, 0, sizeof(buffer));

    va_list arg;
    va_start(arg, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, arg);
    va_end(arg);

    if (!g_pszStorage) BootLine(buffer);
    if (g_bootFirebaseReady) firebase::crashlytics::Log(buffer);
    __android_log_write(ANDROID_LOG_INFO, "AXL", buffer);

    if(flLog == nullptr) return;
    fprintf(flLog, "%s\n", buffer);
    fflush(flLog);

    return;
}

void LogVoice(const char* fmt, ...)
{
	char buffer[0xFF];
	static FILE* flLog = nullptr;
	const char* pszStorage = g_pszStorage;

	if (flLog == nullptr && pszStorage != nullptr)
	{
		sprintf(buffer, "%sSAMP/%s", pszStorage, SV::kLogFileName);
		flLog = fopen(buffer, "w");
	}

	memset(buffer, 0, sizeof(buffer));

	va_list arg;
	va_start(arg, fmt);
	vsnprintf(buffer, sizeof(buffer), fmt, arg);
	va_end(arg);

	__android_log_write(ANDROID_LOG_INFO, "AXL", buffer);

	if (flLog == nullptr) return;
	fprintf(flLog, "%s\n", buffer);
	fflush(flLog);

	return;
}

struct sigaction act_old;
struct sigaction act1_old;
struct sigaction act2_old;
struct sigaction act3_old;

extern int g_iLastProcessedSkinCollision, g_iLastProcessedEntityCollision, g_iLastRenderedObject;
extern uintptr_t g_dwLastRetAddrCrash;

void handler(int signum, siginfo_t *info, void* contextPtr)
{
    ucontext* context = (ucontext_t*)contextPtr;

    if (act_old.sa_sigaction)
    {
        act_old.sa_sigaction(signum, info, contextPtr);
    }

    if(info->si_signo == SIGSEGV)
    {
        Log("SIGSEGV | Fault address: 0x%x", info->si_addr);

        PRINT_CRASH_STATES(context);

        CStackTrace::printBacktrace();
    }

    return;
}

void handler1(int signum, siginfo_t *info, void* contextPtr)
{
    ucontext* context = (ucontext_t*)contextPtr;

    if (act1_old.sa_sigaction)
    {
        act1_old.sa_sigaction(signum, info, contextPtr);
    }

    if(info->si_signo == SIGABRT)
    {
        Log("SIGABRT | Fault address: 0x%x", info->si_addr);

        PRINT_CRASH_STATES(context);

        CStackTrace::printBacktrace();
    }

    return;
}

void handler2(int signum, siginfo_t *info, void* contextPtr)
{
    ucontext* context = (ucontext_t*)contextPtr;

    if (act2_old.sa_sigaction)
    {
        act2_old.sa_sigaction(signum, info, contextPtr);
    }

    if(info->si_signo == SIGFPE)
    {
        Log("SIGFPE | Fault address: 0x%x", info->si_addr);

        PRINT_CRASH_STATES(context);

        CStackTrace::printBacktrace();
    }

    return;
}

void handler3(int signum, siginfo_t *info, void* contextPtr)
{
    ucontext* context = (ucontext_t*)contextPtr;

    if (act3_old.sa_sigaction)
    {
        act3_old.sa_sigaction(signum, info, contextPtr);
    }

    if(info->si_signo == SIGBUS)
    {
        Log("SIGBUS | Fault address: 0x%x", info->si_addr);

        PRINT_CRASH_STATES(context);

        CStackTrace::printBacktrace();
    }

    return;
}

void ApplyPatches();
void ApplyPatches_level0();
void InstallSpecialHooks();
void InitRenderWareFunctions();
void Log(const char* fmt, ...);

float gVehicleDistanceFromCamera;
float gAngleWithHorizontal;

uint32_t gGameState;
CAudioEngine AudioEngine;
bool RwInitialized;

#include "../java/CPauseMenu.h"

void OS_ThreadSleep(int uS) {
    usleep(uS);
}

void InitialiseGame()
{
    CHook::CallFunction<void>("_Z20Menu_SwitchOffToGamev");
  //  ProcessShaderCache();
   // CGame::Initialise("DATA\\GTA.DAT");
   // CAudioEngine::Restart(&AudioEngine);
  //  if ( gMobileMenu.WantsToLoad )
   //     gMobileMenu.m_WantsToRestartGame = 1;
    CHook::CallFunction<void>("_Z14InitialiseGamev");
}

int SkipBankLoader;
bool isForeground;

#include "../game/mobilemenu/MobileMenu.h"

static void ReadExperimentalGameState() {
#if VER_x32
    // Resolve data using the actual ARM32 ELF exports, not ARM64 offsets.
    gGameState = *reinterpret_cast<uint32_t*>(CHook::getSym("gGameState"));
    AudioEngine = *reinterpret_cast<CAudioEngine*>(CHook::getSym("AudioEngine"));
    RwInitialized = *reinterpret_cast<bool*>(CHook::getSym("RwInitialized"));
    SkipBankLoader = *reinterpret_cast<bool*>(CHook::getSym("SkipBankLoader"));
    isForeground = CHook::CallFunction<bool>("_Z15IsForegroundAppv");
#else
    gGameState = *(uint32_t*)(g_libGTASA + 0xD3D640);
    AudioEngine = *(CAudioEngine*)(g_libGTASA + 0xBB65F8);
    RwInitialized = *(bool*)(g_libGTASA + 0xD3D668);
    SkipBankLoader = *(bool*)(g_libGTASA + 0x85DCE8);
    isForeground = *(bool*)(g_libGTASA + 0xD3D66C);
#endif
}

void DoGameState() {
    ReadExperimentalGameState();

    switch (gGameState) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
            Log("gGameState 0-5");
            // gGameState 0-5
            {
                bool initSuccess = CHook::CallFunction<bool>("_ZN5CGame27InitialiseEssentialsAfterRWEv");
                if (!initSuccess) {
                    RsGlobal->quit = true;
                    break;
                }
                CHook::CallFunction<bool>("_ZN5CGame25InitialiseCoreDataAfterRWEv");
                // CGame::InitialiseCoreDataAfterRW();
                gGameState = 6;
                SkipBankLoader = 0;
            }
            break;

        case 6:
        case 7:
        case 8:
            Log("gGameState 6-8");
            // gGameState 6-8
            InitialiseGame();
            gGameState = 9;
            CHook::CallFunction<void>("_ZN12CAudioEngine21InitialisePostLoadingEv", &AudioEngine);
            // CAudioEngine::InitialisePostLoading(&AudioEngine);
            break;

        case 9:
            Log("== 9");
            {
                uint32_t currentTime = CTimer::GetCurrentTimeInCycles();
                uint32_t cyclesPerMs = CTimer::GetCyclesPerMillisecond();
                double frameTimeThreshold = cyclesPerMs * 0.001 * (1000000.0 / RsGlobal->maxFPS);

                if (RwInitialized && currentTime > frameTimeThreshold) {
                    CHook::CallFunction<void>("_Z11UpdateInputv");
                    CHook::CallFunction<RsEventStatus>("_Z14RsEventHandler7RsEventPv", rsIDLE, 1);
                } else {
                    OS_ThreadSleep(100);
                }
            }
            break;

        default:
            Log("Unknown gGameState");
            break;
    }/*

    if (gGameState >= 6) {
        Log(">= 6");
        if (gGameState - 6 >= 3) {
            Log("- 6 >= 3");
            if (gGameState == 9) {
                Log("== 9");
                uint32_t currentTime = CTimer::GetCurrentTimeInCycles();
                uint32_t cyclesPerMs = CTimer::GetCyclesPerMillisecond();
                double frameTimeThreshold = cyclesPerMs * 0.001 * (1000000.0 / RsGlobal->maxFPS);

                if (RwInitialized && currentTime > frameTimeThreshold) {
                    CHook::CallFunction<void>("_Z11UpdateInputv");
                    CHook::CallFunction<RsEventStatus>("_Z14RsEventHandler7RsEventPv", rsIDLE, 1);
                } else {
                    OS_ThreadSleep(100);
                }
            } else {
                Log("gGameState 6-8");
                // gGameState 6-8
                InitialiseGame();
                gGameState = 9;
                CHook::CallFunction<void>("_ZN12CAudioEngine21InitialisePostLoadingEv", &AudioEngine);
                //CAudioEngine::InitialisePostLoading(&AudioEngine);
            }
        }
    } else {
        Log("gGameState 0-5");
        // gGameState 0-5
        bool initSuccess = CHook::CallFunction<bool>("_ZN5CGame27InitialiseEssentialsAfterRWEv");
        if (!initSuccess) {
            RsGlobal->quit = true;
        }
        CHook::CallFunction<bool>("_ZN5CGame25InitialiseCoreDataAfterRWEv");
       // CGame::InitialiseCoreDataAfterRW();
        gGameState = 6;
        SkipBankLoader = 0;
    }*/

    if (!isForeground) {
        isForeground = true;
    }
}

jint JNI_OnLoad(JavaVM* vm, void* reserved)
{
    javaVM = vm;
    BootLine("JNI_OnLoad enter");
    LOGI("Multirium library loaded! Build time: " __DATE__ " " __TIME__);

    g_libGTASA = CUtil::FindLib("libGTASA.so");
    if (g_libGTASA == 0x00) {
        LOGE("libGTASA.so address was not found! ");
        return JNI_VERSION_1_6;
    }

    g_libMultirium = CUtil::FindLib("libmultirium-client.so");
    if (g_libMultirium == 0x00) {
        LOGE("libmultirium-client.so address was not found! ");
        return JNI_VERSION_1_6;
    }

    BootLine("Firebase initialize");
    firebase::crashlytics::Initialize();
    g_bootFirebaseReady = true;

    uintptr_t libgtasa = CUtil::FindLib("libGTASA.so");
    uintptr_t libMultirium = CUtil::FindLib("libmultirium-client.so");
    uintptr_t libc = CUtil::FindLib("libc.so");

    LOGI("libGTASA.so: 0x%x", libgtasa);
    LOGI("libmultirium-client.so: 0x%x", libMultirium);
    Log("libc.so: 0x%x", libc);
    LOGI("libGTASA.so: %p", (void*)libgtasa);

    char str[100];

    sprintf(str, "0x%x", libgtasa);
    firebase::crashlytics::SetCustomKey("libGTASA.so", str);

    sprintf(str, "0x%x", libMultirium);
    firebase::crashlytics::SetCustomKey("libmultirium-client.so", str);

    sprintf(str, "0x%x", libc);
    firebase::crashlytics::SetCustomKey("libc.so", str);

    CHook::gloslib = GlossOpen("libGTASA.so");

    BootLine("InstallSpecialHooks begin");
    InstallSpecialHooks();
    BootLine("ApplyPatches_level0 begin");
    ApplyPatches_level0();
    BootLine("InitRenderWareFunctions begin");
    InitRenderWareFunctions();
    BootLine("MultiTouch initialize begin");
    MultiTouch::initialize();

#if !VER_x32
    ReadExperimentalGameState();
#else
    // DoGameState is not hooked. Do not copy native state before engine init.
    BootLine("ARM32 unused startup state snapshot skipped");
#endif

  //  CHook::Redirect("_Z11DoGameStatev", &DoGameState);

    //gVehicleDistanceFromCamera = *(float*)(g_libGTASA + 0xD289F8);
    //gAngleWithHorizontal = *(float*)(g_libGTASA + 0xD28A00);

    //TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));

    BootLine("CLoader initJavaClasses begin");
    CLoader::initJavaClasses(vm);

    pGame = new CGame();

    //pVoice = new CVoice();
    //pVoice->Initialize(VOICE_FREQUENCY, CODEC_FREQUENCY, VOICE_SENDRRATE);

    //pthread_t thread;
    //pthread_create(&thread, 0, Init, 0);

    struct sigaction act;
    act.sa_sigaction = handler;
    sigemptyset(&act.sa_mask);
    act.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &act, &act_old);

    struct sigaction act1;
    act1.sa_sigaction = handler1;
    sigemptyset(&act1.sa_mask);
    act1.sa_flags = SA_SIGINFO;
    sigaction(SIGABRT, &act1, &act1_old);

    struct sigaction act2;
    act2.sa_sigaction = handler2;
    sigemptyset(&act2.sa_mask);
    act2.sa_flags = SA_SIGINFO;
    sigaction(SIGFPE, &act2, &act2_old);

    struct sigaction act3;
    act3.sa_sigaction = handler3;
    sigemptyset(&act3.sa_mask);
    act3.sa_flags = SA_SIGINFO;
    sigaction(SIGBUS, &act3, &act3_old);

    BootLine("JNI_OnLoad complete");
    return JNI_VERSION_1_6;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_multirium_mobile_launcher_MainScreen_ProcessConnecting(JNIEnv *env, jobject thiz) {
    // TODO: implement ProcessConnecting()
    Log("nativeProcessConnecting: START");

    if (pNetGame) {
        Log("nativeProcessConnecting: Calling pNetGame->ProcessConnecting()");
        pNetGame->ProcessConnecting();
    }
}