//
// Created by viski on 31.03.2025.
//

#include "WidgetRadar.h"
#include "vendor/armhook/patch.h"
#include "CUtil.h"
#include "java/CHud.h"
#include "gui/gui.h"
#include "imgui.h"
#include "java/CPauseMenu.h"

void (*CWidgetRadar__Update)(CWidgetRadar* thiz);
void CWidgetRadar__Update_hook(CWidgetRadar* thiz)
{
    thiz->m_fTapHoldTime = 999.f;
    CWidgetRadar__Update(thiz);
}

void(*CHud__Draw)();
void CHud__Draw_hook()
{
    CHud__Draw();
}

void CWidgetRadar::InjectHooks()
{
}