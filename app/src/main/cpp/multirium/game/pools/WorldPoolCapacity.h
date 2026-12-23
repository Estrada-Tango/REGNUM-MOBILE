#pragma once
namespace WorldPoolCapacity {
// Verified data/GTA.DAT: 18 unique scene files, 23593 inst rows.
// A building per row is a conservative upper bound for these text IPLs.
// 25000 leaves 1407 slots above that bound and fits a signed 16-bit index.
constexpr int kVerifiedIplInstances = 23593;
constexpr int BuildingSlots(bool newCache) { return newCache ? 25000 : 21000; }
static_assert(BuildingSlots(true) >= kVerifiedIplInstances);
static_assert(BuildingSlots(true) < 32768);
}
