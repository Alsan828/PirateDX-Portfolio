#pragma once
// Included INSIDE ShipWake at the original Evaluate location, after real State.
// This is the original continuous radial packet math, not a new wave producer.
template<class History>
ExplosionWaveFrame EvaluateExplosionWaveOriginalCpu(const History& history, const ExplosionWave& wave, float age)
{
    ExplosionWaveFrame f;
    f.center = {wave.origin.x + history.currentOffset.x, wave.origin.y + history.currentOffset.y};
    f.radius = wave.radius + wave.speed * age;
    f.width = wave.width + 0.10f * age;
    const float growT = Clamp01(age / 0.14f);
    const float fadeT = Clamp01((age / wave.life - 0.72f) / 0.28f);
    const float grow = SmoothStep01(growT), fade = 1.0f - SmoothStep01(fadeT);
    const float spread = std::sqrt(wave.radius * wave.width / (f.radius * f.width));
    const float decay = std::exp(-age * wave.decayRate);
    const float scale = wave.amplitude * spread * decay;
    f.amplitude = scale * grow * fade;
    const float growRate = 6.0f * growT * (1.0f - growT) / 0.14f;
    const float fadeRate = -6.0f * fadeT * (1.0f - fadeT) / (wave.life * 0.28f);
    f.amplitudeRate = scale * (growRate * fade + grow * fadeRate - grow * fade *
        (wave.decayRate + 0.5f * (wave.speed / f.radius + 0.10f / f.width)));
    return f;
}

inline ExplosionWaveFrame EvaluateExplosionWave(const ExplosionWave& wave, float age);
struct ShipExplosionDefaultSourcesOriginalCpu
{
    const State& History() const {return state;}
    bool Supported() const {return ::ShipWake::Supported();}
    SceneKind Scene() const {return g_game.scene;}
    bool Enabled() const {return g_game.debugShipWakeWaveFieldEnabled;}
    float Time() const {return g_game.timeSeconds;}
    ExplosionWaveFrame EvaluateExplosionWave(const ExplosionWave& wave,float age) const
    {return ::ShipWake::EvaluateExplosionWave(wave,age);}
};

template<class Sources>
XMFLOAT3 ExplosionOceanWaveSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    using namespace ShipWake;
    XMFLOAT3 sample{}; // height, slope X, slope Z
    if (!sources.Supported() || sources.History().scene != static_cast<int>(sources.Scene()) ||
        !sources.Enabled() || sources.History().explosionWaves.empty()) return sample;
    const float sampleDelta = timeSeconds - sources.Time();
    for (const ExplosionWave& wave : sources.History().explosionWaves)
    {
        const float age = static_cast<float>(sources.History().time - wave.born) + sampleDelta;
        if (age < 0.0f || age >= wave.life) continue;
        ExplosionWaveFrame f = sources.EvaluateExplosionWave(wave, age);
        f.center.x += sources.History().current.x * sampleDelta;
        f.center.y += sources.History().current.y * sampleDelta;
        const float dx = x - f.center.x, dz = z - f.center.y;
        const float distance = std::sqrt(dx * dx + dz * dz);
        const float q = (distance - f.radius) / f.width;
        if (std::abs(q) >= 1.0f) continue;
        const float q2 = q * q, edge = 1.0f - q2;
        const float profile = edge * edge * (1.0f - 7.0f * q2);
        const float slope = f.amplitude * (-6.0f * q * edge * (3.0f - 7.0f * q2)) /
            (f.width * std::max(distance, 0.001f));
        sample.x += f.amplitude * profile;
        sample.y += slope * dx;
        sample.z += slope * dz;
    }
    return sample;
}
