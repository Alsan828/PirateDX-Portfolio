#pragma once
#include "diagnostics/performance/pirate_naval_performance.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <intrin.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstring>
#include "pirate_contact_pair_index.h"

// Read-only contact geometry for the committed articulated model. The generator
// gives every closed component an outward winding; overlapping components are
// resolved below as a nonzero-winding union, never a hull or a fitted ellipse.
namespace PirateColossusTest::Contacts
{
// The skin is sampled in batches on the main simulation thread. Cache only
// position-independent weather parameters and the published FFT at each time.
namespace StudioWater {
inline bool On(){
    static const bool off=PiratePrologue::Review() && GetEnvironmentVariableW(L"PIRATEDX_STUDIO_NATIVE_CONTACT",nullptr,0);
    return !off && PiratePrologue::Active() && (PiratePrologue::Stage()==7 || PiratePrologue::Stage()==8);
}
inline bool Proof(){
    static const bool verify=PiratePrologue::Review() && GetEnvironmentVariableW(L"PIRATEDX_STUDIO_CONTACT_VERIFY",nullptr,0);
    return verify;
}
using Heights=AmbientProbeWaveHeights<CaptainWaterDefaultSourcesCpu>;
// Same scalar height expression as OceanSpectrumSampleAtOriginalCpu.
// Retain each add/multiply in order (including both spreading directions).
// No slope, crest or cosine is needed for a scalar water height. The wave
// number, direction, travel and base amplitude are shared by a whole pose.
struct HeightPlan final : Heights {
    struct Term { float x,z,k,travel,offset,delta,x2,z2,k2,travel2,scale,gain; bool longWave; };
    struct Carrier {float x,z,k,travel,offset,scale;};
    std::array<Term,kOceanSpectrum.size()> waves{};
    std::array<Carrier,kOceanGerstnerWaveCount> carriers{};
    float instant,packet=0.f,preset;
    // A batch never crosses an update or changes the weather clock. Resolve
    // the first request with the original producer, including its <4 ms
    // reuse rule. Hold only the immutable generation for this one batch.
    // Diagnostic histories that inspect every request keep their old path.
    std::shared_ptr<const FftOceanGenerationOriginalCpu> water;
    float FftHeight(float x,float z){
        if(SceneRebuildObservation::active || SkyWaterFftObservation::active)
            return Fft(x,z,instant).height;
        if(!water){
            const FftOceanDefaultSourcesOriginalCpu producer;
            producer.Update(instant);
            water=producer.History().generation;
        }
        return SampleFftOceanGenerationOriginalCpu(water,x,z).height;
    }
    explicit HeightPlan(float t):Heights(t),instant(t),preset(DebugRainTestPresetWeightForState(State())){
        const auto& sky=Weather(Clock());
        const float windFactor=.70f+SeaWaveIntensity(t)*1.35f+LocalWeatherStorm(sky)*.38f;
        const float shortBoost=.72f+LocalWeatherWind(sky)*.44f+LocalWeatherRain(sky)*.22f;
        for(size_t i=0;i<waves.size();++i){
            auto& row=waves[i];
            const auto& c=kOceanSpectrum[i];
            const float length=std::max(c.wavelength,.10f);
            const auto direction=ResolveOceanWaveDirection(c.dirX,c.dirZ,length,int(i),sky,Clock(),row.gain);
            row.x=direction.x;row.z=direction.y;row.k=XM_2PI/length;
            row.travel=t*std::sqrt(4.53319119f*row.k);
            row.offset=c.phase;
            row.delta=2.399963f*(i+1);
            const float angle=(i<4?.215f:.452f)*((i&1)?1.f:-1.f);
            row.x2=row.x*std::cos(angle)+row.z*std::sin(angle);
            row.z2=row.z*std::cos(angle)-row.x*std::sin(angle);
            row.k2=row.k*((i&1)?1.159f:.877f);
            row.travel2=t*std::sqrt(4.53319119f*row.k2);
            row.scale=c.amplitude*windFactor*(length<7.f?shortBoost:1.f);
            row.longWave=length>12.f;
        }
        for(int i=0;i<kOceanGerstnerWaveCount;++i){
            auto& c=carriers[i];
            const auto& a=ResolvedOceanGerstnerWave(i,t);
            const float length=std::max(.001f,std::sqrt(a.dirX*a.dirX+a.dirZ*a.dirZ));
            c.x=a.dirX/length;c.z=a.dirZ/length;
            c.k=XM_2PI/std::max(.10f,a.wavelength);
            c.travel=t*std::sqrt(4.53319119f*c.k)*a.speed;
            c.offset=a.phase;
            c.scale=a.amplitude*OceanGerstnerAmplitudeScale(t);
        }
    }
    float OceanWaveSetAt(float,float,float) const{return packet;}
    float HeightAt(float x,float z){
        packet=OceanWaveSetAtOriginalCpu(*this,x,z,instant);
        const float swell=.82f+packet*.42f,chop=.96f+packet*.12f;
        float sum=0.f;
        for(const auto& row:waves){
            const float amplitude=row.scale*(row.longWave?swell:chop)*row.gain;
            const float phase=(x*row.x+z*row.z)*row.k+row.travel+row.offset;
            const float crossed=(x*row.x2+z*row.z2)*row.k2+row.travel2+row.offset+row.delta;
            sum+=(.8f*std::sin(phase)+.6f*std::sin(crossed))*amplitude;
        }
        float gerstnerSum=0.f;
        const float gain=.84f+packet*.46f;
        for(const auto& row:carriers)
            gerstnerSum+=std::sin((x*row.x+z*row.z)*row.k+row.travel+row.offset)*(row.scale*gain);
        sum+=gerstnerSum;
        sum+=FftHeight(x,z)*(.86f+packet*.32f);
        sum+=StormSwellSampleAtOriginalCpu(*this,x,z,instant).height;
        return preset>0.f?sum*(1.f+(.20f-1.f)*preset):sum;
    }
};
struct Batch;
inline thread_local Batch* current=nullptr;
inline std::uint64_t calls=0,failed=0,frames=0,segments=0,cutErrors=0;
struct Batch {
    Batch* previous=nullptr;
    std::optional<HeightPlan> wave;
    float time=0;
    Batch():previous(current){if(On())current=this;}
    ~Batch(){current=previous;}
    Batch(const Batch&)=delete;
    float At(const XMFLOAT3& p,float t) {
        if(!wave || t!=time){wave.emplace(t);time=t;}
        const float result=wave->HeightAt(p.x,p.z);
        if(Proof()){
            const float ordinary=SeaWaveHeightAt(p.x,p.z,t);
            ++calls;
            if(std::memcmp(&result,&ordinary,sizeof(float)))++failed;
        }
        return result;
    }
};
inline void Report(){
    char row[248]{};
    std::snprintf(row,sizeof row,"queries=%llu different=%llu cuts=%llu segments=%llu unequal=%llu",
        (unsigned long long)calls,(unsigned long long)failed,(unsigned long long)frames,
        (unsigned long long)segments,(unsigned long long)cutErrors);
    WriteRuntimeDiagnostic("studio_contacts",row);
}
}
// One ambient surface contract for support, intersections and water fragments.
// Differentiate this same function rather than mixing another ocean evaluator.
inline float AmbientHeight(const XMFLOAT3& point,float time)
{return StudioWater::current ? StudioWater::current->At(point,time) : SeaWaveHeightAt(point.x,point.z,time);}
inline float AmbientHeight(const XMFLOAT3& point)
{return AmbientHeight(point,g_game.timeSeconds);}
struct SurfaceMotion
{
    float gradientX=0,gradientZ=0,verticalSpeed=0;
    bool valid=false;
};
inline SurfaceMotion AmbientMotion(const XMFLOAT3& point)
{
    constexpr float spaceStep=1.0f,timeStep=.05f;
    const float time=g_game.timeSeconds;
    SurfaceMotion sample;
    sample.gradientX=(AmbientHeight({point.x+spaceStep,point.y,point.z},time)-
        AmbientHeight({point.x-spaceStep,point.y,point.z},time))/(2*spaceStep);
    sample.gradientZ=(AmbientHeight({point.x,point.y,point.z+spaceStep},time)-
        AmbientHeight({point.x,point.y,point.z-spaceStep},time))/(2*spaceStep);
    sample.verticalSpeed=(AmbientHeight(point,time+timeStep)-AmbientHeight(point,time-timeStep))/(2*timeStep);
    sample.valid=std::isfinite(sample.gradientX)&&std::isfinite(sample.gradientZ)&&std::isfinite(sample.verticalSpeed);
    return sample;
}
struct Segment
{
    XMFLOAT3 a{},b{},point{},localPoint{};
    XMFLOAT2 outward{};
    float length=0;
    std::uint32_t part=0,triangle=0;
};
inline bool AmbientMotions(const std::vector<Segment>& segments,std::vector<SurfaceMotion>& samples)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaAmbientMotions);
    StudioWater::Batch survey;
    samples.clear();
    const float time=g_game.timeSeconds;
    if(!std::isfinite(time))return false;
    for(const auto& segment:segments)if(!Model::Finite(segment.point))return false;
    samples.resize(segments.size());
    if(segments.empty())return true;
    constexpr float spaceStep=1.0f,timeStep=.05f;
    const auto spatial=[&](std::size_t index) {
        const auto& point=segments[index].point;
        auto& sample=samples[index];
        sample.gradientX=(AmbientHeight({point.x+spaceStep,point.y,point.z},time)-
            AmbientHeight({point.x-spaceStep,point.y,point.z},time))/(2*spaceStep);
        sample.gradientZ=(AmbientHeight({point.x,point.y,point.z+spaceStep},time)-
            AmbientHeight({point.x,point.y,point.z-spaceStep},time))/(2*spaceStep);
    };
    // The first point may reuse the legacy FFT's <4ms current-time cache.
    // Keep that hit local to this point, exactly as in the per-point query.
    spatial(0);
    samples[0].verticalSpeed=AmbientHeight(segments[0].point,time+timeStep);
    // Leaving t once forces the remaining spatial queries onto exact t. Batch
    // all other queries by time so +/- .05 cannot rebuild the FFT per point.
    for(std::size_t i=1;i<segments.size();++i)spatial(i);
    for(std::size_t i=1;i<segments.size();++i)
        samples[i].verticalSpeed=AmbientHeight(segments[i].point,time+timeStep);
    for(std::size_t i=0;i<segments.size();++i) {
        auto& sample=samples[i];
        sample.verticalSpeed=(sample.verticalSpeed-AmbientHeight(segments[i].point,time-timeStep))/(2*timeStep);
        sample.valid=std::isfinite(sample.gradientX)&&std::isfinite(sample.gradientZ)&&std::isfinite(sample.verticalSpeed);
        if(!sample.valid){samples.clear();return false;}
    }
    return true;
}
struct Frame
{
    std::vector<Segment> segments;
    std::array<float,Model::PartCount> partMinGap{},partMaxGap{};
    float gap=0,surface=0;
    XMFLOAT3 contact{};
    bool valid=false;
};

// P04: actual ordered outputs match; complete Union CPU improved in both ABBA pairs.
inline bool pairIndexEnabled=true,pairValidationEnabled=false;
inline std::uint32_t pairValidationCalls=0,pairValidationCases=0,pairValidationFailures=0;

namespace Detail
{
constexpr float GridSpacing=8.0f;
constexpr float SurfaceBand=2.5f;
constexpr float RootTolerance=.025f;
constexpr float SegmentTolerance=.002f;
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{return Model::Add(a,Model::Mul(Model::Sub(b,a),t));}
inline double Cross2(double ax,double az,double bx,double bz) {return ax*bz-az*bx;}

struct Vertex {XMFLOAT3 point{};float gap=0;bool exact=false;};
struct Cut {XMFLOAT3 world{},local{};bool valid=false;};

struct Grid
{
    double x=0,z=0;
    std::size_t columns=0,rows=0;
    std::vector<float> values;
    std::vector<std::uint8_t> sampled;
    bool valid=false;
    bool Begin(const XMFLOAT3& lo,const XMFLOAT3& hi)
    {
        valid=false;
        if(!Model::Finite(lo)||!Model::Finite(hi)||lo.x>hi.x||lo.z>hi.z)return false;
        x=std::floor(double(lo.x)/GridSpacing)*GridSpacing;
        z=std::floor(double(lo.z)/GridSpacing)*GridSpacing;
        const double width=std::ceil((double(hi.x)-x)/GridSpacing)+2;
        const double depth=std::ceil((double(hi.z)-z)/GridSpacing)+2;
        // Authored 220/300 m bodies need far fewer cells. Reject corrupt bounds
        // before allocating or querying an arbitrary world-sized rectangle.
        if(width<2||depth<2||width>128||depth>128)return false;
        columns=static_cast<std::size_t>(width);rows=static_cast<std::size_t>(depth);
        values.resize(columns*rows);sampled.assign(columns*rows,0);valid=true;return true;
    }
    float At(std::size_t column,std::size_t row)
    {
        const auto index=row*columns+column;
        if(!sampled[index]) {
            ObserveSeaContact(SeaContactCounter::GridSamples);
            values[index]=AmbientHeight({float(x+column*GridSpacing),0,float(z+row*GridSpacing)});
            sampled[index]=1;
            if(!std::isfinite(values[index]))valid=false;
        }
        return values[index];
    }
    float Height(const XMFLOAT3& p)
    {
        const double fx=(double(p.x)-x)/GridSpacing,fz=(double(p.z)-z)/GridSpacing;
        if(fx<0||fz<0||fx>=double(columns-1)||fz>=double(rows-1)) {valid=false;return 0;}
        const auto ix=static_cast<std::size_t>(std::floor(fx)),iz=static_cast<std::size_t>(std::floor(fz));
        const float tx=float(fx-ix),tz=float(fz-iz);
        const float a=At(ix,iz),b=At(ix+1,iz),c=At(ix,iz+1),d=At(ix+1,iz+1);
        return (a+(b-a)*tx)*(1-tz)+(c+(d-c)*tx)*tz;
    }
};
inline Grid grid;
inline std::array<std::vector<Vertex>,Model::PartCount> vertices;
inline std::array<std::unordered_map<std::uint32_t,Cut>,Model::PartCount> cuts;
inline std::array<XMFLOAT4X4,Model::PartCount> inverseWorld;
inline std::vector<Segment> raw;
inline PirateContactPairs::Index pairIndex;

inline bool Exact(Vertex& vertex)
{
    ObserveSeaContact(SeaContactCounter::ExactQueries);
    if(vertex.exact)return true;
    ObserveSeaContact(SeaContactCounter::ExactSamples);
    const float water=AmbientHeight(vertex.point);
    if(!std::isfinite(water))return false;
    vertex.gap=vertex.point.y-water;vertex.exact=true;return true;
}

inline const Cut& EdgeCut(std::size_t part,std::uint16_t first,std::uint16_t second)
{
    ObserveSeaContact(SeaContactCounter::EdgeQueries);
    const auto low=std::min(first,second),high=std::max(first,second);
    const std::uint32_t key=(std::uint32_t(low)<<16)|high;
    const auto old=cuts[part].find(key);if(old!=cuts[part].end()){ObserveSeaContact(SeaContactCounter::EdgeHits);return old->second;}
    Cut cut;
    const auto& a=vertices[part][low];const auto& b=vertices[part][high];
    float lo=0,hi=1,fa=a.gap,fb=b.gap;
    float bestT=std::abs(fa)<std::abs(fb)?0.0f:1.0f;
    float bestError=std::min(std::abs(fa),std::abs(fb));
    if(bestError<=RootTolerance)cut.valid=true;
    else if((fa<0)!=(fb<0)) {
        // Shared edges use this same cached zero, so neighbouring triangles
        // meet exactly. Every trial stays on the original model edge.
        for(int iteration=0;iteration<12;++iteration) {
            float t=(lo*fb-hi*fa)/(fb-fa);
            t=std::clamp(t,lo+(hi-lo)*.08f,hi-(hi-lo)*.08f);
            const auto point=Lerp(a.point,b.point,t);
            ObserveSeaContact(SeaContactCounter::EdgeSamples);
            const float water=AmbientHeight(point);
            if(!std::isfinite(water))break;
            const float f=point.y-water,error=std::abs(f);
            if(error<bestError) {bestT=t;bestError=error;}
            if(error<=RootTolerance) {cut.valid=true;break;}
            if((fa<0)==(f<0)) {lo=t;fa=f;} else {hi=t;fb=f;}
        }
        cut.valid=bestError<=RootTolerance;
    }
    if(cut.valid) {
        cut.world=Lerp(a.point,b.point,bestT);
        cut.local=Lerp(Model::positions[part][low],Model::positions[part][high],bestT);
    }
    return cuts[part].emplace(key,cut).first->second;
}

// During the breach the plate, crest, fins and tail intersect in many
// small disjoint loops. Form a conservative set by intersecting the X and
// Z projections, then enumerate only live bits in source triangle order.
// All intersections, probes, windings and segment keys remain scalar.
struct Strips {
    using Bits=std::uint64_t;
    using List=std::vector<std::uint32_t>;
    static constexpr unsigned count=128;
    unsigned words=0;
    std::size_t references=0;
    struct Axis {
        double low=0.,scale=0.;
        std::vector<Bits> expanded,overlap;
        unsigned Index(double p)const{
            return unsigned(std::clamp((p-low)*scale,0.,double(count-1)));
        }
        void Begin(double lo,double hi,unsigned n){
            low=lo;scale=(count-1.)/std::max(hi-lo,.5);
            expanded.assign(count*n,0);overlap.assign(count*n,0);
        }
        unsigned Add(unsigned i,unsigned n,float a,float b){
            const float lo=std::min(a,b),hi=std::max(a,b);
            const Bits bit=Bits(1)<<(i%64);
            auto enter=[&](auto& bins,double l,double h) {
                const auto first=Index(l),last=Index(h);
                for(unsigned u=first;u<=last;++u)bins[u*n+i/64]|=bit;
                return 1+last-first;
            };
            // .60 m / .25 = 2.4 m is the greatest distance that can
            // reduce the probe. This second set only accelerates that query.
            enter(expanded,double(lo)-2.5,double(hi)+2.5);
            return enter(overlap,lo-.001f,hi+.001f);
        }
        Bits Span(unsigned l,unsigned h,unsigned n,unsigned w) const{
            Bits b=overlap[l*n+w];
            while(l<h)b|=overlap[(++l)*n+w];
            return b;
        }
    } x,z;
    List pairs,probe,crossing;
    static void Append(List& out,unsigned w,Bits v){
        while(v){
            unsigned long k;
            _BitScanForward64(&k,v);
            out.push_back(w*64+unsigned(k));
            v&=v-1;
        }
    }
    bool Prepare(){
        if(raw.size()<48 || raw.size()>4096)return false;
        double x0=raw[0].a.x,x1=x0,z0=raw[0].a.z,z1=z0;
        for(const auto& s:raw){
            if(!Model::Finite(s.a)||!Model::Finite(s.b))return false;
            x0=std::min(x0,double(std::min(s.a.x,s.b.x)));
            x1=std::max(x1,double(std::max(s.a.x,s.b.x)));
            z0=std::min(z0,double(std::min(s.a.z,s.b.z)));
            z1=std::max(z1,double(std::max(s.a.z,s.b.z)));
        }
        words=unsigned((raw.size()+63)/64);
        pairs.reserve(raw.size());probe.reserve(raw.size());crossing.reserve(raw.size());
        x.Begin(x0,x1,words);z.Begin(z0,z1,words);references=0;
        unsigned i=0;
        for(const auto& s:raw){
            references+=x.Add(i,words,s.a.x,s.b.x)+z.Add(i,words,s.a.z,s.b.z);
            ++i;
        }
        return true;
    }
    const List& Pairs(const Segment& s){
        const auto xl=x.Index(std::min(s.a.x,s.b.x)),xh=x.Index(std::max(s.a.x,s.b.x));
        const auto zl=z.Index(std::min(s.a.z,s.b.z)),zh=z.Index(std::max(s.a.z,s.b.z));
        pairs.clear();
        for(unsigned w=0;w<words;++w){
            const auto m=x.Span(xl,xh,words,w);
            if(m)Append(pairs,w,m & z.Span(zl,zh,words,w));
        }
        return pairs;
    }
    const List& AtProbe(const XMFLOAT3& p){
        const auto a=x.Index(p.x)*words,b=z.Index(p.z)*words;
        probe.clear();
        for(unsigned w=0;w<words;++w)Append(probe,w,x.expanded[a+w]&z.expanded[b+w]);
        return probe;
    }
    const List& At(double p){
        const auto a=z.Index(p)*words;
        crossing.clear();
        for(unsigned w=0;w<words;++w)Append(crossing,w,z.overlap[a+w]);
        return crossing;
    }
};
inline Strips strips;
inline bool Inside(double x,double z,bool quick)
{
    const auto* selected=quick?&strips.At(z):nullptr;
    const auto count=selected?selected->size():raw.size();
    ObserveSeaContact(SeaContactCounter::InsideVisits,count);
    int winding=0;
    for(size_t i=0;i<count;++i){
        const auto& s=raw[selected?(*selected)[i]:i];
        const double az=s.a.z,bz=s.b.z;
        if((az<=z&&bz>z)||(az>z&&bz<=z)) {
            const double side=Cross2(double(s.b.x)-s.a.x,bz-az,x-s.a.x,z-az);
            if(az<=z&&side>0)++winding;
            else if(az>z&&side<0)--winding;
        }
    }
    return winding!=0;
}

struct Key
{
    std::array<std::int64_t,4> values{};
    bool operator==(const Key& other) const {return values==other.values;}
};
struct KeyHash
{
    std::size_t operator()(const Key& key) const noexcept
    {
        std::size_t hash=0;
        for(const auto value:key.values)hash^=std::hash<std::int64_t>{}(value)+
            std::size_t(0x9e3779b9u)+(hash<<6)+(hash>>2);
        return hash;
    }
};
inline Key SegmentKey(const Segment& s)
{
    constexpr double quantization=.02;
    std::array<std::int64_t,2> a{{std::llround(s.a.x/quantization),std::llround(s.a.z/quantization)}};
    std::array<std::int64_t,2> b{{std::llround(s.b.x/quantization),std::llround(s.b.z/quantization)}};
    if(b<a)std::swap(a,b);
    return {{{a[0],a[1],b[0],b[1]}}};
}

template<bool UsePairIndex>
inline void UnionBoundaryImpl(Frame& output)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaContactUnion);
    const bool quick=UsePairIndex && StudioWater::On() && strips.Prepare();
    const bool indexed=UsePairIndex && (quick || pairIndex.Build(raw));
    if constexpr(UsePairIndex) {
        ObserveSeaContact(indexed?SeaContactCounter::IndexBuilds:SeaContactCounter::IndexFallbacks);
        if(indexed)ObserveSeaContact(SeaContactCounter::IndexReferences,quick?strips.references:pairIndex.References());
    }
    if(!indexed)ObserveSeaContact(SeaContactCounter::UnionPairVisits,
        static_cast<std::uint64_t>(raw.size())*(raw.empty()?0:raw.size()-1));
    std::unordered_set<Key,KeyHash> seen;
    std::vector<double> split;
    for(std::size_t i=0;i<raw.size();++i) {
        const auto& s=raw[i];
        const double dx=double(s.b.x)-s.a.x,dz=double(s.b.z)-s.a.z,l2=dx*dx+dz*dz;
        split.assign({0,1});
        const auto* candidates=quick?&strips.Pairs(s):indexed?&pairIndex.Query(i):nullptr;
        const auto candidateCount=indexed?candidates->size():raw.size();
        if(indexed)ObserveSeaContact(SeaContactCounter::UnionPairVisits,candidateCount-1);
        for(std::size_t candidate=0;candidate<candidateCount;++candidate) {
            const std::size_t j=indexed?(*candidates)[candidate]:candidate;
            if(i==j)continue;
            const auto& o=raw[j];
            if(std::max(s.a.x,s.b.x)<std::min(o.a.x,o.b.x)-.001f ||
                std::min(s.a.x,s.b.x)>std::max(o.a.x,o.b.x)+.001f ||
                std::max(s.a.z,s.b.z)<std::min(o.a.z,o.b.z)-.001f ||
                std::min(s.a.z,s.b.z)>std::max(o.a.z,o.b.z)+.001f)continue;
            ObserveSeaContact(SeaContactCounter::UnionPairAabbPass);
            const double ox=double(o.b.x)-o.a.x,oz=double(o.b.z)-o.a.z;
            const double qx=double(o.a.x)-s.a.x,qz=double(o.a.z)-s.a.z;
            const double denominator=Cross2(dx,dz,ox,oz);
            if(std::abs(denominator)>1.e-9*std::sqrt(l2*(ox*ox+oz*oz))) {
                const double t=Cross2(qx,qz,ox,oz)/denominator,u=Cross2(qx,qz,dx,dz)/denominator;
                if(t>0&&t<1&&u>=0&&u<=1)split.push_back(t);
            } else if(std::abs(Cross2(qx,qz,dx,dz))<=.001*std::sqrt(l2)) {
                // Split coincident runs too, so equal subsegments can be deduplicated.
                for(const auto& p:{o.a,o.b}) {
                    const double t=((double(p.x)-s.a.x)*dx+(double(p.z)-s.a.z)*dz)/l2;
                    if(t>0&&t<1)split.push_back(t);
                }
            }
        }
        std::sort(split.begin(),split.end());
        split.erase(std::unique(split.begin(),split.end(),[](double a,double b){return std::abs(a-b)<1.e-6;}),split.end());
        for(std::size_t piece=1;piece<split.size();++piece) {
            const float lo=float(split[piece-1]),hi=float(split[piece]);
            Segment segment=s;segment.a=Lerp(s.a,s.b,lo);segment.b=Lerp(s.a,s.b,hi);
            const auto delta=Model::Sub(segment.b,segment.a);
            segment.length=std::sqrt(Model::Dot(delta,delta));
            if(segment.length<SegmentTolerance)continue;
            segment.point=Model::Mul(Model::Add(segment.a,segment.b),.5f);
            // Transform inversion is exact for the already committed affine pose.
            segment.localPoint=Model::Transform(segment.point,inverseWorld[segment.part]);
            // A fixed metre-scale probe could jump across a true fin gap, or
            // escape a thin covering solid and keep an internal seam. Stay
            // inside one quarter of the nearest distinct projected boundary.
            double probe=.60;
            const auto* local=quick?&strips.AtProbe(segment.point):nullptr;
            const auto checks=quick?local->size():raw.size();
            ObserveSeaContact(SeaContactCounter::ProbeVisits,checks?checks-1:0);
            for(std::size_t v=0;v<checks;++v) {
                const auto j=quick?(*local)[v]:v;
                if(j==i)continue;
                const auto& edge=raw[j];
                if constexpr(UsePairIndex)if(quick && (double(std::min(edge.a.x,edge.b.x))-segment.point.x>4.*probe+.0001 ||
                     double(segment.point.x)-std::max(edge.a.x,edge.b.x)>4.*probe+.0001 ||
                     double(std::min(edge.a.z,edge.b.z))-segment.point.z>4.*probe+.0001 ||
                     double(segment.point.z)-std::max(edge.a.z,edge.b.z)>4.*probe+.0001))continue;
                const double ex=double(edge.b.x)-edge.a.x,ez=double(edge.b.z)-edge.a.z;
                const double distance2=ex*ex+ez*ez;
                if(distance2<=1.e-12)continue;
                const double t=std::clamp(((double(segment.point.x)-edge.a.x)*ex+
                    (double(segment.point.z)-edge.a.z)*ez)/distance2,0.0,1.0);
                const double distance=std::hypot(double(segment.point.x)-edge.a.x-t*ex,
                    double(segment.point.z)-edge.a.z-t*ez);
                if(distance>1.e-7)probe=std::min(probe,distance*.25);
            }
            const bool hidden=Inside(segment.point.x+segment.outward.x*probe,
                segment.point.z+segment.outward.y*probe,quick);
            if(hidden||!seen.insert(SegmentKey(segment)).second)continue;
            output.segments.push_back(segment);
        }
    }
}
inline bool SameSegments(const std::vector<Segment>& a,const std::vector<Segment>& b)
{
    if(a.size()!=b.size())return false;
    for(std::size_t i=0;i<a.size();++i) {
        if(std::memcmp(&a[i].a,&b[i].a,sizeof(XMFLOAT3))||std::memcmp(&a[i].b,&b[i].b,sizeof(XMFLOAT3))||
            std::memcmp(&a[i].point,&b[i].point,sizeof(XMFLOAT3))||
            std::memcmp(&a[i].localPoint,&b[i].localPoint,sizeof(XMFLOAT3))||
            std::memcmp(&a[i].outward,&b[i].outward,sizeof(XMFLOAT2))||
            std::memcmp(&a[i].length,&b[i].length,sizeof(float))||
            a[i].part!=b[i].part||a[i].triangle!=b[i].triangle)return false;
    }
    return true;
}
inline void UnionBoundary(Frame& output)
{
    if(StudioWater::On() && StudioWater::Proof()){
        Frame direct=output;
        UnionBoundaryImpl<false>(direct);
        UnionBoundaryImpl<true>(output);
        ++StudioWater::frames;
        StudioWater::segments+=output.segments.size();
        if(!SameSegments(direct.segments,output.segments))++StudioWater::cutErrors;
        StudioWater::Report();
        return;
    }
    if(pairValidationEnabled&&pairValidationCases<64&&(pairValidationCalls++%16)==0) {
        // Union reads raw/inverseWorld only and performs no water query. Both
        // outputs start from the very same already-completed geometry frame.
        Frame direct=output,candidate=output;
        UnionBoundaryImpl<false>(direct);UnionBoundaryImpl<true>(candidate);
        const bool equal=SameSegments(direct.segments,candidate.segments)&&
            std::memcmp(direct.partMinGap.data(),candidate.partMinGap.data(),sizeof(direct.partMinGap))==0&&
            std::memcmp(direct.partMaxGap.data(),candidate.partMaxGap.data(),sizeof(direct.partMaxGap))==0&&
            std::memcmp(&direct.contact,&candidate.contact,sizeof(XMFLOAT3))==0&&
            std::memcmp(&direct.gap,&candidate.gap,sizeof(float))==0&&
            std::memcmp(&direct.surface,&candidate.surface,sizeof(float))==0&&direct.valid==candidate.valid;
        ++pairValidationCases;if(!equal)++pairValidationFailures;
        output=std::move(direct);return;
    }
    if(pairIndexEnabled)UnionBoundaryImpl<true>(output);
    else UnionBoundaryImpl<false>(output);
}
} // namespace Detail

// Explicit accepted/interpolated pose input for contact sweeps. Geometry,
// union and ambient-water evaluation are identical to the current-pose path;
// sampling never publishes temporary transforms into the live Model state.
inline bool BuildAt(Frame& output,const std::array<XMFLOAT4X4,Model::PartCount>& world,
    const XMFLOAT3& boundsMin,const XMFLOAT3& boundsMax)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaContactBuild);
    CreaturePerformanceTimer geometryObserver(CreatureCpuStage::SeaContactGeometry);
    StudioWater::Batch survey;
    using namespace Detail;
    output.valid=false;output.segments.clear();output.contact={};output.surface=0;
    const float infinity=std::numeric_limits<float>::infinity();
    output.gap=infinity;output.partMinGap.fill(infinity);output.partMaxGap.fill(-infinity);
    raw.clear();
    const bool skipDryEdges=Frame45::plan.on && StudioWater::On();
    if(!Model::ready||!grid.Begin(boundsMin,boundsMax))return false;
    for(std::size_t part=0;part<Model::PartCount;++part) {
        const auto& local=Model::positions[part];const auto& topology=Model::indices[part];
        if(local.empty()||topology.empty()||topology.size()%3)return false;
        XMStoreFloat4x4(&inverseWorld[part],XMMatrixInverse(nullptr,XMLoadFloat4x4(&world[part])));
        auto& points=vertices[part];points.resize(local.size());cuts[part].clear();
        ObserveSeaContact(SeaContactCounter::Vertices,local.size());
        for(std::size_t vertex=0;vertex<local.size();++vertex) {
            auto& v=points[vertex];v.point=Model::Transform(local[vertex],world[part]);v.exact=false;
            if(!Model::Finite(v.point))return false;
            v.gap=v.point.y-grid.Height(v.point);if(!grid.valid)return false;
        }
        for(std::size_t index=0;index<topology.size();index+=3) {
            ObserveSeaContact(SeaContactCounter::Triangles);
            const std::array<std::uint16_t,3> ids{{topology[index],topology[index+1],topology[index+2]}};
            if(ids[0]>=points.size()||ids[1]>=points.size()||ids[2]>=points.size())return false;
            const float lo=std::min({points[ids[0]].gap,points[ids[1]].gap,points[ids[2]].gap});
            const float hi=std::max({points[ids[0]].gap,points[ids[1]].gap,points[ids[2]].gap});
            if(lo>SurfaceBand||hi<-SurfaceBand)continue;
            ObserveSeaContact(SeaContactCounter::NearBandTriangles);
            for(const auto id:ids)if(!Exact(points[id]))return false;
            const bool allOn=std::all_of(ids.begin(),ids.end(),[&](auto id){return std::abs(points[id].gap)<=RootTolerance;});
            if(allOn)continue; // Coplanar area has no unique waterline direction.
            std::array<Cut,3> intersections{};std::size_t count=0;
            for(std::size_t edge=0;edge<3;++edge) {
                // Exact() resolved all three endpoints before this test.
                // Only skip pairs that EdgeCut would cache as an empty cut.
                // Zero crossings and both sides of its tolerance stay live.
                if(skipDryEdges){
                    const float f0=points[ids[edge]].gap, f1=points[ids[(edge+1)%3]].gap;
                    if((f0>RootTolerance && f1>RootTolerance) ||
                        (f0<-RootTolerance && f1<-RootTolerance))continue;
                }
                const auto& cut=EdgeCut(part,ids[edge],ids[(edge+1)%3]);
                if(!cut.valid)continue;
                bool duplicate=false;
                for(std::size_t previous=0;previous<count;++previous) {
                    const auto d=Model::Sub(cut.world,intersections[previous].world);
                    if(Model::Dot(d,d)<SegmentTolerance*SegmentTolerance)duplicate=true;
                }
                if(!duplicate)intersections[count++]=cut;
            }
            if(count!=2)continue;
            const auto& a=points[ids[0]].point;const auto& b=points[ids[1]].point;const auto& c=points[ids[2]].point;
            const auto normal=Model::Cross(Model::Sub(b,a),Model::Sub(c,a));
            XMFLOAT2 outward{normal.x,normal.z};
            // Restrict the outward face normal to the sea tangent before its
            // XZ projection: n.xz + n.y * waterGradient. This also handles a
            // horizontal fin meeting a sloped wave without reversing a loop.
            const XMFLOAT3 wa{a.x,a.y-points[ids[0]].gap,a.z},wb{b.x,b.y-points[ids[1]].gap,b.z},wc{c.x,c.y-points[ids[2]].gap,c.z};
            const auto sea=Model::Cross(Model::Sub(wb,wa),Model::Sub(wc,wa));
            if(std::abs(sea.y)>1.e-8f)
                outward={normal.x-normal.y*sea.x/sea.y,normal.z-normal.y*sea.z/sea.y};
            const float norm=std::hypot(outward.x,outward.y);
            if(norm<=1.e-10f||!std::isfinite(norm))continue;
            outward={outward.x/norm,outward.y/norm};
            auto first=intersections[0],second=intersections[1];
            // Orient every projected boundary with its solid on the left.
            const auto tangent=Model::Sub(second.world,first.world);
            if(tangent.x*(-outward.y)+tangent.z*outward.x<0)std::swap(first,second);
            const auto delta=Model::Sub(second.world,first.world);
            const float projectedLength=std::hypot(delta.x,delta.z);
            if(projectedLength<SegmentTolerance)continue;
            // Use the exact projected chord normal, with the outward sign
            // supplied by the authored face. This keeps tiny outside probes
            // on the proper side even while the ambient water is curved.
            outward={delta.z/projectedLength,-delta.x/projectedLength};
            Segment segment;segment.a=first.world;segment.b=second.world;segment.outward=outward;
            segment.point=Model::Mul(Model::Add(segment.a,segment.b),.5f);
            segment.localPoint=Model::Mul(Model::Add(first.local,second.local),.5f);
            segment.length=std::sqrt(Model::Dot(delta,delta));
            segment.part=static_cast<std::uint32_t>(part);segment.triangle=static_cast<std::uint32_t>(index/3);
            raw.push_back(segment);
        }
        for(const auto& vertex:points) {
            output.partMinGap[part]=std::min(output.partMinGap[part],vertex.gap);
            output.partMaxGap[part]=std::max(output.partMaxGap[part],vertex.gap);
            if(vertex.gap<output.gap) {
                output.gap=vertex.gap;
                output.contact={vertex.point.x,vertex.point.y-vertex.gap,vertex.point.z};
            }
        }
    }
    if(!std::isfinite(output.gap))return false;
    output.surface=AmbientHeight(output.contact);
    if(!std::isfinite(output.surface))return false;
    output.contact.y=output.surface;
    geometryObserver.Finish();
    ObserveSeaContact(SeaContactCounter::RawSegments,raw.size());
    if(g_navalPerformanceCapture) {
        auto& peak=g_simulationPerformanceObservation.seaContactCounts[static_cast<size_t>(SeaContactCounter::RawPeak)];
        peak=std::max(peak,static_cast<std::uint64_t>(raw.size()));
    }
    UnionBoundary(output);
    ObserveSeaContact(SeaContactCounter::FinalSegments,output.segments.size());
    ObserveSeaContact(SeaContactCounter::SuccessfulBuilds);
    output.valid=true;return true; // Empty segments also describe an all-dry/all-wet pose.
}

inline bool Build(Frame& output)
{return BuildAt(output,Model::world,Model::worldBoundsMin,Model::worldBoundsMax);}
inline Frame Build() {Frame result;Build(result);return result;}
inline void Clear()
{
    Detail::grid={};
    Detail::pairIndex={};
    for(auto& part:Detail::vertices)std::vector<Detail::Vertex>().swap(part);
    for(auto& part:Detail::cuts)std::unordered_map<std::uint32_t,Detail::Cut>().swap(part);
    Detail::inverseWorld={};
    std::vector<Segment>().swap(Detail::raw);
}
} // namespace PirateColossusTest::Contacts
