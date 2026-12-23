//
// Created by viski on 12.05.2025.
//

#include "ModelInfo.h"
#include "../vendor/armhook/patch.h"
#include "log.h"
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <cctype>
#include "game/core/Streaming.h"
#include "game/core/CachePaths.h"
#include "WeaponStoreBounds.h"

namespace {
// Logical 20000 is a TXD in the native engine. The explicit alias is only
// installed by loading a peds.ide row with logical ID 20000.
// Native count is directly addressed (ADRP+ADD) by AddWeaponModel,
// Initialise and ShutDown. Keep the 51 original objects and count intact.
// The only extra object belongs to AXIOM and uses the native class ABI.
// Verified ARM32 Thumb AddWeaponModel: count at PC+0x55d5d0, 0x40-byte stride.
constexpr uintptr_t kNativeWeaponStore = VER_x32 ? 0x8e364c : 0xb01360;
alignas(8) unsigned char extraWeapon[VER_x32 ? 0x40 : WeaponStoreBounds::NativeObjectSize]{};
int extraWeaponId=-1;
CBaseModelInfo* (*originalAddWeaponModel)(int)=nullptr;
int (*originalLoadWeaponObject)(const char*)=nullptr;
void (*originalModelShutdown)()=nullptr;
void (*originalModelInitialise)()=nullptr;
int nativeWeaponCount() {return *reinterpret_cast<const int*>(g_libGTASA+kNativeWeaponStore);}
int extraWeaponCount() {return extraWeaponId>=0?1:0;}
bool extendedWeaponCache() {return CachePaths::NewCache(g_pszStorage);}
CBaseModelInfo* AddWeaponModelChecked(int id) {
    if (!extendedWeaponCache()) return originalAddWeaponModel(id);
    const int count=nativeWeaponCount();
    if (id<0 || id>=CModelInfo::NUM_MODEL_INFOS || CModelInfo::GetModelInfo(id) ||
        !WeaponStoreBounds::CanAdd(count,extraWeaponCount())) {
        Log("[MODEL][WEAPON] invalid allocation id=%d native=%d extra=%d",id,count,extraWeaponCount());
        return nullptr;
    }
    if(count<WeaponStoreBounds::NativeCapacity) return originalAddWeaponModel(id);
    memset(extraWeapon,0,sizeof(extraWeapon));
    auto* info=reinterpret_cast<CBaseModelInfo*>(extraWeapon);
    CHook::CallFunction<void>("_ZN14CBaseModelInfoC2Ev",info);
    info->vtable=CHook::getSym("_ZTV16CWeaponModelInfo")+2*sizeof(uintptr_t);
    CHook::CallFunction<void>("_ZN16CWeaponModelInfo4InitEv",info);
    CModelInfo::SetModelInfo(id,info);
    extraWeaponId=id;
    Log("[MODEL][WEAPON] registered extra id=%d native=%d/51 extra=1/1",id,count);
    return info;
}
int LoadWeaponObjectChecked(const char* line) {
    if (!extendedWeaponCache()) return originalLoadWeaponObject(line);
    int id=-1;
    if (!WeaponStoreBounds::ParseRow(line,id) || CModelInfo::GetModelInfo(id) ||
        !WeaponStoreBounds::CanAdd(nativeWeaponCount(),extraWeaponCount())) {
        Log("[MODEL][WEAPON] rejected row id=%d native=%d extra=%d: %.100s",id,nativeWeaponCount(),extraWeaponCount(),line?line:"(null)");
        return -1;
    }
    const int result=originalLoadWeaponObject(line);
    if (result==id) Log("[MODEL][WEAPON] id=%d native=%d/51 extra=%d/1",id,nativeWeaponCount(),extraWeaponCount());
    return result;
}
void ShutdownExtraWeapon() {
    if(extraWeaponId<0) return;
    auto* info=reinterpret_cast<CBaseModelInfo*>(extraWeapon);
    // Native CModelInfo::ShutDown invokes virtual Shutdown at vtable+0x40.
    CHook::CallFunction<void>(*reinterpret_cast<uintptr_t*>(info->vtable+(VER_x32 ? 0x20 : 0x40)),info);
    if(CModelInfo::GetModelInfo(extraWeaponId)==info) CModelInfo::SetModelInfo(extraWeaponId,nullptr);
    extraWeaponId=-1;
}
void ModelShutdownChecked() {ShutdownExtraWeapon();originalModelShutdown();}
void ModelInitialiseChecked() {ShutdownExtraWeapon();originalModelInitialise();}
int alias20000 = -1;
CBaseModelInfo* alias20000Info = nullptr;
uint32_t alias20000Key = 0;
int (*originalLoadPedObject)(const char*) = nullptr;
int configuredAliasSlot() {
    if (!g_pszStorage) return -1;
    char path[512];
    const int n = snprintf(path, sizeof(path), "%s/SAMP/skin_20000_slot.txt", g_pszStorage);
    if (n < 0 || n >= (int)sizeof(path)) return -1;
    FILE* fp = fopen(path, "r");
    if (!fp) return -1;
    int slot = -1;
    char extra = 0;
    const int parsed = fscanf(fp, "%d %c", &slot, &extra);
    fclose(fp);
    return parsed == 1 && slot >= 320 && slot < CModelInfo::NUM_MODEL_INFOS ? slot : -1;
}
int loadPedObjectChecked(const char* line) {
    if (!line || !originalLoadPedObject) return -1;
    char* end = nullptr;
    errno = 0;
    const long logical = strtol(line, &end, 10);
    if (errno || end == line || logical < 0 || logical > CModelInfo::MAX_NETWORK_SKIN_ID) {
        Log("[SKIN][IDE] invalid ID; row ignored: %.110s", line);
        return -1;
    }
    int id = (int)logical;
    std::string rewritten;
    if (id == CModelInfo::MAX_NETWORK_SKIN_ID) {
        id = configuredAliasSlot();
        if (id < 0 || alias20000 >= 0 || CModelInfo::GetModelInfo(id)) {
            Log("[SKIN][IDE] logical=20000 alias missing, duplicate or occupied; slot=%d", id);
            return -1;
        }
        rewritten = std::to_string(id) + end;
    }
    auto* previous = CModelInfo::GetModelInfo(id);
    if (previous) {
        Log("[SKIN][IDE] duplicate ID=%d existing key=%08x ped=%d", id, previous->m_nKey, CModelInfo::IsRegisteredPedModel(id));
        // Never overwrite an existing slot for a custom ped. Legacy registrations
        // retain their former behavior, including the stock special slots.
        if (logical >= 312 || id == alias20000) return -1;
    }
    if (CModelInfo::ms_pedModelInfoStore.m_nCount >= CModelInfo::NUM_PED_MODEL_INFOS) {
        Log("[SKIN][IDE] store exhausted; logical=%ld", logical);
        return -1;
    }
    const int result = originalLoadPedObject(rewritten.empty() ? line : rewritten.c_str());
    auto* info = CModelInfo::GetModelInfo(id);
    if (result == id && CModelInfo::IsRegisteredPedModel(id)) {
        if (logical == CModelInfo::MAX_NETWORK_SKIN_ID) {
            alias20000 = id;
            alias20000Info = info;
            alias20000Key = info->m_nKey;
        }
        if (logical >= 312) CModelInfo::HasExtendedPedModels = true;
        if (logical >= 300) {
            Log("[SKIN][IDE] logical=%ld slot=%d name=%.21s key=%08x txd=%d count=%zu/%d", logical, id, info->m_modelName, info->m_nKey, info->m_nTxdIndex, CModelInfo::ms_pedModelInfoStore.m_nCount, CModelInfo::NUM_PED_MODEL_INFOS);
            for (int other = 0; other < CModelInfo::NUM_MODEL_INFOS; ++other) {
                auto* candidate = CModelInfo::GetModelInfo(other);
                if (other != id && candidate && candidate->m_nKey == info->m_nKey)
                    Log("[SKIN][IDE] duplicate model name/key: slot=%d other=%d key=%08x", id, other, info->m_nKey);
            }
        }
    } else Log("[SKIN][IDE] registration failed logical=%ld slot=%d result=%d", logical, id, result);
    return result;
}
void logPedOverwrite(int index, const char* kind) {
    if (CModelInfo::IsRegisteredPedModel(index))
        Log("[SKIN][CONFLICT] slot=%d ped key=%08x overwritten by %s", index, CModelInfo::GetModelInfo(index)->m_nKey, kind);
}
}

bool CModelInfo::IsRegisteredPedModel(int physicalId) {
    auto* info = GetModelInfo(physicalId);
    return info && info->vtable == g_libGTASA + (VER_x32 ? 0x00667658 : 0x82F310);
}
int CModelInfo::ResolvePedModelId(int logicalId) {
    if (logicalId < 0 || logicalId > MAX_NETWORK_SKIN_ID) return -1;
    if (logicalId == MAX_NETWORK_SKIN_ID) {
        if (alias20000 < 0 || GetModelInfo(alias20000) != alias20000Info ||
            !IsRegisteredPedModel(alias20000) || alias20000Info->m_nKey != alias20000Key) return -1;
        return alias20000;
    }
    return IsRegisteredPedModel(logicalId) ? logicalId : -1;
}
void CModelInfo::LogPedModel(int logicalId, const char* stage) {
    const int physical = ResolvePedModelId(logicalId);
    if (physical < 0) {
        auto* info = GetModelInfo(logicalId);
        Log("[SKIN][%s] logical=%d unresolved; info=%p type=%d alias=%d", stage, logicalId, info, info ? (int)info->GetModelType() : -1, alias20000);
        return;
    }
    auto* info = GetModelInfo(physical);
    auto& stream = CStreaming::GetInfo(physical);
    const int image = stream.m_nImgId;
    const char* archive = image < TOTAL_IMG_ARCHIVES ? CStreaming::ms_files[image].m_szName : "invalid";
    Log("[SKIN][%s] logical=%d slot=%d name=%.21s key=%08x txd=%d anim=%d rw=%p", stage, logicalId, physical, info->m_modelName, info->m_nKey, info->m_nTxdIndex, info->GetAnimFileIndex(), info->m_pRwObject);
    Log("[SKIN][STREAM] slot=%d state=%u flags=%02x img=%d %.39s pos=%u sectors=%u ref=%d req=%d mem=%d/%u", physical, (unsigned)stream.m_nLoadState, stream.m_nFlags, image, archive, stream.m_nCdPosn, stream.m_nCdSize, info->m_nRefCount, CStreaming::ms_numModelsRequested, CStreaming::ms_memoryUsed, CStreaming::ms_memoryAvailable);
}

CVehicleModelInfo* CModelInfo::AddVehicleModel(int index)
{
    logPedOverwrite(index, "vehicle");
    auto& pInfo = CModelInfo::ms_vehicleModelInfoStore.AddItem();

    ((void(*)(CVehicleModelInfo*))(g_libGTASA + (VER_x32 ? 0x386E98 + 1 : 0x45DF50)))(&pInfo); // CBaseModelInfo::CBaseModelInfo();

    pInfo.vtable = g_libGTASA + (VER_x32 ? 0x006676A8 : 0x82F3B0);

    ((void(*)(CVehicleModelInfo*))(*(uintptr_t*)(pInfo.vtable + (VER_x32 ? 0x1C : 0x1C*2))))(&pInfo);

    CModelInfo::SetModelInfo(index, &pInfo);
    return &pInfo;
}

CPedModelInfo* CModelInfo::AddPedModel(int index)
{
    if (index < 0 || index >= NUM_MODEL_INFOS || ms_pedModelInfoStore.m_nCount >= NUM_PED_MODEL_INFOS) {
        Log("[SKIN][REGISTER] invalid slot or full store id=%d count=%zu", index, ms_pedModelInfoStore.m_nCount);
        return nullptr;
    }
    auto& pInfo = CModelInfo::ms_pedModelInfoStore.AddItem();

    ((void(*)(CPedModelInfo*))(g_libGTASA + (VER_x32 ? 0x00384FD8 + 1 : 0x45B3BC)))(&pInfo); // CBaseModelInfo::CBaseModelInfo();

    pInfo.vtable = g_libGTASA + (VER_x32 ? 0x00667658 : 0x82F310);

    ((void(*)(CPedModelInfo*))(*(uintptr_t*)(pInfo.vtable + (VER_x32 ? 0x1C : 0x1C*2))))(&pInfo);

    CModelInfo::SetModelInfo(index, &pInfo);
    return &pInfo;
}

CDamageAtomicModelInfo* CModelInfo::AddDamageAtomicModel(int32 index)
{
    logPedOverwrite(index, "damage-atomic");
    return CHook::CallFunction<CDamageAtomicModelInfo*>(g_libGTASA + (VER_x32 ? 0x00385F94 + 1 : 0x49BAE8), index);
}

CAtomicModelInfo* CModelInfo::AddAtomicModel(int index)
{
    logPedOverwrite(index, "atomic");
    auto& pInfo = ms_atomicModelInfoStore.AddItem();

    ((void(*)(CAtomicModelInfo*))(g_libGTASA + (VER_x32 ? 0x00384FD8 + 1 : 0x45B3BC)))(&pInfo);

    pInfo.vtable = g_libGTASA + (VER_x32 ? 0x00667444 : 0x82EEE8);

    ((void(*)(CAtomicModelInfo*))(*(uintptr_t*)(pInfo.vtable + (VER_x32 ? 0x1C : 0x1C*2))))(&pInfo);

    CModelInfo::SetModelInfo(index, &pInfo);
    return &pInfo;
}

void CModelInfo::Initialise() {
    memset(ms_modelInfoPtrs, 0, sizeof(ms_modelInfoPtrs));
}

void CModelInfo::injectHooks()
{
    CHook::Write(g_libGTASA + (VER_x32 ? 0x676A34 : 0x84B4C8), &CModelInfo::ms_atomicModelInfoStore);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x6773CC : 0x84C7E0), &CModelInfo::ms_pedModelInfoStore);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x678C8C : 0x84F948), &CModelInfo::ms_vehicleModelInfoStore);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x6796CC : 0x850DB8), &CModelInfo::ms_modelInfoPtrs);

    CHook::InlineHook("_ZN10CModelInfo14AddWeaponModelEi", &AddWeaponModelChecked, &originalAddWeaponModel);
    CHook::InlineHook("_ZN11CFileLoader16LoadWeaponObjectEPKc", &LoadWeaponObjectChecked, &originalLoadWeaponObject);
    CHook::InlineHook("_ZN10CModelInfo8ShutDownEv", &ModelShutdownChecked, &originalModelShutdown);
    CHook::InlineHook("_ZN10CModelInfo10InitialiseEv", &ModelInitialiseChecked, &originalModelInitialise);
    CHook::Redirect("_ZN10CModelInfo11AddPedModelEi", &CModelInfo::AddPedModel);
    CHook::InlineHook("_ZN11CFileLoader13LoadPedObjectEPKc", &loadPedObjectChecked, &originalLoadPedObject);
    Log("[SKIN] DFF slots=%d client ped capacity=%d logical max=%d", NUM_MODEL_INFOS, NUM_PED_MODEL_INFOS, MAX_NETWORK_SKIN_ID);
    CHook::Redirect("_ZN10CModelInfo15AddVehicleModelEi", &CModelInfo::AddVehicleModel);
    CHook::Redirect("_ZN10CModelInfo14AddAtomicModelEi", &CModelInfo::AddAtomicModel);
}
