#include "PostProcess.h"
#include "GraphicsSettings.h"
#include "Atmosphere.h"
#include "game/core/Clock.h"
#include "game/core/game.h"
#include "game/fakerw/RenderWare.h"
#include "game/renderer/Weather.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

namespace NextGenGraphics {
namespace {
constexpr char tag[] = "NEXTGEN_GRAPHICS";
// Distinct from the existing sky marker (167). All vertices are degenerate.
constexpr unsigned markerCount = 169;
struct Frame { int mode; float daylight, twilight, weather, gradeStrength, aaStrength; };
std::array<Frame, 8> queue{};
unsigned head=0, size=0;
std::mutex queueMutex;
std::atomic<unsigned> pending{0};
std::atomic<int> overrideMode{-1};
constexpr char vertex[] = R"GLSL(#version 300 es
precision highp float;
out highp vec2 uv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";
constexpr char fragment[] = R"GLSL(#version 300 es
precision highp float;
in highp vec2 uv;
uniform highp sampler2D uScene;
uniform vec2 uTexel;
uniform vec3 uAtmosphere; // daylight, twilight, weather
uniform int uMode;
uniform vec2 uStrength;
out vec4 outColor;
float luma(vec3 c) { return dot(c, vec3(0.2126,0.7152,0.0722)); }
vec3 aa(vec3 c) {
    vec3 nw=texture(uScene,uv+uTexel*vec2(-1.0, 1.0)).rgb;
    vec3 ne=texture(uScene,uv+uTexel*vec2( 1.0, 1.0)).rgb;
    vec3 sw=texture(uScene,uv+uTexel*vec2(-1.0,-1.0)).rgb;
    vec3 se=texture(uScene,uv+uTexel*vec2( 1.0,-1.0)).rgb;
    float a=luma(nw),b=luma(ne),d=luma(sw),e=luma(se),m=luma(c);
    float lo=min(m,min(min(a,b),min(d,e))), hi=max(m,max(max(a,b),max(d,e)));
    // Leave low-contrast regions (especially the sky) alone.
    if (hi-lo < max(0.045,hi*0.125)) return c;
    vec2 dir=vec2(-((a+b)-(d+e)),(a+d)-(b+e));
    float reduce=max((a+b+d+e)*0.03125,0.0078125);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),-6.0,6.0)*uTexel;
    vec3 inner=0.5*(texture(uScene,uv-dir/6.0).rgb+texture(uScene,uv+dir/6.0).rgb);
    vec3 outer=inner*0.5+0.25*(texture(uScene,uv-dir*0.5).rgb+texture(uScene,uv+dir*0.5).rgb);
    float lum=luma(outer);
    return mix(c,(lum<lo || lum>hi)?inner:outer,0.80);
}
vec3 grade(vec3 c) {
    float day=uAtmosphere.x, dusk=uAtmosphere.y, wet=uAtmosphere.z;
    float y=luma(c);
    float sat=mix(0.96,1.055,day)*(1.0-0.10*wet);
    // Protect near-black and near-white pixels; avoid crushed blacks and clipped sky.
    float mid=4.0*y*(1.0-y);
    c=mix(vec3(y),c,1.0+(sat-1.0)*mid);
    c+=(c-0.5)*mid*mix(0.045,0.11,day);
    c*=1.0+vec3(0.04,0.009,-0.026)*dusk*mid*(1.0-wet*0.7);
    c*=1.0+vec3(-0.025,-0.004,0.033)*(1.0-day)*mid;
    return clamp(c,0.0,1.0);
}
void main() {
    vec4 center=texture(uScene,uv);
    vec3 c=center.rgb;
    if ((uMode & 2)!=0) c=mix(c,aa(c),uStrength.y);
    if ((uMode & 1)!=0) c=mix(c,grade(c),uStrength.x);
    outColor=vec4(c,center.a);
}
)GLSL";
struct Resources { GLuint texture=0, program=0, vao=0; GLint texel=-1, atmosphere=-1, mode=-1, strength=-1; int w=0,h=0; } r;
EGLContext context=EGL_NO_CONTEXT;
bool failed=false, logged=false, skippedMsaa=false;
GLint maxTexture=0;
void release() {
    if (r.texture) glDeleteTextures(1,&r.texture);
    if (r.program) glDeleteProgram(r.program);
    if (r.vao) glDeleteVertexArrays(1,&r.vao);
    r={};
}
GLuint compile(GLenum type,const char* source) {
    GLuint s=glCreateShader(type); if (!s) return 0;
    glShaderSource(s,1,&source,nullptr); glCompileShader(s);
    GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if (!ok) { char message[1024]{}; glGetShaderInfoLog(s,sizeof(message),nullptr,message);
        __android_log_print(ANDROID_LOG_ERROR,tag,"GLSL: %s",message); glDeleteShader(s); return 0; }
    return s;
}
GLuint link() {
    GLuint v=compile(GL_VERTEX_SHADER,vertex), f=compile(GL_FRAGMENT_SHADER,fragment);
    if (!v || !f) { if(v) glDeleteShader(v); if(f) glDeleteShader(f); return 0; }
    GLuint p=glCreateProgram();
    if(p) { glAttachShader(p,v); glAttachShader(p,f); glLinkProgram(p); }
    glDeleteShader(v); glDeleteShader(f);
    if (!p) return 0;
    GLint ok=0; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if (!ok) { char message[1024]{}; glGetProgramInfoLog(p,sizeof(message),nullptr,message);
        __android_log_print(ANDROID_LOG_ERROR,tag,"Link: %s",message); glDeleteProgram(p); return 0; }
    return p;
}
struct State {
    GLint program=0, vao=0, active=0, tex=0, sampler=0, unpack=0, read=0, draw=0, readSelector=0;
    GLboolean color[4]{};
    static constexpr GLenum caps[]={GL_BLEND,GL_DEPTH_TEST,GL_STENCIL_TEST,GL_SCISSOR_TEST,GL_CULL_FACE,GL_RASTERIZER_DISCARD,GL_SAMPLE_ALPHA_TO_COVERAGE,GL_SAMPLE_COVERAGE};
    GLboolean enabled[sizeof(caps)/sizeof(caps[0])]{};
    State() {
        glGetIntegerv(GL_CURRENT_PROGRAM,&program); glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active); glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex); glGetIntegerv(GL_SAMPLER_BINDING,&sampler);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read); glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
        glGetBooleanv(GL_COLOR_WRITEMASK,color);
        for (unsigned i=0;i<sizeof(caps)/sizeof(caps[0]);++i) enabled[i]=glIsEnabled(caps[i]);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,draw); glGetIntegerv(GL_READ_BUFFER,&readSelector);
    }
    ~State() {
        glReadBuffer(readSelector); glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
        glUseProgram(program); glBindVertexArray(vao);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,tex); glBindSampler(0,sampler);
        glActiveTexture(active); glBindBuffer(GL_PIXEL_UNPACK_BUFFER,unpack);
        glColorMask(color[0],color[1],color[2],color[3]);
        for (unsigned i=0;i<sizeof(caps)/sizeof(caps[0]);++i) { if(enabled[i]) glEnable(caps[i]); else glDisable(caps[i]); }
    }
};
float unit(float x) { return std::isfinite(x)?std::clamp(x,0.0f,1.0f):0.0f; }
void disable(const char* message,GLenum error=GL_NO_ERROR) {
    failed=true;
    __android_log_print(ANDROID_LOG_WARN,tag,"Postprocess disabled for this context: %s (0x%x)",message,error);
    release();
}
}
void SetPostProcessMode(int mode) { if(mode>=-1 && mode<=3) overrideMode.store(mode,std::memory_order_relaxed); }
void PostProcessBeforeHud() {
    const auto& s=Settings();
    int mode=overrideMode.load(std::memory_order_relaxed);
    if(mode<0) mode=s.enabled && s.profile!=GraphicsProfile::Original && s.postProcess ? (int(s.colorGrading)| (int(s.fxaa)<<1)):0;
    if(!mode || !RwIm2DRenderPrimitive || !RwIm2DGetNearScreenZ) return;
    // Read game-time/weather on the producer thread only.
    const auto at=AtmosphereAt(CClock::GetMinutesToday(),CWeather::Rain,CWeather::Foggyness);
    const float daylight=at.daylight, twilight=at.twilight, weather=at.wet;
    const bool outdoor=CGame::CanSeeOutSideFromCurrArea() && CWeather::UnderWaterness<1 && CWeather::InTunnelness<0.5f;
    Frame f{mode,outdoor?daylight:0.55f,outdoor?twilight:0.0f,outdoor?weather:0.0f,
        s.gradeStrength>0?s.gradeStrength/100.0f:1.0f, s.fxaaStrength>0?s.fxaaStrength/100.0f:1.0f};
    { std::lock_guard<std::mutex> lock(queueMutex); if(size==queue.size()) return;
      queue[(head+size)%queue.size()]=f; ++size; pending.fetch_add(1); }
    RwIm2DVertex marker[markerCount]{};
    for(auto& v:marker) { RwIm2DVertexSetScreenZ(&v,RwIm2DGetNearScreenZ()); RwIm2DVertexSetRecipCameraZ(&v,1.0f); }
    if(!RwIm2DRenderPrimitive(rwPRIMTYPETRISTRIP,marker,markerCount)) {
        std::lock_guard<std::mutex> lock(queueMutex); if(size) { --size; pending.fetch_sub(1); }
    }
}
bool IsPostProcessMarker(unsigned count) { return count==markerCount && pending.load()!=0; }
void ExecutePostProcess() {
    Frame f{};
    { std::lock_guard<std::mutex> lock(queueMutex); if(!size) return;
      f=queue[head]; head=(head+1)%queue.size(); --size; pending.fetch_sub(1); }
    if(overrideMode.load(std::memory_order_relaxed)==0) return;
    EGLContext current=eglGetCurrentContext(); if(current==EGL_NO_CONTEXT) return;
    if(current!=context) { context=current; r={}; failed=false; logged=false; skippedMsaa=false;
        const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if(!version || std::strncmp(version,"OpenGL ES 3.",12)!=0) { failed=true; __android_log_print(ANDROID_LOG_WARN,tag,"Postprocess requires GLES3"); return; }
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxTexture);
    }
    if(failed) return;
    GLint viewport[4]{}, samples=0, drawBuffer=0, otherDrawBuffer=0; GLboolean feedback=GL_FALSE;
    glGetIntegerv(GL_VIEWPORT,viewport); glGetIntegerv(GL_SAMPLES,&samples);
    glGetIntegerv(GL_DRAW_BUFFER0,&drawBuffer); glGetIntegerv(GL_DRAW_BUFFER1,&otherDrawBuffer);
    glGetBooleanv(GL_TRANSFORM_FEEDBACK_ACTIVE,&feedback);
    const int w=viewport[2],h=viewport[3];
    if(w<=0||h<=0||viewport[0]<0||viewport[1]<0||w>maxTexture||h>maxTexture||feedback||drawBuffer==GL_NONE||otherDrawBuffer!=GL_NONE) return;
    // CopyTexSubImage is not valid for multisampled non-default targets. Do not disturb engine resolve.
    if(samples>0) { if(!skippedMsaa) { skippedMsaa=true; __android_log_print(ANDROID_LOG_WARN,tag,"Postprocess skipped: multisampled target (%d)",samples); } return; }
    for(int i=0;i<8 && glGetError()!=GL_NO_ERROR;++i) {} // isolate pre-existing errors
    State old;
    glReadBuffer(drawBuffer);
    if(glCheckFramebufferStatus(GL_READ_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) { disable("incomplete scene target"); return; }
    if(!r.program || !glIsProgram(r.program) || !r.vao || !glIsVertexArray(r.vao)) {
        // Stale objects may indicate a recreated context with a reused EGL handle.
        r={}; r.program=link(); glGenVertexArrays(1,&r.vao);
        if(!r.program || !r.vao) { disable("shader/VAO creation"); return; }
        glBindVertexArray(r.vao); glUseProgram(r.program); glUniform1i(glGetUniformLocation(r.program,"uScene"),0);
        r.texel=glGetUniformLocation(r.program,"uTexel"); r.atmosphere=glGetUniformLocation(r.program,"uAtmosphere"); r.mode=glGetUniformLocation(r.program,"uMode"); r.strength=glGetUniformLocation(r.program,"uStrength");
    }
    glActiveTexture(GL_TEXTURE0); glBindSampler(0,0);
    if(!r.texture||!glIsTexture(r.texture)||r.w!=w||r.h!=h) {
        if(r.texture && glIsTexture(r.texture)) glDeleteTextures(1,&r.texture);
        glGenTextures(1,&r.texture); glBindTexture(GL_TEXTURE_2D,r.texture);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        r.w=w; r.h=h;
        if(GLenum e=glGetError(); e!=GL_NO_ERROR) { disable("scene texture allocation",e); return; }
    }
    glBindTexture(GL_TEXTURE_2D,r.texture);
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],w,h);
    if(GLenum e=glGetError(); e!=GL_NO_ERROR) { disable("scene capture",e); return; }
    for(auto cap:State::caps) glDisable(cap);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glUseProgram(r.program); glBindVertexArray(r.vao);
    glUniform2f(r.texel,1.0f/w,1.0f/h); glUniform3f(r.atmosphere,f.daylight,f.twilight,f.weather); glUniform1i(r.mode,f.mode); glUniform2f(r.strength,f.gradeStrength,f.aaStrength);
    glDrawArrays(GL_TRIANGLES,0,3);
    if(GLenum e=glGetError(); e!=GL_NO_ERROR) { disable("composite",e); return; }
    if(!logged) { logged=true; __android_log_print(ANDROID_LOG_INFO,tag,"NextGen grade/FXAA active %dx%d mode=%d",w,h,f.mode); }
}
}
