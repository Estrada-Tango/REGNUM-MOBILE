//
// Created by viski on 18.04.2025.
//

#include "Renderer.h"
#include "vendor/armhook/patch.h"
#include "game/core/game.h"
#include "game/RW/VisibilityPlugins.h"
#include "game/modelinfo/ModelInfo.h"
#include "java/CPauseMenu.h"
#include "Shadows.h"
#include "RenderArrayGuard.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <array>
#include "game/core/textures/AstcSamplerBridge.h"
#include "game/core/textures/SkyCacheBridge.h"
#include "net/netgame.h"
extern CNetGame* pNetGame;

bool CRenderer::ms_bRenderTunnels;
bool CRenderer::ms_bRenderOutsideTunnels;
tRenderListEntry* CRenderer::ms_pLodDontRenderList;
tRenderListEntry* CRenderer::ms_pLodRenderList;
CVehicle* CRenderer::m_pFirstPersonVehicle;
CEntity* (CRenderer::ms_aInVisibleEntityPtrs)[MAX_INVISIBLE_ENTITY_PTRS];
CEntity* (CRenderer::ms_aVisibleSuperLodPtrs)[MAX_VISIBLE_SUPERLOD_PTRS];
CEntity* (CRenderer::ms_aVisibleLodPtrs)[MAX_VISIBLE_LOD_PTRS];
CEntity* (CRenderer::ms_aVisibleEntityPtrs)[MAX_VISIBLE_ENTITY_PTRS];

uint32_t CRenderer::ms_nNoOfVisibleSuperLods;
uint32_t CRenderer::ms_nNoOfInVisibleEntities;
uint32_t CRenderer::ms_nNoOfVisibleLods;
uint32_t CRenderer::ms_nNoOfVisibleEntities;

float CRenderer::ms_fFarClipPlane;
float CRenderer::ms_fCameraHeading;
bool CRenderer::m_loadingPriority;
bool CRenderer::ms_bInTheSky;

CVector CRenderer::ms_vecCameraPosition;
float CRenderer::ms_lodDistScale;
float CRenderer::ms_lowLodDistScale;

void CRenderer::Init() {
    // empty
}

void CRenderer::Shutdown() {
    // empty
}

void CRenderer::PreRender() {
   /* float v0; // w9
    uint64_t v1; // x21
    uint64_t v2; // x21
    uint64_t v3; // x21
    uint64_t v4; // x21
    CLinkList<CVisibilityPlugins::AlphaObjectInfo> *i; // x20
    CLinkList<CVisibilityPlugins::AlphaObjectInfo> *j; // x20

    FadeDistMult = 1.0;
    bool* RQCaps = reinterpret_cast<bool*>(g_libGTASA + 0x896130);
    if ( RQCaps[5] || RQCaps[4] || RQCaps[14] )
    {
        if ( CPauseMenu::Settings[0].value == 2 )
        {
            v0 = 0.6;
            goto LABEL_10;
        }
        if ( CPauseMenu::Settings[0].value == 1 )
        {
            v0 = 0.25;
            LABEL_10:
            FadeDistMult = v0;
            goto LABEL_11;
        }
    }
    else if ( CPauseMenu::Settings[0].value == 1 )
    {
        v0 = 0.5;
        goto LABEL_10;
    }
    if ( !CPauseMenu::Settings[0].value )
        FadeDistMult = 0.0;
    LABEL_11:
    if ( CRenderer::ms_nNoOfVisibleLods >= 1 )
    {
        v1 = 0LL;
        do
        {
            (*(void (__fastcall **)(uint64_t))(*(uint64_t *)CRenderer::ms_aVisibleLodPtrs[v1] + 144LL))(CRenderer::ms_aVisibleLodPtrs[v1]);
            ++v1;
        }
        while ( v1 < CRenderer::ms_nNoOfVisibleLods );
    }
    if ( CRenderer::ms_nNoOfVisibleEntities >= 1 )
    {
        v2 = 0LL;
        do
        {
            (*(void (__fastcall **)(uint64_t))(*(uint64_t *)CRenderer::ms_aVisibleEntityPtrs[v2] + 144LL))(CRenderer::ms_aVisibleEntityPtrs[v2]);
            ++v2;
        }
        while ( v2 < CRenderer::ms_nNoOfVisibleEntities );
    }
    if ( CRenderer::ms_nNoOfVisibleSuperLods >= 1 )
    {
        v3 = 0LL;
        do
        {
            (*(void (__fastcall **)(uint64_t))(*(uint64_t *)CRenderer::ms_aVisibleSuperLodPtrs[v3] + 144LL))(CRenderer::ms_aVisibleSuperLodPtrs[v3]);
            ++v3;
        }
        while ( v3 < CRenderer::ms_nNoOfVisibleSuperLods );
    }
    if ( CRenderer::ms_nNoOfInVisibleEntities >= 1 )
    {
        v4 = 0LL;
        do
        {
            (*(void (__fastcall **)(uint64_t))(*(uint64_t *)CRenderer::ms_aInVisibleEntityPtrs[v4] + 144LL))(CRenderer::ms_aInVisibleEntityPtrs[v4]);
            ++v4;
        }
        while ( v4 < CRenderer::ms_nNoOfInVisibleEntities );
    }*/
   /* for ( i = (CLinkList<CVisibilityPlugins::AlphaObjectInfo> *)CVisibilityPlugins::m_alphaEntityList.m_firstLink.m_pNext;
          i != (CLinkList<CVisibilityPlugins::AlphaObjectInfo> *)&CVisibilityPlugins::m_alphaEntityList.m_lastLink;
          i = (CLinkList<CVisibilityPlugins::AlphaObjectInfo> *)i->m_firstLink.m_pNext )
    {
        if ( i->m_firstLink.item.RenderFn == CVisibilityPlugins::RenderEntity )
        {
            *((uint64_t *)i->m_firstLink.item.pObj + 5) &= ~0x20000uLL;
            (*(void (__fastcall **)(void *))(*(uint64_t *)i->m_firstLink.item.pObj + 144LL))(i->m_firstLink.item.pObj);
        }
    }
    for ( j = (CLinkList<CVisibilityPlugins::AlphaObjectInfo> *)CVisibilityPlugins::m_alphaUnderwaterEntityList.m_firstLink.m_pNext;
          j != (CLinkList<CVisibilityPlugins::AlphaObjectInfo> *)&CVisibilityPlugins::m_alphaUnderwaterEntityList.m_lastLink;
          j = (CLinkList<CVisibilityPlugins::AlphaObjectInfo> *)j->m_firstLink.m_pNext )
    {
        if ( j->m_firstLink.item.RenderFn == CVisibilityPlugins::RenderEntity )
        {
            *((uint64_t *)j->m_firstLink.item.pObj + 5) &= ~0x20000uLL;
            (*(void (__fastcall **)(void *))(*(uint64_t *)j->m_firstLink.item.pObj + 144LL))(j->m_firstLink.item.pObj);
        }
    }*/
   // if ( /*MobileSettings::settings[5].value != 2*/CPauseMenu::Settings[5].value != 2 )
        //CShadows::RenderExtraPlayerShadows();
}

void CRenderer::RenderOneNonRoad(CEntity* pEntity)
{
    CHook::CallFunction<void>("_ZN9CRenderer16RenderOneNonRoadEP7CEntity", pEntity);
}

void CRenderer::RenderFadingInEntities()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE,         RWRSTATE(TRUE));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, RWRSTATE(TRUE));
    RwRenderStateSet(rwRENDERSTATECULLMODE,          RWRSTATE(rwCULLMODECULLBACK));
   // DeActivateDirectional();
   // SetAmbientColours();
    ((void(*)())(g_libGTASA + (VER_x32 ? 0x5D1F98 + 1 : 0x6F6664)))(); // -- DeActivateDirectional
    ((void(*)())(g_libGTASA + (VER_x32 ? 0x5D2068 + 1 : 0x6F6738)))(); // -- SetAmbientColours
    CVisibilityPlugins::RenderFadingEntities();
}

#include "game/control/Scene.h"

void CRenderer::RenderEverythingBarRoads()
{
    CCamera& TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));

    RwRenderStateSet(rwRENDERSTATEFOGENABLE,         RWRSTATE(TRUE));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, RWRSTATE(TRUE));
    RwRenderStateSet(rwRENDERSTATECULLMODE,          RWRSTATE(rwCULLMODECULLBACK));
    if ( !CGame::currArea )
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, RWRSTATE(140u));

    assert(ms_nNoOfVisibleEntities <= MAX_VISIBLE_ENTITY_PTRS);
    for (auto& entity : GetVisibleEntityPtrs()) {
        auto* vehicle = entity->AsVehicle();
        if (entity->IsBuilding() && CModelInfo::GetModelInfo(entity->m_nModelIndex)->IsRoad())
            continue;

        bool bInserted = false;
        if (entity->IsVehicle() || (entity->IsPed() && CVisibilityPlugins::GetClumpAlpha(entity->m_pRwClump) != 255)) {
            // todo: R* nice check | or we missed smth here?
            if (entity->IsVehicle()) {
                bool bInsertIntoSortedList = false;
                if (vehicle->IsBoat()) {
                    const auto& camMode = CCamera::GetActiveCamera().m_nMode;
                    const auto& lookDirection = TheCamera.GetLookDirection();
                    if (camMode == MODE_WHEELCAM || camMode == MODE_1STPERSON &&
                                                    lookDirection != LOOKING_DIRECTION_FORWARD && lookDirection != LOOKING_DIRECTION_UNKNOWN_1 ||
                        CVisibilityPlugins::GetClumpAlpha(entity->m_pRwClump) != 255
                            )
                    {
                        bInsertIntoSortedList = true;
                    }
                }
                else if (!vehicle->physicalFlags.bTouchingWater) {
                    bInsertIntoSortedList = true;
                }
                const float fMagnitude = DistanceBetweenPoints(entity->GetPosition(), ms_vecCameraPosition);
                if (bInsertIntoSortedList)
                    bInserted = CVisibilityPlugins::InsertEntityIntoSortedList(entity, fMagnitude);
                else
                    bInserted = CVisibilityPlugins::InsertEntityIntoUnderwaterList(entity, fMagnitude);
            }
        }
        if (!bInserted)
            RenderOneNonRoad(entity);
    }
    float oldzShift = Scene.m_pRwCamera->zShift;
    RwCameraEndUpdate(Scene.m_pRwCamera);

    Scene.m_pRwCamera->zShift -= 100.0f;
    RwCameraBeginUpdate(Scene.m_pRwCamera);
    for (auto& entity : GetVisibleLodPtrs()) {
        RenderOneNonRoad(entity);
    }
    RwCameraEndUpdate(Scene.m_pRwCamera);

    Scene.m_pRwCamera->zShift = oldzShift;
    RwCameraBeginUpdate(Scene.m_pRwCamera);
}

// ARM64: native emu_ArraysGetID is only two instructions (ldr x0,[x0,#0x30]; ret).
// Do not inline-patch this 8-byte function: it would overwrite its neighbour.
// Route its verified JUMP_SLOT instead; zero is already the native GetBufferID
// result for missing geometry/resource entries, and is a valid sort key.
using NativeArrayId=std::conditional_t<VER_x32,unsigned int,unsigned long long>;
static NativeArrayId (*NativeArraysGetId)(NativeArrayId);
static NativeArrayId SafeArraysGetId(NativeArrayId arrays) {
    if (!arrays) {
        static std::atomic<unsigned> count{0};
        const auto n = ++count;
        if (n <= 8) Log("[RENDER][ARRAYS] null geometry array; sort key=0 (count=%u)", n);
    }
    return RenderArrayGuard::GetId(arrays, NativeArraysGetId);
}

#if !VER_x32
namespace {
void (*originalRenderWorldDiagnostic)()=nullptr;
struct VisibleSample { CEntity* entity; float distance; };
// Native render lists are live on this producer thread. No model requests,
// no LOD replacement, no changes to the material or raster. Bounded sampling.
void LogVisibleList(const char* label,CEntity* const* list,unsigned count,const CVector& cam){
    if(count>1000)return;
    std::array<VisibleSample,1000> candidates{};unsigned n=0;
    for(unsigned i=0;i<count;++i){
        auto* e=list[i];if(!e||(!e->IsBuilding()&&!e->IsDummy()&&!e->IsObject())||!e->m_pRwObject)continue;
        if(e->m_pRwObject->type!=rpATOMIC)continue;
        const auto& p=e->GetPosition();const float x=p.x-cam.x,y=p.y-cam.y,z=p.z-cam.z;
        float dist=std::sqrt(x*x+y*y+z*z);if(!std::isfinite(dist))continue;
        const auto radius=e->m_pRwAtomic->worldBoundingSphere.radius;
        if(std::isfinite(radius)&&radius>0.f&&radius<500.f)dist=std::max(0.f,dist-radius);
        if(dist>160.f)continue;
        candidates[n++]={e,dist};
    }
    std::sort(candidates.begin(),candidates.begin()+n,[](const auto& a,const auto& b){return a.distance<b.distance;});
    unsigned seen[12]{};unsigned logged=0;
    for(unsigned i=0;i<n&&logged<12;++i){
        auto* e=candidates[i].entity;const unsigned id=e->m_nModelIndex;
        if(std::find(seen,seen+logged,id)!=seen+logged)continue;
        auto* model=CModelInfo::GetModelInfo(id);auto* geo=e->m_pRwAtomic->geometry;
        if(!model||!geo||!geo->matList.materials||geo->matList.numMaterials<0||geo->matList.numMaterials>512)continue;
        seen[logged++]=id;
        const auto& p=e->GetPosition();
        Log("[TEXTURE][VISIBLE] list=%s model=%u key=%08x name=%.21s distance=%.1f pos=%.1f,%.1f,%.1f modelLOD=%d children=%u big=%d lodDist=%.1f tris=%d materials=%d",label,id,model->m_nKey,model->m_modelName,candidates[i].distance,p.x,p.y,p.z,int(model->bIsLod),unsigned(e->m_nNumLodChildren),int(e->m_bIsBIGBuilding),model->m_lodDistance,geo->numTriangles,geo->matList.numMaterials);
        for(int j=0;j<std::min(geo->matList.numMaterials,8);++j){
            auto* m=geo->matList.materials[j];if(m&&m->texture)AstcSamplerBridge::LogVisibleMaterial(id,m->texture);
        }
    }
}
void RenderWorldDiagnostic(){
    using Clock=std::chrono::steady_clock;
    static auto next=Clock::time_point{};static unsigned snapshots=0;
    // Avoid loading/registration scene and keep the log bounded. All state is read
    // synchronously, while the actual renderer owns valid visible-list entries.
    if(snapshots<12&&pNetGame&&pNetGame->GetGameState()==GAMESTATE_CONNECTED&&SkyCacheBridge::NewCacheMode()){
        const auto now=Clock::now();
        if(now>=next){
            next=now+std::chrono::seconds(8);
            auto* pool=pNetGame->GetPlayerPool();auto* local=pool?pool->GetLocalPlayer():nullptr;
            if(local&&local->m_bIsActive){
                const auto& cam=*reinterpret_cast<const CVector*>(g_libGTASA+0xbcf8d0);
                const auto lodCount=*reinterpret_cast<const uint32_t*>(g_libGTASA+0xbcf8e8);
                auto* lodList=reinterpret_cast<CEntity* const*>(g_libGTASA+0xbd1840);
                auto* fb=Scene.m_pRwCamera?Scene.m_pRwCamera->frameBuffer:nullptr;
                Log("[TEXTURE][SCENE] snapshot=%u camera=%.2f,%.2f,%.2f target=%dx%d visible=%u lod=%u (list candidates)",++snapshots,cam.x,cam.y,cam.z,fb?fb->width:0,fb?fb->height:0,CRenderer::ms_nNoOfVisibleEntities,lodCount);
                LogVisibleList("main",CRenderer::ms_aVisibleEntityPtrs,CRenderer::ms_nNoOfVisibleEntities,cam);
                LogVisibleList("LOD",lodList,lodCount,cam);
            }
        }
    }
    originalRenderWorldDiagnostic();
}
}
#endif
void CRenderer::InjectHooks() {
    NativeArraysGetId = reinterpret_cast<decltype(NativeArraysGetId)>(CHook::getSym(VER_x32?"_Z15emu_ArraysGetIDj":"_Z15emu_ArraysGetIDy"));
    CHook::InstallPLT(g_libGTASA + (VER_x32?0x66f22c:0x849440), &SafeArraysGetId);
    Log("[RENDER][ARRAYS] null sort-key guard installed (%s)",VER_x32?"ARM32":"ARM64");
  //  CHook::Write(g_libGTASA + 0xBCF8E8, &ms_nNoOfVisibleLods);
   // CHook::Write(g_libGTASA + 0xBD1840, &ms_aVisibleLodPtrs);
   // CHook::Write(g_libGTASA + 0xBCF8F0, &ms_nNoOfVisibleSuperLods);
  // CHook::Write(g_libGTASA + 0xBD3780, &ms_aVisibleSuperLodPtrs);
  //  CHook::Write(g_libGTASA + 0xBCF8EC, &ms_nNoOfInVisibleEntities);
   // CHook::Write(g_libGTASA + 0xBD3940, &ms_aInVisibleEntityPtrs);
   // CHook::Write(g_libGTASA + 0xBCF8F0, &ms_nNoOfVisibleSuperLods);

   // CHook::Redirect("_ZN9CRenderer24RenderEverythingBarRoadsEv", &CRenderer::RenderEverythingBarRoads);

    CHook::Write(g_libGTASA + (VER_x32 ? 0x6764D0 : 0x84AA10), &ms_bRenderOutsideTunnels);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x67914C : 0x8502C8), &m_loadingPriority);

    CHook::Write(g_libGTASA + (VER_x32 ? 0x6778EC : 0x84D210), &ms_aVisibleEntityPtrs);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x6771F0 : 0x84C428), &ms_nNoOfVisibleEntities);
#if !VER_x32
    const auto render=GlossSymbol(CHook::gloslib,"_ZN9CRenderer24RenderEverythingBarRoadsEv",nullptr);
    if(render==g_libGTASA+0x4f51ac){
        CHook::InlineHook(render,RenderWorldDiagnostic,&originalRenderWorldDiagnostic);
        Log("[TEXTURE][SCENE] diagnostic hook %s",originalRenderWorldDiagnostic?"installed":"unavailable");
    }
#endif
}
