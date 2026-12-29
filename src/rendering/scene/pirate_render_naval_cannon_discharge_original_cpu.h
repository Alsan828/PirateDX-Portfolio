#pragma once

// The complete original AddNavalCannonDischargeObjects visit, not cannon
// simulation/recoil, water spray, other HitEffects or an additive draw pass.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PirateRender
{
constexpr std::size_t kNavalCannonDischargeGeometryBytesCpu = 256u * 1024u;
constexpr std::size_t kNavalCannonDischargeFrameBytesCpu = 4u * 1024u * 1024u;
struct NavalCannonDischargeGeometryCpu
{
    std::shared_ptr<const SceneHumanPartGeometryCpu> mesh;
};
inline auto& NavalCannonDischargeGeometryStorageCpu()
{
    static std::shared_ptr<const NavalCannonDischargeGeometryCpu> source;
    return source;
}
template<class Mesh>
inline auto CaptureNavalCannonDischargeGeometryCpu(const PreparedRenderMeshCpu<Mesh>& prepared)
{
    auto source = std::make_shared<NavalCannonDischargeGeometryCpu>();
    source->mesh = CaptureSceneHumanPartGeometryCpu<kNavalCannonDischargeGeometryBytesCpu>(prepared);
    return std::shared_ptr<const NavalCannonDischargeGeometryCpu>(std::move(source));
}
struct NavalCannonDischargeInputCpu
{
    int owner = -1;
    std::uint64_t gun = 0;
    float side = 1, started = 0, yaw = 0, pitch = 0;
    DirectX::XMFLOAT3 muzzle{}, direction{0,0,1};
};
template<class Discharge>
inline NavalCannonDischargeInputCpu NavalCannonDischargeInputFromLiveCpu(const Discharge& input)
{
    return {input.owner,input.gun,input.side,input.started,input.yaw,input.pitch,input.muzzle,input.direction};
}
enum class NavalCannonDischargeExclusionCpu : std::uint8_t { None, NegativeAge, Expired };
inline NavalCannonDischargeExclusionCpu NavalCannonDischargeExclusionForCpu(
    const NavalCannonDischargeInputCpu& input, float timeSeconds)
{
    const float age = timeSeconds-input.started;
    if (age < 0) return NavalCannonDischargeExclusionCpu::NegativeAge;
    if (age > 0.12f) return NavalCannonDischargeExclusionCpu::Expired;
    return NavalCannonDischargeExclusionCpu::None;
}
struct NavalCannonDischargePlacementCpu : WorldFootActorNonOverrideCpu
{
    float effectOpacity = 1;
    bool alphaBlended = false, additiveBlended = true, renderAfterWeather = false;
};
inline NavalCannonDischargePlacementCpu NavalCannonDischargePlacementForCpu(
    const NavalCannonDischargeInputCpu& input, float timeSeconds)
{
    const float age = timeSeconds-input.started;
    NavalCannonDischargePlacementCpu jet;
    jet.position = input.muzzle;
    const auto& d = input.direction;
    jet.rotation = {-std::atan2(d.y,std::sqrt(d.x*d.x+d.z*d.z)),std::atan2(d.x,d.z),0};
    const float t = std::clamp(age/0.12f,0.0f,1.0f);
    const float fade = 1.0f-t*t*(3.0f-2.0f*t);
    jet.scale = {0.7f+fade*0.5f,0.7f+fade*0.5f,0.6f+fade*0.6f};
    jet.effectOpacity = fade;
    return jet;
}
inline OriginalObjectMaterializationCpu41 CaptureNavalCannonDischargeObjectCpu79p(
    const NavalCannonDischargePlacementCpu& placement)
{
    // Literal AddNavalCannonDischargeObjects fresh Object assignments only.
    OriginalObjectScalarsCpu42 scalar;
    scalar.position=placement.position;scalar.rotation=placement.rotation;scalar.scale=placement.scale;
    scalar.effectOpacity=placement.effectOpacity;scalar.additiveBlended=placement.additiveBlended;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
struct NavalCannonDischargeOriginalCpu
{
    std::size_t sourceOrdinal = 0;
    NavalCannonDischargeInputCpu input;
    NavalCannonDischargeExclusionCpu exclusion = NavalCannonDischargeExclusionCpu::None;
    std::optional<NavalCannonDischargePlacementCpu> placement;
    std::optional<OriginalObjectMaterializationCpu41> originalObject79p;
};
struct NavalCannonDischargeFrameCpu
{
    bool captured = false;
    std::uint32_t worldSeed = 0;
    std::uint64_t characterSceneEpoch = 0, renderOwnerSerial = 0;
    float simulationTimeSeconds = 0, gameClockSeconds = 0;
    std::vector<NavalCannonDischargeOriginalCpu> originals;
    std::shared_ptr<const NavalCannonDischargeGeometryCpu> geometry;
};
inline std::uint64_t NavalCannonDischargeFrameSignatureCpu(const NavalCannonDischargeFrameCpu& frame)
{
    if (!frame.captured) return 0;
    if (!frame.worldSeed || !frame.renderOwnerSerial || !std::isfinite(frame.simulationTimeSeconds) ||
        !std::isfinite(frame.gameClockSeconds) ||
        frame.originals.size() > kNavalCannonDischargeFrameBytesCpu/sizeof(NavalCannonDischargeOriginalCpu))
        throw std::runtime_error("Naval discharge original frame identity or payload is invalid.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) { SceneHumanHashBytesCpu(hash,&value,sizeof(value)); };
    const auto add3 = [&add](const DirectX::XMFLOAT3& value) { add(value.x);add(value.y);add(value.z); };
    const auto finite3 = [](const DirectX::XMFLOAT3& value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);add(frame.originals.size());
    bool selected = false;
    for (std::size_t ordinal = 0; ordinal < frame.originals.size(); ++ordinal)
    {
        const auto& original = frame.originals[ordinal];
        const auto& input = original.input;
        if (original.sourceOrdinal != ordinal ||
            original.exclusion != NavalCannonDischargeExclusionForCpu(input,frame.simulationTimeSeconds) ||
            original.placement.has_value() != (original.exclusion == NavalCannonDischargeExclusionCpu::None) ||
            original.originalObject79p.has_value()!=original.placement.has_value())
            throw std::runtime_error("Naval discharge original visit or age predicate changed.");
        add(ordinal);add(original.exclusion);add(input.owner);add(input.gun);add(input.side);
        add(input.started);add(input.yaw);add(input.pitch);add3(input.muzzle);add3(input.direction);
        if (!original.placement) continue;
        selected = true;
        const auto& placement = *original.placement;
        const auto expected = NavalCannonDischargePlacementForCpu(input,frame.simulationTimeSeconds);
        if (!std::isfinite(input.started) || !finite3(placement.position) || !finite3(placement.rotation) ||
            !finite3(placement.scale) || !std::isfinite(placement.effectOpacity) || placement.worldOverride ||
            placement.effectOpacity != expected.effectOpacity || placement.alphaBlended ||
            !placement.additiveBlended || placement.renderAfterWeather)
            throw std::runtime_error("Naval discharge changed its original transform/fade/pass.");
        for (const auto& pair : {std::pair{placement.position,expected.position},
            std::pair{placement.rotation,expected.rotation},std::pair{placement.scale,expected.scale}})
            if (pair.first.x != pair.second.x || pair.first.y != pair.second.y || pair.first.z != pair.second.z)
                throw std::runtime_error("Naval discharge original placement changed.");
        add3(placement.position);add3(placement.rotation);add3(placement.scale);add(placement.effectOpacity);
        add(placement.alphaBlended);add(placement.additiveBlended);add(placement.renderAfterWeather);
        if(!SameOriginalObjectMaterializationCpu41(*original.originalObject79p,
            CaptureNavalCannonDischargeObjectCpu79p(placement)))
            throw std::runtime_error("Naval discharge lost its complete original Object.");
        VisitOriginalObjectMaterializationCpu41(*original.originalObject79p,add);
    }
    if (bool(frame.geometry) != selected || (selected &&
        (frame.geometry != NavalCannonDischargeGeometryStorageCpu() || !frame.geometry->mesh ||
            !frame.geometry->mesh->contentHash)))
        throw std::runtime_error("Naval discharge lost its actual prepared muzzle-flame producer.");
    add(selected);
    if (selected) add(frame.geometry->mesh->contentHash);
    return hash ? hash : 1;
}
} // namespace PirateRender
