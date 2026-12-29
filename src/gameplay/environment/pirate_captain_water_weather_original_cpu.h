#pragma once
// Include after NaturalClimateSample and every original pure weather helper.
template<class Sources>
float WeatherNoise1DOriginalCpu(const Sources& sources, float coordinate, int salt);
template<class Sources>
float WeatherFbm1DOriginalCpu(const Sources& sources, float coordinate, int salt);
template<class Sources>
NaturalClimateSample SampleNaturalClimateOriginalCpu(const Sources& sources, float weatherSeconds);
template<class Sources>
float DebugWeatherBlendedCycleOriginalCpu(const Sources& sources, float automaticCycle);
template<class Sources>
WeatherState ComputeWeatherStateAtTimeOriginalCpu(const Sources& sources, float timeSeconds);
struct CaptainWeatherDefaultSourcesCpu
{
    const GameState& State() const {return g_game;}
    WeatherBlend Blend() const {return CurrentWeatherBlobBlend();}
    float Weight(int preset) const {return DebugWeatherPresetWeight(preset);}
    float WeatherNoise1D(float coordinate, int salt) const {return WeatherNoise1DOriginalCpu(*this, coordinate, salt);}
    float WeatherFbm1D(float coordinate, int salt) const {return WeatherFbm1DOriginalCpu(*this, coordinate, salt);}
    NaturalClimateSample SampleNaturalClimate(float weatherSeconds) const {return SampleNaturalClimateOriginalCpu(*this, weatherSeconds);}
    float DebugWeatherBlendedCycle(float automaticCycle) const {return DebugWeatherBlendedCycleOriginalCpu(*this, automaticCycle);}
};
struct WeatherCacheOwnedInputsSourcesCpu
{
    const WeatherCacheMissInputsOriginalCpu& inputs;
    const WeatherCacheMissInputsOriginalCpu& State() const {return inputs;}
    WeatherBlend Blend() const {return inputs.currentWeatherBlend;}
    float Weight(int preset) const {if(preset<0 || preset>=kDebugWeatherPresetCount)return 0.0f;return Clamp01(inputs.debugWeatherPresetWeights[static_cast<size_t>(preset)]);}
    float WeatherNoise1D(float coordinate, int salt) const {return WeatherNoise1DOriginalCpu(*this, coordinate, salt);}
    float WeatherFbm1D(float coordinate, int salt) const {return WeatherFbm1DOriginalCpu(*this, coordinate, salt);}
    NaturalClimateSample SampleNaturalClimate(float weatherSeconds) const {return SampleNaturalClimateOriginalCpu(*this, weatherSeconds);}
    float DebugWeatherBlendedCycle(float automaticCycle) const {return DebugWeatherBlendedCycleOriginalCpu(*this, automaticCycle);}
};
template<class Sources>
float WeatherNoise1DOriginalCpu(const Sources& sources, float coordinate, int salt)
{
    const int cell = static_cast<int>(std::floor(coordinate));
    const float local = coordinate - static_cast<float>(cell);
    const float blend = SmoothStep01(local);
    // Offset hash cells by world seed so different worlds keep deterministic,
    // reproducible weather without sharing the same daily forecast.
    const int worldOffset = static_cast<int>(sources.State().worldSeed % 104729u);
    const float start = WeatherHash01(cell + worldOffset, salt);
    const float end = WeatherHash01(cell + worldOffset + 1, salt);
    return start + (end - start) * blend;
}

template<class Sources>
float WeatherFbm1DOriginalCpu(const Sources& sources, float coordinate, int salt)
{
    return
        sources.WeatherNoise1D(coordinate, salt) * 0.62f +
        sources.WeatherNoise1D(coordinate * 2.03f + 17.1f, salt + 37) * 0.25f +
        sources.WeatherNoise1D(coordinate * 4.11f - 9.7f, salt + 83) * 0.13f;
}

template<class Sources>
NaturalClimateSample SampleNaturalClimateOriginalCpu(const Sources& sources, float weatherSeconds)
{
    NaturalClimateSample climate;
    climate.lowPressure = 1.0f - sources.WeatherFbm1D(weatherSeconds / 520.0f, 17);
    climate.humidity = sources.WeatherFbm1D(weatherSeconds / 390.0f + 11.3f, 53);
    climate.activity = sources.WeatherFbm1D(weatherSeconds / 175.0f - 4.7f, 97);
    climate.windNoise = sources.WeatherFbm1D(weatherSeconds / 260.0f + 29.1f, 131);

    const float passage = weatherSeconds / kNaturalWeatherPassageSeconds;
    const int passageIndex = static_cast<int>(std::floor(passage));
    const float passageLocal = passage - static_cast<float>(passageIndex);
    // A broad front-shaped pulse prevents pathological worlds from remaining
    // clear forever. Its random amplitude only biases the continuous climate;
    // humidity and activity still decide whether it becomes cloud, rain, or a
    // stronger event, so this is not a timed preset switch.
    const float passageEnvelope = SmoothStep01(1.0f - std::abs(passageLocal * 2.0f - 1.0f));
    const int worldOffset = static_cast<int>(sources.State().worldSeed % 104729u);
    const float passageStrength = 0.58f + WeatherHash01(passageIndex + worldOffset, 181) * 0.34f;
    const float backgroundFront =
        climate.lowPressure * 0.50f +
        climate.humidity * 0.34f +
        climate.activity * 0.16f;
    climate.front = Clamp01(std::max(backgroundFront, passageEnvelope * passageStrength));
    return climate;
}

template<class Sources>
float DebugWeatherBlendedCycleOriginalCpu(const Sources& sources, float automaticCycle)
{
    if (sources.State().debugWeatherManual)
    {
        return Clamp01(sources.State().debugWeatherTimeOfDay);
    }
    if (sources.State().weatherPresetUsesVoyageClock) return automaticCycle;
    const int target = std::clamp(sources.State().debugWeatherPreset, 0, kDebugWeatherPresetCount - 1);
    const float reference = target == 0 ? automaticCycle : DebugWeatherPresetCycle(target);
    float unwrapped = reference;
    for (int preset = 0; preset < kDebugWeatherPresetCount; ++preset)
    {
        const float cycle = preset == 0 ? automaticCycle : DebugWeatherPresetCycle(preset);
        float delta = cycle - reference;
        // Resolve the exact noon/midnight tie through sunset when heading to
        // night and through sunrise when heading back to day.
        while (delta >= 0.5f) delta -= 1.0f;
        while (delta < -0.5f) delta += 1.0f;
        unwrapped += sources.Weight(preset) * delta;
    }
    unwrapped = std::fmod(unwrapped, 1.0f);
    return unwrapped < 0.0f ? unwrapped + 1.0f : unwrapped;
}

template<class Sources>
WeatherState ComputeWeatherStateAtTimeOriginalCpu(const Sources& sources, float timeSeconds)
{
    const float celestialTimeSeconds = sources.State().debugWeatherManual
        ? Clamp01(sources.State().debugWeatherTimeOfDay) * kWeatherDayCycleSeconds
        : timeSeconds + sources.State().debugWeatherTimeOffset;
    // GameClockSeconds intentionally wraps at midnight for the sun. Natural
    // weather must not: use the full persisted game clock so fronts and climate
    // continue into the next day instead of replaying one clear 24-hour slice.
    const float weatherEvolutionSeconds =
        (sources.State().gameTimeSeconds + sources.State().debugWeatherTimeOffset - 8.0f * 60.0f * 60.0f) /
        kGameSecondsPerRealSecond * kWeatherPatternTimeScale;
    timeSeconds = celestialTimeSeconds;
    WeatherState weather{};
    weather.cycle = WeatherCycle(timeSeconds);
    weather.sunHeight = WeatherSunHeight(timeSeconds);
    float daylightRaw = Clamp01(weather.sunHeight * 0.5f + 0.5f);
    if (sources.State().selectedSeaValue == 1)
    {
        // Compress dawn and dusk toward daytime so darkness occupies more of
        // the cycle without changing the clock or sun-path simulation.
        daylightRaw = SmoothStep01((daylightRaw - 0.16f) / 0.84f);
    }
    weather.day = std::pow(daylightRaw, 1.08f);
    weather.night = std::pow(Clamp01(1.0f - daylightRaw), 1.55f);
    weather.twilight = std::pow(Clamp01(1.0f - std::abs(weather.sunHeight)), 1.82f);

    const NaturalClimateSample climateNow = sources.SampleNaturalClimate(weatherEvolutionSeconds);
    const NaturalClimateSample climateLead = sources.SampleNaturalClimate(weatherEvolutionSeconds + 55.0f);
    const NaturalClimateSample climatePast = sources.SampleNaturalClimate(weatherEvolutionSeconds - 35.0f);
    // Clouds and wind read slightly ahead of precipitation, while a smaller
    // trailing sample lets the deck brighten gradually after a front passes.
    const float cloudDriver = std::max(
        climateNow.front,
        std::max(climateLead.front * 0.90f, climatePast.front * 0.68f));
    weather.cloudCover = Clamp01(
        SmoothStep01((cloudDriver - 0.26f) / 0.56f) * 0.92f +
        (climateNow.activity - 0.5f) * 0.10f);

    const float rainDriver =
        climateNow.front * 0.68f +
        climateNow.humidity * 0.22f +
        climateNow.activity * 0.10f;
    weather.storm =
        SmoothStep01((climateNow.front - 0.66f) / 0.24f) *
        SmoothStep01((climateNow.activity - 0.42f) / 0.46f) * 0.82f;
    if (sources.State().selectedSeaValue == 0)
    {
        weather.storm = Clamp01(weather.storm * 1.12f +
            std::max(0.0f, weather.cloudCover - 0.42f) * 0.34f);
    }
    weather.rain = Clamp01(
        SmoothStep01((rainDriver - 0.47f) / 0.31f) *
        SmoothStep01((climateNow.humidity - 0.22f) / 0.58f) *
        (0.48f + weather.cloudCover * 0.52f) *
        (1.0f + weather.storm * 0.20f));
    weather.wind = Clamp01(
        0.14f + climateNow.windNoise * 0.36f +
        std::max(climateNow.front, climateLead.front) * 0.28f +
        weather.storm * 0.14f);
    const float calmAir = SmoothStep01((0.54f - weather.wind) / 0.34f);
    const float moistureFog =
        SmoothStep01((climateNow.humidity - 0.58f) / 0.34f) * calmAir;
    const float fogTimeWindow = Clamp01(
        0.30f + weather.twilight * 0.58f + weather.night * 0.32f);
    weather.fog = Clamp01(
        0.025f + weather.night * 0.045f + moistureFog * fogTimeWindow * 0.36f);
    weather.stars = Clamp01(std::pow(weather.night, 1.8f) * (1.0f - weather.rain * 0.7f) * (1.0f - weather.cloudCover * 0.82f));

    weather.lightning = Clamp01(sources.State().lightningFlashIntensity);
    const float overcastPressure = WeatherOvercastPressure(weather);

    const float sunMotion = -std::sin(weather.cycle * XM_2PI);
    const float sunrise = weather.twilight * Clamp01((sunMotion + 1.0f) * 0.5f);
    const float sunset = weather.twilight * Clamp01((-sunMotion + 1.0f) * 0.5f);

    XMFLOAT3 sky = LerpColor(Color(0.03f, 0.05f, 0.10f), Color(0.15f, 0.48f, 0.78f), weather.day);
    // Weather skyColor is also the broad reflection source for the ocean. Keep
    // it warm enough at low sun for the sea to inherit an orange-gold wash; the
    // directional atmosphere shader still keeps the strongest warmth near the
    // sunward horizon instead of flattening the sky into one solid colour.
    sky = LerpColor(sky, Color(0.76f, 0.48f, 0.25f), sunrise * 0.46f);
    sky = LerpColor(sky, Color(0.82f, 0.35f, 0.14f), sunset * 0.62f);
    sky = LerpColor(sky, Color(0.36f, 0.40f, 0.46f), weather.cloudCover * 0.28f + weather.storm * 0.28f);
    sky = LerpColor(sky, Color(0.48f, 0.53f, 0.59f), weather.fog * 0.14f);
    sky = LerpColor(sky, Color(0.25f, 0.31f, 0.39f), overcastPressure * 0.36f);
    if (weather.lightning > 0.0f)
    {
        sky = LerpColor(sky, Color(0.88f, 0.92f, 0.97f), weather.lightning * 0.35f);
    }

    weather.skyColor = sky;
    weather.hazeColor = LerpColor(
        LerpColor(Color(0.58f, 0.62f, 0.69f), Color(0.40f, 0.46f, 0.53f), overcastPressure),
        Color(0.28f, 0.31f, 0.37f),
        weather.storm * 0.58f);
    weather.hazeColor = LerpColor(weather.hazeColor, Color(0.96f, 0.46f, 0.16f), sunset * (1.0f - overcastPressure * 0.68f) * 0.72f);
    weather.cloudColor = LerpColor(Color(0.94f, 0.95f, 0.97f), Color(0.34f, 0.38f, 0.45f), weather.night * 0.55f + overcastPressure * 0.54f + weather.storm * 0.22f);
    weather.cloudColor = LerpColor(weather.cloudColor, Color(1.00f, 0.66f, 0.34f), sunset * (1.0f - overcastPressure * 0.52f) * 0.48f);

    if (!sources.State().debugWeatherManual)
    {
        const WeatherBlend blend = sources.Blend();
        if (blend.weight > 0.001f)
        {
            const float edge = blend.weight;
            const float rainWeight = SmoothStep01((blend.rain - 0.14f) / 0.86f);
            const float stormWeight = SmoothStep01((blend.storm - 0.12f) / 0.88f);
            const float fogWeight = SmoothStep01((blend.fog - 0.10f) / 0.90f);
            weather.cloudCover = Clamp01(std::max(weather.cloudCover, 0.26f + blend.cloudDarkness * 0.68f));
            weather.storm = Clamp01(std::max(weather.storm * 0.42f, blend.storm * (0.16f + stormWeight * 0.84f)));
            weather.rain = Clamp01(std::max(weather.rain * 0.36f, blend.rain * (0.10f + rainWeight * 0.90f)));
            weather.fog = Clamp01(std::max(weather.fog, blend.fog * (0.18f + fogWeight * 0.82f) + blend.rain * 0.05f));
            weather.wind = Clamp01(std::max(weather.wind, blend.wind * 0.86f + blend.storm * 0.10f));
            weather.lightning = Clamp01(sources.State().lightningFlashIntensity);
            weather.stars = Clamp01(weather.stars * (1.0f - weather.cloudCover * 0.86f) * (1.0f - weather.rain * 0.72f));

            const float pressure = WeatherOvercastPressure(weather);
            const float darken = Clamp01(edge * 0.18f + blend.cloudDarkness * 0.32f + weather.storm * 0.18f + weather.rain * 0.08f);
            weather.skyColor = LerpColor(weather.skyColor, Color(0.20f, 0.26f, 0.34f), darken);
            weather.skyColor = LerpColor(weather.skyColor, Color(0.24f, 0.30f, 0.38f), pressure * 0.18f);
            weather.hazeColor = LerpColor(weather.hazeColor, Color(0.38f, 0.45f, 0.51f), Clamp01(blend.cloudDarkness * 0.52f + weather.fog * 0.20f + pressure * 0.22f));
            weather.cloudColor = LerpColor(weather.cloudColor, Color(0.28f, 0.32f, 0.39f), Clamp01(blend.cloudDarkness * 0.66f + weather.storm * 0.14f));
            if (weather.lightning > 0.0f)
            {
                weather.skyColor = LerpColor(weather.skyColor, Color(0.82f, 0.88f, 0.98f), weather.lightning * 0.26f);
                weather.cloudColor = LerpColor(weather.cloudColor, Color(0.78f, 0.84f, 0.94f), weather.lightning * 0.32f);
            }
        }
    }
    if (!sources.State().debugWeatherManual)
    {
        const WeatherState automaticWeather = weather;
        const auto presetProfile = [&](int preset)
        {
            WeatherState profile{};
            profile.cycle = DebugWeatherPresetCycle(preset);
            switch (preset)
            {
            case 1: // clear, noon
                profile.cloudCover = 0.00f; profile.rain = 0.0f; profile.fog = 0.02f;
                profile.wind = 0.18f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.16f, 0.52f, 0.84f);
                profile.hazeColor = Color(0.62f, 0.68f, 0.75f);
                profile.cloudColor = Color(0.95f, 0.96f, 0.98f);
                break;
            case 2: // sunset with scattered cloud
                profile.cloudCover = 0.24f; profile.rain = 0.0f; profile.fog = 0.035f;
                profile.wind = 0.24f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.66f, 0.30f, 0.15f);
                profile.hazeColor = Color(0.94f, 0.47f, 0.19f);
                profile.cloudColor = Color(0.94f, 0.58f, 0.34f);
                break;
            case 3: // night, sparse cloud
                profile.cloudCover = 0.14f; profile.rain = 0.0f; profile.fog = 0.04f;
                profile.wind = 0.16f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.025f, 0.040f, 0.090f);
                profile.hazeColor = Color(0.22f, 0.27f, 0.36f);
                profile.cloudColor = Color(0.42f, 0.46f, 0.54f);
                break;
            case 4: // midday rain beneath one broad, heavy overhead deck
                profile.cloudCover = 0.82f; profile.rain = 0.68f; profile.fog = 0.10f;
                profile.wind = 0.46f; profile.storm = 0.18f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.30f, 0.43f, 0.56f);
                profile.hazeColor = Color(0.48f, 0.55f, 0.62f);
                profile.cloudColor = Color(0.44f, 0.49f, 0.56f);
                break;
            case 5: // calm dawn fog, no rain
                profile.cloudCover = 0.30f; profile.rain = 0.0f; profile.fog = 0.94f;
                profile.wind = 0.08f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.48f, 0.54f, 0.59f);
                profile.hazeColor = Color(0.66f, 0.70f, 0.72f);
                profile.cloudColor = Color(0.72f, 0.75f, 0.78f);
                break;
            case 6: // midday storm and heavy rain
                profile.cloudCover = 0.99f; profile.rain = 1.0f; profile.fog = 0.18f;
                profile.wind = 0.94f; profile.storm = 1.0f;
                profile.lightning = Clamp01(sources.State().lightningFlashIntensity);
                profile.skyColor = LerpColor(Color(0.13f, 0.17f, 0.22f), Color(0.82f, 0.88f, 0.96f), profile.lightning * 0.45f);
                profile.hazeColor = Color(0.38f, 0.44f, 0.51f);
                profile.cloudColor = Color(0.24f, 0.28f, 0.34f);
                break;
            case 7: // dry night storm, high wind
                profile.cloudCover = 0.58f; profile.rain = 0.0f; profile.fog = 0.07f;
                profile.wind = 1.0f; profile.storm = 0.58f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.030f, 0.050f, 0.095f);
                profile.hazeColor = Color(0.20f, 0.25f, 0.34f);
                profile.cloudColor = Color(0.28f, 0.33f, 0.42f);
                break;
            case 8: // bright midday separated fair-weather cumulus
                profile.cloudCover = 0.48f; profile.rain = 0.0f; profile.fog = 0.02f;
                profile.wind = 0.26f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.14f, 0.52f, 0.86f);
                profile.hazeColor = Color(0.63f, 0.73f, 0.82f);
                profile.cloudColor = Color(0.97f, 0.985f, 1.00f);
                break;
            case 9: // daytime overcast without changing rain or lightning into a storm
                profile.cloudCover = 0.94f; profile.rain = 0.0f; profile.fog = 0.06f;
                profile.wind = 0.38f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = Color(0.30f, 0.37f, 0.45f);
                profile.hazeColor = Color(0.48f, 0.55f, 0.62f);
                profile.cloudColor = Color(0.55f, 0.60f, 0.66f);
                break;
            case 10:
            case 11:
            case 12:
            {
                // The table is pure preset data, shared with the actual field.
                // Captured weather evaluation reads no additional live state.
                const auto rainProfile = DebugWeatherPresetFieldSample(preset);
                profile.cycle = 0.50f;
                profile.cloudCover = rainProfile.coverage;
                profile.rain = rainProfile.manualRain;
                profile.fog = rainProfile.manualFog;
                profile.wind = 0.05f; profile.storm = 0.0f; profile.lightning = 0.0f;
                profile.skyColor = LerpColor(Color(0.34f, 0.43f, 0.53f), Color(0.24f, 0.31f, 0.40f), profile.rain);
                profile.hazeColor = LerpColor(Color(0.52f, 0.59f, 0.66f), Color(0.43f, 0.50f, 0.58f), profile.rain);
                profile.cloudColor = LerpColor(Color(0.61f, 0.65f, 0.71f), Color(0.43f, 0.49f, 0.57f), profile.rain);
                break;
            }
            default:
                profile = automaticWeather;
                break;
            }
            return profile;
        };
        WeatherState blended{};
        const auto accumulate = [&](const WeatherState& source, float weight)
        {
            blended.cloudCover += source.cloudCover * weight;
            blended.storm += source.storm * weight;
            blended.rain += source.rain * weight;
            blended.fog += source.fog * weight;
            blended.wind += source.wind * weight;
            blended.lightning += source.lightning * weight;
            blended.skyColor.x += source.skyColor.x * weight;
            blended.skyColor.y += source.skyColor.y * weight;
            blended.skyColor.z += source.skyColor.z * weight;
            blended.hazeColor.x += source.hazeColor.x * weight;
            blended.hazeColor.y += source.hazeColor.y * weight;
            blended.hazeColor.z += source.hazeColor.z * weight;
            blended.cloudColor.x += source.cloudColor.x * weight;
            blended.cloudColor.y += source.cloudColor.y * weight;
            blended.cloudColor.z += source.cloudColor.z * weight;
        };
        accumulate(automaticWeather, sources.Weight(0));
        for (int preset = 1; preset < kDebugWeatherPresetCount; ++preset)
        {
            accumulate(presetProfile(preset), sources.Weight(preset));
        }
        blended.cycle = sources.DebugWeatherBlendedCycle(automaticWeather.cycle);
        blended.sunHeight = std::sin(blended.cycle * XM_2PI - XM_PIDIV2);
        float blendedDaylight = Clamp01(blended.sunHeight * 0.5f + 0.5f);
        if (sources.State().selectedSeaValue == 1)
        {
            blendedDaylight = SmoothStep01((blendedDaylight - 0.16f) / 0.84f);
        }
        blended.day = std::pow(blendedDaylight, 1.08f);
        blended.night = std::pow(Clamp01(1.0f - blendedDaylight), 1.55f);
        blended.twilight = std::pow(Clamp01(1.0f - std::abs(blended.sunHeight)), 1.82f);
        const float blendedPressure = WeatherOvercastPressure(blended);
        const float transitionWarmth = blended.twilight * (1.0f - blendedPressure * 0.68f);
        blended.skyColor = LerpColor(blended.skyColor, Color(0.82f, 0.35f, 0.14f), transitionWarmth * 0.42f);
        blended.hazeColor = LerpColor(blended.hazeColor, Color(0.96f, 0.46f, 0.16f), transitionWarmth * 0.58f);
        blended.cloudColor = LerpColor(blended.cloudColor, Color(1.00f, 0.66f, 0.34f), transitionWarmth * 0.40f);
        blended.stars = Clamp01(
            std::pow(blended.night, 1.8f) *
            (1.0f - blended.rain * 0.70f) *
            (1.0f - blended.cloudCover * 0.82f));
        weather = blended;
    }
    if (sources.State().debugWeatherManual)
    {
        weather.cloudCover = Clamp01(sources.State().debugWeatherCloudCover);
        weather.rain = Clamp01(sources.State().debugWeatherRain);
        weather.fog = Clamp01(sources.State().debugWeatherFog);
        weather.wind = Clamp01(sources.State().debugWeatherWind);
        weather.storm = Clamp01(sources.State().debugWeatherStorm);
        weather.stars = Clamp01(std::pow(weather.night, 1.8f) * (1.0f - weather.rain * 0.7f) * (1.0f - weather.cloudCover * 0.82f));

        const float pressure = WeatherOvercastPressure(weather);
        const float manualSunMotion = -std::sin(weather.cycle * XM_2PI);
        const float manualSunrise = weather.twilight * Clamp01((manualSunMotion + 1.0f) * 0.5f);
        const float manualSunset = weather.twilight * Clamp01((-manualSunMotion + 1.0f) * 0.5f);
        weather.skyColor = LerpColor(Color(0.03f, 0.05f, 0.10f), Color(0.15f, 0.48f, 0.78f), weather.day);
        weather.skyColor = LerpColor(weather.skyColor, Color(0.76f, 0.48f, 0.25f), manualSunrise * 0.46f);
        weather.skyColor = LerpColor(weather.skyColor, Color(0.82f, 0.35f, 0.14f), manualSunset * 0.62f);
        weather.skyColor = LerpColor(weather.skyColor, Color(0.30f, 0.35f, 0.42f), Clamp01(weather.cloudCover * 0.30f + weather.storm * 0.46f));
        weather.skyColor = LerpColor(weather.skyColor, Color(0.48f, 0.53f, 0.59f), weather.fog * 0.20f);
        weather.skyColor = LerpColor(weather.skyColor, Color(0.25f, 0.31f, 0.39f), pressure * 0.36f);
        weather.hazeColor = LerpColor(
            LerpColor(Color(0.58f, 0.62f, 0.69f), Color(0.40f, 0.46f, 0.53f), pressure),
            Color(0.28f, 0.31f, 0.37f),
            weather.storm * 0.58f);
        weather.hazeColor = LerpColor(weather.hazeColor, Color(0.96f, 0.46f, 0.16f), manualSunset * (1.0f - pressure * 0.68f) * 0.72f);
        weather.cloudColor = LerpColor(Color(0.94f, 0.95f, 0.97f), Color(0.28f, 0.32f, 0.39f), Clamp01(weather.night * 0.48f + pressure * 0.58f + weather.storm * 0.28f));
        weather.cloudColor = LerpColor(weather.cloudColor, Color(1.00f, 0.66f, 0.34f), manualSunset * (1.0f - pressure * 0.52f) * 0.48f);
    }
    return weather;
}
inline float WeatherNoise1DDefaultCpu(float coordinate, int salt)
{return WeatherNoise1DOriginalCpu(CaptainWeatherDefaultSourcesCpu{}, coordinate, salt);}
inline float WeatherFbm1DDefaultCpu(float coordinate, int salt)
{return WeatherFbm1DOriginalCpu(CaptainWeatherDefaultSourcesCpu{}, coordinate, salt);}
inline NaturalClimateSample SampleNaturalClimateDefaultCpu(float weatherSeconds)
{return SampleNaturalClimateOriginalCpu(CaptainWeatherDefaultSourcesCpu{}, weatherSeconds);}
inline float DebugWeatherBlendedCycleDefaultCpu(float automaticCycle)
{return DebugWeatherBlendedCycleOriginalCpu(CaptainWeatherDefaultSourcesCpu{}, automaticCycle);}
inline WeatherState ComputeWeatherStateAtTimeDefaultCpu(float timeSeconds)
{return ComputeWeatherStateAtTimeOriginalCpu(CaptainWeatherDefaultSourcesCpu{}, timeSeconds);}
#include "pirate_weather_history_query_original_cpu.h"
