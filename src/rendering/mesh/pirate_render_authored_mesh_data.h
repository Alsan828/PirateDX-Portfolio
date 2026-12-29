#pragma once

// CPU-only PTOWN vertex streams. The source mesh keeps its original indices
// and bounds so each backend can retain its existing upload and culling rules.
#include "pirate_render_mesh_upload.h"
#include "resources/town/pirate_town_asset_data.h"
#include <cstddef>
#include <type_traits>
#include <vector>

namespace PirateRender
{
struct AuthoredBasis
{
    DirectX::XMFLOAT3 normal;
    DirectX::XMFLOAT4 tangent;
};
static_assert(std::is_standard_layout_v<AuthoredBasis> && std::is_trivially_copyable_v<AuthoredBasis>);
static_assert(sizeof(AuthoredBasis) == 28 && offsetof(AuthoredBasis, normal) == 0 &&
    offsetof(AuthoredBasis, tangent) == 12);
static_assert(sizeof(MeshVertex) == 44 && offsetof(MeshVertex, flags) == 36);

struct AuthoredMeshData
{
    std::vector<MeshVertex> vertices;
    std::vector<AuthoredBasis> basis;
};

inline AuthoredMeshData BuildAuthoredMeshData(const pirate::town::Mesh& part,
    const pirate::town::Material& material)
{
    AuthoredMeshData result;
    result.vertices.reserve(part.vertices.size());
    result.basis.reserve(part.vertices.size());
    const DirectX::XMFLOAT4 color{material.baseFactor[0], material.baseFactor[1],
        material.baseFactor[2], material.baseFactor[3]};
    for (const auto& source : part.vertices)
    {
        result.vertices.push_back({{source.position[0], source.position[1], source.position[2]},
            color, {source.uv[0], source.uv[1]}, {0.0f, 0.0f}});
        result.basis.push_back({{source.normal[0], source.normal[1], source.normal[2]},
            {source.tangent[0], source.tangent[1], source.tangent[2], source.tangent[3]}});
    }
    return result;
}
} // namespace PirateRender
