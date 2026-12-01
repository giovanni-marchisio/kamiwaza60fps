#include <windows.h>
#include <shlobj.h>

#include "memory/memory.h"
#include "log/log.h"
#include "fps/fps.h"
#include "hook/hook.h"
#include "minhook/MinHook.h"

// Worker thread: runs the actual patching work OFF the DLL_PROCESS_ATTACH
// path (which holds the loader lock and must stay minimal).
DWORD WINAPI WorkerThread(LPVOID)
{
    logger::Init();
    logger::Info(L"Kamiwaza 60fps DLL: worker thread started");

    // Small wait to let the loader lock (held during DllMain) release and
    // the game progress past the earliest init. The self-healing Present
    // hook maintains the values from here on, so a short delay is safe.
    Sleep(1000);

    // 1. INI: FrameRateLimit=60.
    Fps_SetIni();

    // 2. Apply the 5 floats + je->jmp byte once.
    Fps_ApplyAll();

    // 3. Initialize MinHook and install the hooks.
    MH_Initialize();
    PresentHook(); // self-healing Present hook
    ItemHook();    // item double-use gate

    logger::Info(L"Kamiwaza 60fps DLL: all patches + hooks applied");
    return 0;
}

BOOL WINAPI DllMain(
    HINSTANCE hInstance,
    DWORD reason,
    LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        // Keep DllMain minimal: loader lock is held here, so only spawn
        // the worker thread (no memory writes, no device creation).
        DisableThreadLibraryCalls(hInstance);
        CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
    }

    if (reason == DLL_PROCESS_DETACH)
    {
        PresentUnhook();
        logger::Close();
    }

    return TRUE;
}
