#pragma once

inline void EmitWaterBodyBreakup(ExplosionEffect& explosion, float previousAge)
{
    const auto input = ExplosionWaterMotion::FromExplosion(explosion);
    for (int lane = 0; lane < ExplosionWaterMotion::kLaneCount; ++lane)
    {
        const uint16_t bit = static_cast<uint16_t>(1u << lane);
        const auto breakup = ExplosionWaterMotion::Breakup(input, lane);
        if ((explosion.waterBreakupMask & bit) != 0 || explosion.age < breakup.age) continue;
        // Consume the event once even under saturation: no delayed retries or
        // frame-rate-dependent extra births when capacity later becomes free.
        explosion.waterBreakupMask |= bit;
        const XMFLOAT3 origin = Add3D(explosion.position, breakup.offset);
        const bool primary = !explosion.secondaryWaterBurst && ReserveNavalPrimaryParticles(origin, 1) > 0;
        if (!NavalSecondaryParticleRoom()) continue;
        const auto trajectory = ExplosionWaterMotion::DescribeLane(input, lane);
        const int count = 1;
        for (int bead = 0; bead < count && NavalSecondaryParticleRoom(); ++bead)
        {
            const float delay = bead * 0.045f;
            const auto sample = ExplosionWaterMotion::Tip(trajectory, breakup.age + delay);
            ExplosionParticle drop;
            drop.kind = ExplosionParticleKind::WaterDrop;
            drop.surface = ExplosionSurfaceKind::Water;
            drop.style = explosion.style;
            drop.primaryVisual = bead == 0 && primary;
            drop.position = Add3D(explosion.position, sample.offset);
            drop.previousPosition = drop.position;
            drop.velocity = sample.velocity;
            if (bead > 0)
            {
                const float side = (bead == 1 ? -1.0f : 1.0f) * breakup.width * 2.0f;
                drop.velocity.x += std::cos(trajectory.yaw) * side;
                drop.velocity.z -= std::sin(trajectory.yaw) * side;
                drop.velocity.y -= bead * 0.22f;
            }
            drop.age = previousAge - (breakup.age + delay);
            drop.needsFirstFrame = false; // This update advances only its live fraction.
            drop.gravity = ExplosionWaterMotion::kGravity;
            drop.drag = 0.0f;
            drop.size = breakup.width / 0.84f * (bead == 0 ? 1.0f : bead == 1 ? 0.56f : 0.40f);
            drop.shape.y = bead == 0 ? 2.0f : 1.0f;
            if (bead == 0)
            {
                drop.waterReleaseDirection = breakup.direction;
                drop.waterReleaseLength = breakup.length;
                const float childLimit=explosion.secondaryWaterBurst?
                    std::clamp(drop.size*.70f,.28f,1.0f):input.contact.kind==WaterImpactKind::BodyEntry?
                    std::clamp(drop.size*.70f,.28f,.75f):.10f;
                drop.airSplash = ExplosionAirSplash::MakeDetachedMotion(input.seed, lane, breakup.length, drop.size,childLimit);
            }
            drop.lifetime = 3.5f + std::sqrt(input.radius) * 0.5f;
            const float releaseWater = ShipPhysicsWaveHeightAt(drop.position.x, drop.position.z, g_game.timeSeconds);
            drop.lifetime = ExplosionAirSplash::FlightLifetime(drop.lifetime,
                std::isfinite(releaseWater) ? drop.position.y - releaseWater : 0.0f,
                drop.velocity.y, drop.gravity, drop.drag, drop.buoyancy);
            // The released main segment retains its material variant at the
            // handoff; optional beads may vary independently.
            drop.seed = bead == 0 ? static_cast<float>(lane % 8) :
                ExplosionWaterMotion::Random(input.seed, lane, 71u + bead) * 97.0f;
            drop.waterAeration = bead == 0 ? 1.52f + (trajectory.column ? 0.04f : 0.0f) : 1.28f;
            drop.rotation = trajectory.yaw;
            drop.impactSound = !explosion.secondaryWaterBurst && bead == 0 && trajectory.column;
            g_game.explosionParticles.push_back(drop);
            if (bead == 0) explosion.waterDetachedMask |= bit;
        }
    }
}

inline void EmitExplosionWaterLandingBatch(const ExplosionWaterLanding::Bucket& bucket,
    std::vector<ExplosionParticle>& children)
{
    auto batch = ExplosionWaterLanding::Resolve(bucket);
    XMFLOAT3 contact{batch.x, 0.0f, batch.z};
    const auto wetContact = [](XMFLOAT3& position)
    {
        const float water = ShipPhysicsWaveHeightAt(position.x, position.z, g_game.timeSeconds);
        if (!std::isfinite(water)) return false;
        position.y = water + 0.025f;
        return ExplosionBubbleSolidHeightAt(position, 0.025f) < water;
    };
    if (!wetContact(contact))
    {
        // The weighted centre can fall on a shore between valid wet contacts.
        // Retain the real wet anchor, never relocate the batch onto dry land.
        batch = ExplosionWaterLanding::Resolve(bucket, true);
        contact = {batch.x, 0.0f, batch.z};
        if (!wetContact(contact)) return;
    }
    if(batch.profile==ExplosionWaterLanding::Profile::PlaningReturn) {
        // Stable positional/time variation without consuming any body RNG.
        const double pattern=std::fmod(std::abs(bucket.cellX)*73856093.0+
            std::abs(bucket.cellZ)*19349663.0+std::fmod(bucket.timeSlot,1048576.0)*83492791.0,
            4294967295.0);
        EmitColossusPlaningWaterReturn(contact,batch.width,batch.intensity,batch.yaw,
            static_cast<std::uint32_t>(pattern),&children);
        return;
    }
    AddWaterWake(WaterWakeKind::DropletLanding, contact, batch.yaw,
        1.5f, batch.intensity, batch.width, batch.width, ShipWake::kIndependentImpactSource);
    QueueLocalWaterReturn(contact,batch.width,batch.intensity);
}

#include "pirate_explosion_air_splash_update.h"

inline void AdvanceExplosionWaterBubble(ExplosionParticle& particle, float oldAge,
    bool collectWaterLandings,std::vector<ExplosionParticle>& children)
{
    const float startAge = std::max(oldAge, 0.0f);
    const float activeDt = particle.age - startAge;
    if (activeDt <= 0.0f) return;
    const int steps = std::max(1, static_cast<int>(std::ceil(activeDt * 30.0f)));
    const float stepDt = activeDt / steps;
    const XMFLOAT2 current = g_game.scene == SceneKind::WorldMap
        ? OceanCurrentAt(GameClockSeconds()) : XMFLOAT2{};
    for (int step = 0; step < steps; ++step)
    {
        const XMFLOAT3 before = particle.position;
        const float stepStart = startAge + step * stepDt;
        const float timeStart = g_game.timeSeconds - activeDt + step * stepDt;
        const float waterBefore = ShipPhysicsWaveHeightAt(before.x, before.z, timeStart);
        const auto appearanceBefore = ExplosionWaterBubbles::Evaluate(particle.waterBubble,
            stepStart, particle.lifetime, particle.size, waterBefore - before.y);
        ExplosionWaterBubbles::Advance(particle.waterBubble, stepStart, stepStart + stepDt,
            {current.x, 0.0f, current.y}, particle.position, particle.velocity);
        const float water = ShipPhysicsWaveHeightAt(particle.position.x, particle.position.z, timeStart + stepDt);
        if (!std::isfinite(water) || !std::isfinite(waterBefore))
        {
            particle.age = particle.lifetime;
            return;
        }
        const auto appearance = ExplosionWaterBubbles::Evaluate(particle.waterBubble,
            stepStart + stepDt, particle.lifetime, particle.size, water - particle.position.y);
        if (ExplosionBubbleSolidHeightAt(particle.position, appearance.radius) >= particle.position.y - appearance.radius)
        {
            particle.age = particle.lifetime; // Shore/solid contact produces no water pop.
            return;
        }
        const auto contact = ExplosionWaterBubbles::Contact(before, particle.position,
            waterBefore, water, appearanceBefore.radius, appearance.radius);
        if (!contact.reached) continue;
        XMFLOAT3 wet = contact.position;
        const float contactTime = timeStart + stepDt * contact.fraction;
        const float contactWater = ShipPhysicsWaveHeightAt(wet.x, wet.z, contactTime);
        if (collectWaterLandings && std::isfinite(contactWater) &&
            ExplosionBubbleSolidHeightAt(wet, appearance.radius) < contactWater)
        {
            const auto burst = ExplosionWaterBubbles::SurfaceBurst(appearance.radius);
            auto& landings = g_game.explosionWaterLandings;
            ExplosionWaterLanding::Add(landings, wet.x, wet.z, particle.rotation,
                burst.intensity, burst.foamWidth,
                landings.simulationTime - activeDt + (step + contact.fraction) * stepDt,
                [&](const auto& bucket){EmitExplosionWaterLandingBatch(bucket,children);});
        }
        particle.position = wet;
        particle.age = particle.lifetime;
        particle.settled = true;
        return;
    }
}

// Shared explosion/particle advancement, split from projectile gameplay so
// residual cannon-style impacts can finish in either creature form.
inline void UpdateMaterialExplosionEffects(float dt)
{
    CreaturePerformanceTimer effectsObserver(CreatureCpuStage::NavalExplosionEffects);
    NavalSalvoProbe::Scope observe(NavalSalvoProbe::Stage::Update);
    const bool budgetCannonRipples=ShipWake::cannonRippleBudgetEnabled && IsShipBattleActive() &&
        g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap &&
        ShipWake::state.initialized && ShipWake::state.scene==static_cast<int>(g_game.scene) &&
        g_game.debugShipWakeWaveFieldEnabled && !g_game.debugShipWakeMapFrozen;
    if(!budgetCannonRipples) ShipWake::state.cannonRipples.pending.clear();
    else if(dt>0 && !g_game.pauseMenuOpen && !ShipWake::state.cannonRipples.pending.empty())
        ShipWake::FlushCannonRipples(ResolveGameplayRenderEyePosition());
    auto& waterLandings = g_game.explosionWaterLandings;
    if (g_game.flow != GameFlow::Playing) waterLandings = {};
    const bool collectWaterLandings = g_game.flow == GameFlow::Playing &&
        ExplosionWaterLanding::BeginStep(waterLandings, static_cast<int>(g_game.scene),
            g_game.worldSeed, g_game.timeSeconds, g_game.pauseMenuOpen ? 0.0f : dt);
    std::vector<BeamWaterBurstRequest> beamWaterBursts;
    PirateColossusTest::BeamImpact::CollectWaterBursts(dt,beamWaterBursts);
    for (ExplosionEffect& explosion : g_game.explosions)
    {
        // Preserve an age-zero frame even when the spawn happens before this
        // update and the current frame is longer than the flash lifetime.
        if (explosion.needsFirstFrame)
        {
            explosion.needsFirstFrame = false;
            continue;
        }
        const float previousAge = explosion.age;
        explosion.age += dt;
        if (explosion.surface == ExplosionSurfaceKind::Water)
            EmitWaterBodyBreakup(explosion, previousAge);
        const ExplosionTiming timing = ExplosionTimingFor(explosion.style);
        if (!explosion.soundPlayed && explosion.age >= explosion.soundDelay)
        {
            explosion.soundPlayed = true;
            PlayExplosionSfx(explosion.style, explosion.surface, explosion.position, explosion.intensity);
        }
        if (explosion.surface == ExplosionSurfaceKind::Water &&
            (!explosion.waterImpulseApplied || !explosion.waterCollapseApplied))
        {
            if (!explosion.waterImpulseApplied && explosion.age >= timing.shockDelay)
            {
                explosion.waterImpulseApplied = true;
                const bool cannon=explosion.waterContact.kind==WaterImpactKind::CannonEntry;
                const bool coupledProjectile=cannon && explosion.localContactPlume &&
                    OceanInteractionV2Controls::enabled && OceanInteractionV2Controls::contactFoamSpray &&
                    g_game.debugShipSprayEnabled;
                if(budgetCannonRipples && cannon)
                    ShipWake::QueueCannonRipple(explosion.position,explosion.radius,explosion.pressure,
                        explosion.yaw,explosion.seed,coupledProjectile);
                else
                    QueueExplosionOceanFan(explosion.position,explosion.radius,explosion.pressure,
                        explosion.yaw,explosion.seed,cannon,coupledProjectile);
            }
            if (!explosion.waterCollapseApplied && explosion.age >=
                ExplosionWaterMotion::CollapseAge(ExplosionWaterMotion::FromExplosion(explosion)))
            {
                explosion.waterCollapseApplied = true;
                // The fan already owns the water impulse. Real falling water
                // still contributes through the accepted landing aggregator.
                XMFLOAT3 contact=explosion.position;
                contact.y=ShipPhysicsWaveHeightAt(contact.x,contact.z,g_game.timeSeconds);
                PlayExplosionDebrisImpact(ExplosionSurfaceKind::Water, contact, 0.85f);
            }
        }
        if (!explosion.cameraImpulseApplied && explosion.age >= timing.shockDelay)
        {
            explosion.cameraImpulseApplied = true;
            const float distance = Length3D(Sub3D(explosion.position, g_game.camera.position));
            const float reach = std::max(12.0f, explosion.radius * 12.0f);
            const float falloff = Clamp01(1.0f - distance / reach);
            const float amplitude = 0.17f * explosion.pressure * falloff * falloff;
            if (amplitude > 0.002f)
                TriggerCameraImpulse(CameraImpulseKind::Explosion, amplitude,
                    explosion.style == ExplosionStyle::Electrical ? 92.0f : 68.0f,
                    0.11f + explosion.pressure * 0.055f, ExplosionCameraLateralBias(explosion.position));
        }
    }
    g_game.explosions.erase(
        std::remove_if(
            g_game.explosions.begin(),
            g_game.explosions.end(),
            [](const ExplosionEffect& explosion)
            {
                return explosion.age >= explosion.duration;
}),
        g_game.explosions.end());

    // Do not append effects while any reference into that vector is live.
    // Damage may itself emit a sinking explosion, so it too runs only after
    // both source traversals. Its transaction precedes optional visual FX.
    for(const auto& burst:beamWaterBursts) {
        if(burst.worldSeed!=g_game.worldSeed)continue;
        PirateColossusTest::BeamImpact::ApplyWaterDamage(burst.position,burst.radius);
        if(burst.visual)SpawnBeamWaterAfterburst(burst);
    }

    TrimExplosionParticlePool();
    int debrisSoundsThisFrame = 0;
    std::vector<ExplosionParticle> airChildren;
    for (ExplosionParticle& particle : g_game.explosionParticles)
    {
        if (particle.needsFirstFrame)
        {
            particle.needsFirstFrame = false;
            continue;
        }
        if (particle.airSplash.firstStepSeconds >= 0.0f && dt > 0.0f && std::isfinite(dt))
        {
            // The emitting sheet already advanced to the end of its own
            // step. Integrate only the time after its real curl tear, even
            // when the shared world step has a different dt clamp.
            const float live = std::clamp(particle.airSplash.firstStepSeconds, 0.0f, dt);
            particle.airSplash.firstStepSeconds = -1.0f;
            particle.age = live - dt;
        }
        const float oldAge = particle.age;
        particle.age += dt;
        if (particle.airSplash.kind != ExplosionAirSplash::Class::None)
        {
            if (oldAge < particle.lifetime && particle.age > 0.0f && !particle.settled)
            {
                particle.previousPosition = particle.position;
                // Advance the real final live fraction even if this frame
                // crosses lifetime; the helper owns its exact end boundary.
                NavalSalvoProbe::Scope observeAir(NavalSalvoProbe::Stage::Air);
                if(NavalSalvoProbe::enabled)++NavalSalvoProbe::current.air;
                AdvanceExplosionAirSplash(particle, oldAge, collectWaterLandings, debrisSoundsThisFrame, airChildren);
            }
            continue;
        }
        if (particle.age <= 0.0f || particle.age >= particle.lifetime) continue;
        particle.previousPosition = particle.position;
        if (particle.settled) continue;
        if (particle.kind == ExplosionParticleKind::WaterBubble)
        {
            NavalSalvoProbe::Scope observeBubble(NavalSalvoProbe::Stage::Bubble);
            if(NavalSalvoProbe::enabled)++NavalSalvoProbe::current.bubbles;
            AdvanceExplosionWaterBubble(particle, oldAge, collectWaterLandings,airChildren);
            continue;
        }
        if (particle.cannonSmoke.phase != PirateCannonSmoke::Phase::None)
        {
            const float wind = Clamp01(g_game.windStrength);
            PirateCannonSmoke::Advance(particle.cannonSmoke, oldAge, particle.age,
                {g_game.windDirection.x * wind, 0.0f, g_game.windDirection.y * wind},
                particle.position, particle.velocity);
            continue;
        }
        // Integrate only the live fraction when a delayed emission begins.
        const float activeDt = particle.age - std::max(oldAge, 0.0f);
        const int steps = (particle.kind == ExplosionParticleKind::Debris || particle.kind == ExplosionParticleKind::WaterDrop)
            ? std::max(1, static_cast<int>(std::ceil(activeDt / (1.0f / 60.0f)))) : 1;
        const float stepDt = activeDt / static_cast<float>(steps);
        const bool smoke = particle.kind != ExplosionParticleKind::Debris && particle.kind != ExplosionParticleKind::Ember && particle.kind != ExplosionParticleKind::WaterDrop;
        for (int step = 0; step < steps && !particle.settled; ++step)
        {
            const XMFLOAT3 start = particle.position;
            const float damping = std::exp(-std::max(0.0f, particle.drag) * stepDt);
            if (smoke)
            {
                const float wind = Clamp01(g_game.windStrength) * (particle.kind == ExplosionParticleKind::Dust ? 0.55f : 1.5f);
                const float sampleAge = std::max(oldAge, 0.0f) + (step + 1) * stepDt;
                particle.velocity.x += (g_game.windDirection.x * wind + std::sin(sampleAge * 1.9f + particle.seed) * 0.18f - particle.velocity.x) * (1.0f - damping);
                particle.velocity.z += (g_game.windDirection.y * wind + std::cos(sampleAge * 1.6f + particle.seed) * 0.18f - particle.velocity.z) * (1.0f - damping);
            }
            else
            {
                particle.velocity.x *= damping;
                particle.velocity.z *= damping;
            }
            const float acceleration = particle.buoyancy - particle.gravity;
            if (particle.kind == ExplosionParticleKind::WaterDrop && particle.drag == 0.0f)
            {
                // Match the visible tip's analytic ballistic trajectory at
                // release, including when a frame crosses the detach time.
                particle.position = Add3D(particle.position, Scale3D(particle.velocity, stepDt));
                particle.position.y += 0.5f * acceleration * stepDt * stepDt;
                particle.velocity.y += acceleration * stepDt;
            }
            else
            {
                particle.velocity.y = particle.velocity.y * damping + acceleration * stepDt;
                particle.position = Add3D(particle.position, Scale3D(particle.velocity, stepDt));
            }
            particle.rotation += particle.angularVelocity * stepDt;
            if (particle.kind == ExplosionParticleKind::WaterDrop)
            {
                if (particle.velocity.y >= 0.0f) continue;
                const float water = ShipPhysicsWaveHeightAt(particle.position.x, particle.position.z, g_game.timeSeconds);
                if (particle.velocity.y < 0.0f && particle.position.y <= water + 0.025f)
                {
                    particle.position.y = water + 0.025f;
                    const auto support = QueryIslandSurfaceDown({particle.position.x, water + 0.15f, particle.position.z},
                        0.025f, water + 0.15f, IslandSurfaceQueryMask::Solid | IslandSurfaceQueryMask::Walkable);
                    if (!support.hit.hit || support.hit.position.y < water)
                    {
                        WaterStyleEvents::AddInkDrop(particle.position,particle.size*1.4f,
                            .38f+Clamp01(-particle.velocity.y/12.0f)*.54f);
                        if (collectWaterLandings)
                        {
                            // Use the actual integration substep, not vector
                            // traversal order, to select the short time bucket.
                            const double contactTime = waterLandings.simulationTime - activeDt +
                                static_cast<double>(step + 1) * stepDt;
                            ExplosionWaterLanding::Add(waterLandings, particle.position.x, particle.position.z,
                                particle.rotation, Clamp01(-particle.velocity.y / 12.0f), particle.size * 5.0f,
                                contactTime,[&](const auto& bucket){EmitExplosionWaterLandingBatch(bucket,airChildren);});
                        }
                        if (particle.impactSound && debrisSoundsThisFrame < 2)
                        {
                            PlayExplosionDebrisImpact(ExplosionSurfaceKind::Water, particle.position, 0.45f);
                            ++debrisSoundsThisFrame;
                        }
                    }
                    particle.age = particle.lifetime;
                    particle.settled = true;
                }
                continue;
            }
            if (particle.kind != ExplosionParticleKind::Debris) continue;
            if (particle.velocity.y >= 0.0f) continue;

            // Query below the previous position so a descending chip does not
            // tunnel through walkable decks or jump to a roof above its path.
            const auto support = QueryIslandSurfaceDown({particle.position.x, start.y + 0.10f, particle.position.z},
                0.025f, start.y + 0.10f, IslandSurfaceQueryMask::Solid | IslandSurfaceQueryMask::Walkable);
            const float ground = (support.hit.hit ? support.hit.position.y : SceneVisualGroundY(particle.position)) + 0.018f;
            if (particle.position.y > ground || particle.velocity.y >= 0.0f || start.y < ground - 0.15f) continue;
            const float impactSpeed = -particle.velocity.y;
            particle.position.y = ground;
            particle.velocity.y *= -particle.restitution;
            particle.velocity.x *= particle.friction;
            particle.velocity.z *= particle.friction;
            particle.angularVelocity *= 0.48f;
            if (!particle.impacted && particle.impactSound && impactSpeed > 1.0f && debrisSoundsThisFrame < 2)
            {
                PlayExplosionDebrisImpact(particle.surface, particle.position, Clamp01(impactSpeed / 9.0f));
                ++debrisSoundsThisFrame;
            }
            particle.impacted = true;
            if (particle.velocity.y < 0.38f)
            {
                particle.velocity = {};
                particle.angularVelocity = 0.0f;
                particle.settled = true;
            }
        }
    }

    // Complete time windows after every live particle has contributed. A
    // long frame can otherwise flush a window before its early contacts run.
    if (collectWaterLandings)
        ExplosionWaterLanding::FlushCompleted(waterLandings,
            [&](const auto& bucket){EmitExplosionWaterLandingBatch(bucket,airChildren);});

    // Split children already contain their post-split live time. Contact
    // spray is born at frame end. Append both only after the last flush and
    // after every reference into the shared live vector has gone away.
    g_game.explosionParticles.insert(g_game.explosionParticles.end(), airChildren.begin(), airChildren.end());

    g_game.explosionParticles.erase(
        std::remove_if(
            g_game.explosionParticles.begin(),
            g_game.explosionParticles.end(),
            [](const ExplosionParticle& particle)
            {
                return particle.age >= particle.lifetime;
}),
        g_game.explosionParticles.end());

}
