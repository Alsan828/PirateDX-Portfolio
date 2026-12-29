#pragma once
// Game TU only: complete original Finish/Leave bodies, in original order.
// Backend substitutes only the original world/collision/window call sites.
// This recipe is not an entry, final Naval source, retirement or Frame proof.
namespace PirateNavalTestExitOriginal85ecCpu
{
template<class Backend>
void FinishNavalTest(Backend& backend, const wchar_t* message)
{
    if (!g_navalTestActive || g_navalTestFinished) return;
    ExitPlayerCannon(false);
    CloseNavalCommandWheel(false, false);
    g_navalTestFinished = true;
    g_game.pauseMenuOpen = true;
    g_game.pauseMenuTab = 0;
    ResetGameKeys();
    backend.CapturePointer(false);
    LogMessage(message);
}

template<class Backend>
void LeaveNavalTest(Backend& backend, bool returnToSetup)
{
    ExitPlayerCannon(false);
    CloseNavalCommandWheel(false, false);
    const auto revision = g_game.weatherRevision;
    const uint32_t seed = static_cast<uint32_t>(g_navalTestRunConfig.seed);
    g_navalTestActive = false;
    g_windLabEnabled = false;
    g_navalTestFinished = false;
    backend.GenerateWorld(seed);
    g_navalCrewTasks = {};
    g_navalGuardShips = {};
    g_navalGuardPoints = {};
    g_navalDeckNodes.clear();
    g_navalRepairStatus = NavalRepairStatus::Idle;
    g_navalRepairDispatchTimer = 0.0f;
    g_navalHelmDispatchTimer = 0.0f;
    ResetNavalDirector();
    g_game.weatherRevision = revision + 1;
    InvalidateOriginalFftOcean();
    g_loadedWorldIslandInteractions = -1;
    g_fireVolumes.clear();
    g_dynamicObjects.clear(); g_playerShadowObjects.clear();
    ShipAudio::Silence();
    for (int i = 0; i < static_cast<int>(g_audio.explosionSfxChannels.size()); ++i) CloseExplosionSfxChannel(i);
    g_game.flow = returnToSetup ? GameFlow::NavalTestSetup : GameFlow::MainMenu;
    backend.RebuildShipDeckColliders();
    ResetGameKeys();
    backend.CapturePointer(false);
}
}
