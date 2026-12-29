#pragma once

// Live FootActors selection/placement, not posed geometry or a draw receipt.
// Combat sockets, trails, soft-lock/grapple Objects and fallback limbs still
// belong to their original producers. This cannot open full dynamic/CSM gates.
#include <DirectXMath.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
enum class WorldMapFootActorLegacyShapeCpu : std::uint8_t
{ PrimitiveHostile, Troll, Crab, Seabird };
enum class WorldMapFootActorGroupCpu : std::uint8_t { IslandInteraction, NavalDeck };

struct WorldMapFootActorSelectionCpu
{
    std::size_t sourceOrdinal = 0;
    int team = 0, kind = 0, tier = 0, crewIndex = -1;
    bool alive = false, cubeRigCandidate = false;
    bool hasMelee = false, hasRanged = false;
    int meleeItemIndex = -1, rangedItemIndex = -1;
    WorldMapFootActorLegacyShapeCpu legacyShape =
        WorldMapFootActorLegacyShapeCpu::PrimitiveHostile;
    DirectX::XMFLOAT3 position{}, rotation{}, scale{};
    // Rig producers take live yaw, not the primitive's render-feedback yaw.
    float rigYaw = 0.0f, uneditedScale = 0.0f;
    // Actual deck prefix inputs, before posture/root lift. Not island aliases.
    DirectX::XMFLOAT3 sourcePosition{};
    bool navalWindMage = false, navalWindCasting = false;
    int health = 0;
};

struct WorldMapFootActorSelectionFrameCpu
{
    bool captured = false, interactionGate = false;
    WorldMapFootActorGroupCpu group = WorldMapFootActorGroupCpu::IslandInteraction;
    bool navalRuntime = false;
    float shipYaw = 0.0f, gameplayCameraYaw = 0.0f;
    DirectX::XMFLOAT4X4 shipWorld{};
    std::uint32_t worldSeed = 0;
    float simulationTimeSeconds = 0.0f, gameClockSeconds = 0.0f;
    std::size_t visitedActorCount = 0;
    std::vector<std::size_t> excludedDeadOrdinals;
    std::vector<std::size_t> excludedOffDeckOrdinals;
    // One selection per surviving original FootUnit, in vector order. One
    // selection can later emit many Objects; it is not an Object count.
    std::vector<WorldMapFootActorSelectionCpu> actors;
};

inline std::uint64_t WorldMapFootActorSelectionSignatureCpu(
    const WorldMapFootActorSelectionFrameCpu& frame)
{
    if (!frame.captured) return 0;
    const bool deck = frame.group == WorldMapFootActorGroupCpu::NavalDeck;
    if (frame.group > WorldMapFootActorGroupCpu::NavalDeck ||
        !frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) ||
        !std::isfinite(frame.gameClockSeconds) || !std::isfinite(frame.gameplayCameraYaw))
        throw std::runtime_error("WorldMap FootActors selection identity is invalid.");
    if (!frame.interactionGate && (frame.visitedActorCount ||
        !frame.excludedDeadOrdinals.empty() || !frame.excludedOffDeckOrdinals.empty() || !frame.actors.empty()))
        throw std::runtime_error("WorldMap FootActors selection escaped its interaction gate.");
    for (std::size_t i = 0; i < frame.excludedDeadOrdinals.size(); ++i)
        if (frame.excludedDeadOrdinals[i] >= frame.visitedActorCount ||
            (i && frame.excludedDeadOrdinals[i] <= frame.excludedDeadOrdinals[i - 1]))
            throw std::runtime_error("WorldMap FootActors dead exclusions are invalid.");
    for (std::size_t i = 0; i < frame.excludedOffDeckOrdinals.size(); ++i)
        if (!deck || !frame.navalRuntime || frame.excludedOffDeckOrdinals[i] >= frame.visitedActorCount ||
            (i && frame.excludedOffDeckOrdinals[i] <= frame.excludedOffDeckOrdinals[i - 1]))
            throw std::runtime_error("WorldMap deck actor exclusions are invalid.");
    if ((!deck && frame.navalRuntime) || (deck && (!std::isfinite(frame.shipYaw) || !std::isfinite(frame.gameplayCameraYaw))))
        throw std::runtime_error("WorldMap actor group lost its original coordinate route.");
    const auto finite3 = [](const DirectX::XMFLOAT3& value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    };
    std::size_t selected = 0, excluded = 0, offDeck = 0;
    for (std::size_t ordinal = 0; ordinal < frame.visitedActorCount; ++ordinal)
    {
        if (excluded < frame.excludedDeadOrdinals.size() &&
            frame.excludedDeadOrdinals[excluded] == ordinal)
        {
            if (offDeck < frame.excludedOffDeckOrdinals.size() && frame.excludedOffDeckOrdinals[offDeck] == ordinal)
                throw std::runtime_error("WorldMap deck exclusion reasons overlap.");
            ++excluded; continue;
        }
        if (offDeck < frame.excludedOffDeckOrdinals.size() && frame.excludedOffDeckOrdinals[offDeck] == ordinal)
        { ++offDeck; continue; }
        if (selected >= frame.actors.size())
            throw std::runtime_error("WorldMap FootActors selection omits a live source.");
        const auto& actor = frame.actors[selected++];
        if (actor.sourceOrdinal != ordinal || (!deck && !actor.alive && !actor.cubeRigCandidate) ||
            actor.legacyShape > WorldMapFootActorLegacyShapeCpu::Seabird ||
            !finite3(actor.position) || !finite3(actor.rotation) || !finite3(actor.scale) ||
            !std::isfinite(actor.rigYaw) || !std::isfinite(actor.uneditedScale) ||
            actor.scale.x <= 0 || actor.scale.y <= 0 || actor.scale.z <= 0 ||
            actor.uneditedScale <= 0 || (deck && (!finite3(actor.sourcePosition) ||
                actor.legacyShape == WorldMapFootActorLegacyShapeCpu::Crab ||
                actor.legacyShape == WorldMapFootActorLegacyShapeCpu::Seabird)))
            throw std::runtime_error("WorldMap FootActors selection order or transform is invalid.");
    }
    if (selected != frame.actors.size())
        throw std::runtime_error("WorldMap FootActors selection contains extra sources.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) {
        const auto* bytes = reinterpret_cast<const unsigned char*>(&value);
        for (std::size_t i = 0; i < sizeof(value); ++i)
        { hash ^= bytes[i]; hash *= 1099511628211ull; }
    };
    const auto add3 = [&add](const DirectX::XMFLOAT3& value) {
        add(value.x); add(value.y); add(value.z);
    };
    add(frame.worldSeed); add(frame.interactionGate); add(frame.group); add(frame.navalRuntime); add(frame.gameplayCameraYaw);
    if (deck) {
        add(frame.shipYaw);
        for (const auto& row : frame.shipWorld.m) for (float value : row) {
            if (!std::isfinite(value)) throw std::runtime_error("WorldMap deck ship transform is invalid.");
            add(value);
        }
    }
    add(frame.simulationTimeSeconds); add(frame.gameClockSeconds);
    add(frame.visitedActorCount); add(frame.excludedDeadOrdinals.size());
    for (const auto ordinal : frame.excludedDeadOrdinals) add(ordinal);
    add(frame.excludedOffDeckOrdinals.size());
    for (const auto ordinal : frame.excludedOffDeckOrdinals) add(ordinal);
    for (const auto& actor : frame.actors)
    {
        add(actor.sourceOrdinal); add(actor.team); add(actor.kind); add(actor.tier); add(actor.crewIndex);
        add(actor.alive); add(actor.cubeRigCandidate); add(actor.hasMelee); add(actor.hasRanged);
        add(actor.meleeItemIndex); add(actor.rangedItemIndex); add(actor.legacyShape);
        add3(actor.position); add3(actor.rotation); add3(actor.scale);
        add(actor.rigYaw); add(actor.uneditedScale);
        if (deck) { add3(actor.sourcePosition); add(actor.navalWindMage); add(actor.navalWindCasting); add(actor.health); }
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
