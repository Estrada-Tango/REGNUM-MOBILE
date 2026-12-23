#pragma once
#include <cstdint>
// A catalog miss is not a request for a legacy database lookup in new-cache mode.
// Returning null preserves RenderWare's native dictionary and load callbacks.
namespace TextureLookupPolicy {
// No legacy database handles exist in ASTCARC mode. Never dereference the
// database name: native streaming can pass strchr(..., backslash) + 1 == 1.
template<class Database, class LegacyLookup>
Database* DatabaseLookup(bool newMode,const char* name,LegacyLookup legacy) {
    if(newMode || reinterpret_cast<std::uintptr_t>(name)<4096u) return nullptr;
    if(!*name) return nullptr;
    return legacy(name);
}

template<class Texture, class CatalogLookup, class LegacyLookup, class Miss>
Texture* Lookup(bool newMode,const char* name,CatalogLookup catalog,LegacyLookup legacy,Miss miss) {
    if(!name || !*name) return nullptr;
    if(!newMode) return legacy(name);
    if(auto* texture=catalog(name)) return texture;
    miss(name);
    return nullptr;
}
}
