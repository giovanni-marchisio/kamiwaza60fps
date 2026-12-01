#pragma once
#include <string>

// Minimal thread-safe logger. Writes to a file (under %LocalAppData%
// \KamiwazaMod\) and to the Windows debug output (viewable in
 // DebugView / Output Debug String). Call logger::Init() once at startup.
namespace logger {
    void Init();
    void Close();
    void Info(const std::wstring& msg);
    void Warn(const std::wstring& msg);
    void Error(const std::wstring& msg);
}
