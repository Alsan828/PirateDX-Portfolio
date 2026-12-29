#pragma once

#include <chrono>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include "diagnostics/performance/pirate_rebuild_observation.h"
#include "diagnostics/performance/pirate_town_submission_observation.h"

// Read once per process. Both comparisons load exactly the same source assets.
inline bool TownEnvironmentFlag(const wchar_t* name, bool fallback)
{
    wchar_t value[8]{};
    const DWORD size = GetEnvironmentVariableW(name, value, 8);
    return size == 1 && (value[0] == L'0' || value[0] == L'1') ? value[0] == L'1' : fallback;
}
inline bool g_townPerfEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_PERF", false);
// Normal gameplay prepares these optional resources; isolated tests retain
// explicit OFF/ON selection. Evaluate test state at use, not static startup.
inline int TownFeatureEnvironmentOverride(const wchar_t* name)
{
    wchar_t value[8]{};
    const DWORD size = GetEnvironmentVariableW(name, value, 8);
    return size == 1 && (value[0] == L'0' || value[0] == L'1') ? value[0] - L'0' : -1;
}
// Explicit diagnostic process: use production defaults inside a no-save test
// world with a different seed. Never include this process in FPS acceptance.
inline const bool g_townFormalPerformanceValidation =
    TownEnvironmentFlag(L"PIRATEDX_TOWN_FORMAL_PERFORMANCE_VALIDATE", false);
inline bool TownFeatureRequested(int overrideValue, bool testActive)
{
    return overrideValue >= 0 ? overrideValue == 1 : (!testActive || g_townFormalPerformanceValidation);
}
// An ordinary TownTest can precede normal gameplay in the same process.
// Prepare reusable resources unless explicitly killed; request/scope still
// decides every draw, including the default-OFF test path.
inline bool TownFeaturePreparationAllowed(int overrideValue) { return overrideValue != 0; }
inline bool TownPerformanceFeatureScope(); // Actual loaded homeport + quality, defined in scenes.
// Production sailing scope for output-equivalent Goldenwake geometry paths.
// Defined in scenes after the world/island state and Goldenwake asset are known.
inline bool TownSeaViewGoldenwakeOptimizationScope();
inline bool TownLandGeometryOptimizationScope();
inline bool TownLosslessTestRenderScope();
inline const bool g_townBatchEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_BATCH", true);
inline const bool g_townCollisionLinear = TownEnvironmentFlag(L"PIRATEDX_TOWN_COLLISION_LINEAR", false);
inline const bool g_townTransformCacheEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_TRANSFORM_CACHE", true);
using TownPerfClock = std::chrono::steady_clock;

inline std::filesystem::path TownPerformanceDirectory()
{
    // A separate directory per process prevents A/B runs from overwriting logs.
    static const auto path = [] {
        const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
        auto result = std::filesystem::path("workspace/town_performance") /
            (std::to_string(stamp) + "_" + std::to_string(GetCurrentProcessId()));
        std::error_code error;
        std::filesystem::create_directories(result, error);
        return result;
    }();
    return path;
}

enum class TownUpdatePhase : size_t
{
    Entry, Streaming, WeatherInput, WorldAutoload, PlayerState, Movement,
    GroundReconcile, Buoyancy, WaterResponse, Items, ShipBattle, Combat, Camera, Count
};
inline constexpr std::array<const char*, static_cast<size_t>(TownUpdatePhase::Count)> kTownUpdatePhaseNames{
    "entry", "streaming", "weather_input", "world_autoload", "player_state", "movement",
    "ground_reconcile", "buoyancy", "water_response", "items", "ship_battle", "combat", "camera"};

enum class TownRebuildPhase : size_t
{
    Reset, LocalScene, Islands, PrepareInteractions, TownNotices, SoftLadders,
    OwnShip, PickupsLoot, ShopsGuides, Recruits, FootActors, Player, WorldShips,
    CombatEffects, WaterEffects, FirstPerson, Count
};
inline constexpr std::array<const char*, static_cast<size_t>(TownRebuildPhase::Count)> kTownRebuildPhaseNames{
    "reset", "local_scene", "islands", "prepare_interactions", "town_notices", "soft_ladders",
    "own_ship", "pickups_loot", "shops_guides", "recruits", "foot_actors", "player", "world_ships",
    "combat_effects", "water_effects", "first_person"};
inline bool g_townRebuildMeasured = false;

struct TownPerformanceCounters
{
    uint64_t draws[3]{}, triangles[3]{}; // main color, reflection, shadow
    uint64_t queries = 0, candidates = 0, potential = 0, nodeChecks = 0, builds = 0;
    uint64_t transformQueries = 0, transformHits = 0;
    uint64_t materialQueries = 0, materialHits = 0, materialCreates = 0, materialUpdates = 0, materialStateBinds = 0;
    uint64_t sceneConstantQueries = 0, sceneConstantHits = 0, sceneConstantUpdates = 0;
    uint64_t earlyDepthDraws[3]{}; // Actual variant at main/reflection/shadow draw submission.
    uint64_t earlyDepthUnderwaterViolations = 0; // Actual fast PS with an active water clip; must stay zero.
    double queryMs = 0, buildMs = 0;
    std::array<double, static_cast<size_t>(TownUpdatePhase::Count)> updatePhaseMs{};
    std::array<double, static_cast<size_t>(TownRebuildPhase::Count)> rebuildPhaseMs{};
    uint64_t visualGroundQueries = 0, rebuildVisualGroundQueries = 0;
    double visualGroundMs = 0, rebuildVisualGroundMs = 0;
};
inline TownPerformanceCounters g_townPerf;

// Contiguous, non-overlapping UpdateGame phases. Early returns close the last
// phase through RAII; disabled diagnostics perform no clock reads.
class TownUpdatePhaseTimer
{
public:
    explicit TownUpdatePhaseTimer(bool enabled) : enabled_(enabled)
    {
        if (enabled_) last_ = TownPerfClock::now();
    }
    ~TownUpdatePhaseTimer() { Next(phase_); }
    void Next(TownUpdatePhase phase)
    {
        if (!enabled_) return;
        const auto now = TownPerfClock::now();
        g_townPerf.updatePhaseMs[static_cast<size_t>(phase_)] +=
            std::chrono::duration<double, std::milli>(now - last_).count();
        last_ = now;
        phase_ = phase;
    }
private:
    bool enabled_;
    TownUpdatePhase phase_ = TownUpdatePhase::Entry;
    TownPerfClock::time_point last_{};
};

class TownRebuildPhaseTimer
{
public:
    explicit TownRebuildPhaseTimer(bool enabled)
        : enabled_(enabled), previous_(g_townRebuildMeasured), observed_(SceneRebuildObservation::active)
    {
        static_assert(size_t(TownRebuildPhase::Count)==SceneRebuildObservation::kPhaseCount,"Update rebuild observation phases");
        if (enabled_ || observed_) last_ = TownPerfClock::now();
        if (enabled_) g_townRebuildMeasured = true;
        if (observed_) SceneRebuildObservation::current.observed = true;
    }
    ~TownRebuildPhaseTimer()
    {
        Next(phase_);
        if (observed_) SceneRebuildObservation::current.complete = true;
        g_townRebuildMeasured = previous_;
    }
    void Next(TownRebuildPhase phase)
    {
        if (!enabled_ && !observed_) return;
        const auto now = TownPerfClock::now();
        const double milliseconds = std::chrono::duration<double, std::milli>(now - last_).count();
        if (enabled_) g_townPerf.rebuildPhaseMs[static_cast<size_t>(phase_)] += milliseconds;
        if (observed_) SceneRebuildObservation::Phase(static_cast<size_t>(phase_),milliseconds);
        last_ = now;
        phase_ = phase;
    }
private:
    bool enabled_, previous_, observed_;
    TownRebuildPhase phase_ = TownRebuildPhase::Reset;
    TownPerfClock::time_point last_{};
};

// Nested observation: rebuildVisualGroundMs is INCLUDED in rebuild phases,
// not extra work to add to their sum. All fields are window accumulators.
class TownVisualGroundTimer
{
public:
    TownVisualGroundTimer() : enabled_(g_townPerfEnabled), rebuild_(g_townRebuildMeasured)
    {
        if (enabled_) start_ = TownPerfClock::now();
    }
    ~TownVisualGroundTimer()
    {
        if (!enabled_) return;
        const double ms = std::chrono::duration<double, std::milli>(TownPerfClock::now() - start_).count();
        ++g_townPerf.visualGroundQueries;
        g_townPerf.visualGroundMs += ms;
        if (rebuild_)
        {
            ++g_townPerf.rebuildVisualGroundQueries;
            g_townPerf.rebuildVisualGroundMs += ms;
        }
    }
private:
    bool enabled_, rebuild_;
    TownPerfClock::time_point start_{};
};

inline void TownPerformanceDraw(unsigned pass, uint32_t indexCount)
{
    if (!g_townPerfEnabled) return;
    ++g_townPerf.draws[pass];
    g_townPerf.triangles[pass] += indexCount / 3;
}

inline void TownPerformanceAsset(const std::filesystem::path& path, size_t original,
    size_t submitted, size_t triangles, double batchMs, double loadMs)
{
    if (!g_townPerfEnabled) return;
    static std::ofstream stream(TownPerformanceDirectory() / "assets.csv");
    static bool header = false;
    if (!header)
    {
        stream << "asset,batching,source_parts,uploaded_parts,triangles,batch_ms,total_load_ms\n";
        header = true;
    }
    stream << path.filename().u8string() << ',' << g_townBatchEnabled << ',' << original << ','
        << submitted << ',' << triangles << ',' << batchMs << ',' << loadMs << '\n';
    stream.flush();
}
