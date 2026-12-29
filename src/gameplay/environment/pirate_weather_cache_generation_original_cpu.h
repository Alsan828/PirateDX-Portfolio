#pragma once
#include <memory>
#include "pirate_weather_history_source_original_cpu.h"
// The five keys are exactly the original WeatherStateAtTime hit predicate.
// This is the original producer's immutable cache version, not fresh Compute
// or private runtime/scene-domain authority.
struct WeatherCacheGenerationOriginalCpu
{
    float timeSeconds, gameTimeSeconds, timeOffset;
    int preset;
    uint32_t weatherRevision;
    WeatherState weather;
    std::shared_ptr<const WeatherCacheMissInputsOriginalCpu> producerInputs;
};
// One bounded current history slot; retained generations survive only through
// real downstream owners (including original FFT generations/Frames).
struct WeatherCacheHistoryOriginalCpu
{
    bool cacheValid = false;
    std::shared_ptr<const WeatherCacheGenerationOriginalCpu> generation;
};
std::shared_ptr<const WeatherCacheGenerationOriginalCpu>
WeatherGenerationAtTimeOriginalCpu(float timeSeconds);
