#pragma once

// Device-independent classification of source parts that must stay outside a
// building HLOD. Both graphics backends use this when establishing the
// replaceable group's bounds and draw representation.
#include "resources/town/pirate_town_asset_data.h"
#include <DirectXMath.h>
#include <algorithm>
#include <cctype>
#include <string>
#include <limits>
#include <stdexcept>

namespace TownHlodSourcePolicy
{
inline bool KeepIndependent(const pirate::town::Mesh& mesh,
    const pirate::town::Material& material)
{
    std::string name=mesh.name;
    std::transform(name.begin(),name.end(),name.begin(),
        [](unsigned char c){return static_cast<char>(std::tolower(c));});
    return name.find("notice")!=std::string::npos ||
        name.find("interactive")!=std::string::npos ||
        name.find("movable")!=std::string::npos ||
        pirate::town::IsTownThinGlass(material) || material.baseFactor[3]<1.f;
}

struct OriginalGroupBounds
{
    DirectX::XMFLOAT3 center{};
    float radius=0;
};

// Actual post-batch original geometry, never candidate HLOD bounds. Preserve
// the loader's float accumulation and DirectX length arithmetic exactly.
inline OriginalGroupBounds BuildOriginalGroupBounds(const pirate::town::Asset& asset)
{
    const float largest=std::numeric_limits<float>::max();
    DirectX::XMFLOAT3 lo{largest,largest,largest},hi{-largest,-largest,-largest};
    for(const auto& part:asset.meshes)if(!KeepIndependent(part,asset.materials[part.material]))
    {
        lo={std::min(lo.x,part.boundsMin[0]),std::min(lo.y,part.boundsMin[1]),std::min(lo.z,part.boundsMin[2])};
        hi={std::max(hi.x,part.boundsMax[0]),std::max(hi.y,part.boundsMax[1]),std::max(hi.z,part.boundsMax[2])};
    }
    if(lo.x>hi.x || lo.y>hi.y || lo.z>hi.z)throw std::runtime_error("Town HLOD has no replaceable source meshes");
    return {{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f},
        DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMVectorSubtract(
            DirectX::XMLoadFloat3(&hi),DirectX::XMLoadFloat3(&lo))))*.5f};
}
}
