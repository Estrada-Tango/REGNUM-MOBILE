#include "SkyEngine.h"
#include "game/graphics/nextgen/GraphicsSettings.h"
#include "game/graphics/nextgen/Celestial.h"
#include "game/core/Camera.h"
#include "game/core/Clock.h"
#include "game/core/game.h"
#include "game/fakerw/RenderWare.h"
#include "game/renderer/Weather.h"
#include "game/renderer/TimeCycle.h"
#include "game/core/textures/TextureDatabaseRuntime.h"
#include "game/core/textures/SkyCacheBridge.h"
#include "main.h"
#include "vendor/armhook/patch.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace SkyEngine {
namespace {
constexpr char kTag[] = "MULTIRIUM_SKYBOX";
constexpr unsigned kMarkerVertices = 167;
constexpr int kSlices = 64, kStacks = 32;
constexpr int kVertices = (kSlices + 1) * (kStacks + 1);
constexpr int kIndices = kSlices * kStacks * 6;
constexpr float kPi = 3.14159265358979323846f;

struct Vec { float x, y, z; };
struct Selection { int first, second; float blend; };
struct CacheTexture { const void* rq = nullptr; unsigned width = 0, height = 0; };
struct Snapshot {
    Selection selection{};
    CacheTexture sky[2]{};
    int selected = 0;
    Vec clipX, clipY, clipW;
    Vec forward;
    float window[2], offset[2];
    float fog, rain, clouds;
    float horizon[3], timeMinutes;
    unsigned hour, minute;
    NextGenGraphics::Celestial celestial{};
    NextGenGraphics::WaterFrame water{};
};
std::array<Snapshot, 8> queue{};
unsigned head = 0, size = 0;
std::mutex queueMutex;
std::atomic<unsigned> pending{0};
EGLContext context = EGL_NO_CONTEXT;
GLuint program = 0, vbo = 0, ibo = 0;
bool initializationFailed = false;
int lastPrimary = -1, lastSecondary = -1;
float weatherRain = 0.0f, weatherClouds = 0.0f, weatherFog = 0.0f;
std::chrono::steady_clock::time_point weatherTick{};
GLint uClipX = -1, uClipY = -1, uClipW = -1;
GLint uFog = -1, uRain = -1, uClouds = -1, uTexture = -1, uTextureNext = -1;
GLint uBlend = -1, uHorizon = -1, uManual = -1;
GLint uTexel0 = -1, uTexel1 = -1, uQuality = -1;
std::atomic<int> lastError{-1};
std::atomic<bool> newMoonReady{false};
GLint uCelestial=-1, uSunDir=-1;
// 0 = game clock; 1..7 = fixed panorama, without weather grading.
std::atomic<int> manualSky{-1};
// 0=raw, 1=gentle texture-space filter, 2=procedural gradient (diagnostic).
std::atomic<int> qualityMode{-1};
std::atomic<bool> skyDither{false};
int lastQuality = -1, lastDither = -1;

bool isGles3() {
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    return version && std::strncmp(version, "OpenGL ES 3.", 12) == 0;
}

// Report the actual EGL surface independently of the current draw framebuffer.
// Never recreate the EGL context/surface or change the engine's configuration.
void logSurfaceFormat() {
    const EGLDisplay display = eglGetCurrentDisplay();
    const EGLSurface surface = eglGetCurrentSurface(EGL_DRAW);
    if (display == EGL_NO_DISPLAY || surface == EGL_NO_SURFACE) return;
    EGLint id=0, w=0, h=0;
    if (!eglQuerySurface(display, surface, EGL_CONFIG_ID, &id)) return;
    eglQuerySurface(display, surface, EGL_WIDTH, &w);
    eglQuerySurface(display, surface, EGL_HEIGHT, &h);
    EGLConfig config{}; EGLint count=0;
    const EGLint attrs[] = {EGL_CONFIG_ID, id, EGL_NONE};
    if (!eglChooseConfig(display, attrs, &config, 1, &count) || count != 1) return;
    EGLint r=0,g=0,b=0,a=0;
    eglGetConfigAttrib(display, config, EGL_RED_SIZE, &r);
    eglGetConfigAttrib(display, config, EGL_GREEN_SIZE, &g);
    eglGetConfigAttrib(display, config, EGL_BLUE_SIZE, &b);
    eglGetConfigAttrib(display, config, EGL_ALPHA_SIZE, &a);
    __android_log_print(ANDROID_LOG_INFO,kTag,"V6 EGL surface config=%d RGBA=%d/%d/%d/%d size=%dx%d",id,r,g,b,a,w,h);
}
bool readyLogged = false;
bool inheritedErrorLogged = false;
std::atomic<unsigned> queuedFrames{0}, executedFrames{0};

void fallback(int code, const char* why) {
    newMoonReady.store(false,std::memory_order_release);
    if (code != lastError.exchange(code)) {
        __android_log_print(ANDROID_LOG_WARN, kTag, "GTA sky fallback: %s", why);
    }
}

struct AttribState {
    GLint enabled, size, type, normalized, stride, buffer;
    void* pointer;
    explicit AttribState(GLuint index) {
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_SIZE, &size);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &normalized);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &stride);
        glGetVertexAttribiv(index, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &buffer);
        glGetVertexAttribPointerv(index, GL_VERTEX_ATTRIB_ARRAY_POINTER, &pointer);
    }
    void restore(GLuint index) const {
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glVertexAttribPointer(index, size, type, normalized, stride, pointer);
        if (enabled) glEnableVertexAttribArray(index); else glDisableVertexAttribArray(index);
    }
};
struct GLState {
    GLint oldProgram, array, element, active, tex0, tex1, texActive, unpack, depthFunc;
    GLint framebuffer, viewport[4];
    GLboolean depth, depthMask, blend, cull, scissor, stencil, dither, colorMask[4];
    AttribState a0{0}, a1{1};
    // GLES3 sampler objects override texture-object min/mag/wrap parameters.
    // Isolate the sky from inherited material samplers, then restore them.
    using BindSamplerFn = void (*)(GLuint, GLuint);
    BindSamplerFn bindSampler = nullptr;
    GLint sampler0 = 0, sampler1 = 0;
    GLState() {
        glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array);
        glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &element);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
        glActiveTexture(GL_TEXTURE1); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
        glActiveTexture(active); glGetIntegerv(GL_TEXTURE_BINDING_2D, &texActive);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack);
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
        depth = glIsEnabled(GL_DEPTH_TEST); blend = glIsEnabled(GL_BLEND);
        cull = glIsEnabled(GL_CULL_FACE); scissor = glIsEnabled(GL_SCISSOR_TEST);
        stencil = glIsEnabled(GL_STENCIL_TEST); dither = glIsEnabled(GL_DITHER);
        if (isGles3()) {
            bindSampler = reinterpret_cast<BindSamplerFn>(eglGetProcAddress("glBindSampler"));
            if (bindSampler) {
                constexpr GLenum kSamplerBinding = 0x8919; // GL_SAMPLER_BINDING
                glActiveTexture(GL_TEXTURE0); glGetIntegerv(kSamplerBinding, &sampler0);
                glActiveTexture(GL_TEXTURE1); glGetIntegerv(kSamplerBinding, &sampler1);
                glActiveTexture(active);
                bindSampler(0, 0); bindSampler(1, 0);
            }
        }
    }
    ~GLState() {
        if (bindSampler) { bindSampler(0, sampler0); bindSampler(1, sampler1); }
        glUseProgram(oldProgram);
        a0.restore(0); a1.restore(1);
        glBindBuffer(GL_ARRAY_BUFFER, array); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, element);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, tex1);
        glActiveTexture(active);
        if (active != GL_TEXTURE0 && active != GL_TEXTURE1)
            glBindTexture(GL_TEXTURE_2D, texActive);
        glPixelStorei(GL_UNPACK_ALIGNMENT, unpack);
        glDepthFunc(depthFunc); glDepthMask(depthMask);
        glColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
        auto set = [](GLenum cap, GLboolean value) { if (value) glEnable(cap); else glDisable(cap); };
        set(GL_DEPTH_TEST, depth); set(GL_BLEND, blend);
        set(GL_CULL_FACE, cull); set(GL_SCISSOR_TEST, scissor);
        set(GL_STENCIL_TEST, stencil); set(GL_DITHER, dither);
    }
};

constexpr char vertexSource[] = R"GLSL(
attribute vec3 aDirection;
attribute vec2 aUV;
uniform vec3 uClipX, uClipY, uClipW;
// UVs belong to a fixed world-aligned sphere, not to the screen.
// Camera translation is intentionally absent; only the view basis changes.
varying highp vec2 vSkyUV;
varying mediump float vHeight;
varying highp vec3 vWorldDirection;
void main() {
    // These rows are derived from the actual engine world-to-screen projection.
    // No translation, extra yaw, camera-relative UV, or guessed horizontal sign.
    float w = dot(aDirection, uClipW);
    gl_Position = vec4(dot(aDirection, uClipX), dot(aDirection, uClipY),
                       0.999 * w, w);
    vSkyUV = aUV;
    vHeight = aDirection.z;
    vWorldDirection = aDirection;
}
)GLSL";
#if defined(MULTIRIUM_SKY_DIAGNOSTIC_MAGENTA)
constexpr char fragmentSource[] = R"GLSL(
precision mediump float;
void main() { gl_FragColor = vec4(1.0, 0.0, 1.0, 1.0); }
)GLSL";
#elif defined(MULTIRIUM_SKY_DIAGNOSTIC_SINGLE)
constexpr char fragmentSource[] = R"GLSL(
precision highp float;
uniform highp sampler2D uTexture;
varying highp vec2 vSkyUV;
void main() {
    gl_FragColor = texture2D(uTexture, vSkyUV);
}
)GLSL";
#else
constexpr char fragmentSource[] = R"GLSL(
precision highp float;
uniform highp sampler2D uTexture, uTextureNext;
uniform float uFog, uRain, uClouds, uBlend;
uniform float uManual, uQuality;
uniform highp vec2 uTexel0, uTexel1;
uniform vec3 uHorizon;
uniform highp vec4 uCelestial; // sun halo, moon visibility, phase, twilight
uniform highp vec3 uSunDir;
varying highp vec2 vSkyUV;
varying mediump float vHeight;
varying highp vec3 vWorldDirection;
// Small edge-aware filter in panorama texels, not screen pixels.
// Preserve the large cloud shapes and real edges; suppress residual speckle.
float similarity(vec3 a, vec3 b) {
    vec3 delta = abs(a-b);
    float d = max(max(delta.r, delta.g), delta.b);
    return 1.0 - smoothstep(0.025, 0.10, d);
}
vec3 sampleSky(highp sampler2D tex, highp vec2 uv, highp vec2 stepUV) {
    vec3 c = texture2D(tex, uv).rgb;
    if (uQuality < 0.5) return c;
    vec3 l = texture2D(tex, uv - vec2(stepUV.x, 0.0)).rgb;
    vec3 r = texture2D(tex, uv + vec2(stepUV.x, 0.0)).rgb;
    vec3 t = texture2D(tex, uv - vec2(0.0, stepUV.y)).rgb;
    vec3 b = texture2D(tex, uv + vec2(0.0, stepUV.y)).rgb;
    float wl = similarity(c,l), wr = similarity(c,r);
    float wt = similarity(c,t), wb = similarity(c,b);
    return (2.0*c + wl*l + wr*r + wt*t + wb*b) / (2.0+wl+wr+wt+wb);
}
// Direction interpolated from the existing world-aligned sphere geometry.
// Do not add another solar disc: some of the supplied panoramas already show it.
float crater(vec2 p, vec2 c, float radius) {
    float d=length(p-c)/radius;
    return -0.13*(1.0-smoothstep(0.58,0.96,d))+0.075*(smoothstep(0.70,0.93,d)-smoothstep(0.97,1.12,d));
}
vec3 celestial(vec3 sky) {
    if(uCelestial.x<=0.0 && uCelestial.y<=0.0)return sky;
    vec3 dir=normalize(vWorldDirection);
    if(uCelestial.x>0.0 && uSunDir.z>0.0) {
        float dp=clamp(dot(dir,normalize(uSunDir)),0.0,1.0);
        float glow=(0.18*pow(dp,90.0)+0.12*pow(dp,680.0))*uCelestial.x;
        vec3 warm=mix(vec3(1.0,0.95,0.82),vec3(1.0,0.65,0.30),uCelestial.w);
        sky+=(1.0-sky)*warm*glow;
    }
    if(uCelestial.y>0.0) {
        // The same fixed world direction as the original moon, not camera yaw.
        vec3 moonDir=vec3(0.0,-0.8762159,0.4819187);
        float front=dot(dir,moonDir);
        if(front>0.975) {
            vec2 p=vec2(dir.x,dot(dir,vec3(0.0,0.4819187,0.8762159)))/0.046;
            float r=length(p);
            float halo=0.14*exp(-r*r*0.55)+0.045*exp(-r*r*0.09);
            sky+=(1.0-sky)*vec3(0.57,0.72,1.0)*halo*uCelestial.y*(0.5-0.5*cos(uCelestial.z*6.28318530718));
            if(r<1.015) {
                float z=sqrt(max(0.0,1.0-dot(p,p)));
                float phase=uCelestial.z*6.28318530718;
                vec3 light=vec3(sin(phase),0.0,-cos(phase));
                float lit=smoothstep(-0.045,0.055,dot(vec3(p,z),light));
                float surface=0.92;
                surface+=crater(p,vec2(-0.35,0.22),0.25)+crater(p,vec2(0.29,-0.30),0.20);
                surface+=crater(p,vec2(0.40,0.37),0.13)+crater(p,vec2(-0.16,-0.55),0.10);
                surface-=0.16*exp(-dot(p-vec2(-0.28,-0.12),p-vec2(-0.28,-0.12))*7.0);
                surface-=0.09*exp(-dot(p-vec2(0.34,0.26),p-vec2(0.34,0.26))*12.0);
                float disc=(1.0-smoothstep(0.965,1.015,r))*uCelestial.y;
                vec3 moon=vec3(0.84,0.89,0.98)*clamp(surface,0.45,1.0);
                sky=mix(sky,moon,disc*lit*0.96);
            }
        }
    }
    return clamp(sky,0.0,1.0);
}
void main() {
    // Texture-free diagnostic: any stipple here is not from the cache texture.
    if (uQuality > 1.5) {
        float t = clamp(vHeight * 0.5 + 0.5, 0.0, 1.0);
        gl_FragColor = vec4(mix(vec3(0.58,0.69,0.80), vec3(0.27,0.48,0.73), t), 1.0);
        return;
    }
    vec3 color = sampleSky(uTexture, vSkyUV, uTexel0);
    if (uBlend > 0.0)
        color = mix(color, sampleSky(uTextureNext, vSkyUV, uTexel1), uBlend);
    // Fixed-texture preview preserves the supplied panorama colors.
    if (uManual > 0.5) { gl_FragColor = vec4(color, 1.0); return; }
    float gray = dot(color, vec3(0.299, 0.587, 0.114));
    float overcast = clamp(uRain * 0.30 + uClouds * 0.06, 0.0, 0.55);
    color = mix(color, vec3(gray), overcast);
    color *= 1.0 - uRain * 0.20;
    float nearHorizon = 1.0 - smoothstep(0.01, 0.20, abs(vHeight));
    color = mix(color, uHorizon, nearHorizon * (uFog * 0.24));
    gl_FragColor = vec4(celestial(color), 1.0);
}
)GLSL";
#endif

GLuint compile(GLenum kind, const char* source) {
    GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, nullptr); glCompileShader(shader);
    GLint ok = 0; glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512]{}; glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        __android_log_print(ANDROID_LOG_ERROR, kTag, "Shader compilation: %s", log);
        glDeleteShader(shader); return 0;
    }
    return shader;
}

bool createGeometryAndProgram() {
    GLuint vs = compile(GL_VERTEX_SHADER, vertexSource);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vs || !fs) { if (vs) glDeleteShader(vs); if (fs) glDeleteShader(fs); return false; }
    program = glCreateProgram();
    glAttachShader(program, vs); glAttachShader(program, fs);
    glBindAttribLocation(program, 0, "aDirection"); glBindAttribLocation(program, 1, "aUV");
    glLinkProgram(program); glDeleteShader(vs); glDeleteShader(fs);
    GLint linked = 0; glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512]{}; glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        __android_log_print(ANDROID_LOG_ERROR, kTag, "Shader link: %s", log);
        glDeleteProgram(program); program = 0; return false;
    }
    uClipX = glGetUniformLocation(program, "uClipX");
    uClipY = glGetUniformLocation(program, "uClipY");
    uClipW = glGetUniformLocation(program, "uClipW");
    uFog = glGetUniformLocation(program, "uFog");
    uRain = glGetUniformLocation(program, "uRain"); uClouds = glGetUniformLocation(program, "uClouds");
    uTexture = glGetUniformLocation(program, "uTexture");
    uTextureNext = glGetUniformLocation(program, "uTextureNext");
    uBlend = glGetUniformLocation(program, "uBlend");
    uHorizon = glGetUniformLocation(program, "uHorizon");
    uManual = glGetUniformLocation(program, "uManual");
    uQuality = glGetUniformLocation(program, "uQuality");
    uTexel0 = glGetUniformLocation(program, "uTexel0");
    uTexel1 = glGetUniformLocation(program, "uTexel1");
    uCelestial=glGetUniformLocation(program,"uCelestial");uSunDir=glGetUniformLocation(program,"uSunDir");
    std::array<float, kVertices * 5> vertices{};
    std::array<GLushort, kIndices> indices{};
    for (int row = 0; row <= kStacks; ++row) {
        float theta = kPi * float(row) / float(kStacks);
        for (int col = 0; col <= kSlices; ++col) {
            float phi = 2.0f * kPi * float(col) / float(kSlices);
            int i = (row * (kSlices + 1) + col) * 5;
            vertices[i] = std::sin(theta) * std::cos(phi);
            vertices[i+1] = std::sin(theta) * std::sin(phi);
            vertices[i+2] = std::cos(theta);
            // Equirectangular cache panorama: u follows world azimuth, v=0 is the
            // zenith (first bitmap row). Duplicated seam vertices keep
            // interpolation continuous within each triangle.
            vertices[i+3] = float(col) / float(kSlices);
            vertices[i+4] = float(row) / float(kStacks);
        }
    }
    int n = 0;
    for (int row = 0; row < kStacks; ++row) for (int col = 0; col < kSlices; ++col) {
        GLushort a = row * (kSlices+1) + col, b = a + kSlices+1;
        indices[n++] = a; indices[n++] = b; indices[n++] = a+1;
        indices[n++] = a+1; indices[n++] = b; indices[n++] = b+1;
    }
    glGenBuffers(1, &vbo); glGenBuffers(1, &ibo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices.data(), GL_STATIC_DRAW);
    GLenum error = glGetError();
    if (!vbo || !ibo || error != GL_NO_ERROR) {
        __android_log_print(ANDROID_LOG_ERROR, kTag, "Sphere buffer creation failed: 0x%x", error);
        if (vbo) glDeleteBuffers(1, &vbo);
        if (ibo) glDeleteBuffers(1, &ibo);
        glDeleteProgram(program); program = vbo = ibo = 0;
        return false;
    }
    __android_log_print(ANDROID_LOG_INFO, kTag, "World-aligned spherical UV: %d vertices, %d triangles; shaders linked", kVertices, kIndices/3);
    return true;
}

// Use the new ASTCARC provider or the already opened legacy GTA3 database on the game thread.
// ARM64 ABI verified against the bundled libGTASA.so: RasterExtOffset gives
// the RQTexture pointer; RQTexture has dimensions at +8/+12 and GL name +0x30.
// RQ commands order texture creation and deletion relative to the sky marker.
// These are borrowed textures; never delete or change their GL parameters.
CacheTexture cacheTexture(int index) {
#if VER_x32
    return {};
#else
    if (index < 1 || index > 7 || !CHook::gloslib) return {};
    static auto extOffset = reinterpret_cast<const int*>(GlossSymbol(CHook::gloslib,"RasterExtOffset",0));
    if (!extOffset || *extOffset < int(sizeof(RwRaster)) || *extOffset > 4096) return {};
    char name[24]{}; std::snprintf(name,sizeof(name),"skybox_%d",index);
    RwTexture* tex = nullptr;
    const bool astc = SkyCacheBridge::NewCacheMode();
    if (astc) {
        tex = SkyCacheBridge::Lookup(name);
    } else {
    auto* db = TextureDatabaseRuntime::GetDatabase("gta3");
    if (!db || !db->numHashes || !db->hashOffsets.dataPtr || !db->entries.dataPtr) return {};
    using EntryFn = int(*)(TextureDatabaseRuntime*, const char*, bool&);
    using TextureFn = RwTexture*(*)(TextureDatabaseRuntime*, int);
    using RenderFn = void(*)(TextureDatabaseEntry*);
    static auto entryFn = reinterpret_cast<EntryFn>(GlossSymbol(CHook::gloslib,"_ZN22TextureDatabaseRuntime8GetEntryEPKcRb",0));
    static auto textureFn = reinterpret_cast<TextureFn>(GlossSymbol(CHook::gloslib,"_ZN22TextureDatabaseRuntime12GetRWTextureEi",0));
    static auto renderFn = reinterpret_cast<RenderFn>(GlossSymbol(CHook::gloslib,"_ZN22TextureDatabaseRuntime21RenderingTextureEntryEP20TextureDatabaseEntry",0));
    if (!entryFn || !textureFn || !renderFn) return {};
    bool detail = false;
    const int entry = entryFn(db,name,detail);
    static bool missingLogged[8]{};
    if (entry < 0 || static_cast<unsigned>(entry) >= db->entries.numEntries) {
        if (!missingLogged[index]) {
            missingLogged[index] = true;
            __android_log_print(ANDROID_LOG_WARN,kTag,"Missing texdb/gta3/%s",name);
        }
        return {};
    }
    missingLogged[index] = false;
    tex = textureFn(db,entry);
    if (tex && tex->raster) renderFn(&db->entries.dataPtr[entry]);
    }
    if (!tex || !tex->raster) return {};
    auto* raster = tex->raster;
    if (raster->parent && raster->parent != raster) raster = raster->parent;
    const void* rq = nullptr;
    std::memcpy(&rq,reinterpret_cast<const char*>(raster)+*extOffset,sizeof(rq));
    if (!rq) return {};
    CacheTexture result{rq,0,0};
    std::memcpy(&result.width,static_cast<const char*>(rq)+8,sizeof(result.width));
    std::memcpy(&result.height,static_cast<const char*>(rq)+12,sizeof(result.height));
    if (!result.width || !result.height || result.width>16384 || result.height>16384) return {};
    if (astc) {
        static bool logged[8]{};
        if (!logged[index]) { logged[index]=true; Log("[SKY][ASTCARC] %s ready %ux%u",name,result.width,result.height); }
    }
    return result;
#endif
}
GLuint cacheGLName(const CacheTexture& texture) {
    if (!texture.rq) return 0;
    GLuint id=0;
    std::memcpy(&id,static_cast<const char*>(texture.rq)+0x30,sizeof(id));
    return id && glIsTexture(id) ? id : 0;
}
Selection selectTextures(float minuteOfDay) {
    // The pictures contain their own clouds and horizon. Blend for the final
    // half hour of each period, including the evening return to skybox_1.
    constexpr int boundaries[] = {0, 360, 480, 660, 960, 1020, 1080, 1140, 1440};
    constexpr int names[] = {1, 2, 3, 4, 5, 6, 7, 1, 1};
    int segment = 0;
    while (segment < 7 && minuteOfDay >= boundaries[segment + 1]) ++segment;
    float start = float(boundaries[segment + 1] - 30);
    float t = std::clamp((minuteOfDay - start) / 30.0f, 0.0f, 1.0f);
    float eased = t * t * (3.0f - 2.0f * t);
    if (names[segment] == names[segment + 1]) eased = 0.0f;
    return {names[segment], eased > 0.0f ? names[segment + 1] : names[segment], eased};
}

void setTexel(GLint location, const CacheTexture& texture) {
    if (location < 0) return;
    if (texture.width && texture.height) glUniform2f(location,1.15f/texture.width,1.15f/texture.height);
    else glUniform2f(location,0.0f,0.0f);
}

}


namespace {
Vec add(Vec a, Vec b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
Vec mul(Vec a, float k) { return {a.x*k,a.y*k,a.z*k}; }
Vec sub(Vec a, Vec b) { return add(a,mul(b,-1.0f)); }
float dot(Vec a, Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
bool finite(Vec a) { return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z); }
bool normalize(Vec& a) {
    float n=dot(a,a);
    if (!std::isfinite(n)||n<0.000001f) return false;
    a=mul(a,1.0f/std::sqrt(n)); return true;
}
// Project two world points along the same direction. The difference of
// homogeneous clip coordinates cancels the view translation exactly.
// CSprite's result.z is camera depth; x/y are pixel coordinates (Y down).
bool captureWorldProjection(CCamera& camera, Snapshot& s) {
    if (!camera.m_matrix || !RsGlobal || RsGlobal->screenWidth <= 0 ||
        RsGlobal->screenHeight <= 0 || camera.m_pRwCamera->projectionType != rwPERSPECTIVE) return false;
    const auto& c = *camera.m_matrix;
    Vec f{c.GetForward().x,c.GetForward().y,c.GetForward().z};
    Vec up{c.GetUp().x,c.GetUp().y,c.GetUp().z};
    const Vec origin{c.GetPosition().x,c.GetPosition().y,c.GetPosition().z};
    if (!finite(origin)||!normalize(f)||!normalize(up)) return false;
    Vec right=cross(f,up);
    if (!normalize(right)) return false;
    up=cross(right,f);
    if (!normalize(up)) return false;
    s.forward=f;
    const float sw=static_cast<float>(RsGlobal->screenWidth);
    const float sh=static_cast<float>(RsGlobal->screenHeight);
    // Resolve the same symbol as the existing CSprite wrapper, but without
    // its fatal exit(0) on lookup failure; cache only successful lookups.
    using ProjectFn = bool(*)(const RwV3d*,RwV3d*,float*,float*,bool,bool);
    static ProjectFn project = nullptr;
    if (!project && CHook::gloslib) {
        project = reinterpret_cast<ProjectFn>(GlossSymbol(CHook::gloslib,
            "_ZN7CSprite15CalcScreenCoorsERK5RwV3dPS0_PfS4_bb",0));
    }
    if (!project) return false;
    auto clipPoint=[&](Vec direction,float distance,Vec& out) {
        const Vec p=add(origin,mul(direction,distance));
        const RwV3d world{p.x,p.y,p.z}; RwV3d screen{};
        float sx=0.0f,sy=0.0f;
        if (!project(&world,&screen,&sx,&sy,false,true) ||
            !std::isfinite(screen.z)||screen.z<=0.0f) return false;
        out={(2.0f*screen.x/sw-1.0f)*screen.z,
             (1.0f-2.0f*screen.y/sh)*screen.z,screen.z};
        return finite(out);
    };
    auto slope=[&](Vec d,Vec& out) {
        Vec a{},b{};
        if (!clipPoint(d,64.0f,a)||!clipPoint(d,256.0f,b)) return false;
        out=mul(sub(b,a),1.0f/192.0f); return finite(out);
    };
    constexpr float kProbe=0.25f;
    Vec center{},horizontal{},vertical{};
    if (!slope(f,center)||!slope(add(f,mul(right,kProbe)),horizontal)||
        !slope(add(f,mul(up,kProbe)),vertical)) return false;
    horizontal=mul(sub(horizontal,center),1.0f/kProbe);
    vertical=mul(sub(vertical,center),1.0f/kProbe);
    auto row=[&](float a,float b,float c) { return add(add(mul(f,a),mul(right,b)),mul(up,c)); };
    s.clipX=row(center.x,horizontal.x,vertical.x);
    s.clipY=row(center.y,horizontal.y,vertical.y);
    s.clipW=row(center.z,horizontal.z,vertical.z);
    // Reject non-perspective or corrupt samples instead of putting a wrong
    // camera-space overlay over the game. No GL or new hooks on this thread.
    const float nx=dot(s.clipX,s.clipX),ny=dot(s.clipY,s.clipY),nw=dot(s.clipW,s.clipW);
    const float det=dot(s.clipX,cross(s.clipY,s.clipW));
    if (!finite(s.clipX)||!finite(s.clipY)||!finite(s.clipW)||
        nx<0.0001f||ny<0.0001f||nw<0.0001f||nx>10000.0f||ny>10000.0f||nw>10000.0f||
        !std::isfinite(det)||std::abs(det)<0.00001f||center.z<=0.0f) return false;
    return true;
}
}

bool SetManualTexture(int index) {
    if (index < 0 || index > 7) return false;
    manualSky.store(index, std::memory_order_relaxed);
    __android_log_print(ANDROID_LOG_INFO, kTag, "Manual sky selection: %d (0=auto)", index);
    return true;
}

bool SetQualityMode(int mode) {
    if (mode < 0 || mode > 2) return false;
    qualityMode.store(mode, std::memory_order_relaxed);
    return true;
}
void SetSkyDither(bool enabled) {
    skyDither.store(enabled, std::memory_order_relaxed);
}

bool UseNewMoon() {
    // Only suppress the native sprite after a successful normal sky draw.
    const auto c=NextGenGraphics::Settings();
    const int m=manualSky.load(std::memory_order_relaxed), q=qualityMode.load(std::memory_order_relaxed);
    return c.skyEnabled && c.enabled && c.profile!=NextGenGraphics::GraphicsProfile::Original && c.celestialStrength>0 &&
        (m<0?c.skyPanorama:m)==0 && q!=2 && newMoonReady.load(std::memory_order_acquire);
}
void Queue() {
    if (!NextGenGraphics::Settings().skyEnabled) {newMoonReady.store(false,std::memory_order_release);return;}
    if (!CGame::CanSeeOutSideFromCurrArea()) { fallback(10, "interior blocks outdoor sky"); return; }
    if (CWeather::UnderWaterness >= 1) { fallback(11, "underwater sky suppressed"); return; }
    if (CWeather::InTunnelness > 0.5f) { fallback(12, "tunnel sky suppressed"); return; }
    CCamera& camera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));
    if (!camera.m_pRwCamera) { fallback(13, "RenderWare camera unavailable"); return; }
    Snapshot s{};
    if (!captureWorldProjection(camera,s)) { fallback(14, "world projection probe invalid; keeping GTA sky"); return; }
    s.window[0] = camera.m_pRwCamera->viewWindow.x; s.window[1] = camera.m_pRwCamera->viewWindow.y;
    s.offset[0] = camera.m_pRwCamera->viewOffset.x; s.offset[1] = camera.m_pRwCamera->viewOffset.y;
    const auto weatherValue = [](float value) {
        return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
    };
    s.fog = weatherValue(CWeather::Foggyness);
    s.rain = weatherValue(CWeather::Rain);
    s.clouds = weatherValue(CWeather::CloudCoverage);
    s.hour = CClock::ms_nGameClockHours; s.minute = CClock::ms_nGameClockMinutes;
    s.timeMinutes = float(s.hour * 60 + s.minute) +
        std::min<unsigned>(CClock::ms_nGameClockSeconds, 59) / 60.0f;
    const auto config = NextGenGraphics::Settings();
    const int manual=manualSky.load(std::memory_order_relaxed);
    s.selected=manual<0?config.skyPanorama:manual;
    s.selection=s.selected?Selection{s.selected,s.selected,0.0f}:selectTextures(s.timeMinutes);
#if defined(MULTIRIUM_SKY_DIAGNOSTIC_SINGLE)
    s.selection={4,4,0.0f};
#endif
    s.sky[0]=cacheTexture(s.selection.first);
    s.sky[1]=s.selection.first==s.selection.second?s.sky[0]:cacheTexture(s.selection.second);
    s.celestial=NextGenGraphics::CelestialAt(s.timeMinutes,CClock::GetGameClockDays(),s.rain,s.fog,s.clouds);
    s.water=NextGenGraphics::GetWaterFrame();
    const auto& colors = CTimeCycle::m_CurrentColours;
    s.horizon[0] = colors.m_nSkyBottomRed / 255.0f;
    s.horizon[1] = colors.m_nSkyBottomGreen / 255.0f;
    s.horizon[2] = colors.m_nSkyBottomBlue / 255.0f;
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        if (size == queue.size()) { fallback(1, "render queue full"); return; }
        queue[(head + size) % queue.size()] = s; ++size; pending.fetch_add(1);
    }
    const unsigned queued = ++queuedFrames;
    if (queued == 1 || queued % 300 == 0) {
        __android_log_print(ANDROID_LOG_INFO,kTag,
            "World projection: forward=%.3f,%.3f,%.3f X=%.3f,%.3f,%.3f Y=%.3f,%.3f,%.3f W=%.3f,%.3f,%.3f",
            s.forward.x,s.forward.y,s.forward.z,s.clipX.x,s.clipX.y,s.clipX.z,
            s.clipY.x,s.clipY.y,s.clipY.z,s.clipW.x,s.clipW.y,s.clipW.z);
    }
    if (queued == 1) {
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "Sky marker queued: time=%02u:%02u viewWindow=%.3f,%.3f viewOffset=%.3f,%.3f cameraForward=%.3f,%.3f,%.3f skyTop=%u,%u,%u skyBottom=%u,%u,%u",
            s.hour, s.minute, s.window[0], s.window[1], s.offset[0], s.offset[1],
            s.forward.x, s.forward.y, s.forward.z,
            colors.m_nSkyTopRed, colors.m_nSkyTopGreen, colors.m_nSkyTopBlue,
            colors.m_nSkyBottomRed, colors.m_nSkyBottomGreen, colors.m_nSkyBottomBlue);
    }
    RwIm2DVertex marker[kMarkerVertices]{};
    for (auto& v : marker) {
        RwIm2DVertexSetScreenZ(&v, RwIm2DGetNearScreenZ());
        RwIm2DVertexSetRecipCameraZ(&v, 1.0f);
    }
    if (!RwIm2DRenderPrimitive(rwPRIMTYPETRISTRIP, marker, kMarkerVertices)) {
        std::lock_guard<std::mutex> lock(queueMutex);
        --size; pending.fetch_sub(1); fallback(2, "RenderWare rejected marker");
    }
}

bool IsMarker(unsigned count) { return count == kMarkerVertices && pending.load() != 0; }

void Execute() {
    ++executedFrames;
    Snapshot s{};
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        if (!size) { fallback(3, "render snapshot missing"); return; }
        s = queue[head]; head = (head + 1) % queue.size(); --size; pending.fetch_sub(1);
    }
    EGLContext current = eglGetCurrentContext();
    if (current == EGL_NO_CONTEXT) { fallback(4, "EGL context pending; retry next frame"); return; }
    if (current != context || (program && !glIsProgram(program)) ||
        (vbo && !glIsBuffer(vbo)) || (ibo && !glIsBuffer(ibo))) {
        newMoonReady.store(false,std::memory_order_release);
        context = current; program = vbo = ibo = 0;
        initializationFailed = false; readyLogged = false; inheritedErrorLogged = false;
        weatherRain = weatherClouds = weatherFog = 0.0f;
        weatherTick = {};
        lastPrimary = lastSecondary = -1;
        lastQuality = lastDither = -1;
        __android_log_print(ANDROID_LOG_INFO, kTag, "EGL context available/restored: %p", current);
    }
    if (initializationFailed) { fallback(5, "shader or sphere unavailable in this context"); return; }
    GLState restore;
    if (restore.viewport[2] <= 0 || restore.viewport[3] <= 0) {
        fallback(16, "empty render viewport"); return;
    }
    GLenum inherited = glGetError();
    if (inherited != GL_NO_ERROR && !inheritedErrorLogged) {
        inheritedErrorLogged = true;
        __android_log_print(ANDROID_LOG_WARN, kTag, "Preexisting GL error before sky: 0x%x", inherited);
    }
    for (int i = 0; inherited != GL_NO_ERROR && i < 15; ++i) inherited = glGetError();
    if (!program && !createGeometryAndProgram()) {
        initializationFailed = true; fallback(5, "shader or sphere creation failed"); return;
    }
    const auto config = NextGenGraphics::Settings();
    if (!config.skyEnabled) {newMoonReady.store(false,std::memory_order_release);return;}
    const int selected=s.selected;
    Selection selection=s.selection;
    const int overrideQuality=qualityMode.load(std::memory_order_relaxed);
    const int mode=overrideQuality<0?int(config.skySmooth):overrideQuality;
    GLuint first=0,second=0;
#if !defined(MULTIRIUM_SKY_DIAGNOSTIC_MAGENTA)
    if (mode!=2) {
        first=cacheGLName(s.sky[0]); second=cacheGLName(s.sky[1]);
        if (!first && !second) { fallback(6,"sky texture missing or streaming; retry next frame"); return; }
        if (!first) { first=second; s.sky[0]=s.sky[1]; selection.first=selection.second; selection.blend=0.0f; }
        if (!second) { second=first; s.sky[1]=s.sky[0]; selection.second=selection.first; selection.blend=0.0f; }
    }
#endif
    const bool selectionChanged = selection.first != lastPrimary || selection.second != lastSecondary;
    if (selectionChanged) {
        lastPrimary = selection.first; lastSecondary = selection.second;
        __android_log_print(ANDROID_LOG_INFO, kTag, "cache sky game time %02u:%02u; skybox_%d (%ux%u) -> skybox_%d (%ux%u)",
            s.hour,s.minute,selection.first,s.sky[0].width,s.sky[0].height,selection.second,s.sky[1].width,s.sky[1].height);
    }
    const auto now = std::chrono::steady_clock::now();
    float dt = weatherTick == std::chrono::steady_clock::time_point{} ? 1.0f :
        std::clamp(std::chrono::duration<float>(now - weatherTick).count(), 0.0f, 1.0f);
    weatherTick = now;
    float a = 1.0f - std::exp(-dt * 2.0f);
    weatherRain += (std::clamp(s.rain, 0.0f, 1.0f) - weatherRain) * a;
    weatherClouds += (std::clamp(s.clouds, 0.0f, 1.0f) - weatherClouds) * a;
    weatherFog += (std::clamp(s.fog, 0.0f, 1.0f) - weatherFog) * a;
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_STENCIL_TEST);
    // Disable dithering for this draw only, including RGB565 targets. This
    // trades possible color banding on low-bit-depth targets for less stipple.
    // GLState restores the original setting on every return path.
    const bool useDither = skyDither.load(std::memory_order_relaxed);
    if (useDither) glEnable(GL_DITHER); else glDisable(GL_DITHER);
    GLint redBits=0, greenBits=0, blueBits=0;
    glGetIntegerv(GL_RED_BITS, &redBits);
    glGetIntegerv(GL_GREEN_BITS, &greenBits);
    glGetIntegerv(GL_BLUE_BITS, &blueBits);
    if (selectionChanged || mode != lastQuality || int(useDither) != lastDither || !readyLogged) {
        lastQuality = mode; lastDither = int(useDither);
        GLint alphaBits=0; glGetIntegerv(GL_ALPHA_BITS, &alphaBits);
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "V6 target RGBA=%d/%d/%d/%d FBO=%d viewport=%dx%d manual=%d mode=%d dither=%d inherited=%d samplers=%d,%d",
            redBits, greenBits, blueBits, alphaBits, restore.framebuffer,
            restore.viewport[2], restore.viewport[3], selected, mode, int(useDither), int(restore.dither),
            restore.sampler0, restore.sampler1);
        logSurfaceFormat();
    }
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(program);
    glUniform3f(uClipX, s.clipX.x, s.clipX.y, s.clipX.z);
    glUniform3f(uClipY, s.clipY.x, s.clipY.y, s.clipY.z);
    glUniform3f(uClipW, s.clipW.x, s.clipW.y, s.clipW.z);
    glUniform1f(uFog, weatherFog * (config.fogStrength / 100.0f)); glUniform1f(uRain, weatherRain); glUniform1f(uClouds, weatherClouds);
    glUniform3fv(uHorizon, 1, s.horizon); glUniform1f(uBlend, selection.blend);
    glUniform1f(uManual, selected ? 1.0f : 0.0f);
    glUniform1f(uQuality, static_cast<float>(mode));
    const float celestialStrength=config.enabled && config.profile!=NextGenGraphics::GraphicsProfile::Original && !selected && mode!=2 ? config.celestialStrength/100.0f:0.0f;
    // Sun halo follows the engine's actual solar direction, moon stays world-fixed.
    const float sun=s.celestial.daylight>0.0f && s.water.sun[3]>0.13f ? s.water.sun[3]*celestialStrength:0.0f;
    glUniform4f(uCelestial,sun,s.celestial.moon*celestialStrength,s.celestial.phase,s.celestial.twilight);
    glUniform3f(uSunDir,s.water.sun[0],s.water.sun[1],s.water.sun[2]);
    setTexel(uTexel0, s.sky[0]); setTexel(uTexel1, s.sky[1]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, first); glUniform1i(uTexture, 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, second); glUniform1i(uTextureNext, 1);
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5*sizeof(float), nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5*sizeof(float), reinterpret_cast<void*>(3*sizeof(float)));
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glDrawElements(GL_TRIANGLES, kIndices, GL_UNSIGNED_SHORT, nullptr);
    GLenum error = glGetError();
#if defined(MULTIRIUM_SKY_DIAGNOSTIC_SINGLE)
    if (!readyLogged) {
        GLubyte skyPixel[4]{};
        glReadPixels(restore.viewport[0] + restore.viewport[2]/4,
            restore.viewport[1] + restore.viewport[3]*3/4,
            1, 1, GL_RGBA, GL_UNSIGNED_BYTE, skyPixel);
        const GLenum readError = glGetError();
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "Immediately after sphere draw: upper-sky framebuffer RGBA=%u,%u,%u,%u glReadPixels=0x%x",
            skyPixel[0], skyPixel[1], skyPixel[2], skyPixel[3], readError);
    }
#endif
    if (error != GL_NO_ERROR) {
        __android_log_print(ANDROID_LOG_ERROR, kTag, "Draw GL error 0x%x", error);
        initializationFailed = true;
        fallback(7, "GL draw failure"); return;
    }
    if (!readyLogged) {
        const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
        GLint bound0 = 0, bound1 = 0, sampler0 = -1;
        glActiveTexture(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound0);
        glActiveTexture(GL_TEXTURE1); glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound1);
        if (uTexture >= 0) glGetUniformiv(program, uTexture, &sampler0);
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "Draw OK time=%02u:%02u EGL=%p GLES=%s FBO=%d viewport=%d,%d %dx%d program=%u VBO=%u IBO=%u vertices=%d indices=%d textures=%u,%u blend=%.3f queued=%u executed=%u",
            s.hour, s.minute, current, version ? version : "unknown",
            restore.framebuffer, restore.viewport[0], restore.viewport[1],
            restore.viewport[2], restore.viewport[3], program, vbo, ibo,
            kVertices, kIndices, first, second, selection.blend,
            queuedFrames.load(), executedFrames.load());
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "Sampler check uniformLocation=%d unit=%d binding0=%d binding1=%d",
            uTexture, sampler0, bound0, bound1);
        __android_log_print(ANDROID_LOG_INFO, kTag,
            "Sky target RGB bits=%d/%d/%d; original dither=%d; manual=%d",
            redBits, greenBits, blueBits, restore.dither, selected);
        readyLogged = true;
    }
    newMoonReady.store(uCelestial>=0 && celestialStrength>0.0f && s.celestial.moon>0.001f,std::memory_order_release);
    lastError = -1;
}
}
