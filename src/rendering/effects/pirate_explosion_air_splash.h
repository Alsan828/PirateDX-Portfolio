#pragma once

#include "pirate_explosion_water_event.h"
#include "pirate_explosion_water_landing.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

// Airborne splash only. Emit these slots once per real water event and use
// the existing explosion-particle pool; rendering never creates spray.
namespace ExplosionAirSplash
{
using Point = DirectX::XMFLOAT3;
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kGravity = 9.8f;
inline constexpr float kAppearanceTag = 512.0f;
inline constexpr int kFullCount = 32;
inline constexpr int kPrimaryCount = 8;
inline constexpr int kDropCount = 22;
inline constexpr int kMistCount = 10;
inline constexpr int kSplitChildCount = 2;
inline constexpr float kParentFadeSeconds = 0.10f;

// The shader's active classes are int(kind)-1: bead, ligament, spray, mist.
enum class Class : std::uint8_t { None, Bead, Ligament, Spray, Mist };
struct Motion
{
    Class kind = Class::None;
    bool splitConsumed = false;
    bool splitSucceeded = false;
    float splitAge = 0.0f;
    float stretch = 1.0f;
    float opacity = 1.0f;
    float aeration = 0.35f;
    float windResponse = 0.0f;
    // Larger body-contact strands retain proportional children. Ordinary
    // cannon water keeps its existing 0.10 m child cap byte-for-byte.
    float childSizeLimit = 0.10f;
    // Source-strength gain is carried through a split without applying it a
    // second time to the already authored parent opacity.
    float opacityGain = 1.0f;
    // A simulation-owned curl can release part-way through its own step.
    // The shared particle update consumes this once using its actual dt,
    // so clamped creature and ordinary-world steps cannot double-age a birth.
    float firstStepSeconds = -1.0f;
    // Ordinary water keeps its original contact recipe. Planing descendants
    // retain their source profile; secondary return spray ends silently.
    ExplosionWaterLanding::Profile landingProfile = ExplosionWaterLanding::Profile::Ordinary;
};
struct Input
{
    std::uint32_t seed = 1;
    float radius = 1.0f, yaw = 0.0f, pressure = 1.0f;
    Point surfaceAnchor{};
    ExplosionWaterContact contact;
};
inline int InitialCount(const Input& input) noexcept
{ return input.contact.kind == WaterImpactKind::BodyExit ? 16 : kFullCount; }
struct Emission
{
    Motion motion;
    Point position{}, velocity{}, shape{1.0f, 1.0f, 1.0f};
    float age = 0.0f, lifetime = 0.0f, size = 0.0f;
    float drag = 0.0f, gravity = kGravity, buoyancy = 0.0f;
    float rotation = 0.0f, angularVelocity = 0.0f, seed = 0.0f;
};

inline Point Add(Point a, Point b) noexcept { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Point Sub(Point a, Point b) noexcept { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Point Scale(Point a, float value) noexcept { return {a.x*value, a.y*value, a.z*value}; }
inline float Dot(Point a, Point b) noexcept { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Point Cross(Point a, Point b) noexcept
{
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline bool Finite(Point p) noexcept { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
inline Point Unit(Point value, Point fallback) noexcept
{
    const float squaredLength = Dot(value, value);
    return squaredLength > 0.000001f && std::isfinite(squaredLength)
        ? Scale(value, 1.0f/std::sqrt(squaredLength)) : fallback;
}
inline float Smooth(float value) noexcept
{
    const float t = std::clamp(value, 0.0f, 1.0f);
    return t*t*(3.0f-2.0f*t);
}
inline float Random(std::uint32_t seed, int slot, std::uint32_t channel) noexcept
{
    std::uint32_t bits = seed ^ (static_cast<std::uint32_t>(slot+1)*0x9e3779b9u) ^ (channel*0x85ebca6bu);
    bits ^= bits >> 16; bits *= 0x7feb352du;
    bits ^= bits >> 15; bits *= 0x846ca68bu; bits ^= bits >> 16;
    return static_cast<float>(bits & 0xffffffu) / 16777215.0f;
}
template<class Explosion>
inline Input FromExplosion(const Explosion& explosion) noexcept
{
    return {explosion.seed,
        std::isfinite(explosion.radius) ? std::max(0.05f, explosion.radius) : 0.05f,
        explosion.yaw, explosion.pressure, explosion.position, explosion.waterContact};
}
inline bool IsMistSlot(int slot) noexcept { return slot == 6 || slot == 7 || slot >= 24; }
inline bool IsMist(const Motion& motion) noexcept { return motion.kind == Class::Mist; }
inline int MaterialClass(const Motion& motion) noexcept
{
    return motion.kind == Class::None ? 0 : static_cast<int>(motion.kind)-1;
}

// Keep whole droplets alive for their physical flight. The undamped upward
// arc bounds ascent; a rest-start linear-drag descent is bounded by the sum
// of free-fall and terminal-speed times. Mist keeps its authored dissolve.
inline float FlightLifetime(float authored, float heightAboveWater, float verticalSpeed,
    float gravity, float drag, float buoyancy = 0.0f) noexcept
{
    const float acceleration = gravity - buoyancy;
    if (!std::isfinite(heightAboveWater) || !std::isfinite(verticalSpeed) ||
        !std::isfinite(acceleration) || !std::isfinite(drag) || acceleration <= 0.0001f)
        return authored;
    const float upward = std::max(verticalSpeed, 0.0f);
    const float peak = std::max(heightAboveWater, 0.0f) + upward * upward / (2.0f * acceleration);
    const float bound = upward / acceleration + std::sqrt(2.0f * peak / acceleration) +
        peak * std::max(drag, 0.0f) / acceleration + 0.25f;
    return std::isfinite(bound) ? std::max(authored, bound) : authored;
}

struct Profile
{
    Point heading{0.0f, 0.0f, 1.0f}, side{1.0f, 0.0f, 0.0f};
    float power = 1.0f, entryBias = 0.0f, delay = 0.0f, phase = 0.0f;
    bool entry = false, submerged = false;
};
inline Profile Describe(const Input& input) noexcept
{
    Profile result;
    result.entry = input.contact.kind == WaterImpactKind::CannonEntry;
    result.submerged = input.contact.kind == WaterImpactKind::SubmergedBlast;
    const Point incident = Finite(input.contact.incidentVelocity) ? input.contact.incidentVelocity : Point{};
    const float planarSpeed = std::hypot(incident.x, incident.z);
    const float speed = std::hypot(planarSpeed, incident.y);
    const float yaw = std::isfinite(input.yaw) ? input.yaw : 0.0f;
    result.heading = planarSpeed > 0.001f
        ? Point{incident.x/planarSpeed, 0.0f, incident.z/planarSpeed}
        : Point{std::sin(yaw), 0.0f, std::cos(yaw)};
    result.side = {result.heading.z, 0.0f, -result.heading.x};
    const float radius = std::isfinite(input.radius) ? std::max(input.radius, 0.05f) : 0.05f;
    const float pressure = std::isfinite(input.pressure) ? std::clamp(input.pressure, 0.35f, 2.0f) : 1.0f;
    const float depth = std::isfinite(input.contact.depth) ? std::max(input.contact.depth, 0.0f) : 0.0f;
    const float relativeDepth = result.submerged ? std::clamp(depth/radius, 0.0f, 3.0f) : 0.0f;
    const float entryEnergy = result.entry ? std::clamp(speed/34.0f, 0.72f, 1.18f) : 1.0f;
    result.power = std::sqrt(std::clamp(radius, 0.05f, 8.0f)*pressure) * entryEnergy /
        (1.0f + relativeDepth*0.10f);
    result.entryBias = result.entry ? planarSpeed/std::max(speed, 0.001f) : 0.0f;
    result.delay = result.submerged ? 0.065f + relativeDepth*0.075f : result.entry ? 0.005f : 0.020f;
    result.phase = Random(input.seed, 0, 61)*2.0f*kPi;
    return result;
}

// Water released from a real body edge has a surface normal, not the heading
// of an explosive charge. Entry redirects downward momentum into a half-fan;
// exit inherits only part of the already rising skin velocity, then falls.
inline Emission InitialBodyEmission(int slot, const Input& input) noexcept
{
    Emission result;
    if(slot < 0 || slot >= InitialCount(input))return result;
    const bool exiting = input.contact.kind == WaterImpactKind::BodyExit;
    const auto random = [&](std::uint32_t channel) { return Random(input.seed,slot,channel); };
    const float radius = std::isfinite(input.radius) ? std::max(input.radius,.05f) : .05f;
    const float yaw = std::isfinite(input.yaw) ? input.yaw : 0.0f;
    const Point normal{std::sin(yaw),0.0f,std::cos(yaw)};
    const Point side{normal.z,0.0f,-normal.x};
    const Point incident = Finite(input.contact.incidentVelocity) ? input.contact.incidentVelocity : Point{};
    const float waveSpeed = std::sqrt(kGravity*radius);
    const float down = std::max(0.0f,-incident.y);
    const float impact = std::clamp(down/std::max(waveSpeed,.1f),.35f,2.2f);
    const bool mist = IsMistSlot(slot);
    const int sourceIndex = mist ? (slot < 8 ? slot-6 : slot-22) : (slot < 6 ? slot : slot-2);
    constexpr float fan[6] = {-1.02f,-.58f,-.16f,.25f,.64f,1.05f};
    const int lane = mist && sourceIndex < 2 ? sourceIndex*5 : sourceIndex%6;
    const float angle = fan[lane]+(random(141)-.5f)*(exiting?.34f:.24f);
    const Point outward = Add(Scale(normal,std::cos(angle)),Scale(side,std::sin(angle)));
    const float spread = radius*(exiting ? .015f+random(142)*.045f : .03f+random(142)*.12f);
    result.position = Add(input.surfaceAnchor,Add(Scale(outward,spread),
        Scale(side,(random(143)-.5f)*radius*(exiting?.08f:.20f))));
    result.rotation = random(144)*2.0f*kPi;
    result.seed = random(145)*997.0f;
    Point inherited{incident.x*(exiting?.28f:.12f),0.0f,incident.z*(exiting?.28f:.12f)};
    const float inheritedPlanar = std::hypot(inherited.x,inherited.z);
    const float inheritedLimit = waveSpeed*(exiting?.65f:.45f);
    if(inheritedPlanar > inheritedLimit)inherited=Scale(inherited,inheritedLimit/inheritedPlanar);
    auto& motion=result.motion;
    motion.childSizeLimit=exiting?.22f:.28f;
    if(mist) {
        motion.kind=Class::Mist;motion.splitConsumed=true;
        motion.opacity=exiting ? .08f+random(146)*.07f :
            (slot<8?.18f:.10f)+random(146)*.09f;
        motion.aeration=exiting?.64f:.86f;
        motion.stretch=1.05f+random(147)*.40f;
        motion.windResponse=exiting?.80f:.68f;
        result.size=std::clamp(radius*(exiting?.11f+random(148)*.12f:.14f+random(148)*.10f),
            .05f,exiting?1.5f:2.4f);
        result.velocity=Add(Scale(outward,waveSpeed*(exiting?.12f:.30f)),Scale(inherited,.50f));
        result.velocity.y=exiting ? std::clamp(incident.y*.08f,-.6f,1.4f) :
            waveSpeed*(.24f+random(149)*.15f);
        result.position.y+=exiting?.015f:radius*.025f;
        result.age=exiting?0.0f:-(.035f+random(150)*(slot<8?.07f:.22f));
        result.gravity=.55f+random(151)*.25f;
        result.drag=1.25f+random(152)*.55f;
        result.lifetime=(exiting?.75f:1.1f)+random(153)*.50f;
        result.angularVelocity=(random(154)-.5f)*.22f;
    } else {
        motion.kind=sourceIndex<6 ? (sourceIndex%2==0?Class::Ligament:Class::Bead) :
            (sourceIndex%4==0?Class::Bead:Class::Spray);
        const bool ligament=motion.kind==Class::Ligament;
        const bool bead=motion.kind==Class::Bead;
        const float planar=waveSpeed*(exiting ? .14f+random(146)*.22f :
            (ligament?.43f:bead?.38f:.62f)+random(146)*.32f)*
            (exiting?1.0f:.85f+impact*.14f);
        result.velocity=Add(Scale(outward,planar),inherited);
        result.velocity.y=exiting ? std::clamp(incident.y*.24f,-waveSpeed*.35f,waveSpeed*.60f)+
            (random(147)-.5f)*.60f :
            waveSpeed*(.92f+impact*.28f)*(ligament?1.04f+random(147)*.25f:
                bead?.88f+random(147)*.28f:.68f+random(147)*.36f);
        result.size=ligament ? std::clamp(radius*(exiting?.035f+random(148)*.025f:
            .037f+random(148)*.025f),.025f,exiting?.28f:.35f) :
            bead ? std::clamp(radius*(exiting?.045f+random(148)*.035f:.050f+random(148)*.035f),
                .025f,exiting?.45f:.75f) :
            std::clamp(radius*(.008f+random(148)*.009f),.009f,exiting?.10f:.14f);
        result.position.y+=exiting?.015f:std::max(.03f,result.size*.55f);
        // A skin release is born now at its actual world-space point. It must
        // not wait at the abandoned body position before becoming visible.
        result.age=exiting?0.0f:-(.006f+sourceIndex*.004f+random(149)*.035f);
        result.lifetime=(exiting?1.35f:2.5f)+std::sqrt(radius)*.20f+random(150)*.40f;
        result.drag=ligament?.12f+random(151)*.08f:bead?.20f+random(151)*.14f:.60f+random(151)*.40f;
        motion.stretch=ligament?(exiting?6.0f:7.0f)+random(152)*3.0f:
            bead?1.35f+random(152)*.55f:2.2f+random(152)*1.8f;
        motion.opacity=ligament?(exiting?.76f:.92f):bead?(exiting?.75f:.89f):.58f;
        motion.aeration=exiting ? (ligament?.47f:bead?.22f:.55f) :
            (ligament?.70f:bead?.44f:.74f);
        motion.windResponse=ligament?.16f:bead?.24f:.60f;
        motion.splitAge=ligament?(exiting?.23f:.20f)+random(153)*.12f:0.0f;
        motion.splitConsumed=!ligament;
    }
    result.shape={1.0f,motion.stretch,1.0f};
    return result;
}

// Slots 0..7 always span six drop sources (three narrow jets, three large
// beads) and two restrained mist sources. Prefix budgeting keeps that group.
// Slots 8..23 add sixteen independent beads/fine spray; 24..31 add eight mist
// patches. The full 22+10 population matches the previous initial population.
inline Emission InitialEmission(int slot, const Input& input) noexcept
{
    if(input.contact.kind==WaterImpactKind::BodyEntry || input.contact.kind==WaterImpactKind::BodyExit)
        return InitialBodyEmission(slot,input);
    Emission result;
    if (slot < 0 || slot >= kFullCount) return result;
    const auto random = [&](std::uint32_t channel) { return Random(input.seed, slot, channel); };
    const auto profile = Describe(input);
    const float radius = std::isfinite(input.radius) ? std::max(input.radius, 0.05f) : 0.05f;
    const bool mist = IsMistSlot(slot);
    const int sourceIndex = mist ? (slot < 8 ? slot-6 : slot-22) : (slot < 6 ? slot : slot-2);
    const int lane = sourceIndex%6;
    constexpr float entryFan[6] = {-0.72f, 0.47f, 1.31f, -1.18f, 0.10f, 2.43f};
    const bool ribbon = input.contact.kind == WaterImpactKind::BeamRibbon;
    constexpr float ribbonFan[6] = {-1.14f,.82f,-.48f,1.21f,-.10f,.38f};
    const float angle = ribbon ? ribbonFan[lane]+(random(1)-.5f)*.40f : profile.entry
        ? entryFan[lane] + (random(1)-0.5f)*(mist ? 0.72f : 0.44f)
        : profile.phase + lane*2.39996323f + (random(1)-0.5f)*0.62f;
    const Point outward = Add(Scale(profile.heading, std::cos(angle)), Scale(profile.side, std::sin(angle)));
    const float spread = radius * (mist ? 0.045f+random(2)*0.10f : 0.035f+random(2)*0.18f);
    result.position = Add(input.surfaceAnchor, Scale(outward, spread));
    if(ribbon) {
        // The same bounded spray slots fill the already accepted wet strip;
        // no new emitter or circular band is introduced between blast rows.
        Point back=Finite(input.contact.ribbonBack)?input.contact.ribbonBack:Point{};
        back.y=0;
        const float length=std::hypot(back.x,back.z);
        if(length>radius*2.25f)back=Scale(back,radius*2.25f/length);
        result.position=Add(input.surfaceAnchor,Add(Scale(back,.08f+random(62)*.78f),
            Scale(profile.side,(random(63)-.5f)*radius*1.45f)));
    }
    result.rotation = random(3)*2.0f*kPi;
    result.seed = random(4)*997.0f;
    auto& motion = result.motion;
    if (mist)
    {
        motion.kind = Class::Mist;
        motion.splitConsumed = true;
        motion.opacity = (slot < 8 ? 0.22f : 0.12f) + random(5)*0.10f;
        motion.aeration = 0.76f+random(6)*0.18f;
        motion.stretch = 1.15f+random(7)*0.45f;
        motion.windResponse = 0.88f;
        result.size = std::clamp(radius*(slot < 8 ? 0.11f+random(8)*0.065f : 0.12f+random(8)*0.11f), 0.045f, 0.95f);
        result.position.y += std::max(0.025f, radius*0.035f);
        const float delay = profile.delay + (slot < 8 ? 0.055f+sourceIndex*0.055f : 0.18f+random(9)*0.34f);
        result.age = -delay;
        result.velocity = Add(Scale(outward, profile.power*(0.65f+random(10)*0.65f)),
            Scale(profile.heading, profile.entryBias*profile.power*0.55f));
        result.velocity.y = profile.power*(0.90f+random(11)*1.20f);
        result.gravity = 0.55f+random(12)*0.25f;
        result.drag = 1.2f+random(13)*0.55f;
        result.lifetime = (slot < 8 ? 1.0f : 0.75f)+random(14)*0.55f;
        result.angularVelocity = (random(15)-0.5f)*0.26f;
    }
    else
    {
        motion.kind = sourceIndex < 6 ? (sourceIndex%2 == 0 ? Class::Ligament : Class::Bead) :
            (sourceIndex%5 == 0 ? Class::Bead : Class::Spray);
        const bool ligament = motion.kind == Class::Ligament;
        const bool bead = motion.kind == Class::Bead;
        const float planarSpeed = (ligament ? 2.4f+random(5)*2.6f : bead ? 2.1f+random(5)*2.9f : 3.8f+random(5)*3.2f)*profile.power;
        result.velocity = Add(Scale(outward, planarSpeed),
            Scale(profile.heading, profile.entryBias*profile.power*(1.2f+random(6)*1.65f)));
        result.velocity.y = (ligament ? 5.6f+random(7)*2.3f : bead ? 4.8f+random(7)*2.2f : 3.5f+random(7)*3.5f)*profile.power;
        if (profile.entry) result.velocity.y *= 0.85f + (1.0f-profile.entryBias)*0.22f;
        if (profile.submerged) result.velocity.y *= 1.10f;
        result.size = ligament ? std::clamp(radius*(0.026f+random(8)*0.017f), 0.018f, 0.13f) :
            bead ? std::clamp(radius*(0.022f+random(8)*0.021f), 0.018f, 0.13f) :
            std::clamp(radius*(0.0075f+random(8)*0.010f), 0.007f, 0.045f);
        result.position.y += std::max(0.025f, result.size*0.70f);
        result.age = -(profile.delay + (sourceIndex < 6 ? sourceIndex*0.008f : 0.015f+random(9)*0.14f));
        result.lifetime = 2.1f + profile.power*0.45f + random(10)*0.35f;
        result.drag = ligament ? 0.12f+random(11)*0.10f : bead ? 0.20f+random(11)*0.18f : 0.65f+random(11)*0.50f;
        motion.stretch = ligament ? 6.5f+random(12)*4.5f : bead ? 1.35f+random(12)*0.75f : 2.4f+random(12)*2.6f;
        motion.opacity = ligament ? 0.88f+random(13)*0.10f : bead ? 0.82f+random(13)*0.13f : 0.55f+random(13)*0.22f;
        motion.aeration = ligament ? 0.48f+random(14)*0.20f : bead ? 0.16f+random(14)*0.20f : 0.58f+random(14)*0.20f;
        motion.windResponse = ligament ? 0.16f : bead ? 0.22f : 0.65f;
        motion.splitAge = ligament ? 0.17f+random(15)*0.11f : 0.0f;
        motion.splitConsumed = !ligament;
    }
    result.shape = {1.0f, motion.stretch, 1.0f};
    return result;
}

// One bounded slot shed from a real, already curled sheet edge. The caller
// supplies the exact tip and its world velocity at the tear; no second jet
// starts from the creature, and rendering cannot create or move this birth.
inline Emission PlaningEmission(int slot,Point anchor,Point launchVelocity,float yaw,
    float bodyLength,float strength,std::uint32_t seed) noexcept
{
    Emission result;
    if(slot<0 || slot>=8 || !Finite(anchor) || !Finite(launchVelocity) ||
        !std::isfinite(yaw) || !std::isfinite(bodyLength) || bodyLength<=0 ||
        !std::isfinite(strength) || strength<=0)return result;
    const auto random=[&](std::uint32_t channel){return Random(seed,slot,channel);};
    const float power=std::clamp(strength,0.0f,1.0f);
    const float sizeGain=.55f+.45f*power;
    const Point heading{std::sin(yaw),0.0f,std::cos(yaw)};
    const Point side{heading.z,0.0f,-heading.x};
    result.position=anchor;
    result.rotation=random(163)*2.0f*kPi;
    result.seed=random(164)*997.0f;
    auto& motion=result.motion;
    const bool mist=slot>=6;
    const bool ligament=slot==0 || slot==3;
    const bool bead=slot==1 || slot==4;
    motion.kind=mist?Class::Mist:ligament?Class::Ligament:bead?Class::Bead:Class::Spray;
    motion.childSizeLimit=.18f+.07f*power;
    motion.splitConsumed=!ligament;
    // Speed's smooth onset reaches exact zero; the first distance sample
    // above threshold must not suddenly reveal a full-strength group.
    const float presence=std::sqrt(power);
    motion.opacityGain=presence;
    motion.landingProfile=ExplosionWaterLanding::Profile::PlaningReturn;
    if(mist) {
        const float sizeNoise=random(165);
        const float previousSize=std::clamp(bodyLength*(.015f+sizeNoise*.010f)*(.75f+.25f*power),.45f,4.0f);
        result.size=std::clamp(bodyLength*(.019f+sizeNoise*.011f)*(.75f+.25f*power),.45f,4.8f);
        const float areaGain=(previousSize*previousSize)/(result.size*result.size);
        result.velocity=Add(Scale(launchVelocity,.16f+random(166)*.08f),
            Scale(side,(random(167)-.5f)*.80f));
        result.velocity.y*=.70f;
        result.gravity=.70f+random(168)*.25f;
        result.drag=1.35f+random(169)*.40f;
        result.buoyancy=.15f;
        result.lifetime=1.10f+random(170)*.70f;
        result.angularVelocity=(random(171)-.5f)*.20f;
        motion.stretch=1.10f+random(172)*.45f;
        // Cover a broader area with the same thin optical amount per birth,
        // rather than turning the longer-lived drift into a solid mist wall.
        motion.opacity=(.055f+random(173)*.045f)*presence*areaGain;
        motion.aeration=.78f+random(174)*.12f;
        motion.windResponse=.85f;
    } else {
        result.size=ligament?std::clamp(bodyLength*(.0012f+random(165)*.0012f)*sizeGain,.12f,.35f):
            bead?std::clamp(bodyLength*(.0015f+random(165)*.0015f)*sizeGain,.15f,.45f):
            std::clamp(bodyLength*(.00035f+random(165)*.00030f)*sizeGain,.025f,.12f);
        // Keep the material edge's inherited velocity. Small lateral tearing
        // separates the slots without replaying the original upward launch.
        result.velocity=Add(launchVelocity,Add(
            Scale(side,(random(167)-.5f)*std::sqrt(kGravity*bodyLength*.010f)*(ligament?.28f:.45f)),
            Scale(heading,(random(166)-.5f)*.55f)));
        result.velocity.y-=.10f+random(168)*(ligament?.20f:.50f);
        result.gravity=kGravity;
        result.drag=ligament?.12f+random(169)*.06f:
            bead?.20f+random(169)*.12f:.55f+random(169)*.35f;
        result.lifetime=(ligament?1.70f:bead?1.60f:1.25f)+random(170)*.45f;
        motion.stretch=ligament?8.0f+random(171)*3.0f:
            bead?1.25f+random(171)*.40f:2.1f+random(171)*.30f;
        motion.opacity=(ligament?.80f+random(172)*.10f:bead?.76f+random(172)*.12f:
            .50f+random(172)*.16f)*presence;
        motion.aeration=ligament?.65f+random(173)*.18f:bead?.25f+random(173)*.18f:.72f;
        motion.windResponse=ligament?.14f:bead?.22f:.55f;
        motion.splitAge=ligament?.22f+random(174)*.12f:0.0f;
    }
    result.shape={1.0f,motion.stretch,1.0f};
    return result;
}

// Existing water-body release keeps its exact root/head geometry and drag=0
// ballistic continuation. This marks only a later breakup event on that real
// material strand; no child position is predicted here.
inline Motion MakeDetachedMotion(std::uint32_t seed, int lane, float initialLength, float size,
    float childSizeLimit = 0.10f) noexcept
{
    Motion result;
    result.kind = Class::Ligament;
    result.stretch = std::clamp(initialLength/std::max(size, 0.001f), 1.0f, 18.0f);
    result.splitAge = 0.13f + Random(seed, lane, 81)*0.08f + std::clamp(initialLength, 0.0f, 2.0f)*0.04f;
    result.opacity = 0.96f;
    result.aeration = 0.64f+Random(seed, lane, 82)*0.12f;
    result.windResponse = 0.16f;
    result.childSizeLimit = std::isfinite(childSizeLimit) ? std::max(0.10f,childSizeLimit) : 0.10f;
    return result;
}
inline int ChildCount(const Motion& motion, float size) noexcept
{
    if (motion.kind != Class::Ligament || motion.splitAge <= 0.0f || size < 0.018f) return 0;
    return size >= 0.035f ? kSplitChildCount : 1;
}
inline float ParentPresence(const Motion& motion, float age) noexcept
{
    if (!motion.splitSucceeded || motion.splitAge <= 0.0f) return 1.0f;
    return 1.0f-Smooth((age-motion.splitAge)/kParentFadeSeconds);
}
inline float ParentEndAge(const Motion& motion) noexcept
{
    return motion.splitSucceeded && motion.splitAge > 0.0f
        ? motion.splitAge+kParentFadeSeconds : std::numeric_limits<float>::max();
}

// Invoke only at the actual split event, after advancing the parent to that
// age. Both children start at its exact world-space point with zero delay.
// Their small opposite side impulses open the real ligament into drops; no
// offset cloud is created and every child is terminal (no recursive split).
inline Emission SplitChild(const Motion& parentMotion, float parentSize,
    Point exactPosition, Point exactVelocity, std::uint32_t seed, int childIndex) noexcept
{
    Emission result;
    if (childIndex < 0 || childIndex >= kSplitChildCount) return result;
    const auto random = [&](std::uint32_t channel) { return Random(seed, childIndex, channel); };
    result.position = exactPosition;
    const Point axis = Unit(exactVelocity, {0.0f, 1.0f, 0.0f});
    const Point reference = std::abs(axis.y) < 0.92f ? Point{0.0f, 1.0f, 0.0f} : Point{1.0f, 0.0f, 0.0f};
    const Point side = Unit(Cross(axis, reference), {1.0f, 0.0f, 0.0f});
    const Point across = Unit(Cross(side, axis), {0.0f, 0.0f, 1.0f});
    const float sign = childIndex == 0 ? -1.0f : 1.0f;
    result.velocity = Add(exactVelocity, Add(Scale(side, sign*(0.55f+random(91)*0.65f)),
        Scale(across, (random(92)-0.5f)*0.45f)));
    const float childSizeLimit=std::isfinite(parentMotion.childSizeLimit)
        ?std::max(.10f,parentMotion.childSizeLimit):.10f;
    result.size = std::clamp(parentSize*(childIndex == 0 ? 0.62f : 0.38f), 0.008f, childSizeLimit);
    result.lifetime = 2.8f + std::clamp(std::max(exactVelocity.y, 0.0f)*0.08f, 0.0f, 1.2f);
    result.drag = childIndex == 0 ? 0.26f : 0.85f;
    result.rotation = random(93)*2.0f*kPi;
    result.seed = random(94)*997.0f;
    result.motion.kind = childIndex == 0 ? Class::Bead : Class::Spray;
    result.motion.splitConsumed = true;
    result.motion.stretch = childIndex == 0 ? 1.75f : 3.1f;
    const float opacityGain=std::isfinite(parentMotion.opacityGain)
        ?std::clamp(parentMotion.opacityGain,0.0f,1.0f):0.0f;
    result.motion.opacity = (childIndex == 0 ? 0.88f : 0.68f)*opacityGain;
    result.motion.opacityGain=opacityGain;
    result.motion.landingProfile=parentMotion.landingProfile;
    result.motion.aeration = std::clamp(parentMotion.aeration*(childIndex == 0 ? 0.65f : 1.05f), 0.0f, 1.0f);
    result.motion.windResponse = childIndex == 0 ? 0.28f : 0.72f;
    result.shape = {1.0f, result.motion.stretch, 1.0f};
    return result;
}

// Exact constant-force linear-drag step. Root substeps/contact handling owns
// the real water landing and can insert a split-age boundary between steps.
// In particular, a released primary strand with drag=0 retains the original
// analytic ballistic trajectory and cannot jump before its split event.
inline void Integrate(const Motion& motion, float dt, float gravity, float drag,
    float buoyancy, Point windVelocity, Point& position, Point& velocity) noexcept
{
    if (dt <= 0.0f || !std::isfinite(dt)) return;
    if (!Finite(windVelocity)) windVelocity = {};
    const float acceleration = buoyancy-gravity;
    if (drag <= 0.00001f)
    {
        position = Add(position, Scale(velocity, dt));
        position.y += acceleration*dt*dt*0.5f;
        velocity.y += acceleration*dt;
        return;
    }
    const float damping = std::exp(-drag*dt);
    Point target = Scale(windVelocity, std::clamp(motion.windResponse, 0.0f, 1.0f));
    target.y += acceleration/drag;
    const Point excess = Sub(velocity, target);
    position = Add(position, Add(Scale(target, dt), Scale(excess, (1.0f-damping)/drag)));
    velocity = Add(target, Scale(excess, damping));
}
} // namespace ExplosionAirSplash
