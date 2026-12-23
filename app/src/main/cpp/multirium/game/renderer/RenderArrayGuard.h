#pragma once
#include <cstdint>
namespace RenderArrayGuard {
template<class Native>
inline uint64_t GetId(unsigned long long arrays, Native native) {
    return arrays ? native(arrays) : uint64_t{0};
}
}
