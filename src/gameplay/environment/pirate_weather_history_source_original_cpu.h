#pragma once
// Value-owned operands of the original weather Compute at an actual five-key
// cache miss. A hit keeps the old generation and these old operands.
// This is original producer provenance, not private world/reset authority.
struct WeatherCacheMissInputsOriginalCpu
{
    decltype(GameState{}.worldSeed) worldSeed;
    decltype(GameState{}.debugWeatherManual) debugWeatherManual;
    bool weatherPresetUsesVoyageClock;
    decltype(GameState{}.debugWeatherTimeOfDay) debugWeatherTimeOfDay;
    decltype(GameState{}.debugWeatherTimeOffset) debugWeatherTimeOffset;
    decltype(GameState{}.gameTimeSeconds) gameTimeSeconds;
    decltype(GameState{}.selectedSeaValue) selectedSeaValue;
    decltype(GameState{}.lightningFlashIntensity) lightningFlashIntensity;
    decltype(GameState{}.debugWeatherPreset) debugWeatherPreset;
    decltype(GameState{}.debugWeatherCloudCover) debugWeatherCloudCover;
    decltype(GameState{}.debugWeatherRain) debugWeatherRain;
    decltype(GameState{}.debugWeatherFog) debugWeatherFog;
    decltype(GameState{}.debugWeatherWind) debugWeatherWind;
    decltype(GameState{}.debugWeatherStorm) debugWeatherStorm;
    decltype(GameState{}.currentWeatherBlend) currentWeatherBlend;
    decltype(GameState{}.debugWeatherPresetWeights) debugWeatherPresetWeights;
    decltype(GameState{}.weatherRevision) weatherRevision;

    template<class OriginalState>
    explicit WeatherCacheMissInputsOriginalCpu(const OriginalState& state)
        : worldSeed(state.worldSeed),
          debugWeatherManual(state.debugWeatherManual),
          weatherPresetUsesVoyageClock(state.weatherPresetUsesVoyageClock),
          debugWeatherTimeOfDay(state.debugWeatherTimeOfDay),
          debugWeatherTimeOffset(state.debugWeatherTimeOffset),
          gameTimeSeconds(state.gameTimeSeconds),
          selectedSeaValue(state.selectedSeaValue),
          lightningFlashIntensity(state.lightningFlashIntensity),
          debugWeatherPreset(state.debugWeatherPreset),
          debugWeatherCloudCover(state.debugWeatherCloudCover),
          debugWeatherRain(state.debugWeatherRain),
          debugWeatherFog(state.debugWeatherFog),
          debugWeatherWind(state.debugWeatherWind),
          debugWeatherStorm(state.debugWeatherStorm),
          currentWeatherBlend(state.currentWeatherBlend),
          debugWeatherPresetWeights(state.debugWeatherPresetWeights),
          weatherRevision(state.weatherRevision)
    {
    }
};
