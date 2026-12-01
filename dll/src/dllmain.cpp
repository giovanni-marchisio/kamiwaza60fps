#include <windows.h>

#include "fps/fps.h"
#include "log/log.h"

// Result of the patch done in DllMain, reported later by the worker thread
// (logging needs shell32, which must not be called under the loader lock).
static FpsPatchResult g_patchResult = FpsPatchResult::UnknownBuild;

static DWORD WINAPI WorkerThread(LPVOID)
{
    logger::Init();

    switch (g_patchResult)
    {
    case FpsPatchResult::Applied:
        logger::Info(L"Kamiwaza 60fps: game FPS globals set to 60 before CRT init");
        break;
    case FpsPatchResult::AlreadyApplied:
        logger::Info(L"Kamiwaza 60fps: game FPS globals were already 60");
        break;
    case FpsPatchResult::UnknownBuild:
        logger::Error(L"Kamiwaza 60fps: unexpected values at the FPS globals (unsupported Kamiwaza.exe build?) - nothing patched");
        return 0;
    case FpsPatchResult::WriteFailed:
        logger::Error(L"Kamiwaza 60fps: failed to write the FPS globals");
        return 0;
    }

    Fps_SetIni();
    Fps_VerifyDerived();
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hInstance);

        // dwmapi.dll is a static import of Kamiwaza.exe, so this runs before
        // the exe's CRT static initializers. Several of those compute
        // frame-count globals from the FPS value; patching here makes the
        // whole game see 60 FPS from the start, exactly like a native build.
        g_patchResult = Fps_Apply();

        HANDLE h = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
    }
    else if (reason == DLL_PROCESS_DETACH)
    {
        logger::Close();
    }
    return TRUE;
}
