#pragma once

// No distance/quality threshold. Only algebraically zero depth-weighted terms
// are skipped; crest carriers, wake neighbours and shoreline settling remain.
namespace TownWaterZeroWork
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_WATER_ZERO_DRY_WORK",false);
inline const std::array<const char*,4> anchors{
    "float4 StormWaveShader(float2 worldXZ, float time, float largeWaveFactor)\n{",
    "float4 OceanSpectrumShader(float2 worldXZ, float time, float3 frequencyFactors)\n{",
    "float4 OceanGerstnerShader(float2 worldXZ, float time, float3 frequencyFactors)\n{",
    "float4 OceanPatchDetailShader(float2 worldXZ, float time, float3 frequencyFactors, int octaveCount)\n{"};
inline const std::array<const char*,4> guards{
    "\n    [branch] if(largeWaveFactor==0) return 0;",
    "\n    [branch] if(all(frequencyFactors==0)) return float4(0,0,0,saturate(OceanWaveSetShader(worldXZ,time)*.20f-.18f));",
    "\n    [branch] if(all(frequencyFactors==0)) return 0;",
    "\n    [branch] if(frequencyFactors.y==0 && frequencyFactors.z==0) return 0;"};
inline std::string Apply(std::string source)
{
    if(!requested)return source;
    for(size_t i=0;i<anchors.size();++i)
    {
        const auto at=source.find(anchors[i]);
        if(at==std::string::npos||source.find(anchors[i],at+1)!=std::string::npos)
            throw std::runtime_error("Water zero-work source contract changed");
        source.insert(at+std::strlen(anchors[i]),guards[i]);
    }
    return source;
}
}
