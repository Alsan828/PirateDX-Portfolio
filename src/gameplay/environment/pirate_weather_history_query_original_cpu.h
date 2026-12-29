#pragma once
// Shared EXACT original five-key query. The real process history is the parent;
// a current raw request is not private world/Adopt authority. Include after
// the original weather math, captured raw type and both history owners.
template<class Sources>
std::shared_ptr<const WeatherCacheGenerationOriginalCpu>
QueryWeatherGenerationOriginalCpu(const Sources& sources,float timeSeconds)
{
    auto& history = sources.History();
    auto& cacheValid = history.cacheValid;
    auto& generation = history.generation;
    if (cacheValid &&
        generation->timeSeconds == timeSeconds &&
        generation->gameTimeSeconds == sources.State().gameTimeSeconds &&
        generation->timeOffset == sources.State().debugWeatherTimeOffset &&
        generation->preset == sources.State().debugWeatherPreset &&
        generation->weatherRevision == sources.State().weatherRevision)
    {
        return generation;
    }

    auto next = std::make_shared<WeatherCacheGenerationOriginalCpu>();
    next->producerInputs = std::make_shared<const WeatherCacheMissInputsOriginalCpu>(sources.State());
    next->weather = ComputeWeatherStateAtTimeOriginalCpu(
        WeatherCacheOwnedInputsSourcesCpu{*next->producerInputs}, timeSeconds);
    next->timeSeconds = timeSeconds;
    next->gameTimeSeconds = sources.State().gameTimeSeconds;
    next->timeOffset = sources.State().debugWeatherTimeOffset;
    next->preset = sources.State().debugWeatherPreset;
    next->weatherRevision = sources.State().weatherRevision;
    generation = std::move(next);
    cacheValid = true;
    return generation;
}
struct WeatherDefaultQuerySourcesOriginalCpu
{
    std::shared_ptr<OriginalWaterHistoryOwnerCpu> owner = SelectOriginalWaterHistoryProducerOwnerCpu();
    WeatherCacheHistoryOriginalCpu& History() const {return owner->WeatherHistory();}
    const GameState& State() const {return g_game;}
};
