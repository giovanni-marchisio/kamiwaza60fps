#include "fps.h"

#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <string>

#include "../memory/memory.h"
#include "../log/log.h"

using namespace fps_rvas;

FpsPatchResult Fps_Apply()
{
    const float fps   = ReadFloat(TARGET_FPS);
    const float half  = ReadFloat(HALF_RATE);
    const float delta = ReadFloat(FRAME_DELTA);

    if (fps == fps_vals::TARGET_FPS && half == fps_vals::HALF_RATE && delta == fps_vals::FRAME_DELTA)
        return FpsPatchResult::AlreadyApplied;

    if (fps != fps_vals::STOCK_FPS || half != fps_vals::STOCK_HALF || delta != fps_vals::STOCK_DELTA)
        return FpsPatchResult::UnknownBuild;

    const bool ok =
        WriteFloat(TARGET_FPS,  fps_vals::TARGET_FPS) &&
        WriteFloat(HALF_RATE,   fps_vals::HALF_RATE) &&
        WriteFloat(FRAME_DELTA, fps_vals::FRAME_DELTA);

    return ok ? FpsPatchResult::Applied : FpsPatchResult::WriteFailed;
}

// UE4 shipping builds keep their config under
// %LOCALAPPDATA%\<Project>\Saved\Config\WindowsNoEditor\ (this is where the
// game creates Engine.ini and Logs\), not next to the executable.
void Fps_SetIni()
{
    wchar_t localAppData[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData)))
    {
        logger::Warn(L"Fps_SetIni: could not resolve %LOCALAPPDATA%");
        return;
    }

    std::wstring dir = localAppData;
    dir += L"\\Kamiwaza\\Saved\\Config\\WindowsNoEditor";
    const int mk = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    if (mk != ERROR_SUCCESS && mk != ERROR_ALREADY_EXISTS && mk != ERROR_FILE_EXISTS)
        logger::Warn(L"Fps_SetIni: could not create " + dir); // still try the write

    const std::wstring ini = dir + L"\\GameUserSettings.ini";
    if (WritePrivateProfileStringW(L"/Script/Engine.GameUserSettings", L"FrameRateLimit",
                                   L"60.000000", ini.c_str()))
        logger::Info(L"Fps_SetIni: FrameRateLimit=60 -> " + ini);
    else
        logger::Warn(L"Fps_SetIni: WritePrivateProfileStringW failed for " + ini);
}

void Fps_VerifyDerived()
{
    // The derived globals are zero until the exe's CRT init runs, which
    // happens right after all import DLLs are initialized.
    int32_t v = 0;
    for (int i = 0; i < 200 && (v = ReadInt(DERIVED_FPS_X12)) == 0; ++i)
        Sleep(50);

    const int32_t expected = static_cast<int32_t>(fps_vals::TARGET_FPS) * 12;
    wchar_t buf[160];
    if (v == expected)
    {
        swprintf_s(buf, L"Fps_VerifyDerived: frame-count tables built at 60 FPS (FPS*12 = %d)", v);
        logger::Info(buf);
    }
    else
    {
        swprintf_s(buf, L"Fps_VerifyDerived: frame-count tables NOT built at 60 FPS (FPS*12 = %d, expected %d)", v, expected);
        logger::Error(buf);
    }
}
