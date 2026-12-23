#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace AstcArchive {
// ASTCARC V3 index layout verified against the supplied lr_radar.astc_arc.
// This is an index/payload reader, not a RenderWare raster provider.
struct Entry {
    std::string name;
    uint32_t offset{}, size{};
    uint16_t width{}, height{}, frames{}, properties{};
    uint8_t blockX{}, blockY{}, mipCount{}, flags{};
    bool Animated() const { return (flags & 1u) != 0; }
    uint64_t LevelBytes(unsigned level) const {
        if (!blockX || !blockY || level >= 32) return 0;
        const uint64_t w=std::max(1u,unsigned(width)>>level), h=std::max(1u,unsigned(height)>>level);
        return ((w+blockX-1)/blockX)*((h+blockY-1)/blockY)*16;
    }
    uint64_t ExpectedSize() const {
        if (Animated()) return uint64_t(frames)*(2+LevelBytes(0));
        uint64_t total=0; for(unsigned i=0;i<std::max(1u,unsigned(mipCount));++i) total+=LevelBytes(i); return total;
    }
};
struct Index { std::vector<Entry> entries; std::string error; uint64_t fileSize{}; };
inline uint16_t U16(const unsigned char* b) { return uint16_t(b[0]) | (uint16_t(b[1]) << 8); }
inline uint32_t U32(const unsigned char* b) { return uint32_t(b[0]) | (uint32_t(b[1]) << 8) | (uint32_t(b[2]) << 16) | (uint32_t(b[3]) << 24); }
inline Index ReadIndex(const std::string& path) {
    Index out;
    auto fail=[&](const std::string& error){out.entries.clear();out.error=error;return out;};
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f || f.tellg()<16) return fail("missing/truncated archive");
    out.fileSize=static_cast<uint64_t>(f.tellg());f.seekg(0);
    std::array<unsigned char,16> h{};
    if(!f.read(reinterpret_cast<char*>(h.data()),h.size()) || std::memcmp(h.data(),"ASTCARC\0",8)!=0 || U32(h.data()+8)!=3) return fail("unsupported ASTCARC signature/version");
    const uint32_t count=U32(h.data()+12);
    const uint64_t indexEnd=16ull+52ull*count;
    if(count==0 || count>1000000 || indexEnd>out.fileSize) return fail("invalid index count/range");
    out.entries.reserve(count);
    std::vector<std::pair<uint64_t,uint64_t>> ranges;ranges.reserve(count);
    for(uint32_t i=0;i<count;++i) {
        std::array<unsigned char,52> row{};
        if(!f.read(reinterpret_cast<char*>(row.data()),row.size())) return fail("truncated entry");
        const auto end=std::find(row.begin(),row.begin()+32,0);
        Entry e; e.name.assign(row.begin(),end);
        e.offset=U32(row.data()+32);e.size=U32(row.data()+36);e.width=U16(row.data()+40);e.height=U16(row.data()+42);
        e.blockX=row[44];e.blockY=row[45];e.mipCount=row[46];e.flags=row[47];e.frames=U16(row.data()+48);e.properties=U16(row.data()+50);
        if (!e.width || !e.height || e.blockX!=e.blockY || (e.blockX!=8 && e.blockX!=10 && e.blockX!=12) || e.mipCount>16 || !e.frames || (!e.Animated() && e.frames!=1) || e.ExpectedSize()!=e.size) return fail("invalid ASTC metadata/size #"+std::to_string(i));
        const uint64_t payloadEnd=uint64_t(e.offset)+e.size;
        if(e.name.empty() || !e.size || e.offset<indexEnd || payloadEnd>out.fileSize) return fail("invalid entry payload range #"+std::to_string(i));
        ranges.emplace_back(e.offset,payloadEnd);out.entries.emplace_back(std::move(e));
    }
    std::sort(ranges.begin(),ranges.end());
    for(size_t i=1;i<ranges.size();++i) if(ranges[i].first<ranges[i-1].second) return fail("overlapping payloads (unsupported layout)");
    return out;
}
inline bool ReadPayload(const std::string& path,const Entry& entry,std::vector<unsigned char>& output,size_t maximum=128u*1024u*1024u) {
    output.clear();if(!entry.size || entry.size>maximum) return false;
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f || f.tellg()<0 || uint64_t(entry.offset)+entry.size>static_cast<uint64_t>(f.tellg())) return false;
    f.seekg(entry.offset);output.resize(entry.size);
    if(!f.read(reinterpret_cast<char*>(output.data()),output.size())) {output.clear();return false;}
    return true;
}
}
