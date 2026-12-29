#pragma once

namespace OceanInteractionMaterial
{
// The base program stays byte-identical. Apply these insertions only to the
// selected low-camera variant, after all of its original source edits.
struct ShaderInsertion { const char* anchor; const char* before; };
inline constexpr ShaderInsertion insertions[] = {
    {"struct VSOut", R"OI(
cbuffer OceanInteractionDomain : register(b13) { float4 rippleDomain; float4 rippleScreen; };
Texture2D<float4> rippleState : register(t34);
// Return height and central-difference slopes in physical world coordinates.
float3 RippleSurface(float3 position)
{
    const float texel = 1.0f / 256.0f;
    float2 uv = (position.xz - rippleDomain.xy) * rippleDomain.z;
    [branch] if (any(uv <= 0.0f) || any(uv >= 1.0f)) return 0.0f;
    float cellWorld = texel / rippleDomain.z;
    float3 eyeDelta = position - cameraPositionTime.xyz;
    float distance = length(eyeDelta);
    // Approximate the water-plane footprint by the camera's pixel angle and
    // grazing foreshortening. This is continuous across tessellation patches.
    float incidence = max(0.15f, abs(eyeDelta.y) / max(distance, 0.001f));
    float pixelSpan = distance * rippleScreen.x / (max(0.01f, abs(projection[1][1])) * incidence);
    float weight = rippleDomain.w * (1.0f - smoothstep(1.5f, 6.0f, pixelSpan / cellWorld));
    [branch] if (weight <= 0.0f) return 0.0f;
    return rippleState.SampleLevel(sceneSampler,uv,0).xyz * weight;
}
)OI"},
    {"    float3 renderWorldPosition = waterObjectParams.y > .5f", R"OI(    float3 ripple = RippleSurface(worldPosition.xyz);
    worldPosition.y += ripple.x;
)OI"},
    {"    float worldVerticalScale=mul(float4(0,1,0,0),world).y;", R"OI(    // Stock PS consumes the low-frequency and aligned optical carriers.
    // Keep original crest, foam, chop, hull contact and wake histories intact.
    output.surfaceData.xy += ripple.yz;
    output.opticalAuxSlope += ripple.yz;
)OI"}
};

inline std::string Source(std::string source)
{
    for (const auto& edit : insertions) {
        const auto at = source.find(edit.anchor);
        if (at == std::string::npos || source.find(edit.anchor, at + 1) != std::string::npos)
            throw std::runtime_error("The experimental water shader no longer matches its base material.");
        source.insert(at, edit.before);
    }
    return source;
}
}
