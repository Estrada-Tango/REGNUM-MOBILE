//
// Created by viski on 02.06.2025.
//

#include "FileLoader.h"
#include "main.h"
#include <fstream>
#include "FileMgr.h"
#include "CachePaths.h"
#include "VehicleColourFilter.h"
#include "game/pools/Pools.h"
#include <cstring>
#include <set>
#include "game/animation/AnimManager.h"
#include <sstream>
#include "game/modelinfo/ModelInfo.h"
#include "game/Enums/eItemDefinitionFlags.h"
#include "vendor/armhook/patch.h"
#include "game/modelinfo/AtomicModelInfo.h"
#include "Streaming.h"
#include "util/util.h"

// Load line into static buffer (`ms_line`)
char* CFileLoader::LoadLine(FILE* file) {
   // if(!fgets(ms_line, sizeof(ms_line), file))
     //   return nullptr;

  //  return ms_line;

    if (!CFileMgr::ReadLine(file, ms_line, sizeof(ms_line)))
        return nullptr;

    // Sanitize it (otherwise random crashes appear)
    for (char* it = ms_line; *it; it++) {
        // Have to cast to uint8, because signed ASCII is retarded
        if ((uint8)*it < (uint8)' ' || *it == ',')
            *it = ' ';
    }

    return FindFirstNonNullOrWS(ms_line);
  //  return ( ( char*(*)(FILE*) )(g_libGTASA + 0x00394A30 + 1) )(file);
}

bool CFileMgr::ReadLine(FILESTREAM file, char *str, int32 num)
{
    if (!file || !str || num < 2) {
        if (str && num > 0) str[0] = '\0';
        return false;
    }
    return fgets(str, num, file) != nullptr;
}

char* CFileLoader::LoadLine(char*& bufferIt, int32& buffSize) {
    return ( ( char*(*)(char*, int32) )(g_libGTASA + (VER_x32 ? 0x003EEFD8 + 1 : 0x4D0108)) )(bufferIt, buffSize);
}

char* CFileLoader::FindFirstNonNullOrWS(char* it) {
    for (; *it && (uint8)*it <= (uint8)' '; it++);
    return it;
}

int32 CFileLoader::LoadObject(const char* line) {
    int32  modelId{ -1};
    char   modelName[24];
    char   texName[24];
    float  fDrawDist;
    uint32 nFlags;

    auto iNumRead = sscanf(line, "%d %s %s %f %d", &modelId, modelName, texName, &fDrawDist, &nFlags);
    if (iNumRead != 5 || fDrawDist < 4.0f)
    {
        int32 objType;
        float fDrawDist2_unused, fDrawDist3_unused;
        iNumRead = sscanf(line, "%d %s %s %d", &modelId, modelName, texName, &objType);
        if (iNumRead != 4)
            return -1;

        switch (objType)
        {
            case 1:
                VERIFY(sscanf(line, "%d %s %s %d %f %d", &modelId, (modelName), (texName), &objType, &fDrawDist, &nFlags) >= 5);
                break;
            case 2:
                VERIFY(sscanf(line, "%d %s %s %d %f %f %d", &modelId, (modelName), (texName), &objType, &fDrawDist, &fDrawDist2_unused, &nFlags) == 7);
                break;
            case 3:
                VERIFY(sscanf(line, "%d %s %s %d %f %f %f %d", &modelId, (modelName), (texName), &objType, &fDrawDist, &fDrawDist2_unused, &fDrawDist3_unused, &nFlags) == 8);
                break;
        }
    }

    sItemDefinitionFlags flags(nFlags);
    const auto mi = flags.bIsDamageable ? reinterpret_cast<CAtomicModelInfo *>(CModelInfo::AddDamageAtomicModel(modelId)) : CModelInfo::AddAtomicModel(modelId);
    mi->m_lodDistance = fDrawDist;

    mi->SetModelName(modelName);

    auto db = CStreaming::GetModelCDName(modelId);
    mi->SetTexDictionary(texName, db);

    SetAtomicModelInfoFlags(mi, nFlags);

    return modelId;
}

CEntity* CFileLoader::LoadObjectInstance1(const char* line) {
    char modelName[24];
    CFileObjectInstance instance;
    VERIFY(sscanf(
            line,
            "%d %s %d %f %f %f %f %f %f %f %d",
            &instance.m_nModelId,
            &modelName,
            &instance.m_nInstanceType,
            &instance.m_vecPosition.x,
            &instance.m_vecPosition.y,
            &instance.m_vecPosition.z,
            &instance.m_qRotation.x,
            &instance.m_qRotation.y,
            &instance.m_qRotation.z,
            &instance.m_qRotation.w,
            &instance.m_nLodInstanceIndex
    ) == 11);

    return LoadObjectInstance(&instance, modelName);
}

bool isLoadedLevel = false;

int CFileLoader::LoadPedModels() {
    if (!g_pszStorage) return 0;
    const auto path = CachePaths::Resolve(g_pszStorage, "data/ped_models.json");
    if (path.empty()) { Log("[MODEL] ped_models.json missing"); return 0; }
    std::ifstream file(CachePaths::Absolute(g_pszStorage, path), std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (!file || size < 0 || size > 16 * 1024 * 1024) { Log("[MODEL] ped JSON unreadable/oversize"); return 0; }
    file.seekg(0);
    struct PedRow { int id; std::string name, txd, group, anim; };
    std::vector<PedRow> pending;
    std::set<int> ids;
    auto token=[](const std::string& value,size_t max){return !value.empty() && value.size()<=max && std::all_of(value.begin(),value.end(),[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_';});};
    // The local replacement animation table only contains static definitions.
    // The native table receives dynamic groups from ANIMGRP.DAT.
    using GroupNameFn=const char*(*)(AssocGroupId);
    auto nativeGroupName=reinterpret_cast<GroupNameFn>(GlossSymbol(CHook::gloslib,"_ZN12CAnimManager16GetAnimGroupNameE12AssocGroupId",0));
    const int count=std::min(CAnimManager::ms_numAnimAssocDefinitions,int(NUM_ANIM_ASSOC_GROUPS));
    std::set<std::string> groups;
    if(nativeGroupName) for(int i=0;i<count;++i) {
        const char* name=nativeGroupName(static_cast<AssocGroupId>(i));
        if(name && *name && strnlen(name,16)<16) groups.emplace(name);
    }
    Log("[MODEL] native animation groups=%zu count=%d",groups.size(),count);
    try {
        auto rows = nlohmann::json::parse(file);
        if (!rows.is_array() || rows.size()>CModelInfo::NUM_MODEL_INFOS) throw std::runtime_error("invalid root/count");
        for (const auto& row : rows) {
            if (!row.is_object() || !row.at("id").is_number_integer()) throw std::runtime_error("invalid ID");
            const auto& idValue=row.at("id");
            if ((idValue.is_number_unsigned() && idValue.get<uint64_t>()>=CModelInfo::NUM_MODEL_INFOS) ||
                (!idValue.is_number_unsigned() && (idValue.get<int64_t>()<0 || idValue.get<int64_t>()>=CModelInfo::NUM_MODEL_INFOS))) throw std::runtime_error("physical ID outside DFF range");
            PedRow p{idValue.get<int>(),row.at("modelName").get<std::string>(),row.at("txdName").get<std::string>(),row.at("animGroup").get<std::string>(),row.at("animFile").is_null()?"null":row.at("animFile").get<std::string>()};
            if(!ids.insert(p.id).second || !token(p.name,20) || !token(p.txd,20) || !token(p.group,15) || !token(p.anim,15)) throw std::runtime_error("duplicate ID or unsafe token");
            if(auto* existing=CModelInfo::GetModelInfo(p.id)) {
                if(existing->GetModelType()==MODEL_INFO_PED && existing->m_nKey==CKeyGen::GetUppercaseKey(p.name.c_str())) {Log("[MODEL] already registered ped %d %s",p.id,p.name.c_str());continue;}
                Log("[MODEL] ped collision id=%d name=%s",p.id,p.name.c_str());throw std::runtime_error("occupied model slot");
            }
            if(!groups.count(p.group)) {
                // gang3 is requested by 7 supplied rows but absent from supplied ANIMGRP.DAT.
                if(p.group=="gang3" && groups.count("gang2")) {Log("[MODEL] ped %d anim group gang3 -> gang2 (compatibility)",p.id);p.group="gang2";}
                else {Log("[MODEL] unknown anim group %s for %d; row skipped",p.group.c_str(),p.id);continue;}
            }
            pending.push_back(std::move(p));
        }
        if(pending.size()+CModelInfo::ms_pedModelInfoStore.m_nCount>CModelInfo::NUM_PED_MODEL_INFOS) throw std::runtime_error("ped store full");
    } catch (const std::exception& e) { Log("[MODEL] ped JSON rejected before registration: %.160s", e.what()); return 0; }
    // Use the verified native 14-token LoadPedObject parser instead of raw writes.
    // LR JSON lacks pedestrian AI/voice fields; use explicit stock neutral defaults.
    using LoadPedFn=int(*)(const char*);
    auto native=reinterpret_cast<LoadPedFn>(GlossSymbol(CHook::gloslib,"_ZN11CFileLoader13LoadPedObjectEPKc",0));
    if(!native){Log("[MODEL] native ped registration unavailable");return 0;}
    int registered=0;
    for(const auto& p:pending) {
        const bool player=p.id==0 && p.name=="null";
        const bool female=p.group.find("woman")!=std::string::npos;
        const char* type=player?"PLAYER1":female?"CIVFEMALE":"CIVMALE";
        const char* stats=player?"STAT_PLAYER":"STAT_SENSIBLE_GUY";
        const char* audio=player?"PED_TYPE_PLAYER":"PED_TYPE_GEN";
        const char* voice=player?"VOICE_PLY_CR":female?"VOICE_GEN_HFYRI":"VOICE_GEN_MALE01";
        std::ostringstream line;line<<p.id<<' '<<p.name<<' '<<p.txd<<' '<<type<<' '<<stats<<' '<<p.group<<" 0 0 "<<p.anim<<" 9 9 "<<audio<<' '<<voice<<' '<<voice;
        const auto text=line.str();
        if(native(text.c_str())!=p.id || !CModelInfo::IsRegisteredPedModel(p.id)){Log("[MODEL] native registration failed id=%d",p.id);break;}
        ++registered;
    }
    Log("[MODEL] JSON peds declared=%zu new=%zu registered=%d (AI/voice defaults; physical IDs only)",ids.size(),pending.size(),registered);
    return registered;
}

namespace {
thread_local bool filteringColours=false;
thread_local VehicleColourFilter colourFilter;
thread_local unsigned skippedColours=0;
void (*originalVehicleColours)();
}
void FilterVehicleColoursHook() {
    if(!CachePaths::NewCache(g_pszStorage)) {originalVehicleColours();return;}
    filteringColours=true;colourFilter={};skippedColours=0;
    originalVehicleColours();
    filteringColours=false;
    Log("[MODEL][CARCOLS] skipped %u unregistered/non-vehicle rows",skippedColours);
}
bool CFileLoader::AcceptNativeLine(const char* line) {
    if(!filteringColours || !line)return true;
    const auto name=colourFilter.ModelName(line);
    if(name.empty())return true;
    using LookupFn=CBaseModelInfo*(*)(const char*,int*);
    static auto lookup=reinterpret_cast<LookupFn>(GlossSymbol(CHook::gloslib,"_ZN10CModelInfo12GetModelInfoEPKcPi",0));
    auto* info=lookup?lookup(name.c_str(),nullptr):nullptr;
    if(info && info->GetModelType()==MODEL_INFO_VEHICLE)return true;
    if(++skippedColours<=32)Log("[MODEL][CARCOLS] ignored unknown vehicle %s",name.c_str());
    return false;
}

static bool inCacheLevel=false;
static std::set<std::string> loadedIdeInLevel;
static void (*OriginalLoadObjectTypes)(const char*);
static void LoadObjectTypesCacheHook(const char* path) {
    if(!inCacheLevel || !path){OriginalLoadObjectTypes(path);return;}
    auto actual=CachePaths::Resolve(g_pszStorage,path);
    if(actual.empty()){Log("[IDE] missing %s",path);return;}
    auto key=actual;for(auto& c:key)if(c>='A'&&c<='Z')c+='a'-'A';
    if(!loadedIdeInLevel.insert(key).second){Log("[IDE] duplicate manifest reference skipped: %s",actual.c_str());return;}
    Log("[IDE] loading %s",actual.c_str());OriginalLoadObjectTypes(actual.c_str());
}

static void (*OriginalLoadScene)(const char*);
static void LogScenePools(const char* stage, const char* path) {
    auto* buildings = CPools::ms_pBuildingPool;
    auto* dummies = CPools::ms_pDummyPool;
    if (!buildings || !dummies) return;
    Log("[POOL][IPL] %s %s buildings=%zu/%d dummies=%zu/%d", stage,
        path ? path : "(null)", buildings->GetNoOfUsedSpaces(), buildings->GetSize(),
        dummies->GetNoOfUsedSpaces(), dummies->GetSize());
}
static void LoadSceneCacheHook(const char* path) {
    if (!inCacheLevel) { OriginalLoadScene(path); return; }
    LogScenePools("begin", path);
    OriginalLoadScene(path);
    LogScenePools("end", path);
}

void(*CFileLoader__LoadLevel)(const char *pDatFilename);
void CFileLoader__LoadLevel_hook(const char *pDatFilename)
{
    Log(OBFUSCATE("LoadLevel %s"), pDatFilename);
    if ( !isLoadedLevel )
    {
        isLoadedLevel = true;
        if (CachePaths::NewCache(g_pszStorage)) CFileLoader::LoadPedModels();
    }
    Log("[WORLD] LoadLevel begin: %s", pDatFilename ? pDatFilename : "(null)");
    inCacheLevel=CachePaths::NewCache(g_pszStorage);
    loadedIdeInLevel.clear();
    CFileLoader__LoadLevel(pDatFilename);
    inCacheLevel=false;
    Log("[IDE] unique files in level=%zu",loadedIdeInLevel.size());
    Log("[WORLD] LoadLevel returned: %s (not a rendering verification)", pDatFilename ? pDatFilename : "(null)");
    if (CachePaths::NewCache(g_pszStorage)) {
        unsigned models = 0;
        for (auto* info : CModelInfo::ms_modelInfoPtrs) if (info) ++models;
        Log("[MODEL] occupied DFF slots=%u/%d", models, CModelInfo::NUM_MODEL_INFOS);
        Log("[POOL] ped=%zu/%d atomic=%zu/20000 vehicle=%zu/%d", CModelInfo::ms_pedModelInfoStore.m_nCount, CModelInfo::NUM_PED_MODEL_INFOS, CModelInfo::ms_atomicModelInfoStore.m_nCount, CModelInfo::ms_vehicleModelInfoStore.m_nCount, CModelInfo::NUM_VEHICLE_MODEL_INFOS);
        Log("[LOD] object/LOD link validation not implemented");
    }
}

void CFileLoader::InjectHooks() {
    CHook::InlineHook("_ZN17CVehicleModelInfo18LoadVehicleColoursEv", FilterVehicleColoursHook, &originalVehicleColours);
    CHook::InlineHook("_ZN11CFileLoader15LoadObjectTypesEPKc", LoadObjectTypesCacheHook, &OriginalLoadObjectTypes);
    CHook::InlineHook("_ZN11CFileLoader9LoadSceneEPKc", LoadSceneCacheHook, &OriginalLoadScene);
    CHook::InlineHook("_ZN11CFileLoader9LoadLevelEPKc", CFileLoader__LoadLevel_hook, &CFileLoader__LoadLevel);
   // CHook::Redirect("_ZN11CFileLoader10LoadObjectEPKc", &CFileLoader::LoadObject);
   // CHook::Redirect("_ZN11CFileLoader18LoadObjectInstanceEPKc", &CFileLoader::LoadObjectInstance1);
}

CEntity *CFileLoader::LoadObjectInstance(CFileObjectInstance *objInstance, const char *modelName) {
    return CHook::CallFunction<CEntity*>(g_libGTASA + (VER_x32 ? 0x003F059C + 1 : 0x4D20FC), objInstance, modelName);
}
