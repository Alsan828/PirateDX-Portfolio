#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <ostream>

// Observation only. One scope is one actual Sky Water::Advance, never a frame
// cache. Retain at most 32 input identities during that call and 8 x 16 request
// records for later export. No water request, hit rule or publication changes.
namespace SkyWaterFftObservation {
enum Counter : std::size_t {Advances,Bubbles,Integrations,Steps,SurfaceQueries,
    Requests,Hits,Builds,Initializations,BubbleRequests,BubbleHits,BubbleBuilds,
    DistinctBuildKeys,RepeatedBuildKeys,KeyOverflow,DistinctTimes,RepeatedTimes,TimeOverflow,PayloadHits,ComputeBuilds,ValidationBuilds,Count};
inline constexpr const char* names[]{"advances","bubbles","integrations","steps","surface_queries",
    "fft_requests","fft_hits","fft_builds","fft_initializations","bubble_fft_requests","bubble_fft_hits","bubble_fft_builds",
    "distinct_build_keys","repeated_build_keys","key_overflow","distinct_times","repeated_times","time_overflow","fft_payload_hits","fft_compute_builds","fft_validation_builds"};
static_assert(std::size(names)==Count);
using Counts=std::array<std::uint64_t,Count>;
inline Counts counts{};
inline bool active=false,bubble=false;
inline std::uint64_t serial=0,scopeSerial=0;
struct Key {std::array<float,6> inputs{};std::shared_ptr<const void> spectrum,weather;};
inline std::array<Key,32> keys{};
inline std::size_t keyCount=0,timeCount=0;
inline std::array<float,32> times{};
inline double buildMs=0,bubbleBuildMs=0;
struct Request {float time=0,lastTime=0,intensity=0,lastIntensity=0;int key=-1;bool hit=false,bubble=false;};
struct Trace {std::uint64_t serial=0;std::size_t size=0;std::array<Request,16> requests{};};
inline Trace currentTrace;
inline std::array<Trace,8> traces{};
inline std::size_t traceCount=0;
inline std::uint64_t lastTraceSerial=0;
inline void Reset(std::uint64_t value){counts={};serial=value;buildMs=bubbleBuildMs=0;}
inline void ResetCapture(){traceCount=0;lastTraceSerial=0;traces={};}
inline void ObserveBuildMs(float ms){if(active){buildMs+=ms;if(bubble)bubbleBuildMs+=ms;}}
inline std::uint32_t Bits(float value){std::uint32_t bits;std::memcpy(&bits,&value,sizeof(bits));return bits;}
inline void Observe(Counter c,std::uint64_t n=1){if(active)counts[c]+=n;}
struct Scope {
    bool enabled=false;
    explicit Scope(bool capture):enabled(capture){
        if(enabled){active=true;bubble=false;scopeSerial=serial;++counts[Advances];
            keyCount=timeCount=0;currentTrace={};currentTrace.serial=serial;}
    }
    ~Scope(){if(enabled){
        if(counts[RepeatedBuildKeys]&&traceCount<traces.size()&&
           (traceCount==0||serial-lastTraceSerial>=128)){
            traces[traceCount++]=currentTrace;lastTraceSerial=serial;
        }
        for(auto& key:keys)key={};active=false;bubble=false;
    }}
};
struct BubbleScope {
    bool prior=bubble;
    BubbleScope(){if(active)bubble=true;}
    ~BubbleScope(){bubble=prior;}
};
inline void Record(float time,float intensity,float clock,float wind,float storm,float carrier,
    float lastTime,float lastIntensity,bool hit,
    const std::shared_ptr<const void>& spectrum,const std::shared_ptr<const void>& weather)
{
    if(!active||serial!=scopeSerial)return;
    ++counts[Requests];++counts[hit?Hits:Builds];
    if(bubble){++counts[BubbleRequests];++counts[hit?BubbleHits:BubbleBuilds];}
    bool knownTime=false;
    for(std::size_t i=0;i<timeCount;++i)if(Bits(times[i])==Bits(time)){knownTime=true;break;}
    if(knownTime)++counts[RepeatedTimes];
    else if(timeCount<times.size()){times[timeCount++]=time;++counts[DistinctTimes];}
    else ++counts[TimeOverflow];
    int found=-1;
    if(!hit){
        const std::array<float,6> inputs{{time,intensity,clock,wind,storm,carrier}};
        for(std::size_t i=0;i<keyCount;++i)if(keys[i].spectrum==spectrum&&keys[i].weather==weather&&
            std::memcmp(keys[i].inputs.data(),inputs.data(),sizeof(inputs))==0){found=int(i);break;}
        if(found>=0)++counts[RepeatedBuildKeys];
        else if(keyCount<keys.size()){
            ++counts[DistinctBuildKeys];found=int(keyCount);keys[keyCount++]={inputs,spectrum,weather};
        }else ++counts[KeyOverflow];
    }
    if(currentTrace.size<currentTrace.requests.size())
        currentTrace.requests[currentTrace.size++]={time,lastTime,intensity,lastIntensity,found,hit,bubble};
}
inline void Write(std::ostream& out){
    out<<'[';
    for(std::size_t i=0;i<traceCount;++i){if(i)out<<',';const auto& trace=traces[i];
        out<<"{\"simulation_serial\":"<<trace.serial<<",\"requests\":[";
        for(std::size_t j=0;j<trace.size;++j){if(j)out<<',';const auto& r=trace.requests[j];
            out<<"{\"time\":"<<r.time<<",\"previous_time\":"<<r.lastTime
               <<",\"intensity\":"<<r.intensity<<",\"previous_intensity\":"<<r.lastIntensity
               <<",\"time_bits\":"<<Bits(r.time)<<",\"previous_time_bits\":"<<Bits(r.lastTime)
               <<",\"intensity_bits\":"<<Bits(r.intensity)<<",\"previous_intensity_bits\":"<<Bits(r.lastIntensity)
               <<",\"build_key\":"<<r.key<<",\"hit\":"<<(r.hit?"true":"false")
               <<",\"bubble\":"<<(r.bubble?"true":"false")<<'}';}
        out<<"]}";
    }
    out<<']';
}
}
