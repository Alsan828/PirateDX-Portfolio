#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ExplosionWaterLanding
{
inline constexpr float kCellSize = 0.75f;
inline constexpr double kWindowSeconds = 0.060;
inline constexpr std::size_t kCapacity = 64;
enum class Profile : std::uint8_t { Ordinary, PlaningReturn, Silent };
inline float CellSize(Profile profile) { return profile==Profile::PlaningReturn?1.5f:kCellSize; }
inline double WindowSeconds(Profile profile) { return profile==Profile::PlaningReturn?.090:kWindowSeconds; }

struct Bucket
{
    bool active = false;
    Profile profile = Profile::Ordinary;
    double cellX = 0.0, cellZ = 0.0, timeSlot = 0.0;
    double weightedX = 0.0, weightedZ = 0.0, weight = 0.0;
    double directionX = 0.0, directionZ = 0.0;
    float anchorX = 0.0f, anchorZ = 0.0f, anchorYaw = 0.0f;
    float minX = 0.0f, maxX = 0.0f, minZ = 0.0f, maxZ = 0.0f;
};

// Owned by GameState and cleared with the water history. No process-static
// landing debt can survive a new voyage, scene reset or explicit effect clear.
struct Accumulator
{
    std::array<Bucket, kCapacity> buckets{};
    double simulationTime = 0.0;
    float lastWorldTime = 0.0f;
    std::uint32_t worldSeed = 0;
    int scene = -1;
    bool contextValid = false;
};

struct Batch
{
    Profile profile = Profile::Ordinary;
    float x = 0.0f, z = 0.0f, yaw = 0.0f;
    float intensity = 0.0f, width = 0.0f;
};

inline bool BeginStep(Accumulator& state, int scene, std::uint32_t worldSeed,
    float worldTime, float dt)
{
    if (!std::isfinite(worldTime) || !std::isfinite(dt) || dt < 0.0f)
    {
        state = {};
        return false;
    }
    if (!state.contextValid || state.scene != scene || state.worldSeed != worldSeed ||
        worldTime < state.lastWorldTime)
    {
        state = {};
        state.contextValid = true;
        state.scene = scene;
        state.worldSeed = worldSeed;
    }
    state.lastWorldTime = worldTime;
    // This clock advances only with the particle simulation, including after
    // a form change. Pausing does not age buckets or accumulate catch-up debt.
    state.simulationTime += static_cast<double>(dt);
    return dt > 0.0f;
}

inline Batch Resolve(const Bucket& bucket, bool useAnchor = false)
{
    Batch batch;
    if (!bucket.active || bucket.weight <= 0.0) return batch;
    batch.profile = bucket.profile;
    batch.x = useAnchor ? bucket.anchorX : static_cast<float>(bucket.weightedX / bucket.weight);
    batch.z = useAnchor ? bucket.anchorZ : static_cast<float>(bucket.weightedZ / bucket.weight);
    batch.yaw = bucket.directionX * bucket.directionX + bucket.directionZ * bucket.directionZ > 1.0e-12
        ? static_cast<float>(std::atan2(bucket.directionX, bucket.directionZ)) : bucket.anchorYaw;
    batch.intensity = static_cast<float>(std::min(bucket.weight, 1.0));
    // A merged pulse covers every constituent footprint, including when its
    // weighted centre crosses a shoreline and the caller uses the wet anchor.
    batch.width = 2.0f * std::max({batch.x - bucket.minX, bucket.maxX - batch.x,
        batch.z - bucket.minZ, bucket.maxZ - batch.z});
    return batch;
}

template<class Emit>
void Add(Accumulator& state, float x, float z, float yaw, float intensity,
    float width, double contactTime, const Emit& emit, Profile profile=Profile::Ordinary)
{
    if (!std::isfinite(x) || !std::isfinite(z) || !std::isfinite(yaw) ||
        !std::isfinite(intensity) || !std::isfinite(width) || !std::isfinite(contactTime) ||
        intensity <= 0.025f || width <= 0.0f || profile==Profile::Silent) return;
    intensity = std::min(intensity, 1.0f);
    const double cellX = std::floor(static_cast<double>(x) / CellSize(profile));
    const double cellZ = std::floor(static_cast<double>(z) / CellSize(profile));
    const double timeSlot = std::floor(std::max(0.0, contactTime) / WindowSeconds(profile));
    Bucket* target = nullptr;
    Bucket* free = nullptr;
    Bucket* oldest = nullptr;
    for (Bucket& bucket : state.buckets)
    {
        if (!bucket.active)
        {
            if (!free) free = &bucket;
            continue;
        }
        // Mixed profiles use different window spans. Compare real end times,
        // never slot numbers from two different clocks.
        if (!oldest || (bucket.timeSlot+1)*WindowSeconds(bucket.profile) <
            (oldest->timeSlot+1)*WindowSeconds(oldest->profile)) oldest = &bucket;
        if (bucket.profile==profile && bucket.cellX == cellX && bucket.cellZ == cellZ && bucket.timeSlot == timeSlot)
        {
            target = &bucket;
            break;
        }
    }
    if (!target)
    {
        target = free ? free : oldest;
        // Overflow submits the oldest real footprint before reusing its slot.
        // It neither drops a nearby landing nor merges unrelated locations.
        if (target->active) emit(*target);
        *target = {};
        target->active = true;
        target->profile = profile;
        target->cellX = cellX;
        target->cellZ = cellZ;
        target->timeSlot = timeSlot;
        target->anchorX = x;
        target->anchorZ = z;
        target->anchorYaw = yaw;
        target->minX = target->maxX = x;
        target->minZ = target->maxZ = z;
    }
    target->weightedX += static_cast<double>(x) * intensity;
    target->weightedZ += static_cast<double>(z) * intensity;
    target->weight += intensity;
    target->directionX += std::sin(yaw) * intensity;
    target->directionZ += std::cos(yaw) * intensity;
    const float halfWidth = width * 0.5f;
    target->minX = std::min(target->minX, x - halfWidth);
    target->maxX = std::max(target->maxX, x + halfWidth);
    target->minZ = std::min(target->minZ, z - halfWidth);
    target->maxZ = std::max(target->maxZ, z + halfWidth);
}

template<class Emit>
void FlushCompleted(Accumulator& state, const Emit& emit)
{
    for (Bucket& bucket : state.buckets)
    {
        if (!bucket.active || state.simulationTime < (bucket.timeSlot + 1.0) * WindowSeconds(bucket.profile)) continue;
        emit(bucket);
        bucket = {};
    }
}
} // namespace ExplosionWaterLanding
