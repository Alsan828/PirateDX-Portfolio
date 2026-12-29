#pragma once

#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "rendering/ships/pirate_ship_lantern_motion.h"
#include "gameplay/environment/pirate_ocean_wave_tuning.h"
#include "rendering/effects/pirate_rain_visual_settings.h"
#include "rendering/atmosphere/pirate_environment_style.h"

// Included from the DX11 workbench after the existing parameter owners.
// Only editable values belong here: no resources, histories, gameplay state,
// input ownership, capture commands or save-game data are copied.
namespace PirateGraphicsPresets
{
inline constexpr char CirrocumulusKey[] = "cloud.cirrocumulus";
inline constexpr char MetricAltitudeKey[] = "cloud.metricAltitude";
inline constexpr char CloudVisibilityKey[] = "cloud.visibilityOptimization";
inline constexpr char MarineFogKey[] = "environment.marineFog";
enum class Kind
{
    Boolean,
    Integer,
    Real
};

struct Field
{
    std::string key, label, group;
    Kind kind;
    double defaultValue, minimum, maximum;
    std::function<double()> read;
    std::function<void(double)> write;
};

template <class T>
inline void Add(std::vector<Field>& fields, std::string group, std::string key, std::string label, T& target,
                double defaultValue, double minimum, double maximum,
                Kind kind = std::is_same_v<T, bool> ? Kind::Boolean
                            : std::is_integral_v<T> ? Kind::Integer
                                                    : Kind::Real)
{
    static_assert(std::is_arithmetic_v<T> && !std::is_const_v<T>);
    // UI endpoints are stored in the owner's scalar type. Keep their exact
    // promoted values so a valid float endpoint (for example .15f) does not
    // exceed a slightly narrower double literal during preset validation.
    defaultValue = static_cast<double>(static_cast<T>(defaultValue));
    minimum = static_cast<double>(static_cast<T>(minimum));
    maximum = static_cast<double>(static_cast<T>(maximum));
    fields.push_back({std::move(key), std::move(label), std::move(group), kind, defaultValue, minimum, maximum,
                      [value = &target]() { return static_cast<double>(*value); },
                      [value = &target](double next) { *value = static_cast<T>(next); }});
}

template <class Color>
inline void AddColor(std::vector<Field>& fields, const std::string& group, const std::string& key,
                     const std::string& label, Color& color, const Color& defaults, double maximum = 1.0)
{
    Add(fields, group, key + ".r", label + " / red (linear)", color.x, defaults.x, 0, maximum);
    Add(fields, group, key + ".g", label + " / green (linear)", color.y, defaults.y, 0, maximum);
    Add(fields, group, key + ".b", label + " / blue (linear)", color.z, defaults.z, 0, maximum);
}

inline const std::vector<Field>& Fields()
{
    static const std::vector<Field> fields = []
    {
        std::vector<Field> result;
        result.reserve(320);

        // Every water style retains its own adjustments, even when inactive.
        const char* styleNames[] = {"Physical", "Cinematic", "Painterly", "Graphic", "Cel", "Woodcut", "Ghost", "Ink Wash"};
        static_assert(std::size(styleNames) == kWaterRenderLookCount);
        for (int look = 0; look < kWaterRenderLookCount; ++look)
        {
            const std::string group = std::string("Water / ") + styleNames[look];
            const std::string prefix = "water." + std::to_string(look) + ".";
            auto& value = WaterStyleTuning::settings[static_cast<std::size_t>(look)];
            const auto& defaults = WaterStyleTuning::defaults[static_cast<std::size_t>(look)];
#define PIRATE_PRESET_WATER(member, label, minimum, maximum)                                                           \
    Add(result, group, prefix + #member, label, value.member, defaults.member, minimum, maximum)
            PIRATE_PRESET_WATER(optical.x, "Fine-wave normal strength", 0, 3);
            PIRATE_PRESET_WATER(reduceLongWaveNormals, "Reduce long-wave normal bands", 0, 1);
            PIRATE_PRESET_WATER(longWaveNormalStrength, "Long-wave normal strength", 0, 1);
            PIRATE_PRESET_WATER(reduceMidWaveNormals, "Reduce mid-wave normal bands", 0, 1);
            PIRATE_PRESET_WATER(midWaveNormalStrength, "Mid-wave normal strength", 0, 1);
            PIRATE_PRESET_WATER(optical.y, "Normal smoothing", 0, 1);
            PIRATE_PRESET_WATER(optical.z, "Roughness offset", -.25, .50);
            PIRATE_PRESET_WATER(optical.w, "Grazing reflection compression", 0, 1);
            PIRATE_PRESET_WATER(lighting.x, "Body color strength", 0, 3);
            PIRATE_PRESET_WATER(lighting.y, "Sky color match", 0, 1);
            PIRATE_PRESET_WATER(lighting.z, "Wave highlights", 0, 3);
            PIRATE_PRESET_WATER(lighting.w, "Glitter", 0, 3);
            PIRATE_PRESET_WATER(accents.x, "Crest transmission", 0, 3);
            PIRATE_PRESET_WATER(accents.y, "Sun reflection path", 0, 3);
            if (WaterStyleTuning::HasArtControls(look))
            {
                PIRATE_PRESET_WATER(accents.z, "Illustration strength", 0, 1);
                PIRATE_PRESET_WATER(accents.w, "Pattern scale", .25, 6);
                PIRATE_PRESET_WATER(illustration.x, "Palette strength", 0, 1);
                PIRATE_PRESET_WATER(illustration.y, "Color band hardness", 0, 1);
                PIRATE_PRESET_WATER(illustration.z, "Wave stroke strength", 0, 2);
                PIRATE_PRESET_WATER(illustration.w, "Foam graphic strength", 0, 2);
            }
            if(look==static_cast<int>(WaterRenderLook::Ghost)) {
                PIRATE_PRESET_WATER(ghostIntensity, "Glow intensity", 0, 8);
                PIRATE_PRESET_WATER(ghostWake, "Wake glow", 0, 5);
                PIRATE_PRESET_WATER(ghostImpact, "Cannon splash glow", 0, 5);
                PIRATE_PRESET_WATER(ghostExit, "Colossus emergence glow", 0, 5);
                PIRATE_PRESET_WATER(ghostDecay, "Afterglow seconds", .5f, 12);
                PIRATE_PRESET_WATER(ghostSpread, "Impact glow spread", .5f, 4);
                PIRATE_PRESET_WATER(ghostStarIntensity, "Emergence star brightness", 0, 12);
                PIRATE_PRESET_WATER(ghostStarSpacing, "Emergence star spacing (m)", .5f, 5);
                PIRATE_PRESET_WATER(ghostStarSize, "Emergence star size", .025f, .12f);
                PIRATE_PRESET_WATER(ghostStarMinPixels, "Minimum star radius (px)", 1, 4);
                PIRATE_PRESET_WATER(ghostExitVeil, "Emergence soft glow", 0, 1);
                AddColor(result,group,prefix+"ghostWakeColor","Wake glow",value.ghostWakeColor,defaults.ghostWakeColor);
                AddColor(result,group,prefix+"ghostImpactColor","Cannon glow",value.ghostImpactColor,defaults.ghostImpactColor);
                AddColor(result,group,prefix+"ghostExitColor","Colossus glow",value.ghostExitColor,defaults.ghostExitColor);
            }
#undef PIRATE_PRESET_WATER
            if (WaterStyleTuning::IsInkWash(look))
                for (const auto& control : WaterStyleTuning::inkWashControls)
                    Add(result, group, prefix + "inkWash." + control.key, control.label,
                        value.inkWash.*control.member, defaults.inkWash.*control.member,
                        control.minimum, control.maximum);
            AddColor(result, group, prefix + "bodyColor", "Water body", value.bodyColor, defaults.bodyColor);
            for (int band = 0; band < WaterStyleTuning::PaletteCount(look); ++band)
                AddColor(result, group, prefix + "palette." + std::to_string(band),
                         WaterStyleTuning::IsInkWash(look) ? WaterStyleTuning::inkPaletteNames[band] :
                             "Color band " + std::to_string(band + 1), value.palette[static_cast<std::size_t>(band)],
                         defaults.palette[static_cast<std::size_t>(band)]);
        }

        const OceanWaveTuning::Settings waveDefaults{};
        auto& wave = OceanWaveTuning::settings;
#define PIRATE_PRESET_WAVE(member, label, minimum, maximum) \
    Add(result, "Wave shape", "wave." #member, label, wave.member, waveDefaults.member, minimum, maximum)
        PIRATE_PRESET_WAVE(enabled, "Enhanced waves", 0, 1);
        PIRATE_PRESET_WAVE(alignedNormals, "Normals follow wave geometry", 0, 1);
        PIRATE_PRESET_WAVE(smoothCrestJoins, "Smooth crest joins (line fix candidate)", 0, 1);
        PIRATE_PRESET_WAVE(roundSeascapeTips, "Round Seascape long and mid crests", 0, 1);
    PIRATE_PRESET_WAVE(seascapeLongSwell, "Seascape long swell", 0, 1);
    PIRATE_PRESET_WAVE(roundLongCrests, "Round long-wave crests (candidate)", 0, 1);
        PIRATE_PRESET_WAVE(longCrestStrength, "Long-wave crest softness", 0, 2);
        PIRATE_PRESET_WAVE(longAmplitude, "Long-wave amplitude", 0, 1.5f);
        PIRATE_PRESET_WAVE(midAmplitude, "Mid-wave amplitude", 0, 1.5f);
        PIRATE_PRESET_WAVE(detailAmplitude, "Fine-wave geometry", 0, 1.5f);
        PIRATE_PRESET_WAVE(longScale, "Long-wave scale", .5f, 1.5f);
        PIRATE_PRESET_WAVE(midScale, "Mid-wave scale", .5f, 1.5f);
        PIRATE_PRESET_WAVE(detailScale, "Fine-wave scale", .75f, 1.5f);
        PIRATE_PRESET_WAVE(groupContrast, "Wave-group contrast", 0, 1.5f);
        PIRATE_PRESET_WAVE(groupScale, "Wave-group scale", .5f, 1.5f);
        PIRATE_PRESET_WAVE(directionDegrees, "Wave direction offset (degrees)", -90, 90);
        PIRATE_PRESET_WAVE(directionality, "Directional concentration", 0, 1.5f);
        PIRATE_PRESET_WAVE(crossing, "Crossing waves", 0, 1.5f);
        PIRATE_PRESET_WAVE(crestTightness, "Horizontal crest tightening", 0, 1.5f);
        PIRATE_PRESET_WAVE(crestSharpness, "Crest shoulder sharpness", 0, 1.5f);
        PIRATE_PRESET_WAVE(troughWidth, "Trough width", 0, 1.5f);
        PIRATE_PRESET_WAVE(detailDecay, "Fine-detail amplitude decay", .15f, .35f);
        PIRATE_PRESET_WAVE(speed, "Wave time multiplier", .5f, 1.5f);
        PIRATE_PRESET_WAVE(transitionSeconds, "Wave surface transition (seconds)", .25f, 3);
        PIRATE_PRESET_WAVE(macroNormalWeight, "Macro normal weight", 0, 1);
        PIRATE_PRESET_WAVE(seed, "Wave-group seed", 0, 65535);
        PIRATE_PRESET_WAVE(diagnostic, "Wave diagnostic", 0, 5);
#undef PIRATE_PRESET_WAVE

        const auto& paletteDefaults = EnvironmentPalette::defaults;
        auto& palette = EnvironmentPalette::settings;
#define PIRATE_PRESET_PALETTE(member, label)                                                                           \
    AddColor(result, "Palette", "palette." #member, label, palette.member, paletteDefaults.member)
        PIRATE_PRESET_PALETTE(skyDay, "Day sky");
        PIRATE_PRESET_PALETTE(skyHorizon, "Horizon");
        PIRATE_PRESET_PALETTE(skySunset, "Sunset sky");
        PIRATE_PRESET_PALETTE(skyNight, "Night sky");
        PIRATE_PRESET_PALETTE(fog, "Fog");
        PIRATE_PRESET_PALETTE(sun, "Sunlight");
        PIRATE_PRESET_PALETTE(seaGlint, "Sea glint");
#undef PIRATE_PRESET_PALETTE

        const std::string environmentGroup="Environment style";
        Add(result,"Cloud brush","cloudBrush.enabled","Enable cloud layout",CloudBrush::enabled,false,0,1);
        Add(result,"Cloud brush","cloudBrush.rotationSpeed","Layout rotation (deg/s)",CloudBrush::rotationSpeed,0,-2,2);
        Add(result,"Cloud brush","cloudBrush.storm","Layout lightning and thunder",CloudBrush::storm,false,0,1);
        Add(result,"Cloud brush","cloudBrush.stormInterval","Lightning interval (s)",CloudBrush::stormInterval,12,3,60);
        Add(result,"Cloud brush","cloudBrush.layer","Selected height layer",CloudBrush::activeLayer,0,0,CloudBrush::LayerCount-1);
        Add(result,"Cloud brush","cloudBrush.mode","Brush mode",CloudBrush::mode,0,0,2);
        Add(result,"Cloud brush","cloudBrush.radius","Brush radius (m)",CloudBrush::radius,180,64,1000);
        Add(result,"Cloud brush","cloudBrush.strength","Brush strength",CloudBrush::strength,.65f,0,1);
        Add(result,environmentGroup,"environment.followWater","Follow ocean look",EnvironmentStyle::followWater,true,0,1);
        Add(result,environmentGroup,"environment.original","Original environment",EnvironmentStyle::originalEnvironment,false,0,1);
        Add(result,environmentGroup,"environment.look","Independent environment look",EnvironmentStyle::independentLook,0,0,1);
        const char* environmentParts[]={"cloud","sky","air"};
        for (int i=0;i<EnvironmentStyle::PartCount;++i)
        {
            const std::string key=std::string("environment.")+environmentParts[i];
            Add(result,environmentGroup,key+".look",std::string(environmentParts[i])+" override",EnvironmentStyle::overrides[i],-1,-1,1);
            Add(result,environmentGroup,key+".strength",std::string(environmentParts[i])+" ink strength",
                EnvironmentStyle::ink.strength[i],EnvironmentStyle::inkDefaults.strength[i],0,1);
        }
        Add(result,environmentGroup,"environment.ink.reserve","Ink cloud reserve",EnvironmentStyle::ink.reserve,EnvironmentStyle::inkDefaults.reserve,0,1);
        Add(result,environmentGroup,"environment.ink.wetEdge","Ink wet edge",EnvironmentStyle::ink.wetEdge,EnvironmentStyle::inkDefaults.wetEdge,0,1);
        Add(result,environmentGroup,"environment.ink.pigment","Ink cloud pigment",EnvironmentStyle::ink.pigment,EnvironmentStyle::inkDefaults.pigment,0,1);

        const RenderSampling::Settings samplingDefaults{};
        auto& sampling = RenderSampling::settings;
#define PIRATE_PRESET_SAMPLING(member, label, minimum, maximum)                                                        \
    Add(result, "Sampling / LOD", "sampling." #member, label, sampling.member, samplingDefaults.member, minimum,       \
        maximum)
        // Zero means automatic; the Apply validator rejects the gaps 1..3.
        PIRATE_PRESET_SAMPLING(oceanReflectionSteps, "Ocean reflection steps (0 automatic)", 0, 64);
        PIRATE_PRESET_SAMPLING(cloudViewPercent, "Cloud view density (%)", 50, 200);
        PIRATE_PRESET_SAMPLING(cloudLightPercent, "Cloud light density (%)", 50, 200);
        PIRATE_PRESET_SAMPLING(fogScatterSteps, "Fog scattering steps (0 automatic)", 0, 64);
        PIRATE_PRESET_SAMPLING(oceanTessellationCap, "Ordinary sea tessellation cap (0 automatic)", 0, 16);
        PIRATE_PRESET_SAMPLING(oceanLodDistanceScale, "Sea LOD distance scale", .5, 2);
        PIRATE_PRESET_SAMPLING(wakeTessellationCap, "Wake tessellation cap (0 automatic)", 0, 16);
        PIRATE_PRESET_SAMPLING(giantTessellationCap, "Giant focus tessellation cap (0 automatic)", 0, 16);
        PIRATE_PRESET_SAMPLING(shipEdgeTessellationCap, "Ship edge tessellation cap (0 automatic)", 0, 16);
        PIRATE_PRESET_SAMPLING(cloudMaxDistance, "Volume cloud maximum distance", 800, 3000);
        PIRATE_PRESET_SAMPLING(cloudFadeStart, "Volume cloud fade start", 0, 2900);
        PIRATE_PRESET_SAMPLING(cloudNearMiddleSplit, "Cloud near / middle distance", 100, 2900);
        PIRATE_PRESET_SAMPLING(cloudMiddleFarSplit, "Cloud middle / far distance", 200, 3000);
        PIRATE_PRESET_SAMPLING(cloudLodTransitionWidth, "Cloud detail transition width", 20, 200);
        PIRATE_PRESET_SAMPLING(cloudNoiseLodBias, "Cloud noise LOD bias", -1, 2);
        PIRATE_PRESET_SAMPLING(cirrusMaxDistance, "High cirrus maximum distance", 1000, 5000);
        PIRATE_PRESET_SAMPLING(cirrusFadeStart, "High cirrus fade start", 0, 4900);
#undef PIRATE_PRESET_SAMPLING
        Add(result,"Clouds",CirrocumulusKey,"High cirrocumulus",g_game.debugCloudCirrocumulus,true,0,1);
        Add(result,"Clouds",MetricAltitudeKey,"Physical cloud altitudes",g_game.debugCloudMetricAltitude,true,0,1);
        Add(result,"Clouds",CloudVisibilityKey,"Cloud visibility optimization",g_game.debugCloudVisibilityOptimization,true,0,1);

        const CloudMaterial::Constants cloudDefaults{};
        auto& cloud = CloudMaterial::settings;
#define PIRATE_PRESET_CLOUD(member, label, minimum, maximum)                                                           \
    Add(result, "Cloud material", "cloudMaterial." #member, label, cloud.member, cloudDefaults.member, minimum, maximum)
        PIRATE_PRESET_CLOUD(shape0.x, "Base shape bias", -.15, .15);
        PIRATE_PRESET_CLOUD(shape0.y, "Base shape contrast", .5, 1.5);
        PIRATE_PRESET_CLOUD(shape0.z, "Cloud wisp evolution speed", 0, 3);
        PIRATE_PRESET_CLOUD(shape0.w, "Edge breakup", 0, 2);
        PIRATE_PRESET_CLOUD(shape1.x, "Erosion bias", -.25, .25);
        PIRATE_PRESET_CLOUD(shape1.y, "Erosion strength", 0, 2);
        PIRATE_PRESET_CLOUD(shape1.z, "Cloud density", 0, 2);
        PIRATE_PRESET_CLOUD(shape1.w, "Cloud edge detail size", .25, 4);
        PIRATE_PRESET_CLOUD(lighting.x, "Sun shadow depth", .25, 2);
        PIRATE_PRESET_CLOUD(lighting.y, "Ambient fill", 0, 2);
        PIRATE_PRESET_CLOUD(lighting.z, "Multiple scattering fill", 0, 2);
        PIRATE_PRESET_CLOUD(lighting.w, "Rim focus", .5, 1.1);
        PIRATE_PRESET_CLOUD(lightning.x, "Lightning core brightness", 0, 2);
        PIRATE_PRESET_CLOUD(lightning.y, "Lightning cloud fill", 0, 2);
        PIRATE_PRESET_CLOUD(unifiedGeometry.x, "Cloud height range", 80, 800);
        PIRATE_PRESET_CLOUD(unifiedGeometry.y, "Cloud horizontal scale", 300, 4000);
        PIRATE_PRESET_CLOUD(unifiedGeometry.z, "Altitude variation", 0, 1);
        PIRATE_PRESET_CLOUD(unifiedGeometry.w, "Dry cloud thickness", 0.08, 0.5);
        PIRATE_PRESET_CLOUD(unifiedHumidity.x, "Humidity transition start", 0, 0.98);
        PIRATE_PRESET_CLOUD(unifiedHumidity.y, "Humidity transition end", 0.01, 1);
        PIRATE_PRESET_CLOUD(unifiedHumidity.z, "Wet cloud thickness", 0.3, 0.95);
        PIRATE_PRESET_CLOUD(unifiedHumidity.w, "Wet cloud filling", 0, 1);
        PIRATE_PRESET_CLOUD(unifiedShape.x, "Upper cloud amount", 0, 1);
        PIRATE_PRESET_CLOUD(unifiedShape.y, "Dry height separation", 0, 0.65);
        PIRATE_PRESET_CLOUD(unifiedShape.z, "Cloud edge softness", 0.02, 0.3);
        PIRATE_PRESET_CLOUD(unifiedShape.w, "Cloud edge relief", 0, 0.3);
        PIRATE_PRESET_CLOUD(variant.y, "Height-dependent erosion", 0, 1);
        PIRATE_PRESET_CLOUD(variant.z, "Thin wisp retention", 0, 1);
        PIRATE_PRESET_CLOUD(variant.w, "Cloud bottom occlusion", 0, 1);
#undef PIRATE_PRESET_CLOUD
        AddColor(result, "Cloud material", "cloudMaterial.tint", "Normal cloud tint", cloud.tint, cloudDefaults.tint,
                 2);
        AddColor(result, "Cloud material", "cloudMaterial.stormTint", "Storm cloud tint", cloud.stormTint,
                 cloudDefaults.stormTint, 2);

#define PIRATE_PRESET_CLOUD(member, label, minimum, maximum)                                                           \
    Add(result, "Legacy cloud material", "cloudMaterial." #member, label, cloud.member, cloudDefaults.member, minimum, maximum)
        PIRATE_PRESET_CLOUD(legacyShape0.x, "Base shape bias", -.15, .15);
        PIRATE_PRESET_CLOUD(legacyShape0.y, "Base shape contrast", .5, 1.5);
        PIRATE_PRESET_CLOUD(legacyShape0.z, "Lobe detail strength", 0, 2);
        PIRATE_PRESET_CLOUD(legacyShape0.w, "Edge breakup", 0, 2);
        PIRATE_PRESET_CLOUD(legacyShape1.x, "Erosion bias", -.25, .25);
        PIRATE_PRESET_CLOUD(legacyShape1.y, "Erosion strength", 0, 2);
        PIRATE_PRESET_CLOUD(legacyShape1.z, "Cloud density", 0, 2);
        PIRATE_PRESET_CLOUD(legacyShape1.w, "Edge detail size", .5, 2);
        PIRATE_PRESET_CLOUD(legacyLighting.x, "Sun shadow depth", .25, 2);
        PIRATE_PRESET_CLOUD(legacyLighting.y, "Ambient fill", 0, 2);
        PIRATE_PRESET_CLOUD(legacyLighting.z, "Multiple scattering fill", 0, 2);
        PIRATE_PRESET_CLOUD(legacyLighting.w, "Rim focus", .5, 1.1);
        PIRATE_PRESET_CLOUD(legacyLightning.x, "Lightning core brightness", 0, 2);
        PIRATE_PRESET_CLOUD(legacyLightning.y, "Lightning cloud fill", 0, 2);
        Add(result, "Legacy cloud material", "cloudMaterial.legacyLightning.z", "Medium cloud groups", cloud.legacyLightning.z,
            cloudDefaults.legacyLightning.z, 0, 1, Kind::Boolean);
        Add(result, "Legacy cloud material", "cloudMaterial.middleLayer.x", "Middle cloud layer", cloud.middleLayer.x,
            cloudDefaults.middleLayer.x, 0, 1, Kind::Boolean);
        PIRATE_PRESET_CLOUD(middleLayer.y, "Middle cloud base height", 240, 390);
        PIRATE_PRESET_CLOUD(middleLayer.z, "Middle cloud height range", 24, 360);
        PIRATE_PRESET_CLOUD(middleLayer.w, "Middle cloud amount", 0, 1);
        Add(result, "Legacy cloud material", "cloudMaterial.middleShape.x", "Middle type (0 auto / 1 cumulus / 2 stratus)",
            cloud.middleShape.x, cloudDefaults.middleShape.x, 0, 2, Kind::Integer);
        PIRATE_PRESET_CLOUD(middleShape.y, "Middle cloud density", 0, 1.5);
        PIRATE_PRESET_CLOUD(middleShape.z, "Middle cloud group size", .5, 2);
        Add(result, "Legacy cloud material", "cloudMaterial.middleLighting0.x", "Middle legacyLighting enhancement",
            cloud.middleLighting0.x, cloudDefaults.middleLighting0.x, 0, 1, Kind::Boolean);
        PIRATE_PRESET_CLOUD(middleLighting0.y, "Middle legacyLighting enhancement strength", 0, 1);
        PIRATE_PRESET_CLOUD(middleLighting0.z, "Middle self-shadow depth", .25, 2);
        PIRATE_PRESET_CLOUD(middleLighting0.w, "Middle internal scattering", 0, 2);
        PIRATE_PRESET_CLOUD(middleLighting1.x, "Middle sky ambient fill", 0, 2);
        PIRATE_PRESET_CLOUD(middleLighting1.y, "Middle lobe relief", 0, 1);
        PIRATE_PRESET_CLOUD(middleLighting1.z, "Middle forward lobe weight", 0, 1);
        PIRATE_PRESET_CLOUD(middleLighting1.w, "Middle near-light sampling preference", 0, 1);
        PIRATE_PRESET_CLOUD(middleLighting2.x, "Middle scattering order weight", 0, .8);
        PIRATE_PRESET_CLOUD(middleLighting2.y, "Middle scattering order decay", .1, 1);
        PIRATE_PRESET_CLOUD(middleLighting2.z, "Middle forward phase anisotropy", .1, .85);
        PIRATE_PRESET_CLOUD(middleLighting2.w, "Middle backward phase anisotropy", -.5, 0);
        Add(result, "Legacy cloud material", "cloudMaterial.middleDetail0.x", "Middle shape enhancement",
            cloud.middleDetail0.x, cloudDefaults.middleDetail0.x, 0, 1, Kind::Boolean);
        PIRATE_PRESET_CLOUD(middleDetail0.y, "Middle shape enhancement strength", 0, 1);
        PIRATE_PRESET_CLOUD(middleDetail0.z, "Middle primary lobe width", .7, 1);
        PIRATE_PRESET_CLOUD(middleDetail0.w, "Middle vertical lobe separation", 1, 2);
        PIRATE_PRESET_CLOUD(middleDetail1.x, "Middle broad shape amplitude", 0, 1);
        PIRATE_PRESET_CLOUD(middleDetail1.y, "Middle edge breakup", 0, 1.5);
        PIRATE_PRESET_CLOUD(middleDetail1.z, "Middle edge detail size", .5, 2);
        PIRATE_PRESET_CLOUD(middleDetail1.w, "Middle edge erosion", 0, 2);
#undef PIRATE_PRESET_CLOUD
        AddColor(result, "Legacy cloud material", "cloudMaterial.legacyTint", "Normal cloud legacyTint", cloud.legacyTint, cloudDefaults.legacyTint,
                 2);
        AddColor(result, "Legacy cloud material", "cloudMaterial.legacyStormTint", "Storm cloud legacyTint", cloud.legacyStormTint,
                 cloudDefaults.legacyStormTint, 2);

        Add(result,"Cloud material","cloudMaterial.variant.x","Cloud algorithm (-1 tower cumulus / 0 unified / 1 legacy)",
            cloud.variant.x,cloudDefaults.variant.x,-1,1,Kind::Integer);

        const PirateGraphics::ShowcaseSettings showcaseDefaults{};
        auto& showcase = PirateGraphics::showcase;
#define PIRATE_PRESET_SHOWCASE_BOOL(member, label)                                                                     \
    Add(result, "Showcase", "showcase." #member, label, showcase.member, showcaseDefaults.member, 0, 1)
#define PIRATE_PRESET_SHOWCASE_NUMBER(member, label, minimum, maximum)                                                 \
    Add(result, "Showcase", "showcase." #member, label, showcase.member, showcaseDefaults.member, minimum, maximum)
        PIRATE_PRESET_SHOWCASE_BOOL(ownShip, "Own ship + attachments");
        PIRATE_PRESET_SHOWCASE_BOOL(otherShips, "Other ships");
        PIRATE_PRESET_SHOWCASE_BOOL(actors, "Captain / boarding crew");
        PIRATE_PRESET_SHOWCASE_BOOL(foliage, "Foliage");
        PIRATE_PRESET_SHOWCASE_BOOL(authoredBuildings, "Authored buildings");
        PIRATE_PRESET_SHOWCASE_BOOL(staticScene, "Static world source lists");
        PIRATE_PRESET_SHOWCASE_BOOL(dynamicScene, "Dynamic opaque source list");
        PIRATE_PRESET_SHOWCASE_BOOL(water, "Draw ocean");
        PIRATE_PRESET_SHOWCASE_BOOL(particles, "Particle meshes");
        PIRATE_PRESET_SHOWCASE_BOOL(glass, "Authored glass");
        PIRATE_PRESET_SHOWCASE_BOOL(shadows, "Shadow pass");
        PIRATE_PRESET_SHOWCASE_BOOL(reflections, "Reflection pass");
        PIRATE_PRESET_SHOWCASE_BOOL(wakeMaps, "Update wake maps");
        PIRATE_PRESET_SHOWCASE_BOOL(shoreline, "Shoreline draw");
        PIRATE_PRESET_SHOWCASE_BOOL(atmosphere, "Atmosphere / cloud composition");
        PIRATE_PRESET_SHOWCASE_BOOL(oceanCrestFoam, "Wave crest foam");
        PIRATE_PRESET_SHOWCASE_BOOL(oceanResidualFoam, "Residual sea foam");
        PIRATE_PRESET_SHOWCASE_BOOL(oceanCrestLace, "Crest edge foam");
        PIRATE_PRESET_SHOWCASE_BOOL(crestAlignment, "Aligned crest geometry / transmission / caps");
        PIRATE_PRESET_SHOWCASE_BOOL(crestUnifiedAppearance, "Unified crest color / foam scale");
        PIRATE_PRESET_SHOWCASE_NUMBER(crestDiagnostic, "Crest diagnostic", 0, 3);
        PIRATE_PRESET_SHOWCASE_BOOL(oceanCrestSpray, "Crest spray");
        PIRATE_PRESET_SHOWCASE_BOOL(oceanSpindrift, "Wind-blown spindrift");
        PIRATE_PRESET_SHOWCASE_NUMBER(crestSprayDensity, "Crest spray density", 0, 6);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestSpraySize, "Crest spray size", .25, 3);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestSprayLifetime, "Crest spray lifetime", .4, 2);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestSprayWind, "Crest spray wind drift", 0, 2);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestSpraySensitivity, "Crest spray emission sensitivity", 0, 1);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestSprayOpacity, "Crest spray opacity", 0, 2);
        PIRATE_PRESET_SHOWCASE_BOOL(crestCompositeBreaking, "Composite-wave crest breaking");
        PIRATE_PRESET_SHOWCASE_NUMBER(crestBreakingSlope, "Breaking slope threshold", .02, .60);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestCompressionResponse, "Crest compression response", 0, 1);
        PIRATE_PRESET_SHOWCASE_NUMBER(crestForwardRatio, "Forward crest-jet share", 0, 1);
        PIRATE_PRESET_SHOWCASE_BOOL(fog, "Depth fog");
        PIRATE_PRESET_SHOWCASE_BOOL(directLight, "Solid direct sunlight");
        PIRATE_PRESET_SHOWCASE_BOOL(ambientLight, "Solid ambient light");
        PIRATE_PRESET_SHOWCASE_BOOL(localLights, "Realtime local lights");
        PIRATE_PRESET_SHOWCASE_BOOL(bakedLighting, "Baked town lighting");
        PIRATE_PRESET_SHOWCASE_BOOL(clouds, "Cloud volume");
        PIRATE_PRESET_SHOWCASE_BOOL(wind, "Wind stroke draw");
        PIRATE_PRESET_SHOWCASE_BOOL(fire, "Volumetric fire");
        PIRATE_PRESET_SHOWCASE_BOOL(viewmodel, "First-person equipment");
        PIRATE_PRESET_SHOWCASE_BOOL(hud, "Game HUD");
        PIRATE_PRESET_SHOWCASE_BOOL(wireframe, "Solid-mesh wireframe");
        PIRATE_PRESET_SHOWCASE_BOOL(waterWireframe, "Water wireframe");
        PIRATE_PRESET_SHOWCASE_BOOL(cullBackFaces, "Back-face culling");
        PIRATE_PRESET_SHOWCASE_BOOL(waterShading, "Water pixel shading");
        PIRATE_PRESET_SHOWCASE_NUMBER(meshView, "Solid pixel shader", 0, 3);
        PIRATE_PRESET_SHOWCASE_NUMBER(screenView, "Fullscreen output", 0, 5);
        PIRATE_PRESET_SHOWCASE_NUMBER(tessellation, "Tessellation stages", 0, 2);
        PIRATE_PRESET_SHOWCASE_NUMBER(tessFactor, "Fixed tessellation factor", 1, 32);
        PIRATE_PRESET_SHOWCASE_NUMBER(displacement, "Geometry displacement", 0, 2);
        PIRATE_PRESET_SHOWCASE_NUMBER(exposure, "Exposure (EV)", -5, 5);
        PIRATE_PRESET_SHOWCASE_NUMBER(gamma, "Gamma", .25, 3);
        PIRATE_PRESET_SHOWCASE_NUMBER(saturation, "Saturation", 0, 2);
#undef PIRATE_PRESET_SHOWCASE_BOOL
#undef PIRATE_PRESET_SHOWCASE_NUMBER

        const ShipLanternTuning::Settings shipLampDefaults{};
        auto& shipLamps=ShipLanternTuning::settings;
        Add(result, "Ship lanterns", "shipLamps.intensity", "Ship lamp brightness", shipLamps.intensity,
            shipLampDefaults.intensity, 0.0f, ShipLanternTuning::kMaxIntensity);
        Add(result, "Ship lanterns", "shipLamps.swingEnabled", "Bow lantern swing", shipLamps.swingEnabled,
            shipLampDefaults.swingEnabled, 0, 1);
        Add(result, "Ship lanterns", "shipLamps.swingDegrees", "Bow swing amplitude (degrees)", shipLamps.swingDegrees,
            shipLampDefaults.swingDegrees, 0.0f, 24.0f);
        Add(result, "Ship lanterns", "shipLamps.swingSpeed", "Bow swing speed", shipLamps.swingSpeed,
            shipLampDefaults.swingSpeed, .25f, 2.0f);

        // Game-owned fields use their authored scalar defaults. Constructing a
        // GameState solely to obtain defaults would allocate unrelated runtime data.
#define PIRATE_PRESET_GAME(group, member, label, defaultValue, minimum, maximum)                                       \
    Add(result, group, "game." #member, label, g_game.member, defaultValue, minimum, maximum)
#define PIRATE_PRESET_GAME_BOOL(group, member, label, defaultValue)                                                    \
    PIRATE_PRESET_GAME(group, member, label, defaultValue, 0, 1)
        PIRATE_PRESET_GAME_BOOL("Lighting", debugSceneLightingEnabled, "Scene lighting", true);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugSceneShadowsEnabled, "Directional shadows", true);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugPbrMaterialsEnabled, "PBR materials", true);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugMaterialWearEnabled, "Material wear", true);
        PIRATE_PRESET_GAME("Lighting", debugNightDarkness, "Night darkness", 1.0f, .1f, 4.0f);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugStylizedEdgesEnabled, "Stylized edges", false);
        PIRATE_PRESET_GAME("Lighting", debugStylizedEdgeStrength, "Edge strength", 1.0f, 0, 2.5f);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugStylizedConvexLightEnabled, "Convex highlights", true);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugStylizedConcaveDarkEnabled, "Concave darkening", true);
        PIRATE_PRESET_GAME_BOOL("Lighting", debugFireBloomEnabled, "Fire bloom", true);
        PIRATE_PRESET_GAME("Lighting", debugFireBloomStrength, "Fire bloom strength", .08f, 0, 5);

        PIRATE_PRESET_GAME("Ocean", debugWaterRenderLook,
                           "Water style (0 physical / 1 cinematic / 2 painterly / 3 graphic / 4 cel / 5 woodcut / 6 ghost)",
                           static_cast<int>(WaterRenderLook::Cinematic), 0, kWaterRenderLookCount - 1);
        PIRATE_PRESET_GAME("Ocean", debugOceanQuality, "Ocean quality (0 High / 1 Medium / 2 Low)", kOceanQualityHigh,
                           0, 2);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugSunGlintEnabled, "Sun glint", true);
        PIRATE_PRESET_GAME("Ocean", debugSunGlintIntensity, "Glint intensity", 1.0f, 0, 10);
        PIRATE_PRESET_GAME("Ocean", debugSunGlintPath, "Glint path multiplier", 1.0f, 0, 3);
        PIRATE_PRESET_GAME("Ocean", debugSunGlintSparkle, "Glint sparkle multiplier", 1.0f, 0, 3);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShorelineEnabled, "Shoreline", true);
        PIRATE_PRESET_GAME("Ocean", debugShorelineRunup, "Shoreline run-up", 1.0f, 0, 10);
        PIRATE_PRESET_GAME("Ocean", debugShorelineSpeed, "Shoreline speed", 1.0f, 0, 3);
        PIRATE_PRESET_GAME("Ocean", debugShorelineFoam, "Shoreline foam", 1.0f, 0, 3);
        PIRATE_PRESET_GAME("Ocean", debugShorelineWet, "Shoreline wetness", 1.0f, 0, 3);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipWakeEmissionEnabled, "Wake source emission", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugStormWakeDisabled, "Disable ship trails in storms", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipWakeMapFrozen, "Freeze wake history", false);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipWakeWaveFieldEnabled, "Wake wave field", true);
        Add(result, "Ocean", "wake.cannonRippleBudget", "Cannon ripple budget (trial)", ShipWake::cannonRippleBudgetEnabled, false, 0, 1);
        Add(result, "Ocean", "water.navalReflectionBreakup", "Naval reflection breakup (trial)", PirateGraphics::navalReflectionBreakupEnabled, false, 0, 1);
        Add(result, "Ocean", "water.warshipReflectionLod", "Warship reflection LOD", PirateGraphics::warshipReflectionLodEnabled, PirateGraphics::kWarshipReflectionLodDefault, 0, 1);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugWaterPatchCullingEnabled, "Cull offscreen sea patches", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugWaterEmptyWakePageCullingEnabled, "Cull empty offscreen far-wake pages",
                                true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugGiantHighCameraWaterLod, "Camera distance / height sea LOD", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugDynamicWakeFoamEnabled, "Dynamic wake foam", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipSprayEnabled, "Ship spray", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipBowSheets, "Bow water sheets", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipBowDroplets, "Bow jets / droplets", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipBowMist, "Ship wind mist", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipWaterlineMist, "Waterline mist", true);
        PIRATE_PRESET_GAME("Ocean", debugShipBowSprayLift, "Bow spray lift (new births)", .80f, .1f, 2);
        PIRATE_PRESET_GAME("Ocean", debugShipMistDensity, "Ship mist density (new births)", .30f, 0, 4);
        PIRATE_PRESET_GAME("Ocean", debugShipBowMistOpacity, "Ship mist opacity", .40f, 0, 2);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipSplashImpacts, "Ship re-entry events", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipSplashDeposit, "Ship splash wake deposits", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugShipHullContactFoamEnabled, "Hull contact foam (legacy preset field)", true);
        PIRATE_PRESET_GAME_BOOL("Ocean", debugAllShipWhiteDisabled, "Inspect water without ship foam", false);
        PIRATE_PRESET_GAME("Ocean", debugWakeFoamView, "Wake foam diagnostic",
                           static_cast<int>(WakeFoamDebugView::Combined), 0, kWakeFoamDebugViewCount - 1);
        Add(result, "Ocean", "wake.cullFarCoveredByNear", "Cull redundant far wake",
            ShipWakeRender::cullFarCoveredByNear, ShipWakeRender::kCullFarCoveredByNearDefault, 0, 1);
        Add(result, "Ocean", "wake.mrtSplitEnabled", "Wake grouping", ShipWakeRender::mrtSplitEnabled, true, 0, 1);
        Add(result, "Ocean", "wake.mrtAppendMasksEnabled", "Wake classification reuse", ShipWakeRender::mrtAppendMasksEnabled, true, 0, 1);
        Add(result, "Ocean", "contacts.pairIndexEnabled", "Sea colossus contact index", PirateColossusTest::Contacts::pairIndexEnabled, true, 0, 1);
        Add(result, "Ocean", "sky.waterDirectionsEnabled", "Sky glow water directions", PirateSkyRavager::Effects::waterDirectionsEnabled, true, 0, 1);
        Add(result, "Ocean", "sky.fftScopeReuseEnabled", "Sky bubble FFT reuse", FftOceanScopedReuse::enabled, true, 0, 1);
        Add(result, "Ocean", "water.convergedGerstnerReuse", "Converged water query reuse", OceanQuery::ConvergedGerstner::enabled, true, 0, 1);

        Add(result, "Ocean", "water.mainSeaRequested", "Skip hidden sea shading", WaterOccludedPixel::mainSeaRequested,
            true, 0, 1);
        Add(result, "Ocean", "ocean.showContacts", "Hull / water contact markers", OceanQuery::showContacts, false, 0,
            1);

        PIRATE_PRESET_GAME_BOOL("Clouds", debugVolumetricCloudsEnabled, "Volumetric clouds", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudTemporalEnabled, "Cloud temporal reconstruction", true);
        PIRATE_PRESET_GAME("Clouds", debugCloudQuality, "Cloud quality (0 Low / 1 Medium / 2 High)", 2, 0, 2);
        PIRATE_PRESET_GAME("Clouds", debugCloudDevelopment, "Cloud rendering (0 legacy / 1 shape / 2 light / 3 both)",
                           3, 0, 3);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudContinuousDistance, "Continuous distant clouds", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudEdgeAA, "Cloud contour AA", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudCutReconstructionCandidate, "Cloud cut reconstruction", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudSingleNativeSample, "Single native cloud sample", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudBeamReconstruction, "Fresh beam reconstruction", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudLayoutEmptySkip, "Trace-only layout skip", false);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudLobeDetail, "Cloud lobe detail", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudCirrusRework, "Layered cirrus", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudStormRework, "Storm vertical structure", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudStormDepthLimit, "Storm without extra thickness", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudStormTopTrim, "Lower storm cloud tops", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudBankAltitude, "Cloud bank altitude variation", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudBankHeightSpread, "Cloud bank height spread", true);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudLightningEnabled, "Cloud lightning", true);
        PIRATE_PRESET_GAME("Clouds", debugCloudLightningDensity, "Lightning density (3 = 100%)", 3.0f, 0, 3);
        PIRATE_PRESET_GAME("Clouds", debugCloudMorphologyView, "Cloud morphology diagnostic", 0, 0, 5);
        PIRATE_PRESET_GAME("Clouds", debugCloudDiagnosticView, "Cloud diagnostic", 0, 0, 15);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudUnErodedBody, "Cloud uneroded body diagnostic", false);
        PIRATE_PRESET_GAME_BOOL("Clouds", debugCloudRawAtmosphere, "Raw atmosphere diagnostic", false);
        Add(result, "Clouds", "cloud.resolutionOverride", "Cloud resolution (0 production / 1 full / 2 half)",
            CloudComparison::resolutionOverride, 0, 0, 2);

        PIRATE_PRESET_GAME_BOOL("Wind", debugWindVisualsEnabled, "Wind visuals", true);
        PIRATE_PRESET_GAME_BOOL("Wind", debugWindVisualAnimationPaused, "Pause stroke motion", false);
        PIRATE_PRESET_GAME("Wind", debugWindVisualDensity, "Wind stroke density", .55f, 0, 3);
        PIRATE_PRESET_GAME("Wind", debugWindVisualSpeed, "Wind stroke speed", 1.0f, 0, 3);

        const ShipStormRig::Controls rigDefaults{};
        auto& rig = ShipStormRig::controls;
#define PIRATE_PRESET_RIG(member, label, minimum, maximum)                                                             \
    Add(result, "Ship rig", "rig." #member, label, rig.member, rigDefaults.member, minimum, maximum)
        PIRATE_PRESET_RIG(enabled, "Ship wind motion", 0, 1);
        PIRATE_PRESET_RIG(sails, "Sail motion", 0, 1);
        PIRATE_PRESET_RIG(ropes, "Rope motion", 0, 1);
        PIRATE_PRESET_RIG(freeze, "Freeze ship wind motion", 0, 1);
        PIRATE_PRESET_RIG(showBindings, "Show rig binding weights", 0, 1);
        PIRATE_PRESET_RIG(belly, "Sail belly motion", 0, 2);
        PIRATE_PRESET_RIG(edges, "Sail edge flutter", 0, 2);
        PIRATE_PRESET_RIG(tight, "Taut rope vibration", 0, 2);
        PIRATE_PRESET_RIG(loose, "Loose rope swing", 0, 2);
        PIRATE_PRESET_RIG(responseSpeed, "Wind response speed", .25, 3);
        PIRATE_PRESET_RIG(settlingDamping, "Motion settling damping", .25, 3);
#undef PIRATE_PRESET_RIG

        Add(result, "Presentation", "workbench.dx11VerticalSync", "Vertical sync",
            PirateGraphics::workbench.dx11VerticalSync, true, 0, 1);
        Add(result, "Presentation", "workbench.cloudSharedNativeTrace", "Cloud shared native trace",
            PirateGraphics::workbench.cloudSharedNativeTrace, true, 0, 1);
        Add(result, "Weather", "workbench.freezeDaylight", "Freeze daylight clock",
            PirateGraphics::workbench.freezeDaylight, false, 0, 1);
        PIRATE_PRESET_GAME_BOOL("Weather", debugCloudDiagnosticFrozen, "Freeze world / cloud motion", false);
        PIRATE_PRESET_GAME("Weather", debugWeatherPreset, "Weather preset", 0, 0, kDebugWeatherPresetCount - 1);
        PIRATE_PRESET_GAME_BOOL("Weather", debugWeatherManual, "Manual weather percentages", false);
        PIRATE_PRESET_GAME("Weather", debugWeatherTimeOfDay, "Manual time of day (fraction)", .50f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherCloudCover, "Manual cloud amount", .08f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherRain, "Manual rain", 0.0f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherFog, "Manual fog", .03f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherWind, "Manual wind", .22f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherStorm, "Manual storm strength", 0.0f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherMoisture, "Manual humidity", .36f, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugWeatherTimeOffset, "Daylight offset (seconds)", 0.0f, -31536000.0,
                           31536000.0);
        PIRATE_PRESET_GAME("Weather", debugFogProfile, "Fog profile (0 lite / 1 heavy / 2 thin)", 1, 0, 2);
        Add(result, "Weather", MarineFogKey, "Layered sea fog", g_game.debugMarineFogRefresh, true, 0, 1);
        PIRATE_PRESET_GAME("Weather", debugSunsetFxQuality, "Sunset / fog quality", 1, 0, 2);
        PIRATE_PRESET_GAME_BOOL("Weather", debugVolumetricLightEnabled, "Volumetric fog light", true);
        PIRATE_PRESET_GAME("Weather", debugWeatherFieldView, "Weather field diagnostic", 0, 0, 4);
#undef PIRATE_PRESET_GAME_BOOL
#undef PIRATE_PRESET_GAME

        auto& rain = PirateRainVisual::settings;
        const auto& rainDefaults = PirateRainVisual::defaults;
#define PIRATE_PRESET_RAIN(group, member, label, minimum, maximum) \
    Add(result, group, "rain." #member, label, rain.member, rainDefaults.member, minimum, maximum)
        PIRATE_PRESET_RAIN("Rain / Downpour", downpourEnabled, "倾盆雨增强", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Downpour", downpourBoost, "强降雨密度倍率", 1, 12);
        PIRATE_PRESET_RAIN("Rain / Downpour", downpourStart, "增强起始雨量", 0, .8);
        PIRATE_PRESET_RAIN("Rain / Downpour", coverageScale, "雨场水平范围倍率", .5, 1.5);
        PIRATE_PRESET_RAIN("Rain / Downpour", volumeHeight, "雨场垂直覆盖", 8, 60);
        PIRATE_PRESET_RAIN("Rain / Downpour", minimumPixelWidth, "雨丝最小像素宽度", 0, 3);
        PIRATE_PRESET_RAIN("Rain / Downpour", rainBrightness, "雨丝亮度倍率", 0, 3);
        PIRATE_PRESET_RAIN("Rain / Veil", farVeilEnabled, "远处雨幕启用", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Veil", farVeilStrength, "远处雨幕可见度", 0, 3);
        PIRATE_PRESET_RAIN("Rain / Veil", farVeilWidth, "远处雨幕宽度倍率", 1, 6);
        PIRATE_PRESET_RAIN("Rain / Airborne", airborneEnabled, "空中雨启用", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Airborne", rainDensity, "雨丝总密度", 0, 4);
        PIRATE_PRESET_RAIN("Rain / Airborne", rainOpacity, "雨丝可见度", 0, 4);
        PIRATE_PRESET_RAIN("Rain / Airborne", rainWidth, "雨丝宽度", .25, 2);
        PIRATE_PRESET_RAIN("Rain / Airborne", rainSpeed, "雨滴速度", .5, 2);
        PIRATE_PRESET_RAIN("Rain / Airborne", rainTrail, "拖影时间倍率", .2, 2);
        PIRATE_PRESET_RAIN("Rain / Airborne", rainWind, "风响应", 0, 2);
        for (int layer = 0; layer < 3; ++layer)
            Add(result, "Rain / Airborne", "rain.layerDensity." + std::to_string(layer),
                layer == 0 ? "近层密度" : layer == 1 ? "中层密度" : "远层密度",
                rain.layerDensity[layer], rainDefaults.layerDensity[layer], 0, 2);
        PIRATE_PRESET_RAIN("Rain / Impacts", impactsEnabled, "落点水花启用", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Impacts", impactDensity, "水花密度", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Impacts", impactSize, "水花尺寸", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Impacts", impactHeight, "水花喷出高度倍率", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Impacts", impactOpacity, "水花可见度", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Surface", oceanRipplesEnabled, "海面雨纹启用", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Surface", oceanRippleStrength, "海面雨纹强度", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Surface", puddleRipplesEnabled, "积水雨纹启用", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Surface", puddleRippleStrength, "积水雨纹强度", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Surface", rippleHeight, "雨纹法线高度", 0, .001);
        PIRATE_PRESET_RAIN("Rain / Surface", rippleRadius, "雨纹半径倍率", .5, 1.1);
        PIRATE_PRESET_RAIN("Rain / Surface", rippleLifetime, "雨纹寿命倍率", .5, 2);
        PIRATE_PRESET_RAIN("Rain / Film", runoffEnabled, "水膜流痕启用", 0, 1);
        PIRATE_PRESET_RAIN("Rain / Film", runoffStrength, "水膜流痕强度", 0, 2);
        PIRATE_PRESET_RAIN("Rain / Film", runoffSpeed, "水膜流痕速度", 0, 2);
#undef PIRATE_PRESET_RAIN

        const PirateGraphics::ShowcaseCamera cameraDefaults{};
        auto& camera = PirateGraphics::flyCamera;
        Add(result, "Camera", "camera.fov", "Camera FOV (degrees)", camera.pose.fov, cameraDefaults.pose.fov, 15, 120);
        Add(result, "Camera", "camera.speed", "Free camera speed", camera.speed, cameraDefaults.speed, .1f, 200);
        Add(result, "Camera", "camera.nearClip", "Near clip", camera.nearClip, cameraDefaults.nearClip, .01f, 2);
        Add(result, "Camera", "camera.farClip", "Far clip", camera.farClip, cameraDefaults.farClip, 50, 4000);

        Add(result, "Diagnostics", "workbench.buffer", "Preview buffer", PirateGraphics::workbench.buffer, 0, 0, 11);
        Add(result, "Diagnostics", "workbench.channel", "Preview channel", PirateGraphics::workbench.channel, 0, 0, 4);
        Add(result, "Diagnostics", "workbench.cascade", "Preview shadow cascade", PirateGraphics::workbench.cascade, 0,
            0, 2);
        return result;
    }();
    return fields;
}
} // namespace PirateGraphicsPresets
