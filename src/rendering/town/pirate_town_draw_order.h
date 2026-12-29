#pragma once
#include "pirate_render_town_opaque_order_cpu78i.h"

// Main-view-only experiment; the reflected and shadow cameras retain their
// original traversal. Disable independently for identical-asset A/B captures.
inline const bool g_townOpaqueOrderEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_OPAQUE_ORDER", true);

struct TownOpaqueOrderStats
{
    size_t groups = 0, clusters = 0, movedObjects = 0;
};
inline TownOpaqueOrderStats g_townOpaqueOrderStats;

inline bool TownOrderSameTransform(const Object& a, const Object& b)
{
    const auto same = [](const XMFLOAT3& x, const XMFLOAT3& y) {
        return x.x == y.x && x.y == y.y && x.z == y.z;
    };
    return same(a.position, b.position) && same(a.rotation, b.rotation) && same(a.scale, b.scale);
}

inline std::vector<size_t> BuildTownOpaqueDrawOrder(const std::vector<Object>& objects, const XMMATRIX& view)
{
    return PirateRender::BuildOriginalTownOpaqueDrawOrderCpu78i(objects.size(), view, g_townOpaqueOrderStats,
        [&](size_t i) { const auto& object=objects[i];
            return object.collisionOnly || (object.mesh.authoredSurface && object.mesh.authoredSurface->thinGlass); },
        [&](size_t i) { const auto& surface=objects[i].mesh.authoredSurface;
            return std::make_pair(surface ? surface->localBoundsMinimum : XMFLOAT3{},
                surface ? surface->localBoundsMaximum : XMFLOAT3{}); },
        [&](size_t i, const XMFLOAT3& low, const XMFLOAT3& high) {
            const auto& object=objects[i]; const auto& surface=object.mesh.authoredSurface;
            return CanRetainTownAuthoredState(object) && surface->surface.w <= 0.0f &&
            !surface->shipBreachCutout && !object.useWorldOverride && !object.windResponsive &&
            !object.foliageSurface && !object.firstPersonViewmodel && !object.renderAfterWeather &&
            object.mesh.vertexBuffer && object.mesh.indexBuffer &&
            std::isfinite(low.x) && std::isfinite(low.y) && std::isfinite(low.z) &&
            std::isfinite(high.x) && std::isfinite(high.y) && std::isfinite(high.z) &&
            low.x <= high.x && low.y <= high.y && low.z <= high.z;
        },
        [&](size_t a, size_t b) { return TownOrderSameTransform(objects[a],objects[b]); },
        [&](size_t i) { return ObjectWorld(objects[i]); });
}
