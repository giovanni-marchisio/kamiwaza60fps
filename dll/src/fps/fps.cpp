#include "fps.h"

#include <windows.h>
#include <shlobj.h>
#include <cstdio>

#include "../memory/memory.h"
#include "../log/log.h"

using namespace fps_rvas;

// Get the game's root directory (the directory containing Binaries/, Content/, Saved/).
// The exe is at <game_root>/Binaries/Win64/Kamiwaza.exe, so the game root is
// two levels up from the exe's directory.
static bool GetGameRoot(wchar_t* out, size_t outLen)
{
    wchar_t exePath[MAX_PATH];
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0)
        return false;

    // Remove the exe filename -> exe directory (<game_root>/Binaries/Win64)
    wchar_t* lastSlash = wcsrchr(exePath, L'\\');
    if (!lastSlash) return false;
    *lastSlash = L'\0';

    // Go up one level -> <game_root>/Binaries
    lastSlash = wcsrchr(exePath, L'\\');
    if (!lastSlash) return false;
    *lastSlash = L'\0';

    // Go up one more level -> <game_root>
    lastSlash = wcsrchr(exePath, L'\\');
    if (lastSlash) *lastSlash = L'\0';

    swprintf_s(out, outLen, L"%s", exePath);
    return true;
}

void Fps_SetIni()
{
    wchar_t gameRoot[MAX_PATH];
    if (!GetGameRoot(gameRoot, MAX_PATH))
    {
        logger::Warn(L"Fps_SetIni: GetGameRoot failed");
        return;
    }

    // Create the directory tree: <game_root>/Saved/Config/WindowsNoEditor
    wchar_t saved[MAX_PATH];
    swprintf_s(saved, MAX_PATH, L"%s\\Saved", gameRoot);
    CreateDirectoryW(saved, nullptr);

    wchar_t config[MAX_PATH];
    swprintf_s(config, MAX_PATH, L"%s\\Saved\\Config", gameRoot);
    CreateDirectoryW(config, nullptr);

    wchar_t noEditor[MAX_PATH];
    swprintf_s(noEditor, MAX_PATH, L"%s\\Saved\\Config\\WindowsNoEditor", gameRoot);
    CreateDirectoryW(noEditor, nullptr);

    // The standard UE4 location: <game_root>/Saved/Config/WindowsNoEditor/GameUserSettings.ini
    wchar_t iniPath[MAX_PATH];
    swprintf_s(iniPath, MAX_PATH, L"%s\\Saved\\Config\\WindowsNoEditor\\GameUserSettings.ini", gameRoot);

    if (WritePrivateProfileStringW(
            L"/Script/Engine.GameUserSettings",
            L"FrameRateLimit",
            L"60.000000",
            iniPath) == 0)
    {
        logger::Warn(L"Fps_SetIni: WritePrivateProfileStringW failed");
    }
    else
    {
        logger::Info(L"Fps_SetIni: GameUserSettings.ini FrameRateLimit=60");
    }
}

void Fps_ApplyAll()
{
    const float delta = 1.0f / 60.0f;

    // Framerate cap: 5 floats.
    WriteFloat(TARGET_FPS,      60.0f);
    WriteFloat(HALF_RATE,       30.0f);
    WriteFloat(DELTA_PRIMARY,   delta);
    WriteFloat(DELTA_SECONDARY, delta);
    WriteFloat(FIXED_SIM_DELTA, delta);

    // Cutscene desync fix: je (0x74) -> jmp (0xEB).
    WriteByte(JE_OPCODE, 0xEB);

    logger::Info(L"Fps_ApplyAll: applied 5 floats + je->jmp byte");
}

int Fps_Heal()
{
    int healed = 0;
    const float delta = 1.0f / 60.0f;

    if (ReadFloat(TARGET_FPS) != 60.0f)
    {
        WriteFloat(TARGET_FPS, 60.0f); healed++;
    }
    if (ReadFloat(HALF_RATE) != 30.0f)
    {
        WriteFloat(HALF_RATE, 30.0f); healed++;
    }
    if (ReadFloat(DELTA_PRIMARY) != delta)
    {
        WriteFloat(DELTA_PRIMARY, delta); healed++;
    }
    if (ReadFloat(DELTA_SECONDARY) != delta)
    {
        WriteFloat(DELTA_SECONDARY, delta); healed++;
    }
    if (ReadFloat(FIXED_SIM_DELTA) != delta)
    {
        WriteFloat(FIXED_SIM_DELTA, delta); healed++;
    }

    if (healed > 0)
    {
        wchar_t buf[64];
        swprintf_s(buf, L"Fps_Heal: re-applied %d overwritten value(s)", healed);
        logger::Warn(buf);
    }

    return healed;
}
