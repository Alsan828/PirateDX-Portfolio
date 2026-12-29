#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Stack-owned by one Effects::AppendObjects call. Only the pure spectrum
// direction function is memoized; weather access, water/FFT requests and their
// publication order still follow OceanSpectrumSampleAtOriginalCpu verbatim.
template<class Base, std::size_t Count>
struct SkyWaterDirectionSources : Base
{
    struct Entry {
        std::array<float,6> key{};
        XMFLOAT2 direction{};
        float gain=0;
        bool valid=false;
    };
    mutable std::array<Entry,Count> entries{};
    mutable std::uint64_t requests=0,hits=0,checks=0,failures=0;
    bool validate=false;

    XMFLOAT2 ResolveOceanWaveDirection(float x,float z,float wavelength,int index,
        const WeatherState& weather,float clock,float& gain) const
    {
        ++requests;
        if(index<0||static_cast<std::size_t>(index)>=Count)
            return Base::ResolveOceanWaveDirection(x,z,wavelength,index,weather,clock,gain);
        // All non-index inputs actually consumed by the original expression.
        // Exact float bits retain signed zero and nonfinite payload identity.
        const std::array<float,6> key{{x,z,wavelength,this->OceanCarrierAngle(),
            this->LocalWeatherWind(weather),this->LocalWeatherStorm(weather)}};
        auto& entry=entries[static_cast<std::size_t>(index)];
        if(!entry.valid||std::memcmp(key.data(),entry.key.data(),sizeof(key))!=0) {
            entry.direction=Base::ResolveOceanWaveDirection(x,z,wavelength,index,weather,clock,entry.gain);
            entry.key=key;entry.valid=true;
        } else ++hits;
        if(validate) {
            float expectedGain=1.0f;
            const auto expected=Base::ResolveOceanWaveDirection(x,z,wavelength,index,weather,clock,expectedGain);
            ++checks;
            if(std::memcmp(&expected.x,&entry.direction.x,sizeof(float))||
               std::memcmp(&expected.y,&entry.direction.y,sizeof(float))||
               std::memcmp(&expectedGain,&entry.gain,sizeof(float)))++failures;
        }
        gain=entry.gain;return entry.direction;
    }
};
