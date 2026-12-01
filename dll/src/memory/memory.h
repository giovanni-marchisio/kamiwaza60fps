#pragma once
#include <cstdint>

// RVAs relative to the image base (0x140000000). Verified against the
// pristine Kamiwaza.exe (see PLAN.md, "Fatos verificados").
namespace fps_rvas {
    constexpr uintptr_t TARGET_FPS      = 0x475C880; // 30.0f -> 60.0f
    constexpr uintptr_t HALF_RATE       = 0x475C884; // 15.0f -> 30.0f
    constexpr uintptr_t DELTA_PRIMARY   = 0x475C888; // 1/30  -> 1/60
    constexpr uintptr_t DELTA_SECONDARY = 0x47C1E30; // 1/30  -> 1/60
    constexpr uintptr_t FIXED_SIM_DELTA = 0x47C25D8; // 1/30  -> 1/60
    constexpr uintptr_t JE_OPCODE       = 0xD9EEDF;  // 0x74 (je) -> 0xEB (jmp)
}

// Expected 60fps values.
namespace fps_vals {
    constexpr float TARGET_FPS      = 60.0f;
    constexpr float HALF_RATE       = 30.0f;
    constexpr float DELTA           = 1.0f / 60.0f;
    constexpr uint8_t JE_OPCODE     = 0xEB;
}

// Item hook target (inventory remove), from kamiwazaMod.
constexpr uintptr_t RVA_INV_REMOVE = 0xE099E0; // FUN_140e099e0

// Base of the game module (GetModuleHandle(NULL)).
uintptr_t GameBase();
uintptr_t GameAddress(uintptr_t rva);

// Writes (VirtualProtect + write + restore). Return true on success.
bool WriteFloat(uintptr_t rva, float value);
bool WriteByte(uintptr_t rva, uint8_t value);

// Reads (for verification / self-heal). Return the value at rva.
float    ReadFloat(uintptr_t rva);
uint8_t  ReadByte(uintptr_t rva);
