#include "WaterShader.h"

#include "game.h"
#include "../net/netgame.h"
#include <cmath>

#include <GLES2/gl2.h>

extern CGame *pGame;
extern CNetGame *pNetGame;

uintptr_t *shader;

uintptr_t *BuildShaderSource(uintptr_t *a1, const char *a2, const char *a3, int a4) {
    char *v7; // r6
    char *v8; // r0
    *(uintptr_t *) (a1 + 17) = 0;
    *(uintptr_t *) (a1 + 5) = a4;
    *(uintptr_t *) (a1 + 9) = ((int (__fastcall *)(const char *)) (g_libGTASA + 0x1BC269))(a2);
    *(uintptr_t *) (a1 + 13) = ((int (__fastcall *)(const char *)) (g_libGTASA + 0x1BC269))(a3);
    v7 = strdup(a2);
    v8 = strdup(a3);
    *(char *) (a1 + 4) = 1;
    *(uintptr_t **) a1 = ((uintptr_t *(__fastcall *)(char *, char *, uintptr_t)) (g_libGTASA +
                                                                                  0x1A3A69))(v7, v8,
                                                                                             *(uintptr_t *) (
                                                                                                     a1 +
                                                                                                     5));
    return a1;
}

int WaterShader::EmuShader__Select3(uintptr_t *thiz, bool isNewSelection) {
    return CHook::CallFunction<int>("_ZN9EmuShader6SelectEb", thiz, isNewSelection);
}

int WaterShader::BuildShadersSource1(uintptr_t *a1) {
    uintptr_t *v2;
    int result;

    v2 = a1;

    v2 = BuildShaderSource(
            (uintptr_t *) v2,
            "#version 100\n"
            "precision highp float;\n"
            "uniform sampler2D EnvMap;\n"
            "uniform sampler2D DuDvMap;\n"
            "uniform sampler2D FogMap;\n"
            "uniform sampler2D Diffuse;\n"
            "uniform highp float Waveness;\n"
            "varying mediump vec2 Out_Tex0;\n"
            "varying mediump vec4 Out_ClipSpace;\n"
            "varying vec3 Out_CameraVector;\n"
            "varying mediump vec2 Out_DuDvTexCoord;\n"
            "varying mediump vec3 Out_Refl;\n"
            "varying mediump float Out_FogAmt;\n"
            "void main()\n"
            "{\n"
            "    mediump vec2 ReflPos = Out_Refl.xy * 0.5 + 0.5;\n"
            "    ReflPos = clamp(ReflPos, 0.0, 1.0);\n"
            "    lowp vec4 reflectTex = texture2D(EnvMap, ReflPos);\n"
            "    reflectTex.rgb = reflectTex.rgb * 2.0;\n"
            "    reflectTex.a = 1.0;\n"
            "    gl_FragColor = reflectTex;\n"
            "}\n",
            "#version 100\n"
            "precision highp float;\n"
            "uniform mat4 ProjMatrix;\n"
            "uniform mat4 ViewMatrix;\n"
            "uniform mat4 ObjMatrix;\n"
            "uniform vec3 CameraPosition;\n"
            "uniform vec3 SunPosition;\n"
            "varying mediump float Out_FogAmt;\n"
            "uniform vec3 FogDistances;\n"
            "attribute vec3 Position;\n"
            "attribute vec2 TexCoord0;\n"
            "varying mediump vec2 Out_Tex0;\n"
            "varying mediump vec4 Out_ClipSpace;\n"
            "varying vec3 Out_CameraVector;\n"
            "varying mediump vec2 Out_DuDvTexCoord;\n"
            "varying mediump vec3 Out_Refl;\n"
            "void main()\n"
            "{\n"
            "    Out_Tex0 = TexCoord0;\n"
            "    vec4 WorldPos = ObjMatrix * vec4(Position, 1.0);\n"
            "    vec4 ViewPos = ViewMatrix * WorldPos;\n"
            "    Out_ClipSpace = ProjMatrix * ViewPos;\n"
            "    Out_CameraVector = CameraPosition - WorldPos.xyz;\n"
            "    Out_DuDvTexCoord = vec2(Position.x * 0.1, Position.y * 0.1);\n"
            "    vec3 WorldNormal = vec3(0.0, 0.0, 1.0);\n"
            "    vec3 viewDir = normalize(WorldPos.xyz - CameraPosition.xyz);\n"
            "    vec3 reflVector = reflect(viewDir, WorldNormal);\n"
            "    Out_Refl = reflVector;\n"
            "    float dist = length(WorldPos.xyz - CameraPosition.xyz);\n"
            "    Out_FogAmt = clamp((dist - FogDistances.x) * FogDistances.z, 0.0, 1.0);\n"
            "    gl_Position = Out_ClipSpace;\n"
            "}\n",
            0x1002422);
    result = 1;
    a1[1] = *v2;

    return result;
}