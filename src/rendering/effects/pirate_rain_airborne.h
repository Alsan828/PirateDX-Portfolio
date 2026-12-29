#pragma once

#include "pirate_rain_visual_settings.h"
#include "pirate_rain_instanced_dx11.h"

namespace PirateViewRain
{
inline XMFLOAT3 WeatherPosition(const XMFLOAT3& eye)
{
    return g_game.scene==SceneKind::WorldMap ? eye : WeatherSampleFocusPosition();
}
inline float Amount(float surfaceFallback);
inline float WeightAt(float height);
}

// Included at the world-rain drawing site, after the scene/weather helpers.
// The source is the actual prepared rain mesh, including an editor override.
// Topology is immutable; visible, depth-sorted transforms are streamed once.
// Position, exposure and shelter remain world-space CPU decisions.
namespace PirateRainAirborne
{
struct Layer
{
    int count;
    float span, innerRadius, outerRadius, width, opacity;
};
inline constexpr std::array<Layer, 3> layers{{
    {240, 24.0f, 0.0f, 11.8f, 0.58f, 0.88f},
    {720, 60.0f, 8.0f, 29.5f, 0.78f, 0.69f},
    {1200, 120.0f, 23.0f, 59.0f, 0.92f, 0.48f}
}};
inline constexpr std::size_t prototypeDrops = 2160;
inline constexpr std::size_t maximumDrops = prototypeDrops * 16;
static_assert(layers[0].count + layers[1].count + layers[2].count == prototypeDrops);

struct Streak
{
    XMFLOAT4X4 world{};
    XMFLOAT3 light{1, 1, 1};
    float opacity = 0.0f;
    float viewDepth = 0.0f;
};
struct Batch
{
    std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> source;
    float sourceWidth = 0.001f;
    std::vector<Streak> streaks;
    std::vector<PirateRainInstances::Instance> instances;
};
inline Batch batch;

struct MotionClock
{
    float previousTime = -1.0f;
    float falling = 0.0f;
    float drifting = 0.0f;
};
inline MotionClock motion;
struct DropMotion
{
    double x = 0.0, y = 0.0, z = 0.0;
    float previousTime = -1.0f;
    std::uint64_t epoch = 0;
};
inline std::array<DropMotion, maximumDrops> dropMotion{};
inline std::uint64_t motionEpoch = 1;
inline std::uint64_t observedRevision = 0;

inline void ResetMotion()
{
    motion = {};
    ++motionEpoch;
}

inline void ClearDrawCache()
{
    batch.streaks.clear();
    batch.instances.clear();
    PirateRainVisual::statistics = {};
    PirateRainObservation::countsObserved = true;
}

inline void ObserveRevision()
{
    if (observedRevision == PirateRainVisual::revision) return;
    observedRevision = PirateRainVisual::revision;
    ClearDrawCache();
    ResetMotion();
}

inline void AdvanceMotion(float time, float speed, float wind)
{
    if (motion.previousTime < 0.0f || time < motion.previousTime)
    {
        // Unity controls begin at the exact prototype phase. Subsequent slider
        // changes affect elapsed motion, not the entire accumulated game time.
        motion.falling = time;
        motion.drifting = time;
    }
    else
    {
        const float elapsed = time - motion.previousTime;
        motion.falling += elapsed * speed;
        motion.drifting += elapsed * speed * wind;
    }
    motion.previousTime = time;
}

inline void PrepareBatch(const std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>& source)
{
    if (batch.source == source) return;
    batch = {};
    if (!source || source->vertices.empty() || source->indices.empty()) return;
    float minimumX = source->vertices.front().position.x, maximumX = minimumX;
    for (const auto& vertex : source->vertices)
    {
        minimumX = std::min(minimumX, vertex.position.x);
        maximumX = std::max(maximumX, vertex.position.x);
    }
    batch.sourceWidth = std::max(maximumX - minimumX, 0.001f);
    batch.streaks.reserve(maximumDrops);
    batch.instances.reserve(maximumDrops);
    batch.source = source;
}



struct RainCoverExtent
{
    double minX=std::numeric_limits<double>::max(), maxX=-std::numeric_limits<double>::max(), minZ=std::numeric_limits<double>::max(), maxZ=-std::numeric_limits<double>::max();
    float highestBottom=-std::numeric_limits<float>::max();
    bool valid=false;

    bool MayShelter(const XMFLOAT3& p) const
    {
        if(!valid)return true;
        return !(p.y+.10f>=highestBottom || p.x<minX || p.x>maxX || p.z<minZ || p.z>maxZ);
    }
};

inline RainCoverExtent SailingRainCoverExtent(bool walkMap)
{
    RainCoverExtent box;
    // Both town roof maps may participate on land. At sea the dynamic and
    // static scene colliders are the complete set of possible rain covers.
    if(g_game.scene!=SceneKind::WorldMap || (!walkMap && IsWorldIslandWalk()))return box;
    for(size_t i=0;i<SceneColliderCount();++i) {
        const auto& c=SceneColliderAt(i);
        if(c.trigger || !c.heightLimited)continue;
        const float bottom=c.centerY-c.halfY;
        const double span=c.box ? std::abs(double(c.halfX))+std::abs(double(c.halfZ)) : std::abs(double(c.radius));
        if(!std::isfinite(c.position.x) || !std::isfinite(c.position.z) || !std::isfinite(bottom) ||
            !std::isfinite(span) || (c.box && !std::isfinite(c.yaw)) ||
            (!c.box && !std::isfinite((c.radius+.02f)*(c.radius+.02f))))return {};
        const double extent=span*1.001+.25;
        box.minX=std::min(box.minX,c.position.x-extent);
        box.maxX=std::max(box.maxX,c.position.x+extent);
        box.minZ=std::min(box.minZ,c.position.z-extent);
        box.maxZ=std::max(box.maxZ,c.position.z+extent);
        box.highestBottom=std::max(box.highestBottom,bottom);
    }
    box.valid=true;
    return box;
}

inline double OpenSeaGroundRadius(const XMFLOAT3& eye)
{
    if(g_game.scene!=SceneKind::WorldMap || IsIslandInteractionScene())return 0.0;
    double clearRadius=std::numeric_limits<double>::max();
    for(const auto& island:g_game.islands) {
        if(IslandOmittedForOceanInspection(island))continue;
        // Authored terrain uses triangle support and may extend beyond its coast.
        if(IsRebuiltGoldenwake(island))return 0.0;
        // Ordinary outlines clamp at 1.22 radii; generated coasts have at most
        // 1 + .13 + .075 + .025 radii. The ground query also uses a 4-unit margin.
        const float scale=island.stableIslandId ? island.explorationLayout.scale : island.radius;
        if(!std::isfinite(scale) || !std::isfinite(island.position.x) ||
            !std::isfinite(island.position.z))return 0.0;
        const double halfExtent=1.25*std::max(1.0,std::abs(static_cast<double>(scale)))+4.25;
        const double dx=std::abs(static_cast<double>(island.position.x)-eye.x);
        const double dz=std::abs(static_cast<double>(island.position.z)-eye.z);
        clearRadius=std::min(clearRadius,std::max(dx,dz)-halfExtent);
    }
    return clearRadius;
}


// The trajectory is already centred in its tile. Exact ties and long
// interruptions retain std::remainder's nearest-even quotient.
inline double WrapIncrement(double z,double span){
    const double half=span*.5;
    if(z>-half && z<half)return z;
    if(z>half && z<span)return z-span;
    if(z< -half && z> -span)return z+span;
    return std::remainder(z,span);
}
// The quotient of two binary32 values is used only for a small integer
// truncation. The binary64 product then has at most 40 significant bits.
inline float WrapCell(float value,float center,float span){
    const float half=span*.5f;
    const float d=value-center+half;
    const double q=double(d)/double(span);
    if(!(std::abs(q)<65536.))return WeatherWrapNear(value,center,span);
    float t=float(double(d)-double(int(q))*double(span));
    if(t<0.f)t+=span;
    return center+t-half;
}
// Early reject only empty ground queries. Near land keep the authored shore,
// pier and actual terrain tests, including both endpoints of each streak.
struct GroundBounds{
    struct Extent{float x,z,r;};
    const Island* cove=nullptr;
    std::array<Extent,24> boxes{};
    unsigned count=0;
    bool valid=false;
    void Build(const XMFLOAT3& eye,float range){
        if(g_game.scene!=SceneKind::WorldMap || IsIslandInteractionScene())return;
        for(const auto& island:g_game.islands){
            if(IslandOmittedForOceanInspection(island))continue;
            if(IsRebuiltGoldenwake(island))return;
            const float scale=PirateGullhook::IsCove(island)?PirateGullhook::WaterRadius:
                island.stableIslandId?island.explorationLayout.scale:island.radius;
            if(!std::isfinite(scale)||!std::isfinite(island.position.x)||!std::isfinite(island.position.z))return;
            const float r=1.25f*std::max(1.f,std::abs(scale))+4.5f;
            if(std::abs(eye.x-island.position.x)>r+range||std::abs(eye.z-island.position.z)>r+range)continue;
            if(count>=boxes.size())return;
            if(PirateGullhook::IsCove(island))cove=&island;
            boxes[count++]={island.position.x,island.position.z,r};
        }
        valid=true;
    }
    bool Open(const XMFLOAT3& p)const{
        if(!valid)return false;
        for(unsigned i=0;i<count;++i){
            const auto& a=boxes[i];
            const float dx=p.x-a.x,dz=p.z-a.z;
            if(dx*dx+dz*dz<=a.r*a.r)return false;
        }
        return true;
    }
};

inline void BuildStreaks(float timeSeconds, const XMFLOAT3& eyePosition,
    const XMMATRIX& view, const XMMATRIX& projection)
{
    PirateRainObservation::CpuScope prepareCpu(PirateRainObservation::CpuStage::Prepare);
    ObserveRevision();
    ClearDrawCache();
    const auto& settings = PirateRainVisual::settings;
    if (!settings.airborneEnabled) { ResetMotion(); return; }
    const bool enhanced = settings.downpourEnabled;
    const float opacityScale = PirateRainVisual::Bounded(settings.rainOpacity, 0.0f, enhanced ? 4.0f : 2.0f);
    const float widthScale = PirateRainVisual::Bounded(settings.rainWidth, 0.25f, 2.0f);
    const float speedScale = PirateRainVisual::Bounded(settings.rainSpeed, 0.5f, 2.0f);
    const float trailScale = PirateRainVisual::Bounded(settings.rainTrail, 0.2f, 2.0f);
    const float windScale = PirateRainVisual::Bounded(settings.rainWind, 0.0f, 2.0f);
    AdvanceMotion(timeSeconds, speedScale, windScale);
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const XMFLOAT3 weatherFocus = PirateViewRain::WeatherPosition(eyePosition);
    const WeatherFieldSample focusField = SampleWeatherFieldCpu({weatherFocus.x, weatherFocus.z});
    const RainState focusRain = ResolveRainState(focusField, ResolveCloudState(focusField));
    if (focusRain.precipitation <= 0.001f || PirateViewRain::WeightAt(eyePosition.y)<=0.f) return;

    // Exposure belongs to the viewer's wet lens and audio. A sheltered viewer
    // must still see rainfall outside; shelter is tested at each world drop.
    const float stormStrength = Clamp01(LocalWeatherStorm(weather));
    const float localWind = LocalWeatherWind(weather);
    const float routeSpread = std::max(EditorRouteA(EditorTarget::Rain), 0.05f) *
        (enhanced ? PirateRainVisual::Bounded(settings.coverageScale, 0.5f, 1.5f, 0.85f) : 1.0f);
    const float routeHeight = std::max(EditorRouteB(EditorTarget::Rain), 0.05f);
    const float routeSpeed = std::max(EditorRouteC(EditorTarget::Rain), 0.05f);
    const float fallRange = (enhanced ? PirateRainVisual::Bounded(settings.volumeHeight, 8.0f, 60.0f, 18.0f) :
        26.0f) * routeHeight;
    const float downpour = PirateRainVisual::DownpourAmount(focusRain.precipitation);
    const float brightness = enhanced ? PirateRainVisual::Bounded(settings.rainBrightness, 0.0f, 3.0f, 1.35f) : 1.0f;
    XMFLOAT4X4 projectionValues{};
    XMStoreFloat4x4(&projectionValues, projection);
    const float pixelsPerMetreAtUnitDepth = std::max(0.001f, std::abs(projectionValues._22) *
        static_cast<float>(std::max<UINT>(SceneRenderHeight(), 1)) * 0.5f);
    const XMFLOAT2 windDirection = Normalize2D(g_game.windDirection, OceanWindDirection(GameClockSeconds()));
    const XMMATRIX inverseView = XMMatrixInverse(nullptr, view);
    const RenderFrustum frustum = BuildRenderFrustum(view, projection);
    const XMFLOAT3 sunDirection = WeatherSunWorldDirection(GameClockSeconds());
    const XMFLOAT3 sunColor = WeatherSunColor(weather);
    const float sunStrength = WeatherDirectSunStrength(weather, sunDirection);
    const float lightning = Clamp01(g_game.lightningFlashIntensity);
    const float ambient = 0.18f + weather.day * 0.44f + weather.twilight * 0.10f;

    const bool efficient=Frame45::plan.on && enhanced && g_game.scene==SceneKind::WorldMap;
    const double clearRadius=OpenSeaGroundRadius(eyePosition);
    GroundBounds groundBounds;
    const float queryRange=layers.back().span*routeSpread*.5f+2.f;
    if(efficient && clearRadius<=queryRange)groundBounds.Build(eyePosition,queryRange);
    const int shoreIndex=g_game.activeWorldIslandIndex;
    const Island* cove=PiratePrologue::Active() && IsWorldIslandWalk() &&
        IsValidWorldIslandIndex(shoreIndex) && PirateGullhook::IsCove(g_game.islands[shoreIndex])
        ? &g_game.islands[shoreIndex] : nullptr;
    // The cove also has walkable roofs. Always apply the baked map there.
    // Bounds only reject empty candidates. At each surviving drop retain
    // the authored orientation, radius, height and door state tests.
    const bool shore=efficient && cove;
    const RainCoverExtent roof=SailingRainCoverExtent(shore);
    struct Shelter{
        const SceneCollider* box;
        float top,bottom;
        double x,z,half;
    };
    constexpr int side=16;
    static std::vector<Shelter> shelters;
    static std::array<std::vector<unsigned>,side*side> covers;
    shelters.clear();
    const auto gridIndex=[&](double d){
        const double cell=side*.5+d*(side*.5/std::max(1.,double(queryRange)));
        return int(std::clamp(cell,0.,double(side-1)));
    };
    const bool indexed=efficient && roof.valid && (shore || !g_townCollisionIndexActive);
    const bool grid=indexed && SceneColliderCount()>=20 && std::isfinite(eyePosition.x) &&
        std::isfinite(eyePosition.z) && std::isfinite(queryRange);
    if(indexed){
        if(grid)for(auto& v:covers)v.clear();
        for(size_t i=0,n=SceneColliderCount();i<n;++i){
            const auto& c=SceneColliderAt(i);
            if(c.trigger || !c.heightLimited || !IsSceneColliderActive(c))continue;
            const double extent=c.box?std::abs(double(c.halfX))+std::abs(double(c.halfZ)):std::abs(double(c.radius));
            const unsigned slot=unsigned(shelters.size());
            shelters.push_back({&c,c.centerY+c.halfY,c.centerY-c.halfY,
                c.position.x,c.position.z,extent*1.001+.25});
            if(grid){
                const auto& s=shelters.back();
                double dx=s.x-eyePosition.x,dz=s.z-eyePosition.z;
                const int hi=gridIndex(dx+s.half),end=gridIndex(dz+s.half);
                // All off-tile candidates map conservatively to edge cells.
                for(int z=gridIndex(dz-s.half);z<=end;++z)
                    for(int x=gridIndex(dx-s.half);x<=hi;++x)
                        covers[z*side+x].push_back(slot);
            }
        }
    }
    const auto hasCover=[&](const XMFLOAT3& p){
        if(shore && TownPreviewHasRainCover(p))return true;
        if(!roof.MayShelter(p))return false;
        if(!indexed || !std::isfinite(p.x) || !std::isfinite(p.z))return ScenePointHasRainCover(p);
        const auto test=[&](const Shelter& o){
            if(o.top<=p.y+.22f || o.bottom<=p.y+.10f ||
               std::abs(p.x-o.x)>o.half || std::abs(p.z-o.z)>o.half)return false;
            return SceneColliderContainsXZ(*o.box,p,.02f);
        };
        if(grid){
            const int x=gridIndex(double(p.x)-eyePosition.x),z=gridIndex(double(p.z)-eyePosition.z);
            for(unsigned i:covers[z*side+x])if(test(shelters[i]))return true;
        }else for(const auto& o:shelters)if(test(o))return true;
        return false;
    };
    // Streaks only need an approximation for clipping. On Gullhook the height
    // function and deck ramp also work outside the loaded collision grid.
    // Only the immutable single-cove function and the open ocean can be
    // queried off-thread. Leave grid rebuilds, walkable decks and terrain
    // support to SceneVisualGroundY on the render thread.
    const auto islandFloor=[&](const XMFLOAT3& p,float& y){
        if(cove)return false;
        y=.02f;
        if(std::abs(static_cast<double>(p.x)-eyePosition.x)<clearRadius &&
           std::abs(static_cast<double>(p.z)-eyePosition.z)<clearRadius)return true;
        if(!groundBounds.valid || std::abs(p.x-eyePosition.x)>queryRange ||
            std::abs(p.z-eyePosition.z)>queryRange)return false;
        if(groundBounds.Open(p))return true;
        if(groundBounds.count!=1 || !groundBounds.cove)return false;
        const auto& island=*groundBounds.cove;
        const float x=p.x-island.position.x,z=p.z-island.position.z;
        const float distance=std::sqrt(x*x+z*z);
        const float angle=std::atan2(z,x);
        const float radius=PirateGullhook::WaterRadius*IslandTerrainOutlineAtAngle(island,angle);
        // When d <= 0 the authored shelf height is nonpositive. The rain
        // floor is already clamped to the sea surface plus two centimetres.
        if(distance<radius && distance<=radius*.96f+4.f)
            y=std::max(.02f,PirateGullhook::Height(x,z,radius));
        return true;
    };
    const auto rainGround=[&](const XMFLOAT3& p) {
        if(cove){
            const float u=(p.z-cove->position.z-PirateGullhook::PierOuter)/(PirateGullhook::PierInner-PirateGullhook::PierOuter);
            const float pier=std::abs(p.x-cove->position.x-PirateGullhook::PierX)<.56f && u>=0 && u<=1 ?
                PirateGullhook::PierPoint(u).y : .02f;
            // The authored cove never changes. Fill one-metre cells lazily
            // and interpolate, keeping full precision for actual rain impacts.
            constexpr int side=201;
            static std::array<float,side*side> heights{};
            const float x=p.x-cove->position.x+100.f,z=p.z-cove->position.z+100.f;
            if(!(x>=0 && z>=0 && x<side-1 && z<side-1))return pier;
            const auto at=[&](int i,int j){
                float& h=heights[i+j*side];
                if(h==0.f)h=std::max(.02f,IslandWorldHeightAt(*cove,cove->position.x+i-100.f,cove->position.z+j-100.f));
                return h;
            };
            const int i=int(x),j=int(z);
            const float a=at(i,j)*(1-(x-i))+at(i+1,j)*(x-i);
            const float b=at(i,j+1)*(1-(x-i))+at(i+1,j+1)*(x-i);
            return std::max(pier,a*(1-(z-j))+b*(z-j));
        }
        float y=.02f;
        return islandFloor(p,y)?y:SceneVisualGroundY(p);
    };
    const auto wrap=[efficient](float value,float center,float period){
        return efficient?WrapCell(value,center,period):WeatherWrapNear(value,center,period);
    };
    // Split the independent trajectory calculation only. The scene's mutable
    // terrain/collider caches and DX11 context are owned by the render thread.
    // Each range writes disjoint DropMotion indexes. All workers join before
    // a new tick, and the renderer replays the original layer/drop order.
    struct Pending {
        Streak streak;
        XMFLOAT3 position,low;
        float nearFade,cloudFade,focus,transmission,fade,tip;
    };
    struct Shard {std::vector<Pending> layer[3];};
    static std::array<Shard,3> scratch;
    struct Slice {int start=0,count=0;float requested=0.f;};
    std::array<Slice,3> slices{};
    int prototypeOffset = 0;
    int totalCandidates=0;
    auto& statistics = PirateRainVisual::statistics;
    for (std::size_t layerIndex=0;layerIndex<layers.size();++layerIndex) {
        const auto& layer=layers[layerIndex];
        statistics.requested[layerIndex]=PirateRainVisual::RequestedLayerDensity(layerIndex,focusRain.precipitation);
        statistics.effective[layerIndex]=PirateRainVisual::EffectiveLayerDensity(layerIndex,focusRain.precipitation);
        statistics.limited|=statistics.requested[layerIndex]>statistics.effective[layerIndex]+.001f;
        const float requested=static_cast<float>(layer.count)*statistics.effective[layerIndex];
        const int n=std::min(layer.count*16,static_cast<int>(std::ceil(requested)));
        statistics.candidates[layerIndex]=static_cast<size_t>(n);
        slices[layerIndex]={prototypeOffset,n,requested};
        prototypeOffset+=layer.count;
        totalCandidates+=n;
    }
    const bool concurrent=efficient && totalCandidates>=5000;
    const int jobs=concurrent?3:1;
    if(concurrent){
        for(auto& work:scratch)for(size_t j=0;j<3;++j){
            auto& list=work.layer[j];list.clear();
            list.reserve((slices[j].count+jobs-1)/jobs);
        }
    }
    const auto run=[&](int worker){
    for (std::size_t layerIndex=0;layerIndex<layers.size();++layerIndex) {
        const auto& layer=layers[layerIndex];
        const float span=layer.span*routeSpread;
        const float requestedCount=slices[layerIndex].requested;
        const int offset=slices[layerIndex].start;
        const int count=slices[layerIndex].count;
        const int first=count*worker/jobs,limit=count*(worker+1)/jobs;
        for (int n=first;n<limit;++n)
        {
            // Original candidates retain their exact hashes at 100%. Added
            // candidates use a separate stable range, so adjusting one layer
            // never relocates the original candidates of another layer.
            const int id = n < layer.count ? offset + n : enhanced ?
                static_cast<int>(prototypeDrops + layerIndex * 20000) + n - layer.count :
                static_cast<int>(prototypeDrops) + offset + n - layer.count;
            const float densityFade = Clamp01(requestedCount - static_cast<float>(n));
            const float seedX = WeatherHash01(id, 71);
            const float seedZ = WeatherHash01(id, 72);
            const float seedY = WeatherHash01(id, 73);
            const float sizeSeed = WeatherHash01(id, 74);
            // Different terminal speeds break the old marching sheet. Tilt,
            // displacement and billboard long axis all use these same values.
            const float terminalSpeed = (10.0f + sizeSeed * 8.0f + localWind * 3.0f) * routeSpeed;
            const float fallSpeed = terminalSpeed * speedScale;
            const float tilt = (0.08f + localWind * 0.34f + stormStrength * 0.13f +
                (sizeSeed - 0.5f) * 0.045f) * windScale;
            const float tiltSin = std::sin(tilt);
            const float tiltCos = std::max(0.25f, std::cos(tilt));
            const float baseDriftSpeed = (0.24f + localWind * 0.65f + stormStrength * 0.38f) *
                (0.78f + WeatherHash01(id, 77) * 0.44f);
            const float driftSpeed = baseDriftSpeed * speedScale * windScale;
            const float pathRange = fallRange / tiltCos;
            float pathDistance = efficient ? 0.f : std::fmod(seedY * pathRange + motion.falling * terminalSpeed, pathRange);
            if (pathDistance < 0.0f) pathDistance += pathRange;
            // Enhanced rain tiles a falling WORLD lattice around the eye. A
            // raised/free camera no longer leaves the rain's 26 m ground slab.
            // Coordinates remain fixed between wrap boundaries, which fade.
            // Integrate each active drop's velocity components. Current wind
            // and tilt never multiply the whole historical elapsed time.
            const std::size_t motionIndex = layerIndex == 0 ? static_cast<std::size_t>(n) :
                layerIndex == 1 ? 3840u + static_cast<std::size_t>(n) : 15360u + static_cast<std::size_t>(n);
            auto& trajectory = dropMotion[motionIndex];
            if (enhanced)
            {
                if (trajectory.epoch != motionEpoch || timeSeconds < trajectory.previousTime)
                {
                    trajectory = {};
                    trajectory.previousTime = timeSeconds;
                    trajectory.epoch = motionEpoch;
                }
                const double elapsed = static_cast<double>(timeSeconds - trajectory.previousTime);
                const double horizontalVelocity = (driftSpeed + fallSpeed * tiltSin) * routeSpread;
                trajectory.x = efficient ? WrapIncrement(trajectory.x + elapsed * horizontalVelocity * windDirection.x, span) : std::remainder(trajectory.x + elapsed * horizontalVelocity * windDirection.x, span);
                trajectory.z = efficient ? WrapIncrement(trajectory.z + elapsed * horizontalVelocity * windDirection.y, span) : std::remainder(trajectory.z + elapsed * horizontalVelocity * windDirection.y, span);
                trajectory.y = efficient ? WrapIncrement(trajectory.y - elapsed * fallSpeed * tiltCos, fallRange) : std::remainder(trajectory.y - elapsed * fallSpeed * tiltCos, fallRange);
                trajectory.previousTime = timeSeconds;
            }
            const float tiledY = enhanced ? wrap(seedY * fallRange +
                static_cast<float>(trajectory.y), eyePosition.y + fallRange * 0.10f, fallRange) : 0.0f;
            const float cycle = enhanced ? (tiledY - eyePosition.y + fallRange * 0.40f) / fallRange :
                pathDistance / pathRange;
            const float cycleFade = SmoothStep01(cycle / 0.07f) * SmoothStep01((1.0f - cycle) / 0.10f);
            if (cycleFade <= 0.001f) continue;
            const float travel = motion.drifting * baseDriftSpeed + pathDistance * tiltSin;
            const float x = wrap(seedX * span + (enhanced ? static_cast<float>(trajectory.x) :
                travel * windDirection.x * routeSpread), eyePosition.x, span);
            const float z = wrap(seedZ * span + (enhanced ? static_cast<float>(trajectory.z) :
                travel * windDirection.y * routeSpread), eyePosition.z, span);
            const float dx = x - eyePosition.x, dz = z - eyePosition.z;
            const float distance = std::sqrt(dx * dx + dz * dz);
            const float outer = layer.outerRadius * routeSpread;
            // Both wrap edges lie outside this circular fade. Middle/far
            // shells overlap softly, instead of switching density at a line.
            float edgeFade = SmoothStep01((outer - distance) / std::max(outer * 0.22f, 0.1f));
            if (layer.innerRadius > 0.0f)
                edgeFade *= SmoothStep01((distance - layer.innerRadius * routeSpread) /
                    std::max(layer.innerRadius * routeSpread * 0.35f, 0.1f));
            if (edgeFade <= 0.001f) continue;

            const float horizontalSpeed = (driftSpeed + fallSpeed * tiltSin) * routeSpread;
            const float descentAge = pathDistance / fallSpeed;
            const XMFLOAT3 birth{x - windDirection.x * horizontalSpeed * descentAge,
                0.0f, z - windDirection.y * horizontalSpeed * descentAge};
            const float bottom = enhanced ? tiledY : rainGround(birth) +
                0.20f + fallRange - pathDistance * tiltCos;
            const float cloudTopFade=PirateViewRain::WeightAt(bottom);
            if(cloudTopFade<=0.f)continue;
            const XMFLOAT3 position{x, bottom, z};
            XMVECTOR towardEye = XMVectorSubtract(XMLoadFloat3(&eyePosition), XMLoadFloat3(&position));
            const float eyeDistance = XMVectorGetX(XMVector3Length(towardEye));
            const float nearFade = SmoothStep01((eyeDistance - 0.65f) / 1.10f);
            if (nearFade <= 0.001f) continue;

            const float speed = std::sqrt(horizontalSpeed * horizontalSpeed +
                fallSpeed * fallSpeed * tiltCos * tiltCos);
            // In a squall, a long exposure makes nearby drops cut bright bars
            // across the water. Limit the angular length smoothly, retaining
            // the unmodified fall velocity, wind and world-space shelter test.
            const float shutterBase = 0.028f + sizeSeed * 0.018f + stormStrength * 0.006f;
            const float squall = SmoothStep01((stormStrength - 0.12f) / 0.73f);
            // In a daylight squall a shorter shutter resolves the fast drops.
            // Keep the drops, depth tests and wind trajectories in world space.
            const float openSea = g_game.scene==SceneKind::WorldMap ? squall : 0.f;
            const float exposure = (0.012f + sizeSeed * 0.010f)*(1.f-.41f*openSea);
            const float angularSpeed = speed / std::max(eyeDistance, 0.65f);
            const float ratio = angularSpeed * exposure / 0.061f;
            const float shutter = (shutterBase + squall *
                (exposure / std::sqrt(1.0f + ratio * ratio) - shutterBase)) * trailScale;
            XMFLOAT3 scale = ApplyEditorScale({layer.width * (0.72f + sizeSeed * 0.52f) * widthScale,
                speed * shutter, 1.0f}, EditorTarget::Rain);
            const float viewDepth = XMVectorGetZ(XMVector3TransformCoord(XMLoadFloat3(&position), view));
            // Far rain stays a collection of depth-tested falling streaks.
            // A gradual width/opacity gain supplies the veil without a screen
            // overlay, giant fog card or additional storm energy.
            const float veil = enhanced && settings.farVeilEnabled ? downpour *
                SmoothStep01((distance - 12.0f * routeSpread) / (30.0f * routeSpread)) : 0.0f;
            scale.x *= 1.0f + (PirateRainVisual::Bounded(settings.farVeilWidth, 1.0f, 6.0f, 2.5f) - 1.0f) * veil;
            if (enhanced)
            {
                const float pixelWidth = PirateRainVisual::Bounded(settings.minimumPixelWidth, 0.0f, 3.0f, 1.25f);
                const float minimumWidth = pixelWidth * std::max(viewDepth, 0.0f) /
                    (pixelsPerMetreAtUnitDepth * batch.sourceWidth);
                // Near defocus spreads the same light over a larger footprint.
                const float blur = 1.0f - SmoothStep01((eyeDistance - 1.8f) / 9.5f);
                scale.x = std::max(scale.x, minimumWidth) * (1.0f + squall *
                    (0.65f * blur + 0.34f * veil));
            }
            XMVECTOR up = XMVector3Normalize(XMVectorSet(-windDirection.x * horizontalSpeed,
                fallSpeed * tiltCos, -windDirection.y * horizontalSpeed, 0));
            XMVECTOR right = XMVector3Cross(up, towardEye);
            if (XMVectorGetX(XMVector3LengthSq(right)) < 0.000001f)
            {
                right = XMVectorSubtract(inverseView.r[0], XMVectorScale(up,
                    XMVectorGetX(XMVector3Dot(inverseView.r[0], up))));
                if (XMVectorGetX(XMVector3LengthSq(right)) < 0.000001f)
                    right = XMVector3Cross(up, std::abs(XMVectorGetZ(up)) < 0.9f ?
                        XMVectorSet(0, 0, 1, 0) : XMVectorSet(1, 0, 0, 0));
            }
            right = XMVector3Normalize(right);
            const XMMATRIX world(XMVectorScale(right, scale.x),
                XMVectorScale(up, scale.y), XMVectorScale(XMVector3Cross(right, up), scale.z),
                XMVectorSet(x, bottom, z, 1.0f));
            const auto& bounds = batch.source->localBounds;
            XMFLOAT3 boundsCenter{};
            XMStoreFloat3(&boundsCenter, XMVector3TransformCoord(XMLoadFloat3(&bounds.center), world));
            const float boundsRadius = bounds.radius * std::max({std::abs(scale.x), std::abs(scale.y), std::abs(scale.z)});
            // Reject invisible candidates BEFORE weather/ground/shelter work.
            // Bounds use actual edited geometry, including its off-centre span.
            if (!IsSphereVisibleInFrustum(frustum, boundsCenter, boundsRadius + 0.35f)) continue;
            const XMFLOAT2 weatherPosition{weatherFocus.x + dx, weatherFocus.z + dz};
            const auto field = SampleWeatherFieldCpu(weatherPosition);
            const auto rain = ResolveRainState(field, ResolveCloudState(field));
            const float occupancy = SmoothStep01((rain.precipitation - WeatherHash01(id, 79)) / 0.12f);
            if (occupancy <= 0.001f) continue;
            const XMFLOAT3 center{x,0.f,z};
            float ground=0.f;
            const bool deferred=concurrent && !islandFloor(center,ground);
            if(!concurrent)ground=rainGround(center);
            const float groundFade=deferred?-1.f:SmoothStep01((bottom-ground-.10f)/.85f);
            if(!deferred && groundFade<=.001f)continue;
            // A long streak may cross a roof or slope while its centre is
            // still outside. Use the prepared source's actual vertical span,
            // including edited geometry, rather than a hard-coded rain length.
            XMFLOAT3 end0{}, end1{};
            XMStoreFloat3(&end0, XMVector3TransformCoord(
                XMVectorSet(bounds.center.x, bounds.minY, bounds.center.z, 1.0f), world));
            XMStoreFloat3(&end1, XMVector3TransformCoord(
                XMVectorSet(bounds.center.x, bounds.maxY, bounds.center.z, 1.0f), world));
            const XMFLOAT3& lowerEnd = end0.y < end1.y ? end0 : end1;
            float tipGround=0.f;
            const bool lowDeferred=concurrent && !islandFloor(lowerEnd,tipGround);
            if(!concurrent)tipGround=rainGround(lowerEnd);
            const float tipFade=lowDeferred?-1.f:SmoothStep01((lowerEnd.y-tipGround-.06f)/.55f);
            if(!lowDeferred && tipFade<=.001f)continue;
            // The complete helper covers both baked town roofs and current
            // active scene colliders. It remains the existing yaw-based cover
            // approximation, not a new pitched-ship/enemy rain collision map.
            if (!concurrent && (hasCover(position) || hasCover(lowerEnd))) continue;

            const float sunFacing = Clamp01(-XMVectorGetX(XMVector3Dot(
                XMVector3Normalize(towardEye), XMLoadFloat3(&sunDirection))));
            const float sunScatter = sunStrength * std::pow(sunFacing, 5.0f) * 0.48f;
            Streak streak;
            XMStoreFloat4x4(&streak.world, world);
            streak.light = {
                Clamp01((ambient + weather.hazeColor.x * 0.22f + sunColor.x * sunScatter + lightning * 0.30f) * brightness),
                Clamp01((ambient + weather.hazeColor.y * 0.22f + sunColor.y * sunScatter + lightning * 0.33f) * brightness),
                Clamp01((ambient + weather.hazeColor.z * 0.22f + sunColor.z * sunScatter + lightning * 0.38f) * brightness)};
            const float veilOpacity = 1.0f + (PirateRainVisual::Bounded(settings.farVeilStrength, 0.0f, 3.0f, 1.35f) - 1.0f) * veil;
            streak.opacity=layer.opacity*opacityScale*veilOpacity*densityFade*occupancy*edgeFade*cycleFade;
            const float focus=SmoothStep01((eyeDistance-1.8f)/9.5f);
            const float attenuation=1.f-squall*(.57f-.39f*focus+.11f*veil);
            const float transmission=.043f+.086f*focus+.040f*sizeSeed+.061f*sunScatter;
            const float exposureFactor=1.f-openSea*(1.f-transmission);
            streak.viewDepth=viewDepth;
            if(concurrent){
                scratch[worker].layer[layerIndex].push_back({streak,position,lowerEnd,nearFade,cloudTopFade,attenuation,exposureFactor,groundFade,tipFade});
                continue;
            }
            streak.opacity=streak.opacity*std::min(groundFade,tipFade)*nearFade*cloudTopFade;
            streak.opacity*=attenuation;
            streak.opacity*=exposureFactor;
            if(!enhanced)streak.opacity=Clamp01(streak.opacity);
            batch.streaks.push_back(streak);
            ++statistics.visible[layerIndex];
        }
    }
    };
    if(!concurrent)run(0);
    else{
        // A saturated Windows worker pool can delay a one-millisecond job
        // for an entire frame. After an expensive join, run exactly the same
        // ranges on the simulation thread for a short time, then try again.
        static unsigned localTicks=0;
        if(localTicks){
            --localTicks;
            for(int i=0;i<jobs;++i)run(i);
        }else{
            std::future<void> results[2];
            for(int i=1;i<jobs;++i){
                try{results[i-1]=std::async(std::launch::async,run,i);}
                catch(const std::system_error&){run(i);}
                catch(const std::bad_alloc&){run(i);}
            }
            run(0);
            const auto join=std::chrono::steady_clock::now();
            for(auto& result:results)if(result.valid())result.get();
            if(std::chrono::steady_clock::now()-join>std::chrono::microseconds(2350))localTicks=52;
        }
        for(size_t i=0;i<layers.size();++i)for(const auto& range:scratch){
            for(const auto& hit:range.layer[i]){
                const auto& p=hit.position;
                const float a=hit.fade>=0?hit.fade:SmoothStep01((p.y-rainGround({p.x,0.f,p.z})-.10f)/.85f);
                if(a<=.001f)continue;
                const auto& low=hit.low;
                const float b=hit.tip>=0?hit.tip:SmoothStep01((low.y-rainGround(low)-.06f)/.55f);
                if(b<=.001f || hasCover(p) || hasCover(low))continue;
                auto streak=hit.streak;
                streak.opacity=streak.opacity*std::min(a,b)*hit.nearFade*hit.cloudFade;
                streak.opacity*=hit.focus;
                streak.opacity*=hit.transmission;
                batch.streaks.push_back(streak);
                ++statistics.visible[i];
            }
        }
    }
    prepareCpu.Finish();
    PirateRainObservation::CpuScope sortCpu(PirateRainObservation::CpuStage::Sort);
    std::sort(batch.streaks.begin(), batch.streaks.end(), [](const Streak& a, const Streak& b) {
        return a.viewDepth > b.viewDepth;
    });
}

inline void Submit(const XMMATRIX& view, const XMMATRIX& projection, float timeSeconds)
{
    PirateRainObservation::CpuScope submitCpu(PirateRainObservation::CpuStage::Submit);
    if (!batch.source || batch.streaks.empty()) return;
    batch.instances.clear();
    for (const auto& streak : batch.streaks)
    {
        const auto& world = streak.world;
        batch.instances.push_back({
            {world._11, world._12, world._13, world._14},
            {world._21, world._22, world._23, world._24},
            {world._31, world._32, world._33, world._34},
            {world._41, world._42, world._43, world._44},
            {streak.light.x, streak.light.y, streak.light.z, streak.opacity}});
    }
    PirateRainInstances::Draw(g_weatherRainMesh, batch.instances, view, projection, timeSeconds);
    PirateRainVisual::statistics.drawCalls = 1;
}
}

void DrawWeatherWorldRain(float timeSeconds, const XMFLOAT3& eyePosition,
    const XMMATRIX& view, const XMMATRIX& projection)
{
    PirateRainAirborne::ObserveRevision();
    if (!PirateRainVisual::settings.airborneEnabled ||
        PirateRainVisual::Bounded(PirateRainVisual::settings.rainDensity, 0.0f, 4.0f) <= 0.0f ||
        PirateRainVisual::Bounded(PirateRainVisual::settings.rainOpacity, 0.0f, 4.0f) <= 0.0f)
    {
        PirateRainAirborne::ClearDrawCache();
        PirateRainAirborne::ResetMotion();
        return;
    }
    PirateRainAirborne::PrepareBatch(OriginalWeatherRainGeometryStorage80y());
    if (!PirateRainAirborne::batch.source) return;
    PirateRainAirborne::BuildStreaks(timeSeconds, eyePosition, view, projection);
    if (PirateRainAirborne::batch.streaks.empty()) return;
    g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    g_renderer.context->OMSetDepthStencilState(g_renderer.fogDepthState.Get(), 0);
    PirateRainAirborne::Submit(view, projection, timeSeconds);
    g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    g_renderer.context->OMSetDepthStencilState(g_renderer.depthState.Get(), 0);
}
