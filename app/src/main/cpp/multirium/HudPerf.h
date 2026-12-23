#pragma once
#include <cstdint>

// Passive instrumentation in already existing game functions. No EGL/GL calls.
namespace HudPerf {
class GameProcessScope final {
public:
    explicit GameProcessScope(std::uint32_t frame) noexcept;
    ~GameProcessScope() noexcept;
    GameProcessScope(const GameProcessScope&) = delete;
    GameProcessScope& operator=(const GameProcessScope&) = delete;
private:
    std::uint32_t frame_;
    std::int64_t cpuStart_;
};
// Once per main scene, at the start of Render2dStuff, before HUD/postprocess.
void onHudFrame(std::uint32_t frame) noexcept;
// [fps, game CPU ms, scene preparation/submission wall ms, GPU ms].
void read(float (&out)[4]) noexcept;
// Debug snapshot: resend ratio, streaming used/cap MiB, texture counter Mtex, XYZ, ping.
bool debugSampleDue() noexcept;
void publishDebug(const float (&values)[8]) noexcept;
}
