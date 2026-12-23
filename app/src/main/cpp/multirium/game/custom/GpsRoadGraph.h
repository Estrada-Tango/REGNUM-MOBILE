#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <limits>
#include <queue>
#include <string>
#include <vector>
#include "GpsRouteMath.h"

// GTA path DAT layout, confirmed against ARM64 LoadPathFindData: 20-byte
// header, 28-byte disk nodes, 14-byte navigation links, packed node addresses.
// This independent graph never modifies the engine path lists or streaming state.
namespace GpsRoadGraph {
using GpsRouteMath::Point;
inline uint16_t u16(const uint8_t* p){return uint16_t(p[0]) | uint16_t(p[1])<<8;}
inline uint32_t u32(const uint8_t* p){return uint32_t(u16(p)) | uint32_t(u16(p+2))<<16;}
struct Node { Point pos{}; float z=0; uint16_t base=0; uint8_t count=0; bool road=false; };
struct Area {std::vector<Node> nodes; std::vector<uint32_t> links;};
class Graph {
    std::array<Area,64> areas{};
    static constexpr uint32_t bad=UINT32_MAX;
    const Node* get(uint32_t id) const {unsigned a=id&65535,n=id>>16;return a<64&&n<areas[a].nodes.size()&&areas[a].nodes[n].road?&areas[a].nodes[n]:nullptr;}
    static float dist(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
public:
    bool parse(unsigned area,const std::vector<uint8_t>& data){
        if(area>=64||data.size()<20)return false;
        const uint32_t n=u32(data.data()),cars=u32(data.data()+4),peds=u32(data.data()+8),nav=u32(data.data()+12),links=u32(data.data()+16);
        if(n>65535||cars>n||peds>n||cars+peds!=n||nav>65535||links>65535)return false;
        const size_t start=20+size_t(n)*28+size_t(nav)*14;
        if(start>data.size()||size_t(links)*4>data.size()-start)return false;
        Area out;out.nodes.resize(n);out.links.resize(links);
        for(unsigned i=0;i<links;++i)out.links[i]=u32(data.data()+start+i*4);
        for(unsigned i=0;i<n;++i){const auto* p=data.data()+20+i*28;auto& v=out.nodes[i];
            v.pos={int16_t(u16(p+8))/8.f,int16_t(u16(p+10))/8.f};v.z=int16_t(u16(p+12))/8.f;
            v.base=u16(p+16);v.count=p[24]&15;
            if(u16(p+18)!=area||u16(p+20)!=i)return false;
            v.road=i<cars&&!(p[24]&0x80)&&v.base<=links&&v.count<=links-v.base;
        }
        areas[area]=std::move(out);return true;
    }
    bool loadFile(unsigned area,const std::string& path){
        FILE* f=std::fopen(path.c_str(),"rb");if(!f)return false;
        if(std::fseek(f,0,SEEK_END)!=0){std::fclose(f);return false;}long len=std::ftell(f);
        if(len<20||len>16*1024*1024||std::fseek(f,0,SEEK_SET)!=0){std::fclose(f);return false;}
        std::vector<uint8_t> bytes(size_t(len),0);bool ok=std::fread(bytes.data(),1,bytes.size(),f)==bytes.size();std::fclose(f);
        return ok&&parse(area,bytes);
    }
    // Standard IMG v2 archives contain the same DAT records. Never assume a
    // proprietary archive is IMG: require VER2, validated directory and bounds.
    unsigned loadImg(const std::string& path){
        FILE* f=std::fopen(path.c_str(),"rb");if(!f)return 0;
        uint8_t h[8]{};unsigned loaded=0;
        if(std::fread(h,1,8,f)!=8||std::memcmp(h,"VER2",4)!=0){std::fclose(f);return 0;}
        const unsigned n=u32(h+4);if(n>250000){std::fclose(f);return 0;}
        if(std::fseek(f,0,SEEK_END)){std::fclose(f);return 0;}const long len=std::ftell(f);
        if(len<8||uint64_t(n)*32+8>uint64_t(len)||std::fseek(f,8,SEEK_SET)){std::fclose(f);return 0;}
        for(unsigned i=0;i<n;++i){uint8_t e[32]{};if(std::fread(e,1,32,f)!=32)break;
            char name[25]{};for(int j=0;j<24;++j)name[j]=char(std::tolower(static_cast<unsigned char>(e[8+j])));
            unsigned a=64;int consumed=0;if(std::sscanf(name,"nodes%u.dat%n",&a,&consumed)!=1||consumed<=0||name[consumed]||a>=64||hasArea(a))continue;
            const uint64_t offset=uint64_t(u32(e))*2048, size=uint64_t(u16(e+4))*2048;
            if(size<20||size>16*1024*1024||offset+size>uint64_t(len))continue;
            std::vector<uint8_t> bytes(size,0);
            if(!std::fseek(f,long(offset),SEEK_SET)&&std::fread(bytes.data(),1,bytes.size(),f)==bytes.size()&&parse(a,bytes))++loaded;
            if(std::fseek(f,8+long(i+1)*32,SEEK_SET))break;
        }
        std::fclose(f);return loaded;
    }
    // CRMP loads this archive via SAMP/gta.dat, not from data/paths.
    unsigned loadMapArchives(const std::string& root){
        const std::string base=root.empty()||root.back()=='/'?root:root+"/";
        unsigned loaded=0;
        for(const auto* name:{"DATA/MAPS/paths.IMG","DATA/MAPS/paths.img","DATA/MAPS/PATHS.IMG","data/maps/paths.img","data/maps/paths.IMG","data/maps/PATHS.IMG","DATA/maps/paths.IMG","data/MAPS/paths.IMG"}){
            loaded+=loadImg(base+name);
            if(areaCount()==64)break;
        }
        return loaded;
    }
    // Copy an already loaded engine sector, using validated disk-compatible node/link fields.
    void setArea(unsigned a,Area data){if(a<64)areas[a]=std::move(data);}
    bool hasArea(unsigned a)const{return a<64&&!areas[a].nodes.empty();}
    size_t count()const{size_t n=0;for(auto& a:areas)n+=a.nodes.size();return n;}
    unsigned areaCount()const{unsigned n=0;for(unsigned a=0;a<64;++a)n+=hasArea(a);return n;}
    uint32_t nearest(Point p)const{
        float best=300.f;uint32_t found=bad;
        for(unsigned a=0;a<64;++a)for(unsigned i=0;i<areas[a].nodes.size();++i){auto& v=areas[a].nodes[i];if(!v.road||v.count==0)continue;float d=dist(p,v.pos);if(d<best){best=d;found=a|(i<<16);}}
        return found;
    }
    std::vector<Point> route(Point from,Point to)const{
        uint32_t src=nearest(from),dst=nearest(to);if(src==bad||dst==bad)return {};
        if(src==dst)return {get(src)->pos,get(dst)->pos};
        struct Record{float g=std::numeric_limits<float>::infinity();uint32_t parent=bad;};
        std::array<std::vector<Record>,64> records;for(unsigned a=0;a<64;++a)records[a].resize(areas[a].nodes.size());
        auto rec=[&](uint32_t k)->Record&{return records[k&65535][k>>16];};
        using Entry=std::pair<float,uint32_t>;std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> queue;
        rec(src).g=0;const Point goal=get(dst)->pos;queue.push({dist(get(src)->pos,goal),src});
        unsigned visits=0;
        while(!queue.empty()&&visits++<500000){auto [f,k]=queue.top();queue.pop();const auto* v=get(k);if(!v||f>rec(k).g+dist(v->pos,goal)+.01f)continue;
            if(k==dst){std::vector<Point> result;for(uint32_t x=dst;x!=bad&&result.size()<20000;x=rec(x).parent){result.push_back(get(x)->pos);if(x==src){std::reverse(result.begin(),result.end());return result;}}return {};}
            auto& area=areas[k&65535];for(unsigned j=0;j<v->count;++j){if(size_t(v->base)+j>=area.links.size())break;uint32_t next=area.links[v->base+j];const auto* w=get(next);if(!w)continue;float g=rec(k).g+std::max(.125f,dist(v->pos,w->pos));if(g<rec(next).g){rec(next)={g,k};queue.push({g+dist(w->pos,goal),next});}}
        }
        return {};
    }
};
}
