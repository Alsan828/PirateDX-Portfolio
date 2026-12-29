#pragma once
#include <windows.h>

// One project: default main build excludes the town entry. Build with
// /p:PirateIncludeTown=1 for the secondary version with town resources.
#ifndef PIRATEDX_WITH_TOWN
#define PIRATEDX_WITH_TOWN 0
#endif
inline constexpr bool kTownBuildEnabled=PIRATEDX_WITH_TOWN!=0;
inline const bool kShowTownTestMenuEntry = [] {
    if(!kTownBuildEnabled)return false;
    wchar_t value[4]{};
    const DWORD length=GetEnvironmentVariableW(L"PIRATEDX_OCEAN_ONLY_PACKAGE",value,4);
    return !(length==1&&value[0]==L'1');
}();
