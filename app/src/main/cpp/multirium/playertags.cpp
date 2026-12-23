#include "main.h"
#include "game/core/game.h"
#include "net/netgame.h"
#include "gui/gui.h"
#include "playertags.h"
#include "util/CUtil.h"
#include "settings.h"
#include "game/renderer/Sprite.h"
#include "java/jniutil.h"
#include "java/CHud.h"
#include "java/CDialog.h"
#include "java/CPauseMenu.h"
#include <string>
extern CJavaWrapper* g_pJavaWrapper;
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

extern CGame* pGame;
extern CNetGame* pNetGame;
extern CGUI *pGUI;

CPlayerTags::CPlayerTags()
{
    Log(OBFUSCATE("for CPlayerTags"));
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        m_bChatBubbleStatus[i] = 0;
        m_pSzText[i] = nullptr;
        m_pSzTextWithoutColors[i] = nullptr;
        m_iVoiceTime[i] = 0;
        m_iLastVoiceTimeUpdated[i] = 0;
    }
    Log(OBFUSCATE("end CPlayerTags"));
}

CPlayerTags::~CPlayerTags() {}

void CPlayerTags::Render()
{
    if (!pNetGame || !pNetGame->m_pNetSet || !pGUI || !pGame) return;
    CPlayerPool* pool = pNetGame->GetPlayerPool();
    if (!pool) return;
    // Local-only overlay projection; the server validates every actual action.
    const bool project = true; // sample the current animated pose on every rendered frame
    std::string points = "{\"points\":[";
    int projected=0;
    auto* local = pGame->FindPlayerPed();
    bool allow = project && g_pJavaWrapper && CHud::bIsShow && !CDialog::bIsShow && !CPauseMenu::bIsShow && local && local->m_pPed && !local->IsInVehicle();
    for (PLAYERID playerId = 0; playerId < MAX_PLAYERS; ++playerId) {
        if (!pool->GetSlotState(playerId)) continue;
        CRemotePlayer* player = pool->GetAt(playerId);
        if (!player || !player->IsActive() || !player->m_bShowNameTag) continue;
        CPlayerPed* ped = player->GetPlayerPed();
        if (!ped || !ped->m_pPed || !ped->m_pPed->IsAdded()) continue;
        const float distance = ped->m_pPed->GetDistanceFromCamera();
        if (!std::isfinite(distance)) continue;
        CVector pos{};
        ped->GetBonePosition(8, &pos);
        if (m_bChatBubbleStatus[playerId]) {
            if (GetTickCount() - m_dwStartTime[playerId] >= m_dwTime[playerId])
                ResetChatBubble(playerId);
            else if (distance <= m_fDistance[playerId])
                DrawChatBubble(playerId, &pos, distance);
        }
        if (!pNetGame->m_pNetSet->bShowNameTags ||
            distance > pNetGame->m_pNetSet->fNameTagDrawDistance) continue;
        if (pNetGame->m_pNetSet->bNameTagLOS) {
            CAMERA_AIM* cam = GameGetInternalAim();
            if (!cam || !ScriptCommand(&get_line_of_sight, pos.x, pos.y, pos.z,
                                        cam->pos1x, cam->pos1y, cam->pos1z, 1, 0, 0, 1, 0)) continue;
        }
        if (allow && projected<12 && player->m_fReportedHealth>0.f && !ped->IsInVehicle()) {
            const auto a=local->m_pPed->GetPosition(), b=ped->m_pPed->GetPosition();
            const float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
            if (dx*dx+dy*dy+dz*dz<=9.f) {
                CVector chest{}, out{}; ped->GetBonePosition(3,&chest);
                float sx=0,sy=0;
                const auto display=ImGui::GetIO().DisplaySize;
                if (display.x>1 && display.y>1 && CSprite::CalcScreenCoors(&chest,&out,&sx,&sy,false,true) && out.z>0.f && std::isfinite(out.x) && std::isfinite(out.y) && out.x>0 && out.x<display.x && out.y>0 && out.y<display.y) {
                    char item[96]; snprintf(item,sizeof item,"%s[%u,%.5f,%.5f]",projected?",":"",(unsigned)playerId,out.x/display.x,out.y/display.y);
                    points+=item; ++projected;
                }
            }
        }
        Draw(&pos, pool->GetPlayerName(playerId), playerId, distance,
             player->m_fReportedHealth, player->m_fReportedArmour, player->GetNameTagAfkSeconds());
    }
    if (project && g_pJavaWrapper) {
        points+="]}";
        g_pJavaWrapper->OnServerGuiPacket(73,points.c_str(),static_cast<int>(points.size()));
    }
}

extern CSettings *pSettings;

void TextWithColors(ImVec2 pos, ImColor col, const char* szStr, const char* szStrWithoutColors = nullptr);

void FilterColors(char* szStr);

void CPlayerTags::AddChatBubble(PLAYERID playerId, char* szText, uint32_t dwColor, float fDistance, uint32_t dwTime)
{
    if (m_bChatBubbleStatus[playerId])
    {
        ResetChatBubble(playerId);
        m_dwColors[playerId] = dwColor;
        m_fDistance[playerId] = fDistance;
        m_dwTime[playerId] = dwTime;
        m_dwStartTime[playerId] = GetTickCount();
        m_bChatBubbleStatus[playerId] = 1;
        m_fTrueX[playerId] = -1.0f;
        cp1251_to_utf8(m_pSzText[playerId], szText);
        cp1251_to_utf8(m_pSzTextWithoutColors[playerId], szText);
        FilterColors(m_pSzTextWithoutColors[playerId]);
        const char* pText = m_pSzTextWithoutColors[playerId];
        m_iOffset[playerId] = 0;
        while (*pText)
        {
            if (*pText == '\n')
            {
                m_iOffset[playerId]++;
            }
            pText++;
        }
        return;
    }
    m_dwColors[playerId] = dwColor;
    m_fDistance[playerId] = fDistance;
    m_dwTime[playerId] = dwTime;
    m_dwStartTime[playerId] = GetTickCount();
    m_bChatBubbleStatus[playerId] = 1;
    m_fTrueX[playerId] = -1.0f;
    m_pSzText[playerId] = new char[1024];
    m_pSzTextWithoutColors[playerId] = new char[1024];
    cp1251_to_utf8(m_pSzText[playerId], szText);
    cp1251_to_utf8(m_pSzTextWithoutColors[playerId], szText);
    FilterColors(m_pSzTextWithoutColors[playerId]);
    const char* pText = m_pSzTextWithoutColors[playerId];
    m_iOffset[playerId] = 0;
    while (*pText)
    {
        if (*pText == '\n')
        {
            m_iOffset[playerId]++;
        }
        pText++;
    }
}

void CPlayerTags::ResetChatBubble(PLAYERID playerId)
{
    if (m_bChatBubbleStatus[playerId])
    {
        m_dwTime[playerId] = 0;
    }
    m_bChatBubbleStatus[playerId] = 0;
}

void CPlayerTags::DrawChatBubble(PLAYERID playerId, CVector* vec, float fDistance)
{
    CVector TagPos;

    TagPos.x = vec->x;
    TagPos.y = vec->y;
    TagPos.z = vec->z;
    //TagPos.z = vec->Z;
    TagPos.z += 0.45f + (fDistance * 0.0675f) + ((float)m_iOffset[playerId] * pGUI->ScaleY(0.35f));

    CVector Out;
    // CSprite::CalcScreenCoors

#if !VER_x32
    ((void (*)(CVector*, CVector*, float*, float*, bool, bool))(g_libGTASA + 0x006E9DF8))(&TagPos, &Out, nullptr, nullptr, false, false);
#else
    ((void (*)(CVector*, CVector*, float*, float*, bool, bool))(g_libGTASA + 0x005C57E8 + 1))(&TagPos, &Out, nullptr, nullptr, false, false);
#endif

    if (Out.z < 1.0f)
        return;

    // name (id)
    ImVec2 pos = ImVec2(Out.x, Out.y);

    if (m_fTrueX[playerId] < 0)
    {
        char* curBegin = m_pSzTextWithoutColors[playerId];
        char* curPos = m_pSzTextWithoutColors[playerId];
        while (*curPos != '\0')
        {
            if (*curPos == '\n')
            {
                float width = ImGui::CalcTextSize(curBegin, (char*)(curPos - 1)).x;
                if (width > m_fTrueX[playerId])
                {
                    m_fTrueX[playerId] = width;
                }

                curBegin = curPos + 1;
            }

            curPos++;
        }

        if (m_fTrueX[playerId] < 0)
        {
            m_fTrueX[playerId] = ImGui::CalcTextSize(m_pSzTextWithoutColors[playerId]).x;
        }
    }

    pos.x -= (m_fTrueX[playerId] / 2);

    TextWithColors(pos, __builtin_bswap32(m_dwColors[playerId]), m_pSzText[playerId]);
}

namespace {
// All geometry is proportional to the existing GUI font size, independent of screen aspect ratio.
float TextWidth(ImFont* font, float size, const char* text)
{
    return font->CalcTextSizeA(size, std::numeric_limits<float>::max(), 0.0f, text).x;
}
void OutlinedText(ImDrawList* dl, ImFont* font, float size, ImVec2 p,
                  ImU32 color, const char* text)
{
    const float w = std::max(1.0f, size * 0.085f);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            if (x || y) dl->AddText(font, size, ImVec2(p.x + x*w, p.y + y*w),
                                     IM_COL32(0, 0, 0, 245), text);
    dl->AddText(font, size, p, color, text);
}
void SleepingEmoji(ImDrawList* dl, ImVec2 pos, float size)
{
    auto p = [&](float x, float y) { return ImVec2(pos.x + x*size, pos.y + y*size); };
    // Drawn natively; no emoji glyph, raster or external cache is required.
    dl->AddCircleFilled(p(.46f,.57f), .40f*size, IM_COL32(75,47,8,180), 24);
    dl->AddCircleFilled(p(.46f,.54f), .39f*size, IM_COL32(244,173,39,255), 24);
    dl->AddCircleFilled(p(.43f,.49f), .35f*size, IM_COL32(255,204,65,255), 24);
    dl->AddCircleFilled(p(.34f,.32f), .15f*size, IM_COL32(255,224,112,255), 16);
    const ImU32 ink = IM_COL32(110,72,28,255);
    const float stroke = std::max(1.f, size*.052f);
    for (float x : {.27f,.58f}) {
        dl->AddLine(p(x-.09f,.46f), p(x,.51f), ink, stroke);
        dl->AddLine(p(x,.51f), p(x+.08f,.46f), ink, stroke);
    }
    dl->AddCircleFilled(p(.46f,.69f), .075f*size, ink, 16);
    const ImU32 blue = IM_COL32(77,115,189,255);
    for (int i=0;i<2;++i) {
        const float x=.66f+i*.16f, y=.14f-i*.10f, d=.16f-i*.035f;
        dl->AddLine(p(x,y),p(x+d,y),blue,stroke);
        dl->AddLine(p(x+d,y),p(x,y+d),blue,stroke);
        dl->AddLine(p(x,y+d),p(x+d,y+d),blue,stroke);
    }
}
void StatusBar(ImDrawList* dl, float center, float y, float width, float height,
               float value, ImU32 fill, ImU32 background)
{
    if (!std::isfinite(value)) return;
    const float border = std::max(1.f, height*.15f);
    const float left=center-width*.5f, right=center+width*.5f;
    dl->AddRectFilled(ImVec2(left,y), ImVec2(right,y+height), IM_COL32(19,19,20,245), height*.14f);
    const ImVec2 a(left+border,y+border), b(right-border,y+height-border);
    if (b.x <= a.x || b.y <= a.y) return;
    dl->AddRectFilled(a,b,background);
    const float amount=std::clamp(value,0.f,100.f)/100.f;
    if (amount>0.f) dl->AddRectFilled(a,ImVec2(a.x+(b.x-a.x)*amount,b.y),fill);
}
void RenderNameTag(ImDrawList* dl, ImFont* font, float size, ImVec2 anchor,
                   const char* name, unsigned id, float health, float armour, uint32_t afk)
{
    const float gap=size*.20f, pad=size*.18f;
    char idText[16]; std::snprintf(idText,sizeof(idText),"%u",id);
    const float nameWidth=TextWidth(font,size,name);
    const float idWidth=TextWidth(font,size,idText)+2*pad;
    const float emojiSize=afk ? size*1.12f : 0.f;
    const float total=nameWidth+gap+idWidth+(afk ? gap+emojiSize : 0.f);
    const float x=anchor.x-total*.5f, y=anchor.y;
    const float idX=x+nameWidth+gap;
    dl->AddRectFilled(ImVec2(idX,y-size*.07f), ImVec2(idX+idWidth,y+size*1.07f),
                      IM_COL32(20,20,22,225), size*.17f);
    OutlinedText(dl,font,size,ImVec2(x,y),IM_COL32_WHITE,name);
    OutlinedText(dl,font,size,ImVec2(idX+pad,y),IM_COL32_WHITE,idText);
    if (afk) {
        SleepingEmoji(dl,ImVec2(idX+idWidth+gap,y-size*.05f),emojiSize);
        char status[80];
        if (afk>=60) std::snprintf(status,sizeof(status),"На паузе %uм. %uс.",afk/60u,afk%60u);
        else std::snprintf(status,sizeof(status),"На паузе %uс.",afk);
        const float statusSize=size*.88f;
        const float statusX=anchor.x-TextWidth(font,statusSize,status)*.5f;
        OutlinedText(dl,font,statusSize,ImVec2(statusX,y-size*1.18f),IM_COL32(241,241,241,255),status);
    }
    if (health<0.f) return;
    const float barWidth=size*4.3f, barHeight=std::max(3.f,size*.35f);
    float barY=y+size*1.22f;
    if (armour>0.f) {
        StatusBar(dl,anchor.x,barY,barWidth,barHeight,armour,IM_COL32(218,218,221,255),IM_COL32(57,57,61,230));
        barY+=barHeight+size*.10f;
    }
    StatusBar(dl,anchor.x,barY,barWidth,barHeight,health,IM_COL32(183,47,63,255),IM_COL32(63,18,27,230));
}
} // namespace

void CPlayerTags::Draw(CVector* vec, const char* name, PLAYERID playerId,
                       float fDist, float fHealth, float fArmour, uint32_t afkSeconds)
{
    RwV3d tagPos{};
    tagPos.x=vec->x; tagPos.y=vec->y; tagPos.z=vec->z+0.25f+fDist*0.0475f;
    CVector out{};
#if !VER_x32
    ((void (*)(RwV3d*, RwV3d*, float*, float*, bool, bool))(g_libGTASA + 0x006E9DF8))(&tagPos, &out, nullptr, nullptr, false, false);
#else
    ((void (*)(RwV3d*, RwV3d*, float*, float*, bool, bool))(g_libGTASA + 0x005C57E8 + 1))(&tagPos, &out, nullptr, nullptr, false, false);
#endif
    if (out.z<1.f || !std::isfinite(out.x) || !std::isfinite(out.y) || !std::isfinite(out.z)) return;
    ImFont* font=pGUI->GetFont();
    if (!font) font=ImGui::GetFont();
    const float size=pGUI->GetFontSize();
    if (!font || !std::isfinite(size) || size<1.f || !name) return;
    char displayName[300]{};
    cp1251_to_utf8(displayName,name);
    for (char* c=displayName; *c; ++c) if (*c=='_') *c=' ';
    RenderNameTag(ImGui::GetForegroundDrawList(),font,size,ImVec2(out.x,out.y),
                  displayName,static_cast<unsigned>(playerId),fHealth,fArmour,afkSeconds);
}
