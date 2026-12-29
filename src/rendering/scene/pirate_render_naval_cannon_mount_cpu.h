#pragma once

// Naval cannon mount poses are pure CPU data; no graphics device or Object is
// needed to produce the two ordered parts for either rendering backend.
#include <DirectXMath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace PirateRender
{

inline constexpr float kNavalGunScaleCpu = 0.5f;
inline constexpr float kNavalGunTrunnionYCpu = 0.66f;
inline constexpr float kNavalGunPiCpu = 3.1415926535f;

enum class NavalCannonMountPartCpu : std::uint8_t
{
    Carriage,
    Barrel
};

struct NavalCannonMountDischargeCpu
{
    float age = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool manualAim = false;
};

struct NavalCannonMountPartPoseCpu
{
    NavalCannonMountPartCpu part = NavalCannonMountPartCpu::Carriage;
    DirectX::XMFLOAT3 scale{};
    DirectX::XMFLOAT4X4 worldOverride{};
    bool useWorldOverride = true;
};

struct NavalCannonMountPoseCpu
{
    float yaw = 0.0f;
    float pitch = 0.0f;
    float recoil = 0.0f;
    std::array<NavalCannonMountPartPoseCpu, 2> parts{};
};

inline float NavalCannonClamp01Cpu(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

inline float NavalCannonSmoothStep01Cpu(float value)
{
    value = NavalCannonClamp01Cpu(value);
    return value * value * (3.0f - 2.0f * value);
}

inline float NavalCannonWrapAngleCpu(float angle)
{
    angle = std::fmod(angle + kNavalGunPiCpu, kNavalGunPiCpu * 2.0f);
    if (angle < 0.0f)
    {
        angle += kNavalGunPiCpu * 2.0f;
    }
    return angle - kNavalGunPiCpu;
}

inline DirectX::XMMATRIX NavalGunBarrelMatrixCpu(
    const DirectX::XMFLOAT3& base, float yaw, float pitch,
    float recoil, const DirectX::XMMATRIX& ownerWorld)
{
    using namespace DirectX;
    return XMMatrixScaling(kNavalGunScaleCpu,kNavalGunScaleCpu,kNavalGunScaleCpu) *
        XMMatrixRotationX(pitch) * XMMatrixTranslation(0,kNavalGunTrunnionYCpu*kNavalGunScaleCpu,-recoil) *
        XMMatrixRotationY(yaw) * XMMatrixTranslation(base.x,base.y,base.z) * ownerWorld;
}

// A null discharge means no active recoil. The caller selects the matching
// discharge; this function owns the legacy recoil, pitch, yaw and matrix math.
inline NavalCannonMountPoseCpu EmitNavalCannonMountPoseCpu(
    const DirectX::XMFLOAT3& base, float yaw,
    const DirectX::XMMATRIX& ownerWorld,
    const NavalCannonMountDischargeCpu* discharge = nullptr)
{
    using namespace DirectX;
    NavalCannonMountPoseCpu pose;
    float recoil=0, pitch=0;
    if (discharge)
    {
        const float age=discharge->age;
        const float settle=1.0f-NavalCannonSmoothStep01Cpu(NavalCannonClamp01Cpu((age-0.9f)/0.8f));
        yaw += NavalCannonWrapAngleCpu(discharge->yaw-yaw)*(discharge->manualAim ? 1.0f : settle);
        pitch=discharge->pitch*(discharge->manualAim ? 1.0f : settle);
        recoil=0.14f*NavalCannonSmoothStep01Cpu(NavalCannonClamp01Cpu(age/0.065f))*
            (1.0f-NavalCannonSmoothStep01Cpu(NavalCannonClamp01Cpu((age-0.13f)/1.15f)));
    }
    pose.yaw=yaw;
    pose.pitch=pitch;
    pose.recoil=recoil;

    auto& carriage=pose.parts[0];
    carriage.part=NavalCannonMountPartCpu::Carriage;
    carriage.scale={kNavalGunScaleCpu,kNavalGunScaleCpu,kNavalGunScaleCpu};
    XMStoreFloat4x4(&carriage.worldOverride,
        XMMatrixScaling(kNavalGunScaleCpu,kNavalGunScaleCpu,kNavalGunScaleCpu) *
        XMMatrixTranslation(0,0,-recoil) * XMMatrixRotationY(yaw) *
        XMMatrixTranslation(base.x,base.y,base.z) * ownerWorld);

    auto& barrel=pose.parts[1];
    barrel.part=NavalCannonMountPartCpu::Barrel;
    barrel.scale=carriage.scale;
    XMStoreFloat4x4(&barrel.worldOverride,NavalGunBarrelMatrixCpu(base,yaw,pitch,recoil,ownerWorld));
    return pose;
}

} // namespace PirateRender
