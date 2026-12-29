#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ostream>

// Render-thread-only recorder observations. No visibility, material, resource
// ownership or draw decision reads these values. No per-object clock reads.
namespace TownSubmissionObservation {
using Clock=std::chrono::steady_clock;
enum class Pass:size_t {Main,Reflection,Shadow0,Shadow1,Shadow2,Count};
enum class Counter:size_t {VisibleQueries,VisiblePasses,Draws,Indices,SolidDraws,CutoutDraws,
    DepthDraws,DepthIndices,PacketColors,SceneQueries,SceneHits,SceneUpdates,
    MaterialQueries,MaterialHits,MaterialCreates,MaterialUpdates,MaterialBinds,Count};
inline constexpr size_t passCount=size_t(Pass::Count),counterCount=size_t(Counter::Count);
inline constexpr const char* passNames[]{"main","reflection","shadow0","shadow1","shadow2"};
inline constexpr const char* counterNames[]{"visible_queries","visible_passes","draws","indices","solid_draws","cutout_draws",
    "depth_draws","depth_indices","packet_colors","scene_queries","scene_hits","scene_updates",
    "material_queries","material_hits","material_creates","material_updates","material_binds"};
static_assert(std::size(passNames)==passCount&&std::size(counterNames)==counterCount);
struct Record {
    bool observed=false;
    std::array<std::array<uint64_t,counterCount>,passCount> counts{};
    std::array<uint64_t,passCount> calls{};
    std::array<double,passCount> ms{};
    double shadowPrepareMs=0;
    uint64_t preparedCasters=0;
    std::array<uint64_t,7> prepassFallback{};
    uint64_t prepassRuns=0,prepassSnapshotUploads=0,prepassStateBindsAvoided=0;
};
inline Record current;
inline bool active=false;
inline Pass pass=Pass::Count;
inline void Begin(bool enabled){active=enabled;pass=Pass::Count;if(enabled){current={};current.observed=true;}}
inline void Add(Counter counter,uint64_t value=1){if(active&&pass!=Pass::Count)current.counts[size_t(pass)][size_t(counter)]+=value;}
inline void Draw(uint32_t indices){Add(Counter::Draws);Add(Counter::Indices,indices);}
class Scope {
    Pass previous=pass,selected;bool enabled=active;Clock::time_point start{};
public:
    explicit Scope(Pass value):selected(value){if(enabled){pass=value;++current.calls[size_t(value)];start=Clock::now();}}
    Scope(const Scope&)=delete;
    ~Scope(){if(enabled){current.ms[size_t(selected)]+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();pass=previous;}}
};
class PrepareScope {
    bool enabled=active;Clock::time_point start{};
public:
    PrepareScope(){if(enabled)start=Clock::now();}
    PrepareScope(const PrepareScope&)=delete;
    ~PrepareScope(){if(enabled)current.shadowPrepareMs+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();}
};
template<class PrepassRecord> inline void CapturePrepass(const PrepassRecord& p){
    if(!active)return;
    static_assert(std::tuple_size<decltype(p.fallback)>::value==7);
    current.prepassFallback=p.fallback;current.prepassRuns=p.runs;
    current.prepassSnapshotUploads=p.snapshotUploads;current.prepassStateBindsAvoided=p.stateBindsAvoided;
}
inline void CsvHeader(std::ostream& out){
    out<<",town_submission_observed,town_shadow_prepare_cpu_ms,town_shadow_prepared_casters";
    for(auto name:passNames){out<<",town_submit_"<<name<<"_calls,town_submit_"<<name<<"_cpu_ms";
        for(auto counter:counterNames)out<<",town_submit_"<<name<<'_'<<counter;}
    out<<",town_submit_prepass_runs,town_submit_prepass_snapshot_uploads,town_submit_prepass_state_binds_avoided";
    for(auto name:{"scope","eligibility","capacity","mutable_resource","constants","pipeline","allocation"})
        out<<",town_submit_prepass_fallback_"<<name;
}
inline void Csv(std::ostream& out,const Record& r){
    out<<','<<r.observed<<',';if(r.observed)out<<r.shadowPrepareMs;
    out<<',';if(r.observed)out<<r.preparedCasters;
    for(size_t i=0;i<passCount;++i){out<<',';if(r.observed)out<<r.calls[i];
        out<<',';if(r.observed&&r.calls[i])out<<r.ms[i];
        for(auto value:r.counts[i]){out<<',';if(r.observed)out<<value;}}
    for(auto value:{r.prepassRuns,r.prepassSnapshotUploads,r.prepassStateBindsAvoided}){out<<',';if(r.observed)out<<value;}
    for(auto value:r.prepassFallback){out<<',';if(r.observed)out<<value;}
}

}
