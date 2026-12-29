#pragma once

#include "pirate_explosion_water_event.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// One deterministic material trajectory is shared by the attached water and
// the simulation's detached drops. Rendering never creates particle births.
namespace ExplosionWaterMotion
{
inline constexpr int kCrownCount = 6;
inline constexpr int kColumnCount = 3;
inline constexpr int kLaneCount = kCrownCount + kColumnCount;
inline constexpr int kSegmentsPerLane = 3;
inline constexpr int kObjectCount = kCrownCount + kLaneCount * kSegmentsPerLane;
inline constexpr float kGravity = 9.8f;
inline constexpr float kPi = 3.14159265358979323846f;

using Point = DirectX::XMFLOAT3;
inline float Ease(float value)
{
    const float t = std::clamp(value, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float Random(std::uint32_t seed, int lane, std::uint32_t channel)
{
    std::uint32_t bits = seed ^ (static_cast<std::uint32_t>(lane + 1) * 0x9e3779b9u) ^ (channel * 0x85ebca6bu);
    bits ^= bits >> 16; bits *= 0x7feb352du;
    bits ^= bits >> 15; bits *= 0x846ca68bu; bits ^= bits >> 16;
    return static_cast<float>(bits & 0xffffffu) / 16777215.0f;
}

struct Input
{
    std::uint32_t seed = 1;
    float radius = 1.0f, yaw = 0.0f;
    ExplosionWaterContact contact;
};
template<class Explosion>
inline Input FromExplosion(const Explosion& explosion)
{
    return {explosion.seed, std::max(0.05f, explosion.radius), explosion.yaw, explosion.waterContact};
}

struct Lane
{
    Point root{}, launchVelocity{}, acceleration{};
    float yaw = 0.0f, launchAge = 0.0f, detachAge = 0.0f;
    float retractDuration = 0.0f, width = 0.0f;
    // Positive only for the beam's overlapping directional membranes. Other
    // impacts retain their original crown dimensions in the render producer.
    float sheetWidth = 0.0f, sheetDepth = 0.0f;
    bool column = false;
};

// A surface beam tears up a connected corridor, not six azimuths around an
// empty centre. Three longitudinal stations each carry two overlapping water
// sheets; their irregular lips use the ordinary release/landing trajectory.
inline Lane DescribeBeamLane(const Input& input, int index)
{
    Lane lane;
    lane.column = index >= kCrownCount;
    const float radius = std::isfinite(input.radius) ? std::clamp(input.radius, .05f, 64.0f) : .05f;
    const float yaw = std::isfinite(input.yaw) ? input.yaw : 0.0f;
    Point forward{std::sin(yaw), 0.0f, std::cos(yaw)};
    Point back = input.contact.ribbonBack;
    float linkLength = std::hypot(back.x, back.z);
    if (!std::isfinite(linkLength) || linkLength < .001f)
    {
        // A single first contact is still a full directional upheaval. This
        // local tail does not invent a parent or advance the attack footprint.
        linkLength = radius * .80f;
        back = {-forward.x * linkLength, 0.0f, -forward.z * linkLength};
    }
    else
    {
        const float limitedLength = std::min(linkLength, radius * 2.20f);
        forward = {-back.x / linkLength, 0.0f, -back.z / linkLength};
        back = {-forward.x * limitedLength, 0.0f, -forward.z * limitedLength};
        linkLength = limitedLength;
    }
    const Point right{forward.z, 0.0f, -forward.x};
    const float phase = Random(input.seed, index, 181);
    const float sidePhase = Random(input.seed, index, 182);
    const float timeScale = std::clamp(std::sqrt(radius / 2.0f), .15f, 1.65f);
    const int station = lane.column ? index - kCrownCount : index / 2;
    constexpr float sheetStations[3] = {.08f, .49f, .90f};
    constexpr float coreStations[3] = {.25f, .60f, .92f};
    constexpr float coreAcross[3] = {-.22f, .14f, -.06f};
    const float progress = (lane.column ? coreStations[station] : sheetStations[station]) +
        (phase - .5f) * .025f;
    const float across = radius * (lane.column ? coreAcross[station] + (sidePhase - .5f) * .12f :
        ((index & 1) ? 1.0f : -1.0f) * (.30f + sidePhase * .04f));
    lane.root = {back.x * (1.0f - progress) + right.x * across, 0.0f,
        back.z * (1.0f - progress) + right.z * across};
    lane.yaw = std::atan2(forward.x, forward.z) + (sidePhase - .5f) * (lane.column ? .52f : .20f);
    const Point out{std::sin(lane.yaw), 0.0f, std::cos(lane.yaw)};
    const float speed = radius / timeScale * (lane.column ? .13f : .30f) * (.84f + phase * .30f);
    const float peakHeight = radius * (lane.column ? 1.35f + phase * .46f : .78f + phase * .35f);
    lane.launchVelocity = {out.x * speed, std::sqrt(2.0f * kGravity * peakHeight), out.z * speed};
    const float curl = radius / (timeScale * timeScale) * (lane.column ? .13f : .62f);
    lane.acceleration = {out.x * curl, -kGravity, out.z * curl};
    lane.launchAge = .015f + timeScale * (phase * .018f + station * .012f);
    lane.detachAge = lane.launchAge + timeScale * (lane.column ? .56f + phase * .13f : .44f + phase * .13f);
    lane.retractDuration = timeScale * (lane.column ? .27f : .29f);
    lane.width = radius * (lane.column ? .13f : .09f) * (.86f + sidePhase * .25f);
    if (!lane.column)
    {
        // A pair spans about 2R across the corridor. The local mesh reaches
        // only about .7 of its Z scale, so depth explicitly covers the gap
        // between stations even for the centre branch's 1.85R parent link.
        lane.sheetWidth = radius * (1.32f + phase * .16f);
        lane.sheetDepth = (linkLength * .48f + radius * .38f) * (1.49f + sidePhase * .32f);
    }
    return lane;
}

// A body displaces water at its exposed edge, rather than opening a circular
// charge cavity. Keep the same attached/released trajectory and breakup mesh,
// but place all lanes in the outward half-plane of the real contact normal.
inline Lane DescribeBodyEntryLane(const Input& input, int index)
{
    Lane lane;
    lane.column = index >= kCrownCount;
    const float radius = std::max(input.radius, 0.05f);
    const float phase = Random(input.seed, index, 131);
    const float sidePhase = Random(input.seed, index, 132);
    const float timeScale = std::clamp(std::sqrt(radius / 3.0f), 0.35f, 1.95f);
    const float waveSpeed = std::sqrt(kGravity * radius);
    const auto incident = input.contact.incidentVelocity;
    const float down = std::isfinite(incident.y) ? std::max(0.0f, -incident.y) : 0.0f;
    const float impact = std::clamp(down / std::max(waveSpeed, 0.1f), 0.45f, 2.2f);
    constexpr float crownAngles[kCrownCount] = {-1.03f,-.61f,-.19f,.24f,.65f,1.07f};
    constexpr float columnAngles[kColumnCount] = {-.69f,.08f,.77f};
    constexpr float crownRoots[kCrownCount] = {-.28f,-.17f,-.05f,.08f,.21f,.32f};
    constexpr float columnRoots[kColumnCount] = {-.20f,.02f,.24f};
    const int local = lane.column ? index - kCrownCount : index;
    const float angle = lane.column ? columnAngles[local] : crownAngles[local];
    const float across = lane.column ? columnRoots[local] : crownRoots[local];
    lane.yaw = input.yaw + angle + (sidePhase - 0.5f) * 0.20f;
    const Point normal{std::sin(input.yaw), 0.0f, std::cos(input.yaw)};
    const Point tangent{normal.z, 0.0f, -normal.x};
    const Point outward{std::sin(lane.yaw), 0.0f, std::cos(lane.yaw)};
    lane.root = {radius * (normal.x * .06f + tangent.x * (across + (phase-.5f)*.045f)), 0.0f,
        radius * (normal.z * .06f + tangent.z * (across + (phase-.5f)*.045f))};
    const float peakHeight = radius * (lane.column ? 1.20f : .78f) *
        (.67f + impact * .29f) * (.80f + phase * .32f);
    const float spreadSpeed = waveSpeed * (lane.column ? .31f : .60f) *
        (.82f + sidePhase * .36f) * (.82f + impact * .12f);
    Point inherited{std::isfinite(incident.x) ? incident.x * .10f : 0.0f, 0.0f,
        std::isfinite(incident.z) ? incident.z * .10f : 0.0f};
    const float inheritedSpeed = std::hypot(inherited.x, inherited.z);
    const float inheritedLimit = waveSpeed * .45f;
    if(inheritedSpeed > inheritedLimit) {
        inherited.x *= inheritedLimit / inheritedSpeed;
        inherited.z *= inheritedLimit / inheritedSpeed;
    }
    lane.launchVelocity = {outward.x * spreadSpeed + inherited.x,
        std::sqrt(2.0f * kGravity * peakHeight), outward.z * spreadSpeed + inherited.z};
    const float curl = radius / (timeScale * timeScale) * (lane.column ? .14f : .80f);
    lane.acceleration = {outward.x * curl, -kGravity, outward.z * curl};
    lane.launchAge = .010f + timeScale * (lane.column ? .025f + phase * .035f : phase * .065f);
    lane.detachAge = lane.launchAge + timeScale * (lane.column ? .55f + phase * .14f : .39f + phase * .15f);
    lane.retractDuration = timeScale * (lane.column ? .31f : .28f);
    lane.width = radius * (lane.column ? .16f : .11f) * (.82f + sidePhase * .26f);
    return lane;
}

inline Lane DescribeLane(const Input& input, int index)
{
    if(input.contact.kind == WaterImpactKind::BeamRibbon)return DescribeBeamLane(input,index);
    if(input.contact.kind == WaterImpactKind::BodyEntry)return DescribeBodyEntryLane(input,index);
    Lane lane;
    lane.column = index >= kCrownCount;
    const bool entry = input.contact.kind == WaterImpactKind::CannonEntry;
    const bool submerged = input.contact.kind == WaterImpactKind::SubmergedBlast;
    const float radius = input.radius;
    const float timeScale = std::clamp(std::sqrt(radius / 2.0f), 0.15f, 1.65f);
    const float depth = submerged ? std::clamp(input.contact.depth / radius, 0.0f, 3.0f) : 0.0f;
    const float phase = Random(input.seed, index, 11);
    const float sidePhase = Random(input.seed, index, 12);
    const int radialIndex = lane.column ? index - kCrownCount : index;
    lane.yaw = input.yaw + radialIndex * (2.0f * kPi / (lane.column ? kColumnCount : kCrownCount)) +
        (sidePhase - 0.5f) * (lane.column ? 0.8f : 0.34f);
    const Point radial{std::sin(lane.yaw), 0.0f, std::cos(lane.yaw)};
    const float incidentPlanar = std::hypot(input.contact.incidentVelocity.x, input.contact.incidentVelocity.z);
    const Point heading = incidentPlanar > 0.001f
        ? Point{input.contact.incidentVelocity.x / incidentPlanar, 0.0f, input.contact.incidentVelocity.z / incidentPlanar}
        : Point{std::sin(input.yaw), 0.0f, std::cos(input.yaw)};
    const float incidentSpeed = std::hypot(incidentPlanar, input.contact.incidentVelocity.y);
    const float obliqueness = incidentPlanar / std::max(incidentSpeed, 0.001f);
    const float directional = entry ? obliqueness * (radial.x * heading.x + radial.z * heading.z) : 0.0f;
    const float entryEnergy = entry ? std::clamp(incidentSpeed / 34.0f, 0.72f, 1.22f) : 1.0f;
    const float peakHeight = radius * entryEnergy *
        (lane.column ? (entry ? 2.05f : submerged ? 2.30f : 1.92f) : (entry ? 0.82f : submerged ? 1.12f : 0.96f)) *
        (0.78f + phase * 0.35f + directional * 0.18f) / (1.0f + depth * 0.12f);
    const float spread = radius * (lane.column ? 0.08f : 0.16f) * (0.85f + sidePhase * 0.30f);
    lane.root = {radial.x * spread, 0.0f, radial.z * spread};
    const float forwardSpeed = entry ? radius / timeScale * obliqueness * (lane.column ? 0.34f : 0.45f) : 0.0f;
    const float radialSpeed = radius / timeScale * (lane.column ? 0.16f : 0.69f) *
        (0.76f + phase * 0.40f + directional * 0.20f) * (1.0f + depth * 0.10f);
    lane.launchVelocity = {radial.x * radialSpeed + heading.x * forwardSpeed,
        std::sqrt(2.0f * kGravity * peakHeight), radial.z * radialSpeed + heading.z * forwardSpeed};
    // The outer lip accelerates outward as the sheet rolls over. At detachment
    // this acceleration stops; position and first derivative remain continuous.
    const float curl = radius / (timeScale * timeScale) * (lane.column ? 0.20f : 1.45f);
    lane.acceleration = {radial.x * curl, -kGravity, radial.z * curl};
    lane.launchAge = (entry ? 0.012f : submerged ? 0.065f + depth * 0.065f : 0.025f) +
        timeScale * (lane.column ? 0.012f + phase * 0.025f : phase * 0.055f);
    lane.detachAge = lane.launchAge + timeScale * (lane.column ? 0.52f + phase * 0.13f : 0.32f + phase * 0.16f);
    lane.retractDuration = timeScale * (lane.column ? 0.25f : 0.22f);
    lane.width = radius * (lane.column ? 0.145f : 0.085f) * (0.82f + sidePhase * 0.30f);
    return lane;
}

struct KinematicSample { Point offset{}, velocity{}; };
inline KinematicSample Tip(const Lane& lane, float age)
{
    const float attachedTime = std::clamp(age - lane.launchAge, 0.0f, lane.detachAge - lane.launchAge);
    KinematicSample sample;
    sample.offset = {lane.root.x + lane.launchVelocity.x * attachedTime + lane.acceleration.x * attachedTime * attachedTime * 0.5f,
        lane.launchVelocity.y * attachedTime - kGravity * attachedTime * attachedTime * 0.5f,
        lane.root.z + lane.launchVelocity.z * attachedTime + lane.acceleration.z * attachedTime * attachedTime * 0.5f};
    sample.velocity = {lane.launchVelocity.x + lane.acceleration.x * attachedTime,
        lane.launchVelocity.y - kGravity * attachedTime, lane.launchVelocity.z + lane.acceleration.z * attachedTime};
    const float detachedTime = std::max(0.0f, age - lane.detachAge);
    sample.offset.x += sample.velocity.x * detachedTime;
    sample.offset.y += sample.velocity.y * detachedTime - kGravity * detachedTime * detachedTime * 0.5f;
    sample.offset.z += sample.velocity.z * detachedTime;
    sample.velocity.y -= kGravity * detachedTime;
    return sample;
}

inline float Visibility(const Lane& lane, float age)
{
    return Ease((age - lane.launchAge) / 0.045f) *
        (1.0f - Ease((age - lane.detachAge) / lane.retractDuration));
}
inline float Neck(const Lane& lane, float age)
{
    const float duration = lane.detachAge - lane.launchAge;
    return Ease((age - lane.launchAge - duration * 0.45f) / (duration * 0.55f));
}

// u follows the attached body from its wet root to the exact outgoing tip.
// The rooted lower sheet bends first, then the neck drains back after release.
inline Point AttachedPoint(const Lane& lane, float age, float u)
{
    const auto tip = Tip(lane, age);
    const float retract = Ease((age - lane.detachAge) / lane.retractDuration);
    const float s = std::clamp(u, 0.0f, 1.0f) * (1.0f - retract * 0.76f);
    const float curve = lane.column ? s * (0.58f + s * 0.42f) : s * s;
    const float lift = lane.column ? s : std::sin(s * kPi * 0.5f);
    return {lane.root.x + (tip.offset.x - lane.root.x) * curve,
        std::max(0.0f, tip.offset.y) * lift * (1.0f - retract * 0.40f),
        lane.root.z + (tip.offset.z - lane.root.z) * curve};
}

struct SegmentSample
{
    Point begin{}, end{}, direction{0.0f, 1.0f, 0.0f};
    float length = 0.0f, width = 0.0f;
};
inline SegmentSample Segment(const Lane& lane, float age, int segment)
{
    const float u0 = std::max(0.0f, static_cast<float>(segment) / kSegmentsPerLane - 0.07f);
    const float u1 = std::min(1.0f, static_cast<float>(segment + 1) / kSegmentsPerLane + 0.07f);
    SegmentSample sample;
    sample.begin = AttachedPoint(lane, age, u0);
    sample.end = AttachedPoint(lane, age, u1);
    const Point delta{sample.end.x - sample.begin.x, sample.end.y - sample.begin.y, sample.end.z - sample.begin.z};
    sample.length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (sample.length > 0.000001f)
        sample.direction = {delta.x / sample.length, delta.y / sample.length, delta.z / sample.length};
    // This is the same world-width control used for the closed stream mesh;
    // its local 0.84 span is accounted for only when constructing its matrix.
    sample.width = lane.width * (1.10f - u0 * 0.24f) *
        (1.0f - Neck(lane, age) * Ease((u0 - 0.08f) / 0.68f) * 0.70f);
    return sample;
}

struct BreakupSample
{
    float age = 0.0f, width = 0.0f;
    Point offset{}, velocity{}, direction{0.0f, 1.0f, 0.0f};
    float length = 0.0f;
};
inline BreakupSample Breakup(const Input& input, int index)
{
    const auto lane = DescribeLane(input, index);
    const auto tip = Tip(lane, lane.detachAge);
    const auto segment = Segment(lane, lane.detachAge, kSegmentsPerLane - 1);
    // The released particle is anchored at the outgoing HEAD. Its mesh root
    // is head - direction * length, exactly the former segment's begin point.
    return {lane.detachAge, segment.width, segment.end, tip.velocity, segment.direction, segment.length};
}

inline float CollapseAge(const Input& input)
{
    // The heavy central core falls back first; detached edge drops produce
    // their own real landing feedback in the existing aggregation system.
    float collapse = 0.0f;
    for (int index = kCrownCount; index < kLaneCount; ++index)
    {
        const auto core = DescribeLane(input, index);
        collapse = std::max(collapse, core.detachAge + core.retractDuration);
    }
    return collapse;
}
} // namespace ExplosionWaterMotion
