#include "log.h"

#include <windows.h>
#include <shlobj.h>
#include <ctime>
#include <cstdio>

namespace {
    CRITICAL_SECTION g_cs;
    bool             g_cs_init = false;
    HANDLE           g_hFile = INVALID_HANDLE_VALUE;
    wchar_t          g_path[MAX_PATH] = {0};

    // Convert a wide string to UTF-8.
    std::string ToUtf8(const std::wstring& wide)
    {
        if (wide.empty()) return std::string();
        int needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
        std::string out(needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), &out[0], needed, nullptr, nullptr);
        return out;
    }

    void WriteLine(const wchar_t* level, const std::wstring& msg)
    {
        EnterCriticalSection(&g_cs);

        SYSTEMTIME st;
        GetLocalTime(&st);
        wchar_t ts[32];
        swprintf_s(ts, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);

        // Build the full line as a wide string.
        std::wstring line = L"[";
        line += ts;
        line += L"] [";
        line += level;
        line += L"] ";
        line += msg;
        line += L"\r\n";

        // Convert to UTF-8 and write.
        std::string utf8 = ToUtf8(line);
        if (g_hFile != INVALID_HANDLE_VALUE && !utf8.empty())
        {
            DWORD bytesWritten = 0;
            WriteFile(g_hFile, utf8.c_str(), (DWORD)utf8.size(), &bytesWritten, nullptr);
        }

        // Debug output (DebugView / windebug).
        OutputDebugStringW(line.c_str());

        LeaveCriticalSection(&g_cs);
    }
}

namespace logger {
    void Init()
    {
        if (g_hFile != INVALID_HANDLE_VALUE || g_cs_init) return; // already initialized
        InitializeCriticalSection(&g_cs);
        g_cs_init = true;

        wchar_t localAppData[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData)))
        {
            std::wstring dir = localAppData;
            dir += L"\\KamiwazaMod";
            CreateDirectoryW(dir.c_str(), nullptr);

            std::wstring full = dir;
            full += L"\\dll.log";
            swprintf_s(g_path, MAX_PATH, L"%s", full.c_str());
            g_hFile = CreateFileW(
                g_path,
                FILE_APPEND_DATA,
                FILE_SHARE_READ,
                nullptr,
                OPEN_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);
        }
    }

    void Close()
    {
        if (g_hFile != INVALID_HANDLE_VALUE)
        {
            CloseHandle(g_hFile);
            g_hFile = INVALID_HANDLE_VALUE;
        }
        if (g_cs_init)
        {
            DeleteCriticalSection(&g_cs);
            g_cs_init = false;
        }
    }

    void Info(const std::wstring& msg)  { WriteLine(L"INFO",  msg); }
    void Warn(const std::wstring& msg)  { WriteLine(L"WARN",  msg); }
    void Error(const std::wstring& msg) { WriteLine(L"ERROR", msg); }
}
