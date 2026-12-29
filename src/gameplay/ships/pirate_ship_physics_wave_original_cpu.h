#pragma once
// Shared complete physics equations, including the original explosion waves.
struct ShipPhysicsDefaultSourcesOriginalCpu
{
    float RainTestPresetWeight() const {return ::DebugRainTestPresetWeight();}
    float SeaWaveIntensity(float time) const {return ::SeaWaveIntensity(time);}
    float GameClockSeconds() const {return ::GameClockSeconds();}
    WeatherState WeatherStateAtTime(float time) const {return ::WeatherStateAtTime(time);}
    float LocalWeatherRain(const WeatherState& weather) const {return ::LocalWeatherRain(weather);}
    float LocalWeatherStorm(const WeatherState& weather) const {return ::LocalWeatherStorm(weather);}
    float OceanWaveSetAt(float x,float z,float time) const {return ::OceanWaveSetAt(x,z,time);}
    XMFLOAT2 ResolveOceanWaveDirection(float dx,float dz,float wavelength,int index,
        const WeatherState& weather,float clock,float& gain) const
    {return ::ResolveOceanWaveDirection(dx,dz,wavelength,index,weather,clock,gain);}
    OceanGerstnerWave ResolvedOceanGerstnerWave(int index,float time) const
    {return ::ResolvedOceanGerstnerWave(index,time);}
    OceanSample StormSwellSampleAt(float x,float z,float time) const {return ::StormSwellSampleAt(x,z,time);}
    XMFLOAT3 ExplosionOceanWaveSampleAt(float x,float z,float time) const {return ::ExplosionOceanWaveSampleAt(x,z,time);}
};
template<class Sources>
OceanSample ShipPhysicsWaveSampleAtOriginalCpu(const Sources& sources,float x,float z,float timeSeconds)
{
    const float intensity = sources.SeaWaveIntensity(timeSeconds);
    const float gameClock = sources.GameClockSeconds();
    const WeatherState weather = sources.WeatherStateAtTime(gameClock);
    const float localRain = sources.LocalWeatherRain(weather);
    const float localStorm = sources.LocalWeatherStorm(weather);
    const float stormLift = Clamp01(localStorm * 0.82f + localRain * 0.22f);
    const float windEnergy = 0.42f + intensity * 1.02f + localStorm * 0.58f;
    const float waveSet = sources.OceanWaveSetAt(x, z, timeSeconds);
    const float longWaveSet = 0.78f + waveSet * (0.28f + localStorm * 0.12f);
    OceanSample sample;
    float crestEnergy = 0.0f;

    for (size_t i = 0; i < kOceanSpectrum.size(); ++i)
    {
        const OceanWaveComponent& wave = kOceanSpectrum[i];
        const float wavelength = std::max(wave.wavelength, 0.10f);
        if (wavelength < 8.0f)
        {
            continue;
        }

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
        const float gravityPhaseSpeed = std::sqrt(9.81f * k);
        const float longWave = Clamp01((wavelength - 8.0f) / 23.0f);
        const float mediumWave = Clamp01((wavelength - 8.0f) / 5.0f) * (1.0f - longWave);
        const float amplitude = wave.amplitude * windEnergy * longWaveSet * directionalGain *
            (0.50f + longWave * 0.66f + stormLift * mediumWave * 0.18f);
        const float phase = (x * resolvedDir.x + z * resolvedDir.y) * k +
            timeSeconds * gravityPhaseSpeed * 0.78f +
            wave.phase;
        const float s = std::sin(phase);
        const float c = std::cos(phase);
        sample.height += s * amplitude;
        sample.slopeX += c * amplitude * k * resolvedDir.x * wave.steepness;
        sample.slopeZ += c * amplitude * k * resolvedDir.y * wave.steepness;
        crestEnergy += std::pow(Clamp01((s - 0.52f) / 0.48f), 2.0f) * amplitude * k * wave.steepness;
    }

    for (int i = 0; i < kOceanGerstnerWaveCount; ++i)
    {
        const OceanGerstnerWave wave = sources.ResolvedOceanGerstnerWave(i, timeSeconds);
        if (wave.wavelength < 20.0f)
        {
            continue;
        }

        const float dirLength = std::max(0.001f, std::sqrt(wave.dirX * wave.dirX + wave.dirZ * wave.dirZ));
        const float dirX = wave.dirX / dirLength;
        const float dirZ = wave.dirZ / dirLength;
        const float wavelength = std::max(0.10f, wave.wavelength);
        const float k = XM_2PI / wavelength;
        const float amplitude = wave.amplitude * (0.36f + intensity * 0.76f + localStorm * 0.52f) *
            longWaveSet * (1.0f + stormLift * 0.12f);
        const float steepness = std::min(0.60f, wave.steepness * (0.78f + localStorm * 0.20f));
        const float phase = (x * dirX + z * dirZ) * k +
            timeSeconds * std::sqrt(9.81f * k) * wave.speed +
            wave.phase;
        const float s = std::sin(phase);
        const float c = std::cos(phase);
        sample.height += s * amplitude;
        sample.slopeX += c * amplitude * k * dirX * steepness;
        sample.slopeZ += c * amplitude * k * dirZ * steepness;
        crestEnergy += std::pow(Clamp01((s - 0.60f) / 0.40f), 2.0f) * amplitude * k * steepness;
    }

    const OceanSample storm = sources.StormSwellSampleAt(x, z, timeSeconds);
    sample.height += storm.height;
    sample.slopeX += storm.slopeX;
    sample.slopeZ += storm.slopeZ;
    sample.crest = std::max(
        storm.crest,
        Clamp01(crestEnergy * (5.2f + intensity * 2.0f + localStorm * 1.2f) + waveSet * 0.10f));
    // This fallback is bypassed by OceanQuery in WorldMap. Its source adapter
    // owns the inspection weight so a captured source need not read live state.
    // Apply exactly once to ambient water, before the unchanged explosion wave.
    const float rainTestWeight = Clamp01(sources.RainTestPresetWeight());
    if (rainTestWeight > 0.0f)
    {
        const float amplitudeScale = 1.0f + (0.20f - 1.0f) * rainTestWeight;
        sample.height *= amplitudeScale;
        sample.slopeX *= amplitudeScale;
        sample.slopeZ *= amplitudeScale;
        sample.crest *= amplitudeScale;
    }
    const XMFLOAT3 blast = sources.ExplosionOceanWaveSampleAt(x, z, timeSeconds);
    sample.height += blast.x;
    sample.slopeX += blast.y;
    sample.slopeZ += blast.z;
    return sample;
}
