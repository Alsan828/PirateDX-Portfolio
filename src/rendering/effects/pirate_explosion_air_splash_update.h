#pragma once

// New airborne water uses the existing particle pool and real landing batch.
// Children are fully advanced into this frame, then appended only after the
// live-vector traversal; no push/erase may invalidate the current parent.
inline void AdvanceExplosionAirSplash(ExplosionParticle& particle, float oldAge,
    bool collectLandings, int& soundsThisFrame, std::vector<ExplosionParticle>& children)
{
    const float frameEndAge = particle.age;
    const float startAge = std::max(oldAge, 0.0f);
    const float endAge = std::min(frameEndAge, particle.lifetime);
    if (endAge <= startAge) return;
    const float activeDt = frameEndAge - startAge;
    const float worldStart = g_game.timeSeconds - activeDt;
    const float windStrength = Clamp01(g_game.windStrength);
    const XMFLOAT3 wind{g_game.windDirection.x * windStrength, 0.0f,
        g_game.windDirection.y * windStrength};
    float cursor = startAge;
    while (cursor <= endAge && !particle.settled)
    {
        auto& motion = particle.airSplash;
        if (!motion.splitConsumed && motion.splitAge > 0.0f && cursor >= motion.splitAge)
        {
            motion.splitConsumed = true;
            const int count = ExplosionAirSplash::ChildCount(motion, particle.size);
            for (int childIndex = 0; childIndex < count; ++childIndex)
            {
                const size_t live = g_game.explosionParticles.size() + children.size();
                if (live >= 2048u || !NavalSecondaryParticleRoom(children.size())) break;
                const uint32_t splitSeed = static_cast<uint32_t>(particle.seed * 65536.0f) ^
                    static_cast<uint32_t>(motion.splitAge * 16777216.0f);
                const auto emission = ExplosionAirSplash::SplitChild(motion, particle.size,
                    particle.position, particle.velocity, splitSeed, childIndex);
                ExplosionParticle child;
                child.kind = emission.motion.kind == ExplosionAirSplash::Class::Mist
                    ? ExplosionParticleKind::WaterMist : ExplosionParticleKind::WaterDrop;
                child.surface = ExplosionSurfaceKind::Water;
                child.style = particle.style;
                child.airSplash = emission.motion;
                child.position = emission.position;
                child.previousPosition = child.position;
                child.velocity = emission.velocity;
                child.size = emission.size;
                child.shape = emission.shape;
                child.gravity = emission.gravity;
                child.drag = emission.drag;
                child.buoyancy = emission.buoyancy;
                child.lifetime = emission.lifetime;
                const float splitWater = ShipPhysicsWaveHeightAt(child.position.x, child.position.z,
                    worldStart + cursor - startAge);
                child.lifetime = ExplosionAirSplash::FlightLifetime(child.lifetime,
                    std::isfinite(splitWater) ? child.position.y - splitWater : 0.0f,
                    child.velocity.y, child.gravity, child.drag, child.buoyancy);
                child.rotation = emission.rotation;
                child.angularVelocity = emission.angularVelocity;
                child.seed = emission.seed;
                child.impactSound = particle.impactSound && childIndex == 0;
                child.age = frameEndAge - cursor;
                child.needsFirstFrame = false;
                motion.splitSucceeded = true;
                // Child emissions are terminal, so this call cannot recursively
                // generate another family. Its clock starts at the real split.
                AdvanceExplosionAirSplash(child, 0.0f, collectLandings, soundsThisFrame, children);
                if (child.age < child.lifetime) children.push_back(child);
            }
        }
        const float parentEnd = ExplosionAirSplash::ParentEndAge(motion);
        if (motion.splitSucceeded && cursor >= parentEnd)
        {
            particle.age = particle.lifetime;
            return;
        }
        if (cursor >= endAge) break;
        float next = std::min(endAge, cursor + 1.0f / 60.0f);
        if (!motion.splitConsumed && motion.splitAge > cursor)
            next = std::min(next, motion.splitAge);
        if (motion.splitSucceeded) next = std::min(next, parentEnd);
        const float step = next - cursor;
        if (step <= 0.0f) break;
        const XMFLOAT3 before = particle.position;
        const float timeBefore = worldStart + cursor - startAge;
        ExplosionAirSplash::Integrate(motion, step, particle.gravity, particle.drag,
            particle.buoyancy, wind, particle.position, particle.velocity);
        particle.rotation += particle.angularVelocity * step;
        const float water = ShipPhysicsWaveHeightAt(particle.position.x, particle.position.z, timeBefore + step);
        if (std::isfinite(water) && particle.velocity.y <= 0.0f && particle.position.y <= water + 0.025f)
        {
            const float waterBefore = ShipPhysicsWaveHeightAt(before.x, before.z, timeBefore);
            const float from = before.y - waterBefore - 0.025f;
            const float to = particle.position.y - water - 0.025f;
            const float fraction = std::isfinite(waterBefore) && from > 0.0f && from > to
                ? Clamp01(from / (from - to)) : 1.0f;
            particle.position = Add3D(before, Scale3D(Sub3D(particle.position, before), fraction));
            const float contactWorldTime = timeBefore + step * fraction;
            const float contactWater = ShipPhysicsWaveHeightAt(particle.position.x, particle.position.z, contactWorldTime);
            particle.position.y = contactWater + 0.025f;
            const bool droplet = particle.kind == ExplosionParticleKind::WaterDrop;
            // A successfully split parent is only a brief visual handoff.
            // Its terminal children own all subsequent contact feedback.
            const bool realLanding = droplet && !motion.splitSucceeded && std::isfinite(contactWater) &&
                ExplosionBubbleSolidHeightAt(particle.position, 0.025f) < contactWater;
            if (realLanding)
                WaterStyleEvents::AddInkDrop(particle.position,particle.size*1.4f,
                    .38f+Clamp01(-particle.velocity.y/12.0f)*.54f);
            if (realLanding && collectLandings && motion.landingProfile!=ExplosionWaterLanding::Profile::Silent)
            {
                auto& landings = g_game.explosionWaterLandings;
                ExplosionWaterLanding::Add(landings, particle.position.x, particle.position.z,
                    motion.landingProfile==ExplosionWaterLanding::Profile::PlaningReturn
                        ?std::atan2(particle.velocity.x,particle.velocity.z):particle.rotation,
                    Clamp01(-particle.velocity.y / 12.0f)*
                        (motion.landingProfile==ExplosionWaterLanding::Profile::PlaningReturn?motion.opacityGain:1.0f),
                    particle.size * 5.0f,
                    landings.simulationTime - activeDt + cursor - startAge + step * fraction,
                    [&](const auto& bucket){EmitExplosionWaterLandingBatch(bucket,children);},motion.landingProfile);
            }
            if (realLanding && particle.impactSound && soundsThisFrame < 2)
            {
                PlayExplosionDebrisImpact(ExplosionSurfaceKind::Water, particle.position, 0.45f);
                ++soundsThisFrame;
            }
            particle.age = particle.lifetime;
            particle.settled = true;
            return;
        }
        cursor = next;
    }
    if (particle.airSplash.splitSucceeded && frameEndAge >= ExplosionAirSplash::ParentEndAge(particle.airSplash))
        particle.age = particle.lifetime;
}
