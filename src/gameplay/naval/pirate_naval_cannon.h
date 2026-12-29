#pragma once

#include "rendering/scene/pirate_render_naval_cannon_mount_cpu.h"
#include "rendering/scene/pirate_render_own_ship_fixture_cpu.h"
#include "rendering/scene/pirate_render_naval_cannon_discharge_original_cpu.h"
#include "resources/ships/generated/pirate_warship_cannons.generated.h"
#include <optional>

// Shared physical mounts: geometry, firing and recoil use these dimensions.
constexpr float kNavalGunScale = PirateRender::kNavalGunScaleCpu;
constexpr float kNavalGunTrunnionY = PirateRender::kNavalGunTrunnionYCpu;
constexpr float kNavalGunMuzzleZ = 1.25f;
constexpr float kNavalFriendlyCannonSpeed = 38.0f;
constexpr float kNavalEnemyCannonSpeed = 34.0f;
static_assert(kPi == PirateRender::kNavalGunPiCpu);

int NavalCannonStationSlot(const ShipStation& station);

inline int NavalEnemyCannonLimit(const ShipBattleEnemyShip& enemy)
{
    return enemy.hullKind == ShipHullKind::Warship ? pirate::warship_cannons::kGunsPerSide : 4;
}

inline int NavalPlayerCannonGun(const ShipStation& station)
{
    const int slot = NavalCannonStationSlot(station);
    return slot >= 0 ? slot / 2 : -1;
}

inline XMFLOAT3 NavalCannonWorkingPoint(const ShipStation& station)
{
    XMFLOAT3 point=station.position;
    point.x-=std::sin(station.yaw)*0.68f;
    point.z-=std::cos(station.yaw)*0.68f;
    if (OwnShipIsWarship())
        ShipHullLocalSupport(ShipHullKind::Warship,point,5.8f*kFixedShipAssetScale,point.y);
    return point;
}

inline XMFLOAT3 NavalWarshipCannonMuzzle(int gun, float side)
{
    const int index = std::clamp(gun, 0, pirate::warship_cannons::kGunsPerSide - 1) * 2 + (side > 0 ? 1 : 0);
    const auto& mouth = pirate::warship_cannons::kMuzzles[index];
    return {mouth.x * kFixedShipAssetScale, mouth.y * kFixedShipAssetScale, mouth.z * kFixedShipAssetScale};
}

// The big ship's stations are reachable deck work posts. They are deliberately
// separate from the two enclosed gun decks' physical, model-derived bore mouths.
inline XMFLOAT3 NavalCannonMuzzleLocal(ShipHullKind hull, int gun, float side,
    const XMFLOAT3& base, float yaw, float pitch)
{
    if (hull == ShipHullKind::Warship) return NavalWarshipCannonMuzzle(gun, side);
    return NavalTransformPoint({0, 0, kNavalGunMuzzleZ},
        PirateRender::NavalGunBarrelMatrixCpu(base, yaw, pitch, 0, XMMatrixIdentity()));
}

inline float NavalCannonYawLimit(ShipHullKind hull)
{
    return hull == ShipHullKind::Warship ? 0.10f : 0.60f;
}

inline float NavalCannonMinimumPitch(ShipHullKind hull)
{
    return hull == ShipHullKind::Warship ? -0.12f : -0.48f;
}

inline float NavalCannonMaximumPitch(ShipHullKind hull)
{
    return hull == ShipHullKind::Warship ? 0.08f : 0.12f;
}

inline float NavalCannonLeadTime(float distance, float speed)
{
    return distance / speed * 0.80f;
}

inline float NavalWarshipBroadsideHeading(const XMFLOAT3& origin, const XMFLOAT3& target,
    const XMFLOAT2& targetVelocity, float speed, float side, float muzzleZ)
{
    const float lead = NavalCannonLeadTime(Length2D(origin, target), speed);
    const float dx = target.x - origin.x + targetVelocity.x * lead;
    const float dz = target.z - origin.z + targetVelocity.y * lead;
    const float distance = std::max(0.1f, std::hypot(dx, dz));
    // Align the predicted target with the battery's longitudinal centre.
    return WrapAngle(std::atan2(dx, dz) - side * std::acos(std::clamp(muzzleZ / distance, -1.0f, 1.0f)));
}

inline float NavalWarshipManeuverHeading(const XMFLOAT3& origin, float yaw, const XMFLOAT3& target,
    float targetYaw, const XMFLOAT2& targetVelocity, float preferredRange, const XMFLOAT2& wind)
{
    constexpr float lookAhead = 2.5f;
    const float dx = origin.x - target.x - targetVelocity.x * lookAhead;
    const float dz = origin.z - target.z - targetVelocity.y * lookAhead;
    const float distance = std::hypot(dx, dz);
    if (distance < 0.1f || !std::isfinite(distance)) return WrapAngle(targetYaw + XM_PI);
    const XMFLOAT2 outward{dx / distance, dz / distance};
    const XMFLOAT2 tangent{outward.y, -outward.x};
    const XMFLOAT3 targetForward = ShipForward(targetYaw);
    const float rangeCorrection = std::clamp((preferredRange - distance) / 9.0f, -2.4f, 2.4f);
    // Follow a curved approach: close or widen the range without crossing the target's hull.
    // Bias toward its stern quarter, but give an expensive turn or a poor sailing angle a cost.
    const float astern = -(outward.x * targetForward.x + outward.y * targetForward.z);
    const float sternWeight = Clamp01((1.0f - astern) / 0.65f);
    const float gain = -(tangent.x * targetForward.x + tangent.y * targetForward.z);
    const float courseScale = 1.0f / std::hypot(1.0f, rangeCorrection);
    float bestScore = -1e30f;
    float bestHeading = yaw;
    for (const float side : {-1.0f, 1.0f})
    {
        const XMFLOAT2 course{(outward.x * rangeCorrection + tangent.x * side) * courseScale,
            (outward.y * rangeCorrection + tangent.y * side) * courseScale};
        const float heading = std::atan2(course.x, course.y);
        const float windAssist = course.x * wind.x + course.y * wind.y;
        const float turn = std::abs(WrapAngle(heading - yaw));
        const float score = gain * side * sternWeight + 0.24f * windAssist - 0.70f * turn;
        if (score > bestScore) { bestScore = score; bestHeading = heading; }
    }
    return bestHeading;
}

inline bool NavalWarshipCannonCanTrain(int gun, float side, const XMMATRIX& ownerWorld,
    const XMMATRIX& ownerInverse, XMFLOAT3 target, const XMFLOAT2& targetVelocity, float speed)
{
    const auto muzzle = NavalTransformPoint(NavalWarshipCannonMuzzle(gun, side), ownerWorld);
    const float lead = NavalCannonLeadTime(std::max(0.1f, Length2D(muzzle, target)), speed);
    target.x += targetVelocity.x * lead;
    target.z += targetVelocity.y * lead;
    const float flight = std::max(0.05f, Length2D(muzzle, target) / speed);
    if (flight > kNavalCannonLifetime) return false;
    // Test the unscattered low arc. Ignition still uses the live pose and scatter.
    XMFLOAT3 velocity = Scale3D(Sub3D(target, muzzle), 1.0f / flight);
    velocity.y += 0.5f * kNavalCannonGravity * flight;
    XMFLOAT3 local{};
    XMStoreFloat3(&local, XMVector3TransformNormal(XMLoadFloat3(&velocity), ownerInverse));
    const float yaw = std::atan2(local.x, local.z);
    const float pitch = -std::atan2(local.y, std::hypot(local.x, local.z));
    return std::abs(WrapAngle(yaw - side * XM_PIDIV2)) <= NavalCannonYawLimit(ShipHullKind::Warship) &&
        pitch >= NavalCannonMinimumPitch(ShipHullKind::Warship) && pitch <= NavalCannonMaximumPitch(ShipHullKind::Warship);
}

inline const Projectile* PendingNavalShipBroadside(int owner)
{
    for (const Projectile& shot : g_game.projectiles)
        if (shot.shipBattleShot && !shot.cannonLaunched && !shot.cannonManualAim && !shot.cannonTargetsColossus &&
            (owner < 0 ? shot.fromPlayer : !shot.fromPlayer && shot.sourceEnemyIndex == owner)) return &shot;
    return nullptr;
}

inline XMFLOAT3 NavalCannonBoreDirection(float yaw, float pitch, const XMMATRIX& ownerWorld)
{
    XMFLOAT3 direction;
    XMStoreFloat3(&direction, XMVector3Normalize(XMVector3TransformNormal(
        XMVectorSet(0, 0, 1, 0), XMMatrixRotationX(pitch) * XMMatrixRotationY(yaw) * ownerWorld)));
    return direction;
}

inline XMMATRIX NavalCannonEnemyWorldMatrix(const ShipBattleEnemyShip& enemy)
{
    if (enemy.hullKind == ShipHullKind::Warship || enemy.faction == ShipEncounterFaction::Pirate)
        return NavalEnemyWorldMatrix(enemy);
    const float baseScale = enemy.role == EnemyShipRole::Support ? 1.42f : 1.65f;
    const XMFLOAT3 scale = ApplyEditorScale({baseScale,baseScale,baseScale},EditorTarget::EnemyShip);
    const XMFLOAT3 rotation = NavalEnemyRenderRotation(enemy);
    XMFLOAT3 position = NavalEnemyRenderPosition(enemy);
    position.y -= 1.36f;
    return XMMatrixScaling(scale.x,scale.y,scale.z) *
        XMMatrixRotationRollPitchYaw(rotation.x,rotation.y,rotation.z) *
        XMMatrixTranslation(position.x,position.y,position.z);
}

inline XMFLOAT3 NavalCannonEnemyAimPoint(const ShipBattleEnemyShip& enemy)
{
    return NavalTransformPoint({0, enemy.faction == ShipEncounterFaction::Pirate ? 0.45f : 1.0f, 0},
        NavalCannonEnemyWorldMatrix(enemy));
}

inline XMFLOAT3 NavalEnemyCannonBase(const ShipBattleEnemyShip& enemy, int gun, float side)
{
    if (enemy.hullKind == ShipHullKind::Warship) return NavalWarshipCannonMuzzle(gun, side);
    if (enemy.faction != ShipEncounterFaction::Pirate)
        return {side*2.1f,1.48f,static_cast<float>(gun)-1.0f};
    // Authored gun seats never move within the ship. World pose and recoil
    // are applied later, so drawing/firing every gun can share these points.
    static const std::array<XMFLOAT3,8> seats = []()
    {
        std::array<XMFLOAT3,8> result{};
        for (int index=0;index<8;++index)
        {
            auto& base=result[static_cast<size_t>(index)];
            base=FixedShipPoint({index%2 == 0 ? -1.65f : 1.65f,1.6f,static_cast<float>(index/2)});
            ShipHullLocalSupport(ShipHullKind::Adventurer,base,2.0f*kFixedShipAssetScale,base.y);
        }
        return result;
    }();
    if (gun>=0 && gun<4 && (side == -1.0f || side == 1.0f))
        return seats[static_cast<size_t>(gun*2+(side>0 ? 1 : 0))];
    XMFLOAT3 base = FixedShipPoint({side*1.65f,1.6f,static_cast<float>(gun)});
    ShipHullLocalSupport(ShipHullKind::Adventurer,base,2.0f*kFixedShipAssetScale,base.y);
    return base;
}

inline XMMATRIX NavalGunBarrelMatrix(const XMFLOAT3& base, float yaw, float pitch,
    float recoil, const XMMATRIX& ownerWorld)
{
    return PirateRender::NavalGunBarrelMatrixCpu(base,yaw,pitch,recoil,ownerWorld);
}

inline const NavalCannonDischarge* NavalGunDischarge(int owner, uint64_t gun, float side)
{
    for (auto it=g_game.navalCannonDischarges.rbegin(); it!=g_game.navalCannonDischarges.rend(); ++it)
        if (it->owner==owner && it->gun==gun && it->side==side &&
            g_game.timeSeconds-it->started >= 0 && g_game.timeSeconds-it->started < 1.7f) return &*it;
    return nullptr;
}

inline std::optional<PirateRender::NavalCannonMountDischargeCpu> CaptureNavalCannonMountDischargeCpu(
    int owner,uint64_t gun,float side)
{
    if (const NavalCannonDischarge* discharge=NavalGunDischarge(owner,gun,side))
        return PirateRender::NavalCannonMountDischargeCpu{
            g_game.timeSeconds-discharge->started,discharge->yaw,discharge->pitch};
    return std::nullopt;
}
inline void AddNavalCannonMount(const XMFLOAT3& base, float yaw, int owner,
    uint64_t gun, float side, const XMMATRIX& ownerWorld)
{
    // The armed model already contains all 38 barrels and carriages. A work
    // post must never draw the old loose cannon on top of that authored hull.
    if (owner == -1 && OwnShipIsWarship()) return;
    if (owner >= 0)
        if (const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(owner))
            if (enemy->hullKind == ShipHullKind::Warship) return;
    const auto discharge=CaptureNavalCannonMountDischargeCpu(owner,gun,side);
    auto pose=PirateRender::EmitNavalCannonMountPoseCpu(base,yaw,ownerWorld,discharge ? &*discharge : nullptr);
    float manualYaw=0.0f,manualPitch=0.0f;
    if(owner==-1 && PlayerCannonAim(gun,manualYaw,manualPitch))
    {
        pose.yaw=manualYaw;pose.pitch=manualPitch;
        XMStoreFloat4x4(&pose.parts[0].worldOverride,XMMatrixScaling(kNavalGunScale,kNavalGunScale,kNavalGunScale)*
            XMMatrixTranslation(0,0,-pose.recoil)*XMMatrixRotationY(manualYaw)*
            XMMatrixTranslation(base.x,base.y,base.z)*ownerWorld);
        XMStoreFloat4x4(&pose.parts[1].worldOverride,NavalGunBarrelMatrix(base,manualYaw,manualPitch,pose.recoil,ownerWorld));
    }
    for (const auto& part:pose.parts)
    {
        Object object;
        object.mesh=part.part == PirateRender::NavalCannonMountPartCpu::Carriage ?
            g_navalCannonCarriageMesh : g_navalCannonBarrelMesh;
        PirateRender::OwnShipFixturePlacementCpu placement;
        placement.scale=part.scale;placement.world=part.worldOverride;placement.useWorldOverride=part.useWorldOverride;
        object=PirateRender::MaterializeOwnShipFixtureFullObjectCpu42(std::move(object),placement);
        g_dynamicObjects.push_back(object);
    }
}

#include "rendering/scene/pirate_shared_naval_discharge_original85ex_cpu.h"
inline RenderMesh CreateNavalCannonDischargeRenderMeshCpu(CpuMesh mesh)
{
    struct Backend
    {
        using Result=RenderMesh;
        Result CreateRenderMesh(CpuMesh&& mesh,bool packet=false){return ::CreateRenderMesh(std::move(mesh),packet);}
    } backend;
    return PirateSharedNavalDischargeOriginal85exCpu::CreateNavalCannonDischargeRenderMeshCpu(backend,std::move(mesh));
}
inline auto ResolveNavalCannonDischargeGeometryCpu()
{
    auto& source=PirateRender::NavalCannonDischargeGeometryStorageCpu();
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("Naval discharge has no retained actual DX11 muzzle-flame source.");
        source=PirateRender::CaptureNavalCannonDischargeGeometryCpu(
            PirateRender::PrepareRenderMeshCpu(MakeNavalMuzzleFlameMesh()));
    }
    return source;
}
inline auto CaptureWorldNavalCannonDischargeFrameCpu(std::uint64_t renderOwnerSerial,
    std::uint64_t characterSceneEpoch)
{
    using namespace PirateRender;
    if(g_renderer.device || g_renderer.context || !renderOwnerSerial ||
        g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)
        throw std::runtime_error("Naval discharge has no exclusive actual WorldMap Render owner.");
    NavalCannonDischargeFrameCpu frame;
    frame.captured=true;frame.worldSeed=g_game.worldSeed;
    frame.characterSceneEpoch=characterSceneEpoch;frame.renderOwnerSerial=renderOwnerSerial;
    frame.simulationTimeSeconds=g_game.timeSeconds;frame.gameClockSeconds=GameClockSeconds();
    if(g_game.navalCannonDischarges.size()>kNavalCannonDischargeFrameBytesCpu/sizeof(NavalCannonDischargeOriginalCpu))
        throw std::runtime_error("Naval discharge full original roster exceeds its payload budget; no truncation allowed.");
    frame.originals.reserve(g_game.navalCannonDischarges.size());
    for(std::size_t ordinal=0;ordinal<g_game.navalCannonDischarges.size();++ordinal) {
        NavalCannonDischargeOriginalCpu original;
        original.sourceOrdinal=ordinal;
        original.input=NavalCannonDischargeInputFromLiveCpu(g_game.navalCannonDischarges[ordinal]);
        original.exclusion=NavalCannonDischargeExclusionForCpu(original.input,frame.simulationTimeSeconds);
        if(original.exclusion==NavalCannonDischargeExclusionCpu::None) {
            original.placement=NavalCannonDischargePlacementForCpu(original.input,frame.simulationTimeSeconds);
            original.originalObject79p=CaptureNavalCannonDischargeObjectCpu79p(*original.placement);
            if(!frame.geometry)frame.geometry=ResolveNavalCannonDischargeGeometryCpu();
        }
        frame.originals.push_back(std::move(original));
    }
    NavalCannonDischargeFrameSignatureCpu(frame);
    return std::make_shared<const NavalCannonDischargeFrameCpu>(std::move(frame));
}
inline void AddNavalCannonDischargeObjects()
{
    for (const NavalCannonDischarge& discharge:g_game.navalCannonDischarges)
    {
        const auto input=PirateRender::NavalCannonDischargeInputFromLiveCpu(discharge);
        if(PirateRender::NavalCannonDischargeExclusionForCpu(input,g_game.timeSeconds)!=
            PirateRender::NavalCannonDischargeExclusionCpu::None)continue;
        const auto placement=PirateRender::NavalCannonDischargePlacementForCpu(input,g_game.timeSeconds);
        Object jet;
        jet.mesh=g_navalMuzzleFlameMesh;
        jet=PirateRender::MaterializeOriginalObjectCpu41(std::move(jet),
            PirateRender::CaptureNavalCannonDischargeObjectCpu79p(placement));
        g_dynamicObjects.push_back(jet);
    }
}
