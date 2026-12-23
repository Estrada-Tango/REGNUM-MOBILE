//
// Created by viski on 10.04.20252023.
//

#include "game/core/common.h"

#include <GLES3/gl32.h>
#include <GLES3/gl3ext.h>

#include "RQ_Commands.h"
#include "game/graphics/sky/SkyEngine.h"
#include "game/graphics/nextgen/PostProcess.h"
#include "vendor/armhook/patch.h"
#include "game/graphics/nextgen/GraphicsSettings.h"
#include "game/core/textures/AstcSamplerBridge.h"
#include <EGL/egl.h>
#include <android/log.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>
#include <sys/mman.h>
#include <unistd.h>
#include <dlfcn.h>

namespace {
void (*originalDrawNonIndexed)(char **qData) = nullptr;
}

// The game creates ES programs via its glLinkProgram import. Register only
// programs containing our uniforms. The existing RQ consumer updates them on
// the GL thread; no EGL/swap hook or program-cache destruction is involved.
namespace {
using LinkProc = void (*)(GLuint);
std::atomic<LinkProc> originalLinkProgram{nullptr};
std::atomic<bool> liveBridgeInstalled{false}, liveProgramSeen{false}, liveProgramApplied{false};
struct ContextPrograms {
    std::vector<GLuint> ids, pendingIds, waterIds;
    uint64_t appliedRevision = 0, appliedWater = 0;
    bool dirty = true;
};
std::mutex liveProgramsMutex;
std::unordered_map<EGLContext, ContextPrograms> livePrograms;
std::atomic<uint64_t> registryRevision{1};

void LinkAndRegister(GLuint id) {
    const auto original=originalLinkProgram.load(std::memory_order_acquire);
    if(!original) return; // should be impossible: pointer published before import
    original(id);
    EGLContext ctx=eglGetCurrentContext();
    if(ctx==EGL_NO_CONTEXT || !id || !glIsProgram(id)) return;
    GLint linked=0; glGetProgramiv(id,GL_LINK_STATUS,&linked);
    if(!linked) return;
    if(glGetUniformLocation(id,"NG_LiveA")<0 && glGetUniformLocation(id,"NG_LiveB")<0) return;
    std::lock_guard<std::mutex> lock(liveProgramsMutex);
    auto& programs=livePrograms[ctx];
    auto& ids=programs.ids;
    auto& water=programs.waterIds;
    water.erase(std::remove(water.begin(),water.end(),id),water.end());
    if(glGetUniformLocation(id,"NG_WaterSky")>=0 && water.size()<4096) water.push_back(id);
    if(std::find(ids.begin(),ids.end(),id)==ids.end()) {
        if(ids.size()>=4096) {
            ids.erase(std::remove_if(ids.begin(),ids.end(),[](GLuint p){return !glIsProgram(p);}),ids.end());
            if(ids.size()>=4096) return;
        }
        ids.push_back(id);
    }
    if(std::find(programs.pendingIds.begin(),programs.pendingIds.end(),id)==programs.pendingIds.end())
        programs.pendingIds.push_back(id);
    programs.dirty=true;
    registryRevision.fetch_add(1,std::memory_order_release);
    if(!liveProgramSeen.exchange(true))
        __android_log_print(ANDROID_LOG_INFO,"NEXTGEN_GRAPHICS","Live uniforms: first game shader registered");
}

bool InstallLiveLinkImport() {
    // Verified against the exact two libGTASA.so files in V2.7 SRC.
    constexpr uintptr_t linkSlot=VER_x32 ? 0x675A64 : 0x8496E0;
    constexpr uintptr_t selectRva=VER_x32 ? 0x1CD2E9 : 0x262590;
    if(!g_libGTASA || !CHook::gloslib) return false;
    const uintptr_t select=GlossSymbol(CHook::gloslib,"_ZN9ES2Shader6SelectEv",nullptr);
    constexpr uintptr_t modeBit=VER_x32 ? 1 : 0;
    if(!select || (select & ~modeBit)!=((g_libGTASA+selectRva)&~modeBit)) return false;
    const uintptr_t address=g_libGTASA+linkSlot;
    const long pageSize=sysconf(_SC_PAGESIZE);
    if(pageSize<=0 || address%alignof(uintptr_t)) return false;
    const uintptr_t page=address-address%static_cast<uintptr_t>(pageSize);
    FILE* maps=std::fopen("/proc/self/maps","r");
    if(!maps) return false;
    int prot=0;char line[512];
    while(std::fgets(line,sizeof(line),maps)) {
        unsigned long long begin=0,end=0;char permissions[5]{};
        if(std::sscanf(line,"%llx-%llx %4s",&begin,&end,permissions)!=3) continue;
        if(page<begin || page+static_cast<uintptr_t>(pageSize)>end) continue;
        if(permissions[0]=='r') prot|=PROT_READ;
        if(permissions[1]=='w') prot|=PROT_WRITE;
        if(permissions[2]=='x') prot|=PROT_EXEC;
        break;
    }
    std::fclose(maps);
    if(!(prot&PROT_READ) || (prot&PROT_EXEC)) return false;
    auto* slot=reinterpret_cast<uintptr_t*>(address);
    const uintptr_t existing=*slot;
    const uintptr_t replacement=reinterpret_cast<uintptr_t>(&LinkAndRegister);
    if(existing==replacement && originalLinkProgram.load(std::memory_order_acquire)) return true;
    const uintptr_t direct=reinterpret_cast<uintptr_t>(&glLinkProgram);
    const uintptr_t dynamic=reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT,"glLinkProgram"));
    if(!existing || (existing!=direct && existing!=dynamic)) return false;
    const bool change=!(prot&PROT_WRITE);
    if(change && mprotect(reinterpret_cast<void*>(page),pageSize,prot|PROT_WRITE)!=0) return false;
    originalLinkProgram.store(reinterpret_cast<LinkProc>(existing),std::memory_order_release);
    __atomic_store_n(slot,replacement,__ATOMIC_RELEASE);
    if(change && mprotect(reinterpret_cast<void*>(page),pageSize,prot)!=0)
        __android_log_print(ANDROID_LOG_WARN,"NEXTGEN_GRAPHICS","Live shader import: could not restore page protection");
    return true;
}

void ApplyLiveUniforms() {
    if(!liveBridgeInstalled.load(std::memory_order_acquire)) return;
    const auto revision=NextGenGraphics::LiveRevision();
    const auto registry=registryRevision.load(std::memory_order_acquire);
    const auto waterRevision=NextGenGraphics::WaterRevision();
    // A cheap unchanged-frame fast path. The context is checked whenever
    // parameters/programs change; a recreated context links new programs.
    static thread_local uint64_t lastRevision=0,lastRegistry=0,lastWater=0;
    static thread_local EGLContext lastContext=EGL_NO_CONTEXT;
    EGLContext ctx=eglGetCurrentContext();
    if(ctx==EGL_NO_CONTEXT) return;
    if(lastContext==ctx && lastRevision==revision && lastRegistry==registry && lastWater==waterRevision) return;
    std::lock_guard<std::mutex> lock(liveProgramsMutex);
    auto it=livePrograms.find(ctx);
    if(it==livePrograms.end()) return;
    auto& programs=it->second;
    if(!programs.dirty && programs.appliedRevision==revision && programs.appliedWater==waterRevision) {
        lastRevision=revision;lastRegistry=registry;lastWater=waterRevision;lastContext=ctx;return;
    }
    // Do not switch programs while an active transform-feedback operation is in progress.
    const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if(!version) return;
    if(std::strncmp(version,"OpenGL ES 3.",12)==0) {
        GLboolean active=GL_FALSE;glGetBooleanv(GL_TRANSFORM_FEEDBACK_ACTIVE,&active);
        if(active) return;
    }
    GLint previous=0;glGetIntegerv(GL_CURRENT_PROGRAM,&previous);
    if(previous) {
        GLint deleted=0,linked=0;
        glGetProgramiv(static_cast<GLuint>(previous),GL_DELETE_STATUS,&deleted);
        glGetProgramiv(static_cast<GLuint>(previous),GL_LINK_STATUS,&linked);
        if(deleted || !linked) return; // cannot safely unbind/restore this executable
    }
    const auto values=NextGenGraphics::MakeLiveValues(NextGenGraphics::Settings());
    auto& ids=programs.ids;unsigned changed=0,failed=0;
    const auto wf=NextGenGraphics::GetWaterFrame();
    auto toUpdate=programs.appliedRevision==revision ? programs.pendingIds : ids;
    if(programs.appliedWater!=waterRevision) for(GLuint id:programs.waterIds)
        if(std::find(toUpdate.begin(),toUpdate.end(),id)==toUpdate.end()) toUpdate.push_back(id);
    auto forget=[&](GLuint id){
        ids.erase(std::remove(ids.begin(),ids.end(),id),ids.end());
        auto& w=programs.waterIds; w.erase(std::remove(w.begin(),w.end(),id),w.end());
    };
    for(GLuint id:toUpdate) {
        if(!glIsProgram(id)) {forget(id);continue;}
        GLint linked=0,deleted=0;glGetProgramiv(id,GL_LINK_STATUS,&linked);glGetProgramiv(id,GL_DELETE_STATUS,&deleted);
        if(!linked || deleted) {forget(id);continue;}
        // Query again here in case a program name was reused or relinked.
        GLint a=glGetUniformLocation(id,"NG_LiveA"),b=glGetUniformLocation(id,"NG_LiveB");
        if(a<0 && b<0) {forget(id);continue;}
        glUseProgram(id);
        GLint bound=0;glGetIntegerv(GL_CURRENT_PROGRAM,&bound);
        if(static_cast<GLuint>(bound)==id) {
            if(a>=0) glUniform4fv(a,1,values.a);
            if(b>=0) glUniform4fv(b,1,values.b);
            const GLint sky=glGetUniformLocation(id,"NG_WaterSky"), sun=glGetUniformLocation(id,"NG_WaterSun");
            if(sky>=0) glUniform4fv(sky,1,wf.sky);
            if(sun>=0) glUniform4fv(sun,1,wf.sun);
            ++changed;
        } else ++failed;
    }
    glUseProgram(static_cast<GLuint>(previous));
    programs.pendingIds.clear();programs.dirty=false;
    const bool settingsRevisionChanged=programs.appliedRevision!=revision;
    const bool settingsChanged=settingsRevisionChanged || lastRegistry!=registry;
    programs.appliedRevision=revision;programs.appliedWater=waterRevision;
    lastRevision=revision;lastRegistry=registry;lastWater=waterRevision;lastContext=ctx;
    if(changed) liveProgramApplied.store(true,std::memory_order_release);
    if(changed && settingsRevisionChanged)
        Log("[TEXTURE][SHADER] live programs=%u diffuseBias=%.2f costTier=%.0f revision=%llu",changed,values.a[2],values.b[0],static_cast<unsigned long long>(revision));
    if(failed) __android_log_print(ANDROID_LOG_WARN,"NEXTGEN_GRAPHICS","Live uniforms: %u programs could not be bound; will retry on next change",failed);
    if(changed && settingsChanged) __android_log_print(ANDROID_LOG_INFO,"NEXTGEN_GRAPHICS",
        "Live uniforms applied: programs=%u revision=%llu refl=%.3f light=%.2f detail=%.2f fog=%.2f tier=%.0f",
        changed,static_cast<unsigned long long>(revision),values.a[0],values.a[1],values.a[2],values.a[3],values.b[0]);
}
}

bool NextGenGraphics::LiveShaderBridgeReady() {
    return liveBridgeInstalled.load(std::memory_order_acquire) && liveProgramApplied.load(std::memory_order_acquire);
}


bool RQCaps[16];

//void RQ_Command_rqInit(uint8 **qData)
//{
//    const uint8 *v1; // r0
//    const uint8 *v2; // r4
//    const char *v3; // r5
//    bool v4; // r0
//    int v5; // r5
//    unsigned int v6; // r0
//    unsigned int v7; // r1
//    GLint params[3]; // [sp+4h] [bp-Ch] BYREF
//
//    glGetError();
//    glFrontFace(0x901u);
//    v1 = glGetString(0x1F00u);
//    rqVendor = j_strdup(v1);
//    v2 = glGetString(0x1F01u);
//    rqRenderer = j_strdup(v2);
//    v3 = (const char *)glGetString(0x1F03u);
//    if ( !strcmp((const char *)v2, "Adreno (TM) 320") )
//    RQCaps[0xC] = 1;
//    if ( strstr(v3, "GL_OES_depth24") )
//    RQCaps[0] = 1;
//    if ( strstr(v3, "GL_OES_packed_depth_stencil") )
//    RQCaps[1] = 1;
//    if ( strstr(v3, "GL_NV_depth_nonlinear") )
//    RQCaps[2] = 1;
//    if ( strstr(v3, "GL_EXT_texture_compression_dxt1") || strstr(v3, "GL_EXT_texture_compression_s3tc") )
//    RQCaps[3] = 1;
//    if ( strstr(v3, "GL_AMD_compressed_ATC_texture") )
//    {
//    RQCaps[0xC] = 1;
//    RQCaps[4] = 1;
//    }
//    if ( strstr(v3, "GL_IMG_texture_compression_pvrtc") )
//    {
//    v4 = 1;
//    RQCaps[5] = 1;
//    }
//    else
//    {
//    v4 = RQCaps[5];
//    }
//    if ( !((v4 || RQCaps[4] || RQCaps[3]) << 0x18) )
//    RQCaps[0xD] = 1;
//    if ( strstr(v3, "GL_OES_rgb8_rgba8") )
//    RQCaps[6] = 1;
//    if ( strstr(v3, "GL_EXT_texture_filter_anisotropic") )
//    RQCaps[7] = 1;
//    if ( strstr(v3, "GL_QCOM_alpha_test") )
//    RQCaps[0xB] = 1;
//    if ( strstr(v3, "GL_QCOM_binning_control") )
//    {
//    glHint(0x8FB0u, 0x8FB1u);
//    RQCaps[0xA] = 1;
//    }
//    if ( (unsigned int)OS_SystemChip() <= OSDC_A4 )
//    {
//    RQCaps[0xE] = 1;
//    RQCaps[8] = 1;
//    }
//    if ( RQCaps[4] && strstr((const char *)v2, (const char *)&dword_1CC4B4) )
//    RQCaps[0xE] = 1;
//    if ( RQCaps[5] && strstr((const char *)v2, (const char *)&dword_1CC4C0) )
//    RQCaps[0xE] = 1;
//    v5 = 0x80;
//    params[0] = 0x80;
//    RQCaps[9] = 0;
//    glGetIntegerv(0x8DFBu, params);
//    if ( (params[0] - 0x20) / 3 < 0x80 )
//    v5 = (params[0] - 0x20) / 3;
//    RQMaxBones = v5;
//    if ( !RQCaps[0] || (RQCaps[0xD] || RQCaps[5]) << 0x18 )
//    {
//    v6 = 0xC1200000;
//    v7 = 0xBF800000;
//    }
//    else
//    {
//    v6 = 0xBE200000;
//    v7 = 0xBC800000;
//    }
//    glPolygonOffset(*(GLfloat *)&v6, *(GLfloat *)&v7);
//    ES2InitTextures();
//}
void CRQ_Commands::rqTextureMipMode(int **a1)
{
#if !VER_x32
    // Native ARM64 packet: [RQTexture* 8][RQMipMode 4]. GL state is uint32_t.
    // The old override wrote 8 bytes to these 4-byte globals.
    char* packet=reinterpret_cast<char*>(*a1);
    void* rq=nullptr;std::memcpy(&rq,packet,sizeof(rq));
    *a1=reinterpret_cast<int*>(packet+12);
    if(!rq)return;
    GLuint textureId=0;std::memcpy(&textureId,static_cast<const char*>(rq)+0x30,4);
    auto* active=reinterpret_cast<uint32_t*>(g_libGTASA+0x852338);
    auto* bound=reinterpret_cast<uint32_t*>(g_libGTASA+0x85233c);
    if(*active!=5){glActiveTexture(GL_TEXTURE5);*active=5;}
    glBindTexture(GL_TEXTURE_2D,textureId);bound[5]=textureId;
    // Untagged/incomplete/single-level texture behavior stays unchanged.
    if(!AstcSamplerBridge::Restore(rq,"mipmode")){
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    }
#else
    // reversed by viski
    char *viski = reinterpret_cast<char *>(*a1);
    uint64_t viski1 = *(uint64_t *)viski;
#if VER_x32
    *a1 = reinterpret_cast<int *>(viski);
#else
    *a1 = reinterpret_cast<int *>(viski + 0xC);
#endif

    GLuint textureId = *(uint32_t *)(viski1 + (VER_x32 ? 0x28 : 0x30));

    if ( *(uintptr_t *)(g_libGTASA + (VER_x32 ? 0x67A274 : 0x852338)) != 5 )
    {
        glActiveTexture(0x84C5u);
        *(uintptr_t *)(g_libGTASA + (VER_x32 ? 0x67A274 : 0x852338)) = 5;
    }
    glBindTexture(0xDE1u, textureId);
    *(uintptr_t *)(g_libGTASA + (VER_x32 ? 0x67A28C : 0x852350)) = textureId;
    glTexParameteri(0xDE1u, 0x2801u, 0x2601);
    glTexParameteri(0xDE1u, 0x2800u, 0x2601);
#endif
}
void CRQ_Commands::rqVertexBufferSelect(uintptr_t **qData)
{
    if (!qData || !*qData)
    {
        glBindBuffer(0x8892, 0);
        return;
    }

    unsigned int buffer = *(*qData)++;

    if (!buffer)
    {
        glBindBuffer(0x8892, 0);
        return;
    }

    glBindBuffer(0x8892, buffer + 8);

    ES2VertexBuffer::curCPUBuffer = nullptr;
}
void CRQ_Commands::rqDrawNonIndexed(char **qData)
{
    const unsigned count = qData && *qData ? reinterpret_cast<const uint32_t*>(*qData)[2] : 0;
    const bool skyMarker = SkyEngine::IsMarker(count);
    const bool graphicsMarker = NextGenGraphics::IsPostProcessMarker(count);
    ApplyLiveUniforms();
    originalDrawNonIndexed(qData);
    if (skyMarker) SkyEngine::Execute();
    else if (graphicsMarker) NextGenGraphics::ExecutePostProcess();
}

void CRQ_Commands::InjectHooks() {
   // bool (&RQCaps)[16] = *(bool(*)[16])0xA9B0C8;

    CHook::Redirect("_Z27RQ_Command_rqTextureMipModeRPc", &CRQ_Commands::rqTextureMipMode);
    CHook::Redirect("_Z31RQ_Command_rqVertexBufferSelectRPc", &CRQ_Commands::rqVertexBufferSelect);
    CHook::InlineHook("_Z27RQ_Command_rqDrawNonIndexedRPc", &CRQ_Commands::rqDrawNonIndexed, &originalDrawNonIndexed);
    const bool installed=InstallLiveLinkImport();
    liveBridgeInstalled.store(installed,std::memory_order_release);
    __android_log_print(installed?ANDROID_LOG_INFO:ANDROID_LOG_WARN,"NEXTGEN_GRAPHICS",
        installed?"Live shader import installed":"Live shader import unavailable; using startup defaults");
}
