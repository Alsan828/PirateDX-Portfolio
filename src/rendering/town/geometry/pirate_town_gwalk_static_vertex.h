#pragma once
#include <optional>
#include "rendering/town/pirate_town_vertical_clip_cull.h"
#include "rendering/mesh/pirate_world_authored_draw_dx11.h"

// Only DrawVisibleWorldIslandObjects owns this common-VS run. Dynamic objects,
// authored meshes, shadow passes and independent labs retain their own paths.
namespace TownGwalkStaticVertex
{
inline const int requestOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_GWALK_STATIC_VERTEX");
inline bool Requested()
{
    return TownFeatureRequested(requestOverride,
        g_townGameplayTestActive && !TownLosslessTestRenderScope());
}
inline const bool tightCullRequested = !TownEnvironmentFlag(L"PIRATEDX_TOWN_TIGHT_CULL_DISABLE", false);
// The proven bounds test is independent of the common-VS optimization. The
// depth-prepass path previously bypassed it together with that VS experiment.
inline const bool standaloneTightCull = TownEnvironmentFlag(L"PIRATEDX_TOWN_STANDALONE_TIGHT_CULL", true);
// Default-off until the curved main/reflection views have been compared.
inline const bool verticalTightCull = TownEnvironmentFlag(L"PIRATEDX_TOWN_VERTICAL_TIGHT_CULL", false);
inline const bool conflict = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false) ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER", false) ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE", false);
inline ComPtr<ID3D11VertexShader> shader;
inline bool runtimeDesired = true, runtimeApplied = true, enabled = false, scopeReady = false;
inline uint64_t generation = 0, frame = 0;
inline TownPerfClock::time_point changedAt{};
inline const char* reason = "off";
struct Counts
{
    uint64_t eligible = 0, eligibleIndices = 0, draws = 0, indices = 0, transitions = 0;
    uint64_t tightCullTested = 0, tightCullRejected = 0;
    uint64_t verticalTested = 0, verticalRejected = 0, verticalRejectedIndices = 0;
};
inline std::array<Counts, 2> counts{};

inline const char* ScopeReason()
{
    if (!Requested()) return "off";
    if (conflict) return "diagnostic_or_prepass_conflict";
    const bool performanceTest = g_townGameplayTestActive && g_game.worldSeed == 0x47574B40u &&
        TownQualityAppliesToCurrentGoldenwake() && TownShadowQuality() == 2;
    if (!performanceTest && !TownSeaViewGoldenwakeOptimizationScope() &&
        !TownLandGeometryOptimizationScope() && !TownLosslessTestRenderScope())
        return "outside_town_performance_test_or_sea_view";
    if (g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled)
        return "independent_lab";
    if (!shader) return "shader_unavailable";
    return "ready";
}
inline bool CanToggle() { return std::strcmp(ScopeReason(), "ready") == 0; }
inline bool Settling()
{
    return changedAt != TownPerfClock::time_point{} &&
        TownPerfClock::now() - changedAt < std::chrono::seconds(2);
}
inline bool BeginFrame()
{
    if (!Requested() && !enabled && !scopeReady) return false;
    ++frame; counts = {};
    const bool previous = enabled, changed = runtimeDesired != runtimeApplied;
    runtimeApplied = runtimeDesired;
    reason = ScopeReason();
    scopeReady = std::strcmp(reason, "ready") == 0;
    enabled = scopeReady && runtimeApplied;
    if (scopeReady && !runtimeApplied) reason = "runtime_off";
    if (!changed && previous == enabled) return false;
    ++generation; changedAt = TownPerfClock::now();
    return true;
}
inline bool Finite(const XMFLOAT3& p)
{
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline bool FiniteMatrix(const XMMATRIX& matrix)
{
    XMFLOAT4X4 stored{}; XMStoreFloat4x4(&stored, matrix);
    for (const auto& row : stored.m)
        for (float value : row) if (!std::isfinite(value)) return false;
    return true;
}
inline bool Eligible(const Object& object)
{
    const auto& mesh = object.mesh;
    return mesh.goldenwakeStaticZeroSailFlags && !mesh.authoredSurface &&
        mesh.vertexBuffer && mesh.indexBuffer && mesh.vertexCount && mesh.indexCount &&
        !object.collisionOnly && !object.useWorldOverride && !object.windResponsive &&
        !object.foliageSurface && !object.softWaterParticle && !object.waterSpray &&
        !object.explosionTransparent && !object.alphaBlended && !object.additiveBlended &&
        !object.firstPersonViewmodel && !object.renderAfterWeather &&
        object.stylizedEffectKind == 0.0f && object.sailOpen == 1.0f &&
        object.sailFill == 0.0f && object.foliageWindPhase == 0.0f &&
        object.effectAge == 0.0f && object.effectSeed == 0.0f && object.effectOpacity == 1.0f &&
        Finite(object.position) && Finite(object.rotation) && Finite(object.scale) &&
        Finite(mesh.localBoundsCenter) && std::isfinite(mesh.localBoundsRadius) &&
        std::isfinite(mesh.localBoundsMinY) && std::isfinite(mesh.localBoundsMaxY) &&
        std::isfinite(object.distantAtmosphereClass) && std::isfinite(object.distantAtmosphereDistance) &&
        std::isfinite(object.windStrokeStart) && std::isfinite(object.windStrokeEnd);
}

// The ordinary object cull uses a sphere. Goldenwake's authored parts are long
// and thin, so that sphere admits many parts lying wholly beyond a side plane.
// This second stage uses the loader-retained exact local AABB. The vertex shader
// bends distant islands in the shared main-camera space. Extend the AABB by
// both downward world-Y drops and the final camera-up displacement, including
// reflected views. The legacy inactive path retains its previous envelope.
inline bool TightCullEligible(const Object& object)
{
    const auto& surface = object.mesh.authoredSurface;
    return tightCullRequested && surface && surface->townBuilding && surface->townStaticZeroFlags &&
        !surface->thinGlass && !surface->shipBreachCutout &&
        !object.collisionOnly && !object.useWorldOverride && !object.windResponsive &&
        !object.foliageSurface && !object.softWaterParticle && !object.waterSpray &&
        !object.explosionTransparent && !object.alphaBlended && !object.additiveBlended &&
        !object.firstPersonViewmodel && !object.renderAfterWeather &&
        object.stylizedEffectKind == 0.0f && object.sailOpen == 1.0f &&
        Finite(surface->localBoundsMinimum) && Finite(surface->localBoundsMaximum) &&
        surface->localBoundsMinimum.x <= surface->localBoundsMaximum.x &&
        surface->localBoundsMinimum.y <= surface->localBoundsMaximum.y &&
        surface->localBoundsMinimum.z <= surface->localBoundsMaximum.z;
}

inline bool TightlyVisible(const Object& object, const XMMATRIX& view, const XMMATRIX& projection,
    const RenderFrustum& frustum, size_t pass, XMMATRIX& outWorld, bool& outWorldReady)
{
    outWorldReady = false;
    if (!IsObjectVisibleInFrustum(object, frustum)) return false;
    if (!TightCullEligible(object)) return true;

    auto& record = counts[pass];
    ++record.tightCullTested;
    const auto& lo = object.mesh.authoredSurface->localBoundsMinimum;
    const auto& hi = object.mesh.authoredSurface->localBoundsMaximum;
    const XMMATRIX world = ObjectWorld(object);
    outWorld = world;
    outWorldReady = true;
    XMFLOAT3 worldLo{FLT_MAX, FLT_MAX, FLT_MAX};
    XMFLOAT3 worldHi{-FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (unsigned corner = 0; corner < 8; ++corner)
    {
        const XMFLOAT3 local{
            corner & 1 ? hi.x : lo.x,
            corner & 2 ? hi.y : lo.y,
            corner & 4 ? hi.z : lo.z};
        XMFLOAT3 point{};
        XMStoreFloat3(&point, XMVector3TransformCoord(XMLoadFloat3(&local), world));
        if (!Finite(point)) return true;
        worldLo.x = std::min(worldLo.x, point.x); worldHi.x = std::max(worldHi.x, point.x);
        worldLo.y = std::min(worldLo.y, point.y); worldHi.y = std::max(worldHi.y, point.y);
        worldLo.z = std::min(worldLo.z, point.z); worldHi.z = std::max(worldHi.z, point.z);
    }

    if (frustum.curvature.enabled)
    {
        XMFLOAT3 curvedLo{},curvedHi{};
        if (!PirateRender::ConservativeCurvedBoxCpu(frustum.curvature,worldLo,worldHi,curvedLo,curvedHi))
            return true;
        worldLo=curvedLo;worldHi=curvedHi;
    }
    else
    {
        // Bound the first curvature term over the whole box. Squared planar
        // distance is convex, so its maximum on this rectangle is at a corner.
        const float maxDx = std::max(std::abs(worldLo.x - g_renderCameraPosition.x),
            std::abs(worldHi.x - g_renderCameraPosition.x));
        const float maxDz = std::max(std::abs(worldLo.z - g_renderCameraPosition.z),
            std::abs(worldHi.z - g_renderCameraPosition.z));
        const float maxDistance = std::sqrt(maxDx * maxDx + maxDz * maxDz);
        const float curvatureDistance = std::max(maxDistance - 70.0f, 0.0f);
        worldLo.y -= curvatureDistance * curvatureDistance / 32000.0f;

        // Horizon arc is also a non-negative Y drop. Fade never exceeds one; the
        // largest absolute view X over an AABB is attained by one of its corners.
        float maxAbsViewX = 0.0f;
        for (unsigned corner = 0; corner < 8; ++corner)
        {
            const XMFLOAT3 point{
                corner & 1 ? worldHi.x : worldLo.x,
                corner & 2 ? worldHi.y : worldLo.y,
                corner & 4 ? worldHi.z : worldLo.z};
            XMFLOAT4 viewPoint{};
            XMStoreFloat4(&viewPoint, XMVector4Transform(
                XMVectorSet(point.x, point.y, point.z, 1.0f), view));
            if (!std::isfinite(viewPoint.x)) return true;
            maxAbsViewX = std::max(maxAbsViewX, std::abs(viewPoint.x));
        }
        worldLo.y -= maxAbsViewX * maxAbsViewX / 14000.0f;
    }

    const XMFLOAT3 center{
        (worldLo.x + worldHi.x) * 0.5f,
        (worldLo.y + worldHi.y) * 0.5f,
        (worldLo.z + worldHi.z) * 0.5f};
    const XMFLOAT3 extent{
        (worldHi.x - worldLo.x) * 0.5f,
        (worldHi.y - worldLo.y) * 0.5f,
        (worldHi.z - worldLo.z) * 0.5f};
    constexpr unsigned planes[] = {0, 1, 4, 5};
    constexpr float safetyPadding = 0.10f;
    for (unsigned planeIndex : planes)
    {
        const XMFLOAT4& plane = frustum.planes[planeIndex];
        const float distance = plane.x * center.x + plane.y * center.y +
            plane.z * center.z + plane.w;
        const float radius = std::abs(plane.x) * extent.x +
            std::abs(plane.y) * extent.y + std::abs(plane.z) * extent.z;
        if (distance < -radius - safetyPadding)
        {
            ++record.tightCullRejected;
            return false;
        }
    }
    if (verticalTightCull)
    {
        std::array<TownVerticalClipCull::Point, 8> clip{};
        for (unsigned corner = 0; corner < 8; ++corner)
        {
            const auto point = XMVectorSet(corner & 1 ? worldHi.x : worldLo.x,
                corner & 2 ? worldHi.y : worldLo.y, corner & 4 ? worldHi.z : worldLo.z, 1.f);
            XMFLOAT4 p{};
            XMStoreFloat4(&p, XMVector4Transform(XMVector4Transform(point, view), projection));
            clip[corner] = {p.x, p.y, p.z, p.w};
        }
        ++record.verticalTested;
        if (TownVerticalClipCull::Classify(clip) != TownVerticalClipCull::Outside::None)
        {
            ++record.verticalRejected;
            record.verticalRejectedIndices += object.mesh.indexCount;
            ++record.tightCullRejected;
            return false;
        }
    }
    return true;
}

class Run
{
    const size_t pass_;
    const bool formalExploration_;
    bool allowed_ = false, active_ = false;
public:
    Run(bool reflection, int islandIndex, const XMMATRIX& view, const XMMATRIX& projection,
        bool formalExploration)
        : pass_(reflection ? 1u : 0u), formalExploration_(formalExploration && !reflection)
    {
        // Matrices and common animation inputs are checked once per island/pass.
        const bool activeGoldenwake = islandIndex == g_game.activeWorldIslandIndex;
        const bool streamedGoldenwake = TownSeaViewGoldenwakeOptimizationScope() && islandIndex >= 0 &&
            static_cast<size_t>(islandIndex) < g_game.islands.size() &&
            IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(islandIndex)]);
        allowed_ = scopeReady && (activeGoldenwake || streamedGoldenwake) &&
            g_renderWaterClip.x == 0.0f && std::isfinite(g_renderWaterClip.y) &&
            Finite(g_renderCameraPosition) && FiniteMatrix(view) && FiniteMatrix(projection) &&
            FiniteMatrix(g_renderLightViewProjection) &&
            std::isfinite(g_game.windStrength) && std::isfinite(g_game.windGust) &&
            std::isfinite(g_game.windTurbulence) && std::isfinite(g_renderFogNoiseParams.z) &&
            std::isfinite(g_renderSceneCloudShadowParams.x) && std::isfinite(g_renderSceneCloudShadowParams.y);
    }
    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;
    ~Run() { Flush(); }
    void Flush()
    {
        if (!active_) return;
        g_renderer.context->VSSetShader(g_renderer.meshVs.Get(), nullptr, 0);
        ++counts[pass_].transitions;
        active_ = false;
    }
    // Caller has already executed TownAuthoredDrawScope::BeforeObject. The
    // original cull remains at exactly this point, with no duplicate bound test.
    void DrawVisible(const Object& object, const XMMATRIX& view, const XMMATRIX& projection,
        const RenderFrustum& frustum,
        std::optional<PirateRender::MeshFrameInputs>* mainFrameCache = nullptr)
    {
        const auto frameForDraw = [&]() -> const PirateRender::MeshFrameInputs* {
            if (!mainFrameCache) return nullptr;
            if (!*mainFrameCache)
                mainFrameCache->emplace(CaptureMeshFrameInputs(view, projection));
            return &mainFrameCache->value();
        };
        if (!allowed_)
        {
            Flush();
            if (formalExploration_ && object.mesh.authoredSurface)
            {
                if (!IsObjectVisibleInFrustum(object, frustum)) return;
                if (!WorldAuthoredDrawDX11::TryDraw(object, view, projection, formalExploration_))
                    DrawObject(object, view, projection, nullptr, frameForDraw());
            }
            else if (mainFrameCache)
            {
                // The optional frame snapshot belongs to a verified GWALK
                // main-colour draw. Preserve the legacy frustum test here.
                if (IsObjectVisibleInFrustum(object, frustum))
                    DrawObject(object, view, projection, nullptr, frameForDraw());
            }
            else DrawVisibleObject(object, view, projection, frustum);
            return;
        }
        const bool eligible = allowed_ && Eligible(object);
        if (!eligible) Flush();
        XMMATRIX tightCullWorld{};
        bool tightCullWorldReady = false;
        if (!TightlyVisible(object, view, projection, frustum, pass_, tightCullWorld, tightCullWorldReady)) return;
        auto& record = counts[pass_];
        if (eligible) { ++record.eligible; record.eligibleIndices += object.mesh.indexCount; }
        if (eligible && enabled && !active_)
        {
            g_renderer.context->VSSetShader(shader.Get(), nullptr, 0);
            ++record.transitions; active_ = true;
        }
        if (!formalExploration_ ||
            !WorldAuthoredDrawDX11::TryDraw(object, view, projection, formalExploration_))
            DrawObject(object, view, projection,
                tightCullWorldReady ? &tightCullWorld : nullptr, frameForDraw());
        if (active_) { ++record.draws; record.indices += object.mesh.indexCount; }
    }
};
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_gwalk_static_vertex_requested,town_gwalk_static_vertex_scope,town_gwalk_static_vertex_runtime_on,"
        "town_gwalk_static_vertex_effective_latest,town_gwalk_static_vertex_generation,town_gwalk_static_vertex_frame,"
        "town_gwalk_static_vertex_reason,town_gwalk_static_vertex_settling_latest";
    for (const char* pass : {"main", "reflection"})
        for (const char* field : {"eligible_draws", "eligible_indices", "draws", "indices", "transitions",
            "tight_cull_tested", "tight_cull_rejected"})
            out << ",town_gwalk_static_vertex_" << pass << '_' << field << "_latest";
    out << ",town_vertical_tight_cull_requested";
    for (const char* pass : {"main", "reflection"})
        for (const char* field : {"tested", "rejected", "rejected_indices"})
            out << ",town_vertical_tight_cull_" << pass << '_' << field;
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << Requested() << ',' << scopeReady << ',' << runtimeApplied << ','
        << (counts[0].draws + counts[1].draws > 0) << ',' << generation << ',' << frame
        << ',' << reason << ',' << Settling();
    for (const auto& record : counts)
        out << ',' << record.eligible << ',' << record.eligibleIndices << ',' << record.draws
            << ',' << record.indices << ',' << record.transitions << ',' << record.tightCullTested
            << ',' << record.tightCullRejected;
    out << ',' << verticalTightCull;
    for (const auto& record : counts)
        out << ',' << record.verticalTested << ',' << record.verticalRejected << ',' << record.verticalRejectedIndices;
}
}
