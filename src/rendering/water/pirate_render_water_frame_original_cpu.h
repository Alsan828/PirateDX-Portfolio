#pragma once
#include "rendering/effects/pirate_rain_surface_state.h"
#include "pirate_water_style_tuning.h"
#include "rendering/atmosphere/pirate_environment_palette.h"
#include "rendering/scene/pirate_render_sampling.h"
#include "rendering/atmosphere/pirate_fog_surface_lighting_cpu.h"

// Included inside G after the original gameplay/weather helpers. Both
// backends consume this complete original numeric recipe. No D3D resources,
// render globals, resource-ready state or preview matrices are read here.
// Matrix/wake/CSM bindings and per-object water policy must be supplied by
// their actual renderer owners; this numeric result is NOT a draw-ready b0.
WaterConstantBuffer BuildOriginalWaterFrameNumericConstantsCpu(
    const XMFLOAT3& eyePosition,
    const XMFLOAT3& skyColor,
    float timeSeconds,
    const XMFLOAT4& fogColor,
    const XMFLOAT4& fogParams,
    int waterQuality)
{
    const float gameClock = GameClockSeconds();
    const WeatherState weather = WeatherStateAtTime(gameClock);
    const WeatherFieldSample localWeatherField = SampleWeatherFieldCpu({eyePosition.x, eyePosition.z});
    const CloudState localCloud = ResolveCloudState(localWeatherField);
    const RainState localRain = ResolveRainState(localWeatherField, localCloud);
    const LightingState localLighting = ResolveLightingState(localWeatherField, localCloud, localRain);
    const auto fogLighting = ResolveFogSurfaceLightingWeightsCpu(ResolveFogState(localWeatherField).nearSurfaceDensity);
    const XMFLOAT3 sunDirection = WeatherSunWorldDirection(gameClock);
    const XMFLOAT3 sunColor = WeatherSunColor(weather);
    const float sunVisible = WeatherDirectSunStrength(weather, sunDirection);
    const float pressure = LocalWeatherPressure(weather);
    const float warmLowSun = Clamp01(weather.twilight * (1.0f - weather.sunHeight * 0.45f));
    const XMFLOAT2 current = OceanCurrentAt(gameClock);
    const XMFLOAT2 windDir = OceanCarrierDirection();
    // Weather changes wave energy, but the carrier direction and phase speed
    // stay fixed. Feeding any changing weather value into `time * speed`, or
    // rotating absolute world coordinates with live wind, makes the complete
    // ocean accelerate as runtime or distance from the origin increases.
    const float localWind = LocalWeatherWind(weather);
    const float waveWind = localWind;
    const ShipLayout layout = CurrentShipLayout();
    const float sternZ = ShipHullWaterlineSternZ();
    const float bowZ = ShipHullWaterlineBowZ();
    const float baseHullHalfWidth = (layout.deck.maxX - layout.deck.minX) * 0.5f + 0.46f;
    const float speed01 = Clamp01(ShipVelocityMagnitude() / std::max(kShipManualMaxSpeed, 0.001f));
    const XMFLOAT3 shipForward = ShipForward(g_game.shipYaw);
    const XMFLOAT3 shipRight = ShipRight(g_game.shipYaw);

    WaterConstantBuffer cb{};
    const XMMATRIX shipVisualWorld = WreckRenderWorld(ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw));
    cb.shipInverseWorld = XMMatrixTranspose(XMMatrixInverse(nullptr, shipVisualWorld));
    if (g_game.scene == SceneKind::ShipDeck)
        cb.shipInverseWorld = XMMatrixIdentity();
    cb.cameraPositionTime = {eyePosition.x, eyePosition.y, eyePosition.z, timeSeconds};
    cb.waterParams = {
        SeaWaveIntensity(timeSeconds),
        localRain.precipitation,
        Clamp01(weather.night * 0.68f + localWeatherField.convection * 0.42f),
        Clamp01(weather.day + weather.lightning * 0.40f)};
    cb.skyColor = {skyColor.x, skyColor.y, skyColor.z, 1.0f};
    cb.sunDirection = {sunDirection.x, sunDirection.y, sunDirection.z, 0.0f};
    cb.sunColorIntensity = {sunColor.x, sunColor.y, sunColor.z,
        sunVisible * localLighting.sunTransmittance * fogLighting.directTransmission};
    cb.waterLightingParams = {
        waveWind,
        localCloud.cloudMass,
        Clamp01(localWeatherField.convection * 0.72f + localWeatherField.instability * 0.28f),
        warmLowSun};
    cb.sunGlintParams = {
        g_game.debugSunGlintEnabled ? 1.0f : 0.0f,
        g_game.debugSunGlintIntensity,
        g_game.debugSunGlintPath,
        g_game.debugSunGlintSparkle};
    cb.oceanFlowParams = {current.x, current.y, windDir.x, windDir.y};
    cb.fogColor = fogColor;
    cb.fogParams = fogParams;
    cb.volumeFogParams = {
        WeatherVolumeFogStrength(weather),
        DebugHeavyFogProfile() ? 1.0f : 0.0f,
        LocalWeatherFog(weather),
        pressure};
    cb.shipWakeParams0 = {g_game.shipPosition.x, g_game.shipPosition.z, g_game.shipYaw, speed01};
    cb.shipWakeParams1 = {shipForward.x, shipForward.z, shipRight.x, shipRight.z};
    cb.shipWakeParams2 = {sternZ, bowZ, baseHullHalfWidth, 0.0f};
    if (g_game.scene == SceneKind::ShipDeck)
    {
        cb.shipWakeParams0 = {0.0f, 0.0f, 0.0f, 0.0f};
        cb.shipWakeParams1 = {0.0f, 1.0f, 1.0f, 0.0f};
    }
    const float localSideSpeed = g_game.shipVelocity.x * shipRight.x + g_game.shipVelocity.y * shipRight.z;
    cb.shipDisplacementParams = {
        std::clamp(g_game.shipAngularVelocity / std::max(kShipMaxAngularVelocity, 0.001f), -1.0f, 1.0f),
        std::clamp(localSideSpeed / std::max(kShipManualMaxSpeed * 0.26f, 0.001f), -1.0f, 1.0f),
        Clamp01(g_game.shipBowImpact * 0.62f + g_game.shipBowImpactImpulse * 0.38f),
        Clamp01(g_game.shipWaterInteraction.forwardFroude * 1.65f)};
    const float hullBottomY =
        kDeckGroundY - 0.68f - ShipHullBottomThickness() * 2.0f;
    cb.shipHullVerticalParams = {
        hullBottomY,
        kDeckGroundY,
        kDeckGroundY - 0.54f,
        0.0f};
    // Contact follows all 109 authored hull sections at their actual height.
    {
        static_assert(std::size(pirate::fixed_ship::kHullSections) == 109);
        float bottom = FLT_MAX;
        float top = -FLT_MAX;
        for (size_t i = 0; i < std::size(pirate::fixed_ship::kHullSections); ++i)
        {
            if(OwnShipIsWarship())
            {
                // The shader retains its 109-section interface. Resample the
                // large hull at the same uniform longitudinal locations.
                const float z=ShipHullStern(g_ownShipHullKind)+
                    (ShipHullBow(g_ownShipHullKind)-ShipHullStern(g_ownShipHullKind))*static_cast<float>(i)/108.0f;
                const auto row=WarshipAuthoringProfileAtZ(z/kFixedShipAssetScale);
                cb.fixedShipHullSections[i]={z,row.halfWidth*kFixedShipAssetScale,
                    row.bottom*kFixedShipAssetScale,row.top*kFixedShipAssetScale};
                bottom=std::min(bottom,row.bottom*kFixedShipAssetScale);top=std::max(top,row.top*kFixedShipAssetScale);
                continue;
            }
            const auto& row = pirate::fixed_ship::kHullSections[i];
            cb.fixedShipHullSections[i] = {row.forward * kFixedShipAssetScale,
                row.halfWidth * kFixedShipAssetScale, row.bottom * kFixedShipAssetScale,
                row.top * kFixedShipAssetScale};
            bottom = std::min(bottom, row.bottom * kFixedShipAssetScale);
            top = std::max(top, row.top * kFixedShipAssetScale);
        }
        cb.shipHullVerticalParams = {bottom, top, 0.0f, OwnShipIsWarship() ? 2.0f : 1.0f};
        cb.shipHullContactParams0 = {};
        cb.shipHullContactParams1 = {};
        cb.shipUpperHullContactParams0 = {};
        cb.shipUpperHullContactParams1 = {};
    }
    const int waterLook = std::clamp(g_game.debugWaterRenderLook, 0, kWaterRenderLookCount - 1);
    cb.waterProfileParams = {
        static_cast<float>(waterLook),
        1.0f / std::max(WeatherFieldWorldLimit() * 2.0f, 1.0f),
        static_cast<float>(waterQuality),
        0.0f};
    switch (static_cast<WaterRenderLook>(waterLook))
    {
    case WaterRenderLook::Physical:
        cb.waterLookWeights = {1.0f, 0.0f, 0.0f, 0.0f};
        break;
    case WaterRenderLook::Cinematic:
        cb.waterLookWeights = {0.0f, 1.0f, 0.0f, 0.0f};
        break;
    case WaterRenderLook::Painterly:
        cb.waterLookWeights = {0.0f, 0.0f, 1.0f, 0.0f};
        break;
    case WaterRenderLook::Cel:
    case WaterRenderLook::Woodcut:
    case WaterRenderLook::Ghost:
    case WaterRenderLook::InkWash:
        // New pixel-only styles select by waterProfileParams.x. No hard facets.
        cb.waterLookWeights = {};
        break;
    case WaterRenderLook::Graphic:
    default:
        cb.waterLookWeights = {0.0f, 0.0f, 0.0f, 1.0f};
        break;
    }
    const auto& waterStyle=WaterStyleTuning::ForLook(waterLook);
    cb.waterLookOptical=waterStyle.optical;
    cb.waterLookLighting=waterStyle.lighting;
    cb.waterLookAccents=waterStyle.accents;
    if (WaterStyleTuning::IsInkWash(waterLook))
        cb.waterLookAccents.z=waterStyle.inkWash.strength;
    cb.waterBodyColor=WaterStyleTuning::BodyColorConstants(waterLook);
    if (waterLook==static_cast<int>(WaterRenderLook::Cinematic) && cb.waterBodyColor.w==0.0f)
    {
        // Scene-linear body radiance for open water. Solar elevation drives
        // the available light continuously, even while the voyage clock wraps.
        const float twilight=SmoothStep01(Clamp01((sunDirection.y+0.19f)/0.26f));
        const float daylight=SmoothStep01(Clamp01((sunDirection.y+0.035f)/0.80f));
        const XMFLOAT3 night{0.0025f,0.0060f,0.014f};
        const XMFLOAT3 lowSun{0.010f,0.032f,0.063f};
        const XMFLOAT3 clearDay{0.014f,0.081f,0.163f};
        const XMFLOAT3 body=LerpColor(LerpColor(night,lowSun,twilight),clearDay,daylight);
        const float cover=Clamp01(localCloud.cloudMass*0.75f+localRain.precipitation*0.25f);
        const float luminance=body.x*0.2126f+body.y*0.7152f+body.z*0.0722f;
        const XMFLOAT3 cloudy=LerpColor(body,{luminance,luminance,luminance},cover*0.40f);
        const float illumination=1.0f-cover*0.18f;
        cb.waterBodyColor={cloudy.x*illumination,cloudy.y*illumination,cloudy.z*illumination,0.0f};
    }
    if (waterLook==static_cast<int>(WaterRenderLook::Cinematic)) {
        const float daylightFill=cb.waterParams.w*(0.52f+0.48f*Clamp01(cb.sunColorIntensity.w));
        cb.reflectionRippleParams.y=0.88f*(1.0f-daylightFill);
        cb.reflectionRippleParams.z=0.93f-0.43f*daylightFill;
    }
    const auto waterPalette=WaterStyleTuning::PaletteConstants(waterLook);
    for(size_t i=0;i<waterPalette.size();++i)cb.waterStylePalette[i]=waterPalette[i];
    if (waterLook==static_cast<int>(WaterRenderLook::Cinematic) && sunDirection.y<0.36f)
    {
        // A low sun seen through a cloud bank has a wider, dimmer reflection.
        // Keep the resolved swell normal and soften the subpixel sparkle lobe.
        const float lowSun=SmoothStep01(Clamp01((0.36f-sunDirection.y)/0.28f));
        const float day=SmoothStep01(Clamp01((sunDirection.y+0.035f)/0.10f));
        const float cloud=SmoothStep01(Clamp01((localCloud.cloudMass-0.12f)/0.60f));
        const float cover=lowSun*day*cloud;
        cb.waterLookOptical.z+=0.048f*cover;
        cb.waterLookLighting.w*=1.0f-0.55f*cover;
        cb.waterLookAccents.y*=1.0f-0.30f*cover;
    }
    cb.paletteHorizonTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.skyHorizon);
    cb.paletteSunsetTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.skySunset);
    cb.paletteNightTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.skyNight);
    cb.paletteSunTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.sun);
    cb.waterSunPathTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.seaGlint);
    cb.renderStepControls=RenderSampling::Constants();
    cb.waterLodControls=RenderSampling::WaterLodConstants();
    cb.rainDetailParams=PirateRainSurface::DetailParams();
    cb.rainMotionParams=PirateRainSurface::MotionParams();
    {const auto translucency=OceanCrestTranslucency::Constants();
     cb.crestTranslucencyParams=translucency[0];cb.crestTranslucencyParams2=translucency[1];}
    cb.weatherResolveParams = {kWeatherResolveParams.cloudMassDry, kWeatherResolveParams.cloudMassMoist, 0.0f, 0.0f};
    const float wakeFoamFlags =
        (g_game.debugShipHullEntryFoamEnabled ? 1.0f : 0.0f) +
        (g_game.debugShipHullWetRimEnabled ? 2.0f : 0.0f) +
        static_cast<float>(PirateGraphics::NaturalSeaSurfaceFlags(PirateGraphics::showcase));
    cb.wakeFoamDebugParams = {
        static_cast<float>(std::clamp(g_game.debugWakeFoamView, 0, kWakeFoamDebugViewCount - 1)),
        g_game.debugAllShipWhiteDisabled ? 1.0f : 0.0f,
        g_game.debugDynamicWakeFoamEnabled ? 1.0f : 0.0f,
        wakeFoamFlags};
    const StormOceanParams stormParams = g_game.stormOcean.stormIntensity > 0.001f
        ? g_game.stormOcean
        : ResolveStormOceanParams(timeSeconds);
    const XMFLOAT2 stormDir = OceanCarrierDirection();
    cb.stormSwellData0 = {
        stormDir.x,
        stormDir.y,
        stormParams.swellWavelength,
        stormParams.swellAmplitude};
    cb.stormSwellData1 = {
        stormParams.swellSpeed,
        stormParams.swellSteepness,
        stormParams.stormIntensity,
        stormParams.foamBoost};
    const float gerstnerAmplitudeScale = OceanGerstnerAmplitudeScale(timeSeconds);
    for (size_t i = 0; i < kOceanGerstnerWaves.size() && i < static_cast<size_t>(kOceanGerstnerWaveCount); ++i)
    {
        const OceanGerstnerWave wave = ResolvedOceanGerstnerWave(static_cast<int>(i), timeSeconds);
        cb.gerstnerWaveData0[i] = {
            wave.dirX,
            wave.dirZ,
            wave.wavelength,
            wave.amplitude * gerstnerAmplitudeScale};
        cb.gerstnerWaveData1[i] = {
            wave.speed,
            wave.steepness,
            wave.phase,
            0.0f};
    }
    // Non-world test scenes keep the legacy wave recipe, but share the same
    // inspection-only ambient amplitude. WorldMap replaces these below with
    // the complete canonical query frame, including both endpoint values.
    cb.waveTuneSeed = {0.0f, 1.0f, OceanQuery::EnvironmentAmplitude(), 0.0f};
    cb.waveTunePreviousSeed = cb.waveTuneSeed;
    OceanQuery::ApplyWaveConstants(cb);
    // Transition xyz remain the shared wave clock. Reserved w is pixel-only
    // middle-band attenuation; set after the CPU geometry frame is copied.
    cb.waveTuneTransition.w=WaterStyleTuning::NormalBandAttenuation(
        waterStyle.reduceMidWaveNormals,waterStyle.midWaveNormalStrength);
    return cb;
}
