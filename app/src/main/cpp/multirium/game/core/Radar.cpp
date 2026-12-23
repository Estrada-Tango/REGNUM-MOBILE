//
// Created by viski on 10.04.2025.
//

#include "Radar.h"
#include "net/netgame.h"
#include "World.h"
#include "game/custom/GPS.h"

extern CNetGame* pNetGame;
extern CGame* pGame;

float CRadar::m_fMapZoom = 2.0f;
float CRadar::m_fMapOffsetX;
float CRadar::m_fMapOffsetY;
float CRadar::m_radarRange = 350.0; // from CRadar::Init
bool CRadar::m_bMenuMapActive;

float CRadar::cachedCos;
float CRadar::cachedSin;

RadarLocalUsage gRadarTexUsage[196];
RwTexture* gRadarTextures[196];

void CRadar::Initialise() {
        memset(gRadarTextures, 0, sizeof(gRadarTextures));
        *(uint64_t *)&gRadarTexUsage[0].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[8].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[16].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[24].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[32].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[40].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[48].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[56].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[64].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[72].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[80].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[88].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[96].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[104].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[112].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[120].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[128].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[136].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[144].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[152].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[160].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[168].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[176].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[184].bUsed = 0;
        *(uint64_t *)&gRadarTexUsage[192].bUsed = 0;
}

CVector2D CRadar::GetMapFullscreenPosFromRadarSpace(const CVector2D *posInput) {
    CVector2D result;

    float v1 = (float)(CRadar::m_fMapZoom * (float)((float)RsGlobal->screenWidth / 14.0)) * 14.0;
    float v2 = (float)(v1 - (float)RsGlobal->screenWidth) * -0.5;
    float v3 = v2 + (float)(CRadar::m_fMapOffsetY * CRadar::m_fMapZoom);
    float v4 = (float)((float)((float)((float)(posInput->x * CRadar::m_radarRange) + 3500.0) / 7000.0) * v1)
         + (float)(v2 + (float)(CRadar::m_fMapOffsetX * CRadar::m_fMapZoom));
    float v5 = (float)((float)((float)(7000.0 - (float)((float)(posInput->y * CRadar::m_radarRange) + 3500.0)) / 7000.0) * v1)
         + v3;
    result.y = v5;
    result.x = v4;
    return result;
}

void CRadar::CalculateCachedSinCos()
{
    if ( CRadar::m_bMenuMapActive ) {
        CRadar::cachedSin = 0.0;
        CRadar::cachedCos = 1.0;
    } else {

    }
}

void CRadar::UpdateInputMapFullscreen()
{
   /* bool IsPointerActive; // w19
    unsigned int v2; // w9
    unsigned int v3; // w10
    int32_t v4; // w8
    int32_t v5; // w12
    int32_t v6; // w10
    int32_t v7; // w11
    int32_t v8; // w13
    int32_t v9; // w9
    int32_t v10; // w10
    float v11; // s0
    float v12; // s8
    float v13; // s9
    float v14; // s0
    int32_t v15[2]; // [xsp+8h] [xbp-28h] BYREF
    int32_t v16[2]; // [xsp+10h] [xbp-20h] BYREF

    IsPointerActive = Input_IsPointerActive(0);
    bool v1 = Input_IsPointerActive(1u);
    if ( Input_GetPointerButton(0) )
    {
        if ( Input_GetPointerButton(0) == 1 && CRadar::m_initialTouchX )
        {
            Input_GetPointerCoordinates(0, &v16[1], v16);
            v2 = v16[1] - CRadar::m_initialTouchX;
            if ( v16[1] - CRadar::m_initialTouchX < 0 )
            v2 = CRadar::m_initialTouchX - v16[1];
            if ( v2 <= 8 )
            {
                v3 = v16[0] - CRadar::m_initialTouchY;
                if ( v16[0] - CRadar::m_initialTouchY < 0 )
                v3 = CRadar::m_initialTouchY - v16[0];
                if ( v3 <= 8 )
                    CRadar::ToggleTargetMarker(
                            (float)((float)((float)((float)CRadar::m_initialTouchX
                                                    - (float)((float)((float)((float)(CRadar::m_fMapZoom * (float)RsGlobal.width)
                                                                              - (float)RsGlobal.width)
                                                                      * -0.5)
                                                              + (float)(CRadar::m_fMapOffsetX * CRadar::m_fMapZoom)))
                                            * 7000.0)
                                    / (float)(CRadar::m_fMapZoom * (float)RsGlobal.width))
                            + -3500.0,
                            -(float)((float)((float)((float)((float)CRadar::m_initialTouchY
                                                             - (float)((float)((float)((float)(CRadar::m_fMapZoom * (float)RsGlobal.width)
                                                                                       - (float)RsGlobal.width)
                                                                               * -0.5)
                                                                       + (float)(CRadar::m_fMapOffsetY * CRadar::m_fMapZoom)))
                                                     * 7000.0)
                                             / (float)(CRadar::m_fMapZoom * (float)RsGlobal.width))
                                     + -3500.0));
            }
            CRadar::m_initialTouchX = 0;
            CRadar::m_initialTouchY = 0;
        }
        if ( v1 || !IsPointerActive )
            goto LABEL_13;
    }
    else
    {
        Input_GetPointerCoordinates(0, &CRadar::m_initialTouchX, &CRadar::m_initialTouchY);
        if ( v1 || !IsPointerActive )
        {
            LABEL_13:
            if ( IsPointerActive && v1 )
            {
                *(_QWORD *)v15 = 0LL;
                *(_QWORD *)v16 = 0LL;
                Input_GetPointerCoordinates(0, &v16[1], v16);
                Input_GetPointerCoordinates(1u, &v15[1], v15);
                v4 = v16[1];
                v5 = CRadar::UpdateInputMapFullscreen(void)::posx0;
                if ( CRadar::UpdateInputMapFullscreen(void)::posx0
                                                           && (v6 = CRadar::UpdateInputMapFullscreen(void)::posx1) != 0
                                                                                                                      && (v7 = CRadar::UpdateInputMapFullscreen(void)::posy0) != 0
                                                                                                                                                                                 && (v8 = CRadar::UpdateInputMapFullscreen(void)::posy1) != 0 )
                {
                    v9 = v16[0];
                }
                else
                {
                    v6 = v15[1];
                    v7 = v16[0];
                    v8 = v15[0];
                    v5 = v16[1];
                    v9 = v16[0];
                    CRadar::UpdateInputMapFullscreen(void)::posx0 = v16[1];
                    CRadar::UpdateInputMapFullscreen(void)::posy0 = v16[0];
                    CRadar::UpdateInputMapFullscreen(void)::posx1 = v15[1];
                    CRadar::UpdateInputMapFullscreen(void)::posy1 = v15[0];
                }
                v11 = (double)(v16[1] - v6) * (double)(v16[1] - v6) + (double)(v9 - v8) * (double)(v9 - v8);
                v12 = sqrtf(v11);
                if ( v5 && v7 && v6 && v8 && *(float *)&CRadar::UpdateInputMapFullscreen(void)::length != 0.0 && v12 != 0.0 )
                {
                    v13 = v12 - *(float *)&CRadar::UpdateInputMapFullscreen(void)::length;
                    v14 = CDraw::ScaleY((float)((float)RsGlobal.height * 200.0) / 480.0);
                    v9 = v16[0];
                    v4 = v16[1];
                    CRadar::m_fMapZoom = CRadar::m_fMapZoom + (float)(v13 / v14);
                }
                CRadar::UpdateInputMapFullscreen(void)::posx0 = v4;
                CRadar::UpdateInputMapFullscreen(void)::posy0 = v9;
                CRadar::UpdateInputMapFullscreen(void)::length = LODWORD(v12);
                CRadar::UpdateInputMapFullscreen(void)::posx1 = v15[1];
                CRadar::UpdateInputMapFullscreen(void)::posy1 = v15[0];
            }
            else
            {
                *(_QWORD *)&CRadar::UpdateInputMapFullscreen(void)::posx0 = 0LL;
                *(_QWORD *)&CRadar::UpdateInputMapFullscreen(void)::posx1 = 0LL;
                CRadar::UpdateInputMapFullscreen(void)::length = 0;
            }
            return;
        }
    }
    *(_QWORD *)v16 = 0LL;
    Input_GetPointerCoordinates(0, &v16[1], v16);
    if ( CRadar::UpdateInputMapFullscreen(void)::posx0 && CRadar::UpdateInputMapFullscreen(void)::posy0 )
    {
        v10 = v16[0];
        CRadar::m_fMapOffsetX = CRadar::m_fMapOffsetX
                                + (float)((float)(v16[1] - CRadar::UpdateInputMapFullscreen(void)::posx0) / CRadar::m_fMapZoom);
        CRadar::m_fMapOffsetY = CRadar::m_fMapOffsetY
                                + (float)((float)(v16[0] - CRadar::UpdateInputMapFullscreen(void)::posy0) / CRadar::m_fMapZoom);
    }
    else
    {
        v10 = v16[0];
    }
    CRadar::UpdateInputMapFullscreen(void)::posx0 = v16[1];
    CRadar::UpdateInputMapFullscreen(void)::posy0 = v10;
    *(_QWORD *)&CRadar::UpdateInputMapFullscreen(void)::posx1 = 0LL;
    CRadar::UpdateInputMapFullscreen(void)::length = 0;*/
}

void CRadar::DrawMapFullscreen() {
   /* float width; // s2
    float v1; // s3
    float v2; // s4
    float v3; // s0
    float v4; // s8
    float v5; // s4
    float v6; // s3
    float v7; // s1
    float v8; // s5
    float v9; // s4
    float v10; // s6
    float v11; // s7
    float v12; // s6
    float height; // s3
    float v14; // s6
    float v15; // s0
    int v16; // w19
    int v17; // w25
    uint64_t v18; // x1
    size_t v19; // x2
    const uint8_t *v20; // x3
    uint64_t v21; // x26
    uint64_t v22; // x27
    RadarLocalUsage* v23; // x28
    float v24; // s8
    float v25; // s9
    uint64_t v26; // x21
    uint64_t v27; // x20
    int v28; // w19
    RwTexture* v29; // x0
    uint16 v30; // w19
    unsigned int v31; // w9
    GANG_ZONE *v32; // x0
    const CRGBA *p_AltColor; // x1
    float v34; // s7
    float v35; // s3
    int v36; // [xsp+8h] [xbp-48h]
    int v37; // [xsp+Ch] [xbp-44h]
    CRGBA col[2]; // [xsp+10h] [xbp-40h] BYREF
    CRect r; // [xsp+18h] [xbp-38h] BYREF
    uint64_t v40; // [xsp+38h] [xbp-18h]

   // if ( !CRadar::m_bMapFullscreen )
    //    return;
    CRadar::m_bMenuMapActive = true;
    CRadar::CalculateCachedSinCos();
    CRadar::m_radarRange = (float)RsGlobal->screenWidth;

    CRadar::UpdateInputMapFullscreen();
    width = (float)RsGlobal->screenWidth;
    v1 = (float)RsGlobal->screenWidth / 14.0;
    v2 = fminf(CRadar::m_fMapZoom, 4.0);
    if ( CRadar::m_fMapZoom >= 1.0 )
        v3 = v2;
    else
        v3 = 1.0;
    CRadar::m_fMapZoom = v3;
    v4 = v3 * v1;
    v5 = (float)((float)((float)(v3 * v1) * 14.0) - width) * -0.5;
    v6 = CRadar::m_fMapOffsetX;
    v7 = CRadar::m_fMapOffsetY;
    v8 = v5 + (float)(CRadar::m_fMapOffsetX * v3);
    v9 = v5 + (float)(CRadar::m_fMapOffsetY * v3);
    if ( v8 > 0.0 )
    {
        v6 = CRadar::m_fMapOffsetX + (float)((float)(0.0 - v8) / v3);
        v8 = 0.0;
        CRadar::m_fMapOffsetX = v6;
        if ( v9 <= 0.0 )
        {
            LABEL_7:
            v10 = 14.0;
            v11 = v8 + (float)(v4 * 14.0);
            if ( v11 >= width )
                goto LABEL_8;
            goto LABEL_30;
        }
    }
    else if ( v9 <= 0.0 )
    {
        goto LABEL_7;
    }
    v7 = CRadar::m_fMapOffsetY + (float)((float)(0.0 - v9) / v3);
    v9 = 0.0;
    CRadar::m_fMapOffsetY = v7;
    v10 = 14.0;
    v11 = v8 + (float)(v4 * 14.0);
    if ( v11 >= width )
    {
        LABEL_8:
        v12 = v9 + (float)(v4 * v10);
        height = (float)RsGlobal->screenHeight;
        if ( v12 >= (float)RsGlobal->screenHeight )
            goto LABEL_10;
        goto LABEL_9;
    }
    LABEL_30:
    v34 = v8 + (float)(width - v11);
    v35 = (float)((float)(v34 - v8) / v3) + v6;
    v8 = v34;
    CRadar::m_fMapOffsetX = v35;
    v12 = v9 + (float)(v4 * v10);
    height = (float)RsGlobal->screenHeight;
    if ( v12 < (float)RsGlobal->screenHeight )
    {
        LABEL_9:
        v14 = v9 + (float)(height - v12);
        v15 = (float)(v14 - v9) / v3;
        v9 = v14;
        CRadar::m_fMapOffsetY = v15 + v7;
    }
    LABEL_10:
    v16 = (int)v9;
    v17 = (int)v4;
    v36 = (int)v8;
    v21 = 0LL;
    v22 = 0LL;
    v23 = gRadarTexUsage;
    v24 = (float)(int)v4;
    do
    {
        v25 = (float)v16;
        v26 = 0LL;
        v37 = v16;
        v27 = v21;
        v28 = v36;
        do
        {
            v29 = gRadarTextures[v27];
            col[0] = 0;
            if ( !v29 )
            {
                snprintf((uint8_t *const)&r, v18, v19, v20, (unsigned int)v27);
                v29 = RwTextureRead((const uint8_t *)&r, byte_12A321, 1);
                gRadarTextures[v27] = v29;
                v29->filterAddressing = 13058;
                v23[v26].bLoaded = 1;
            }
            v23[v26].bUsed = 1;
            col[0] = v29;
            r.left = NAN;
            CSprite2d::Draw(col, (float)v28, v25, v24, v24, (const CRGBA *)&r);
            col[0] = 0;
            CSprite2d::Delete(col);
            v28 += v17;
            ++v27;
            ++v26;
        }
        while ( v26 != 14 );
        ++v22;
        v21 += 14LL;
        v23 += 14;
        v16 = v37 + v17;
    }
    CRadar::m_bMenuMapActive = false;*/
}

uint32_t (*CRadar__GetRadarTraceColor)(uint32_t color, uint8_t bright, uint8_t friendly);
uint32_t CRadar__GetRadarTraceColor_hook(uint32_t color, uint8_t bright, uint8_t friendly)
{
    return TranslateColorCodeToRGBA(color);
}

static int gAxiomWaypointHandle = -1;
int (*CRadar__SetCoordBlip)(int r0, float X, float Y, float Z, int r4, int r5, char *name);
int CRadar__SetCoordBlip_hook(int r0, float X, float Y, float Z, int r4, int r5, char *name)
{
    const int handle = CRadar__SetCoordBlip(r0, X, Y, Z, r4, r5, name);
    if (pNetGame && name && !strncmp(name,"CODEWAY",7) && handle != -1) {
        if (gAxiomWaypointHandle != handle) CRadar::ClearWaypoint();
        gAxiomWaypointHandle=handle;
        float ground=CWorld::FindGroundZForCoord(X,Y);
        GPS::Set(CVector(X,Y,ground),true);
        if(pNetGame->GetGameState()==GAMESTATE_CONNECTED) {
            RakNet::BitStream bsSend;
            bsSend.Write(X); bsSend.Write(Y); bsSend.Write(ground+1.5f);
            pNetGame->GetRakClient()->RPC(&RPC_MapMarker, &bsSend, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
        }
    }
    return handle;
}
void (*CRadar_ClearBlip)(int32 handle);
void CRadar::ClearWaypoint() {
    const int32 handle = gAxiomWaypointHandle;
    gAxiomWaypointHandle = -1;
    if (handle != -1 && CRadar_ClearBlip && (static_cast<uint32_t>(handle)&0xffffu)<250u)
        CRadar_ClearBlip(handle);
}
void CRadar_ClearBlip_hook(int32 handle) {
    if (handle != -1 && handle == gAxiomWaypointHandle) {
        gAxiomWaypointHandle=-1;
        GPS::Set(CVector(0,0,0),false);
    }
    // Native handle contains a generation in the high 16 bits and index in the low 16.
    if (handle != -1 && (static_cast<uint32_t>(handle)&0xffffu)<250u) CRadar_ClearBlip(handle);
}

void(*CRadar_DrawRadarGangOverlay)(uint32_t unk);
void CRadar_DrawRadarGangOverlay_hook(uint32_t unk)
{
    if (pNetGame)
    {
        CGangZonePool *pGangZonePool = pNetGame->GetGangZonePool();
        if (pGangZonePool) {
            pGangZonePool->Draw(unk);
        }
    }
    // GPS road overlay is drawn once during CGUI::Render (GPS::DoPathDraw).
}

float CRadar::TransformRadarPointToScreenSpace(CVector2D& out, CVector2D const& in)
{
    return CHook::CallFunction<float>("_ZN6CRadar32TransformRadarPointToScreenSpaceER9CVector2DRKS0_", out, in);
}

void CRadar::InjectHooks() {
    CHook::InlineHook("_ZN6CRadar9ClearBlipEi", CRadar_ClearBlip_hook, &CRadar_ClearBlip);
    CHook::InlineHook("_ZN6CRadar20DrawRadarGangOverlayEb", CRadar_DrawRadarGangOverlay_hook, &CRadar_DrawRadarGangOverlay);
    CHook::InlineHook("_ZN6CRadar12SetCoordBlipE9eBlipType7CVectorj12eBlipDisplayPc", CRadar__SetCoordBlip_hook, &CRadar__SetCoordBlip);
    CHook::InlineHook("_ZN6CRadar19GetRadarTraceColourEjhh", CRadar__GetRadarTraceColor_hook, &CRadar__GetRadarTraceColor);
}
