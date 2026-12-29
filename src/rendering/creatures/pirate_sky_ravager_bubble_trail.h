#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Include after the Sky model and ShipWake. Entrained air owns a small fixed
// pool; it never competes with the accepted surface splash or explosion pools.
namespace PirateSkyRavager::BubbleTrail
{
inline constexpr std::size_t Capacity=96,PartCapacity=10;
inline constexpr std::uint32_t RngSeed=0x534B5942u; // SKYB
struct Bubble
{
    bool active=false;
    XMFLOAT3 position{},velocity{};
    ExplosionWaterBubbles::Motion motion{};
    float age=0,lifetime=1,size=.35f,waterDepth=0,rotation=0,seed=0,density=0;
    std::uint32_t variant=0;
    std::uint8_t sourcePart=255;
};
inline std::array<Bubble,Capacity> bubbles{};
struct Carry
{
    float remaining=0,travel=0,pathLeft=0,spacing=2;
    std::uint8_t birthsLeft=0;
    bool active=false;
};
inline std::array<Carry,Model::PartCount> carries{};
inline std::uint32_t seed=RngSeed;

inline float Random()
{seed=seed*1664525u+1013904223u;return float(seed>>8u)/16777216.0f;}
inline void Cancel(std::size_t part)
{if(part<Model::PartCount)carries[part]={};}
inline void Suspend() {carries={};}
inline void Reset() {Suspend();bubbles={};seed=RngSeed;}
inline bool Enabled()
{
    return PirateColossusTest::RuntimeEnabled()&&g_game.flow==GameFlow::Playing&&
        g_game.scene==SceneKind::WorldMap&&ShipWake::state.initialized&&
        g_game.debugShipSprayEnabled&&g_game.debugShipWakeWaveFieldEnabled&&
        g_game.debugShipWakeEmissionEnabled&&!g_game.debugShipWakeMapFrozen&&!g_game.pauseMenuOpen;
}
struct QueryTape {
    struct Query {XMFLOAT3 point{};float argument=0,value=0;bool solid=false,valid=false;};
    std::array<Query,1024> values{};std::size_t size=0,cursor=0;bool replay=false,failed=false;
    void Store(const Query& q){if(size<values.size())values[size++]=q;else failed=true;}
    Query Read(const XMFLOAT3& point,float argument,bool solid){
        if(cursor>=size){failed=true;return {};}
        const auto q=values[cursor++];
        if(q.solid!=solid||std::memcmp(&q.point,&point,sizeof(point))||std::memcmp(&q.argument,&argument,sizeof(float)))failed=true;
        return q;
    }
};
inline QueryTape* queryTape=nullptr;
inline std::uint64_t replayCases=0,replayFailures=0,replayQueries=0;
inline float nextReplayTime=0;
inline bool SurfaceOriginal(const XMFLOAT3& point,float time,float& sea)
{
    if(!Model::Finite(point)||!std::isfinite(time)||ShipWake::WetAt({point.x,point.z})<=0)return false;
    SkyWaterFftObservation::Observe(SkyWaterFftObservation::SurfaceQueries);
    sea=SeaWaveHeightAt(point.x,point.z,time);
    return std::isfinite(sea);
}
inline bool Surface(const XMFLOAT3& point,float time,float& sea)
{
    if(queryTape&&queryTape->replay){const auto q=queryTape->Read(point,time,false);sea=q.value;return q.valid;}
    const bool valid=SurfaceOriginal(point,time,sea);
    if(queryTape)queryTape->Store({point,time,sea,false,valid});
    return valid;
}
inline float SolidHeight(const XMFLOAT3& point,float radius)
{
    if(queryTape&&queryTape->replay)return queryTape->Read(point,radius,true).value;
    const float height=ExplosionBubbleSolidHeightAt(point,radius);
    if(queryTape)queryTape->Store({point,radius,height,true,true});
    return height;
}
inline float Radius(const Bubble& bubble,float depth)
{
    // The same pressure radius drives rendering, solid clearance and the
    // actual surface contact. It is independent of the old bubble opacity.
    const float expansion=std::clamp(std::cbrt((10.3f+bubble.motion.birthDepth)/
        (10.3f+std::max(0.0f,depth))),.85f,1.45f);
    return bubble.size*expansion;
}
inline bool Integrate(Bubble& bubble,float dt,float endWorldTime)
{
    if(!bubble.active||!std::isfinite(dt)||dt<0)return false;
    SkyWaterFftObservation::Observe(SkyWaterFftObservation::Integrations);
    float remaining=dt;
    const XMFLOAT3 current{ShipWake::state.current.x,0,ShipWake::state.current.y};
    while(remaining>0) {
        const float h=std::min({remaining,1.0f/30.0f,bubble.lifetime-bubble.age});
        if(h<=0)return false;
        SkyWaterFftObservation::Observe(SkyWaterFftObservation::Steps);
        const float beforeTime=endWorldTime-remaining;
        const auto before=bubble.position;
        float beforeSea=0;if(!Surface(before,beforeTime,beforeSea))return false;
        const float beforeRadius=Radius(bubble,beforeSea-before.y);
        const float oldAge=bubble.age;bubble.age+=h;
        ExplosionWaterBubbles::Advance(bubble.motion,oldAge,bubble.age,current,
            bubble.position,bubble.velocity);
        remaining-=h;
        if(!Model::Finite(bubble.position)||!Model::Finite(bubble.velocity))return false;
        float sea=0;if(!Surface(bubble.position,beforeTime+h,sea))return false;
        bubble.waterDepth=sea-bubble.position.y;
        const float radius=Radius(bubble,bubble.waterDepth);
        if(SolidHeight(bubble.position,radius)>=bubble.position.y-radius)return false;
        if(ExplosionWaterBubbles::Contact(before,bubble.position,beforeSea,sea,beforeRadius,radius).reached)
            return false; // Reaching real water consumes air, without another splash.
        if(bubble.age>=bubble.lifetime)return false;
    }
    return true;
}
inline void AdvanceParticles(float dt)
{
    for(auto& bubble:bubbles)if(bubble.active&&
        !Integrate(bubble,std::min(dt,.1f),g_game.timeSeconds))bubble.active=false;
}
inline bool SameBubble(const Bubble& a,const Bubble& b)
{
    const auto floats=[](const Bubble& v){return std::array<float,19>{{
        v.position.x,v.position.y,v.position.z,v.velocity.x,v.velocity.y,v.velocity.z,
        v.motion.birthDepth,v.motion.terminalRise,v.motion.drag,v.motion.wobblePhase,v.motion.wobbleRate,v.motion.wobbleRadius,
        v.age,v.lifetime,v.size,v.waterDepth,v.rotation,v.seed,v.density}};};
    const auto av=floats(a),bv=floats(b);
    return a.active==b.active&&a.variant==b.variant&&a.sourcePart==b.sourcePart&&
        std::memcmp(av.data(),bv.data(),sizeof(av))==0;
}
// Keep diagnostic snapshots/tape off the ordinary Advance stack and path.
__declspec(noinline) inline void ValidateAdvance(float dt)
{
    const auto before=bubbles;const auto priorCarries=carries;const auto priorSeed=seed;
    QueryTape tape;
    struct TapeScope {
        QueryTape* prior=queryTape;bool observing=SkyWaterFftObservation::active;
        explicit TapeScope(QueryTape& value){queryTape=&value;if(value.replay)SkyWaterFftObservation::active=false;}
        ~TapeScope(){queryTape=prior;SkyWaterFftObservation::active=observing;}
    };
    {TapeScope scope(tape);AdvanceParticles(dt);}
    const auto actual=bubbles;
    bubbles=before;tape.replay=true;
    {TapeScope scope(tape);AdvanceParticles(dt);}
    bool equal=!tape.failed&&tape.cursor==tape.size&&seed==priorSeed;
    for(std::size_t i=0;i<bubbles.size();++i)equal=equal&&SameBubble(actual[i],bubbles[i]);
    for(std::size_t i=0;i<carries.size();++i){const auto& a=carries[i];const auto& b=priorCarries[i];
        const std::array<float,4> av{{a.remaining,a.travel,a.pathLeft,a.spacing}},bv{{b.remaining,b.travel,b.pathLeft,b.spacing}};
        equal=equal&&a.birthsLeft==b.birthsLeft&&a.active==b.active&&std::memcmp(av.data(),bv.data(),sizeof(av))==0;}
    bubbles=actual; // Keep the once-advanced, authenticated real execution.
    ++replayCases;replayQueries+=tape.size;if(!equal)++replayFailures;
    nextReplayTime=g_game.timeSeconds+.5f;
}
inline void Advance(float dt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SkyBubbleAdvance);
    SkyWaterFftObservation::BubbleScope fftScope;
    if(SkyWaterFftObservation::active)for(const auto& b:bubbles)if(b.active)
        SkyWaterFftObservation::Observe(SkyWaterFftObservation::Bubbles);
    if(!std::isfinite(dt)||dt<=0)return;
    if(FftOceanScopedReuse::validate&&replayCases<64&&g_game.timeSeconds>=nextReplayTime&&
        std::any_of(bubbles.begin(),bubbles.end(),[](const Bubble& b){return b.active;}))ValidateAdvance(dt);
    else AdvanceParticles(dt);
}
inline void Spawn(std::size_t part,const XMFLOAT3& pathPoint,const XMFLOAT3& incident,double born)
{
    if(part>=Model::PartCount||!Enabled()||!Model::Finite(pathPoint)||
        !Model::Finite(incident)||!std::isfinite(born))return;
    std::size_t count=0;Bubble* slot=nullptr;
    for(auto& bubble:bubbles) {
        if(bubble.active&&bubble.sourcePart==part)++count;
        else if(!bubble.active&&!slot)slot=&bubble;
    }
    if(count>=PartCapacity||!slot)return;
    const float age=static_cast<float>(ShipWake::state.time-born);
    if(!std::isfinite(age)||age<-.00001f)return;
    const float birthTime=g_game.timeSeconds-std::max(0.0f,age);
    float pathSea=0;if(!Surface(pathPoint,birthTime,pathSea))return;
    const float pathDepth=pathSea-pathPoint.y;
    if(pathDepth<=.15f)return;
    const float angle=Random()*DirectX::XM_2PI,spread=.30f+1.50f*Random();
    auto position=pathPoint;
    position.x+=std::sin(angle)*spread;position.z+=std::cos(angle)*spread;
    position.y+=(Random()-.5f)*std::min(.80f,pathDepth*.35f);
    float sea=0;if(!Surface(position,birthTime,sea))return;
    const float depth=sea-position.y;
    // A shallow source produces a smaller group at the real path. Never push
    // its centre into invented deep water merely to fit the authored radius.
    const float size=std::min(.35f+.50f*Random(),depth*.78f);
    if(size<.12f||ExplosionBubbleSolidHeightAt(position,size)>=position.y-size)return;
    Bubble bubble;bubble.active=true;bubble.position=position;
    bubble.size=size;bubble.waterDepth=depth;bubble.lifetime=4.0f+2.50f*Random();
    bubble.motion.birthDepth=depth;bubble.motion.terminalRise=.50f+.50f*Random();
    bubble.motion.drag=2.4f+1.6f*Random();
    bubble.motion.wobblePhase=Random()*DirectX::XM_2PI;
    bubble.motion.wobbleRate=(Random()<.5f?-1.0f:1.0f)*(2.0f+1.4f*Random());
    bubble.motion.wobbleRadius=.12f+.33f*Random();
    XMFLOAT3 carry{incident.x*.02f,0,incident.z*.02f};
    const float speed=std::hypot(carry.x,carry.z);
    if(speed>3.0f)carry=Model::Mul(carry,3.0f/speed);
    bubble.velocity={carry.x+std::sin(angle)*(.20f+.45f*Random()),
        -std::clamp(.20f+std::max(0.0f,-incident.y)*.018f,.20f,1.20f),
        carry.z+std::cos(angle)*(.20f+.45f*Random())};
    bubble.rotation=Random()*DirectX::XM_2PI;bubble.seed=Random()*997;
    bubble.variant=static_cast<std::uint32_t>(Random()*8);
    bubble.density=.55f+.40f*Random();bubble.sourcePart=static_cast<std::uint8_t>(part);
    // Old groups advanced before the control's substeps. A new group catches
    // up only from its interpolated birth, then is left alone until next frame.
    if(age<bubble.lifetime&&Integrate(bubble,std::max(0.0f,age),g_game.timeSeconds))*slot=bubble;
}
inline void Arm(std::size_t part)
{
    if(part>=Model::PartCount)return;
    if(!Enabled()) {Cancel(part);return;}
    auto& carry=carries[part];
    carry={};carry.active=true;carry.remaining=.75f;
    carry.pathLeft=12.0f+4.0f*Random();carry.spacing=1.80f+.60f*Random();
    carry.birthsLeft=static_cast<std::uint8_t>(PartCapacity);
}
inline void ObservePart(std::size_t part,const XMFLOAT3& before,const XMFLOAT3& position,
    const XMFLOAT3& velocity,float dt,double born,bool rootMoving)
{
    if(part>=Model::PartCount||!carries[part].active)return;
    float sea=0;
    if(!Enabled()||!rootMoving||!Model::Finite(before)||!Model::Finite(position)||
        !Model::Finite(velocity)||velocity.y>.25f||!std::isfinite(dt)||dt<0||
        !std::isfinite(born)||!Surface(position,g_game.timeSeconds,sea)||position.y>=sea) {
        Cancel(part);return;
    }
    if(dt==0)return;
    auto& carry=carries[part];
    const auto delta=Model::Sub(position,before);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    if(!std::isfinite(distance)) {Cancel(part);return;}
    const float timeFraction=std::clamp(carry.remaining/dt,0.0f,1.0f);
    const float covered=std::min(distance*timeFraction,carry.pathLeft);
    float travelled=0,until=carry.spacing-carry.travel;
    while(distance>.00001f&&travelled+until<=covered&&carry.birthsLeft>0) {
        travelled+=until;
        const float fraction=std::clamp(travelled/distance,0.0f,1.0f);
        const auto point=Model::Add(before,Model::Mul(delta,fraction));
        const double sampleBorn=born-double(dt)*double(1.0f-fraction);
        const int groups=Random()<.55f?2:1;
        for(int group=0;group<groups&&carry.birthsLeft>0;++group) {
            --carry.birthsLeft;
            Spawn(part,point,velocity,sampleBorn);
        }
        carry.travel=0;until=carry.spacing;
    }
    carry.travel+=std::max(0.0f,covered-travelled);
    carry.pathLeft=std::max(0.0f,carry.pathLeft-covered);
    carry.remaining=std::max(0.0f,carry.remaining-dt);
    // Birth attempts are spent even on a full pool or invalid wet volume.
    // Distance/time remainders are discarded when air is exhausted or stopped.
    if(carry.birthsLeft==0||carry.remaining<=0||carry.pathLeft<=0)Cancel(part);
}
}
