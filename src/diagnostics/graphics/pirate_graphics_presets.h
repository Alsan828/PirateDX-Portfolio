#pragma once

#include "pirate_graphics_parameter_registry.h"
#include "pirate_graphics_preset_storage.h"
#include "gameplay/environment/pirate_ocean_wave_motion.h"
#include "rendering/water/pirate_ocean_crest_translucency.h"
#include "rendering/effects/pirate_lens_flare_settings.h"
#include <array>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <vector>

#include "gameplay/runtime/pirate_voyage_runtime.h"

namespace PirateGraphicsPresets
{
struct Snapshot : std::vector<double>
{
    bool authoredAtmosphere=false;
    CloudBrush::Snapshot brush=CloudBrush::layout;
    int brushType=CloudBrush::cloudType;
    WaterGeometryDetail::Settings geometry=WaterGeometryDetail::settings;
    OceanWaveMotion::Settings motion=OceanWaveMotion::settings;
    OceanCrestTranslucency::Settings translucency=OceanCrestTranslucency::settings;
    LensFlare::Settings flare=LensFlare::settings;
};
inline bool SameBrush(const Snapshot& a,const Snapshot& b)
{
    return a.brush==b.brush||(a.brush&&b.brush&&CloudBrush::Equal(*a.brush,*b.brush));
}
inline std::array<Snapshot, 2> slots;
inline std::array<OceanWaveTuning::RuntimeSnapshot, 2> waveSlots;
inline bool& comparisonHeld = PirateGraphics::parameterComparisonHeld;

inline bool Busy()
{
    return PerformanceLog::Busy() || CloudComparison::running || PerformanceAbba::running || CloudCutAabb::running;
}

inline bool Equivalent(double a, double b)
{
    return std::isfinite(a) && std::isfinite(b) && std::abs(a - b) <= 1e-7 * std::max({1.0, std::abs(a), std::abs(b)});
}

// Optional schema-23 extension: old authored documents remain valid and are
// never rewritten on load. Keep these fields outside the required registry.
inline const std::vector<Field>& FlareFields()
{
    static const std::vector<Field> fields=[] {
        std::vector<Field> result;const LensFlare::Settings defaults{};
        auto& value=LensFlare::settings;
        Add(result,"Lens flare","lensFlare.enabled","Enabled",value.enabled,defaults.enabled,0,1);
        Add(result,"Lens flare","lensFlare.intensity","Total intensity",value.intensity,defaults.intensity,0,5);
        Add(result,"Lens flare","lensFlare.ghostSize","Ghost size",value.ghostSize,defaults.ghostSize,.25,3);
        Add(result,"Lens flare","lensFlare.colorStrength","Color strength",value.colorStrength,defaults.colorStrength,0,2);
        Add(result,"Lens flare","lensFlare.glareStrength","Sun glare",value.glareStrength,defaults.glareStrength,0,3);
        Add(result,"Lens flare","lensFlare.ringStrength","Rainbow ring",value.ringStrength,defaults.ringStrength,0,3);
        return result;
    }();
    return fields;
}
inline std::array<double,6> FlareValues(const LensFlare::Settings& value)
{
    return {value.enabled?1.0:0.0,value.intensity,value.ghostSize,value.colorStrength,value.glareStrength,value.ringStrength};
}
inline LensFlare::Settings FlareSettings(const std::array<double,6>& value)
{
    return {value[0]!=0,static_cast<float>(value[1]),static_cast<float>(value[2]),
        static_cast<float>(value[3]),static_cast<float>(value[4]),static_cast<float>(value[5])};
}
inline bool ValidFlareValues(const std::array<double,6>& values)
{
    const auto& fields=FlareFields();
    for(std::size_t i=0;i<values.size();++i)
        if(!std::isfinite(values[i])||values[i]<fields[i].minimum||values[i]>fields[i].maximum||
            (i==0&&values[i]!=0&&values[i]!=1))return false;
    return true;
}
inline bool SameFlare(const LensFlare::Settings& a,const LensFlare::Settings& b)
{
    const auto left=FlareValues(a),right=FlareValues(b);
    for(std::size_t i=0;i<left.size();++i)if(!Equivalent(left[i],right[i]))return false;
    return true;
}

inline Snapshot Capture()
{
    Snapshot result;
    result.authoredAtmosphere=PirateVoyage::authoredAtmosphere;
    result.reserve(Fields().size());
    for (const auto& field : Fields())
    {
        // A saved preset belongs to the voyage even during a temporary sky test.
        if (FeatherWeather::Active() && field.key == "game.debugWeatherPreset")
            result.push_back(FeatherWeather::savedPreset);
        else if (FeatherWeather::Active() && field.key == "game.debugWeatherManual")
            result.push_back(FeatherWeather::savedManual);
        else result.push_back(field.read());
    }
    return result;
}

inline Snapshot Defaults()
{
    Snapshot result;
    result.geometry={};
    result.motion={};
    result.translucency={};
    static const CloudBrush::Snapshot empty=std::make_shared<CloudBrush::Layout>();
    result.brush=empty;result.brushType=0;result.flare={};
    result.reserve(Fields().size());
    for (const auto& field : Fields())
        result.push_back(field.defaultValue);
    return result;
}

inline std::size_t IndexOf(const char* key)
{
    const auto& fields = Fields();
    for (std::size_t i = 0; i < fields.size(); ++i)
        if (fields[i].key == key)
            return i;
    return fields.size();
}

inline double Value(const Snapshot& values, const char* key)
{
    return values.at(IndexOf(key));
}

inline bool Validate(const Snapshot& values, std::string& error)
{
    if(!WaterGeometryDetail::Valid(values.geometry)){error="Invalid near-wave geometry settings.";return false;}
    if(!OceanWaveMotion::Valid(values.motion)){error="Invalid wave motion settings.";return false;}
    if(!OceanCrestTranslucency::Valid(values.translucency)){error="Invalid crest translucency settings.";return false;}
    if(!ValidFlareValues(FlareValues(values.flare)))
    {error="Lens flare settings are invalid.";return false;}
    if (values.brushType<0||values.brushType>4||!values.brush||!CloudBrush::Valid(*values.brush))
    {
        error="Cloud layout is missing or invalid.";
        return false;
    }
    const auto& fields = Fields();
    if (values.size() != fields.size())
    {
        error = "This preset does not contain the complete current parameter set.";
        return false;
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        const auto& field = fields[i];
        const double value = values[i];
        if (!std::isfinite(value) || (value < field.minimum && !Equivalent(value, field.minimum)) ||
            (value > field.maximum && !Equivalent(value, field.maximum)) ||
            (field.kind != Kind::Real && value != std::floor(value)) ||
            (field.kind == Kind::Boolean && value != 0 && value != 1))
        {
            error = "Invalid value for " + field.label + " (" + field.key + ").";
            return false;
        }
    }
    const auto get = [&](const char* key) { return Value(values, key); };
    if (get("game.debugWeatherManual") != 0 && get("game.debugWeatherPreset") != 0)
    {
        error = "Manual weather uses preset 0; the preset and manual controls are inconsistent.";
        return false;
    }
    for (const char* key : {"sampling.oceanReflectionSteps", "sampling.fogScatterSteps"})
        if (get(key) != 0 && get(key) < 4)
        {
            error = "Automatic steps must be 0; manual steps must be at least 4.";
            return false;
        }
    if (get("cloudMaterial.unifiedHumidity.y") < get("cloudMaterial.unifiedHumidity.x") + .01 - 1e-6) {
        error = "Cloud humidity transition end must exceed its start by at least 1%.";
        return false;
    }
    const double maximum = get("sampling.cloudMaxDistance");
    const double middleFar = get("sampling.cloudMiddleFarSplit");
    const double nearMiddle = get("sampling.cloudNearMiddleSplit");
    if (get("sampling.cloudFadeStart") > maximum - 100 || middleFar > maximum || nearMiddle > middleFar - 100 ||
        get("sampling.cloudLodTransitionWidth") > std::min({200.0, nearMiddle, middleFar - nearMiddle}) ||
        get("sampling.cirrusFadeStart") > get("sampling.cirrusMaxDistance") - 100 ||
        get("camera.nearClip") >= get("camera.farClip"))
    {
        error = "Cloud distances, LOD boundaries or camera clipping distances are inconsistent.";
        return false;
    }
    error.clear();
    return true;
}

inline void ClearRenderHistory()
{
    CloudVolume::valid = false;
    g_renderer.cloudHistoryValid = false;
    g_renderer.cloudTemporalFrameIndex = 0;
    PirateGraphics::workbench.history = {};
    PirateGraphics::showcaseChanged = true;
}

inline void SetCloudVisibilityOptimization(bool enabled)
{
    if (g_game.debugCloudVisibilityOptimization == enabled)
        return;
    g_game.debugCloudVisibilityOptimization = enabled;
    ClearRenderHistory();
}

inline void RebuildWeatherSelection()
{
    g_game.weatherFieldUpdateAccumulator = 0.0f;
    g_game.weatherFieldForceImmediate = true;
    g_game.localEnvironment.initialized = false;
    ++g_game.weatherRevision;
    RebuildWeatherField();
    UpdateLocalEnvironmentState(0.0f);
    g_game.stormOcean = ResolveStormOceanParams(g_game.timeSeconds);
}

inline void RefreshWeather()
{
    // Explicit preset application must finish the weather transition even when
    // the scene is held. Do not force manual sliders on for an authored preset.
    g_game.debugWeatherPresetWeights.fill(0.0f);
    const int preset =
        g_game.debugWeatherManual ? 0 : std::clamp(g_game.debugWeatherPreset, 0, kDebugWeatherPresetCount - 1);
    g_game.debugWeatherPresetWeights[static_cast<std::size_t>(preset)] = 1.0f;
    g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha = 1.0f;
    if (DebugRainTestPresetWeight() > 0.0f)
    {
        // A saved rain inspection preset has the same no-storm contract as
        // its shortcut, including when loaded during a frozen old flash.
        g_game.lightningEvents = {};
        g_game.lightningEventCharge = 0.0f;
        g_game.lightningFlashIntensity = 0.0f;
    }
    RebuildWeatherSelection();
}

inline bool Apply(const Snapshot& values, std::string& error, bool restartRain = true)
{
    if (Busy())
    {
        error = "Finish the active recording or automatic comparison first.";
        return false;
    }
    if (!Validate(values, error))
        return false;
    const auto before = Capture();
    const bool brushChanged=!SameBrush(before,values);
    bool changed = brushChanged||before.brushType!=values.brushType||!SameFlare(before.flare,values.flare), weatherChanged = false, crestChanged = false, lightningChanged = false,
         resolutionChanged = false, rainChanged = false, nonRainChanged = brushChanged, waveChanged = false;
    const bool geometryChanged=!WaterGeometryDetail::Same(before.geometry,values.geometry);
    changed|=geometryChanged;nonRainChanged|=geometryChanged;
    const bool motionChanged=!OceanWaveMotion::Same(before.motion,values.motion);
    changed|=motionChanged;nonRainChanged|=motionChanged;
    const bool translucencyChanged=!OceanCrestTranslucency::Same(before.translucency,values.translucency);
    changed|=translucencyChanged;nonRainChanged|=translucencyChanged;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        if (Equivalent(before[i], values[i]))
            continue;
        const auto& field = Fields()[i];
        changed = true;
        rainChanged |= field.key.rfind("rain.", 0) == 0;
        nonRainChanged |= field.key.rfind("rain.", 0) != 0;
        weatherChanged |= field.key.rfind("game.debugWeather", 0) == 0 && field.key != "game.debugWeatherFieldView";
        lightningChanged |=
            field.key == "game.debugCloudLightningEnabled" || field.key == "game.debugCloudLightningDensity";
        resolutionChanged |= field.key == "cloud.resolutionOverride";
        waveChanged |= field.key.rfind("wave.", 0) == 0;
        crestChanged |= field.key.rfind("showcase.crest", 0) == 0 || field.key == "showcase.oceanCrestSpray" ||
                        field.key == "showcase.oceanSpindrift";
    }
    // Nothing is written until every field and linked distance has validated.
    if (weatherChanged && FeatherWeather::Active()) SetFeatherWeatherTest(false);
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const auto& field=Fields()[i];
        if (FeatherWeather::Active() && (field.key=="game.debugWeatherPreset" || field.key=="game.debugWeatherManual"))
            continue;
        field.write(values[i]);
    }
    const bool atmosphereSourceChanged=before.authoredAtmosphere!=values.authoredAtmosphere;
    PirateVoyage::authoredAtmosphere=values.authoredAtmosphere;
    LensFlare::settings=values.flare;
    WaterGeometryDetail::settings=values.geometry;
    OceanWaveMotion::settings=values.motion;
    OceanCrestTranslucency::settings=values.translucency;
    CloudBrush::EndStroke();CloudBrush::cloudType=values.brushType;
    if (brushChanged) CloudBrush::Restore(values.brush);
    if (weatherChanged)
        RefreshWeather();
    if (waveChanged)
        OceanWaveTuning::Commit(g_game.timeSeconds, comparisonHeld || g_game.debugCloudDiagnosticFrozen);
    // Rain/weather preset changes reset particle history. Reapplying identical
    // values preserves it; the rain page has an explicit clear button.
    // Live rain sliders keep in-flight droplets while their values move.
    if ((rainChanged || weatherChanged) && restartRain)
        PirateRainVisual::ResetTransient();
    if (crestChanged)
        CrestSpray::ResetParticles();
    if (lightningChanged)
    {
        g_game.lightningEventCharge = 0;
        if (!g_game.debugCloudLightningEnabled || g_game.debugCloudLightningDensity <= 0)
        {
            g_game.lightningEvents = {};
            g_game.lightningFlashIntensity = 0;
        }
    }
    if (resolutionChanged)
    {
        CloudComparison::latest = {};
        CloudComparison::latestFrame = 0;
    }
    if (!g_game.debugShipSprayEnabled)
        g_game.shipSprayParticles.clear();
    if (!g_game.debugWindVisualsEnabled)
        ResetWindVisualRuntime(g_game.timeSeconds);
    if ((changed && nonRainChanged) || atmosphereSourceChanged)
        ClearRenderHistory();
    return true;
}

inline bool ResetField(std::size_t index, std::string& error)
{
    if(index>=Fields().size()&&index<Fields().size()+FlareFields().size())
    {
        auto values=Capture();auto flare=FlareValues(values.flare);
        const auto i=index-Fields().size();flare[i]=FlareFields()[i].defaultValue;
        values.flare=FlareSettings(flare);return Apply(values,error);
    }
    if (index >= Fields().size())
    {
        error = "Unknown parameter.";
        return false;
    }
    auto values = Capture();
    values[index] = Fields()[index].defaultValue;
    // Restoring a linked distance may need to shorten its dependent ranges,
    // exactly as the live distance sliders do.
    const auto set = [&](const char* key, double value) { values.at(IndexOf(key)) = value; };
    const auto get = [&](const char* key) { return Value(values, key); };
    if (Fields()[index].key == "cloudMaterial.unifiedHumidity.x")
        set("cloudMaterial.unifiedHumidity.y",
            std::max(get("cloudMaterial.unifiedHumidity.y"), get("cloudMaterial.unifiedHumidity.x") + .01));
    if (Fields()[index].key == "cloudMaterial.unifiedHumidity.y")
        set("cloudMaterial.unifiedHumidity.x",
            std::min(get("cloudMaterial.unifiedHumidity.x"), get("cloudMaterial.unifiedHumidity.y") - .01));
    if (Fields()[index].key.rfind("sampling.", 0) == 0)
    {
        if (Fields()[index].key == "sampling.cloudFadeStart")
            set("sampling.cloudMaxDistance",
                std::max(get("sampling.cloudMaxDistance"), get("sampling.cloudFadeStart") + 100));
        if (Fields()[index].key == "sampling.cloudMiddleFarSplit")
            set("sampling.cloudMaxDistance",
                std::max(get("sampling.cloudMaxDistance"), get("sampling.cloudMiddleFarSplit")));
        if (Fields()[index].key == "sampling.cirrusFadeStart")
            set("sampling.cirrusMaxDistance",
                std::max(get("sampling.cirrusMaxDistance"), get("sampling.cirrusFadeStart") + 100));
        const double maximum = get("sampling.cloudMaxDistance");
        set("sampling.cloudFadeStart", std::min(get("sampling.cloudFadeStart"), maximum - 100));
        if (Fields()[index].key == "sampling.cloudNearMiddleSplit")
            set("sampling.cloudMiddleFarSplit",
                std::min(maximum,
                         std::max(get("sampling.cloudMiddleFarSplit"), get("sampling.cloudNearMiddleSplit") + 100)));
        set("sampling.cloudMiddleFarSplit", std::min(get("sampling.cloudMiddleFarSplit"), maximum));
        set("sampling.cloudNearMiddleSplit",
            std::min(get("sampling.cloudNearMiddleSplit"), get("sampling.cloudMiddleFarSplit") - 100));
        set("sampling.cloudLodTransitionWidth",
            std::min({get("sampling.cloudLodTransitionWidth"), 200.0, get("sampling.cloudNearMiddleSplit"),
                      get("sampling.cloudMiddleFarSplit") - get("sampling.cloudNearMiddleSplit")}));
        set("sampling.cirrusFadeStart",
            std::min(get("sampling.cirrusFadeStart"), get("sampling.cirrusMaxDistance") - 100));
    }
    return Apply(values, error);
}

inline bool StoreSlot(std::size_t slot, std::string& error)
{
    if (Busy())
    {
        error = "Finish the active recording or automatic comparison first.";
        return false;
    }
    if (slot >= slots.size())
    {
        error = "Unknown A/B slot.";
        return false;
    }
    auto values = Capture();
    if (!Validate(values, error))
        return false;
    slots[slot] = std::move(values);
    waveSlots[slot] = OceanWaveTuning::CaptureRuntime(g_game.timeSeconds);
    return true;
}

inline bool ApplySlot(std::size_t slot, std::string& error)
{
    if (slot >= slots.size() || slots[slot].empty())
    {
        error = "This A/B slot is empty.";
        return false;
    }
    if (!Apply(slots[slot], error)) return false;
    if (comparisonHeld || g_game.debugCloudDiagnosticFrozen)
        OceanWaveTuning::RestoreRuntime(waveSlots[slot], g_game.timeSeconds);
    return true;
}

inline Storage::Document ToDocument(const Snapshot& values,const std::string& name)
{
    Storage::Document document;document.name=name;
    for(std::size_t i=0;i<values.size()&&i<Fields().size();++i)
        document.values.emplace_back(Fields()[i].key,values[i]);
    if(!SameFlare(values.flare,LensFlare::Settings{}))
    {
        const auto flare=FlareValues(values.flare);
        for(std::size_t i=0;i<flare.size();++i)document.values.emplace_back(FlareFields()[i].key,flare[i]);
    }
    const auto geometryValues=WaterGeometryDetail::Values(values.geometry);
    for(std::size_t i=0;i<geometryValues.size();++i)document.values.emplace_back(WaterGeometryDetail::keys[i],geometryValues[i]);
    if(!OceanWaveMotion::Same(values.motion,OceanWaveMotion::LegacyPreset()))
    {
        const auto motionValues=OceanWaveMotion::Values(values.motion);
        for(std::size_t i=0;i<motionValues.size();++i)document.values.emplace_back(OceanWaveMotion::keys[i],motionValues[i]);
    }
    if(!OceanCrestTranslucency::Same(values.translucency,OceanCrestTranslucency::Settings{}))
    {
        const auto translucencyValues=OceanCrestTranslucency::Values(values.translucency);
        for(std::size_t i=0;i<translucencyValues.size();++i)document.values.emplace_back(OceanCrestTranslucency::keys[i],translucencyValues[i]);
    }
    const auto& brush=*values.brush;
    document.values.emplace_back("cloudLayout.minimumX",brush.minimumX);
    document.values.emplace_back("cloudLayout.minimumZ",brush.minimumZ);
    const auto hash=CloudBrush::Hash(brush);
    document.values.emplace_back("cloudLayout.hashLow",static_cast<std::uint32_t>(hash));
    document.values.emplace_back("cloudLayout.hashHigh",static_cast<std::uint32_t>(hash>>32));
    for(int i=0;i<CloudBrush::LayerCount;++i)
    {
        const auto& layer=brush.layers[i];
        const std::string prefix="cloudLayout.layer."+std::to_string(i)+".";
        document.values.emplace_back(prefix+"base",layer.base);
        document.values.emplace_back(prefix+"depth",layer.depth);
        const auto count=std::count_if(layer.pixels.begin(),layer.pixels.end(),[](float x){return x!=0;});
        document.values.emplace_back(prefix+"count",static_cast<double>(count));
        for(std::size_t pixel=0;pixel<layer.pixels.size();++pixel)
            if(layer.pixels[pixel]!=0)
                document.values.emplace_back(prefix+"pixel."+std::to_string(pixel),layer.pixels[pixel]);
    }
    bool typed=values.brushType!=0;
    for(const auto& layer:brush.layers)typed|=layer.hasInk;
    if(typed)
    {
        document.values.emplace_back("cloudInk.brushType",values.brushType);
        for(int i=0;i<CloudBrush::LayerCount;++i)
        {
            const auto& layer=brush.layers[i];const std::string prefix="cloudInk.layer."+std::to_string(i)+".";
            document.values.emplace_back(prefix+"count",double(std::count_if(layer.ink.begin(),layer.ink.end(),[](auto x){return x!=0;})));
            for(std::size_t pixel=0;pixel<layer.ink.size();++pixel)if(layer.ink[pixel]!=0)
                document.values.emplace_back(prefix+"pixel."+std::to_string(pixel),layer.ink[pixel]);
        }
    }
    return document;
}

inline bool FromDocument(const Storage::Document& document,Snapshot& result,std::string& error)
{
    constexpr std::size_t metadata=4+CloudBrush::LayerCount*3;
    if(document.version!=Storage::kVersion)
    {
        error="Preset version or parameter set differs from this build; save a new preset.";return false;
    }
    std::unordered_map<std::string,double> byKey;
    for(const auto& entry:document.values)
        if(!byKey.emplace(entry.first,entry.second).second)
        {error="Duplicate preset parameter: "+entry.first;return false;}
    // Documents saved before the upper ice-cloud cells existed retain the R8 sky.
    byKey.try_emplace(CirrocumulusKey,0.0);
    byKey.try_emplace(MetricAltitudeKey,0.0);
    byKey.try_emplace(CloudVisibilityKey,0.0);
    byKey.try_emplace(MarineFogKey,0.0);
    Snapshot candidate;candidate.brushType=0;candidate.flare={};
    auto brush=std::make_shared<CloudBrush::Layout>();
    const auto number=[&](const std::string& key,double& value){
        const auto found=byKey.find(key);
        if(found==byKey.end()||!std::isfinite(found->second))return false;
        value=found->second;return true;
    };
    double x=0,z=0,low=0,high=0;
    if(!number("cloudLayout.minimumX",x)||!number("cloudLayout.minimumZ",z)||
        !number("cloudLayout.hashLow",low)||!number("cloudLayout.hashHigh",high)||
        std::abs(x)>1000000||std::abs(z)>1000000||low<0||low>4294967295.0||
        high<0||high>4294967295.0||low!=std::floor(low)||high!=std::floor(high))
    {error="Invalid cloud layout metadata.";return false;}
    brush->minimumX=static_cast<float>(x);brush->minimumZ=static_cast<float>(z);
    std::size_t expected=Fields().size()+metadata;
    // Optional extension: presets without it load the original crest lighting.
    candidate.translucency={};
    const bool hasTranslucency=std::any_of(byKey.begin(),byKey.end(),[](const auto& item){return item.first.rfind("crestTranslucency.",0)==0;});
    if(hasTranslucency){
        std::array<double,6> translucency{};
        for(std::size_t i=0;i<translucency.size();++i)
            if(!number(OceanCrestTranslucency::keys[i],translucency[i])){error="Incomplete crest translucency settings.";return false;}
        if(!OceanCrestTranslucency::ValidValues(translucency)){error="Invalid crest translucency settings.";return false;}
        candidate.translucency=OceanCrestTranslucency::FromValues(translucency);expected+=translucency.size();
    }
    candidate.motion=OceanWaveMotion::LegacyPreset();
    const bool hasMotion=std::any_of(byKey.begin(),byKey.end(),[](const auto& item){return item.first.rfind("waveMotion.",0)==0;});
    if(hasMotion){
        std::array<double,5> motion{};
        for(std::size_t i=0;i<motion.size();++i)
            if(!number(OceanWaveMotion::keys[i],motion[i])){error="Incomplete wave motion settings.";return false;}
        if(!OceanWaveMotion::ValidValues(motion)){error="Invalid wave motion settings.";return false;}
        candidate.motion=OceanWaveMotion::FromValues(motion);expected+=motion.size();
    }
    // Optional extension: old authored presets keep their exact old visual
    // path and strict required field set; loading never rewrites their file.
    candidate.geometry=WaterGeometryDetail::Legacy();
    const bool hasGeometry=std::any_of(byKey.begin(),byKey.end(),[](const auto& item){return item.first.rfind("waterGeometry.",0)==0;});
    if(hasGeometry){
        std::array<double,6> geometry{};
        for(std::size_t i=0;i<4;++i)
            if(!number(WaterGeometryDetail::keys[i],geometry[i])){error="Incomplete near-wave settings.";return false;}
        const bool hasBandReuse=byKey.find(WaterGeometryDetail::keys[4])!=byKey.end();
        if(hasBandReuse&&!number(WaterGeometryDetail::keys[4],geometry[4])){error="Invalid optical reuse flag.";return false;}
        const bool hasCameraBudget=byKey.find(WaterGeometryDetail::keys[5])!=byKey.end();
        if(hasCameraBudget&&!number(WaterGeometryDetail::keys[5],geometry[5])){error="Invalid camera budget flag.";return false;}
        if(!WaterGeometryDetail::ValidValues(geometry)){error="Invalid near-wave settings.";return false;}
        candidate.geometry=WaterGeometryDetail::FromValues(geometry);expected+=4+(hasBandReuse?1:0)+(hasCameraBudget?1:0);
        if(!hasBandReuse)candidate.geometry.opticalBandReuse=WaterGeometryDetail::Settings{}.opticalBandReuse;
    }
    else candidate.geometry.opticalBandReuse=WaterGeometryDetail::Settings{}.opticalBandReuse; // exact; not a look
    const bool hasFlare=std::any_of(byKey.begin(),byKey.end(),[](const auto& item){return item.first.rfind("lensFlare.",0)==0;});
    if(hasFlare)
    {
        std::array<double,6> flare{};
        for(std::size_t i=0;i<flare.size();++i)
            if(!number(FlareFields()[i].key,flare[i]))
            {error="Incomplete lens flare settings.";return false;}
        if(!ValidFlareValues(flare)){error="Invalid lens flare settings.";return false;}
        candidate.flare=FlareSettings(flare);expected+=flare.size();
    }
    for(int i=0;i<CloudBrush::LayerCount;++i)
    {
        auto& layer=brush->layers[i];const std::string prefix="cloudLayout.layer."+std::to_string(i)+".";
        double base=0,depth=0,count=0;
        if(!number(prefix+"base",base)||!number(prefix+"depth",depth)||!number(prefix+"count",count)||
            base<0||base>2000||depth<24||depth>800||count<0||count>CloudBrush::Size*CloudBrush::Size||count!=std::floor(count))
        {error="Invalid cloud layer height or pixel count.";return false;}
        layer.base=static_cast<float>(base);layer.depth=static_cast<float>(depth);
        std::size_t seen=0;
        for(std::size_t pixel=0;pixel<layer.pixels.size();++pixel)
        {
            const auto found=byKey.find(prefix+"pixel."+std::to_string(pixel));
            if(found==byKey.end())continue;
            const double value=found->second;
            if(!std::isfinite(value)||value < -1||value > 1||static_cast<float>(value)==0)
            {error="Invalid cloud layer pixel.";return false;}
            layer.pixels[pixel]=static_cast<float>(value);++seen;
        }
        if(seen!=static_cast<std::size_t>(count))
        {error="Cloud layer pixel count differs from its data.";return false;}
        expected+=seen;
    }
    if(byKey.find("cloudInk.brushType")!=byKey.end())
    {
        double type=0;
        if(!number("cloudInk.brushType",type)||type<0||type>4||type!=std::floor(type))
        {error="Invalid cloud brush type.";return false;}
        candidate.brushType=int(type);expected+=1+CloudBrush::LayerCount;
        for(int i=0;i<CloudBrush::LayerCount;++i)
        {
            auto& layer=brush->layers[i];const std::string prefix="cloudInk.layer."+std::to_string(i)+".";
            double count=0;
            if(!number(prefix+"count",count)||count<0||count>CloudBrush::Size*CloudBrush::Size||count!=std::floor(count))
            {error="Invalid cloud ink count.";return false;}
            std::size_t seen=0;
            for(std::size_t pixel=0;pixel<layer.ink.size();++pixel)
            {
                const auto found=byKey.find(prefix+"pixel."+std::to_string(pixel));if(found==byKey.end())continue;
                const double ink=found->second;
                if(!std::isfinite(ink)||ink<=0||ink>4294967295.0||ink!=std::floor(ink)||
                    !CloudBrush::ValidInk(static_cast<std::uint32_t>(ink))||layer.pixels[pixel]<=0)
                {error="Invalid cloud type weights.";return false;}
                layer.ink[pixel]=static_cast<std::uint32_t>(ink);++seen;
            }
            if(seen!=std::size_t(count)){error="Cloud ink count differs from its data.";return false;}
            expected+=seen;
        }
    }
    if(byKey.size()!=expected)
    {error="Unknown or missing cloud layout values.";return false;}
    CloudBrush::Rebuild(*brush);
    const auto checksum=static_cast<std::uint64_t>(low)|(static_cast<std::uint64_t>(high)<<32);
    if(CloudBrush::Hash(*brush)!=checksum)
    {error="Cloud layout checksum differs from its saved data.";return false;}
    candidate.brush=std::move(brush);candidate.reserve(Fields().size());
    for(const auto& field:Fields())
    {
        const auto found=byKey.find(field.key);
        if(found==byKey.end()){error="Missing preset parameter: "+field.key;return false;}
        candidate.push_back(found->second);
    }
    if(!Validate(candidate,error))return false;
    candidate.authoredAtmosphere=true;
    result=std::move(candidate);return true;
}

struct ComparisonContext
{
    PirateGraphics::CameraPose previousPose;
    bool previousEnabled = false, previousInitialized = false;
    int scene = 0;
    std::uint64_t worldSeed = 0;
};
inline ComparisonContext comparisonContext;

inline bool BeginComparison(std::string& error)
{
    if (Busy())
    {
        error = "Finish the active recording or automatic comparison first.";
        return false;
    }
    if (comparisonHeld)
        return true;
    auto& camera = PirateGraphics::flyCamera;
    if (g_game.flow != GameFlow::Playing || g_townVisualLab.enabled || !camera.seedReady)
    {
        error = "Enter a playable scene with an available camera before holding the comparison.";
        return false;
    }
    comparisonContext = {camera.pose, camera.enabled, camera.initialized, static_cast<int>(g_game.scene),
                         g_game.worldSeed};
    if (!camera.enabled || !camera.initialized)
        camera.pose = camera.seed;
    camera.enabled = camera.initialized = true;
    PirateGraphics::parameterComparisonPose = camera.pose;
    if (GetCapture() == g_renderer.hwnd)
        ReleaseCapture();
    camera.look = false;
    camera.rawX = camera.rawY = 0;
    comparisonHeld = true;
    if (g_game.debugWeatherPresetTransitionAlpha < 1.0f)
        RefreshWeather();
    ClearRenderHistory();
    error.clear();
    return true;
}

inline void EndComparison()
{
    if (!comparisonHeld)
        return;
    comparisonHeld = false;
    auto& camera = PirateGraphics::flyCamera;
    if (GetCapture() == g_renderer.hwnd)
        ReleaseCapture();
    const float currentFov = camera.pose.fov;
    const bool sameScene = static_cast<int>(g_game.scene) == comparisonContext.scene &&
                           g_game.worldSeed == comparisonContext.worldSeed && g_game.flow == GameFlow::Playing;
    if (sameScene)
    {
        camera.pose = comparisonContext.previousPose;
        camera.pose.fov = currentFov;
        camera.enabled = comparisonContext.previousEnabled;
        camera.initialized = comparisonContext.previousInitialized;
    }
    else
        camera.enabled = camera.initialized = false;
    camera.look = false;
    camera.rawX = camera.rawY = 0;
    ClearRenderHistory();
}

inline void Tick()
{
    if (comparisonHeld &&
        (g_game.flow != GameFlow::Playing || g_townVisualLab.enabled ||
         static_cast<int>(g_game.scene) != comparisonContext.scene || g_game.worldSeed != comparisonContext.worldSeed))
        EndComparison();
}
} // namespace PirateGraphicsPresets
