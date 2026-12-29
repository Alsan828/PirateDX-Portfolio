#pragma once

#include "pirate_town_cpu_cycle_probe.h"

// Owns the bounded diagnostic window. Include after the game, renderer,
// Goldenwake scene, town performance, and depth-prepass state are available.
namespace TownCpuCycleCapture
{
inline constexpr double kWarmupSeconds = 60.0;
inline constexpr double kTargetSeconds = 30.0;
inline constexpr uint64_t kFrameLimit = 12000;
inline constexpr size_t kRecordCapacity = 524288;

struct State
{
    TownPerfClock::time_point warmupStart{};
    TownPerfClock::time_point captureStart{};
    uint64_t capturedFrames = 0, firstFrame = 0, lastFrame = 0;
    bool started = false, done = false, prepareFailed = false;
    bool captureScopeValid = true;
    const char* endReason = "target_seconds";
};
inline State state;

inline bool Eligible()
{
    return g_directGameplaySession && g_game.flow == GameFlow::Playing &&
        g_game.scene == SceneKind::WorldMap && !g_game.pauseMenuOpen &&
        (g_game.mode == PlayerMode::ShipSteering || g_game.mode == PlayerMode::DeckWalk) &&
        GetForegroundWindow() == g_renderer.hwnd && !IsIconic(g_renderer.hwnd) &&
        g_goldenwakeWorld.loaded && TownSeaViewGoldenwakeOptimizationScope();
}

inline void BeginFrame()
{
    if (!TownCpuCycleProbe::requested || state.done || state.prepareFailed) return;
    const auto now = TownPerfClock::now();
    if (!state.started)
    {
        if (!Eligible())
        {
            state.warmupStart = {};
            return;
        }
        if (state.warmupStart == TownPerfClock::time_point{}) state.warmupStart = now;
        if (std::chrono::duration<double>(now - state.warmupStart).count() < kWarmupSeconds) return;
        if (!TownCpuCycleProbe::Prepare(TownPerformanceDirectory() / "cpu_cycle_probe", kRecordCapacity))
        {
            state.prepareFailed = true;
            return;
        }
        state.started = true;
        state.captureStart = now;
    }
    else if (!Eligible())
    {
        state.captureScopeValid = false;
        state.endReason = "eligibility_lost";
        TownCpuCycleProbe::StopRecording();
        return;
    }

    const uint64_t frame = TownDepthPrepass::frameSerial;
    if (state.capturedFrames == 0) state.firstFrame = frame;
    state.lastFrame = frame;
    ++state.capturedFrames;
    TownCpuCycleProbe::BeginFrame(frame);
}

inline void EndFrame()
{
    if (!TownCpuCycleProbe::requested || !state.started || state.done) return;
    const auto now = TownPerfClock::now();
    const double elapsed = std::chrono::duration<double>(now - state.captureStart).count();
    if (!Eligible())
    {
        state.captureScopeValid = false;
        state.endReason = "eligibility_lost";
        TownCpuCycleProbe::StopRecording();
    }
    if (TownCpuCycleProbe::Overflowed())
    {
        state.captureScopeValid = false;
        state.endReason = "capacity_overflow";
        TownCpuCycleProbe::StopRecording();
    }
    if (state.captureScopeValid && elapsed < kTargetSeconds && state.capturedFrames < kFrameLimit) return;
    if (state.captureScopeValid)
        state.endReason = state.capturedFrames >= kFrameLimit ? "frame_limit" : "target_seconds";

    TownCpuCycleProbe::WindowInfo window;
    window.warmupSeconds = kWarmupSeconds;
    window.targetSeconds = kTargetSeconds;
    window.actualSeconds = elapsed;
    window.frameLimit = kFrameLimit;
    window.capturedFrames = state.capturedFrames;
    window.firstFrame = state.firstFrame;
    window.lastFrame = state.lastFrame;
    window.endReason = state.endReason;
    window.captureScopeValid = state.captureScopeValid;
    const auto result = TownCpuCycleProbe::Finish(window);
    state.done = !result.scopeStillOpen;
}
}
