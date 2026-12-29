#pragma once

// Opt-in, save-disabled comparison scene. Reuses the naval test's world and
// deferred asset loading, but contains no encounter and changes no ocean quality.
inline int g_windLabCase = 1;

inline void ToggleWindLabView()
{
    g_game.firstPerson = !g_game.firstPerson;
    g_game.camera.yaw = g_game.shipYaw;
    g_game.camera.pitch = g_game.firstPerson ? -0.08f : -0.25f;
    g_game.cameraDesiredInitialized = false;
    LogMessage(g_game.firstPerson ? L"WIND LAB: deck view. F5 comparison camera."
        : L"WIND LAB: third-person comparison. F5 deck view.");
}

inline void SetWindLabCase(int index)
{
    const float strengths[]{0.16f, 0.48f, 0.88f};
    const float gusts[]{0.02f, 0.55f, 0.32f};
    index = std::clamp(index, 0, 2);
    g_windLabCase = index;
    SetDebugWindSimulationPaused(false);
    UpdateLocalEnvironmentState(0.0f);
    g_game.windDirection = {1.0f, 0.0f};
    g_game.windStrength = strengths[index];
    g_game.windGust = gusts[index];
    g_game.windTurbulence = index == 0 ? 0.02f : 0.25f;
    g_game.localEnvironment.surfaceWind = strengths[index];
    g_game.localEnvironment.sailForce = strengths[index];
    g_game.atmosphericWind.surface.direction = g_game.windDirection;
    SetDebugWindSimulationPaused(true);
    g_game.debugWindVisualAnimationPaused = false;
    g_game.debugWindVisualsEnabled = true;
    g_windVisualRuntime.nextStrokeSeed = 0;
    ResetWindVisualRuntime(g_game.timeSeconds);
    LogMessage(index == 0 ? L"WIND LAB: calm snapshot (F6/F7/F8); F9 lines; F10 animation; Esc exits. No saves."
        : index == 1 ? L"WIND LAB: gust snapshot; simulation frozen, visible lines keep moving."
        : L"WIND LAB: strong snapshot; ocean High unchanged. F1 wind diagnostics.");
}

inline void FinishWindLabLaunch()
{
    g_game.shipBattleActive = false;
    g_game.shipBattlePhase = ShipBattlePhase::None;
    for (auto& enemy : g_game.enemyShips) enemy = {};
    g_game.mode = PlayerMode::DeckWalk;
    g_game.firstPerson = true;
    g_game.debugFpsVisible = false;
    g_game.debugPanelPage = 5;
    g_game.shipAnchorDeployed = true;
    g_game.shipAnchorDrop = 1.0f;
    StopShipMotion();
    SetWindLabCase(1);
}

inline void RecordWindLabSample()
{
    if (!g_windLabEnabled || !g_navalTestActive || g_game.flow != GameFlow::Playing) return;
    static float lastSample = -1000.0f;
    if (g_game.timeSeconds - lastSample < 1.0f) return;
    lastSample = g_game.timeSeconds;
    // Diagnostic snapshots only, not a frame-time percentile benchmark. The
    // launch working directory is an isolated test output, never a save root.
    static std::ofstream log("wind_lab_samples.csv", std::ios::trunc);
    static bool header = false;
    if (!log) return;
    if (!header)
    {
        log << "time,case,lines,anim_paused,active,visible,draws,vertices,triangles,cpu_ms,gpu_valid,gpu_ms,frame_ms\n";
        header = true;
    }
    const auto& gpu = g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::WindVisual)];
    log << g_game.timeSeconds << ',' << g_windLabCase << ',' << g_game.debugWindVisualsEnabled << ','
        << g_game.debugWindVisualAnimationPaused << ',' << g_game.debugWindVisualActiveCount << ','
        << g_game.debugWindVisualVisibleCount << ',' << g_game.debugWindVisualDrawCalls << ','
        << g_game.debugWindVisualVertices << ',' << g_game.debugWindVisualTriangles << ','
        << g_game.debugWindVisualCpuMs << ',' << (gpu.hasResult && gpu.hasTiming && gpu.executed) << ','
        << gpu.ms << ',' << g_game.debugFrameTimeMs << '\n';
    log.flush();
}
