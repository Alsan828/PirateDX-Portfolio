#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include "gameplay/progression/pirate_progression_contract.h"

// Pure deterministic geometry/content contract. No renderer, save or reward state.
namespace PirateExploration
{
constexpr uint32_t kGeneratorVersion = 2;
constexpr uint32_t kReferenceSeed = 0x4d415031u;
constexpr float kReferenceRadius = 35.0f;
constexpr float kPi = 3.14159265358979323846f;
struct Point { float x = 0, z = 0; };
enum class Template : uint8_t { CoveA, CrescentB, RidgeC };
enum class SlotKind : uint8_t { Landing, Landmark, Encounter, PlantPatch, Cover, Return };
struct Slot
{
    uint32_t localId = 0; // Semantic identity, never vector order or floating point position.
    SlotKind kind = SlotKind::Landing;
    Point position{};
    float clearance = 2.0f;
};
struct Route { uint32_t from = 0, to = 0; float halfWidth = 2.5f; };
struct Island
{
    Template theme = Template::CoveA;
    uint32_t seed = 0;
    float scale = 1, rotation = 0, bend = 0, bayWidth = 0.4f;
    float phase = 0, referenceArea = 0;
    std::array<Slot, 12> slots{};
    std::array<Route, 12> routes{};
};
inline uint32_t Mix(uint32_t value)
{
    value ^= value >> 16; value *= 0x7feb352du;
    value ^= value >> 15; value *= 0x846ca68bu;
    return value ^ (value >> 16);
}
inline float Random(uint32_t seed, uint32_t channel)
{ return static_cast<float>(Mix(seed ^ channel) >> 8) / 16777216.0f; }
inline float Smooth(float t)
{ t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
inline float RawCoast(const Island& island, float angle)
{
    const float a = angle - island.rotation;
    const float delta = std::atan2(std::sin(a), std::cos(a));
    const float bay = std::exp(-delta * delta / (island.bayWidth * island.bayWidth));
    return 1.0f + 0.13f * std::cos(a * 2.0f + island.bend) +
        0.075f * std::sin(a * 3.0f + island.phase) +
        0.025f * std::cos(a * 5.0f - island.phase) -
        (island.theme==Template::CrescentB ? .34f : .18f) * bay;
}
inline float Coast(const Island& island, float angle)
{ return island.scale * RawCoast(island, angle); }
inline Point Polar(const Island& island, float angle, float ratio)
{
    const float r = Coast(island, angle) * ratio;
    return {std::cos(angle) * r, std::sin(angle) * r};
}
inline float Height(const Island& island, Point p)
{
    const float distance = std::hypot(p.x, p.z);
    const float edge = distance / Coast(island, std::atan2(p.z, p.x));
    if (edge > 1.0f)
        return -3.0f * Smooth((edge - 1.0f) / 0.32f);
    // Vertical scale stays human-sized as horizontal area grows. Smooth analytic
    // hills avoid high frequency vertex noise and leave a continuous return loop.
    const float c = std::cos(island.rotation), s = std::sin(island.rotation);
    const float x = (p.x * c + p.z * s) / island.scale;
    const float z = (-p.x * s + p.z * c) / island.scale;
    const float hill = (island.theme==Template::RidgeC ? 6.f : 4.f) * std::exp(-((x + 0.32f) * (x + 0.32f) * 4.0f +
        (z - island.bend * 0.25f) * (z - island.bend * 0.25f) * 3.0f));
    const float interior = 0.5f + hill;
    return interior * (1.0f - Smooth((edge - 0.78f) / 0.22f));
}
inline float BoundsRadius(const Island& island) { return island.scale * 1.23f; }
inline float EdgeDistance(const Island& island, Point focus)
{ return std::max(0.0f, std::hypot(focus.x, focus.z) - BoundsRadius(island)); }
inline float DistanceToSegment(Point p, Point a, Point b)
{
    const float x = b.x - a.x, z = b.z - a.z, length = x*x + z*z;
    const float t = length > 0 ? std::clamp(((p.x-a.x)*x+(p.z-a.z)*z)/length,0.f,1.f) : 0;
    return std::hypot(p.x-a.x-t*x,p.z-a.z-t*z);
}

inline const Slot* FindSlot(const Island& island, uint32_t id)
{
    for (const auto& slot : island.slots) if (slot.localId == id) return &slot;
    return nullptr;
}

inline Island Generate(uint32_t seed, float baselineLandArea, Template theme=Template::CoveA)
{
    if (!std::isfinite(baselineLandArea) || baselineLandArea <= 0)
        throw std::invalid_argument("exploration baseline area must be positive");
    Island island;
    island.theme=theme;
    island.seed = seed;
    island.referenceArea = baselineLandArea;
    island.rotation = Random(seed, 0x10u) * 2.0f * kPi;
    island.bend = (Random(seed, 0x20u) - 0.5f) * 1.5f;
    island.phase = Random(seed, 0x30u) * 2.0f * kPi;
    island.bayWidth = 0.32f + Random(seed, 0x40u) * 0.30f;
    double integral = 0;
    constexpr int samples = 2048;
    for (int i = 0; i < samples; ++i)
    {
        const float r = RawCoast(island, (i + 0.5f) * (2.0f * kPi / samples));
        integral += static_cast<double>(r) * r;
    }
    island.scale = static_cast<float>(std::sqrt(5.0 * baselineLandArea /
        (integral * kPi / samples)));
    const float a = island.rotation, side = Random(seed, 0x50u) < 0.5f ? -1.0f : 1.0f;
    // Positions/topology bend and mirror independently of the coastline channel.
    const float detour = 0.85f + 0.45f * Random(seed, 0x60u);
    const auto slot = [&](size_t n, uint32_t id, SlotKind kind, float angle, float ratio, float clearance)
    { island.slots[n] = {id, kind, Polar(island, angle, ratio), clearance}; };
    slot(0, 1, SlotKind::Landing, a, .86f, 4.f);
    slot(1, 2, SlotKind::Landing, a + side * 1.0f, .86f, 4.f);
    slot(2, 3, SlotKind::Return, a + side * .38f, .55f, 3.f);
    slot(3, 4, SlotKind::Encounter, a + kPi, .28f, 7.f);
    slot(4, 5, SlotKind::Landmark, a + kPi + island.bend, .64f, 3.f);
    slot(5, 6, SlotKind::Return, a - side * detour, .57f, 3.f);
    slot(6, 7, SlotKind::PlantPatch, a + side * 1.65f, .63f, 3.f);
    slot(7, 8, SlotKind::PlantPatch, a - side * 1.8f, .64f, 3.f);
    slot(8, 9, SlotKind::Cover, a - side * .8f, .35f, 2.f);
    slot(9, 10, SlotKind::Cover, a - side * 1.6f, .38f, 2.f);
    slot(10, 11, SlotKind::Return, a + side * 1.65f, .42f, 3.f);
    slot(11, 12, SlotKind::Return, a - side * 2.1f, .44f, 3.f);
    island.routes = {{{1,3,3.f},{2,3,3.f},{3,4,3.f},{4,5,2.5f},
        {3,11,2.5f},{11,7,2.5f},{11,4,2.5f},{1,6,2.5f},
        {6,12,2.5f},{12,8,2.5f},{12,5,2.5f},{12,4,2.5f}}};
    // Bounded deterministic search for physical cover clear of every route and
    // semantic target. A box's circumscribed footprint plus actor radius is used.
    for(size_t index=8;index<=9;++index)
    {
        const Point preferred=island.slots[index].position;
        bool found=false;
        for(int attempt=0;attempt<256 && !found;++attempt)
        {
            const float theta=attempt * 2.39996323f;
            const float offset=std::sqrt(static_cast<float>(attempt))*1.2f;
            const Point p{preferred.x+std::cos(theta)*offset,preferred.z+std::sin(theta)*offset};
            if(std::hypot(p.x,p.z)>Coast(island,std::atan2(p.z,p.x))*.75f) continue;
            bool clear=true;
            for(const auto& edge:island.routes)
            {
                const auto* fromSlot=FindSlot(island,edge.from);const auto* toSlot=FindSlot(island,edge.to);
                if(!fromSlot || !toSlot) throw std::runtime_error("invalid route endpoint identity");
                const Point from=fromSlot->position,to=toSlot->position;
                if(DistanceToSegment(p,from,to)<edge.halfWidth+2.2f) {clear=false;break;}
            }
            for(size_t n=0;n<island.slots.size() && clear;++n)
            {
                if(n==index || (n==9 && index==8)) continue;
                const auto& other=island.slots[n];
                if(std::hypot(p.x-other.position.x,p.z-other.position.z)<other.clearance+2.2f)clear=false;
            }
            if(clear) {island.slots[index].position=p;found=true;}
        }
        if(!found) throw std::runtime_error("sample cover constraint failed; layout rejected");
    }
    return island;
}
constexpr uint64_t kSampleIslandId = 0x4d41500000000001ull;
inline PirateProgression::PlaceId Place(uint32_t worldSeed, uint64_t stableIsland, uint64_t site=0)
{
    if(stableIsland==0) throw std::invalid_argument("island identity must be assigned");
    return {worldSeed,kGeneratorVersion,stableIsland,site};
}
inline bool RouteKeepout(const Island& island, Point p, float padding)
{
    for (const auto& edge : island.routes)
    {
        const auto* a = FindSlot(island, edge.from); const auto* b = FindSlot(island, edge.to);
        if (a && b && DistanceToSegment(p,a->position,b->position) < edge.halfWidth+padding) return true;
    }
    for (const auto& slot : island.slots)
        if (std::hypot(p.x-slot.position.x,p.z-slot.position.z)<slot.clearance+padding) return true;
    return false;
}
// Conservative terrain-to-terrain channel clearance. Water margins are never
// inferred from the world grid alone; callers supply centers and ship clearance.
inline bool ChannelClear(Point a, float radiusA, Point b, float radiusB, float requiredGap)
{ return std::hypot(a.x-b.x,a.z-b.z) >= radiusA+radiusB+requiredGap; }
}
