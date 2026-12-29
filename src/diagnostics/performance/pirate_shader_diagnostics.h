#pragma once
#include <filesystem>
#include <fstream>
#include <mutex>

namespace ShaderDiagnostics
{
// Close each record before compilation: an SEH/compiler crash does not unwind
// std::ofstream and must not erase the identity of the last cache miss.
inline void Record(const std::filesystem::path& directory, const char* cacheName,
    UINT flags, const char* status) noexcept
{
    try
    {
        static std::mutex mutex;
        const std::lock_guard<std::mutex> lock(mutex);
        const auto path = directory / (L"shader_runtime_" +
            std::to_wstring(GetCurrentProcessId()) + L".log");
        std::ofstream log(path, std::ios::app);
        SYSTEMTIME time{};
        GetSystemTime(&time);
        log << time.wYear << '-' << time.wMonth << '-' << time.wDay << 'T'
            << time.wHour << ':' << time.wMinute << ':' << time.wSecond << "Z"
            << " thread=" << GetCurrentThreadId() << " flags=" << flags
            << ' ' << status << ' ' << cacheName << '\n';
    }
    catch (...) { /* Diagnostics must not replace the original loading error. */ }
}
}
