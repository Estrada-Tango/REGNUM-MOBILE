#include "game/core/CachePaths.h"
#include <unistd.h>
#include "../main.h"
#include "game/core/game.h"
#include "../net/netgame.h"
#include "game/fakerw/RenderWare.h"
#include "../playertags.h"
#include "../java/jniutil.h"
#include "game/vehicles/vehicle.h"
#include "CFontRenderer.h"
#include "gui.h"
#include "settings.h"
#include "../java/CHud.h"
#include "../java/CChat.h"

#include "game/core/textures/TextureDatabaseRuntime.h"
#include "game/core/Streaming.h"
#include "game/pools/Pools.h"
#include "game/custom/DebugInfo.h"
#include "game/core/widgets/WidgetRadar.h"
#include "game/custom/GPS.h"
#include "game/custom/AdminTracer.h"
#include "game/renderer/Sprite.h"
#include <cstdio>
#include <fstream>
#include <vector>

extern CPlayerTags *pPlayerTags;
extern CNetGame *pNetGame;
extern CJavaWrapper *g_pJavaWrapper;
extern CSettings *pSettings;

/* imgui_impl_renderware.h */
void ImGui_ImplRenderWare_RenderDrawData(ImDrawData* draw_data);
bool ImGui_ImplRenderWare_Init();
void ImGui_ImplRenderWare_ShutDown();

#define MULT_X	0.00052083333f	// 1/1920
#define MULT_Y	0.00092592592f 	// 1/1080

// UI fonts from the active cache, with byte-identical packaged fallback.
bool ReadAxiomGuiFontAsset(const char* name, std::vector<unsigned char>& bytes);
static ImFont* LoadCacheGuiFont(ImGuiIO& io, float size, const ImWchar* ranges) {
    if (!CachePaths::NewCache(g_pszStorage)) return nullptr;
    for (const char* name : {"Manrope-SemiBold.ttf", "Manrope-Bold.ttf"}) {
        std::vector<unsigned char> bytes;
        const auto relative = CachePaths::Resolve(g_pszStorage, std::string("fonts/") + name);
        bool fromCache = false;
        if (!relative.empty()) {
            std::ifstream in(CachePaths::Absolute(g_pszStorage, relative), std::ios::binary | std::ios::ate);
            const auto length = in.tellg();
            if (in && length >= 12 && length <= 2 * 1024 * 1024) {
                bytes.resize(static_cast<size_t>(length));
                in.seekg(0);
                fromCache = bool(in.read(reinterpret_cast<char*>(bytes.data()), bytes.size()));
                if (!fromCache) bytes.clear();
            }
        }
        if (!fromCache && !ReadAxiomGuiFontAsset(name, bytes)) continue;
        if (bytes.size() < 12 || bytes[0] != 0 || bytes[1] != 1 || bytes[2] != 0 || bytes[3] != 0) continue;
        void* owned = IM_ALLOC(bytes.size());
        if (!owned) continue;
        memcpy(owned, bytes.data(), bytes.size());
        ImFont* font = io.Fonts->AddFontFromMemoryTTF(owned, static_cast<int>(bytes.size()), size, nullptr, ranges);
        Log("[GUI][FONT] %s source=%s bytes=%u", name, fromCache ? "cache" : "APK", static_cast<unsigned>(bytes.size()));
        return font;
    }
    return nullptr;
}

CGUI::CGUI()
{
	Log(OBFUSCATE("Initializing GUI.."));

    m_dwTextColor = 0xFFFFFFFF;
    m_dwInfoColor = 0x00C8C8FF;
    m_dwDebugColor = 0xBEBEBEFF;

	m_bMouseDown = false;
	m_vTouchPos = ImVec2(-1, -1);
	m_bNextClear = false;
	m_bNeedClearMousePos = false;

	// setup ImGUI
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO &io = ImGui::GetIO();

	ImGui_ImplRenderWare_Init();

	// scale
	m_vecScale.x = io.DisplaySize.x * MULT_X;
	m_vecScale.y = io.DisplaySize.y * MULT_Y;
	// font Size
	m_fFontSize = ScaleY( pSettings->Get().fFontSize );

	Log(OBFUSCATE("GUI | Scale factor: %f, %f Font size: %f"), m_vecScale.x, m_vecScale.y, m_fFontSize);

	// setup style
	ImGuiStyle& style = ImGui::GetStyle();
	style.ScrollbarSize = ScaleY(55.0f);
	style.WindowBorderSize = 0.0f;
	ImGui::StyleColorsDark();

	// load fonts
	char path[0xFF];
	snprintf(path, sizeof(path), "%sSAMP/fonts/%s", g_pszStorage, pSettings->Get().szFont);
	// cp1251 ranges
	static const ImWchar ranges[] = 
	{
		0x0020, 0x00FF,
		0x0400, 0x04FF,
		0x2010, 0x2040,
		0x20A0, 0x20B0,
		0x2110, 0x2130,
		0
	};
    m_pFont = LoadCacheGuiFont(io, m_fFontSize, ranges);
    if (!m_pFont) {
        if (CachePaths::NewCache(g_pszStorage) && access(path,R_OK)!=0) {
            snprintf(path,sizeof(path),"%s","/system/fonts/Roboto-Regular.ttf");
        }
        Log("GUI | Loading fallback font: %s", path);
        m_pFont = access(path,R_OK)==0 ? io.Fonts->AddFontFromFileTTF(path,m_fFontSize,nullptr,ranges) : io.Fonts->AddFontDefault();
    }
    Log("GUI | ImFont pointer = %p", static_cast<void*>(m_pFont));
	style.WindowRounding = 0.0f;

	m_bKeysStatus = false;
}

ImFont* CGUI::LoadFont(char *font, float fontsize)
{
	ImGuiIO &io = ImGui::GetIO();

	// load fonts
	char path[0xFF];

    snprintf(path, sizeof(path), "%sSAMP/fonts/%s", g_pszStorage, font);

	// ranges
	static const ImWchar ranges[] = 
	{
		0x0020, 0x00FF, // Basic Latin + Latin Supplement
		0x0400, 0x04FF, // Russia
		0x0E00, 0x0E7F, // Thai
                                    0x2DE0, 0x2DFF, // Cyrillic Extended-A
                                    0xA640, 0xA69F, // Cyrillic Extended-B
		0xF020, 0xF0FF, // Half-width characters
		0
	};
	
	if (CachePaths::NewCache(g_pszStorage) && access(path,R_OK)!=0) {
        const auto relative=CachePaths::Resolve(g_pszStorage,std::string("SAMP/fonts/")+font);
        if(!relative.empty()) snprintf(path,sizeof(path),"%s",CachePaths::Absolute(g_pszStorage,relative).c_str());
        else snprintf(path,sizeof(path),"%s","/system/fonts/Roboto-Regular.ttf");
    }
    ImFont* pFont = access(path,R_OK)==0 ? io.Fonts->AddFontFromFileTTF(path, m_fFontSize, nullptr, ranges) : io.Fonts->AddFontDefault();
	return pFont;
}

CGUI::~CGUI()
{
	ImGui_ImplRenderWare_ShutDown();
	ImGui::DestroyContext();
}

#include "game/custom/DebugInfo.h"
#include "game/custom/GPS.h"
#include "game/custom/AdminTracer.h"
#include "game/renderer/Sprite.h"
#include <cstdio>
#include "java/CDialog.h"
#include "java/CSpeedometr.h"
#include "game/custom/debugtools/DebugModules/DebugModules.h"

void CGUI::PreProcessInput()
{
    ImGuiIO& io = ImGui::GetIO();

    io.MousePos = m_vTouchPos;
    io.MouseDown[0] = m_bMouseDown;
    if (!m_bNeedClearMousePos && m_bNextClear)
    {
        m_bNextClear = false;
    }
    if (m_bNeedClearMousePos && m_bNextClear)
    {
        io.MousePos = ImVec2(-1, -1);
        m_bNextClear = true;
    }
}

void CGUI::PostProcessInput()
{
    ImGuiIO& io = ImGui::GetIO();

    if (m_bNeedClearMousePos && io.MouseDown[0])
    {
        return;
    }

    if (m_bNeedClearMousePos && !io.MouseDown[0])
    {
        io.MousePos = ImVec2(-1, -1);
        m_bNextClear = true;
    }
}
void RenderBackgroundHud();
extern CGame* pGame;

void ImGui_ImplRenderWare_NewFrame();

// Observational overlay, no changes to collision, health or targeting.
static void DrawAdminTracers() {
    if(!pNetGame||pNetGame->GetGameState()!=GAMESTATE_CONNECTED){AdminTracer::Clear();return;}
    const auto snapshot=AdminTracer::Snapshot();
    auto* dl=ImGui::GetBackgroundDrawList();
    const auto now=GetTickCount();
    const auto screen=ImGui::GetIO().DisplaySize;
    const char* labels[]={"NO TARGET","PLAYER REPORTED","DAMAGE EVENT","OBJECT","TARGET HIT"};
    const ImU32 colors[]={IM_COL32(255,75,75,230),IM_COL32(175,175,175,230),IM_COL32(60,255,110,230),IM_COL32(255,210,65,230),IM_COL32(50,220,255,230)};
    for(const auto& shot:snapshot.shots){
        if(!shot.seq||uint32_t(now-shot.tick)>=AdminTracerData::Lifetime)continue;
        // Sample towards the visible endpoint when the muzzle lies behind the near plane.
        auto project=[&](float t,ImVec2& result){
            RwV3d v{shot.v[0]+t*(shot.v[3]-shot.v[0]),shot.v[1]+t*(shot.v[4]-shot.v[1]),shot.v[2]+t*(shot.v[5]-shot.v[2])},out{};
            float sx=0,sy=0;
            if(!CSprite::CalcScreenCoors(&v,&out,&sx,&sy,false,true)||out.z<=0||!std::isfinite(out.x)||!std::isfinite(out.y)||std::abs(out.x)>100000.f||std::abs(out.y)>100000.f)return false;
            result=ImVec2(out.x,out.y);return true;
        };
        ImVec2 a,b;bool av=project(0,a),bv=project(1,b);
        if(!av&&!bv)continue;
        if(!av)for(int i=1;i<16&&!av;i++)av=project(i/16.f,a);
        if(!bv)for(int i=15;i>0&&!bv;i--)bv=project(i/16.f,b);
        if(!av||!bv)continue;
        const ImU32 color=colors[shot.kind];
        dl->AddLine(a,b,IM_COL32(0,0,0,180),4.f);
        dl->AddLine(a,b,color,2.f);
        ImVec2 hit;if(project(1,hit)&&hit.x>=0&&hit.y>=0&&hit.x<screen.x&&hit.y<screen.y){
            dl->AddCircleFilled(hit,4.f,color);
            char label[80];std::snprintf(label,sizeof label,"[%u] %s | W%u",unsigned(shot.shooter),labels[shot.kind],unsigned(shot.weapon));
            dl->AddText(ImVec2(hit.x+6,hit.y-16),color,label);
        }
    }
}

void CGUI::Render()
{
    if(pNetGame) {
        PreProcessInput();
        ImGui_ImplRenderWare_NewFrame();

        ImGui::NewFrame();
        DrawAdminTracers();

        if (pPlayerTags) pPlayerTags->Render();

        if (pNetGame && pNetGame->GetTextLabelPool()) {
            pNetGame->GetTextLabelPool()->Draw();
        }

        //CWidgetRadar::RenderRadarTexture();
		GPS::DoPathDraw();
        CDebugInfo::ToggleDebugDraw(true);
        //CDebugInfo::Draw();
        DebugModules::PreRenderUpdate();

        if (pGame->FindPlayerPed()->IsInVehicle() && !pGame->FindPlayerPed()->IsAPassenger() && !CDialog::bIsShow) {
            if (!CSpeedometr::bIsShow) {
                CSpeedometr::show();
            }
            CSpeedometr::update();
        } else {
            if (CSpeedometr::bIsShow) {
                CSpeedometr::hide();
            }
        }

        ImGui::EndFrame();

        ImGui::Render();
        ImGui_ImplRenderWare_RenderDrawData(ImGui::GetDrawData());
        PostProcessInput();
    }
}

bool CGUI::OnTouchEvent(int type, bool multi, int x, int y)
{
	bool bFalse = true;
    ImGuiIO &io = ImGui::GetIO();

	switch(type)
	{
		case TOUCH_PUSH:
		{
			m_vTouchPos = ImVec2(x, y);
			m_bMouseDown = true;
			m_bNeedClearMousePos = false;
			break;
		}

		case TOUCH_POP:
		{
			m_bMouseDown = false;
			m_bNeedClearMousePos = true;
			break;
		}

		case TOUCH_MOVE:
		{
			m_bNeedClearMousePos = false;
			m_vTouchPos = ImVec2(x, y);
			break;
		}
	}
	if (!bFalse)
	{
		return false;
	}
	return true;
}


void CGUI::RenderTextWithSize(ImVec2& posCur, ImU32 col, bool bOutline, const char* text_begin, const char* text_end, float font_size)
{
	int iOffset = pSettings->Get().iFontOutline;

	if (bOutline)
	{
		// left
		posCur.x -= iOffset;
		ImGui::GetBackgroundDrawList()->AddText(m_pFont, font_size, posCur, col, text_begin, text_end);
		posCur.x += iOffset;
		// right
		posCur.x += iOffset;
		ImGui::GetBackgroundDrawList()->AddText(m_pFont, font_size, posCur, col, text_begin, text_end);
		posCur.x -= iOffset;
		// above
		posCur.y -= iOffset;
		ImGui::GetBackgroundDrawList()->AddText(m_pFont, font_size, posCur, col, text_begin, text_end);
		posCur.y += iOffset;
		// below
		posCur.y += iOffset;
		ImGui::GetBackgroundDrawList()->AddText(m_pFont, font_size, posCur, col, text_begin, text_end);
		posCur.y -= iOffset;
	}

	ImGui::GetBackgroundDrawList()->AddText(m_pFont, font_size, posCur, col, text_begin, text_end);
}

void CGUI::RenderText(ImVec2& posCur, ImU32 col, bool bOutline, const char* text_begin, const char* text_end)
{
	int iOffset = pSettings->Get().iFontOutline;

	if (bOutline)
	{
		if (true)
		{
			posCur.x -= iOffset;
			ImGui::GetBackgroundDrawList()->AddText(posCur, ImColor(IM_COL32_BLACK), text_begin, text_end);
			posCur.x += iOffset;
			// right 
			posCur.x += iOffset;
			ImGui::GetBackgroundDrawList()->AddText(posCur, ImColor(IM_COL32_BLACK), text_begin, text_end);
			posCur.x -= iOffset;
			// above
			posCur.y -= iOffset;
			ImGui::GetBackgroundDrawList()->AddText(posCur, ImColor(IM_COL32_BLACK), text_begin, text_end);
			posCur.y += iOffset;
			// below
			posCur.y += iOffset;
			ImGui::GetBackgroundDrawList()->AddText(posCur, ImColor(IM_COL32_BLACK), text_begin, text_end);
			posCur.y -= iOffset;
		}
		else
		{
			ImVec2 b(posCur.x + ImGui::CalcTextSize(text_begin, text_end).x, posCur.y + GetFontSize());

			ImColor co(0.0f, 0.0f, 0.0f, 0.4f);
			ImGui::GetBackgroundDrawList()->AddRectFilled(posCur, b, co);

		}
	}

	ImGui::GetBackgroundDrawList()->AddText(posCur, col, text_begin, text_end);
}

void CGUI::FilterInvalidChars(char *szString)
{
    while(*szString)
    {
        if(*szString > 0 && *szString < ' ')
            *szString = ' ';

        szString++;
    }
}

void CGUI::addChatMessage(char* message, const std::string& nick, const ImColor& nick_color)
{
    FilterInvalidChars(message);
    CChat::AddChatMessage(message, m_dwTextColor);
}

void CGUI::addInfoMessage(const std::string& format, ...)
{
    char tmp_buf[512];

    va_list args;
    va_start(args, format);
    vsprintf(tmp_buf, format.c_str(), args);
    va_end(args);

    FilterInvalidChars(tmp_buf);
    CChat::AddChatMessage(tmp_buf, m_dwInfoColor);
}

void CGUI::AddDebugMessage(char* szFormat, ...)
{
    char tmp_buf[512];
    memset(tmp_buf, 0, sizeof(tmp_buf));

    va_list args;
    va_start(args, szFormat);
    vsprintf(tmp_buf, szFormat, args);
    va_end(args);

    FilterInvalidChars(tmp_buf);
    CChat::AddChatMessage(tmp_buf, m_dwInfoColor);
}


void CGUI::addClientMessage(char* message, const ImColor& color)
{
    FilterInvalidChars(message);
    CChat::AddChatMessage(message, color);
}

void CGUI::AddDebugMessageNonFormatted(char* szStr)
{
    FilterInvalidChars(szStr);
    CChat::AddChatMessage(szStr, m_dwInfoColor);
}