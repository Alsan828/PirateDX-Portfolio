#pragma once
#include <windows.h>
#include <initializer_list>

extern bool g_townGameplayTestActive;

namespace PirateTownContent
{
// Future production islands use this budget. The retained full town is a lab.
inline constexpr unsigned MaxBuildingsPerIsland = 10;
inline bool DiagnosticStartup()
{
    static const bool requested = [] {
        for (const auto* name : {L"PIRATEDX_TOWN_LAB", L"PIRATEDX_TOWN_WORLD_LIGHT_LAB",
                                 L"PIRATEDX_GOLDENWAKE_WALK_LAB"}) {
            wchar_t value[8]{};
            if (GetEnvironmentVariableW(name, value, 8) == 1 && value[0] == L'1') return true;
        }
        return false;
    }();
    return requested;
}
inline bool Enabled() { return g_townGameplayTestActive || DiagnosticStartup(); }
}
