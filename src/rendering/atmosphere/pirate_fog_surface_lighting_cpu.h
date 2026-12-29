#pragma once

// Surface-light approximation using resolved near-surface fog, including the
// manual fog control. Include after Clamp01 / SmoothStep01. These weights only
// change existing frame constants: no new shader work or fog/shadow samples.
struct FogSurfaceLightingWeightsCpu
{
    float directTransmission;
    float shadowContrast;
    float daylightFill;
};

inline FogSurfaceLightingWeightsCpu ResolveFogSurfaceLightingWeightsCpu(float fogDensity)
{
    // Leave clear air / thin haze unchanged. Dense fog removes directional
    // highlights, while existing atmospheric scattering supplies the fog color.
    const float diffuseWeight = SmoothStep01((Clamp01(fogDensity) - 0.18f) / 0.72f);
    const float directionalWeight = 1.0f - diffuseWeight;
    return {directionalWeight * directionalWeight, directionalWeight, diffuseWeight * 0.035f};
}
