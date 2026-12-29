#pragma once

#include "pirate_render_mesh_upload.h"

namespace PirateRender
{
// Synchronous replacement of one MeshVertex stream. The caller retains these
// borrowed vertices until upload returns; a backend must copy them before then.
// Old destination bytes are discarded, so this payload must include every vertex
// used by the caller's next draw. Indices, draw count and bounds remain unchanged.
// Zero vertices request a discard-only update and require no source pointer.
// This is upload data, not a resource lease or permission to reuse an in-flight
// allocation. A DX12 consumer must keep its copied bytes alive through the fence.
struct DynamicMeshVertexUpdate
{
    const MeshVertex* vertices = nullptr;
    std::size_t vertexCount = 0;

    constexpr bool IsValid() const noexcept
    {
        return vertexCount <= std::numeric_limits<std::uint32_t>::max() / sizeof(MeshVertex) &&
            (vertexCount == 0 || vertices != nullptr);
    }

    constexpr std::uint32_t ByteSize() const noexcept
    {
        return IsValid() ? static_cast<std::uint32_t>(vertexCount * sizeof(MeshVertex)) : 0u;
    }
};

static_assert(std::is_standard_layout_v<DynamicMeshVertexUpdate> &&
    std::is_trivially_copyable_v<DynamicMeshVertexUpdate>);
}
