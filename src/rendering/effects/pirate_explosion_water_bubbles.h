#pragma once

#include "pirate_explosion_water_event.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// Bubbles use the existing bounded explosion-particle pool. A water event
// enumerates these slots once; rendering and capacity recovery never emit more.
// World water/shore queries remain the caller's responsibility.
namespace ExplosionWaterBubbles
{
using Point = DirectX::XMFLOAT3;
inline constexpr int kMaxCount = 20;
inline constexpr float kSurfaceOffset = 0.025f;
inline constexpr float kPi = 3.14159265358979323846f;

inline float Smooth(float value) noexcept
{
    const float t = std::clamp(value, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float Random(std::uint32_t seed, int slot, std::uint32_t channel) noexcept
{
    std::uint32_t bits = seed ^ (static_cast<std::uint32_t>(slot + 1) * 0x9e3779b9u) ^ (channel * 0x85ebca6bu);
    bits ^= bits >> 16; bits *= 0x7feb352du;
    bits ^= bits >> 15; bits *= 0x846ca68bu; bits ^= bits >> 16;
    return static_cast<float>(bits & 0xffffffu) / 16777215.0f;
}
inline Point Add(Point a, Point b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point Sub(Point a, Point b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point Scale(Point a, float scale) noexcept { return {a.x * scale, a.y * scale, a.z * scale}; }
inline bool Finite(Point point) noexcept
{
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

struct Input
{
    std::uint32_t seed = 1;
    float radius = 1.0f, yaw = 0.0f;
    // The fixed water-explosion anchor includes the standard 0.025 m offset.
    // Delayed births retain this source volume; they never track a moving gun.
    Point surfaceAnchor{};
    ExplosionWaterContact contact;
};
template<class Explosion>
inline Input FromExplosion(const Explosion& explosion) noexcept
{
    return {explosion.seed, std::max(0.05f, explosion.radius), explosion.yaw,
        explosion.position, explosion.waterContact};
}

inline int Count(const Input& input) noexcept
{
    if(input.contact.kind == WaterImpactKind::BodyExit)return 0;
    const int fullCount = input.contact.kind == WaterImpactKind::CannonEntry ? 14 :
        input.contact.kind == WaterImpactKind::SubmergedBlast ? kMaxCount :
        input.contact.kind == WaterImpactKind::BodyEntry ? 12 : 10;
    // Tiny impacts do not consume the same optional budget as a full blast.
    const float scale = std::clamp(std::sqrt(std::max(input.radius, 0.05f) / 2.0f), 0.45f, 1.0f);
    return std::clamp(static_cast<int>(std::ceil(fullCount * scale)), 1, kMaxCount);
}

struct Motion
{
    float birthDepth = 0.0f;
    float terminalRise = 0.5f, drag = 3.0f;
    float wobblePhase = 0.0f, wobbleRate = 0.0f, wobbleRadius = 0.0f;
};
struct Emission
{
    Motion motion;
    Point position{}, velocity{};
    float age = 0.0f, lifetime = 0.0f, size = 0.0f, rotation = 0.0f, seed = 0.0f;
};

// Slot selection is stable if combat quality/capacity keeps only a prefix.
// The caller marks these as optional and preserves main water/smoke slots.
inline Emission MakeEmission(int slot, const Input& input) noexcept
{
    if(input.contact.kind == WaterImpactKind::BodyExit)return {};
    const auto random = [&](std::uint32_t channel) { return Random(input.seed, slot, channel); };
    const bool entry = input.contact.kind == WaterImpactKind::CannonEntry;
    const bool bodyEntry = input.contact.kind == WaterImpactKind::BodyEntry;
    const bool submerged = input.contact.kind == WaterImpactKind::SubmergedBlast;
    const float radius = std::max(input.radius, 0.05f);
    const float angle = input.yaw + (bodyEntry ? (random(1)-.5f)*1.90f : random(1)*2.0f*kPi);
    const float radial = std::sqrt(random(2)) * radius * (submerged ? 0.27f : bodyEntry ? .25f : .38f);
    const Point incident = Finite(input.contact.incidentVelocity) ? input.contact.incidentVelocity : Point{};
    const float incidentPlanar = std::hypot(incident.x, incident.z);
    const Point heading = bodyEntry ? Point{std::sin(input.yaw),0.0f,std::cos(input.yaw)} : incidentPlanar > 0.001f
        ? Point{incident.x / incidentPlanar, 0.0f, incident.z / incidentPlanar}
        : Point{std::sin(input.yaw), 0.0f, std::cos(input.yaw)};
    Emission result;
    result.size = bodyEntry ? std::clamp(radius*(.010f+random(3)*.014f),.022f,.16f) :
        std::clamp(radius * (0.012f + random(3) * 0.020f), 0.022f, 0.13f);
    auto& motion = result.motion;
    const float sourceDepth = std::isfinite(input.contact.depth) ? std::max(input.contact.depth, 0.0f) : 0.0f;
    motion.birthDepth = submerged
        ? std::max(sourceDepth + radius * (random(4) - 0.5f) * 0.12f, result.size * 2.4f)
        : bodyEntry ? std::max(radius*(.055f+random(4)*.18f),result.size*2.4f) :
        std::max(radius * ((entry ? 0.13f : 0.06f) + random(4) * (entry ? 0.50f : 0.35f)), result.size * 2.4f);
    motion.terminalRise = std::clamp(0.36f + result.size * 1.8f + random(5) * 0.12f, 0.36f, 0.76f);
    motion.drag = 2.4f + random(6) * 1.6f;
    motion.wobblePhase = random(7) * 2.0f * kPi;
    motion.wobbleRate = (slot % 2 ? -1.0f : 1.0f) * (2.1f + random(8) * 1.4f);
    motion.wobbleRadius = std::clamp(radius * (0.018f + random(9) * 0.024f), 0.025f, 0.20f);
    const float forwardOffset = bodyEntry ? radius*.07f : entry ? radius * (0.04f + random(10) * 0.28f) : 0.0f;
    result.position = {input.surfaceAnchor.x + std::sin(angle) * radial + heading.x * forwardOffset,
        input.surfaceAnchor.y - kSurfaceOffset - motion.birthDepth,
        input.surfaceAnchor.z + std::cos(angle) * radial + heading.z * forwardOffset};
    const float entrainment = bodyEntry ? std::min(incidentPlanar*.015f+std::max(0.0f,-incident.y)*.012f,.85f) :
        entry ? std::min(incidentPlanar * 0.035f, 1.6f) : 0.06f + random(11) * 0.14f;
    result.velocity = {heading.x * entrainment, bodyEntry ? std::clamp(incident.y*.020f,-1.1f,0.0f) :
        entry ? std::clamp(incident.y * 0.035f, -1.8f, 0.1f) : 0.10f,
        heading.z * entrainment};
    const float delay = bodyEntry ? .020f+random(12)*.18f : entry ? 0.025f + random(12) * 0.32f : submerged
        ? 0.08f + random(12) * 0.32f + std::min(sourceDepth * 0.02f, 0.28f)
        : 0.10f + random(12) * 0.55f;
    result.age = -delay;
    // Deep bubbles may expire underwater; there is no artificial promotion to
    // the surface or delayed pop debt after this bounded lifetime has ended.
    result.lifetime = std::clamp(2.0f + motion.birthDepth / motion.terminalRise * 1.6f, 4.0f, 22.0f);
    result.rotation = angle;
    result.seed = random(13) * 997.0f;
    return result;
}

inline Point WobbleOffset(const Motion& motion, float age) noexcept
{
    const float t = std::max(age, 0.0f);
    const float amplitude = motion.wobbleRadius * (1.0f - std::exp(-t * 2.4f));
    const float phase = motion.wobblePhase + t * motion.wobbleRate;
    return {std::sin(phase) * amplitude, 0.0f, std::cos(phase * 0.83f) * amplitude};
}

// Velocity stores the damped translational component. The reversible wobble
// displacement is added analytically, so frame division cannot feed it back
// through drag. Current is water flow in m/s, never atmospheric wind.
inline void Advance(const Motion& motion, float oldAge, float newAge,
    Point currentVelocity, Point& position, Point& velocity) noexcept
{
    if (newAge <= 0.0f || newAge <= oldAge || !std::isfinite(newAge) || !std::isfinite(oldAge)) return;
    const float start = std::max(oldAge, 0.0f);
    const float dt = newAge - start;
    if (!Finite(currentVelocity)) currentVelocity = {};
    const float planarSpeed = std::hypot(currentVelocity.x, currentVelocity.z);
    if (planarSpeed > 4.0f)
    {
        currentVelocity.x *= 4.0f / planarSpeed;
        currentVelocity.z *= 4.0f / planarSpeed;
    }
    const Point target{currentVelocity.x, motion.terminalRise, currentVelocity.z};
    const float drag = std::max(motion.drag, 0.01f);
    const float damping = std::exp(-drag * dt);
    const Point excess = Sub(velocity, target);
    position = Add(position, Add(Scale(target, dt), Scale(excess, (1.0f - damping) / drag)));
    position = Add(position, Sub(WobbleOffset(motion, newAge), WobbleOffset(motion, start)));
    velocity = Add(target, Scale(excess, damping));
}

struct Appearance
{
    float radius = 0.0f, verticalStretch = 1.0f, opacity = 0.0f;
    float depth = 0.0f, surfaceProximity = 0.0f;
};
inline Appearance Evaluate(const Motion& motion, float age, float lifetime,
    float size, float currentDepth) noexcept
{
    Appearance result;
    if (age < 0.0f || lifetime <= 0.0f || age >= lifetime || !std::isfinite(currentDepth)) return result;
    result.depth = std::max(0.0f, currentDepth);
    // Boyle-law expansion with atmospheric pressure expressed as 10.3 m of
    // water. The cap keeps deep visual bubble groups from becoming huge cards.
    const float expansion = std::clamp(std::cbrt((10.3f + motion.birthDepth) /
        (10.3f + result.depth)), 0.85f, 1.45f);
    result.radius = std::max(0.0f, size) * expansion;
    result.surfaceProximity = 1.0f - Smooth(result.depth / std::max(0.20f, result.radius * 8.0f));
    result.verticalStretch = 1.0f + std::sin(motion.wobblePhase + age * motion.wobbleRate) * 0.12f;
    const float birth = Smooth(age / 0.075f);
    const float fade = 1.0f - Smooth((age / lifetime - 0.82f) / 0.18f);
    result.opacity = birth * fade * std::exp(-result.depth * 0.20f) * 0.62f;
    return result;
}

struct SurfaceContact
{
    bool reached = false;
    float fraction = 1.0f;
    Point position{};
};

// Call with real dynamic heights at both endpoints, including wave time. This
// detects a falling crest exposing a rising bubble as well as bubble motion.
// The caller may substep at 1/30 s, validates wetness at the returned position,
// then consumes the particle once. Dry land produces no foam/ripple feedback.
inline SurfaceContact Contact(Point previous, Point position,
    float previousWater, float water, float previousRadius, float radius) noexcept
{
    SurfaceContact result;
    if (!Finite(previous) || !Finite(position) || !std::isfinite(previousWater) || !std::isfinite(water)) return result;
    const float before = previous.y + std::max(previousRadius, 0.0f) * 0.85f - previousWater;
    const float after = position.y + std::max(radius, 0.0f) * 0.85f - water;
    if (after < 0.0f) return result;
    result.reached = true;
    result.fraction = before < 0.0f && after > before ? std::clamp(-before / (after - before), 0.0f, 1.0f) : 0.0f;
    result.position = Add(previous, Scale(Sub(position, previous), result.fraction));
    result.position.y = previousWater + (water - previousWater) * result.fraction + kSurfaceOffset;
    return result;
}

struct Burst
{
    float foamWidth = 0.0f, rippleWidth = 0.0f, intensity = 0.0f;
};
inline Burst SurfaceBurst(float radius) noexcept
{
    const float width = std::clamp(radius * 7.0f, 0.20f, 0.95f);
    // Small, silent surface feedback can share the real landing accumulator.
    // It deliberately stays above that accumulator's minimum valid weight.
    return {width, width * 1.6f, std::clamp(radius * 0.85f, 0.035f, 0.12f)};
}
} // namespace ExplosionWaterBubbles
