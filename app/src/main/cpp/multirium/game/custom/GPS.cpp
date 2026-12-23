//
// Created by viski on 10.04.2025.
//

#include "GPS.h"
#include "game/peds/playerped.h"
#include "game.h"
#include "gui/gui.h"
#include "CUtil.h"
#include "net/netgame.h"
#include "Radar.h"
#include "game/core/widgets/TouchInterface.h"
#include "Streaming.h"
#include "game/control/PathFind.h"
#include "game/mobilemenu/MobileMenu.h"
#include "GpsRouteMath.h"
#include "GpsSectorGrid.h"
#include "GpsRoadGraph.h"
#include <future>
#include <memory>
#include <dirent.h>
#include "java/CHud.h"
#include "game/core/Camera.h"
#include "game/renderer/Sprite.h"
#include <atomic>
#include <array>
#include <vector>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <mutex>
#include <jni.h>
#include "vendor/json/json.hpp"

extern CGame *pGame;
extern CGUI *pGUI;
extern CNetGame *pNetGame;


CVector GPS::to;
bool GPS::enabled = false;

namespace {
using GpsRouteMath::Point;
// The native symbol and the two layouts below were verified in the supplied
// ARMv7 and AArch64 libGTASA.so (LoadPathFindData / DoPathSearch).
// Explicit ABI types: do not use uint64_t for the ARMv7 this pointer.
using PathSearch = void (*)(void*, uint8_t, RwV3d, uint32_t, RwV3d,
    CNodeAddress*, int16_t*, int32_t, float*, float, CNodeAddress*, float,
    bool, uint32_t, bool, bool);
using FindClosest = uint32_t (*)(void*, RwV3d, uint8_t, float, bool, bool, bool, bool, bool);
using RequestModel = void (*)(int32_t,int32_t);
using Transform = void (*)(CVector2D&, const CVector2D&);
void* routePaths = nullptr;
PathSearch routeSearch = nullptr;
FindClosest routeClosest = nullptr;
RequestModel requestRoadModel = nullptr;
uint64_t ownedKeep = 0;
bool waitingForRoads = false;
std::atomic<int> roadState{0};
std::future<std::unique_ptr<GpsRoadGraph::Graph>> diskGraphJob;
std::unique_ptr<GpsRoadGraph::Graph> diskGraph;
uint32_t lastDiskAttempt=0;
std::unique_ptr<GpsRoadGraph::Graph> loadDiskGraph(std::string root){
    auto graph=std::make_unique<GpsRoadGraph::Graph>();
    if(!root.empty()&&root.back()!='/')root+='/';
    // Explicitly load the archive actually opened by the CRMP engine.
    const auto mapAreas=graph->loadMapArchives(root);
    Log("[GPS104] DATA/MAPS/paths.IMG accepted areas=%u",mapAreas);
    if(mapAreas==0){
        const auto candidate=root+"DATA/MAPS/paths.IMG";
        if(FILE* f=std::fopen(candidate.c_str(),"rb")){
            unsigned char h[8]{};const auto n=std::fread(h,1,sizeof(h),f);std::fclose(f);
            Log("[GPS104] paths.IMG opened, header bytes=%zu magic=%02x %02x %02x %02x entries=%u (no accepted nodes)",n,h[0],h[1],h[2],h[3],GpsRoadGraph::u32(h+4));
        }else Log("[GPS104] paths.IMG not readable at expected location");
    }
    for(unsigned a=0;a<64;++a){if(graph->hasArea(a))continue;const auto name="nodes"+std::to_string(a)+".dat";
        for(const auto* dir:{"data/paths/","DATA/PATHS/","data/Paths/","data/","SAMP/paths/","paths/"})
            if(graph->loadFile(a,root+dir+name))break;
    }
    if(graph->areaCount()<64){for(const auto* dir:{"DATA/MAPS/","data/maps/","DATA/maps/","data/MAPS/","models/","MODELS/","SAMP/","DATA/","data/",""}){
        const auto folder=root+dir;DIR* d=opendir(folder.c_str());if(!d)continue;
        while(auto* e=readdir(d)){std::string name=e->d_name;if(name.size()<4)continue;auto ext=name.substr(name.size()-4);for(auto& c:ext)c=char(std::tolower(static_cast<unsigned char>(c)));if(ext==".img")graph->loadImg(folder+name);if(graph->areaCount()==64)break;}
        closedir(d);if(graph->areaCount()==64)break;
    }}
    return graph;
}
void pollDiskGraph(uint32_t now){
    if(diskGraphJob.valid()){
        if(diskGraphJob.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){
            try{diskGraph=diskGraphJob.get();Log("[GPS104] cache areas=%u nodes=%zu",diskGraph->areaCount(),diskGraph->count());}catch(...){Log("[GPS104] cache read failed");}
        }else return;
    }
    if((!diskGraph||diskGraph->areaCount()==0)&&g_pszStorage&&*g_pszStorage&&(!lastDiskAttempt||now-lastDiskAttempt>30000u)){
        lastDiskAttempt=now;diskGraphJob=std::async(std::launch::async,loadDiskGraph,std::string(g_pszStorage));
    }
}
constexpr unsigned kAreas = 72;
constexpr size_t kNodesOffset = VER_x32 ? 0x804 : 0x1008;
constexpr size_t kCountOffset = VER_x32 ? 0xfe4 : 0x1fc8;
static_assert(RESOURCE_ID_DAT == 25511 && TOTAL_DAT_MODEL_IDS == 64);
Transform worldToRadar = nullptr, radarToScreen = nullptr;
std::atomic<bool> serverRoute{false};
// Only pending request data crosses the JNI/network thread boundary.
std::mutex mapRequestMutex;
struct MapRequest {int q=0,op=0; CVector target{}; uint32_t when=0; int id=-1;};
MapRequest pendingMap;
bool confirmedMapRoute=false;
CVector confirmedMapTarget{};
int confirmedMapId=-1;
std::mutex targetHudMutex;
std::vector<float> targetHudSnapshot;
uint32_t targetHudAt=0;
std::atomic<unsigned> routeEpoch{0};
unsigned seenEpoch = 0;
constexpr int kMaxNodes = 2000;
std::array<CNodeAddress,kMaxNodes> addresses{};
std::vector<Point> path;
std::mutex hudMapMutex;
std::vector<float> hudMapSnapshot;
std::atomic<bool> hudMapValid{false};
uint32_t hudMapPublishedAt=0;
uint32_t routeClock();
void publishHud(std::vector<float> v){std::lock_guard<std::mutex> l(hudMapMutex);hudMapSnapshot.swap(v);hudMapPublishedAt=routeClock();hudMapValid.store(!hudMapSnapshot.empty(),std::memory_order_release);}
uint32_t routeClock(){return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
CVector lastOrigin{}, lastTarget{};
uint32_t lastSearch = 0;
bool attempted = false;
const char* lastStatus = nullptr;
void status(const char* value) {
    if (!lastStatus || std::strcmp(lastStatus,value)!=0) {
        Log("[GPS49.3] %s",value); lastStatus=value;
    }
}

bool validPos(const CVector& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) &&
           std::abs(v.x) < 100000.f && std::abs(v.y) < 100000.f && std::abs(v.z) < 100000.f;
}
float distance2(const CVector& a,const CVector& b) {
    const float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
    return dx*dx+dy*dy+dz*dz;
}
void releaseRoadPins(uint64_t desired) {
    const uint64_t release = ownedKeep & ~desired;
    for (unsigned area=0;area<GpsSectorGrid::kAreas;++area) {
        const uint64_t bit=uint64_t{1}<<area;
        if (release & bit) CStreaming::GetInfo(DATToModelId(area)).ClearFlags(STREAMING_KEEP_IN_MEMORY);
    }
    ownedKeep &= desired;
}
void clearRoute() { path.clear(); attempted=false; waitingForRoads=false; releaseRoadPins(0); }
CPathNode* areaNodes(unsigned area, int32_t& count) {
    count=0;
    if (!routePaths || area>=kAreas) return nullptr;
    const auto* bytes=static_cast<const unsigned char*>(routePaths);
    CPathNode* nodes=nullptr;
    std::memcpy(&nodes,bytes+kNodesOffset+area*sizeof(nodes),sizeof(nodes));
    std::memcpy(&count,bytes+kCountOffset+area*sizeof(count),sizeof(count));
    if (!nodes || count<=0 || count>65536) return nullptr;
    return nodes;
}
const CPathNode* getNode(CNodeAddress address) {
    if (!address.IsValid()) return nullptr;
    int32_t count=0;
    auto* nodes=areaNodes(address.m_wAreaId,count);
    if (!nodes || address.m_wNodeId>=count) return nullptr;
    const auto& n=nodes[address.m_wNodeId];
    if (n.m_wAreaId!=address.m_wAreaId || n.m_wNodeId!=address.m_wNodeId) return nullptr;
    return &n;
}
bool readNode(CNodeAddress address, Point& pos) {
    const auto* n=getNode(address);
    if (!n) return false;
    const CVector v=n->GetPosition();
    if (!validPos(v)) return false;
    pos={v.x,v.y}; return true;
}
// CGame::Process still calls the native CStreaming::Update each frame, but
// CPathFind::UpdateStreaming is commented out. Ask the existing streaming
// queue only for registered DAT models near this GPS route. Never block on IO,
// never request a model with no CD directory entry, never globally unload paths.
void requestSectors(const CVector& origin,const CVector& target) {
    const uint64_t desired=GpsSectorGrid::mask(origin.x,origin.y,target.x,target.y);
    releaseRoadPins(desired);
    int registered=0, loaded=0, needed=0, nearbyLoaded=0, missing=0, pending=0, queued=0, stale=0;
    constexpr int kNewRequestsPerSearch=4;
    for (unsigned area=0;area<GpsSectorGrid::kAreas;++area) {
        const uint64_t bit=uint64_t{1}<<area;
        auto& info=CStreaming::GetInfo(DATToModelId(area));
        const bool exists=info.HasCdPosnAndSize();
        int32_t count=0;
        const bool ready=areaNodes(area,count)!=nullptr;
        registered+=exists; loaded+=ready;
        if (!(desired&bit)) continue;
        ++needed;
        if (ready) {++nearbyLoaded; continue;}
        if (!exists) {++missing; continue;}
        if (info.IsLoaded()) {++stale; continue;}
        const bool inFlight=info.m_nLoadState!=LOADSTATE_NOT_LOADED;
        if (inFlight) {++pending; continue;}
        if (!requestRoadModel || queued>=kNewRequestsPerSearch) {++pending; continue;}
        const bool alreadyKept=info.DoKeepInMemory();
        requestRoadModel(DATToModelId(area),STREAMING_KEEP_IN_MEMORY);
        if (!alreadyKept && info.DoKeepInMemory()) ownedKeep|=bit;
        ++queued; ++pending;
    }
    waitingForRoads=pending>0 || diskGraphJob.valid();
    Log("[GPS49.3] sectors registered=%d/64 loaded=%d/64 needed=%d nearbyLoaded=%d missing=%d pending=%d queued=%d stale=%d",
        registered,loaded,needed,nearbyLoaded,missing,pending,queued,stale);
}
CNodeAddress unpackAddress(uint32_t packed) {
    return {static_cast<uint16_t>(packed & 0xffffu),static_cast<uint16_t>(packed >> 16)};
}
uint32_t packAddress(CNodeAddress a) {
    return uint32_t(a.m_wAreaId)|(uint32_t(a.m_wNodeId)<<16);
}
CNodeAddress nearest(const CVector& pos) {
    if (!routeClosest) return {};
    auto find=[&](float radius) {
        return unpackAddress(routeClosest(routePaths,RwV3d{pos.x,pos.y,pos.z},
            static_cast<uint8_t>(PATH_TYPE_VEH),radius,false,false,false,false,false));
    };
    auto a=find(250.f);
    if (!getNode(a)) a=find(500.f);
    return getNode(a)?a:CNodeAddress{};
}
void rebuild(const CVector& origin,const CVector& target,uint32_t now) {
    path.clear(); attempted=true; lastSearch=now; lastOrigin=origin; lastTarget=target; roadState.store(1,std::memory_order_relaxed);
    pollDiskGraph(now);
    if(diskGraph){auto road=diskGraph->route({origin.x,origin.y},{target.x,target.y});if(road.size()>=2){
        path=GpsRouteMath::rounded(road);waitingForRoads=false;releaseRoadPins(0);status("cache road route ready");return;
    }}
    if (!routePaths || !routeSearch) {status("path symbols unavailable"); return;}
    if (!GpsSectorGrid::inside(origin.x,origin.y) || !GpsSectorGrid::inside(target.x,target.y)) {
        releaseRoadPins(0); waitingForRoads=false; status("coordinates outside native road grid"); return;
    }
    requestSectors(origin,target);
    // Independently copy the real loaded engine graph, not the native search scratch lists.
#if !VER_x32
    GpsRoadGraph::Graph live;
    const auto* bytes=static_cast<const unsigned char*>(routePaths);
    for(unsigned a=0;a<64;++a){int32_t n=0;const auto* nodes=areaNodes(a,n);if(!nodes)continue;
        int32_t cars=0,links=0;const uint32_t* adjacency=nullptr;
        std::memcpy(&cars,bytes+0x20e8+a*4,4);std::memcpy(&links,bytes+0x2448+a*4,4);std::memcpy(&adjacency,bytes+0x1488+a*sizeof(adjacency),sizeof(adjacency));
        if(cars<0||cars>n||links<=0||links>65535||!adjacency)continue;
        GpsRoadGraph::Area area;area.nodes.resize(n);area.links.assign(adjacency,adjacency+links);
        for(int i=0;i<n;++i){const auto& v=nodes[i];auto& r=area.nodes[i];const auto p=v.GetPosition();r.pos={p.x,p.y};r.z=p.z;r.base=uint16_t(v.m_wBaseLinkId);r.count=v.m_nNumLinks;
            r.road=i<cars&&!v.m_bWaterNode&&v.m_wAreaId==a&&v.m_wNodeId==i&&r.base<=links&&r.count<=links-r.base;}
        live.setArea(a,std::move(area));
    }
    auto road=live.route({origin.x,origin.y},{target.x,target.y});if(road.size()>=2){path=GpsRouteMath::rounded(road);status("loaded road route ready");return;}
#endif
    const auto from=nearest(origin); auto to=nearest(target);
    const auto* fromNode=getNode(from); const auto* toNode=getNode(to);
    Log("[GPS49.3] nearest origin=%u:%u flood=%d target=%u:%u flood=%d",
        unsigned(from.m_wAreaId),unsigned(from.m_wNodeId),fromNode?int(fromNode->m_nFloodFill):-1,
        unsigned(to.m_wAreaId),unsigned(to.m_wNodeId),toNode?int(toNode->m_nFloodFill):-1);
    if (!fromNode || !toNode) {status(waitingForRoads?"waiting for road sectors":"no nearby vehicle nodes"); return;}
    if (fromNode->m_nFloodFill!=toNode->m_nFloodFill) {status("road nodes belong to different networks"); return;}
    if (from==to) {status("both positions resolve to the same road node"); return;}
    int16_t count=0; float distance=0.f;
    // Pass explicit nearest-node hints after validating them in the loaded graph.
    routeSearch(routePaths,static_cast<uint8_t>(PATH_TYPE_VEH),RwV3d{origin.x,origin.y,origin.z},
        packAddress(from),RwV3d{target.x,target.y,target.z},addresses.data(),&count,kMaxNodes,
        &distance,500.f,&to,10000.f,false,UINT32_MAX,false,false);
    Log("[GPS49.3] search origin %.1f %.1f %.1f target %.1f %.1f %.1f nodes=%d distance=%.1f",
        origin.x,origin.y,origin.z,target.x,target.y,target.z,int(count),distance);
    if (count<2 || count>kMaxNodes) {status(waitingForRoads?"waiting for road sectors":"no road path; direction only"); return;}
    path.reserve(count);
    for (int i=0;i<count;++i) {
        Point p{};
        if (!readNode(addresses[i],p)) {
            Log("[GPS49.3] rejected node %d area=%u node=%u",i,unsigned(addresses[i].m_wAreaId),unsigned(addresses[i].m_wNodeId));
            status("invalid road node; direction only"); path.clear(); return;
        }
        path.push_back(p);
    }
    // Normalize ordering even if the native result is returned target-first.
    auto fromOrigin=[&](Point p){float x=p.x-origin.x,y=p.y-origin.y;return x*x+y*y;};
    if (fromOrigin(path.back())<fromOrigin(path.front())) std::reverse(path.begin(),path.end());
    path=GpsRouteMath::rounded(path);
}
// Draw during CGUI::Render, after the native radar has been rendered.
// No RenderWare state reads/writes are needed here.
bool screenSegment(Point a, Point b, float radius, ImVec2& sa, ImVec2& sb) {
    CVector2D wa(a.x,a.y),wb(b.x,b.y),ra(0.f,0.f),rb(0.f,0.f);
    worldToRadar(ra,wa); worldToRadar(rb,wb);
    a={ra.x,ra.y}; b={rb.x,rb.y};
    if (!GpsRouteMath::clip(a,b,radius)) return false;
    CVector2D ca(a.x,a.y),cb(b.x,b.y),pa(0.f,0.f),pb(0.f,0.f);
    radarToScreen(pa,ca); radarToScreen(pb,cb);
    if (!GpsRouteMath::finite({pa.x,pa.y}) || !GpsRouteMath::finite({pb.x,pb.y})) return false;
    sa=ImVec2(pa.x,pa.y); sb=ImVec2(pb.x,pb.y);
    return std::hypot(sb.x-sa.x,sb.y-sa.y)>.05f;
}
int drawRoad(ImDrawList* dl,float radius,float width) {
    int count=0;
    for (size_t i=1;i<path.size();++i) {
        ImVec2 a,b;
        if (!screenSegment(path[i-1],path[i],radius,a,b)) continue;
        dl->AddLine(a,b,IM_COL32(35,30,12,255),width+2.f);
        dl->AddLine(a,b,IM_COL32(235,22,55,255),width);
        ++count;
    }
    return count;
}
// Deliberately dashed and light-colored: this is only a bearing, not a road route.
void drawBearing(ImDrawList* dl,const CVector& origin,const CVector& target,float radius,float width) {
    ImVec2 a,b;
    if (!screenSegment({origin.x,origin.y},{target.x,target.y},radius,a,b)) return;
    const float len=std::hypot(b.x-a.x,b.y-a.y);
    if (len<1.f) return;
    const float dx=(b.x-a.x)/len,dy=(b.y-a.y)/len;
    const float dash=std::max(3.f,width*1.8f),gap=std::max(3.f,width*1.3f);
    for (float t=0.f;t<len;t+=dash+gap) {
        const float e=std::min(len,t+dash);
        ImVec2 p(a.x+dx*t,a.y+dy*t),q(a.x+dx*e,a.y+dy*e);
        dl->AddLine(p,q,IM_COL32(25,25,25,220),width+2.f);
        dl->AddLine(p,q,IM_COL32(255,245,190,255),width);
    }
}
} // namespace

bool GPS::CopyMapRoute(const CVector& origin, CVector& target, std::vector<float>& result) {
    const unsigned epoch=routeEpoch.load(std::memory_order_relaxed);
    if(epoch!=seenEpoch) {clearRoute();seenEpoch=epoch;lastStatus=nullptr;}
    if(!pGame) return false;
    if(serverRoute.load(std::memory_order_relaxed) && pGame->m_bCheckpointsEnabled)
        target=pGame->GetCheckpointPosition();
    else if(confirmedMapRoute) target=confirmedMapTarget;
    else if(enabled) target=to;
    else return false;
    if(!validPos(origin)||!validPos(target)) return false;
    const uint32_t now=routeClock();
    // Requests remain asynchronous. Never force-load roads from the pause renderer.
    if(!attempted || distance2(target,lastTarget)>.01f || (now-lastSearch>=1000u && (waitingForRoads || distance2(origin,lastOrigin)>64.f || now-lastSearch>=4000u)))
        rebuild(origin,target,now);
    roadState.store(path.size()>=2?2:(waitingForRoads||diskGraphJob.valid()?1:0),std::memory_order_relaxed);
    if(distance2(target,lastTarget)<.01f) for(const auto& point:path) {result.push_back(point.x);result.push_back(point.y);}
    return true;
}

void GPS::NoteMapRequest(const char* bytes,size_t length) {
    const auto j=nlohmann::json::parse(bytes,bytes+length,nullptr,false);
    if(!j.is_object()||!j.contains("op")||!j["op"].is_number_integer()||!j.contains("q")||!j["q"].is_number_integer())return;
    const int op=j["op"].get<int>(),q=j["q"].get<int>();
    if((op!=2&&op!=3)||q<=0||q>1000000)return;
    CVector point{};
    if(op==2){
        for(const auto* k:{"x","y","z"})if(!j.contains(k)||!j[k].is_number_integer())return;
        point=CVector(j["x"].get<int>()*.1f,j["y"].get<int>()*.1f,j["z"].get<int>()*.1f);
        if(!validPos(point)||std::abs(point.x)>3000||std::abs(point.y)>3000)return;
    }
    std::lock_guard<std::mutex> l(mapRequestMutex);pendingMap={q,op,point,routeClock(),(op==2&&j.contains("id")&&j["id"].is_number_integer())?j["id"].get<int>():-1};
}
void GPS::ReadMapReply(const char* bytes,size_t length) {
    const auto j=nlohmann::json::parse(bytes,bytes+length,nullptr,false);
    if(!j.is_object())return;
    for(const auto* k:{"kind","q","ok"})if(!j.contains(k)||!j[k].is_number_integer())return;
    if(j["kind"].get<int>()!=3)return;
    MapRequest req;
    {std::lock_guard<std::mutex> l(mapRequestMutex);
     if(!pendingMap.q||pendingMap.q!=j["q"].get<int>())return;
     req=pendingMap;pendingMap={};}
    if(routeClock()-req.when>15000u||j["ok"].get<int>()!=1)return;
    confirmedMapRoute=req.op==2;confirmedMapTarget=req.target;confirmedMapId=req.id;
    if(req.op==3)serverRoute.store(false,std::memory_order_relaxed);
    routeEpoch.fetch_add(1,std::memory_order_relaxed);
    Log("[GPS102] confirmed q=%d op=%d target=%.1f %.1f",req.q,req.op,req.target.x,req.target.y);
}
void GPS::ClearConfirmedMapRoute(){
    if(confirmedMapRoute){confirmedMapRoute=false;{std::lock_guard<std::mutex> l(targetHudMutex);targetHudSnapshot.clear();}routeEpoch.fetch_add(1,std::memory_order_relaxed);}
}
void GPS::SetServerRouteActive(bool active) {
    if(!active)ClearConfirmedMapRoute();
    if(serverRoute.exchange(active,std::memory_order_relaxed)!=active) routeEpoch.fetch_add(1,std::memory_order_relaxed);
}
void GPS::DrawCheckpointRoute() {
    if (!pGame || pGame->bIsGameExiting || !pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED || !CHud::bIsShow ||
        !worldToRadar || !CTouchInterface::m_pWidgets ||
        !CTouchInterface::m_pWidgets[WIDGET_RADAR]) {publishHud({});return;}
    auto* pool=pNetGame->GetPlayerPool(); auto* local=pool?pool->GetLocalPlayer():nullptr;
    if(!local||!local->m_bIsActive||local->IsSpectating()){publishHud({});return;}
    auto* player=local->GetPlayerPed();
    if(!player||!player->m_pPed||player->IsDead()||!CGame::CanSeeOutSideFromCurrArea()){publishHud({});return;}
    const CVector origin=player->m_pPed->GetPosition();
    if(!validPos(origin)){publishHud({});return;}
    CVector2D o(0,0),x(0,0),y(0,0);
    worldToRadar(o,CVector2D(origin.x,origin.y));
    worldToRadar(x,CVector2D(origin.x+100.f,origin.y));
    worldToRadar(y,CVector2D(origin.x,origin.y+100.f));
    if(!GpsRouteMath::finite({o.x,o.y})||!GpsRouteMath::finite({x.x,x.y})||!GpsRouteMath::finite({y.x,y.y})){publishHud({});return;}
    const float ax=(x.x-o.x)/100.f, ay=(x.y-o.y)/100.f, bx=(y.x-o.x)/100.f, by=(y.y-o.y)/100.f;
    if(std::hypot(ax,ay)<.00001f||std::hypot(bx,by)<.00001f||std::abs(o.x)>3.f||std::abs(o.y)>3.f){publishHud({});return;}
    CVector target{}; std::vector<float> road;
    bool active=CopyMapRoute(origin,target,road);
    // Legacy manual waypoint also gets a visible direction, independently of server checkpoints.
    if(!active&&enabled&&validPos(to)){active=true;target=to;}
    const auto forward=player->m_pPed->GetForwardVector();
    std::vector<float> result={origin.x,origin.y,o.x,o.y,ax,ay,bx,by,forward.x,forward.y,
        active?1.f:0.f,target.x,target.y};
    result.insert(result.end(),road.begin(),road.end());publishHud(std::move(result));
}
extern "C" JNIEXPORT jint JNICALL Java_com_multirium_mobile_gui_main_1menu_MenuMap_nativeRoadState(JNIEnv*,jobject){return roadState.load(std::memory_order_relaxed);}
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_multirium_mobile_gui_hud_HudMapOverlay_nativeSnapshot(JNIEnv* env,jobject) {
    std::lock_guard<std::mutex> l(hudMapMutex);
    if(!hudMapValid.load(std::memory_order_acquire)||routeClock()-hudMapPublishedAt>500u)return env->NewFloatArray(0);
    auto a=env->NewFloatArray(static_cast<jsize>(hudMapSnapshot.size()));
    if(a&&!hudMapSnapshot.empty())env->SetFloatArrayRegion(a,0,hudMapSnapshot.size(),hudMapSnapshot.data());
    return a;
}
extern "C" JNIEXPORT void JNICALL Java_com_multirium_mobile_gui_hud_HudLegendStore_requestOnGameThread(JNIEnv*,jobject,jint q) {
    if(q<1000001||q>1999999)return;
    const auto queuedAt=routeClock();
    CGame::PostToMainThread([q,queuedAt](){
        if(routeClock()-queuedAt>2000u||!pGame||pGame->bIsGameExiting||!pNetGame||pNetGame->GetGameState()!=GAMESTATE_CONNECTED)return;
        auto* pool=pNetGame->GetPlayerPool();auto* local=pool?pool->GetLocalPlayer():nullptr;
        if(!local||!local->m_bIsActive||local->IsSpectating())return;
        auto* client=pNetGame->GetRakClient();if(!client||!client->IsConnected())return;
        char data[64];const int n=snprintf(data,sizeof(data),"{\"op\":1,\"q\":%d}",int(q));
        if(n<2||n>=int(sizeof(data)))return;
        RakNet::BitStream bs;bs.Write(uint8_t(251));bs.Write(uint8_t(75));bs.Write(uint16_t(n));bs.Write(data,n);
        Log("[MAP101] HUD catalogue request q=%d ok=%d",int(q),int(client->Send(&bs,SYSTEM_PRIORITY,RELIABLE_ORDERED,0)));
    });
}

extern "C" JNIEXPORT jfloatArray JNICALL Java_com_multirium_mobile_gui_hud_HudMapOverlay_nativeTargetSnapshot(JNIEnv* env,jobject) {
    std::lock_guard<std::mutex> l(targetHudMutex);
    if(targetHudSnapshot.empty()||routeClock()-targetHudAt>500u)return env->NewFloatArray(0);
    auto a=env->NewFloatArray(static_cast<jsize>(targetHudSnapshot.size()));
    if(a)env->SetFloatArrayRegion(a,0,targetHudSnapshot.size(),targetHudSnapshot.data());return a;
}
void GPS::DoPathDraw() {
    DrawCheckpointRoute();
    struct PublishTarget {std::vector<float> value; ~PublishTarget(){std::lock_guard<std::mutex> l(targetHudMutex);targetHudSnapshot.swap(value);targetHudAt=routeClock();}} targetFrame;
    if (!pGame || !pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED || !CHud::bIsShow || !CGame::CanSeeOutSideFromCurrArea() || !ImGui::GetCurrentContext()) return;
    auto* pool = pNetGame->GetPlayerPool();
    auto* local = pool ? pool->GetLocalPlayer() : nullptr;
    auto* player = local ? local->GetPlayerPed() : nullptr;
    if (!local || !local->m_bIsActive || !player || !player->m_pPed || local->IsSpectating() || player->IsDead()) return;
    const CVector origin=player->m_pPed->GetPosition();
    if(confirmedMapRoute){
        const CVector target=(serverRoute.load(std::memory_order_relaxed)&&pGame->m_bCheckpointsEnabled)?pGame->GetCheckpointPosition():confirmedMapTarget;
        if(!validPos(origin)||!validPos(target))return;
        const float meters=confirmedMapId<0?std::hypot(origin.x-target.x,origin.y-target.y):std::sqrt(distance2(origin,target));
        if(meters<=3.f)return;
        const ImVec2 screen=ImGui::GetIO().DisplaySize;
        if(screen.x<2.f||screen.y<2.f)return;
        CVector anchor=target;anchor.z+=2.0f;CVector out{};float sx=0,sy=0;
        float x=.5f,y=.5f;bool edge=false;
        if(CSprite::CalcScreenCoors(&anchor,&out,&sx,&sy,false,true)&&out.z>1.f&&validPos(out)){
            x=out.x/screen.x;y=out.y/screen.y;
            edge=x<.09f||x>.91f||y<.14f||y>.84f;
        }else{
            const auto& cam=CCamera::GetActiveCamera();
            if(!validPos(cam.Source)||!validPos(cam.Front)||!validPos(cam.Up))return;
            const auto dx=anchor.x-cam.Source.x,dy=anchor.y-cam.Source.y,dz=anchor.z-cam.Source.z;
            const float rx=cam.Front.y*cam.Up.z-cam.Front.z*cam.Up.y,ry=cam.Front.z*cam.Up.x-cam.Front.x*cam.Up.z,rz=cam.Front.x*cam.Up.y-cam.Front.y*cam.Up.x;
            const float side=dx*rx+dy*ry+dz*rz,up=dx*cam.Up.x+dy*cam.Up.y+dz*cam.Up.z;
            if(!std::isfinite(side)||!std::isfinite(up))return;
            x=.5f+side/std::max(1.f,std::hypot(side,up));y=.5f-up/std::max(1.f,std::hypot(side,up));
            if(std::hypot(side,up)<1.f)y=1.f;edge=true;
        }
        if(!std::isfinite(x)||!std::isfinite(y))return;
        if(edge){const float vx=x-.5f,vy=y-.5f;const float k=1.f/std::max(.0001f,std::max(std::abs(vx)/.41f,std::abs(vy)/.34f));x=.5f+vx*k;y=.5f+vy*k;}
        targetFrame.value={x,y,meters,float(confirmedMapId),target.x,target.y,edge?1.f:0.f};return;
    }
    const bool nav=serverRoute.load(std::memory_order_relaxed) && pGame->m_bCheckpointsEnabled;
    if (!nav && !GPS::enabled) return;
    // A manually selected pin and the navigator destination can coexist.
    auto drawPin = [&](const CVector& target, bool manual) {
    if (!validPos(target) || !validPos(origin)) return;
    const float distance=manual ? std::hypot(origin.x-target.x,origin.y-target.y) : std::sqrt(distance2(origin,target));
    CVector anchor=target; anchor.z+=1.2f;
    CVector out{}; float sx=0,sy=0;
    if (!CSprite::CalcScreenCoors(&anchor,&out,&sx,&sy,false,true) || out.z<=1.f || !validPos(out)) return;
    const ImVec2 screen=ImGui::GetIO().DisplaySize;
    if (out.x<0 || out.x>screen.x || out.y<0 || out.y>screen.y) return;
    float scale=screen.y/674.f;
    auto* dl=ImGui::GetForegroundDrawList();
    // Project the vertical light column from the world, not a HUD-fixed point.
    CVector top=target; top.z+=180.f; CVector topScreen{}; float tx=0,ty=0;
    if (CSprite::CalcScreenCoors(&top,&topScreen,&tx,&ty,false,true) && std::isfinite(topScreen.x) && std::isfinite(topScreen.y)) {
        const float width=std::clamp(320.f/std::max(10.f,distance),6.f,24.f)*scale;
        const ImVec2 a(out.x-width*.5f,out.y), b(out.x+width*.5f,out.y);
        const ImVec2 c(topScreen.x+width*.5f,topScreen.y), d(topScreen.x-width*.5f,topScreen.y);
        dl->AddQuadFilled(a,b,c,d,IM_COL32(241,32,67,92));
    }
    const float r=20.f*scale, y=out.y-r*1.35f;
    dl->AddTriangleFilled(ImVec2(out.x-r*.82f,y+r*.25f),ImVec2(out.x+r*.82f,y+r*.25f),ImVec2(out.x,out.y),IM_COL32(210,5,45,255));
    dl->AddCircleFilled(ImVec2(out.x,y),r,IM_COL32(235,14,52,255),32);
    dl->AddCircleFilled(ImVec2(out.x,y),r*.28f,IM_COL32(161,9,38,255),20);
    char label[32]; snprintf(label,sizeof(label),"[%d м]",static_cast<int>(distance));
    const ImVec2 textSize=ImGui::CalcTextSize(label);
    ImVec2 text(out.x-textSize.x*.5f,y-r-4.f*scale-textSize.y);
    pGUI->RenderText(text,IM_COL32(255,255,255,255),true,label);
    };
    if(nav) drawPin(pGame->GetCheckpointPosition(),false);
    if(GPS::enabled && (!nav || distance2(GPS::to,pGame->GetCheckpointPosition())>9.f)) drawPin(GPS::to,true);
}

void GPS::UpdateArrival() {
    if ((!enabled&&!confirmedMapRoute) || !pGame || !pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED || !CGame::CanSeeOutSideFromCurrArea()) return;
    auto* pool = pNetGame->GetPlayerPool();
    auto* local = pool ? pool->GetLocalPlayer() : nullptr;
    auto* player = local ? local->GetPlayerPed() : nullptr;
    if (!local || !local->m_bIsActive || !player || !player->m_pPed || local->IsSpectating() || player->IsDead()) return;
    const CVector origin=player->m_pPed->GetPosition();
    if(!validPos(origin))return;
    // GUI75 arrival is server-owned; the screen marker hides locally at 3m.
    if(!enabled || !validPos(to)) return;
    // Map-click ground Z may be wrong before terrain has streamed. Use XY.
    const float dx=origin.x-to.x, dy=origin.y-to.y;
    if (dx*dx+dy*dy <= 64.f) {
        Set(CVector(0,0,0),false);
        Log("[GPS86] Manual waypoint reached and cleared");
    }
    // Server GPS is cleared by V1.45 at its own 8m arrival radius (DisableCheckpoint
    // and gps=0). Do not clear any server-owned or job checkpoint locally.
}

void GPS::Set(CVector pos, bool toggle) {
    GPS::to=pos;
    GPS::enabled=toggle && validPos(pos);
    if (!GPS::enabled) CRadar::ClearWaypoint();
}

void GPS::injectHooks() {
    routePaths = reinterpret_cast<void*>(CHook::getSym("ThePaths"));
    routeSearch = reinterpret_cast<PathSearch>(CHook::getSym("_ZN9CPathFind12DoPathSearchEh7CVector12CNodeAddressS0_PS1_PsiPffS2_fbS1_bb"));
    routeClosest = reinterpret_cast<FindClosest>(CHook::getSym("_ZN9CPathFind22FindNodeClosestToCoorsE7CVectorhfbbbbb"));
    requestRoadModel = reinterpret_cast<RequestModel>(CHook::getSym("_ZN10CStreaming12RequestModelEii"));
    worldToRadar = reinterpret_cast<Transform>(CHook::getSym("_ZN6CRadar35TransformRealWorldPointToRadarSpaceER9CVector2DRKS0_"));
    radarToScreen = reinterpret_cast<Transform>(CHook::getSym("_ZN6CRadar32TransformRadarPointToScreenSpaceER9CVector2DRKS0_"));
}
