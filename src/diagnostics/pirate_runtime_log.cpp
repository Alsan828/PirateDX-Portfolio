#include "pirate_runtime_log.h"

#include <windows.h>

#include <cstddef>
#include <cwchar>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <iterator>

namespace
{
std::filesystem::path runtimeDiagnosticPath;

// Keep one append-only handle in Medium. Opening and closing the diagnostics
// file on the render thread for each actor, pose, lens and timing sample can
// turn filesystem activity elsewhere on the machine into a visible stutter.
// A single synchronous record preserves the crash trail and live readers.
struct DiagnosticAppend {
    HANDLE file=INVALID_HANDLE_VALUE;
    void Close() noexcept {
        if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
        file=INVALID_HANDLE_VALUE;
    }
    ~DiagnosticAppend(){Close();}
    void Open(const std::filesystem::path& path) noexcept {
        Close();
        wchar_t env[8]{};
        if(GetEnvironmentVariableW(L"PIRATEDX_FRAME45",env,8)!=1 || env[0]!=L'1')return;
        file=CreateFileW(path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    }
    bool Record(const char* event,const std::string& detail){
        if(file==INVALID_HANDLE_VALUE || detail.size()>16u*1024u*1024u)return false;
        SYSTEMTIME clock{};GetLocalTime(&clock);
        char text[48]{};
        std::snprintf(text,sizeof(text),"%u:%u:%u.%u [",unsigned(clock.wHour),unsigned(clock.wMinute),
            unsigned(clock.wSecond),unsigned(clock.wMilliseconds));
        std::string line=text;
        line.append(event).append("] ").append(detail).append("\r\n");
        DWORD done=0;
        if(!WriteFile(file,line.data(),static_cast<DWORD>(line.size()),&done,nullptr))return false;
        return done==line.size();
    }
};
DiagnosticAppend diagnostic;

}

const std::filesystem::path& RuntimeDiagnosticPath() noexcept
{
    return runtimeDiagnosticPath;
}

std::string RuntimeDiagnosticUtf8(const wchar_t* value)
{
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
    if (bytes <= 1)
        return {};
    std::string result(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value, -1, result.data(), bytes, nullptr, nullptr);
    result.pop_back();
    return result;
}

void WriteRuntimeDiagnostic(const char* event, const std::string& detail) noexcept
{
    try
    {
        if (runtimeDiagnosticPath.empty())
            return;
        if(diagnostic.Record(event,detail))return;
        std::ofstream log(runtimeDiagnosticPath, std::ios::app);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        log << now.wHour << ':' << now.wMinute << ':' << now.wSecond << '.' << now.wMilliseconds << " [" << event
            << "] " << detail << '\n';
    }
    catch (...)
    { /* Logging must never cause a gameplay failure. */
    }
}

void InitializeRuntimeDiagnostics(const char* buildStamp) noexcept
{
    try
    {
        wchar_t executable[32768]{}, overridePath[32768]{};
        GetModuleFileNameW(nullptr, executable, static_cast<DWORD>(std::size(executable)));
        const DWORD overrideLength =
            GetEnvironmentVariableW(L"PIRATEDX_RUNTIME_LOG", overridePath, static_cast<DWORD>(std::size(overridePath)));
        SYSTEMTIME now{};
        GetLocalTime(&now);
        wchar_t filename[128]{};
        swprintf_s(filename, L"runtime_%04u%02u%02u_%02u%02u%02u_%lu.log", now.wYear, now.wMonth, now.wDay, now.wHour,
                   now.wMinute, now.wSecond, GetCurrentProcessId());
        runtimeDiagnosticPath = overrideLength > 0 && overrideLength < std::size(overridePath)
                                    ? std::filesystem::path(overridePath)
                                    : std::filesystem::path(executable).parent_path() / L"logs" / filename;
        std::filesystem::create_directories(runtimeDiagnosticPath.parent_path());
        diagnostic.Open(runtimeDiagnosticPath);
        WriteRuntimeDiagnostic("start", buildStamp);
        WriteRuntimeDiagnostic("exe", RuntimeDiagnosticUtf8(executable));
        WriteRuntimeDiagnostic("cwd", std::filesystem::current_path().u8string());
        WriteRuntimeDiagnostic("assets", std::filesystem::absolute("assets").u8string());
        for (const wchar_t* name :
             {L"PIRATEDX_SAVE_DIRECTORY", L"PIRATEDX_WIND_LAB", L"PIRATEDX_TOWN_LAB", L"PIRATEDX_CABIN_ASSET_ROOT"})
        {
            wchar_t value[32768]{};
            const DWORD length = GetEnvironmentVariableW(name, value, static_cast<DWORD>(std::size(value)));
            if (length > 0 && length < std::size(value))
                WriteRuntimeDiagnostic("option", RuntimeDiagnosticUtf8(name) + "=" + RuntimeDiagnosticUtf8(value));
        }
    }
    catch (...)
    {
        runtimeDiagnosticPath.clear();
    }
}
