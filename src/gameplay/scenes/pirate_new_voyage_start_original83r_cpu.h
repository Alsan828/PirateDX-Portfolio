#pragma once
// The complete DX11 new-voyage transaction, preserving its original reset order.
namespace PirateNewVoyageStartOriginalCpu
{
template<class Backend>
void StartNewGameImpl(Backend& backend,uint32_t worldSeed)
{
    CancelCabinMenuForTransition();
    PirateVoyage::ResetForNewGame();
    ResetCabinMenuSession();
    g_game.actionTestArena = false;
    wchar_t captainName[std::size(g_game.captainName)]{};
    wcsncpy_s(captainName, g_game.captainName, _TRUNCATE);
    const CharacterAppearance appearance = g_game.appearance;
    const int origin = g_game.selectedOrigin;
    const int aspiration = g_game.selectedAspiration;
    const int seaValue = g_game.selectedSeaValue;
    const int adventurePriority = g_game.selectedAdventurePriority;
    const int keepsake = g_game.selectedKeepsake;
    backend.GenerateWorld(worldSeed);
    PreloadMonsterCubeRigRuntime();
    wcsncpy_s(g_game.captainName, captainName, _TRUNCATE);
    g_game.appearance = appearance;
    g_game.selectedOrigin = origin;
    g_game.selectedAspiration = aspiration;
    g_game.selectedSeaValue = seaValue;
    g_game.selectedAdventurePriority = adventurePriority;
    g_game.selectedKeepsake = keepsake;
    g_game.flow = GameFlow::Playing;
    g_game.gameTimeSeconds = kVoyageStartClockSeconds;
    ApplyOrigin(origin);
    {
        // The title screen has already built the renderer's static meshes and
        // deterministic world scene. New-game origins use the same hull, so
        // refresh only the player mesh when those resources can be reused.
        // Retain the full-build fallback for nonstandard DX11 startup paths.
        const bool reusableTitleScene =
            g_sharedSceneAssetsReady &&
            !g_worldIslandInstances.empty() &&
            !g_shipDeckObjects.empty();
        if (reusableTitleScene)
        {
            backend.RebuildCaptainAppearanceMesh();
        }
        else
        {
            backend.BuildSceneFromPreparedAssets();
        }
    }
    if (!EnterNewGameSeaApproach())
    {
        MarkCurrentGridVisited();
        EnterShipSteering();
    }
    // Re-sample at the actual offshore spawn. The procedural phase and local
    // weather fronts make this a genuine clear state of the live system.
    g_game.targetWeatherBlend = TargetWeatherBlobBlend();
    g_game.currentWeatherBlend = g_game.targetWeatherBlend;
    g_game.windDirection = OceanWindDirection(GameClockSeconds());
    g_game.windStrength = Clamp01(g_game.currentWeatherBlend.wind);
    g_game.windGust = 0.0f;
    g_game.windTurbulence = Clamp01(
        g_game.currentWeatherBlend.wind * 0.22f +
        g_game.currentWeatherBlend.storm * 0.56f +
        g_game.currentWeatherBlend.rain * 0.10f);
    InvalidateOriginalFftOcean();
    ++g_game.weatherRevision;
    ResetNarrativeState();
    if (g_directGameplaySession)
    {
        g_game.onboarding.phase = OnboardingPhase::ContractReady;
        g_game.onboarding.objectiveFlags |= OnboardingOpeningPlayed | OnboardingTrainingSkipped;
        g_game.firstContract.phase = FirstContractPhase::Completed;
    }
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    // Leave onboarding in SeaApproach. Walking ashore at B1 advances it to
    // NoticeBoard while the tutorial mentor is temporarily disabled.
    backend.SetWindowTitle();
}
}
