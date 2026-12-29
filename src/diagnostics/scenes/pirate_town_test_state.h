#pragma once
#include <string>
#include "gameplay/world/pirate_town_content_policy.h"

// Ordinary launches restore the menu and origin/narrative flow. Only an
// explicit diagnostic launch bypasses them and enters a no-save session.
inline const bool g_directGameplayStartup = !TownEnvironmentFlag(L"PIRATEDX_STARTUP_MENU", true);
inline bool g_directGameplaySession = false;
inline const bool g_directDiagnosticViews = TownEnvironmentFlag(L"PIRATEDX_DIRECT_DIAGNOSTIC_VIEWS", false);
inline constexpr uint32_t kDirectGameplaySeed = 0x47574B41u;

// Temporary gameplay session, deliberately outside serialized GameState.
inline bool g_townGameplayTestActive = false;
namespace TownGraphicsSettings { inline void EndTemporary(); }
namespace TownReflectionOrder { inline void ResetTemporary(); }
inline bool g_townGameplayTestHudDetails = false;
inline bool g_townGameplayTestAutoWalk = false;
inline float g_townGameplayTestNightGain = 0.0f;
inline int g_townGameplayTestShadowQuality = -1;
inline bool g_townGameplayTestPreviousPerf = false;
inline float g_townGameplayTestClock = 12.f * 3600.f;
inline int g_townGameplayTestCheckpoint = -1; // Last successfully placed original GWALK point.
inline int g_townGameplayTestCheckpointCursor = -1; // Advances even when a point is rejected.
inline std::string g_townGameplayTestCheckpointResult = "entry";
void ReleaseTownRuntimeResourcesDx11();

inline void EndTownGameplayTest()
{
    if (!g_townGameplayTestActive) return;
    TownGraphicsSettings::EndTemporary();
    TownReflectionOrder::ResetTemporary();
    g_townGameplayTestActive = false;
    g_townGameplayTestHudDetails = false;
    g_townGameplayTestAutoWalk = false;
    g_townGameplayTestNightGain = 0.0f;
    g_townGameplayTestShadowQuality = -1;
    g_townGameplayTestCheckpoint = -1;
    g_townGameplayTestCheckpointCursor = -1;
    g_townGameplayTestCheckpointResult = "inactive";
    g_townPerfEnabled = g_townGameplayTestPreviousPerf;
    ReleaseTownRuntimeResourcesDx11();
}
