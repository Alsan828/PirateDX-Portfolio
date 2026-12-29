#pragma once

// The complete Projectile loop in WorldMap RebuildDynamicScene, not FootShot,
// throwable or discharge effects. Capture retains excluded source ordinals;
// only the original predicate produces an Object. No simulation is advanced.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PirateRender
{
enum class WorldProjectileMeshCpu : std::uint8_t
{ Firearm, NavalRound, NavalChain, NavalGrape, Count };
constexpr std::size_t kWorldProjectileMeshKindsCpu =
    static_cast<std::size_t>(WorldProjectileMeshCpu::Count);
constexpr std::size_t kWorldProjectileMeshBytesCpu = 1024u * 1024u;

struct WorldProjectileGeometryCpu
{
    WorldProjectileMeshCpu kind = WorldProjectileMeshCpu::Firearm;
    std::shared_ptr<const SceneHumanPartGeometryCpu> mesh;
};
inline auto& WorldProjectileGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const WorldProjectileGeometryCpu>,
        kWorldProjectileMeshKindsCpu> sources{};
    return sources;
}
template<class Mesh>
inline std::shared_ptr<const WorldProjectileGeometryCpu> CaptureWorldProjectileGeometryCpu(
    WorldProjectileMeshCpu kind, const PreparedRenderMeshCpu<Mesh>& prepared)
{
    if (kind >= WorldProjectileMeshCpu::Count)
        throw std::runtime_error("WorldMap Projectile geometry kind is invalid.");
    auto source = std::make_shared<WorldProjectileGeometryCpu>();
    source->kind = kind;
    source->mesh = CaptureSceneHumanPartGeometryCpu<kWorldProjectileMeshBytesCpu>(prepared);
    return source;
}

enum class WorldProjectileExclusionCpu : std::uint8_t
{ None, NegativeAge, CannonNotLaunched };
struct WorldProjectileInputCpu
{
    DirectX::XMFLOAT3 position{}, velocity{};
    float age = 0.0f;
    bool shipBattleShot = false, cannonLaunched = false;
    WorldProjectileMeshCpu kind = WorldProjectileMeshCpu::Firearm;
};
inline WorldProjectileExclusionCpu WorldProjectileExclusionForCpu(const WorldProjectileInputCpu& input)
{
    if (input.age < 0) return WorldProjectileExclusionCpu::NegativeAge;
    if (input.shipBattleShot && !input.cannonLaunched)
        return WorldProjectileExclusionCpu::CannonNotLaunched;
    return WorldProjectileExclusionCpu::None;
}
inline WorldFootActorNonOverrideCpu WorldProjectilePlacementCpu(const WorldProjectileInputCpu& input)
{
    WorldFootActorNonOverrideCpu shot;
    shot.position = input.position;
    const auto& v = input.velocity;
    shot.rotation = {-std::atan2(v.y,std::sqrt(v.x*v.x+v.z*v.z)),
        std::atan2(v.x,v.z),input.age*18.0f};
    if (input.shipBattleShot && input.kind == WorldProjectileMeshCpu::NavalGrape)
    {
        const float spread = 1.0f+std::min(input.age,0.6f)*1.8f;
        shot.scale = {spread,spread,1};
    }
    return shot;
}
template<class Projectile, class ResolveNavalKind>
inline WorldProjectileInputCpu WorldProjectileInputFromLiveCpu(
    const Projectile& projectile, ResolveNavalKind&& resolveNavalKind)
{
    WorldProjectileInputCpu input;
    input.position = projectile.position; input.velocity = projectile.velocity;
    input.age = projectile.age; input.shipBattleShot = projectile.shipBattleShot;
    input.cannonLaunched = projectile.cannonLaunched;
    input.kind = input.shipBattleShot ? resolveNavalKind(projectile.cannonAmmo)
        : WorldProjectileMeshCpu::Firearm;
    return input;
}
struct WorldProjectileOriginalCpu
{
    std::size_t sourceOrdinal = 0;
    WorldProjectileInputCpu input;
    WorldProjectileExclusionCpu exclusion = WorldProjectileExclusionCpu::None;
    std::optional<WorldFootActorNonOverrideCpu> placement;
    std::shared_ptr<const WorldProjectileGeometryCpu> geometry;
    std::optional<OriginalObjectMaterializationCpu41> originalObject79p;
};
struct WorldProjectileFrameCpu
{
    bool captured = false;
    std::uint32_t worldSeed = 0;
    float simulationTimeSeconds = 0.0f, gameClockSeconds = 0.0f;
    // One entry per visited live Projectile, including original exclusions.
    std::vector<WorldProjectileOriginalCpu> originals;
};
inline std::uint64_t WorldProjectileFrameSignatureCpu(const WorldProjectileFrameCpu& frame)
{
    if (!frame.captured) return 0;
    if (!frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) ||
        !std::isfinite(frame.gameClockSeconds))
        throw std::runtime_error("WorldMap Projectile frame identity is invalid.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) { SceneHumanHashBytesCpu(hash,&value,sizeof(value)); };
    const auto addFloat3 = [&add](const DirectX::XMFLOAT3& value) { add(value.x);add(value.y);add(value.z); };
    const auto same = [](const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b)
    { return a.x==b.x && a.y==b.y && a.z==b.z; };
    add(frame.worldSeed);add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);add(frame.originals.size());
    for (std::size_t ordinal=0;ordinal<frame.originals.size();++ordinal)
    {
        const auto& original=frame.originals[ordinal];const auto& input=original.input;
        if (original.sourceOrdinal!=ordinal || input.kind>=WorldProjectileMeshCpu::Count ||
            (input.shipBattleShot ? input.kind==WorldProjectileMeshCpu::Firearm
                : input.kind!=WorldProjectileMeshCpu::Firearm) ||
            original.exclusion!=WorldProjectileExclusionForCpu(input))
            throw std::runtime_error("WorldMap Projectile traversal order or original predicate changed.");
        add(ordinal);addFloat3(input.position);addFloat3(input.velocity);add(input.age);
        add(input.shipBattleShot);add(input.cannonLaunched);add(input.kind);add(original.exclusion);
        if (original.exclusion!=WorldProjectileExclusionCpu::None)
        {
            if (original.placement || original.geometry || original.originalObject79p)
                throw std::runtime_error("Excluded Projectile acquired an original Object.");
            continue;
        }
        const auto expected=WorldProjectilePlacementCpu(input);
        if (!original.placement || !original.geometry || original.geometry->kind!=input.kind ||
            !original.geometry->mesh || !original.geometry->mesh->contentHash ||
            !std::isfinite(input.age) || !same(original.placement->position,expected.position) ||
            !same(original.placement->rotation,expected.rotation) || !same(original.placement->scale,expected.scale))
            throw std::runtime_error("WorldMap Projectile selected original geometry or transform changed.");
        for (const auto& values:{expected.position,expected.rotation,expected.scale})
            for (float value:{values.x,values.y,values.z})
                if (!std::isfinite(value))
                    throw std::runtime_error("WorldMap Projectile original transform is nonfinite.");
        add(original.geometry->mesh->contentHash);
        addFloat3(expected.position);addFloat3(expected.rotation);addFloat3(expected.scale);
        if(!original.originalObject79p || !SameOriginalObjectMaterializationCpu41(*original.originalObject79p,
            CaptureWorldFootActorPlainObjectCpu79j(*original.placement)))
            throw std::runtime_error("Projectile lost its actual complete fresh Object.");
        VisitOriginalObjectMaterializationCpu41(*original.originalObject79p,add);
    }
    return hash ? hash : 1;
}
template<class Projectile, class ResolveNavalKind, class ResolveGeometry>
inline WorldProjectileFrameCpu CaptureWorldProjectileFrameCpu(
    const std::vector<Projectile>& projectiles, std::uint32_t worldSeed,
    float simulationTimeSeconds, float gameClockSeconds,
    ResolveNavalKind&& resolveNavalKind, ResolveGeometry&& resolveGeometry)
{
    WorldProjectileFrameCpu frame;
    frame.captured=true;frame.worldSeed=worldSeed;
    frame.simulationTimeSeconds=simulationTimeSeconds;frame.gameClockSeconds=gameClockSeconds;
    frame.originals.reserve(projectiles.size());
    for (std::size_t ordinal=0;ordinal<projectiles.size();++ordinal)
    {
        WorldProjectileOriginalCpu original;
        original.sourceOrdinal=ordinal;
        original.input=WorldProjectileInputFromLiveCpu(projectiles[ordinal],resolveNavalKind);
        original.exclusion=WorldProjectileExclusionForCpu(original.input);
        if (original.exclusion==WorldProjectileExclusionCpu::None)
        {
            original.placement=WorldProjectilePlacementCpu(original.input);
            original.geometry=resolveGeometry(original.input.kind);
            original.originalObject79p=CaptureWorldFootActorPlainObjectCpu79j(*original.placement);
        }
        frame.originals.push_back(std::move(original));
    }
    WorldProjectileFrameSignatureCpu(frame);
    return frame;
}
} // namespace PirateRender
