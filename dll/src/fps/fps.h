#pragma once

enum class FpsPatchResult {
    Applied,        // stock 30 FPS values found and replaced with 60 FPS ones
    AlreadyApplied, // values were already the 60 FPS ones (pre-patched exe)
    UnknownBuild,   // unexpected values: different game build, nothing written
    WriteFailed,
};

// Switch the game's frame-rate globals to 60 FPS. Only touches memory
// (VirtualProtect + 3 float writes), so it is safe to call from DllMain,
// which is where it must run: before the exe's CRT static initializers.
FpsPatchResult Fps_Apply();

// Write FrameRateLimit=60 into the game's GameUserSettings.ini.
void Fps_SetIni();

// After CRT init: check that the statically-derived frame counts were
// computed from 60 FPS. Logs the outcome.
void Fps_VerifyDerived();
