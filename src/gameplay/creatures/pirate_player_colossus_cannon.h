#pragma once
#include "pirate_player_colossus_contact.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Defined after the form collision resources. False means no solid terrain
// contact in this segment; inactive ordinary voyages retain their old path.
bool FindColossusCannonLandContact(const XMFLOAT3& from,const XMFLOAT3& to,
    float& fraction,XMFLOAT3& point,XMFLOAT3& normal);

namespace PirateColossusHealth
{
// A hit may mark a form as depleted, but cannot destroy resources or mutate
// the projectile roster while UpdateProjectiles is traversing it.
bool ApplyCannonHit(const PiratePlayerColossusContact::Contact& contact,
    int damage,CannonAmmoKind ammo);
}

// Enemy targeting borrows the real model surface and the existing cannon
// scatter/low-arc solution. It never moves a ship or turns a fixed gun port
// past its authored traverse/elevation limits.
namespace PiratePlayerColossusCannon
{
struct Aim
{
    XMFLOAT3 target{},muzzle{},velocity{};
    float yaw=0,pitch=0;
};
inline std::uint64_t preferenceGeneration=0;
inline std::uint32_t preferenceSeed=0;
inline std::array<bool,kMaxShipBattleEnemyShips> preferBody{};

inline bool Finite(const XMFLOAT3& value)
{return std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z);}

inline bool Solve(ShipHullKind hull,int gun,float side,const XMFLOAT3& base,
    const XMMATRIX& world,float seed,Aim& output)
{
    if(!PiratePlayerColossusContact::Active() || (side!=-1 && side!=1))return false;
    const auto pivot=NavalTransformPoint(hull==ShipHullKind::Warship?
        NavalCannonMuzzleLocal(hull,gun,side,base,side*XM_PIDIV2,0):
        Add3D(base,{0,kNavalGunTrunnionY*kNavalGunScale,0}),world);
    if(!Finite(pivot))return false;
    const auto inverse=XMMatrixInverse(nullptr,world);
    constexpr float speed=34.0f;
    for(const float heightOffset:{0.0f,4.0f,10.0f}) {
        auto probe=pivot;probe.y+=heightOffset;
        XMFLOAT3 target{};bool exposed=false;
        float minimumY=PlayerWaterSurfaceY(pivot)+.35f;
        if(!std::isfinite(minimumY))return false;
        for(int attempt=0;attempt<3;++attempt) {
            if(!PiratePlayerColossusContact::AimPoint(probe,target,minimumY) || !Finite(target))break;
            const float targetFloor=PlayerWaterSurfaceY(target)+.35f;
            if(!std::isfinite(targetFloor))break;
            if(target.y>=targetFloor) {exposed=true;break;}
            // Different parts of a long body may sit under different crests.
            // Ask for another real skin point; never lift a virtual box point.
            minimumY=std::max(minimumY,targetFloor+.01f);
        }
        if(!exposed || Length2D(pivot,target)>speed*kNavalCannonLifetime)continue;
        XMFLOAT3 aimedPoint{};
        auto velocity=NavalCannonLaunchVelocity(pivot,target,{0,0},speed,seed,0,&aimedPoint);
        XMFLOAT3 muzzle=pivot;
        float yaw=side*XM_PIDIV2,pitch=0;
        for(int iteration=0;iteration<3;++iteration) {
            XMFLOAT3 local;
            XMStoreFloat3(&local,XMVector3TransformNormal(XMLoadFloat3(&velocity),inverse));
            yaw=std::atan2(local.x,local.z);
            pitch=-std::atan2(local.y,std::hypot(local.x,local.z));
            muzzle=NavalTransformPoint(NavalCannonMuzzleLocal(hull,gun,side,base,yaw,pitch),world);
            const float flight=std::max(.05f,Length2D(muzzle,aimedPoint)/speed);
            velocity=Scale3D(Sub3D(aimedPoint,muzzle),1/flight);
            velocity.y+=.5f*kNavalCannonGravity*flight;
        }
        // Reject impossible creature shots instead of clamping them into a
        // different aim or pointing a gun through the ship's own side.
        if(!Finite(muzzle)||!Finite(velocity)||!std::isfinite(yaw)||!std::isfinite(pitch) ||
            std::abs(WrapAngle(yaw-side*XM_PIDIV2))>NavalCannonYawLimit(hull)+.0001f ||
            pitch<NavalCannonMinimumPitch(hull)-.0001f || pitch>NavalCannonMaximumPitch(hull)+.0001f)continue;
        if(hull==ShipHullKind::Warship)
            velocity=Scale3D(NavalCannonBoreDirection(yaw,pitch,world),speed);
        output={target,muzzle,velocity,yaw,pitch};return true;
    }
    return false;
}

inline bool VolleySide(const ShipBattleEnemyShip& enemy,float& side)
{
    if(!PiratePlayerColossusContact::Active() || enemy.cannons<=0)return false;
    const auto world=NavalCannonEnemyWorldMatrix(enemy);
    XMFLOAT3 target;
    if(!PiratePlayerColossusContact::AimPoint(enemy.worldPosition,target))return false;
    const auto local=NavalTransformPoint(target,XMMatrixInverse(nullptr,world));
    const float preferred=local.x<0?-1.0f:1.0f;
    const int guns=std::clamp(enemy.cannons,1,NavalEnemyCannonLimit(enemy));
    // A middle gun is representative of the active battery. Every delayed
    // gun rechecks its own real muzzle again at ignition and cancels if the
    // body has left that battery's legal arc; it never switches broadside.
    const int gun=guns/2;
    for(const float candidate:{preferred,-preferred}) {
        Aim aim;
        if(Solve(enemy.hullKind,gun,candidate,NavalEnemyCannonBase(enemy,gun,candidate),world,
            g_game.shipBattleTimer+gun*1.73f+7.19f,aim)) {side=candidate;return true;}
    }
    return false;
}
inline bool CanTarget(const ShipBattleEnemyShip& enemy)
{float side=1;return VolleySide(enemy,side);}

inline bool PreferBody(int enemyIndex,bool shipInRange)
{
    if(!PiratePlayerColossusContact::Active() || enemyIndex<0 || enemyIndex>=kMaxShipBattleEnemyShips)return false;
    const auto generation=PiratePlayerColossusContact::Generation();
    if(generation!=preferenceGeneration || g_game.worldSeed!=preferenceSeed) {
        preferenceGeneration=generation;preferenceSeed=g_game.worldSeed;preferBody.fill(true);
    }
    if(!shipInRange)return true;
    const bool use=preferBody[static_cast<std::size_t>(enemyIndex)];
    preferBody[static_cast<std::size_t>(enemyIndex)]=!use;
    return use;
}
}
