#pragma once
#include <chrono>
#include <array>
#include <cstdint>
#include "pirate_sky_water_fft_observation.h"

// Runtime diagnostics only, never serialized. Timers run while the naval F2
// overlay or performance recording is active; ordinary gameplay has no query clocks.
struct NavalPerformanceFrame
{
    bool enabled = false;
    float railMs = 0, crewMs = 0, pathMs = 0, ladderMs = 0, actorsMs = 0;
    float transparentMainMs = 0, transparentReflectionMs = 0;
    unsigned railQueries = 0, railCandidates = 0, railRebuilds = 0;
    unsigned pathQueries = 0, pathTreeHits = 0, pathTreeBuilds = 0;
    unsigned smokeDraws = 0, smokeRuns = 0, reflectionParticlesSkipped = 0;
    unsigned opaqueDraws = 0, opaqueRuns = 0;
    float combatMs = 0, guardMs = 0;
    unsigned obstacleQueries = 0, obstacleCandidates = 0;
    unsigned poseHits = 0, poseMisses = 0;
};
inline NavalPerformanceFrame g_navalPerformance;
inline bool g_navalPerformanceCapture = false;

// A new serial belongs to one actual UpdateGameSimulation call. Validity is
// reset before modal/creature early returns, so prior boat timings never leak
// into a frame that did not execute that part of the update.
enum class CreatureCpuStage : size_t
{
    SeaWorld,SeaControl,SeaWaterAdvance,SeaWaterObserve,SeaContactBuild,SeaAmbientMotions,
    SkyWorld,SkyControl,SkyWaterAdvance,SkyWaterObserve,SeaContactGeometry,SeaContactUnion,SkyBubbleAdvance,NavalEntry,NavalStreaming,NavalWeatherInput,NavalWorldAutoload,NavalPlayerState,NavalMovement,NavalGroundReconcile,NavalBuoyancy,NavalWaterResponse,NavalItems,NavalShipBattle,NavalCombat,NavalCamera,NavalWeatherField,NavalWeatherLocal,NavalWeatherWind,NavalWakeAdvance,NavalProjectiles,NavalCombatActors,NavalCannonSweep,NavalCannonLand,NavalCannonIgnition,NavalCannonImpact,NavalMciCommands,NavalExplosionEffects,Count
};
inline constexpr const char* kCreatureCpuNames[]{"sea_world","sea_control","sea_water_advance","sea_water_observe","sea_contact_build","sea_ambient_motions",
    "sky_world","sky_control","sky_water_advance","sky_water_observe","sea_contact_geometry","sea_contact_union","sky_bubble_advance","naval_entry","naval_streaming","naval_weather_input","naval_world_autoload","naval_player_state","naval_movement","naval_ground_reconcile","naval_buoyancy","naval_water_response","naval_items","naval_ship_battle","naval_combat","naval_camera","naval_weather_field","naval_weather_local","naval_weather_wind","naval_wake_advance","naval_projectiles","naval_combat_actors","naval_cannon_sweep","naval_cannon_land","naval_cannon_ignition","naval_cannon_impact","naval_mci_commands","naval_explosion_effects"};
inline constexpr size_t kCreatureCpuCount=static_cast<size_t>(CreatureCpuStage::Count);
static_assert(std::size(kCreatureCpuNames)==kCreatureCpuCount,"Update creature observer names");
// P04 diagnostic counts, reset once per actual simulation update. Counts are
// attempted work except SuccessfulBuilds; Raw/Final sum every BuildAt, including
// recovery poses. Pair/probe/inside counts are visits, not accepted intersections.
enum class SeaContactCounter : size_t
{
    Vertices,Triangles,NearBandTriangles,GridSamples,ExactQueries,ExactSamples,
    EdgeQueries,EdgeHits,EdgeSamples,RawSegments,FinalSegments,UnionPairVisits,
    UnionPairAabbPass,ProbeVisits,InsideVisits,RecoveryBuilds,SuccessfulBuilds,RawPeak,IndexBuilds,IndexFallbacks,IndexReferences,Count
};
inline constexpr const char* kSeaContactCounterNames[]{
    "vertices","triangles","near_band_triangles","grid_samples","exact_queries","exact_samples",
    "edge_queries","edge_hits","edge_samples","raw_segments","final_segments","union_pair_visits",
    "union_pair_aabb_pass","probe_visits","inside_visits","recovery_builds","successful_builds","raw_peak","index_builds","index_fallbacks","index_references"};
inline constexpr size_t kSeaContactCounterCount=static_cast<size_t>(SeaContactCounter::Count);
static_assert(std::size(kSeaContactCounterNames)==kSeaContactCounterCount,"Update contact counter names");
struct SimulationPerformanceObservation
{
    std::uint64_t serial = 0;
    bool buoyancyObserved = false, waterResponseObserved = false;
    std::array<double,kCreatureCpuCount> creatureMs{};
    std::array<std::uint64_t,kCreatureCpuCount> creatureCalls{};
    std::array<std::uint64_t,kSeaContactCounterCount> seaContactCounts{};
};
inline SimulationPerformanceObservation g_simulationPerformanceObservation;
inline bool g_studioMeasureSea = false;
inline void ObserveSeaContact(SeaContactCounter counter,std::uint64_t count=1)
{
    if(g_navalPerformanceCapture || g_studioMeasureSea)
        g_simulationPerformanceObservation.seaContactCounts[static_cast<size_t>(counter)]+=count;
}

// Aggregate only the high-level operations, never time individual water queries.
class CreaturePerformanceTimer
{
    using Clock=std::chrono::steady_clock;
    CreatureCpuStage stage;bool active;std::uint64_t serial=0;Clock::time_point begin{};
public:
    explicit CreaturePerformanceTimer(CreatureCpuStage value):stage(value),active(g_navalPerformanceCapture || g_studioMeasureSea)
    {
        if(active){serial=g_simulationPerformanceObservation.serial;begin=Clock::now();
            ++g_simulationPerformanceObservation.creatureCalls[static_cast<size_t>(stage)];}
    }
    void Finish()
    {
        if(active&&serial==g_simulationPerformanceObservation.serial)
            g_simulationPerformanceObservation.creatureMs[static_cast<size_t>(stage)]+=
                std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        active=false;
    }
    ~CreaturePerformanceTimer(){Finish();}
};

class NavalPerformanceTimer
{
    using Clock = std::chrono::steady_clock;
    float* destination;
    Clock::time_point start{};
public:
    explicit NavalPerformanceTimer(float& milliseconds)
        : destination(g_navalPerformance.enabled ? &milliseconds : nullptr)
    { if (destination) start = Clock::now(); }
    ~NavalPerformanceTimer()
    { if (destination) *destination += std::chrono::duration<float, std::milli>(Clock::now()-start).count(); }
};

// Sequential simulation phases; nested creature/FFT timers overlap these spans.
// Recording only: ordinary gameplay performs no additional clock queries.
class NavalSimulationPhaseTimer
{
    using Clock=std::chrono::steady_clock;
    bool active=g_navalPerformanceCapture || g_studioMeasureSea;
    std::uint64_t serial=g_simulationPerformanceObservation.serial;
    CreatureCpuStage stage=CreatureCpuStage::NavalEntry;
    Clock::time_point begin{};
public:
    NavalSimulationPhaseTimer(){if(active){begin=Clock::now();++g_simulationPerformanceObservation.creatureCalls[static_cast<size_t>(stage)];}}
    NavalSimulationPhaseTimer(const NavalSimulationPhaseTimer&)=delete;
    NavalSimulationPhaseTimer& operator=(const NavalSimulationPhaseTimer&)=delete;
    void Next(CreatureCpuStage next){
        if(!active||serial!=g_simulationPerformanceObservation.serial)return;
        const auto now=Clock::now();
        g_simulationPerformanceObservation.creatureMs[static_cast<size_t>(stage)]+=std::chrono::duration<double,std::milli>(now-begin).count();
        stage=next;begin=now;++g_simulationPerformanceObservation.creatureCalls[static_cast<size_t>(stage)];
    }
    ~NavalSimulationPhaseTimer(){if(active&&serial==g_simulationPerformanceObservation.serial)
        g_simulationPerformanceObservation.creatureMs[static_cast<size_t>(stage)]+=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();}
};
