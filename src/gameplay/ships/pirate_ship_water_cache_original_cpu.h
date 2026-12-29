#pragma once
#include "diagnostics/performance/pirate_rebuild_observation.h"
#include <array>
#include <memory>
#include "pirate_ship_external_wave_support.h"
// Include at the original simulation cache producer, after the real ocean math.
constexpr size_t kShipWaterFrameCacheCapacity = 256;

struct ShipWaterFrameCacheEntry
{
    float x = 0.0f;
    float z = 0.0f;
    OceanSample physics;
    float visibleHeight = 0.0f;
    bool visibleHeightValid = false;
    bool physicsValid = false;
    float waterVerticalSpeed = 0.0f;
    float inverseError = 0.0f;
    bool innerReference = false,queryValid = false;
};

struct ShipWaterFrameCache
{
    std::array<ShipWaterFrameCacheEntry, kShipWaterFrameCacheCapacity> entries{};
    size_t count = 0;
    float timeSeconds = -1.0f;
    float visibleWaterFollow = 0.0f;
    float legacyGeometryScale = 1.0f;
    bool valid = false;
    std::uint64_t oceanSequence = 0,externalWaveRevision = 0;
    std::uint32_t weatherFieldRevision = 0;
    double externalWaveTime = -1;
    bool externalWaveEnabled = false,externalWaveFrozen = false;
};

// One genuine original process-life cache owner. No public entries are cloned,
// no second Begin/Update/Sample, and no private scene-domain authority is implied.
const std::shared_ptr<ShipWaterFrameCache> g_originalShipWaterFrameCache =
    std::make_shared<ShipWaterFrameCache>();
ShipWaterFrameCache& g_shipWaterFrameCache = *g_originalShipWaterFrameCache;

struct FixedShipWaterSupportFit
{
    float height = 0.0f;
    float pitch = 0.0f;
};

struct ShipWaterDefaultSourcesOriginalCpu
{
    std::shared_ptr<ShipWaterFrameCache> owner = g_originalShipWaterFrameCache;
    ShipWaterFrameCache& Cache() const {return *owner;}
    const GameState& State() const {return g_game;}
    GameState& Diagnostics() const {return g_game;}
    float Clock() const {return GameClockSeconds();}
    float Intensity(float time) const {return SeaWaveIntensity(time);}
    WeatherState Weather(float time) const {return WeatherStateAtTime(time);}
    float OvercastPressure(const WeatherState& weather) const {return WeatherOvercastPressure(weather);}
    OceanSample Physics(float x,float z,float time) const {return ShipPhysicsWaveSampleAt(x,z,time);}
    OceanSample Storm(float x,float z,float time) const {return StormSwellSampleAt(x,z,time);}
    float Seascape(float x,float z,float time) const {return ShipSeascapeWaveHeightAt(x,z,time);}
    float Legacy(float x,float z,float time) const {return SeaWaveHeightAt(x,z,time);}
    XMFLOAT3 Explosion(float x,float z,float time) const {return ExplosionOceanWaveSampleAt(x,z,time);}
};

template<class Sources>
void BeginShipWaterFrameCacheOriginalCpu(const Sources& sources)
{
    SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::Resets);
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Resets);
    OceanQuery::BeginFrame();
    sources.Cache().oceanSequence=OceanQuery::sequence;
    sources.Cache().weatherFieldRevision=sources.State().weatherFieldRevision;
    ShipExternalWave::Prepare();
    sources.Cache().externalWaveRevision=ShipWake::state.revision;
    sources.Cache().externalWaveTime=ShipWake::state.time;
    sources.Cache().externalWaveEnabled=ShipExternalWave::Enabled();
    sources.Cache().externalWaveFrozen=ShipExternalWave::Frozen();
    sources.Cache().count = 0;
    sources.Cache().timeSeconds = sources.State().timeSeconds;
    sources.Cache().valid = true;
    sources.Diagnostics().debugShipWaterCacheQueries = 0;
    sources.Diagnostics().debugShipWaterCacheHits = 0;
    sources.Diagnostics().debugShipWaterCacheSamples = 0;
    sources.Diagnostics().debugShipWaterCacheOverflows = 0;

    if (sources.State().scene != SceneKind::WorldMap)
    {
        sources.Cache().visibleWaterFollow = 0.0f;
        sources.Cache().legacyGeometryScale = 1.0f;
        return;
    }

    const float sea = sources.Intensity(sources.State().timeSeconds);
    const WeatherState weather = sources.Weather(sources.Clock());
    const float localStorm = sources.State().localEnvironment.initialized
        ? Clamp01(sources.State().localEnvironment.field.convection * sources.State().localEnvironment.field.instability)
        : weather.storm;
    const float localRain = sources.State().localEnvironment.initialized
        ? sources.State().localEnvironment.rain.precipitation
        : weather.rain;
    const float stormLift = Clamp01(
        localStorm * 0.82f + localRain * 0.22f + sources.State().oceanWaveSet * 0.16f);
    sources.Cache().visibleWaterFollow = Clamp01(
        0.18f + sea * 0.18f + stormLift * 0.54f);
    const float localPressure = sources.State().localEnvironment.initialized
        ? sources.State().localEnvironment.lighting.ambientSuppression
        : sources.OvercastPressure(weather);
    const float renderStorm = Clamp01(
        localStorm * 0.72f + localPressure * 0.28f);
    const float seascapeGeometryOwnership = Clamp01(
        1.0f - renderStorm * 0.88f - localRain * 0.46f);
    sources.Cache().legacyGeometryScale =
        0.96f + (0.58f - 0.96f) * seascapeGeometryOwnership;
}

template<class Sources>
ShipWaterFrameCacheEntry& CachedShipWaterFrameEntryOriginalCpu(const Sources& sources,float x,float z,
    bool requestFullSample = false)
{
    if(OceanQuery::Active())OceanQuery::BeginFrame();
    if (!sources.Cache().valid ||
        sources.Cache().weatherFieldRevision != sources.State().weatherFieldRevision ||
        std::abs(sources.Cache().timeSeconds - sources.State().timeSeconds) > 0.000001f ||
        (OceanQuery::Active()&&sources.Cache().oceanSequence!=OceanQuery::sequence) ||
        sources.Cache().externalWaveRevision!=ShipWake::state.revision ||
        sources.Cache().externalWaveTime!=ShipWake::state.time ||
        sources.Cache().externalWaveEnabled!=ShipExternalWave::Enabled() ||
        sources.Cache().externalWaveFrozen!=ShipExternalWave::Frozen())
    {
        BeginShipWaterFrameCacheOriginalCpu(sources);
    }

    ++sources.Diagnostics().debugShipWaterCacheQueries;
    SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::Requests);
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Requests);
    for (size_t i = 0; i < sources.Cache().count; ++i)
    {
        ShipWaterFrameCacheEntry& entry = sources.Cache().entries[i];
        if (std::abs(entry.x - x) <= 0.0001f && std::abs(entry.z - z) <= 0.0001f)
        {
            ++sources.Diagnostics().debugShipWaterCacheHits;
            SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::Hits);
            ShipWaterObservation::Add(ShipWaterObservation::Counter::Hits);
            return entry;
        }
    }

    size_t entryIndex = sources.Cache().count;
    if (entryIndex < kShipWaterFrameCacheCapacity)
    {
        ++sources.Cache().count;
    }
    else
    {
        entryIndex = kShipWaterFrameCacheCapacity - 1;
        ++sources.Diagnostics().debugShipWaterCacheOverflows;
        SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::Overflows);
        ShipWaterObservation::Add(ShipWaterObservation::Counter::Overflows);
    }

    ShipWaterFrameCacheEntry& entry = sources.Cache().entries[entryIndex];
    entry = {};
    entry.x = x;
    entry.z = z;
    if(OceanQuery::Active()){
        // A full sample supplies its own centre height. Scalar-only requests
        // still leave a height entry that a later full request can upgrade.
        if (!requestFullSample) {
            entry.physics.height=ShipExternalWave::Height(x,z,sources.State().timeSeconds);
            entry.visibleHeight=entry.physics.height;entry.visibleHeightValid=true;
        }
    }else{
        entry.physics = sources.Physics(x,z,sources.State().timeSeconds);entry.physicsValid=true;
    }
    ++sources.Diagnostics().debugShipWaterCacheSamples;
    SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::Samples);
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Samples);
    return entry;
}

template<class Sources>
const OceanSample& CachedShipPhysicsWaveSampleAtOriginalCpu(const Sources& sources,float x,float z)
{
    auto& entry=CachedShipWaterFrameEntryOriginalCpu(sources,x,z,true);
    if(!entry.physicsValid){
        SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::PhysicsUpgrades);
        ShipWaterObservation::Add(ShipWaterObservation::Counter::PhysicsUpgrades);
        const auto sample=ShipExternalWave::Sample(x,z,sources.State().timeSeconds);
        entry.physics={sample.height,sample.gradientX,sample.gradientZ,sample.crest};
        if (!entry.visibleHeightValid) {
            entry.visibleHeight=sample.height;
            entry.visibleHeightValid=true;
        }
        entry.waterVerticalSpeed=sample.verticalSpeed;entry.physicsValid=true;
        entry.inverseError=sample.inverseError;entry.innerReference=sample.innerReference;entry.queryValid=sample.valid;
    }
    return entry.physics;
}

template<class Sources>
float CachedShipPhysicsWaveHeightAtOriginalCpu(const Sources& sources,float x,float z)
{
    return CachedShipWaterFrameEntryOriginalCpu(sources,x,z).physics.height;
}

template<class Sources>
float CachedShipVisibleWaterHeightAtOriginalCpu(const Sources& sources,float x,float z)
{
    ShipWaterFrameCacheEntry& entry = CachedShipWaterFrameEntryOriginalCpu(sources,x,z);
    if (!entry.visibleHeightValid)
    {
        SceneRebuildObservation::ObserveWaterCache(SceneRebuildObservation::WaterCacheCounter::VisibleBuilds);
        ShipWaterObservation::Add(ShipWaterObservation::Counter::VisibleBuilds);
        const float stormWater = sources.Storm(x, z, sources.State().timeSeconds).height;
        const float seascapeWater = sources.Seascape(x, z, sources.State().timeSeconds);
        const float visibleLegacy = sources.Legacy(x, z, sources.State().timeSeconds);
        const float blastWater = sources.Explosion(x, z, sources.State().timeSeconds).x;
        const float physicsWater =
            (entry.physics.height - blastWater - stormWater) * sources.Cache().legacyGeometryScale +
            stormWater + seascapeWater;
        const float visibleWater =
            (visibleLegacy - stormWater) * sources.Cache().legacyGeometryScale +
            stormWater + seascapeWater;
        entry.visibleHeight = physicsWater +
            (visibleWater - physicsWater) * sources.Cache().visibleWaterFollow + blastWater;
        entry.visibleHeightValid = true;
    }
    return entry.visibleHeight;
}

// Wrapper owns the original one by-value parameter copy. The shared core
// takes that same lvalue so stateful callbacks are not copied a second time.
template<typename WaterHeight>
FixedShipWaterSupportFit FitFixedShipDistributedSupportOriginalCpu(WaterHeight& water)
{
    // Nine equal longitudinal strips of the authored nominal waterplane.
    // Cache geometry only; sea heights are sampled again on every update.
    static std::array<std::array<XMFLOAT2,9>,2> hullStrips{};
    static std::array<bool,2> hullStripsReady{};
    const size_t hullIndex=OwnShipIsWarship()?1:0;
    if(!hullStripsReady[hullIndex])
    {
        std::array<XMFLOAT2, 9> result{};
        const float stern = ShipHullStern(g_ownShipHullKind);
        const float bow = ShipHullBow(g_ownShipHullKind);
        for (size_t i=0; i<result.size(); ++i)
        {
            const float z = stern + (bow-stern)*(static_cast<float>(i)+0.5f)/static_cast<float>(result.size());
            result[i] = {FixedShipHullHalfWidthAtHeight(z,0.0f),z};
        }
        hullStrips[hullIndex]=result;
        hullStripsReady[hullIndex]=true;
    }
    const auto& strips=hullStrips[hullIndex];
    double weight = 0.0, weightedZ = 0.0, weightedZZ = 0.0;
    double weightedHeight = 0.0, weightedZHeight = 0.0;
    for (const XMFLOAT2& strip : strips)
    {
        const float halfWidth = strip.x;
        if (halfWidth <= 0.0001f) continue; // raised/dry stem has no waterplane area
        const float z = strip.y;
        // Three-point Gauss quadrature across each strip. All samples are
        // inside the actual hull width; narrow ends carry proportionally less.
        const float x = halfWidth*0.7745966692f;
        const double height = (water(-x,z)+water(x,z))*(5.0/18.0) + water(0.0f,z)*(4.0/9.0);
        const double areaWeight = 2.0*halfWidth; // common strip length cancels
        weight += areaWeight;
        weightedZ += areaWeight*z;
        weightedZZ += areaWeight*z*z;
        weightedHeight += areaWeight*height;
        weightedZHeight += areaWeight*z*height;
    }
    if (weight <= 0.000001) return {water(0.0f,0.0f),0.0f};
    const double meanZ = weightedZ/weight;
    const double meanHeight = weightedHeight/weight;
    const double varianceZ = weightedZZ/weight-meanZ*meanZ;
    const double slope = varianceZ > 0.000001
        ? (weightedZHeight/weight-meanZ*meanHeight)/varianceZ : 0.0;
    // Evaluate the fitted line at the ship origin, not the off-centre area
    // centroid. A planar swell then preserves the original draft and slope.
    return {static_cast<float>(meanHeight-slope*meanZ),-std::atan(static_cast<float>(slope))};
}
