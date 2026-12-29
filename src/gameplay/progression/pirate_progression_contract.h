#pragma once
#include <cstdint>

// Shared value contracts only. Providers own simulation; progression owns
// durable outcomes. A runtime vector index is never a persistent identity.
namespace PirateProgression
{
constexpr std::uint32_t kContractVersion = 1;
using StableId = std::uint64_t; // zero is invalid/unassigned

struct PlaceId
{
    std::uint32_t worldSeed = 0; // zero is a valid seed
    std::uint32_t generationVersion = 0;
    StableId island = 0;
    StableId site = 0; // zero denotes the island itself
};
inline bool operator==(const PlaceId& a, const PlaceId& b)
{
    return a.worldSeed == b.worldSeed && a.generationVersion == b.generationVersion &&
        a.island == b.island && a.site == b.site;
}

enum class EncounterOutcome : std::uint8_t { Victory, Retreated, PlayerShipSunk, Cancelled };
struct EncounterResolved
{
    StableId voyage = 0;
    StableId encounter = 0; // immutable within the voyage, not ship/actor index
    PlaceId place{};
    EncounterOutcome outcome = EncounterOutcome::Cancelled;
    bool temporarySession = false;
};
struct RewardKey
{
    StableId voyage = 0;
    StableId source = 0; // encounter ID or authored persistent objective ID
    std::uint32_t reward = 0; // producer-assigned entry; zero invalid
};

// Collect facts after this simulation step. Never resolve the player-death
// event immediately inside a damage callback: the ship can sink in that step.
enum class FailureAction : std::uint8_t { None, RecoverPlayerWithDrop, ShipSunkGameOver };
struct FailureFacts
{
    bool temporarySession = false;
    bool playing = false;
    bool shipSunk = false;
    bool playerDead = false;
};
inline FailureAction ChooseFailure(const FailureFacts& f)
{
    if (f.temporarySession || !f.playing) return FailureAction::None;
    if (f.shipSunk) return FailureAction::ShipSunkGameOver;
    return f.playerDead ? FailureAction::RecoverPlayerWithDrop : FailureAction::None;
}

// Naval provider fills these before save or departure checks. These are
// blockers, not a claim that progression has certified a safe frame.
struct NavalSafety
{
    bool engaged = false;
    bool threat = false;
    bool connected = false;
    bool recoveringCrew = false;
    bool settlingOutcome = false;
};
struct SaveSafety
{
    bool temporarySession = false;
    bool playing = false;
    bool playerAlive = false;
    bool shipAfloat = false;
    bool gameOver = false;
    bool landThreat = false;
    bool transition = false;
    bool unresolvedCasualties = false;
    bool interactionTransaction = false;
    NavalSafety naval{};
};
enum class SaveBlock : std::uint8_t
{
    None, TemporarySession, NotPlaying, Failed, Threat, Transition, Casualties, Transaction
};
inline SaveBlock CheckSave(const SaveSafety& s)
{
    if (s.temporarySession) return SaveBlock::TemporarySession;
    if (!s.playing) return SaveBlock::NotPlaying;
    if (s.gameOver || !s.playerAlive || !s.shipAfloat) return SaveBlock::Failed;
    if (s.landThreat || s.naval.engaged || s.naval.threat) return SaveBlock::Threat;
    if (s.transition || s.naval.connected) return SaveBlock::Transition;
    if (s.unresolvedCasualties || s.naval.recoveringCrew) return SaveBlock::Casualties;
    if (s.interactionTransaction || s.naval.settlingOutcome) return SaveBlock::Transaction;
    return SaveBlock::None;
}
}
