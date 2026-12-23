#pragma once

// MULTIRIUM SKY ENGINE. Capture on the game thread; draw on the RQ GL thread.
namespace SkyEngine {
// index 0 restores automatic time/weather; 1..7 locks a panorama.
bool SetManualTexture(int index);
bool SetQualityMode(int mode);
void SetSkyDither(bool enabled);
bool UseNewMoon();
void Queue();
bool IsMarker(unsigned count);
void Execute();
}
