#pragma once

// Included after the CPU water-query helpers in pirate_simulation.h.
// VFX only: ship impulses continue to be applied by the existing buoyancy code.
namespace ShipSplash
{
inline std::uint64_t oceanEpoch=0;
inline std::uint64_t impactAttempts=0,impactDisabled=0,impactDry=0,impactNoIntersection=0;
constexpr float kStep = 1.0f / 120.0f;
constexpr float kBowCruiseSurfaceOffset = 0.012f;

struct BowWaterlineContact
{
    XMFLOAT3 position{}, velocity{}, outward{};
    float immersion = 0.0f, openingSpeed = 0.0f;
};
// Simulation and rendering consume the same final substep result. In particular,
// rendering must not differentiate a root after Advance has stored the new pose.
struct BowWaterlineCache
{
    BowWaterlineContact contact;
    XMFLOAT3 shipPosition{}, shipVisual{};
    float shipYaw = 0.0f, freeboard = 0.0f;
    std::uint64_t oceanEpoch = 0, oceanSequence = 0, wakeRevision = 0, hullHash = 0;
    std::uint64_t waveRevision = 0, motionRevision = 0;
    float time = -1.0f;
    bool evaluated = false, wet = false, oceanActive = false;
};
inline std::array<BowWaterlineCache, 2> bowWaterlineCache{};

inline XMFLOAT3 Lerp(XMFLOAT3 a, XMFLOAT3 b, float t)
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
inline float Random()
{
    auto& seed = g_game.shipSplash.seed;
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>(seed >> 8) / 16777216.0f;
}
inline bool Supported()
{
    // Deck/battle pose adapters are a separate implementation phase. Do not
    // silently treat their local coordinates as WorldMap ocean coordinates.
    return g_game.scene == SceneKind::WorldMap && !g_game.shipBattleActive;
}
inline void Reset()
{
    if (g_game.cameraImpulse.kind == CameraImpulseKind::ShipWaterImpact)
        g_game.cameraImpulse = {};
    g_game.shipSplash = {};
    g_game.shipSprayParticles.clear();
    g_game.shipWaterPreviousWorldValid = false;
    g_game.shipBowPointAboveWater = {};
    g_game.shipSidePointAboveWater = {};
    bowWaterlineCache = {};
}
inline std::array<ShipWaterContactSample, 12> Contacts()
{
    const auto& water = g_game.shipWaterInteraction;
    std::array<ShipWaterContactSample, 12> result{};
    result[0] = water.bowLeft;
    result[1] = water.bowRight;
    for (int i = 0; i < 4; ++i)
    {
        result[2 + i * 2] = water.sideLeft[i];
        result[3 + i * 2] = water.sideRight[i];
    }
    result[10] = water.sternLeft;
    result[11] = water.sternRight;
    return result;
}

// A re-entry stays armed throughout the threshold gap. The entry threshold
// marks the contact, not a requirement to reach peak penetration in one frame.
inline bool DetectEntry(ShipSplashContactHistory& history, float depth, float dt, float& fraction)
{
    fraction = 1.0f;
    if (!history.initialized)
    {
        history.initialized = true;
        history.depth = depth;
        history.armed = depth < -0.045f;
        return false;
    }
    history.cooldown = std::max(0.0f, history.cooldown - dt);
    history.closingSpeed = (depth - history.depth) / std::max(dt, 0.000001f);
    if (depth < -0.045f) history.armed = true;
    const bool crossed = history.armed && depth >= 0.015f;
    const float depthChange = depth - history.depth;
    if (crossed && depthChange > 0.000001f)
        fraction = Clamp01((0.015f - history.depth) / depthChange);
    history.depth = depth;
    if (!crossed) return false;
    history.armed = false;
    return history.cooldown <= 0.0f && history.closingSpeed > 0.18f;
}

inline void Push(ShipSprayParticle particle)
{
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Emitted);
    particle.rebuilt = true;
    g_game.shipSprayParticles.push_back(particle);
    ++g_game.shipSplash.emitted;
    if (particle.origin == ShipSprayOrigin::BowBreak || particle.origin == ShipSprayOrigin::BowSlam)
    {
        if (particle.kind == ShipSprayKind::Sheet) ++g_game.shipSplash.bowSheets;
        else if (particle.kind == ShipSprayKind::Mist) ++g_game.shipSplash.bowMist;
        else ++g_game.shipSplash.bowFragments;
    }
}

inline bool BowWhitewater(ShipSprayOrigin origin)
{
    return origin == ShipSprayOrigin::BowBreak || origin == ShipSprayOrigin::BowSlam;
}

inline bool ShipMist(const ShipSprayParticle& particle)
{
    return particle.kind == ShipSprayKind::Mist &&
        (particle.surfaceMist || BowWhitewater(particle.origin) || particle.origin == ShipSprayOrigin::WaveStrike);
}

inline int MistCount(int baseCount)
{
    return static_cast<int>(std::floor(baseCount * std::clamp(g_game.debugShipMistDensity, 0.0f, 4.0f) + 0.5f));
}

inline bool BowLayerVisible(ShipSprayKind kind)
{
    return kind == ShipSprayKind::Sheet ? g_game.debugShipBowSheets
        : kind == ShipSprayKind::Mist ? g_game.debugShipBowMist : g_game.debugShipBowDroplets;
}

inline float BowSprayLiftScale()
{
    return std::clamp(g_game.debugShipBowSprayLift, 0.10f, 2.0f);
}

struct BowCruiseFlow
{
    XMFLOAT3 outward{};
    XMFLOAT2 discharge{}; // Water velocity relative to the forward-moving hull.
    float speed01 = 0.0f;
    float pressure = 0.0f;
    float energy = 0.0f;
};

inline BowCruiseFlow ResolveBowCruiseFlow(const BowWaterlineContact& contact, float side, const XMFLOAT3& forward,
    const XMFLOAT2& current)
{
    BowCruiseFlow flow;
    const XMFLOAT2 relative{contact.velocity.x - current.x, contact.velocity.z - current.y};
    const float forwardOverGround = g_game.shipVelocity.x * forward.x + g_game.shipVelocity.y * forward.z;
    const float forwardThroughWater = forwardOverGround - (current.x * forward.x + current.y * forward.z);
    const float forwardSpeed = std::min(forwardOverGround, forwardThroughWater);
    const float hullSpeed = std::max(1.0f, ShipHandlingForHull(g_ownShipHullKind).maxSpeed);
    constexpr float sprayStartSpeed = 0.28f;
    flow.speed01 = Clamp01((forwardSpeed - sprayStartSpeed) / (hullSpeed - sprayStartSpeed));
    const float hullFacing = contact.outward.x * forward.x + contact.outward.z * forward.z;
    const float normalSpeed = relative.x * contact.outward.x + relative.y * contact.outward.z;
    const float closing = std::max(0.0f, -contact.openingSpeed);
    flow.pressure = SmoothStep01((normalSpeed + closing * 0.80f - 0.18f) / 3.4f);
    const float wet = SmoothStep01((contact.immersion + 0.025f) / 0.18f);
    // Keep a shallow curl at slow sail and leave room to grow over the hull's
    // full cruising range. Local contact velocity only drives wave pressure.
    const float displacement = 0.55f * flow.speed01 + 0.45f * SmoothStep01(flow.speed01 * 1.25f);
    const float crest = SmoothStep01((closing - 0.12f) / 2.4f);
    // A rising forebody still pushes water at its first wet section. Keep a
    // displacement term when the contact has retreated onto a parallel side.
    flow.energy = wet * displacement * (0.64f + 0.24f * flow.pressure + 0.12f * crest);

    const auto lateral = Normalize2D({contact.outward.x - forward.x * hullFacing,
        contact.outward.z - forward.z * hullFacing}, {forward.z * side, -forward.x * side});
    flow.outward = {lateral.x, 0.0f, lateral.y};
    const float spread = 0.44f + flow.energy * 1.05f + flow.pressure * 0.32f;
    const float aft = 0.24f + flow.speed01 * 1.28f;
    flow.discharge = {lateral.x * spread - forward.x * aft, lateral.y * spread - forward.z * aft};
    return flow;
}

inline ShipSprayParticle MakeSheet(XMFLOAT3 contact, XMFLOAT3 velocity, float yaw,
    float side, float energy, ShipSprayOrigin origin, uint64_t eventId, float width)
{
    ShipSprayParticle p;
    p.rebuilt = true;
    p.eventId = eventId;
    p.origin = origin;
    p.kind = ShipSprayKind::Sheet;
    p.position = contact;
    p.birthForward = ShipForward(yaw);
    const auto right = ShipRight(yaw);
    p.birthOutward = {right.x * side, 0.0f, right.z * side};
    p.side = side;
    p.intensity = energy;
    p.phase = Random() * 6.2831853f;
    p.yaw = std::atan2(p.birthOutward.x, p.birthOutward.z);
    p.velocity = velocity;
    p.width = width;
    const bool impact = origin == ShipSprayOrigin::BowSlam || origin == ShipSprayOrigin::WaveStrike;
    p.height = 0.22f + energy * 0.48f;
    p.length = 0.28f + energy * 0.40f;
    p.duration = 0.60f + energy * 0.22f;
    if (origin == ShipSprayOrigin::BowBreak)
    {
        // Broader, lower water film which tears into spray along its lip.
        const float variation = 0.76f + Random() * 0.48f;
        p.width *= variation;
        p.height = (0.12f + energy * (0.30f + energy * 0.29f)) / std::sqrt(variation);
        p.length = (0.52f + energy * 1.40f) * (0.82f + Random() * 0.36f);
        p.duration = 0.38f + energy * 0.32f + Random() * 0.16f;
    }
    if (impact)
    {
        // Contact detection is deliberately sensitive; that does not make
        // every threshold crossing a full-width breaker. Retain a small lip
        // near zero energy and reserve the tall fan for fast re-entry.
        const bool bow = origin == ShipSprayOrigin::BowSlam;
        p.width = width * (0.16f + 0.84f * std::sqrt(energy)) * (bow ? 1.0f + energy * 0.15f : 1.0f);
        p.height = 0.06f + energy * (0.38f + energy * (bow ? 0.70f : 1.10f));
        p.length = 0.10f + energy * (0.30f + energy * (bow ? 1.45f : 1.20f));
        p.duration = 0.32f + std::sqrt(energy) * 0.95f;
    }
    p.landedDuration = 0.16f;
    p.curl = 0.35f + energy * 0.40f;
    p.taper = 1.0f;
    p.impactClass = impact ? energy : 0.15f;
    p.atlasVariant = impact ? 6 + static_cast<int>(Random() * 1.99f)
        : (origin == ShipSprayOrigin::HullSide ? 3 + static_cast<int>(Random() * 2.99f)
                                             : static_cast<int>(Random() * 2.99f));
    p.nextShedAge = impact ? 0.12f : 0.16f;
    if (BowWhitewater(origin))
    {
        p.bowHeightScale = BowSprayLiftScale();
        p.height *= p.bowHeightScale;
        p.nextShedAge = 0.065f + (1.0f - energy) * 0.02f;
    }
    // Exactly one finite secondary footprint per impact sheet. Cruise sheets
    // never stamp their full footprint; ShedBow may authorize one large drop.
    p.depositMode = impact ? ShipSprayDepositMode::Directional : ShipSprayDepositMode::None;
    return p;
}

inline XMMATRIX HullPoseAt(float fraction)
{
    const auto& state = g_game.shipSplash;
    const auto current = CurrentShipVisualPose();
    if (!state.initialized) return ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw);
    const auto pose = Lerp(state.previousSplashPose, {current.bob, current.pitch, current.roll}, fraction);
    const auto origin = Lerp(state.previousShipPosition, g_game.shipPosition, fraction);
    const float yaw = state.previousYaw + WrapAngle(g_game.shipYaw - state.previousYaw) * fraction;
    return XMMatrixRotationRollPitchYaw(pose.y, yaw, -pose.z) *
        XMMatrixTranslation(origin.x, origin.y + pose.x + ShipVisualFreeboardOffset(), origin.z);
}

// The hull and spray sample the same ocean throughout one simulation substep.
// Coordinates, inverse displacement and shore attenuation are still per sample.
struct SprayWaterStep
{
    explicit SprayWaterStep(float sampleTime) : time(sampleTime), directions(math) {}
    SprayWaterStep(const SprayWaterStep&) = delete;
    const float time;
    OceanQuery::Math math;
    OceanQuery::Math::SpectrumDirections directions;
    bool initialized = false;

    float Ambient(float x, float z)
    {
        if (!initialized) {
            math = OceanQuery::AtTime(time);
            initialized = true;
        }
        const float height = OceanQuery::EvaluateHeight(math, {x, z}, time, &directions);
        return std::isfinite(height) ? height : OceanQuery::Math::WorldSeaBaseHeight;
    }

    float Physical(float x, float z)
    {
        if (!OceanQuery::Active() || ExplosionWaterQuery::HasWaves() || NavalSalvoProbe::enabled)
            return ShipPhysicsWaveHeightAt(x, z, time);
        return Ambient(x, z);
    }
};

inline bool AlignFixedShipSprayRoot(XMFLOAT3& point, float side, float time,
    const XMMATRIX& shipWorld, bool visibleWater = false, SprayWaterStep* waterStep = nullptr)
{
    // Solve the water/shell intersection at a fixed hull section. Repeatedly
    // clamping X then replacing world Y is not a consistent intersection on a
    // rolled hull, and could put the old continuous root back inside the ship.
    const XMMATRIX inverse = XMMatrixInverse(nullptr, shipWorld);
    XMFLOAT3 local;
    XMStoreFloat3(&local, XMVector3TransformCoord(XMLoadFloat3(&point), inverse));
    if (local.z < ShipHullWaterlineSternZ() || local.z > ShipHullWaterlineBowZ()) return false;
    const auto section = FixedShipSectionAtZ(local.z);
    const auto place = [&](float y, XMFLOAT3& worldPoint)
    {
        const XMFLOAT3 hullPoint{side * (FixedShipHullHalfWidthAtHeight(local.z, y) + 0.025f), y, local.z};
        XMStoreFloat3(&worldPoint, XMVector3TransformCoord(XMLoadFloat3(&hullPoint), shipWorld));
    };
    const auto sample = [&](float y, XMFLOAT3& worldPoint)
    {
        place(y, worldPoint);
        const float water = OceanQuery::Active()
            ? (waterStep ? waterStep->Ambient(worldPoint.x, worldPoint.z) : OceanQuery::Height(worldPoint.x, worldPoint.z, time))
            : visibleWater ? CachedShipVisibleWaterHeightAt(worldPoint.x, worldPoint.z)
            : ShipPhysicsWaveHeightAt(worldPoint.x, worldPoint.z, time);
        return worldPoint.y - water;
    };
    XMFLOAT3 lowPoint, highPoint;
    float low = section.bottom, high = section.top;
    if (sample(low, lowPoint) > 0.0f || sample(high, highPoint) < 0.0f) return false;
    // Ten bisections bound section-height error below about two millimetres
    // on the current authored hull; no spectrum layers are dropped.
    for (int iteration = 0; iteration < 10; ++iteration)
    {
        const float mid = (low + high) * 0.5f;
        if (sample(mid, point) > 0.0f) high = mid; else low = mid;
    }
    // The final gap is unused. Retain the cache-populating fallback query,
    // whose insertion order can affect later near-coordinate cache hits.
    if (!OceanQuery::Active() && visibleWater) sample((low + high) * 0.5f, point);
    else place((low + high) * 0.5f, point);
    return true;
}

inline XMFLOAT3 HullOutwardAtLocal(XMFLOAT3 local, float side, const XMMATRIX& shipWorld)
{
    const float step = 0.10f * kFixedShipAssetScale;
    const float slope = (FixedShipHullHalfWidthAtHeight(local.z + step, local.y) -
        FixedShipHullHalfWidthAtHeight(local.z - step, local.y)) / (2.0f * step);
    const XMFLOAT3 localNormal{side, 0.0f, -slope};
    XMFLOAT3 normal;
    XMStoreFloat3(&normal, XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&localNormal), shipWorld)));
    return normal;
}

inline bool ResolveBowWaterline(BowWaterlineContact& result, float side, float time,
    const XMMATRIX& shipWorld, float poseFraction = 1.0f, bool visibleWater = false, SprayWaterStep* waterStep = nullptr)
{
    const bool oceanActive = OceanQuery::Active();
    // A paused workbench edit can change the wave while time stays fixed.
    // Refresh its identity BEFORE the cache lookup, just as a height query does.
    if (oceanActive) OceanQuery::BeginFrame();
    const auto pose = CurrentShipVisualPose();
    const XMFLOAT3 visual{pose.bob, pose.pitch, pose.roll};
    const float freeboard = ShipVisualFreeboardOffset();
    const auto same3 = [](const XMFLOAT3& a, const XMFLOAT3& b)
    { return a.x == b.x && a.y == b.y && a.z == b.z; };
    auto& cached = bowWaterlineCache[side < 0.0f ? 0 : 1];
    if (cached.evaluated && g_game.shipSplash.initialized && cached.time == time &&
        cached.oceanActive == oceanActive && cached.oceanEpoch == OceanQuery::epoch &&
        cached.oceanSequence == OceanQuery::sequence && cached.wakeRevision <= ShipWake::state.revision &&
        cached.hullHash == ShipWake::state.hullHash && cached.waveRevision == OceanWaveTuning::geometryRevision &&
        cached.motionRevision == OceanWaveMotion::revision && cached.shipYaw == g_game.shipYaw &&
        cached.freeboard == freeboard && same3(cached.shipPosition, g_game.shipPosition) && same3(cached.shipVisual, visual))
    {
        // Adding wake particles also increments revision, including after the
        // last splash substep. Ambient hull queries exclude those particles;
        // invalidate on rollback, while a real wake reset clears initialized.
        result = cached.contact;
        return cached.wet;
    }
    cached = {};
    cached.evaluated = true;
    cached.time = time;
    cached.oceanActive = oceanActive;
    cached.oceanEpoch = OceanQuery::epoch;
    cached.oceanSequence = OceanQuery::sequence;
    cached.wakeRevision = ShipWake::state.revision;
    cached.hullHash = ShipWake::state.hullHash;
    cached.waveRevision = OceanWaveTuning::geometryRevision;
    cached.motionRevision = OceanWaveMotion::revision;
    cached.shipPosition = g_game.shipPosition;
    cached.shipYaw = g_game.shipYaw;
    cached.shipVisual = visual;
    cached.freeboard = freeboard;
    // Key the captured end-of-frame pose rather than previousSplashPose, which
    // Advance updates after its final sample. Equal time selects the same
    // interpolation fraction; render therefore retains that sample's velocity.
    const float shoulder = FixedShipSprayShoulderZ();
    const float stern = ShipHullWaterlineSternZ();
    const float hullLength = ShipHullWaterlineBowZ() - stern;
    // Track the advancing wetted front while the stem rises. The search may
    // reach past midships; its end is still on the real hull, never on open sea.
    const float aftLimit = std::min(shoulder, stern + hullLength * 0.25f);
    const auto heightAt = [&](const XMFLOAT3& point, float sampleTime)
    {
        return OceanQuery::Active()
            ? (waterStep && sampleTime == time ? waterStep->Ambient(point.x, point.z) : OceanQuery::Height(point.x, point.z, sampleTime))
            : ShipPhysicsWaveHeightAt(point.x, point.z, sampleTime);
    };
    const auto wetSlice = [&](float z, XMFLOAT3& point)
    {
        const auto section = FixedShipSectionAtZ(z);
        // A few centimetres of submerged shell avoids choosing a vanishing
        // knife edge which would flicker between the coarse search stations.
        const float y = section.bottom + std::min(0.09f, (section.top - section.bottom) * 0.08f);
        const XMFLOAT3 local{side * (FixedShipHullHalfWidthAtHeight(z, y) + 0.025f), y, z};
        XMStoreFloat3(&point, XMVector3TransformCoord(XMLoadFloat3(&local), shipWorld));
        if (point.y > heightAt(point, time)) return false;
        const XMFLOAT3 rail{side * (FixedShipHullHalfWidthAtHeight(z, section.top) + 0.025f), section.top, z};
        XMFLOAT3 railWorld;
        XMStoreFloat3(&railWorld, XMVector3TransformCoord(XMLoadFloat3(&rail), shipWorld));
        // A section wholly below a wave has no exposed lip here. Treat it as
        // an invalid bracket too, so refinement can advance to the next lip.
        return railWorld.y >= heightAt(railWorld, time);
    };
    constexpr int stations = 10;
    float precedingZ = shoulder;
    for (int station = 0; station <= stations; ++station)
    {
        float z = shoulder + (aftLimit - shoulder) * (static_cast<float>(station) / stations);
        XMFLOAT3 point;
        if (!wetSlice(z, point)) { precedingZ = z; continue; }
        if (station > 0)
        {
            float dryZ = precedingZ, wetZ = z;
            for (int refinement = 0; refinement < 4; ++refinement)
            {
                const float mid = (dryZ + wetZ) * 0.5f;
                if (wetSlice(mid, point)) wetZ = mid; else dryZ = mid;
            }
            z = wetZ;
            wetSlice(z, point);
        }
        if (!AlignFixedShipSprayRoot(point, side, time, shipWorld, visibleWater, waterStep))
        {
            precedingZ = z;
            continue;
        }
        if (ShipWake::WetAt({point.x, point.z}) <= 0.0f) continue;
        XMFLOAT3 local;
        XMStoreFloat3(&local, XMVector3TransformCoord(XMLoadFloat3(&point), XMMatrixInverse(nullptr, shipWorld)));
        result = {};
        result.position = point;
        result.outward = HullOutwardAtLocal(local, side, shipWorld);
        result.immersion = std::max(0.0f, local.y - FixedShipSectionAtZ(local.z).bottom);
        const float elapsed = (g_game.timeSeconds - g_game.shipSplash.previousTime) * poseFraction;
        if (g_game.shipSplash.initialized && elapsed > 0.0001f)
        {
            XMFLOAT3 previousMaterialPoint;
            XMStoreFloat3(&previousMaterialPoint, XMVector3TransformCoord(XMLoadFloat3(&local), HullPoseAt(0.0f)));
            // Differentiate one MATERIAL point, never the migrating contact
            // locus: sliding aft must not create a false velocity or slam.
            result.velocity = {(point.x - previousMaterialPoint.x) / elapsed,
                (point.y - previousMaterialPoint.y) / elapsed,
                (point.z - previousMaterialPoint.z) / elapsed};
            const float waterDelta = heightAt(point, time) - heightAt(previousMaterialPoint, time - elapsed);
            result.openingSpeed = result.velocity.y - waterDelta / elapsed;
        }
        else result.velocity = {g_game.shipVelocity.x, 0.0f, g_game.shipVelocity.y};
        cached.contact = result;
        cached.wet = true;
        return true;
    }
    result = {};
    return false;
}

inline XMFLOAT3 HullOutwardAt(XMFLOAT3 point, float side, const XMMATRIX& shipWorld)
{
    const XMMATRIX inverse = XMMatrixInverse(nullptr, shipWorld);
    XMFLOAT3 local;
    XMStoreFloat3(&local, XMVector3TransformCoord(XMLoadFloat3(&point), inverse));
    return HullOutwardAtLocal(local, side, shipWorld);
}

inline void SetHullBasis(ShipSprayParticle& particle, XMFLOAT3 normal)
{
    particle.birthOutward = normal;
    particle.yaw = std::atan2(normal.x, normal.z);
    XMFLOAT3 tangent{normal.z, 0.0f, -normal.x};
    const float length = std::max(0.001f, std::hypot(tangent.x, tangent.z));
    const float sign = tangent.x * particle.birthForward.x + tangent.z * particle.birthForward.z < 0.0f ? -1.0f : 1.0f;
    particle.birthForward = {tangent.x * sign / length, 0.0f, tangent.z * sign / length};
}

inline void EmitImpact(XMFLOAT3 point, XMFLOAT3 pointVelocity, float yaw, int index,
    float closingSpeed, float time, float eventAge = 0.0f, float poseFraction = 1.0f)
{
    ++impactAttempts;
    if (!g_game.debugShipSplashImpacts || !g_game.debugShipSprayEnabled){++impactDisabled;return;}
    if (ShipWake::WetAt({point.x, point.z}) == 0.0f){++impactDry;return;}
    auto& state = g_game.shipSplash;
    const bool bow = index < 2;
    const float side = (index & 1) ? 1.0f : -1.0f;
    const float energy = SmoothStep01((closingSpeed - 0.18f) / 3.20f);
    const float bowZ = ShipHullWaterlineBowZ();
    const float length = std::max(1.0f, bowZ - ShipHullWaterlineSternZ());
    const float halfWidth = ShipHullWaterlineHalfWidthAtZ(FixedShipSprayShoulderZ());
    const float width = bow ? std::clamp(halfWidth * 0.85f, 0.55f, 3.5f) : std::max(0.4f, length * 0.16f);
    const auto forward = ShipForward(yaw);
    const XMMATRIX shipWorld = HullPoseAt(poseFraction);
    if (!AlignFixedShipSprayRoot(point, side, time, shipWorld)){++impactNoIntersection;return;}
    if (ShipWake::WetAt({point.x, point.z}) == 0.0f){++impactDry;return;}
    const XMFLOAT3 outward = HullOutwardAt(point, side, shipWorld);
    point.y += 0.015f;
    const XMFLOAT3 velocity{
        pointVelocity.x + outward.x * (0.10f + energy * 2.20f) - forward.x * energy * 0.32f,
        bow ? (0.12f + energy * 3.10f) * std::sqrt(BowSprayLiftScale())
            : 0.15f + energy * 3.25f,
        pointVelocity.z + outward.z * (0.10f + energy * 2.20f) - forward.z * energy * 0.32f};
    const auto origin = bow ? ShipSprayOrigin::BowSlam : ShipSprayOrigin::WaveStrike;
    ShipSprayParticle p = MakeSheet(point, velocity, yaw, side, energy, origin, state.nextEvent++, width);
    SetHullBasis(p, outward);
    // Advance only for the part of this substep after contact (handled by the
    // negative initial age in Integrate); the crossing is never shifted a frame.
    p.age = -eventAge;
    Push(p);
    if (bow) ++state.bowEvents; else ++state.sideEvents;
    ShipAudio::QueueImpact(point, energy, bow, side);
    state.lastImpact = energy;
    state.lastClosingSpeed = closingSpeed;
    state.lastImpactPosition = point;
    state.lastContact = index;
    if (g_game.debugShipSplashDeposit)
        AddWaterWake(WaterWakeKind::ImpactSplash, point, yaw, 1.0f,
            0.02f + energy * 0.19f, std::min(p.width * 0.60f, 1.3f), 0.55f + energy * 0.65f);
}

inline void EmitCruise(XMFLOAT3 point, XMFLOAT3 pointVelocity,
    float yaw, int index, float energy, const BowCruiseFlow& bowFlow, const XMFLOAT2& current,
    float time, float poseFraction, float timeUntilBirth)
{
    const float side = (index & 1) ? 1.0f : -1.0f;
    const auto forward = ShipForward(yaw);
    const bool bow = index < 2;
    const bool stern = index >= 10;
    const XMMATRIX shipWorld = HullPoseAt(poseFraction);
    if (!bow && (!AlignFixedShipSprayRoot(point, side, time, shipWorld) ||
        ShipWake::WetAt({point.x, point.z}) == 0.0f)) return;
    // A cruise parcel peels off the surface. Burying its launch point
    // clips the weakest spray before it can clear the depth buffer.
    point.y += bow ? kBowCruiseSurfaceOffset : -0.018f;
    XMFLOAT3 normal;
    XMFLOAT3 velocity;
    if (bow)
    {
        normal = bowFlow.outward;
        const float momentum = 0.55f + Random() * 0.16f;
        const float variation = 0.83f + Random() * 0.34f;
        // Use the same outward/aft flow as the visible wet root. The sheet
        // inherits part of the hull velocity after it leaves that root.
        velocity = {current.x + (pointVelocity.x - current.x) * momentum + bowFlow.discharge.x * variation,
            (0.29f + energy * (0.98f + bowFlow.pressure * 0.72f) +
                std::clamp(pointVelocity.y, -0.30f, 1.70f) * 0.27f) * std::sqrt(BowSprayLiftScale()) * variation,
            current.y + (pointVelocity.z - current.y) * momentum + bowFlow.discharge.y * variation};
    }
    else
    {
        normal = HullOutwardAt(point, side, shipWorld);
        const float outward = 0.40f + energy * 0.55f;
        const float trail = stern ? 0.65f : -0.75f;
        velocity = {pointVelocity.x + normal.x * outward + forward.x * trail,
            0.32f + energy * 0.56f + std::max(0.0f, pointVelocity.y) * 0.25f,
            pointVelocity.z + normal.z * outward + forward.z * trail};
    }
    const auto origin = bow ? ShipSprayOrigin::BowBreak
        : (stern ? ShipSprayOrigin::SternReverse : ShipSprayOrigin::HullSide);
    ShipSprayParticle p = MakeSheet(point, velocity, yaw, side, energy, origin,
        g_game.shipSplash.nextEvent++, bow ? 0.56f + energy * 1.22f : 0.72f + energy * 0.46f);
    SetHullBasis(p, normal);
    if (bow) p.yaw = std::atan2(bowFlow.discharge.x, bowFlow.discharge.y);
    p.age = -timeUntilBirth;
    p.detachTime = bow ? 0.028f + Random() * 0.025f : 0.08f;
    Push(p);
}

struct BowSheetPlacement
{
    XMFLOAT3 position{}, rotation{}, scale{};
};

inline BowSheetPlacement PlaceBowSheet(const ShipSprayParticle& p)
{
    const bool impact = p.origin == ShipSprayOrigin::BowSlam;
    const float life = Clamp01(p.age / std::max(p.duration, 0.001f));
    const float shape = std::sin(p.phase * 1.73f);
    const float grow = SmoothStep01(p.age / ((impact ? 0.065f : 0.085f) * (impact ? 1.0f + shape * 0.24f : 1.0f)));
    BowSheetPlacement result;
    result.position = p.position;
    result.scale = {p.width * (0.35f + grow * 0.65f), p.height * (0.28f + grow * 0.72f), p.length};
    result.rotation = {-0.14f + life * (0.42f + p.curl * 0.18f), p.yaw, 0.0f};
    result.rotation.x = std::atan(std::tan(result.rotation.x) * p.bowHeightScale);
    // Both cruise and impact sheets open into a fan, then lose vertical body.
    const float collapseStart = impact ? 0.29f + shape * 0.085f : 0.19f + shape * 0.075f;
    const float collapse = SmoothStep01((life - collapseStart) / (1.0f - collapseStart));
    result.scale.x *= 1.0f + collapse * (impact ? 0.20f : 0.32f);
    result.scale.y *= (1.0f - collapse * (impact ? 0.55f : 0.70f)) * (0.95f + shape * 0.14f);
    result.scale.z *= (1.0f + collapse * (impact ? 0.28f : 0.62f)) * (1.0f + std::cos(p.phase) * 0.13f);
    result.rotation.y += shape * (impact ? 0.085f : 0.14f);
    result.rotation.z = std::cos(p.phase * 1.31f) * (0.035f + collapse * 0.09f) * p.bowHeightScale;
    if (p.landed) result.scale.y *= (1.0f - Clamp01(p.landedAge / p.landedDuration)) * 0.30f;
    return result;
}

inline XMFLOAT3 BowRimPoint(const ShipSprayParticle& parent, float across, const BowSheetPlacement& placement)
{
    // Extract the actual selected mesh's rim once. No approximate height box:
    // particle births and DX11/native emission use the SAME sheet transform.
    static const auto rims = [] {
        std::array<std::vector<XMFLOAT3>, 3> result;
        for (int variant = 0; variant < 3; ++variant)
            for (const auto& vertex : MakeShipImpactWaterMesh(variant).vertices)
                if (vertex.uv.y > 0.999f && vertex.position.y > 0.30f)
                    result[variant].push_back(vertex.position);
        return result;
    }();
    const auto& rim = rims[parent.eventId % rims.size()];
    if (rim.empty()) throw std::runtime_error("Bow sheet mesh has no original tear rim.");
    const size_t index = std::min(rim.size() - 1, static_cast<size_t>(Clamp01(across) * rim.size()));
    XMFLOAT3 point;
    XMStoreFloat3(&point, XMVector3TransformCoord(XMLoadFloat3(&rim[index]),
        XMMatrixScaling(placement.scale.x, placement.scale.y, placement.scale.z) *
        XMMatrixRotationRollPitchYaw(placement.rotation.x, placement.rotation.y, placement.rotation.z) *
        XMMatrixTranslation(placement.position.x, placement.position.y, placement.position.z)));
    return point;
}

inline void ShedBow(const ShipSprayParticle& parent, std::vector<ShipSprayParticle>& children,
    float time)
{
    const float energy = Clamp01(parent.intensity);
    const bool firstTear = parent.nextShedAge < 0.12f;
    const bool strongSlam = parent.origin == ShipSprayOrigin::BowSlam && energy > 0.52f;
    const int quality = g_game.debugOceanQuality;
    const int count = quality == kOceanQualityHigh ? 2 + static_cast<int>(energy * 3.0f)
        : quality == kOceanQualityMedium ? 2 + static_cast<int>(energy) : 1;
    const auto placement = PlaceBowSheet(parent);
    for (int i = 0; i < count; ++i)
    {
        ShipSprayParticle p = parent;
        // Cruise breaks into fine drops. A fast re-entry can carry one
        // thicker ligament in the first tear before the remaining drops.
        p.kind = strongSlam && firstTear && i == 0 ? ShipSprayKind::Stream : ShipSprayKind::Droplet;
        p.age = p.detachTime = p.nextShedAge = 0.0f;
        p.deposited = p.landed = false;
        // One selected large drop from the FIRST tear may return to the wake.
        // Never stamp every fine drop, a whole cruise sheet or a mist card.
        p.depositMode = firstTear && i == 1 && energy > 0.55f &&
            parent.origin == ShipSprayOrigin::BowBreak ? ShipSprayDepositMode::Droplet : ShipSprayDepositMode::None;
        p.atlasVariant = static_cast<int>(Random() * 7.99f);
        const float lateral = (static_cast<float>(i) + Random()) / count * 2.0f - 1.0f;
        p.position = BowRimPoint(parent, lateral * 0.5f + 0.5f, placement);
        if (p.position.y <= ShipPhysicsWaveHeightAt(p.position.x, p.position.z, time) + 0.02f ||
            ShipWake::WetAt({p.position.x, p.position.z}) == 0.0f) continue;
        const float outward = 0.16f + energy * (0.22f + Random() * 0.84f);
        p.velocity.x += parent.birthOutward.x * outward + parent.birthForward.x * lateral * 0.55f;
        p.velocity.z += parent.birthOutward.z * outward + parent.birthForward.z * lateral * 0.55f;
        p.velocity.y += (0.09f + energy * (0.18f + Random() * 0.52f)) * std::sqrt(parent.bowHeightScale);
        p.width = p.kind == ShipSprayKind::Stream ? 0.035f + energy * 0.07f
            : 0.016f + energy * (0.010f + Random() * 0.035f);
        p.height = p.kind == ShipSprayKind::Stream ? (0.11f + energy * 0.30f) * parent.bowHeightScale : p.width * 1.5f;
        p.length = p.width;
        p.duration = 1.10f + energy * 0.50f;
        p.phase = Random() * 6.2831853f;
        children.push_back(p);
    }
    const int mistCount = MistCount(energy <= 0.12f ? 0 : quality == kOceanQualityHigh ? (firstTear ? 2 : 1)
        : firstTear && (quality == kOceanQualityMedium || energy > 0.65f) ? 1 : 0);
    for (int i = 0; i < mistCount; ++i)
    {
        ShipSprayParticle mist = parent;
        mist.kind = ShipSprayKind::Mist;
        // Spread extra puffs over the actual rim instead of stacking every
        // added member on the old starboard-only sample.
        const float across = 0.12f + 0.76f * (i + 0.35f + Random() * 0.30f) / mistCount;
        mist.position = BowRimPoint(parent, across, placement);
        if (mist.position.y <= ShipPhysicsWaveHeightAt(mist.position.x, mist.position.z, time) + 0.02f ||
            ShipWake::WetAt({mist.position.x, mist.position.z}) == 0.0f) continue;
        mist.velocity = {parent.velocity.x * 0.45f + parent.birthOutward.x * 0.30f,
            std::max(0.08f, parent.velocity.y * 0.40f + (0.18f + energy * 0.25f) * std::sqrt(parent.bowHeightScale)),
            parent.velocity.z * 0.45f + parent.birthOutward.z * 0.30f};
        mist.age = mist.detachTime = mist.nextShedAge = 0.0f;
        mist.deposited = mist.landed = false;
        mist.depositMode = ShipSprayDepositMode::None;
        mist.atlasVariant = static_cast<int>(Random() * 7.99f);
        mist.width = 0.34f + energy * 0.94f;
        mist.height = 0.20f + energy * 0.57f;
        mist.length = mist.width;
        mist.intensity = 0.45f + energy * 0.55f;
        mist.duration = 1.65f + energy * 0.64f;
        mist.phase = Random() * 6.2831853f;
        children.push_back(mist);
    }
}

inline void Shed(ShipSprayParticle& parent, std::vector<ShipSprayParticle>& children,
    float time)
{
    if (BowWhitewater(parent.origin)) { ShedBow(parent, children, time); return; }
    const bool impact = parent.origin == ShipSprayOrigin::BowSlam || parent.origin == ShipSprayOrigin::WaveStrike;
    const int quality = g_game.debugOceanQuality;
    const int count = quality == kOceanQualityHigh ? (impact ? 4 : 2)
        : (quality == kOceanQualityMedium ? 2 : 1);
    for (int i = 0; i < count; ++i)
    {
        ShipSprayParticle p = parent;
        p.kind = i == 0 ? ShipSprayKind::Stream : ShipSprayKind::Droplet;
        p.age = 0.0f;
        p.detachTime = 0.0f;
        p.nextShedAge = 0.0f;
        p.deposited = false;
        p.depositMode = ShipSprayDepositMode::None;
        p.atlasVariant = static_cast<int>(Random() * 7.99f);
        const float lateral = Random() * 2.0f - 1.0f;
        p.position.x += parent.birthForward.x * parent.width * lateral * 0.38f + parent.birthOutward.x * parent.length * 0.40f;
        p.position.z += parent.birthForward.z * parent.width * lateral * 0.38f + parent.birthOutward.z * parent.length * 0.40f;
        p.position.y += parent.height * (0.52f + Random() * 0.28f);
        p.velocity.x += parent.birthOutward.x * (0.22f + Random() * 0.45f);
        p.velocity.z += parent.birthOutward.z * (0.22f + Random() * 0.45f);
        p.velocity.y += 0.22f + Random() * 0.40f;
        p.width = p.kind == ShipSprayKind::Stream ? 0.12f : 0.045f + Random() * 0.035f;
        p.height = p.kind == ShipSprayKind::Stream ? 0.34f + parent.intensity * 0.24f : p.width * 1.5f;
        if (impact)
        {
            // Fine shedding also follows the parent, rather than ejecting a
            // full-size 34 cm strand from a barely visible touch of water.
            const float fragmentScale = 0.25f + std::sqrt(Clamp01(parent.intensity)) * 0.75f;
            p.width *= fragmentScale;
            p.height *= fragmentScale;
            p.velocity.y = parent.velocity.y + (p.velocity.y - parent.velocity.y) * fragmentScale;
        }
        p.length = p.width;
        p.duration = 1.25f + parent.intensity * 0.45f;
        p.phase = Random() * 6.2831853f;
        children.push_back(p);
    }
    const int sideMistCount = MistCount(impact && quality == kOceanQualityHigh && parent.nextShedAge < 0.2f ? 1 : 0);
    for (int i = 0; i < sideMistCount; ++i)
    {
        ShipSprayParticle mist = parent;
        mist.kind = ShipSprayKind::Mist;
        const float along = ((i + 0.5f) / sideMistCount - 0.5f) * parent.width * 0.45f;
        mist.position.x += parent.birthForward.x * along;
        mist.position.z += parent.birthForward.z * along;
        mist.position.y += parent.height * 0.7f;
        if (mist.position.y <= ShipPhysicsWaveHeightAt(mist.position.x, mist.position.z, time) + 0.02f ||
            ShipWake::WetAt({mist.position.x, mist.position.z}) == 0.0f) continue;
        mist.velocity.y = 0.35f + std::max(0.0f, parent.velocity.y) * 0.20f;
        mist.age = 0.0f;
        mist.detachTime = 0.0f;
        mist.nextShedAge = 0.0f;
        mist.depositMode = ShipSprayDepositMode::None;
        mist.width = parent.width * 0.42f * 1.20f;
        mist.height = parent.height * 0.32f * 1.20f;
        mist.length = mist.width;
        mist.atlasVariant = static_cast<int>(Random() * 7.99f);
        mist.phase = Random() * 6.2831853f;
        mist.intensity = 0.45f + parent.intensity * 0.55f;
        mist.duration = 2.50f + parent.intensity * 0.40f;
        children.push_back(mist);
    }
}

inline float StrongSprayWind01()
{
    const float wind = Clamp01(g_game.windStrength*0.76f+g_game.windGust*0.46f);
    return SmoothStep01((wind-0.40f)/0.60f);
}

struct SprayWindContext
{
    XMMATRIX inverseShip;
    XMFLOAT2 direction;
    XMFLOAT3 localDirection;
    float strength = 0, turbulence = 0;
};

inline SprayWindContext MakeSprayWindContext(const XMMATRIX& shipWorld)
{
    SprayWindContext wind;
    wind.inverseShip = XMMatrixInverse(nullptr,shipWorld);
    wind.direction = Normalize2D(g_game.windDirection,{0,1});
    wind.strength = StrongSprayWind01();
    wind.turbulence = Clamp01(g_game.windTurbulence);
    XMStoreFloat3(&wind.localDirection,XMVector3TransformNormal(
        XMVectorSet(wind.direction.x,0,wind.direction.y,0),wind.inverseShip));
    return wind;
}

inline float HullWindExposure(XMFLOAT3 position, const SprayWindContext& wind)
{
    if (wind.strength <= 0.0f) return 1.0f;
    XMFLOAT3 local;
    XMStoreFloat3(&local,XMVector3TransformCoord(XMLoadFloat3(&position),wind.inverseShip));
    const float stern = ShipHullWaterlineSternZ(), bow = ShipHullWaterlineBowZ();
    // Look a short distance upwind through the finite hull. Local Y includes
    // current pitch/roll: open air above the rail or below the keel is exposed.
    float obstruction = 0.0f;
    for (float distance : {0.15f,0.45f,0.95f,1.65f})
    {
        const XMFLOAT3 sample{local.x-wind.localDirection.x*distance,
            local.y-wind.localDirection.y*distance,local.z-wind.localDirection.z*distance};
        if (sample.z < stern || sample.z > bow) continue;
        const auto section = FixedShipSectionAtZ(sample.z);
        if (sample.y < section.bottom-0.08f || sample.y > section.top+0.12f) continue;
        const float width = FixedShipHullHalfWidthAtHeight(sample.z,
            std::clamp(sample.y,section.bottom,section.top));
        const float body = SmoothStep01((width-std::abs(sample.x)+0.08f)/0.16f)*
            SmoothStep01((sample.y-section.bottom+0.08f)/0.16f)*
            SmoothStep01((section.top-sample.y+0.12f)/0.24f)*
            SmoothStep01((sample.z-stern)/0.18f)*SmoothStep01((bow-sample.z)/0.18f);
        const float recovery = 1.0f-SmoothStep01(distance/2.20f);
        obstruction = std::max(obstruction,body*recovery);
    }
    // Retain a weak airflow in shelter rather than pinning particles to wood.
    return 1.0f-obstruction*0.78f;
}

inline void ApplyStrongSprayWind(XMFLOAT3& velocity, XMFLOAT3 position,
    ShipSprayKind kind, float width, float age, float detachTime, float dt, float time,
    const SprayWindContext& wind, float shelter)
{
    const float strength = wind.strength;
    if (strength <= 0.0f || dt <= 0.0f) return;
    // The broad attached water mass resists wind; small airborne drops have
    // much more surface area relative to their mass. Preserve mild-weather motion.
    const float sizeResponse = std::clamp(std::sqrt(0.018f/std::max(width,0.004f)),0.35f,1.50f);
    const float response = kind == ShipSprayKind::Mist ? 2.20f :
        (kind == ShipSprayKind::Droplet ? 1.35f*sizeResponse :
            (kind == ShipSprayKind::Stream ? 0.18f*sizeResponse : 0.035f));
    const float exposed = SmoothStep01((age-detachTime)/0.12f);
    const auto direction = wind.direction;
    // Coherent, slow gusts shared by nearby drops, not per-frame random jitter.
    const float gust = 0.91f+0.09f*std::sin(time*1.35f+position.x*0.035f+position.z*0.027f);
    const float speed = (1.60f+strength*4.20f)*gust;
    const float crosswind = std::sin(time*1.10f+position.x*0.07f-position.z*0.045f)*
        wind.turbulence*speed*0.09f;
    const XMFLOAT2 target{direction.x*speed-direction.y*crosswind,
        direction.y*speed+direction.x*crosswind};
    const float blend = 1.0f-std::exp(-response*strength*exposed*shelter*dt);
    velocity.x += (target.x-velocity.x)*blend;
    velocity.z += (target.y-velocity.z)*blend;
}

inline void Integrate(float dt, float time, SprayWaterStep& waterStep, bool finalSubstep)
{
    ShipWaterObservation::Scope timer(ShipWaterObservation::Stage::Integrate);
    if (g_game.shipSprayParticles.empty()) return;
    std::vector<ShipSprayParticle> children;
    children.reserve(16);
    const XMFLOAT2 wind = Normalize2D(g_game.windDirection, {0.0f, 1.0f});
    const float windStrength = Clamp01(g_game.windStrength * 0.76f + g_game.windGust * 0.46f);
    const float poseFraction = Clamp01((time-g_game.shipSplash.previousTime)/
        std::max(0.0001f,g_game.timeSeconds-g_game.shipSplash.previousTime));
    const auto shipWorld = HullPoseAt(poseFraction);
    const auto windContext = MakeSprayWindContext(shipWorld);
    const auto current = OceanCurrentAt(GameClockSeconds());
    for (auto& p : g_game.shipSprayParticles)
    {
        ShipWaterObservation::Add(ShipWaterObservation::Counter::ParticleVisits);
        if(static_cast<size_t>(p.kind)<=static_cast<size_t>(ShipSprayKind::Mist))
            ShipWaterObservation::Add(static_cast<ShipWaterObservation::Counter>(static_cast<size_t>(ShipWaterObservation::Counter::Sheets)+static_cast<size_t>(p.kind)));
        const float step = p.age < 0.0f ? std::max(0.0f, dt + p.age) : dt;
        p.age = std::max(0.0f, p.age) + step;
        if (step <= 0.0f) continue;
        if (p.landed)
        {
            p.landedAge += step;
            // A landed particle has fixed XZ and no further impacts. Only the
            // surviving end-of-frame pose is consumed by the renderer.
            if ((finalSubstep && p.landedAge < p.landedDuration) || !OceanQuery::Active() ||
                ExplosionWaterQuery::HasWaves() || NavalSalvoProbe::enabled)
                p.position.y = waterStep.Physical(p.position.x, p.position.z) + 0.012f;
            continue;
        }
        const XMFLOAT3 previous = p.position;
        const float air = p.kind == ShipSprayKind::Mist ? 1.0f : (p.kind == ShipSprayKind::Droplet ? 0.55f : 0.18f);
        const float drag = p.surfaceMist ? 0.75f : p.kind == ShipSprayKind::Mist ? 1.8f : 0.38f;
        const float damping = std::exp(-drag * step);
        const float shelter = HullWindExposure(p.position,windContext);
        const float baseExposure = 1.0f-windContext.strength*(1.0f-shelter);
        const float currentX = p.surfaceMist ? current.x : 0.0f, currentZ = p.surfaceMist ? current.y : 0.0f;
        p.velocity.x = currentX + (p.velocity.x - currentX) * damping + wind.x * windStrength * air * step * 1.6f * baseExposure;
        p.velocity.z = currentZ + (p.velocity.z - currentZ) * damping + wind.y * windStrength * air * step * 1.6f * baseExposure;
        ApplyStrongSprayWind(p.velocity,p.position,p.kind,p.width,p.age,p.detachTime,step,time,windContext,shelter);
        const float gravity = p.kind == ShipSprayKind::Mist ? 1.2f : 9.81f;
        p.position.x += p.velocity.x * step;
        p.position.z += p.velocity.z * step;
        p.position.y += p.velocity.y * step - 0.5f * gravity * step * step;
        p.velocity.y -= gravity * step;
        constexpr float landingGraceSeconds = 0.055f;
        const bool shipMist = ShipMist(p);
        // A new airborne fragment has a 55 ms landing grace period. Its
        // trajectory was integrated above. Until a tear is due, neither the
        // hull nor the rendered pose needs the water height during this period.
        if (p.age <= landingGraceSeconds && !shipMist && OceanQuery::Active() &&
            !ExplosionWaterQuery::HasWaves() && !NavalSalvoProbe::enabled &&
            !(p.kind == ShipSprayKind::Sheet && p.nextShedAge > 0.0f && p.age >= p.nextShedAge))
            continue;
        const float water = waterStep.Physical(p.position.x, p.position.z);
        if (shipMist)
        {
            if (p.surfaceMist)
            {
                // Low entrained mist follows the local moving surface, not
                // absolute sea level or the hull. It never submits a wake.
                p.position.y = water + p.mistSurfaceOffset;
                p.velocity.y = 0.0f;
                p.mistSurfaceBlend = std::min(1.0f, p.mistSurfaceBlend + step / 0.25f);
            }
            const float altitude = std::max(0.0f, p.position.y - water);
            const float loss = 0.20f + 4.80f * SmoothStep01((altitude - 0.30f) / 1.10f);
            p.mistOpacity *= std::exp(-loss * step);
            if (ShipWake::WetAt({p.position.x, p.position.z}) <= 0.0f) p.mistOpacity = 0.0f;
            if (p.surfaceMist) continue;
        }
        // position is the sheet's root, not its mass centre. Testing the root
        // alone would destroy low cruise sheets before their rim can tear off.
        const float collisionHeight = p.kind == ShipSprayKind::Sheet ? p.height * 0.42f
            : (p.kind == ShipSprayKind::Stream ? p.height * 0.20f : 0.0f);
        const float gap1 = p.position.y + collisionHeight - water;
        const bool landingDue = p.age > landingGraceSeconds && gap1 <= 0.0f;
        // Keep this query before shedding, but only when landing can use it.
        const float gap0 = landingDue
            ? previous.y + collisionHeight - ShipPhysicsWaveHeightAt(previous.x, previous.z, time - step)
            : 0.0f;
        if (BowWhitewater(p.origin) && p.kind == ShipSprayKind::Sheet &&
            p.nextShedAge > 0.0f && p.age >= p.nextShedAge && gap1 > 0.025f)
        {
            // Tear while the rim is still airborne, before the root re-enters.
            // A submerged/cancelled sheet never spawns fragments after landing.
            Shed(p, children, time);
            p.nextShedAge = p.nextShedAge < 0.12f ? 0.20f : 0.0f;
        }
        if (landingDue && gap1 < gap0)
        {
            // The water may rise into an upward-moving particle. Test relative
            // separation, not velocity.y < 0. Interpolate the crossing footprint.
            const float hit = gap0 > 0.0f ? Clamp01(gap0 / std::max(0.000001f, gap0 - gap1)) : 0.0f;
            p.position = Lerp(previous, p.position, hit);
            p.position.y = waterStep.Physical(p.position.x, p.position.z) + 0.012f;
            if (shipMist)
            {
                // A returning cloud joins the low band without restoring
                // density, extending its birth lifetime or depositing foam.
                ShipWaterObservation::Add(ShipWaterObservation::Counter::MistLandings);
                p.surfaceMist = true;
                p.mistSurfaceOffset = 0.06f;
                p.mistSurfaceBlend = 0.0f;
                p.position.y += p.mistSurfaceOffset - 0.012f;
                p.velocity.y = 0.0f;
                continue;
            }
            p.landed = true;
            p.landedAge = (1.0f - hit) * step;
            ++g_game.shipSplash.landings;
            ShipWaterObservation::Add(ShipWaterObservation::Counter::Landings);
            if (p.kind==ShipSprayKind::Droplet && WaterStyleEvents::InkActive() &&
                ShipWake::WetAt({p.position.x,p.position.z})>0)
                WaterStyleEvents::AddInkDrop(p.position,p.width*1.35f,.40f+p.intensity*.42f);
            if (!p.deposited && p.depositMode != ShipSprayDepositMode::None && g_game.debugShipSplashDeposit &&
                ShipWake::WetAt({p.position.x, p.position.z}) > 0.0f)
            {
                const bool drop = p.depositMode == ShipSprayDepositMode::Droplet;
                AddWaterWake(drop ? WaterWakeKind::DropletLanding : WaterWakeKind::SideContact,
                    p.position, std::atan2(p.velocity.x, p.velocity.z), 0.70f,
                    drop ? 0.03f + p.intensity * 0.025f : 0.045f + p.intensity * 0.045f,
                    drop ? p.width * 2.0f : std::min(0.52f, p.width * 0.24f),
                    drop ? p.width * 3.0f : 0.35f + p.intensity * 0.32f);
                ++g_game.shipSplash.wakeReturns;
            }
            p.deposited = true;
            continue;
        }
        // Two authored tear phases, no recursive sheets and no population cap.
        if (!BowWhitewater(p.origin) && p.kind == ShipSprayKind::Sheet && p.nextShedAge > 0.0f && p.age >= p.nextShedAge)
        {
            Shed(p, children, time);
            p.nextShedAge = p.nextShedAge < 0.20f ? 0.27f : 0.0f;
        }
    }
    for (auto& p : children) Push(p);
    auto& particles = g_game.shipSprayParticles;
    const auto beforeExpiry=particles.size();
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const ShipSprayParticle& p)
    {
        return (ShipMist(p) && p.mistOpacity < 0.015f) ||
            (p.landed ? p.landedAge >= p.landedDuration : p.age >= p.duration);
    }), particles.end());
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Expired,beforeExpiry-particles.size());
    g_game.shipSplash.peakParticles = std::max(g_game.shipSplash.peakParticles, particles.size());
}

inline void Advance(float dt)
{
    ShipWaterObservation::Scope timer(ShipWaterObservation::Stage::Splash);
    if (!Supported() || !g_game.shipWaterInteraction.valid || !g_game.debugShipSprayEnabled)
    {
        Reset();
        return;
    }
    if (dt <= 0.0f || g_game.pauseMenuOpen) return;
    auto& state = g_game.shipSplash;
    if(OceanQuery::Active()){
        OceanQuery::BeginFrame();
        if(oceanEpoch!=OceanQuery::epoch){state.initialized=false;state.contacts={};oceanEpoch=OceanQuery::epoch;}
    }
    const auto contacts = Contacts();
    const float now = g_game.timeSeconds;
    const float moved = std::hypot(g_game.shipPosition.x - state.previousShipPosition.x,
        g_game.shipPosition.z - state.previousShipPosition.z);
    if (!state.initialized || now < state.previousTime || state.previousHullHash != ShipWake::state.hullHash ||
        std::abs(now - state.previousTime - dt) > std::max(0.10f, dt) ||
        moved > std::max(8.0f, ShipVelocityMagnitude() * dt * 3.0f))
    {
        const bool preview = state.previewRequested;
        const bool entryPreview = state.entryPreviewActive;
        Reset();
        state.initialized = true;
        state.previewRequested = preview;
        state.entryPreviewActive = entryPreview;
        state.previousShipPosition = g_game.shipPosition;
        state.previousYaw = g_game.shipYaw;
        const auto currentPose = CurrentShipVisualPose();
        state.previousSplashPose = {currentPose.bob, currentPose.pitch, currentPose.roll};
        state.previousTime = now - dt;
        state.previousHullHash = ShipWake::state.hullHash;
        for (size_t i = 0; i < contacts.size(); ++i)
        {
            state.contacts[i].position = contacts[i].worldPosition;
            float fraction;
            DetectEntry(state.contacts[i], contacts[i].immersion, dt, fraction);
        }
    }
    g_game.shipSprayLodLevel = g_game.debugOceanQuality;
    g_game.shipSprayLodBudget = -1; // dynamic; never interpreted as a hard cap
    state.cameraImpactCooldown = std::max(0.0f,state.cameraImpactCooldown-dt);
    float cameraImpactEnergy = 0.0f;
    const auto previousContacts = state.contacts;
    const float yawChange = WrapAngle(g_game.shipYaw - state.previousYaw);
    const int steps = std::max(1, static_cast<int>(std::ceil(dt / kStep)));
    const float step = dt / static_cast<float>(steps);
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Steps,steps);
    ShipWaterObservation::Add(ShipWaterObservation::Counter::Contacts,12ull*steps);
    const auto current = OceanCurrentAt(GameClockSeconds());
    for (int substep = 0; substep < steps; ++substep)
    {
        const float t = static_cast<float>(substep + 1) / steps;
        const float time = substep + 1 == steps ? now : now - dt + step * (substep + 1);
        SprayWaterStep waterStep(time);
        const float yaw = state.previousYaw + yawChange * t;
        const auto forward = ShipForward(yaw);
        const auto right = ShipRight(yaw);
        for (int i = 0; i < 12; ++i)
        {
            auto& history = state.contacts[i];
            const XMFLOAT3 point = Lerp(previousContacts[i].position, contacts[i].worldPosition, t);
            const XMFLOAT3 velocity{
                (contacts[i].worldPosition.x - previousContacts[i].position.x) / dt,
                (contacts[i].worldPosition.y - previousContacts[i].position.y) / dt,
                (contacts[i].worldPosition.z - previousContacts[i].position.z) / dt};
            const float water = waterStep.Physical(point.x, point.z);
            const float depth = water - point.y;
            const XMFLOAT3 previousPoint = history.position;
            const float previousDepth = history.depth;
            float hitFraction;
            const bool entry = DetectEntry(history, depth, step, hitFraction);
            const bool sideRisingWave = i >= 2 && i < 10 && history.cooldown <= 0.0f &&
                depth >= 0.24f && previousDepth < 0.24f && history.closingSpeed > 0.7f;
            if (sideRisingWave && !entry)
                hitFraction = Clamp01((0.24f - previousDepth) / std::max(0.000001f, depth - previousDepth));
            if ((entry || sideRisingWave) && i < 10)
            {
                // Aggregate real bow re-entry only, never cruise spray,
                // synthetic art previews, runoff or secondary droplets.
                if (i < 2 && ShipWake::WetAt({point.x,point.z}) > 0)
                    cameraImpactEnergy = std::max(cameraImpactEnergy,
                        SmoothStep01((history.closingSpeed-0.18f)/3.20f));
                EmitImpact(Lerp(previousPoint, point, hitFraction), velocity, yaw, i, history.closingSpeed,
                    time - step * (1.0f - hitFraction), hitFraction * step, t - (1.0f - hitFraction) / steps);
                history.cooldown = 0.30f;
            }
            history.position = point;
            const float vx = velocity.x - current.x, vz = velocity.z - current.y;
            const float forwardSpeed = vx * forward.x + vz * forward.z;
            const float side = (i & 1) ? 1.0f : -1.0f;
            const float sideways = std::max(0.0f, (vx * right.x + vz * right.z) * side);
            const float speed = i < 2 ? std::max(0.0f, forwardSpeed)
                : (i >= 10 ? std::max(0.0f, -forwardSpeed) : std::abs(forwardSpeed) * 0.55f + sideways);
            const float wet = SmoothStep01((depth + 0.025f) / 0.15f);
            float energy = wet * SmoothStep01((speed - 0.30f) / 4.5f);
            XMFLOAT3 emissionPoint = point, emissionVelocity = velocity;
            BowCruiseFlow bowFlow;
            if (i < 2)
            {
                BowWaterlineContact contact;
                if (ResolveBowWaterline(contact, side, time, HullPoseAt(t), t, false, &waterStep))
                {
                    emissionPoint = contact.position;
                    emissionVelocity = contact.velocity;
                    bowFlow = ResolveBowCruiseFlow(contact, side, forward, current);
                    energy = bowFlow.energy;
                }
                else energy = 0.0f;
            }
            const float rateScale = g_game.debugOceanQuality == kOceanQualityHigh ? 1.0f
                : (g_game.debugOceanQuality == kOceanQualityMedium ? 0.72f : 0.45f);
            if (energy > (i < 2 ? 0.0f : 0.015f) && ShipWake::WetAt({emissionPoint.x, emissionPoint.z}) > 0.0f)
            {
                // The bow continually feeds a thin lip while moving through water.
                // Wave pressure changes parcel size and lift independently of cadence.
                if (i < 2)
                {
                    const float feed = SmoothStep01(bowFlow.speed01 / 0.14f) * SmoothStep01(energy / 0.045f);
                    const float rate = (5.0f + bowFlow.speed01 * 5.0f) * (0.60f + 0.40f * rateScale);
                    history.emission += step * feed * rate;
                }
                else history.emission += step * energy * 4.0f * rateScale;
                while (history.emission >= 1.0f)
                {
                    // Independent small spacing variation breaks the paired,
                    // metronomic fans without adding unbounded extra sources.
                    history.emission -= i < 2 ? 0.80f + Random() * 0.40f : 1.0f;
                    // The root and pose belong to the end of this substep.
                    EmitCruise(emissionPoint, emissionVelocity, yaw, i, energy, bowFlow, current, time, t, step);
                }
            }
            else history.emission = 0.0f; // no delayed burst when re-entering water
        }
        if (state.previewRequested)
        {
            // Repeatable ART preview only; deliberately not an automatic test
            // of buoyancy or the contact detector and never a physics impulse.
            state.seed = 0x51A5u;
            for (int i = 0; i < 2; ++i)
                EmitImpact(contacts[i].worldPosition, {g_game.shipVelocity.x, 0.0f, g_game.shipVelocity.y},
                    g_game.shipYaw, i, 2.0f, time);
            state.previewRequested = false;
        }
        if (state.entryPreviewActive)
        {
            // A user-started synthetic probe crosses the old .02/.10 gap over
            // many frames, then remains submerged. Uses the production detector
            // without moving the ship or changing the real ocean.
            auto& probe = state.entryPreview;
            if (!probe.initialized)
            {
                float fraction;
                DetectEntry(probe, -0.25f, step, fraction);
            }
            state.entryPreviewTime += step;
            const float depth = std::min(0.30f, -0.25f + state.entryPreviewTime * 0.50f);
            float fraction;
            if (DetectEntry(probe, depth, step, fraction))
            {
                ++state.entryPreviewEvents;
                state.seed = 0x51A5u;
                EmitImpact(contacts[0].worldPosition, {}, yaw, 0, probe.closingSpeed,
                    time - step * (1.0f - fraction), fraction * step, t - (1.0f - fraction) / steps);
            }
            if (state.entryPreviewTime >= 1.6f) state.entryPreviewActive = false;
        }
        Integrate(step, time, waterStep, substep + 1 == steps);
    }
    const bool aboard = g_game.mode == PlayerMode::ShipSteering || g_game.mode == PlayerMode::DeckWalk;
    const bool modal = g_game.inventoryOpen || g_game.narrative.open || g_game.shopOpen ||
        g_game.lootContainerOpen || g_game.saveMenuOpen || g_game.pauseMenuOpen || g_game.questBoard.open;
    if (cameraImpactEnergy > 0.12f && state.cameraImpactCooldown <= 0.0f && aboard &&
        g_game.flow == GameFlow::Playing && !modal)
    {
        // Keep combat/recoil feedback authoritative. Nearby contact points
        // may not stack or restart the same wave's short camera response.
        if (g_game.cameraImpulse.remaining <= 0.0f || g_game.cameraImpulse.kind == CameraImpulseKind::ShipWaterImpact)
        {
            const float strength = SmoothStep01((cameraImpactEnergy-0.12f)/0.88f);
            TriggerCameraImpulse(CameraImpulseKind::ShipWaterImpact,
                0.008f+strength*0.018f,18.0f,0.30f+strength*0.06f);
            state.cameraImpactCooldown = 0.42f;
        }
    }
    state.previousShipPosition = g_game.shipPosition;
    state.previousYaw = g_game.shipYaw;
    state.previousTime = now;
    const auto currentPose = CurrentShipVisualPose();
    state.previousSplashPose = {currentPose.bob, currentPose.pitch, currentPose.roll};
}
} // namespace ShipSplash
