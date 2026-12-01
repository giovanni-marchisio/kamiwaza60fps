#include "memory.h"

#include <windows.h>

uintptr_t GameBase()
{
    return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
}

uintptr_t GameAddress(uintptr_t rva)
{
    return GameBase() + rva;
}

bool WriteFloat(uintptr_t rva, float value)
{
    void* address = reinterpret_cast<void*>(GameAddress(rva));

    DWORD oldProtect;
    if (!VirtualProtect(address, sizeof(float), PAGE_READWRITE, &oldProtect))
        return false;

    *reinterpret_cast<float*>(address) = value;

    VirtualProtect(address, sizeof(float), oldProtect, &oldProtect);
    return true;
}

bool WriteByte(uintptr_t rva, uint8_t value)
{
    void* address = reinterpret_cast<void*>(GameAddress(rva));

    DWORD oldProtect;
    if (!VirtualProtect(address, sizeof(uint8_t), PAGE_EXECUTE_READWRITE, &oldProtect))
        return false;

    *reinterpret_cast<uint8_t*>(address) = value;

    FlushInstructionCache(GetCurrentProcess(), address, sizeof(uint8_t));

    VirtualProtect(address, sizeof(uint8_t), oldProtect, &oldProtect);
    return true;
}

float ReadFloat(uintptr_t rva)
{
    return *reinterpret_cast<const float*>(GameAddress(rva));
}

uint8_t ReadByte(uintptr_t rva)
{
    return *reinterpret_cast<const uint8_t*>(GameAddress(rva));
}
