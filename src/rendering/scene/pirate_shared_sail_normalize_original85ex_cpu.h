#pragma once
// Complete original CPU side effect; actual built-in count is a real call-site input.
namespace PirateSharedSailNormalizeOriginal85exCpu
{
inline void NormalizeSailRuntimeState(GameState& state,int builtInCount)
{
    for (int i = 0; i < static_cast<int>(state.builtInSailOpenAmounts.size()); ++i)
    {
        if (i >= builtInCount)
        {
            state.builtInSailOpenAmounts[static_cast<size_t>(i)] = 1.0f;
            state.builtInSailTargetOpenAmounts[static_cast<size_t>(i)] = 1.0f;
            continue;
        }
        state.builtInSailOpenAmounts[static_cast<size_t>(i)] = Clamp01(state.builtInSailOpenAmounts[static_cast<size_t>(i)]);
        state.builtInSailTargetOpenAmounts[static_cast<size_t>(i)] = Clamp01(state.builtInSailTargetOpenAmounts[static_cast<size_t>(i)]);
    }
    for (ShipStation& station : state.shipStations)
    {
        station.sailOpenAmount = Clamp01(station.sailOpenAmount);
        station.targetSailOpenAmount = Clamp01(station.targetSailOpenAmount);
        if (station.kind != ShipStationKind::Sail)
        {
            station.sailOpenAmount = 1.0f;
            station.targetSailOpenAmount = 1.0f;
        }
    }
}
}
