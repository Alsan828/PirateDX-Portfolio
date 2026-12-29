#pragma once

// Dedicated instanced rain stages. The physical position and lighting are
// supplied by the existing CPU world-rain path. Keep the unlit color response
// and atmospheric-fog functions equal to the shared mesh path; the latter use
// the same b3 atmosphere-cut and b8 world-curvature frame bindings.
inline constexpr const char* kRainInstancedShader = R"RAININST(
cbuffer RainInstanceFrame : register(b0)
{
    matrix view;
    matrix projection;
    float4 cameraPositionTime;
    float4 fogColor;
    float4 fogParams;
    float4 fogSunDirection;
    float4 fogSunColorIntensity;
    float4 fogAmbientColor;
    float4 fogNoiseParams;
    float4 fogShadowParams;
    float4 fogPhysicalParams;
    float4 grassInteractionParams; // zero, as in the existing unlit rain packet
};

struct RainVSIn
{
    float3 position : POSITION;
    float4 color : COLOR0;
    float4 worldRow0 : WORLD0;
    float4 worldRow1 : WORLD1;
    float4 worldRow2 : WORLD2;
    float4 worldRow3 : WORLD3;
    float4 instanceColor : COLOR1;
};
struct RainVSOut
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float3 worldPosition : TEXCOORD0;
    float viewDepth : TEXCOORD1;
};
RainVSOut VSRainInstanced(RainVSIn input)
{
    RainVSOut output;
    float4 local = float4(input.position, 1.0f);
    float3 worldPosition = local.x * input.worldRow0.xyz +
        local.y * input.worldRow1.xyz + local.z * input.worldRow2.xyz + input.worldRow3.xyz;
    float3 renderPosition = projection[3][3] < .5f
        ? WorldCurvatureRenderPoint(worldPosition) : worldPosition;
    float4 viewPosition = mul(float4(renderPosition, 1.0f), view);
    output.position = mul(viewPosition, projection);
    // Saturate only after vertex alpha and the artist multiplier combine.
    // Transparent feather vertices remain transparent at every visibility.
    output.color = input.color * input.instanceColor;
    output.worldPosition = worldPosition;
    output.viewDepth = max(viewPosition.z, 0.0f);
    return output;
}

float Hash21(float2 p)
{
    p = frac(p * float2(123.34f, 345.45f));
    p += dot(p, p + 34.345f);
    return frac(p.x * p.y);
}

float Noise2D(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    float a = Hash21(i);
    float b = Hash21(i + float2(1.0f, 0.0f));
    float c = Hash21(i + float2(0.0f, 1.0f));
    float d = Hash21(i + float2(1.0f, 1.0f));
    float2 u = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float Fbm2D(float2 p)
{
    float value = Noise2D(p) * 0.52f;
    value += Noise2D(p * 2.13f + 17.7f) * 0.31f;
    value += Noise2D(p * 4.07f - 31.1f) * 0.17f;
    return value;
}


float FogShadowAt(float3 worldPosition)
{
    float time = fogNoiseParams.z;
    float scale = max(fogShadowParams.y, 0.001f);
    float2 wind = float2(time * (0.010f + scale * 0.80f), -time * (0.007f + scale * 0.42f));
    float2 sunSlide = normalize(fogSunDirection.xz + float2(0.001f, 0.001f));
    float broad = Fbm2D(worldPosition.xz * scale + wind + sunSlide * worldPosition.y * scale * 0.55f);
    float streak = Noise2D(worldPosition.xz * (scale * 2.65f) + float2(-wind.y, wind.x) * 1.7f + sunSlide * dot(worldPosition.xz, sunSlide) * scale * 0.16f);
    float shadowPattern = smoothstep(0.28f, 0.84f, broad * 0.68f + streak * 0.32f);
    float strength = saturate(fogShadowParams.x);
    float highSoftening = saturate((worldPosition.y - fogPhysicalParams.z) / max(fogPhysicalParams.y, 0.1f));
    return lerp(1.0f, 0.36f + shadowPattern * 0.64f, strength * (1.0f - highSoftening * 0.35f));
}

float PhaseHG(float cosTheta, float g)
{
    float gg = g * g;
    float denom = max(0.08f, 1.0f + gg - 2.0f * g * cosTheta);
    return (1.0f - gg) / pow(denom, 1.5f);
}

float HeightFogDensityAt(float y)
{
    float heightFalloff = max(fogPhysicalParams.y, 0.10f);
    float baseHeight = fogPhysicalParams.z;
    float aboveBase = max(y - baseHeight, 0.0f);
    float lowPool = 1.0f + (1.0f - smoothstep(baseHeight, baseHeight + 1.8f, y)) * 0.55f;
    return exp(-aboveBase / heightFalloff) * lowPool;
}

float HeightFogOpticalDepth(float3 worldPosition, float viewDepth)
{
    float3 camera = cameraPositionTime.xyz;
    float midY = (camera.y + worldPosition.y) * 0.5f;
    float nearY = lerp(camera.y, worldPosition.y, 0.22f);
    float farY = lerp(camera.y, worldPosition.y, 0.78f);
    float densitySample =
        HeightFogDensityAt(midY) * 0.50f +
        HeightFogDensityAt(nearY) * 0.25f +
        HeightFogDensityAt(farY) * 0.25f;
    float horizonBoost = saturate(1.0f - abs(normalize(worldPosition - camera).y) * 1.45f);
    float extinction = max(fogPhysicalParams.x, 0.00001f);
    float opticalDepth = extinction * viewDepth * densitySample * (0.80f + horizonBoost * 0.34f);
    [branch] if (atmosphereCutMeta.x > .5f)
    {
        float3 mediumStart = lerp(camera, worldPosition, saturate(fogParams.x / max(viewDepth, .001f)));
        opticalDepth *= AtmosphereCutHeightSegmentDensity(mediumStart, worldPosition,
            float4(fogPhysicalParams.z, max(fogPhysicalParams.y, .1f), 1.8f, .55f));
    }
    return opticalDepth;
}

float3 FogScatterColor(float3 worldPosition, float3 rayDir, float density)
{
    float3 sunDir = normalize(fogSunDirection.xyz + float3(0.0001f, 0.0001f, 0.0001f));
    float sunVisible = saturate(fogSunColorIntensity.a);
    float sunFacing = saturate(dot(rayDir, sunDir));
    float phase = PhaseHG(sunFacing, fogPhysicalParams.w);
    float forwardScatter = phase * 0.38f + pow(sunFacing, 18.0f) * 0.88f;
    float horizonScatter = saturate(1.0f - abs(rayDir.y) * 2.15f) * 0.26f;
    float shadow = FogShadowAt(worldPosition);
    float heightLift = saturate((worldPosition.y - fogPhysicalParams.z) / max(fogPhysicalParams.y, 0.1f));
    float3 ambient = saturate(fogAmbientColor.rgb) * max(fogAmbientColor.a, 0.0f);
    float3 baseScatter = saturate(fogColor.rgb) * (0.42f + horizonScatter + heightLift * 0.10f);
    float3 sunScatter = saturate(fogSunColorIntensity.rgb) * sunVisible * (0.05f + forwardScatter) * shadow;
    float3 litFog = baseScatter * (0.38f + ambient * 1.55f) + sunScatter;
    float stormCool = saturate(fogShadowParams.x * 0.85f);
    litFog = lerp(litFog, litFog * float3(0.72f, 0.82f, 0.96f), stormCool * (1.0f - shadow) * 0.55f);
    return saturate(litFog * (0.82f + density * 0.34f));
}

float3 ApplyAtmosphericFog(float3 color, float viewDepth, float3 worldPosition)
{
    float cutDensity = 1.0f;
    [branch] if (atmosphereCutMeta.x > .5f)
        cutDensity = AtmosphereCutSegmentDensity(
            lerp(cameraPositionTime.xyz, worldPosition, saturate(max(fogParams.x, 220.0f) / max(viewDepth, .001f))),
            worldPosition);
    float fogRange = max(fogParams.y - fogParams.x, 0.001f);
    float fogDistance = max(viewDepth - fogParams.x, 0.0f) / fogRange;
    // Exponential extinction has no finite radius at which the material flips
    // from clear to fogged. Weather changes density, not the position of a
    // camera-centred visibility wall.
    float fogAmount = (1.0f - exp(-fogDistance * 2.2f)) * saturate(fogParams.z) * saturate(fogParams.w);
    float islandAtmosphereClass = saturate(grassInteractionParams.w);
    if (islandAtmosphereClass > 0.0001f)
    {
        // Preserve enough low island mass to connect the terrain silhouette to
        // the sea. The former hierarchy erased terrain first while allowing
        // buildings and palms to survive, making distant islands appear to
        // float. Attached objects keep a height-independent haze floor so they
        // cannot become clearer than the terrain supporting them.
        float islandDistance = grassInteractionParams.z;
        float distanceLayer = 1.0f - exp(-max(islandDistance - 220.0f, 0.0f) * 0.0065f);
        float heightAboveSea = max(worldPosition.y - 0.04f, 0.0f);
        float lowAir = exp(-heightAboveSea / lerp(4.8f, 8.2f, saturate(fogPhysicalParams.x * 0.70f + fogShadowParams.x * 0.24f)));
        float attachedObject = smoothstep(0.68f, 0.92f, islandAtmosphereClass);
        lowAir = max(lowAir, attachedObject * 0.62f);
        float weatherLayer = saturate(0.15f + fogParams.z * 0.46f + fogPhysicalParams.x * 0.34f + fogShadowParams.x * 0.22f);
        float breakup = Fbm2D(worldPosition.xz * 0.011f + float2(fogNoiseParams.z * 0.0025f, -fogNoiseParams.z * 0.0017f));
        float islandHaze = distanceLayer * lowAir * islandAtmosphereClass * weatherLayer * (0.70f + breakup * 0.30f);
        float3 maritimeScatter = saturate(fogAmbientColor.rgb * (0.70f + fogAmbientColor.a * 0.36f) + fogColor.rgb * 0.38f);
        float luminance = dot(color, float3(0.30f, 0.59f, 0.11f));
        float3 desaturated = lerp(color, lerp(luminance.xxx, color, 0.66f), distanceLayer);
        if (cutDensity < 1.0f)
        {
            desaturated = lerp(color, desaturated, cutDensity);
            islandHaze = AtmosphereCutOpacity(saturate(islandHaze * 0.72f), cutDensity) / .72f;
        }
        color = lerp(desaturated, maritimeScatter, saturate(islandHaze * 0.72f));
    }
    if (fogAmount <= 0.0001f)
    {
        return color;
    }

    float3 rayDir = normalize(worldPosition - cameraPositionTime.xyz);
    float time = fogNoiseParams.z;
    float distanceNoise = Fbm2D(worldPosition.xz * max(fogNoiseParams.x * 0.42f, 0.001f) + float2(time * 0.006f, -time * 0.004f));
    float horizonAir = saturate(1.0f - abs(rayDir.y) * 1.70f);
    float opticalDepth = HeightFogOpticalDepth(worldPosition, viewDepth);
    float transmittance = exp(-opticalDepth * lerp(0.82f, 1.24f, distanceNoise));
    float density = saturate((1.0f - transmittance) * fogAmount * (0.90f + horizonAir * 0.22f));
    float3 scatter = FogScatterColor(worldPosition, rayDir, density);
    float aerialLift = saturate((viewDepth - fogParams.x) / max(fogParams.y * 0.62f, 1.0f)) * horizonAir;
    scatter = lerp(scatter, saturate(fogAmbientColor.rgb * (0.72f + fogAmbientColor.a) + fogColor.rgb * 0.34f), aerialLift * 0.32f);
    return color * (1.0f - density * 0.72f) + scatter * density;
}

float4 PSRainInstanced(RainVSOut input) : SV_TARGET0
{
    float3 color = input.color.rgb;
    float luminance = dot(color, float3(0.30f, 0.59f, 0.11f));
    color = lerp(color * 0.86f, color * 1.12f, smoothstep(0.12f, 0.78f, luminance));
    color = ApplyAtmosphericFog(color, input.viewDepth, input.worldPosition);
    return float4(saturate(color), saturate(input.color.a));
}
)RAININST";
