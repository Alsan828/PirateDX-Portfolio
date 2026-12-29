#pragma once
#include "pirate_render_surface_water_original_cpu.h"

// Simulation owns contacts and history. Drawing the captain is not required.
namespace SwimmerWater
{
constexpr uint32_t kSource = 0x5357494du;
constexpr float kRippleLifetime = 6.0f;
constexpr double kFloatingRippleInterval = 0.85;
struct Pose
{
    XMFLOAT3 position{};
    std::array<XMFLOAT3, 2> hands{};
    float yaw = 0, depth = 0;
    bool swimming = false, handsValid = false, floating = false;
};
struct Drop
{
    XMFLOAT3 position{}, velocity{};
    float age = 0, life = 1, size = 0.02f;
};
struct State
{
    Pose previous{}, emitted{};
    std::vector<Drop> drops;
    double previousTime = 0, nextSample = 0, nextBody = 0, nextEvent = 0;
    double nextFloatingRipple = 0;
    std::array<double, 2> nextHand{};
    uint32_t seed = 0x518a23u;
    int scene = -1;
    bool initialized = false, surface = false, inWater = false;
};
inline State state;
inline void Reset() { state = {}; }
inline float Random()
{
    state.seed = state.seed * 1664525u + 1013904223u;
    return static_cast<float>(state.seed >> 8) / 16777216.0f;
}
inline XMFLOAT3 Lerp(XMFLOAT3 a, XMFLOAT3 b, float t)
{ return {a.x+(b.x-a.x)*t, a.y+(b.y-a.y)*t, a.z+(b.z-a.z)*t}; }

inline bool Wet(XMFLOAT3 p)
{
    if (ShipWake::WetAt({p.x, p.z}) <= 0.0f) return false;
    p.y = PlayerWaterSurfaceY(p);
    const auto local = ShipVisualWorldToLocal(p, g_game.shipPosition, g_game.shipYaw);
    const auto& rows = ShipHullSections(g_ownShipHullKind);
    if (local.z > rows[0].forward*kFixedShipAssetScale &&
        local.z < rows[std::size(rows)-1].forward*kFixedShipAssetScale)
    {
        const auto section = FixedShipSectionAtZ(local.z);
        if (local.y > section.bottom && local.y < section.top &&
            std::abs(local.x) < FixedShipHullHalfWidthAtHeight(local.z, local.y)) return false;
    }
    return true;
}

inline Pose ReadPose()
{
    Pose p;
    p.position = g_game.captainPosition;
    p.yaw = g_game.captainYaw;
    p.depth = PlayerWaterSurfaceY(p.position) + kSwimSurfaceOffset - p.position.y;
    p.swimming = IsWorldSwimming() && !g_game.playerClimbingShipLadder && g_game.playerHealth > 0;
    p.floating = p.swimming && IsWorldSurfaceFloating();
    // Both hands belong to the upper-body weapon/action pose while floating.
    // Do not synthesize strokes from the lower-body treading animation.
    if (!p.swimming || !IsWorldSwimmingInWater() ||
        IsPlayerHoldingMeleeWeapon() || IsPlayerHoldingRangedWeapon() || IsPlayerHoldingGrapple() ||
        g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting ||
        g_game.playerItemUseActive || g_game.playerMeleeActive || g_game.playerRangedAnim > 0 ||
        g_game.playerDodgeActive || g_game.playerJumpAnimationActive || g_game.playerLandAnimationTimer > 0 ||
        g_game.playerHitReactionTimer > 0) return p;
    const bool forward = g_game.playerSwimAnimationBlend > 0.15f;
    const char* clip = forward ? "swim_forward" : "swim_idle";
    const float phase = forward ? g_game.playerMoveAnim/(2*kPi) : g_game.timeSeconds*kCubeRigSwimPlaybackRate;
    XMFLOAT3 root = CaptainVisualBasePosition();
    root.y -= CharacterVisualRootLift(kCaptainVisualScale) + 0.03f*kCaptainVisualScale;
    root.y -= kCaptainVisualScale*(0.42f-0.22f*SmoothStep01(Clamp01(g_game.playerSwimAnimationBlend)));
    const auto world = XMMatrixScaling(kCaptainVisualScale*0.66f, kCaptainVisualScale*0.66f, kCaptainVisualScale*0.66f) *
        XMMatrixRotationY(p.yaw) * XMMatrixTranslation(root.x,root.y,root.z);
    // Match the profile and native clip selection used to draw the captain.
    for (size_t i = 0; i < g_humanModelProfileMeshes.size(); ++i)
    {
        if (g_captainCubeRigMeshes[0].vertexBuffer.Get() != g_humanModelProfileMeshes[i][0].vertexBuffer.Get() ||
            !LoadHumanoidRigProfile(i)) continue;
        const auto& profile = g_humanoidRigProfiles[i];
        std::vector<HumanoidLocalPose> locals;
        std::vector<XMMATRIX> globals, skin;
        if (profile.leftWrist < 0 || profile.rightWrist < 0 ||
            !EvaluateHumanoidPose(profile,clip,phase,nullptr,0,0,locals,globals,skin)) break;
        XMStoreFloat3(&p.hands[0], XMVector3TransformCoord(globals[profile.leftWrist].r[3],world));
        XMStoreFloat3(&p.hands[1], XMVector3TransformCoord(globals[profile.rightWrist].r[3],world));
        p.handsValid = true;
        break;
    }
    return p;
}

inline void Add(ShipWake::Particle p, double born)
{
    const float age = static_cast<float>(ShipWake::state.time-born);
    p.origin.x -= ShipWake::state.currentOffset.x-ShipWake::state.current.x*age;
    p.origin.y -= ShipWake::state.currentOffset.y-ShipWake::state.current.y*age;
    p.born = born; p.source = kSource; p.seed = 200+Random()*97;
    // Keep the boat's random stream and emission order independent.
    ShipWake::AppendParticle(ShipWake::state, p);
    ++ShipWake::state.emitted;
}

inline void Ripple(XMFLOAT3 position, XMFLOAT2 direction, float amplitude, float width, double born,
    float lifetime = kRippleLifetime)
{
    if (amplitude <= 0 || !Wet(position)) return;
    ShipWake::Particle p;
    p.origin = {position.x,position.z}; p.direction = ShipWake::Unit(direction);
    p.radius = width; p.width = width*0.8f; p.wavelength = width*1.3f;
    p.energy = amplitude; p.life = lifetime; p.phase = 0;
    Add(p,born);
}
inline void FloatingRipple(XMFLOAT3 position, float coupling, double born)
{
    if (!Wet(position)) return;
    ShipWake::Particle p;
    p.origin = {position.x,position.z};
    p.radius = 0.24f; p.width = 0.17f; p.radialSpeed = 0.42f;
    p.energy = 0.016f*coupling; p.life = kRippleLifetime;
    // One continuous crest/trough, without a foam ring or directional gaps.
    Add(p,born);
}
inline void Foam(XMFLOAT3 position, XMFLOAT2 velocity, float strength, double born)
{
    if (strength <= 0 || !Wet(position)) return;
    ShipWake::Particle p;
    p.origin = {position.x,position.z}; p.direction = ShipWake::Unit(velocity);
    p.radius = 0.13f; p.width = 0.075f; p.energy = strength;
    p.aeration = 0.5f; p.shear = 0.85f; p.life = 1.6f;
    p.drift = {velocity.x*0.12f,velocity.y*0.12f};
    Add(p,born);
}
inline void Splash(XMFLOAT3 position, XMFLOAT2 velocity, float strength)
{
    if (!Wet(position)) return;
    position.y = PlayerWaterSurfaceY(position)+0.015f;
    const int count = 3+static_cast<int>(strength*9);
    for (int i=0;i<count;++i)
    {
        const float angle=Random()*2*kPi, speed=0.18f+Random()*strength*0.65f;
        Drop p;
        p.position=position;
        p.velocity={velocity.x*0.18f+std::sin(angle)*speed,0.4f+Random()*(0.6f+strength),
            velocity.y*0.18f+std::cos(angle)*speed};
        p.size=0.008f+Random()*0.018f; p.life=0.6f+Random()*0.5f;
        state.drops.push_back(p);
    }
}
inline void Crossing(XMFLOAT3 p, XMFLOAT2 velocity, float strength, double born)
{
    for (int i=0;i<8;++i)
    {
        const float a=i*kPi*0.25f+Random()*0.14f;
        const XMFLOAT2 d{std::sin(a),std::cos(a)};
        const XMFLOAT3 at{p.x+d.x*0.09f,p.y,p.z+d.y*0.09f};
        Ripple(at,d,0.008f+strength*0.014f,0.32f,born);
        if (i%2==0) Foam(at,velocity,0.02f+strength*0.025f,born);
    }
    Splash(p,velocity,strength);
}

inline void Advance(float dt)
{
    const auto& wake=ShipWake::state;
    if (!g_game.debugSwimmerWaterEnabled)
    {
        auto& particles=ShipWake::state.particles;
        particles.erase(std::remove_if(particles.begin(),particles.end(),[](const ShipWake::Particle& p)
            {return p.source==kSource;}),particles.end());
        Reset();
        return;
    }
    if (g_game.scene!=SceneKind::WorldMap || !wake.initialized || !g_game.debugShipWakeWaveFieldEnabled)
    { if (state.initialized) Reset(); return; }
    if (dt<=0 || g_game.pauseMenuOpen || g_game.debugShipWakeMapFrozen) return;
    const Pose now=ReadPose();
    const float dx=now.position.x-state.previous.position.x, dy=now.position.y-state.previous.position.y;
    const float dz=now.position.z-state.previous.position.z;
    const float distance=std::sqrt(dx*dx+dy*dy+dz*dz);
    if (!state.initialized || state.scene!=static_cast<int>(g_game.scene) ||
        wake.time<state.previousTime || distance>std::max(4.0f,dt*35.0f))
    {
        Reset(); state.initialized=true; state.scene=static_cast<int>(g_game.scene);
        state.previous=state.emitted=now; state.previousTime=state.nextSample=wake.time;
        state.surface=now.swimming && now.depth<0.28f && now.depth> -0.08f;
        state.inWater=now.swimming && now.depth> -0.08f;
        return;
    }
    const double start=state.previousTime;
    // Ballistic droplets deposit one weak secondary ripple on actual re-entry.
    for (auto& p:state.drops)
    {
        float remaining=dt;
        while (remaining>0 && p.age<p.life)
        {
            const float step=std::min(remaining,1.0f/60.0f); remaining-=step;
            p.age+=step;
            const float wind=Clamp01(g_game.windStrength*0.76f+g_game.windGust*0.46f);
            p.velocity.x+=(g_game.windDirection.x*wind*0.8f-p.velocity.x*0.35f)*step;
            p.velocity.z+=(g_game.windDirection.y*wind*0.8f-p.velocity.z*0.35f)*step;
            p.velocity.y-=9.81f*step;
            p.position.x+=p.velocity.x*step; p.position.y+=p.velocity.y*step; p.position.z+=p.velocity.z*step;
            if (p.velocity.y<0 && p.position.y<=PlayerWaterSurfaceY(p.position))
            { Ripple(p.position,ShipWake::Unit({p.velocity.x,p.velocity.z}),0.0015f,0.12f,wake.time-remaining,2.6f); p.age=p.life; }
        }
    }
    state.drops.erase(std::remove_if(state.drops.begin(),state.drops.end(),[](const Drop& p){return p.age>=p.life;}),state.drops.end());
    while (state.nextSample+ShipWake::kSourceStep<=wake.time+1e-8)
    {
        state.nextSample+=ShipWake::kSourceStep;
        const double born=state.nextSample;
        const float t=Clamp01(static_cast<float>((born-start)/std::max(1e-8,wake.time-start)));
        Pose p=now;
        p.position=Lerp(state.previous.position,now.position,t);
        p.depth=state.previous.depth+(now.depth-state.previous.depth)*t;
        p.yaw=state.previous.yaw+WrapAngle(now.yaw-state.previous.yaw)*t;
        for (int i=0;i<2;++i) p.hands[i]=Lerp(state.previous.hands[i],now.hands[i],t);
        const XMFLOAT2 v{(p.position.x-state.emitted.position.x)/ShipWake::kSourceStep-wake.current.x,
            (p.position.z-state.emitted.position.z)/ShipWake::kSourceStep-wake.current.y};
        const float speed=std::min(4.0f,ShipWake::Length(v));
        const bool inWater=p.swimming && p.depth>(state.inWater ? -0.14f : -0.04f);
        const bool surface=inWater && p.depth<(state.surface ? 0.38f : 0.18f);
        if ((inWater!=state.inWater || (inWater && surface!=state.surface)) && born>=state.nextEvent)
        {
            const float vertical=std::abs(p.position.y-state.emitted.position.y)/ShipWake::kSourceStep;
            Crossing(p.position,v,std::clamp(0.20f+vertical*0.12f,0.2f,1.0f),born);
            state.nextEvent=born+0.35;
        }
        state.inWater=inWater; state.surface=surface;
        const float coupling=inWater ? std::exp(-std::max(0.0f,p.depth)*8.0f) : 0.0f;
        if (p.floating && surface && born>=state.nextFloatingRipple)
        {
            // Treading persists with held weapons and at zero movement speed.
            FloatingRipple(p.position,std::max(0.55f,coupling),born);
            state.nextFloatingRipple=born+kFloatingRippleInterval;
        }
        if (coupling>0.001f && born>=state.nextBody)
        {
            const auto forward=ShipWake::Rotate({0,1},p.yaw);
            const auto direction=speed>0.12f ? ShipWake::Unit(v) : forward;
            for (float side:{-1.0f,1.0f})
            {
                const XMFLOAT2 outward{direction.y*side,-direction.x*side};
                XMFLOAT3 at{p.position.x+outward.x*0.16f,p.position.y,p.position.z+outward.y*0.16f};
                Ripple(at,{outward.x-direction.x*0.35f,outward.y-direction.y*0.35f},
                    (0.005f+speed*0.0105f)*coupling,0.38f+speed*0.09f,born);
            }
            state.nextBody=born+(speed>0.2f ? 0.20 : 0.48);
        }
        if (inWater && p.handsValid && state.previous.handsValid && state.emitted.handsValid)
        for (int i=0;i<2;++i)
        {
            const auto h=p.hands[i];
            const auto before=state.emitted.hands[i];
            const float depth=PlayerWaterSurfaceY(h)-h.y;
            const XMFLOAT2 handV{(h.x-before.x)/ShipWake::kSourceStep-wake.current.x,(h.z-before.z)/ShipWake::kSourceStep-wake.current.y};
            const float handSpeed=std::min(3.0f,ShipWake::Length(handV));
            if (depth> -0.06f && depth<0.24f && handSpeed>0.12f && born>=state.nextHand[i])
            {
                const float strength=handSpeed*std::exp(-std::max(0.0f,depth)*10.0f);
                Ripple(h,handV,0.0075f*strength,0.24f,born);
                Foam(h,handV,0.025f*strength,born);
                if (depth<0.035f && before.y<h.y) Splash(h,handV,strength*0.15f);
                state.nextHand[i]=born+0.16;
            }
        }
        state.emitted=p;
    }
    state.previous=now; state.previousTime=wake.time;
}

template<class Append,class Visit>
inline void EmitOriginalObjectsCpu(Append&& append,Visit&& visit)
{
    if (g_game.scene!=SceneKind::WorldMap) return;
    size_t sourceOrdinal=0;
    for (const auto& p:state.drops)
    {
        const auto ordinal=sourceOrdinal++;
        visit(PirateRender::SurfaceWaterGroupCpu::SwimmerDrop,ordinal);
        Object object;
        object.mesh=g_shipImpactStreamMesh; object.position=p.position;
        object.rotation={std::atan2(std::hypot(p.velocity.x,p.velocity.z),p.velocity.y),std::atan2(p.velocity.x,p.velocity.z),0};
        object.scale={p.size,p.size*(1.5f+std::abs(p.velocity.y)*0.25f),p.size};
        object.softWaterParticle=true; object.softParticleAge=Clamp01(p.age/p.life);
        object.softParticleKind=static_cast<float>(ShipSprayKind::Droplet);
        object.softParticleStrength=0.7f; object.softParticleLayer=1;
        object.softParticleLodFade=1-SmoothStep01((p.age/p.life-0.65f)/0.35f);
        append(object,PirateRender::SurfaceWaterMeshCpu::ImpactStream,
            PirateRender::SurfaceWaterGroupCpu::SwimmerDrop,ordinal,0);
    }
}

inline void AddObjects()
{
    EmitOriginalObjectsCpu(
        [](const Object& object,auto,auto,size_t,size_t){g_dynamicObjects.push_back(object);},
        [](auto,size_t){});
}
}
