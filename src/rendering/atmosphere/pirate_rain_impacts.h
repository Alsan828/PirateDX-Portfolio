#pragma once

#include "rendering/effects/pirate_rain_visual_settings.h"
#include "diagnostics/performance/pirate_rain_observation.h"

// Included at the weather draw site, after the real scene/ship support queries.
// Surface births are procedural; they are not collision events from every
// airborne streak. No flat ring mesh is used: water ripples belong in normals.
namespace ExplosionWaterQuery { inline bool HasWaves(); }
namespace PirateRainImpacts
{
constexpr size_t kPrototypeSlots = 192;
constexpr size_t kSlots = kPrototypeSlots * 2;
constexpr unsigned kBeadSides = 6, kMaxBeads = 8;
constexpr size_t kMaxVertices = kSlots * kMaxBeads * kBeadSides * 3;
static_assert(kMaxVertices < 65536, "Rain splash batch uses 16-bit indices");
enum class Surface { Water, Ground, Ship };

struct Anchor
{
    int64_t cycle = -1;
    bool valid = false;
    Surface surface = Surface::Water;
    int ship = -1; // -1 own ship; otherwise enemy slot
    ShipHullKind hull = ShipHullKind::Adventurer;
    XMFLOAT3 position{}; // ship-local for ships, world otherwise
    XMFLOAT3 normal{0, 1, 0};
    float rain = 0;
    float heightScale = 1.0f; // born value; live height edits affect later impacts
};

struct State
{
    std::array<Anchor, kSlots> anchors{};
    float lastTime = -1;
    uint32_t worldSeed = 0;
    SceneKind scene = SceneKind::WorldMap;
    ShipHullSupportCache ownSupport;
    CpuMesh cpu;
    RenderMesh gpu;
    ID3D11Device* device = nullptr;
};
inline State state;
inline std::uint64_t observedRevision = 0;

inline void ClearDrawCache()
{
    state.cpu.vertices.clear();
    state.gpu.indexCount = 0;
    state.gpu.vertexCount = 0;
}

inline void ResetTransient()
{
    state.anchors = {};
    state.lastTime = -1.0f;
    ClearDrawCache();
}

inline void ObserveRevision()
{
    if (observedRevision == PirateRainVisual::revision) return;
    observedRevision = PirateRainVisual::revision;
    ResetTransient();
}

inline XMFLOAT3 Unit(const XMFLOAT3& value)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result, XMVector3Normalize(XMLoadFloat3(&value)));
    return result;
}

inline XMMATRIX ShipPose(int ship)
{
    if (ship >= 0) return NavalEnemyWorldMatrix(g_game.enemyShips[static_cast<size_t>(ship)]);
    return g_game.scene == SceneKind::WorldMap
        ? ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw) : XMMatrixIdentity();
}

inline XMFLOAT3 TransformNormal(const XMFLOAT3& normal, const XMMATRIX& pose)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result, XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&normal), pose)));
    return result;
}

inline bool FindShipTop(const XMFLOAT3& position, float& height, int& ship)
{
    bool found = false;
    float best = -1e30f, lowest = 1e30f;
    if (state.ownSupport.Query(position, 1e20f, best, lowest))
    {
        height = best; ship = -1; found = true;
    }
    if (g_game.scene == SceneKind::WorldMap)
    {
        for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        {
            const auto& enemy = g_game.enemyShips[static_cast<size_t>(i)];
            if (!NavalEnemyDeckEnabled(enemy)) continue;
            const auto& cache = NavalEnemySupportCache(enemy);
            if (cache.Query(position, 1e20f, best, lowest) && (!found || best > height))
            {
                height = best; ship = i; found = true;
            }
        }
    }
    return found;
}

inline XMFLOAT3 ShipLocalNormal(ShipHullKind hull, const XMFLOAT3& point)
{
    constexpr float d = 0.045f;
    float x0 = point.y, x1 = point.y, z0 = point.y, z1 = point.y;
    // Reject neighbouring levels at deck edges rather than building a steep
    // false normal between the main deck and the quarterdeck.
    auto sample = [&](float x, float z, float& height) {
        float h = point.y;
        if (ShipHullLocalSupport(hull, {x, point.y, z}, point.y + 0.12f, h) && std::abs(h - point.y) < 0.12f)
            height = h;
    };
    sample(point.x-d, point.z, x0); sample(point.x+d, point.z, x1);
    sample(point.x, point.z-d, z0); sample(point.x, point.z+d, z1);
    return Unit({(x0-x1)/(2*d), 1, (z0-z1)/(2*d)});
}

inline bool Birth(Anchor& anchor, XMFLOAT3 position, const XMFLOAT2& weatherPosition, int seed, float time)
{
    const auto field = SampleWeatherFieldCpu(weatherPosition);
    anchor.rain = Clamp01(ResolveRainState(field, ResolveCloudState(field)).precipitation);
    if (WeatherHash01(seed, 927) > anchor.rain) return false;

    const float waterY = ShipPhysicsWaveHeightAt(position.x, position.z, time);
    float groundY = -1e20f;
    int island = -1;
    IslandSurfaceHit terrainHit;
    if (g_game.scene == SceneKind::WorldMap)
    {
        island = ActiveWorldTerrainIslandAt(position, 0.0f);
        if (island >= 0)
            groundY = IslandWorldHeightAt(g_game.islands[static_cast<size_t>(island)], position.x, position.z);
        // The loaded collision surface supplies actual paving/platform/roof
        // heights where available. Querying it does not load a town or mutate
        // the player's support continuity; plain island height is the fallback.
        if (island >= 0 && (!g_sceneTerrainTriangles.empty() || !SceneCollidersEmpty()))
        {
            terrainHit = QueryIslandSurfaceDown(position, 0.0f, 1e20f,
                IslandSurfaceQueryMask::Solid).hit;
            if (terrainHit.hit) groundY = std::max(groundY, terrainHit.position.y);
        }
    }
    float shipY = -1e20f;
    int ship = -1;
    const bool shipFound = FindShipTop(position, shipY, ship);
    if (shipFound && shipY > std::max(waterY, groundY) + 0.025f)
    {
        position.y = shipY;
        anchor.surface = Surface::Ship;
        anchor.ship = ship;
        anchor.hull = ship < 0 ? g_ownShipHullKind : g_game.enemyShips[static_cast<size_t>(ship)].hullKind;
        anchor.position = NavalTransformPoint(position, XMMatrixInverse(nullptr, ShipPose(ship)));
        anchor.normal = ShipLocalNormal(anchor.hull, anchor.position);
    }
    else if (island >= 0 && groundY > waterY + 0.025f)
    {
        position.y = groundY;
        anchor.surface = Surface::Ground;
        anchor.position = position;
        if (terrainHit.hit && terrainHit.position.y >= groundY - 0.001f)
            anchor.normal = terrainHit.normal;
        else
        {
            const auto& terrain = g_game.islands[static_cast<size_t>(island)];
            constexpr float d = 0.075f;
            anchor.normal = Unit({
                (IslandWorldHeightAt(terrain, position.x-d, position.z) -
                    IslandWorldHeightAt(terrain, position.x+d, position.z))/(2*d), 1,
                (IslandWorldHeightAt(terrain, position.x, position.z-d) -
                    IslandWorldHeightAt(terrain, position.x, position.z+d))/(2*d)});
        }
        // Wall-sized slopes are not horizontal rain-impact receivers.
        if (anchor.normal.y < 0.45f) return false;
    }
    else
    {
        position.y = waterY;
        anchor.surface = Surface::Water;
        anchor.position = position;
    }
    position.y += 0.025f;
    return !ScenePointHasRainCover(position);
}

inline bool SurfaceNow(const Anchor& anchor, float time, XMFLOAT3& position, XMFLOAT3& normal,
    const RenderFrustum* clipVolume)
{
    position = anchor.position;
    normal = anchor.normal;
    if (anchor.surface == Surface::Ship)
    {
        if (anchor.ship >= 0)
        {
            const auto& enemy = g_game.enemyShips[static_cast<size_t>(anchor.ship)];
            if (!NavalEnemyDeckEnabled(enemy) || enemy.hullKind != anchor.hull) return false;
        }
        else if (g_ownShipHullKind != anchor.hull) return false;
        const XMMATRIX pose = ShipPose(anchor.ship);
        position = NavalTransformPoint(anchor.position, pose);
        normal = TransformNormal(anchor.normal, pose);
    }
    else if (anchor.surface == Surface::Water)
    {
        if(clipVolume && OceanQuery::Active() && !ExplosionWaterQuery::HasWaves()){
            // Match the same four spatial differences as OceanQuery::Sample.
            // Rain does not consume vertical speed or the previous surface.
            const auto math=OceanQuery::AtTime(time);
            OceanQuery::Math::SpectrumDirections directions(math);
            const auto x=position.x,z=position.z;
            const auto p=OceanQuery::Evaluate(math,{x,z},time,&directions);
            position.y=std::isfinite(p.height)?p.height:OceanQuery::Math::WorldSeaBaseHeight;
            if(!IsSphereVisibleInFrustum(*clipVolume,position,2.5f))return false;
            constexpr float h=.04f;
            const float dx=(OceanQuery::EvaluateHeight(math,{x+h,z},time,&directions)-
                            OceanQuery::EvaluateHeight(math,{x-h,z},time,&directions))/(2*h);
            const float dz=(OceanQuery::EvaluateHeight(math,{x,z+h},time,&directions)-
                            OceanQuery::EvaluateHeight(math,{x,z-h},time,&directions))/(2*h);
            normal=std::isfinite(p.height) && p.error<.01f && std::isfinite(1+dx*dx+dz*dz)
                ?Unit({-dx,1,-dz}):XMFLOAT3{0,1,0};
        }else{
            const auto sample = ShipPhysicsWaveSampleAt(position.x, position.z, time);
            position.y = sample.height;
            normal = Unit({-sample.slopeX, 1, -sample.slopeZ});
        }
    }
    position.x += normal.x * 0.022f;
    position.y += normal.y * 0.022f;
    position.z += normal.z * 0.022f;
    return !ScenePointHasRainCover(position);
}

// A soft diamond with a bright centre and zero-alpha boundary. Analytic
// ballistic motion plus a very short velocity-aligned streak replaces the old
// two crossed cards that just shrank in place above every contact.
inline void Bead(const XMFLOAT3& centre, const XMFLOAT3& velocity,
    const XMFLOAT3& eye, const XMFLOAT3& viewRight, float width, float length,
    const XMFLOAT3& color, float opacity)
{
    if (state.cpu.vertices.size() + kBeadSides*3 > kMaxVertices) return;
    const XMVECTOR c = XMLoadFloat3(&centre);
    const XMVECTOR up = XMVector3Normalize(XMLoadFloat3(&velocity));
    XMVECTOR right = XMVector3Cross(up, XMVectorSubtract(XMLoadFloat3(&eye), c));
    if (XMVectorGetX(XMVector3LengthSq(right)) < 0.000001f)
    {
        right = XMVectorSubtract(XMLoadFloat3(&viewRight), XMVectorScale(up,
            XMVectorGetX(XMVector3Dot(XMLoadFloat3(&viewRight), up))));
        if (XMVectorGetX(XMVector3LengthSq(right)) < 0.000001f)
            right = XMVector3Cross(up, std::abs(XMVectorGetY(up)) < 0.9f
                ? XMVectorSet(0,1,0,0) : XMVectorSet(1,0,0,0));
    }
    right = XMVector3Normalize(right);
    const XMVECTOR towardsEye=XMVector3Normalize(XMVectorSubtract(XMLoadFloat3(&eye),c));
    const XMVECTOR screenUp=XMVector3Normalize(XMVector3Cross(towardsEye,right));
    static constexpr float along[]={1,.5f,-.5f,-1,-.5f,.5f};
    static constexpr float across[]={0,.866f,.866f,0,-.866f,-.866f};
    XMFLOAT3 points[kBeadSides],glint;
    XMStoreFloat3(&glint,c+screenUp*(length*.25f)-right*(width*.18f));
    for(unsigned i=0;i<kBeadSides;++i)
        XMStoreFloat3(&points[i],c+screenUp*(length*along[i])+right*(width*across[i]));
    for (unsigned i = 0; i < kBeadSides; ++i)
    {
        state.cpu.vertices.push_back({glint, {color.x,color.y,color.z,opacity}});
        state.cpu.vertices.push_back({points[i], {color.x,color.y,color.z,0}});
        state.cpu.vertices.push_back({points[(i+1)%kBeadSides], {color.x,color.y,color.z,0}});
    }
}

inline void EnsureBatch()
{
    if (state.gpu.vertexBuffer && state.device == g_renderer.device.Get()) return;
    CpuMesh allocation;
    allocation.vertices.resize(kMaxVertices);
    allocation.indices.reserve(kMaxVertices);
    for (size_t i = 0; i < kMaxVertices; ++i) allocation.indices.push_back(static_cast<uint16_t>(i));
    state.gpu = CreateDynamicRenderMesh(allocation);
    state.device = g_renderer.device.Get();
    state.cpu.vertices.reserve(kMaxVertices);
}

inline void Draw(float time, const XMFLOAT3& eye, const XMMATRIX& view, const XMMATRIX& projection)
{
    ObserveRevision();
    ClearDrawCache();
    const auto& settings = PirateRainVisual::settings;
    const float density = PirateRainVisual::Bounded(settings.impactDensity, 0.0f, 2.0f);
    const float sizeScale = PirateRainVisual::Bounded(settings.impactSize, 0.0f, 2.0f);
    const float heightScale = PirateRainVisual::Bounded(settings.impactHeight, 0.0f, 2.0f);
    const float opacityScale = PirateRainVisual::Bounded(settings.impactOpacity, 0.0f, 2.0f);
    if (!settings.impactsEnabled || density <= 0.0f) { ResetTransient(); return; }
    if (state.lastTime < 0 || time < state.lastTime || time-state.lastTime > 0.5f ||
        state.worldSeed != g_game.worldSeed || state.scene != g_game.scene)
        state.anchors = {};
    state.lastTime = time; state.worldSeed = g_game.worldSeed; state.scene = g_game.scene;
    if (g_game.flow != GameFlow::Playing || g_game.scene == SceneKind::ActionArena ||
        (g_game.scene == SceneKind::ShipDeck && g_game.shipArea != ShipArea::Deck))
    {
        state.anchors = {};
        return;
    }
    const XMFLOAT3 focus = PirateViewRain::WeatherPosition(eye);
    const auto field = SampleWeatherFieldCpu({focus.x, focus.z});
    const float rain = Clamp01(ResolveRainState(field, ResolveCloudState(field)).precipitation);
    if (rain <= 0.03f) { state.anchors = {}; return; }
    state.ownSupport.Refresh(g_ownShipHullKind, ShipPose(-1));
    const XMMATRIX inverseView = XMMatrixInverse(nullptr, view);
    XMFLOAT3 right, forward;
    XMStoreFloat3(&right, inverseView.r[0]);
    XMStoreFloat3(&forward, inverseView.r[2]);
    XMFLOAT2 forwardXZ = Normalize2D({forward.x, forward.z}, {0,1});
    const XMFLOAT2 rightXZ{forwardXZ.y, -forwardXZ.x};

    struct Visible { size_t slot; int seed; float age, distance, densityFade; XMFLOAT3 point, normal; };
    const auto clipVolume=BuildRenderFrustum(view,projection);
    const bool trim=Frame45::plan.on && g_game.scene==SceneKind::WorldMap;
    std::array<Visible, kSlots> visible{};
    size_t count = 0;
    for (size_t i = 0; i < kSlots; ++i)
    {
        // Permute within each 192-slot set so reduced density thins every
        // distance band. The first set keeps all original seeds at 100%.
        const size_t set = i / kPrototypeSlots;
        const size_t densityRank = set * kPrototypeSlots + (i % kPrototypeSlots * 73) % kPrototypeSlots;
        const float densityFade = Clamp01(static_cast<float>(kPrototypeSlots) * density -
            static_cast<float>(densityRank));
        auto& anchor = state.anchors[i];
        if (densityFade <= 0.0f) { anchor = {}; continue; }
        // Period is seed-owned, not rain-owned: changing rain strength cannot
        // restart all impacts together or move existing contacts.
        const float period = 0.54f + WeatherHash01(static_cast<int>(i), 920) * 0.38f;
        const double clock = static_cast<double>(time) + WeatherHash01(static_cast<int>(i), 921) * period;
        const int64_t cycle = static_cast<int64_t>(std::floor(clock / period));
        const float age = static_cast<float>(clock - static_cast<double>(cycle) * period);
        const int seed = static_cast<int>((static_cast<uint64_t>(cycle)*193u + i) & 0x007fffffu);
        if (anchor.cycle != cycle)
        {
            anchor = {}; anchor.cycle = cycle;
            anchor.heightScale = heightScale;
            const size_t bandSlot = i % kPrototypeSlots;
            const int band = bandSlot < 96 ? 0 : (bandSlot < 160 ? 1 : 2);
            constexpr float inner[3] = {0.6f, 6.0f, 14.0f};
            constexpr float outer[3] = {8.0f, 17.0f, 29.0f};
            const float radius = std::sqrt(inner[band]*inner[band] + WeatherHash01(seed,922)*
                (outer[band]*outer[band]-inner[band]*inner[band]));
            const float angle = (WeatherHash01(seed,923)-0.5f)*2.9f;
            const float f = std::cos(angle)*radius, r = std::sin(angle)*radius;
            const XMFLOAT3 position{eye.x+forwardXZ.x*f+rightXZ.x*r, 0, eye.z+forwardXZ.y*f+rightXZ.y*r};
            anchor.valid = heightScale > 0.0f &&
                Birth(anchor, position, {focus.x+position.x-eye.x, focus.z+position.z-eye.z}, seed, time);
        }
        // Doubling launch height uses sqrt(2) speed and lifetime, rather than
        // clipping a taller trajectory at the old fixed 0.30-second cutoff.
        // At the allowed maximum this window is < 0.425 s, below every period.
        const float maximumAge = 0.30f * std::sqrt(anchor.heightScale);
        if (!anchor.valid || age >= maximumAge) continue;
        XMFLOAT3 position, normal;
        if (!SurfaceNow(anchor, time, position, normal,trim?&clipVolume:nullptr)) continue;
        const float distance = XMVectorGetX(XMVector3Length(XMVectorSubtract(XMLoadFloat3(&position), XMLoadFloat3(&eye))));
        if (distance > 31.0f || distance < 0.35f) continue;
        visible[count++] = {i, seed, age, distance, densityFade, position, normal};
    }
    if (!count) return;
    std::sort(visible.begin(), visible.begin()+count, [](const Visible& a, const Visible& b) { return a.distance > b.distance; });
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float lighting = 0.20f + Clamp01(weather.day)*0.58f + Clamp01(weather.lightning)*0.50f;
    const XMFLOAT3 color{lighting*0.70f, lighting*0.84f, lighting};
    for (size_t i = 0; i < count; ++i)
    {
        const auto& v = visible[i];
        const auto& anchor = state.anchors[v.slot];
        const bool sea = anchor.surface == Surface::Water;
        const int beads = (sea ? 4 : 6) + static_cast<int>(WeatherHash01(v.seed,937)*2.99f);
        const XMVECTOR n = XMLoadFloat3(&v.normal);
        XMVECTOR tangent = XMVector3Cross(n, XMVectorSet(0,0,1,0));
        if (XMVectorGetX(XMVector3LengthSq(tangent)) < 0.001f) tangent = XMVector3Cross(n, XMVectorSet(1,0,0,0));
        tangent = XMVector3Normalize(tangent);
        const XMVECTOR bitangent = XMVector3Cross(n, tangent);
        for (int j = 0; j < beads; ++j)
        {
            const float angle = (j + WeatherHash01(v.seed,938) + WeatherHash01(v.seed+j*37,930)*.76f)*XM_2PI/beads;
            const float spread = (sea ? 0.22f : 0.48f) * (0.55f+WeatherHash01(v.seed+j*37,931));
            const float heightSpeedScale = std::sqrt(anchor.heightScale);
            const float upSpeed = ((sea ? 0.45f : 0.83f) +
                WeatherHash01(v.seed+j*37,932)*(sea ? 0.32f : 0.65f)) * heightSpeedScale;
            const float age = v.age;
            // Ejection follows the receiver's normal; gravity remains world
            // down even on a rolling deck or a sloping island. The support
            // plane test ends the bead when that ballistic path returns to it.
            const float gravityOnNormal = 9.8f * std::max(v.normal.y, 0.01f);
            const float planeHeight = upSpeed*age-0.5f*gravityOnNormal*age*age;
            if (planeHeight <= 0.0f) continue;
            const XMVECTOR radial = XMVectorAdd(XMVectorScale(tangent,std::cos(angle)*spread),
                XMVectorScale(bitangent,std::sin(angle)*spread));
            const XMVECTOR launchVelocity = XMVectorAdd(radial,XMVectorScale(n,upSpeed));
            XMFLOAT3 centre, velocity;
            XMStoreFloat3(&centre, XMVectorAdd(XMLoadFloat3(&v.point),
                XMVectorAdd(XMVectorScale(launchVelocity,age),XMVectorSet(0,-4.9f*age*age,0,0))));
            XMStoreFloat3(&velocity,XMVectorAdd(launchVelocity,XMVectorSet(0,-9.8f*age,0,0)));
            const float lifetime = 2.0f*upSpeed/gravityOnNormal;
            const float envelope = SmoothStep01(age/0.025f)*(1.0f-SmoothStep01((age/lifetime-0.55f)/0.45f));
            const float maximumAge = 0.30f * heightSpeedScale;
            const float endFade = 1.0f - SmoothStep01((age / maximumAge - 0.88f) / 0.12f);
            const float distanceFade = 1.0f-SmoothStep01((v.distance-14.0f)/17.0f);
            const float opacity = Clamp01(envelope * endFade * distanceFade * v.densityFade *
                (sea ? 0.20f : 0.42f) * anchor.rain * opacityScale);
            if (opacity <= 0.0f || sizeScale <= 0.0f) continue;
            const float width = (sea ? 0.005f : 0.009f) *
                (0.8f+WeatherHash01(v.seed+j*37,933)*0.6f) * sizeScale;
            const float speed = XMVectorGetX(XMVector3Length(XMLoadFloat3(&velocity)));
            Bead(centre, velocity, eye, right, width, width*(1.08f+std::min(.8f,speed*.33f)), color, opacity);
        }
    }
    if (state.cpu.vertices.empty()) return;
    EnsureBatch();
    UpdateDynamicRenderMeshVertices(state.gpu, state.cpu);
    state.gpu.indexCount = static_cast<UINT>(state.cpu.vertices.size());
    state.gpu.vertexCount = state.gpu.indexCount;
    Object object;
    object.mesh = state.gpu;
    object.alphaBlended = true;
    g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    g_renderer.context->OMSetDepthStencilState(g_renderer.fogDepthState.Get(), 0);
    const bool gpuTiming = PirateRainObservation::BeginGpu(PirateRainObservation::GpuStage::Impacts);
    DrawUnlitObject(object, view, projection);
    if (gpuTiming) PirateRainObservation::EndGpu(PirateRainObservation::GpuStage::Impacts);
    g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    g_renderer.context->OMSetDepthStencilState(g_renderer.depthState.Get(), 0);
}
}

inline void DrawWeatherRainImpacts(float time, const XMFLOAT3& eye, const XMMATRIX& view, const XMMATRIX& projection)
{
    PirateRainImpacts::Draw(time, eye, view, projection);
}
