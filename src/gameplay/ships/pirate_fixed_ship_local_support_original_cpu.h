#pragma once
// Include after the complete original support cache. Default cache lifetime and
// identity refresh/rail timer/Query ordering stay at their original calls.
inline bool FixedShipLocalSupport(const XMFLOAT3&,float,float&);
struct FixedShipLocalSupportDefaultSourcesCpu
{
    FixedShipSupportCache& SupportCache() const
    {
        static FixedShipSupportCache cache;
        if(!cache.ready)cache.Refresh(XMMatrixIdentity());
        return cache;
    }
    using RailCacheCpu = FixedShipTriangleCache<pirate::fixed_ship::kRailSupportTriangles,true>;
    RailCacheCpu& RailCache() const
    {
        static RailCacheCpu cache;
        if(!cache.ready)cache.Refresh(XMMatrixIdentity());
        return cache;
    }
    bool LocalSupport(const XMFLOAT3& p,float y,float& out) const
    {return FixedShipLocalSupport(p,y,out);}
};
template<class Sources>
bool FixedShipLocalSupportOriginalCpu(const Sources& sources, const XMFLOAT3& local, float maxY, float& height)
{
    auto& cache = sources.SupportCache();
    float best = -1e30f, lowest = 1e30f;
    bool found = cache.Query(local,maxY,best,lowest);
    // The authored upper stair ends 0.02 source units before the landing.
    // Support the capsule across this join only; do not bridge open deck edges
    // or promote an actor underneath the stairs onto the upper deck.
    const float sx = std::abs(local.x) / kFixedShipAssetScale;
    const float sz = local.z / kFixedShipAssetScale;
    const float stairTop = 3.47f * kFixedShipAssetScale;
    if (sx >= 1.115f && sx <= 2.185f && sz >= -3.4751f && sz <= -3.4549f &&
        stairTop <= maxY && stairTop > best)
    { best = stairTop; found = true; }
    if (found) height = best;
    return found;
}

template<class Sources>
bool FixedShipLocalWalkSupportOriginalCpu(const Sources& sources, const XMFLOAT3& local, float maxY, float& height)
{
    float best = -1e30f;
    bool found = sources.LocalSupport(local,maxY,best);
    {
        NavalPerformanceTimer timer(g_navalPerformance.railMs);
        auto& cache = sources.RailCache();
        float railBest, railLowest;
        if (cache.Query(local,maxY,railBest,railLowest))
        { best = std::max(best,railBest); found = true; }
    }
    if (found) height = best;
    return found;
}
