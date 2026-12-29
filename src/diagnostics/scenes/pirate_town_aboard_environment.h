#pragma once

// Explicit no-save diagnostic, never a performance acceptance environment.
// Included after state. Normal clock/dt rules and ocean quality are untouched.
namespace TownAboardEnvironment
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_ABOARD_FIXED_ENVIRONMENT",false);
inline constexpr float clockSeconds=9.f*3600.f;
inline bool initialized=false;
inline uint64_t simulationSteps=0;
inline double simulationSeconds=0;
inline bool Active()
{
    return requested && g_directGameplaySession &&
        TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_ABOARD_CAMERA",false) &&
        TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_HARBOR_ABOARD",false) &&
        g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap &&
        (g_game.mode==PlayerMode::ShipSteering || g_game.mode==PlayerMode::DeckWalk);
}
inline void Prepare()
{
    if(!Active())return;
    g_game.gameTimeSeconds=clockSeconds;
    if(initialized)return;
    initialized=true;
    // A uniform authoritative field avoids different moving ship positions
    // sampling different weather. This is deliberately labelled diagnostic.
    const WeatherFieldSample field{.42f,.40f,.05f,.15f};
    g_game.weatherField.fill(field);
    g_game.weatherFieldPrevious.fill(field);
    g_game.weatherFieldNext.fill(field);
    g_game.weatherFieldInterpolationAlpha=1.f;
    g_game.weatherFieldTransitionActive=false;
    g_game.weatherFieldForceImmediate=false;
    g_game.weatherFieldGpuDirty=true;
    ++g_game.weatherFieldRevision;
    g_game.weatherFieldChangeMetric=0;
    g_game.currentWeatherBlend={};
    g_game.targetWeatherBlend={};
    g_game.lightningEvents={};
    g_game.lightningFlashIntensity=0;
    g_game.localEnvironment={};
    g_game.debugWeatherManual=true;
    g_game.debugWeatherTimeOfDay=9.f/24.f;
    g_game.debugWeatherCloudCover=.42f;
    g_game.debugWeatherRain=0;
    g_game.debugWeatherFog=.02f;
    g_game.debugWeatherWind=.26f;
    g_game.debugWeatherStorm=0;
    g_game.debugWeatherTimeOffset=0;
    g_game.debugWeatherPreset=0;
    g_game.debugWeatherPresetWeights.fill(0);
    g_game.debugWeatherPresetWeights[0]=1;
    g_game.debugWeatherPresetTransitionSource=g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha=1;
    g_game.surfaceWetness=0;
    g_game.surfacePuddleAmount=0;
    ++g_game.weatherRevision;
}
inline void WriteHeader(std::ostream& out)
{
    out<<",utc_epoch_s,fixed_environment_requested,fixed_environment_active,game_clock_s,simulation_s,simulation_steps,simulation_advanced_s,world_frozen,weather_field_revision,field_coverage,field_moisture,field_convection,field_instability,local_surface_wind,ship_x,ship_y,ship_z,ship_bob,ship_pitch,ship_roll,captain_x,captain_y,captain_z";
}
inline void Write(std::ostream& out)
{
    const auto precision=out.precision();
    out<<std::setprecision(17)<<','<<std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    out<<std::setprecision(9)<<','<<requested<<','<<(Active() && initialized)<<','<<GameClockSeconds()
        <<','<<g_game.timeSeconds<<','<<simulationSteps<<','<<simulationSeconds<<','<<g_game.debugCloudDiagnosticFrozen
        <<','<<g_game.weatherFieldRevision<<','<<g_game.localEnvironment.field.coverage
        <<','<<g_game.localEnvironment.field.moisture<<','<<g_game.localEnvironment.field.convection
        <<','<<g_game.localEnvironment.field.instability<<','<<g_game.localEnvironment.surfaceWind
        <<','<<g_game.shipPosition.x<<','<<g_game.shipPosition.y<<','<<g_game.shipPosition.z
        <<','<<g_game.shipBuoyancyBob<<','<<g_game.shipBuoyancyPitch<<','<<g_game.shipBuoyancyRoll
        <<','<<g_game.captainPosition.x<<','<<g_game.captainPosition.y<<','<<g_game.captainPosition.z;
    out.precision(precision);
}
}
