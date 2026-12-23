#include "main.h"
#include "game.h"
#include "game/fakerw/RenderWare.h"
#include "game/control/Scene.h"
#include "VisibilityPlugins.h"
#include "game/modelinfo/ModelInfo.h"
#include "Streaming.h"
#include "java/jniutil.h"
#include <vector>
#include <atomic>
#include <cmath>
#include "PreviewVehicleMaterials.h"
#include <android/log.h>
extern void SetGuiSnapshotCapture(std::vector<uint32_t>* dest,int size);
extern bool DecodeGuiPreviewRgba(const uint8_t* src,int n,int stride,bool flip,uint32_t background,std::vector<uint32_t>& out);
extern CGame* pGame;
extern CSnapShotHelper* pSnapShotHelper;
namespace { std::atomic<bool> inFlight{false}; }
extern "C" JNIEXPORT jboolean JNICALL
Java_com_multirium_mobile_gui_network_ModelPreview_nativeRequest(JNIEnv* env,jclass clazz,jint request,jint model,jint kind,jfloat angle,jint size) {
    if(size!=256 && size!=512)return JNI_FALSE;
    if(model<0 || (kind==0 ? model>CModelInfo::MAX_NETWORK_SKIN_ID : model>=CModelInfo::NUM_MODEL_INFOS) || kind<0 || kind>2 || !std::isfinite(angle)) return JNI_FALSE;
    if(inFlight.exchange(true)) return JNI_FALSE;
    jclass callback=(jclass)env->NewGlobalRef(clazz);
    if(!callback){inFlight=false;return JNI_FALSE;}
    CGame::PostToMainThread([callback,request,model,kind,angle,size](){
        std::vector<jint> pixels;
        std::vector<uint32_t> captured;
        __android_log_print(ANDROID_LOG_INFO,"AXIOMPreview","request=%d model=%d kind=%d",request,model,kind);
        if(pGame && !pGame->bIsGameExiting && pSnapShotHelper && pSnapShotHelper->IsReady() && Scene.m_pRwCamera && Scene.m_pRpWorld) {
            auto info=CModelInfo::GetModelInfo(kind==0 ? CModelInfo::ResolvePedModelId(model) : model);
            if(info && ((kind==0&&info->GetModelType()==MODEL_INFO_PED)||(kind==1&&info->GetModelType()==MODEL_INFO_VEHICLE)||(kind==2&&info->GetModelType()==MODEL_INFO_ATOMIC&&model<=20000))) {
                CVector rotation{kind==1? -12.f:(kind==2?-8.f:0.f),0.f,angle};
                const uint32_t background=kind==0?0:0x00f103fbu;
                // Render HD car tiles at double resolution and resolve once to
                // 512px for the Java cache. Never use 1024px for other previews.
                int renderSize=(kind==1&&size==512)?1024:size;
                auto render=[&](int n)->bool{
                    RwTexture* tex=nullptr;captured.clear();
                    SetGuiSnapshotCapture(&captured,n);
                    if(kind==0) tex=pSnapShotHelper->CreatePedSnapShot(model,0,&rotation,1.0f);
                    else if(kind==1) tex=pSnapShotHelper->CreateGuiVehicleSnapShot(model,background,&rotation,1.0f);
                    else tex=pSnapShotHelper->CreateObjectSnapShot(model,background,&rotation,1.0f);
                    SetGuiSnapshotCapture(nullptr,256);
                    CVisibilityPlugins::SetRenderWareCamera(Scene.m_pRwCamera);
                    std::vector<uint32_t> frame;
                    if(captured.size()==size_t(n)*n) frame.swap(captured);
                    if(frame.empty() && tex && tex->raster && RwImageSetFromRaster && RwImageCreate && RwImageAllocatePixels && RwImageDestroy){
                        RwImage* img=RwImageCreate(n,n,32);
                        if(img){
                            if(RwImageAllocatePixels(img)&&RwImageSetFromRaster(img,tex->raster)&&img->cpPixels&&img->width==n&&img->height==n&&img->depth==32&&img->stride>=n*4){
                                DecodeGuiPreviewRgba(img->cpPixels,n,img->stride,false,background,frame);
                                if(kind==1)Log("[PREVIEW][CAR] raster model=%d size=%d ok=%d",model,n,!frame.empty());
                            }
                            RwImageDestroy(img);
                        }
                    }
                    if(tex){pSnapShotHelper->DetachRaster(tex);if(RwTextureDestroy) RwTextureDestroy(tex);}
                    if(frame.size()!=size_t(n)*n)return false;
                    if(kind==1){
                        size_t clear=0,painted=0;
                        for(uint32_t v:frame){if(!(v>>24))++clear;else ++painted;}
                        if(clear<64||painted<64)return false;
                    }
                    if(n!=size){std::vector<uint32_t> down;if(!DownsampleGuiCar2x(frame,size,down))return false;frame.swap(down);}
                    pixels.assign(frame.begin(),frame.end());
                    if(kind==1)Log("[PREVIEW][CAR] output model=%d render=%d output=%d",model,n,size);
                    return true;
                };
                if(!render(renderSize)&&renderSize!=size)render(size);
            } else __android_log_print(ANDROID_LOG_WARN,"AXIOMPreview","model info rejected: %d kind=%d",model,kind);
        }
        __android_log_print(ANDROID_LOG_INFO,"AXIOMPreview","result request=%d pixels=%zu",request,pixels.size());
        if(kind==1)Log("[PREVIEW][CAR] result model=%d pixels=%zu",model,pixels.size());
        JNIEnv* e=CJavaWrapper::GetEnv();
        if(e){
            jmethodID method=e->GetStaticMethodID(callback,"onNativeResult","(I[I)V");
            if(method){
                jintArray arr=nullptr;
                if(!pixels.empty()){arr=e->NewIntArray(pixels.size());if(arr)e->SetIntArrayRegion(arr,0,pixels.size(),pixels.data());}
                if(!e->ExceptionCheck())e->CallStaticVoidMethod(callback,method,request,arr);
                if(arr)e->DeleteLocalRef(arr);
            }
            if(e->ExceptionCheck())e->ExceptionClear();
            e->DeleteGlobalRef(callback);
        }
        inFlight=false;
    });
    return JNI_TRUE;
}
