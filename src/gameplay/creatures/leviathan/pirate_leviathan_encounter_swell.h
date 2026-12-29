#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Included after the leviathan's water producer. A real NPC water landing
// owns one call; this producer has no timer, ship impulse or render callback.
namespace PirateColossusTest::EncounterSwell
{
inline void EmitLanding(const XMFLOAT3& origin,float yaw,float length,float strength)
{
    if(!processingNpc || !BodyActive() || !Water::ResidualImpactEnabled() ||
        !Water::Wet(origin) || !std::isfinite(yaw) || !std::isfinite(length) || length<=0 ||
        !std::isfinite(strength) || strength<=0 || !std::isfinite(ShipWake::state.time) ||
        !std::isfinite(ShipWake::state.currentOffset.x) || !std::isfinite(ShipWake::state.currentOffset.y))return;
    strength=std::clamp(strength,0.0f,1.0f);
    struct Lobe {float angle,power,wavelength,life;};
    // Unequal sectors start on an elongated body perimeter, rather than eight
    // overlapping peaks at its centre. None aims at or follows the ship.
    constexpr std::array<Lobe,8> lobes{{
        {-.03f,.90f,1.02f,34.0f}, {.78f,1.00f,.96f,33.0f},
        {1.62f,.94f,1.05f,35.0f}, {2.43f,.88f,1.00f,34.5f},
        {3.10f,.84f,.94f,32.5f}, {-2.14f,1.03f,1.03f,35.0f},
        {-1.39f,.96f,.98f,33.5f}, {-.71f,.91f,1.06f,34.0f}
    }};
    auto& history=ShipWake::state;
    bool emitted=false;
    for(std::size_t i=0;i<lobes.size();++i) {
        const auto& lobe=lobes[i];
        const float localX=std::sin(lobe.angle),localZ=std::cos(lobe.angle);
        const float perimeter=length/std::sqrt(localX*localX/(.20f*.20f)+localZ*localZ/(.42f*.42f));
        const auto direction=ShipWake::Rotate({localX,localZ},yaw);
        const XMFLOAT3 point{origin.x+direction.x*perimeter,origin.y,origin.z+direction.y*perimeter};
        if(!Water::Wet(point))continue;
        ShipWake::Particle packet;
        packet.origin={point.x-history.currentOffset.x,point.z-history.currentOffset.y};
        packet.direction=direction;packet.born=history.time;
        packet.radius=length*.16f;packet.width=length*.80f;
        // At the default 110 m length, wavelength ~220 m gives group speed
        // ~9.3 m/s. A crest arrives near the initial ~214 m ship separation
        // around 18-22 s; spreading/envelope/drag reduce it toward 1-2 m.
        // This is an authored estimate, not a measured runtime guarantee.
        packet.wavelength=length*2.0f*lobe.wavelength;
        const float peak=length*.060f*(.75f+.25f*strength)*lobe.power;
        packet.energy=peak/ShipWake::kWaveDisplacementGain;
        packet.life=lobe.life;packet.source=ShipWake::ForwardWave::SwellSource;
        packet.seed=31.0f+float(i)*11.0f;
        ShipWake::AppendParticle(history,packet);
        ++history.emitted;emitted=true;
    }
    if(emitted)++history.revision;
}
}
