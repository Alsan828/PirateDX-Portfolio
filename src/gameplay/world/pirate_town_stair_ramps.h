#pragma once

// Collision overlay only. Render meshes, landing surfaces and under-stair
// solids remain authored; validate the complete overlay before changing data.
inline void ApplyGoldenwakeStairRamps(GoldenwakeWorldAsset& asset)
{
    const auto path = GoldenwakeWorldDataPath("goldenwake_stair_ramps.gramp");
    if (!std::filesystem::exists(path))
    {
        if (TownWorldSourceOverrideEnabled()) return; // Independent legacy labs.
        throw std::runtime_error("Missing goldenwake_stair_ramps.gramp beside world bundle");
    }
    pirate::town::Reader reader(path, 32ull * 1024 * 1024);
    reader.header("GRAMP001");
    const auto baseCount = reader.count(16000000);
    const auto removedCount = reader.count(baseCount);
    const auto addedCount = reader.count(1000000);
    const auto flaggedCount = reader.count(1000000);
    if (baseCount != asset.support.size())
        throw std::runtime_error("Stair ramps require matching world collision data");
    auto xyz = [&]() -> XMFLOAT3 {
        const float x=reader.scalar<float>(), y=reader.scalar<float>(), z=reader.scalar<float>();
        pirate::town::RequireFinite(x); pirate::town::RequireFinite(y); pirate::town::RequireFinite(z);
        return {x,y,z};
    };
    auto equal = [](const XMFLOAT3& a, const XMFLOAT3& b) {
        return a.x==b.x && a.y==b.y && a.z==b.z;
    };
    std::vector<uint32_t> removed, flagged;
    std::vector<SceneTerrainTriangle> added;
    removed.reserve(removedCount); flagged.reserve(flaggedCount); added.reserve(addedCount);
    for (uint32_t i=0; i<removedCount; ++i)
    {
        const auto index=reader.scalar<uint32_t>();
        const auto a=xyz(), b=xyz(), c=xyz();
        if (index>=baseCount || (!removed.empty() && index<=removed.back()))
            throw std::runtime_error("Invalid stair support index");
        const auto& old=asset.support[index];
        if (!equal(a,old.a) || !equal(b,old.b) || !equal(c,old.c))
            throw std::runtime_error("Stale stair support overlay; regenerate ramps");
        removed.push_back(index);
    }
    for (uint32_t i=0; i<addedCount; ++i)
    {
        const auto a=xyz(), b=xyz(), c=xyz();
        const double up=(double(b.z)-a.z)*(double(c.x)-a.x)-(double(b.x)-a.x)*(double(c.z)-a.z);
        if (up<=1e-10) throw std::runtime_error("Degenerate or downward stair ramp");
        added.push_back(GoldenwakeTriangle(a,b,c));
    }
    for (uint32_t i=0; i<flaggedCount; ++i)
    {
        const auto index=reader.scalar<uint32_t>();
        const auto lo=xyz(), hi=xyz();
        if (index>=asset.boxes.size() || (!flagged.empty() && index<=flagged.back()))
            throw std::runtime_error("Invalid stair solid index");
        if (!equal(lo,asset.boxes[index].minimum) || !equal(hi,asset.boxes[index].maximum))
            throw std::runtime_error("Stale stair solid overlay; regenerate ramps");
        flagged.push_back(index);
    }
    reader.finish();
    // Compact in place to avoid another whole-world collision allocation.
    size_t destination=0, removal=0;
    for (size_t source=0; source<asset.support.size(); ++source)
    {
        if (removal<removed.size() && source==removed[removal]) { ++removal; continue; }
        if (destination!=source) asset.support[destination]=asset.support[source];
        ++destination;
    }
    asset.support.resize(destination);
    asset.support.insert(asset.support.end(),added.begin(),added.end());
    for (const auto index:flagged) asset.boxes[index].walkStep=true;
}
