#pragma once

// Dedicated appearance bit: low six bits still select the spray atlas and
// mirror; bit six remains the existing bow/creature whitewater appearance.
// Only explosion producers author bit seven. This does not alter the sea,
// ordinary ship spray, deck water, swimmer particles, or weather materials.
namespace ExplosionWhitewater
{
inline constexpr float kAppearanceTag = 128.0f;
inline constexpr float kReleasedAeration = 1.52f;

// Insert after ImpactNoise in the soft-water pixel shader. All positions are
// material coordinates: there is no global-time scroll, per-frame random
// sparkle, atlas dependency, or silhouette clipping in this material.
inline constexpr const char* kShaderSource = R"EWHITE(
struct ExplosionWhitewaterMaterial
{
    float airFraction;
    float opticalThickness;
    float scatterWeight;
};

ExplosionWhitewaterMaterial EvaluateExplosionWhitewater(float3 localPosition,
    float3 metricScale, float variant, float authoredAeration, float opticalPath)
{
    // Bubble clusters have a world-metre scale while remaining attached to
    // their material mesh. Broad clear-water pockets survive inside the
    // white mixture; changing the air amount never cuts holes in geometry.
    float3 p = localPosition * max(metricScale, float3(.015f,.015f,.015f));
    float3 seed = float3(variant * 1.173f, variant * .719f, variant * 1.931f);
    float broad = ImpactNoise(p * 3.4f + seed);
    float folded = ImpactNoise(p * 8.1f + seed + float3(2.1f,5.7f,1.3f));
    float micro = ImpactNoise(p * 21.0f + seed + float3(7.2f,1.4f,4.6f));
    float clusters = smoothstep(.29f,.73f,broad * .69f + folded * .31f);
    float clearPockets = 1.0f - smoothstep(.28f,.57f,broad);
    float microBubbles = smoothstep(.49f,.80f,micro) * (.25f + clusters * .75f);
    // The producer raises authoredAeration as a real neck contracts. Its
    // detached tip inherits that amount instead of becoming clear at birth.
    float neckAir = saturate((authoredAeration - .82f) / .74f);
    ExplosionWhitewaterMaterial material;
    material.airFraction = saturate(.055f + clusters * .54f + microBubbles * .16f +
        neckAir * (.19f + folded * .10f) - clearPockets * .055f);
    // Bubble scattering adds almost-neutral extinction to the coloured
    // absorption of the existing liquid. A thin ligament remains wetter
    // and more translucent than a thick patch with the same air fraction.
    material.opticalThickness = material.airFraction * 9.5f * max(opticalPath,.001f);
    material.scatterWeight = 1.0f - exp(-material.opticalThickness);
    return material;
}

void ApplyExplosionWhitewaterLighting(ExplosionWhitewaterMaterial material,
    float3 n, float3 v, float3 l, float3 ambient, float3 directRadiance,
    inout float3 color, inout float opacity)
{
    float facing = saturate(dot(n,l));
    float forwardScatter = pow(saturate(dot(-l,v)),2.0f);
    float3 illumination = max(ambient * .70f + directRadiance *
        (.30f + facing * .70f + forwardScatter * .12f), float3(.018f,.023f,.030f));
    float3 wetWhite = float3(.84f,.91f,.90f) * illumination;
    color = lerp(color,wetWhite,material.scatterWeight);
    // The same optical depth drives attenuation and in-scatter, so a white
    // cluster cannot retain the clear core's implausibly transparent alpha.
    opacity = 1.0f - (1.0f - saturate(opacity)) * exp(-material.opticalThickness * .85f);
}
)EWHITE";
} // namespace ExplosionWhitewater
