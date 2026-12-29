#pragma once
#include <algorithm>
#include <cmath>
#include <limits>

// Includes the immutable generation used by the original ambient water sampler.
// Read it only after a real source Update for this synchronous sampling group.
// The four bilinear coefficients form a convex combination in real arithmetic.
// The additional binary32 rounding allowance is applied to the total below.
template<class GenerationPtr>
inline double AmbientFftAbsCeilingCpu(const GenerationPtr& generation)
{
    if (!generation) return std::numeric_limits<double>::infinity();
    double largest = 0.0;
    for (const auto& cell : generation->cells) {
        const double value = std::abs(static_cast<double>(cell.height));
        if (!std::isfinite(value)) return std::numeric_limits<double>::infinity();
        largest = std::max(largest, value);
    }
    return largest;
}

// SeaWaveHeightAtOriginalCpu / OceanSpectrumSampleAtOriginalCpu, in world units.
// Applies only to the legacy ambient sampler used by GlowWaterDepth. Do not use
// it for OceanQuery, which also has Seascape, authored wave and coastal inputs.
template<class Sources>
inline float AmbientSeaHeightCeilingCpu(const Sources& sources, float time, double fftAbsCeiling)
{
    constexpr float unknown = std::numeric_limits<float>::infinity();
    if (!std::isfinite(fftAbsCeiling) || fftAbsCeiling < 0.0) return unknown;
    const auto weather = sources.Weather(sources.Clock());
    const float intensity = sources.SeaWaveIntensity(time);
    const float wind = sources.LocalWeatherWind(weather);
    const float rain = sources.LocalWeatherRain(weather);
    const float storm = sources.LocalWeatherStorm(weather);
    const auto& snapshot = sources.State().stormOcean;
    const auto swell = snapshot.stormIntensity > 0.001f ? snapshot : sources.ResolveStormOceanParams(time);
    if (!std::isfinite(intensity) || !std::isfinite(wind) || !std::isfinite(rain) ||
        !std::isfinite(storm) || !std::isfinite(swell.stormIntensity) ||
        !std::isfinite(swell.swellAmplitude)) return unknown;

    // Match binary32 weather products before bounding the position-sensitive
    // factors. Range bounds continue to hold for signed parameter overrides.
    const double energy = std::abs(0.70f + intensity * 1.35f + storm * 0.38f);
    const double shortBoost = std::abs(0.72f + wind * 0.44f + rain * 0.22f);
    const double gainSpan = 0.22f + wind * 0.20f + storm * 0.10f;
    const double dirGain = std::max(0.74, std::abs(0.74 + gainSpan));
    double total = 0.0;
    for (const auto& band : kOceanSpectrum) {
        // WaveSet is clamped to [0,1]. Absolute sin is <=1.
        const double set = band.wavelength > 12.0f ? 1.24 : 1.08;
        const double scale = band.wavelength < 7.0f ? shortBoost : 1.0;
        total += std::abs(static_cast<double>(band.amplitude)) * energy * scale * set * dirGain;
    }
    const double gerstnerScale = std::abs(static_cast<double>(sources.OceanGerstnerAmplitudeScale(time)));
    for (int i=0; i<kOceanGerstnerWaveCount; ++i) {
        const auto wave = sources.ResolvedOceanGerstnerWave(i,time);
        total += std::abs(static_cast<double>(wave.amplitude)) * gerstnerScale * 1.30;
    }
    // Original storm shape is .82*sin(phase)+.18*sin(2*phase-.55).
    if (swell.stormIntensity > 0.001f && swell.swellAmplitude > 0.001f)
        total += static_cast<double>(swell.swellAmplitude) * 1.12;
    total += fftAbsCeiling * 1.18;
    // Rain-test scaling is in [.20,1]. Across 12 spectrum terms, 4 Gerstner
    // terms, storm, and three FFT lerps, 1e-4 exceeds the accumulated absolute
    // binary32 relative-roundoff bound (including cancellation in the lerps).
    // An out-of-envelope input disables elision, including overflowed products.
    if (!std::isfinite(total) || total > 1.0e8) return unknown;
    return static_cast<float>(total * 1.0001 + 0.01);
}
