#pragma once
#include <limits>
#include <memory>
#include <type_traits>
#include "pirate_ship_wake_sources.h"
#include "rendering/effects/pirate_explosion_wave_fan.h"
#include "pirate_ghost_water_events.h"
#include "pirate_ocean_interaction_v2_controls.h"
#include "rendering/atmosphere/pirate_cloud_altitude.h"

namespace OceanInteractionV2 {
    inline bool AcceptsShipInput();
    inline bool AddSweptShipImpulse(XMFLOAT2,float,float,int,double);
    inline bool AddImpulse(XMFLOAT2 worldXZ,float radiusMetres,float heightMetres);
    inline bool AddImpactContact(XMFLOAT2 position,float radiusMetres,float heightMetres);
    inline bool AddDropletReturn(XMFLOAT2 position,float width,float intensity);
}

namespace ExplosionWaterQuery { inline bool HasWaves(); }

// Simulation-owned, Lagrangian wake history. Raster targets are caches, never
// the owner of the history. No render-frame debt, texture reprojection loss,
// direction recovery from foam age, or fixed-capacity source ring is involved.
namespace ShipWake
{
constexpr float kSourceStep = 1.0f / 30.0f;
constexpr float kFoamLifetime = 6.0f;
constexpr float kImpactFoamLifetime = 4.5f;
constexpr float kWaveLifetime = 8.0f;
// One metre-scale gain for both rendered displacement and external ship support.
constexpr float kWaveDisplacementGain = 1.8f;
constexpr uint32_t kIndependentImpactSource = 0x494d5043u;
constexpr uint32_t kPlaningFoamSource = 0x4c50464du;
struct Edge { XMFLOAT2 p, normal; float length; };
struct Pose
{
    XMFLOAT3 p{};
    float yaw = 0;
    bool valid = false;
    float identity = 0;
    XMFLOAT3 visual{}; // captured bob, pitch, roll; never read current pose for old sources
};
struct Particle
{
    XMFLOAT2 origin{}, direction{0, 1}, drift{};
    double born = 0;
    float life = kFoamLifetime, radius = 1, width = 1;
    float energy = 0, aeration = 0, shear = 0, seed = 0;
    float wavelength = 0; // zero: foam; positive: wave; negative: ambient-foam sweep
    float phase = 0;
    float radialSpeed = 0; // positive: outward circular ripple; zero keeps the existing packet path
    uint32_t source = 0;
    // Immutable wavelength derivatives, finalized by AppendParticle at birth.
    // CPU history only; the GPU instance layout remains unchanged.
    float waveNumber = 0, angularFrequency = 0, groupSpeed = 0;
};
static_assert(sizeof(Particle) == 88, "Wake history wavelength cache adds eight bytes per source.");
// Legacy radial packet math remains shared with ordinary swimmer ripples.
// New explosion fans use explicitly tagged directional Particle records.
struct ExplosionWave
{
    XMFLOAT2 origin{};
    double born = 0.0;
    float radius = 2.0f, width = 1.3f, speed = 5.0f;
    float amplitude = 1.0f, life = 11.0f, foam = 0.5f;
    float decayRate = 0.055f; // Shared radial evaluator also serves ordinary swimmer rings.
};
struct ExplosionWaveFrame
{
    XMFLOAT2 center{};
    float radius, width, amplitude, amplitudeRate;
};
struct CannonRippleBudget
{
    static constexpr size_t kMaxLive = 16;
    static constexpr size_t kNearReserve = 4;
    static constexpr size_t kMaxPending = 64;
    static constexpr double kWindow = .060;
    struct Group
    {
        XMFLOAT3 anchor{}, center{};
        float radius = 0, pressure = 0, yaw = 0;
        std::uint32_t seed = 0;
        bool coupledProjectile = false;
        float spread = 0;
        unsigned count = 1;
    };
    std::vector<Group> pending;
    std::array<double, kMaxLive> liveUntil{};
    double windowStart = 0;
    std::uint64_t merged = 0, skipped = 0;
};
inline bool cannonRippleBudgetEnabled = false;
struct State
{
    std::vector<Particle> particles;
    std::vector<ExplosionWave> explosionWaves;
    std::vector<Edge> hull;
    std::array<Pose, kMaxShipBattleEnemyShips + 1> previous{};
    std::array<Pose, kMaxShipBattleEnemyShips + 1> emittedPose{};
    double time = 0, nextSource = 0;
    uint64_t tick = 0, revision = 1, emitted = 0, impacts = 0, resets = 0;
    uint64_t hullHash = 0;
    uint32_t seed = 1, debugSerial = 0;
    int scene = -1;
    XMFLOAT2 currentOffset{}; // integrated water-current displacement
    XMFLOAT2 current{};
    bool initialized = false;
    // Set at insertion and refreshed from survivors during normal expiry.
    bool mayContainForwardWaves = false;
    bool mayContainExplosionFans = false;
    CannonRippleBudget cannonRipples;
};
// The ORIGINAL single process-life history owns this very State object.
// All original writers/readers retain one address; resets assign its contents.
// This is not an independent private world, snapshot, or cloned wave list.
inline const std::shared_ptr<State> originalHistoryOwner = std::make_shared<State>();
inline State& state = *originalHistoryOwner;

inline float Length(XMFLOAT2 a) { return std::sqrt(a.x * a.x + a.y * a.y);
}
inline XMFLOAT2 Unit(XMFLOAT2 a)
{
    const float l = Length(a);
    return l > 0.00001f ? XMFLOAT2{a.x / l, a.y / l} : XMFLOAT2{0, 1};
}
inline XMFLOAT2 Rotate(XMFLOAT2 p, float yaw)
{
    const float s = std::sin(yaw), c = std::cos(yaw);
    return {p.x * c + p.y * s, -p.x * s + p.y * c};
}
inline float Random()
{
    state.seed = state.seed * 1664525u + 1013904223u;
    return static_cast<float>(state.seed >> 8) / 16777216.0f;
}
inline bool Supported() { return g_game.scene == SceneKind::WorldMap || g_game.scene == SceneKind::ShipDeck;
}

inline bool StormTrailsSuppressed(const GameState& game)
{
    return game.debugStormWakeDisabled &&
        (game.scene == SceneKind::WorldMap || game.scene == SceneKind::ShipDeck) &&
        game.stormOcean.stormIntensity >= 0.50f;
}
inline bool IsShipTrailSource(uint32_t source)
{
    return source <= static_cast<uint32_t>(kMaxShipBattleEnemyShips);
}
inline bool IsShipTrail(const Particle& particle)
{
    // Hull sources and ship splash-return packets use these IDs. Swimmer
    // history and independent impacts use high IDs; blast waves have a separate list.
    return IsShipTrailSource(particle.source);
}

inline float WetAt(XMFLOAT2 p)
{
    return WorldIslandWetAtOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{},p);
}

#include "gameplay/ships/pirate_ship_explosion_wave_original_cpu.h"
inline ExplosionWaveFrame EvaluateExplosionWave(const ExplosionWave& wave, float age)
{
    return EvaluateExplosionWaveOriginalCpu(state,wave,age);
}

inline void BuildHull()
{
    const uint64_t hash = 0xF17ED5A1ull+(OwnShipIsWarship()?1:0);
    if (hash == state.hullHash && !state.hull.empty()) return;
    state.hullHash = hash;
    state.hull.clear();
        const auto& rows = ShipHullWaterline(g_ownShipHullKind);
        for (size_t i=1; i<std::size(rows); ++i)
        {
            const float z0=rows[i-1].forward*kFixedShipAssetScale, z1=rows[i].forward*kFixedShipAssetScale;
            const float w0=rows[i-1].halfWidth*kFixedShipAssetScale, w1=rows[i].halfWidth*kFixedShipAssetScale;
            if (w0+w1 <= 0.0f) continue;
            for (float side : {-1.0f,1.0f})
            {
                const XMFLOAT2 tangent{side*(w1-w0),z1-z0};
                state.hull.push_back({{side*(w0+w1)*0.5f,(z0+z1)*0.5f},
                    Unit({side*tangent.y,-side*tangent.x}),Length(tangent)});
            }
        }
        state.hull.push_back({{0,rows[0].forward*kFixedShipAssetScale},{0,-1},rows[0].halfWidth*2*kFixedShipAssetScale});

}

inline const std::vector<Edge>& WarshipHullEdges()
{
    static const auto edges=[] {
        std::vector<Edge> result;
        const auto& rows=ShipHullWaterline(ShipHullKind::Warship);
        for(size_t i=1;i<rows.size();++i) {
            const float z0=rows[i-1].forward*kFixedShipAssetScale,z1=rows[i].forward*kFixedShipAssetScale;
            const float w0=rows[i-1].halfWidth*kFixedShipAssetScale,w1=rows[i].halfWidth*kFixedShipAssetScale;
            if(w0+w1<=0)continue;
            for(float side:{-1.0f,1.0f}) {
                const XMFLOAT2 tangent{side*(w1-w0),z1-z0};
                result.push_back({{side*(w0+w1)*.5f,(z0+z1)*.5f},Unit({side*tangent.y,-side*tangent.x}),Length(tangent)});
            }
        }
        result.push_back({{0,rows[0].forward*kFixedShipAssetScale},{0,-1},rows[0].halfWidth*2*kFixedShipAssetScale});
        return result;
    }();
    return edges;
}

inline void AppendParticle(State& history, Particle& particle)
{
    // Every insertion comes here after authoring/copying the final wavelength.
    // Preserve the reconstruction's original ordered float calculations.
    const bool wave = particle.wavelength > 0;
    const float k = wave ? 2 * kPi / particle.wavelength : 0;
    const float omega = wave ? std::sqrt(9.81f * k) : 0;
    const float groupSpeed = wave ? omega / (2 * k) : 0;
    particle.waveNumber = k;
    particle.angularFrequency = omega;
    particle.groupSpeed = groupSpeed;
    // Set before insertion: even an allocation failure can only cause an extra scan.
    if(ForwardWave::IsSource(particle.source))history.mayContainForwardWaves=true;
    if(wave && particle.radialSpeed==0 && particle.source==ForwardWave::ExplosionSource)
        history.mayContainExplosionFans=true;
    history.particles.push_back(particle); // grows; no silent high-quality source drops
}

inline void Add(Particle p, double born, XMFLOAT2 birthCurrent)
{
    p.born = born;
    // Foam follows current exactly once. Wave packets use the same ambient
    // transport, with their own group velocity added at reconstruction time.
    p.origin.x -= birthCurrent.x;
    p.origin.y -= birthCurrent.y;
    p.seed = Random() * 97.0f;
    AppendParticle(state, p);
    ++state.emitted;
}

inline Pose InterpolatePose(const Pose& a, const Pose& b, float t)
{
    Pose result = b;
    result.p = {a.p.x + (b.p.x-a.p.x)*t, a.p.y + (b.p.y-a.p.y)*t, a.p.z + (b.p.z-a.p.z)*t};
    result.yaw = a.yaw + WrapAngle(b.yaw-a.yaw)*t;
    result.visual = {a.visual.x + (b.visual.x-a.visual.x)*t,
        a.visual.y + (b.visual.y-a.visual.y)*t, a.visual.z + (b.visual.z-a.visual.z)*t};
    return result;
}

inline XMMATRIX HullRotation(const Pose& pose)
{
    return XMMatrixRotationRollPitchYaw(pose.visual.y, pose.yaw, -pose.visual.z);
}

inline XMFLOAT3 HullPoint(const Edge& edge, const Pose& pose, uint32_t source)
{
    if (source != 0 || g_game.scene != SceneKind::WorldMap)
    {
        const XMFLOAT2 offset = Rotate(edge.p, pose.yaw);
        return {pose.p.x + offset.x, pose.p.y, pose.p.z + offset.y};
    }
    XMFLOAT3 point;
    XMStoreFloat3(&point, XMVector3TransformCoord(XMVectorSet(edge.p.x, 0.0f, edge.p.y, 1.0f), HullRotation(pose)));
    return {pose.p.x + point.x, pose.p.y + pose.visual.x + ShipVisualFreeboardOffset() + point.y, pose.p.z + point.z};
}

inline XMFLOAT2 HullTangent(XMFLOAT2 tangent, const Pose& pose, uint32_t source)
{
    if (source != 0 || g_game.scene != SceneKind::WorldMap) return Rotate(tangent, pose.yaw);
    XMFLOAT3 world;
    XMStoreFloat3(&world, XMVector3TransformNormal(XMVectorSet(tangent.x, 0.0f, tangent.y, 0.0f), HullRotation(pose)));
    return Unit({world.x, world.z});
}

inline XMFLOAT2 HullNormal(const Edge& edge, const Pose& pose, uint32_t source)
{
    const auto tangent = HullTangent({edge.normal.y, -edge.normal.x}, pose, source);
    return {-tangent.y, tangent.x};
}

#include "pirate_ship_wake_producer_original_cpu.h"
inline void EmitFoamSweep(const Pose& pose,XMFLOAT2 velocity,float span,double born,XMFLOAT2 birthCurrent)
{
    EmitFoamSweepOriginalCpu(ShipWakeProducerDefaultSourcesOriginalCpu{},pose,velocity,span,born,birthCurrent);
}
inline float HullContactWeight(const XMFLOAT3& contact,uint32_t source,double born)
{
    return HullContactWeightOriginalCpu(ShipWakeProducerDefaultSourcesOriginalCpu{},contact,source,born);
}
inline void EmitEdge(const Edge& edge,const Pose& pose,XMFLOAT2 velocity,float angularVelocity,
    float span,double born,XMFLOAT2 birthCurrent,uint32_t source,bool waveTick,std::vector<SternFoamPiece>& sternFoam)
{
    EmitEdgeOriginalCpu(ShipWakeProducerDefaultSourcesOriginalCpu{},edge,pose,velocity,
        angularVelocity,span,born,birthCurrent,source,waveTick,sternFoam);
}
inline void EmitSternRecovery(const Edge* edges,size_t count,const Pose& pose,
    XMFLOAT2 velocity,double born,XMFLOAT2 birthCurrent,uint32_t source)
{
    EmitSternRecoveryOriginalCpu(ShipWakeProducerDefaultSourcesOriginalCpu{},edges,count,
        pose,velocity,born,birthCurrent,source);
}

inline Pose PlayerPose()
{
    Pose result;
    result.p = g_game.scene == SceneKind::WorldMap ? g_game.shipPosition : XMFLOAT3{0, 0, 0};
    result.yaw = g_game.scene == SceneKind::WorldMap ? g_game.shipYaw : 0.0f;
    result.valid = true;
    result.identity=OwnShipIsWarship()?1.0f:0.0f;
    if (g_game.scene == SceneKind::WorldMap)
    {
        const auto visual = CurrentShipVisualPose();
        result.visual = {visual.bob, visual.pitch, visual.roll};
    }
    return result;
}
inline Pose EnemyPose(const ShipBattleEnemyShip& enemy)
{
    Pose result;
    result.valid = enemy.active && !IsShipBattleEnemySinking(enemy);
    result.identity = enemy.bobSeed;
    if (g_game.scene == SceneKind::WorldMap)
    {
        result.p = ShipVisualLocalToWorld(enemy.position, g_game.shipPosition, g_game.shipYaw);
        result.yaw = enemy.yaw;
    }
    else { result.p = enemy.position; result.yaw = enemy.side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2; }
    return result;
}

inline void Advance(float dt)
{
    AdvanceOriginalCpu(ShipWakeProducerDefaultSourcesOriginalCpu{},dt);
}
} // namespace ShipWake

#include "gameplay/ships/pirate_ship_forward_wave.h"

inline void ResetRebuiltShipWake()
{
    g_game.explosionWaterLandings = {};
    SwimmerWater::Reset();
    ShipDeckWater::Reset();
    g_game.shipSplash = {};
    g_game.shipSprayParticles.clear();
    g_game.shipWaterPreviousWorldValid = false;
    const uint64_t revision = ShipWake::state.revision + 1;
    for(auto& pulse:g_game.beamWaterPulses)pulse.visual=false;
    ShipWake::state = {};
    ShipWake::state.revision = revision;
    ShipWake::state.debugSerial = g_game.debugShipWakeWaveImpulseSerial;
}

inline void QueueRebuiltWakeImpact(const WakeWaveImpulse& impulse)
{
    ShipWake::QueueRebuiltWakeImpactOriginalCpu(ShipWake::ShipWakeProducerDefaultSourcesOriginalCpu{},impulse);
}

inline float QueueExplosionOceanFan(const XMFLOAT3& position,float blastRadius,float pressure,
    float yaw,std::uint32_t seed,bool projectileEntry=false,bool coupledProjectile=false)
{
    using namespace ShipWake;
    if (!Supported() || !state.initialized || !g_game.debugShipWakeWaveFieldEnabled ||
        g_game.debugShipWakeMapFrozen || g_game.pauseMenuOpen) return 0;
    if(!std::isfinite(position.x)||!std::isfinite(position.y)||!std::isfinite(position.z)||
        !std::isfinite(blastRadius)||blastRadius<=0||!std::isfinite(pressure)||pressure<=0||
        !std::isfinite(yaw)||WetAt({position.x,position.z})<=0)return 0;
    float lifetime=0;
    for(int sector=0;sector<ExplosionWaveFan::Count;++sector) {
        const auto s=ExplosionWaveFan::Make(yaw,blastRadius,sector,seed);
        const XMFLOAT2 point{position.x+s.offset.x,position.z+s.offset.y};
        if(!std::isfinite(point.x)||!std::isfinite(point.y)||WetAt(point)<=0)continue;
        Particle wave;
        wave.origin={point.x-state.currentOffset.x,point.y-state.currentOffset.y};
        wave.direction=s.direction;wave.born=state.time;
        wave.radius=s.radius;wave.width=s.width;wave.life=s.life;
        // Only a fraction of a projectile impact travels in the long surface
        // wave. The concentrated vertical impulse is represented by the spray.
        wave.energy=s.amplitude*pressure*(projectileEntry?.14f:1.f)/kWaveDisplacementGain;
        wave.wavelength=s.wavelength;wave.source=ForwardWave::ExplosionSource;
        wave.seed=static_cast<float>((seed>>8)&1023u)*.094f+sector*7.31f;
        AppendParticle(state,wave);++state.emitted;
        Particle foam=wave;
        foam.radius=s.foamRadius;foam.width=s.foamWidth;foam.life=s.foamLife;
        foam.energy=s.foamEnergy*pressure*((projectileEntry && !coupledProjectile) ? 2.1f : 1.f);foam.wavelength=0;
        if(projectileEntry && !coupledProjectile) {
            // Aerated water rides the projected throw. The pressure wave still
            // travels on every bearing, including through gaps in the foam.
            const float bearing=std::atan2(s.direction.x,s.direction.y)-yaw;
            const float forward=.5f+.5f*std::cos(bearing);
            const float phase=static_cast<float>(seed&255u)*(DirectX::XM_2PI/256.f);
            const float patch=.5f+.5f*std::cos(3.f*bearing+phase);
            // Keep initial foam beneath the breaking lip. Actual returning
            // drops already deposit foam farther away as the column collapses.
            foam.origin.x-=s.offset.x*(.54f-.21f*forward);
            foam.origin.y-=s.offset.y*(.54f-.21f*forward);
            foam.radius*=.46f+.24f*forward;
            foam.width*=.32f+.19f*patch;
            foam.energy*=.065f+.16f*forward+.16f*patch;
            foam.life*=.48f+.16f*patch+.12f*forward;
        }
        foam.aeration=.68f;foam.shear=.72f;
        AppendParticle(state,foam);++state.emitted;
        lifetime=std::max({lifetime,wave.life,foam.life});
    }
    if(lifetime>0){++state.impacts;++state.revision;}
    return lifetime;
}

namespace ShipWake
{
inline float CannonRippleDistanceSq(const XMFLOAT3& a, const XMFLOAT3& b)
{
    const float dx=a.x-b.x, dz=a.z-b.z;
    return dx*dx+dz*dz;
}

inline void QueueCannonRipple(const XMFLOAT3& position, float radius, float pressure,
    float yaw, std::uint32_t seed, bool coupledProjectile=false)
{
    if(!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
        !std::isfinite(radius) || radius<=0 || !std::isfinite(pressure) || pressure<=0 ||
        !std::isfinite(yaw)) return;
    auto& budget=state.cannonRipples;
    if(budget.pending.empty()) budget.windowStart=state.time;
    // Compare against a fixed real impact so a chain of nearby hits cannot
    // pull one group across the length of a broadside.
    for(auto& group:budget.pending) {
        const float distanceSq=CannonRippleDistanceSq(position,group.anchor);
        if(distanceSq>1.0f) continue;
        const float share=1.0f/static_cast<float>(++group.count);
        group.center.x+=(position.x-group.center.x)*share;
        group.center.z+=(position.z-group.center.z)*share;
        group.spread=std::max(group.spread,std::sqrt(distanceSq));
        group.radius=std::max(group.radius,radius);
        if(pressure>group.pressure) {
            group.pressure=pressure;
            group.yaw=yaw;
            group.seed=seed;
            group.coupledProjectile=coupledProjectile;
        }
        ++budget.merged;
        return;
    }
    if(budget.pending.size()<CannonRippleBudget::kMaxPending)
        budget.pending.push_back({position,position,radius,pressure,yaw,seed,coupledProjectile});
    else
        ++budget.skipped;
}

inline void FlushCannonRipples(const XMFLOAT3& eye)
{
    auto& budget=state.cannonRipples;
    if(budget.pending.empty() || state.time-budget.windowStart<CannonRippleBudget::kWindow) return;
    const auto distanceSq=[&](const CannonRippleBudget::Group& group) {
        const float distance=CannonRippleDistanceSq(group.center,eye);
        return std::isfinite(distance)?distance:std::numeric_limits<float>::infinity();
    };
    std::sort(budget.pending.begin(),budget.pending.end(),[&](const auto& a,const auto& b) {
        return distanceSq(a)<distanceSq(b);
    });
    for(const auto& group:budget.pending) {
        const bool nearCamera=distanceSq(group)<=80.0f*80.0f;
        // Keep four slots available to near-camera hits even when a distant
        // broadside arrives first. Live groups always decay in place.
        const auto first=budget.liveUntil.begin()+(nearCamera?0:CannonRippleBudget::kNearReserve);
        const auto slot=std::find_if(first,budget.liveUntil.end(),[](double until) {return until<=state.time;});
        if(slot==budget.liveUntil.end()) {++budget.skipped;continue;}
        auto position=group.center;
        if(group.count>1 && WetAt({position.x,position.z})<=0) position=group.anchor;
        const float lifetime=QueueExplosionOceanFan(position,group.radius+group.spread*.5f,
            group.pressure,group.yaw,group.seed,true,group.coupledProjectile);
        if(lifetime>0) *slot=state.time+lifetime;
    }
    budget.pending.clear();
}
} // namespace ShipWake

inline XMFLOAT3 ExplosionOceanWaveSampleAt(float x, float z, float timeSeconds)
{
    auto sample=ShipWake::ExplosionOceanWaveSampleAtOriginalCpu(
        ShipWake::ShipExplosionDefaultSourcesOriginalCpu{},x,z,timeSeconds);
    // ShipDeck keeps its original ambient model. Add the same explicit fan
    // profile here; WorldMap's inverse ocean query owns its separate path.
    const auto& history=ShipWake::state;
    if(!ShipWake::Supported()||!history.initialized||
        history.scene!=static_cast<int>(g_game.scene)||!g_game.debugShipWakeWaveFieldEnabled||
        !history.mayContainExplosionFans||!std::isfinite(x)||!std::isfinite(z)||
        !std::isfinite(timeSeconds))return sample;
    const float offset=(g_game.debugShipWakeMapFrozen||g_game.pauseMenuOpen)?0.0f:
        timeSeconds-g_game.timeSeconds;
    for(const auto& p:history.particles) {
        if(p.source!=ShipWake::ForwardWave::ExplosionSource||!ShipWake::ForwardWave::Applies(p))continue;
        const float age=static_cast<float>(history.time-p.born)+offset;
        const auto f=ShipWake::ForwardWave::Evaluate(history,p,age,
            ShipWake::kWaveDisplacementGain,offset,false);
        if(!f.valid||f.amplitude<=0)continue;
        const float dx=x-f.center.x,dz=z-f.center.y;
        const auto profile=ShipWake::ForwardWave::Sample(dx*p.direction.x+dz*p.direction.y,
            dx*p.direction.y-dz*p.direction.x,f.along,f.across);
        sample.x+=f.amplitude*profile.height;
        sample.y+=f.amplitude*(profile.alongSlope*p.direction.x+profile.crossSlope*p.direction.y);
        sample.z+=f.amplitude*(profile.alongSlope*p.direction.y-profile.crossSlope*p.direction.x);
    }
    return sample;
}
