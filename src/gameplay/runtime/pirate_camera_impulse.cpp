#include "pirate_camera_impulse.h"

#include <algorithm>

const char* CameraImpulseKindName(CameraImpulseKind kind)
{
    switch (kind)
    {
    case CameraImpulseKind::Landing: return "LAND";
    case CameraImpulseKind::MeleeHit: return "MELEE";
    case CameraImpulseKind::PlayerDamage: return "HURT";
    case CameraImpulseKind::RangedRecoil: return "RANGED";
    case CameraImpulseKind::EnemyHeavy: return "HEAVY";
    case CameraImpulseKind::Explosion: return "BLAST";
    case CameraImpulseKind::Cannon: return "CANNON";
    case CameraImpulseKind::ShipCollision: return "COLLIDE";
    case CameraImpulseKind::ShipGrounding: return "GROUND";
    case CameraImpulseKind::ShipWaterImpact: return "WATER HIT";
    default: return "NONE";
    }
}

namespace PirateCameraImpulse
{
void Trigger(CameraImpulse& current, CameraImpulseKind kind, float amplitude,
    float frequency, float duration, float lateralBias)
{
    amplitude = std::max(0.0f, amplitude);
    duration = std::max(0.001f, duration);
    frequency = std::max(1.0f, frequency);
    const float currentLife = current.duration > 0.001f
        ? std::clamp(current.remaining / current.duration, 0.0f, 1.0f)
        : 0.0f;
    const float currentAmplitude = current.amplitude * currentLife * currentLife;
    if (current.remaining > 0.0f && currentAmplitude > amplitude)
    {
        return;
    }

    current.kind = kind;
    current.amplitude = amplitude;
    current.frequency = frequency;
    current.duration = duration;
    current.remaining = duration;
    current.lateralBias = std::clamp(lateralBias, -1.0f, 1.0f);
    ++current.serial;
}

void Advance(CameraImpulse& current, float frameSeconds)
{
    current.remaining = std::max(0.0f, current.remaining - frameSeconds);
    if (current.remaining <= 0.0f)
    {
        current.kind = CameraImpulseKind::None;
    }
}
} // namespace PirateCameraImpulse
