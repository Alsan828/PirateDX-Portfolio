#pragma once
#include <type_traits>
// The full original pre-resource NEW world transaction. Both backends use the
// same real state and GenerateWorld; this is not StartNewGame or GPU readiness.
namespace PirateNewVoyageWorldOriginalCpu
{
template<class Host> void PrepareWorld(Host& game,unsigned worldSeed)
{
    wchar_t captainName[std::extent_v<std::remove_reference_t<decltype(game.State().captainName)>>]{};
    wcsncpy_s(captainName, game.State().captainName, _TRUNCATE);
    const typename Host::Appearance appearance = game.State().appearance;
    const typename Host::Flow flow = game.State().flow;
    const int origin = game.State().selectedOrigin;
    const int aspiration = game.State().selectedAspiration;
    const int seaValue = game.State().selectedSeaValue;
    const int adventurePriority = game.State().selectedAdventurePriority;
    const int keepsake = game.State().selectedKeepsake;
    game.GenerateWorld(worldSeed);
    wcsncpy_s(game.State().captainName, captainName, _TRUNCATE);
    game.State().appearance = appearance;
    game.State().flow = flow;
    game.State().selectedOrigin = origin;
    game.State().selectedAspiration = aspiration;
    game.State().selectedSeaValue = seaValue;
    game.State().selectedAdventurePriority = adventurePriority;
    game.State().selectedKeepsake = keepsake;
}
}
