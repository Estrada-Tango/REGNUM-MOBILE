#pragma once
// Caller has bound the RQ texture in the real GL context.
namespace AstcSamplerBridge { bool Restore(const void* rq,const char* command); }

struct RwTexture;
namespace AstcSamplerBridge {
// Game-thread diagnostic. Does not load/rebind a texture or change its references.
void LogVisibleMaterial(unsigned modelId,const RwTexture* tex);
}
