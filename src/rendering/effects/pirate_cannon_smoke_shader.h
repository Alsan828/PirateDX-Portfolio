#pragma once

#include <DirectXMath.h>
#include <array>
#include <string>
#include "rendering/atmosphere/pirate_atmosphere_cut_shader.h"
#include "rendering/lighting/pirate_shadow_csm_shader.h"

// These are lighting proxies, not additional visible particles. Every visible
// lobe integrates only its own view-ray opacity; neighbours attenuate light.
namespace PirateCannonSmokeLighting
{
inline constexpr unsigned kMaxLobes = 16;
inline constexpr unsigned kMaxLights = 4;
struct alignas(16) Frame
{
    DirectX::XMFLOAT4 meta{0, 0, 1, 1}; // lobe/light counts, extinction/ambient gains
    std::array<DirectX::XMFLOAT4, kMaxLobes> lobeCenterRadius{}; // centre, minor radius
    std::array<DirectX::XMFLOAT4, kMaxLobes> lobeAxisExtent{}; // unit major axis, major radius
    std::array<DirectX::XMFLOAT4, kMaxLobes> lobeOptics{}; // alpha including mesh alpha, seed, age, unused
    std::array<DirectX::XMFLOAT4, kMaxLights> lightPositionRadius{};
    std::array<DirectX::XMFLOAT4, kMaxLights> lightColorIntensity{}; // actual event radiance after age envelope
};
static_assert(sizeof(Frame) == 912);
}

// Compile only PSMain (ps_5_0), paired with the ordinary mesh VS. Keeping this
// source separate avoids invalidating all ordinary mesh permutations.
inline const std::string kCannonSmokeShader = std::string(kAtmosphereCutShader) +
    kShadowCsmShader + R"CSMOKE(
cbuffer CameraConstants : register(b0)
{
    matrix world;
    matrix view;
    matrix projection;
    matrix lightViewProjection;
    float4 cameraPositionTime;
    float4 fogColor;
    float4 fogParams;
    float4 volumeFogParams;
    float4 fogSunDirection;
    float4 fogSunColorIntensity;
    float4 fogAmbientColor;
    float4 fogNoiseParams;
    float4 fogShadowParams;
    float4 fogPhysicalParams;
    float4 localLightPositionRadius;
    float4 localLightColorIntensity;
    float4 localLightParams;
    float4 sceneLightDirection;
    float4 sceneLightColorIntensity;
    float4 sceneLightingParams;
    float4 sceneMaterialParams;
    float4 sceneCloudShadowParams;
    float4 sceneWindParams;
    float4 sailAnimParams;
    float4 grassInteractionParams;
    float4 weatherResolveParams;
};
cbuffer SmokeLightingFrame : register(b1)
{
    float4 smokeLightingMeta;
    float4 smokeLobeCenterRadius[16];
    float4 smokeLobeAxisExtent[16];
    float4 smokeLobeOptics[16];
    float4 smokeLightPositionRadius[4];
    float4 smokeLightColorIntensity[4];
};
Texture2D weatherFieldTexture : register(t2);
Texture2D<float> explosionSolidDepth : register(t3);
SamplerState weatherFieldSampler : register(s2);
struct VSOut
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
struct SmokeLobe
{
    float3 center;
    float minorRadius;
    float3 axis;
    float majorRadius;
    float opacity;
    float seed;
    float age;
};
float3 SmokeSafeUnit(float3 value, float3 fallback)
{
    float squaredLength = dot(value, value);
    return squaredLength > 0.000001f ? value * rsqrt(squaredLength) : fallback;
}
float SmokeHash31(float3 p)
{
    p = frac(p * 0.1031f);
    p += dot(p, p.yzx + 33.33f);
    return frac((p.x + p.y) * p.z);
}
float SmokeNoise3D(float3 p)
{
    float3 cell = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float a = lerp(SmokeHash31(cell), SmokeHash31(cell + float3(1, 0, 0)), f.x);
    float b = lerp(SmokeHash31(cell + float3(0, 1, 0)), SmokeHash31(cell + float3(1, 1, 0)), f.x);
    float c = lerp(SmokeHash31(cell + float3(0, 0, 1)), SmokeHash31(cell + float3(1, 0, 1)), f.x);
    float d = lerp(SmokeHash31(cell + float3(0, 1, 1)), SmokeHash31(cell + float3(1, 1, 1)), f.x);
    return lerp(lerp(a, b, f.y), lerp(c, d, f.y), f.z);
}
float3 SmokeMetricVector(SmokeLobe lobe, float3 value)
{
    float minorInverse = rcp(max(lobe.minorRadius, 0.001f));
    float majorInverse = rcp(max(lobe.majorRadius, 0.001f));
    return value * minorInverse + lobe.axis * dot(value, lobe.axis) * (majorInverse - minorInverse);
}
bool SmokeRayInterval(SmokeLobe lobe, float3 origin, float3 direction, out float enter, out float leave)
{
    float3 p = SmokeMetricVector(lobe, origin - lobe.center);
    float3 d = SmokeMetricVector(lobe, direction);
    float a = max(dot(d, d), 0.000001f);
    float b = dot(p, d);
    float discriminant = b * b - a * (dot(p, p) - 1.0f);
    float chord = sqrt(max(discriminant, 0.0f));
    enter = (-b - chord) / a;
    leave = (-b + chord) / a;
    return discriminant > 0.0f && leave > max(enter, 0.0f);
}
float2 SmokeSquareRange(float center, float radius)
{
    float minimum = max(abs(center) - radius, 0.0f);
    float maximum = abs(center) + radius;
    return float2(minimum * minimum, maximum * maximum);
}
float SmokeCurveSupportRadius(SmokeLobe lobe)
{
    // Enclose the transformed physical support, including all three display
    // corrections. Both vertical drops are bounded over the physical sphere;
    // the screen correction uses their complete displaced support. Sampling
    // only transformed corners would not be safe.
    float radius = max(lobe.majorRadius, lobe.minorRadius);
    float planar = length(lobe.center.xz - curvatureEyeEnabled.xz);
    float2 radialRange = max(float2(planar - radius, planar + radius) - 70.0f, 0.0f);
    radialRange = radialRange * radialRange / 32000.0f;
    float radial = WorldCurvatureRadialDrop(lobe.center, curvatureEyeEnabled.xyz);
    float radialDeviation = max(radial - radialRange.x, radialRange.y - radial);
    float3 firstCenter = lobe.center - float3(0, radial, 0);
    float firstRadius = radius + radialDeviation;
    float2 rightXZ = normalize(curvatureRightProjectionX.xz + float2(0.0000001f, 0));
    float side = dot(lobe.center.xz - curvatureEyeEnabled.xz, rightXZ);
    float2 planarRange = max(float2(planar - radius, planar + radius), 0.0f);
    float2 crossRange = SmokeSquareRange(side, radius) / 14000.0f *
        smoothstep(170.0f, 430.0f, planarRange);
    float crossDrop = side * side / 14000.0f * smoothstep(170.0f, 430.0f, planar);
    float crossDeviation = max(crossDrop - crossRange.x, crossRange.y - crossDrop);
    float3 secondCenter = firstCenter - float3(0, crossDrop, 0);
    float secondRadius = firstRadius + crossDeviation;
    float3 relative = secondCenter - curvatureEyeEnabled.xyz;
    float x = dot(relative, curvatureRightProjectionX.xyz);
    float z = dot(relative, curvatureForwardCoverage.xyz);
    float2 absX = float2(max(abs(x) - secondRadius, 0.0f), abs(x) + secondRadius);
    float2 absZ = max(float2(abs(z) - secondRadius, abs(z) + secondRadius), 0.0001f);
    float2 ndc = absX * abs(curvatureRightProjectionX.w) / absZ.yx;
    float2 zRange = z + float2(-secondRadius, secondRadius);
    float2 arcRange = min(ndc * ndc, 1.44f) * 0.050f *
        smoothstep(120.0f, 300.0f, zRange) / max(curvatureUpProjectionY.w, 0.0001f);
    float4 products = float4(arcRange.x * zRange.x, arcRange.x * zRange.y,
        arcRange.y * zRange.x, arcRange.y * zRange.y);
    float lower = min(min(products.x, products.y), min(products.z, products.w));
    float upper = max(max(products.x, products.y), max(products.z, products.w));
    float centerNdc = x * curvatureRightProjectionX.w / max(abs(z), 0.0001f);
    float centerArc = min(centerNdc * centerNdc, 1.44f) * 0.050f *
        smoothstep(120.0f, 300.0f, z) * z / max(curvatureUpProjectionY.w, 0.0001f);
    return secondRadius + max(centerArc - lower, upper - centerArc) + 0.001f;
}
bool SmokeCurvedViewInterval(SmokeLobe lobe, float3 origin, float3 ray,
    out float enter, out float leave)
{
    float3 relative = WorldCurvatureRenderPoint(lobe.center) - origin;
    float radius = SmokeCurveSupportRadius(lobe);
    float b = dot(relative, ray);
    float3 perpendicular = relative - ray * b;
    float discriminant = radius * radius - dot(perpendicular, perpendicular);
    float chord = sqrt(max(discriminant, 0.0f));
    enter = b - chord;
    leave = b + chord;
    return discriminant > 0.0f && leave > max(enter, 0.0f);
}
float SmokeDensity(SmokeLobe lobe, float3 position)
{
    float3 side = SmokeSafeUnit(cross(lobe.axis,
        abs(lobe.axis.y) < 0.95f ? float3(0, 1, 0) : float3(1, 0, 0)), float3(1, 0, 0));
    float3 up = cross(side, lobe.axis);
    float3 relative = position - lobe.center;
    float3 q = float3(dot(relative, lobe.axis) / max(lobe.majorRadius, 0.001f),
        dot(relative, side) / max(lobe.minorRadius, 0.001f),
        dot(relative, up) / max(lobe.minorRadius, 0.001f));
    float radius = length(q);
    if (radius >= 1.0f) return 0.0f;
    // Counter-turning interior cells share the lobe's real age and world seed.
    // They are sampled in three dimensions by both view and illumination rays.
    float turn = lobe.age * (0.75f - q.x * 0.50f) * (1.0f - saturate(q.x * q.x));
    float sine, cosine;
    sincos(turn, sine, cosine);
    float3 rolled = float3(q.x, q.y * cosine - q.z * sine, q.y * sine + q.z * cosine);
    float3 seedOffset = float3(lobe.seed * 0.071f, lobe.seed * 0.113f, lobe.seed * 0.037f);
    float broad = SmokeNoise3D(rolled * 2.65f + seedOffset + float3(-lobe.age * 0.14f, 0, 0));
    float detail = SmokeNoise3D(rolled * 6.6f + seedOffset.yzx + broad * 0.8f);
    float edge = 1.0f - smoothstep(0.48f, 1.0f, radius + (broad - 0.5f) * 0.20f);
    return edge * max(0.0f, 0.34f + broad * 0.90f + detail * 0.17f);
}
float SmokeExtinction(SmokeLobe lobe)
{
    // An opacity is converted to an extinction coefficient per metre. Growing
    // a lobe changes the path length as well as its density, without adding an
    // arbitrary screen-space darkness multiplier at each overlapping card.
    float alpha = saturate(lobe.opacity);
    return -log(max(1.0f - alpha * 0.96f, 0.02f)) /
        max(lobe.minorRadius * 1.50f, 0.001f) * clamp(smokeLightingMeta.z, 0.0f, 4.0f);
}
SmokeLobe SmokeCurrentLobe(float opacity)
{
    SmokeLobe result;
    result.center = mul(float4(0, 0, 0, 1), world).xyz;
    float3 major = mul(float4(1, 0, 0, 0), world).xyz;
    float3 minor = mul(float4(0, 1, 0, 0), world).xyz;
    result.majorRadius = max(length(major), 0.001f);
    result.minorRadius = max(length(minor), 0.001f);
    result.axis = SmokeSafeUnit(major, float3(1, 0, 0));
    result.opacity = opacity;
    result.seed = volumeFogParams.y;
    result.age = max(volumeFogParams.x, 0.0f);
    return result;
}
SmokeLobe SmokeNeighbourLobe(int index)
{
    SmokeLobe result;
    result.center = smokeLobeCenterRadius[index].xyz;
    result.minorRadius = max(smokeLobeCenterRadius[index].w, 0.001f);
    result.axis = SmokeSafeUnit(smokeLobeAxisExtent[index].xyz, float3(1, 0, 0));
    result.majorRadius = max(smokeLobeAxisExtent[index].w, 0.001f);
    result.opacity = saturate(smokeLobeOptics[index].x);
    result.seed = smokeLobeOptics[index].y;
    result.age = max(smokeLobeOptics[index].z, 0.0f);
    return result;
}
float SmokeOwnOpticalDepth(SmokeLobe lobe, float3 origin, float3 direction, float reach)
{
    float enter, leave;
    if (!SmokeRayInterval(lobe, origin, direction, enter, leave)) return 0.0f;
    enter = max(enter, 0.0f);
    leave = min(leave, reach);
    float stepLength = max(leave - enter, 0.0f) / 3.0f;
    float density = 0.0f;
    [unroll] for (int sampleIndex = 0; sampleIndex < 3; ++sampleIndex)
        density += SmokeDensity(lobe, origin + direction * (enter + (sampleIndex + 0.5f) * stepLength));
    return density * stepLength * SmokeExtinction(lobe);
}
float SmokeLightTransmittance(SmokeLobe current, float3 position, float3 direction, float reach)
{
    float opticalDepth = SmokeOwnOpticalDepth(current, position, direction, reach);
    int count = clamp((int)(smokeLightingMeta.x + 0.5f), 0, 16);
    [loop] for (int index = 0; index < count; ++index)
    {
        SmokeLobe neighbour = SmokeNeighbourLobe(index);
        // The current lobe may be present in the bounded pass shortlist. Its
        // detailed local integral above is authoritative and is counted once.
        float3 separation = neighbour.center - current.center;
        bool same = dot(separation, separation) < 0.000001f && abs(neighbour.seed - current.seed) < 0.001f;
        if (same || neighbour.opacity <= 0.001f) continue;
        float enter, leave;
        if (!SmokeRayInterval(neighbour, position, direction, enter, leave)) continue;
        enter = max(enter, 0.0f);
        leave = min(leave, reach);
        if (leave <= enter) continue;
        float stepLength = (leave - enter) * 0.5f;
        float density = SmokeDensity(neighbour, position + direction * (enter + stepLength * 0.5f)) +
            SmokeDensity(neighbour, position + direction * (enter + stepLength * 1.5f));
        opticalDepth += density * stepLength * SmokeExtinction(neighbour);
        if (opticalDepth >= 8.0f) break;
    }
    return exp(-min(opticalDepth, 12.0f));
}
float SmokePhase(float cosine, float anisotropy)
{
    float square = anisotropy * anisotropy;
    return (1.0f - square) / pow(max(1.0f + square - 2.0f * anisotropy * cosine, 0.10f), 1.5f);
}
float SmokeCloudShadow(float3 position)
{
    float strength = saturate(sceneCloudShadowParams.w);
    if (strength <= 0.0001f) return 1.0f;
    float2 uv = frac(position.xz * max(sceneCloudShadowParams.z, 0.000001f) + 0.5f);
    float4 weather = saturate(weatherFieldTexture.SampleLevel(weatherFieldSampler, uv, 0));
    float cloudMass = saturate(weather.x * (weatherResolveParams.x + weather.y * weatherResolveParams.y));
    float cloudShadow = saturate(cloudMass * (0.52f + weather.y * 0.34f + weather.z * 0.14f));
    return 1.0f - cloudShadow * strength * 0.62f;
}
)CSMOKE" + R"CSMOKE(
float SmokeHash21(float2 p)
{
    p = frac(p * float2(123.34f, 345.45f));
    p += dot(p, p + 34.345f);
    return frac(p.x * p.y);
}
float SmokeNoise2D(float2 p)
{
    float2 cell = floor(p), f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(SmokeHash21(cell), SmokeHash21(cell + float2(1, 0)), f.x),
        lerp(SmokeHash21(cell + float2(0, 1)), SmokeHash21(cell + float2(1, 1)), f.x), f.y);
}
float SmokeFbm2D(float2 p)
{
    return SmokeNoise2D(p) * 0.52f + SmokeNoise2D(p * 2.13f + 17.7f) * 0.31f +
        SmokeNoise2D(p * 4.07f - 31.1f) * 0.17f;
}
float SmokeFogShadow(float3 position)
{
    float time = fogNoiseParams.z;
    float scale = max(fogShadowParams.y, 0.001f);
    float2 wind = float2(time * (0.010f + scale * 0.80f), -time * (0.007f + scale * 0.42f));
    float2 slide = normalize(fogSunDirection.xz + float2(0.001f, 0.001f));
    float broad = SmokeFbm2D(position.xz * scale + wind + slide * position.y * scale * 0.55f);
    float streak = SmokeNoise2D(position.xz * scale * 2.65f + float2(-wind.y, wind.x) * 1.7f +
        slide * dot(position.xz, slide) * scale * 0.16f);
    float pattern = smoothstep(0.28f, 0.84f, broad * 0.68f + streak * 0.32f);
    float softening = saturate((position.y - fogPhysicalParams.z) / max(fogPhysicalParams.y, 0.1f));
    return lerp(1.0f, 0.36f + pattern * 0.64f, saturate(fogShadowParams.x) * (1.0f - softening * 0.35f));
}
float SmokeHeightFogDensity(float y)
{
    float falloff = max(fogPhysicalParams.y, 0.10f);
    float above = max(y - fogPhysicalParams.z, 0.0f);
    float pool = 1.0f + (1.0f - smoothstep(fogPhysicalParams.z, fogPhysicalParams.z + 1.8f, y)) * 0.55f;
    return exp(-above / falloff) * pool;
}
float3 SmokeApplyFog(float3 color, float viewDepth, float3 position)
{
    float fogDistance = max(viewDepth - fogParams.x, 0.0f) / max(fogParams.y - fogParams.x, 0.001f);
    float fogAmount = (1.0f - exp(-fogDistance * 2.2f)) * saturate(fogParams.z) * saturate(fogParams.w);
    if (fogAmount <= 0.0001f) return color;
    float3 camera = cameraPositionTime.xyz;
    float3 ray = SmokeSafeUnit(position - camera, float3(0, 0, 1));
    float heightDensity = SmokeHeightFogDensity((camera.y + position.y) * 0.5f) * 0.50f +
        SmokeHeightFogDensity(lerp(camera.y, position.y, 0.22f)) * 0.25f +
        SmokeHeightFogDensity(lerp(camera.y, position.y, 0.78f)) * 0.25f;
    float horizonBoost = saturate(1.0f - abs(ray.y) * 1.45f);
    float opticalDepth = max(fogPhysicalParams.x, 0.00001f) * viewDepth * heightDensity * (0.80f + horizonBoost * 0.34f);
    if (atmosphereCutMeta.x > 0.5f)
    {
        float3 start = lerp(camera, position, saturate(fogParams.x / max(viewDepth, 0.001f)));
        opticalDepth *= AtmosphereCutHeightSegmentDensity(start, position,
            float4(fogPhysicalParams.z, max(fogPhysicalParams.y, 0.1f), 1.8f, 0.55f));
    }
    float noise = SmokeFbm2D(position.xz * max(fogNoiseParams.x * 0.42f, 0.001f) +
        float2(fogNoiseParams.z * 0.006f, -fogNoiseParams.z * 0.004f));
    float horizonAir = saturate(1.0f - abs(ray.y) * 1.70f);
    float density = saturate((1.0f - exp(-opticalDepth * lerp(0.82f, 1.24f, noise))) *
        fogAmount * (0.90f + horizonAir * 0.22f));
    float3 sun = SmokeSafeUnit(fogSunDirection.xyz, float3(0, 1, 0));
    float facing = saturate(dot(ray, sun));
    float forward = SmokePhase(facing, fogPhysicalParams.w) * 0.38f + pow(facing, 18.0f) * 0.88f;
    float horizonScatter = saturate(1.0f - abs(ray.y) * 2.15f) * 0.26f;
    float shadow = SmokeFogShadow(position);
    float lift = saturate((position.y - fogPhysicalParams.z) / max(fogPhysicalParams.y, 0.1f));
    float3 ambient = saturate(fogAmbientColor.rgb) * max(fogAmbientColor.a, 0.0f);
    float3 base = saturate(fogColor.rgb) * (0.42f + horizonScatter + lift * 0.10f);
    float3 direct = saturate(fogSunColorIntensity.rgb) * saturate(fogSunColorIntensity.a) * (0.05f + forward) * shadow;
    float3 scatter = base * (0.38f + ambient * 1.55f) + direct;
    scatter = lerp(scatter, scatter * float3(0.72f, 0.82f, 0.96f),
        saturate(fogShadowParams.x * 0.85f) * (1.0f - shadow) * 0.55f);
    scatter = saturate(scatter * (0.82f + density * 0.34f));
    float aerial = saturate((viewDepth - fogParams.x) / max(fogParams.y * 0.62f, 1.0f)) * horizonAir;
    scatter = lerp(scatter, saturate(fogAmbientColor.rgb * (0.72f + fogAmbientColor.a) + fogColor.rgb * 0.34f), aerial * 0.32f);
    return color * (1.0f - density * 0.72f) + scatter * density;
}
float4 PSMain(VSOut input) : SV_TARGET0
{
    if (weatherResolveParams.z < -0.5f)
        clip((input.worldPosition.y - weatherResolveParams.w) * weatherResolveParams.z);
#ifdef CANNON_SMOKE_REFLECTION
    // Reflection keeps its existing single-plane density approximation and
    // the reflected DSV. It must never read a main-camera depth snapshot.
    float2 p = input.uv * 2.0f - 1.0f;
    float age = volumeFogParams.x, seed = volumeFogParams.y;
    float broad = SmokeFbm2D(p * 2.7f + seed + float2(0.0f, -age * 0.21f));
    float edge = 1.0f - smoothstep(0.54f, 1.0f, length(p) + (broad - 0.5f) * 0.32f);
    float alpha = saturate(input.color.a * edge * (0.45f + broad * 0.60f));
    clip(alpha - 0.003f);
    float3 color = input.color.rgb * (0.70f + broad * 0.60f) *
        (0.32f + fogAmbientColor.rgb * 0.80f + sceneLightColorIntensity.rgb * sceneLightColorIntensity.a * 0.18f);
    return float4(SmokeApplyFog(color, input.viewDepth, input.worldPosition), alpha);
#else
    SmokeLobe current = SmokeCurrentLobe(saturate(input.color.a));
    float3 eye = cameraPositionTime.xyz;
    float3 ray = SmokeSafeUnit(input.worldPosition - eye, float3(0, 0, 1));
    float supportRadius = max(current.majorRadius, current.minorRadius);
    bool curvedView = WorldCurvatureEnabled() &&
        (length(current.center.xz - curvatureEyeEnabled.xz) + supportRadius > 70.0f ||
         dot(current.center - curvatureEyeEnabled.xyz, curvatureForwardCoverage.xyz) + supportRadius > 120.0f);
    if (curvedView)
    {
        // Use the rasterized pixel's ray, not a straight physical ray to an
        // interpolated mesh vertex. All scene-depth comparisons stay in this
        // rendered space; density and illumination use its inverse below.
        uint width, height;
        explosionSolidDepth.GetDimensions(width, height);
        float2 ndc = input.position.xy / max(float2(width, height), 1.0f) * float2(2, -2) + float2(-1, 1);
        float3 viewRay = float3(ndc.x / projection[0][0], ndc.y / projection[1][1], 1);
        ray = SmokeSafeUnit(float3(view[0][0], view[1][0], view[2][0]) * viewRay.x +
            float3(view[0][1], view[1][1], view[2][1]) * viewRay.y +
            float3(view[0][2], view[1][2], view[2][2]), float3(0, 0, 1));
    }
    float enter, leave;
    bool intersects;
    if (curvedView) intersects = SmokeCurvedViewInterval(current, eye, ray, enter, leave);
    else intersects = SmokeRayInterval(current, eye, ray, enter, leave);
    if (!intersects) discard;
    enter = max(enter, 0.0f);
    // The copied depth includes the solid sea and opaque geometry. Sampled
    // volume is truncated and feathered before that surface; it never writes
    // a fake plane depth or interprets atmospheric sky as an occluding wall.
    float hardwareDepth = explosionSolidDepth.Load(int3(int2(input.position.xy), 0));
    float solidDepth = projection[3][2] / min(hardwareDepth - projection[2][2], -0.000001f);
    float rayViewZ = max(mul(float4(ray, 0), view).z, 0.0001f);
    bool solid = hardwareDepth < 1.0f;
    if (solid) leave = min(leave, solidDepth / rayViewZ);
    if (leave <= enter) discard;
    // A conservative curved support can be wider than the original ellipsoid.
    // Keep the near-field six-point rule. Far elongated lobes get extra samples
    // in proportion to their conservative span instead of spreading six thin.
    int sampleCount = curvedView ? clamp((int)ceil(6.0f * (leave - enter) /
        max(2.0f * min(current.majorRadius, current.minorRadius), 0.001f)), 12, 48) : 6;
    float stepLength = (leave - enter) / sampleCount;
    float extinction = SmokeExtinction(current);
    float opticalDepth = 0.0f, centroidWeight = 0.0f;
    float3 weightedPosition = float3(0, 0, 0);
    float3 previousPhysical = curvedView ? WorldCurvaturePhysicalPoint(eye + ray * enter) : eye + ray * enter;
    [loop] for (int sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        float distance = enter + (sampleIndex + 0.5f) * stepLength;
        float3 renderedSample = eye + ray * distance;
        float3 samplePosition = curvedView ? WorldCurvaturePhysicalPoint(renderedSample) : renderedSample;
        float3 nextPhysical = curvedView ?
            WorldCurvaturePhysicalPoint(eye + ray * (enter + (sampleIndex + 1.0f) * stepLength)) :
            eye + ray * (enter + (sampleIndex + 1.0f) * stepLength);
        float physicalStep = curvedView ? length(nextPhysical - previousPhysical) : stepLength;
        previousPhysical = nextPhysical;
        float density = SmokeDensity(current, samplePosition);
        if (solid) density *= saturate((solidDepth - distance * rayViewZ) / 0.18f);
        float sampleDepth = density * extinction * physicalStep;
        float weight = exp(-opticalDepth) * (1.0f - exp(-sampleDepth));
        weightedPosition += samplePosition * weight;
        centroidWeight += weight;
        opticalDepth += sampleDepth;
    }
    float alpha = 1.0f - exp(-opticalDepth);
    clip(alpha - 0.003f);
    float3 lightingPosition = weightedPosition / max(centroidWeight, 0.000001f);
    float3 toEye = SmokeSafeUnit(eye - lightingPosition, -ray);
    float3 sun = SmokeSafeUnit(sceneLightDirection.xyz, float3(0, 1, 0));
    float ownAmbientDepth = SmokeOwnOpticalDepth(current, lightingPosition, float3(0, 1, 0), 10000.0f);
    float ambientVisibility = exp(-ownAmbientDepth * 0.45f);
    float3 ambient = max(fogAmbientColor.rgb, float3(0.008f, 0.010f, 0.014f)) *
        max(fogAmbientColor.a, 0.12f) * (0.24f + ambientVisibility * 0.76f) * max(smokeLightingMeta.w, 0.0f);
    float geometryShadow = 1.0f;
    float shadowStrength = saturate(sceneLightingParams.y) * saturate(sceneLightingParams.w);
    if (shadowStrength > 0.0001f)
        geometryShadow = lerp(1.0f - shadowStrength, 1.0f,
            CsmVisibility(lightingPosition, sun, sun, sceneLightDirection.w, (CsmReceiver)0));
    float sunTransmission = SmokeLightTransmittance(current, lightingPosition, sun, 10000.0f);
    float sunPhase = SmokePhase(dot(-sun, toEye), 0.42f);
    float3 illumination = ambient + max(sceneLightColorIntensity.rgb, 0.0f) *
        max(sceneLightColorIntensity.a, 0.0f) * sunTransmission * geometryShadow *
        SmokeCloudShadow(lightingPosition) * (0.18f + sunPhase * 0.26f);
    int lightCount = clamp((int)(smokeLightingMeta.y + 0.5f), 0, 4);
    [loop] for (int index = 0; index < lightCount; ++index)
    {
        float3 toLight = smokeLightPositionRadius[index].xyz - lightingPosition;
        float distanceSquared = dot(toLight, toLight);
        float radius = max(smokeLightPositionRadius[index].w, 0.001f);
        if (distanceSquared >= radius * radius) continue;
        float distance = sqrt(max(distanceSquared, 0.000001f));
        float3 direction = toLight / distance;
        float reach = saturate(1.0f - distanceSquared / (radius * radius));
        float attenuation = reach * reach / (1.0f + distanceSquared * 0.65f);
        float transmission = SmokeLightTransmittance(current, lightingPosition, direction, distance);
        float phase = SmokePhase(dot(-direction, toEye), 0.26f);
        float4 radiance = smokeLightColorIntensity[index];
        illumination += max(radiance.rgb, 0.0f) * max(radiance.w, 0.0f) *
            attenuation * transmission * (0.24f + phase * 0.42f);
    }
    // The smoke's scattering albedo remains tied to the actual soot/entrained
    // material. Event light changes the transmitted radiance, never opacity.
    float3 albedo = max(input.color.rgb, float3(0.04f, 0.045f, 0.05f));
    float3 color = albedo * illumination;
    float viewDepth = max(mul(float4(WorldCurvatureRenderPoint(lightingPosition), 1), view).z, 0.0f);
    return float4(SmokeApplyFog(color, viewDepth, lightingPosition), saturate(alpha));
#endif
}
)CSMOKE";
