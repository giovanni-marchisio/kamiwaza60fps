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

    *reinterpret_cast<volatile float*>(address) = value;

    VirtualProtect(address, sizeof(float), oldProtect, &oldProtect);
    return true;
}

float ReadFloat(uintptr_t rva)
{
    return *reinterpret_cast<const volatile float*>(GameAddress(rva));
}

int32_t ReadInt(uintptr_t rva)
{
    return *reinterpret_cast<const volatile int32_t*>(GameAddress(rva));
}
