#include <GLES3/gl32.h>
#include <android/log.h>
#include <atomic>
#include "main.h"
#include "patch.h"
#include "RQShader.h"
#include "game/graphics/nextgen/GraphicsSettings.h"

#define FLAG_ALPHA_TEST           0x01
#define FLAG_LIGHTING             0x02
#define FLAG_ALPHA_MODULATE       0x04
#define FLAG_COLOR_EMISSIVE       0x08
#define FLAG_COLOR                0x10
#define FLAG_TEX0                 0x20
#define FLAG_ENVMAP               0x40          // normal envmap
#define FLAG_BONE3                0x80
#define FLAG_BONE4                0x100
#define FLAG_CAMERA_BASED_NORMALS 0x200
#define FLAG_FOG                  0x400
#define FLAG_TEXBIAS              0x800
#define FLAG_BACKLIGHT            0x1000
#define FLAG_LIGHT1               0x2000
#define FLAG_LIGHT2               0x4000
#define FLAG_LIGHT3               0x8000
#define FLAG_DETAILMAP            0x10000
#define FLAG_COMPRESSED_TEXCOORD  0x20000
#define FLAG_PROJECT_TEXCOORD     0x40000
#define FLAG_WATER                0x80000
#define FLAG_COLOR2               0x100000
#define FLAG_SPHERE_XFORM         0x800000      // this renders the scene as a sphere map for vehicle reflections
#define FLAG_SPHERE_ENVMAP        0x1000000     // spherical real-time envmap
#define FLAG_TEXMATRIX            0x2000000
#define FLAG_GAMMA                0x4000000

#define PXL_EMIT(...)                        \
  do {                                       \
    snprintf(tmp, sizeof(tmp), __VA_ARGS__); \
    strcat(pxlbuf, tmp);                     \
    strcat(pxlbuf, "\n");                    \
  } while (0)


#define VTX_EMIT(...)                        \
  do {                                       \
    snprintf(tmp, sizeof(tmp), __VA_ARGS__); \
    strcat(vtxbuf, tmp);                     \
    strcat(vtxbuf, "\n");                    \
  } while (0)

char pxlbuf[1024 * 16];
char vtxbuf[1024 * 16];

char* byte_617290 = 0; //pxl
char* byte_617258 = 0;

char* byte_619294 = 0; //vertex

#define PXL_SOURCE(str) \
		strcat(byte_617290, str) \

#define VTX_SOURCE(str) \
        strcat(byte_619294, str) \


// The engine caches programs by flags. Never bake menu values into their structure.
// Defaults keep the startup appearance if the optional live-uniform import is unavailable.
static void EmitLiveUniforms(char* dst) {
    const auto v = NextGenGraphics::MakeLiveValues(NextGenGraphics::ShaderSettings());
    char text[768];
    snprintf(text,sizeof(text),
        "uniform mediump vec4 NG_LiveA;uniform mediump vec4 NG_LiveB;\n"
        "#define NG_A (NG_LiveB.w>0.5?NG_LiveA:vec4(%.5f,%.5f,%.5f,%.5f))\n"
        "#define NG_B (NG_LiveB.w>0.5?NG_LiveB:vec4(%.5f,%.5f,%.5f,1.0))\n",
        v.a[0],v.a[1],v.a[2],v.a[3],v.b[0],v.b[1],v.b[2]);
    strcat(dst,text);
}

void BuildVertexSource(int flags) {
    const auto& graphics = NextGenGraphics::ShaderSettings();
    const bool ngLighting = true;
    const bool ngWater = true;
    const bool ngReflect = (flags & (FLAG_ENVMAP | FLAG_SPHERE_ENVMAP)) &&
                           !(flags & (FLAG_WATER | FLAG_SPHERE_XFORM));
    const bool ngPixelEnv = ngReflect && (flags & FLAG_LIGHTING);
    // Use a single native predicate for both declaration and use. The previous
    // second test used an ARM64-only hardcoded address even in ARMv7 builds.
    const bool useBacklight = (flags & FLAG_LIGHTING) && (flags & FLAG_LIGHT1) &&
                              (flags & 0x1180) && CHook::CallFunction<int>("_Z22GetMobileEffectSettingv") >= 2;
    int uVar1;
    int uVar2;
    int uVar3;
    int uVar4;
    char *pcVar5;
    const char *pcVar6;
    int uVar7;
    int uVar8;
    int uVar9;
    char acStack_102c[4096];
    int iStack_2c;

    snprintf(acStack_102c, 0x200, "#version 100\n");
    strcat((char *)&vtxbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, "precision highp float;");
    strcat((char *)&vtxbuf, acStack_102c);
    EmitLiveUniforms(vtxbuf);
    snprintf(acStack_102c, 0x200, "uniform mat4 ProjMatrix;");
    strcat((char *)&vtxbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, "uniform mat4 ViewMatrix;");
    strcat((char *)&vtxbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, "uniform mat4 ObjMatrix;");
    strcat((char *)&vtxbuf, acStack_102c);
    uVar1 = flags & 2;
    if (uVar1 != 0) {
        snprintf(acStack_102c, 0x200, "uniform lowp vec3 AmbientLightColor;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform lowp vec4 MaterialEmissive;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform lowp vec4 MaterialAmbient;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform lowp vec4 MaterialDiffuse;");
        strcat((char *)&vtxbuf, acStack_102c);
        if ((int) (flags << 0x12) < 0) {
            snprintf(acStack_102c, 0x200, "uniform lowp vec3 DirLightDiffuseColor;");
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200, "uniform vec3 DirLightDirection;");
            strcat((char *)&vtxbuf, acStack_102c);
            if (useBacklight) {
                snprintf(acStack_102c, 0x200, "uniform vec3 DirBackLightDirection;");
                strcat((char *)&vtxbuf, acStack_102c);
            }
        }
        if ((int) (flags << 0x11) < 0) {
            snprintf(acStack_102c, 0x200, "uniform lowp vec3 DirLight2DiffuseColor;");
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200, "uniform vec3 DirLight2Direction;");
            strcat((char *)&vtxbuf, acStack_102c);
        }
        if ((int) (flags << 0x10) < 0) {
            snprintf(acStack_102c, 0x200, "uniform lowp vec3 DirLight3DiffuseColor;");
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200, "uniform vec3 DirLight3Direction;");
            strcat((char *)&vtxbuf, acStack_102c);
        }
    }
    snprintf(acStack_102c, 0x200, "attribute vec3 Position;");
    strcat((char *)&vtxbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, "attribute vec3 Normal;");
    strcat((char *)&vtxbuf, acStack_102c);
    uVar7 = flags & 0x20;
    if (uVar7 != 0) {
        if ((int) (flags << 0xd) < 0) {
            pcVar5 = "attribute vec4 TexCoord0;";
        } else {
            pcVar5 = "attribute vec2 TexCoord0;";
        }
        snprintf(acStack_102c, 0x200, "%s", pcVar5);
        strcat((char *)&vtxbuf, acStack_102c);
    }
    snprintf(acStack_102c, 0x200, "attribute vec4 GlobalColor;");
    strcat((char *)&vtxbuf, acStack_102c);
    uVar2 = flags & 0x180;
    if (uVar2 != 0) {
        snprintf(acStack_102c, 0x200, "attribute vec4 BoneWeight;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "attribute vec4 BoneIndices;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform highp vec4 Bones[%d];", 3 * *(uint32_t *)(g_libGTASA + (VER_x32 ? 0x6B8BAC:0x896140)));
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if (uVar7 != 0) {
        snprintf(acStack_102c, 0x200, "\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nvarying highp vec2 Out_Tex0;\n#else\nvarying mediump vec2 Out_Tex0;\n#endif\n");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if ((flags & 0x2000000) != 0) {
        snprintf(acStack_102c, 0x200, "uniform mat3 NormalMatrix;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    uVar9 = flags & 0x1000040;
    if (uVar9 != 0) {
        snprintf(acStack_102c, 0x200, "uniform lowp float EnvMapCoefficient;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump float NG_Fresnel;");
        strcat((char *)&vtxbuf, acStack_102c);
        if (ngPixelEnv) {
            strcat(vtxbuf, "varying mediump vec3 NG_CoatNormal;varying mediump vec3 NG_CoatView;");
        }
        if (!(flags & FLAG_SPHERE_ENVMAP)) {
            pcVar5 = "varying mediump vec2 Out_Tex1;";
        } else {
            pcVar5 = "varying mediump vec3 Out_Refl;";
        }
        snprintf(acStack_102c, 0x200, "%s", pcVar5);
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if ((flags & 0x9880640) != 0) {
        snprintf(acStack_102c, 0x200, "uniform vec3 CameraPosition;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    uVar3 = flags & 0x400;
    if (uVar3 != 0) {
        snprintf(acStack_102c, 0x200, "varying mediump float Out_FogAmt;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform vec3 FogDistances;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump vec4 Out_ClipSpace;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if ((flags & 0x80000) != 0) {
        snprintf(acStack_102c, 0x200, "uniform vec3 WaterSpecs;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying highp vec2 NG_WaterPhase;varying highp vec3 NG_WaterView;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump vec2 Out_WaterDetail;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump vec2 Out_WaterDetail2;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump float Out_WaterAlphaBlend;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if ((flags & 0x100000) != 0) {
        snprintf(acStack_102c, 0x200, "attribute vec4 Color2;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform lowp float ColorInterp;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    uVar4 = flags & 0x12;
    if (uVar4 != 0) {
        snprintf(acStack_102c, 0x200, "varying lowp vec4 Out_Color;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    uVar8 = flags & 0x2000;
    if (uVar8 != 0 && uVar9 != 0) {
        snprintf(acStack_102c, 0x200, "varying lowp vec3 Out_Spec;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    snprintf(acStack_102c, 0x200, "void main() {");
    strcat((char *)&vtxbuf, acStack_102c);
    if (uVar2 == 0) {
        pcVar5 = "\tvec4 WorldPos = ObjMatrix * vec4(Position,1.0);";
    } else {
        snprintf(acStack_102c, 0x200, "\tivec4 BlendIndexArray = ivec4(BoneIndices);");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "\tmat4 BoneToLocal;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[0] = Bones[BlendIndexArray.x*3] * BoneWeight.x;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[1] = Bones[BlendIndexArray.x*3+1] * BoneWeight.x;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[2] = Bones[BlendIndexArray.x*3+2] * BoneWeight.x;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "\tBoneToLocal[3] = vec4(0.0,0.0,0.0,1.0);");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[0] += Bones[BlendIndexArray.y*3] * BoneWeight.y;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[1] += Bones[BlendIndexArray.y*3+1] * BoneWeight.y;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[2] += Bones[BlendIndexArray.y*3+2] * BoneWeight.y;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[0] += Bones[BlendIndexArray.z*3] * BoneWeight.z;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[1] += Bones[BlendIndexArray.z*3+1] * BoneWeight.z;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "\tBoneToLocal[2] += Bones[BlendIndexArray.z*3+2] * BoneWeight.z;");
        strcat((char *)&vtxbuf, acStack_102c);
        if ((int) (flags << 0x17) < 0) {
            snprintf(acStack_102c, 0x200,
                     "\tBoneToLocal[0] += Bones[BlendIndexArray.w*3] * BoneWeight.w;");
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200,
                     "\tBoneToLocal[1] += Bones[BlendIndexArray.w*3+1] * BoneWeight.w;"
            );
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200,
                     "\tBoneToLocal[2] += Bones[BlendIndexArray.w*3+2] * BoneWeight.w;"
            );
            strcat((char *)&vtxbuf, acStack_102c);
        }
        pcVar5 = "\tvec4 WorldPos = ObjMatrix * (vec4(Position,1.0) * BoneToLocal);";
    }
    snprintf(acStack_102c, 0x200, "%s", pcVar5);
    strcat((char *)&vtxbuf, acStack_102c);
    if ((flags & FLAG_WATER) != 0 && ngWater) {
        // Native water geometry already moves. Never displace it twice.
        strcat(vtxbuf,"NG_WaterPhase=vec2(dot(WorldPos.xy,vec2(0.32,0.19))+WaterSpecs.x*1.1,"
                      "dot(WorldPos.xy,vec2(-0.21,0.41))-WaterSpecs.x*0.83);"
                      "NG_WaterView=CameraPosition-WorldPos.xyz;");
    }
    if ((int) (flags << 4) < 0) {
        snprintf(acStack_102c, 0x200, "    vec3 ReflVector = WorldPos.xyz - CameraPosition.xyz;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "    float coefOffset = 1.0 - clamp(length(ReflVector.xy) / 45.0, 0.0, 1.0);");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "    coefOffset = -1000.0 * coefOffset;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "\tvec3 ReflPos = normalize(ReflVector);");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "    ReflPos.xy = normalize(ReflPos.xy) * (ReflPos.z * 0.5 + 0.5);");
        strcat((char *)&vtxbuf, acStack_102c);
        pcVar5 = "\tgl_Position = vec4(ReflPos.xy, coefOffset + length(ReflVector) * 0.002, 1.0);";
        LAB_000738d6:
        snprintf(acStack_102c, 0x200, "%s", pcVar5);
        LAB_000738e4:
        strcat((char *)&vtxbuf, acStack_102c);
    } else {
        if ((int) (flags << 8) < 0) {
            snprintf(acStack_102c, 0x200,
                     "    vec3 ReflVector = WorldPos.xyz - CameraPosition.xyz;");
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200, "\tvec3 ReflPos = normalize(ReflVector);");
            strcat((char *)&vtxbuf, acStack_102c);
            snprintf(acStack_102c, 0x200,
                     "    ReflPos.xy = normalize(ReflPos.xy) * (ReflPos.z * 0.5 + 0.5);");
            strcat((char *)&vtxbuf, acStack_102c);
            pcVar5 = "\tgl_Position = vec4(ReflPos.xy, length(ReflVector) * 0.002, 1.0);";
            goto LAB_000738d6;
        }
        snprintf(acStack_102c, 0x200, "\tvec4 ViewPos = ViewMatrix * WorldPos;");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "\tgl_Position = ProjMatrix * ViewPos;");
        strcat((char *)&vtxbuf, acStack_102c);
        if (uVar3 != 0) {
            snprintf(acStack_102c, 0x200, "\tOut_ClipSpace = gl_Position;");
            goto LAB_000738e4;
        }
    }
    if (uVar1 == 0) {
        if (uVar9 != 0) {
            pcVar5 = "vec3 WorldNormal = vec3(0.0, 0.0, 0.0);";
            goto LAB_00073930;
        }
    } else {
        if (((flags & 0x201) == 0x201) && ((flags & 0xe000) != 0)) {
            pcVar5 = "vec3 WorldNormal = normalize(vec3(WorldPos.xy - CameraPosition.xy, 0.0001)) * 0.85;";
        } else if (uVar2 == 0) {
            pcVar5 = "vec3 WorldNormal = (ObjMatrix * vec4(Normal,0.0)).xyz;";
        } else {
            pcVar5 = "vec3 WorldNormal = mat3(ObjMatrix) * (Normal * mat3(BoneToLocal));";
        }
        LAB_00073930:
        snprintf(acStack_102c, 0x200, "%s", pcVar5);
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if (uVar3 != 0) {
        snprintf(acStack_102c, 0x200,
                 "Out_FogAmt = clamp((length(WorldPos.xyz - CameraPosition.xyz) - FogDistances.x) * FogDistances.z, 0.0, 1.0);"
        );
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if (uVar7 != 0) {
        if ((int) (flags << 0xd) < 0) {
            pcVar5 = "TexCoord0.xy / TexCoord0.w";
        } else {
            pcVar5 = "TexCoord0 / 512.0";
            if (-1 < (int) (flags << 0xe)) {
                pcVar5 = "TexCoord0";
            }
        }
        if ((flags & 0x2000000) == 0) {
            pcVar6 = "Out_Tex0 = %s;";
        } else {
            pcVar6 = "Out_Tex0 = (NormalMatrix * vec3(%s, 1.0)).xy;";
        }
        snprintf(acStack_102c, 0x200, pcVar6, pcVar5);
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if (uVar9 != 0) {
        if (uVar1 != 0 && ngReflect) {
            // Use the actual world-space normal and viewing direction, independent of object scale.
            snprintf(acStack_102c, sizeof(acStack_102c),
                     "vec3 NG_EnvNormal=WorldNormal*inversesqrt(max(dot(WorldNormal,WorldNormal),0.00001));"
                     "vec3 NG_EnvView=CameraPosition-WorldPos.xyz;"
                     "NG_EnvView*=inversesqrt(max(dot(NG_EnvView,NG_EnvView),0.00001));"
                     "NG_Fresnel=pow(1.0-clamp(dot(NG_EnvNormal,NG_EnvView),0.0,1.0),5.0);");
        } else if (uVar1 != 0) {
            snprintf(acStack_102c, 0x200,
                     "NG_Fresnel = pow(1.0-clamp(dot(normalize(WorldNormal),normalize(CameraPosition-WorldPos.xyz)),0.0,1.0),3.0);");
        } else {
            snprintf(acStack_102c, 0x200, "NG_Fresnel = 0.18;");
        }
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "vec3 reflVector = normalize(WorldPos.xyz - CameraPosition.xyz);");
        strcat((char *)&vtxbuf, acStack_102c);
        if (ngPixelEnv) {
            strcat(vtxbuf, "NG_CoatNormal=NG_EnvNormal;NG_CoatView=NG_EnvView;");
        }
        if (uVar1 != 0 && ngReflect)
            snprintf(acStack_102c, 0x200, "reflVector=reflect(-NG_EnvView,NG_EnvNormal);");
        else
            snprintf(acStack_102c, 0x200,
                     "reflVector = reflVector - 2.0 * dot(reflVector, WorldNormal) * WorldNormal;");
        strcat((char *)&vtxbuf, acStack_102c);
        if ((int) (flags << 7) < 0) {
            pcVar5 = "Out_Refl = reflVector;";
        } else {
            pcVar5 = "Out_Tex1 = vec2(length(reflVector.xy), (reflVector.z * 0.5) + 0.25);";
        }
        snprintf(acStack_102c, 0x200, "%s", pcVar5);
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if ((flags & 0x100000) == 0) {
        pcVar5 = "GlobalColor";
    } else {
        snprintf(acStack_102c, 0x200,
                 "lowp vec4 InterpColor = mix(GlobalColor, Color2, ColorInterp);");
        strcat((char *)&vtxbuf, acStack_102c);
        pcVar5 = "InterpColor";
    }
    uVar7 = uVar8 >> 0xd ^ 1;
    if (uVar1 == 0) {
        if (uVar4 == 0) goto LAB_00073bca;
        snprintf(acStack_102c, 0x200, "Out_Color = %s;", pcVar5);
    } else {
        snprintf(acStack_102c, 0x200, "vec3 Out_LightingColor;");
        strcat((char *)&vtxbuf, acStack_102c);
        if ((int) (flags << 0x1c) < 0) {
            if ((int) (flags << 0x16) < 0) {
                pcVar6 = "Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * 1.5;";
                goto LAB_00073af8;
            }
            snprintf(acStack_102c, 0x200,
                     "Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * 1.5 + %s.xyz;",
                     pcVar5);
        } else {
            pcVar6 =
                    "Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz * 1.5 + MaterialEmissive.xyz;";
            LAB_00073af8:
            snprintf(acStack_102c, 0x200, "%s", pcVar6);
        }
        strcat((char *)&vtxbuf, acStack_102c);
        if ((flags & 0xe000) != 0) {
            if (uVar8 != 0) {
                if (!useBacklight) {
                    pcVar6 =
                            "Out_LightingColor += max(dot(DirLightDirection, WorldNormal), 0.0) * DirLightDiffuseColor;";
                } else {
                    pcVar6 =
                            "Out_LightingColor += (max(dot(DirLightDirection, WorldNormal), 0.0) + max(dot(DirBackLightDirection, WorldNormal), 0.0)) * DirLightDiffuseColor;";
                }
                snprintf(acStack_102c, 0x200, "%s", pcVar6);
                strcat((char *)&vtxbuf, acStack_102c);
            }
            if ((int) (flags << 0x11) < 0) {
                snprintf(acStack_102c, 0x200,
                         "Out_LightingColor += max(dot(DirLight2Direction, WorldNormal), 0.0) * DirLight2DiffuseColor;"
                );
                strcat((char *)&vtxbuf, acStack_102c);
            }
            if ((int) (flags << 0x10) < 0) {
                snprintf(acStack_102c, 0x200,
                         "Out_LightingColor += max(dot(DirLight3Direction, WorldNormal), 0.0) * DirLight3DiffuseColor;"
                );
                strcat((char *)&vtxbuf, acStack_102c);
            }
        }
        if (ngLighting && uVar8 != 0 && !(flags & FLAG_COLOR_EMISSIVE)) {
            // Retain native timecycle/light uniforms; daylight contrast fades to zero at night.
            snprintf(acStack_102c, sizeof(acStack_102c),
                     "vec3 NG_Normal=WorldNormal*inversesqrt(max(dot(WorldNormal,WorldNormal),0.0001));"
                     "vec3 NG_Dir=DirLightDirection*inversesqrt(max(dot(DirLightDirection,DirLightDirection),0.0001));"
                     "float NG_SunSide=max(dot(NG_Dir,NG_Normal),0.0);"
                     "float NG_Day=smoothstep(0.035,0.48,dot(max(DirLightDiffuseColor,vec3(0.0)),vec3(0.2126,0.7152,0.0722)));"
                     "float NG_Warmth=clamp((DirLightDiffuseColor.r-DirLightDiffuseColor.b)*1.4,0.0,0.75);"
                     "float NG_Form=mix(0.86,1.045,smoothstep(0.0,1.0,NG_SunSide));"
                     "vec3 NG_Tint=mix(vec3(0.955,0.985,1.045),vec3(1.035,1.01,0.975),NG_SunSide);"
                     "NG_Tint*=mix(vec3(1.0),vec3(1.055,1.005,0.94),NG_Warmth*NG_SunSide);"
                     "vec3 NG_Night=mix(vec3(0.94,0.985,1.075),vec3(0.97,1.0,1.045),NG_SunSide);"
                     "vec3 NG_LightScale=mix(vec3(1.0),mix(NG_Night,NG_Form*NG_Tint,NG_Day),NG_A.y);");
            strcat((char *)&vtxbuf, acStack_102c);
        }
        if (uVar4 == 0) goto LAB_00073bca;
        if ((int)(flags << 0x1b) < 0) {
            snprintf(acStack_102c,0x200,
                     "Out_Color = vec4((Out_LightingColor.xyz + %s.xyz * 1.5) * MaterialDiffuse.xyz, (MaterialAmbient.w) * %s.w);"
                    ,pcVar5,pcVar5);
        }
        else {
            snprintf(acStack_102c,0x200,
                     "Out_Color = vec4(Out_LightingColor * MaterialDiffuse.xyz, MaterialAmbient.w * %s.w );"
                    ,pcVar5);
        }
        strcat((char *)&vtxbuf,acStack_102c);
        if (ngLighting && uVar8 != 0 && !(flags & (FLAG_COLOR_EMISSIVE | FLAG_ALPHA_MODULATE | FLAG_WATER))) {
            strcat(vtxbuf,"vec3 NG_Pos=max(Out_Color.rgb,vec3(0.0));"
                          "float NG_Peak=max(max(NG_Pos.r,NG_Pos.g),NG_Pos.b);"
                          "float NG_Shoulder=0.82+0.18*(1.0-exp(-max(NG_Peak-0.82,0.0)/0.18));"
                          "float NG_Headroom=min(1.0,NG_Shoulder/max(NG_Peak,0.0001));"
                          "Out_Color.rgb=mix(NG_Pos,NG_Pos*NG_Headroom,NG_A.y);");
        }
        snprintf(acStack_102c,0x200,"Out_Color = clamp(Out_Color, 0.0, 1.0);");
        strcat((char *)&vtxbuf,acStack_102c);
        // After the prelit addition and clamp, so overbright vertex colors cannot erase the shade contrast.
        if (ngLighting && uVar8 != 0 && !(flags & FLAG_COLOR_EMISSIVE)) {
            snprintf(acStack_102c,0x200,"Out_Color.rgb=clamp(Out_Color.rgb*NG_LightScale,0.0,1.0);");
            // The existing trailing strcat emits this statement once.
        }
    }
    strcat((char *)&vtxbuf, acStack_102c);
    LAB_00073bca:
    // Out_Spec is declared only for env-map + primary light. Initialize it on every path.
    // The former code had a missing snprintf argument and could use undeclared uniforms.
    if (uVar9 != 0 && uVar8 != 0) {
        if ((flags & FLAG_LIGHTING) && ngReflect) {
            snprintf(acStack_102c, sizeof(acStack_102c),
                     "vec3 NG_EnvSun=DirLightDirection*inversesqrt(max(dot(DirLightDirection,DirLightDirection),0.00001));"
                     "float NG_Spec=pow(clamp(dot(reflVector,NG_EnvSun),0.0,1.0),18.0);"
                     "Out_Spec=NG_Spec*DirLightDiffuseColor*(0.22+0.78*clamp(EnvMapCoefficient,0.0,1.0))*0.24*NG_B.z;");
        } else {
            // In the baseline the fragment never used Out_Spec (bitmask compared to 1).
            snprintf(acStack_102c, 0x200, "Out_Spec=vec3(0.0);");
        }
        strcat((char *)&vtxbuf, acStack_102c);
    }
    if ((flags & 0x80000) != 0) {
        snprintf(acStack_102c, 0x200,
                 "Out_WaterDetail = (Out_Tex0 * 4.0) + vec2(WaterSpecs.x * -0.3, WaterSpecs.x * 0.21);");
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "Out_WaterDetail2 = (Out_Tex0 * -8.0) + vec2(WaterSpecs.x * 0.12, WaterSpecs.x * -0.05);"
        );
        strcat((char *)&vtxbuf, acStack_102c);
        snprintf(acStack_102c, 0x200,
                 "Out_WaterAlphaBlend = distance(WorldPos.xy, CameraPosition.xy) * WaterSpecs.y;");
        strcat((char *)&vtxbuf, acStack_102c);
    }
    snprintf(acStack_102c, 0x200, "}");
    strcat((char *)&vtxbuf, acStack_102c);
    //Log("test gtasa vert: %s", g_libGTASA + 0x619294);
}

void BuildPixelSource(int flags) {
    const auto& graphics = NextGenGraphics::ShaderSettings();
    const bool ngLighting = true;
    const bool ngFog = true;
    const bool ngVehicle = !(flags & (FLAG_WATER | FLAG_SPHERE_XFORM));
    const bool ngWater = true;
    const bool ngPixelEnv = ngVehicle && (flags & FLAG_LIGHTING) && (flags & (FLAG_ENVMAP | FLAG_SPHERE_ENVMAP));
    uint uVar1;
    char *pcVar2;
    uint uVar3;
    uint uVar4;
    char acStack_102c[4096];
    int iStack_2c;

    snprintf(acStack_102c, 0x200, "#version 100\n");
    strcat((char *)&pxlbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, "precision mediump float;");
    strcat((char *)&pxlbuf, acStack_102c);
    EmitLiveUniforms(pxlbuf);
    uVar4 = flags & 0x20;
    if (uVar4 != 0) {
        snprintf(acStack_102c, 0x200, "uniform sampler2D Diffuse;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nvarying highp vec2 Out_Tex0;\n#else\nvarying mediump vec2 Out_Tex0;\n#endif\n");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    uVar1 = flags & 0x1000040;
    if (uVar1 == 0) {
        if ((int) (flags << 0xf) < 0) {
            snprintf(acStack_102c, 0x200, "uniform sampler2D EnvMap;");
            strcat((char *)&pxlbuf, acStack_102c);
            pcVar2 = "uniform float DetailTiling;";
            goto LAB_00072780;
        }
    } else {
        snprintf(acStack_102c, 0x200, "uniform sampler2D EnvMap;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform lowp float EnvMapCoefficient;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump float NG_Fresnel;");
        strcat((char *)&pxlbuf, acStack_102c);
        if (ngPixelEnv) {
            strcat(pxlbuf, "varying mediump vec3 NG_CoatNormal;varying mediump vec3 NG_CoatView;");
        }
        if (!(flags & FLAG_SPHERE_ENVMAP)) {
            pcVar2 = "varying mediump vec2 Out_Tex1;";
        } else {
            pcVar2 = "varying mediump vec3 Out_Refl;";
        }
        LAB_00072780:
        snprintf(acStack_102c, 0x200, "%s", pcVar2);
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if ((flags & 0x400) != 0) {
        snprintf(acStack_102c, 0x200, "varying mediump float Out_FogAmt;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform lowp vec3 FogColor;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "uniform sampler2D FogMap;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying lowp vec4 Out_ClipSpace;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if ((flags & 0x12) != 0) {
        snprintf(acStack_102c, 0x200, "varying lowp vec4 Out_Color;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if ((flags & 4) != 0) {
        snprintf(acStack_102c, 0x200, "uniform lowp float AlphaModulate;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    uVar3 = flags & 0x80000;
    if (uVar3 != 0) {
        strcat(pxlbuf,"uniform highp vec4 NG_WaterSky;uniform highp vec4 NG_WaterSun;");
        if ((flags & FLAG_LIGHTING) && (flags & FLAG_LIGHT1))
            strcat(pxlbuf,"uniform highp vec3 DirLightDirection;uniform lowp vec3 DirLightDiffuseColor;");
        snprintf(acStack_102c, 0x200, "varying mediump vec2 Out_WaterDetail;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying highp vec2 NG_WaterPhase;varying highp vec3 NG_WaterView;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump vec2 Out_WaterDetail2;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "varying mediump float Out_WaterAlphaBlend;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if ((flags & FLAG_LIGHT1) != 0 && uVar1 != 0) {
        snprintf(acStack_102c, 0x200, "varying lowp vec3 Out_Spec;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    // Clear-coat: preserve coherent reflections at every quality tier.
    // A narrow filter on high tiers reduces aliasing without turning paint matte.
    if (ngVehicle && (flags & (FLAG_ENVMAP | FLAG_SPHERE_ENVMAP))) {
        strcat(pxlbuf, "vec3 NG_GlossMap(vec2 uv){"
                       "vec3 c=texture2D(EnvMap,uv,0.0).rgb;"
                       "if(NG_B.x<2.5)return c;"
                       "vec2 d=vec2(0.0025,0.0025);"
                       "vec3 x=texture2D(EnvMap,uv+d,0.0).rgb;"
                       "vec3 y=texture2D(EnvMap,uv-d,0.0).rgb;"
                       "if(NG_B.x<3.5)return c*0.8+(x+y)*0.1;"
                       "vec2 e=vec2(d.x,-d.y);"
                       "return c*0.72+(x+y+texture2D(EnvMap,uv+e,0.0).rgb+texture2D(EnvMap,uv-e,0.0).rgb)*0.07;}");
        strcat(pxlbuf, "vec3 NG_GlossCoat(vec3 paint,vec3 env,float mat,float edge,float cap,float opacity){"
                       "paint=clamp(paint,0.0,1.0);env=clamp(env,0.0,1.0);"
                       "float lum=dot(env,vec3(0.2126,0.7152,0.0722));"
                       "env=mix(vec3(lum),env,0.88);"
                       "float paintLum=dot(paint,vec3(0.2126,0.7152,0.0722));"
                       "float fresnel=0.30+0.70*clamp(edge,0.0,1.0);"
                       "float a=cap*(0.43+0.25*mat+0.32*fresnel);"
                       "a*=mix(0.55,1.0,clamp(opacity,0.0,1.0));"
                       "a*=1.0-0.35*smoothstep(0.55,0.95,paintLum);"
                       "return clamp(mix(paint,env,a),0.0,1.0);}");
    }
    snprintf(acStack_102c, 0x200, "void main() {");
    strcat((char *)&pxlbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, (flags & FLAG_WATER) ? "highp vec4 fcolor;" : ngPixelEnv ? "mediump vec4 fcolor;" : "lowp vec4 fcolor;");
    strcat((char *)&pxlbuf, acStack_102c);
    if (ngPixelEnv) {
        strcat(pxlbuf,
            "vec3 NG_N=NG_CoatNormal*inversesqrt(max(dot(NG_CoatNormal,NG_CoatNormal),0.0001));"
            "vec3 NG_V=NG_CoatView*inversesqrt(max(dot(NG_CoatView,NG_CoatView),0.0001));"
            "vec3 NG_CoatR=reflect(-NG_V,NG_N);"
            "float NG_NoV=clamp(dot(NG_N,NG_V),0.0,1.0);"
            "float NG_Edge=pow(1.0-NG_NoV,5.0);");
    }
    if ((flags & 0x400) != 0) {
        snprintf(acStack_102c, 0x200,
                 "lowp vec2 ndc = (Out_ClipSpace.xy/Out_ClipSpace.w) / 2.0 + 0.5;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "lowp vec2 fogTexCoords = vec2(ndc.x, ndc.y);");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "lowp vec4 fogColorNew = texture2D(FogMap, fogTexCoords);");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if (uVar4 == 0) {
        if ((flags & 0x12) == 0) {
            pcVar2 = "fcolor = 0.0;";
        } else {
            pcVar2 = "fcolor = Out_Color;";
        }
        LAB_00072a7e:
        snprintf(acStack_102c, 0x200, "%s", pcVar2);
        LAB_00072a90:
        strcat((char *)&pxlbuf, acStack_102c);
    } else {
        // Apply detail to opaque and alpha-tested cutouts (signs/fences/vegetation).
        // Keep blended/water/spherical materials on their conservative path.
        const bool liveDetail = !(flags & (FLAG_ALPHA_MODULATE | FLAG_WATER | FLAG_SPHERE_XFORM));
        snprintf(acStack_102c, sizeof(acStack_102c), "lowp vec4 diffuseColor = texture2D(Diffuse, Out_Tex0, %s);",
                 liveDetail ? "clamp(NG_A.z,-2.0,0.5)" : "-0.5");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "lowp vec4 newDiffuseColor = diffuseColor;");
        strcat((char *)&pxlbuf, acStack_102c);
        snprintf(acStack_102c, 0x200, "fcolor = newDiffuseColor;");
        strcat((char *)&pxlbuf, acStack_102c);
        if ((flags & 0x12) == 0) {
            if (uVar3 == 0) goto joined_r0x00072a98;
            pcVar2 = "fcolor.a += Out_WaterAlphaBlend;";
            goto LAB_00072a7e;
        }
        if ((int) (flags << 0xf) < 0) {
            if (uVar3 != 0) {
                snprintf(acStack_102c, 0x200,
                         "float waterDetail = texture2D(EnvMap, Out_WaterDetail, -1.0).x + texture2D(EnvMap, Out_WaterDetail2, -1.0).x;"
                );
                strcat((char *)&pxlbuf, acStack_102c);
                snprintf(acStack_102c, 0x200,
                         "fcolor *= vec4(Out_Color.xyz * mix(waterDetail*1.1,0.78+0.30*waterDetail,clamp(NG_B.y,0.0,1.0)*step(0.0,NG_WaterSky.w)), Out_Color.w);");
                strcat((char *)&pxlbuf, acStack_102c);
                snprintf(acStack_102c, 0x200, "fcolor.a += Out_WaterAlphaBlend;");
                strcat((char *)&pxlbuf, acStack_102c);
                goto joined_r0x00072a98;
            }
            snprintf(acStack_102c, 0x200,
                     "fcolor *= vec4(Out_Color.xyz * texture2D(EnvMap, Out_Tex0.xy * DetailTiling, -0.5).xyz * 2.0, Out_Color.w);"
            );
            goto LAB_00072a90;
        }
        snprintf(acStack_102c, 0x200, "fcolor *= Out_Color;");
        strcat((char *)&pxlbuf, acStack_102c);
        if (uVar3 != 0) {
            snprintf(acStack_102c, 0x200, "fcolor.a += Out_WaterAlphaBlend;");
            goto LAB_00072a90;
        }
    }
    joined_r0x00072a98:
    if ((flags & FLAG_ENVMAP) && !(flags & FLAG_SPHERE_ENVMAP)) {
        if (ngVehicle) {
            if (ngPixelEnv) {
                strcat(pxlbuf,"vec2 NG_UV=vec2(length(NG_CoatR.xy),NG_CoatR.z*0.5+0.25);");
            } else {
                strcat(pxlbuf,"vec2 NG_UV=Out_Tex1;");
            }
            snprintf(acStack_102c, sizeof(acStack_102c),
                "if(NG_A.x>0.0)fcolor.rgb=NG_GlossCoat(fcolor.rgb,NG_GlossMap(NG_UV),clamp(EnvMapCoefficient,0.0,1.0),%s,NG_A.x,fcolor.a);",
                ngPixelEnv ? "NG_Edge" : "clamp(NG_Fresnel,0.0,1.0)");
        } else {
            snprintf(acStack_102c, 0x200,
                "fcolor.xyz = mix(fcolor.xyz, texture2D(EnvMap, Out_Tex1).xyz, EnvMapCoefficient);");
        }
        strcat(pxlbuf, acStack_102c);
    }
    if (flags & FLAG_SPHERE_ENVMAP) {
        snprintf(acStack_102c, sizeof(acStack_102c),
            "vec3 NG_R=%s;"
            "vec2 ReflPos=NG_R.xy*inversesqrt(max(dot(NG_R.xy,NG_R.xy),0.00001))*(NG_R.z*0.5+0.5);"
            "ReflPos=ReflPos*0.5+0.5;", ngPixelEnv ? "NG_CoatR" :
            "Out_Refl*inversesqrt(max(dot(Out_Refl,Out_Refl),0.00001))");
        strcat(pxlbuf, acStack_102c);
        if (ngVehicle) {
            snprintf(acStack_102c, sizeof(acStack_102c),
                "if(NG_A.x>0.0)fcolor.rgb=NG_GlossCoat(fcolor.rgb,NG_GlossMap(ReflPos),clamp(EnvMapCoefficient,0.0,1.0),%s,NG_A.x,fcolor.a);",
                ngPixelEnv ? "NG_Edge" : "clamp(NG_Fresnel,0.0,1.0)");
            strcat(pxlbuf, acStack_102c);
        } else {
            strcat(pxlbuf,"mediump vec4 ReflTexture=texture2D(EnvMap,ReflPos);"
                         "fcolor.rgb=mix(fcolor.rgb,ReflTexture.rgb,EnvMapCoefficient+0.1);"
                         "fcolor.w+=ReflTexture.b*0.125;");
        }
    }
    if ((flags & FLAG_WATER) != 0 && ngWater) {
        // Keep native colour/alpha, shore fade and fog. Reflection is an analytic
        // sky gradient, not a scene capture or reuse of the wave/detail map.
        const char* sky = (flags & FLAG_FOG) ? "FogColor.rgb" :
                          ((flags & (FLAG_LIGHTING | FLAG_COLOR)) ? "Out_Color.rgb" : "fcolor.rgb");
        const bool hasLight = (flags & FLAG_LIGHTING) && (flags & FLAG_LIGHT1);
        snprintf(acStack_102c,sizeof(acStack_102c),
            "if(NG_B.y>0.001&&NG_WaterSky.w>=0.0){"
            "highp vec3 V=NG_WaterView*inversesqrt(max(dot(NG_WaterView,NG_WaterView),0.0001));"
            "highp vec2 p=NG_WaterPhase;"
            "highp vec2 slope=vec2(0.070*cos(p.x)-0.041*cos(p.y),0.052*cos(p.x)+0.082*cos(p.y));"
            "if(NG_B.x>=2.5)slope+=0.017*vec2(cos(p.x*2.0+p.y),sin(p.y*2.0-p.x));"
            "if(NG_B.x>=3.5)slope+=0.009*vec2(sin(p.x*3.0-p.y),cos(p.y*3.0+p.x));"
            "slope*=mix(0.45,1.0,clamp(NG_B.y,0.0,1.0));"
            "highp vec3 N=normalize(vec3(-slope,1.0));"
            "highp vec3 R=reflect(-V,N);"
            "float nv=clamp(dot(N,V),0.0,1.0);"
            "float fres=0.035+0.965*pow(1.0-nv,4.0);"
            "vec3 horizon=clamp(%s,0.0,1.0);"
            "vec3 zenith=NG_WaterSky.w>0.5?clamp(NG_WaterSky.rgb,0.0,1.0):mix(horizon,horizon*vec3(0.70,0.88,1.12),0.75);"
            "vec3 reflected=mix(horizon,zenith,smoothstep(0.0,0.85,max(R.z,0.0)));"
            "vec3 base=clamp(fcolor.rgb,0.0,1.0);"
            "float reflectAmount=(0.12+0.73*fres)*NG_B.y*smoothstep(-0.08,0.025,V.z);"
            "vec3 water=mix(base,reflected,clamp(reflectAmount,0.0,0.85));"
            "highp vec3 L=NG_WaterSun.xyz;float light=NG_WaterSun.w;"
            "%s"
            "if(light>0.001){"
            "L*=inversesqrt(max(dot(L,L),0.0001));"
            "float s=clamp(dot(R,L),0.0,1.0);"
            "float spec=(0.38*pow(s,38.0)+0.62*pow(s,110.0))*light*NG_B.y;"
            "vec3 tint=mix(vec3(1.0,0.70,0.42),vec3(1.0,0.96,0.86),smoothstep(0.0,0.5,L.z));"
            "if(light<0.13&&NG_WaterSky.w>0.5)tint=vec3(0.65,0.79,1.0);"
            "water+=(1.0-water)*tint*clamp(spec,0.0,0.82);"
            "}fcolor.rgb=clamp(water,0.0,1.0);}",sky,
            hasLight ? "if(NG_WaterSky.w<0.5){L=DirLightDirection;light=clamp(max(max(DirLightDiffuseColor.r,DirLightDiffuseColor.g),DirLightDiffuseColor.b),0.0,1.0)*step(0.0,L.z);}" : "");
        strcat(pxlbuf,acStack_102c);
    }
    if (ngVehicle && (flags & (FLAG_ENVMAP | FLAG_SPHERE_ENVMAP)) && (flags & FLAG_LIGHT1)) {
        snprintf(acStack_102c, 0x200, "fcolor.rgb=clamp(fcolor.rgb+clamp(Out_Spec,0.0,1.0)*(1.0-clamp(fcolor.rgb,0.0,1.0)),0.0,1.0);");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if (ngFog && (flags & FLAG_FOG) != 0) {
        // Use the engine's dynamic distance and fog colour; never apply fog twice.
        snprintf(acStack_102c, 0x200,
                 "float NG_Fog=clamp(Out_FogAmt,0.0,1.0);"
                 "NG_Fog=mix(NG_Fog,smoothstep(0.0,1.0,NG_Fog),0.45);"
                 "fcolor.rgb=mix(fcolor.rgb,FogColor.rgb,clamp(NG_Fog*NG_A.w,0.0,1.0));");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    if ((int) (flags << 5) < 0) {
        snprintf(acStack_102c, 0x200, "fcolor.xyz += fcolor.xyz * 0.5;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    snprintf(acStack_102c, 0x200, "gl_FragColor = fcolor;");
    strcat((char *)&pxlbuf, acStack_102c);
    if ((flags & 1) == 0) goto LAB_00072d64;
    snprintf(acStack_102c, 0x200, "/*ATBEGIN*/");
    strcat((char *)&pxlbuf, acStack_102c);
    if ((*(int *) (g_libGTASA + (VER_x32 ? 0x5ddd30:0x85DC6C)) == 9) && (uVar4 != 0)) {
        if ((flags & 0x800) != 0) {
            pcVar2 = "if (diffuseColor.a < 0.8) { discard; }";
            goto LAB_00072cce;
        }
        if (-1 < (int) (flags << 0x16)) {
            pcVar2 = "if (diffuseColor.a < 0.2) { discard; }";
            goto LAB_00072cce;
        }
        snprintf(acStack_102c, 0x200, "gl_FragColor.a = Out_Color.a;");
        strcat((char *)&pxlbuf, acStack_102c);
        pcVar2 = "if (diffuseColor.a < 0.5) { discard; }";
        LAB_00072d34:
        snprintf(acStack_102c, 0x200, "%s", pcVar2);
    } else {
        if ((flags & 0x800) == 0) {
            if ((int) (flags << 0x16) < 0) {
                snprintf(acStack_102c, 0x200, "if (gl_FragColor.a < 0.5) { discard; }");
                strcat((char *)&pxlbuf, acStack_102c);
                pcVar2 = "gl_FragColor.a = Out_Color.a;";
                goto LAB_00072d34;
            }
            pcVar2 = "if (gl_FragColor.a < 0.2) { discard; }";
        } else {
            pcVar2 = "if (gl_FragColor.a < 0.8) { discard; }";
        }
        LAB_00072cce:
        snprintf(acStack_102c, 0x200, "%s", pcVar2);
    }
    strcat((char *)&pxlbuf, acStack_102c);
    snprintf(acStack_102c, 0x200, "/*ATEND*/");
    strcat((char *)&pxlbuf, acStack_102c);
    LAB_00072d64:
    if ((flags & 4) != 0) {
        snprintf(acStack_102c, 0x200, "gl_FragColor.a *= AlphaModulate;");
        strcat((char *)&pxlbuf, acStack_102c);
    }
    snprintf(acStack_102c, 0x200, "}");
    strcat((char *)&pxlbuf, acStack_102c);
    //Log("test gtasa pix: %s",g_libGTASA + 0x617290);
}

int RQShader::BuildSource(int flags, char **pxlsrc, char **vtxsrc) {
    static std::atomic<bool> started{false};
    if (!started.exchange(true))
        __android_log_print(ANDROID_LOG_INFO, "NEXTGEN_GRAPHICS", "V3.0 celestial and water / clear coat active");
    const auto& graphics = NextGenGraphics::ShaderSettings();
    if (graphics.enabled && graphics.profile != NextGenGraphics::GraphicsProfile::Original) {
        static std::atomic<bool> loggedWater{false}, loggedEnv{false}, loggedSphere{false}, loggedFog{false};
        if ((flags & FLAG_WATER) && graphics.water && !loggedWater.exchange(true))
            __android_log_print(ANDROID_LOG_INFO, "NEXTGEN_GRAPHICS", "V3.0 water shader generated flags=0x%x", flags);
        if (graphics.vehicleMaterials && (flags & FLAG_LIGHTING) && !(flags & (FLAG_WATER | FLAG_SPHERE_XFORM))) {
            if ((flags & FLAG_SPHERE_ENVMAP) && !loggedSphere.exchange(true))
                __android_log_print(ANDROID_LOG_INFO, "NEXTGEN_GRAPHICS", "V2.9 gloss SPHERE_ENVMAP generated flags=0x%x profile=%d", flags, int(graphics.profile));
            else if ((flags & FLAG_ENVMAP) && !(flags & FLAG_SPHERE_ENVMAP) && !loggedEnv.exchange(true))
                __android_log_print(ANDROID_LOG_INFO, "NEXTGEN_GRAPHICS", "V2.9 gloss ENVMAP generated flags=0x%x profile=%d", flags, int(graphics.profile));
        }
        if ((flags & FLAG_FOG) && graphics.atmosphericFog && !loggedFog.exchange(true))
            __android_log_print(ANDROID_LOG_INFO, "NEXTGEN_GRAPHICS", "RQShader fog variant flags=0x%x", flags);
    }
    pxlbuf[0] = '\0';
    vtxbuf[0] = '\0';

    BuildPixelSource(flags);
    BuildVertexSource(flags);

    *pxlsrc = pxlbuf;
    *vtxsrc = vtxbuf;

    return 1;
}

void RQShader::InjectHooks()
{
    Log(OBFUSCATE("RQShader::InjectHooks()"));

    CHook::RET("_ZN18CAEFireAudioEntity16UpdateParametersEP8CAESounds");
    CHook::NOP(g_libGTASA + (VER_x32 ? 0x3FCD8C : 0x4E0554), 2);

    CHook::Redirect("_ZN8RQShader11BuildSourceEjPPKcS2_", &RQShader::BuildSource);
}
