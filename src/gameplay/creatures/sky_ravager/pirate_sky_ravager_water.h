#pragma once
#include "diagnostics/performance/pirate_naval_performance.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>
#include "rendering/creatures/pirate_sky_ravager_bubble_trail.h"

// Include after the Sky model and the shared ShipWake simulation. Sky owns
// only these airborne fragments and its high-ID wake packets. The shared
// ocean clock, ship hull sources and leviathan forward-wave profile stay with
// their original owners.
namespace PirateSkyRavager::Water
{
inline constexpr std::uint32_t Source=0x534B5957u; // SKYW
inline constexpr float Spacing=1.65f;
inline constexpr float AirReach=3.0f;
inline constexpr float EntryThreshold=.06f,ArmThreshold=.30f,ContactCooldown=.65f;
inline constexpr std::size_t EntryMassesPerPart=4,ExitMassesPerPart=6;
inline constexpr std::size_t SheetCapacity=Model::PartCount*(EntryMassesPerPart+ExitMassesPerPart);
inline constexpr std::size_t ParticleCapacity=SheetCapacity+24+22+128,SkinPointsPerPart=6;
inline constexpr std::size_t SkinCount=Model::PartCount*SkinPointsPerPart;
static_assert(Model::PartCount<255&&SkinCount<255);

enum class Kind {Sheet,Drop,Mist,Jet};
struct Particle
{
    Kind kind=Kind::Drop;
    // Each breach Sheet is one detached mass, positioned at its mass centre.
    // Ordinary sailing sheets retain their existing root-based convention.
    XMFLOAT3 position{},velocity{},birthVelocity{},birthPosition{};
    float age=0,duration=1,width=1,height=1,depth=1,yaw=0,phase=0,intensity=1;
    float waterGap=0; // Latest ambient sea gap, including a zero-age birth.
    std::uint32_t variant=0;
    bool breach=false,entry=false;
    std::uint8_t sourcePart=255,sourceAnchor=255;
};
inline std::vector<Particle> particles;

struct Probe
{
    XMFLOAT3 local{};
    float halfWidth=1,waveWeight=0,foamWeight=0,impactWeight=.5f;
    bool valid=false;
};
struct History
{
    XMFLOAT3 position{};
    float gap=0,cooldown=0,travel=0;
    std::uint32_t stamps=0;
    bool valid=false,dryArmed=false,wetArmed=false;
};
inline std::array<Probe,Model::PartCount> probes;
inline std::array<History,Model::PartCount> history;
struct SkinProbe
{
    XMFLOAT3 local{},normal{};
    float breadth=1;
    std::size_t part=0;
    bool valid=false;
};
struct SkinHistory
{
    XMFLOAT3 position{};
    float gap=0,wetness=0,shedRemaining=0,dripClock=0;
    bool valid=false,dryArmed=false,wetArmed=false;
};
inline std::array<SkinProbe,SkinCount> skinProbes{};
inline std::array<SkinHistory,SkinCount> skinHistory{};
inline std::array<float,Model::PartCount> peelCooldown{},jetCooldown{},entryCooldown{};
inline XMFLOAT3 previousRoot{};
inline double previousBorn=0;
inline bool ready=false,baseline=false;
inline std::uint32_t seed=Source;

inline float Unit(float x) {return std::clamp(x,0.0f,1.0f);}
inline float Smooth(float a,float b,float x)
{const float t=Unit((x-a)/(b-a));return t*t*(3-2*t);}
inline float Random()
{seed=seed*1664525u+1013904223u;return float(seed>>8u)/16777216.0f;}
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{return Model::Add(a,Model::Mul(Model::Sub(b,a),t));}

inline bool WorldEnabled()
{
    return PirateColossusTest::RuntimeEnabled() && g_game.flow==GameFlow::Playing &&
        g_game.scene==SceneKind::WorldMap;
}
inline bool CanEmit()
{
    return WorldEnabled() && ShipWake::state.initialized &&
        g_game.debugShipWakeWaveFieldEnabled && g_game.debugShipWakeEmissionEnabled &&
        !g_game.debugShipWakeMapFrozen && !g_game.pauseMenuOpen;
}
inline bool Surface(const XMFLOAT3& point,float& height)
{
    if(!Model::Finite(point) || ShipWake::WetAt({point.x,point.z})<=0)return false;
    // Match the control's ambient water surface, not our own emitted wake.
    // A frame shares this query time even when body motion has 120 Hz substeps.
    height=SeaWaveHeightAt(point.x,point.z,g_game.timeSeconds);
    return std::isfinite(height);
}
inline void Suspend()
{
    history={};baseline=false;previousRoot={};previousBorn=0;
    skinHistory={};peelCooldown={};jetCooldown={};entryCooldown={};
    BubbleTrail::Suspend();
}
inline void Detach() {Suspend();}
inline void Reset()
{
    Suspend();particles.clear();seed=Source;BubbleTrail::Reset();
    auto& waves=ShipWake::state.particles;
    const auto end=std::remove_if(waves.begin(),waves.end(),[](const auto& p){return p.source==Source;});
    if(end!=waves.end()) {waves.erase(end,waves.end());++ShipWake::state.revision;}
}

inline void Initialize()
{
    if(ready)return;
    probes={};skinProbes={};particles.reserve(ParticleCapacity);
    using Part=Model::Part;
    for(std::size_t part=0;part<Model::PartCount;++part) {
        const auto mesh=PirateSkyRavagerBaseModel::BuildPart(static_cast<Part>(part));
        if(mesh.vertices.empty())continue;
        XMFLOAT3 lo=mesh.vertices.front().position,hi=lo;
        for(const auto& vertex:mesh.vertices) {
            const auto& p=vertex.position;
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        const XMFLOAT3 extent{std::max(hi.x-lo.x,.0001f),std::max(hi.y-lo.y,.0001f),std::max(hi.z-lo.z,.0001f)};
        const XMFLOAT3 centre{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f};
        // Whole wet skin is separate from the nine wake emitters below.
        // Front/rear samples lean toward back/belly edges rather than buried
        // connector-cap centres; every chosen position is an authored vertex.
        const std::array<XMFLOAT3,SkinPointsPerPart> skinTargets{{
            {centre.x,hi.y-extent.y*.03f,centre.z},
            {centre.x,lo.y+extent.y*.03f,centre.z},
            {lo.x+extent.x*.03f,centre.y,centre.z},
            {hi.x-extent.x*.03f,centre.y,centre.z},
            {centre.x,centre.y+extent.y*.24f,hi.z-extent.z*.08f},
            {centre.x,centre.y-extent.y*.24f,lo.z+extent.z*.08f}}};
        const std::array<XMFLOAT3,SkinPointsPerPart> skinNormals{{
            {0,1,0},{0,-1,0},{-1,0,0},{1,0,0},{0,.35f,.94f},{0,-.35f,-.94f}}};
        for(std::size_t face=0;face<SkinPointsPerPart;++face) {
            auto& skin=skinProbes[part*SkinPointsPerPart+face];
            skin.part=part;skin.normal=skinNormals[face];
            skin.breadth=std::clamp(extent.x*Model::length,1.0f,12.0f);
            float best=std::numeric_limits<float>::max();
            for(const auto& vertex:mesh.vertices) {
                const auto d=Model::Sub(vertex.position,skinTargets[face]);
                const float score=d.x*d.x/(extent.x*extent.x)+d.y*d.y/(extent.y*extent.y)+d.z*d.z/(extent.z*extent.z);
                if(score<best) {best=score;skin.local=vertex.position;}
            }
            skin.valid=Model::Finite(skin.local);
            for(std::size_t prior=0;prior<face&&skin.valid;++prior) {
                const auto& other=skinProbes[part*SkinPointsPerPart+prior];
                const auto d=Model::Sub(skin.local,other.local);
                if(other.valid&&Model::Dot(d,d)*Model::length*Model::length<.20f*.20f)skin.valid=false;
            }
        }
        XMFLOAT3 target{(lo.x+hi.x)*.5f,lo.y+extent.y*.10f,(lo.z+hi.z)*.5f};
        if(part==std::size_t(Part::Body))target.z=lo.z+extent.z*.65f;
        if(part==std::size_t(Part::Head))target.z=lo.z+extent.z*.62f;
        if(part==std::size_t(Part::LeftFin))target.x=lo.x+extent.x*.28f;
        if(part==std::size_t(Part::RightFin))target.x=lo.x+extent.x*.72f;
        auto& probe=probes[part];
        float nearest=std::numeric_limits<float>::max();
        for(const auto& vertex:mesh.vertices) {
            const auto d=Model::Sub(vertex.position,target);
            const float score=d.x*d.x/(extent.x*extent.x)+2*d.y*d.y/(extent.y*extent.y)+d.z*d.z/(extent.z*extent.z);
            if(score<nearest) {nearest=score;probe.local=vertex.position;}
        }
        // Pick an actual skin vertex rather than an AABB point outside a fin.
        probe.halfWidth=std::clamp(extent.x*Model::length*.32f,.45f,2.4f);
        probe.valid=Model::Finite(probe.local);
        if(part==std::size_t(Part::Head)) {probe.waveWeight=.55f;probe.impactWeight=.70f;}
        else if(part==std::size_t(Part::Body)) {probe.waveWeight=.45f;probe.foamWeight=.35f;probe.impactWeight=.70f;}
        else if(part==std::size_t(Part::TailTip)) {probe.foamWeight=.65f;probe.impactWeight=.30f;}
        else if(part==std::size_t(Part::LeftFin) || part==std::size_t(Part::RightFin))probe.impactWeight=.50f;
        else probe.impactWeight=.35f;
    }
    ready=true;Suspend();
}

inline bool AddPacket(ShipWake::Particle packet,const XMFLOAT3& point,double born)
{
    if(!CanEmit() || !Model::Finite(point) || !std::isfinite(born) ||
        !std::isfinite(packet.energy) || packet.energy<=0 || ShipWake::WetAt({point.x,point.z})<=0)return false;
    const auto& wake=ShipWake::state;
    const double age=wake.time-born;
    if(age<-.00001 || age>=packet.life)return false;
    // born may lie inside a control substep earlier than the shared end-of-
    // frame clock. Undo only the current displacement at that birth instant.
    packet.origin={point.x-wake.currentOffset.x+wake.current.x*float(std::max(0.0,age)),
        point.z-wake.currentOffset.y+wake.current.y*float(std::max(0.0,age))};
    // Seeds >=200 select swimmer-scale (5x finer) bubbles in the wake shader.
    // Keep this 50 m creature's foam in the existing ship-scale range instead.
    packet.born=born;packet.source=Source;packet.seed=32+Random()*151;
    packet.direction=ShipWake::Unit(packet.direction);
    ShipWake::AppendParticle(ShipWake::state,packet);
    ++ShipWake::state.emitted;++ShipWake::state.revision;
    return true;
}
inline void Ring(const XMFLOAT3& point,float strength,float radius,double born,bool impact=false)
{
    ShipWake::Particle p;
    p.radius=radius;p.width=impact?1.15f+radius*.45f:std::max(.25f,radius*.45f);
    p.radialSpeed=impact?4.0f+2.0f*Unit(strength):1.1f+1.8f*Unit(strength);
    // Several shell contacts overlap. Each contributes a broad pressure wave
    // below the airborne spray at the point of entry.
    p.energy=impact?(.075f+.11f*Unit(strength))/ShipWakeRender::kWaveDisplacementGain:
        .012f+.035f*Unit(strength);
    p.life=impact?5.5f:3.5f;p.direction={0,1};
    AddPacket(p,point,born);
}
inline void Foam(const XMFLOAT3& point,XMFLOAT2 direction,float strength,float span,double born)
{
    if(strength<=.0001f)return;
    ShipWake::Particle p;
    p.direction=direction;p.radius=std::max(2.2f,span*1.10f);p.width=1.5f+span*.55f;
    // The shared shader converts optical mass to coverage after its compact
    // envelope and surviving layers; a ship-sized strip needs real mass.
    p.energy=.36f*strength;p.aeration=.70f;p.shear=.38f;p.life=6.0f;
    AddPacket(p,point,born);
}

inline bool Integrate(Particle& p,float dt,double endTime)
{
    float remaining=dt;
    while(remaining>0 && p.age<p.duration) {
        const float h=std::min(remaining,1.0f/60.0f);remaining-=h;
        const auto old=p.position;
        const float gravity=p.kind==Kind::Mist?1.2f:9.81f;
        const float drag=p.kind==Kind::Mist?1.3f:.30f;
        const float damping=std::exp(-drag*h);
        const float wind=Unit(g_game.windStrength);
        p.velocity.x=p.velocity.x*damping+g_game.windDirection.x*wind*h*.45f;
        p.velocity.z=p.velocity.z*damping+g_game.windDirection.y*wind*h*.45f;
        p.position=Model::Add(p.position,Model::Mul(p.velocity,h));
        p.position.y-=.5f*gravity*h*h;p.velocity.y-=gravity*h;p.age+=h;
        if(!Model::Finite(p.position) || !Model::Finite(p.velocity))return false;
        float sea=0;
        if(!Surface(p.position,sea))return false;
        p.waterGap=p.position.y-sea;
        // Detached masses collide at the same centre used by the renderer.
        // Their taper and stretch cannot lift the collision proxy again.
        const float contactOffset=p.kind==Kind::Sheet&&!p.breach?p.height*.35f:0.0f;
        float oldSea=sea;Surface(old,oldSea);
        const float oldGap=old.y+contactOffset-oldSea,gap=p.position.y+contactOffset-sea;
        if(p.age>.07f && gap<=0 && gap<oldGap) {
            const float hit=oldGap>0?Unit(oldGap/std::max(.00001f,oldGap-gap)):0;
            auto contact=Lerp(old,p.position,hit);
            float contactSea=sea;if(!Surface(contact,contactSea))return false;
            contact.y=contactSea;
            const double landed=endTime-remaining-h*(1-hit);
            // Heavy torn water rejoins as foam; fine drops keep a small ripple.
            // Neither path recursively creates new airborne particles.
            if(p.breach&&p.kind==Kind::Sheet)
                Foam(contact,{std::sin(p.yaw),std::cos(p.yaw)},.045f+.05f*Unit(p.intensity),p.width*.32f,landed);
            else if(p.kind!=Kind::Mist)Ring(contact,.03f+.045f*Unit(p.intensity),
                std::clamp(p.width*.45f,.16f,.45f),landed);
            return false;
        }
    }
    return p.age<p.duration;
}
inline std::size_t KindCapacity(Kind kind)
{
    switch(kind) {
    case Kind::Sheet:return SheetCapacity;
    case Kind::Jet:return 24;
    case Kind::Mist:return 22;
    default:return 128;
    }
}
inline void Store(Particle particle)
{
    std::size_t kindCount=0,phaseCount=0,partCount=0,anchorCount=0;
    const bool entrySheet=particle.kind==Kind::Sheet&&particle.entry;
    Particle* replace=nullptr;
    for(auto& existing:particles)if(existing.kind==particle.kind) {
        ++kindCount;
        const bool samePhase=particle.kind!=Kind::Sheet||existing.entry==particle.entry;
        if(samePhase) {
            ++phaseCount;
            if(existing.breach&&existing.sourcePart==particle.sourcePart)++partCount;
            if(existing.breach&&existing.sourceAnchor==particle.sourceAnchor)++anchorCount;
        }
        if(!entrySheet&&!existing.breach&&samePhase&&
           (!replace||existing.age>replace->age))replace=&existing;
    }
    // Reserve some representation for every segment: an early head/back
    // release cannot fill the entire jet/drop pool before the tail emerges.
    if(particle.breach&&particle.sourcePart<Model::PartCount) {
        const std::size_t partLimit=particle.kind==Kind::Sheet?(entrySheet?EntryMassesPerPart:ExitMassesPerPart):
            particle.kind==Kind::Jet?2:particle.kind==Kind::Mist?2:14;
        if(partCount>=partLimit)return;
    }
    // The first exposed face must not spend the back/belly's later drops.
    // Two of six faces may shed a third coating drop; the others keep two.
    // Their total fourteen fits every part even when the final face exits late.
    if(particle.breach&&particle.sourceAnchor<SkinCount) {
        const std::size_t dropLimit=(particle.sourceAnchor%SkinPointsPerPart)%3==0?3:2;
        if((particle.kind==Kind::Drop&&anchorCount>=dropLimit)||
           (particle.kind==Kind::Jet&&anchorCount>=1))return;
    }
    // Independent entry/exit reservations keep returning impacts visible.
    // Ordinary sailing sheets keep their old cap; no visible breach mass is
    // replaced or queued for a delayed burst when its own phase is full.
    const bool phaseSpace=particle.kind!=Kind::Sheet||
        phaseCount<(entrySheet?Model::PartCount*EntryMassesPerPart:
            particle.breach?Model::PartCount*ExitMassesPerPart:std::size_t{18});
    if(phaseSpace&&kindCount<KindCapacity(particle.kind)&&particles.size()<ParticleCapacity)
        particles.push_back(particle);
    else if(particle.breach&&!entrySheet&&replace)*replace=particle;
    // Full visible breach pools drop births; they never queue a later burst
    // or erase fragments that have already become visible.
}
inline void Spawn(Kind kind,const XMFLOAT3& point,const XMFLOAT3& velocity,float width,float height,
    float depth,float duration,float yaw,float intensity,double born,bool breach=false,
    std::size_t sourcePart=Model::PartCount,std::size_t sourceAnchor=SkinCount,bool entry=false)
{
    if(!g_game.debugShipSprayEnabled || !CanEmit())return;
    float sea=0;if(!Surface(point,sea) || !Model::Finite(velocity))return;
    Particle p;p.kind=kind;p.position=p.birthPosition=point;p.waterGap=point.y-sea;
    p.velocity=p.birthVelocity=velocity;p.breach=breach;p.entry=entry;
    p.sourcePart=sourcePart<Model::PartCount?static_cast<std::uint8_t>(sourcePart):std::uint8_t{255};
    p.sourceAnchor=sourceAnchor<SkinCount?static_cast<std::uint8_t>(sourceAnchor):std::uint8_t{255};
    p.width=width;p.height=height;p.depth=depth;p.duration=duration;p.yaw=yaw;p.intensity=intensity;
    p.phase=Random()*DirectX::XM_2PI;p.variant=static_cast<std::uint32_t>(Random()*8);
    if(breach&&kind!=Kind::Mist) {
        // Fine fragments end at actual sea contact, not an estimate against
        // the birth wave, which may have fallen by the time they return.
        // The limit only guards a fragment that cannot find water again.
        if(kind==Kind::Drop||kind==Kind::Jet)p.duration=7.5f;
        // Coarse masses lose coherence on their authored short lifetime;
        // gravity/sea contact may end them sooner. Fine spray outlives them.
    }
    const float age=static_cast<float>(ShipWake::state.time-born);
    if(age<-.00001f || age>=p.duration)return;
    // New fragments are born along the swept path, not all at the final
    // position/time. Bring them to this frame without ageing old fragments twice.
    if(Integrate(p,std::max(0.0f,age),ShipWake::state.time))Store(p);
}

inline XMFLOAT2 Direction(const XMFLOAT3& velocity,std::size_t part)
{
    if(std::hypot(velocity.x,velocity.z)>.05f)return ShipWake::Unit({velocity.x,velocity.z});
    const auto forward=Model::Sub(Model::Transform({0,0,1},Model::world[part]),
        Model::Transform({0,0,0},Model::world[part]));
    return ShipWake::Unit({forward.x,forward.z});
}
inline void Spray(const XMFLOAT3& point,const XMFLOAT3& velocity,XMFLOAT2 forward,
    float strength,bool crossing,bool entering,double born)
{
    strength=Unit(strength);
    const float side=Random()<.5f?-1.0f:1.0f;
    const XMFLOAT2 right{forward.y,-forward.x};
    XMFLOAT3 carry{velocity.x*.10f,0,velocity.z*.10f};
    const float carrySpeed=std::hypot(carry.x,carry.z);
    if(carrySpeed>5)carry=Model::Mul(carry,5/carrySpeed);
    const float up=crossing?4.2f+2.4f*strength:1.8f+strength;
    const float outwardSpeed=crossing?2.8f+1.8f*strength:1.1f+.7f*strength;
    const float sheetWidth=crossing?3.0f+2.0f*strength:1.8f+1.2f*strength;
    const float sheetHeight=crossing?2.0f+2.0f*strength:.7f+.7f*strength;
    const float yaw=std::atan2(right.x*side,right.y*side);
    const XMFLOAT3 launch{carry.x+right.x*side*outwardSpeed,up,carry.z+right.y*side*outwardSpeed};
    // Contact events fan to both sides of the skin. Continuous travel retains
    // one small sheet per distance stamp, with no extra per-frame emitters.
    for(int fan=0;fan<(crossing?2:1);++fan) {
        const float fanSide=crossing?(fan==0?-1.0f:1.0f):side;
        auto root=point;
        if(crossing) {root.x+=right.x*fanSide*sheetWidth*.22f;root.z+=right.y*fanSide*sheetWidth*.22f;}
        float sea=0;if(!Surface(root,sea))continue;
        root.y=sea+.025f;
        const XMFLOAT3 v{carry.x+right.x*fanSide*outwardSpeed,up,carry.z+right.y*fanSide*outwardSpeed};
        Spawn(Kind::Sheet,root,v,sheetWidth,sheetHeight,crossing?.4f+.25f*strength:.22f+.14f*strength,
            crossing?1.5f:1.0f,std::atan2(right.x*fanSide,right.y*fanSide),strength,born);
    }
    const int count=crossing?6+int(strength*4):1;
    for(int i=0;i<count;++i) {
        const float angle=Random()*DirectX::XM_2PI;
        const float spread=(crossing?2.2f:.65f)+Random()*strength*2.0f;
        const XMFLOAT3 v{carry.x+std::sin(angle)*spread,up*(.65f+Random()*.45f),
            carry.z+std::cos(angle)*spread};
        const float size=crossing?.12f+Random()*.10f+strength*.03f:.09f+Random()*.06f+strength*.03f;
        auto center=point;center.y+=.18f;
        Spawn(Kind::Drop,center,v,size,size*(1.8f+strength),size,crossing?1.8f:1.2f,yaw,strength,born);
    }
    if(crossing && strength>.35f) {
        auto center=point;center.y+=.35f;
        Spawn(Kind::Mist,center,{launch.x*.25f,entering?.8f:1.1f,launch.z*.25f},
            2.6f+strength*1.7f,1.1f+strength,1,1.65f,yaw,strength*.70f,born);
    }
}
inline void Crossing(const XMFLOAT3& point,const XMFLOAT3& velocity,std::size_t part,
    float crossingSpeed,bool entering,double born)
{
    if(crossingSpeed<.20f)return;
    const auto& probe=probes[part];
    const float strength=std::max(.25f,Smooth(.20f,15.0f,crossingSpeed)*probe.impactWeight*(entering?1.0f:.80f));
    const auto direction=Direction(velocity,part);
    if(entering&&velocity.y<-.50f) {
        const float radius=std::clamp(3.6f+probe.halfWidth*.45f+strength*1.6f,4.0f,7.0f);
        const float span=std::clamp(3.4f+probe.halfWidth*.65f+strength*2.0f,4.0f,8.0f);
        Ring(point,strength,radius,born,true);
        Foam(point,direction,.20f+strength*.35f,span,born);
    } else {
        Ring(point,strength,2.0f+strength*2.8f,born,true);
        Foam(point,direction,.20f+strength*.35f,1.1f+strength,born);
    }
    // The actual 54 skin crossings own both large water volumes. Adding the
    // old symmetric crossing fans here doubles the breach into a fountain.
}
inline XMFLOAT3 SkinNormal(const SkinProbe& probe)
{
    const auto& world=Model::world[probe.part];
    return Model::Unit(Model::Sub(Model::Transform(Model::Add(probe.local,probe.normal),world),
        Model::Transform(probe.local,world)));
}
inline void ReleaseMasses(const XMFLOAT3& contact,const XMFLOAT3& carry,XMFLOAT2 outward,
    float width,float height,float depth,float lift,float spread,float strength,double born,
    std::size_t part,bool entry)
{
    // A short irregular row across the real contact, never a radial crown.
    // The exit's first exposed face uses three slots, reserving three for a
    // later face on the same part. Every mass has its own trajectory and size.
    const unsigned count=entry?unsigned(EntryMassesPerPart):unsigned(ExitMassesPerPart/2);
    const XMFLOAT2 side{outward.y,-outward.x};
    for(unsigned i=0;i<count;++i) {
        const float across=(float(i)+.15f+.70f*Random())/float(count)-.5f;
        const float along=(Random()-.5f)*depth*(entry?.20f:.28f);
        auto origin=contact;
        origin.x+=side.x*across*width*.58f+outward.x*along;
        origin.z+=side.y*across*width*.58f+outward.y*along;
        float sea=0;if(!Surface(origin,sea))continue;
        origin.y=sea+.12f+.18f*Random();
        const float size=width*(entry?.14f+.05f*Random():.20f+.09f*Random());
        const float tall=height*(.40f+.28f*Random());
        const float throwOut=spread*(.62f+.50f*Random());
        const float sideways=(Random()-.5f)*(entry?1.6f:4.0f);
        const float up=lift*(.70f+.34f*Random());
        const XMFLOAT3 velocity{carry.x+outward.x*throwOut+side.x*sideways,
            up,carry.z+outward.y*throwOut+side.y*sideways};
        const float yaw=std::atan2(velocity.x,velocity.z);
        Spawn(Kind::Sheet,origin,velocity,size,tall,size*(.72f+.28f*Random()),
            entry?1.25f+.50f*Random():1.55f+.70f*Random(),yaw,
            .50f+.50f*strength,born,true,part,SkinCount,entry);
    }
}
inline void ReleaseSkin(const SkinProbe& probe,std::size_t anchor,const XMFLOAT3& point,
    const XMFLOAT3& velocity,float wetness,bool waterline,double born)
{
    if(wetness<=.025f||!Model::Finite(velocity))return;
    // Broad torn water leaves the skin obliquely. Upward-only shared momentum
    // makes even disconnected geometry read as a continuously fed fountain.
    constexpr float plumeSpread=1.22f,plumeHeight=1.20f,ejectionScale=1.10f;
    const float rise=std::max(0.0f,velocity.y);
    // A retreating wave can expose stationary skin, but cannot supply the
    // upward momentum for a giant breach curtain.
    if(waterline&&rise<=.50f)return;
    const float climb=Smooth(.5f,24.0f,rise);
    const float rush=Smooth(12.0f,120.0f,std::hypot(velocity.x,velocity.z));
    const float volume=.35f+.65f*Smooth(1.0f,10.0f,probe.breadth);
    const float strength=Unit(wetness)*volume*(.30f+.70f*std::max(climb,rush*.60f));
    const auto normal=SkinNormal(probe);
    auto out=XMFLOAT2{normal.x,normal.z};
    if(std::hypot(out.x,out.y)<.12f) {
        const float angle=float(anchor)*2.3999632f+std::atan2(velocity.x,velocity.z);
        out={std::sin(angle),std::cos(angle)};
    } else out=ShipWake::Unit(out);
    XMFLOAT3 carry{velocity.x*.16f,0,velocity.z*.16f};
    const float carried=std::hypot(carry.x,carry.z);
    if(carried>9.0f)carry=Model::Mul(carry,9.0f/carried);
    const float yaw=std::atan2(out.x,out.y);
    if(waterline&&rise>2.0f&&wetness>.30f&&strength>.16f&&peelCooldown[probe.part]<=0) {
        auto root=point;float sea=0;
        if(Surface(root,sea)) {
            root.y=sea+.045f;
            // The broken crown spreads through comparable X/Z dimensions.
            // Derived depth and burst-jet lift inherit their scale once.
            const float width=plumeSpread*(5.2f+7.0f*Unit(probe.breadth/12.0f))*(.90f+.22f*strength);
            const float depth=width*(.70f+.15f*Random());
            const float height=plumeHeight*std::clamp((4.0f+3.0f*volume)*(.85f+.22f*climb),3.8f,8.0f);
            const float lift=ejectionScale*std::clamp(5.0f+4.5f*strength+rise*.025f,5.5f,11.5f);
            const float outward=4.5f+5.0f*strength+1.5f*climb;
            const float burstYaw=yaw+(Random()-.5f)*.70f;
            ReleaseMasses(root,Model::Mul(carry,.45f),out,width,height,depth,
                lift,outward,strength,born,probe.part,false);
            // One short ligament breaks free in depth rather than extending
            // the whole crown into long columns. Keep the part's other jet
            // slot available for actual coating released from a later face.
            {
                const float angle=burstYaw+Random()*DirectX::XM_2PI;
                const XMFLOAT2 radial{std::sin(angle),std::cos(angle)};
                const float radius=.12f+.12f*Random();
                auto origin=root;
                origin.x+=radial.x*width*radius;origin.z+=radial.y*depth*radius;
                float localSea=0;
                if(Surface(origin,localSea)) {
                    origin.y=localSea+.18f+.70f*Random();
                    const float jetWidth=.11f+.08f*strength;
                    const float radialSpeed=ejectionScale*(1.8f+Random()*(2.2f+3.0f*strength));
                    Spawn(Kind::Jet,origin,{carry.x*.22f+radial.x*radialSpeed,
                        lift*(.55f+.40f*Random()),carry.z*.22f+radial.y*radialSpeed},
                        jetWidth,1.2f+1.1f*strength,jetWidth*.94f,2.25f,angle,
                        .45f+.45f*strength,born,true,probe.part);
                }
            }
            jetCooldown[probe.part]=std::max(jetCooldown[probe.part],.11f);
            if(strength>.22f)for(int cloud=0;cloud<2;++cloud) {
                const float angle=burstYaw+(float(cloud)*.5f+.30f*Random())*DirectX::XM_2PI;
                const XMFLOAT2 radial{std::sin(angle),std::cos(angle)};
                auto mist=root;
                mist.x+=radial.x*width*(.10f+.18f*Random());
                mist.z+=radial.y*depth*(.10f+.18f*Random());
                float localSea=0;if(!Surface(mist,localSea))continue;
                mist.y=localSea+.45f+.95f*Random();
                const float size=1.20f*(1.8f+Random()*1.1f+strength*.55f);
                Spawn(Kind::Mist,mist,{carry.x*.10f+radial.x*(.45f+Random()),
                    .35f+Random()*.85f,carry.z*.10f+radial.y*(.45f+Random())},
                    size,1.15f*(.70f+Random()*.65f),1,.90f+.45f*Random(),
                    angle,.10f+.14f*strength,born,true,probe.part);
            }
        }
        peelCooldown[probe.part]=.45f;
    }
    auto detached=Model::Add(point,Model::Mul(normal,.08f));
    if(waterline)detached.y+=.14f;
    if(rise>1.5f&&strength>.12f&&jetCooldown[probe.part]<=0) {
        const float width=.10f+.10f*strength;
        const float angle=yaw+Random()*DirectX::XM_2PI;
        const XMFLOAT2 radial{std::sin(angle),std::cos(angle)};
        const float spread=ejectionScale*(1.0f+Random()*(1.6f+3.0f*strength));
        auto origin=detached;
        origin.x+=(Random()-.5f)*.35f*plumeSpread;origin.z+=(Random()-.5f)*.35f*plumeSpread;
        origin.y+=(Random()-.5f)*.20f;
        Spawn(Kind::Jet,origin,{carry.x*.40f+radial.x*spread,
            ejectionScale*std::clamp(1.8f+rise*.06f+Random()*3.8f+3.0f*strength,1.8f,12.0f),
            carry.z*.40f+radial.y*spread},width,.95f+1.55f*strength,
            width*.90f,2.5f,angle,.45f+.45f*strength,born,true,probe.part,anchor);
        jetCooldown[probe.part]=.11f;
    }
    // Every real skin point offers two small waterline drops. Only two of
    // each part's six points can spend a third slot on the finite wet coat.
    // Position, horizontal momentum and lift vary independently in a volume.
    const int drops=waterline?2:1;
    for(int drop=0;drop<drops;++drop) {
        const float spread=ejectionScale*(.8f+Random()*(2.4f+4.0f*strength));
        const float angle=yaw+Random()*DirectX::XM_2PI;
        const XMFLOAT2 radial{std::sin(angle),std::cos(angle)},side{radial.y,-radial.x};
        const float size=.08f+Random()*.14f;
        auto origin=detached;
        const float offset=plumeSpread*(waterline?.40f+std::min(1.6f,probe.breadth*.14f):.18f);
        origin.x+=(Random()-.5f)*2*offset;origin.z+=(Random()-.5f)*2*offset;
        if(waterline) {
            float localSea=0;if(!Surface(origin,localSea))continue;
            origin.y=std::max(origin.y,localSea+.18f)+Random()*.75f;
        } else origin.y+=(Random()-.5f)*.24f;
        const float baseLift=waterline?
            std::clamp(2.2f+Random()*5.8f+strength*3.5f+rise*.03f,2.2f,14.0f):
            std::clamp(-2.2f+Random()*5.0f+strength*1.8f+rise*.015f,-2.2f,6.0f);
        const float lift=baseLift>0?baseLift*ejectionScale:baseLift;
        const float sideways=(Random()-.5f)*1.6f*ejectionScale;
        Spawn(Kind::Drop,origin,{carry.x*.35f+radial.x*spread+side.x*sideways,lift,
            carry.z*.35f+radial.y*spread+side.y*sideways},size,size*(1.15f+Random()*.70f),
            size,2.0f,angle,.50f+.45f*strength,born,true,probe.part,anchor);
    }
}
inline void EnterSkin(const SkinProbe& probe,std::size_t anchor,const XMFLOAT3& point,
    const XMFLOAT3& velocity,double born)
{
    if(!Model::Finite(velocity)||velocity.y>=-.50f)return;
    const float impact=Smooth(.50f,35.0f,-velocity.y);
    const float rush=Smooth(12.0f,120.0f,std::hypot(velocity.x,velocity.z));
    const float volume=.35f+.65f*Smooth(1.0f,10.0f,probe.breadth);
    const float strength=volume*(.30f+.70f*std::max(impact,rush*.45f));
    const auto normal=SkinNormal(probe);
    auto out=XMFLOAT2{normal.x,normal.z};
    if(std::hypot(out.x,out.y)<.12f) {
        const float angle=float(anchor)*2.3999632f+std::atan2(velocity.x,velocity.z);
        out={std::sin(angle),std::cos(angle)};
    } else out=ShipWake::Unit(out);
    const float yaw=std::atan2(out.x,out.y);
    XMFLOAT3 carry{velocity.x*.08f,0,velocity.z*.08f};
    const float carried=std::hypot(carry.x,carry.z);
    if(carried>4.0f)carry=Model::Mul(carry,4.0f/carried);
    if(entryCooldown[probe.part]<=0) {
        auto root=point;float sea=0;
        if(Surface(root,sea)) {
            root.y=sea+.045f;
            const float width=std::clamp((8.0f+11.0f*Unit(probe.breadth/12.0f))*
                (.92f+.08f*strength),8.0f,19.0f);
            const float depth=width*(.85f+.15f*Random());
            const float height=std::clamp(width*(.24f+.24f*impact),2.8f,8.0f);
            const float burstYaw=yaw+(Random()-.5f)*.85f;
            // Concentrated upward displacement at the contact. Modest
            // horizontal momentum avoids the old radiating fireworks fan;
            // separate masses fall back without a persistent flower bowl.
            ReleaseMasses(root,Model::Mul(carry,.30f),out,width,height,depth,
                4.0f+4.0f*impact,1.0f+1.5f*impact,strength,born,probe.part,true);
            for(int cloud=0;cloud<2;++cloud) {
                const float angle=burstYaw+(float(cloud)*.5f+.25f*Random())*DirectX::XM_2PI;
                const XMFLOAT2 radial{std::sin(angle),std::cos(angle)};
                auto mist=root;
                mist.x+=radial.x*width*(.14f+.15f*Random());
                mist.z+=radial.y*depth*(.14f+.15f*Random());
                float localSea=0;if(!Surface(mist,localSea))continue;
                mist.y=localSea+.40f+.80f*Random();
                const float size=2.8f+1.6f*strength+.60f*Random();
                Spawn(Kind::Mist,mist,{carry.x*.10f+radial.x*(.60f+.80f*Random()),
                    .60f+.80f*Random(),carry.z*.10f+radial.y*(.60f+.80f*Random())},
                    size,.80f+.70f*Random(),1,1.0f+.40f*Random(),angle,.12f+.12f*strength,
                    born,true,probe.part,SkinCount,true);
            }
        }
        entryCooldown[probe.part]=.40f;
    }
    // Sparse edge droplets are predominantly lifted, then fall beside the
    // skirt. Long fast radial jets would restore the firework silhouette.
    // Each anchor still emits only at its actual downward contact.
    for(int drop=0;drop<2;++drop) {
        const float angle=yaw+(Random()-.5f)*2.4f;
        const XMFLOAT2 radial{std::sin(angle),std::cos(angle)},side{radial.y,-radial.x};
        const float offset=.30f+std::min(1.1f,probe.breadth*.10f);
        auto origin=point;
        origin.x+=(Random()-.5f)*2*offset;origin.z+=(Random()-.5f)*2*offset;
        float sea=0;if(!Surface(origin,sea))continue;
        origin.y=sea+.16f+.25f*Random();
        const float spread=1.2f+Random()*(1.2f+2.2f*impact),sideways=(Random()-.5f)*.65f;
        const float size=.12f+.16f*Random();
        Spawn(Kind::Drop,origin,{carry.x*.25f+radial.x*spread+side.x*sideways,
            3.2f+impact*3.6f+Random()*2.4f,carry.z*.25f+radial.y*spread+side.y*sideways},
            size,size*(1.15f+.70f*Random()),size,1.8f,angle,.50f+.45f*strength,
            born,true,probe.part,anchor,true);
    }
}
struct ContactSurfaceSamples
{
    XMFLOAT2 wetWindowCentre{};
    bool wetWindowValid = false, entireWindowWet = false;

    bool BeyondAllIslands(const XMFLOAT3& point)
    {
        // All sensors share this posed substep; island placement cannot change
        // while they are visited. Test the original shore path near any island.
        constexpr float radius = 64.0f;
        if (wetWindowValid && std::abs(point.x-wetWindowCentre.x)<=radius &&
            std::abs(point.z-wetWindowCentre.y)<=radius)
            return entireWindowWet;
        wetWindowCentre={point.x,point.z};
        wetWindowValid=true;
        entireWindowWet=true;
        for (const auto& island : g_game.islands) {
            const float reach=WorldIslandWetQueryReach(island.radius);
            if (!std::isfinite(reach*reach) || !std::isfinite(island.position.x) ||
                !std::isfinite(island.position.z)) {
                entireWindowWet=false;
                break;
            }
            const double distance=std::abs(static_cast<double>(reach));
            const double margin=radius+0.01+distance*0.00001;
            const double dx=static_cast<double>(point.x)-island.position.x;
            const double dz=static_cast<double>(point.z)-island.position.z;
            if (!(std::abs(dx)>distance+margin || std::abs(dz)>distance+margin)) {
                entireWindowWet=false;
                break;
            }
        }
        return entireWindowWet;
    }

    std::optional<AmbientProbeWaveHeights<CaptainWaterDefaultSourcesCpu>> wave;
    bool Sample(const XMFLOAT3& point,float& height)
    {
        if (!Model::Finite(point)) return false;
        if (!BeyondAllIslands(point) && ShipWake::WetAt({point.x,point.z})<=0) return false;
        if (!wave) wave.emplace(g_game.timeSeconds);
        height=wave->HeightAt(point.x,point.z);
        return std::isfinite(height);
    }
};

inline void ObserveSkin(float dt,double born,ContactSurfaceSamples& samples)
{
    for(std::size_t part=0;part<Model::PartCount;++part) {
        peelCooldown[part]=std::max(0.0f,peelCooldown[part]-dt);
        jetCooldown[part]=std::max(0.0f,jetCooldown[part]-dt);
        entryCooldown[part]=std::max(0.0f,entryCooldown[part]-dt);
    }
    for(std::size_t anchor=0;anchor<SkinCount;++anchor) {
        const auto& probe=skinProbes[anchor];
        if(!probe.valid)continue;
        auto& prior=skinHistory[anchor];
        const auto point=Model::Transform(probe.local,Model::world[probe.part]);
        float sea=0;if(!samples.Sample(point,sea)) {prior={};continue;}
        const float gap=point.y-sea;
        if(!prior.valid) {
            prior.position=point;prior.gap=gap;prior.valid=true;
            prior.dryArmed=gap>ArmThreshold;
            prior.wetArmed=gap< -ArmThreshold;
            prior.wetness=prior.wetArmed?.35f+.65f*Smooth(ArmThreshold,2.0f,-gap):0;
            continue; // First pose, including a submerged transform, never erupts.
        }
        const auto velocity=Model::Mul(Model::Sub(point,prior.position),1/dt);
        if(!Model::Finite(velocity)) {prior={};continue;}
        const bool entering=prior.dryArmed&&prior.gap> -EntryThreshold&&gap<=-EntryThreshold;
        if(entering) {
            const float fraction=Unit((prior.gap+EntryThreshold)/(prior.gap-gap));
            auto contact=Lerp(prior.position,point,fraction);float height=0;
            if(velocity.y<-.50f&&Surface(contact,height)) {
                contact.y=height;
                EnterSkin(probe,anchor,contact,velocity,born-dt+double(fraction)*dt);
            }
            prior.dryArmed=false;
        }
        if(gap>ArmThreshold)prior.dryArmed=true;
        if(gap<0) {
            prior.wetness=std::min(1.0f,prior.wetness+dt*3.0f);
            if(gap< -ArmThreshold) {
                prior.wetArmed=true;
                prior.wetness=std::max(prior.wetness,.35f+.65f*Smooth(ArmThreshold,2.0f,-gap));
            }
            prior.shedRemaining=prior.dripClock=0;
        }
        const bool leaving=prior.wetArmed&&prior.gap<EntryThreshold&&gap>=EntryThreshold;
        if(leaving) {
            const float fraction=Unit((prior.gap-EntryThreshold)/(prior.gap-gap));
            auto contact=Lerp(prior.position,point,fraction);float height=0;
            if(Surface(contact,height)&&velocity.y>.50f) {
                contact.y=height;
                ReleaseSkin(probe,anchor,contact,velocity,prior.wetness,true,
                    born-dt+double(fraction)*dt);
                prior.shedRemaining=.20f+.15f*Smooth(.5f,24.0f,velocity.y);
                prior.dripClock=.035f+.018f*float(anchor%SkinPointsPerPart);
                prior.wetness*=.70f;
            }
            prior.wetArmed=false;
        } else if(prior.shedRemaining>0) {
            prior.shedRemaining=std::max(0.0f,prior.shedRemaining-dt);
            // Only a finite wet coating follows real skin briefly. The main
            // curtain stays at its actual waterline birth; no high-air walls.
            if(gap>=0&&gap<=Model::length*.45f&&prior.shedRemaining>0) {
                prior.dripClock-=dt;
                if(prior.dripClock<=0) {
                    ReleaseSkin(probe,anchor,point,velocity,
                        prior.wetness*Unit(prior.shedRemaining/.35f),false,born);
                    prior.wetness*=.66f;
                    prior.dripClock=.11f+.012f*float(anchor%SkinPointsPerPart);
                }
            } else if(gap>Model::length*.45f)prior.shedRemaining=0;
        }
        if(gap>=0)prior.wetness=std::max(0.0f,prior.wetness-dt*.35f);
        prior.position=point;prior.gap=gap;
    }
}
inline float Coupling(float gap)
{
    if(gap>=0)return 1-Smooth(0,AirReach,gap);
    const float depth=-gap;
    // A submerged body drives a wider, weaker pressure wake, without surface
    // spray. At 20 m the wave strength is about 19% of the waterline value.
    return (.16f+.84f*std::exp(-depth/6.0f))*(1-Smooth(24,36,depth));
}
inline void TravelStamp(const XMFLOAT3& skin,const XMFLOAT3& velocity,std::size_t part,
    double born,float boost,std::uint32_t stamp)
{
    float sea=0;if(!Surface(skin,sea))return;
    const float gap=skin.y-sea,coupling=Coupling(gap);
    if(coupling<=.0001f)return;
    const float depth=std::max(0.0f,-gap);
    const XMFLOAT3 relative{velocity.x-ShipWake::state.current.x,velocity.y,velocity.z-ShipWake::state.current.y};
    const float speed=std::hypot(relative.x,relative.z);
    const float drive=Smooth(.5f,55.56f,speed);
    if(drive<=.0001f)return;
    const auto forward=Direction(relative,part);const XMFLOAT2 right{forward.y,-forward.x};
    const auto& probe=probes[part];
    const float strength=drive*coupling*(1+.12f*Unit(boost));
    const float broad=1+std::min(depth,20.0f)*.055f;
    XMFLOAT3 water{skin.x,sea,skin.z};
    if(probe.waveWeight>0)for(float side:{-1.0f,1.0f}) {
        auto point=water;point.x+=right.x*probe.halfWidth*side;point.z+=right.y*probe.halfWidth*side;
        ShipWake::Particle p;
        // Two outward/backward pressure packets form the sides of the wake.
        // Only the head/front body contribute, with their weights summing to 1.
        p.direction={right.x*side*.92f-forward.x*.38f,right.y*side*.92f-forward.y*.38f};
        p.radius=3.2f*broad;p.width=(1.8f+probe.halfWidth*.55f)*broad;
        p.wavelength=(7.5f+probe.halfWidth)*broad;p.energy=.26f*strength*probe.waveWeight;
        p.life=5.8f;AddPacket(p,point,born);
    }
    const float nearSurface=(1-Smooth(.40f,6.0f,depth))*(1-Smooth(.3f,AirReach,std::max(0.0f,gap)));
    if(probe.foamWeight>0)Foam(water,forward,drive*nearSurface*probe.foamWeight,Spacing,born);
    // Distance rather than render/frame count sets the small spray frequency.
    // Fully submerged motion cannot launch an airborne sheet above the sea.
    if(probe.waveWeight>0 && stamp%4==0 && gap>-.65f && gap<1.3f && nearSurface>.1f)
        Spray(water,relative,forward,drive*nearSurface*.38f,false,false,born);
}

inline void Advance(float dt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SkyWaterAdvance);
    if(!std::isfinite(dt) || dt<=0)return;
    if(!WorldEnabled()) {particles.clear();BubbleTrail::Reset();Suspend();return;}
    if(!g_game.debugShipSprayEnabled) {particles.clear();BubbleTrail::Reset();}
    if(g_game.debugShipWakeMapFrozen || g_game.pauseMenuOpen) {Suspend();return;}
    FftOceanScopedReuse::Scope payloadScope(FftOceanScopedReuse::enabled||FftOceanScopedReuse::validate);
    if(FftOceanScopedReuse::Scope::Current())++FftOceanScopedReuse::scopes;
    SkyWaterFftObservation::Scope fftObserver(g_navalPerformanceCapture);
    BubbleTrail::Advance(dt);
    // The world owner has already advanced ShipWake exactly once this frame.
    // This function only ages our private airborne fragments.
    for(auto& p:particles)if(!Integrate(p,std::min(dt,.1f),ShipWake::state.time))p.duration=0;
    particles.erase(std::remove_if(particles.begin(),particles.end(),[](const auto& p){return p.age>=p.duration;}),particles.end());
}

inline void Observe(float dt,double born,float boost)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SkyWaterObserve);
    if(!ready || !OwnsPlayer() || !Model::ready || !CanEmit() ||
        !std::isfinite(dt) || dt<=0 || !std::isfinite(born) || !Model::Finite(Model::root)) {Suspend();return;}
    const auto rootDelta=Model::Sub(Model::root,previousRoot);
    const float rootTravel=std::hypot(rootDelta.x,rootDelta.z);
    const bool continuous=baseline && born>previousBorn && born-previousBorn<=.15 &&
        std::sqrt(Model::Dot(rootDelta,rootDelta))<=std::max(6.0f,dt*250.0f);
    if(!continuous) {
        history={};skinHistory={};peelCooldown={};jetCooldown={};entryCooldown={};
        BubbleTrail::Suspend();
    }
    // A clipped/stationary root cannot paint a sailing trail merely because
    // its spine or fins are still swaying. Local water crossings remain valid.
    const bool travelling=continuous && rootTravel/dt>.5f;
    const bool bubbleMoving=continuous&&rootDelta.y<=0&&
        std::sqrt(Model::Dot(rootDelta,rootDelta))/dt>1.0f;
    if(!bubbleMoving)BubbleTrail::Suspend();
    ContactSurfaceSamples samples;
    for(std::size_t part=0;part<Model::PartCount;++part) {
        if(!probes[part].valid)continue;
        const auto point=Model::Transform(probes[part].local,Model::world[part]);
        float sea=0;auto& prior=history[part];
        if(!samples.Sample(point,sea)) {prior={};BubbleTrail::Cancel(part);continue;}
        const float gap=point.y-sea;
        if(!prior.valid) {
            prior.position=point;prior.gap=gap;prior.valid=true;
            prior.dryArmed=gap>ArmThreshold;prior.wetArmed=gap< -ArmThreshold;
            continue;
        }
        prior.cooldown=std::max(0.0f,prior.cooldown-dt);
        const auto delta=Model::Sub(point,prior.position);
        const auto velocity=Model::Mul(delta,1/dt);
        const bool entering=prior.dryArmed && prior.gap> -EntryThreshold && gap<=-EntryThreshold;
        const bool leaving=prior.wetArmed && prior.gap<EntryThreshold && gap>=EntryThreshold;
        auto bubbleBefore=prior.position;float bubbleDt=dt;
        if(entering || leaving) {
            const float level=entering?-EntryThreshold:EntryThreshold;
            const float fraction=Unit((prior.gap-level)/(prior.gap-gap));
            auto contact=Lerp(prior.position,point,fraction);float contactSea=0;
            if(Surface(contact,contactSea)) {
                contact.y=contactSea;
                if(entering&&velocity.y<-.50f&&bubbleMoving) {
                    BubbleTrail::Arm(part);
                    bubbleBefore=contact;bubbleDt=dt*(1.0f-fraction);
                }
                if(prior.cooldown<=0) {
                    Crossing(contact,velocity,part,std::min(25.0f,std::abs(gap-prior.gap)/dt),entering,
                        born-dt+double(fraction)*dt);
                    prior.cooldown=ContactCooldown;
                }
            }
            if(entering)prior.dryArmed=false;else prior.wetArmed=false;
        }
        BubbleTrail::ObservePart(part,bubbleBefore,point,velocity,bubbleDt,born,bubbleMoving);
        if(gap>ArmThreshold)prior.dryArmed=true;
        if(gap< -ArmThreshold)prior.wetArmed=true;
        const float distance=std::hypot(delta.x,delta.z);
        const auto& probe=probes[part];
        if(travelling && distance>.00001f && (probe.waveWeight>0 || probe.foamWeight>0) &&
            (Coupling(gap)>.0001f || Coupling(prior.gap)>.0001f)) {
            // Carry the remainder between substeps. No rate cap or skipped
            // high-speed span: every 1.65 m gets its interpolated birth point.
            const float total=prior.travel+distance;
            const int count=static_cast<int>(std::floor(total/Spacing));
            const float first=Spacing-prior.travel;
            for(int i=0;i<count;++i) {
                const float fraction=Unit((first+float(i)*Spacing)/distance);
                TravelStamp(Lerp(prior.position,point,fraction),velocity,part,
                    born-dt+double(fraction)*dt,boost,++prior.stamps);
            }
            prior.travel=std::max(0.0f,total-float(count)*Spacing);
        } else prior.travel=0;
        prior.position=point;prior.gap=gap;
    }
    ObserveSkin(dt,born,samples);
    previousRoot=Model::root;previousBorn=born;baseline=true;
}
}
