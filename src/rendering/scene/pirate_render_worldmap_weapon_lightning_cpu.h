#pragma once

// Actual bounded weapon/impact discharge output from the shared original CPU
// producer. This is not a blade commit, full late pass or local-light receipt.
#include "rendering/effects/pirate_render_weapon_lightning_mesh_cpu.h"
#include "pirate_render_scene_human_original_cpu.h"
#include <stdexcept>

namespace PirateRender
{
struct WorldWeaponLightningFrameCpu
{
    bool captured=false,playerFirstPerson=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0;
    std::uint64_t renderOwnerSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    WeaponLightningOriginalsCpu<WeaponLightningGeometryCpu> original;
};
inline std::uint64_t WorldWeaponLightningFrameSignatureCpu(const WorldWeaponLightningFrameCpu& frame)
{
    if(!frame.captured)return 0;
    const auto& original=frame.original;
    if(!frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        original.lightningEffectCount>original.effectSourceCount ||
        original.light.positionWritten!=original.weaponEligible ||
        original.light.pulse<0 || original.light.pulse>1 ||
        (!original.weaponEligible && (original.light.pulse!=0 || !original.weapon.vertices.empty())))
        throw std::runtime_error("Weapon lightning original frame identity or blade gate is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&add](float value){
        if(!std::isfinite(value))throw std::runtime_error("Weapon lightning original output is nonfinite.");
        add(value);
    };
    const auto point=[&scalar](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);
    add(frame.playerFirstPerson);add(original.weaponEligible);add(original.weaponFirstPerson);
    add(original.effectSourceCount);add(original.lightningEffectCount);point(original.cameraPosition);
    add(original.light.positionWritten);scalar(original.light.pulse);
    if(original.light.positionWritten)point(original.light.position);
    const auto geometry=[&](const WeaponLightningGeometryCpu& mesh,std::size_t capacity){
        if(mesh.vertices.size()%10 || mesh.vertices.size()/10>capacity ||
            mesh.indices.size()!=mesh.vertices.size()/10*24)
            throw std::runtime_error("Weapon lightning original lost its bounded feathered R16 topology.");
        add(mesh.vertices.size());add(mesh.indices.size());
        for(const auto& v:mesh.vertices) {
            point(v.position);scalar(v.color.x);scalar(v.color.y);scalar(v.color.z);scalar(v.color.w);
            if(v.flags.x!=8 || v.flags.y!=0 || v.uv.x!=0 || v.uv.y!=0)
                throw std::runtime_error("Weapon lightning original lost its clean-emission Shader branch.");
        }
        // The prefix must exactly match the original preallocated DX11 IB,
        // including all four feather columns of each ten-vertex segment.
        for(std::size_t ribbon=0;ribbon<mesh.vertices.size()/10;++ribbon) {
            for(std::size_t column=0;column<4;++column) {
                const auto base=ribbon*10+column;
                const std::array<std::size_t,6> expected{base,base+5,base+6,base,base+6,base+1};
                for(std::size_t i=0;i<6;++i) {
                    const auto index=mesh.indices[ribbon*24+column*6+i];
                    if(index!=expected[i])throw std::runtime_error("Weapon lightning original R16 prefix order changed.");
                    add(index);
                }
            }
        }
    };
    geometry(original.weapon,kWeaponArcRibbonCapacityCpu);
    geometry(original.impacts,kImpactArcRibbonCapacityCpu);
    const auto object=[&](const auto& full,const auto& mesh,bool firstPerson) {
        if(full.has_value()!=!mesh.vertices.empty())
            throw std::runtime_error("Weapon arc complete Object presence changed.");
        add(full.has_value());
        if(!full)return;
        if(!SameOriginalObjectMaterializationCpu41(*full,CaptureOriginalWeaponArcObjectCpu79r(firstPerson)))
            throw std::runtime_error("Weapon arc lost its complete actual fresh Object.");
        VisitOriginalObjectMaterializationCpu41(*full,add);
    };
    object(original.weaponObject79s,original.weapon,original.weaponFirstPerson);
    object(original.impactObject79s,original.impacts,false);
    return hash?hash:1;
}
} // namespace PirateRender
