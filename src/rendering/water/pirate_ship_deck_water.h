#pragma once
#include "diagnostics/performance/pirate_rebuild_observation.h"
#include "pirate_render_surface_water_original_cpu.h"

namespace ShipDeckWater
{
inline XMFLOAT3 Transform(XMFLOAT3 p, const XMMATRIX& matrix)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result, XMVector3TransformCoord(XMLoadFloat3(&p), matrix));
    return result;
}

inline Flight LaunchFlight(XMFLOAT3 start, XMFLOAT3 end, float energy, float side,
    const XMMATRIX& shipWorld, const XMMATRIX& previousWorld, float dt)
{
    Flight flight{};
    flight.energy = energy;
    flight.side = side;
    flight.duration = 0.48f + energy * 0.16f;
    flight.start = Transform(start, shipWorld);
    const auto before = Transform(start, previousWorld);
    // Inherit the rail's linear and angular motion once, at emission.
    const auto drift = (XMLoadFloat3(&flight.start) - XMLoadFloat3(&before)) * (flight.duration / dt);
    const auto target = Transform(end, shipWorld);
    XMStoreFloat3(&flight.end, XMLoadFloat3(&target) + drift);
    auto orientation = shipWorld;
    orientation.r[3] = XMVectorSet(0,0,0,1);
    XMStoreFloat4x4(&flight.birthOrientation, orientation);
    return flight;
}

inline void InitializeGrid()
{
    float width = 0;
    for (const auto& row : ShipHullSections(g_ownShipHullKind)) width = std::max(width, row.halfWidth);
    const float stern=OwnShipIsWarship()?pirate::warship::kHullStern:pirate::fixed_ship::kHullStern;
    const float bow=OwnShipIsWarship()?pirate::warship::kHullBow:pirate::fixed_ship::kHullBow;
    state.grid = {-width, stern, width * 2 / (kColumns-1), (bow-stern)/(kRows-1)};
    for (int z = 0; z < kRows; ++z)
        for (int x = 0; x < kColumns; ++x)
        {
            const XMFLOAT3 local{(state.grid.x+x*state.grid.z)*kFixedShipAssetScale, 0,
                (state.grid.y+z*state.grid.w)*kFixedShipAssetScale};
            float height = 0;
            if (FixedShipLocalSupport(local, 10000.0f, height))
                state.cells[z*kColumns+x] = {0,0,height/kFixedShipAssetScale,1};
        }
}

inline void PaintFilm()
{
    for (auto& cell : state.cells) cell.x = 0;
    for (const auto& film : state.films)
    {
        const float radius = 0.52f + std::sqrt(film.age) * 0.15f;
        const float amount = film.energy * std::exp(-film.age * 0.40f) *
            (1 - SmoothStep01((film.age-0.8f)/3.2f));
        for (int z = 0; z < kRows; ++z)
            for (int x = 0; x < kColumns; ++x)
            {
                auto& cell = state.cells[z*kColumns+x];
                if (cell.w <= 0 || std::abs(cell.z*kFixedShipAssetScale-film.position.y) > 0.16f) continue;
                const float dx = (state.grid.x+x*state.grid.z)*kFixedShipAssetScale-film.position.x;
                const float dz = (state.grid.y+z*state.grid.w)*kFixedShipAssetScale-film.position.z;
                const float coverage = Clamp01(1-(dx*dx+dz*dz)/(radius*radius));
                cell.x = std::max(cell.x, amount * coverage * coverage);
                cell.y = std::max(cell.y, cell.x);
            }
    }
}

inline void AdvanceWater(float dt, const XMMATRIX& shipWorld)
{
    const XMMATRIX inverse = XMMatrixInverse(nullptr, shipWorld);
    XMFLOAT3 gravity;
    XMStoreFloat3(&gravity, XMVector3TransformNormal(XMVectorSet(0,-9.81f,0,0), inverse));
    const int steps = std::max(1, static_cast<int>(std::ceil(dt / 0.033f)));
    const float step = dt / steps;
    for (int i = 0; i < steps; ++i)
    {
        for (auto& film : state.films)
        {
            film.age += step;
            const float drag = std::exp(-step * 1.3f);
            film.velocity.x = film.velocity.x * drag + gravity.x * step * 0.12f;
            film.velocity.y = film.velocity.y * drag + gravity.z * step * 0.12f;
            const XMFLOAT3 next{film.position.x+film.velocity.x*step,film.position.y,
                film.position.z+film.velocity.y*step};
            float floor = 0;
            if (!FixedShipLocalSupport(next, film.position.y+0.10f, floor))
            {
                // Only a real outboard edge feeds runoff. Interior stair/deck
                // gaps must not teleport a puddle to the side of the ship.
                if (next.z >= ShipHullWaterlineSternZ() && next.z <= ShipHullWaterlineBowZ())
                {
                    const auto edge = FixedShipSectionAtZ(next.z);
                    if (std::abs(next.x) >= edge.halfWidth - 0.18f)
                    {
                        const float along = (next.z-ShipHullWaterlineSternZ()) /
                            std::max(0.01f,ShipHullWaterlineBowZ()-ShipHullWaterlineSternZ());
                        const int station = std::clamp(static_cast<int>(along*7),0,6);
                        auto& runoff = state.runoff[station*2+(next.x>0 ? 1 : 0)];
                        runoff.amount = Clamp01(runoff.amount + film.energy * std::exp(-film.age*0.40f)*0.55f);
                    }
                }
                film.age = 5;
            }
            else film.position = {next.x,floor,next.z};
        }
        state.films.erase(std::remove_if(state.films.begin(),state.films.end(),
            [](const Film& film) { return film.age >= 4; }),state.films.end());
        for (auto& flight : state.flights)
        {
            flight.age += step;
            if (flight.age >= flight.duration)
            {
                auto landing = Transform(flight.end, inverse);
                float deckY = 0;
                if (FixedShipLocalSupport(landing, landing.y + 0.40f, deckY) && std::abs(landing.y-deckY) <= 0.40f)
                {
                    landing.y = deckY;
                    state.films.push_back({landing, {-flight.side*(0.35f+flight.energy*0.25f),0}, 0,flight.energy});
                }
            }
        }
        state.flights.erase(std::remove_if(state.flights.begin(),state.flights.end(),
            [](const Flight& flight) { return flight.age >= flight.duration; }),state.flights.end());
    }
    for (auto& cell : state.cells) cell.y *= std::exp(-dt/32.0f);
    PaintFilm();
}

inline void UpdateRunoff(float dt, const XMMATRIX& shipWorld)
{
    for (auto& ripple : state.returnRipples)
    {
        ripple.age += dt;
        ripple.position.x += ShipWake::state.current.x*dt;
        ripple.position.z += ShipWake::state.current.y*dt;
    }
    state.returnRipples.erase(std::remove_if(state.returnRipples.begin(),state.returnRipples.end(),
        [](const ReturnRipple& ripple) { return ripple.age >= 0.55f+ripple.strength*0.25f; }),
        state.returnRipples.end());
    if (!state.drips.empty())
    {
        const XMMATRIX inverse = XMMatrixInverse(nullptr,shipWorld);
        const auto windContext = ShipSplash::MakeSprayWindContext(shipWorld);
        std::vector<Drip> secondaryDrops;
        // Detached drops retain ship motion at release, then fall in world space.
        const int steps = std::max(1,static_cast<int>(std::ceil(dt/0.033f)));
        const float step = dt/steps;
        for (auto& drip : state.drips)
            for (int i = 0; i < steps && drip.age < 1.8f; ++i)
            {
                const auto previous = drip.position;
                const float beforeGap = previous.y-CachedShipVisibleWaterHeightAt(previous.x,previous.z)-0.012f;
                drip.age += step;
                ShipSplash::ApplyStrongSprayWind(drip.velocity,drip.position,ShipSprayKind::Droplet,
                    drip.width,drip.age,0.04f,step,g_game.timeSeconds-dt+(i+1)*step,
                    windContext,ShipSplash::HullWindExposure(drip.position,windContext));
                drip.velocity.y -= 9.81f*step;
                drip.position.x += drip.velocity.x*step;
                drip.position.y += drip.velocity.y*step;
                drip.position.z += drip.velocity.z*step;
                // A widening plank below the release point can catch a drip. Let
                // it track the outside skin briefly instead of disappearing inside.
                XMFLOAT3 local = Transform(drip.position,inverse);
                if (local.z >= ShipHullWaterlineSternZ() && local.z <= ShipHullWaterlineBowZ())
                {
                    const auto section = FixedShipSectionAtZ(local.z);
                    if (local.y >= section.bottom && local.y <= section.top)
                    {
                        const float skin = FixedShipHullHalfWidthAtHeight(local.z,local.y)+0.035f;
                        if (local.x*drip.side < skin && local.x*drip.side > skin-0.16f)
                        {
                            local.x = drip.side*skin;
                            drip.position = Transform(local,shipWorld);
                        }
                    }
                }
                const float water = CachedShipVisibleWaterHeightAt(drip.position.x,drip.position.z);
                const float afterGap = drip.position.y-water-0.012f;
                if (afterGap <= 0)
                {
                    // One finite response per primary drop. Secondary droplets
                    // cannot recursively multiply either droplets or wake events.
                    if (!drip.secondary && beforeGap > 0 && drip.age > 0.035f)
                    {
                        const float hit = Clamp01(beforeGap/std::max(0.0001f,beforeGap-afterGap));
                        XMFLOAT3 contact{previous.x+(drip.position.x-previous.x)*hit,water,
                            previous.z+(drip.position.z-previous.z)*hit};
                        contact.y = CachedShipVisibleWaterHeightAt(contact.x,contact.z)+0.012f;
                        if (ShipWake::WetAt({contact.x,contact.z}) > 0)
                        {
                            const float closing = std::max(0.0f,(beforeGap-afterGap)/step);
                            const float energy = Clamp01((closing-0.25f)/4.0f)*Clamp01(drip.width/0.03f);
                            const float phase = std::sin(contact.x*1.31f+contact.z*2.17f)*kPi;
                            state.returnRipples.push_back({contact,0,energy,phase});
                            if (energy > 0.30f)
                                for (int child = 0; child < (energy > 0.70f ? 2 : 1); ++child)
                                {
                                    const float angle = phase+child*2.40f;
                                    Drip reboundDrop;
                                    reboundDrop.position = contact;
                                    reboundDrop.position.y += 0.025f;
                                    reboundDrop.velocity = {ShipWake::state.current.x+std::sin(angle)*(0.10f+energy*0.18f),
                                        0.24f+energy*0.40f,ShipWake::state.current.y+std::cos(angle)*(0.10f+energy*0.18f)};
                                    reboundDrop.width = 0.005f+energy*0.006f;
                                    reboundDrop.side = drip.side;
                                    reboundDrop.secondary = true;
                                    secondaryDrops.push_back(reboundDrop);
                                }
                        }
                    }
                    drip.age = 2;
                }
            }
        state.drips.erase(std::remove_if(state.drips.begin(),state.drips.end(),
            [](const Drip& drip) { return drip.age >= 1.8f; }),state.drips.end());
        state.drips.insert(state.drips.end(),secondaryDrops.begin(),secondaryDrops.end());
    }
    for (int index = 0; index < 14; ++index)
    {
        auto& runoff = state.runoff[index];
        const float side = (index&1) ? 1.0f : -1.0f;
        const float z = ShipHullWaterlineSternZ() +
            (ShipHullWaterlineBowZ()-ShipHullWaterlineSternZ())*((index/2)+0.5f)/7;
        const auto section = FixedShipSectionAtZ(z);
        XMFLOAT3 deck{side*std::max(0.0f,section.halfWidth-0.45f),0,z};
        if (!FixedShipLocalSupport(deck,10000.0f,deck.y)) { runoff = {}; continue; }
        const float y = std::max(section.bottom+0.15f,std::min(section.top-0.18f,deck.y-0.08f));
        runoff.local = {side*(FixedShipHullHalfWidthAtHeight(z,y)+0.04f),y,z};
        const auto world = Transform(runoff.local,shipWorld);
        if (ShipWake::WetAt({world.x,world.z}) <= 0) { runoff = {}; continue; }
        const float depth = CachedShipVisibleWaterHeightAt(world.x,world.z)-world.y;
        const bool wasInitialized = runoff.initialized;
        XMFLOAT3 motion{};
        if (wasInitialized)
            motion = {(world.x-runoff.previousWorld.x)/dt,(world.y-runoff.previousWorld.y)/dt,
                (world.z-runoff.previousWorld.z)/dt};
        runoff.previousWorld = world;
        runoff.initialized = true;
        runoff.exposed = depth < -0.09f;
        if (!wasInitialized)
        {
            runoff.cooldown = 0.12f + (index%5)*0.073f;
            continue; // loading into a wet sea does not manufacture a burst
        }
        if (depth > -0.01f) runoff.amount = Clamp01(runoff.amount + dt*0.80f);
        else runoff.amount = std::max(0.0f,runoff.amount-dt*0.065f);
        runoff.cooldown = std::max(0.0f,runoff.cooldown-dt);
        if (!runoff.exposed || runoff.amount <= 0.025f || runoff.cooldown > 0) continue;
        const float variation = 0.5f + 0.5f*std::sin(index*2.37f+runoff.sequence*2.39996f);
        ++runoff.sequence;
        XMFLOAT3 outward;
        XMStoreFloat3(&outward,XMVector3TransformNormal(XMVectorSet(side,0,0,0),shipWorld));
        Drip drip;
        drip.position = world;
        drip.velocity = {motion.x+outward.x*0.10f,motion.y-0.12f,motion.z+outward.z*0.10f};
        drip.width = 0.012f + runoff.amount*0.014f + variation*0.004f;
        drip.side = side;
        state.drips.push_back(drip);
        runoff.amount = std::max(0.0f,runoff.amount-0.055f);
        runoff.cooldown = 0.16f + (1-runoff.amount)*0.28f + variation*0.20f;
    }
}

inline void Update(float dt)
{
    if (g_game.scene != SceneKind::WorldMap || g_game.shipBattleActive || g_game.flow != GameFlow::Playing)
    { Reset(); return; }
    if (dt <= 0 || !std::isfinite(dt) || g_game.pauseMenuOpen) return;
    const float dx = g_game.shipPosition.x-state.previousPosition.x;
    const float dz = g_game.shipPosition.z-state.previousPosition.z;
    if (state.initialized && (g_game.timeSeconds < state.previousTime ||
        std::hypot(dx,dz) > std::max(20.0f,dt*160.0f))) Reset();
    const bool first = !state.initialized;
    if (first) InitializeGrid();
    const XMMATRIX shipWorld = ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    AdvanceWater(dt,shipWorld);
    for (int station = 0; station < 7; ++station)
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            const float side = sideIndex == 0 ? -1.0f : 1.0f;
            auto& probe = state.probes[station*2+sideIndex];
            const float z = OwnShipIsWarship()?ShipHullStern(g_ownShipHullKind)+
                (ShipHullBow(g_ownShipHullKind)-ShipHullStern(g_ownShipHullKind))*(station+.5f)/7:
                (pirate::fixed_ship::kHullStern+(pirate::fixed_ship::kHullBow-pirate::fixed_ship::kHullStern)*(station+0.5f)/7)*kFixedShipAssetScale;
            const auto section = FixedShipSectionAtZ(z);
            XMFLOAT3 end{side*std::max(0.0f,section.halfWidth-0.45f),0,z};
            if (!FixedShipLocalSupport(end,10000.0f,end.y)) { probe = {}; continue; }
            // Protect raised decks too: water must clear their rim, not a lower
            // hull section hidden underneath the quarterdeck.
            const XMFLOAT3 start{side*section.halfWidth,std::max(section.top,end.y+0.12f),z};
            const XMFLOAT3 rim = Transform(start,shipWorld);
            if (ShipWake::WetAt({rim.x,rim.z}) <= 0) { probe = {}; continue; }
            const float depth = CachedShipVisibleWaterHeightAt(rim.x,rim.z)-rim.y;
            const float rising = first ? 0 : std::clamp((depth-probe.depth)/dt,0.0f,3.0f);
            const float runup = std::min(0.24f,rising*rising/(2*9.81f)*0.55f);
            probe.cooldown = std::max(0.0f,probe.cooldown-dt);
            if (first) probe.armed = depth < -0.10f;
            else if (depth < -0.12f) probe.armed = true;
            if (!first && probe.armed && probe.cooldown <= 0 && depth+runup > 0.025f)
            {
                const float energy = Clamp01(0.40f+(depth+runup)*0.85f+rising*0.10f);
                state.flights.push_back(LaunchFlight(start, end, energy, side, shipWorld, XMLoadFloat4x4(&state.previousWorld), dt));
                ShipAudio::QueueImpact(rim,energy,station>=5,side);
                probe.armed = false; probe.cooldown = 1.1f;
            }
            probe.depth = depth;
        }
    UpdateRunoff(dt,shipWorld);
    XMStoreFloat4x4(&state.previousWorld, shipWorld);
    state.previousPosition = g_game.shipPosition;
    state.previousTime = g_game.timeSeconds;
    state.initialized = true;
}

// Tiny return rings span a fraction of a wave. Fit the water under the
// whole ring at nine positions, then check its error against two additional
// points. Larger rings and discontinuous water retain individual queries.
struct ReturnRippleSurface
{
    float samples[3][3]{};
    float extent = 0.0f;

    static float Interpolate(float a, float b, float c, float t)
    {
        return b + 0.5f*t*((c-a) + t*((c-b)+(a-b)));
    }

    float Height(float dx, float dz) const
    {
        const float x = dx / extent, z = dz / extent;
        return Interpolate(Interpolate(samples[0][0],samples[0][1],samples[0][2],x),
                           Interpolate(samples[1][0],samples[1][1],samples[1][2],x),
                           Interpolate(samples[2][0],samples[2][1],samples[2][2],x),z);
    }

    template<class Sample> bool Fit(float x, float z, float y, float radius, float tolerance, const Sample& sample)
    {
        extent = radius;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col)
                samples[row][col] = (row == 1 && col == 1) ? y :
                    sample(x+(col-1)*radius,z+(row-1)*radius);
        // Check between lattice nodes, in two different directions. Keep the
        // original surface around steep breaking waves or sharp local changes.
        for (int n = 0; n < 2; ++n) {
            const float dx = (n ? -0.79f : 0.61f)*radius;
            const float dz = (n ? 0.37f : -0.73f)*radius;
            if (!(std::abs(Height(dx,dz)-sample(x+dx,z+dz)) <= tolerance)) return false;
        }
        return true;
    }
};

// Local surface ripples have their own small mesh; never use the large-impact
// wake stamp or the old flat white ripple card. Pool buffers, not effect counts.
inline CpuMesh ReturnRippleGeometry(const ReturnRipple& ripple, XMFLOAT3& center)
{
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::WaterRippleGeometry);
    constexpr int segments = 32, bands = 4;
    CpuMesh mesh;
    mesh.vertices.reserve(segments*(bands+1));
    mesh.indices.reserve(segments*bands*6);
    const float life = Clamp01(ripple.age/(0.55f+ripple.strength*0.25f));
    const float radius = 0.025f+ripple.age*(0.12f+ripple.strength*0.14f);
    const float width = 0.012f+ripple.strength*0.013f+life*0.014f;
    const float height = (0.002f+ripple.strength*0.005f)*(1-life);
    center = ripple.position;
    center.y = CachedShipVisibleWaterHeightAt(center.x,center.z);
    const float extent = radius*1.045f + width;
    const float dx = g_renderCameraPosition.x-center.x, dy = g_renderCameraPosition.y-center.y;
    const float dz = g_renderCameraPosition.z-center.z;
    const float eyeDistance = std::sqrt(dx*dx+dy*dy+dz*dz);
    ReturnRippleSurface water;
    // Subpixel tolerance only on the visible skin of the return ripple.
    // Ship contacts, lifespan, local slope and the breaking-wave fallback stay live.
    const bool adaptive = Frame45::plan.on && eyeDistance>4.f;
    const bool fitted = eyeDistance > (adaptive?38.f:70.f)*extent && OceanQuery::Active() &&
        !ExplosionWaterQuery::HasWaves() && !NavalSalvoProbe::enabled &&
        water.Fit(center.x,center.z,center.y,extent,
            adaptive?std::min(.012f,eyeDistance*.00034f):std::min(0.0025f,eyeDistance*0.00010f),
                  CachedShipVisibleWaterHeightAt);
    const auto surfaceHeight = [&](float x,float z) {
        return fitted ? water.Height(x,z) : CachedShipVisibleWaterHeightAt(center.x+x,center.z+z);
    };
    for (int i = 0; i < segments; ++i)
    {
        const float angle = kPi*2*i/segments;
        const float sx = std::sin(angle), sz = std::cos(angle);
        const float r = radius*(1.0f+0.045f*std::sin(angle*3+ripple.phase));
        const float inner = std::max(0.003f,r-width), outer = r+width;
        const float low = surfaceHeight(sx*inner,sz*inner);
        const float high = surfaceHeight(sx*outer,sz*outer);
        for (int band = 0; band <= bands; ++band)
        {
            const float t = static_cast<float>(band)/bands;
            const float distance = inner+(outer-inner)*t;
            const float profile = std::sin(kPi*t);
            mesh.vertices.push_back({{sx*distance,low+(high-low)*t-center.y+0.007f+height*profile*profile,sz*distance},
                {0.5f,1.0f,0.5f,1.0f},{static_cast<float>(i)/segments,0},{0,2}});
            mesh.vertices.back().flags.y = 3; // millimetre-scale surface contact feather
        }
    }
    for (int i = 0; i < segments; ++i)
        for (int band = 0; band < bands; ++band)
        {
            const uint16_t a = static_cast<uint16_t>(i*(bands+1)+band);
            const uint16_t b = static_cast<uint16_t>(((i+1)%segments)*(bands+1)+band);
            for (uint16_t index : {a,b,static_cast<uint16_t>(b+1),a,static_cast<uint16_t>(b+1),static_cast<uint16_t>(a+1)})
                mesh.indices.push_back(index);
        }
    // Derive smooth normals from this frame's sloping water and ripple crest.
    for (int i = 0; i < segments; ++i)
        for (int band = 0; band <= bands; ++band)
        {
            const auto& p0 = mesh.vertices[((i+segments-1)%segments)*(bands+1)+band].position;
            const auto& p1 = mesh.vertices[((i+1)%segments)*(bands+1)+band].position;
            const auto& r0 = mesh.vertices[i*(bands+1)+std::max(0,band-1)].position;
            const auto& r1 = mesh.vertices[i*(bands+1)+std::min(bands,band+1)].position;
            XMFLOAT3 normal;
            XMStoreFloat3(&normal,XMVector3Normalize(XMVector3Cross(
                XMVectorSubtract(XMLoadFloat3(&p1),XMLoadFloat3(&p0)),
                XMVectorSubtract(XMLoadFloat3(&r1),XMLoadFloat3(&r0)))));
            if (normal.y < 0) { normal.x = -normal.x; normal.y = -normal.y; normal.z = -normal.z; }
            mesh.vertices[i*(bands+1)+band].color = {normal.x*0.5f+0.5f,normal.y*0.5f+0.5f,normal.z*0.5f+0.5f,1};
        }
    return mesh;
}

template<class Append,class RippleMesh,class Visit>
inline void EmitOriginalObjectsCpu(Append&& append,RippleMesh&& rippleMesh,Visit&& visit)
{
    if (!state.initialized || g_game.scene != SceneKind::WorldMap || !g_game.debugShipSprayEnabled) return;
    const XMMATRIX shipWorld = ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    using Group=PirateRender::SurfaceWaterGroupCpu;
    using Kind=PirateRender::SurfaceWaterMeshCpu;
    size_t rippleMeshIndex = 0,rippleOrdinal=0,runoffOrdinal=0,dripOrdinal=0,flightOrdinal=0;
    for (const auto& ripple : state.returnRipples)
    {
        const auto ordinal=rippleOrdinal++;
        visit(Group::DeckRipple,ordinal);
        if (ShipWake::WetAt({ripple.position.x,ripple.position.z}) <= 0) continue;
        XMFLOAT3 center;
        const auto cpu = ReturnRippleGeometry(ripple,center);
        Object object;
        object.mesh = rippleMesh(rippleMeshIndex++,cpu);
        object.mesh.localBoundsCenter = {0,0,0};
        object.mesh.localBoundsRadius = 0.6f;
        object.position = center;
        object.softWaterParticle = true;
        object.softParticleKind = 0;
        object.softParticleAge = ripple.age/(0.55f+ripple.strength*0.25f);
        object.softParticleStrength = 0.55f;
        object.softParticleLayer = 1;
        object.softParticleLodFade = SmoothStep01(ripple.age/0.045f)*
            (1-SmoothStep01(object.softParticleAge))*(0.25f+ripple.strength*0.30f);
        append(object,Kind::ReturnRipple,Group::DeckRipple,ordinal,0);
    }
    const auto addRunoff = [&](XMFLOAT3 start,XMFLOAT3 end,float width,float fade,float phase,Group group,size_t ordinal)
    {
        const XMFLOAT3 d{end.x-start.x,end.y-start.y,end.z-start.z};
        const float length = std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
        if (length < 0.001f || fade <= 0) return;
        Object drop;
        drop.mesh = g_shipImpactStreamMesh;
        drop.position = start;
        drop.rotation = {std::atan2(std::hypot(d.x,d.z),d.y),std::atan2(d.x,d.z),0};
        drop.scale = {width,length,width};
        drop.softWaterParticle = true;
        drop.softParticleAge = phase;
        drop.softParticleKind = 1;
        drop.softParticleStrength = 0.60f;
        drop.softParticleLayer = 1;
        drop.softParticleLodFade = fade;
        append(drop,Kind::ImpactStream,group,ordinal,0);
    };
    for (const auto& runoff : state.runoff)
    {
        const auto ordinal=runoffOrdinal++;
        visit(Group::DeckRunoff,ordinal);
        if (!runoff.initialized || !runoff.exposed || runoff.amount <= 0.025f) continue;
        const float side = runoff.local.x > 0 ? 1.0f : -1.0f;
        XMFLOAT3 end = runoff.local;
        end.y -= 0.08f+runoff.amount*0.16f;
        end.x = side*(FixedShipHullHalfWidthAtHeight(end.z,end.y)+0.04f);
        addRunoff(Transform(runoff.local,shipWorld),Transform(end,shipWorld),
            0.010f+runoff.amount*0.012f,SmoothStep01(runoff.amount/0.20f)*0.65f,0.35f,Group::DeckRunoff,ordinal);
    }
    for (const auto& drip : state.drips)
    {
        const auto ordinal=dripOrdinal++;
        visit(Group::DeckDrip,ordinal);
        const float speed = std::sqrt(drip.velocity.x*drip.velocity.x+drip.velocity.y*drip.velocity.y+
            drip.velocity.z*drip.velocity.z);
        const float length = drip.width*(1.8f+std::min(3.5f,std::abs(drip.velocity.y)*0.75f));
        const float scale = length/std::max(0.01f,speed);
        const XMFLOAT3 tail{drip.position.x-drip.velocity.x*scale,
            drip.position.y-drip.velocity.y*scale,drip.position.z-drip.velocity.z*scale};
        addRunoff(tail,drip.position,drip.width,
            SmoothStep01(drip.age/0.035f)*(1-SmoothStep01((drip.age-1.5f)/0.3f)),Clamp01(drip.age/1.8f),Group::DeckDrip,ordinal);
    }
    const auto add = [&](Object object,Kind kind,size_t ordinal,size_t layer,const XMMATRIX& flightFrame)
    {
        const XMMATRIX world = ShipVisualObjectWorldMatrix(object,flightFrame);
        XMStoreFloat4x4(&object.worldOverride,world);
        object.useWorldOverride = true;
        object.position = Transform(object.position,flightFrame); // transparent depth sorting
        object.softWaterParticle = true;
        object.softParticleLayer = 1;
        append(object,kind,Group::DeckFlight,ordinal,layer);
    };
    for (const auto& flight : state.flights)
    {
        const auto ordinal=flightOrdinal++;
        visit(Group::DeckFlight,ordinal);
        const float t = Clamp01(flight.age/flight.duration);
        XMFLOAT3 position{
            flight.start.x+(flight.end.x-flight.start.x)*t,
            flight.start.y+(flight.end.y-flight.start.y)*t + std::sin(kPi*t)*(0.16f+flight.energy*0.18f),
            flight.start.z+(flight.end.z-flight.start.z)*t};
        auto flightFrame = XMLoadFloat4x4(&flight.birthOrientation);
        flightFrame.r[3] = XMVectorSet(position.x, position.y, position.z, 1);
        const float fade = SmoothStep01(t/0.12f)*(1-SmoothStep01((t-0.70f)/0.30f));
        Object sheet;
        sheet.mesh = g_shipImpactWaterMeshes[flight.side > 0 ? 1 : 2];
        sheet.position = {};
        sheet.rotation = {kPi*0.42f,-flight.side*kPi*0.5f,0};
        sheet.scale = {0.55f+flight.energy*0.42f,0.20f+flight.energy*0.22f,0.32f};
        sheet.softParticleAge = 0.18f+t*0.58f;
        sheet.softParticleKind = flight.side > 0 ? 40.0f : 8.0f;
        sheet.softParticleStrength = 0.9f+flight.energy*0.40f;
        sheet.softParticleLodFade = fade;
        add(sheet,flight.side > 0 ? Kind::Impact1 : Kind::Impact2,ordinal,0,flightFrame);
        for (int i = 0; i < 4; ++i)
        {
            Object drop;
            drop.mesh = g_shipImpactStreamMesh;
            drop.position = {};
            drop.position.x -= flight.side*(i+1)*0.055f*t;
            drop.position.z += (i-1.5f)*(0.075f+0.10f*t);
            drop.position.y += std::sin(kPi*t)*(0.04f+i*0.025f);
            drop.scale = {0.028f,0.07f+flight.energy*0.04f,0.028f};
            drop.rotation.y = -flight.side*kPi*0.5f;
            drop.softParticleAge = t;
            drop.softParticleKind = 2;
            drop.softParticleStrength = flight.energy;
            drop.softParticleLodFade = fade;
            add(drop,Kind::ImpactStream,ordinal,static_cast<size_t>(i)+1,flightFrame);
        }
    }
}

inline void AddObjects()
{
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::WaterDeck);
    if(SceneRebuildObservation::active&&state.initialized&&g_game.scene==SceneKind::WorldMap&&g_game.debugShipSprayEnabled){
        const std::array<uint64_t,4> counts{{state.returnRipples.size(),state.runoff.size(),state.drips.size(),state.flights.size()}};
        for(size_t i=0;i<counts.size();++i)SceneRebuildObservation::current.waterDeckSources[i]+=counts[i];}
    EmitOriginalObjectsCpu(
        [](const Object& object,auto,auto group,size_t,size_t){
            if(SceneRebuildObservation::active)++SceneRebuildObservation::current.waterDeckObjects.at(static_cast<size_t>(group));
            g_dynamicObjects.push_back(object);},
        [](size_t index,const CpuMesh& cpu) {
            SceneRebuildObservation::DetailScope upload(SceneRebuildObservation::DetailStage::WaterRippleUpload);
            if(SceneRebuildObservation::active){SceneRebuildObservation::current.waterRippleVertices+=cpu.vertices.size();
                SceneRebuildObservation::current.waterRippleIndices+=cpu.indices.size();}
            if(index>=state.returnRippleMeshes.size()){
                if(SceneRebuildObservation::active){++SceneRebuildObservation::current.waterRippleCreates;
                    SceneRebuildObservation::current.waterRippleCreateBytes+=cpu.vertices.size()*sizeof(Vertex)+cpu.indices.size()*sizeof(uint16_t);}
                state.returnRippleMeshes.push_back(CreateDynamicRenderMesh(cpu));
            }else{
                if(SceneRebuildObservation::active)++SceneRebuildObservation::current.waterRippleUpdates;
                UpdateDynamicRenderMeshVertices(state.returnRippleMeshes[index],cpu);}
            return state.returnRippleMeshes[index];
        },
        [](auto group,size_t){if(SceneRebuildObservation::active)++SceneRebuildObservation::current.waterDeckVisits.at(static_cast<size_t>(group));});
}
}
