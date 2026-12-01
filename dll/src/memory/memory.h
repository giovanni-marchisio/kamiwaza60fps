#pragma once
#include <cstdint>

// The game's own frame-rate globals (RVAs, image base 0x140000000).
//
// These live in Kamiwaza.exe's writable .data section and are the single
// knob the port's code uses for its fixed-step simulation: every game tick
// sets its delta to FRAME_DELTA, and ~140 sites convert seconds <-> ticks
// through TARGET_FPS. Nothing in the game ever writes to them.
//
// Ten CRT static initializers also derive frame-count globals from
// TARGET_FPS at process start (e.g. FPS*1.5, FPS*3, FPS*10, FPS*12), so
// the values must be changed BEFORE the exe's CRT init runs; see dllmain.cpp.
namespace fps_rvas {
    constexpr uintptr_t TARGET_FPS  = 0x475C880; // float, 30.0f -> 60.0f
    constexpr uintptr_t HALF_RATE   = 0x475C884; // float, 15.0f -> 30.0f
    constexpr uintptr_t FRAME_DELTA = 0x475C888; // float, 1/30  -> 1/60

    // One of the statically-initialized derived values: (int)FPS * 12.
    // Read back after CRT init to confirm the patch landed in time.
    constexpr uintptr_t DERIVED_FPS_X12 = 0x49CF730;
}

namespace fps_vals {
    constexpr float STOCK_FPS   = 30.0f;
    constexpr float STOCK_HALF  = 15.0f;
    constexpr float STOCK_DELTA = 1.0f / 30.0f;

    constexpr float TARGET_FPS  = 60.0f;
    constexpr float HALF_RATE   = 30.0f;
    constexpr float FRAME_DELTA = 1.0f / 60.0f;
}

uintptr_t GameBase();
uintptr_t GameAddress(uintptr_t rva);

// VirtualProtect + write + restore. Returns true on success.
bool WriteFloat(uintptr_t rva, float value);

float   ReadFloat(uintptr_t rva);
int32_t ReadInt(uintptr_t rva);
