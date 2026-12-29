#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

// One shot allocates a bounded set of delayed lobes in the existing explosion
// particle pool. No emitter retries, per-frame spawning or projectile binding.
namespace PirateCannonSmoke
{
using DirectX::XMFLOAT3;
constexpr int kPrimaryLobes = 4;
constexpr int kFullLobes = 14;
constexpr float kMaterialKind = 3.0f;
constexpr float kPi = 3.14159265358979323846f;

enum class Phase : std::uint8_t { None, Jet, Roll, Residual };
struct Motion
{
    Phase phase = Phase::None;
    XMFLOAT3 axis{0, 0, 1}, side{1, 0, 0}, up{0, 1, 0};
    float rollPhase = 0, rollRate = 0, rollRadius = 0;
    float drag = 0, rise = 0, windScale = 0;
};
struct Emission
{
    Motion motion;
    XMFLOAT3 position{}, velocity{};
    float age = 0, lifetime = 0, size = 0, rotation = 0, seed = 0;
    bool outer = false;
};
struct Appearance
{
    float radius = 0, axialStretch = 1, opacity = 0, roll = 0;
};

inline float Saturate(float value) noexcept { return std::clamp(value, 0.0f, 1.0f); }
inline float Smooth(float value) noexcept
{
    value = Saturate(value);
    return value * value * (3.0f - 2.0f * value);
}
inline XMFLOAT3 Add(XMFLOAT3 a, XMFLOAT3 b) noexcept { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline XMFLOAT3 Sub(XMFLOAT3 a, XMFLOAT3 b) noexcept { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline XMFLOAT3 Scale(XMFLOAT3 a, float s) noexcept { return {a.x*s, a.y*s, a.z*s}; }
inline float Dot(XMFLOAT3 a, XMFLOAT3 b) noexcept { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline XMFLOAT3 Cross(XMFLOAT3 a, XMFLOAT3 b) noexcept
{
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline XMFLOAT3 Unit(XMFLOAT3 value, XMFLOAT3 fallback) noexcept
{
    const float lengthSquared = Dot(value, value);
    return lengthSquared > 0.000001f && std::isfinite(lengthSquared)
        ? Scale(value, 1.0f/std::sqrt(lengthSquared)) : fallback;
}
inline float Random(std::uint32_t& seed) noexcept
{
    seed += 0x9E3779B9u;
    std::uint32_t value = seed;
    value = (value ^ (value >> 16)) * 0x21F0AAADu;
    value = (value ^ (value >> 15)) * 0x735A2D97u;
    value ^= value >> 15;
    return static_cast<float>(value >> 8) * (1.0f/16777216.0f);
}

// Slots 0..3 span every phase even when battle pressure removes every optional
// lobe. Make each accepted slot exactly once at the real cannon discharge.
inline Emission MakeEmission(int slot, std::uint32_t shotSeed,
    XMFLOAT3 muzzle, XMFLOAT3 direction, XMFLOAT3 shipVelocity) noexcept
{
    std::uint32_t seed = shotSeed ^ (static_cast<std::uint32_t>(slot)+1u)*0x85EBCA6Bu;
    const auto random = [&]() { return Random(seed); };
    Emission result;
    auto& motion = result.motion;
    motion.phase = slot == 0 ? Phase::Jet : slot == 1 ? Phase::Roll :
        slot == 2 ? Phase::Residual : slot == 3 ? Phase::Roll :
        (slot%3 == 0 ? Phase::Jet : slot%3 == 1 ? Phase::Roll : Phase::Residual);
    motion.axis = Unit(direction, {0, 0, 1});
    motion.side = Unit(Cross(std::abs(motion.axis.y) < 0.95f ? XMFLOAT3{0, 1, 0} : XMFLOAT3{1, 0, 0},
        motion.axis), {1, 0, 0});
    motion.up = Unit(Cross(motion.axis, motion.side), {0, 1, 0});
    motion.rollPhase = random()*2.0f*kPi;
    // The two protected roll lobes open on opposite sides of the plume.
    if (slot == 1 || slot == 3)
        motion.rollPhase = (slot == 1 ? 0.35f : 0.35f+kPi) + (random()-0.5f)*0.22f;
    const bool jet = motion.phase == Phase::Jet;
    const bool residual = motion.phase == Phase::Residual;
    const float delay = slot == 0 ? 0.0f : jet ? 0.012f+random()*0.060f :
        residual ? 0.13f+random()*0.11f : 0.035f+random()*0.075f;
    result.age = -delay;
    result.lifetime = jet ? 0.85f+random()*0.35f : residual ? 2.7f+random()*0.6f : 1.7f+random()*0.5f;
    result.size = jet ? 0.12f+random()*0.045f : residual ? 0.19f+random()*0.06f : 0.20f+random()*0.07f;
    result.rotation = random()*2.0f*kPi;
    result.seed = random()*997.0f;
    result.outer = !jet;
    motion.drag = jet ? 3.8f : residual ? 1.3f : 2.5f;
    motion.rise = residual ? 0.34f : 0.18f;
    motion.windScale = residual ? 1.6f : 1.15f;
    motion.rollRadius = jet ? 0.065f : residual ? 0.28f+random()*0.09f : 0.38f+random()*0.13f;
    motion.rollRate = (slot%2 ? -1.0f : 1.0f)*(residual ? 1.35f : 3.3f+random()*0.6f);
    const XMFLOAT3 radial = Add(Scale(motion.side, std::cos(motion.rollPhase)),
        Scale(motion.up, std::sin(motion.rollPhase)));
    // A short exhaust train inherits the firing ship's translation. After this
    // snapshot, all lobes stay in world space and never follow the gun/target.
    result.position = Add(Add(muzzle, Scale(motion.axis, 0.11f)),
        Add(Scale(shipVelocity, delay), Scale(radial, jet ? 0.015f : 0.035f)));
    const float forwardSpeed = jet ? 8.5f+random()*2.0f : residual ? 0.85f+random()*0.5f : 5.0f+random()*1.4f;
    result.velocity = Add(Scale(shipVelocity, 0.85f),
        Add(Scale(motion.axis, forwardSpeed), Scale(radial, jet ? 0.12f : 0.42f)));
    return result;
}

inline XMFLOAT3 CurlOffset(const Motion& motion, float age) noexcept
{
    const float t = std::max(age, 0.0f);
    const float envelope = (1.0f-std::exp(-t*3.0f))*std::exp(-t*0.24f);
    const float turn = t*motion.rollRate;
    const float angle = motion.rollPhase + t*0.24f;
    const XMFLOAT3 radial = Add(Scale(motion.side, std::cos(angle)), Scale(motion.up, std::sin(angle)));
    const float radius = motion.rollRadius*envelope;
    // Outer density rolls outward and back into the plume head; this is a
    // continuous displacement, not independent frame-wise velocity jitter.
    return Add(Scale(radial, radius*(0.85f+0.35f*std::sin(turn))),
        Scale(motion.axis, -radius*0.55f*(1.0f-std::cos(turn))));
}

// Call instead of generic smoke integration, after age advancement and the
// existing needsFirstFrame guard. A delayed lobe integrates only its live
// fraction; even a long frame never creates another particle or replays birth.
inline void Advance(const Motion& motion, float oldAge, float newAge,
    XMFLOAT3 windVelocity, XMFLOAT3& position, XMFLOAT3& velocity) noexcept
{
    if (motion.phase == Phase::None || newAge <= 0.0f || newAge <= oldAge) return;
    const float start = std::max(oldAge, 0.0f);
    const float dt = newAge-start;
    const float drag = std::max(motion.drag, 0.01f);
    const float damping = std::exp(-drag*dt);
    XMFLOAT3 target = Scale(windVelocity, motion.windScale);
    target.y += motion.rise;
    const XMFLOAT3 excess = Sub(velocity, target);
    // Exact solution for linear drag under this frame's wind. Large frames do
    // not lose the initial jet's displacement as end-velocity Euler would.
    position = Add(position, Add(Scale(target, dt), Scale(excess, (1.0f-damping)/drag)));
    position = Add(position, Sub(CurlOffset(motion, newAge), CurlOffset(motion, start)));
    velocity = Add(target, Scale(excess, damping));
}

inline Appearance Evaluate(const Motion& motion, float age, float lifetime, float size) noexcept
{
    Appearance result;
    if (motion.phase == Phase::None || age < 0.0f || lifetime <= 0.0f || age >= lifetime) return result;
    const bool jet = motion.phase == Phase::Jet;
    const bool residual = motion.phase == Phase::Residual;
    const float expansion = 1.0f-std::exp(-age*(jet ? 4.8f : residual ? 1.35f : 3.0f));
    result.radius = size*((jet ? 0.70f : 0.80f)+expansion*(jet ? 2.8f : residual ? 3.8f : 3.4f));
    result.axialStretch = 1.0f + (jet ? 2.5f : residual ? 0.1f : 0.65f)*std::exp(-age*6.0f);
    const float life = age/lifetime;
    const float fade = 1.0f-Smooth((life-(residual ? 0.30f : 0.42f))/(residual ? 0.70f : 0.58f));
    const float birth = jet ? 0.30f+0.70f*Smooth(age/0.035f) : Smooth(age/(residual ? 0.10f : 0.05f));
    result.opacity = birth*fade*(jet ? 0.90f : residual ? 0.42f : 0.70f);
    result.roll = motion.rollPhase + motion.rollRate*age*0.24f;
    return result;
}

// Local X follows the projected gun axis while the initial jet stretches.
// Looking down the bore foreshortens that stretch, avoiding a flat streak.
inline DirectX::XMMATRIX BillboardWorld(const Motion& motion, XMFLOAT3 position,
    XMFLOAT3 eye, const Appearance& appearance, float age) noexcept
{
    using namespace DirectX;
    const XMFLOAT3 normal = Unit(Sub(eye, position), {0, 0, -1});
    const XMFLOAT3 projection = Sub(motion.axis, Scale(normal, Dot(motion.axis, normal)));
    const float projectedLength = std::sqrt(std::max(0.0f, Dot(projection, projection)));
    const XMFLOAT3 fallback = Unit(Cross(std::abs(normal.y) < 0.95f ? XMFLOAT3{0, 1, 0} : XMFLOAT3{1, 0, 0},
        normal), {1, 0, 0});
    const XMFLOAT3 along = Unit(projection, fallback);
    const XMFLOAT3 across = Unit(Cross(normal, along), {0, 1, 0});
    const float roll = appearance.roll*Smooth((age-0.12f)/0.65f);
    const XMFLOAT3 right = Add(Scale(along, std::cos(roll)), Scale(across, std::sin(roll)));
    const XMFLOAT3 up = Sub(Scale(across, std::cos(roll)), Scale(along, std::sin(roll)));
    const XMMATRIX basis(XMLoadFloat3(&right), XMLoadFloat3(&up), XMLoadFloat3(&normal), XMVectorSet(0, 0, 0, 1));
    const float axialSize = appearance.radius*(1.0f+(appearance.axialStretch-1.0f)*projectedLength);
    return XMMatrixScaling(axialSize, appearance.radius, 1.0f)*basis*
        XMMatrixTranslation(position.x, position.y, position.z);
}
} // namespace PirateCannonSmoke
