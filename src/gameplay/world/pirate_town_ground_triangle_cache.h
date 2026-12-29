#pragma once

// Included before QueryIslandSurfaceDown; only the two stationary actor ground
// calls opt in. Entries end before the live collider loop and preferred override.
namespace TownGroundTriangleCache
{
inline const int requestOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_GROUND_TRIANGLE_CACHE");
inline bool Requested() { return TownFeatureRequested(requestOverride, g_townGameplayTestActive); }
inline const bool validationRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_GROUND_TRIANGLE_CACHE_VALIDATE", false);
inline constexpr size_t kBuckets = 128, kWays = 4;
enum Metric : size_t
{
    Queries, Hits, SameFrameHits, CrossFrameHits, Misses, Evictions, Invalidations, VersionInvalidations, Nonfinite,
    ComputedCandidates, ReusedCandidates, ComputedTests, ReusedTests,
    ValidationChecks, ValidationFailures, ValidationCandidates, ValidationTests, MetricCount
};
inline constexpr const char* metricNames[] = {"queries", "hits", "same_frame_hits", "cross_frame_hits", "misses", "evictions", "invalidations", "version_invalidations", "nonfinite_bypasses",
    "computed_candidate_visits", "reused_candidate_visits", "computed_triangle_tests", "reused_triangle_tests",
    "validation_checks", "validation_failures", "validation_candidate_visits", "validation_triangle_tests"};
static_assert(std::size(metricNames) == MetricCount);
inline std::array<uint64_t, MetricCount> latest{}, total{};
inline bool active = false, scoped = false, validationReplay = false, failed = false;
inline uint64_t epoch = 0, rebuildSerial = 0, scopeCalls = 0, scopeCallsTotal = 0;
inline size_t entryCount = 0;
inline void Count(Metric metric, uint64_t amount = 1) { latest[metric] += amount; total[metric] += amount; }
inline uint32_t Bits(float value) { uint32_t bits; std::memcpy(&bits, &value, sizeof(bits)); return bits; }
struct Key
{
    std::array<uint32_t, 6> words{};
    bool operator==(const Key& other) const { return words == other.words; }
};
struct Value
{
    float bestY = -1.0e30f;
    IslandSurfaceHit hit{}, preferred{};
    int bounds = 0, tests = 0;
    uint64_t candidateVisits = 0;
};
struct Entry { Key key{}; Value value{}; uint64_t computedRebuild = 0; bool valid = false; };
struct Bucket { std::array<Entry, kWays> entries{}; size_t next = 0; };
inline std::array<Bucket, kBuckets> buckets{};
struct Context
{
    bool valid = false, indexActive = false, linear = false;
    uint64_t version = 0, worldGeneration = 0;
    uint32_t seed = 0;
    int scene = 0, mode = 0, island = -1, autoIsland = -1, loadedIsland = -1;
    size_t triangles = 0;
};
inline Context context;
inline void Invalidate()
{
    for (auto& bucket : buckets)
    {
        for (auto& entry : bucket.entries) entry.valid = false;
        bucket.next = 0;
    }
    entryCount = 0; ++epoch; Count(Invalidations);
}
inline void BeginRebuild(bool permitted, uint64_t worldGeneration)
{
    latest = {}; scopeCalls = 0; scoped = false; ++rebuildSerial;
    active = Requested() && permitted && !failed;
    if (!active)
    {
        if (context.valid) Invalidate();
        context.valid = false;
        return;
    }
    const bool changed = !context.valid || context.worldGeneration != worldGeneration ||
        context.seed != g_game.worldSeed || context.scene != static_cast<int>(g_game.scene) ||
        context.mode != static_cast<int>(g_game.mode) || context.island != g_game.activeWorldIslandIndex ||
        context.autoIsland != g_game.autoLoadedWorldIslandIndex || context.loadedIsland != g_loadedWorldIslandInteractions;
    if (changed) Invalidate();
    context.valid = true; context.worldGeneration = worldGeneration; context.seed = g_game.worldSeed;
    context.scene = static_cast<int>(g_game.scene); context.mode = static_cast<int>(g_game.mode);
    context.island = g_game.activeWorldIslandIndex; context.autoIsland = g_game.autoLoadedWorldIslandIndex;
    context.loadedIsland = g_loadedWorldIslandInteractions;
}
inline void EnsureVersion()
{
    if (context.version != g_sceneCollisionVersion || context.triangles != g_sceneTerrainTriangles.size() ||
        context.indexActive != g_townCollisionIndexActive || context.linear != g_townCollisionLinear)
    {
        Invalidate(); Count(VersionInvalidations);
        context.version = g_sceneCollisionVersion; context.triangles = g_sceneTerrainTriangles.size();
        context.indexActive = g_townCollisionIndexActive; context.linear = g_townCollisionLinear;
    }
}
struct Scope
{
    bool previous = scoped;
    Scope() { scoped = active && !failed; if (scoped) { ++scopeCalls; ++scopeCallsTotal; } }
    ~Scope() { scoped = previous; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
inline float StationaryGroundY(const XMFLOAT3& position)
{
    Scope scope;
    return SceneVisualGroundY(position);
}
struct Ticket { bool enabled = false, hit = false; size_t bucket = 0; Key key{}; Value value{}; };
inline Ticket Lookup(const XMFLOAT3& position, float margin, float maxY, IslandSurfaceQueryMask mask, uint32_t preferred)
{
    Ticket ticket;
    if (!scoped || !active || failed || validationReplay) return ticket;
    Count(Queries);
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
        !std::isfinite(margin) || !std::isfinite(maxY)) { Count(Nonfinite); return ticket; }
    EnsureVersion(); ticket.enabled = true;
    ticket.key.words = {Bits(position.x), Bits(position.z), Bits(margin), Bits(maxY), static_cast<uint32_t>(mask), preferred};
    uint64_t hash = 1469598103934665603ULL;
    for (uint32_t word : ticket.key.words) { hash ^= word; hash *= 1099511628211ULL; }
    hash ^= hash >> 32; ticket.bucket = static_cast<size_t>(hash & (kBuckets - 1));
    for (const auto& entry : buckets[ticket.bucket].entries)
    {
        if (entry.valid && entry.key == ticket.key)
        {
            ticket.hit = true; ticket.value = entry.value; Count(Hits);
            Count(entry.computedRebuild == rebuildSerial ? SameFrameHits : CrossFrameHits);
            Count(ReusedCandidates, entry.value.candidateVisits); Count(ReusedTests, entry.value.tests);
            return ticket;
        }
    }
    Count(Misses); return ticket;
}
inline void Store(const Ticket& ticket, const Value& value)
{
    if (!ticket.enabled || ticket.hit || failed) return;
    auto& bucket = buckets[ticket.bucket];
    size_t index = bucket.next;
    for (size_t i = 0; i < kWays; ++i) if (!bucket.entries[i].valid) { index = i; break; }
    if (bucket.entries[index].valid) Count(Evictions); else ++entryCount;
    bucket.entries[index] = {ticket.key, value, rebuildSerial, true}; bucket.next = (index + 1) % kWays;
}
inline void Computed(uint64_t candidates, int tests, bool enabled)
{
    if (!enabled && !validationReplay) return;
    Count(ComputedCandidates, candidates); Count(ComputedTests, tests);
    if (validationReplay) { Count(ValidationCandidates, candidates); Count(ValidationTests, tests); }
}
inline bool SameFloat3(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return Bits(a.x) == Bits(b.x) && Bits(a.y) == Bits(b.y) && Bits(a.z) == Bits(b.z);
}
inline bool SameHit(const IslandSurfaceHit& a, const IslandSurfaceHit& b)
{
    return a.hit == b.hit && SameFloat3(a.position, b.position) && SameFloat3(a.normal, b.normal) &&
        a.surfaceId == b.surfaceId && a.triangleIndex == b.triangleIndex && a.colliderIndex == b.colliderIndex &&
        a.kind == b.kind && Bits(a.slopeDegrees) == Bits(b.slopeDegrees) && a.walkable == b.walkable &&
        a.solid == b.solid && a.vegetationAllowed == b.vegetationAllowed && a.receivesWeather == b.receivesWeather;
}
inline bool Same(const IslandSurfaceQueryDiagnostics& a, const IslandSurfaceQueryDiagnostics& b)
{
    return SameHit(a.hit, b.hit) && a.triangleCount == b.triangleCount && a.colliderCount == b.colliderCount &&
        a.boundsCandidates == b.boundsCandidates && a.triangleTests == b.triangleTests && a.colliderTests == b.colliderTests;
}
struct ValidationScope
{
    bool previous = validationReplay;
    ValidationScope() { validationReplay = true; }
    ~ValidationScope() { validationReplay = previous; }
    ValidationScope(const ValidationScope&) = delete;
    ValidationScope& operator=(const ValidationScope&) = delete;
};
inline void Check(const IslandSurfaceQueryDiagnostics& cached, const IslandSurfaceQueryDiagnostics& original)
{
    Count(ValidationChecks);
    if (!Same(cached, original)) { Count(ValidationFailures); failed = true; active = false; Invalidate(); }
}
inline void WriteCsvHeader(std::ostream& stream)
{
    stream << ",town_ground_triangle_cache_requested,town_ground_triangle_cache_validation_process"
        ",town_ground_triangle_cache_active_latest,town_ground_triangle_cache_failed"
        ",town_ground_triangle_cache_epoch,town_ground_triangle_cache_collision_version,town_ground_triangle_cache_world_generation"
        ",town_ground_triangle_cache_entries,town_ground_triangle_cache_scope_calls_latest,town_ground_triangle_cache_scope_calls_total"
        ",town_ground_triangle_cache_rebuild_serial";
    for (const char* metric : metricNames)
        stream << ",town_ground_triangle_cache_" << metric << "_latest,town_ground_triangle_cache_" << metric << "_total";
}
inline void WriteCsv(std::ostream& stream)
{
    stream << ',' << Requested() << ',' << validationRequested << ',' << active << ',' << failed
        << ',' << epoch << ',' << context.version << ',' << context.worldGeneration << ',' << entryCount
        << ',' << scopeCalls << ',' << scopeCallsTotal << ',' << rebuildSerial;
    for (size_t i = 0; i < MetricCount; ++i) stream << ',' << latest[i] << ',' << total[i];
}
}
