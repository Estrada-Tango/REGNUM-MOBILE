//
// Created by x1y2z on 20.09.2023.
//

#include "TimeCycle.h"
#include "vendor/armhook/patch.h"
#include "Shadows.h"
#include "SimpleTransform.h"
#include "Camera.h"
#include "game/graphics/nextgen/GraphicsSettings.h"
#include "game/graphics/nextgen/Atmosphere.h"
#include "game/graphics/nextgen/Celestial.h"
#include "game/core/Clock.h"
#include "game/core/game.h"
#include "game/renderer/Weather.h"
#include <algorithm>
#include <cmath>

static uint8 gTimecycleHours[]      = { 5, 6, 7, 12, 19, 20, 22, 24 };
static uint8 gTimecycleStartHours[] = { 30, 30, 30, 50, 60, 60, 50, 35 };
//int &TunnelWeather = *(int*)0x8CDEE0; // 9 = WEATHER_FOGGY_SF, unchanged

void CTimeCycle::InjectHooks() {

    CHook::Redirect("_ZN10CTimeCycle6UpdateEv", &CTimeCycle::Update);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x00676BB8 : 0x84B7D0), &CTimeCycle::m_CurrentColours);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x006770C0 : 0x84C1D0), &CTimeCycle::m_BelowHorizonGrey);
}

void CTimeCycle::Update()
{
    CCamera& TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));

    CSimpleTransform * p_m_transform = &TheCamera.m_placement;
    if (TheCamera.m_matrix)
        p_m_transform = (CSimpleTransform *) &TheCamera.m_matrix->m_pos.x; // SA: tx
    CTimeCycle::CalcColoursForPoint(p_m_transform->m_vPosn, &CTimeCycle::m_CurrentColours);
    // The native timecycle has just populated a fresh colour set. Modify only
    // outdoor ambient and horizon, never accumulate tint or change streaming.
    const auto graphics = NextGenGraphics::Settings();
    // The native DoSunAndMoon uses a 16-entry array of 3-float directions.
    // Resolve only exported symbols; if absent, omit the water glint.
    auto& colors=CTimeCycle::m_CurrentColours;
    const auto celestial=NextGenGraphics::CelestialAt(CClock::GetMinutesToday(),CClock::GetGameClockDays(),CWeather::Rain,CWeather::Foggyness,CWeather::CloudCoverage);
    const bool outdoor=CGame::CanSeeOutSideFromCurrArea() && CWeather::UnderWaterness<1 && CWeather::InTunnelness<0.5f;
    NextGenGraphics::WaterFrame wf{};
    if(!outdoor) wf.sky[3]=-1.0f;
    if(outdoor && graphics.enabled && graphics.profile!=NextGenGraphics::GraphicsProfile::Original) {
        wf.sky[0]=std::clamp(colors.m_nSkyTopRed/255.0f,0.0f,1.0f);
        wf.sky[1]=std::clamp(colors.m_nSkyTopGreen/255.0f,0.0f,1.0f);
        wf.sky[2]=std::clamp(colors.m_nSkyTopBlue/255.0f,0.0f,1.0f); wf.sky[3]=1.0f;
        if(CHook::gloslib) {
            static const auto* index=reinterpret_cast<const uint32_t*>(GlossSymbol(CHook::gloslib,"_ZN10CTimeCycle20m_CurrentStoredValueE",nullptr));
            static const auto* directions=reinterpret_cast<const float*>(GlossSymbol(CHook::gloslib,"_ZN10CTimeCycle13m_VectorToSunE",nullptr));
            if(index && directions && *index<16) {
                const float* d=directions+3*(*index); float x=d[0],y=d[1],z=d[2];
                if(NextGenGraphics::NormaliseSun(x,y,z) && z>0.0f) {
                    wf.sun[0]=x;wf.sun[1]=y;wf.sun[2]=z;
                    wf.sun[3]=celestial.visibility*NextGenGraphics::AtmosphereSmooth(z*12.0f);
                }
            }
        }
        // Night reflection uses the same fixed world direction as the sky moon.
        if(wf.sun[3]<0.001f && celestial.moon>0.01f) {
            wf.sun[0]=0.0f;wf.sun[1]=-0.8762f;wf.sun[2]=0.4819f;wf.sun[3]=celestial.moon*0.11f*(0.5f-0.5f*std::cos(celestial.phase*6.2831853f));
        }
        // DoSunAndMoon reads this native radius and RGB every frame. Preserve
        // its occlusion and position instead of adding a second artificial sun.
        const float strength=graphics.celestialStrength/100.0f;
        const float sunGain=strength*celestial.visibility;
        if(std::isfinite(colors.m_fSunSize) && colors.m_fSunSize>0.0f)
            colors.m_fSunSize*=1.0f+sunGain*(0.18f+0.16f*celestial.twilight);
        auto glow=[&](uint16& channel,float boost){
            const float c=std::clamp(float(channel)/255.0f,0.0f,1.0f);
            channel=static_cast<uint16>(std::lround(255.0f*std::clamp(c+(1.0f-c)*boost*sunGain,0.0f,1.0f)));
        };
        glow(colors.m_nSunCoreRed,0.16f);glow(colors.m_nSunCoreGreen,0.10f);glow(colors.m_nSunCoreBlue,0.04f*(1.0f-celestial.twilight));
        glow(colors.m_nSunCoronaRed,0.20f);glow(colors.m_nSunCoronaGreen,0.14f);glow(colors.m_nSunCoronaBlue,0.05f*(1.0f-celestial.twilight));
    }
    NextGenGraphics::PublishWaterFrame(wf);
    if (!graphics.enabled || graphics.profile == NextGenGraphics::GraphicsProfile::Original ||
        !outdoor) return;
    const auto at=NextGenGraphics::AtmosphereAt(CClock::GetMinutesToday(),CWeather::Rain,CWeather::Foggyness);
    auto& c = CTimeCycle::m_CurrentColours;
    if (graphics.worldLighting && graphics.lightingStrength>0) {
        const float strength=graphics.lightingStrength/100.0f;
        const float night=1.0f-at.daylight;
        const float warm=at.twilight*(1.0f-0.65f*at.wet);
        // Retain native brightness and local lights; gently shift colour balance.
        const float r=1.0f+strength*(0.035f*warm-0.065f*night);
        const float g=1.0f-strength*0.025f*night;
        const float b=1.0f+strength*(0.075f*night-0.035f*warm);
        auto tint=[&](float& red,float& green,float& blue){
            if(std::isfinite(red)&&std::isfinite(green)&&std::isfinite(blue)) {
                red*=r; green*=g; blue*=b;
            }
        };
        tint(c.m_fAmbientRed,c.m_fAmbientGreen,c.m_fAmbientBlue);
        tint(c.m_fAmbientRed_Obj,c.m_fAmbientGreen_Obj,c.m_fAmbientBlue_Obj);
    }
    if (graphics.atmosphericFog && graphics.fogStrength>0) {
        const float amount=graphics.fogStrength/100.0f;
        if (std::isfinite(c.m_fFogStart) && std::isfinite(c.m_fFarClip) && c.m_fFogStart>0.0f && c.m_fFarClip>c.m_fFogStart) {
            c.m_fFogStart=std::min(c.m_fFogStart,std::max(c.m_fFarClip*0.35f,c.m_fFogStart*(1.0f-(0.12f+0.08f*at.wet+0.04f*at.twilight)*amount)));
        }
        // A restrained chroma-only shift keeps the horizon in the same palette
        // as native distance fog and the panoramic sky. No new light source.
        const float warm=at.twilight*(1.0f-at.wet), night=1.0f-at.daylight;
        const float mixAmount=amount*0.18f;
        auto shift=[&](uint16& channel,float delta){channel=static_cast<uint16>(std::lround(std::clamp(float(channel)+delta*mixAmount,0.0f,255.0f)));};
        shift(c.m_nSkyBottomRed, 18.0f*warm-12.0f*night);
        shift(c.m_nSkyBottomGreen, 7.0f*warm-3.0f*night);
        shift(c.m_nSkyBottomBlue, -14.0f*warm+17.0f*night);
    }
}

void CTimeCycle::CalcColoursForPoint(CVector point, CColourSet* set) {
    return CHook::CallFunction<void>("_ZN10CTimeCycle19CalcColoursForPointE7CVectorP10CColourSet", point, set);
}