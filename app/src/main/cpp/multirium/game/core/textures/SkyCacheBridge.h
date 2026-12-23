#pragma once
struct RwTexture;
namespace SkyCacheBridge {
// Borrowed reference retained by ASTCARC provider; game thread only.
bool NewCacheMode();
RwTexture* Lookup(const char* name);
}
