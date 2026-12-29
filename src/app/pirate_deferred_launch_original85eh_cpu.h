#pragma once
// COMPLETE original BeginDeferredLaunch; game TU after OriginalNewVoyageWorldHost83f.
namespace PirateDeferredLaunchOriginal85ehCpu
{
template<class Backend>
void BeginDeferredLaunch(Backend& backend, DeferredLaunchKind kind)
{
    if (kind == DeferredLaunchKind::TownTest && !kTownBuildEnabled) return;
    if (kind == DeferredLaunchKind::None || g_deferredLaunchPlan.kind != DeferredLaunchKind::None)
    {
        return;
    }
    g_deferredLaunchPlan.kind = kind;
    if (kind != DeferredLaunchKind::TownTest) EndTownGameplayTest();
    if (kind != DeferredLaunchKind::ColossusTest &&
        kind != DeferredLaunchKind::ColossusEncounter) EndColossusTest();
    g_deferredLaunchPlan.worldSeed =
        (kind == DeferredLaunchKind::NewGame || kind == DeferredLaunchKind::ActionTest)
        ? FreshRuntimeSeed()
        : 0u;
    if (kind == DeferredLaunchKind::NewGame && g_directGameplaySession)
    {
        g_deferredLaunchPlan.worldSeed = kDirectGameplaySeed;
        g_townPerfEnabled = true;
        g_game.selectedOrigin = 0;
        g_game.selectedAspiration = 0;
        g_game.selectedSeaValue = 0;
        g_game.selectedAdventurePriority = 0;
        g_game.selectedKeepsake = 0;
    }
    if(kind==DeferredLaunchKind::NewGame)
        g_deferredLaunchPlan.worldSeed=PirateHarvest::RequestedNewWorldSeed(g_deferredLaunchPlan.worldSeed);
    if(kind==DeferredLaunchKind::NewGame)
        g_deferredLaunchPlan.worldSeed=PiratePerformanceSuite::QuietWorldSeed(g_deferredLaunchPlan.worldSeed);

    if (kind == DeferredLaunchKind::NewGame && PiratePrologue::Active()) g_deferredLaunchPlan.worldSeed=2109u;
    if (kind == DeferredLaunchKind::TownTest)
    {
        TownGraphicsSettings::Initialize();
        g_townGameplayTestPreviousPerf = g_townPerfEnabled;
        g_townGameplayTestActive = true; g_townPerfEnabled = true;
        TownGraphicsSettings::BeginTemporary();
        TownReflectionOrder::ResetTemporary();
        g_townGameplayTestHudDetails = false;
        TownStaticVertex::runtimeDesired = true;
        TownGwalkStaticVertex::runtimeDesired = true;
        TownShadowXYCull::runtimeDesired = true;
        TownSceneResolution::ResetRequestForNewTest();
        g_townGameplayTestClock = 12.f*3600.f;
        g_navalTestActive = false;
        g_deferredLaunchPlan.worldSeed = g_townFormalPerformanceValidation ? 0x47574B41u : 0x47574B40u;
        GenerateWorld(g_deferredLaunchPlan.worldSeed);
        if (g_townFormalPerformanceValidation) g_game.townQuality = 0; // First load proves High -> Performance readiness.
    }
    else if (kind == DeferredLaunchKind::ColossusTest ||
             kind == DeferredLaunchKind::ColossusEncounter)
    {
        if (kind == DeferredLaunchKind::ColossusEncounter)
            backend.PrepareColossusEncounterWorld();
        else
            backend.PrepareColossusTestWorld();
        g_deferredLaunchPlan.worldSeed = PirateColossusTest::WorldSeed;
    }
    else if (kind == DeferredLaunchKind::NavalTest)
    {
        backend.PrepareNavalTestWorld();
        g_deferredLaunchPlan.worldSeed = static_cast<uint32_t>(g_navalTestRunConfig.seed);
    }
    else if (kind == DeferredLaunchKind::NewGame)
    {
        // BuildWorldSceneAssets runs before StartNewGame. Prepare its world
        // with the exact seed the final launch will reuse, while retaining the
        // character-book choices across GenerateWorld's GameState reset.
        OriginalNewVoyageWorldHost83f game;
        PirateNewVoyageWorldOriginalCpu::PrepareWorld(game,g_deferredLaunchPlan.worldSeed);
    }
    g_deferredLaunchPlan = PirateLaunch::MakeResourcePlan(kind, g_deferredLaunchPlan.worldSeed);
    g_deferredLaunchStage = 0;
    g_startupLoading.active = true;
    SetAudioLoadingActive(true);
    if (backend.Window())
    {
        SetStartupLoadingStage(backend.Window(), 0.05f, L"Preparing gameplay...");
    }
}
}
