#pragma once

// Complete captain/grid/active-slot VISITS in the WorldShips phase, not a
// geometry/Object count. Authored-pirate attachment originals are included;
// simple hull/flag/contact and original bow water CPU sources are included;
// post-water GPU, connection and deck-unit consumption are still separate.
// This source cannot certify full dynamic/CSM residency.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_enemy_ship_attachment_cpu.h"
#include "pirate_render_world_ship_simple_original_cpu.h"
#include "pirate_render_world_ship_bow_water_cpu.h"
#include "gameplay/ships/pirate_ship_kind.h"
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
enum class WorldShipScopeCpu : std::uint8_t { Captain, PirateGrid, BattleSlot };
enum class WorldShipExclusionCpu : std::uint8_t
{ None, Defeated, ActiveGridDuplicate, UnknownSteeringGrid, InactiveSlot, Submerged };
enum class WorldShipModelCpu : std::uint8_t
{ None, AuthoredPirate, Merchant, LegacyCaptain, LegacyDistant };
struct WorldShipEnemyInputCpu
{
    ShipHullKind hullKind=ShipHullKind::Adventurer;
    DirectX::XMFLOAT3 worldPosition{}, velocity{}, worldVelocity{};
    float yaw=0, bobSeed=0, sinkingTimer=0;
    int faction=0, role=0, side=0, hull=0, tier=0, cannons=0;
    bool pirate=false, merchant=false, support=false;
};
struct WorldShipAuthoredPoseCpu
{
    ShipHullKind hullKind=ShipHullKind::Adventurer;
    DirectX::XMFLOAT3 position{}, rotation{};
    float assetScale=0;
    DirectX::XMFLOAT4X4 ownerWorld{}, hullWorld{}, sailWorld{};
};
inline WorldShipAuthoredPoseCpu ResolveWorldShipAuthoredPoseCpu(
    const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& rotation,
    float assetScale,float simulationTimeSeconds,float bobSeed,
    ShipHullKind hullKind=ShipHullKind::Adventurer)
{
    using namespace DirectX;
    (void)simulationTimeSeconds;(void)bobSeed; // Local rig animation owns its explicit shared clock.
    WorldShipAuthoredPoseCpu pose;
    pose.position=position;pose.rotation=rotation;pose.assetScale=assetScale;
    pose.hullKind=hullKind;
    const auto world=XMMatrixRotationRollPitchYaw(rotation.x,rotation.y,rotation.z)*
        XMMatrixTranslation(position.x,position.y,position.z);
    const auto hullWorld=XMMatrixScaling(assetScale,assetScale,assetScale)*world;
    const float fill=0.82f;
    const auto sailWorld=hullKind==ShipHullKind::Warship ? hullWorld :
        XMMatrixTranslation(0,-9.17f,-0.40f)*XMMatrixScaling(1,1,fill)*
            XMMatrixTranslation(0,9.17f,0.40f)*hullWorld;
    XMStoreFloat4x4(&pose.ownerWorld,world);XMStoreFloat4x4(&pose.hullWorld,hullWorld);
    XMStoreFloat4x4(&pose.sailWorld,sailWorld);
    return pose;
}
struct WorldShipSelectionVisitCpu
{
    WorldShipScopeCpu scope=WorldShipScopeCpu::Captain;
    std::size_t sourceOrdinal=0;
    bool defeated=false, gridKnownObserved=false, gridKnown=false, activeSlot=false;
    WorldShipExclusionCpu exclusion=WorldShipExclusionCpu::None;
    WorldShipModelCpu model=WorldShipModelCpu::None;
    std::optional<WorldShipEnemyInputCpu> enemy;
    std::optional<WorldShipAuthoredPoseCpu> authored;
    std::optional<EnemyShipAttachmentSourceCpu> attachments;
    std::optional<WorldFootActorNonOverrideCpu> simple;
    std::optional<WorldFootActorNonOverrideCpu> contact;
    std::vector<WorldShipSimpleOriginalCpu> simpleOriginals;
    // An original CALL witness, never a claim that FX objects were emitted.
    bool waterFxCallRequested=false;
    std::optional<WorldShipBowWaterSourceCpu> bowWater;
};
struct WorldShipSelectionFrameCpu
{
    bool captured=false, shipSteering=false, battleActive=false, sprayEnabled=false;
    std::uint32_t worldSeed=0;
    float simulationTimeSeconds=0, rebuildTimeSeconds=0, gameClockSeconds=0;
    // DX11 rebuild precedes publication of the current main eye. Native
    // captures this history only from an actual Render owner, not read polls.
    DirectX::XMFLOAT3 rebuildRenderEye{};
    int activePirateGridIndex=-1;
    std::size_t captainCount=0, pirateGridCount=0, battleSlotCount=0;
    std::uint64_t renderOwnerSerial=0; // DX11 local emission may leave zero.
    std::vector<WorldShipSelectionVisitCpu> visits;
};
inline WorldShipExclusionCpu WorldShipOriginalExclusionCpu(
    const WorldShipSelectionFrameCpu& frame,const WorldShipSelectionVisitCpu& visit)
{
    using Scope=WorldShipScopeCpu;using Excluded=WorldShipExclusionCpu;
    if(visit.scope==Scope::BattleSlot) {
        if(!visit.activeSlot)return Excluded::InactiveSlot;
        if(!visit.enemy)throw std::runtime_error("Active WorldShip slot has no original input.");
        return visit.enemy->sinkingTimer>=12.0f ? Excluded::Submerged : Excluded::None;
    }
    if(visit.defeated)return Excluded::Defeated;
    if(visit.scope==Scope::PirateGrid && frame.battleActive &&
        frame.activePirateGridIndex==static_cast<int>(visit.sourceOrdinal))return Excluded::ActiveGridDuplicate;
    if(frame.shipSteering && !visit.gridKnown)return Excluded::UnknownSteeringGrid;
    return Excluded::None;
}
inline std::uint64_t WorldShipSelectionFrameSignatureCpu(const WorldShipSelectionFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) ||
        !std::isfinite(frame.rebuildTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        frame.pirateGridCount>static_cast<std::size_t>((std::numeric_limits<int>::max)()))
        throw std::runtime_error("WorldShip selection frame identity is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto add3=[&add](const DirectX::XMFLOAT3& value){add(value.x);add(value.y);add(value.z);};
    const auto finite3=[](const DirectX::XMFLOAT3& value){return std::isfinite(value.x)&&
        std::isfinite(value.y)&&std::isfinite(value.z);};
    const auto matrix=[&add](const DirectX::XMFLOAT4X4& value){
        std::array<float,16> fields{};static_assert(sizeof(value)==sizeof(fields));
        std::memcpy(fields.data(),&value,sizeof(value));
        for(float field:fields) {if(!std::isfinite(field))
            throw std::runtime_error("WorldShip original matrix is nonfinite.");add(field);}
    };
    const auto placement=[&](const WorldFootActorNonOverrideCpu& value){
        if(!finite3(value.position)||!finite3(value.rotation)||!finite3(value.scale))
            throw std::runtime_error("WorldShip original placement is nonfinite.");
        add3(value.position);add3(value.rotation);add3(value.scale);
    };
    if(!finite3(frame.rebuildRenderEye))throw std::runtime_error("WorldShip rebuild eye is invalid.");
    add(frame.worldSeed);add(frame.shipSteering);add(frame.battleActive);add(frame.activePirateGridIndex);add(frame.sprayEnabled);
    add(frame.simulationTimeSeconds);add(frame.rebuildTimeSeconds);add(frame.gameClockSeconds);
    add3(frame.rebuildRenderEye);add(frame.renderOwnerSerial);
    add(frame.captainCount);add(frame.pirateGridCount);add(frame.battleSlotCount);
    std::size_t cursor=0;
    const auto group=[&](WorldShipScopeCpu scope,std::size_t count){
        for(std::size_t ordinal=0;ordinal<count;++ordinal) {
            if(cursor>=frame.visits.size())throw std::runtime_error("WorldShip selection omits a visited source.");
            const auto& visit=frame.visits[cursor++];
            const bool gridDuplicate=scope==WorldShipScopeCpu::PirateGrid && frame.battleActive &&
                frame.activePirateGridIndex==static_cast<int>(ordinal);
            const bool gridQuery=scope==WorldShipScopeCpu::Captain ||
                (scope==WorldShipScopeCpu::PirateGrid && !visit.defeated && !gridDuplicate && frame.shipSteering);
            if(visit.scope!=scope || visit.sourceOrdinal!=ordinal || visit.gridKnownObserved!=gridQuery ||
                (!visit.gridKnownObserved && visit.gridKnown) ||
                visit.exclusion!=WorldShipOriginalExclusionCpu(frame,visit) ||
                (scope!=WorldShipScopeCpu::BattleSlot && visit.activeSlot) ||
                visit.model>WorldShipModelCpu::LegacyDistant)
                throw std::runtime_error("WorldShip original visit order or gate changed.");
            const bool inputExpected=scope==WorldShipScopeCpu::BattleSlot ? visit.activeSlot :
                visit.exclusion==WorldShipExclusionCpu::None;
            if(bool(visit.enemy)!=inputExpected ||
                ((visit.model!=WorldShipModelCpu::None)!=inputExpected))
                throw std::runtime_error("WorldShip selected input does not match its original visit.");
            const bool draw=visit.exclusion==WorldShipExclusionCpu::None;
            const bool authored=visit.model==WorldShipModelCpu::AuthoredPirate;
            const bool waterCall=scope==WorldShipScopeCpu::BattleSlot && visit.activeSlot &&
                (authored || draw);
            if(bool(visit.authored)!=(draw&&authored) || bool(visit.attachments)!=(draw&&authored) ||
                bool(visit.simple)!=(draw&&!authored) ||
                visit.waterFxCallRequested!=waterCall || bool(visit.bowWater)!=waterCall || (!draw && visit.contact))
                throw std::runtime_error("WorldShip pose or water-FX call escaped the original gate.");
            add(scope);add(ordinal);add(visit.defeated);add(visit.gridKnownObserved);add(visit.gridKnown);
            add(visit.activeSlot);add(visit.exclusion);add(visit.model);add(visit.waterFxCallRequested);
            if(visit.enemy) {
                const auto& enemy=*visit.enemy;
                if((authored!=enemy.pirate) ||
                    (visit.model==WorldShipModelCpu::Merchant)!=(!enemy.pirate&&enemy.merchant))
                    throw std::runtime_error("WorldShip faction no longer selects its original model.");
                add3(enemy.worldPosition);add3(enemy.velocity);add3(enemy.worldVelocity);add(enemy.yaw);add(enemy.bobSeed);add(enemy.sinkingTimer);
                add(enemy.hullKind);add(enemy.faction);add(enemy.role);add(enemy.side);add(enemy.hull);add(enemy.tier);add(enemy.cannons);
                add(enemy.pirate);add(enemy.merchant);add(enemy.support);
                if(draw) {
                    if(!finite3(enemy.worldPosition)||!std::isfinite(enemy.yaw)||!std::isfinite(enemy.bobSeed))
                        throw std::runtime_error("WorldShip selected input is nonfinite.");
                    const float dx=enemy.worldPosition.x-frame.rebuildRenderEye.x;
                    const float dz=enemy.worldPosition.z-frame.rebuildRenderEye.z;
                    const float distance=std::sqrt(dx*dx+dz*dz);
                    const bool contact=!(enemy.hull<=0 || enemy.sinkingTimer>0.0f) && distance>46.0f;
                    if(bool(visit.contact)!=contact || (!authored&&!enemy.merchant &&
                        visit.model!=(distance>85.0f ? WorldShipModelCpu::LegacyDistant : WorldShipModelCpu::LegacyCaptain)))
                        throw std::runtime_error("WorldShip original contact/LOD selection changed.");
                }
            }
            if(visit.authored) {
                const auto& pose=*visit.authored;
                if(pose.hullKind!=visit.enemy->hullKind)
                    throw std::runtime_error("WorldShip authored pose belongs to a different hull.");
                if(!finite3(pose.position)||!finite3(pose.rotation)||!std::isfinite(pose.assetScale)||pose.assetScale<=0)
                    throw std::runtime_error("WorldShip authored pose input is invalid.");
                const auto expected=ResolveWorldShipAuthoredPoseCpu(pose.position,pose.rotation,pose.assetScale,
                    frame.simulationTimeSeconds,visit.enemy->bobSeed,pose.hullKind);
                if(std::memcmp(&pose.ownerWorld,&expected.ownerWorld,sizeof(pose.ownerWorld)) ||
                    std::memcmp(&pose.hullWorld,&expected.hullWorld,sizeof(pose.hullWorld)) ||
                    std::memcmp(&pose.sailWorld,&expected.sailWorld,sizeof(pose.sailWorld)))
                    throw std::runtime_error("WorldShip original hull/sail transform changed.");
                add(pose.hullKind);add3(pose.position);add3(pose.rotation);add(pose.assetScale);
                matrix(pose.ownerWorld);matrix(pose.hullWorld);matrix(pose.sailWorld);
                if(scope==WorldShipScopeCpu::BattleSlot && ordinal>std::size_t((std::numeric_limits<int>::max)()))
                    throw std::runtime_error("WorldShip cannon owner exceeds its original signed slot.");
                add(EnemyShipAttachmentSignatureCpu(*visit.attachments,
                    scope==WorldShipScopeCpu::BattleSlot ? static_cast<int>(ordinal) : -2,
                    visit.enemy->cannons,pose.assetScale,pose.ownerWorld,pose.hullWorld,
                    pose.hullKind==ShipHullKind::Warship));
            }
            if(visit.simple)placement(*visit.simple);
            add(bool(visit.contact));if(visit.contact)placement(*visit.contact);
            const std::size_t simpleCount=draw&&!authored ? 2 : 0;
            if(visit.simpleOriginals.size()!=simpleCount+std::size_t(bool(visit.contact)))
                throw std::runtime_error("WorldShip simple original hull/flag/contact count changed.");
            for(std::size_t part=0;part<simpleCount;++part) {
                using Kind=WorldShipSimpleMeshCpu;
                const auto expectedKind=visit.model==WorldShipModelCpu::Merchant ?
                    (part==0 ? Kind::MerchantHull : Kind::MerchantFlag) :
                    (part==1 ? Kind::PirateFlag :
                        (visit.model==WorldShipModelCpu::LegacyDistant ? Kind::LegacyDistant : Kind::LegacyCaptain));
                add(expectedKind);add(WorldShipSimpleOriginalSignatureCpu(visit.simpleOriginals[part],expectedKind,*visit.simple));
            }
            if(visit.contact) {
                add(WorldShipSimpleMeshCpu::Contact);
                add(WorldShipSimpleOriginalSignatureCpu(visit.simpleOriginals.back(),WorldShipSimpleMeshCpu::Contact,*visit.contact));
            }
            if(visit.bowWater) {
                const auto& enemy=*visit.enemy;
                WorldShipBowWaterInputCpu expected;
                expected.sprayEnabled=frame.sprayEnabled;expected.support=enemy.support;
                expected.hull=enemy.hull;expected.tier=enemy.tier;expected.sinkingTimer=enemy.sinkingTimer;
                expected.yaw=enemy.yaw;expected.bobSeed=enemy.bobSeed;
                expected.simulationTimeSeconds=frame.simulationTimeSeconds;expected.rebuildTimeSeconds=frame.rebuildTimeSeconds;
                expected.worldPosition=enemy.worldPosition;expected.velocity=enemy.velocity;expected.rebuildRenderEye=frame.rebuildRenderEye;
                add(WorldShipBowWaterSourceSignatureCpu(*visit.bowWater,expected));
            }
        }
    };
    group(WorldShipScopeCpu::Captain,frame.captainCount);
    group(WorldShipScopeCpu::PirateGrid,frame.pirateGridCount);
    if(!frame.battleActive && frame.battleSlotCount)
        throw std::runtime_error("Inactive WorldShip battle acquired active-slot visits.");
    group(WorldShipScopeCpu::BattleSlot,frame.battleSlotCount);
    if(cursor!=frame.visits.size())throw std::runtime_error("WorldShip selection contains extra sources.");
    return hash ? hash : 1;
}
} // namespace PirateRender
