#pragma once

namespace ObliqueSwell
{
inline ComPtr<ID3D11PixelShader> general, voyage;

// Remove the lowest optical octave at the giant's oblique viewing angles.
inline constexpr char accumulate[] = R"SWELL(if (i == 0) {
            float altitude = cameraPositionTime.y - mul(float4(0,0,0,1), world).y;
            float2 offset = worldXZ - cameraPositionTime.xz;
            float elevation = altitude * rsqrt(max(1.0f, dot(offset,offset) + altitude*altitude));
            float weight = smoothstep(36.0f,58.0f,altitude) * (1.0f-smoothstep(78.0f,96.0f,altitude)) *
                smoothstep(0.05f,0.23f,elevation) * (1.0f-smoothstep(0.66f,0.92f,elevation));
            octaveHeight *= 1.0f - weight;
        }
        height+=octaveHeight;)SWELL";

inline std::string Source(std::string source)
{
    const auto bands = source.find("float3 SeascapePixelBandsTunedWithLodDistance(");
    if (bands == std::string::npos) return {};
    const auto site = source.find("height+=octaveHeight;", bands);
    const auto end = source.find("\n}", bands);
    if (site == std::string::npos || end == std::string::npos || site >= end) return {};
    source.replace(site, std::strlen("height+=octaveHeight;"), accumulate);
    return source;
}
}
