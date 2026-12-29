#pragma once

#include <Windows.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <locale>
#include <system_error>
#include <utility>
#include <vector>

// Coarse, diagnostic-only current-thread observation. This intentionally does
// not estimate CPU time from cycles: Microsoft documents that the cycle source
// can vary by processor implementation and frequency policy.
//
// The probe owns no render state and performs no per-draw query. Callers place
// scopes only around a whole pass and its packet-append, execute-prepare,
// depth-loop, and color-loop regions. Parent and child regions overlap and
// therefore must never be added together.
namespace TownCpuCycleProbe
{
enum class Pass : uint8_t { Main, Reflection };
enum class Region : uint8_t { PassTotal, PacketAppend, ExecutePrepare, DepthLoop, ColorLoop };

inline bool EnvironmentEnabled()
{
    wchar_t value[8]{};
    const DWORD size = GetEnvironmentVariableW(L"PIRATEDX_TOWN_CPU_CYCLE_PROBE", value, 8);
    return size == 1 && value[0] == L'1';
}

// Read once. With the default OFF value, no capacity, clock/cycle query, or
// file I/O occurs. Integrated call sites retain only their enabled branch.
inline const bool requested = EnvironmentEnabled();
inline const char* PassName(Pass pass)
{
    return pass == Pass::Reflection ? "reflection" : "main";
}

inline const char* RegionName(Region region)
{
    switch (region)
    {
    case Region::PassTotal: return "pass_total";
    case Region::PacketAppend: return "packet_append";
    case Region::ExecutePrepare: return "execute_prepare";
    case Region::DepthLoop: return "depth_loop";
    case Region::ColorLoop: return "color_loop";
    default: return "unknown";
    }
}

struct Boundary
{
    DWORD threadId = 0;
    bool qpcOk = false, cyclesOk = false;
    DWORD qpcError = ERROR_SUCCESS, cyclesError = ERROR_SUCCESS;
    LONGLONG qpc = 0;
    ULONG64 cycles = 0;
};

inline void ReadQpc(Boundary& value)
{
    LARGE_INTEGER counter{};
    SetLastError(ERROR_SUCCESS);
    value.qpcOk = QueryPerformanceCounter(&counter) != FALSE;
    if (value.qpcOk) value.qpc = counter.QuadPart;
    else value.qpcError = GetLastError();
}

inline void ReadCycles(Boundary& value)
{
    ULONG64 cycles = 0;
    SetLastError(ERROR_SUCCESS);
    // GetCurrentThread is a pseudo-handle interpreted as the calling thread at
    // this call. It is neither retained nor closed.
    value.cyclesOk = QueryThreadCycleTime(GetCurrentThread(), &cycles) != FALSE;
    if (value.cyclesOk) value.cycles = cycles;
    else value.cyclesError = GetLastError();
}

inline Boundary ReadBegin()
{
    Boundary value;
    value.threadId = GetCurrentThreadId();
    // Keep QueryThreadCycleTime calls outside the wall interval. The cycle
    // interval consequently includes the two QPC boundary calls.
    ReadCycles(value);
    ReadQpc(value);
    return value;
}

inline Boundary ReadEnd()
{
    Boundary value;
    value.threadId = GetCurrentThreadId();
    ReadQpc(value);
    ReadCycles(value);
    return value;
}

struct Record
{
    uint64_t sequence = 0, frame = 0;
    Pass pass = Pass::Main;
    Region region = Region::PassTotal;
    DWORD ownerThreadId = 0;
    Boundary begin{}, end{};
};

struct Runtime
{
    bool prepared = false, active = false, finished = false, overflow = false;
    bool qpcFrequencyOk = false;
    DWORD qpcFrequencyError = ERROR_SUCCESS;
    LONGLONG qpcFrequency = 0;
    DWORD ownerThreadId = 0;
    uint64_t frame = 0, nextSequence = 0;
    size_t capacity = 0, openScopes = 0;
    std::filesystem::path directory;
    std::vector<Record> records;
};
inline Runtime runtime;

// Call once before the measured frame window. recordCapacity is an explicit
// upper bound because one frame can contain multiple runs and therefore
// multiple records for the same pass/region. Recording never grows the vector
// past this one reserved capacity.
inline bool Prepare(const std::filesystem::path& directory, size_t recordCapacity)
{
    if (!requested || runtime.active || runtime.openScopes != 0 || recordCapacity == 0) return false;

    Runtime fresh;
    fresh.ownerThreadId = GetCurrentThreadId();
    fresh.capacity = recordCapacity;
    fresh.directory = directory;
    std::error_code error;
    std::filesystem::create_directories(fresh.directory, error);
    if (error) return false;
    try { fresh.records.reserve(fresh.capacity); }
    catch (...) { return false; }

    LARGE_INTEGER frequency{};
    SetLastError(ERROR_SUCCESS);
    fresh.qpcFrequencyOk = QueryPerformanceFrequency(&frequency) != FALSE;
    if (fresh.qpcFrequencyOk) fresh.qpcFrequency = frequency.QuadPart;
    else fresh.qpcFrequencyError = GetLastError();
    fresh.prepared = true;
    fresh.active = true;
    runtime = std::move(fresh);
    return true;
}

inline void BeginFrame(uint64_t frame)
{
    if (runtime.active) runtime.frame = frame;
}

inline void StopRecording()
{
    runtime.active = false;
}

inline bool Overflowed()
{
    return runtime.overflow;
}

inline void Commit(uint64_t frame, Pass pass, Region region, const Boundary& begin, const Boundary& end)
{
    if (!runtime.active) return;
    if (runtime.records.size() >= runtime.capacity)
    {
        runtime.overflow = true;
        return;
    }
    Record record;
    record.sequence = runtime.nextSequence++;
    record.frame = frame;
    record.pass = pass;
    record.region = region;
    record.ownerThreadId = runtime.ownerThreadId;
    record.begin = begin;
    record.end = end;
    runtime.records.push_back(record);
}

class Scope
{
public:
    Scope(Pass pass, Region region)
        : frame_(runtime.frame), pass_(pass), region_(region),
          active_(runtime.active && runtime.records.size() + runtime.openScopes < runtime.capacity)
    {
        if (active_)
        {
            ++runtime.openScopes;
            begin_ = ReadBegin();
        }
        else if (runtime.active && runtime.records.size() + runtime.openScopes >= runtime.capacity)
            runtime.overflow = true;
    }
    ~Scope() { Finish(); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    Scope(Scope&& other) noexcept
        : frame_(other.frame_), pass_(other.pass_), region_(other.region_), begin_(other.begin_), active_(other.active_)
    {
        other.active_ = false;
    }
    Scope& operator=(Scope&&) = delete;
    void Finish()
    {
        if (!active_) return;
        const Boundary end = ReadEnd();
        --runtime.openScopes;
        Commit(frame_, pass_, region_, begin_, end);
        active_ = false;
    }
private:
    uint64_t frame_ = 0;
    Pass pass_;
    Region region_;
    Boundary begin_{};
    bool active_ = false;
};

inline Scope Measure(Pass pass, Region region) { return Scope(pass, region); }

template <typename T>
inline void WriteOptional(std::ostream& out, bool valid, T value)
{
    if (valid) out << value;
}

struct FinishResult
{
    size_t records = 0;
    bool csvWritten = false, metadataWritten = false, overflow = false, scopeStillOpen = false;
};

struct WindowInfo
{
    double warmupSeconds = 0.0, targetSeconds = 0.0, actualSeconds = 0.0;
    uint64_t frameLimit = 0, capturedFrames = 0, firstFrame = 0, lastFrame = 0;
    const char* endReason = "manual";
    bool captureScopeValid = true;
};

// Call after the sample window, with no Scope alive. This is the only point
// that writes files. Failed queries remain blank in the CSV rather than being
// represented as zero measurements.
inline FinishResult Finish(const WindowInfo& window = {})
{
    FinishResult result;
    if (!runtime.prepared || runtime.finished) return result;
    result.records = runtime.records.size();
    result.overflow = runtime.overflow;
    if (runtime.openScopes != 0)
    {
        result.scopeStillOpen = true;
        return result;
    }
    runtime.active = false;
    runtime.finished = true;

    std::ofstream csv(runtime.directory / "town_cpu_cycle_probe.csv", std::ios::trunc);
    if (csv)
    {
        csv.imbue(std::locale::classic());
        csv << "sequence,frame,pass,region,owner_thread_id,begin_thread_id,end_thread_id,same_thread,owner_thread,"
               "qpc_frequency_ok,qpc_frequency_error,qpc_frequency,qpc_begin_ok,qpc_begin_error,qpc_begin,"
               "qpc_end_ok,qpc_end_error,qpc_end,wall_qpc_ticks,wall_ms,cycle_begin_ok,cycle_begin_error,"
               "cycle_begin,cycle_end_ok,cycle_end_error,cycle_end,cycle_delta\n";
        for (const Record& record : runtime.records)
        {
            const bool sameThread = record.begin.threadId == record.end.threadId;
            const bool ownerThread = sameThread && record.begin.threadId == record.ownerThreadId;
            const bool wallValid = ownerThread && runtime.qpcFrequencyOk && runtime.qpcFrequency > 0 &&
                record.begin.qpcOk && record.end.qpcOk && record.end.qpc >= record.begin.qpc;
            const bool cyclesValid = ownerThread && record.begin.cyclesOk && record.end.cyclesOk &&
                record.end.cycles >= record.begin.cycles;
            csv << record.sequence << ',' << record.frame << ',' << PassName(record.pass) << ',' << RegionName(record.region)
                << ',' << record.ownerThreadId << ',' << record.begin.threadId << ',' << record.end.threadId
                << ',' << sameThread << ',' << ownerThread << ',' << runtime.qpcFrequencyOk << ',';
            WriteOptional(csv, !runtime.qpcFrequencyOk, runtime.qpcFrequencyError); csv << ',';
            WriteOptional(csv, runtime.qpcFrequencyOk, runtime.qpcFrequency); csv << ',' << record.begin.qpcOk << ',';
            WriteOptional(csv, !record.begin.qpcOk, record.begin.qpcError); csv << ',';
            WriteOptional(csv, record.begin.qpcOk, record.begin.qpc); csv << ',' << record.end.qpcOk << ',';
            WriteOptional(csv, !record.end.qpcOk, record.end.qpcError); csv << ',';
            WriteOptional(csv, record.end.qpcOk, record.end.qpc); csv << ',';
            WriteOptional(csv, wallValid, record.end.qpc - record.begin.qpc); csv << ',';
            if (wallValid)
                csv << (1000.0 * static_cast<double>(record.end.qpc - record.begin.qpc) /
                    static_cast<double>(runtime.qpcFrequency));
            csv << ',' << record.begin.cyclesOk << ',';
            WriteOptional(csv, !record.begin.cyclesOk, record.begin.cyclesError); csv << ',';
            WriteOptional(csv, record.begin.cyclesOk, record.begin.cycles); csv << ',' << record.end.cyclesOk << ',';
            WriteOptional(csv, !record.end.cyclesOk, record.end.cyclesError); csv << ',';
            WriteOptional(csv, record.end.cyclesOk, record.end.cycles); csv << ',';
            WriteOptional(csv, cyclesValid, record.end.cycles - record.begin.cycles); csv << '\n';
        }
        csv.flush();
        result.csvWritten = csv.good();
    }

    std::ofstream metadata(runtime.directory / "town_cpu_cycle_probe.json", std::ios::trunc);
    if (metadata)
    {
        metadata.imbue(std::locale::classic());
        metadata << "{\n"
            << "  \"schema\": 1,\n"
            << "  \"diagnostic_only\": true,\n"
            << "  \"fps_acceptance_allowed\": false,\n"
            << "  \"pid\": " << GetCurrentProcessId() << ",\n"
            << "  \"owner_thread_id\": " << runtime.ownerThreadId << ",\n"
            << "  \"capacity\": " << runtime.capacity << ",\n"
            << "  \"records\": " << runtime.records.size() << ",\n"
            << "  \"overflow\": " << (runtime.overflow ? "true" : "false") << ",\n"
            << "  \"capture_finished\": true,\n"
            << "  \"csv_write_succeeded\": " << (result.csvWritten ? "true" : "false") << ",\n"
            << "  \"capture_window\": {\"warmup_seconds\": " << window.warmupSeconds
            << ", \"target_seconds\": " << window.targetSeconds
            << ", \"actual_seconds\": " << window.actualSeconds
            << ", \"frame_limit\": " << window.frameLimit
            << ", \"captured_frames\": " << window.capturedFrames
            << ", \"first_frame\": " << window.firstFrame
            << ", \"last_frame\": " << window.lastFrame
            << ", \"end_reason\": \"" << window.endReason
            << "\", \"capture_scope_valid\": " << (window.captureScopeValid ? "true" : "false") << "},\n"
            << "  \"qpc_frequency_ok\": " << (runtime.qpcFrequencyOk ? "true" : "false") << ",\n"
            << "  \"qpc_frequency\": ";
        if (runtime.qpcFrequencyOk) metadata << runtime.qpcFrequency; else metadata << "null";
        metadata << ",\n  \"cycles_are_raw_not_milliseconds\": true,\n"
            << "  \"qpc_frequency_error\": ";
        if (!runtime.qpcFrequencyOk) metadata << runtime.qpcFrequencyError; else metadata << "null";
        metadata << ",\n"
            << "  \"wall_is_elapsed_not_cpu_runtime\": true,\n"
            << "  \"overlapping_regions_must_not_be_added\": true,\n"
            << "  \"boundary_order\": \"begin cycles->qpc; end qpc->cycles\"\n"
            << "}\n";
        metadata.flush();
        result.metadataWritten = metadata.good();
    }
    return result;
}
}
