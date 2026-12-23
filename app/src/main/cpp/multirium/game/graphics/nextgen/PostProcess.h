#pragma once
namespace NextGenGraphics {
// Game thread: enqueue a degenerate RenderWare primitive before HUD.
void PostProcessBeforeHud();
// Existing RQ draw-command callback, on the actual GLES thread.
bool IsPostProcessMarker(unsigned count);
void ExecutePostProcess();
// -1: INI defaults, 0: disabled, 1: grade, 2: FXAA, 3: both.
void SetPostProcessMode(int mode);
}
