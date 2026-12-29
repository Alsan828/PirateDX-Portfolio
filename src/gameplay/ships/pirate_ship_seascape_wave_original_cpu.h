#pragma once
#include "gameplay/environment/pirate_ocean_wave_tuning.h"
#include "gameplay/environment/pirate_ocean_query_math.h"
// Include at the ORIGINAL seascape math location, after Hash/Noise/Octave.
// Default wrappers preserve every original call. Current owned inputs use the
// same equations; no extra Weather/FFT query, clock sample, or default pose.
template<class Sources>
float LocalWeatherPressureOriginalCpu(const Sources& sources, const WeatherState& fallback)
{
    return sources.State().localEnvironment.initialized
        ? sources.State().localEnvironment.lighting.ambientSuppression
        : sources.WeatherOvercastPressure(fallback);
}

template<class Sources>
float ShipSeascapeWaveSetAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds, float effectiveWind, float directionality, float storm);
float ShipSeascapeWaveSetAt(float x, float z, float timeSeconds, float effectiveWind, float directionality, float storm);
struct ShipSeascapeDefaultSourcesOriginalCpu
{
    const GameState& State() const {return g_game;}
    float GameClockSeconds() const {return ::GameClockSeconds();}
    WeatherState WeatherStateAtTime(float time) const {return ::WeatherStateAtTime(time);}
    float WeatherOvercastPressure(const WeatherState& weather) const {return ::WeatherOvercastPressure(weather);}
    float SeaWaveIntensity(float time) const {return ::SeaWaveIntensity(time);}
    float LocalWeatherWind(const WeatherState& weather) const {return ::LocalWeatherWind(weather);}
    float LocalWeatherRain(const WeatherState& weather) const {return ::LocalWeatherRain(weather);}
    float LocalWeatherStorm(const WeatherState& weather) const {return ::LocalWeatherStorm(weather);}
    float LocalWeatherPressure(const WeatherState& weather) const {return ::LocalWeatherPressure(weather);}
    XMFLOAT2 OceanCarrierDirection() const {return ::OceanCarrierDirection();}
    float ShipSeascapeWaveSetAt(float x,float z,float time,float wind,float directionality,float storm) const
    {return ::ShipSeascapeWaveSetAt(x,z,time,wind,directionality,storm);}
};

template<class Sources>
float ShipSeascapeWaveSetAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds, float effectiveWind, float directionality, float storm)
{
    const XMFLOAT2 windDir = sources.OceanCarrierDirection();
    const XMFLOAT2 crossDir{windDir.y, -windDir.x};
    const float along = x * windDir.x + z * windDir.y;
    const float across = x * crossDir.x + z * crossDir.y;
    const float groupWarp =
        std::sin(across * 0.0085f + timeSeconds * 0.012f) * 1.35f +
        std::sin(across * 0.0190f - along * 0.0035f - timeSeconds * 0.019f + 2.10f) * 0.62f;
    const float groupPrimary = std::sin(along * 0.0105f - timeSeconds * 0.042f + groupWarp);
    const float groupSecondary = std::sin(along * 0.0062f + across * 0.0125f - timeSeconds * 0.020f + 1.70f - groupWarp * 0.46f);
    const float groupCross = std::sin(across * 0.0160f + along * 0.0038f + timeSeconds * 0.014f + 4.20f);
    const float primaryWeight = 0.40f + (0.60f - 0.40f) * directionality;
    const float secondaryWeight = 0.34f + (0.29f - 0.34f) * directionality;
    const float groupRaw = groupPrimary * primaryWeight + groupSecondary * secondaryWeight +
        groupCross * (1.0f - primaryWeight - secondaryWeight);
    const float broadGroup = SmoothStep01((groupRaw + 0.62f) / 1.24f);

    const float localPrimary = std::sin(along * 0.036f - timeSeconds * 0.148f);
    const float localCross = std::sin(along * 0.015f + across * 0.024f - timeSeconds * 0.048f + 1.30f);
    const float localBroken = std::sin(across * 0.057f + along * 0.010f + timeSeconds * 0.034f + 2.70f);
    const float localPrimaryWeight = 0.42f + (0.58f - 0.42f) * directionality;
    const float localCrossWeight = 0.34f + (0.30f - 0.34f) * directionality;
    const float localRaw = localPrimary * localPrimaryWeight + localCross * localCrossWeight +
        localBroken * (1.0f - localPrimaryWeight - localCrossWeight);
    const float localSet = SmoothStep01((localRaw + 0.54f) / 1.18f);
    float combined = Clamp01(broadGroup * 0.74f + localSet * 0.26f);
    combined = Clamp01(0.5f + (combined - 0.5f) * (0.82f + effectiveWind * 0.12f + storm * 0.18f));
    return Clamp01(combined * (0.72f + sources.SeaWaveIntensity(timeSeconds) * 0.18f + storm * 0.10f));
}

template<class Sources>
float ShipSeascapeWaveHeightAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    constexpr float seascapeHeight = 0.60f;
    constexpr float seascapeFrequency = 0.16f;
    constexpr float seascapeChoppy = 4.0f;
    constexpr float seascapeSpeed = 0.80f;
    const WeatherState weather = sources.WeatherStateAtTime(sources.GameClockSeconds());
    const float intensity = Clamp01(sources.SeaWaveIntensity(timeSeconds));
    // Match the GPU carrier: gusts may strengthen spray and surface accents,
    // but must never rewrite wave phase/direction. The previous max with the
    // gust-driven runtime strength produced a full-surface jelly pulse.
    const float effectiveWind = Clamp01(sources.LocalWeatherWind(weather));
    const float localRain = sources.LocalWeatherRain(weather);
    const float storm = Clamp01(sources.LocalWeatherStorm(weather) * 0.72f + sources.LocalWeatherPressure(weather) * 0.28f);
    const float directionality = Clamp01(0.24f + effectiveWind * 0.56f + storm * 0.24f - localRain * 0.06f);
    const XMFLOAT2 windDir = sources.OceanCarrierDirection();
    const XMFLOAT2 windCross{windDir.y, -windDir.x};
    const auto rotatedDirection = [&](float angle)
    {
        return Normalize2D(
            {windDir.x * std::cos(angle) + windCross.x * std::sin(angle),
             windDir.y * std::cos(angle) + windCross.y * std::sin(angle)},
            windDir);
    };
    const XMFLOAT2 secondaryDir = rotatedDirection(1.08f);
    const XMFLOAT2 crossingDir = rotatedDirection(-0.94f);
    const XMFLOAT2 secondaryCross{secondaryDir.y, -secondaryDir.x};
    const XMFLOAT2 crossingCross{crossingDir.y, -crossingDir.x};
    XMFLOAT2 primaryUv{x * windDir.x * 0.75f + z * windDir.y * 0.75f, x * windCross.x + z * windCross.y};
    XMFLOAT2 secondaryUv{x * secondaryDir.x * 0.78f + z * secondaryDir.y * 0.78f, x * secondaryCross.x + z * secondaryCross.y};
    XMFLOAT2 crossingUv{x * crossingDir.x * 0.72f + z * crossingDir.y * 0.72f, x * crossingCross.x + z * crossingCross.y};

    float frequency = seascapeFrequency;
    float amplitude = seascapeHeight;
    float choppy = seascapeChoppy;
    const float travel = 1.0f + timeSeconds * seascapeSpeed;
    float height = 0.0f;
    float normalizer = 0.0f;
    for (int i = 0; i < 2; ++i)
    {
        const float octaveId = static_cast<float>(i);
        const float primaryAngle = 0.48f + octaveId * 0.67f;
        const float opposingAngle = 2.72f - octaveId * 0.43f;
        const float crossAngle = -1.24f + octaveId * 0.79f;
        const float octaveTravel = travel * frequency;
        const auto octaveRidge = [i, choppy, octaveTravel](float x, float z, float longFrequencyScale)
        {
            if (i == 0)
                return OceanQuery::Math::SeascapeLongSwellRidge(
                    OceanQuery::float2{x, z} * longFrequencyScale, octaveTravel * longFrequencyScale, 0.0f, OceanWaveTuning::settings.roundSeascapeTips);
            return OceanQuery::Math::SeascapeOctaveShifted({x,z}, choppy, {0.f,0.f}, octaveTravel, OceanWaveTuning::settings.roundSeascapeTips);
        };
        const float primaryRidge = octaveRidge(
            primaryUv.x * frequency + std::cos(primaryAngle) * octaveTravel * (1.0f + octaveId * 0.035f),
            primaryUv.y * frequency + std::sin(primaryAngle) * octaveTravel * (1.0f + octaveId * 0.035f),
            1.0f);
        const float opposingRidge = octaveRidge(
            secondaryUv.x * frequency + std::cos(opposingAngle) * octaveTravel * (0.77f + octaveId * 0.021f) + 5.17f + octaveId * 1.73f,
            secondaryUv.y * frequency + std::sin(opposingAngle) * octaveTravel * (0.77f + octaveId * 0.021f) - 3.31f + octaveId * 2.19f,
            0.74f);
        const float crossRidge = octaveRidge(
            crossingUv.x * frequency + std::cos(crossAngle) * octaveTravel * (0.58f + octaveId * 0.047f) - 7.23f + octaveId * 2.41f,
            crossingUv.y * frequency + std::sin(crossAngle) * octaveTravel * (0.58f + octaveId * 0.047f) + 4.61f - octaveId * 1.37f,
            1.27f);
        const auto secondaryWeights = OceanQuery::Math::SeascapeSecondaryWeights(i, directionality);
        const float opposingWeight = secondaryWeights.x;
        const float crossWeight = secondaryWeights.y;
        const float primaryWeight = 2.0f - opposingWeight - crossWeight;
        float ridge = primaryRidge * primaryWeight + opposingRidge * opposingWeight + crossRidge * crossWeight;
        const float primaryLip = SmoothStep01((primaryRidge - 0.56f) / 0.37f);
        const float secondaryLip = SmoothStep01((opposingRidge - 0.56f) / 0.37f);
        const float crossingLip = SmoothStep01((crossRidge - 0.56f) / 0.37f);
        const float strongestLip = std::max(primaryRidge, std::max(opposingRidge, crossRidge));
        const float isolatedLip = std::max(strongestLip - ridge * 0.50f, 0.0f) *
            std::max(primaryLip, std::max(secondaryLip, crossingLip));
        const float constructiveLip = primaryLip * secondaryLip + primaryLip * crossingLip + secondaryLip * crossingLip;
        ridge += isolatedLip * (0.10f + (0.055f - 0.10f) * directionality) + constructiveLip * 0.032f;
        if (i != 0 || OceanWaveTuning::settings.seascapeLongSwell)
            height += (ridge - 1.05f) * amplitude;
        normalizer += amplitude;
        const auto rotateOctave = [](XMFLOAT2 uv)
        {
            return XMFLOAT2{uv.x * 1.6f + uv.y * 1.2f, uv.x * -1.2f + uv.y * 1.6f};
        };
        primaryUv = rotateOctave(primaryUv);
        secondaryUv = rotateOctave(secondaryUv);
        crossingUv = rotateOctave(crossingUv);
        frequency *= 1.9f;
        amplitude *= 0.24f;
        choppy += (1.0f - choppy) * 0.20f;
    }

    height *= (0.82f + sources.ShipSeascapeWaveSetAt(x, z, timeSeconds, effectiveWind, directionality, storm) * 0.36f) /
        std::max(normalizer, 0.001f) * (seascapeHeight * 0.575f) *
        (0.58f + intensity * 0.72f + storm * 0.28f);
    const float crestRise = SmoothStep01((height - 0.010f) / 0.102f);
    const float crestTip = SmoothStep01((height - 0.052f) / 0.086f);
    const float broadTrough = 1.0f - SmoothStep01((height + 0.105f) / 0.085f);
    float shapedHeight = height - crestRise * (1.0f - crestTip) * 0.012f + crestTip * crestTip * 0.050f - broadTrough * 0.007f;
    const float rainTestWeight = DebugRainTestPresetWeightForState(sources.State());
    if (rainTestWeight > 0.0f)
        shapedHeight *= (1.0f - rainTestWeight) + 0.20f * rainTestWeight;
    return shapedHeight;
}

inline float LocalWeatherPressureDefaultCpu(const WeatherState& fallback)
{return LocalWeatherPressureOriginalCpu(ShipSeascapeDefaultSourcesOriginalCpu{},fallback);}
