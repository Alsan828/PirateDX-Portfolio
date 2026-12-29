#pragma once
#include "gameplay/progression/pirate_progression_contract.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

// Logical generated-world catalog. Main-thread owned, independent of render
// residency and save/reward state. Coordinates are targets, not proof that a
// character can walk there. Rebuild from current generation; never migrate IDs.
namespace PiratePlaces
{
using Id = PirateProgression::StableId;
using PlaceId = PirateProgression::PlaceId;
struct Position { float x=0, y=0, z=0; };
enum class Role { None, ExplorationA, FacilityB, StrongholdC };
struct Site { Id id=0; Position world{}; };
struct GeneratedIsland
{
    Id id=0;
    uint32_t proceduralSeed=0; // Deliberately separate from PlaceId.worldSeed.
    Role role=Role::None;
    Position anchor{}; // Island-level navigation target, not a landing point.
    std::vector<Site> sites;
};
enum class RegisterStatus { Registered, Invalid, DuplicateIsland, DuplicateRole };
enum class ResolveStatus
{ Resolved, InvalidId, WrongWorld, WrongGeneration, IslandUnavailable, SiteUnavailable };
struct Target
{
    PlaceId place{};
    Position world{};
    uint32_t proceduralSeed=0;
    Role role=Role::None;
    bool temporarySession=false;
    bool exactSite=false;
};
struct Resolution
{
    ResolveStatus status=ResolveStatus::IslandUnavailable;
    std::optional<Target> target; // Never expose guessed/zero coordinates on failure.
};
inline bool Finite(Position p)
{ return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z); }
inline bool ValidRole(Role role)
{ return role==Role::None||role==Role::ExplorationA||role==Role::FacilityB||role==Role::StrongholdC; }
class Registry
{
    uint32_t worldSeed_=0, generationVersion_=0;
    bool temporarySession_=false;
    std::vector<GeneratedIsland> islands_;
public:
    // Reset at world generation boundaries, never for visual streaming unload.
    void Reset(uint32_t worldSeed, uint32_t generationVersion, bool temporarySession)
    {
        islands_.clear();worldSeed_=worldSeed;generationVersion_=generationVersion;
        temporarySession_=temporarySession;
    }
    RegisterStatus Register(const GeneratedIsland& island)
    {
        if(!generationVersion_||!island.id||!Finite(island.anchor)||!ValidRole(island.role))
            return RegisterStatus::Invalid;
        for(size_t n=0;n<island.sites.size();++n)
        {
            const auto& site=island.sites[n];
            if(!site.id||!Finite(site.world)) return RegisterStatus::Invalid;
            for(size_t p=0;p<n;++p) if(island.sites[p].id==site.id) return RegisterStatus::Invalid;
        }
        for(const auto& existing:islands_)
        {
            if(existing.id==island.id) return RegisterStatus::DuplicateIsland;
            if(island.role!=Role::None && existing.role==island.role) return RegisterStatus::DuplicateRole;
        }
        islands_.push_back(island);
        return RegisterStatus::Registered;
    }
    Resolution Resolve(const PlaceId& place) const
    {
        if(!place.island||!place.generationVersion) return {ResolveStatus::InvalidId,{}};
        if(place.worldSeed!=worldSeed_) return {ResolveStatus::WrongWorld,{}};
        if(place.generationVersion!=generationVersion_) return {ResolveStatus::WrongGeneration,{}};
        for(const auto& island:islands_) if(island.id==place.island)
        {
            Position position=island.anchor;
            if(place.site)
            {
                const auto found=std::find_if(island.sites.begin(),island.sites.end(),
                    [&](const Site& site){return site.id==place.site;});
                if(found==island.sites.end()) return {ResolveStatus::SiteUnavailable,{}};
                position=found->world;
            }
            return {ResolveStatus::Resolved,Target{place,position,island.proceduralSeed,
                island.role,temporarySession_,place.site!=0}};
        }
        return {ResolveStatus::IslandUnavailable,{}};
    }
    Resolution ResolveRole(Role role, Id site=0) const
    {
        if(role==Role::None||!ValidRole(role)) return {ResolveStatus::InvalidId,{}};
        for(const auto& island:islands_) if(island.role==role)
            return Resolve({worldSeed_,generationVersion_,island.id,site});
        return {ResolveStatus::IslandUnavailable,{}};
    }
};
}
