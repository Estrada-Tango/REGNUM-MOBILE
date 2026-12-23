#include "HudPerf.h"
#include <jni.h>
#include <time.h>
#include <mutex>
#include <limits>

namespace {
using i64 = std::int64_t;
constexpr i64 kWindow = 750000000;
constexpr i64 kMaxGap = 2000000000;
constexpr i64 kExpiry = 2500000000;
i64 ns(clockid_t id = CLOCK_MONOTONIC) noexcept {
    timespec t{};
    if (clock_gettime(id, &t) != 0) return -1;
    return static_cast<i64>(t.tv_sec) * 1000000000LL + t.tv_nsec;
}
struct ProcessSample {
    std::uint32_t frame = 0;
    i64 end = -1;
    i64 cpu = -1;
};
// Pair only callbacks on the same thread and for the same engine frame.
thread_local ProcessSample process;
struct Window {
    i64 start = -1, last = -1;
    std::uint32_t lastFrame = 0;
    unsigned intervals = 0, cpuCount = 0, rndCount = 0;
    double cpuSum = 0, rndSum = 0;
};
thread_local Window window;
struct Snapshot { float v[4] = {-1.f, -1.f, -1.f, -1.f}; i64 time = -1; };
std::mutex snapshotMutex;
Snapshot published;
std::mutex debugMutex;
struct DebugSnapshot {
    float v[8];
    DebugSnapshot() { for (float& value : v) value = std::numeric_limits<float>::quiet_NaN(); }
};
DebugSnapshot debugPublished;
void publish(const Snapshot& snap) noexcept {
    std::lock_guard<std::mutex> lock(snapshotMutex);
    published = snap;
}
void restart(i64 now, std::uint32_t frame) noexcept {
    window = Window{};
    window.start = window.last = now;
    window.lastFrame = frame;
}
}

namespace HudPerf {
GameProcessScope::GameProcessScope(std::uint32_t frame) noexcept
    : frame_(frame), cpuStart_(ns(CLOCK_THREAD_CPUTIME_ID)) {
    process = ProcessSample{};
}
GameProcessScope::~GameProcessScope() noexcept {
    const i64 cpuEnd = ns(CLOCK_THREAD_CPUTIME_ID);
    process.frame = frame_;
    process.cpu = cpuStart_ >= 0 && cpuEnd >= cpuStart_ ? cpuEnd - cpuStart_ : -1;
    process.end = ns();
}
void onHudFrame(std::uint32_t frame) noexcept {
    const i64 now = ns();
    if (now < 0) return;
    auto& w = window;
    if (w.last < 0 || now < w.last || now - w.last > kMaxGap) {
        restart(now, frame);
        publish(Snapshot{});
        return;
    }
    // Do not count duplicate calls, reflection passes, or a frozen engine counter.
    if (frame == w.lastFrame) return;
    w.lastFrame = frame;
    w.last = now;
    ++w.intervals;
    if (process.frame == frame && process.end >= 0 && now >= process.end) {
        const i64 rnd = now - process.end;
        if (rnd <= kMaxGap) {
            w.rndSum += static_cast<double>(rnd) / 1e6;
            ++w.rndCount;
            if (process.cpu >= 0 && process.cpu <= kMaxGap) {
                w.cpuSum += static_cast<double>(process.cpu) / 1e6;
                ++w.cpuCount;
            }
        }
    }
    process = ProcessSample{};
    const i64 elapsed = now - w.start;
    if (elapsed < kWindow) return;
    Snapshot snap;
    snap.time = now;
    snap.v[0] = static_cast<float>(w.intervals * 1e9 / static_cast<double>(elapsed));
    if (w.cpuCount) snap.v[1] = static_cast<float>(w.cpuSum / w.cpuCount);
    if (w.rndCount) snap.v[2] = static_cast<float>(w.rndSum / w.rndCount);
    // No GPU estimate: needs actual timer query around the GL frame on its own thread.
    publish(snap);
    restart(now, frame);
}
void read(float (&out)[4]) noexcept {
    Snapshot snap;
    { std::lock_guard<std::mutex> lock(snapshotMutex); snap = published; }
    const auto now = ns();
    if (snap.time < 0 || now < snap.time || now - snap.time > kExpiry) snap = Snapshot{};
    for (int i = 0; i < 4; ++i) out[i] = snap.v[i];
}
}
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_multirium_mobile_gui_hud_HudPerformance_nativeRead(JNIEnv* env, jclass) {
    float values[4];
    HudPerf::read(values);
    jfloatArray out = env->NewFloatArray(4);
    if (out) env->SetFloatArrayRegion(out, 0, 4, values);
    return out;
}

namespace HudPerf {
bool debugSampleDue() noexcept {
    static thread_local i64 last = -1;
    const i64 now = ns();
    if (now < 0 || (last >= 0 && now >= last && now - last < 1000000000LL)) return false;
    last = now;
    return true;
}
void publishDebug(const float (&values)[8]) noexcept {
    std::lock_guard<std::mutex> lock(debugMutex);
    for (int i = 0; i < 8; ++i) debugPublished.v[i] = values[i];
}
}
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_multirium_mobile_gui_hud_HudPerformance_nativeReadDebug(JNIEnv* env, jclass) {
    DebugSnapshot snap;
    { std::lock_guard<std::mutex> lock(debugMutex); snap = debugPublished; }
    jfloatArray out = env->NewFloatArray(8);
    if (out) env->SetFloatArrayRegion(out, 0, 8, snap.v);
    return out;
}
