#pragma once

// Original WorldMap F5 object visit order only, not alias/source authentication.
// The caller supplies the WHOLE actual island roster and original streamed
// decisions. Missing DX11 arrays or a partial GPU/collision roster cannot
// certify an empty source. These observed counts are not completeness receipts.
// Canonical F5 admission, real buffer-pair identity and FireVolume capture
// remain with the owner; no selection, quotas, motion or GPU work occurs here.
#include <DirectXMath.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>

namespace PirateRender
{
// Raw Object fields used by the original F5 recipe, never decomposed from
// ObjectWorld/overrides, made absolute, or inferred from bounds. This value
// alone does not authenticate a mesh alias, streamed list or full census.
struct OriginalCampfireObjectInputCpu
{
    DirectX::XMFLOAT3 position{},scale{};
};
inline OriginalCampfireObjectInputCpu CaptureOriginalCampfireObjectInputCpu(
    const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& scale)
{
    for(float value:{position.x,position.y,position.z,scale.x,scale.y,scale.z})
        if(!std::isfinite(value))
            throw std::runtime_error("Original campfire Object position/scale is nonfinite.");
    return {position,scale};
}
inline bool SameOriginalCampfireObjectInputCpu(const OriginalCampfireObjectInputCpu& a,
    const OriginalCampfireObjectInputCpu& b) noexcept
{
    return a.position.x==b.position.x && a.position.y==b.position.y && a.position.z==b.position.z &&
        a.scale.x==b.scale.x && a.scale.y==b.scale.y && a.scale.z==b.scale.z;
}
enum class OriginalCampfireObjectListCpu : std::uint8_t
{ StaticObjects,InteractionObjects };
struct OriginalWorldMapCampfireVisitCountsCpu
{
    std::size_t islands=0,streamedIslands=0,staticObjects=0,interactionObjects=0;
};

template<class Islands,class VisitIsland,class VisitObject>
inline OriginalWorldMapCampfireVisitCountsCpu VisitOriginalWorldMapCampfireObjectsCpu(
    const Islands& islands,VisitIsland&& visitIsland,VisitObject&& visitObject)
{
    OriginalWorldMapCampfireVisitCountsCpu counts;
    for(const auto& instance:islands)
    {
        const auto islandOrdinal=counts.islands++;
        visitIsland(islandOrdinal,instance); // Observe skips too; do not infer emptiness.
        if(!instance.streamed)continue;
        ++counts.streamedIslands;
        std::size_t objectOrdinal=0;
        for(const auto& object:instance.objects)
        {
            visitObject(islandOrdinal,OriginalCampfireObjectListCpu::StaticObjects,objectOrdinal++,object);
            ++counts.staticObjects;
        }
        objectOrdinal=0;
        for(const auto& object:instance.interactionObjects)
        {
            visitObject(islandOrdinal,OriginalCampfireObjectListCpu::InteractionObjects,objectOrdinal++,object);
            ++counts.interactionObjects;
        }
    }
    return counts;
}
} // namespace PirateRender
