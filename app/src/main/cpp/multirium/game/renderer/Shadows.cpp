//
// Created by plaka on 18.10.2023.
//

#include "Shadows.h"
#include "game/core/Camera.h"
#include "game/RW/TxdStore.h"
#include "game/core/core/Rect.h"
#include "game/core/pipelines/CustomBuilding/CustomBuildingDNPipeline.h"
#include "patch.h"
#include "game/core/Timer.h"
#include "game/graphics/nextgen/GraphicsSettings.h"
#include "game/graphics/nextgen/SoftShadows.h"
#include <android/log.h>
#include <atomic>
#include <array>
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <sys/mman.h>
#include <unistd.h>

namespace {
using namespace NextGenGraphics;
constexpr char shadowTag[] = "NEXTGEN_GRAPHICS";
// Both uploaded ELF builds export RenderStoredShadows(bool), not (...Ev).
using NativeRenderShadows = void (*)(bool);
NativeRenderShadows originalRenderShadows = nullptr;
std::atomic<int> softShadowMode{-1};
std::atomic<bool> softShadowHookReady{false};

static_assert(sizeof(CRegisteredShadow) == (VER_x32 ? 52 : 64));
static_assert(offsetof(CRegisteredShadow, m_pTexture) == (VER_x32 ? 36 : 40));
static_assert(offsetof(CRegisteredShadow, m_pRTShadow) == (VER_x32 ? 40 : 48));
static_assert(offsetof(CRegisteredShadow, m_nIntensity) == (VER_x32 ? 44 : 56));
static_assert(offsetof(CRegisteredShadow, m_nType) == (VER_x32 ? 46 : 58));
static_assert(MAX_STORED_SHADOWS == 48);

bool KnownShadowTexture(const RwTexture* tex) {
    if (!tex || !tex->raster) return false;
    for (const char* name : {"shad_car", "shad_ped", "shad_heli", "shad_bike", "shad_rcbaron"}) {
        if (std::strncmp(tex->name, name, sizeof(tex->name)) == 0) return true;
    }
    return false;
}

void RenderSoftStoredShadows(bool finalPass) {
    if (!originalRenderShadows) return; // Never installed without valid original.
    const auto& cfg = Settings();
    const int mode = softShadowMode.load(std::memory_order_relaxed);
    const bool enabled = cfg.enabled && cfg.profile != GraphicsProfile::Original &&
                         (mode < 0 ? cfg.softShadows : mode != 0);
    auto& count = CShadows::ShadowsStoredToBeRendered;
    auto& shadows = CShadows::asShadowsStored;
    const std::size_t n = count;
    static bool observed[2]{};
    if (!observed[finalPass]) {
        observed[finalPass] = true;
        __android_log_print(ANDROID_LOG_INFO, shadowTag,
            "Stored shadow pass: final=%d count=%u enabled=%d", int(finalPass), unsigned(n), int(enabled));
    }
    if (!enabled || n == 0 || n > shadows.size()) {
        originalRenderShadows(finalPass);
        return;
    }
    // The native routine clears the batch-rendered bit at the start of BOTH
    // passes, so a stale bit from pass 0 must not exclude entries on pass 1.
    // The native routine also already requests linear raster filtering.
    const auto backup = shadows;
    const auto tier=CoatSamplingProfile(cfg);
    const std::size_t budget = tier <= GraphicsProfile::Low ? 4 :
                               tier == GraphicsProfile::Medium ? 8 : tier == GraphicsProfile::High ? 12 : 16;
    constexpr float softness=0.11f;
    const auto expanded = ExpandProjectedShadows(shadows.data(), n, shadows.size(), budget, softness,
        [](const CRegisteredShadow& entry) {
            return entry.m_nType == SHADOW_DEFAULT && !entry.m_pRTShadow &&
                   !entry.m_bDrawOnWater && KnownShadowTexture(entry.m_pTexture);
        });
    if (expanded == n) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            __android_log_print(ANDROID_LOG_INFO, shadowTag,
                "Soft shadows: no eligible mask or no free slots (count=%u)", unsigned(n));
        }
        originalRenderShadows(finalPass);
        return;
    }
    count = static_cast<uint16>(expanded);
    static bool logged[2]{};
    if (!logged[finalPass]) {
        logged[finalPass] = true;
        __android_log_print(ANDROID_LOG_INFO, shadowTag,
            "Soft shadows active: final=%d native=%u extra=%u", int(finalPass), unsigned(n), unsigned(expanded - n));
    }
    originalRenderShadows(finalPass);
    // Disassembly on both ABIs: false leaves the queue; true clears it.
    // Restore the original masks before the next pass, without duplicating
    // entries twice or resurrecting a queue that the engine consumed.
    const std::size_t expected = finalPass ? 0 : expanded;
    if (count == expected) {
        for (std::size_t i = 0; i < n; ++i) {
            const bool rendered = shadows[i].m_bAlreadyRenderedInBatch;
            shadows[i] = backup[i];
            if (!finalPass) shadows[i].m_bAlreadyRenderedInBatch = rendered;
        }
        for (std::size_t i = n; i < expanded; ++i) shadows[i] = backup[i];
        if (!finalPass) count = static_cast<uint16>(n);
    } else {
        softShadowMode.store(0, std::memory_order_relaxed);
        __android_log_print(ANDROID_LOG_WARN, shadowTag,
            "Soft shadows disabled: unexpected native queue final=%d expected=%u actual=%u",
            int(finalPass), unsigned(expected), unsigned(count));
    }
}

// Avoid inline prologue patching/trampolines. Both exact ELF files have four
// renderer calls through this JUMP_SLOT. Check the current resolved pointer
// before writing; on another build or a competing hook, leave it alone.
bool InstallVerifiedShadowPlt() {
    constexpr uintptr_t entryRva = VER_x32 ? 0x005BA771 : 0x006DEF10;
    constexpr uintptr_t slotRva = VER_x32 ? 0x0067148C : 0x00842490;
    constexpr size_t expectedSize = VER_x32 ? 1652 : 1724;
    if (!g_libGTASA || !CHook::gloslib) return false;
    size_t symbolSize = 0;
    const uintptr_t symbol = GlossSymbol(CHook::gloslib,
        "_ZN8CShadows19RenderStoredShadowsEb", &symbolSize);
    const uintptr_t expected = g_libGTASA + entryRva;
    // GlossSymbol implementations may return an untagged Thumb address.
    const uintptr_t modeBit = VER_x32 ? uintptr_t(1) : uintptr_t(0);
    if (!symbol || (symbol & ~modeBit) != (expected & ~modeBit) ||
        (symbolSize != 0 && symbolSize != expectedSize)) {
        __android_log_print(ANDROID_LOG_WARN, shadowTag,
            "Shadow PLT skipped: native symbol/size mismatch (size=%zu)", symbolSize);
        return false;
    }
    const uintptr_t address = g_libGTASA + slotRva;
    const long pageSize = sysconf(_SC_PAGESIZE);
    if (pageSize <= 0) return false;
    const uintptr_t page = address - address % static_cast<uintptr_t>(pageSize);
    // Read the actual mapping permissions and only patch a readable data page.
    FILE* maps = std::fopen("/proc/self/maps", "r");
    if (!maps) return false;
    int prot = 0;
    char line[512];
    while (std::fgets(line, sizeof(line), maps)) {
        unsigned long long start = 0, end = 0;
        char permissions[5]{};
        if (std::sscanf(line, "%llx-%llx %4s", &start, &end, permissions) != 3) continue;
        if (page < start || page + static_cast<uintptr_t>(pageSize) > end) continue;
        if (permissions[0] == 'r') prot |= PROT_READ;
        if (permissions[1] == 'w') prot |= PROT_WRITE;
        if (permissions[2] == 'x') prot |= PROT_EXEC;
        break;
    }
    std::fclose(maps);
    if (!(prot & PROT_READ) || (prot & PROT_EXEC)) return false;
    auto* slot = reinterpret_cast<uintptr_t*>(address);
    const uintptr_t replacement = reinterpret_cast<uintptr_t>(&RenderSoftStoredShadows);
    if (*slot == replacement && originalRenderShadows) return true;
    if (*slot != expected) {
        __android_log_print(ANDROID_LOG_WARN, shadowTag,
            "Shadow PLT skipped: current slot does not point to expected native entry");
        return false;
    }
    const bool changeProtection = !(prot & PROT_WRITE);
    if (changeProtection && mprotect(reinterpret_cast<void*>(page), pageSize, prot | PROT_WRITE) != 0) {
        __android_log_print(ANDROID_LOG_WARN, shadowTag, "Shadow PLT skipped: mprotect failed");
        return false;
    }
    originalRenderShadows = reinterpret_cast<NativeRenderShadows>(expected);
    *slot = replacement;
    if (changeProtection && mprotect(reinterpret_cast<void*>(page), pageSize, prot) != 0)
        __android_log_print(ANDROID_LOG_WARN, shadowTag, "Shadow PLT: could not restore page protection");
    __android_log_print(ANDROID_LOG_INFO, shadowTag,
        "Shadow PLT installed: ABI=%s entry=0x%llx slot=0x%llx", VER_x32 ? "ARMv7" : "ARM64",
        static_cast<unsigned long long>(entryRva), static_cast<unsigned long long>(slotRva));
    return true;
}
}

bool CShadows::SetSoftShadowMode(int mode) {
    softShadowMode.store(mode, std::memory_order_relaxed);
    return softShadowHookReady.load(std::memory_order_acquire);
}


void CShadows::RenderStaticShadows() {

}

void CShadows::AffectColourWithLighting(
        eShadowType shadowType,
        uint8 dayNightIntensity, // packed 2x4 bits for day/night
        uint8 r, uint8 g, uint8 b,
        uint8& outR, uint8& outG, uint8& outB
) {

}

void CShadows::CalcPedShadowValues(CVector sunPosn, float& displacementX, float& displacementY, float& frontX, float& frontY, float& sideX, float& sideY) {
    const auto sunDist = sunPosn.Magnitude2D();
    const auto recip = 1.0f / sunDist;
    const auto mult = (sunDist + 1.0f) * recip;

    displacementX = -sunPosn.x * mult / 2.0f;
    displacementY = -sunPosn.y * mult / 2.0f;

    frontX = -sunPosn.y * recip / 2.0f;
    frontY = +sunPosn.x * recip / 2.0f;

    sideX = -sunPosn.x / 2.0f;
    sideY = -sunPosn.y / 2.0f;
}

void CShadows::StoreCarLightShadow(CVehicle* vehicle, int32 id, RwTexture* texture, CVector* posn, float frontX, float frontY, float sideX, float sideY, uint8 red, uint8 green, uint8 blue, float maxViewAngleCosine) {

}


void CShadows::Init() {
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpShadowCarTex              = RwTextureRead("shad_car",     nullptr);
    gpShadowPedTex              = RwTextureRead("shad_ped",     nullptr);
    gpShadowHeliTex             = RwTextureRead("shad_heli",    nullptr);
    gpShadowBikeTex             = RwTextureRead("shad_bike",    nullptr);
    gpShadowBaronTex            = RwTextureRead("shad_rcbaron", nullptr);
    gpShadowExplosionTex        = RwTextureRead("shad_exp",     nullptr);
    gpShadowHeadLightsTex       = RwTextureRead("headlight",    nullptr);
    gpShadowHeadLightsTexLong   = RwTextureRead("headlight_l",  nullptr);
    gpShadowHeadLightsTex2      = RwTextureRead("headlight1",   nullptr);
    gpBloodPoolTex              = RwTextureRead("bloodpool_64", nullptr);
    gpHandManTex                = RwTextureRead("handman",      nullptr);
    gpCrackedGlassTex           = RwTextureRead("wincrack_32",  nullptr);
    gpPostShadowTex             = RwTextureRead("lamp_shad_64", nullptr);

    CTxdStore::PopCurrentTxd();

    g_ShadowVertices = { 0, 2, 1, 0, 3, 2, 0, 4, 3, 0, 5, 4, 0, 6, 5, 0, 7, 6, 0, 8, 7, 0, 9, 8 };

    for (auto& shadow : aStaticShadows) {
        shadow.Init();
    }

    pEmptyBunchList = aPolyBunches.data();

    for (auto i = 0u; i < aPolyBunches.size() - 1; i++) {
        aPolyBunches[i].m_pNext = &aPolyBunches[i + 1];
    }
    aPolyBunches.back().m_pNext = nullptr;

    for (auto& shadow : aPermanentShadows) {
        shadow.Init();
    }
}



void CStaticShadow::Free() {
    if (m_pPolyBunch) {
        const auto prevHead = CShadows::pEmptyBunchList;
        CShadows::pEmptyBunchList = m_pPolyBunch;

        // Find last in the list and make it point to the previous head
        auto it{ m_pPolyBunch };
        while (it->m_pNext) {
            it = static_cast<CPolyBunch*>(it->m_pNext);
        }
        it->m_pNext = prevHead;

        m_pPolyBunch = nullptr;
        m_nId = 0;
    }
}

void CShadows::Shutdown() {
    RwTextureDestroy(gpShadowCarTex);
    RwTextureDestroy(gpShadowPedTex);
    RwTextureDestroy(gpShadowHeliTex);
    RwTextureDestroy(gpShadowBikeTex);
    RwTextureDestroy(gpShadowBaronTex);
    RwTextureDestroy(gpShadowExplosionTex);
    RwTextureDestroy(gpShadowHeadLightsTex);
    RwTextureDestroy(gpShadowHeadLightsTex2);
    RwTextureDestroy(gpBloodPoolTex);
    RwTextureDestroy(gpHandManTex);
    RwTextureDestroy(gpCrackedGlassTex);
    RwTextureDestroy(gpPostShadowTex);
}

void CShadows::TidyUpShadows() {
    for (auto& shadow : aPermanentShadows) {
        shadow.m_nType = SHADOW_NONE;
    }
}

void CShadows::SetRenderModeForShadowType(eShadowType type) {
    switch (type) {
        case SHADOW_DEFAULT:
        case SHADOW_OIL_1:
        case SHADOW_OIL_2:
        case SHADOW_OIL_3:
            /* case SHADOW_OIL_4: */ // missing
        case SHADOW_OIL_5:
            RwRenderStateSet(rwRENDERSTATESRCBLEND,  RWRSTATE(rwBLENDSRCALPHA));
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, RWRSTATE(rwBLENDINVSRCALPHA));
            break;
        case SHADOW_ADDITIVE:
            RwRenderStateSet(rwRENDERSTATESRCBLEND,  RWRSTATE(rwBLENDONE));
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, RWRSTATE(rwBLENDONE));
            break;
        case SHADOW_INVCOLOR:
            RwRenderStateSet(rwRENDERSTATESRCBLEND,  RWRSTATE(rwBLENDZERO));
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, RWRSTATE(rwBLENDINVSRCCOLOR));
            break;
        default:
            return;
    }
}

void CShadows::RemoveOilInArea(float x1, float x2, float y1, float y2) {
    CRect rect{ {x1, y1}, {x2, y2} };
    for (auto& shadow : aPermanentShadows) {
        switch (shadow.m_nType) {
            case SHADOW_OIL_1:
            case SHADOW_OIL_5:
                break;
            default:
                continue;
        }
        if (rect.IsPointInside(shadow.m_vecPosn)) {
            shadow.m_nType = SHADOW_NONE;
        }
    }
}

void CShadows::UpdateStaticShadows() {
    // Remove shadows that have no polies/are temporary and have expired
    for (auto& sshdw : aStaticShadows) {
        if (!sshdw.m_pPolyBunch || sshdw.m_bJustCreated) {
            goto skip; // Not even created fully
        }

        if (sshdw.m_bTemporaryShadow && CTimer::GetTimeInMS() <= sshdw.m_nTimeCreated + 5000u) {
            goto skip; // Not expired yet
        }

        sshdw.Free();

        skip:
        sshdw.m_bJustCreated = false;
    }
}



bool CShadows::StoreStaticShadow(uint32 id, eShadowType type, RwTexture* texture, const CVector* posn, float frontX, float frontY, float sideX, float sideY, int16 intensity, uint8 red, uint8 green, uint8 blue, float zDistane, float scale, float drawDistance, bool temporaryShadow, float upDistance) {
    return CHook::CallFunction<bool>(g_libGTASA + (VER_x32 ? 0x005B8D38 + 1 : 0x6DD6A4), id, type, texture, posn, frontX, frontY, sideX, sideY, intensity, red, green, blue, zDistane, scale, drawDistance, temporaryShadow, upDistance);
}

void CShadows::InjectHooks() {
    CHook::Write(g_libGTASA + (VER_x32 ? 0x677BE4 : 0x84D7F8), &asShadowsStored);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x679914 : 0x851250), &ShadowsStoredToBeRendered);
    if (!softShadowHookReady.load(std::memory_order_acquire)) {
        softShadowHookReady.store(InstallVerifiedShadowPlt(), std::memory_order_release);
    }
    __android_log_print(ANDROID_LOG_INFO, shadowTag, "Soft shadows native hook: %s",
        softShadowHookReady.load(std::memory_order_acquire) ? "ready" : "unavailable; native shadows unchanged");
    //CHook::Redirect("_ZN8CShadows4InitEv", &CShadows::Init);
    //CHook::Redirect("_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf", &StoreCarLightShadow);
}
