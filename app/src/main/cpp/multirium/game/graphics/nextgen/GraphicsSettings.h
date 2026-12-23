#pragma once
#include <cstdint>
#include <algorithm>

namespace NextGenGraphics {
enum class GraphicsProfile : int { Original = 0, Low = 1, Medium = 2, High = 3, Ultra = 4 };
struct GraphicsSettings {
    GraphicsProfile profile = GraphicsProfile::Medium;
    int effectsQuality = 2; // Menu id 0. Native GTA visuals remain High.
    bool enabled = true;
    bool worldLighting = true;
    bool atmosphericFog = true;
    bool vehicleMaterials = true;
    bool softShadows = true;
    bool water = true;
    bool postProcess = false; // Opt-in on device via /gfxon or settings.ini.
    bool bloom = true;
    bool colorGrading = true;
    bool toneMapping = true;
    bool fxaa = true;
    bool sharpening = false;
    int fpsLimit = 0; // existing FPS menu is authoritative
    int reflectionStrength = 100;
    int lightingStrength = 100;
    int fogStrength = 100;
    int gradeStrength = 0;
    int fxaaStrength = 0;
    int textureDetail = 100;
    int celestialStrength = 100;
    int waterStrength = 100;
    bool skyEnabled = true;
    bool skySmooth = true;
    int skyResolution = 4096;
    int skyPanorama = 0;
};
// Separate cost tier from the lighting/material pipeline. High leaves the selected
// NextGen profile unchanged. Never select the legacy GTA low/medium shader path.
inline GraphicsProfile CoatSamplingProfile(const GraphicsSettings& s) {
    if (s.profile == GraphicsProfile::Original || s.effectsQuality >= 3) return s.profile;
    if (s.effectsQuality <= 1) return GraphicsProfile::Low;
    return s.profile > GraphicsProfile::Medium ? GraphicsProfile::Medium : s.profile;
}
inline float EffectsReflectionScale(const GraphicsSettings& s) {
    // Quality controls sampling cost, not the material's visual strength.
    return 1.0f;
}
// Texture detail is independent of the effects/coat sampling tier.
// Preserve derivative-based mip selection and anisotropic filtering.
inline float DiffuseMipBias(const GraphicsSettings& s) {
    return 0.5f - 0.015f * std::clamp(s.textureDetail, 0, 100);
}
// A stable shader layout: these eight floats may change while a program is linked.
struct LiveValues { float a[4], b[4]; };
inline LiveValues MakeLiveValues(const GraphicsSettings& s) {
    const int p = static_cast<int>(s.profile);
    const float cap = 0.56f; // consistent clear-coat response on all quality tiers
    const float refl = s.enabled && p>0 && s.vehicleMaterials ? s.reflectionStrength / 100.0f : 0.0f;
    return {{cap * refl * EffectsReflectionScale(s),
             s.enabled && p>0 && s.worldLighting ? s.lightingStrength / 100.0f : 0.0f,
             DiffuseMipBias(s),
             s.enabled && s.atmosphericFog ? s.fogStrength / 100.0f : 0.0f},
            {static_cast<float>(CoatSamplingProfile(s)), s.enabled && p>0 && s.water ? s.waterStrength / 100.0f : 0.0f, // live water strength, same appearance at each tier
             refl, 1.0f}};
}
// Snapshot produced on the game thread, consumed only in the existing RQ GL path.
// sky.w is the validity marker; sun.w is directional highlight intensity.
struct WaterFrame { float sky[4]{}, sun[4]{}; };
void PublishWaterFrame(const WaterFrame& frame);
WaterFrame GetWaterFrame();
uint64_t WaterRevision();
uint64_t LiveRevision();
bool LiveShaderBridgeReady();
// Startup settings are retained ONLY for GLSL fallback values, not structural options.
// The render thread updates linked programs using live uniform values.
GraphicsSettings Settings();
const GraphicsSettings& ShaderSettings();
bool ApplyMenuParam(int id, int value);
}
