#pragma once

// Exact device-free controls from PrepareWaterDraw. Resource eligibility,
// camera/world matrices, islands, quality and GPU pixel-occlusion stay with
// their original renderer owners; this product is not a water draw receipt.
namespace PirateRender
{
struct OriginalWaterObjectControlsCpu54
{
    float heightScale;
    bool includeLocalEffects;
    float halfSize;
    float shipLocalDisplacement;
};
inline OriginalWaterObjectControlsCpu54 BuildOriginalWaterObjectControlsCpu54(
    bool outerWater, bool includeLocalWaterEffects, float waterHalfSize,
    bool shipLocalDisplacementEnabled) noexcept
{
    const float waterHeightScale = outerWater ? 0.36f : 1.0f;
    return {waterHeightScale, includeLocalWaterEffects, waterHalfSize,
        (includeLocalWaterEffects && shipLocalDisplacementEnabled) ? 1.0f : 0.0f};
}
inline float OriginalWaterWakeWaveControlCpu54(
    bool includeLocalWaterEffects, bool debugWakeWaveEnabled,
    bool nearWakeActive) noexcept
{
    return (includeLocalWaterEffects && debugWakeWaveEnabled && nearWakeActive) ? 1.0f : 0.0f;
}
} // namespace PirateRender
