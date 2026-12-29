#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <DirectXMath.h>

// Pure impact-footprint parameters shared by cannon bursts and beam contacts.
// Emission, source ownership, pressure and the world-space water query belong
// to each caller; this helper has no dependency on a creature or scene state.
namespace ExplosionWaveFan
{
inline constexpr int Count=12;
struct Sector
{
    DirectX::XMFLOAT2 direction{},offset{};
    float radius=0,width=0,amplitude=0,wavelength=0,life=0;
    // These are the actual ShipWake packet axes. Water::Foam accepts them in
    // the opposite order: (width,length), hence (foamWidth,foamRadius).
    float foamRadius=0,foamWidth=0,foamEnergy=0,foamLife=0;
    float variation=0,forward=0;
};

inline Sector Make(float yaw,float radius,int sector,std::uint32_t seed=0)
{
    Sector result;
    if(!std::isfinite(yaw)||!std::isfinite(radius)||radius<=0)return result;
    const int slot=(sector%Count+Count)%Count;
    // Small angular offsets preserve sector order, without twelve equal cuts.
    constexpr float angles[Count]={-.032f,.096f,-.076f,.047f,-.102f,.072f,
        -.053f,.108f,-.088f,.024f,-.064f,.083f};
    // Even slots retain the former six beam variations before seed rotation.
    constexpr float variations[Count]={1.00f,.84f,.78f,.96f,.91f,.73f,
        .72f,.88f,.86f,.76f,.96f,.82f};
    constexpr float offsets[Count]={1.00f,.86f,1.12f,.93f,1.05f,.89f,
        1.10f,.96f,.84f,1.07f,.91f,1.03f};
    constexpr float lengths[Count]={1.04f,.90f,1.10f,.96f,.92f,1.07f,
        .94f,1.02f,.91f,1.08f,.98f,1.05f};
    constexpr float widths[Count]={1.10f,.84f,1.04f,.93f,1.13f,.88f,
        1.03f,.83f,1.08f,.96f,.90f,1.06f};
    constexpr float wavelengths[Count]={.90f,1.09f,.96f,1.12f,.88f,1.03f,
        1.10f,.94f,1.06f,.91f,1.00f,1.08f};
    constexpr float lives[Count]={1.00f,.88f,.97f,.91f,.99f,.84f,
        .94f,.87f,.96f,.85f,.93f,.90f};
    // Event seeds rotate each table independently. No simulation RNG is
    // consumed, so asking for the same sector twice returns the same packet.
    const std::uint32_t pattern=seed^(seed>>16u);
    const auto index=[&](unsigned shift) {
        return (slot+static_cast<int>((pattern>>shift)%Count))%Count;
    };
    const float angle=yaw+slot*(DirectX::XM_2PI/Count)+angles[index(0)];
    result.direction={std::sin(angle),std::cos(angle)};
    result.variation=variations[index(4)];
    result.forward=std::max(0.0f,std::cos(angle-yaw));
    const float power=result.variation*(.80f+.30f*result.forward);
    const float length=lengths[index(12)],width=widths[index(2)];
    const float life=lives[index(10)];
    const float offset=radius*.42f*offsets[index(8)];
    result.offset={result.direction.x*offset,result.direction.y*offset};
    result.radius=radius*.58f*length;
    result.width=radius*.48f*width;
    // Twelve narrower crests replace six broad ones without doubling height.
    result.amplitude=(1.1f+radius*.11f)*power*.70f;
    // Radius and wavelength vary independently, changing group speed and
    // crossing time. Cap life below the current Timeline's baseline end so
    // small blasts also lose their unequal crests at different instants.
    // This computes only the lifetime cap; ForwardWave::Timeline remains the
    // sole owner of the actual envelope and displacement reconstruction.
    result.wavelength=radius*3.2f*wavelengths[index(6)];
    const float k=DirectX::XM_2PI/result.wavelength;
    const float omega=std::sqrt(9.81f*k);
    const float groupSpeed=omega/(2*k);
    const float crossing=result.radius/groupSpeed;
    const float baselineEnd=std::clamp(crossing*.10f,.16f,.38f)+
        std::clamp(crossing*.12f,.18f,.45f)+
        std::clamp(crossing*.42f,.80f,1.75f);
    result.life=std::min(3.6f,baselineEnd)*life;
    result.foamRadius=radius*.50f*length;
    result.foamWidth=radius*.52f*width;
    result.foamEnergy=.16f*power*.70f;
    result.foamLife=2.6f*life;
    return result;
}
}
