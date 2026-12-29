#pragma once
#include <cstdint>
#include <directxmath.h>
#include "rendering/atmosphere/pirate_atmosphere_cut_state.h"
#include "pirate_colossus_damage.h"

// Explicit temporary lab; never part of serialized GameState or normal voyages.
namespace PirateColossusTest
{
// The automated suite can select an explicit seed before temporary-world
// preparation. Ordinary launches retain the authored default.
inline std::uint32_t WorldSeed = 0x434f4c31u;
inline constexpr float SeabedRadius = 2000.0f;
inline bool active = false; // Dedicated single-island colossus lab only.
inline bool navalForms = false; // Only the explicit naval test owns this session.
inline bool RuntimeEnabled() { return active || navalForms; }
inline bool inspectSeabed = false;
inline bool transformed = false; // The sea body exists, whether player or encounter AI.
inline bool encounterMode = false; // Launch preset only, never player ownership.
inline bool processingNpc = false;
inline bool encounterNpcActive = false;
inline DirectX::XMFLOAT3 encounterNpcPosition{};
inline float encounterNpcLength = 110.0f;
inline bool BodyActive() { return RuntimeEnabled() && transformed; }
// Published only from a committed form/camera frame; shared consumers must
// follow the controlled form rather than its parked reference vessel.
inline DirectX::XMFLOAT3 focusPosition{},viewPosition{};
inline bool viewReady=false;
inline bool OwnsPlayer() { return BodyActive() && !processingNpc; }
}

#include "gameplay/creatures/leviathan/pirate_leviathan_encounter_state.h"

void PrepareColossusTestWorld();
void PrepareColossusEncounterWorld();
void StartPreparedColossusTest();
void EndColossusTest();
void PrepareNavalColossusForms();
void EndNavalColossusForms();
void UpdateNavalColossusPlayer(float dt);
void AddColossusTestSceneObjects();
void CycleColossusTestCamera();
void ToggleColossusTestScale();
void ToggleColossusTestTransformation();
void UpdateColossusControlledWorld(float dt);
void AdvanceColossusResidualWater(float dt);
void AdvanceColossusTestUnits(float dt);
void ProcessColossusFormRequest(float dt);
void ResetColossusTestUnits();
void UpdateColossusCamera(float dt);
