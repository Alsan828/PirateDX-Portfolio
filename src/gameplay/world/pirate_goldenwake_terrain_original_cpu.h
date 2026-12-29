#pragma once
// SAME original storage/cache mathematics and exact Load call positions.
template<class Sources>
inline float GoldenwakeCoastRadiusOriginalTerrainCpu(const Sources& sources, float angle)
{
    sources.Load();
    const float wrapped=angle/XM_2PI-std::floor(angle/XM_2PI);
    const float index=wrapped*512.f;
    const int a=static_cast<int>(index)%512,b=(a+1)%512;
    return sources.Storage().coastRadii[a]+(sources.Storage().coastRadii[b]-sources.Storage().coastRadii[a])*(index-std::floor(index));
}

template<class Sources>
inline float GoldenwakeLocalHeightAtOriginalTerrainCpu(const Sources& sources, float x,float z)
{
    sources.Load();
    // NaN must not reach the float-to-cell integer conversion. Infinite points
    // are outside the finite world bounds; neither case enters the cache.
    if (!std::isfinite(x) || !std::isfinite(z)) return -8.f;
    const uint64_t key=sources.CacheEnabled() ? GoldenwakeRawHeightCache::Key(x,z) : 0;
    float cached=0;
    if (sources.CacheEnabled() &&
        sources.Cache().Find(sources.Generation(),key,cached)) return cached;
    const auto& a=sources.Storage();
    if (x<a.minimum.x || x>a.maximum.x || z<a.minimum.z || z>a.maximum.z) return -8.f;
    const int cell=GoldenwakeCell(z,a.minimum.z,a.maximum.z)*kGoldenwakeHeightGridSize+GoldenwakeCell(x,a.minimum.x,a.maximum.x);
    float best=-8.f;
    for (uint32_t i:a.cells[static_cast<size_t>(cell)])
    {
        float y=0;
        if (SceneTerrainTriangleHeightAt(a.support[i],{x,0,z},0,y,false)) best=std::max(best,y);
    }
    if (sources.CacheEnabled()) sources.Cache().Store(key,best);
    return best;
}

struct GoldenwakeTerrainDefaultSourcesCpu
{
    void Load() const {::LoadGoldenwakeWorldGeometry();}
    const GoldenwakeWorldAsset& Storage() const {return g_goldenwakeWorld;}
    GoldenwakeRawHeightCache& Cache() const {return g_goldenwakeRawHeightCache;}
    bool CacheEnabled() const {return g_goldenwakeRawHeightCacheEnabled;}
    std::uint64_t Generation() const {return g_goldenwakeRawHeightGeneration;}
};
