#pragma once

// Actual ordered ribbon state and original fire echo, not a blade commit,
// lightning discharge list, complete dynamic roster or late GPU pass.
#include "rendering/effects/pirate_render_weapon_trail_mesh_cpu.h"
#include "pirate_render_scene_human_original_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <cmath>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace PirateRender
{
enum class WorldWeaponTrailOriginCpu : std::uint8_t
{ Captain, FootUnit, FootShot, Projectile, Detached, Count };
inline OriginalObjectMaterializationCpu41 CaptureOriginalWeaponTrailObjectCpu79u(bool firstPerson, bool cannonSmoke = false)
{
    // Actual fresh ribbon object; cannon smoke alone selects absorbing blending.
    // Width/age/intensity/echo colors remain solely in the vertices.
    OriginalObjectScalarsCpu42 object;
    object.alphaBlended=true;object.additiveBlended=!cannonSmoke;object.renderAfterWeather=true;
    object.cannonSmokeTrail=cannonSmoke;
    object.excludeFromWaterReflection=true;object.firstPersonViewmodel=firstPerson;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(object,false,false);
}
struct WorldWeaponTrailOriginalCpu
{
    WorldWeaponTrailOriginCpu origin = WorldWeaponTrailOriginCpu::Captain;
    std::size_t sourceOrdinal = 0, renderSlotOrdinal = 0;
    bool firstPersonViewmodel = false, fireEcho = false;
    WeaponTrail trail;
    OriginalObjectMaterializationCpu41 originalObject79u;
};
struct WorldWeaponTrailFrameCpu
{
    bool captured = false, playerFirstPerson = false;
    std::uint32_t worldSeed = 0;
    std::uint64_t characterSceneEpoch = 0;
    // Zero for read-only snapshots; stamped after the actual render owner's
    // captain commit. Not a complete NPC/FP trail or late-pass certificate.
    std::uint64_t renderOwnerSerial = 0;
    float simulationTimeSeconds = 0, gameClockSeconds = 0;
    // Full original traversal counts, including <2 samples and cap exclusions.
    std::array<std::size_t,static_cast<std::size_t>(WorldWeaponTrailOriginCpu::Count)> sourceCounts{};
    std::vector<WorldWeaponTrailOriginalCpu> originals;
};
inline void ValidateWeaponTrailRingCpu(const WeaponTrail& trail)
{
    if (trail.kind<WeaponTrailKind::Blade || trail.kind>WeaponTrailKind::CannonSmoke ||
        trail.element>WeaponTrailElement::Lightning || trail.sampleHead<0 ||
        trail.sampleHead>=kMaxWeaponTrailPoints || trail.sampleCount<0 || trail.sampleCount>kMaxWeaponTrailPoints)
        throw std::runtime_error("Weapon trail original ring or enum is invalid.");
}
inline std::uint64_t WorldWeaponTrailFrameSignatureCpu(const WorldWeaponTrailFrameCpu& frame)
{
    if (!frame.captured) return 0;
    if (!frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        frame.sourceCounts[0]!=1 || frame.originals.size()>kWeaponTrailRenderMeshCount)
        throw std::runtime_error("Weapon trail original frame identity or slot limit is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&add](float value){
        if (!std::isfinite(value)) throw std::runtime_error("Weapon trail original render input is nonfinite.");
        add(value);
    };
    const auto point=[&scalar](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);
    add(frame.playerFirstPerson);
    for (auto count:frame.sourceCounts) add(count);
    add(frame.originals.size());
    for (std::size_t i=0;i<frame.originals.size();++i) {
        const auto& original=frame.originals[i];
        const auto origin=static_cast<std::size_t>(original.origin);
        if (original.origin>=WorldWeaponTrailOriginCpu::Count || original.sourceOrdinal>=frame.sourceCounts[origin] ||
            original.renderSlotOrdinal!=i ||
            original.firstPersonViewmodel!=(original.origin==WorldWeaponTrailOriginCpu::Captain && frame.playerFirstPerson))
            throw std::runtime_error("Weapon trail original lost its actual owner/order/viewmodel flag.");
        if (i) {
            const auto& previous=frame.originals[i-1];
            const auto previousKey=std::make_tuple(previous.origin,previous.sourceOrdinal,previous.fireEcho);
            const auto currentKey=std::make_tuple(original.origin,original.sourceOrdinal,original.fireEcho);
            if (!(previousKey<currentKey)) throw std::runtime_error("Weapon trail original source order changed.");
        }
        if (original.fireEcho) {
            if (!i || original.trail.element!=WeaponTrailElement::Fire ||
                frame.originals[i-1].fireEcho || frame.originals[i-1].trail.element!=WeaponTrailElement::Fire ||
                original.origin!=frame.originals[i-1].origin || original.sourceOrdinal!=frame.originals[i-1].sourceOrdinal)
                throw std::runtime_error("Weapon trail echo lost its original fire ribbon.");
        } else if (i && !frame.originals[i-1].fireEcho && frame.originals[i-1].trail.element==WeaponTrailElement::Fire)
            throw std::runtime_error("Weapon trail original omitted its in-budget fire echo.");
        const auto& trail=original.trail;
        ValidateWeaponTrailRingCpu(trail);
        if (trail.sampleCount<2) throw std::runtime_error("Weapon trail original emitted fewer than two samples.");
        add(original.origin);add(original.sourceOrdinal);add(original.renderSlotOrdinal);
        add(original.firstPersonViewmodel);add(original.fireEcho);
        if(!SameOriginalObjectMaterializationCpu41(original.originalObject79u,
            CaptureOriginalWeaponTrailObjectCpu79u(original.firstPersonViewmodel,original.trail.kind==WeaponTrailKind::CannonSmoke)))
            throw std::runtime_error("Weapon trail lost its complete actual fresh Object.");
        VisitOriginalObjectMaterializationCpu41(original.originalObject79u,add);
        // Hash only inputs actually consumed by BuildWeaponTrailMesh. Unused
        // ring slots and prior transform/aging fields are not render geometry.
        add(trail.kind);add(trail.element);add(trail.emissionSerial);add(trail.sampleHead);add(trail.sampleCount);
        scalar(trail.width);scalar(trail.intensity);point(trail.rootColor);point(trail.tipColor);
        for (int sample=0;sample<trail.sampleCount;++sample) {
            const auto& value=WeaponTrailSampleAt(trail,sample);
            point(value.rootPosition);point(value.tipPosition);scalar(value.age);scalar(value.life);
        }
    }
    if (!frame.originals.empty() && frame.originals.size()<kWeaponTrailRenderMeshCount &&
        !frame.originals.back().fireEcho && frame.originals.back().trail.element==WeaponTrailElement::Fire)
        throw std::runtime_error("Weapon trail original omitted its final in-budget fire echo.");
    return hash ? hash : 1;
}
} // namespace PirateRender
