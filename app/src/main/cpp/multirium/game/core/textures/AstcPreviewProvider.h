#pragma once
// Diagnostic texture provider. No private engine layouts or raw engine pointers
// beyond the existing, verified RenderWare API. ASTC hardware decoding occurs
// on a separate EGL context and is uploaded through native RW on the
// startup thread, then the explicitly designated game thread.
#include "AstcCatalog.h"
#include "AstcBudgetPolicy.h"
#include "TextureThreadGate.h"
#include "game/fakerw/RenderWare.h"
#include "main.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <condition_variable>
#include <thread>
#include <mutex>
#include <future>
#include <cstring>
#include <memory>
#include <set>
#include <atomic>
#include <fstream>
#include <sstream>
namespace AstcPreview {
inline std::atomic<bool> detailedGpuLog{false}; // configured before the first ASTC request
inline bool HasExtension(const char* list,const char* name){
 if(!list||!name||!*name)return false;
 const size_t n=std::strlen(name);
 for(const char* p=list;(p=std::strstr(p,name));p+=n)
  if((p==list||p[-1]==' ')&&(p[n]==' '||p[n]=='\0'))return true;
 return false;
}
inline bool AstcAdvertised(){
 auto ext=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
 auto ver=reinterpret_cast<const char*>(glGetString(GL_VERSION));
 return HasExtension(ext,"GL_KHR_texture_compression_astc_ldr")||HasExtension(ext,"GL_KHR_texture_compression_astc_hdr")||HasExtension(ext,"GL_OES_texture_compression_astc")||(ver&&std::strstr(ver,"OpenGL ES 3.2"));
}
inline void LogGpu(const char* mode){
 auto str=[](GLenum e){auto p=glGetString(e);return p?reinterpret_cast<const char*>(p):"unavailable";};
 Log("[ASTCARC][CAPS] %s vendor=%.70s renderer=%.100s",mode,str(GL_VENDOR),str(GL_RENDERER));
 Log("[ASTCARC][CAPS] %s driver=%.150s ASTC=%d",mode,str(GL_VERSION),int(AstcAdvertised()));
}
class GLDecoder {
    EGLDisplay display=EGL_NO_DISPLAY;
    EGLContext context=EGL_NO_CONTEXT;
    EGLSurface surface=EGL_NO_SURFACE;
    GLuint program=0, vao=0;
    GLint maxSize=0;
    static GLuint Shader(GLenum type,const char* text) {
        GLuint s=glCreateShader(type);if(!s)return 0;glShaderSource(s,1,&text,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(s);return 0;}return s;
    }
public:
    bool Init(){
        display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if(display==EGL_NO_DISPLAY||!eglInitialize(display,nullptr,nullptr)||!eglBindAPI(EGL_OPENGL_ES_API))return false;
        EGLConfig config{};EGLint count=0;
        const EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,0x40 /* ES3 bit */,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
        if(!eglChooseConfig(display,attrs,&config,1,&count)||count!=1)return false;
        const EGLint ca[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE},sa[]={EGL_WIDTH,1,EGL_HEIGHT,1,EGL_NONE};
        context=eglCreateContext(display,config,EGL_NO_CONTEXT,ca);if(context==EGL_NO_CONTEXT)return false;
        surface=eglCreatePbufferSurface(display,config,sa);if(surface==EGL_NO_SURFACE||!eglMakeCurrent(display,surface,surface,context))return false;
        LogGpu("RGBA decoder");
        const char* vs="#version 300 es\nvoid main(){vec2 p=gl_VertexID==0?vec2(-1.,-1.):gl_VertexID==1?vec2(3.,-1.):vec2(-1.,3.);gl_Position=vec4(p,0.,1.);}";
        const char* fs="#version 300 es\nprecision highp float;uniform highp sampler2D src;out vec4 color;void main(){color=texelFetch(src,ivec2(gl_FragCoord.xy),0);}";
        auto v=Shader(GL_VERTEX_SHADER,vs),f=Shader(GL_FRAGMENT_SHADER,fs);
        if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);return false;}
        program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)return false;
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);glDisable(GL_DITHER);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glPixelStorei(GL_PACK_ALIGNMENT,1);
        return vao&&maxSize>0&&glGetError()==GL_NO_ERROR;
    }
    ~GLDecoder(){
        if(display==EGL_NO_DISPLAY)return;
        if(eglGetCurrentContext()==context && context!=EGL_NO_CONTEXT){if(vao)glDeleteVertexArrays(1,&vao);if(program)glDeleteProgram(program);eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);}
        if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
        if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
        // Do not eglTerminate the display shared by the game's renderer.
        eglReleaseThread();
    }
    std::vector<unsigned char> Decode(const AstcArchive::Located& loc,unsigned level){
        const auto& e=loc.entry;const int w=std::max(1u,unsigned(e.width)>>level),h=std::max(1u,unsigned(e.height)>>level);
        if(w>maxSize||h>maxSize||w>4096||h>4096||uint64_t(w)*h*4>64ull*1024*1024)return {};
        std::vector<unsigned char> blocks;if(!AstcArchive::ReadSlice(loc,level,0,blocks))return {};
        GLenum format=e.blockX==8?0x93B7:e.blockX==10?0x93BB:0x93BD;
        GLuint tex[2]{},fb=0;glGenTextures(2,tex);glGenFramebuffers(1,&fb);
        auto cleanup=[&](){glBindFramebuffer(GL_FRAMEBUFFER,0);glDeleteFramebuffers(1,&fb);glDeleteTextures(2,tex);};
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tex[0]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
        glCompressedTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,static_cast<GLsizei>(blocks.size()),blocks.data());
        if(glGetError()!=GL_NO_ERROR){cleanup();return {};}
        glBindTexture(GL_TEXTURE_2D,tex[1]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER,fb);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex[1],0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE||glGetError()!=GL_NO_ERROR){cleanup();return {};}
        glBindTexture(GL_TEXTURE_2D,tex[0]);glUseProgram(program);glUniform1i(glGetUniformLocation(program,"src"),0);glViewport(0,0,w,h);glDrawArrays(GL_TRIANGLES,0,3);
        std::vector<unsigned char> rgba(size_t(w)*h*4);glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        bool ok=glGetError()==GL_NO_ERROR;cleanup();return ok?std::move(rgba):std::vector<unsigned char>{};
    }
};
class Worker {
    using Bytes=std::vector<unsigned char>;
    struct Job {AstcArchive::Located loc;unsigned level{};std::promise<Bytes> result;};
    std::mutex mutex;std::condition_variable cv;std::unique_ptr<Job> job;bool stop=false;
    std::thread thread;
    void Loop(){
        GLDecoder decoder;const bool ready=decoder.Init();
        for(;;){std::unique_ptr<Job> j;{std::unique_lock<std::mutex> l(mutex);cv.wait(l,[&]{return stop||job;});if(stop&&!job)break;j=std::move(job);}
            try{j->result.set_value(ready?decoder.Decode(j->loc,j->level):Bytes{});}catch(...){j->result.set_value({});}}
    }
public:
    Worker():thread([this]{Loop();}){}
    ~Worker(){{std::lock_guard<std::mutex> l(mutex);stop=true;}cv.notify_one();if(thread.joinable())thread.join();}
    Bytes Decode(const AstcArchive::Located& loc,unsigned level){auto j=std::make_unique<Job>();j->loc=loc;j->level=level;auto f=j->result.get_future();{std::lock_guard<std::mutex> l(mutex);if(job||stop)return {};job=std::move(j);}cv.notify_one();return f.get();}
};
} // namespace AstcPreview
#include "AstcNativeUpload.h"
namespace AstcPreview {
inline std::vector<unsigned char> DecodeGpuFallback(const AstcArchive::Located& loc,unsigned level){
    // Separate worker: the queue can execute synchronously while Provider holds its mutex.
    static Worker worker;return worker.Decode(loc,level);
}
// Owned references are deliberately retained: borrowed GetTexture pointers
// may outlive individual calls. No unsafe eviction of borrowed RW pointers.
class Provider {
    std::unique_ptr<Worker> worker;
    std::mutex mutex;
    TextureThreadGate owner;
    std::set<std::string> wrongThread;
    std::unordered_map<std::string,RwTexture*> textures;
    std::set<std::string> failures;
    uint64_t bytes=0, radarBytes=0, compressedBytes=0, compressedRadarBytes=0, skyBytes=0, compressedSkyBytes=0;
    uint64_t nativeCap=AstcNativePlan::General;
    uint64_t lodBytes=0,otherBytes=0;
    AstcBudget::Pools rgbaPools;
    std::unique_ptr<AstcArchive::ArchiveReadAhead> readAhead;
    unsigned lowQuality=0;
    bool verbose=false;
    static uint64_t MemoryKiB(const char* key){
        std::ifstream f("/proc/meminfo");std::string line;
        while(std::getline(f,line)){if(line.rfind(key,0)==0){std::istringstream input(line.substr(std::strlen(key)));uint64_t kb=0;input>>kb;return kb;}}
        return 0;
    }
    void Report(const char* mode,const AstcArchive::Entry& e,unsigned w,unsigned h,unsigned mip,unsigned levels,uint64_t used,uint64_t cap,const char* reason){
        if(verbose||textures.size()<=12||textures.size()%100==0||(mip&&textures.size()%16==0))
            Log("[ASTCARC][QUALITY] %s %.32s src=%ux%u actual=%ux%u sourceMip=%u levels=%u reason=%s used=%llu/%lluKiB",mode,e.name.c_str(),e.width,e.height,w,h,mip,levels,reason,(unsigned long long)(used/1024),(unsigned long long)(cap/1024));
    }
    void Stats(){if(textures.size()%100!=0)return;Log("[ASTCARC][STATS] retained=%zu reduced=%u nativeKiB=%llu rgbaWorldKiB=%llu rgbaLodKiB=%llu rgbaOtherKiB=%llu readAhead=%u/%u",textures.size(),lowQuality,(unsigned long long)((compressedBytes+compressedRadarBytes+compressedSkyBytes)/1024),(unsigned long long)(bytes/1024),(unsigned long long)(lodBytes/1024),(unsigned long long)(otherBytes/1024),readAhead?readAhead->Accepted():0,readAhead?readAhead->Issued():0);}
public:
    void Start(bool detailed=false){
        std::lock_guard<std::mutex> lock(mutex);
        owner.BindCurrent();verbose=detailed;detailedGpuLog=detailed;
        const auto total=MemoryKiB("MemTotal:")*1024,available=MemoryKiB("MemAvailable:")*1024;
        nativeCap=AstcNativePlan::GeneralForMemory(total,available);
        rgbaPools=AstcBudget::ForMemory(total,available);
        try{readAhead=std::make_unique<AstcArchive::ArchiveReadAhead>();}catch(...){Log("[ASTCARC][PREFETCH] worker unavailable");}
        Log("[ASTCARC][BUDGET] RGBA shared=%lluMiB LODcap=%lluMiB otherReserve=%lluMiB radar=36MiB sky=14MiB",(unsigned long long)(rgbaPools.total/AstcBudget::MiB),(unsigned long long)(rgbaPools.lodLimit/AstcBudget::MiB),(unsigned long long)(rgbaPools.otherReserve/AstcBudget::MiB));
        Log("[ASTCARC][BUDGET] RAM=%lluMiB available=%lluMiB nativeGeneral=%lluMiB RGBA split pools verbose=%d",(unsigned long long)(total/AstcBudget::MiB),(unsigned long long)(available/AstcBudget::MiB),(unsigned long long)(nativeCap/AstcBudget::MiB),int(verbose));
        Log("[ASTCARC][THREAD] bound RW startup thread");
    }
    void AdoptGameThread(){
        std::lock_guard<std::mutex> lock(mutex);
        const bool changed=owner.BindCurrent();
        wrongThread.clear();
        Log("[ASTCARC][THREAD] game thread %s; retained textures=%zu RGBA=%llu KiB",changed?"adopted":"already owner",textures.size(),(unsigned long long)(bytes/1024));
    }
    RwTexture* Lookup(const AstcArchive::Catalog& catalog,const char* name){
        if(!name||!*name||catalog.textures.empty())return nullptr;
        const auto key=AstcArchive::Key(name);
        const auto* loc=catalog.Find(key);if(!loc)return nullptr;
        std::lock_guard<std::mutex> lock(mutex);
        // Do not call RW from arbitrary worker threads. A previous wrong-thread
        // request is retryable after the explicit startup -> game handoff.
        if(!owner.IsCurrent()){
            if(wrongThread.size()<32&&wrongThread.insert(key).second)
                Log("[ASTCARC][THREAD] deferred catalog hit %s on non-owner thread",key.c_str());
            return nullptr;
        }
        auto it=textures.find(key);if(it!=textures.end())return it->second;
        if(failures.count(key))return nullptr;
        if(readAhead){try{readAhead->Hint(*loc);}catch(...){/* hint is optional */}}
        auto& e=loc->entry;const bool radar=AstcBudget::IsRadar(loc->path),sky=AstcBudget::IsSky(e,loc->path);
        const char* rgbaReason="native_disabled";
        if(AstcNative::enabled.load()){
            auto& compressedUsed=sky?compressedSkyBytes:radar?compressedRadarBytes:compressedBytes;
            const auto native=AstcNativePlan::Select(e,loc->path,compressedUsed,nativeCap);
            rgbaReason=native.fits?"native_create_failed":"native_budget_or_format";
            if(native.fits){try{if(auto* texture=AstcNative::Create(*loc,native)){
                textures.emplace(key,texture);compressedUsed+=native.bytes;
                if(native.first)++lowQuality;
                Stats();
                Report("NATIVE_QUEUED",e,native.width,native.height,native.first,native.levels,compressedUsed,sky?AstcNativePlan::Sky:radar?AstcNativePlan::Radar:nativeCap,native.first?"compressed_budget_or_size":"original");
                if(textures.size()<=10||textures.size()%100==0||radar||sky)Log("[ASTCARC][NATIVE] queued %s %ux%u sourceMip=%u levels=%u compressed=%llu KiB",key.c_str(),native.width,native.height,native.first,native.levels,(unsigned long long)((compressedBytes+compressedRadarBytes+compressedSkyBytes)/1024));
                return texture;
            }}catch(...){Log("[ASTCARC][NATIVE] allocation/read failed for %s; RGBA fallback",key.c_str());}}
        }
        auto& used=sky?skyBytes:radar?radarBytes:AstcBudget::IsLod(loc->path)?lodBytes:AstcBudget::IsWorld(loc->path)?bytes:otherBytes;
        const auto rgbaCap=AstcBudget::PoolCap(e,loc->path,rgbaPools,bytes,lodBytes,otherBytes);
        const auto choice=AstcBudget::SelectRetained(e,loc->path,used,rgbaCap,rgbaPools);
        const auto need=choice.bytes;const int w=choice.width,h=choice.height;
        auto fail=[&](const char* reason)->RwTexture*{if(failures.insert(key).second)Log("[ASTCARC][RW] %s: %s",key.c_str(),reason);return nullptr;};
        if(!choice.fits)return fail(sky?"sky RGBA reserve exhausted":radar?"radar RGBA reserve exhausted":"general RGBA budget exhausted");
        if(e.name.size()>=sizeof(RwTexture::name))return fail("name exceeds RW limit");
        try{if(!worker)worker=std::make_unique<Worker>();auto rgba=worker->Decode(*loc,choice.level);if(rgba.size()!=need)return fail("GLES ASTC decode unavailable/failed");
            auto* image=RwImageCreate(w,h,32);if(!image)return fail("RwImageCreate failed");
            if(!RwImageAllocatePixels(image)||!image->cpPixels||image->stride<w*4){RwImageDestroy(image);return fail("RwImage pixels failed");}
            for(int y=0;y<h;++y)std::memcpy(image->cpPixels+size_t(y)*image->stride,rgba.data()+size_t(y)*w*4,size_t(w)*4);
            auto* raster=RwRasterCreate(w,h,32,rwRASTERTYPETEXTURE|rwRASTERFORMAT8888);
            if(!raster||!RwRasterSetFromImage(raster,image)){if(raster)RwRasterDestroy(raster);RwImageDestroy(image);return fail("RwRaster upload failed");}
            RwImageDestroy(image);auto* texture=RwTextureCreate(raster);if(!texture){RwRasterDestroy(raster);return fail("RwTextureCreate failed");}
            RwTextureSetName(texture,e.name.c_str());RwTextureSetFilterMode(texture,rwFILTERLINEAR);RwTextureSetAddressing(texture,rwTEXTUREADDRESSWRAP);
            textures.emplace(key,texture);used+=need;
            if(choice.level)++lowQuality;
            Stats();
            Report("RGBA",e,w,h,choice.level,1,used,rgbaCap,choice.level?(sky?"sky_reserve":"RGBA_world_budget_policy"):rgbaReason);
            if(sky)Log("[SKY][ASTCARC] RGBA panorama %s %dx%d mip=%u reserve=%llu/%llu KiB",key.c_str(),w,h,choice.level,(unsigned long long)(skyBytes/1024),(unsigned long long)(AstcBudget::Sky/1024));
            if(radar)Log("[ASTCARC][RADAR] loaded %s %dx%d reserve=%llu/%llu KiB",key.c_str(),w,h,(unsigned long long)(radarBytes/1024),(unsigned long long)(AstcBudget::Radar/1024));
            if(textures.size()<=10||textures.size()%100==0||e.Animated()||key=="roadsignfont"||key=="platecharset"||key=="plateback1"||key=="plateback2"||key=="plateback3")Log("[ASTCARC][RW] loaded %s %dx%d mip=%u%s; count=%zu RGBA=%llu KiB",key.c_str(),w,h,choice.level,e.Animated()?" (frame0 only)":"",textures.size(),(unsigned long long)((bytes+radarBytes+lodBytes+otherBytes+skyBytes)/1024));
            return texture;
        }catch(...){return fail("allocation/decode exception");}
    }
};
}
