#pragma once

namespace VoyageWaterMaterial
{
inline ComPtr<ID3D11PixelShader> shader;
inline ComPtr<ID3D11PixelShader> nearShader;

inline bool Matches(const WaterConstantBuffer& water)
{
    const auto& look = water.waterLookWeights;
    const auto& transition = water.waveTuneTransition;
    const float flags = water.waterLodControls.w;
    if (!(flags >= 0.0f && flags <= 16777215.0f)) return false;
    constexpr unsigned cameraLod = 1u << 15, pixelNormals = 1u << 21;
    return water.waterProfileParams.x == 1.0f && look.x == 0.0f && look.y == 1.0f &&
        look.z == 0.0f && look.w == 0.0f && water.waterObjectParams.y == 3.0f &&
        transition.z <= 0.0f && transition.x >= 1.0f &&
        (static_cast<unsigned>(flags) & (cameraLod | pixelNormals)) == 0;
}

// These are the b0 components folded into NearSource. Other components, including
// time, foam, sun, wind speed, wave shape and R8 weather, remain live on every draw.
inline bool NearMatches(const WaterConstantBuffer& water)
{
    const auto& bands = water.waveTuneBands;
    const auto& seed = water.waveTuneSeed;
    if (!(bands.x == 1 && bands.y == 1 && bands.z == 1 && bands.w == 0 &&
        seed.x == 0 && seed.y == 1 && seed.w == 0 && water.waveTuneOptics.w == 0 &&
        water.swimmerWakeMapParams.w == 0 && water.wakeFoamDebugParams.x == 0 &&
        water.wakeFoamDebugParams.w == 3 && water.renderStepControls.x == 4 &&
        water.weatherResolveParams.z == 1 && water.crestTranslucencyParams.x == 0 &&
        water.waterProfileParams.z == 0 && water.oceanFlowParams.z == 0.5798642635345459f &&
        water.oceanFlowParams.w == 0.8147131204605103f)) return false;
    for (size_t i = 2; i < std::size(water.islandData); ++i)
        if (!(water.islandData[i].w < 0.5f)) return false;
    return Matches(water);
}

inline ID3D11PixelShader* Select(const WaterConstantBuffer& water, bool nearWorldSea = false)
{
    if (auto* vision = PirateSkyRavager::Vision::WaterShader()) return vision;
    // Live wake pages must use the same general material throughout the voyage.
    // DeckWater can still select its matching low-camera general program.
    if (water.wakeWaveMapParams.w > 0.5f) return g_renderer.waterPs.Get();
    if (nearWorldSea && nearShader && NearMatches(water)) return nearShader.Get();
    return shader && Matches(water) ? shader.Get() : g_renderer.waterPs.Get();
}

// The original material is authoritative. A changed or ambiguous anchor makes
// the optional program unavailable until its construction has been reviewed.
struct Edit { const char* original; const char* specialized; };

template<size_t N>
inline std::string Apply(std::string source, const Edit (&edits)[N])
{
    for (const auto& edit : edits) {
        const auto at = source.find(edit.original);
        if (at == std::string::npos || source.find(edit.original, at + 1) != std::string::npos) return {};
        source.replace(at, std::strlen(edit.original), edit.specialized);
    }
    return source;
}

inline std::string Source(std::string source)
{
    constexpr Edit edits[] = {
        {R"WS(float4 WaveTuneLerp4()WS", R"WS(#define WaveTuneBlend(time) (1.0f)
float4 WaveTuneLerp4()WS"},
        {R"WS(float4 waterProfileParams;)WS", R"WS(float4 generalWaterProfileParams;
#define waterProfileParams float4(1.0f, generalWaterProfileParams.yzw)
)WS"},
        {R"WS(float4 waterLookWeights;)WS", R"WS(float4 generalWaterLookWeights;
#define waterLookWeights float4(0.0f,1.0f,0.0f,0.0f)
)WS"},
        {R"WS(float4 waterObjectParams;)WS", R"WS(float4 generalWaterObjectParams;
#define waterObjectParams float4(generalWaterObjectParams.x,3.0f,generalWaterObjectParams.zw)
)WS"},
        {R"WS(bool CameraWaterLodEnabled()
{
    return (((uint)waterLodControls.w) & 32768u) != 0u;
})WS", R"WS(bool CameraWaterLodEnabled()
{return false;})WS"},
        {R"WS(bool WaterPixelNormalsEnabled()
{return waterObjectParams.y>0.5f&&((((uint)waterLodControls.w)>>21u)&1u)!=0u;})WS", R"WS(bool WaterPixelNormalsEnabled()
{return false;})WS"}
    };
    return Apply(std::move(source), edits);
}

// Keep the cbuffer layout and resource slots shared with the original material.
// The source-bound optimized cache is optional; a missing entry uses Select's fallback.
inline std::string NearSource(const std::string& voyageSource)
{
    constexpr Edit edits[] = {
        {R"NW(    float4 oceanFlowParams;)NW", R"NW(    float4 nearUniform_oceanFlowParams;)NW"},
        {R"NW(    float4 weatherResolveParams;
    float4 wakeFoamDebugParams;)NW", R"NW(    float4 nearUniform_weatherResolveParams;
    float4 nearUniform_wakeFoamDebugParams;)NW"},
        {R"NW(    float4 swimmerWakeMapParams;)NW", R"NW(    float4 nearUniform_swimmerWakeMapParams;)NW"},
        {R"NW(    float4 renderStepControls;)NW", R"NW(    float4 nearUniform_renderStepControls;)NW"},
        {R"NW(    float4 waveTuneBands, waveTuneScales, waveTuneGroups, waveTuneShape, waveTuneOptics, waveTuneSeed;)NW", R"NW(    float4 waveTuneBands, waveTuneScales, waveTuneGroups, waveTuneShape, nearUniform_waveTuneOptics, nearUniform_waveTuneSeed;)NW"},
        {R"NW(    float4 crestTranslucencyParams, crestTranslucencyParams2;)NW", R"NW(    float4 nearUniform_crestTranslucencyParams, crestTranslucencyParams2;)NW"},
        {R"NW(Texture2D sceneTexture : register(t0);)NW", R"NW(// Common ordinary-voyage settings verified on the CPU before selecting this program.
#define waveTuneBands float4(1,1,1,0)
#define waveTuneSeed float4(0,1,nearUniform_waveTuneSeed.z,0)
#define waveTuneOptics float4(nearUniform_waveTuneOptics.xyz,0)
#define swimmerWakeMapParams float4(nearUniform_swimmerWakeMapParams.xyz,0)
#define wakeFoamDebugParams float4(0,nearUniform_wakeFoamDebugParams.yz,3)
#define renderStepControls float4(4,nearUniform_renderStepControls.yzw)
#define weatherResolveParams float4(nearUniform_weatherResolveParams.xy,1,nearUniform_weatherResolveParams.w)
#define crestTranslucencyParams float4(0,nearUniform_crestTranslucencyParams.yzw)
#undef waterProfileParams
#define waterProfileParams float4(1,generalWaterProfileParams.y,0,generalWaterProfileParams.w)
#define oceanFlowParams float4(nearUniform_oceanFlowParams.xy,0.5798642635345459,0.8147131204605103)
Texture2D sceneTexture : register(t0);)NW"},
        {R"NW(    for (int i = 0; i < 8; ++i)
    {
        if (islandData[i].w < 0.5f))NW", R"NW(    for (int i = 0; i < 2; ++i)
    {
        if (islandData[i].w < 0.5f))NW"},
        {R"NW(    float firstHeight=0.0f,pairHeight=0.0f,firstNormalizer=0.0f,pairNormalizer=0.0f;
    float baselineAmplitude=seascapeHeight;
    float2 octaveX = float2(1.6f, 1.2f);
    float2 octaveY = float2(-1.2f, 1.6f);
    float travel = 1.0f + time * seascapeSpeed;
    float directionality = OceanDirectionalityShaderTuned(waveState);
    [loop])NW", R"NW(    float firstHeight=0.0f,pairHeight=0.0f,firstNormalizer=0.0f,pairNormalizer=0.0f;
    float baselineAmplitude=seascapeHeight;
    float2 octaveX = float2(1.6f, 1.2f);
    float2 octaveY = float2(-1.2f, 1.6f);
    float travel = 1.0f + time * seascapeSpeed;
    float directionality = OceanDirectionalityShaderTuned(waveState);
    [unroll])NW"},
        {R"NW(    [branch] if(weatherResolveParams.z>.5f)
        {
        // The finite angular sky source sees broad water slopes. Unresolved
        // capillary energy widens its footprint instead of steering a crisp cloud edge.
        float2 broadSlope=largeScaleSlope*.52f+curvatureSlope+horizonArcSlope+farFacetSlope;
        float3 broad=normalize(float3(-broadSlope.x,1.f,-broadSlope.y));
        float keepDetail=lerp(.80f,.24f,saturate(4.f*sqrt(normalVariance)+glitterFootprintFilter));
        float3 cloudNormal=normalize(lerp(broad,reflectionNormal,keepDetail));
        float3 cloudRay=reflect(-viewDir,cloudNormal);
        skyReflection=ReflectedTowerRadiance(baseSkyReflection,cloudRay,input.worldPosition,specularAaRoughness);
    }
    else {
        float cloudReflection=CloudReflectionMask(input.worldPosition.xz,reflectedRay,nearFade);
        skyReflection=CloudReflectionColor(baseSkyReflection,reflectedRay,cloudReflection);
    }
)NW", R"NW(    {
        // The finite angular sky source sees broad water slopes. Unresolved
        // capillary energy widens its footprint instead of steering a crisp cloud edge.
        float2 broadSlope=largeScaleSlope*.52f+curvatureSlope+horizonArcSlope+farFacetSlope;
        float3 broad=normalize(float3(-broadSlope.x,1.f,-broadSlope.y));
        float keepDetail=lerp(.80f,.24f,saturate(4.f*sqrt(normalVariance)+glitterFootprintFilter));
        float3 cloudNormal=normalize(lerp(broad,reflectionNormal,keepDetail));
        float3 cloudRay=reflect(-viewDir,cloudNormal);
        skyReflection=ReflectedTowerRadiance(baseSkyReflection,cloudRay,input.worldPosition,specularAaRoughness);
    })NW"}
    };
    return Apply(voyageSource, edits);
}
}
