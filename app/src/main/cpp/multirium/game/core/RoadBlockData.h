#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace RoadBlockData {
constexpr size_t Capacity = 325;
constexpr size_t NodeBytes = Capacity * sizeof(uint32_t);
constexpr size_t FileBytes = sizeof(uint32_t) + NodeBytes;
inline bool Valid(FILE* f) {
    if (!f) return false;
    unsigned char b[4];
    if (fread(b,1,4,f)!=4) return false;
    const uint32_t count=uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
    if (count>Capacity || fseek(f,0,SEEK_END)!=0) return false;
    return ftell(f)==static_cast<long>(FileBytes);
}
inline void Reset(uint32_t& count, void* nodes, void* inOut, uint8_t& dynamic) {
    count=0;
    memset(nodes,0,NodeBytes);
    memset(inOut,1,Capacity);
    dynamic=0;
}
}
