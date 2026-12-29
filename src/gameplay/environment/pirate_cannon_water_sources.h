#pragma once
#include <optional>
#include "rendering/creatures/pirate_sky_water_directions.h"

namespace PirateCannonWater
{
inline bool enabled=true,validationEnabled=false,observe=false;
inline std::uint64_t scopes=0,directionRequests=0,directionHits=0,directionChecks=0,directionFailures=0;
inline std::uint64_t sampleChecks=0,sampleFailures=0,fftRequests=0,heightRequests=0;
struct ReplaySources : CaptainWaterDefaultSourcesCpu
{
    FftOceanCell recorded{};
    FftOceanCell Fft(float,float,float) const {return recorded;}
};
struct Sources : SkyWaterDirectionSources<CaptainWaterDefaultSourcesCpu,kOceanSpectrum.size()>
{
    mutable FftOceanCell recorded{};
    mutable std::uint64_t heightCalls=0,fftCalls=0,sampleChecks=0,sampleFailures=0;
    bool validateSamples=false;
    FftOceanCell Fft(float x,float z,float time) const
    {
        const auto actual=CaptainWaterDefaultSourcesCpu::Fft(x,z,time);
        ++fftCalls;if(validateSamples)recorded=actual;return actual;
    }
    float Height(float x,float z,float time) const
    {
        ++heightCalls;
        const float actual=FastHeight(x,z,time);
        if(validateSamples)CheckHeight(actual,x,z,time);
        return actual;
    }
    // Both modes call this SAME height-only machine-code path. The source
    // template's other outputs are not consumed by this contact API.
    __declspec(noinline) float FastHeight(float x,float z,float time) const
    {
        return OceanSpectrumSampleAtOriginalCpu(*this,x,z,time).height;
    }
    __declspec(noinline) void CheckHeight(float actual,float x,float z,float time) const
    {
        // Replay the actual already-observed FFT cell. No second FFT
        // request/publication or changed time/point order is introduced.
        ReplaySources replay;replay.recorded=recorded;
        const float expected=OceanSpectrumSampleAtOriginalCpu(replay,x,z,time).height;
        ++sampleChecks;
        if(std::memcmp(&actual,&expected,sizeof(float)))++sampleFailures;
    }
};
// One synchronous swept projectile query. No cross-frame water or FFT cache.
struct Scope
{
    std::optional<Sources> local;
    explicit Scope(bool allowed){if(enabled&&allowed){local.emplace();local->validate=validationEnabled;local->validateSamples=validationEnabled;}}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    float Height(const XMFLOAT3& point) const {
        return local?local->Height(point.x,point.z,g_game.timeSeconds):PlayerWaterSurfaceY(point);
    }
    ~Scope(){if(local&&observe){
        ++scopes;directionRequests+=local->requests;directionHits+=local->hits;
        directionChecks+=local->checks;directionFailures+=local->failures;
        sampleChecks+=local->sampleChecks;sampleFailures+=local->sampleFailures;
        fftRequests+=local->fftCalls;heightRequests+=local->heightCalls;
    }}
};
}
