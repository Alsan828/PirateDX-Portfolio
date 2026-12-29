#pragma once

// The original single local-light slot, not a complete scene-lighting pass.
// Only the actual render owner can issue a WorldMap frame after blade/arc
// publication. This file has no GameState, RenderMesh or graphics-device owner.
#include <DirectXMath.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace PirateRender
{
enum class OriginalLocalLightBranchCpu : std::uint8_t { Lantern, WeaponArc, Fire };
enum class OriginalLocalFireGroupCpu : std::uint8_t { Global, Captain, Crew, Deck, Static };
struct OriginalLocalLightValuesCpu
{
    DirectX::XMFLOAT4 positionRadius{}, colorIntensity{}, params{};
};
struct OriginalLocalLightCpu
{
    OriginalLocalLightValuesCpu values;
    OriginalLocalLightBranchCpu branch=OriginalLocalLightBranchCpu::Lantern;
    // Candidate counts describe actual considerFire calls, including those
    // outside 18m. The original arc early return does not visit fire sources.
    std::array<std::size_t,5> fireCandidateCounts{};
    std::size_t footUnitSourceCount=0;
    std::uint64_t sourceSignature=0;
};
template<class Value>
inline void OriginalLocalLightHashCpu(std::uint64_t& hash,const Value& value)
{
    const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
    for(std::size_t i=0;i<sizeof(value);++i) {hash^=bytes[i];hash*=1099511628211ull;}
}
inline OriginalLocalLightValuesCpu ResolveOriginalWeaponArcLightCpu(
    const DirectX::XMFLOAT3& position,float arcPulse,float puddle)
{
    const float pulse=std::pow(arcPulse,1.25f);
    return {{position.x,position.y,position.z,2.2f},
        {0.78f,0.88f,1.0f,3.2f*pulse},{1.0f,0.0f,0.0f,std::clamp(puddle,0.0f,1.0f)}};
}
inline OriginalLocalLightValuesCpu ResolveOriginalFireLightCpu(
    const DirectX::XMFLOAT3& position,float seed,float intensity,bool bladeLight,
    float timeSeconds,float puddle)
{
    const float slowFlicker =
        0.96f +
        std::sin(timeSeconds * 2.13f + seed) * 0.035f +
        std::sin(timeSeconds * 3.71f + seed * 1.73f) * 0.018f;
    const float lightRadius = bladeLight ? 4.2f : 7.5f;
    const float lightIntensityScale = bladeLight ? 1.65f : 2.15f;
    const DirectX::XMFLOAT3 lightColor = bladeLight
        ? DirectX::XMFLOAT3{1.0f, 0.36f, 0.09f}
        : DirectX::XMFLOAT3{1.0f, 0.43f, 0.12f};
    return {{position.x,position.y,position.z,lightRadius},
        {lightColor.x,lightColor.y,lightColor.z,intensity*lightIntensityScale*slowFlicker},
        {1.0f,1.0f,0.0f,std::clamp(puddle,0.0f,1.0f)}};
}
inline OriginalLocalLightValuesCpu ResolveOriginalLanternLightCpu(
    float timeSeconds,const DirectX::XMFLOAT3& position,bool lanternActive,float puddle,
    float night,float twilight,float storm,float rain,float fog)
{
    const float nightVisibility = std::clamp(night * 0.82f + twilight * 0.30f + storm * 0.22f + rain * 0.12f,0.0f,1.0f);
    const float fogOpacity = std::clamp(fog * 0.72f,0.0f,1.0f);
    const float flicker =
        0.93f +
        std::sin(timeSeconds * 8.7f + position.x * 0.13f) * 0.045f +
        std::sin(timeSeconds * 17.1f + position.z * 0.09f) * 0.026f;
    float active = lanternActive ? 1.0f : 0.0f;
    float radius = (9.0f + nightVisibility * 4.0f) * (1.0f - fogOpacity * 0.16f);
    float intensity = active * flicker * (1.42f + nightVisibility * 0.86f) * (1.0f - fogOpacity * 0.22f);
    DirectX::XMFLOAT3 lightColor{1.0f, 0.58f, 0.23f};
    return {{position.x,position.y,position.z,radius},
        {lightColor.x,lightColor.y,lightColor.z,intensity},
        {active,nightVisibility,fogOpacity,std::clamp(puddle,0.0f,1.0f)}};
}
struct WorldMapLocalLightFrameCpu
{
    bool captured=false,playerFirstPerson=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    std::uint64_t captainPoseSignature=0,npcBladeSourceSignature=0,weaponLightningSignature=0;
    std::uint64_t navalDeckBladeSourceSignature=0;
    // The actual sealed original stream, including its mode and optional
    // blade/guard input. Even NO CALL/disabled routes have a current seal.
    std::uint64_t firstPersonSourceSignature=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    DirectX::XMFLOAT3 mainCameraPosition{};
    OriginalLocalLightCpu original;
};
inline std::uint64_t WorldMapLocalLightFrameSignatureCpu(const WorldMapLocalLightFrameCpu& frame)
{
    if(!frame.captured)return 0;
    const auto& original=frame.original;
    if(!frame.worldSeed || !frame.renderOwnerSerial || !frame.firstPersonSourceSignature ||
        !frame.captainPoseSignature || !frame.npcBladeSourceSignature || !frame.navalDeckBladeSourceSignature || !frame.weaponLightningSignature ||
        !original.sourceSignature || original.branch>OriginalLocalLightBranchCpu::Fire ||
        original.fireCandidateCounts[3] || original.fireCandidateCounts[4] ||
        (original.branch==OriginalLocalLightBranchCpu::WeaponArc &&
            (original.footUnitSourceCount || original.fireCandidateCounts!=std::array<std::size_t,5>{})))
        throw std::runtime_error("WorldMap local light has no original post-commit source identity.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){OriginalLocalLightHashCpu(hash,value);};
    const auto scalar=[&add](float value){
        if(!std::isfinite(value))throw std::runtime_error("WorldMap local light contains a nonfinite value.");
        add(value);
    };
    add(frame.playerFirstPerson);add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.captainPoseSignature);add(frame.npcBladeSourceSignature);add(frame.weaponLightningSignature);
    add(frame.navalDeckBladeSourceSignature);
    add(frame.firstPersonSourceSignature);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);
    scalar(frame.mainCameraPosition.x);scalar(frame.mainCameraPosition.y);scalar(frame.mainCameraPosition.z);
    add(original.sourceSignature);add(original.branch);add(original.footUnitSourceCount);
    for(auto count:original.fireCandidateCounts)add(count);
    for(const auto& value:{original.values.positionRadius,original.values.colorIntensity,original.values.params}) {
        scalar(value.x);scalar(value.y);scalar(value.z);scalar(value.w);
    }
    return hash?hash:1;
}
} // namespace PirateRender
