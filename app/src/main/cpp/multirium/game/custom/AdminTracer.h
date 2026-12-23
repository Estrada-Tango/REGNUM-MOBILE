#pragma once
#include "AdminTracerData.h"
#include <mutex>
namespace AdminTracer {
inline std::mutex mutex;
inline AdminTracerData::Buffer buffer;
inline void Clear(){std::lock_guard<std::mutex> l(mutex);buffer.Clear();}
inline void Push(AdminTracerData::Shot s,uint32_t now){std::lock_guard<std::mutex> l(mutex);buffer.Push(s,now);}
inline AdminTracerData::Buffer Snapshot(){std::lock_guard<std::mutex> l(mutex);return buffer;}
}
