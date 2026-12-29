#pragma once
#include <memory>
#include "pirate_ocean_query_math.h"
#include <stdexcept>
#include <utility>
template<class Sources>
float SeaWaveIntensityOriginalCpu(const Sources& sources, float timeSeconds);
template<class Sources>
float LocalWeatherWindOriginalCpu(const Sources& sources, const WeatherState& fallback);
template<class Sources>
float LocalWeatherRainOriginalCpu(const Sources& sources, const WeatherState& fallback);
template<class Sources>
float LocalWeatherStormOriginalCpu(const Sources& sources, const WeatherState& fallback);
template<class Sources>
float LocalWeatherFogOriginalCpu(const Sources& sources, const WeatherState& fallback);
template<class Sources>
float OceanCarrierAngleOriginalCpu(const Sources& sources);
template<class Sources>
XMFLOAT2 OceanCarrierDirectionOriginalCpu(const Sources& sources);
template<class Sources>
float OceanDirectionalityOriginalCpu(const Sources& sources, const WeatherState& weather);
template<class Sources>
XMFLOAT2 ResolveOceanWaveDirectionOriginalCpu(const Sources& sources, float baseDirX, float baseDirZ, float wavelength, int index, const WeatherState& weather, float gameClockSeconds, float& directionalGain);
template<class Sources>
StormOceanParams ResolveStormOceanParamsOriginalCpu(const Sources& sources, float timeSeconds);
template<class Sources>
OceanSample StormSwellSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds);
template<class Sources>
float OceanWaveSetAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds);
template<class Sources>
OceanGerstnerWave ResolvedOceanGerstnerWaveOriginalCpu(const Sources& sources, int index, float timeSeconds);
template<class Sources>
float OceanGerstnerAmplitudeScaleOriginalCpu(const Sources& sources, float timeSeconds);
template<class Sources>
OceanSample OceanGerstnerSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds);
template<class Sources>
OceanSample OceanSpectrumSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds);
template<class Sources>
float SeaWaveHeightAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds);
struct CaptainWaterDefaultSourcesCpu
{
    const GameState& State() const {return g_game;}
    float Clock() const {return GameClockSeconds();}
    WeatherState Weather(float time) const {return WeatherStateAtTime(time);}
    FftOceanCell Fft(float x,float z,float time) const {return FftOceanSampleAt(x,z,time);}
    OceanSample OceanSpectrumSampleAt(float x,float z,float time) const {return OceanSpectrumSampleAtOriginalCpu(*this,x,z,time);}
    float SeaWaveIntensity(float timeSeconds) const {return SeaWaveIntensityOriginalCpu(*this, timeSeconds);}
    float LocalWeatherWind(const WeatherState& fallback) const {return LocalWeatherWindOriginalCpu(*this, fallback);}
    float LocalWeatherRain(const WeatherState& fallback) const {return LocalWeatherRainOriginalCpu(*this, fallback);}
    float LocalWeatherStorm(const WeatherState& fallback) const {return LocalWeatherStormOriginalCpu(*this, fallback);}
    float LocalWeatherFog(const WeatherState& fallback) const {return LocalWeatherFogOriginalCpu(*this, fallback);}
    float OceanCarrierAngle() const {return OceanCarrierAngleOriginalCpu(*this);}
    XMFLOAT2 OceanCarrierDirection() const {return OceanCarrierDirectionOriginalCpu(*this);}
    float OceanDirectionality(const WeatherState& weather) const {return OceanDirectionalityOriginalCpu(*this, weather);}
    XMFLOAT2 ResolveOceanWaveDirection(float baseDirX, float baseDirZ, float wavelength, int index, const WeatherState& weather, float gameClockSeconds, float& directionalGain) const {return ResolveOceanWaveDirectionOriginalCpu(*this, baseDirX, baseDirZ, wavelength, index, weather, gameClockSeconds, directionalGain);}
    StormOceanParams ResolveStormOceanParams(float timeSeconds) const {return ResolveStormOceanParamsOriginalCpu(*this, timeSeconds);}
    OceanSample StormSwellSampleAt(float x, float z, float timeSeconds) const {return StormSwellSampleAtOriginalCpu(*this, x, z, timeSeconds);}
    float OceanWaveSetAt(float x, float z, float timeSeconds) const {return OceanWaveSetAtOriginalCpu(*this, x, z, timeSeconds);}
    OceanGerstnerWave ResolvedOceanGerstnerWave(int index, float timeSeconds) const {return ResolvedOceanGerstnerWaveOriginalCpu(*this, index, timeSeconds);}
    float OceanGerstnerAmplitudeScale(float timeSeconds) const {return OceanGerstnerAmplitudeScaleOriginalCpu(*this, timeSeconds);}
    OceanSample OceanGerstnerSampleAt(float x, float z, float timeSeconds) const {return OceanGerstnerSampleAtOriginalCpu(*this, x, z, timeSeconds);}
};

template<class Sources>
float SeaWaveIntensityOriginalCpu(const Sources& sources, float timeSeconds)
{
    (void)timeSeconds;
    if (sources.State().localEnvironment.initialized)
    {
        return Clamp01(sources.State().localEnvironment.seaEnergy);
    }
    const WeatherState weather = sources.Weather(sources.Clock());
    const float ordinaryEnergy = Clamp01(0.22f + weather.wind * 0.42f + weather.rain * 0.18f + weather.storm * 0.35f);
    const float rainTestWeight = DebugRainTestPresetWeightForState(sources.State());
    return rainTestWeight > 0.0f
        ? ordinaryEnergy * (1.0f - rainTestWeight) + 0.05f * rainTestWeight
        : ordinaryEnergy;
}

template<class Sources>
float LocalWeatherWindOriginalCpu(const Sources& sources, const WeatherState& fallback)
{
    if (sources.State().debugWindSimulationPaused && sources.State().debugWindFrozenSurfaceWindValid)
    {
        const float frozenWind = sources.State().debugWindFrozenSurfaceWind;
        const float rainTestWeight = DebugRainTestPresetWeightForState(sources.State());
        return rainTestWeight > 0.0f
            ? frozenWind * (1.0f - rainTestWeight) + 0.05f * rainTestWeight
            : frozenWind;
    }
    return sources.State().localEnvironment.initialized
        ? sources.State().localEnvironment.surfaceWind
        : fallback.wind;
}

template<class Sources>
float LocalWeatherRainOriginalCpu(const Sources& sources, const WeatherState& fallback)
{
    return sources.State().localEnvironment.initialized
        ? sources.State().localEnvironment.rain.precipitation
        : fallback.rain;
}

template<class Sources>
float LocalWeatherStormOriginalCpu(const Sources& sources, const WeatherState& fallback)
{
    return sources.State().localEnvironment.initialized
        ? Clamp01(sources.State().localEnvironment.field.convection * sources.State().localEnvironment.field.instability)
        : fallback.storm;
}

template<class Sources>
float LocalWeatherFogOriginalCpu(const Sources& sources, const WeatherState& fallback)
{
    return sources.State().localEnvironment.initialized
        ? sources.State().localEnvironment.fog.nearSurfaceDensity
        : fallback.fog;
}

template<class Sources>
float OceanCarrierAngleOriginalCpu(const Sources& sources)
{
    // Wave phase must live in a fixed spatial frame. Rotating an absolute
    // world-space wave field with the live weather wind makes its apparent
    // linear velocity grow with distance from the origin. Keep a deterministic
    // per-world carrier direction and let weather change energy, not phase.
    uint32_t hash = sources.State().worldSeed ^ 0x9E3779B9u;
    hash ^= hash >> 16;
    hash *= 0x7FEB352Du;
    hash ^= hash >> 15;
    const float seed01 = static_cast<float>(hash & 0xffffu) / 65535.0f;
    return 0.72f + (seed01 - 0.5f) * 0.44f;
}

template<class Sources>
XMFLOAT2 OceanCarrierDirectionOriginalCpu(const Sources& sources)
{
    const float angle = sources.OceanCarrierAngle();
    return {std::sin(angle), std::cos(angle)};
}

template<class Sources>
float OceanDirectionalityOriginalCpu(const Sources& sources, const WeatherState& weather)
{
    return Clamp01(0.24f + sources.LocalWeatherWind(weather) * 0.56f +
        sources.LocalWeatherStorm(weather) * 0.24f - sources.LocalWeatherRain(weather) * 0.06f);
}

template<class Sources>
XMFLOAT2 ResolveOceanWaveDirectionOriginalCpu(const Sources& sources, float baseDirX, float baseDirZ, float wavelength, int index, const WeatherState& weather, float gameClockSeconds, float& directionalGain)
{
    (void)gameClockSeconds;
    const float baseLength = std::max(0.001f, std::sqrt(baseDirX * baseDirX + baseDirZ * baseDirZ));
    const float baseAngle = std::atan2(baseDirX / baseLength, baseDirZ / baseLength);
    const float carrierAngle = sources.OceanCarrierAngle();
    constexpr float carrierDirectionality = 0.56f;
    const float longWave = Clamp01((wavelength - 6.0f) / 30.0f);
    const float spread = (0.72f - carrierDirectionality * 0.48f) * (0.92f - longWave * 0.28f);
    const float lane = (static_cast<float>(index) - 5.5f) / 5.5f;
    const float brokenOffset = std::sin(static_cast<float>(index) * 2.17f) * spread * 0.20f;
    const float crossChop = wavelength < 7.0f
        ? ((index & 1) ? 0.34f : -0.34f) * (1.0f - carrierDirectionality)
        : 0.0f;
    const float targetAngle = carrierAngle + lane * spread + brokenOffset + crossChop;
    const float follow = 0.46f + longWave * 0.14f;
    // Long swell arrives obliquely. Short waves fan around the carrier,
    // with fixed phase axes even when the strength of the weather changes.
    float swellAzimuth = index==0 ? -0.66f : (index==1 ? -0.92f : (index==2 ? -0.51f : -1.06f));
    float windAzimuth = 0.31f * lane + 0.49f * std::sin(static_cast<float>(index) * 2.37f) + crossChop;
    float resolvedAngle = carrierAngle + (index<4 ? swellAzimuth : windAzimuth) + brokenOffset;
    const float alignment = std::cos(WrapAngle(resolvedAngle - carrierAngle));
    directionalGain = 0.74f + Clamp01(alignment * 0.5f + 0.5f) *
        (0.22f + sources.LocalWeatherWind(weather) * 0.20f + sources.LocalWeatherStorm(weather) * 0.10f);
    return {std::sin(resolvedAngle), std::cos(resolvedAngle)};
}

template<class Sources>
StormOceanParams ResolveStormOceanParamsOriginalCpu(const Sources& sources, float timeSeconds)
{
    (void)timeSeconds;
    const WeatherState weather = sources.Weather(sources.Clock());
    const float localWind = sources.LocalWeatherWind(weather);
    const float localRain = sources.LocalWeatherRain(weather);
    const float localStorm = sources.LocalWeatherStorm(weather);
    const float localFog = sources.LocalWeatherFog(weather);
    const float stormIntensity = Clamp01(localStorm * 0.92f + localRain * 0.18f + localWind * 0.08f);
    const float rainTestWeight = DebugRainTestPresetWeightForState(sources.State());
    const float storm01 = SmoothStep01((stormIntensity - 0.18f) / 0.62f) * (1.0f - rainTestWeight);
    StormOceanParams params;
    params.stormIntensity = storm01;
    // Build the larger sea in the shared parameter source. Both the hull
    // probes and the rendered surface consume this same packet. Rain alone
    // and low-wind seas keep the original amplitude envelope.
    const float highWind = SmoothStep01((localWind - 0.54f) / 0.36f);
    const float developed = highWind * SmoothStep01((localStorm - 0.38f) / 0.54f);
    const float carrier = storm01 * (0.72f + localWind * 0.42f + localStorm * 0.52f);
    params.swellAmplitude = carrier * (1.f + 0.86f * developed);
    // Wavelength and phase speed must remain stable while a wave is alive.
    // Driving them directly from changing weather makes `time * speed * k`
    // jump, which deforms the entire swell in place like jelly. Weather still
    // controls amplitude and steepness, while the carrier phase stays coherent.
    params.swellWavelength = 82.0f;
    // Use the same world-space gravity as the resolved surface and spray.
    params.swellSpeed = std::sqrt(4.53319119f * params.swellWavelength / 6.28318530718f);
    params.swellSteepness = 0.58f + storm01 * 0.34f;
    params.foamBoost = 0.0f;
    params.microNormalBoost = storm01 * (0.30f + localRain * 0.22f);
    params.fogBoost = storm01 * (0.20f + localFog * 0.36f);
    return params;
}

template<class Sources>
OceanSample StormSwellSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    const StormOceanParams params = sources.State().stormOcean.stormIntensity > 0.001f
        ? sources.State().stormOcean
        : sources.ResolveStormOceanParams(timeSeconds);
    OceanSample sample;
    if (params.stormIntensity <= 0.001f || params.swellAmplitude <= 0.001f)
    {
        return sample;
    }

    const XMFLOAT2 wind = sources.OceanCarrierDirection();
    const float dirLength = std::max(0.001f, std::sqrt(wind.x * wind.x + wind.y * wind.y));
    const float dirX = wind.x / dirLength;
    const float dirZ = wind.y / dirLength;
    const float wavelength = std::max(12.0f, params.swellWavelength);
    const float k = XM_2PI / wavelength;
    const float along = x * dirX + z * dirZ;
    const float across = -x * dirZ + z * dirX;
    const auto packet = OceanQuery::Math::StormSwellPacket(along*k, across*k, timeSeconds*params.swellSpeed*k, 0.f);
    const float set = 0.82f + sources.OceanWaveSetAt(x, z, timeSeconds) * 0.30f;
    const float amplitude = params.swellAmplitude * set;
    const float slopeScale = amplitude * k * params.swellSteepness;
    sample.height = packet.x * amplitude;
    sample.slopeX = (dirX*packet.y - dirZ*packet.z)*slopeScale;
    sample.slopeZ = (dirZ*packet.y + dirX*packet.z)*slopeScale;
    sample.crest = packet.w * params.stormIntensity * SmoothStep01((slopeScale-0.025f)/0.08f);
    return sample;
}

template<class Sources>
float OceanWaveSetAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    const WeatherState weather = sources.Weather(sources.Clock());
    const XMFLOAT2 wind = sources.OceanCarrierDirection();
    const float windX = wind.x;
    const float windZ = wind.y;
    const float crossX = windZ;
    const float crossZ = -windX;
    const float along = x * windX + z * windZ;
    const float across = x * crossX + z * crossZ;
    const float directionality = sources.OceanDirectionality(weather);
    const float primary = std::sin(along * 0.040f - timeSeconds * 0.167f);
    const float secondary = std::sin(along * 0.017f + across * 0.027f - timeSeconds * 0.052f + 1.70f);
    const float broken = std::sin(across * 0.063f + along * 0.011f + timeSeconds * 0.037f + 2.30f);
    const float raw = primary * (0.56f + directionality * 0.10f) + secondary * (0.32f - directionality * 0.06f) + broken * (0.12f - directionality * 0.04f);
    const float shaped = SmoothStep01((raw + 0.42f) / 1.28f);
    const float seaScale = 0.48f + sources.SeaWaveIntensity(timeSeconds) * 0.34f + sources.LocalWeatherStorm(weather) * 0.18f;
    return Clamp01(shaped * seaScale);
}

template<class Sources>
OceanGerstnerWave ResolvedOceanGerstnerWaveOriginalCpu(const Sources& sources, int index, float timeSeconds)
{
    const WeatherState weather = sources.Weather(sources.Clock());
    const float intensity = sources.SeaWaveIntensity(timeSeconds);
    const float localStorm = sources.LocalWeatherStorm(weather);
    OceanGerstnerWave wave = kOceanGerstnerWaves[static_cast<size_t>(std::clamp(index, 0, kOceanGerstnerWaveCount - 1))];
    const float heading = sources.OceanCarrierAngle();
    const float offset = index==0 ? -0.94f : (index==1 ? -0.59f : (index==2 ? -0.335f : 0.12f));
    const float resolvedAngle = heading + offset;
    wave.dirX = std::sin(resolvedAngle);
    wave.dirZ = std::cos(resolvedAngle);
    // Keep wavelength and phase speed invariant. Changing either every frame
    // multiplies against accumulated time and causes visible phase snapping.
    wave.speed = 1.f; // use metric deep-water dispersion in the canonical ocean
    wave.amplitude *= 0.88f + intensity * 0.42f + localStorm * 0.38f;
    // Give ordinary seas more long-period heave and hand over to the storm swell smoothly.
    if (wave.wavelength == 31.0f || wave.wavelength == 23.2f)
    {
        const float ordinarySea = 1.0f - SmoothStep01((localStorm - 0.20f) / 0.50f);
        const float extraAmplitude = wave.wavelength == 31.0f ? 0.25f : 0.12f;
        wave.amplitude *= 1.0f + extraAmplitude * ordinarySea;
    }

    wave.steepness = std::min(0.88f, wave.steepness * (0.92f + intensity * 0.18f + localStorm * 0.16f));
    return wave;
}

template<class Sources>
float OceanGerstnerAmplitudeScaleOriginalCpu(const Sources& sources, float timeSeconds)
{
    const WeatherState weather = sources.Weather(sources.Clock());
    const float intensity = sources.SeaWaveIntensity(timeSeconds);
    return 0.58f + intensity * 1.22f + sources.LocalWeatherStorm(weather) * 0.42f;
}

template<class Sources>
OceanSample OceanGerstnerSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    OceanSample sample;
    const float amplitudeScale = sources.OceanGerstnerAmplitudeScale(timeSeconds);
    const float waveSet = sources.OceanWaveSetAt(x, z, timeSeconds);
    const float setAmplitude = 0.84f + waveSet * 0.46f;
    const float setSteepness = 0.92f + waveSet * 0.28f;
    float crestEnergy = 0.0f;
    for (int i = 0; i < kOceanGerstnerWaveCount; ++i)
    {
        const OceanGerstnerWave wave = sources.ResolvedOceanGerstnerWave(i, timeSeconds);
        const float dirLength = std::max(0.001f, std::sqrt(wave.dirX * wave.dirX + wave.dirZ * wave.dirZ));
        const float dirX = wave.dirX / dirLength;
        const float dirZ = wave.dirZ / dirLength;
        const float wavelength = std::max(0.10f, wave.wavelength);
        const float k = XM_2PI / wavelength;
        const float amplitude = wave.amplitude * amplitudeScale * setAmplitude;
        const float steepness = std::min(0.92f, wave.steepness * setSteepness);
        const float phase = (x * dirX + z * dirZ) * k +
            timeSeconds * std::sqrt(4.53319119f * k) * wave.speed +
            wave.phase;
        const float s = std::sin(phase);
        const float c = std::cos(phase);
        sample.height += s * amplitude;
        sample.slopeX += c * amplitude * k * dirX * steepness;
        sample.slopeZ += c * amplitude * k * dirZ * steepness;
        crestEnergy += std::pow(Clamp01((s - 0.52f) / 0.48f), 2.0f) * amplitude * k * steepness;
    }
    sample.crest = Clamp01(crestEnergy * (4.8f + waveSet * 1.7f));
    return sample;
}

template<class Sources>
OceanSample OceanSpectrumSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    const float intensity = sources.SeaWaveIntensity(timeSeconds);
    const float gameClock = sources.Clock();
    const WeatherState weather = sources.Weather(gameClock);
    const float localWind = sources.LocalWeatherWind(weather);
    const float localRain = sources.LocalWeatherRain(weather);
    const float localStorm = sources.LocalWeatherStorm(weather);
    const float windEnergy = 0.70f + intensity * 1.35f + localStorm * 0.38f;
    const float shortWaveBoost = 0.72f + localWind * 0.44f + localRain * 0.22f;
    const float waveSet = sources.OceanWaveSetAt(x, z, timeSeconds);
    const float longWaveSet = 0.82f + waveSet * 0.42f;
    const float shortWaveSet = 0.96f + waveSet * 0.12f;
    OceanSample sample;
    float crestEnergy = 0.0f;

    for (size_t i = 0; i < kOceanSpectrum.size(); ++i)
    {
        const OceanWaveComponent& wave = kOceanSpectrum[i];
        const float wavelength = std::max(wave.wavelength, 0.10f);
        float directionalGain = 1.0f;
        const XMFLOAT2 resolvedDir = sources.ResolveOceanWaveDirection(
            wave.dirX,
            wave.dirZ,
            wavelength,
            static_cast<int>(i),
            weather,
            gameClock,
            directionalGain);
        const float k = XM_2PI / wavelength;
        const float gravityPhaseSpeed = std::sqrt(4.53319119f * k);
        const float shortWave = wavelength < 7.0f ? shortWaveBoost : 1.0f;
        const float setGain = wavelength > 12.0f ? longWaveSet : shortWaveSet;
        const float amplitude = wave.amplitude * windEnergy * shortWave * setGain * directionalGain;
        const float phase = (x * resolvedDir.x + z * resolvedDir.y) * k +
            timeSeconds * gravityPhaseSpeed +
            wave.phase;
        const float spread=(i<4 ? .215f : .452f)*((i&1)?1.f:-1.f);
        const float bx=resolvedDir.x*std::cos(spread)+resolvedDir.y*std::sin(spread);
        const float bz=resolvedDir.y*std::cos(spread)-resolvedDir.x*std::sin(spread);
        const float kb=k*((i&1)?1.159f:.877f);
        const float other=(x*bx+z*bz)*kb+timeSeconds*std::sqrt(4.53319119f*kb)+wave.phase+2.399963f*(i+1);
        const float s=.8f*std::sin(phase)+.6f*std::sin(other);
        const float c=.8f*std::cos(phase)*k;
        const float cb=.6f*std::cos(other)*kb;
        sample.height+=s*amplitude;
        sample.slopeX+=(c*resolvedDir.x+cb*bx)*amplitude*wave.steepness;
        sample.slopeZ+=(c*resolvedDir.y+cb*bz)*amplitude*wave.steepness;
        crestEnergy += std::pow(Clamp01((s - 0.42f) / 0.58f), 2.0f) * amplitude * k * wave.steepness;
    }

    const OceanSample gerstner = sources.OceanGerstnerSampleAt(x, z, timeSeconds);
    sample.height += gerstner.height;
    sample.slopeX += gerstner.slopeX;
    sample.slopeZ += gerstner.slopeZ;

    const float slope = std::sqrt(sample.slopeX * sample.slopeX + sample.slopeZ * sample.slopeZ);
    sample.crest = std::max(
        gerstner.crest,
        Clamp01(crestEnergy * (8.8f + intensity * 5.0f) + slope * (1.25f + intensity * 0.75f) + sample.height * 0.42f - 0.18f));
    const FftOceanCell fft = sources.Fft(x, z, timeSeconds);
    const float fftSetGain = 0.86f + waveSet * 0.32f;
    sample.height += fft.height * fftSetGain;
    sample.slopeX += fft.slopeX * fftSetGain;
    sample.slopeZ += fft.slopeZ * fftSetGain;
    const OceanSample storm = sources.StormSwellSampleAt(x, z, timeSeconds);
    sample.height += storm.height;
    sample.slopeX += storm.slopeX;
    sample.slopeZ += storm.slopeZ;
    const float combinedSlope = std::sqrt(sample.slopeX * sample.slopeX + sample.slopeZ * sample.slopeZ);
    sample.crest = Clamp01(std::max(sample.crest, storm.crest) + waveSet * 0.20f + combinedSlope * (0.82f + intensity * 0.46f) + std::max(0.0f, fft.height * fftSetGain) * 0.78f);
    // This is the complete legacy ambient-water fallback, not OceanQuery's
    // canonical WorldMap path. Scale once after its spectrum/Gerstner/FFT/storm
    // composition; individual wave sources remain unscaled for other callers.
    const float rainTestWeight = DebugRainTestPresetWeightForState(sources.State());
    if (rainTestWeight > 0.0f)
    {
        const float amplitudeScale = 1.0f + (0.20f - 1.0f) * rainTestWeight;
        sample.height *= amplitudeScale;
        sample.slopeX *= amplitudeScale;
        sample.slopeZ *= amplitudeScale;
        sample.crest *= amplitudeScale;
    }
    return sample;
}

template<class Sources>
float SeaWaveHeightAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    return sources.OceanSpectrumSampleAt(x, z, timeSeconds).height;
}
// Ambient water probes on the same posed creature use one simulation time.
// Snapshot only position-independent inputs. Each XZ still uses the original
// spectrum, Gerstner and storm kernels, including its own real FFT lookup.
template<class Sources>
class AmbientProbeWaveHeights : public Sources
{
    struct Band { XMFLOAT2 direction; float gain; };
    float time, clock;
    WeatherState weather;
    float intensity, wind, rain, storm, directionality, gerstnerScale;
    XMFLOAT2 carrier;
    StormOceanParams stormParams;
    std::array<Band,kOceanSpectrum.size()> spectrum;
    std::array<OceanGerstnerWave,kOceanGerstnerWaveCount> gerstner;
    float waveSet = 0;
public:
    explicit AmbientProbeWaveHeights(float atTime, const Sources& sources = {})
        : Sources(sources), time(atTime), clock(sources.Clock()), weather(sources.Weather(clock)),
          intensity(sources.SeaWaveIntensity(time)), wind(sources.LocalWeatherWind(weather)),
          rain(sources.LocalWeatherRain(weather)), storm(sources.LocalWeatherStorm(weather)),
          directionality(sources.OceanDirectionality(weather)), gerstnerScale(sources.OceanGerstnerAmplitudeScale(time)),
          carrier(sources.OceanCarrierDirection()),
          stormParams(sources.State().stormOcean.stormIntensity > 0.001f ?
              sources.State().stormOcean : sources.ResolveStormOceanParams(time))
    {
        for (std::size_t i=0; i<spectrum.size(); ++i) {
            const auto& band=kOceanSpectrum[i];
            spectrum[i].direction=sources.ResolveOceanWaveDirection(band.dirX,band.dirZ,
                std::max(band.wavelength,0.10f),static_cast<int>(i),weather,clock,spectrum[i].gain);
        }
        for (int i=0; i<kOceanGerstnerWaveCount; ++i)
            gerstner[i]=sources.ResolvedOceanGerstnerWave(i,time);
    }
    float HeightAt(float x,float z)
    {
        waveSet=OceanWaveSetAtOriginalCpu(*this,x,z,time);
        return OceanSpectrumSampleAtOriginalCpu(*this,x,z,time).height;
    }
    float Clock() const { return clock; }
    const WeatherState& Weather(float) const { return weather; }
    float SeaWaveIntensity(float) const { return intensity; }
    float LocalWeatherWind(const WeatherState&) const { return wind; }
    float LocalWeatherRain(const WeatherState&) const { return rain; }
    float LocalWeatherStorm(const WeatherState&) const { return storm; }
    float OceanDirectionality(const WeatherState&) const { return directionality; }
    XMFLOAT2 OceanCarrierDirection() const { return carrier; }
    float OceanWaveSetAt(float,float,float) const { return waveSet; }
    float OceanGerstnerAmplitudeScale(float) const { return gerstnerScale; }
    const StormOceanParams& ResolveStormOceanParams(float) const { return stormParams; }
    const OceanGerstnerWave& ResolvedOceanGerstnerWave(int i,float) const { return gerstner[i]; }
    XMFLOAT2 ResolveOceanWaveDirection(float,float,float,int i,const WeatherState&,float,float& gain) const
    {
        gain=spectrum[i].gain;
        return spectrum[i].direction;
    }
    OceanSample OceanGerstnerSampleAt(float x,float z,float t) const
    {
        return OceanGerstnerSampleAtOriginalCpu(*this,x,z,t);
    }
    OceanSample StormSwellSampleAt(float x,float z,float t) const
    {
        return StormSwellSampleAtOriginalCpu(*this,x,z,t);
    }
};

inline float SeaWaveIntensityDefaultCpu(float timeSeconds)
{return SeaWaveIntensityOriginalCpu(CaptainWaterDefaultSourcesCpu{}, timeSeconds);}
inline float LocalWeatherWindDefaultCpu(const WeatherState& fallback)
{return LocalWeatherWindOriginalCpu(CaptainWaterDefaultSourcesCpu{}, fallback);}
inline float LocalWeatherRainDefaultCpu(const WeatherState& fallback)
{return LocalWeatherRainOriginalCpu(CaptainWaterDefaultSourcesCpu{}, fallback);}
inline float LocalWeatherStormDefaultCpu(const WeatherState& fallback)
{return LocalWeatherStormOriginalCpu(CaptainWaterDefaultSourcesCpu{}, fallback);}
inline float LocalWeatherFogDefaultCpu(const WeatherState& fallback)
{return LocalWeatherFogOriginalCpu(CaptainWaterDefaultSourcesCpu{}, fallback);}
inline float OceanCarrierAngleDefaultCpu()
{return OceanCarrierAngleOriginalCpu(CaptainWaterDefaultSourcesCpu{});}
inline XMFLOAT2 OceanCarrierDirectionDefaultCpu()
{return OceanCarrierDirectionOriginalCpu(CaptainWaterDefaultSourcesCpu{});}
inline float OceanDirectionalityDefaultCpu(const WeatherState& weather)
{return OceanDirectionalityOriginalCpu(CaptainWaterDefaultSourcesCpu{}, weather);}
inline XMFLOAT2 ResolveOceanWaveDirectionDefaultCpu(float baseDirX, float baseDirZ, float wavelength, int index, const WeatherState& weather, float gameClockSeconds, float& directionalGain)
{return ResolveOceanWaveDirectionOriginalCpu(CaptainWaterDefaultSourcesCpu{}, baseDirX, baseDirZ, wavelength, index, weather, gameClockSeconds, directionalGain);}
inline StormOceanParams ResolveStormOceanParamsDefaultCpu(float timeSeconds)
{return ResolveStormOceanParamsOriginalCpu(CaptainWaterDefaultSourcesCpu{}, timeSeconds);}
inline OceanSample StormSwellSampleAtDefaultCpu(float x, float z, float timeSeconds)
{return StormSwellSampleAtOriginalCpu(CaptainWaterDefaultSourcesCpu{}, x, z, timeSeconds);}
inline float OceanWaveSetAtDefaultCpu(float x, float z, float timeSeconds)
{return OceanWaveSetAtOriginalCpu(CaptainWaterDefaultSourcesCpu{}, x, z, timeSeconds);}
inline OceanGerstnerWave ResolvedOceanGerstnerWaveDefaultCpu(int index, float timeSeconds)
{return ResolvedOceanGerstnerWaveOriginalCpu(CaptainWaterDefaultSourcesCpu{}, index, timeSeconds);}
inline float OceanGerstnerAmplitudeScaleDefaultCpu(float timeSeconds)
{return OceanGerstnerAmplitudeScaleOriginalCpu(CaptainWaterDefaultSourcesCpu{}, timeSeconds);}
inline OceanSample OceanGerstnerSampleAtDefaultCpu(float x, float z, float timeSeconds)
{return OceanGerstnerSampleAtOriginalCpu(CaptainWaterDefaultSourcesCpu{}, x, z, timeSeconds);}
inline OceanSample OceanSpectrumSampleAtDefaultCpu(float x, float z, float timeSeconds)
{return OceanSpectrumSampleAtOriginalCpu(CaptainWaterDefaultSourcesCpu{}, x, z, timeSeconds);}
inline float SeaWaveHeightAtDefaultCpu(float x, float z, float timeSeconds)
{return SeaWaveHeightAtOriginalCpu(CaptainWaterDefaultSourcesCpu{}, x, z, timeSeconds);}
