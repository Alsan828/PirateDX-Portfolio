#pragma once
#include <DirectXMath.h>
#include <cstdint>

// The incoming event survives projection onto the visible surface. Ordinary
// cannon entry is separate from an explosive charge touching/below the water.
enum class WaterImpactKind : std::uint8_t { SurfaceBlast, CannonEntry, SubmergedBlast, BodyEntry, BodyExit, BeamRibbon };
struct WaterImpactInput
{
    WaterImpactKind kind = WaterImpactKind::SurfaceBlast;
    DirectX::XMFLOAT3 velocity{};
};
struct ExplosionWaterContact
{
    WaterImpactKind kind = WaterImpactKind::SurfaceBlast;
    DirectX::XMFLOAT3 sourcePosition{}, incidentVelocity{};
    float depth = 0.0f;
    // Visual-only wet corridor, from this beam contact back to its validated
    // parent. Zero for the first contact and for a blocked branch.
    DirectX::XMFLOAT3 ribbonBack{};
};
