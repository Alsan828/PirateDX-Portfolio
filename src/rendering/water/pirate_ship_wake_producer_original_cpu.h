#pragma once
// Included INSIDE the original ShipWake namespace, after same State/common hooks.
// Original shared history and hull/water contact math; island masking is intentionally omitted.
inline Pose PlayerPose();
inline Pose EnemyPose(const ShipBattleEnemyShip& enemy);
struct ShipWakeProducerDefaultSourcesOriginalCpu
{
    GameState& WriterState() const {return g_game;}
    State& History() const {return state;}
    bool Supported() const {return ::ShipWake::Supported();}
    float BornPhysicsHeight(float x,float z,float time) const
    {return ::ShipPhysicsWaveHeightAt(x,z,time);}
    float GameClockSeconds() const {return ::GameClockSeconds();}
    XMFLOAT2 OceanCurrentAt(float time) const {return ::OceanCurrentAt(time);}
    Pose PlayerPose() const {return ::ShipWake::PlayerPose();}
    Pose EnemyPose(const ShipBattleEnemyShip& enemy) const {return ::ShipWake::EnemyPose(enemy);}
    void DepositInkStern(const XMFLOAT3& position,float width,float speed,float born) const
    {
        if(speed>.9f && WaterStyleEvents::InkActive())
            WaterStyleEvents::AddInkStern(position,width,speed*.14f,born);
    }
};
template<class Sources>
inline void EmitFoamSweepOriginalCpu(const Sources& sources,const Pose& pose, XMFLOAT2 velocity, float span,
    double born, XMFLOAT2 birthCurrent)
{
    GameState& originalState = sources.WriterState();
    State& originalHistory = sources.History();
    if (originalState.scene != SceneKind::WorldMap) return;
    const float speed = Length({velocity.x - originalHistory.current.x, velocity.y - originalHistory.current.y});
    if (speed <= 0.15f) return;
    const float stern = ShipHullStern(g_ownShipHullKind);
    const float bow = ShipHullBow(g_ownShipHullKind);
    const float length = bow - stern;
    constexpr int stations = 7;
    const float step = length / stations;
    const XMMATRIX rotation = HullRotation(pose);
    const XMMATRIX shipWorld = rotation * XMMatrixTranslation(pose.p.x,
        pose.p.y + pose.visual.x + ShipVisualFreeboardOffset(), pose.p.z);
    const XMMATRIX inverse = XMMatrixInverse(nullptr, shipWorld);
    const float time = originalState.timeSeconds + static_cast<float>(born - originalHistory.time);
    for (int i = 0; i < stations; ++i)
    {
        const float z = stern + (i + 0.5f) * step;
        const auto section = FixedShipSectionAtZ(z);
        XMFLOAT3 keel;
        XMStoreFloat3(&keel, XMVector3TransformCoord(XMVectorSet(0, section.bottom, z, 1), shipWorld));
        if (sources.BornPhysicsHeight(keel.x, keel.z, time) <= keel.y) continue;
        XMFLOAT3 center;
        XMStoreFloat3(&center, XMVector3TransformCoord(XMVectorSet(0, 0, z, 1), shipWorld));
        center.y = sources.BornPhysicsHeight(center.x, center.z, time);
        XMFLOAT3 local;
        XMStoreFloat3(&local, XMVector3TransformCoord(XMLoadFloat3(&center), inverse));
        if (local.y <= section.bottom) continue;
        const float width = FixedShipHullHalfWidthAtHeight(z, local.y);
        if (width <= 0.08f) continue;
        XMStoreFloat3(&center, XMVector3TransformCoord(XMVectorSet(0, local.y, z, 1), shipWorld));
        // Project the wet cross-section onto the sea; do not stamp a dry stem.
        XMFLOAT3 cross;
        XMStoreFloat3(&cross, XMVector3TransformNormal(XMVectorSet(width, 0, 0, 0), rotation));
        const float projectedWidth = std::hypot(cross.x, cross.z);
        Particle sweep;
        sweep.origin = {center.x - birthCurrent.x, center.z - birthCurrent.y};
        sweep.direction = HullTangent({0, 1}, pose, 0);
        sweep.born = born;
        sweep.life = 6.5f;
        sweep.radius = step * 0.90f;
        sweep.width = projectedWidth + 0.65f;
        sweep.energy = 5.0f * span * speed / std::max(length, 1.0f);
        sweep.aeration = Clamp01(speed / 4.5f); // sweep-only spreading speed/strength
        sweep.shear = projectedWidth / sweep.width;
        sweep.wavelength = -1.0f;
        // Independent deterministic carrier: preserve the wake's random stream.
        AppendParticle(originalHistory, sweep);
        if constexpr (std::is_same_v<Sources,ShipWakeProducerDefaultSourcesOriginalCpu>)
            if(i==0)sources.DepositInkStern(center,projectedWidth,speed,time);
    }
}

template<class Sources>
inline float HullContactWeightOriginalCpu(const Sources& sources,const XMFLOAT3& contact, uint32_t source, double born)
{
    GameState& originalState = sources.WriterState();
    State& originalHistory = sources.History();
    if (source != 0 || originalState.scene != SceneKind::WorldMap) return 1.0f;
    // Match the wave to the emission time, including intervals spanning frames.
    const float time = originalState.timeSeconds + static_cast<float>(born - originalHistory.time);
    const float water = sources.BornPhysicsHeight(contact.x, contact.z, time);
    return SmoothStep01((water - contact.y + 0.08f) / 0.38f);
}

// The authored waterline is a resting-shape outline, not a wetness sensor.
// Reconstruct the moving hull/water intersection once per source substep so
// pitching a transom above local Y=0 cannot interrupt an otherwise wet ship.
// These are temporary emission inputs; history and GPU layouts stay unchanged.
struct WetWakeContact
{
    XMFLOAT3 position{};
    XMFLOAT2 normal{};
    float immersion = 0;
};
struct WetWakeHull
{
    std::vector<Edge> edges;
    std::vector<WetWakeContact> contacts;
};

#include "pirate_ocean_interaction_v2_hull.h"

template<class Sources>
inline void BuildWetWakeHullOriginalCpu(const Sources& sources, const Pose& pose,
    double born, WetWakeHull& hull)
{
    hull.edges.clear(); hull.contacts.clear();
    const auto& game = sources.WriterState();
    const float time = game.timeSeconds + static_cast<float>(born - sources.History().time);
    const XMMATRIX world = HullRotation(pose) * XMMatrixTranslation(pose.p.x,
        pose.p.y + pose.visual.x + ShipVisualFreeboardOffset(), pose.p.z);
    struct Section
    {
        float z = 0, depth = 0;
        std::array<XMFLOAT3, 2> local{}, world{};
        bool wet = false;
    };
    const auto place = [&](float x, float y, float z)
    {
        XMFLOAT3 p;
        XMStoreFloat3(&p, XMVector3TransformCoord(XMVectorSet(x, y, z, 1), world));
        return p;
    };
    struct WetSeed
    {
        float depth = 0, y = 0, side = 0;
        bool keelWet = false;
    };
    const auto findWetSeed = [&](float z)
    {
        const auto section = FixedShipSectionAtZ(z);
        const auto keel = place(0, section.bottom, z);
        WetSeed seed{sources.BornPhysicsHeight(keel.x, keel.z, time) - keel.y, section.bottom};
        seed.keelWet = seed.depth > 0;
        if (seed.depth >= 0.12f) return seed;
        const bool keelWet = seed.keelWet;
        // On a rolled ship a lower side can still be wet after the centreline
        // keel rises. Find a real wet bracket on that shell before declaring
        // the section airborne. Shallow keels also probe the side so crossing
        // zero keel depth cannot abruptly change a still-wet side's strength.
        for (float side : {-1.0f, 1.0f})
            for (float fraction : {0.04f, 0.12f, 0.28f, 0.50f, 0.75f})
            {
                const float y = section.bottom + (section.top - section.bottom) * fraction;
                const auto p = place(side * FixedShipHullHalfWidthAtHeight(z, y), y, z);
                const float depth = sources.BornPhysicsHeight(p.x, p.z, time) - p.y;
                if (depth > seed.depth) seed = {depth, y, side, keelWet};
            }
        return seed;
    };
    const auto sample = [&](float z)
    {
        const auto seed = findWetSeed(z);
        Section result; result.z = z; result.depth = seed.depth;
        if (result.depth <= 0) return result;
        result.wet = true;
        const auto section = FixedShipSectionAtZ(z);
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            const float side = seed.keelWet ? (sideIndex == 0 ? -1.0f : 1.0f) : seed.side;
            // With a dry keel, the wet interval has two boundaries on the
            // same low side. Solve both; do not mirror spray across a dry side.
            const bool lowerBoundary = !seed.keelWet && sideIndex == (side > 0 ? 0 : 1);
            if (lowerBoundary)
            {
                float dry = section.bottom, wet = seed.y;
                for (int iteration = 0; iteration < 6; ++iteration)
                {
                    const float y = (dry + wet) * 0.5f;
                    const auto p = place(side * FixedShipHullHalfWidthAtHeight(z, y), y, z);
                    if (p.y < sources.BornPhysicsHeight(p.x, p.z, time)) wet = y;
                    else dry = y;
                }
                const float x = side * FixedShipHullHalfWidthAtHeight(z, wet);
                result.local[sideIndex] = {x, wet, z};
                result.world[sideIndex] = place(x, wet, z);
                continue;
            }
            float low = seed.keelWet ? section.bottom : seed.y, high = section.top;
            const float railX = side * FixedShipHullHalfWidthAtHeight(z, high);
            auto rail = place(railX, high, z);
            const float railWater = sources.BornPhysicsHeight(rail.x, rail.z, time);
            if (rail.y <= railWater)
            {
                // An overwashed section still displaces water. It has no
                // exposed shell intersection: use its projected footprint
                // for surface wake pressure/foam, never an airborne spray root.
                result.local[sideIndex] = {railX, high, z};
                rail.y = railWater;
                result.world[sideIndex] = rail;
                continue;
            }
            // Six bisections are ample for a foam footprint of >=30 cm.
            // Full wave queries retain the same birth time as the source.
            for (int iteration = 0; iteration < 6; ++iteration)
            {
                const float y = (low + high) * 0.5f;
                const auto p = place(side * FixedShipHullHalfWidthAtHeight(z, y), y, z);
                if (p.y > sources.BornPhysicsHeight(p.x, p.z, time)) high = y;
                else low = y;
            }
            // Use the wet bracket so numerical tolerance never invents an
            // airborne emitter or toggles a just-touching keel on and off.
            const float x = side * FixedShipHullHalfWidthAtHeight(z, low);
            result.local[sideIndex] = {x, low, z};
            result.world[sideIndex] = place(x, low, z);
        }
        return result;
    };
    XMFLOAT3 hullUp;
    XMStoreFloat3(&hullUp, XMVector3TransformNormal(XMVectorSet(0, 1, 0, 0), world));
    const auto append = [&](XMFLOAT3 a, XMFLOAT3 b, XMFLOAT3 worldA,
        XMFLOAT3 worldB, float depth)
    {
        const XMFLOAT2 tangent{b.x - a.x, b.z - a.z};
        const XMFLOAT2 worldTangent{worldB.x - worldA.x, worldB.z - worldA.z};
        const float length = Length(worldTangent);
        if (length <= 0.005f) return;
        // Clockwise X/Z contour; its left normal points out of the hull.
        const XMFLOAT2 normal = Unit({-worldTangent.y, worldTangent.x});
        // Preserve the authored quiet-water drive (~0.114), rather than
        // multiplying every ordinary wake by 8.8 when real immersion is full.
        // Extra inundation can still strengthen the wake; local lift no longer
        // cancels that baseline while some shell remains submerged.
        const float restDrive = SmoothStep01(0.08f / 0.38f);
        const float nominalDepth = (a.y + b.y) * 0.5f * hullUp.y;
        const float drive = std::max(restDrive, SmoothStep01((nominalDepth + 0.08f) / 0.38f));
        hull.edges.push_back({{(a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f},
            Unit({-tangent.y, tangent.x}), length});
        hull.contacts.push_back({{(worldA.x + worldB.x) * 0.5f,
            (worldA.y + worldB.y) * 0.5f, (worldA.z + worldB.z) * 0.5f},
            normal, SmoothStep01(depth / 0.12f) * drive});
    };
    const auto connect = [&](const Section& aft, const Section& fore)
    {
        const float depth = (aft.depth + fore.depth) * 0.5f;
        append(aft.local[0], fore.local[0], aft.world[0], fore.world[0], depth);
        append(fore.local[1], aft.local[1], fore.world[1], aft.world[1], depth);
    };
    const auto cap = [&](const Section& section, bool stern)
    {
        const int a = stern ? 1 : 0, b = 1 - a;
        append(section.local[a], section.local[b], section.world[a], section.world[b], section.depth);
    };
    // Fixed, bounded source cost; no per-edge retry/search and no render-time
    // queries. Actual ship length scales station spacing for both hull types.
    constexpr int intervals = 16;
    const float stern = ShipHullStern(g_ownShipHullKind), bow = ShipHullBow(g_ownShipHullKind);
    Section previous = sample(stern);
    if (previous.wet) cap(previous, true);
    for (int i = 1; i <= intervals; ++i)
    {
        Section next = sample(stern + (bow - stern) * (static_cast<float>(i) / intervals));
        if (previous.wet && next.wet) connect(previous, next);
        else if (previous.wet != next.wet)
        {
            float wetZ = previous.wet ? previous.z : next.z;
            float dryZ = previous.wet ? next.z : previous.z;
            for (int iteration = 0; iteration < 5; ++iteration)
            {
                const float z = (wetZ + dryZ) * 0.5f;
                if (findWetSeed(z).depth > 0) wetZ = z; else dryZ = z;
            }
            const Section boundary = sample(wetZ);
            if (previous.wet) { connect(previous, boundary); cap(boundary, false); }
            else { cap(boundary, true); connect(boundary, next); }
        }
        previous = next;
    }
    if (previous.wet) cap(previous, false);
}

// All shell sections and bisections in this one contour share a birth time.
// Only the immutable ambient inputs and twelve direction/gain pairs are reused.
struct WetHullAmbientSources : ShipWakeProducerDefaultSourcesOriginalCpu
{
    explicit WetHullAmbientSources(const ShipWakeProducerDefaultSourcesOriginalCpu& sources, float time)
        : ShipWakeProducerDefaultSourcesOriginalCpu(sources), field(OceanQuery::AtTime(time)), directions(field) {}
    WetHullAmbientSources(const WetHullAmbientSources&) = delete;

    float BornPhysicsHeight(float x, float z, float time) const
    {
        const float h = OceanQuery::EvaluateHeight(field, {x, z}, time, &directions);
        return std::isfinite(h) ? h : OceanQuery::Math::WorldSeaBaseHeight;
    }
    const OceanQuery::Math field;
    mutable OceanQuery::Math::SpectrumDirections directions;
};

inline void BuildWetWakeHullOriginalCpu(const ShipWakeProducerDefaultSourcesOriginalCpu& sources,
    const Pose& pose, double born, WetWakeHull& hull)
{
    const float time = sources.WriterState().timeSeconds + static_cast<float>(born - sources.History().time);
    if (!std::isfinite(time) || !OceanQuery::Active() || ExplosionWaterQuery::HasWaves() || NavalSalvoProbe::enabled)
    {
        BuildWetWakeHullOriginalCpu<ShipWakeProducerDefaultSourcesOriginalCpu>(sources, pose, born, hull);
        return;
    }
    const WetHullAmbientSources samples(sources, time);
    BuildWetWakeHullOriginalCpu(samples, pose, born, hull);
}

struct SternFoamPiece
{
    Edge edge;
    Particle foam;
    float baseRadius = 0.45f;
};

inline void FlushSternFoam(std::vector<SternFoamPiece>& pieces, const Pose& pose,
    double born, XMFLOAT2 birthCurrent, bool resolvedWaterline = false)
{
    if (resolvedWaterline)
    {
        // The wet contour already consists of metre-scale continuous runs.
        // Their geometry is projected into world space; the legacy adjacency
        // merger below intentionally works only with the authored local edges.
        for (const auto& piece : pieces) Add(piece.foam, born, birthCurrent);
        pieces.clear();
        return;
    }
    // Merge wet, separating faces by geometric adjacency, not by vector order.
    // Only collinear touching faces belong to one transom run: recesses and
    // disconnected/airborne sections must not acquire a synthetic foam bridge.
    for (size_t i = 0; i < pieces.size(); ++i)
    {
        SternFoamPiece& run = pieces[i];
        bool extended = true;
        while (extended)
        {
            extended = false;
            for (size_t j = i + 1; j < pieces.size(); ++j)
            {
                const SternFoamPiece& next = pieces[j];
                const XMFLOAT2 normal = run.edge.normal;
                const XMFLOAT2 tangent{normal.y, -normal.x};
                const XMFLOAT2 delta{next.edge.p.x - run.edge.p.x, next.edge.p.y - run.edge.p.y};
                const float alignment = normal.x * next.edge.normal.x + normal.y * next.edge.normal.y;
                const float across = std::abs(delta.x * normal.x + delta.y * normal.y);
                const float along = std::abs(delta.x * tangent.x + delta.y * tangent.y);
                const float combinedLength = run.edge.length + next.edge.length;
                if (alignment < 0.9999f || across > 0.001f ||
                    std::abs(along - combinedLength * 0.5f) > 0.001f) continue;

                // All foam uses the same compact ellipse kernel. Integral mass
                // is proportional to energy * radius * width (pi/3 cancels).
                // Preserve that sum instead of repeating full density per cell.
                const float massA = run.foam.energy * run.foam.radius * run.foam.width;
                const float massB = next.foam.energy * next.foam.radius * next.foam.width;
                const float mass = massA + massB;
                const float blend = massB / std::max(mass, 0.000001f);
                run.edge.p = {
                    (run.edge.p.x * run.edge.length + next.edge.p.x * next.edge.length) / combinedLength,
                    (run.edge.p.y * run.edge.length + next.edge.p.y * next.edge.length) / combinedLength};
                run.edge.length = combinedLength;
                const auto point = HullPoint(run.edge, pose, run.foam.source);
                run.foam.origin = {point.x, point.z};
                run.foam.direction = Unit({
                    run.foam.direction.x + (next.foam.direction.x - run.foam.direction.x) * blend,
                    run.foam.direction.y + (next.foam.direction.y - run.foam.direction.y) * blend});
                run.foam.drift = {
                    run.foam.drift.x + (next.foam.drift.x - run.foam.drift.x) * blend,
                    run.foam.drift.y + (next.foam.drift.y - run.foam.drift.y) * blend};
                run.foam.aeration += (next.foam.aeration - run.foam.aeration) * blend;
                run.foam.shear += (next.foam.shear - run.foam.shear) * blend;
                // Project the run onto its flow axes. Oblique/reverse motion
                // still covers the real downstream edge instead of a fixed +Z
                // stripe. Retain each original patch's longitudinal support.
                const XMFLOAT2 worldTangent = HullTangent(tangent, pose, run.foam.source);
                const XMFLOAT2 cross{run.foam.direction.y, -run.foam.direction.x};
                const float alongProjection = std::abs(worldTangent.x * run.foam.direction.x + worldTangent.y * run.foam.direction.y);
                const float acrossProjection = std::abs(worldTangent.x * cross.x + worldTangent.y * cross.y);
                run.baseRadius = std::max(run.baseRadius, next.baseRadius);
                run.foam.radius = run.baseRadius + combinedLength * 0.5f * alongProjection;
                run.foam.width = std::max(0.30f, combinedLength * 0.55f * acrossProjection);
                run.foam.energy = mass / (run.foam.radius * run.foam.width);
                pieces.erase(pieces.begin() + j);
                extended = true;
                break;
            }
        }
        Add(run.foam, born, birthCurrent);
    }
    pieces.clear();
}

template<class Sources>
inline void EmitEdgeOriginalCpu(const Sources& sources,const Edge& edge, const Pose& pose, XMFLOAT2 velocity,
    float angularVelocity, float span, double born, XMFLOAT2 birthCurrent, uint32_t source, bool waveTick,
    std::vector<SternFoamPiece>& sternFoam, const WetWakeContact* wetContact = nullptr)
{
    GameState& originalState = sources.WriterState();
    State& originalHistory = sources.History();
    if (!originalState.debugShipWakeEmissionEnabled) return; // EMIT
    const XMFLOAT3 contact = wetContact ? wetContact->position : HullPoint(edge, pose, source);
    const XMFLOAT2 local{contact.x - pose.p.x, contact.z - pose.p.z};
    const XMFLOAT2 normal = wetContact ? wetContact->normal : HullNormal(edge, pose, source);
    const XMFLOAT2 position{contact.x, contact.z};
    const XMFLOAT2 relative{velocity.x - originalHistory.current.x + angularVelocity * local.y,
        velocity.y - originalHistory.current.y - angularVelocity * local.x};
    const float speed = Length(relative);
    const XMFLOAT2 direction = Unit(relative);
    const float normalSpeed = relative.x * normal.x + relative.y * normal.y;
    const float tangentSpeed = std::sqrt(std::max(0.0f, speed * speed - normalSpeed * normalSpeed));
    const float immersion = wetContact ? wetContact->immersion : HullContactWeightOriginalCpu(sources,contact, source, born);
    const float moving = SmoothStep01((speed - 0.18f) / 0.65f) * immersion;
    if (moving <= 0) return;
    const float bow = std::max(0.0f, normalSpeed);
    const float stern = std::max(0.0f, -normalSpeed);
    // Distributed separation on the actual transom, not a synthetic propeller.
    const float shear = tangentSpeed / std::max(speed, 0.01f);
    const float activity = (0.055f * bow + 0.10f * stern + 0.025f * tangentSpeed) * moving;
    Particle foam;
    foam.origin = position;
    foam.direction = direction;
    foam.drift = {normal.x * (0.12f + stern * 0.035f) - relative.x * 0.045f,
        normal.y * (0.12f + stern * 0.035f) - relative.y * 0.045f};
    foam.radius = 0.45f + speed * span * 0.65f;
    foam.width = std::max(0.30f, edge.length * 0.55f);
    foam.energy = activity * span * edge.length / (foam.radius * foam.width);
    foam.aeration = std::min(0.9f, 0.15f + stern * 0.06f + bow * 0.025f);
    foam.shear = shear;
    foam.source = source;
    if (stern > speed * 0.10f)
        sternFoam.push_back({edge, foam, foam.radius});
    else
        Add(foam, born, birthCurrent);

    if (!waveTick || std::abs(normalSpeed) < 0.15f) return;
    // Deep-water stationary-pressure condition: omega = k.U. Each direction
    // gets its own wavelength, so neither the phase speed nor wake angle is
    // locked to the old non-dispersive field's constant propagation speed.
    for (float side : {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f})
    {
        Particle wave;
        const XMFLOAT2 cross{direction.y, -direction.x};
        wave.direction = Unit({direction.x * 0.72f + cross.x * side * 0.69f,
            direction.y * 0.72f + cross.y * side * 0.69f});
        const float projected = std::max(0.4f, relative.x * wave.direction.x + relative.y * wave.direction.y);
        wave.wavelength = 2.0f * kPi * projected * projected / 9.81f;
        // Clamping lambda alone breaks omega = k.U: successive emissions then
        // cancel at cruise speed. Omit unresolved ripples, retain long waves.
        if (wave.wavelength < 1.0f) continue;
        wave.origin = position;
        wave.radius = wave.wavelength * 0.85f;
        wave.width = std::max(1.5f, edge.length * 1.5f);
        wave.energy = normalSpeed * moving * edge.length * 0.0010f;
        wave.phase = normalSpeed < 0 ? kPi : 0.0f;
        wave.energy = std::abs(wave.energy);
        wave.life = kWaveLifetime;
        wave.source = source;
        Add(wave, born, birthCurrent);
    }
}

template<class Sources>
inline void EmitSternRecoveryOriginalCpu(const Sources& sources,const Edge* edges, size_t count, const Pose& pose,
    XMFLOAT2 velocity, double born, XMFLOAT2 birthCurrent, uint32_t source,
    const WetWakeContact* wetContacts = nullptr)
{
    GameState& originalState = sources.WriterState();
    State& originalHistory = sources.History();
    if (!originalState.debugShipWakeEmissionEnabled) return;
    const XMFLOAT2 relative{velocity.x - originalHistory.current.x, velocity.y - originalHistory.current.y};
    const float speed = Length(relative);
    const float moving = SmoothStep01((speed - 0.65f) / 1.35f);
    if (moving <= 0) return;
    const XMFLOAT2 direction = Unit(relative);
    const XMFLOAT2 cross{direction.y, -direction.x};
    XMFLOAT2 center{};
    float weight = 0, beam = 0;
    XMFLOAT2 wetAnchor{};
    float anchorWeight = 0;
    // Integrate the downstream waterline, so grid subdivision does not change
    // wave strength. This also follows the actual downstream side in reverse.
    for (size_t i = 0; i < count; ++i)
    {
        const Edge& edge = edges[i];
        const XMFLOAT2 normal = wetContacts ? wetContacts[i].normal : HullNormal(edge, pose, source);
        const float facing = std::max(0.0f, -(normal.x * direction.x + normal.y * direction.y));
        if (facing <= 0) continue;
        const XMFLOAT3 hullPoint = wetContacts ? wetContacts[i].position : HullPoint(edge, pose, source);
        const XMFLOAT2 position{hullPoint.x, hullPoint.z};
        const float contactWeight = wetContacts ? wetContacts[i].immersion : HullContactWeightOriginalCpu(sources,hullPoint, source, born);
        const float projectedLength = edge.length * facing;
        const float w = projectedLength * contactWeight;
        if (wetContacts && w > anchorWeight)
        {
            anchorWeight = w;
            wetAnchor = position;
        }
        center.x += position.x * w; center.y += position.y * w;
        weight += w;
        beam += projectedLength;
    }
    if (weight <= 0.001f) return;
    center.x /= weight; center.y /= weight;
    if (wetContacts)
    {
        // Two separate immersed regions must not place their new source under
        // an airborne middle section merely because their centroids average
        // there. Keep the recovery crest anchored to a real wet trailing face.
        const float time = originalState.timeSeconds + static_cast<float>(born - originalHistory.time);
        const XMMATRIX world = HullRotation(pose) * XMMatrixTranslation(pose.p.x,
            pose.p.y + pose.visual.x + ShipVisualFreeboardOffset(), pose.p.z);
        XMFLOAT3 local;
        XMStoreFloat3(&local, XMVector3TransformCoord(XMVectorSet(center.x,
            sources.BornPhysicsHeight(center.x, center.y, time), center.y, 1), XMMatrixInverse(nullptr, world)));
        const auto section = FixedShipSectionAtZ(local.z);
        XMFLOAT3 keel;
        XMStoreFloat3(&keel, XMVector3TransformCoord(XMVectorSet(0, section.bottom, local.z, 1), world));
        if (sources.BornPhysicsHeight(keel.x, keel.z, time) <= keel.y) center = wetAnchor;
    }
    const float contact = std::clamp(weight / std::max(beam, 0.001f), 0.0f, 1.0f);
    const float amplitude = moving * contact * std::clamp(0.065f + speed * 0.022f, 0.08f, 0.30f);
    // Short recovery crests complement the broad pressure wake. Select lambda
    // first, then its stationary propagation angle, rather than forcing short
    // waves to travel parallel to a faster ship (which cancels the wave train).
    for (int band = 0; band < 2; ++band)
    {
        const float desired = std::clamp(2.8f + beam * 0.16f + speed * 0.22f, 3.2f, 8.0f) *
            (band == 0 ? 1.0f : 1.55f);
        const float wavelength = std::min(desired, 2.0f * kPi * speed * speed * 0.92f * 0.92f / 9.81f);
        if (wavelength < 1.8f) continue;
        const float phaseSpeed = std::sqrt(9.81f * wavelength / (2.0f * kPi));
        const float cosine = phaseSpeed / speed;
        const float sine = std::sqrt(std::max(0.0f, 1.0f - cosine * cosine));
        for (float side : {-1.0f, 1.0f})
        {
            Particle wave;
            wave.origin = center;
            wave.direction = {direction.x * cosine + cross.x * sine * side,
                direction.y * cosine + cross.y * sine * side};
            wave.wavelength = wavelength;
            wave.radius = wavelength * 1.6f;
            wave.width = std::max(beam * 0.8f, wavelength * 1.8f);
            // Normalize the overlapping quartic envelopes at the 5 Hz source
            // cadence. A larger hull/envelope must not multiply wave height.
            const float alongRate = (speed * cosine - phaseSpeed * 0.5f) / wave.radius;
            const float acrossRate = speed * sine / wave.width;
            const float residenceRate = std::sqrt(alongRate * alongRate + acrossRate * acrossRate);
            wave.energy = amplitude * (band == 0 ? 0.65f : 0.35f) * 0.5f *
                (6.0f * kSourceStep) * residenceRate * (15.0f / 16.0f);
            wave.phase = kPi; // stern depression followed by recovering crests
            wave.life = kWaveLifetime;
            wave.source = source;
            Add(wave, born, birthCurrent);
        }
    }
}

template<class Sources>
inline void AdvanceOriginalCpu(const Sources& sources,float dt)
{
    GameState& originalState = sources.WriterState();
    State& originalHistory = sources.History();
    if (!sources.Supported() || !originalState.debugShipWakeWaveFieldEnabled)
    {
        if (originalHistory.initialized)
        {
            const uint64_t rev = originalHistory.revision + 1;
            for(auto& pulse:originalState.beamWaterPulses)pulse.visual=false;
            originalHistory = {}; originalHistory.revision = rev;
            originalHistory.debugSerial = originalState.debugShipWakeWaveImpulseSerial;
        }
        return;
    }
    if (dt <= 0 || !std::isfinite(dt)) return;
    std::array<Pose, kMaxShipBattleEnemyShips + 1> poses{};
    poses[0] = sources.PlayerPose();
    for (size_t i = 0; i < originalState.enemyShips.size(); ++i) poses[i + 1] = sources.EnemyPose(originalState.enemyShips[i]);
    if (!originalHistory.initialized || originalHistory.scene != static_cast<int>(originalState.scene))
    {
        const uint64_t rev = originalHistory.revision + 1;
        const uint32_t debugSerial = originalHistory.debugSerial;
        for(auto& pulse:originalState.beamWaterPulses)pulse.visual=false;
        originalHistory = {}; originalHistory.revision = rev;
        originalHistory.debugSerial = debugSerial;
        originalHistory.previous = poses;
        originalHistory.emittedPose = poses;
        originalHistory.scene = static_cast<int>(originalState.scene);
        originalHistory.initialized = true;
    }
    const bool suppressStormTrails = StormTrailsSuppressed(originalState);
    if (suppressStormTrails)
    {
        const auto end = std::remove_if(originalHistory.particles.begin(), originalHistory.particles.end(),
            [](const Particle& particle) { return IsShipTrail(particle); });
        if (end != originalHistory.particles.end())
        {
            originalHistory.particles.erase(end, originalHistory.particles.end());
            ++originalHistory.revision;
        }
    }
    if (originalState.debugShipWakeMapFrozen || originalState.pauseMenuOpen)
    { originalHistory.previous = poses; originalHistory.emittedPose = poses; originalHistory.nextSource = originalHistory.time; return; }
    BuildHull();
    float hullRadius = 1.0f;
    for (const Edge& edge : originalHistory.hull)
        hullRadius = std::max(hullRadius, Length(edge.p) + edge.length * 0.5f);
    const double start = originalHistory.time;
    originalHistory.time += dt;
    originalHistory.current = originalState.scene == SceneKind::WorldMap ? sources.OceanCurrentAt(sources.GameClockSeconds()) : XMFLOAT2{0, 0};
    const XMFLOAT2 offsetStart = originalHistory.currentOffset;
    originalHistory.currentOffset.x += originalHistory.current.x * dt;
    originalHistory.currentOffset.y += originalHistory.current.y * dt;
    // Bound segment spacing by 0.2 m of translation + rotation at the hull.
    // Time is not truncated at low FPS; no waves/material are advanced by render.
    for (size_t source = 0; !suppressStormTrails && source < poses.size(); ++source)
    {
        const Pose& now = poses[source];
        const Pose& before = originalHistory.previous[source];
        if (!now.valid || !before.valid || now.identity != before.identity)
        { originalHistory.emittedPose[source] = now; continue; }
        const XMFLOAT2 travel{now.p.x - before.p.x, now.p.z - before.p.z};
        // Teleports are discontinuities, not a path to stamp across the ocean.
        if (Length(travel) > std::max(20.0f, dt * 160.0f))
        { originalHistory.emittedPose[source] = now; ++originalHistory.resets; continue; }
        double sample = originalHistory.nextSource;
        while (sample < originalHistory.time)
        {
            const double end = std::min(sample + kSourceStep, originalHistory.time);
            // Only complete fixed source intervals. Fractional interval is
            // represented by the next pose update; it is never deposited twice.
            if (sample + kSourceStep > originalHistory.time + 1.0e-8) break;
            const float t = Clamp01(static_cast<float>((sample + kSourceStep - start) / dt));
            const Pose endpoint = InterpolatePose(before, now, t);
            const Pose first = originalHistory.emittedPose[source];
            const XMFLOAT2 velocity{(endpoint.p.x - first.p.x) / kSourceStep, (endpoint.p.z - first.p.z) / kSourceStep};
            // F7 10x accelerates world traversal for development; it is not a
            // tenfold hydrodynamic speed. Deep-water wavelength scales with U^2,
            // so feeding the debug displacement velocity here expands a normal
            // wave packet roughly 100x and can exhaust the D3D11 sparse-tile array.
            // Keep source positions along the accelerated path, but author the
            // player's wake at the corresponding normal-speed fluid velocity.
            const float wakeVelocityScale = source == 0 && originalState.debugShipSpeed10x
                ? 1.0f / kDebugShipSpeedMultiplier
                : 1.0f;
            const XMFLOAT2 wakeVelocity{
                velocity.x * wakeVelocityScale,
                velocity.y * wakeVelocityScale};
            const float angular = WrapAngle(endpoint.yaw - first.yaw) / kSourceStep;
            originalHistory.emittedPose[source] = endpoint;
            const float birthDelta = static_cast<float>(sample + kSourceStep * 0.5 - start);
            const XMFLOAT2 birthCurrent{offsetStart.x + originalHistory.current.x * birthDelta, offsetStart.y + originalHistory.current.y * birthDelta};
            const uint64_t fixedTick = static_cast<uint64_t>(std::llround(sample / kSourceStep));
            const bool waveTick = fixedTick % 6 == 0;
            float sourceRadius = source == 0 ? hullRadius : 8.0f;
            const bool enemyWarship=source>0&&originalState.enemyShips[source-1].hullKind==ShipHullKind::Warship;
            if(enemyWarship)for(const auto& edge:WarshipHullEdges())
                sourceRadius=std::max(sourceRadius,Length(edge.p)+edge.length*.5f);
            const float tiltTravel = std::abs(endpoint.visual.y-first.visual.y) + std::abs(endpoint.visual.z-first.visual.z);
            const int subdivisions = std::max(1, static_cast<int>(std::ceil(
                ((Length(velocity) + std::abs(angular) * sourceRadius) * kSourceStep + tiltTravel * sourceRadius) / 0.2f)));
            std::vector<SternFoamPiece> sternFoam;
            sternFoam.reserve(source == 0 ? originalHistory.hull.size() : 4);
            WetWakeHull wetHull;
            for (int segment = 0; segment < subdivisions; ++segment)
            {
                const float span = kSourceStep / subdivisions;
                const float shift = (segment + 0.5f) * span - kSourceStep * 0.5f;
                const Pose subPose = InterpolatePose(first, endpoint, (segment + 0.5f) / subdivisions);
                const XMFLOAT2 subCurrent{birthCurrent.x + originalHistory.current.x * shift, birthCurrent.y + originalHistory.current.y * shift};
                if (source == 0)
                {
                    EmitFoamSweepOriginalCpu(sources,subPose, wakeVelocity, span,
                        sample + (segment + 0.5f) * span, subCurrent);
                    const bool resolveWaterline = originalState.scene == SceneKind::WorldMap;
                    const float contactSpeed = Length({wakeVelocity.x - originalHistory.current.x,
                        wakeVelocity.y - originalHistory.current.y}) + std::abs(angular) * sourceRadius;
                    wetHull.edges.clear(); wetHull.contacts.clear();
                    const bool interactionTick = std::is_same_v<Sources,ShipWakeProducerDefaultSourcesOriginalCpu> &&
                        resolveWaterline && waveTick && segment == 0 &&
                        OceanInteractionV2Controls::enabled && OceanInteractionV2Controls::shipSources &&
                        OceanInteractionV2::AcceptsShipInput();
                    if (resolveWaterline && (originalState.debugShipWakeEmissionEnabled || interactionTick) && contactSpeed > 0.18f)
                    {
                        wetHull.edges.reserve(40); wetHull.contacts.reserve(40);
                        BuildWetWakeHullOriginalCpu(sources, subPose,
                            sample + (segment + 0.5f) * span, wetHull);
                        if (interactionTick)
                            EmitOceanInteractionContacts(wetHull, subPose, wakeVelocity, originalHistory.current, angular, sample + .5f*span);
                    }
                    const auto& edges = resolveWaterline ? wetHull.edges : originalHistory.hull;
                    const auto* contacts = resolveWaterline ? wetHull.contacts.data() : nullptr;
                    for (size_t edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex)
                        EmitEdgeOriginalCpu(sources,edges[edgeIndex], subPose, wakeVelocity, angular, span,
                            sample + (segment + 0.5f) * span, subCurrent, 0, waveTick && segment == 0,
                            sternFoam, contacts ? &contacts[edgeIndex] : nullptr);
                    if (waveTick && segment == 0)
                        EmitSternRecoveryOriginalCpu(sources,edges.data(), edges.size(), subPose, wakeVelocity,
                            sample + (segment + 0.5f) * span, subCurrent, 0, contacts);
                }
                else if(enemyWarship)
                {
                    const auto& edges=WarshipHullEdges();
                    for(const auto& edge:edges)EmitEdgeOriginalCpu(sources,edge,subPose,velocity,angular,span,
                        sample+(segment+.5f)*span,subCurrent,static_cast<uint32_t>(source),waveTick&&segment==0,sternFoam);
                    if(waveTick&&segment==0)
                        EmitSternRecoveryOriginalCpu(sources,edges.data(),edges.size(),subPose,velocity,
                            sample+(segment+.5f)*span,subCurrent,static_cast<uint32_t>(source));
                }
                else
                {
                    const bool support = originalState.enemyShips[source - 1].role == EnemyShipRole::Support;
                    const float length = support ? 3.75f * 0.86f : 4.25f;
                    const float width = support ? 1.3f : 1.6f;
                    const Edge edges[] = {{{0, length}, {0, 1}, width * 2}, {{0, -length}, {0, -1}, width * 2},
                        {{-width, 0}, {-1, 0}, length * 2}, {{width, 0}, {1, 0}, length * 2}};
                    for (const Edge& edge : edges) EmitEdgeOriginalCpu(sources,edge, subPose, velocity, angular, span,
                        sample + (segment + 0.5f) * span, subCurrent, static_cast<uint32_t>(source), waveTick && segment == 0, sternFoam);
                    if (waveTick && segment == 0)
                        EmitSternRecoveryOriginalCpu(sources,edges, 4, subPose, velocity, sample + (segment + 0.5f) * span,
                            subCurrent, static_cast<uint32_t>(source));
                }
                FlushSternFoam(sternFoam, subPose, sample + (segment + 0.5f) * span, subCurrent,
                    source == 0 && originalState.scene == SceneKind::WorldMap);
            }
            sample = end;
        }
    }
    while (originalHistory.nextSource + kSourceStep <= originalHistory.time + 1.0e-8) { originalHistory.nextSource += kSourceStep; ++originalHistory.tick; }
    originalHistory.previous = poses;
    // No source-time or pose debt when ordinary weather/the comparison
    // switch restores emission. Keep other history and its clock advancing.
    if (suppressStormTrails) originalHistory.emittedPose = poses;
    // Creature resets may remove their packets separately. Derive the flags
    // from surviving particles during the existing expiry pass so water
    // queries stop scanning ordinary wakes after the last external wave dies.
    const bool checkWaveSources = originalHistory.mayContainForwardWaves;
    bool hasForwardWaves = false, hasExplosionFans = false;
    const auto expired = std::remove_if(originalHistory.particles.begin(), originalHistory.particles.end(), [&](const Particle& p)
    {
        if (originalHistory.time - p.born >= p.life) return true;
        if (checkWaveSources && ForwardWave::IsSource(p.source))
        {
            hasForwardWaves = true;
            if (p.source == ForwardWave::ExplosionSource && p.wavelength > 0 && p.radialSpeed == 0)
                hasExplosionFans = true;
        }
        return false;
    });
    originalHistory.particles.erase(expired, originalHistory.particles.end());
    originalHistory.mayContainForwardWaves = hasForwardWaves;
    originalHistory.mayContainExplosionFans = hasExplosionFans;
    originalHistory.explosionWaves.erase(std::remove_if(originalHistory.explosionWaves.begin(), originalHistory.explosionWaves.end(),
        [&originalHistory](const ExplosionWave& wave) { return originalHistory.time - wave.born >= wave.life; }), originalHistory.explosionWaves.end());
    ++originalHistory.revision;
}

template<class Sources>
inline void QueueRebuiltWakeImpactOriginalCpu(const Sources& sources,const WakeWaveImpulse& impulse)
{
    GameState& originalState = sources.WriterState();
    State& originalHistory = sources.History();
    using namespace ShipWake;
    if (!originalState.debugShipWakeWaveFieldEnabled ||
        (StormTrailsSuppressed(originalState) && IsShipTrailSource(impulse.source)) ||
        originalState.debugShipWakeMapFrozen || originalState.pauseMenuOpen || !sources.Supported()) return;
    Particle foam;
    foam.source = impulse.source;
    foam.origin = {(impulse.start.x + impulse.end.x) * 0.5f, (impulse.start.y + impulse.end.y) * 0.5f};
    foam.direction = Unit({impulse.end.x - impulse.start.x, impulse.end.y - impulse.start.y});
    foam.radius = std::max(0.3f, Length({impulse.end.x - impulse.start.x, impulse.end.y - impulse.start.y}) * 0.5f);
    foam.width = std::max(0.25f, impulse.radius);
    foam.energy = impulse.aeration * 0.14f;
    foam.aeration = impulse.aeration;
    foam.life = kImpactFoamLifetime;
    Add(foam, originalHistory.time, originalHistory.currentOffset);
    for (int i = 0; i < 8; ++i)
    {
        Particle wave = foam;
        wave.life = 7.0f; // impact waves retain their existing lifetime
        const float angle = 2.0f * kPi * i / 8;
        wave.direction = {std::sin(angle), std::cos(angle)};
        wave.wavelength = std::max(0.9f, impulse.radius * 3);
        wave.radius = wave.wavelength;
        wave.width = std::max(0.6f, impulse.radius);
        wave.energy = std::abs(impulse.heightImpulse) * 0.3f + std::abs(impulse.velocityImpulse) * 0.008f;
        wave.phase = impulse.heightImpulse < 0 ? kPi : 0;
        Add(wave, originalHistory.time, originalHistory.currentOffset);
    }
    ++originalHistory.impacts;
    ++originalHistory.revision;
}
