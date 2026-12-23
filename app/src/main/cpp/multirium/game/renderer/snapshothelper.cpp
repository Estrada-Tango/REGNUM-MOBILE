#include "main.h"
#include "game.h"
#include "game/fakerw/RenderWare.h"
#include "Streaming.h"
#include "game/control/Scene.h"
#include "VisibilityPlugins.h"
#include "game/modelinfo/ModelInfo.h"
#include "game/core/plugins/RpAnimBlendPlugin/RpAnimBlend.h"
#include <GLES2/gl2.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <unordered_set>
#include "PreviewVehicleMaterials.h"
#include <android/log.h>
#include "vendor/armhook/patch.h"

// Capture while the snapshot camera is still bound, using the engine render queue.
namespace { thread_local std::vector<uint32_t>* guiCapture = nullptr; thread_local int guiSize=256; }
void SetGuiSnapshotCapture(std::vector<uint32_t>* dest,int size) { guiCapture=dest; guiSize=dest&&(size==512||size==1024)?size:256; }
// Keyed clear is used only for detached GUI objects/vehicles. The background
// must not be inferred from black RGB: wheels, black plastic and glass are real geometry.
bool DecodeGuiPreviewRgba(const uint8_t* src,int n,int stride,bool flip,uint32_t background,std::vector<uint32_t>& out) {
    if (!src || n<=0 || stride<n*4) return false;
    const bool keyed=background!=0;
    const unsigned br=background&255,bg=(background>>8)&255,bb=(background>>16)&255;
    auto isKey=[&](const uint8_t* p){return keyed&&p[0]==br&&p[1]==bg&&p[2]==bb;};
    size_t zero=0,nonzero=0,colored=0,keyCount=0,edgeKeys=0,edgeZero=0;
    for(int y=0;y<n;y++) for(int x=0;x<n;x++){
        const auto* p=src+y*stride+x*4;
        const bool key=isKey(p);
        zero+=p[3]==0; nonzero+=p[3]!=0; colored+=!key&&(p[0]||p[1]||p[2]);
        keyCount+=key;
        if(!x||!y||x==n-1||y==n-1){edgeKeys+=key;edgeZero+=p[3]==0;}
    }
    const bool usableAlpha=zero&&nonzero&&edgeZero>size_t(n);
    const bool usableKey=keyed&&edgeKeys>size_t(n);
    if((!keyed&&!colored) || (keyed&&!usableAlpha&&!usableKey)) return false;
    out.resize(size_t(n)*n);
    size_t painted=0,clear=0;uint32_t first=0;bool varied=false;
    for(int y=0;y<n;y++) for(int x=0;x<n;x++){
        const auto* p=src+(flip?n-1-y:y)*stride+x*4;
        uint32_t alpha=p[3];
        if(keyed){
            if(isKey(p))alpha=0;
            else if(!usableAlpha)alpha=255;
        }else if(!zero||!nonzero)alpha=(p[0]||p[1]||p[2])?255:0;
        uint32_t v=alpha?((alpha<<24)|(uint32_t(p[0])<<16)|(uint32_t(p[1])<<8)|p[2]):0;
        out[size_t(y)*n+x]=v;
        if(alpha){if(!painted)first=v;else if(v!=first)varied=true;++painted;}else ++clear;
    }
    if(keyed && (painted<64||clear<64)){out.clear();return false;}
    return true;
}
static void CaptureGuiSnapshot(uint32_t background=0) {
    if (!guiCapture) return;
    auto read = CHook::getSym("_Z16emu_glReadPixelsiiiijjPv");
    if (!read) { __android_log_print(ANDROID_LOG_ERROR,"AXIOMPreview","emu_glReadPixels missing"); return; }
    const int n=guiSize;
    std::vector<uint8_t> rgba(size_t(n)*n*4,0);
    reinterpret_cast<void(*)(int,int,int,int,unsigned int,unsigned int,void*)>(read)(0,0,n,n,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    DecodeGuiPreviewRgba(rgba.data(),n,n*4,true,background,*guiCapture);
}



extern CGame* pGame;

CSnapShotHelper::CSnapShotHelper()
{
	m_camera = 0;
	m_light = 0;
	m_frame = 0;
	m_zBuffer = 0;
	m_raster = 0;

	SetUpScene();
}

void CSnapShotHelper::SetUpScene()
{
	// RpLightCreate
	m_light = RpLightCreate(2);
	if (m_light == 0) return;
	float rwColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	// RpLightSetColor
    RpLightSetColor(m_light, reinterpret_cast<const RwRGBAReal *>(rwColor));

	m_zBuffer = RwRasterCreate(256, 256, 0, rwRASTERTYPEZBUFFER);
	m_camera = RwCameraCreate();
	m_frame = RwFrameCreate();
	CVector v = { 0.0f, 0.0f, 50.0f };
	RwFrameTranslate(m_frame, &v, rwCOMBINEPRECONCAT);
    CVector v1 = { 1.0f, 0.0f, 0.0f };
	RwFrameRotate(m_frame, &v1, 90.0f, rwCOMBINEPRECONCAT);

	if (!m_camera) return;
	if (!m_frame) return;

	m_camera->zBuffer = m_zBuffer;

    _rwObjectHasFrameSetFrame(m_camera, m_frame);
    RwCameraSetFarClipPlane(m_camera, 300.0f);
    RwCameraSetNearClipPlane(m_camera, 0.01f);
	RwV2d view = { 0.5f, 0.5f };
    RwCameraSetViewWindow(m_camera, &view);
    RwCameraSetProjection(m_camera, rwPERSPECTIVE);
    RpWorldAddCamera(Scene.m_pRpWorld, m_camera);
}

// 0.3.7
RwTexture* CSnapShotHelper::CreateObjectSnapShot(int iModel, uint32_t dwColor, CVector* vecRot, float fZoom)
{
    if(iModel < 0 || iModel > 20000 || !vecRot || !IsReady() || !CStreaming::IsModelSafeToLoad(iModel) || !CStreaming::TryLoadModel(iModel)) return nullptr;
    auto* info = CModelInfo::GetModelInfo(iModel);
    if (!info) return nullptr;
    auto pRwObject = ModelInfoCreateInstance(iModel);
    if (!pRwObject) return nullptr;
    float fRadius = 0.0f;
    CVector vecCenter{0.0f,0.0f,0.0f};
    if (guiCapture && pRwObject->type == 1) {
        const auto& sphere = reinterpret_cast<RpAtomic*>(pRwObject)->boundingSphere;
        fRadius = sphere.radius;
        vecCenter = CVector{sphere.center.x,sphere.center.y,sphere.center.z};
    }
    if ((!guiCapture || !std::isfinite(fRadius) || fRadius <= 0.0f) && info->m_pColModel) {
        fRadius = info->m_pColModel->GetBoundRadius();
        vecCenter = info->m_pColModel->GetBoundCenter();
    } else if (pRwObject->type == 1) {
        const auto& sphere = reinterpret_cast<RpAtomic*>(pRwObject)->boundingSphere;
        fRadius = sphere.radius;
        vecCenter = CVector{sphere.center.x,sphere.center.y,sphere.center.z};
    }
    if (!std::isfinite(fRadius) || fRadius <= 0.0f || fRadius > 1000.0f || !std::isfinite(vecCenter.x) || !std::isfinite(vecCenter.y) || !std::isfinite(vecCenter.z)) {
        DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject));
        return nullptr;
    }
    const int n=guiCapture?guiSize:256;
    RwRaster* raster = RwRasterCreate(n, n, 32, rwRASTERFORMAT8888 | rwRASTERTYPECAMERATEXTURE);
    if (!raster) { DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject)); return nullptr; }
    RwTexture* bufferTexture = RwTextureCreate(raster);
    if (!bufferTexture) { RwRasterDestroy(raster); DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject)); return nullptr; }

    RwFrame* parent = static_cast<RwFrame *>(pRwObject->parent);
    if (!parent) {
        DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject));
        RwTextureDestroy(bufferTexture);
        return nullptr;
    }
    if(guiCapture){
        RwV3d offset={-vecCenter.x,-vecCenter.y,-vecCenter.z};
        RwV3d axisX={1,0,0},axisY={0,1,0},axisZ={0,0,1};
        RwFrameTranslate(parent,&offset,rwCOMBINEREPLACE);
        if(vecRot->x!=0.f)RwFrameRotate(parent,&axisX,vecRot->x,rwCOMBINEPOSTCONCAT);
        if(vecRot->y!=0.f)RwFrameRotate(parent,&axisY,vecRot->y,rwCOMBINEPOSTCONCAT);
        RwFrameRotate(parent,&axisZ,iModel==18631?180.f:vecRot->z,rwCOMBINEPOSTCONCAT);
        // Perspective fitting for a sphere: distance >= r*sqrt(1+1/viewWindow^2).
        RwV3d pos={0,-std::max(.08f,fRadius*2.85f)*fZoom,50.f};
        RwFrameTranslate(parent,&pos,rwCOMBINEPOSTCONCAT);RwFrameUpdateObjects(parent);
    }else{
    fZoom = (-0.1f - fRadius * 2.25f) * fZoom;
    RwV3d v = {-vecCenter.x, fZoom, 50.0f - vecCenter.z};
    RwFrameTranslate(parent, &v, rwCOMBINEPRECONCAT);
    RwV3d axis = {0.0f,0.0f,1.0f};
    if (iModel == 18631) {
        RwFrameRotate(parent, &axis, 180.0f, rwCOMBINEPRECONCAT);
    } else {
        if (vecRot->x != 0.0f) { axis = {1.0f,0.0f,0.0f}; RwFrameRotate(parent,&axis,vecRot->x,rwCOMBINEPRECONCAT); }
        if (vecRot->y != 0.0f) { axis = {0.0f,1.0f,0.0f}; RwFrameRotate(parent,&axis,vecRot->y,rwCOMBINEPRECONCAT); }
        if (vecRot->z != 0.0f) { axis = {0.0f,0.0f,1.0f}; RwFrameRotate(parent,&axis,vecRot->z,rwCOMBINEPRECONCAT); }
    }
    }
    RwRaster* hdDepth=nullptr;
    if(n==512){
        hdDepth=RwRasterCreate(n,n,0,rwRASTERTYPEZBUFFER);
        if(!hdDepth){DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject));RwTextureDestroy(bufferTexture);return nullptr;}
        m_camera->zBuffer=hdDepth;
    }
    m_camera->frameBuffer = raster;
    CVisibilityPlugins::SetRenderWareCamera(m_camera);
    RwCameraClear(m_camera, reinterpret_cast<RwRGBA *>(&dwColor), 3);
	if(!RwCameraBeginUpdate(m_camera)){
        if(hdDepth){m_camera->zBuffer=m_zBuffer;RwRasterDestroy(hdDepth);}
        m_camera->frameBuffer=nullptr;
        DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject));RwTextureDestroy(bufferTexture);return nullptr;
    }
	RpWorldAddLight(Scene.m_pRpWorld, m_light);
	RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)true);
	RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)true);
	RwRenderStateSet(rwRENDERSTATESHADEMODE, (void*)rwSHADEMODEGOURAUD);
	RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void*)0);
	RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODENACULLMODE);
	RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void*)false);
	// DefinedState
	DefinedState();
	RenderClumpOrAtomic((uintptr_t)pRwObject);
    CaptureGuiSnapshot(guiCapture?dwColor:0);
	RwCameraEndUpdate(m_camera);
    if(hdDepth){m_camera->zBuffer=m_zBuffer;RwRasterDestroy(hdDepth);}
	RpWorldRemoveLight(Scene.m_pRpWorld, m_light);
	DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(pRwObject));
	return bufferTexture;
}
// 0.3.7
RwTexture* CSnapShotHelper::CreatePedSnapShot(int iModel, uint32_t dwColor, CVector* vecRot, float fZoom)
{
	Log("Ped snapshot: %d", iModel);
    const int slot = CModelInfo::ResolvePedModelId(iModel);
    if (slot < 0 || !CStreaming::TryLoadPedModel(iModel)) { __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","ped %d not streamed",iModel); return nullptr; }

	const int n=guiCapture?guiSize:256;
    RwRaster* raster = RwRasterCreate(n, n, 32, rwRASTERFORMAT8888 | rwRASTERTYPECAMERATEXTURE);
	// RwTextureCreate
	if (!raster) return nullptr;
    RwTexture* bufferTexture = RwTextureCreate(raster);

	if (!raster || !bufferTexture) { if (raster) RwRasterDestroy(raster); return nullptr; }
    CPlayerPed* pPed = new CPlayerPed(208, iModel, 0.0f, 0.0f, 0.0f, 0.0f);
    if (!pPed->m_pPed || pPed->m_pPed->m_nModelIndex != slot || !pPed->m_pPed->m_pRwClump) {
        __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","ped %d snapshot instance invalid",iModel);
        if (pPed->m_pPed) delete pPed; RwTextureDestroy(bufferTexture); return nullptr;
    }

	float posZ = iModel == 162 ? 50.15f : 50.05f;
	float posY = fZoom * -2.25f;
	pPed->m_pPed->SetPosn(0.0f, posY, posZ);
	//pPed->m_pPed->SetGravityProcessing(false);
	pPed->m_pPed->SetCollisionChecking(false);

	RwMatrix mat = pPed->m_pPed->GetMatrix().ToRwMatrix();

    CVector axis { 1.0f, 0.0f, 0.0f };
    if (vecRot->x != 0.0f)
    {
        RwMatrixRotate(&mat, &axis, vecRot->x);
    }
    axis.Set( 0.0f, 1.0f, 0.0f );
    if (vecRot->y != 0.0f)
    {
        RwMatrixRotate(&mat, &axis, vecRot->y);
    }
    axis.Set( 0.0f, 0.0f, 1.0f );
    if (vecRot->z != 0.0f)
    {
        RwMatrixRotate(&mat, &axis, vecRot->z);
    }

    CMatrix modelMatrix(&mat, false);
    modelMatrix.m_pos.Set(0.0f, posY, posZ);
    pPed->m_pPed->SetMatrix(modelMatrix);
    pPed->m_pPed->UpdateRW();
    pPed->m_pPed->UpdateRwFrame();

    RwRaster* hdDepth=nullptr;
    if(n==512){
        hdDepth=RwRasterCreate(n,n,0,rwRASTERTYPEZBUFFER);
        if(!hdDepth){delete pPed;RwTextureDestroy(bufferTexture);return nullptr;}
        m_camera->zBuffer=hdDepth;
    }
	// set camera frame buffer //
    m_camera->frameBuffer = raster;
	// CVisibilityPlugins::SetRenderWareCamera
    CVisibilityPlugins::SetRenderWareCamera(m_camera);

    RwCameraClear(m_camera, reinterpret_cast<RwRGBA *>(&dwColor), 3);
	RwCameraBeginUpdate((RwCamera*)m_camera);
	RpWorldAddLight(Scene.m_pRpWorld, m_light);

	RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)true);
	RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)true);
	RwRenderStateSet(rwRENDERSTATESHADEMODE, (void*)rwSHADEMODEGOURAUD);
	RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void*)false);

    DefinedState();

	pPed->m_pPed->Add();

	RpAnimBlendClumpUpdateAnimations(pPed->m_pPed->m_pRwClump, 100.0f, 1);
    RenderEntity(pPed->m_pPed);
    CaptureGuiSnapshot();

	RwCameraEndUpdate((RwCamera*)m_camera);
    if(hdDepth){m_camera->zBuffer=m_zBuffer;RwRasterDestroy(hdDepth);}

	RpWorldRemoveLight(Scene.m_pRpWorld, m_light);

	pPed->m_pPed->Remove();

	delete pPed;

    CStreaming::RemoveModelIfNoRefs(iModel);

	return bufferTexture;
}

RwTexture* CSnapShotHelper::CreateVehicleSnapShot(int iModel, uint32_t dwColor, CVector* vecRot, float fZoom, uint32_t dwColor1, uint32_t dwColor2)
{
    if (iModel == 570) iModel = 538;
    else if (iModel == 569) iModel = 537;
    if (guiCapture && (iModel == 537 || iModel == 538 || iModel == 449)) {
        __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","train preview skipped: %d",iModel); return nullptr;
    }
    if (!CStreaming::IsModelSafeToLoad(iModel) || !CStreaming::TryLoadModel(iModel)) {
        __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","vehicle %d not streamed",iModel);return nullptr;
    }
    auto* info=CModelInfo::GetModelInfo(iModel);
    if (!info || !info->m_pColModel) {
        __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","vehicle %d missing collision bounds after streaming",iModel);return nullptr;
    }
    CVehicle* pVehicle=nullptr;
    try { pVehicle=new CVehicle(iModel,0.0f,0.0f,50.0f,0.0f,false,false); }
    catch(const std::exception& e){__android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","vehicle %d creation: %s",iModel,e.what());return nullptr;}
    if(!pVehicle->m_pVehicle || !pVehicle->m_pVehicle->m_pRwObject || pVehicle->m_pVehicle->m_nModelIndex!=iModel){
        __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","vehicle %d snapshot instance invalid",iModel);delete pVehicle;return nullptr;
    }
    RwRaster* raster=RwRasterCreate(256,256,32,rwRASTERFORMAT8888|rwRASTERTYPECAMERATEXTURE);
    if(!raster){delete pVehicle;return nullptr;}
    RwTexture* bufferTexture=RwTextureCreate(raster);
    if(!bufferTexture){RwRasterDestroy(raster);delete pVehicle;return nullptr;}

	//pVehicle->m_pVehicle->SetGravityProcessing(false);
	pVehicle->m_pVehicle->SetCollisionChecking(false);
	float radius = info->m_pColModel->GetBoundRadius();
	float posY = (-1.0f - (radius + radius)) * fZoom;
	if (pVehicle->GetVehicleSubtype() == VEHICLE_SUBTYPE_BOAT) {
		posY = -5.5f - radius * 2.5f;
	}
	pVehicle->m_pVehicle->SetPosn(0.0f, posY, 50.0f);
	if (dwColor1 != 0xFFFFFFFF && dwColor2 != 0xFFFFFFFF) {
		pVehicle->SetColor(dwColor1, dwColor2);
	}
	RwMatrix mat = pVehicle->m_pVehicle->GetMatrix().ToRwMatrix();

    CVector axis { 1.0f, 0.0f, 0.0f };
    if (vecRot->x != 0.0f)
    {
        RwMatrixRotate(&mat, &axis, vecRot->x);
    }
    axis.Set( 0.0f, 1.0f, 0.0f );
    if (vecRot->y != 0.0f)
    {
        RwMatrixRotate(&mat, &axis, vecRot->y);
    }
    axis.Set( 0.0f, 0.0f, 1.0f );
    if (vecRot->z != 0.0f)
    {
        RwMatrixRotate(&mat, &axis, vecRot->z);
    }

	CMatrix modelMatrix(&mat, false);
    modelMatrix.m_pos.Set(0.0f,posY,50.0f);
    pVehicle->m_pVehicle->SetMatrix(modelMatrix);
    pVehicle->m_pVehicle->UpdateRW();
    pVehicle->m_pVehicle->UpdateRwFrame();
    m_camera->frameBuffer = raster;
    CVisibilityPlugins::SetRenderWareCamera(m_camera);
    RwCameraClear(m_camera, reinterpret_cast<RwRGBA *>(&dwColor), 3);
	RwCameraBeginUpdate((RwCamera*)m_camera);
	RpWorldAddLight(Scene.m_pRpWorld, m_light);
	RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)true);
	RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)true);
	RwRenderStateSet(rwRENDERSTATESHADEMODE, (void*)rwSHADEMODEGOURAUD);
	RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void*)false);

	DefinedState();
	pVehicle->m_pVehicle->Add();

    RenderEntity(pVehicle->m_pVehicle);
    CaptureGuiSnapshot();
	RwCameraEndUpdate((RwCamera*)m_camera);
	RpWorldRemoveLight(Scene.m_pRpWorld, m_light);
	pVehicle->m_pVehicle->Remove();
	delete pVehicle;

	return bufferTexture;
}
// Detached clumps share materials with the streamed world model. Scope every
// override to the snapshot; capture drains the render queue before restoration.
struct GuiCarMaterialScope {
    struct SavedColor { RpMaterial* mat; RwRGBA color; };
    struct SavedFilter { RwTexture* tex; RwUInt32 flags; };
    std::vector<SavedColor> colors;
    std::vector<SavedFilter> filters;
    std::unordered_set<RpMaterial*> seenMaterials;
    std::unordered_set<RwTexture*> seenTextures;
    ~GuiCarMaterialScope(){
        for(auto& x:colors) x.mat->color=x.color;
        for(auto& x:filters) x.tex->filterAddressing=x.flags;
    }
    static RpMaterial* Material(RpMaterial* m,void* data){
        auto& self=*static_cast<GuiCarMaterialScope*>(data);
        if(!m||!self.seenMaterials.insert(m).second)return m;
        auto* t=m->texture;
        bool lamp=t&&(!strncmp(t->name,"vehiclelights128",32)||!strncmp(t->name,"vehiclelightson128",32));
        PreviewVehicleMaterials::Color c{m->color.red,m->color.green,m->color.blue,m->color.alpha};
        if(PreviewVehicleMaterials::Resolve(c,lamp)){
            self.colors.push_back({m,m->color});m->color={c.r,c.g,c.b,c.a};
        }
        if(t&&self.seenTextures.insert(t).second){
            auto old=RwTextureGetFilterMode(t); auto next=old;
            if(old==rwFILTERNEAREST||old==rwFILTERNAFILTERMODE)next=rwFILTERLINEAR;
            else if(old==rwFILTERMIPNEAREST||old==rwFILTERLINEARMIPNEAREST||old==rwFILTERMIPLINEAR)next=rwFILTERLINEARMIPLINEAR;
            if(next!=old){self.filters.push_back({t,t->filterAddressing});RwTextureSetFilterMode(t,next);}
        }
        return m;
    }
    static RpAtomic* Atomic(RpAtomic* a,void* data){
        if(a&&a->geometry&&(RpAtomicGetFlags(a)&rpATOMICRENDER))RpGeometryForAllMaterials(a->geometry,Material,data);
        return a;
    }
};
// GUI only: render a detached model clump without spawning a world vehicle.
static RpAtomic* RenderGuiVehicleAtomic(RpAtomic* atomic, void*) {
    if (!atomic || !(RpAtomicGetFlags(atomic)&rpATOMICRENDER) || !atomic->geometry) return atomic;
    // Keep the pipeline installed by the vehicle model. Removing it bypasses
    // vehicle-specific vertex/material handling.
    AtomicDefaultRenderCallBack(atomic);
    return atomic;
}
// Compute preview bounds from visible geometry, independent of collision resources.
struct PreviewBounds { CVector lo{1e9f,1e9f,1e9f}, hi{-1e9f,-1e9f,-1e9f}; unsigned count=0; };
static RpAtomic* CollectPreviewBounds(RpAtomic* a, void* data) {
    if (!a || !a->geometry || !(RpAtomicGetFlags(a)&rpATOMICRENDER) || !RpAtomicGetFrame(a)) return a;
    auto* mat=RwFrameGetLTM(RpAtomicGetFrame(a)); if(!mat)return a;
    const auto& b=a->boundingSphere; float r=b.radius; const auto& v=b.center;
    CVector p{mat->pos.x+mat->right.x*v.x+mat->up.x*v.y+mat->at.x*v.z,mat->pos.y+mat->right.y*v.x+mat->up.y*v.y+mat->at.y*v.z,mat->pos.z+mat->right.z*v.x+mat->up.z*v.y+mat->at.z*v.z};
    if(!std::isfinite(r)||r<=0.f||r>100.f||!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||fabsf(p.x)>100.f||fabsf(p.y)>100.f||fabsf(p.z)>100.f)return a;
    auto& d=*static_cast<PreviewBounds*>(data);
    d.lo.x=std::min(d.lo.x,p.x-r);d.lo.y=std::min(d.lo.y,p.y-r);d.lo.z=std::min(d.lo.z,p.z-r);
    d.hi.x=std::max(d.hi.x,p.x+r);d.hi.y=std::max(d.hi.y,p.y+r);d.hi.z=std::max(d.hi.z,p.z+r);++d.count;return a;
}
RwTexture* CSnapShotHelper::CreateGuiVehicleSnapShot(int model,uint32_t color,CVector* rotation,float zoom) {
    if (!IsReady()||!rotation||model<400||model>611||!CStreaming::IsModelSafeToLoad(model)||!CStreaming::TryLoadModel(model)) {Log("[PREVIEW][CAR] model=%d stream failed",model);return nullptr;}
    auto* info=CModelInfo::GetModelInfo(model);
    if(!info||info->GetModelType()!=MODEL_INFO_VEHICLE||!info->m_pRwObject||info->m_pRwObject->type!=2) {Log("[PREVIEW][CAR] model=%d missing clump",model);return nullptr;}
    auto create=CHook::getSym("_ZN17CVehicleModelInfo14CreateInstanceEv");
    auto identity=CHook::getSym("_Z18RwFrameSetIdentityP7RwFrame");
    if(!create||!identity){Log("[PREVIEW][CAR] model=%d factory unavailable",model);return nullptr;}
    // The engine factory prepares component instances; a bare clump clone omits
    // vehicle-model initialization and may leave missing/incorrect components.
    auto* instance=reinterpret_cast<RwObject*(*)(CBaseModelInfo*)>(create)(info);
    if(!instance)return nullptr;
    if(instance->type!=2){DestroyAtomicOrClump(reinterpret_cast<uintptr_t>(instance));return nullptr;}
    auto* clump=reinterpret_cast<RpClump*>(instance);
    auto* frame=RpClumpGetFrame(clump);
    if(!frame){RpClumpDestroy(clump);return nullptr;}
    reinterpret_cast<RwFrame*(*)(RwFrame*)>(identity)(frame);
    RwFrameUpdateObjects(frame);
    PreviewBounds b; RpClumpForAllAtomics(clump,CollectPreviewBounds,&b);
    CVector center{0,0,0}; float radius=0.f;
    if(b.count){center=CVector{(b.lo.x+b.hi.x)*.5f,(b.lo.y+b.hi.y)*.5f,(b.lo.z+b.hi.z)*.5f};const float x=b.hi.x-center.x,y=b.hi.y-center.y,z=b.hi.z-center.z;
        radius=std::sqrt(x*x+y*y+z*z);}
    if((!std::isfinite(radius)||radius<.1f||radius>30.f)&&info->m_pColModel){radius=info->m_pColModel->GetBoundRadius();center=info->m_pColModel->GetBoundCenter();}
    if(!std::isfinite(radius)||radius<.1f||radius>30.f||!std::isfinite(center.x)||!std::isfinite(center.y)||!std::isfinite(center.z)){Log("[PREVIEW][CAR] model=%d invalid bounds",model);RpClumpDestroy(clump);return nullptr;}
    RwV3d offset={-center.x,-center.y,-center.z},axisX={1,0,0},axisZ={0,0,1};
    RwFrameTranslate(frame,&offset,rwCOMBINEREPLACE);
    RwFrameRotate(frame,&axisX,rotation->x,rwCOMBINEPOSTCONCAT);
    RwFrameRotate(frame,&axisZ,rotation->z,rwCOMBINEPOSTCONCAT);
    RwV3d pos={0,-std::max(.5f,radius*2.35f)*zoom,50.0f};
    RwFrameTranslate(frame,&pos,rwCOMBINEPOSTCONCAT);RwFrameUpdateObjects(frame);
    const int n=guiCapture?guiSize:256;
    auto* raster=RwRasterCreate(n,n,32,rwRASTERFORMAT8888|rwRASTERTYPECAMERATEXTURE);
    if(!raster){RpClumpDestroy(clump);return nullptr;}
    auto* tex=RwTextureCreate(raster);
    if(!tex){RwRasterDestroy(raster);RpClumpDestroy(clump);return nullptr;}
    RwRaster* hdDepth=nullptr;
    if(n>256){
        hdDepth=RwRasterCreate(n,n,0,rwRASTERTYPEZBUFFER);
        if(!hdDepth){RwTextureDestroy(tex);RpClumpDestroy(clump);return nullptr;}
        m_camera->zBuffer=hdDepth;
    }
    m_camera->frameBuffer=raster;CVisibilityPlugins::SetRenderWareCamera(m_camera);
    RwCameraClear(m_camera,reinterpret_cast<RwRGBA*>(&color),3);
    if(RwCameraBeginUpdate(m_camera)){
        RpWorldAddLight(Scene.m_pRpWorld,m_light);DefinedState();
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE,(void*)true);RwRenderStateSet(rwRENDERSTATEZWRITEENABLE,(void*)true);RwRenderStateSet(rwRENDERSTATEFOGENABLE,(void*)false);
        __android_log_print(ANDROID_LOG_INFO,"AXIOMPreview","detached vehicle render model=%d",model);
        {
            GuiCarMaterialScope materials;
            RpClumpForAllAtomics(clump,GuiCarMaterialScope::Atomic,&materials);
            RwRenderStateSet(rwRENDERSTATESHADEMODE,(void*)rwSHADEMODEGOURAUD);
            RwRenderStateSet(rwRENDERSTATETEXTUREFILTER,(void*)rwFILTERLINEAR);
            RpClumpForAllAtomics(clump,RenderGuiVehicleAtomic,nullptr);
            CaptureGuiSnapshot(color);RwCameraEndUpdate(m_camera);
            Log("[PREVIEW][CAR] model=%d paintMarkers=%zu filterOverrides=%zu",model,materials.colors.size(),materials.filters.size());
        }
        RpWorldRemoveLight(Scene.m_pRpWorld,m_light);
    }
    if(hdDepth){m_camera->zBuffer=m_zBuffer;RwRasterDestroy(hdDepth);}
    Log("[PREVIEW][CAR] factory model=%d atomics=%u radius=%.2f capture=%d",model,b.count,radius,n);
    RpClumpDestroy(clump);return tex;
}
