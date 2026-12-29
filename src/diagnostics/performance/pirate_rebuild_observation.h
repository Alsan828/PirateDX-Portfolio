#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

// Main render thread only. A user-started recorder owns the narrow scope;
// gameplay, resource selection and upload decisions never read these counters.
namespace SceneRebuildObservation
{
using Clock=std::chrono::steady_clock;
inline constexpr size_t kPhaseCount=16;
enum class DetailStage:size_t {SkyAppend,SkyEffects,SkyEye,SkyTrail,SkyAirflow,SkySubmit,IslandLoop,WaterDeck,WaterRippleGeometry,WaterRippleUpload,WaterSplash,WaterSwimmer,WaterLegacy,Count};
inline constexpr size_t kDetailCount=static_cast<size_t>(DetailStage::Count);
inline constexpr const char* kDetailNames[]{"sky_append","sky_effects","sky_eye","sky_trail","sky_airflow","sky_submit","island_loop","water_deck","water_ripple_geometry","water_ripple_upload","water_splash","water_swimmer","water_legacy"};
static_assert(std::size(kDetailNames)==kDetailCount,"Update rebuild detail names");
enum class WaterCacheCounter:size_t {Requests,Hits,Samples,Overflows,Resets,PhysicsUpgrades,VisibleBuilds,Count};
inline constexpr size_t kWaterCacheCount=static_cast<size_t>(WaterCacheCounter::Count);
inline constexpr const char* kWaterCacheNames[]{"requests","hits","samples","overflows","resets","physics_upgrades","visible_builds"};
static_assert(std::size(kWaterCacheNames)==kWaterCacheCount);
using WaterCacheCounts=std::array<uint64_t,kWaterCacheCount>;
inline bool IsWaterDetail(DetailStage stage){return stage>=DetailStage::WaterDeck&&stage<DetailStage::Count;}
struct Counters
{
    bool observed=false,complete=false;
    uint32_t phaseMask=0;
    std::array<double,kPhaseCount> phaseMs{};
    uint64_t meshMapCalls=0,meshMapFailures=0,meshUploadedVertices=0,meshUploadedBytes=0;
    double meshMapMs=0,meshPackUnmapMs=0;
    std::array<double,kDetailCount> detailMs{};
    std::array<uint64_t,kDetailCount> detailCalls{};
    uint64_t skyGlowWaterQueries=0,skyTrailSections=0,skyHistoryPoints=0;
    uint64_t skySubmittedVertices=0,skySubmittedIndices=0;
    uint64_t fftRequests=0,fftHits=0,fftBuilds=0,fftInitializations=0;
    std::array<uint64_t,4> skyEffectsFft{};
    WaterCacheCounts waterCache{},waterEffectsCache{};
    std::array<WaterCacheCounts,kDetailCount> waterCacheDetails{};
    std::array<uint64_t,4> waterDeckSources{};
    std::array<uint64_t,7> waterDeckVisits{},waterDeckObjects{};
    uint64_t waterRippleCreates=0,waterRippleUpdates=0,waterRippleVertices=0,waterRippleIndices=0,waterRippleCreateBytes=0;
    uint64_t waterRippleMapCalls=0,waterRippleMapFailures=0,waterRippleMapBytes=0;
    double waterRippleMapMs=0;
    uint64_t waterSplashObjects=0,waterSplashContacts=0,waterSwimmerObjects=0,waterLegacyObjects=0;
};
inline bool active=false;
inline Counters current;
inline void ObserveWaterCache(WaterCacheCounter counter){if(active)++current.waterCache[static_cast<size_t>(counter)];}
class WaterEffectsScope {
    bool enabled=active;WaterCacheCounts before{};
public:
    WaterEffectsScope(){if(enabled)before=current.waterCache;}
    WaterEffectsScope(const WaterEffectsScope&)=delete;
    void Finish(){if(enabled){for(size_t i=0;i<before.size();++i)current.waterEffectsCache[i]+=current.waterCache[i]-before[i];enabled=false;}}
    ~WaterEffectsScope(){Finish();}
};
inline std::array<uint64_t,4> FftCounts()
{return {current.fftRequests,current.fftHits,current.fftBuilds,current.fftInitializations};}
class DetailScope
{
    DetailStage stage;bool enabled;Clock::time_point begin{};
    std::array<uint64_t,4> before{};
    WaterCacheCounts waterBefore{};
    uint64_t mapCalls=0,mapFailures=0,mapBytes=0;double mapMs=0;
public:
    explicit DetailScope(DetailStage value):stage(value),enabled(active)
    {
        if(enabled){++current.detailCalls[static_cast<size_t>(stage)];begin=Clock::now();
            if(stage==DetailStage::SkyEffects)before=FftCounts();
            if(IsWaterDetail(stage))waterBefore=current.waterCache;
            if(stage==DetailStage::WaterRippleUpload){mapCalls=current.meshMapCalls;mapFailures=current.meshMapFailures;
                mapBytes=current.meshUploadedBytes;mapMs=current.meshMapMs;}}
    }
    DetailScope(const DetailScope&)=delete;
    DetailScope& operator=(const DetailScope&)=delete;
    void Finish()
    {
        if(!enabled)return;
        current.detailMs[static_cast<size_t>(stage)]+=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        if(stage==DetailStage::SkyEffects){const auto after=FftCounts();
            for(size_t i=0;i<before.size();++i)current.skyEffectsFft[i]+=after[i]-before[i];}
        if(IsWaterDetail(stage))for(size_t i=0;i<waterBefore.size();++i)
            current.waterCacheDetails[static_cast<size_t>(stage)][i]+=current.waterCache[i]-waterBefore[i];
        if(stage==DetailStage::WaterRippleUpload){current.waterRippleMapCalls+=current.meshMapCalls-mapCalls;
            current.waterRippleMapFailures+=current.meshMapFailures-mapFailures;
            current.waterRippleMapBytes+=current.meshUploadedBytes-mapBytes;current.waterRippleMapMs+=current.meshMapMs-mapMs;}
        enabled=false;
    }
    ~DetailScope(){Finish();}
};
inline void Phase(size_t index,double milliseconds)
{
    if(!active||index>=kPhaseCount)return;
    current.phaseMask|=uint32_t(1)<<index;
    current.phaseMs[index]+=milliseconds;
}
}
