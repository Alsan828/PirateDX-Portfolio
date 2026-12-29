#pragma once

namespace PirateRender
{
// Canonical DX11 late-additive pixel source. Keep both MRT outputs and the
// original 592-byte b0 prefix; readiness of a native pass is a separate proof.
inline constexpr const char* kOriginalWeaponTrailPixelShader = R"TRAIL(
cbuffer SceneConstants : register(b0)
{
    float4x4 world; float4x4 view; float4x4 projection; float4x4 lightViewProjection;
    float4 cameraPositionTime; float4 fogColor; float4 fogParams; float4 volumeFogParams;
    float4 fogSunDirection; float4 fogSunColorIntensity; float4 fogAmbientColor; float4 fogNoiseParams;
    float4 fogShadowParams; float4 fogPhysicalParams; float4 localLightPositionRadius; float4 localLightColorIntensity;
    float4 localLightParams; float4 sceneLightDirection; float4 sceneLightColorIntensity; float4 sceneLightingParams;
    float4 sceneMaterialParams; float4 sceneCloudShadowParams; float4 sceneWindParams; float4 sailAnimParams;
    float4 grassInteractionParams;
};
struct PSIn
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float viewDepth : TEXCOORD0;
    float3 localPosition : TEXCOORD1;
    float3 worldPosition : TEXCOORD2;
    float4 shadowPosition : TEXCOORD3;
    float2 uv : TEXCOORD4;
    float2 flags : TEXCOORD5;
};
struct PSOut
{
    float4 color : SV_TARGET0;
    float4 normalMask : SV_TARGET1;
};
float Hash21(float2 p)
{
    p = frac(p * float2(123.34f, 345.45f));
    p += dot(p, p + 34.345f);
    return frac(p.x * p.y);
}
float ValueNoise(float2 p)
{
    float2 cell = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float n00 = Hash21(cell);
    float n10 = Hash21(cell + float2(1.0f, 0.0f));
    float n01 = Hash21(cell + float2(0.0f, 1.0f));
    float n11 = Hash21(cell + float2(1.0f, 1.0f));
    return lerp(lerp(n00, n10, f.x), lerp(n01, n11, f.x), f.y);
}
float TrailFbm(float2 p)
{
    float value = ValueNoise(p) * 0.58f;
    value += ValueNoise(p * 2.07f + 7.13f) * 0.28f;
    value += ValueNoise(p * 4.11f + 17.71f) * 0.14f;
    return value;
}
PSOut PSMain(PSIn input)
{
    PSOut output;
    float time = cameraPositionTime.w;
    float side = saturate(input.uv.y);
    float along = saturate(input.uv.x);
    if (input.flags.x > 10.5f)
    {
        // Sky eyes/strips carry signed depth below the actual local wave in y.
        // The ordinary late pass keeps its existing depth-tested air treatment.
        float alpha = saturate(input.color.a);
        clip(alpha - 0.003f);
        float3 emission = max(input.color.rgb, 0.0f) * 1.75f;
#ifdef SKY_UNDERWATER_GLOW
        clip(input.flags.y);
        float3 toEye = cameraPositionTime.xyz - input.worldPosition;
        float eyeDistance = max(length(toEye), 0.001f);
        float wetPath = min(eyeDistance, input.flags.y / max(abs(toEye.y) / eyeDistance, 0.20f));
        // Absorb along the glowing fragment's own water path, never the distant
        // opaque seabed behind it. Keep the stylized red readable down to 20 m.
        emission *= exp(-float3(0.016f, 0.012f, 0.010f) * wetPath);
        alpha *= smoothstep(0.0f, 0.10f, input.flags.y);
#endif
        output.color = float4(emission, alpha);
        output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
        return output;
    }
    if (input.flags.x > 9.5f)
    {
        float radius = length(input.uv * 2.0f - 1.0f);
        float core = exp(-radius * radius * 28.0f);
        float halo = exp(-radius * radius * 5.5f) * (1.0f - smoothstep(0.7f, 1.0f, radius));
        float alpha = saturate(input.color.a * (core + halo * 0.48f));
        clip(alpha - 0.002f);
        float3 tint = volumeFogParams.y < 0.0f ? float3(0.46f, 0.72f, 1.0f) : input.color.rgb;
        output.color = float4(lerp(tint, float3(1, 1, 1), core) * (3.0f + core * 5.0f), alpha);
        output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
        return output;
    }
    if (input.flags.x > 8.5f)
    {
        float across = 1.0f - smoothstep(0.08f, 0.50f, abs(side - 0.5f));
        float tail = smoothstep(0.0f, 0.85f, along);
        float alpha = saturate(input.color.a * across * tail);
        clip(alpha - 0.003f);
        float3 hot = volumeFogParams.y < 0.0f ? float3(0.30f, 0.65f, 1.0f) : input.color.rgb;
        output.color = float4(lerp(hot, float3(1.0f, 0.98f, 0.82f), pow(along, 6.0f)) * 3.2f, alpha);
        output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
        return output;
    }
    // Other additive effects share this pixel shader in the current renderer.
    if (input.flags.x > 7.5f)
    {
        // CPU vertices carry feathered coverage and a stable discharge envelope.
        float alpha = saturate(input.color.a);
        clip(alpha - 0.003f);
        output.color = float4(max(input.color.rgb, 0.0f) * 1.75f, alpha);
        output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
        return output;
    }
    // Keep their established treatment; sampled ribbon vertices identify
    // themselves with flags.x >= 3 and enter the advanced path below.
    if (input.flags.x < 2.5f)
    {
        float legacyEdge = pow(saturate(sin(side * 3.14159265f)), 0.42f);
        float legacyNoise = Hash21(float2(floor(along * 34.0f - time * 18.0f), floor(side * 7.0f + time * 5.0f)));
        float legacyAlpha = saturate(input.color.a * legacyEdge * (0.78f + legacyNoise * 0.22f));
        clip(legacyAlpha - 0.008f);
        output.color = float4(max(input.color.rgb, 0.0f) * (1.45f + legacyEdge * 1.65f), legacyAlpha);
        output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
        return output;
    }
    float normalizedAge = saturate(input.flags.x - 3.0f);
    bool cannonSmoke = input.flags.y > 2.5f;
    float layer = input.flags.y - (cannonSmoke ? 3.0f : 0.0f);
    float isCore = step(1.5f, layer);
    float isBody = step(0.5f, layer) * (1.0f - isCore);
    float isAura = 1.0f - isBody - isCore;

    // Soft outside layer, readable colored blade body and a razor-bright core
    // have deliberately different cross-section profiles.
    float edgeBase = saturate(1.0f - abs(side * 2.0f - 1.0f));
    float edgePower = isAura * 1.65f + isBody * 0.82f + isCore * 0.34f;
    float edge = pow(edgeBase, edgePower);
    float tail = pow(smoothstep(0.0f, 0.18f, along), isAura * 1.8f + isBody * 1.15f + isCore * 0.72f);
    float life = pow(1.0f - normalizedAge, isAura * 1.25f + isBody * 0.90f + isCore * 0.62f);

    float2 noiseUv = float2(along * 8.0f - time * 2.7f, side * 3.4f + time * 0.34f);
    float broadNoise = TrailFbm(noiseUv);
    float filaments = 0.5f + 0.5f * sin(along * 76.0f - time * 12.0f + broadNoise * 8.0f + side * 5.0f);
    float dissolveField = broadNoise * 0.74f + filaments * 0.26f;
    float dissolve = smoothstep(0.20f + normalizedAge * 0.34f, 0.66f, dissolveField);
    dissolve = lerp(dissolve, 0.72f + broadNoise * 0.28f, isBody);
    dissolve = lerp(dissolve, 1.0f, isCore);

    float alpha = saturate(input.color.a * edge * tail * life * dissolve);
    if (cannonSmoke)
    {
        // Five times optical thickness, after the original feather/life/noise:
        // T_new = T_old^5. Bounded absorption, not additive brightness or width.
        float transmission = 1.0f - alpha;
        float transmission2 = transmission * transmission;
        alpha = 1.0f - transmission2 * transmission2 * transmission;
        clip(alpha - 0.004f);
        float3 smoke = float3(0.035f, 0.032f, 0.028f);
        float fogRange = max(fogParams.y - fogParams.x, 0.001f);
        float fog = saturate((input.viewDepth - fogParams.x) / fogRange) * saturate(fogParams.z) * 0.28f;
        output.color = float4(lerp(smoke, fogColor.rgb * 0.42f, fog), alpha);
        output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
        return output;
    }
    clip(alpha - 0.004f);
    float intensity = isAura * 1.75f + isBody * 3.10f + isCore * 6.20f;
    float hotCenter = pow(edgeBase, 3.5f) * (isBody * 0.45f + isCore * 1.25f);
    float3 color = max(input.color.rgb, 0.0f) * (intensity + hotCenter);
    float fogRange = max(fogParams.y - fogParams.x, 0.001f);
    float fog = saturate((input.viewDepth - fogParams.x) / fogRange) * saturate(fogParams.z) * 0.28f;
    color = lerp(color, fogColor.rgb * 0.42f, fog);
    output.color = float4(color, alpha);
    output.normalMask = float4(0.5f, 0.5f, 1.0f, 0.0f);
    return output;
}
)TRAIL";
}
