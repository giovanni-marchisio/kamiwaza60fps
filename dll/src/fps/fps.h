#pragma once

// Apply all six changes once (initial patch): 5 floats + je->jmp byte.
void Fps_ApplyAll();

// Self-heal: verify the 5 float values are still the 60fps ones; re-write
// any that were overwritten. Returns the number of values re-written.
int Fps_Heal();

// Write FrameRateLimit=60 into GameUserSettings.ini.
void Fps_SetIni();
