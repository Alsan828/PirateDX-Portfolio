#pragma once

namespace NearWaterHullMaterial
{
inline ComPtr<ID3D11HullShader> shader;

inline bool Matches(const WaterConstantBuffer& water)
{
    return water.waterObjectParams.y == 3.0f && water.wakeWaveMapParams.w > 0.5f &&
        water.waterProfileParams.w == 2.0f && water.leviathanWaterFocus.w <= 0.5f &&
        water.shipWakeParams2.z > 0.0f && water.shipWakeParams2.y > water.shipWakeParams2.x;
}

inline std::string Source(std::string source)
{
    constexpr char anchor[] = "    uint localCaps = (uint)waterLodControls.w;";
    const auto index = source.find(anchor);
    if (index == std::string::npos || source.find(anchor, index + 1) != std::string::npos) return {};
    // All wake, near-camera and ship refinements have faded to one at these
    // distances. Both patches sharing the edge keep their original factor.
    source.insert(index, R"NEARHS(    [branch] if (geometryLodDistance >= 180.0f && edgeDistance >= 64.0f &&
        leviathanWaterFocus.w <= 0.5f)
    {
        float2 hull = ShipLocalXZ(edgeMidpoint.xz);
        float outside = max(abs(hull.x) - shipWakeParams2.z,
            max(shipWakeParams2.x - hull.y, hull.y - shipWakeParams2.y));
        if (outside >= 70.0f || waterObjectParams.y <= 0.5f || shipWakeParams2.z <= 0.0f ||
            shipWakeParams2.y <= shipWakeParams2.x) return max(worldSpaceFactor, projectedFactor);
    }
)NEARHS");
    return source;
}
}

namespace NearWaterDomainMaterial
{
inline ComPtr<ID3D11DomainShader> shader;

inline bool Matches(const WaterConstantBuffer& water)
{
    const auto& bands = water.waveTuneBands;
    const auto& seed = water.waveTuneSeed;
    const auto& transition = water.waveTuneTransition;
    return transition.x == 1.f && transition.z == 0.f &&
        bands.x == 1.f && bands.y == 1.f && bands.z == 1.f && bands.w == 0.f &&
        seed.x == 0.f && seed.y == 1.f && seed.z == 1.f && seed.w == 0.f &&
        water.oceanFlowParams.z == 0.5798642635345459f && water.oceanFlowParams.w == 0.8147131204605103f;
}

inline std::string Source(std::string source)
{
    // Only the two constant-buffer names change. Both fields retain their original offsets.
    const auto replaceOnce = [&](const char* from, const char* to) {
        const auto index = source.find(from);
        if (index == std::string::npos || source.find(from, index + 1) != std::string::npos) return false;
        source.replace(index, std::strlen(from), to);
        return true;
    };
    if (!replaceOnce("    float4 waveTuneTransition;", "    float4 domainWaveTransition;") ||
        !replaceOnce("    float4 oceanFlowParams;", "    float4 domainOceanFlow;")) return {};
    if (!replaceOnce("Texture2D sceneTexture : register(t0);", R"NEARDS(// Settled voyage domain-shader controls, selected from the actual draw constants.
#define waveTuneTransition float4(1,domainWaveTransition.y,0,domainWaveTransition.w)
#define waveTuneBands float4(1,1,1,0)
#define waveTuneSeed float4(0,1,1,0)
#define oceanFlowParams float4(domainOceanFlow.xy,asfloat(0x3F1471FCu),asfloat(0x3F50910Au))
Texture2D sceneTexture : register(t0);)NEARDS")) return {};
    return source;
}
}
