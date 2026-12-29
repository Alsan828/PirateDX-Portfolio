#pragma once

// Default-off TownTest experiment. Main-view ordering and all shaders stay intact.
namespace TownReflectionOrder
{
inline const bool environmentRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_ORDER", false);
inline bool desired = environmentRequested;
inline bool requested = false, eligible = false, enabled = false, initialized = false;
inline uint64_t revision = 0, frame = 0;
inline const char* reason = "not_initialized";
struct Counts
{
    uint64_t calls = 0, eligibleObjects = 0, barriers = 0, skipped = 0;
    uint64_t groups = 0, clusters = 0, moved = 0, fallbackRuns = 0, passRejected = 0;
    double cpuMs = 0;
};
inline Counts counts;
inline const bool conflict = [] {
    for (const auto* name : {L"PIRATEDX_TOWN_REFLECTION_DEFER", L"PIRATEDX_TOWN_REFLECTION_PREDICATION",
        L"PIRATEDX_TOWN_DEPTH_PREPASS", L"PIRATEDX_TOWN_REFLECTION_COST_GATE",
        L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY", L"PIRATEDX_TOWN_WATER_PREDICATION",
        L"PIRATEDX_TOWN_SHADOW_XY_OBSERVE", L"PIRATEDX_TOWN_SHADOW_RECEIVER_VIEW",
        L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE", L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE",
        L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE",

        L"PIRATEDX_TOWN_GROUND_TRIANGLE_CACHE_VALIDATE"})
        if (TownEnvironmentFlag(name, false)) return true;
    return false;
}();
inline const char* ScopeReason()
{
    if (!g_townGameplayTestActive || g_townFormalPerformanceValidation) return "not_ordinary_town_test";
    if (g_townReflectionEarlyDepthEnabled) return "reflection_early_depth_conflict";
    if (conflict || TownGraphicsSettings::CaptureConflict()) return "diagnostic_or_reorder_conflict";
    if (!TownPerformanceFeatureScope()) return "outside_homeport_land_performance";
    const auto eye = g_game.camera.position;
    if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z)) return "nonfinite_camera";
    if (g_game.cameraImpulse.remaining > 0 && g_game.cameraImpulse.duration > .001f) return "camera_impulse";
    const float waterY = PlayerWaterSurfaceY(eye);
    if (!std::isfinite(waterY) || !(eye.y > waterY + .05f)) return "camera_at_or_below_water";
    return nullptr;
}
inline bool CanToggle()
{
    // Pipeline collection may start with either environment setting, but must
    // not change treatment after arming its one-shot sample set.
    static const bool pipeline = TownEnvironmentFlag(L"PIRATEDX_TOWN_PIPELINE_STATISTICS", false);
    return !pipeline && ScopeReason() == nullptr;
}
inline void ResetTemporary()
{
    desired = environmentRequested;
    requested = eligible = enabled = false; counts = {};
    reason = "session_reset"; initialized = false; ++revision;
}
inline bool BeginFrame()
{
    ++frame; counts = {};
    const bool oldRequested = requested, oldEligible = eligible, oldEnabled = enabled;
    const char* oldReason = reason;
    requested = g_townGameplayTestActive && desired; reason = ScopeReason(); eligible = reason == nullptr;
    enabled = requested && eligible;
    if (eligible) reason = enabled ? "ready" : "off";
    const bool changed = !initialized || oldRequested != requested || oldEligible != eligible ||
        oldEnabled != enabled || std::strcmp(oldReason, reason) != 0;
    if (changed) ++revision;
    initialized = true;
    return changed;
}
inline bool Effective() { return enabled && counts.moved != 0; }
inline bool StatusChanged()
{
    static uint64_t publishedRevision = UINT64_MAX;
    static bool publishedEffective = false;
    const bool changed = publishedRevision != revision || publishedEffective != Effective();
    publishedRevision = revision; publishedEffective = Effective();
    return changed;
}
inline bool SameTransform(const Object& a, const Object& b)
{
    const auto same = [](const XMFLOAT3& x, const XMFLOAT3& y) { return x.x == y.x && x.y == y.y && x.z == y.z; };
    return same(a.position, b.position) && same(a.rotation, b.rotation) && same(a.scale, b.scale);
}
inline bool FiniteMatrix(const XMFLOAT4X4& matrix)
{
    for (size_t r = 0; r < 4; ++r) for (size_t c = 0; c < 4; ++c)
        if (!std::isfinite(matrix.m[r][c])) return false;
    return true;
}
struct Bounds { XMFLOAT3 lo{}, hi{}; float nearDepth = 0; };
inline bool SafeBounds(const Object& object, const XMMATRIX& view, float nearPlane, Bounds& out)
{
    const auto& surface = object.mesh.authoredSurface;
    if (!CanRetainTownAuthoredState(object) || !surface->townStaticZeroFlags ||
        surface->baseAlpha != 1 || surface->surface.w != 0 || !surface->physicalLighting ||
        surface->shipBreachCutout || object.collisionOnly || object.useWorldOverride || object.windResponsive ||
        object.foliageSurface || object.firstPersonViewmodel || object.renderAfterWeather ||
        object.stylizedEffectKind != 0 || object.sailOpen != 1 || object.excludeFromWaterReflection ||
        !object.mesh.vertexBuffer || !object.mesh.indexBuffer) return false;
    const auto& lo = surface->localBoundsMinimum; const auto& hi = surface->localBoundsMaximum;
    const auto finite = [](const XMFLOAT3& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); };
    if (!finite(lo) || !finite(hi) || lo.x > hi.x || lo.y > hi.y || lo.z > hi.z) return false;
    const auto world = ObjectWorld(object); XMFLOAT4X4 matrix; XMStoreFloat4x4(&matrix, world);
    if (!FiniteMatrix(matrix) || matrix._14 != 0 || matrix._24 != 0 || matrix._34 != 0 || matrix._44 != 1) return false;
    for (unsigned corner = 0; corner < 8; ++corner)
    {
        const XMFLOAT3 local{corner & 1 ? hi.x : lo.x, corner & 2 ? hi.y : lo.y, corner & 4 ? hi.z : lo.z};
        XMFLOAT3 point; XMStoreFloat3(&point, XMVector3TransformCoord(XMLoadFloat3(&local), world));
        const float depth = XMVectorGetZ(XMVector3TransformCoord(XMLoadFloat3(&point), view));
        const float dx = point.x - g_renderCameraPosition.x, dz = point.z - g_renderCameraPosition.z;
        // Strictly above physical water clipping and in the flat part of the
        // existing vertex shader: radial bend starts at 70, screen arc at 120.
        // Reflected-view depth is used, never main-camera distance. The guards
        // also avoid near-plane intersections; uncertain objects remain barriers.
        if (!finite(point) || !std::isfinite(depth) || !(point.y > .05f) ||
            !(depth > nearPlane + .05f && depth < 119.f) || !(dx * dx + dz * dz < 69.f * 69.f)) return false;
        if (!corner) { out.lo = out.hi = point; out.nearDepth = depth; }
        else
        {
            out.lo = {std::min(out.lo.x, point.x), std::min(out.lo.y, point.y), std::min(out.lo.z, point.z)};
            out.hi = {std::max(out.hi.x, point.x), std::max(out.hi.y, point.y), std::max(out.hi.z, point.z)};
            out.nearDepth = std::min(out.nearDepth, depth);
        }
    }
    return true;
}
inline std::vector<size_t> BuildImpl(const std::vector<Object>& objects, const XMMATRIX& view, const XMMATRIX& projection)
{
    const auto start = TownPerfClock::now(); ++counts.calls;
    std::vector<size_t> order; order.reserve(objects.size());
    const auto identity = [&] { order.resize(objects.size()); for (size_t i = 0; i < objects.size(); ++i) order[i] = i; };
    XMFLOAT4X4 v, p; XMStoreFloat4x4(&v, view); XMStoreFloat4x4(&p, projection);
    if (!enabled || !g_authoredMaterial.reflectionPass || g_renderWaterClip.x != 0 ||
        !FiniteMatrix(v) || !FiniteMatrix(p) || v._14 != 0 || v._24 != 0 || v._34 != 0 || v._44 != 1 ||
        p._14 != 0 || p._24 != 0 || p._34 != 1 || p._44 != 0 || p._33 <= 0 || p._43 >= 0)
    {
        ++counts.passRejected; identity();
        counts.cpuMs += std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
        return order;
    }
    struct Group { std::vector<size_t> indices; size_t representative; Bounds bounds; };
    std::vector<Group> groups;
    const auto flush = [&] {
        if (groups.empty()) return;
        counts.groups += groups.size();
        if (groups.size() > 256)
        {
            ++counts.fallbackRuns;
            for (const auto& group : groups) order.insert(order.end(), group.indices.begin(), group.indices.end());
            groups.clear(); return;
        }
        std::vector<size_t> parent(groups.size()); for (size_t i = 0; i < parent.size(); ++i) parent[i] = i;
        const auto root = [&](size_t i) { while (parent[i] != i) i = parent[i]; return i; };
        for (size_t i = 0; i < groups.size(); ++i) for (size_t j = 0; j < i; ++j)
        {
            const auto& a = groups[i].bounds; const auto& b = groups[j].bounds;
            // XZ overlap deliberately joins more than main's 3D test. Preserve
            // the source order of stacked/near-touching geometry as one cluster.
            if (a.lo.x <= b.hi.x + .05f && b.lo.x <= a.hi.x + .05f &&
                a.lo.z <= b.hi.z + .05f && b.lo.z <= a.hi.z + .05f) parent[root(i)] = root(j);
        }
        struct Cluster { std::vector<size_t> members; float depth; };
        std::vector<Cluster> clusters; std::vector<size_t> roots(groups.size(), groups.size());
        std::vector<size_t> originalOrder;
        for (size_t i = 0; i < groups.size(); ++i)
        {
            size_t& index = roots[root(i)];
            if (index == groups.size()) { index = clusters.size(); clusters.push_back({{}, groups[i].bounds.nearDepth}); }
            clusters[index].members.push_back(i);
            clusters[index].depth = std::min(clusters[index].depth, groups[i].bounds.nearDepth);
            originalOrder.insert(originalOrder.end(), groups[i].indices.begin(), groups[i].indices.end());
        }
        counts.clusters += clusters.size();
        std::stable_sort(clusters.begin(), clusters.end(), [](const Cluster& a, const Cluster& b) { return a.depth < b.depth; });
        const size_t begin = order.size();
        for (const auto& cluster : clusters) for (size_t index : cluster.members)
            order.insert(order.end(), groups[index].indices.begin(), groups[index].indices.end());
        for (size_t i = 0; i < originalOrder.size(); ++i) counts.moved += order[begin + i] != originalOrder[i];
        groups.clear();
    };
    const float nearPlane = -p._43 / p._33;
    for (size_t i = 0; i < objects.size(); ++i)
    {
        const auto& object = objects[i]; Bounds bounds;
        // These have no draw in this opaque traversal. Glass is still collected
        // separately from the untouched source array, in its original order.
        if (object.collisionOnly || (object.mesh.authoredSurface && object.mesh.authoredSurface->thinGlass))
        { ++counts.skipped; continue; }
        if (!SafeBounds(object, view, nearPlane, bounds)) { flush(); order.push_back(i); ++counts.barriers; continue; }
        ++counts.eligibleObjects;
        if (groups.empty() || !SameTransform(objects[groups.back().representative], object)) groups.push_back({{}, i, bounds});
        auto& group = groups.back(); group.indices.push_back(i);
        group.bounds.lo = {std::min(group.bounds.lo.x,bounds.lo.x),std::min(group.bounds.lo.y,bounds.lo.y),std::min(group.bounds.lo.z,bounds.lo.z)};
        group.bounds.hi = {std::max(group.bounds.hi.x,bounds.hi.x),std::max(group.bounds.hi.y,bounds.hi.y),std::max(group.bounds.hi.z,bounds.hi.z)};
        group.bounds.nearDepth = std::min(group.bounds.nearDepth, bounds.nearDepth);
    }
    flush();
    counts.cpuMs += std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
    return order;
}
inline std::vector<size_t> Build(const std::vector<Object>& objects, const XMMATRIX& view, const XMMATRIX& projection)
{
    const auto start = TownPerfClock::now(); const Counts before = counts;
    try { return BuildImpl(objects, view, projection); }
    catch (const std::bad_alloc&) {}
    catch (const std::length_error&) {}
    // Empty means the caller traverses its source array. Do not allocate an
    // identity list on allocation failure or retain partially counted moves.
    counts = before; ++counts.calls; ++counts.fallbackRuns; ++counts.passRejected;
    counts.cpuMs += std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
    return {};
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_reflection_order_requested,town_reflection_order_eligible,town_reflection_order_enabled,town_reflection_order_effective,town_reflection_order_reason,town_reflection_order_revision,town_reflection_order_frame,town_reflection_order_calls,town_reflection_order_objects,town_reflection_order_barriers,town_reflection_order_skipped,town_reflection_order_groups,town_reflection_order_clusters,town_reflection_order_moved,town_reflection_order_fallback_runs,town_reflection_order_pass_rejected,town_reflection_order_cpu_ms";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << eligible << ',' << enabled << ',' << Effective() << ',' << reason << ',' << revision << ',' << frame
        << ',' << counts.calls << ',' << counts.eligibleObjects << ',' << counts.barriers << ',' << counts.skipped
        << ',' << counts.groups << ',' << counts.clusters << ',' << counts.moved << ',' << counts.fallbackRuns << ',' << counts.passRejected << ',' << counts.cpuMs;
}
inline void WriteJson(std::ostream& out)
{
    out << ',' << std::quoted("town_reflection_order_requested") << ':' << requested
        << ',' << std::quoted("town_reflection_order_eligible") << ':' << eligible
        << ',' << std::quoted("town_reflection_order_enabled") << ':' << enabled
        << ',' << std::quoted("town_reflection_order_effective") << ':' << Effective()
        << ',' << std::quoted("town_reflection_order_reason") << ':' << std::quoted(reason)
        << ',' << std::quoted("town_reflection_order_revision") << ':' << revision
        << ',' << std::quoted("town_reflection_order_frame") << ':' << frame
        << ',' << std::quoted("town_reflection_order_calls") << ':' << counts.calls
        << ',' << std::quoted("town_reflection_order_objects") << ':' << counts.eligibleObjects
        << ',' << std::quoted("town_reflection_order_barriers") << ':' << counts.barriers
        << ',' << std::quoted("town_reflection_order_skipped") << ':' << counts.skipped
        << ',' << std::quoted("town_reflection_order_groups") << ':' << counts.groups
        << ',' << std::quoted("town_reflection_order_clusters") << ':' << counts.clusters
        << ',' << std::quoted("town_reflection_order_moved") << ':' << counts.moved
        << ',' << std::quoted("town_reflection_order_fallback_runs") << ':' << counts.fallbackRuns
        << ',' << std::quoted("town_reflection_order_pass_rejected") << ':' << counts.passRejected
        << ',' << std::quoted("town_reflection_order_cpu_ms") << ':' << counts.cpuMs;
}
}
