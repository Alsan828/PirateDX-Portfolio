#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

// Recorder-only, main simulation thread. Nested totals are inclusive; no
// per-query clock, extra water evaluation or gameplay decisions live here.
namespace ShipWaterObservation {
enum class Stage:size_t {Buoyancy,Contacts,Deck,Splash,Integrate,Count};
inline constexpr const char* stageNames[]{"buoyancy","contacts","deck","splash","integrate"};
enum class Counter:size_t {Requests,Hits,Samples,Overflows,Resets,PhysicsUpgrades,VisibleBuilds,
    OceanEvaluations,AtTime,PastAtTime,OceanSamples,Contacts,Steps,ParticleVisits,
    Sheets,Streams,Droplets,Mist,Emitted,Expired,Landings,MistLandings,Count};
inline constexpr const char* counterNames[]{"cache_requests","cache_hits","cache_samples","cache_overflows","cache_resets","cache_physics_upgrades","cache_visible_builds",
    "ocean_evaluations","at_time","past_at_time","ocean_samples","contacts","steps","particle_visits",
    "sheets","streams","droplets","mist","emitted","expired","landings","mist_landings"};
inline constexpr size_t stageCount=static_cast<size_t>(Stage::Count),counterCount=static_cast<size_t>(Counter::Count);
static_assert(std::size(stageNames)==stageCount&&std::size(counterNames)==counterCount);
using Counts=std::array<uint64_t,counterCount>;
struct Observation {
    std::array<double,stageCount> ms{};
    std::array<uint64_t,stageCount> calls{};
    std::array<Counts,stageCount> counters{};
};
inline bool enabled=false;
inline unsigned depth=0;
inline Counts counts{};
inline Observation current;
inline void Begin(bool capture){enabled=capture;depth=0;if(capture){counts={};current={};}}
inline void Add(Counter counter,uint64_t value=1){if(enabled&&depth)counts[static_cast<size_t>(counter)]+=value;}
class Scope {
    using Clock=std::chrono::steady_clock;
    Stage stage;bool active;Counts before{};Clock::time_point start{};
public:
    explicit Scope(Stage value):stage(value),active(enabled){if(active){before=counts;++depth;++current.calls[static_cast<size_t>(stage)];start=Clock::now();}}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    void Finish(){if(active){const auto index=static_cast<size_t>(stage);
        current.ms[index]+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        for(size_t i=0;i<counterCount;++i)current.counters[index][i]+=counts[i]-before[i];
        --depth;active=false;}}
    ~Scope(){Finish();}
};
}
