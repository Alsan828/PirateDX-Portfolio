#pragma once
#include <array>
#include <vector>
#include <limits>
#include "pirate_leviathan_water_contact.h"
#include "rendering/creatures/pirate_leviathan_breaker_mesh.h"
#include "rendering/creatures/pirate_leviathan_planing_spray.h"

// Simulation-owned water response for the explicit leviathan lab. The ambient
// water query remains the support reference: emitted wakes never lift their
// own emitter. Rendering consumes world-space particles without advancing them.
namespace PirateColossusTest::Water
{
inline constexpr std::uint32_t Source=ShipWake::ForwardWave::Source;
enum class Kind { Curtain,Crown,Chunk,Droplet,Mist,Whitewater,Tongue,Drain,Fragment,WakeSheet };
struct Particle
{
    bool active=true;
    Kind kind=Kind::Droplet;
    XMFLOAT3 position{},velocity{},birthVelocity{};
    float age=0,duration=1,width=1,height=1,depth=1,yaw=0,phase=0,intensity=1;
    std::uint32_t variant=0;
    float seaY=0,birthPitch=0;
    // Detached planing sheets retain their own birth context through NPC
    // swaps, stopping and form changes. Each physical curl tears only once.
    float planingLength=0,planingStrength=0;
    std::uint32_t planingSeed=0;
    std::uint8_t planingShedMask=0;
};

// A visual attachment to ONE already emitted signed wave. The shared wake
// history remains its only displacement owner; this copy holds birth data.
struct SwimBreaker
{
    Particle sheet;
    ShipWake::Particle wave;
    std::array<XMFLOAT3,3> roots{},tips{},tipVelocities{};
    float crestHeight=0,curl=0,tear=0,power=0;
    std::uint8_t shedMask=0;
    bool mistShed=false,impact=false;
};
inline constexpr std::array<float,3> SwimLobeOffsets={-.33f,0.0f,.34f};
inline constexpr std::array<float,3> SwimLobeWidths={.35f,.40f,.32f};
inline std::vector<SwimBreaker> breakers;
inline std::uint64_t breakerWakeReset=0;

struct PartHistory
{
    XMFLOAT4X4 world{};
    float minGap=0,maxGap=0,entryAge=10,drainLeft=0,lastRising=0;
    float entrySpeed=0,entryDepth=0,entryTravelLeft=0;
    double waveCredit=0,foamCredit=0,sprayCredit=0;
    // The Body slot owns the actor-wide distance scheduler; NPC history swaps
    // carry it together with the actual material contact history.
    double planingDistance=0;
    bool planingActive=false;
    float planingPower=0;
    bool dryArmed=false,entered=false;
    bool exitBurstUsed=false;
    std::uint32_t sequence=0;
    std::vector<Contacts::Segment> lastLine;
};
struct LineMotion
{
    const Contacts::Segment* line=nullptr;
    XMFLOAT3 velocity{};
    float push=0,closing=0,rising=0,release=0,entry=0,impactSpeed=0,waveWeight=0,foamWeight=0,sprayWeight=0;
};
inline std::vector<Particle> particles;
inline std::array<PartHistory,Model::PartCount> history;
inline Contacts::Frame contactFrame;
inline XMFLOAT3 previousRoot{};
inline XMFLOAT3 previousBoundsMin{},previousBoundsMax{};
inline float previousSampleTime=0,pendingEntrySpeed=0,sinceAir=10;
inline bool pendingWaterLanding=false;
inline float sampleTime=0;
inline bool baseline=false,previousFlight=false,cycle=false,tookOff=false,landed=false;
inline std::uint32_t seed=0x4c455649u;
inline std::uint64_t takeoffs=0,landings=0,packets=0;
inline float Random()
{seed=seed*1664525u+1013904223u;return float(seed>>8u)/16777216.0f;}
inline bool Wet(const XMFLOAT3& p) {return Model::Finite(p)&&ShipWake::WetAt({p.x,p.z})>0;}
inline void RemoveWaves()
{
    auto& list=ShipWake::state.particles;
    const auto end=std::remove_if(list.begin(),list.end(),[](const auto& p){
        return p.source==Source || p.source==ShipWake::ForwardWave::SwellSource ||
            p.source==ShipWake::kPlaningFoamSource;
    });
    if(end!=list.end()) {list.erase(end,list.end());++ShipWake::state.revision;}
}
inline void Suspend()
{
    baseline=false;sampleTime=0;contactFrame.segments.clear();
    pendingEntrySpeed=0;pendingWaterLanding=false;
    for(auto& part:history) {
        part.waveCredit=part.foamCredit=part.sprayCredit=0;
        part.planingDistance=0;
        part.planingActive=false;
        part.planingPower=0;
        part.drainLeft=0;part.entryTravelLeft=0;part.lastLine.clear();
    }
}
// Detach only the body emitter. Born particles and wave packets already own
// their world-space trajectories and must survive a normal return to ship.
inline void DetachBody()
{
    Suspend();history={};contactFrame={};
    previousFlight=cycle=tookOff=landed=false;previousRoot={};sinceAir=10;
}
inline void Reset()
{
    // Removing/recreating one NPC cannot erase the other body's born waves.
    // Only the full player/session shutdown performs the shared source purge.
    if(!processingNpc)RemoveWaves();
    particles.clear();breakers.clear();DetachBody();
    breakerWakeReset=ShipWake::state.resets;
    takeoffs=landings=packets=0;seed=0x4c455649u;
}
inline bool ResidualImpactEnabled()
{
    return RuntimeEnabled() && g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap &&
        ShipWake::state.initialized &&
        g_game.debugShipWakeWaveFieldEnabled && g_game.debugShipWakeEmissionEnabled &&
        !g_game.debugShipWakeMapFrozen && !g_game.pauseMenuOpen;
}
inline bool EmissionEnabled()
{return BodyActive() && Model::ready && ResidualImpactEnabled();}
inline bool AddWave(const XMFLOAT3& position,XMFLOAT2 direction,float radius,float width,
    float amplitude,float wavelength,float life,bool detachedImpact=false,ShipWake::Particle* emitted=nullptr,
    std::uint32_t authoredSource=Source)
{
    if(!(detachedImpact?ResidualImpactEnabled():EmissionEnabled()) || !Wet(position) || amplitude<=0)return false;
    ShipWake::Particle p;
    p.origin={position.x-ShipWake::state.currentOffset.x,position.z-ShipWake::state.currentOffset.y};
    p.direction=ShipWake::Unit(direction);p.born=ShipWake::state.time;
    p.radius=radius;p.width=width;p.energy=amplitude;p.wavelength=wavelength;p.life=life;
    p.source=authoredSource;p.seed=17+Random()*96;
    // No radial kernel: the propagation axis is the exposed contact normal,
    // with a finite crest span along that individual piece of the body.
    if(wavelength==0) {p.aeration=.68f;p.shear=.72f;}
    ShipWake::AppendParticle(ShipWake::state,p);++ShipWake::state.emitted;
    ++ShipWake::state.revision;++packets;
    if(emitted)*emitted=p; // AppendParticle has now filled k, omega and cg.
    return true;
}
inline void Foam(const XMFLOAT3& p,XMFLOAT2 direction,float width,float length,float mass,float life,
    bool detachedImpact=false,std::uint32_t authoredSource=Source)
{AddWave(p,direction,length,width,mass,0,life,detachedImpact,nullptr,authoredSource);}
inline void Spawn(Kind kind,XMFLOAT3 position,XMFLOAT3 velocity,float width,float height,float depth,
    float duration,float yaw,float intensity,float birthPitch=0,float planingStrength=0)
{
    if(!g_game.debugShipSprayEnabled || !Wet(position))return;
    if(!Model::Finite(position)||!Model::Finite(velocity))return;
    Particle p;p.kind=kind;p.position=position;p.velocity=p.birthVelocity=velocity;
    p.width=width;p.height=height;p.depth=depth;p.duration=duration;p.yaw=yaw;p.intensity=intensity;
    p.birthPitch=birthPitch;
    p.phase=Random()*DirectX::XM_2PI;p.variant=static_cast<std::uint32_t>(Random()*8);
    if(kind==Kind::WakeSheet) {
        p.planingLength=Model::length;p.planingStrength=planingStrength;p.planingSeed=seed;
    }
    p.seaY=Contacts::AmbientHeight(position);
    if(std::isfinite(p.seaY))particles.push_back(p);
}

inline float BreakerEase(float low,float high,float value)
{
    const float t=std::clamp((value-low)/(high-low),0.0f,1.0f);
    return t*t*(3-2*t);
}

inline float CrestLobeProgress(const SwimBreaker& breaker,std::size_t lobe)
{
    constexpr std::array<float,3> starts={0,.07f,.14f};
    constexpr std::array<float,3> ends={.82f,.92f,1.0f};
    const auto order=(lobe+breaker.sheet.variant%3u)%3u;
    const float life=std::clamp(breaker.sheet.age/breaker.sheet.duration,0.0f,1.0f);
    return std::clamp((life-starts[order])/(ends[order]-starts[order]),0.0f,1.0f);
}

// One shared transform contract for attached lips and detached births.
// +Z points outward from the body; positive X pitch folds the lip forward.
struct CrestLobe
{
    XMFLOAT3 root{},hinge{},tip{};
    float width=0,height=0,pitch=0,rootOpacity=0,lipOpacity=0;
};
inline CrestLobe ReadCrestLobe(const SwimBreaker& breaker,std::size_t lobe)
{
    const auto& p=breaker.sheet;
    const float life=CrestLobeProgress(breaker,lobe);
    const float opening=BreakerEase(0,breaker.impact?.16f:.12f,life);
    const float settle=BreakerEase(.62f,1.0f,life);
    constexpr float heights[3]={.78f,1.0f,.68f};
    CrestLobe pose;pose.root=breaker.roots[lobe];
    pose.width=p.width*SwimLobeWidths[lobe];
    pose.height=std::min(p.height*heights[lobe],pose.width*1.5f)*
        (.25f+opening*.75f)*(1-settle*.78f);
    pose.pitch=-.04f+BreakerEase(.10f,.63f,life)*1.10f;
    const auto hingeOffset=Model::RotateYaw({0,.62f*pose.height,.10f*pose.height},p.yaw);
    pose.hinge=Model::Add(pose.root,hingeOffset);
    const auto tip=BreakerMesh::LipTip();
    const float cosine=std::cos(pose.pitch),sine=std::sin(pose.pitch);
    const XMFLOAT3 local{tip.x*pose.width,
        (tip.y*cosine-tip.z*sine)*pose.height,(tip.y*sine+tip.z*cosine)*pose.height};
    pose.tip=Model::Add(pose.hinge,Model::RotateYaw(local,p.yaw));
    pose.rootOpacity=opening*(1-BreakerEase(.70f,1.0f,life))*.78f;
    // The attached thin edge tears away as actual free fragments are emitted.
    pose.lipOpacity=opening*(1-BreakerEase(.50f,.72f,life))*.84f;
    return pose;
}

inline bool PlaceSwimCrest(SwimBreaker& breaker)
{
    const auto& p=breaker.wave;auto& sheet=breaker.sheet;
    const float age=static_cast<float>(ShipWake::state.time-p.born);
    if(!std::isfinite(age)||age<0||age>=sheet.duration||age>=p.life||
        p.waveNumber<=0||p.groupSpeed<=0||p.radius<=0||p.width<=0)return false;
    const auto frame=ShipWake::ForwardWave::Evaluate(ShipWake::state,p,age,
        ShipWakeRender::kWaveDisplacementGain);
    // A newly born pulse has zero amplitude but must survive to rise.
    // The shared wave timeline, rather than a height threshold, ends it.
    if(!frame.valid)return false;
    // The advancing crest stays at the translating packet centre. There is
    // no oscillating phase or ellipse peak search in this dedicated shape.
    const auto center=frame.center;
    const float across=frame.across,height=frame.amplitude;
    const XMFLOAT3 crest{center.x,0,center.y};
    if(!Wet(crest))return false;
    const float sea=Contacts::AmbientHeight(crest);
    if(!std::isfinite(sea))return false;
    const XMFLOAT3 prior=sheet.position;const auto priorTips=breaker.tips;
    const float elapsed=age-sheet.age;
    sheet.position={crest.x,sea+height,crest.z};
    sheet.velocity=elapsed>0.0001f?Model::Mul(Model::Sub(sheet.position,prior),1/elapsed):
        XMFLOAT3{frame.velocity.x,0,frame.velocity.y};
    sheet.age=age;sheet.seaY=sea;
    sheet.width=across*.95f;
    sheet.height=height*(.70f+.45f*breaker.power);
    sheet.depth=std::max(.08f,height*(breaker.impact?.40f:.20f));
    sheet.intensity=breaker.power*std::clamp(height/(p.energy*ShipWakeRender::kWaveDisplacementGain),0.0f,1.0f);
    breaker.crestHeight=height;
    breaker.curl=BreakerEase(.08f,.65f,age);
    breaker.tear=BreakerEase(sheet.duration*.55f,sheet.duration,age);
    // Each curved lip has its own contact root. A central crest translated
    // sideways would float above the smaller transverse envelope. Sample the
    // full root width against this SAME wave and exact ambient surface.
    const XMFLOAT2 tangent{p.direction.y,-p.direction.x};
    for(std::size_t lobe=0;lobe<breaker.roots.size();++lobe) {
        const float variation=std::sin(sheet.phase+float(lobe)*2.17f);
        const float localX=sheet.height*(.025f+breaker.curl*.12f)*variation;
        const float lateral=sheet.width*SwimLobeOffsets[lobe];
        const float width=sheet.width*SwimLobeWidths[lobe];
        XMFLOAT3 root{center.x+p.direction.x*localX+tangent.x*lateral,0,
            center.y+p.direction.y*localX+tangent.y*lateral};
        float base=std::numeric_limits<float>::max();
        for(int edge=-1;edge<=1;++edge) {
            const float cross=lateral+float(edge)*width*.5f;
            const XMFLOAT3 at{center.x+p.direction.x*localX+tangent.x*cross,0,
                center.y+p.direction.y*localX+tangent.y*cross};
            const float ambient=Contacts::AmbientHeight(at);
            if(!std::isfinite(ambient))return false;
            const auto support=ShipWake::ForwardWave::Sample(localX,cross,frame.along,frame.across);
            base=std::min(base,ambient+frame.amplitude*support.height);
        }
        // Keep the broad base embedded across the sampled water surface.
        root.y=base-std::max(height*.16f,width*.5f*(.025f+breaker.curl*.035f)+.02f);
        breaker.roots[lobe]=root;
    }
    for(std::size_t lobe=0;lobe<breaker.roots.size();++lobe) {
        breaker.tips[lobe]=ReadCrestLobe(breaker,lobe).tip;
        breaker.tipVelocities[lobe]=elapsed>.0001f?
            Model::Mul(Model::Sub(breaker.tips[lobe],priorTips[lobe]),1/elapsed):sheet.velocity;
        if(!Model::Finite(breaker.tips[lobe])||!Model::Finite(breaker.tipVelocities[lobe]))return false;
    }
    return Model::Finite(sheet.velocity);
}

inline void BeginSwimBreaker(const ShipWake::Particle& wave,float push,float length,bool impact=false)
{
    if(!g_game.debugShipSprayEnabled || wave.wavelength<=0 || !EmissionEnabled())return;
    const float height=wave.energy*ShipWakeRender::kWaveDisplacementGain;
    const float power=BreakerEase(impact?.06f:.11f,impact?.25f:.36f,height*wave.waveNumber)*
        BreakerEase(length*.015f,length*(impact?.10f:.070f),push);
    if(power<=.08f)return;
    if(breakerWakeReset!=ShipWake::state.resets)breakers.clear();
    breakerWakeReset=ShipWake::state.resets;
    SwimBreaker b;b.wave=wave;b.power=power;b.impact=impact;
    b.sheet.duration=ShipWake::ForwardWave::Timeline(wave).end;
    if(!std::isfinite(b.sheet.duration)||b.sheet.duration<=0)return;
    b.sheet.yaw=std::atan2(wave.direction.x,wave.direction.y);
    b.sheet.phase=Random()*DirectX::XM_2PI;b.sheet.variant=static_cast<std::uint32_t>(Random()*8);
    if(PlaceSwimCrest(b))breakers.push_back(b);
}

inline void ShedSwimCrest(SwimBreaker& breaker,std::size_t lobe)
{
    const auto bit=static_cast<std::uint8_t>(1u<<lobe);
    if(breaker.shedMask&bit)return;
    breaker.shedMask|=bit; // Consume once, even if this tip is already wet.
    const auto& p=breaker.sheet;const auto& wave=breaker.wave;
    // Two swimming lips and three impact lips retain the existing budget.
    // Rotate the omitted swimming lobe instead of always omitting the middle.
    const auto omitted=static_cast<std::size_t>(p.variant%3u);
    if(!breaker.impact&&lobe==omitted)return;
    const XMFLOAT2 n=wave.direction;
    const float height=breaker.crestHeight;
    const float outward=wave.angularFrequency/wave.waveNumber*.55f;
    const auto fragment=breaker.impact?lobe:(lobe+3u-omitted-1u)%3u;
    {
        const auto pose=ReadCrestLobe(breaker,lobe);
        const auto at=pose.tip;const auto tipVelocity=breaker.tipVelocities[lobe];
        const float sea=Contacts::AmbientHeight(at);
        if(!std::isfinite(sea)||at.y<=sea)return;
        // Inherit the real forward-turning tip velocity. The thin sheet is
        // already pitching downward, rather than becoming another upright jet.
        const float speedLimit=std::max(2.0f,outward*2.0f);
        XMFLOAT3 launch{std::clamp(tipVelocity.x,-speedLimit,speedLimit),
            std::clamp(tipVelocity.y,-12.0f,1.5f),std::clamp(tipVelocity.z,-speedLimit,speedLimit)};
        const float forward=launch.x*n.x+launch.z*n.y;
        if(forward<outward*.45f) {
            launch.x+=n.x*(outward*.45f-forward);launch.z+=n.y*(outward*.45f-forward);
        }
        const float fallHeight=at.y-sea;
        const float life=std::clamp((launch.y+std::sqrt(launch.y*launch.y+2*9.81f*fallHeight))/9.81f+.65f,.65f,6.0f);
        const float width=pose.width*(fragment==0?.46f:.36f);
        const float span=pose.height*(fragment==0?.85f:.68f);
        Spawn(Kind::Fragment,at,launch,width,span,span,life,p.yaw,p.intensity,pose.pitch);
        const float bead=std::clamp(width*.12f,.10f,.55f);
        Spawn(Kind::Droplet,at,{launch.x*1.12f,launch.y*.82f,launch.z*1.12f},
            bead,bead*1.35f,bead*.8f,life,p.yaw,p.intensity*.65f);
    }
    if(!breaker.mistShed) {
        breaker.mistShed=true;
        Spawn(Kind::Mist,p.position,{n.x*outward*.45f+ShipWake::state.current.x,0,
            n.y*outward*.45f+ShipWake::state.current.y},p.width*.30f,height*.50f,1,
            1.1f,p.yaw,p.intensity*.35f);
    }
    // Foam is deposited by the fragments when they reach the actual sea.
}

inline bool InvalidateSwimBreakers()
{
    if(!ShipWake::state.initialized || !g_game.debugShipWakeWaveFieldEnabled ||
        !g_game.debugShipSprayEnabled || breakerWakeReset!=ShipWake::state.resets) {
        breakers.clear();breakerWakeReset=ShipWake::state.resets;return true;
    }
    return false;
}
inline void AdvanceSwimBreakers()
{
    if(InvalidateSwimBreakers())return;
    for(auto& b:breakers) {
        const float before=b.sheet.age;
        if(!PlaceSwimCrest(b)){b.sheet.active=false;continue;}
        // Clock discontinuities do not replay an old burst on resume.
        if(b.sheet.age<before || b.sheet.age-before>.25f){b.sheet.active=false;continue;}
        for(std::size_t lobe=0;lobe<b.roots.size();++lobe)
            if(CrestLobeProgress(b,lobe)>=.55f)ShedSwimCrest(b,lobe);
    }
    breakers.erase(std::remove_if(breakers.begin(),breakers.end(),
        [](const auto& b){return !b.sheet.active;}),breakers.end());
}

inline void LandDetached(Particle& p)
{
    if(p.kind==Kind::Mist || p.velocity.y>=0 || p.position.y>p.seaY+6)return;
    const float sea=Contacts::AmbientHeight(p.position);
    if(!std::isfinite(sea) || p.position.y>sea)return;
    p.position.y=sea;
    if(p.kind==Kind::WakeSheet) {
        // This vector is separate from the shared airborne pool, and its
        // clock precedes that pool's BeginStep. Submit one consumed sheet
        // footprint directly instead of writing a bucket that may be reset.
        const float strength=std::clamp(-p.velocity.y/12.0f,0.0f,1.0f)*p.planingStrength;
        EmitColossusPlaningWaterReturn(p.position,p.width,strength,
            std::atan2(p.velocity.x,p.velocity.z),p.planingSeed);
    } else {
        Foam(p.position,{p.velocity.x,p.velocity.z},std::max(.5f,p.width),
            std::max(1.0f,p.width*1.8f),.035f*p.intensity,2.0f,true);
    }
    p.active=false;
}

inline void AdvancePlaningSheet(Particle& p,float dt)
{
    const float frameEnd=p.age+dt,end=std::min(frameEnd,p.duration);
    const auto moveTo=[&](float age) {
        const float span=age-p.age;
        if(span>0) {
            const auto step=PirateLeviathanPlaningSpray::Step(p.velocity,span);
            p.position=Model::Add(p.position,step.displacement);p.velocity=step.velocity;p.age=age;
            LandDetached(p);
        }
    };
    // Integrate to each real tear before reading the shared rendered curl.
    // No temporary particle is appended to this vector while it is traversed.
    for(unsigned event=0;event<3 && p.active;++event) {
        unsigned next=3;float nextAge=end;
        for(unsigned lobe=0;lobe<3;++lobe) {
            const auto bit=static_cast<std::uint8_t>(1u<<lobe);
            if((p.planingShedMask&bit)!=0)continue;
            const float age=PirateLeviathanPlaningSpray::BreakAge(p,lobe);
            if(age<p.age) {p.planingShedMask|=bit;continue;} // Never replay stale events.
            if(age<=nextAge) {nextAge=age;next=lobe;}
        }
        if(next==3)break;
        moveTo(nextAge);
        p.planingShedMask|=static_cast<std::uint8_t>(1u<<next);
        if(!p.active)break;
        const auto lobe=PirateLeviathanPlaningSpray::Shape(p,true).lobes[next];
        const auto releaseVelocity=Model::Add(p.velocity,lobe.tipVelocity);
        const unsigned group=(next+p.variant%3u)%3u;
        SpawnColossusPlaningSpray(lobe.tip,releaseVelocity,lobe.yaw,p.planingLength,
            p.planingStrength,p.planingSeed^(static_cast<std::uint32_t>(next+1)*0x9e3779b9u),
            group,std::max(0.0f,frameEnd-nextAge));
    }
    if(p.active)moveTo(end);
    if(frameEnd>=p.duration)p.active=false;
}

inline void Advance(float dt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaWaterAdvance);
    if(!std::isfinite(dt)||dt<=0)return;
    if(!g_game.debugShipSprayEnabled)particles.clear();
    InvalidateSwimBreakers(); // Invalidate even while the wave clock is frozen.
    if(g_game.debugShipWakeMapFrozen) {Suspend();return;}
    // Children are appended BEFORE iterating the particle vector, so a new
    // tongue cannot invalidate the particle currently being integrated.
    // A shower of detached droplets asks for the same weather and spectrum
    // hundreds of times. Share only the time-dependent terms for this step.
    // Every position still receives its own complete height evaluation.
    std::optional<Contacts::StudioWater::Batch> ambient;
    if(Frame45::plan.on && Contacts::StudioWater::On())ambient.emplace();
    AdvanceSwimBreakers();
    for(auto& p:particles) {
        if(p.kind==Kind::WakeSheet) {AdvancePlaningSheet(p,dt);continue;}
        p.age+=dt;
        if(p.age>=p.duration) {p.active=false;continue;}
        const bool detached=p.kind==Kind::Chunk || p.kind==Kind::Droplet || p.kind==Kind::Mist ||
            p.kind==Kind::Tongue || p.kind==Kind::Drain || p.kind==Kind::Fragment;
        if(detached) {
            const float gravity=p.kind==Kind::Mist?1.4f:9.81f;
            p.velocity.y-=gravity*dt;
            const float drag=std::exp(-(p.kind==Kind::Mist?.45f:.08f)*dt);
            p.velocity.x*=drag;p.velocity.z*=drag;
            p.position=Model::Add(p.position,Model::Mul(p.velocity,dt));
            LandDetached(p);
        } else {
            p.position.x+=p.velocity.x*dt;p.position.z+=p.velocity.z*dt;
            const float sea=Contacts::AmbientHeight(p.position);
            if(std::isfinite(sea))p.position.y=sea-.12f;
        }
    }
    particles.erase(std::remove_if(particles.begin(),particles.end(),[](const auto& p){return !p.active;}),particles.end());
}

inline XMFLOAT3 MaterialVelocity(const Contacts::Segment& line,float dt)
{
    const auto now=Model::Transform(line.localPoint,Model::world[line.part]);
    const auto before=Model::Transform(line.localPoint,history[line.part].world);
    return Model::Mul(Model::Sub(now,before),1.0f/dt);
}
inline XMFLOAT3 AtLine(const Contacts::Segment& line,float fraction,float outside=0)
{
    auto point=Model::Add(line.a,Model::Mul(Model::Sub(line.b,line.a),fraction));
    point.x+=line.outward.x*outside;point.z+=line.outward.y*outside;
    point.y=Contacts::AmbientHeight(point);
    return point;
}
inline XMFLOAT3 AtSkin(const Contacts::Segment& line)
{
    // A vanished cut still identifies a real material point on this part.
    // Follow it only to choose the birth; released water never follows again.
    auto point=Model::Transform(line.localPoint,Model::world[line.part]);
    point.x+=line.outward.x*Model::length*.004f;
    point.z+=line.outward.y*Model::length*.004f;
    return point;
}
inline bool BurstPart(std::size_t part)
{
    const auto kind=static_cast<Model::Part>(part);
    return kind==Model::Part::Body || kind==Model::Part::LeftFin ||
        kind==Model::Part::RightFin || kind==Model::Part::Head || kind==Model::Part::TailFluke;
}
inline void ContactBurst(std::size_t part,const std::vector<LineMotion>& lines,float speed,bool exiting)
{
    const float length=Model::length;
    if(!g_game.debugShipSprayEnabled || !BurstPart(part) || lines.empty() ||
        !std::isfinite(speed) || speed<length*(exiting?.022f:.012f))return;
    float total=0,weight=0;
    const auto contactWeight=[&](const LineMotion& item) {
        const float motion=exiting?std::min(item.rising,std::max(0.0f,item.velocity.y)):item.closing;
        return item.line->length*std::max(0.0f,motion);
    };
    for(const auto& item:lines){total+=item.line->length;weight+=contactWeight(item);}
    if(!std::isfinite(total)||total<=0||!std::isfinite(weight))return;
    // A support-plane stop can consume the velocity before the skin sample;
    // its separately retained incoming impulse still has a real wet cut.
    const bool weighted=weight>0;
    if(exiting&&!weighted)return;
    float target=Random()*(weighted?weight:total);const LineMotion* selected=&lines.back();
    for(const auto& item:lines){const float w=weighted?contactWeight(item):item.line->length;
        if(target<w){selected=&item;break;}target-=w;}
    const auto& line=*selected->line;
    const auto point=exiting?AtSkin(line):AtLine(line,.5f,length*.006f);
    if(!Model::Finite(point)||!Wet(point))return;
    auto velocity=selected->velocity;
    velocity.y=exiting?std::max(0.0f,velocity.y):-speed;
    const float power=std::clamp(speed/(length*(exiting?.16f:.26f)),.20f,1.0f);
    const float partScale=part==static_cast<std::size_t>(Model::Part::Body)?1.0f:.78f;
    const float radius=std::min(length*(exiting?.025f:.045f)*(.8f+.9f*power)*partScale,
        std::max(length*(exiting?.012f:.025f),total*.36f));
    SpawnWaterContactEffect(point,radius,std::atan2(line.outward.x,line.outward.y),velocity,
        exiting,seed^(static_cast<std::uint32_t>(part+1)*0x9e3779b9u),.70f+.65f*power);
}
inline void EmitPlaningWake(const XMFLOAT3& translation,float elapsed)
{
    auto& scheduler=history[static_cast<std::size_t>(Model::Part::Body)];
    auto& credit=scheduler.planingDistance;
    const auto clear=[&](){credit=0;scheduler.planingActive=false;scheduler.planingPower=0;};
    const float length=Model::length;
    const auto worldVelocity=Model::Mul(translation,1.0f/elapsed);
    const XMFLOAT2 relative{worldVelocity.x-ShipWake::state.current.x,
        worldVelocity.z-ShipWake::state.current.y};
    const float speed=ShipWake::Length(relative);
    if(!g_game.debugShipSprayEnabled || !std::isfinite(speed) || speed<=length*.015f ||
        std::abs(worldVelocity.y)>length*.12f) {clear();return;}
    const XMFLOAT2 travel{relative.x/speed,relative.y/speed},back{-travel.x,-travel.y};
    const XMFLOAT2 right{travel.y,-travel.x};
    const float t=std::clamp((speed/length-.015f)/.030f,0.0f,1.0f);
    const float targetPower=t*t*(3-2*t);
    // Acceleration keeps the established immediate response. Only braking
    // eases the newly born water down; already born water is independent.
    scheduler.planingPower=targetPower>=scheduler.planingPower?targetPower:
        targetPower+(scheduler.planingPower-targetPower)*std::exp(-elapsed/.35f);
    const float power=scheduler.planingPower;
    const auto sideAndWeight=[&](const Contacts::Segment& line,int& side) {
        const float dx=line.point.x-Model::root.x,dz=line.point.z-Model::root.z;
        float lateral=dx*right.x+dz*right.y;
        if(std::abs(lateral)<length*.005f)lateral=line.outward.x*right.x+line.outward.y*right.y;
        side=lateral<0?0:1;
        const float aft=std::clamp(((dx*back.x+dz*back.y)/length+.12f)/.42f,0.0f,1.0f);
        const float cross=std::abs(line.outward.x*right.x+line.outward.y*right.y);
        return line.length*aft*aft*(3-2*aft)*(.35f+.65f*cross);
    };
    std::array<float,2> weights{};
    for(const auto& line:contactFrame.segments){int side=0;
        const float w=sideAndWeight(line,side);weights[side]+=w;}
    // User tuning: a fast near-surface body must not lose its whole spray
    // between exact mesh/sea cuts. Fill a missing side from the near-water
    // footprint, while rejecting dry land, high flight and deep immersion.
    const float rootSea=Contacts::AmbientHeight(Model::root);
    const bool nearSurface=std::isfinite(rootSea)&&Wet(Model::root)&&
        Model::worldBoundsMin.y<=rootSea+length*.090f&&
        Model::worldBoundsMax.y>=rootSea-length*.040f;
    if(weights[0]+weights[1]<=0&&!nearSurface) {clear();return;}
    const double spacing=length*.020;
    if(!scheduler.planingActive){scheduler.planingActive=true;credit=spacing;}
    credit+=static_cast<double>(speed)*elapsed;
    const int count=static_cast<int>(std::min(2.0,std::floor(credit/spacing)));
    if(count<=0)return;
    // Consume every elapsed distance interval, including saturated/dry slots.
    // A discontinuity can never create a later catch-up spray emitter.
    credit=std::fmod(credit,spacing);
    for(int packet=0;packet<count;++packet)for(int side=0;side<2;++side) {
        const Contacts::Segment* selected=nullptr;
        if(weights[side]>0) {
            float target=Random()*weights[side];
            for(const auto& line:contactFrame.segments) {
                int candidate;const float w=sideAndWeight(line,candidate);
                if(candidate!=side||w<=0)continue;
                selected=&line;if(target<w)break;target-=w;
            }
        }
        const float sign=side==0?-1.0f:1.0f;
        XMFLOAT3 base;
        if(selected)base=AtLine(*selected,.25f+Random()*.50f,length*.008f);
        else {
            if(!nearSurface)continue;
            base={Model::root.x+back.x*length*.20f+right.x*sign*length*.10f,
                rootSea,Model::root.z+back.y*length*.20f+right.y*sign*length*.10f};
            base.y=Contacts::AmbientHeight(base);
        }
        if(!Model::Finite(base)||!Wet(base))continue;
        const auto outward=ShipWake::Unit({back.x*.82f+right.x*sign*.62f,
            back.y*.82f+right.y*sign*.62f});
        const float variation=.82f+Random()*.30f;
        const float width=length*(.045f+.047f*power)*variation;
        const float height=length*(.028f+.038f*power)*variation;
        const float depth=length*(.009f+.006f*power);
        const float up=std::sqrt(9.81f*length*.034f)*(.80f+.50f*power)*variation;
        const XMFLOAT3 launch{ShipWake::state.current.x+relative.x*.18f+outward.x*speed*.48f,
            up,ShipWake::state.current.y+relative.y*.18f+outward.y*speed*.48f};
        auto point=base;point.y+=height*.15f;
        const float life=ExplosionAirSplash::FlightLifetime(.9f,height*.15f,up,9.81f,0.0f);
        const float yaw=std::atan2(outward.x,outward.y);
        Spawn(Kind::WakeSheet,point,launch,width,height,depth,life,yaw,power*(.65f+.55f*power),0,power);
        // These material records stay at their swept world positions. The
        // advancing body leaves overlapping, current-advected broken lanes.
        Foam(base,back,length*(.065f+.040f*power),length*(.13f+.04f*power),
            power*(.06f+.12f*power),6.0f+3.0f*power,false,ShipWake::kPlaningFoamSource);
    }
}
inline void SprayAt(const Contacts::Segment& line,const XMFLOAT3& point,float speed,bool entering,
    XMFLOAT3 skinVelocity={})
{
    const float length=Model::length;
    const auto n=line.outward;const float yaw=std::atan2(n.x,n.y);
    const float power=std::clamp(speed/(length*.18f),.12f,1.0f);
    const XMFLOAT2 tangent{n.y,-n.x};
    if(entering) {
        // The broad wall is the displaced wave itself. Above it, finite
        // irregular water fingers carry the real incoming impact speed.
        const float up=std::min(length*.23f,std::sqrt(9.81f*length*.020f)+speed*.55f)*.90f;
        const float outward=std::min(length*.16f,length*.020f+speed*.32f)*1.10f;
        for(int finger=0;finger<3;++finger) {
            const float fan=float(finger-1),variation=.78f+Random()*.28f;
            XMFLOAT3 at=point;
            at.x+=n.x*length*.007f;at.z+=n.y*length*.007f;
            // Widen with the length: the renderer bounds a water finger's
            // aspect ratio, so height alone cannot produce a heavier splash.
            const float width=length*(.007f+.009f*power)*variation;
            const float height=length*(.025f+.032f*power)*variation*1.15f;
            at.y+=height*.18f;
            const XMFLOAT3 launch{n.x*outward+tangent.x*fan*outward*.28f+ShipWake::state.current.x,
                up*variation,n.y*outward+tangent.y*fan*outward*.28f+ShipWake::state.current.y};
            const float life=std::clamp(launch.y*2/9.81f+1.0f,1.2f,6.2f);
            Spawn(Kind::Tongue,at,launch,width,height,width*.78f,life,yaw,power);
            Spawn(Kind::Droplet,at,{launch.x*1.18f,launch.y*1.13f,launch.z*1.18f},
                width*.34f,width*.62f,width*.30f,life+.4f,yaw,power*.75f);
        }
        Spawn(Kind::Mist,point,{n.x*outward*.35f+ShipWake::state.current.x,up*.22f,
            n.y*outward*.35f+ShipWake::state.current.y},length*(.030f+.025f*power),
            length*(.018f+.026f*power),1,2.4f,yaw,power*.48f);
    } else {
        // Released water inherits takeoff speed once, then gravity owns it.
        // Unlike the old curtain, it is never pinned back to the sea or body.
        const float height=length*(.030f+.040f*power);
        const float up=std::clamp(skinVelocity.y*.65f,0.0f,length*.16f);
        const XMFLOAT3 launch{std::clamp(skinVelocity.x,-length*.2f,length*.2f)*.75f+
            n.x*length*.012f+ShipWake::state.current.x*.25f,up,
            std::clamp(skinVelocity.z,-length*.2f,length*.2f)*.75f+
            n.y*length*.012f+ShipWake::state.current.y*.25f};
        const XMFLOAT3 at=point;
        const float sea=Contacts::AmbientHeight(at);
        if(!Model::Finite(skinVelocity)||!std::isfinite(sea))return;
        const float life=ExplosionAirSplash::FlightLifetime(
            std::clamp(up*2/9.81f+.85f,1.1f,4.2f),at.y-sea,up,9.81f,.08f);
        Spawn(Kind::Drain,at,launch,length*(.016f+.014f*power),height,length*.006f,
            life,yaw,.35f+power*.5f);
        Spawn(Kind::Droplet,at,{launch.x*1.2f,up*.8f,launch.z*1.2f},
            length*.0025f,length*.007f,length*.002f,life,yaw,power*.65f);
    }
}
inline const LineMotion& Choose(const std::vector<LineMotion>& lines,float total,int kind,PartHistory& part)
{
    // A low-discrepancy traversal distributes a finite length/energy budget
    // over the actual lines. Triangle density never creates extra energy.
    const float sequence=float(++part.sequence)*.61803398875f;
    float target=(sequence-std::floor(sequence))*total;
    for(const auto& item:lines) {
        const float weight=kind==0?item.waveWeight:(kind==1?item.foamWeight:item.sprayWeight);
        if(target<weight)return item;
        target-=weight;
    }
    return lines.back();
}
inline void RecoverEnteringContacts(std::array<bool,Model::PartCount>& recovered)
{
    recovered.fill(false);
    if(!cycle || sinceAir>=1.5f)return;
    const XMFLOAT3 lo{std::min(previousBoundsMin.x,Model::worldBoundsMin.x),
        std::min(previousBoundsMin.y,Model::worldBoundsMin.y),std::min(previousBoundsMin.z,Model::worldBoundsMin.z)};
    const XMFLOAT3 hi{std::max(previousBoundsMax.x,Model::worldBoundsMax.x),
        std::max(previousBoundsMax.y,Model::worldBoundsMax.y),std::max(previousBoundsMax.z,Model::worldBoundsMax.z)};
    for(std::size_t part=0;part<Model::PartCount;++part) {
        const auto& prior=history[part];
        if(prior.entered || prior.minGap<=.12f || contactFrame.partMaxGap[part]>=-.12f)continue;
        if(std::any_of(contactFrame.segments.begin(),contactFrame.segments.end(),
            [&](const auto& line){return line.part==part;}))continue;
        // A thin fin can traverse the surface completely between accepted
        // poses. Query that swept material path without mutating Model state.
        float low=0,high=1;
        const float first=prior.minGap/(prior.minGap-contactFrame.partMinGap[part]);
        const float last=prior.maxGap/(prior.maxGap-contactFrame.partMaxGap[part]);
        float fraction=std::clamp((first+last)*.5f,.001f,.999f);
        for(int attempt=0;attempt<6;++attempt) {
            std::array<XMFLOAT4X4,Model::PartCount> pose;
            for(std::size_t limb=0;limb<Model::PartCount;++limb)
                for(int row=0;row<4;++row)for(int column=0;column<4;++column) {
                    const float a=history[limb].world.m[row][column];
                    pose[limb].m[row][column]=a+(Model::world[limb].m[row][column]-a)*fraction;
                }
            Contacts::Frame swept;
            ObserveSeaContact(SeaContactCounter::RecoveryBuilds);
            if(!Contacts::BuildAt(swept,pose,lo,hi))break;
            for(const auto& line:swept.segments)if(line.part==part) {
                contactFrame.segments.push_back(line);recovered[part]=true;
            }
            if(recovered[part])break;
            if(swept.partMinGap[part]>0)low=fraction;
            else if(swept.partMaxGap[part]<0)high=fraction;
            else break; // No exposed union edge: never invent a hidden ring.
            fraction=(low+high)*.5f;
        }
    }
}
inline void SaveFrame(bool flight,bool quiet=false)
{
    for(std::size_t part=0;part<Model::PartCount;++part) {
        history[part].world=Model::world[part];
        history[part].minGap=contactFrame.partMinGap[part];
        history[part].maxGap=contactFrame.partMaxGap[part];
        if(quiet&&history[part].dryArmed&&history[part].minGap<=.12f) {
            history[part].entered=true;history[part].entryAge=10;
        }
        if(quiet&&history[part].minGap>.12f)history[part].exitBurstUsed=true;
        if(cycle&&history[part].minGap>.5f)history[part].dryArmed=true;
    }
    previousRoot=Model::root;previousBoundsMin=Model::worldBoundsMin;previousBoundsMax=Model::worldBoundsMax;
    previousSampleTime=g_game.timeSeconds;previousFlight=flight;baseline=true;
}
inline void BeginCycle()
{
    cycle=true;tookOff=landed=false;
    for(auto& part:history) {
        part.dryArmed=part.entered=false;part.entryAge=10;part.drainLeft=0;
        part.exitBurstUsed=false;
        part.entrySpeed=part.entryDepth=part.entryTravelLeft=0;
        part.waveCredit=part.foamCredit=part.sprayCredit=0;part.lastLine.clear();
        part.planingDistance=0;
        part.planingActive=false;
        part.planingPower=0;
    }
}
inline void Observe(float dt,bool flight,float progress,float incomingSpeed=0,bool waterLanding=false,
    bool emergenceIntent=false)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaWaterObserve);
    if(!EmissionEnabled()) {Suspend();return;}
    if(!std::isfinite(incomingSpeed)||incomingSpeed<0)incomingSpeed=0;
    pendingEntrySpeed=std::max(pendingEntrySpeed,incomingSpeed);
    pendingWaterLanding=pendingWaterLanding||waterLanding;
    const bool excursion=flight||emergenceIntent;
    const bool releasing=emergenceIntent||(flight&&progress<.5f);
    sinceAir=(excursion||incomingSpeed>0||waterLanding)?0:std::min(10.0f,sinceAir+dt);
    sampleTime+=dt;
    // Contact topology is sampled on a simulation cadence, independent of
    // render frequency. Droplet trajectories still advance every safe step.
    if(baseline&&sampleTime<.10f)return;
    const float elapsed=sampleTime;sampleTime=0;
    const float incoming=pendingEntrySpeed;const bool supportHit=pendingWaterLanding;
    pendingEntrySpeed=0;pendingWaterLanding=false;
    Contacts::Build(contactFrame);if(!contactFrame.valid){Suspend();return;}
    // previousFlight stores the previous water-excursion intent, including
    // the accepted entrance/roar pose; this does not alter controller flight.
    if(excursion&&!previousFlight)BeginCycle();
    if(!baseline) {SaveFrame(excursion,true);if(!excursion)sinceAir=10;return;}
    const auto translation=Model::Sub(Model::root,previousRoot);
    if(elapsed<=0 || std::hypot(translation.x,translation.z)>Model::length*.25f ||
        std::abs(translation.y)>Model::length*.30f) {Suspend();return;}
    std::array<bool,Model::PartCount> recovered;
    RecoverEnteringContacts(recovered);
    // Read the exact ambient derivatives at each exposed cut midpoint. Check
    // the whole frame before any part accumulates credits or emits water.
    std::vector<Contacts::SurfaceMotion> surfaceMotion;
    if(!Contacts::AmbientMotions(contactFrame.segments,surfaceMotion)){Suspend();return;}
    // Batch all historical water reads at one time. Short takeoffs need only
    // expose a local skin point, not lift an entire articulated part clear.
    // Historical contacts share their previous sample time. The batch
    // refreshes its spectrum on the first read back at the current instant.
    std::optional<Contacts::StudioWater::Batch> ambient;
    if(Frame45::plan.on && Contacts::StudioWater::On())ambient.emplace();
    std::vector<float> previousGaps(contactFrame.segments.size(),0);
    if(cycle&&sinceAir<1.5f)for(std::size_t i=0;i<contactFrame.segments.size();++i) {
        const auto& line=contactFrame.segments[i];
        const auto old=Model::Transform(line.localPoint,history[line.part].world);
        previousGaps[i]=old.y-Contacts::AmbientHeight(old,previousSampleTime);
        if(!std::isfinite(previousGaps[i])){Suspend();return;}
    }
    EmitPlaningWake(translation,elapsed);
    const float length=Model::length,scale=length/220;
    const double waveUnit=double(length)*length*.010;
    const double foamUnit=length*.050;
    const double sprayUnit=double(length)*length*.006;
    for(std::size_t part=0;part<Model::PartCount;++part) {
        auto& prior=history[part];prior.entryAge+=elapsed;
        if(cycle&&contactFrame.partMinGap[part]>.5f)prior.dryArmed=true;
        float totalLength=0;
        for(const auto& line:contactFrame.segments)if(line.part==part)totalLength+=line.length;
        std::vector<LineMotion> lines;
        float waveMeasure=0,foamMeasure=0,sprayMeasure=0,risingMeasure=0,closingMeasure=0;
        bool exposedBefore=recovered[part];
        if(totalLength>0) {
            lines.reserve(contactFrame.segments.size()/Model::PartCount+8);
            for(std::size_t lineIndex=0;lineIndex<contactFrame.segments.size();++lineIndex) {
                const auto& line=contactFrame.segments[lineIndex];
                if(line.part!=part)continue;
                const auto& sea=surfaceMotion[lineIndex];
                LineMotion item;item.line=&line;item.velocity=MaterialVelocity(line,elapsed);
                const float seaRate=sea.verticalSpeed+sea.gradientX*item.velocity.x+sea.gradientZ*item.velocity.z;
                item.closing=std::clamp(seaRate-item.velocity.y,0.0f,length*.4f);
                item.rising=std::clamp(item.velocity.y-seaRate,0.0f,length*.4f);
                const float vx=item.velocity.x-ShipWake::state.current.x;
                const float vz=item.velocity.z-ShipWake::state.current.y;
                item.push=std::clamp(vx*line.outward.x+vz*line.outward.y,0.0f,length*.2f);
                exposedBefore=exposedBefore||previousGaps[lineIndex]>.12f;
                risingMeasure+=line.length*item.rising;closingMeasure+=line.length*item.closing;
                lines.push_back(item);
            }
            const bool descending=incoming>.5f||supportHit||translation.y/elapsed<-.5f;
            const bool firstEntry=cycle&&sinceAir<1.5f&&descending&&
                (!prior.entered||(supportHit&&!landed))&&(prior.dryArmed||exposedBefore||supportHit)&&
                contactFrame.partMinGap[part]<=.12f&&(closingMeasure/totalLength>.5f||(supportHit&&incoming>.5f));
            if(firstEntry) {
                prior.entered=true;prior.entryAge=0;
                prior.entrySpeed=std::clamp(std::max(incoming,closingMeasure/totalLength),0.0f,length*.5f);
                prior.entryDepth=std::max(0.0f,-prior.minGap);prior.entryTravelLeft=length*.18f;
                // One first-contact impulse per part. Further energy needs
                // newly submerged depth; wave bobbing cannot replay the hit.
                prior.waveCredit+=waveUnit;prior.sprayCredit+=sprayUnit;
                if(!landed){landed=true;++landings;}
                ContactBurst(part,lines,prior.entrySpeed,false);
            }
            if(releasing&&!prior.exitBurstUsed&&risingMeasure/totalLength>length*.030f) {
                float skinRise=0;for(const auto& item:lines)
                    skinRise+=item.line->length*std::max(0.0f,item.velocity.y);
                if(skinRise/totalLength>length*.015f) {
                    prior.exitBurstUsed=true; // Consume even when the shared pool is full.
                    ContactBurst(part,lines,risingMeasure/totalLength,true);
                }
            }
            const float depth=std::max(0.0f,-contactFrame.partMinGap[part]);
            const float enteredDistance=prior.entered&&prior.entryAge<1.15f?
                std::min(prior.entryTravelLeft,std::max(0.0f,depth-prior.entryDepth)):0;
            prior.entryTravelLeft-=enteredDistance;prior.entryDepth=std::max(prior.entryDepth,depth);
            const float penetrationRate=enteredDistance/elapsed;
            for(auto& item:lines) {
                item.entry=prior.entered&&prior.entryAge<1.15f ? std::min(item.closing,penetrationRate):0;
                if(firstEntry)item.entry=std::max(item.entry,.01f); // Spend the one contact impulse at its edge.
                item.impactSpeed=item.entry>0?std::max(item.closing,prior.entrySpeed*std::exp(-prior.entryAge*2.2f)):0;
                item.release=releasing?item.rising:0;
                item.waveWeight=item.line->length*(item.push+item.entry*.65f+item.release*.18f);
                item.foamWeight=item.line->length*(.25f+item.push*.08f+item.entry*.05f);
                item.sprayWeight=item.line->length*(item.entry*.65f+item.release*.25f);
                waveMeasure+=item.waveWeight;foamMeasure+=item.foamWeight;sprayMeasure+=item.sprayWeight;
            }
            prior.waveCredit+=double(waveMeasure)*elapsed;
            prior.foamCredit+=double(foamMeasure)*elapsed;
            prior.sprayCredit+=double(sprayMeasure)*elapsed;
            while(waveMeasure>0&&prior.waveCredit>=waveUnit) {
                prior.waveCredit-=waveUnit;const auto& item=Choose(lines,waveMeasure,0,prior);
                const auto& line=*item.line;
                const auto point=AtLine(line,Random(),length*.012f);
                const bool swimming=!excursion && item.entry<=0;
                const bool impact=item.entry>0;
                float energy=scale*(.18f+item.push*.045f+item.entry*.050f);
                if(impact) {
                    const float pressureHeight=std::min(length*.065f,item.impactSpeed*item.impactSpeed/(2*9.81f)*.85f);
                    energy=std::max(energy,pressureHeight/ShipWakeRender::kWaveDisplacementGain);
                } else if(swimming) {
                    // Local pressure head strengthens this same signed wave,
                    // preserving the existing swept-length emission budget.
                    const float pressureHeight=std::min(length*.022f,item.push*item.push/(2*9.81f)*.55f);
                    energy=std::max(energy,pressureHeight/ShipWakeRender::kWaveDisplacementGain);
                } else if(item.release>0) {
                    const float liftedHeight=std::min(length*.016f,item.release*item.release/(2*9.81f)*.20f);
                    energy=std::max(energy,liftedHeight/ShipWakeRender::kWaveDisplacementGain);
                }
                ShipWake::Particle emitted;
                if(AddWave(point,line.outward,length*(impact?.120f:.065f),length*(impact?.090f:.055f),
                    energy,length*(impact?.24f:.16f),impact?11.0f:7.5f,false,&emitted)) {
                    if(impact)BeginSwimBreaker(emitted,item.impactSpeed,length,true);
                    else if(swimming)BeginSwimBreaker(emitted,item.push,length);
                    else if(item.release>0)BeginSwimBreaker(emitted,item.release*.4f,length);
                }
            }
            while(foamMeasure>0&&prior.foamCredit>=foamUnit) {
                prior.foamCredit-=foamUnit;const auto& item=Choose(lines,foamMeasure,1,prior);
                const auto& line=*item.line;const auto point=AtLine(line,Random(),.5f);
                const float strength=std::clamp(.2f+item.push/(length*.075f)+item.entry/(length*.15f),.2f,1.4f);
                // Low broken froth pins the visible wet edge to the real cut.
                Foam(point,{-line.outward.y,line.outward.x},length*.010f,length*.022f,.055f*strength,2.8f);
                Spawn(Kind::Whitewater,point,{line.outward.x*.5f,0,line.outward.y*.5f},
                    length*.025f,length*.003f*strength,length*.009f,.65f,
                    std::atan2(line.outward.x,line.outward.y),strength*.65f);
            }
            while(sprayMeasure>0&&prior.sprayCredit>=sprayUnit) {
                prior.sprayCredit-=sprayUnit;const auto& item=Choose(lines,sprayMeasure,2,prior);
                const auto& line=*item.line;
                const bool entering=item.entry>0;
                const auto point=entering?AtLine(line,Random()):AtSkin(line);
                SprayAt(line,point,entering?item.impactSpeed:item.rising,entering,item.velocity);
                if(!entering&&!tookOff) {tookOff=true;++takeoffs;}
            }
            prior.lastLine.clear();
            if(releasing&&risingMeasure/totalLength>1) {
                prior.drainLeft=.42f;prior.lastRising=risingMeasure/totalLength;
                for(const auto& line:contactFrame.segments)if(line.part==part)prior.lastLine.push_back(line);
            } else {prior.drainLeft=0;prior.lastRising=0;}
        } else {
            // Empty cut can mean wholly dry OR wholly submerged. Only a dry,
            // rising part retains a short world-space drainage remainder.
            prior.waveCredit=prior.foamCredit=0;
            if(releasing&&contactFrame.partMinGap[part]>0&&
                prior.drainLeft>0&&!prior.lastLine.empty()) {
                prior.drainLeft=std::max(0.0f,prior.drainLeft-elapsed);
                float lastLength=0;for(const auto& line:prior.lastLine)lastLength+=line.length;
                prior.sprayCredit+=lastLength*prior.lastRising*elapsed*.20f*(prior.drainLeft/.42f);
                while(prior.sprayCredit>=sprayUnit) {
                    prior.sprayCredit-=sprayUnit;
                    float target=Random()*lastLength;
                    const Contacts::Segment* selected=&prior.lastLine.back();
                    for(const auto& line:prior.lastLine) {
                        if(target<line.length) {selected=&line;break;}
                        target-=line.length;
                    }
                    SprayAt(*selected,AtSkin(*selected),prior.lastRising*prior.drainLeft/.42f,
                        false,MaterialVelocity(*selected,elapsed));
                }
            } else {prior.sprayCredit=0;prior.drainLeft=0;prior.lastLine.clear();}
        }
    }
    SaveFrame(excursion);
}
}
