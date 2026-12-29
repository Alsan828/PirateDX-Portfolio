#pragma once
#include <array>
#include <complex>
#include <memory>
#include <chrono>
#include "diagnostics/performance/pirate_rebuild_observation.h"
#include "diagnostics/performance/pirate_sky_water_fft_observation.h"
#include "pirate_weather_cache_generation_original_cpu.h"
// Each immutable version is written by the REAL original producer, never
// cloned from publicly resolved cells. No runtime/Adopt/reset-domain claim.
struct FftOceanSpectrumGenerationOriginalCpu
{
    std::array<std::complex<float>, kFftOceanCellCount> H0{};
};
struct FftOceanGenerationOriginalCpu
{
    std::shared_ptr<const FftOceanSpectrumGenerationOriginalCpu> spectrum;
    std::shared_ptr<const WeatherCacheGenerationOriginalCpu> weather;
    std::array<std::complex<float>, kFftOceanCellCount> Ht{};
    std::array<FftOceanCell, kFftOceanCellCount> cells{};
    float timeSeconds, intensity, gameClock, localWind, localStorm, carrierAngle;
};
struct FftOceanHistoryOriginalCpu
{
    std::shared_ptr<const FftOceanSpectrumGenerationOriginalCpu> spectrum;
    std::shared_ptr<const FftOceanGenerationOriginalCpu> generation;
    bool initialized = false;
    float lastTime = -9999.0f;
    float lastIntensity = -1.0f;
    float lastWindAngle = 9999.0f;
    float lastWind = -1.0f;
    float lastStorm = -1.0f;
    FftOceanHistoryOriginalCpu() = default;
    FftOceanHistoryOriginalCpu(const FftOceanHistoryOriginalCpu&) = delete;
    FftOceanHistoryOriginalCpu& operator=(const FftOceanHistoryOriginalCpu&) = delete;
};
#include "pirate_ocean_fft_scope_reuse_cpu.h"
namespace FftOceanScopedReuse {
using Scope=FftPayloadScopeCpu<FftOceanGenerationOriginalCpu>;
inline bool enabled=true,validate=false;
inline std::uint64_t scopes=0,hits=0,computes=0,checks=0,failures=0;
}
#include "pirate_world_water_history_original_cpu.h"
template<class Sources>
void InitializeFftOceanOriginalCpu(const Sources& sources,float gameClockSeconds);
template<class Sources>
void UpdateFftOceanOriginalCpu(const Sources& sources,float timeSeconds);
template<class Sources>
FftOceanCell FftOceanSampleAtOriginalCpu(const Sources& sources,float x,float z,float timeSeconds);
struct FftOceanDefaultSourcesOriginalCpu
{
    std::shared_ptr<OriginalWaterHistoryOwnerCpu> owner = SelectOriginalWaterHistoryProducerOwnerCpu();
    FftOceanHistoryOriginalCpu& History() const {return owner->FftHistory();}
    GameState& Diagnostics() const {return g_game;}
    float Intensity(float time) const {return SeaWaveIntensity(time);}
    float Clock() const {return GameClockSeconds();}
    mutable std::shared_ptr<const WeatherCacheGenerationOriginalCpu> weatherGeneration;
    WeatherState Weather(float time) const
    {
        weatherGeneration = WeatherGenerationAtTimeOriginalCpu(time);
        return weatherGeneration->weather;
    }
    std::shared_ptr<const WeatherCacheGenerationOriginalCpu> WeatherGeneration() const
    {return weatherGeneration;}
    float Wind(const WeatherState& weather) const {return LocalWeatherWind(weather);}
    float Storm(const WeatherState& weather) const {return LocalWeatherStorm(weather);}
    float CarrierAngle() const {return OceanCarrierAngle();}
    XMFLOAT2 CarrierDirection() const {return OceanCarrierDirection();}
    void Initialize(float clock) const {InitializeFftOceanOriginalCpu(*this,clock);}
    void Update(float time) const {UpdateFftOceanOriginalCpu(*this,time);}
};
inline void InvalidateFftOceanHistoryOriginalCpu(FftOceanHistoryOriginalCpu& history)
{
    history.initialized = false;
    // Revoke new borrows only. Existing const consumer leases remain unchanged.
    history.generation.reset();
}
inline void InvalidateOriginalFftOcean()
{
    const auto owner = SelectOriginalWaterHistoryProducerOwnerCpu();
    InvalidateFftOceanHistoryOriginalCpu(owner->FftHistory());
}
float GaussianFromHashOriginalCpu(uint32_t seed)
{
    uint32_t a = seed ^ 0xA341316Cu;
    uint32_t b = seed ^ 0xC8013EA4u;
    const float u1 = std::max(Random01(a), 0.0001f);
    const float u2 = Random01(b);
    return std::sqrt(-2.0f * std::log(u1)) * std::cos(XM_2PI * u2);
}

void Fft1DOriginalCpu(std::complex<float>* data, int stride, bool inverse)
{
    for (int i = 1, j = 0; i < kFftOceanSize; ++i)
    {
        int bit = kFftOceanSize >> 1;
        for (; j & bit; bit >>= 1)
        {
            j ^= bit;
        }
        j ^= bit;
        if (i < j)
        {
            std::swap(data[i * stride], data[j * stride]);
        }
    }

    for (int length = 2; length <= kFftOceanSize; length <<= 1)
    {
        const float angle = (inverse ? 1.0f : -1.0f) * XM_2PI / static_cast<float>(length);
        const std::complex<float> wLength(std::cos(angle), std::sin(angle));
        for (int i = 0; i < kFftOceanSize; i += length)
        {
            std::complex<float> w(1.0f, 0.0f);
            for (int j = 0; j < length / 2; ++j)
            {
                const std::complex<float> u = data[(i + j) * stride];
                const std::complex<float> v = data[(i + j + length / 2) * stride] * w;
                data[(i + j) * stride] = u + v;
                data[(i + j + length / 2) * stride] = u - v;
                w *= wLength;
            }
        }
    }
}

template<class Sources>
void InitializeFftOceanOriginalCpu(const Sources& sources, float gameClockSeconds)
{
    auto& history = sources.History();
    (void)gameClockSeconds;
    auto spectrum = std::make_shared<FftOceanSpectrumGenerationOriginalCpu>();
    const XMFLOAT2 windDir = sources.CarrierDirection();
    const float windDirX = windDir.x;
    const float windDirZ = windDir.y;
    constexpr float directionality = 0.56f;
    constexpr float windSpeed = 23.0f;
    constexpr float gravity = 9.81f;
    const float largestWave = windSpeed * windSpeed / gravity;
    const float smallWaveDamp = largestWave * 0.047f;

    for (int z = 0; z < kFftOceanSize; ++z)
    {
        const int signedZ = z < kFftOceanSize / 2 ? z : z - kFftOceanSize;
        for (int x = 0; x < kFftOceanSize; ++x)
        {
            const int signedX = x < kFftOceanSize / 2 ? x : x - kFftOceanSize;
            const float kx = XM_2PI * static_cast<float>(signedX) / kFftOceanPatchSize;
            const float kz = XM_2PI * static_cast<float>(signedZ) / kFftOceanPatchSize;
            const float kLengthSq = kx * kx + kz * kz;
            const size_t index = static_cast<size_t>(z * kFftOceanSize + x);
            if (kLengthSq < 0.000001f)
            {
                spectrum->H0[index] = {0.0f, 0.0f};
                continue;
            }

            const float kLength = std::sqrt(kLengthSq);
            const float kDotWind = (kx * windDirX + kz * windDirZ) / kLength;
            const float directionalTerm =
                kDotWind * kDotWind * (0.42f + directionality * 0.58f) +
                (1.0f - kDotWind * kDotWind) * (0.10f + (1.0f - directionality) * 0.22f);
            const float phillips =
                0.000030f *
                std::exp(-1.0f / (kLengthSq * largestWave * largestWave)) /
                (kLengthSq * kLengthSq) *
                directionalTerm *
                std::exp(-kLengthSq * smallWaveDamp * smallWaveDamp);
            const float againstWindFade = kDotWind < 0.0f ? 0.18f + (1.0f - directionality) * 0.28f : 1.0f;
            const float scale = std::sqrt(std::max(0.0f, phillips) * againstWindFade * 0.5f);
            const uint32_t seed = 0xF17A9CEu + static_cast<uint32_t>(index) * 0x9E3779B9u;
            spectrum->H0[index] = {
                GaussianFromHashOriginalCpu(seed) * scale,
                GaussianFromHashOriginalCpu(seed ^ 0x6C8E9CF5u) * scale};
        }
    }

    history.initialized = true;
    history.lastTime = -9999.0f;
    history.lastIntensity = -1.0f;
    history.lastIntensity = -1.0f;
    history.lastWindAngle = sources.CarrierAngle();
    history.lastWind = 0.0f;
    history.lastStorm = 0.0f;
    history.spectrum = std::move(spectrum);
    history.generation.reset();
}

template<class Sources>
void UpdateFftOceanOriginalCpu(const Sources& sources, float timeSeconds)
{
    if(SceneRebuildObservation::active)++SceneRebuildObservation::current.fftRequests;
    auto& history = sources.History();
    const float intensity = sources.Intensity(timeSeconds);
    const float gameClock = sources.Clock();
    const WeatherState weather = sources.Weather(gameClock);
    const float localWind = sources.Wind(weather);
    const float localStorm = sources.Storm(weather);
    const float carrierAngle = sources.CarrierAngle();
    if (!history.initialized ||
        std::abs(WrapAngle(carrierAngle - history.lastWindAngle)) > 0.001f)
    {
        if(SceneRebuildObservation::active)++SceneRebuildObservation::current.fftInitializations;
        SkyWaterFftObservation::Observe(SkyWaterFftObservation::Initializations);
        sources.Initialize(gameClock);
    }
    if(SkyWaterFftObservation::active)SkyWaterFftObservation::Record(timeSeconds,intensity,gameClock,localWind,localStorm,carrierAngle,
        history.lastTime,history.lastIntensity,
        std::abs(timeSeconds-history.lastTime)<0.004f&&std::abs(intensity-history.lastIntensity)<0.002f,
        history.spectrum,sources.WeatherGeneration());
    if (std::abs(timeSeconds - history.lastTime) < 0.004f && std::abs(intensity - history.lastIntensity) < 0.002f)
    {
        if(SceneRebuildObservation::active)++SceneRebuildObservation::current.fftHits;
        return;
    }

    const auto spectrum = history.spectrum;
    if(SceneRebuildObservation::active)++SceneRebuildObservation::current.fftBuilds;
    auto generation = std::make_shared<FftOceanGenerationOriginalCpu>();
    generation->spectrum = spectrum;
    generation->weather = sources.WeatherGeneration();
    const auto fftCpuStart = std::chrono::steady_clock::now();
    auto* payloadScope=FftOceanScopedReuse::Scope::Current();
    const FftOceanScopedReuse::Scope::Key payloadKey{&history,spectrum.get(),generation->weather.get(),
        {timeSeconds,intensity,gameClock,localWind,localStorm,carrierAngle}};
    const auto* payload=payloadScope?payloadScope->Find(payloadKey):nullptr;
    const auto computePayload=[&]() {
    constexpr float gravity = 9.81f;
    for (int z = 0; z < kFftOceanSize; ++z)
    {
        const int signedZ = z < kFftOceanSize / 2 ? z : z - kFftOceanSize;
        for (int x = 0; x < kFftOceanSize; ++x)
        {
            const int signedX = x < kFftOceanSize / 2 ? x : x - kFftOceanSize;
            const float kx = XM_2PI * static_cast<float>(signedX) / kFftOceanPatchSize;
            const float kz = XM_2PI * static_cast<float>(signedZ) / kFftOceanPatchSize;
            const float kLength = std::sqrt(kx * kx + kz * kz);
            const size_t index = static_cast<size_t>(z * kFftOceanSize + x);
            if (kLength < 0.0001f)
            {
                generation->Ht[index] = {0.0f, 0.0f};
                continue;
            }

            const int mirroredX = (kFftOceanSize - x) & (kFftOceanSize - 1);
            const int mirroredZ = (kFftOceanSize - z) & (kFftOceanSize - 1);
            const size_t mirroredIndex = static_cast<size_t>(mirroredZ * kFftOceanSize + mirroredX);
            const float omega = std::sqrt(gravity * kLength) * 0.96f;
            const std::complex<float> phase(std::cos(omega * timeSeconds), std::sin(omega * timeSeconds));
            generation->Ht[index] = spectrum->H0[index] * phase + std::conj(spectrum->H0[mirroredIndex]) * std::conj(phase);
        }
    }

    for (int z = 0; z < kFftOceanSize; ++z)
    {
        Fft1DOriginalCpu(&generation->Ht[static_cast<size_t>(z * kFftOceanSize)], 1, true);
    }
    for (int x = 0; x < kFftOceanSize; ++x)
    {
        Fft1DOriginalCpu(&generation->Ht[static_cast<size_t>(x)], kFftOceanSize, true);
    }

    const float normalization = 1.0f / static_cast<float>(kFftOceanCellCount);
    const float heightGain = 8.2f * (0.68f + intensity * 1.08f + localWind * 0.18f + localStorm * 0.14f);
    for (int z = 0; z < kFftOceanSize; ++z)
    {
        const int zPrev = (z + kFftOceanSize - 1) & (kFftOceanSize - 1);
        const int zNext = (z + 1) & (kFftOceanSize - 1);
        for (int x = 0; x < kFftOceanSize; ++x)
        {
            const int xPrev = (x + kFftOceanSize - 1) & (kFftOceanSize - 1);
            const int xNext = (x + 1) & (kFftOceanSize - 1);
            const size_t index = static_cast<size_t>(z * kFftOceanSize + x);
            const float sign = ((x + z) & 1) ? -1.0f : 1.0f;
            const float height = generation->Ht[index].real() * normalization * sign * heightGain;
            const float hLeft = generation->Ht[static_cast<size_t>(z * kFftOceanSize + xPrev)].real() * normalization * (((xPrev + z) & 1) ? -1.0f : 1.0f) * heightGain;
            const float hRight = generation->Ht[static_cast<size_t>(z * kFftOceanSize + xNext)].real() * normalization * (((xNext + z) & 1) ? -1.0f : 1.0f) * heightGain;
            const float hBack = generation->Ht[static_cast<size_t>(zPrev * kFftOceanSize + x)].real() * normalization * (((x + zPrev) & 1) ? -1.0f : 1.0f) * heightGain;
            const float hForward = generation->Ht[static_cast<size_t>(zNext * kFftOceanSize + x)].real() * normalization * (((x + zNext) & 1) ? -1.0f : 1.0f) * heightGain;
            const float gridStep = kFftOceanPatchSize / static_cast<float>(kFftOceanSize);
            generation->cells[index] = {
                height,
                (hRight - hLeft) / (gridStep * 2.0f),
                (hForward - hBack) / (gridStep * 2.0f)};
        }
    }

    };
    if(payload) {
        generation->Ht=payload->Ht;generation->cells=payload->cells;
        ++FftOceanScopedReuse::hits;
        SkyWaterFftObservation::Observe(SkyWaterFftObservation::PayloadHits);
        if(FftOceanScopedReuse::validate) {
            // Recompute into the fresh destination and publish the reference
            // result in diagnostics. No second history/weather request occurs.
            computePayload();++FftOceanScopedReuse::checks;
            SkyWaterFftObservation::Observe(SkyWaterFftObservation::ValidationBuilds);
            static_assert(sizeof(std::complex<float>)==2*sizeof(float)&&sizeof(FftOceanCell)==3*sizeof(float));
            if(std::memcmp(generation->Ht.data(),payload->Ht.data(),sizeof(generation->Ht))||
               std::memcmp(generation->cells.data(),payload->cells.data(),sizeof(generation->cells)))
                ++FftOceanScopedReuse::failures;
        }
    } else {
        computePayload();
        if(payloadScope)++FftOceanScopedReuse::computes;
        SkyWaterFftObservation::Observe(SkyWaterFftObservation::ComputeBuilds);
    }
    history.lastTime = timeSeconds;
    history.lastIntensity = intensity;
    const auto fftCpuEnd = std::chrono::steady_clock::now();
    const float fftCpuMs = std::chrono::duration<float, std::milli>(fftCpuEnd - fftCpuStart).count();
    SkyWaterFftObservation::ObserveBuildMs(fftCpuMs);
    sources.Diagnostics().debugFftOceanCpuMs += fftCpuMs;
    sources.Diagnostics().debugFftOceanCpuAverageMs = sources.Diagnostics().debugFftOceanCpuAverageMs > 0.0f
        ? sources.Diagnostics().debugFftOceanCpuAverageMs + (fftCpuMs - sources.Diagnostics().debugFftOceanCpuAverageMs) * 0.08f
        : fftCpuMs;
    sources.Diagnostics().debugFftOceanCpuSamplePeakMs = std::max(sources.Diagnostics().debugFftOceanCpuSamplePeakMs, fftCpuMs);
    if (sources.Diagnostics().debugFftOceanCpuSampleTime <= 0.0f || timeSeconds < sources.Diagnostics().debugFftOceanCpuSampleTime)
    {
        sources.Diagnostics().debugFftOceanCpuSampleTime = timeSeconds;
    }
    if (timeSeconds - sources.Diagnostics().debugFftOceanCpuSampleTime >= 1.0f)
    {
        sources.Diagnostics().debugFftOceanCpuPeakMs = sources.Diagnostics().debugFftOceanCpuSamplePeakMs;
        sources.Diagnostics().debugFftOceanCpuSamplePeakMs = 0.0f;
        sources.Diagnostics().debugFftOceanCpuSampleTime = timeSeconds;
    }
    // Publish only after the COMPLETE original update and diagnostics boundary.
    // A cache-hit returned above and keeps the same authenticated object.
    generation->timeSeconds = timeSeconds;
    generation->intensity = intensity;
    generation->gameClock = gameClock;
    generation->localWind = localWind;
    generation->localStorm = localStorm;
    generation->carrierAngle = carrierAngle;
    history.generation = std::move(generation);
    // Only a genuinely computed, fully published generation occupies a slot.
    // Copies remain fresh publications but do not displace these four sources.
    if(payloadScope&&!payload)payloadScope->Remember(payloadKey,history.generation);
}

inline FftOceanCell SampleFftOceanGenerationOriginalCpu(
    const std::shared_ptr<const FftOceanGenerationOriginalCpu>& generation, float x, float z)
{
    const float u = x / kFftOceanPatchSize;
    const float v = z / kFftOceanPatchSize;
    const float fx = (u - std::floor(u)) * static_cast<float>(kFftOceanSize);
    const float fz = (v - std::floor(v)) * static_cast<float>(kFftOceanSize);
    const int x0 = static_cast<int>(std::floor(fx)) & (kFftOceanSize - 1);
    const int z0 = static_cast<int>(std::floor(fz)) & (kFftOceanSize - 1);
    const int x1 = (x0 + 1) & (kFftOceanSize - 1);
    const int z1 = (z0 + 1) & (kFftOceanSize - 1);
    const float tx = fx - std::floor(fx);
    const float tz = fz - std::floor(fz);
    const FftOceanCell a = generation->cells[static_cast<size_t>(z0 * kFftOceanSize + x0)];
    const FftOceanCell b = generation->cells[static_cast<size_t>(z0 * kFftOceanSize + x1)];
    const FftOceanCell c = generation->cells[static_cast<size_t>(z1 * kFftOceanSize + x0)];
    const FftOceanCell d = generation->cells[static_cast<size_t>(z1 * kFftOceanSize + x1)];
    const auto lerp = [](float p, float q, float t) { return p + (q - p) * t; };
    return {
        lerp(lerp(a.height, b.height, tx), lerp(c.height, d.height, tx), tz),
        lerp(lerp(a.slopeX, b.slopeX, tx), lerp(c.slopeX, d.slopeX, tx), tz),
        lerp(lerp(a.slopeZ, b.slopeZ, tx), lerp(c.slopeZ, d.slopeZ, tx), tz)};
}
template<class Sources>
FftOceanCell FftOceanSampleAtOriginalCpu(const Sources& sources, float x, float z, float timeSeconds)
{
    auto& history = sources.History();
    sources.Update(timeSeconds); // Exactly the original single Update call.
    const auto generation = history.generation;
    return SampleFftOceanGenerationOriginalCpu(generation,x,z);
}
