#pragma once

#include "pirate_explosion_air_splash.h"
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

// Pure appearance and UV-quad geometry. Rendering does not emit, split, move,
// or settle particles. Closed attached/released water segments keep their own
// existing 0..1 stream mesh; these helpers are for the later [-1,+1] cards.
namespace ExplosionAirSplashRender
{
using Point = DirectX::XMFLOAT3;

inline Point Add(Point a, Point b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point Sub(Point a, Point b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point Scale(Point a, float s) noexcept { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(Point a, Point b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Point Cross(Point a, Point b) noexcept
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Point Unit(Point value, Point fallback) noexcept
{
    const float squared = Dot(value, value);
    return squared > 0.000001f && std::isfinite(squared) ? Scale(value, 1.0f / std::sqrt(squared)) : fallback;
}
inline float Smooth(float value) noexcept
{
    const float t = std::clamp(value, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct Appearance
{
    // Half dimensions, because the actual card runs from -1 to +1.
    float radius = 0.0f, halfLength = 0.0f;
    float opacity = 0.0f, roll = 0.0f;
};

inline Appearance Evaluate(const ExplosionAirSplash::Motion& motion, float age,
    float lifetime, float size, float seed, bool inheritedSegment = false) noexcept
{
    using Kind = ExplosionAirSplash::Class;
    Appearance result;
    if (motion.kind == Kind::None || age < 0.0f || lifetime <= 0.0f || age >= lifetime || size <= 0.0f)
        return result;
    const bool mist = motion.kind == Kind::Mist;
    const bool ligament = motion.kind == Kind::Ligament;
    const bool fine = motion.kind == Kind::Spray;
    const float life = std::clamp(age / lifetime, 0.0f, 1.0f);
    const float fadeStart = mist ? 0.32f : 0.68f;
    const float fade = 1.0f - Smooth((life - fadeStart) / (1.0f - fadeStart));
    const float presence = ExplosionAirSplash::ParentPresence(motion, age);
    const float birth = inheritedSegment ? 1.0f : mist ? Smooth(age / 0.13f) : fine
        ? 0.10f + 0.90f * Smooth(age / 0.035f)
        : 0.28f + 0.72f * Smooth(age / 0.020f);
    result.opacity = std::clamp(motion.opacity, 0.0f, 1.0f) * birth * fade * presence;
    if (mist)
    {
        // Spread the remaining wet suspension while lowering its column
        // density. A growing card must not become a larger opaque smoke puff.
        const float expansion = 0.72f + 1.70f * (1.0f - std::exp(-age * 1.15f));
        result.radius = size * expansion;
        result.halfLength = result.radius * std::clamp(motion.stretch, 0.65f, 1.65f) * 0.76f;
        result.opacity *= std::pow(0.72f / expansion, 1.15f);
        result.roll = seed * 0.173f + age * 0.075f;
        return result;
    }
    // The emitter authors an actual initial shape. Speed never multiplies
    // this into an unlimited streak, and a bead stays close to its real size.
    const float initialAspect = std::clamp(motion.stretch, 1.0f, ligament ? 8.0f : fine ? 2.4f : 1.85f);
    const float release = 1.0f - Smooth(age / (ligament ? 0.34f : fine ? 0.18f : 0.24f));
    const float pulse = std::sin(seed * 0.117f + age * 7.0f) * 0.055f * std::exp(-age * 3.0f);
    result.radius = size * (1.0f + pulse);
    result.halfLength = result.radius * (1.0f + (initialAspect - 1.0f) * release);
    return result;
}

inline Appearance Evaluate(const ExplosionAirSplash::Motion& motion, float age,
    float lifetime, float size, Point velocity, float seed = 0.0f,
    bool inheritedSegment = false) noexcept
{
    // Velocity belongs to projection/geometry, never an opacity or size gain.
    (void)velocity;
    return Evaluate(motion, age, lifetime, size, seed, inheritedSegment);
}

struct CameraPlane
{
    Point normal{0, 0, -1}, right{1, 0, 0}, up{0, 1, 0};
};
inline CameraPlane Plane(Point position, Point eye) noexcept
{
    CameraPlane result;
    result.normal = Unit(Sub(eye, position), {0, 0, -1});
    const Point reference = std::abs(result.normal.y) < 0.97f ? Point{0, 1, 0} : Point{0, 0, 1};
    result.right = Unit(Cross(reference, result.normal), {1, 0, 0});
    result.up = Unit(Cross(result.normal, result.right), {0, 1, 0});
    return result;
}

// A positive-definite 2D stretch follows the projected velocity without
// choosing a signed eigenvector. Reversing up/down flight therefore cannot
// rotate the UVs by 180 degrees. Its rows may be non-orthogonal: the material
// must transform its virtual droplet normal with the cofactor matrix.
inline DirectX::XMMATRIX VelocityWorld(Point position, Point velocity,
    Point previousPosition, Point eye, const Appearance& appearance) noexcept
{
    using namespace DirectX;
    const auto plane = Plane(position, eye);
    const float squaredSpeed = std::max(0.0f, Dot(velocity, velocity));
    const float speed = std::sqrt(squaredSpeed);
    const Point direction = Unit(velocity, Unit(Sub(position, previousPosition), plane.up));
    const Point projected = Sub(direction, Scale(plane.normal, Dot(direction, plane.normal)));
    const float projectedLength = std::sqrt(std::max(0.0f, Dot(projected, projected)));
    const Point along = Unit(projected, plane.up);
    const float x = Dot(along, plane.right), y = Dot(along, plane.up);
    // Looking down the trajectory or passing through an almost stationary
    // apex makes the shape round, so an arbitrary fallback has no silhouette.
    const float projection = std::clamp(projectedLength, 0.0f, 1.0f) * Smooth(speed / 0.80f);
    const float radius = std::max(appearance.radius, 0.0001f);
    const float extension = std::max(0.0f, appearance.halfLength - radius) * projection;
    const Point row0 = Add(Scale(plane.right, radius + extension * x * x),
        Scale(plane.up, extension * x * y));
    const Point row1 = Add(Scale(plane.right, extension * x * y),
        Scale(plane.up, radius + extension * y * y));
    const Point row2 = Scale(plane.normal, radius);
    return XMMATRIX(XMLoadFloat3(&row0), XMLoadFloat3(&row1), XMLoadFloat3(&row2),
        XMVectorSet(position.x, position.y, position.z, 1.0f));
}

inline DirectX::XMMATRIX MistWorld(Point position, Point eye,
    const Appearance& appearance) noexcept
{
    using namespace DirectX;
    const auto plane = Plane(position, eye);
    const float sine = std::sin(appearance.roll), cosine = std::cos(appearance.roll);
    const Point right = Add(Scale(plane.right, cosine), Scale(plane.up, sine));
    const Point up = Add(Scale(plane.up, cosine), Scale(plane.right, -sine));
    const Point row0 = Scale(right, std::max(appearance.radius, 0.0001f));
    const Point row1 = Scale(up, std::max(appearance.halfLength, 0.0001f));
    const Point row2 = Scale(plane.normal, std::max(std::min(appearance.radius, appearance.halfLength), 0.0001f));
    return XMMATRIX(XMLoadFloat3(&row0), XMLoadFloat3(&row1), XMLoadFloat3(&row2),
        XMVectorSet(position.x, position.y, position.z, 1.0f));
}

inline DirectX::XMMATRIX World(const ExplosionAirSplash::Motion& motion,
    Point position, Point velocity, Point eye, const Appearance& appearance,
    float age = 0.0f, float seed = 0.0f) noexcept
{
    // Evaluate already owns continuous age/seed appearance; this wrapper has
    // no additional phase advance or per-frame random rotation.
    (void)age;
    (void)seed;
    return motion.kind == ExplosionAirSplash::Class::Mist
        ? MistWorld(position, eye, appearance)
        : VelocityWorld(position, velocity, position, eye, appearance);
}
} // namespace ExplosionAirSplashRender
