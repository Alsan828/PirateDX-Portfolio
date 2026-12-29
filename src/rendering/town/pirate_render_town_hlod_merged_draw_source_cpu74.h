#pragma once
// Genuine CPU draw ingredients from the original once UploadMerged. These
// scalar values accompany the SAME completed72 batch; not native GPU Ready.
#include "rendering/scene/pirate_render_original_object_materialization_cpu.h"
#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace PirateRender
{
struct OriginalTownHlodMergedBoundsCpu74
{
    DirectX::XMFLOAT3 minimum{},maximum{},localBoundsCenter{};
    float localBoundsMinY=0,localBoundsMaxY=0,localBoundsRadius=0;
};
template<class Vertices>
inline OriginalTownHlodMergedBoundsCpu74 ProduceOriginalTownHlodMergedBoundsCpu74(const Vertices& vertices)
{
    using namespace DirectX;
    OriginalTownHlodMergedBoundsCpu74 source;
    XMFLOAT3 lo{FLT_MAX,FLT_MAX,FLT_MAX},hi{-FLT_MAX,-FLT_MAX,-FLT_MAX};
    for(const auto& v:vertices)
    {
        lo={std::min(lo.x,v.position.x),std::min(lo.y,v.position.y),std::min(lo.z,v.position.z)};
        hi={std::max(hi.x,v.position.x),std::max(hi.y,v.position.y),std::max(hi.z,v.position.z)};
    }
    source.localBoundsCenter={(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f};source.localBoundsMinY=lo.y;source.localBoundsMaxY=hi.y;
    source.localBoundsRadius=XMVectorGetX(XMVector3Length(XMVectorSubtract(XMLoadFloat3(&hi),XMLoadFloat3(&lo))))*.5f+.01f;
    source.minimum=lo;source.maximum=hi;
    return source;
}
template<class Mesh,class Surface,class Vertices>
inline OriginalTownHlodMergedBoundsCpu74 ProduceAndApplyOriginalTownHlodMergedBoundsCpu74(
    Mesh& mesh,Surface& surface,const Vertices& vertices)
{
    const auto source=ProduceOriginalTownHlodMergedBoundsCpu74(vertices);
    mesh.localBoundsCenter=source.localBoundsCenter;mesh.localBoundsMinY=source.localBoundsMinY;
    mesh.localBoundsMaxY=source.localBoundsMaxY;mesh.localBoundsRadius=source.localBoundsRadius;
    surface.localBoundsMinimum=source.minimum;surface.localBoundsMaximum=source.maximum;
    return source;
}
// Only BuildMerged's successful actual fresh Object can populate this slot.
// geometry and material stay the enclosing batch's existing genuine owners.
// No second full Object/scene/stream vector, raw SRV conversion or GPU witness.
struct OriginalTownHlodMergedDrawSourceCpu74
{
    OriginalObjectMaterializationCpu41 object;
    OriginalTownHlodMergedBoundsCpu74 bounds;
    std::size_t outputObjectOrdinal=0;
    std::uint32_t vertexCount=0,indexCount=0; // Actual original uploaded mesh values, not native residency.
};
} // namespace PirateRender
