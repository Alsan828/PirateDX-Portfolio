#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "rendering/effects/pirate_explosion_air_splash.h"

// Pure, bounded recipes for one already aggregated real water landing.
// Positions are offsets from that wet contact, velocities are relative to
// the ambient current. The caller owns wetness, history, clocks and budgets.
namespace PlaningReturnWater
{
using Point2=DirectX::XMFLOAT2;
using Point=DirectX::XMFLOAT3;
inline constexpr unsigned kWaveCount=3,kFoamCount=2,kSplashCount=4;

struct Wave
{
    Point2 offset{},direction{0,1};
    // Amplitude is in world metres; divide by the wake displacement gain
    // when storing Particle::energy. The existing forward-wave envelope is
    // the sole owner of rise, travelling expansion and complete collapse.
    float radius=0,width=0,amplitude=0,wavelength=0,life=0,seed=0;
};
struct Foam
{
    Point2 offset{},direction{0,1};
    float radius=0,width=0,energy=0,life=0,aeration=0,shear=0,seed=0;
};
struct Description
{
    bool valid=false;
    unsigned waveCount=0,foamCount=0,splashCount=0;
    float footprint=0;
    std::array<Wave,kWaveCount> waves{};
    std::array<Foam,kFoamCount> foam{};
    std::array<ExplosionAirSplash::Emission,kSplashCount> splashes{};
};

inline Description Make(float width,float intensity,float yaw,std::uint32_t seed) noexcept
{
    Description result;
    if(!std::isfinite(width)||width<=0||!std::isfinite(intensity)||intensity<=0||
        !std::isfinite(yaw))return result;
    const float power=std::clamp(intensity,0.0f,1.0f);
    const float presence=std::sqrt(power);
    const float footprint=std::clamp(width,.25f,6.0f);
    const float extent=std::sqrt(footprint);
    const Point2 heading{std::sin(yaw),std::cos(yaw)},side{heading.y,-heading.x};
    const auto random=[&](unsigned slot,std::uint32_t channel) {
        return ExplosionAirSplash::Random(seed,static_cast<int>(slot),channel);
    };
    const auto direction=[](float angle) {return Point2{std::sin(angle),std::cos(angle)};};
    const auto offset=[&](float across,float along) {
        return Point2{side.x*across+heading.x*along,side.y*across+heading.y*along};
    };
    result.valid=true;result.footprint=footprint;
    result.waveCount=kWaveCount;result.foamCount=kFoamCount;
    result.splashCount=power>=.45f && footprint>=.75f?kSplashCount:3u;

    // Unequal shallow crests spread through three broken directions. Their
    // origins, cross-sections and lifetimes vary separately, so overlapping
    // landings do not resolve into a bright synchronized circular ring.
    constexpr float angles[kWaveCount]={-.84f,.58f,2.83f};
    constexpr float widths[kWaveCount]={1.0f,.76f,.87f};
    constexpr float strengths[kWaveCount]={1.0f,.73f,.58f};
    for(unsigned index=0;index<kWaveCount;++index) {
        auto& wave=result.waves[index];
        const float angle=yaw+angles[index]+(random(index,241)-.5f)*.34f;
        wave.direction=direction(angle);
        const float across=(random(index,242)-.5f)*footprint*.32f;
        const float along=(random(index,243)-.5f)*footprint*.20f;
        wave.offset=offset(across,along);
        wave.radius=(.28f+footprint*.19f)*(.82f+random(index,244)*.32f);
        wave.width=(.26f+footprint*.23f)*widths[index];
        wave.amplitude=(.026f+.070f*power)*(.72f+extent*.14f)*strengths[index]*presence;
        wave.wavelength=(1.25f+footprint*.55f)*(.84f+random(index,245)*.32f);
        wave.life=.92f+random(index,246)*.38f+power*.18f;
        wave.seed=random(index,247)*97.0f;
    }

    // Two overlapping, offset patches connect the fresh contact white to
    // the existing broken-filament/residual foam morphology. Stored foam
    // remains current-advected material, never a hull-attached overlay.
    for(unsigned index=0;index<kFoamCount;++index) {
        auto& foam=result.foam[index];
        const float sign=index==0?-1.0f:1.0f;
        foam.offset=offset(sign*footprint*(.10f+random(index,251)*.06f),
            footprint*(random(index,252)-.5f)*.16f);
        foam.direction=direction(yaw+sign*(.20f+random(index,253)*.24f));
        foam.radius=(.32f+footprint*.34f)*(index==0?1.0f:.83f);
        foam.width=(.30f+footprint*.27f)*(index==0?.85f:1.0f);
        foam.energy=(.035f+.105f*power)*(index==0?1.0f:.72f)*presence;
        foam.life=3.8f+power*1.8f+random(index,254)*.55f;
        foam.aeration=.82f+random(index,255)*.12f;
        foam.shear=.78f+random(index,256)*.16f;
        foam.seed=random(index,257)*97.0f;
    }

    // These small contact splashes are terminal. Preserve their Silent
    // landing profile when copying into the shared pool: a visual rebound
    // never recursively makes another rebound/foam/wave family.
    constexpr float splashAngles[kSplashCount]={-.97f,.31f,1.76f,3.91f};
    for(unsigned index=0;index<result.splashCount;++index) {
        auto& splash=result.splashes[index];
        const float angle=yaw+splashAngles[index]+(random(index,261)-.5f)*.42f;
        const auto outward=direction(angle);
        const float spread=footprint*(.06f+random(index,262)*.13f);
        splash.position={outward.x*spread,.035f,outward.y*spread};
        const float lateral=(.55f+random(index,263)*.75f)*(.70f+power*.50f);
        splash.velocity={outward.x*lateral,
            (.95f+random(index,264)*1.15f)*(.75f+power*.45f),outward.y*lateral};
        splash.size=std::clamp((.030f+extent*.026f)*(.75f+power*.40f)*
            (.78f+random(index,265)*.38f),.025f,.13f);
        splash.gravity=ExplosionAirSplash::kGravity;
        splash.drag=.42f+random(index,266)*.35f;
        splash.buoyancy=0;
        splash.lifetime=ExplosionAirSplash::FlightLifetime(.70f,splash.position.y,
            splash.velocity.y,splash.gravity,splash.drag);
        splash.rotation=random(index,267)*ExplosionAirSplash::kPi*2.0f;
        splash.angularVelocity=(random(index,268)-.5f)*.70f;
        splash.seed=random(index,269)*997.0f;
        auto& motion=splash.motion;
        motion.kind=index==1?ExplosionAirSplash::Class::Bead:ExplosionAirSplash::Class::Spray;
        motion.splitConsumed=true;
        motion.landingProfile=ExplosionWaterLanding::Profile::Silent;
        motion.stretch=index==1?1.25f:1.8f+random(index,270)*.50f;
        motion.opacity=(.54f+random(index,271)*.22f)*presence;
        motion.opacityGain=presence;
        motion.aeration=.84f+random(index,272)*.13f;
        motion.windResponse=.34f+random(index,273)*.18f;
        splash.shape={1.0f,motion.stretch,1.0f};
    }
    return result;
}
} // namespace PlaningReturnWater
