#include "main.h"
#include "game.h"
#include "FirstPersonCamera.h"
#include "game/core/Camera.h"
#include "game/control/Scene.h"
#include <atomic>
#include <cmath>
namespace {
std::atomic<unsigned> requested{0};
unsigned mode=0;
bool firstApplied=false;
float savedNear=0.9f;
void setNear(float v){if(Scene.m_pRwCamera) ((RwCamera*(*)(RwCamera*,float))(g_libGTASA+(VER_x32?0x001D5A38+1:0x26CF8C)))(Scene.m_pRwCamera,v);}
void restoreNear(){if(firstApplied) setNear(savedNear);firstApplied=false;}
bool finite(const CVector& v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
}
void CFirstPersonCamera::RequestCycle(){requested.fetch_add(1,std::memory_order_relaxed);}
void CFirstPersonCamera::Reset(){requested.store(0);mode=0;restoreNear();}
bool CFirstPersonCamera::HideLocalPed(){return firstApplied;}
void CFirstPersonCamera::Process(uintptr_t addr,CPlayerPed* ped){
    auto* cam=reinterpret_cast<CCam*>(addr);
    const auto m=cam->m_nMode;
    bool allowed=ped&&ped->m_pPed&&!ped->IsDead()&&(m==MODE_FOLLOWPED||m==MODE_CAM_ON_A_STRING||m==MODE_BEHINDCAR||m==MODE_1STPERSON);
    if(!allowed){requested.exchange(0);restoreNear();return;}
    mode=(mode+requested.exchange(0))%3;
    if(!mode){restoreNear();return;}
    CVector head{};ped->GetBonePosition(8,&head);
    if(!finite(head)||!finite(cam->Source)||!finite(cam->Front)){restoreNear();return;}
    auto pos=ped->m_pPed->GetPosition();
    const float dx=head.x-pos.x,dy=head.y-pos.y,dz=head.z-pos.z;
    if(dx*dx+dy*dy+dz*dz>9.f){restoreNear();return;}
    if(mode==1){restoreNear();cam->Source.x+=(head.x-cam->Source.x)*.33f;cam->Source.y+=(head.y-cam->Source.y)*.33f;cam->Source.z+=(head.z-cam->Source.z)*.33f;return;}
    if(!firstApplied&&Scene.m_pRwCamera){savedNear=Scene.m_pRwCamera->nearPlane;if(!std::isfinite(savedNear)||savedNear<.01f)savedNear=.9f;}
    cam->Source.x=head.x+cam->Front.x*.12f;
    cam->Source.y=head.y+cam->Front.y*.12f;
    cam->Source.z=head.z+.035f+cam->Front.z*.12f;
    setNear(.06f);firstApplied=true;
}
