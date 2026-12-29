#pragma once

#include <cstdint>

enum class CameraImpulseKind
{
    None,
    Landing,
    MeleeHit,
    PlayerDamage,
    RangedRecoil,
    EnemyHeavy,
    Explosion,
    Cannon,
    ShipCollision,
    ShipGrounding,
    ShipWaterImpact
};

const char* CameraImpulseKindName(CameraImpulseKind kind);

struct CameraImpulse
{
    CameraImpulseKind kind = CameraImpulseKind::None;
    float amplitude = 0.0f;
    float frequency = 0.0f;
    float duration = 0.0f;
    float remaining = 0.0f;
    float lateralBias = 0.0f;
    std::uint32_t serial = 0;
};

namespace PirateCameraImpulse
{
// Update the caller-owned impulse without changing its reset lifetime. A new
// impulse replaces the current one only when the existing rule permits it.
void Trigger(CameraImpulse& current, CameraImpulseKind kind, float amplitude,
    float frequency, float duration, float lateralBias);

void Advance(CameraImpulse& current, float frameSeconds);
} // namespace PirateCameraImpulse
