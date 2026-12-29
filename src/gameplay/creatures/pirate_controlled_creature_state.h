#pragma once
#include "gameplay/creatures/colossus/pirate_colossus_test_state.h"
#include "gameplay/creatures/sky_ravager/pirate_sky_ravager_state.h"
#include "gameplay/creatures/colossus/pirate_colossus_health_state.h"

// Read-only ownership shared by weather, streaming and presentation. Each
// creature retains its own launch, simulation, rendering and cleanup state.
namespace PirateControlledCreature
{
// Scene isolation stays exclusive to the dedicated lab; naval forms retain
// ordinary ship-world ownership even while a creature controls the player.
inline bool Active() { return PirateColossusTest::active ||
    (PirateSkyRavager::active && !PirateColossusTest::navalForms); }
inline bool OwnsPlayer() { return PirateSkyRavager::OwnsPlayer() || PirateColossusTest::OwnsPlayer(); }
inline DirectX::XMFLOAT3 FocusPosition()
{
    return PirateSkyRavager::OwnsPlayer() ? PirateSkyRavager::focusPosition : PirateColossusTest::focusPosition;
}
inline DirectX::XMFLOAT3 ViewPosition()
{
    if (PirateSkyRavager::OwnsPlayer())
        return PirateSkyRavager::viewReady ? PirateSkyRavager::viewPosition : PirateSkyRavager::focusPosition;
    return PirateColossusTest::viewReady ? PirateColossusTest::viewPosition : PirateColossusTest::focusPosition;
}
}
