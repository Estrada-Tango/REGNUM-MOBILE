// Per-network-vehicle style. Only exact paint/glass markers are modified, and
// only during the native editable-material render scope. No model-global edits.
#include "main.h"
#include "game/core/game.h"
#include "game/core/Streaming.h"
#include "game/Enums/eCarNodes.h"
#include "net/netgame.h"
#include "game/vehicles/vehicle.h"
#include "game/modelinfo/ModelInfo.h"
#include "game/modelinfo/VehicleModelInfo.h"
#include "game/renderer/Shadows.h"
#include "game/renderer/Coronas.h"
#include "game/collision/ColModel.h"
#include "game/fakerw/RenderWare.h"
#include <cctype>
#include <string>
#include "game/fakerw/rpworld.h"
#include "vendor/armhook/patch.h"
#include "AxiomStyling.h"
#include <array>
#include <algorithm>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstring>
extern CNetGame* pNetGame;
namespace {
struct Style {int n=0,nr=0xffffff,l=-1,t=-1,b1=-1,b2=-1,s=0,a=0; bool active=false;};
std::array<Style,MAX_VEHICLES> styles{};
std::vector<int> activeIds;
Style* current=nullptr;
CVehicle* currentVehicle=nullptr;
int headColor=-1;
bool previewGui=false, glassFrame=false;
int lampFrame=-1;
const char* (*frameName)(RwFrame*)=nullptr;
RwTexture** lightsTex=nullptr; RwTexture** lightsOnTex=nullptr;
struct SavedMaterial {RpMaterial* mat; RwRGBA color; RwTexture* tex; RwSurfaceProperties surf;};
std::vector<SavedMaterial> saved;
void RestoreMaterials(){for(auto it=saved.rbegin();it!=saved.rend();++it){it->mat->color=it->color;it->mat->texture=it->tex;it->mat->surfaceProps=it->surf;}saved.clear();}
RwRGBA RGB(int c,uint8_t a=255){return {uint8_t(c>>16),uint8_t(c>>8),uint8_t(c),a};}
Style* Find(CVehicle* gta){if(activeIds.empty()||!gta||!pNetGame||!pNetGame->GetVehiclePool())return nullptr;auto* pool=pNetGame->GetVehiclePool();for(int i:activeIds){auto* w=pool->GetAt(i);if(w&&w->m_pVehicle==gta)return &styles[i];}return nullptr;}
bool Preview(CVehicle* gta){if(!previewGui||!gta||!pNetGame||!pNetGame->GetVehiclePool())return false;auto* w=pNetGame->GetVehiclePool()->FindVehicle(gta);return w&&w->IsDriverLocalPlayer();}
// Each phase is long enough to show on a mobile frame; no changes to actual vehicle sirens.
int Flash(const Style& s,int side,uint32_t now){switch(s.s){case 1:return (now/240)%2==side?(side?0x2040ff:0xff2020):-1;case 2:return (now/240)%2==side?0xffffff:-1;case 3:{int phase=(now/140)%8;return phase==0||phase==2||phase==4?0xffffff:-1;}case 4:return (now/220)%2==0?0xffffff:-1;default:return -1;}}
bool GlassName(const char* raw){if(!raw)return false;std::string n(raw,strnlen(raw,32));for(auto& c:n)c=char(std::tolower(static_cast<unsigned char>(c)));if(n.find("light")!=std::string::npos||n.find("lamp")!=std::string::npos||n.find("mirror")!=std::string::npos)return false;for(const char* token:{"glass","window","windscreen","windshield","toner","tint","steklo"})if(n.find(token)!=std::string::npos)return true;return false;}
int LampName(const char* raw){if(!raw)return -1;std::string n(raw,strnlen(raw,32));for(auto& c:n)c=char(std::tolower(static_cast<unsigned char>(c)));if(n.find("rear")!=std::string::npos||n.find("tail")!=std::string::npos||n.find("brake")!=std::string::npos||n.find("turn")!=std::string::npos)return -1;bool front=false;for(const char* t:{"headlight","headlamp","frontlight","front_light","head_light"})if(n.find(t)!=std::string::npos)front=true;if(!front)return -1;if(n.find("left")!=std::string::npos||n.find("_l")!=std::string::npos)return 0;if(n.find("right")!=std::string::npos||n.find("_r")!=std::string::npos)return 1;return 2;}
void (*origSet)(RpClump*)=nullptr;void (*origReset)(RpClump*)=nullptr;RpMaterial* (*origMat)(RpMaterial*,void*)=nullptr;RpAtomic* (*origAtomic)(RpAtomic*,void*)=nullptr;
void SetMaterials(RpClump* clump){current=nullptr;currentVehicle=nullptr;glassFrame=false;lampFrame=-1;if(!activeIds.empty()&&clump&&pNetGame&&pNetGame->GetVehiclePool()){auto* pool=pNetGame->GetVehiclePool();for(int i:activeIds){auto* w=pool->GetAt(i);if(w&&w->m_pVehicle&&w->m_pVehicle->m_pRwClump==clump){current=&styles[i];currentVehicle=w->m_pVehicle;break;}}}if(origSet)origSet(clump);current=nullptr;currentVehicle=nullptr;glassFrame=false;lampFrame=-1;}
void ResetMaterials(RpClump* clump){RestoreMaterials();if(origReset)origReset(clump);}
RpAtomic* Atomic(RpAtomic* atom,void* d){bool old=glassFrame;int oldLamp=lampFrame;glassFrame=false;lampFrame=-1;if(current&&atom&&frameName&&RpAtomicGetFrame(atom)){auto* n=frameName(RpAtomicGetFrame(atom));glassFrame=GlassName(n);lampFrame=LampName(n);}auto* result=origAtomic?origAtomic(atom,d):atom;glassFrame=old;lampFrame=oldLamp;return result;}
RpMaterial* Mat(RpMaterial* m,void* d){if(!origMat)return m;if(!m)return origMat(m,d);auto before=m->color;auto* tex=m->texture;int c=-1;uint8_t alpha=before.alpha;bool flash=false;
 if(current){
  bool light=lightsTex&&tex&&tex==*lightsTex;
  int side=-1;if(before.red==255&&before.green==175&&before.blue==0)side=0;else if(before.red==0&&before.green==255&&before.blue==200)side=1;else if(!light){int named=tex?LampName(tex->name):-1;side=lampFrame>=0?lampFrame:named;}
  if(side>=0){int f=Flash(*current,side==2?0:side,GetTickCount());if(side==2&&f<0)f=Flash(*current,1,GetTickCount());if(f>=0){c=f;flash=true;}else if(current->l>=0&&currentVehicle&&(currentVehicle->GetLightsStatus()||Preview(currentVehicle))){c=current->l;flash=true;}}
  else if(!light&&before.red==60&&before.green==255&&before.blue==0){c=current->b1;alpha=255;}
  else if(!light&&before.red==255&&before.green==0&&before.blue==175){c=current->b2;alpha=255;}
  else if(!light&&current->t>=0&&before.alpha!=0){bool marker=before.red==255&&before.green==255&&before.blue==0;bool named=tex&&GlassName(tex->name);bool neutral=std::max({before.red,before.green,before.blue})-std::min({before.red,before.green,before.blue})<30;bool transparent=before.alpha<255&&neutral;if(marker||named||glassFrame||transparent){c=current->t;alpha=uint8_t(current->a);}}
 }
 auto* result=origMat(m,d);if(c>=0){saved.push_back({m,m->color,m->texture,m->surfaceProps});m->color=RGB(c,alpha);if(flash){if(lightsTex&&tex==*lightsTex&&lightsOnTex&&*lightsOnTex)m->texture=*lightsOnTex;m->surfaceProps.ambient=1.0f;m->surfaceProps.diffuse=1.0f;}}return result;}
bool (*origHead)(CVehicle*,int,CMatrix*,uint8_t,uint8_t)=nullptr;
bool Head(CVehicle* v,int id,CMatrix* mat,uint8_t side,uint8_t flags){int old=headColor;auto* s=Find(v);headColor=s?s->l:-1;if(s){int f=Flash(*s,side?1:0,GetTickCount());if(f>=0)headColor=f;}bool result=origHead?origHead(v,id,mat,side,flags):false;headColor=old;return result;}
void (*origReflection)(CVehicle*,CMatrix*,uint32_t,uint8_t,uint8_t)=nullptr;
void Reflection(CVehicle* v,CMatrix* mat,uint32_t flags,uint8_t left,uint8_t right){int old=headColor;auto* s=Find(v);headColor=s?s->l:-1;if(origReflection)origReflection(v,mat,flags,left,right);headColor=old;}
using CoronaFn=void(*)(uint64_t,CEntity*,uint8_t,uint8_t,uint8_t,uint8_t,const CVector&,float,float,RwTexture*,uint8_t,uint8_t,uint8_t,uint8_t,float,bool,float,bool,float,bool,bool);
CoronaFn origCorona=nullptr;
void Corona(uint64_t id,CEntity* e,uint8_t r,uint8_t g,uint8_t b,uint8_t a,const CVector& p,float size,float far,RwTexture* tex,uint8_t flare,uint8_t refl,uint8_t obs,uint8_t unused,float angle,bool longd,float near,bool fade,float speed,bool below,bool delay){if(headColor>=0){auto c=RGB(headColor);r=c.red;g=c.green;b=c.blue;}if(origCorona)origCorona(id,e,r,g,b,a,p,size,far,tex,flare,refl,obs,unused,angle,longd,near,fade,speed,below,delay);}
using LightShadowFn=void(*)(CVehicle*,int,RwTexture*,CVector*,float,float,float,float,uint8_t,uint8_t,uint8_t,float);
LightShadowFn origLightShadow=nullptr;
void LightShadow(CVehicle* v,int id,RwTexture* t,CVector* p,float fx,float fy,float sx,float sy,uint8_t r,uint8_t g,uint8_t b,float angle){if(headColor>=0){auto c=RGB(headColor);r=c.red;g=c.green;b=c.blue;}if(origLightShadow)origLightShadow(v,id,t,p,fx,fy,sx,sy,r,g,b,angle);}
using ShadowFn=void(*)(uint8_t,RwTexture*,CVector*,float,float,float,float,int16_t,uint8_t,uint8_t,uint8_t,float,bool,float,CRealTimeShadow*,bool);
ShadowFn shadow=nullptr;RwTexture* glow=nullptr;
RwTexture* Glow(){if(glow)return glow;static uint32_t lastTry=0;uint32_t now=GetTickCount();if(lastTry&&now-lastTry<2000)return nullptr;lastTry=now;if(!RwImageCreate||!RwImageAllocatePixels||!RwImageDestroy||!RwRasterCreate||!RwRasterSetFromImage||!RwRasterDestroy)return nullptr;
 constexpr int N=128;auto* im=RwImageCreate(N,N,32);if(!im)return nullptr;if(!RwImageAllocatePixels(im)||!im->cpPixels||im->stride<N*4){RwImageDestroy(im);return nullptr;}
 for(int y=0;y<N;y++)for(int x=0;x<N;x++){float u=std::abs((x+.5f)*2/N-1),v=std::abs((y+.5f)*2/N-1);float d=std::pow(std::pow(u,3.f)+std::pow(v,3.f),1.f/3.f);float t=std::clamp((1.f-d)/.72f,0.f,1.f);int k=int(255.f*t*t*(3-2*t));auto* pixel=im->cpPixels+y*im->stride+x*4;pixel[0]=pixel[1]=pixel[2]=uint8_t(k);pixel[3]=255;}
 auto* r=RwRasterCreate(N,N,32,rwRASTERTYPETEXTURE|rwRASTERFORMAT8888);if(!r||!RwRasterSetFromImage(r,im)){if(r)RwRasterDestroy(r);RwImageDestroy(im);return nullptr;}RwImageDestroy(im);glow=RwTextureCreate(r);if(!glow){RwRasterDestroy(r);return nullptr;}RwTextureSetFilterMode(glow,rwFILTERLINEAR);std::snprintf(glow->name,sizeof glow->name,"axiom_neon_glow");Log("AXIOM style: soft glow texture ready");return glow;
}
void Project(CMatrix* m,CVector pos,float halfLen,float halfWidth,int color,int intensity,float height){if(!shadow||!m||color<0)return;auto* tex=Glow();if(!tex||!tex->raster)return;auto c=RGB(color);float norm=std::hypot(m->m_forward.x,m->m_forward.y);if(norm<.2f)return;float fx=m->m_forward.x/norm,fy=m->m_forward.y/norm;shadow(SHADOW_ADDITIVE,tex,&pos,fx*halfLen,fy*halfLen,fy*halfWidth,-fx*halfWidth,int16_t(intensity),c.red,c.green,c.blue,height,false,1.f,nullptr,true);}

int Rainbow(uint32_t now){float h=(now%6000)/1000.f;int k=int(h);int f=int((h-k)*255);switch(k){case 0:return 0xff0000|(f<<8);case 1:return ((255-f)<<16)|0xff00;case 2:return 0xff00|f;case 3:return ((255-f)<<8)|0xff;case 4:return (f<<16)|0xff;default:return 0xff0000|(255-f);}}
template<typename F,typename G> bool Hook(const char* sym,F fn,G* orig){auto addr=GlossSymbol(CHook::gloslib,sym,0);if(!addr)return false;GlossHook((void*)addr,(void*)fn,(void**)orig);return *orig!=nullptr;}
}
void AxiomStyleRead(const char* bytes,int len){if(!bytes||len<2||len>=220)return;char buf[220];memcpy(buf,bytes,len);buf[len]=0;int id=0;Style s;if(sscanf(buf,"{\"v\":%d,\"n\":%d,\"nr\":%d,\"l\":%d,\"t\":%d,\"b1\":%d,\"b2\":%d,\"s\":%d,\"a\":%d}",&id,&s.n,&s.nr,&s.l,&s.t,&s.b1,&s.b2,&s.s,&s.a)!=9)return;if(id<=0||id>=MAX_VEHICLES||s.n<0||s.n>4||s.s<0||s.s>4||s.a<0||s.a>255||s.nr<0||s.nr>0xffffff)return;for(int c:{s.l,s.t,s.b1,s.b2})if(c<-1||c>0xffffff)return;s.active=s.n||s.s||s.l>=0||s.t>=0||s.b1>=0||s.b2>=0;if(s.active&&!styles[id].active)activeIds.push_back(id);else if(!s.active&&styles[id].active)activeIds.erase(std::remove(activeIds.begin(),activeIds.end(),id),activeIds.end());styles[id]=s;}
void AxiomStyleClear(int id){if(id>=0&&id<MAX_VEHICLES){if(styles[id].active)activeIds.erase(std::remove(activeIds.begin(),activeIds.end(),id),activeIds.end());styles[id]={};}}
void AxiomStyleReset(){styles.fill(Style{});activeIds.clear();current=nullptr;currentVehicle=nullptr;headColor=-1;previewGui=false;}
void AxiomStyleGui(const char* bytes,int len){if(!bytes||len<2||len>=2048)return;char b[2048];memcpy(b,bytes,len);b[len]=0;int x=0;if(sscanf(b,"{\"c\":%d}",&x)==1&&x==1){previewGui=false;return;}if(strstr(b,"\"c\"")){previewGui=false;return;}if(strstr(b,"\"session\""))previewGui=true;}
void AxiomStyleProcess(int id,CVehicle* w){if(id<=0||id>=MAX_VEHICLES||!styles[id].active||!w||!w->m_pVehicle||!w->m_pVehicle->m_matrix||w->GetVehicleSubtype()!=VEHICLE_SUBTYPE_CAR)return;auto* gta=w->m_pVehicle;auto& s=styles[id];if(gta->GetDistanceFromCamera()>65.f)return;uint32_t now=GetTickCount();auto* m=gta->m_matrix;
 auto* base=CModelInfo::GetModelInfo(gta->m_nModelIndex);auto* info=base?base->AsVehicleModelInfoPtr():nullptr;float length=2.7f,width=1.55f;CVector center=m->m_pos;CVector localLight{.72f,2.1f,.15f};
 if(base&&base->GetColModel()){auto& box=base->GetColModel()->GetBoundingBox();float l=box.GetLength(),wi=box.GetWidth();if(std::isfinite(l)&&std::isfinite(wi)&&l>1.f&&l<12.f&&wi>.4f&&wi<4.f){length=l*.55f+.55f;width=wi*.60f+.42f;auto bc=box.GetCenter();center+=m->m_forward*bc.y+m->m_right*bc.x;localLight=CVector(wi*.36f,box.m_vecMax.y*.91f,std::clamp(box.m_vecMin.z+.6f,-.2f,.6f));}}
 if(s.n){int color=s.nr;if(s.n==2)color=Rainbow(now);if(s.n==4){static const int colors[]={0xff0000,0x00ff00,0x0000ff,0xffffff};color=colors[(now/180)%4];}if(s.n!=3||(now/450)%2==0){center.z+=.35f;Project(m,center,length,width,color,220,3.0f);}}
 if(s.l<0&&!s.s)return;
 if(info&&info->m_pVehicleStruct){auto p=info->m_pVehicleStruct->m_avDummyPos[DUMMY_LIGHT_FRONT_MAIN];if(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)>.05f&&p.y>.1f&&p.y<8.f)localLight=p;}
 bool lamps=gta->GetLightsStatus()||Preview(gta);
 for(int side=0;side<2;side++){CVector v=localLight;v.x=side?std::abs(v.x):-std::abs(v.x);CVector pos=m->m_pos+m->m_right*v.x+m->m_forward*(v.y+.05f)+m->m_up*v.z;int flash=Flash(s,side,now);int color=flash>=0?flash:(lamps?s.l:-1);if(color<0)continue;auto c=RGB(color);
  // World-space registrations do not depend on a model's attach transform or corona lifetime.
  if(gpCoronaTexture&&gpCoronaTexture[eCoronaType::CORONATYPE_SHINYSTAR])CCoronas::RegisterCorona(uint32_t(0x70000000u+id*4+side),nullptr,c.red,c.green,c.blue,flash>=0?255:190,&pos,flash>=0?0.80f:.55f,65.f,eCoronaType::CORONATYPE_SHINYSTAR,eCoronaFlareType::FLARETYPE_NONE,false,true,0,0.f,false,0.f,0,255.f,false,false);
  pos+=m->m_forward*1.7f;pos.z+=.25f;Project(m,pos,2.7f,.95f,color,flash>=0?180:125,3.0f);
 }
}
namespace {
void (*origSetLightDamage)(void*,int,unsigned)=nullptr;
unsigned (*origGetLightDamage)(const void*,int)=nullptr;
void SetLightDamage(void* d,int light,unsigned status){if(origSetLightDamage)origSetLightDamage(d,light,(light==0||light==1)?0u:status);}
unsigned GetLightDamage(const void* d,int light){return light==0||light==1?0u:(origGetLightDamage?origGetLightDamage(d,light):0u);}
}
void AxiomStyleInstall(){if(VER_x32)return;Hook("_ZN14CDamageManager14SetLightStatusE7eLightsj",SetLightDamage,&origSetLightDamage);Hook("_ZNK14CDamageManager14GetLightStatusE7eLights",GetLightDamage,&origGetLightDamage);auto sym=[](const char* n){return GlossSymbol(CHook::gloslib,n,0);};frameName=(decltype(frameName))sym("_Z16GetFrameNodeNameP7RwFrame");lightsTex=(RwTexture**)sym("_ZN17CVehicleModelInfo17ms_pLightsTextureE");lightsOnTex=(RwTexture**)sym("_ZN17CVehicleModelInfo19ms_pLightsOnTextureE");if(sym("_ZN17CVehicleModelInfo20SetEditableMaterialsEP7RpClump")&&sym("_ZN17CVehicleModelInfo22ResetEditableMaterialsEP7RpClump")&&sym("_ZN17CVehicleModelInfo22SetEditableMaterialsCBEP10RpMaterialPv")){bool a=Hook("_ZN17CVehicleModelInfo22ResetEditableMaterialsEP7RpClump",ResetMaterials,&origReset);if(a&&Hook("_ZN17CVehicleModelInfo20SetEditableMaterialsEP7RpClump",SetMaterials,&origSet))if(Hook("_ZN17CVehicleModelInfo22SetEditableMaterialsCBEP10RpMaterialPv",Mat,&origMat))Hook("_ZN17CVehicleModelInfo22SetEditableMaterialsCBEP8RpAtomicPv",Atomic,&origAtomic);}
 if(Hook("_ZN8CVehicle17DoHeadLightEffectEiR7CMatrixhh",Head,&origHead)){Hook("_ZN8CCoronas14RegisterCoronaEyP7CEntityhhhhRK7CVectorffP9RwTexturehhhhfbfbfbb",Corona,&origCorona);Hook("_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf",LightShadow,&origLightShadow);Hook("_ZN8CVehicle21DoHeadLightReflectionER7CMatrixjhh",Reflection,&origReflection);}
 shadow=(ShadowFn)sym("_ZN8CShadows23StoreShadowToBeRenderedEhP9RwTextureP7CVectorffffshhhfbfP15CRealTimeShadowb");Log("AXIOM style V73: material=%d glassFrame=%d lights=%d neon=%d",origMat!=nullptr,origAtomic&&frameName,origHead&&origCorona,shadow!=nullptr);}

// Per-instance wheel geometry; never edit shared model data.
namespace {
struct WheelFrameState { RwFrame* frame=nullptr; RwMatrix before{}, after{}; bool applied=false; };
struct WheelState { int h=0,sp=0,f=0,r=0,w=0,rf=0,rr=0,rim=0,installed=0; CVehicle* gta=nullptr; RpClump* clump=nullptr; uint32_t lastRequest=0; WheelFrameState frames[4]{}; bool received=false; };
std::array<WheelState,MAX_VEHICLES> wheelStates{};
std::vector<int> wheelIds;
constexpr int rimModels[]={0,1025,1073,1074,1075,1076,1077,1078,1079,1080,1081,1082,1083,1084,1085,1096,1097,1098};
RwFrame* (*wheelFrameLookup)(RpClump*,const char*)=nullptr;
WheelState* FindWheel(CVehicle* gta){if(!gta||wheelIds.empty()||!pNetGame||!pNetGame->GetVehiclePool())return nullptr;auto* pool=pNetGame->GetVehiclePool();for(int id:wheelIds){auto* w=pool->GetAt(id);if(w&&w->m_pVehicle==gta)return &wheelStates[id];}return nullptr;}
void BindWheel(WheelState& s,CVehicle* gta){if(s.gta!=gta||s.clump!=gta->m_pRwClump){s.gta=gta;s.clump=gta->m_pRwClump;s.installed=0;s.lastRequest=0;for(auto& f:s.frames)f={};}}
int WheelIndex(int node){switch(node){case CAR_WHEEL_RF:return 0;case CAR_WHEEL_LF:return 1;case CAR_WHEEL_RB:return 2;case CAR_WHEEL_LB:return 3;default:return -1;}}
RwFrame* WheelFrame(CVehicle* gta,int i){static const char* names[]={"wheel_rf_dummy","wheel_lf_dummy","wheel_rb_dummy","wheel_lb_dummy"};if(!wheelFrameLookup)wheelFrameLookup=(decltype(wheelFrameLookup))GlossSymbol(CHook::gloslib,"_ZN15CClumpModelInfo16GetFrameFromNameEP7RpClumpPKc",0);return wheelFrameLookup&&gta&&gta->m_pRwClump?wheelFrameLookup(gta->m_pRwClump,names[i]):nullptr;}
void RestoreWheel(WheelFrameState& f,RwFrame* frame){if(f.applied&&frame&&f.frame==frame){if(std::memcmp(&frame->modelling,&f.after,sizeof(RwMatrix))==0){frame->modelling=f.before;RwFrameUpdateObjects(frame);}}f={};}
bool ValidRim(int id){if(id<=0||id>=CModelInfo::NUM_MODEL_INFOS)return false;auto* info=CModelInfo::GetModelInfo(id);return info&&info->GetModelType()==MODEL_INFO_ATOMIC&&info->nCarmodId==2;}
}
void AxiomWheelRead(const char* bytes,int len){if(!bytes||len<2||len>=220)return;char b[220];memcpy(b,bytes,len);b[len]=0;int id,h,sp,f,r,w,rf,rr,rim;if(sscanf(b,"{\"v\":%d,\"n\":%d,\"nr\":%d,\"l\":%d,\"t\":%d,\"b1\":%d,\"b2\":%d,\"s\":%d,\"a\":%d}",&id,&h,&sp,&f,&r,&w,&rf,&rr,&rim)!=9)return;if(id<=0||id>=MAX_VEHICLES||h<-20||h>20||sp<0||sp>20||f<-15||f>0||r<-15||r>0||w<-20||w>40||rf<-20||rf>40||rr<-20||rr>40||rim<0||rim>17)return;auto& s=wheelStates[id];if(!s.received)wheelIds.push_back(id);s.received=true;s.h=h;s.sp=sp;s.f=f;s.r=r;s.w=w;s.rf=rf;s.rr=rr;s.rim=rim;}
void AxiomWheelClear(int id){if(id>=0&&id<MAX_VEHICLES){wheelStates[id]={};wheelIds.erase(std::remove(wheelIds.begin(),wheelIds.end(),id),wheelIds.end());}}
void AxiomWheelReset(){wheelStates.fill(WheelState{});wheelIds.clear();}
int AxiomWheelHeight(int id){return id>0&&id<MAX_VEHICLES&&wheelStates[id].received?wheelStates[id].h:0;}
void AxiomWheelBefore(CVehicle* gta,int node){int i=WheelIndex(node);if(i<0)return;auto* s=FindWheel(gta);if(!s)return;BindWheel(*s,gta);RestoreWheel(s->frames[i],WheelFrame(gta,i));}
void AxiomWheelAfter(CVehicle* gta,int node){int i=WheelIndex(node);if(i<0)return;auto* s=FindWheel(gta);if(!s)return;BindWheel(*s,gta);auto* frame=WheelFrame(gta,i);if(!frame)return;int cam=i<2?s->f:s->r,rad=i<2?s->rf:s->rr;if(!s->sp&&!cam&&!rad&&!s->w&&!s->h)return;auto& state=s->frames[i];state.frame=frame;state.before=frame->modelling;auto& m=frame->modelling;float side=(i%2==0?1.f:-1.f),angle=side*cam*0.01745329252f,cs=std::cos(angle),sn=std::sin(angle);auto rot=[&](RwV3d& v,float k){float x=v.x,z=v.z;v.x=(x*cs+z*sn)*k;v.y*=k;v.z=(-x*sn+z*cs)*k;};rot(m.right,1.f+s->w*.01f);rot(m.up,1.f+rad*.01f);rot(m.at,1.f+rad*.01f);m.pos.x+=side*s->sp*.01f;m.pos.z-=s->h*.01f;RwMatrixUpdate(&m);RwFrameUpdateObjects(frame);state.after=m;state.applied=true;}
void AxiomWheelProcess(int id,CVehicle* w){if(id<=0||id>=MAX_VEHICLES||!wheelStates[id].received||!w||!w->m_pVehicle||w->GetVehicleSubtype()!=VEHICLE_SUBTYPE_CAR)return;auto* gta=w->m_pVehicle;if(GamePool_Vehicle_GetAt(w->m_dwGTAId)!=gta||!gta->m_pRwClump)return;auto& s=wheelStates[id];BindWheel(s,gta);int want=rimModels[s.rim];if(want==s.installed)return;if(want){if(!ValidRim(want))return;auto* info=CModelInfo::GetModelInfo(want);if(!CStreaming::GetInfo(want).IsLoaded()||!info->m_pRwObject){uint32_t now=GetTickCount();if(!s.lastRequest||now-s.lastRequest>1500){s.lastRequest=now;CStreaming::RequestModel(want,STREAMING_GAME_REQUIRED);}return;}}for(int i=0;i<4;i++)RestoreWheel(s.frames[i],WheelFrame(gta,i));if(s.installed&&ValidRim(s.installed))gta->RemoveVehicleUpgrade(s.installed);s.installed=0;if(want){gta->AddVehicleUpgrade(want);s.installed=want;}}
