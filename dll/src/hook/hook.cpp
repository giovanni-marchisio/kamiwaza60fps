#include "hook.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include "../dummy/dummy.h"
#include "../fps/fps.h"
#include "../log/log.h"
#include "../memory/memory.h"
#include "../minhook/MinHook.h"

// =====================================================================
// Present hook (SELF-HEALING): re-verifies the 5 float constants every
// frame and re-writes any that were overwritten.
// =====================================================================
using tPresent = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
static tPresent oPresent = nullptr;
static void* presentAddr = nullptr;

static HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* pSwapChain, UINT SyncInterval, UINT Flags)
{
    Fps_Heal(); // self-heal: re-apply the 60fps values if overwritten
    return oPresent(pSwapChain, SyncInterval, Flags);
}

bool PresentHook()
{
    if (!GetPresentAddress(&presentAddr))
    {
        logger::Error(L"PresentHook: GetPresentAddress failed");
        return false;
    }

    if (MH_CreateHook(presentAddr, reinterpret_cast<LPVOID>(&HookedPresent),
            reinterpret_cast<LPVOID*>(&oPresent)) != MH_OK)
    {
        logger::Error(L"PresentHook: MH_CreateHook failed");
        return false;
    }

    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK)
    {
        logger::Error(L"PresentHook: MH_EnableHook failed");
        return false;
    }

    logger::Info(L"PresentHook: self-healing Present hook active");
    return true;
}

void PresentUnhook()
{
    MH_DisableHook(MH_ALL_HOOKS);
    MH_RemoveHook(MH_ALL_HOOKS);
    MH_Uninitialize();
    oPresent = nullptr;
}

// =====================================================================
// Item hook: suppresses the second "remove item" call within ITEM_GATE_MS
// to fix the double-use bug (workaround proven by kamiwazaMod).
//
// Phase 3 instrumentation: every call to FUN_140e099e0 is logged with
// (container, index, caller return-address, timestamp) and the resulting
// return value is logged after the call. This lets us capture the two
// calls that fire on a single button press and compare them.
// =====================================================================
constexpr ULONGLONG ITEM_GATE_MS = 1500;
using tInvRemove = unsigned long long(__fastcall*)(long long, int);
static tInvRemove oInvRemove = nullptr;
static ULONGLONG lastT = 0;
static bool g_ItemGateArmed = true;

static unsigned long long __fastcall HookedInvRemove(long long a1, int a2)
{
    // --- capture caller + args on entry ---
    void* retAddr = (void*)__builtin_return_address(0);
    uintptr_t base = (uintptr_t)GetModuleHandleA(nullptr);
    uintptr_t callerRVA = (uintptr_t)retAddr - base;
    ULONGLONG now = GetTickCount64();

    {
        wchar_t buf[160];
        swprintf_s(buf, L"[item-in]   t=%llu  container=0x%llX  index=%d  callerRVA=0x%llX",
                   (unsigned long long)now, (unsigned long long)a1, a2,
                   (unsigned long long)callerRVA);
        logger::Info(buf);
    }

    unsigned long long result;
    bool suppressed = false;
    if (g_ItemGateArmed)
    {
        if (now - lastT < ITEM_GATE_MS)
        {
            result = 0;
            suppressed = true;
        }
        else
        {
            lastT = now;
            result = oInvRemove(a1, a2);
        }
    }
    else
    {
        result = oInvRemove(a1, a2);
    }

    // --- capture return value on exit ---
    {
        wchar_t buf[160];
        if (suppressed)
            swprintf_s(buf, L"[item-suppress] t=%llu  container=0x%llX  index=%d  (within %llu ms gate)",
                       (unsigned long long)now, (unsigned long long)a1, a2,
                       (unsigned long long)ITEM_GATE_MS);
        else
            swprintf_s(buf, L"[item-out]    t=%llu  container=0x%llX  index=%d  result=0x%llX",
                       (unsigned long long)now, (unsigned long long)a1, a2,
                       (unsigned long long)result);
        logger::Info(buf);
    }

    return result;
}

bool ItemHook()
{
    uintptr_t base = (uintptr_t)GetModuleHandleA(nullptr);
    void* t = (void*)(base + RVA_INV_REMOVE);
    if (MH_CreateHook(t, reinterpret_cast<LPVOID>(&HookedInvRemove),
            reinterpret_cast<LPVOID*>(&oInvRemove)) != MH_OK)
    {
        logger::Error(L"ItemHook: MH_CreateHook failed");
        return false;
    }
    if (MH_EnableHook(t) != MH_OK)
    {
        logger::Error(L"ItemHook: MH_EnableHook failed");
        return false;
    }
    logger::Info(L"ItemHook: item double-use gate active");
    return true;
}
