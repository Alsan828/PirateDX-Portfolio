#pragma once

// ShipLampPass b6 calculation, including the shared bow-lantern pose.
// Pure CPU evaluation: no GPU work, clock advancement or gameplay mutation.
#include <DirectXMath.h>
#include "rendering/ships/pirate_ship_lantern_motion.h"
#include "gameplay/ships/pirate_ship_kind.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <type_traits>

namespace PirateRender
{
inline constexpr std::size_t kShipLampCount = 5;

struct alignas(16) ShipLampConstantsCpu
{
    DirectX::XMMATRIX worldToSource;
    DirectX::XMFLOAT4 positionRadius[kShipLampCount]{};
    DirectX::XMFLOAT4 colorIntensity[kShipLampCount]{};
    DirectX::XMFLOAT4 sternWindowReach{};
};
static_assert(sizeof(ShipLampConstantsCpu)==240 && std::is_trivially_copyable_v<ShipLampConstantsCpu>);
static_assert(offsetof(ShipLampConstantsCpu,worldToSource)==0 &&
    offsetof(ShipLampConstantsCpu,positionRadius)==64 && offsetof(ShipLampConstantsCpu,colorIntensity)==144 &&
    offsetof(ShipLampConstantsCpu,sternWindowReach)==224);

inline ShipLampConstantsCpu ResolveShipLampConstantsCpu(DirectX::FXMMATRIX world,
    float assetScale,bool enabled,bool shipScene,float timeSeconds,float windGust,
    const ShipLanternTuning::Settings& lanterns,ShipHullKind hullKind)
{
    using namespace DirectX;
    ShipLampConstantsCpu cb{};
    cb.worldToSource = XMMatrixTranspose(XMMatrixInverse(nullptr, world));
    if (enabled && shipScene)
    {
        const bool warship = hullKind == ShipHullKind::Warship;
        const auto bowMotion = ShipBowLanternMotion(timeSeconds,windGust,lanterns);
        const float intensity = std::clamp(lanterns.intensity, 0.0f, ShipLanternTuning::kMaxIntensity);
        for (int i = 0; i < 3; ++i)
        {
            // Actual glass centres in the authored hulls; the warship has
            // three fixed stern lamps, not an Adventurer bow lantern.
            XMVECTOR local = warship ? XMVectorSet((i-1)*1.75f,8.38f,-12.72f,1.0f) :
                (i == 2 ? XMLoadFloat3(&kShipBowLanternLight) :
                    XMVectorSet(i == 0 ? -1.1f : 1.1f,2.95f,-3.42f,1.0f));
            if (!warship && i == 2) local = XMVector3TransformCoord(local,bowMotion);
            XMFLOAT3 position;
            XMStoreFloat3(&position,XMVector3TransformCoord(local,world));
            cb.positionRadius[i] = {position.x,position.y,position.z,4.6f*assetScale};
            cb.colorIntensity[i] = {1.0f,0.55f,0.20f,(i == 2 ? 4.5f : 3.8f)*intensity};
        }
        if (!warship && intensity > 0.0f)
        {
            // The Adventurer's rear panes end at Z=-6.135. Place the lights
            // just aft of the glass so the exterior-facing timber catches them.
            constexpr float halfSpacing = 0.95f;
            constexpr float windowHeight = 2.64f;
            constexpr float aftOffset = -6.39f;
            constexpr float radius = 2.75f;
            for (int i = 3; i < 5; ++i)
            {
                const auto local = XMVectorSet(i == 3 ? -halfSpacing : halfSpacing, windowHeight, aftOffset, 1.0f);
                XMFLOAT3 position;
                XMStoreFloat3(&position, XMVector3TransformCoord(local, world));
                cb.positionRadius[i] = {position.x, position.y, position.z, radius * assetScale};
                cb.colorIntensity[i] = {1.0f, 0.55f, 0.20f, 2.8f * intensity};
            }
            XMFLOAT3 center;
            XMStoreFloat3(&center, XMVector3TransformCoord(XMVectorSet(0, windowHeight, aftOffset, 1), world));
            // Enclose both individual falloff spheres with room for rounding.
            cb.sternWindowReach = {center.x, center.y, center.z, (radius + halfSpacing + 0.02f) * assetScale};
        }
    }
    return cb;
}

struct WorldShipLampFrameCpu
{
    bool captured=false,mainPassEnabled=false,worldMapScene=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,originalFrameSignature=0;
    float simulationTimeSeconds=0,gameClockSeconds=0,assetScale=0,windGust=0;
    ShipHullKind hullKind=ShipHullKind::Adventurer;
    ShipLanternTuning::Settings lanterns{};
    DirectX::XMFLOAT4X4 shipVisualWorld{}; // Original unscaled, untransposed hull basis.
    ShipLampConstantsCpu values{};
};

inline std::uint64_t WorldShipLampFrameSignatureCpu(const WorldShipLampFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial || !frame.worldMapScene ||
        !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        !std::isfinite(frame.assetScale) || frame.assetScale<=0)
        throw std::runtime_error("Original ship lamps have no actual WorldMap frame/basis.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i)hash=(hash^bytes[i])*1099511628211ull;
    };
    const auto scalar=[&](float value) {
        if(!std::isfinite(value))throw std::runtime_error("Original ship lamp input is nonfinite.");
        add(value);
    };
    const auto matrix=[&](const DirectX::XMFLOAT4X4& rows) {
        for(const auto& row:rows.m)for(float value:row)scalar(value);
    };
    const auto vector=[&](const DirectX::XMFLOAT4& v) {scalar(v.x);scalar(v.y);scalar(v.z);scalar(v.w);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.mainPassEnabled);add(frame.worldMapScene);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);scalar(frame.assetScale);
    scalar(frame.windGust);add(frame.hullKind);add(frame.lanterns.swingEnabled);
    scalar(frame.lanterns.intensity);scalar(frame.lanterns.swingDegrees);scalar(frame.lanterns.swingSpeed);
    matrix(frame.shipVisualWorld);
    const auto world=DirectX::XMMatrixScaling(frame.assetScale,frame.assetScale,frame.assetScale)*
        DirectX::XMLoadFloat4x4(&frame.shipVisualWorld);
    const float determinant=DirectX::XMVectorGetX(DirectX::XMMatrixDeterminant(world));
    if(!std::isfinite(determinant) || std::abs(determinant)<1.e-8f)
        throw std::runtime_error("Original ship lamp hull basis is singular.");
    const auto canonical=ResolveShipLampConstantsCpu(world,frame.assetScale,frame.mainPassEnabled,
        frame.worldMapScene,frame.simulationTimeSeconds,frame.windGust,frame.lanterns,frame.hullKind);
    if(std::memcmp(&canonical,&frame.values,sizeof(canonical)))
        throw std::runtime_error("Original ship lamp constants changed their canonical hull source.");
    DirectX::XMFLOAT4X4 inverse{};DirectX::XMStoreFloat4x4(&inverse,frame.values.worldToSource);
    matrix(inverse);
    for(const auto& v:frame.values.positionRadius)vector(v);
    for(const auto& v:frame.values.colorIntensity)vector(v);
    vector(frame.values.sternWindowReach);
    return hash?hash:1;
}
} // namespace PirateRender
