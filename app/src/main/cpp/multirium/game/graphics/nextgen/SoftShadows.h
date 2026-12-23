#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace NextGenGraphics {
// Alpha weights for overlapping projected masks. With coincident samples, the
// resulting opacity is approximately that of the single original shadow.
inline unsigned ShadowSampleAlpha(unsigned alpha, float weight) {
    if (alpha == 0) return 0;
    const float a = std::min(alpha, 255u) / 255.0f;
    return static_cast<unsigned>(std::lround(255.f * (1.f - std::pow(1.f - a, weight))));
}

// Only add taps if both the native fixed array and the configured work budget
// permit all four symmetric samples. Never split a shadow asymmetrically.
template<class Shadow, class Eligible>
std::size_t ExpandProjectedShadows(Shadow* entries, std::size_t count,
                                   std::size_t capacity, std::size_t extraBudget,
                                   float softness, Eligible eligible) {
    if (count > capacity) return count;
    std::size_t end = count;
    for (std::size_t i = 0; i < count && extraBudget >= 4 && capacity - end >= 4; ++i) {
        const Shadow original = entries[i];
        if (!eligible(original) || original.m_nIntensity < 16 || original.m_nIntensity > 250) continue;
        const float extent = std::max(std::hypot(original.m_Front.x, original.m_Front.y),
                                      std::hypot(original.m_Side.x, original.m_Side.y));
        if (!std::isfinite(extent) || extent < 0.05f || extent > 12.f) continue;
        const float radius = std::clamp(extent * softness, 0.035f, 0.22f);
        entries[i].m_nIntensity = ShadowSampleAlpha(original.m_nIntensity, 0.52f);
        for (int tap = 0; tap < 4; ++tap) {
            auto& copy = entries[end++];
            copy = original;
            copy.m_nIntensity = ShadowSampleAlpha(original.m_nIntensity, 0.12f);
            copy.m_vecPosn.x += tap == 0 ? radius : tap == 1 ? -radius : 0.f;
            copy.m_vecPosn.y += tap == 2 ? radius : tap == 3 ? -radius : 0.f;
            copy.m_bAlreadyRenderedInBatch = false;
        }
        extraBudget -= 4;
    }
    return end;
}
}
