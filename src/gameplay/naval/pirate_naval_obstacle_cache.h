#pragma once

// Read-only deck queries use a conservative broad phase. Expanded rotated
// rectangles include both the circular walking footprint and exit-clearance
// rectangle. Exact tests and original obstacle order remain authoritative.
struct NavalDeckObstacleCache
{
    struct Entry { WorldShipLocalCollider box; float cosine, sine; };
    static constexpr int width = 16, depth = 32;
    std::vector<Entry> entries;
    std::array<std::vector<size_t>,width*depth> cells;
    std::vector<size_t> empty;
    uint64_t revision = ~uint64_t{0};
    int ship=-1;
    ShipHullKind hullKind=ShipHullKind::Adventurer;
    unsigned gates=0;
    float minX = 0, maxX = 0, minZ = 0, maxZ = 0;
    int X(float x) const { return std::clamp(static_cast<int>((x-minX)/std::max(.001f,maxX-minX)*width),0,width-1); }
    int Z(float z) const { return std::clamp(static_cast<int>((z-minZ)/std::max(.001f,maxZ-minZ)*depth),0,depth-1); }
    void Refresh()
    {
        const int selected=g_navalDeckNavigationShip;
        const ShipHullKind kind=NavalDeckNavigationHullKind();
        const unsigned selectedGates=(ShipBoardingLadderDeployed(selected,-1)?1u:0u)|
            (ShipBoardingLadderDeployed(selected,1)?2u:0u);
        if(selected>0 && ship==selected && hullKind==kind && gates==selectedGates &&
            revision==g_worldShipLocalColliderRevision)return;
        std::vector<WorldShipLocalCollider> enemySource;
        if(selected>0) {
            const auto append=[&](const pirate::fixed_ship::Obstacle& obstacle) {
                WorldShipLocalCollider box;
                box.center=FixedShipPoint(obstacle.center);box.half=FixedShipPoint(obstacle.half);box.yaw=obstacle.yaw;
                box.blocksActors=true;enemySource.push_back(box);
            };
            for(const auto& obstacle:ShipHullObstacles(kind))append(obstacle);
            for(int side:{-1,1})append(ShipHullBoardingGateObstacle(kind,side,ShipBoardingLadderDeployed(selected,side)));
        }
        const auto& source=selected>0?enemySource:g_worldShipLocalColliders;
        if (ship==selected && hullKind==kind && gates==selectedGates &&
            revision == g_worldShipLocalColliderRevision && entries.size() == source.size()) return;
        ship=selected;hullKind=kind;gates=selectedGates;
        revision = g_worldShipLocalColliderRevision;
        entries.clear(); entries.reserve(source.size());
        for (auto& cell : cells) cell.clear();
        struct Bounds { float x0,x1,z0,z1; };
        std::vector<Bounds> bounds;
        bounds.reserve(source.size());
        minX = minZ = 1e30f; maxX = maxZ = -1e30f;
        constexpr float radius = kCrewCapsuleRadius + .025f;
        for (const auto& box : source)
        {
            const float c = std::cos(box.yaw), s = std::sin(box.yaw);
            entries.push_back({box,c,s});
            const float x = (box.half.x+radius)*std::abs(c)+(box.half.z+radius)*std::abs(s)+.0001f;
            const float z = (box.half.x+radius)*std::abs(s)+(box.half.z+radius)*std::abs(c)+.0001f;
            bounds.push_back({box.center.x-x,box.center.x+x,box.center.z-z,box.center.z+z});
            minX=std::min(minX,box.center.x-x); maxX=std::max(maxX,box.center.x+x);
            minZ=std::min(minZ,box.center.z-z); maxZ=std::max(maxZ,box.center.z+z);
        }
        for (size_t i=0;i<entries.size();++i)
        {
            if (!entries[i].box.blocksActors || entries[i].box.trigger) continue;
            const auto& b=bounds[i];
            for (int z=Z(b.z0);z<=Z(b.z1);++z)
                for (int x=X(b.x0);x<=X(b.x1);++x) cells[static_cast<size_t>(z*width+x)].push_back(i);
        }
    }
    const std::vector<size_t>& Candidates(const XMFLOAT3& point)
    {
        Refresh();
        if (g_navalPerformance.enabled) ++g_navalPerformance.obstacleQueries;
        if (entries.empty() || point.x<minX || point.x>maxX || point.z<minZ || point.z>maxZ) return empty;
        const auto& result=cells[static_cast<size_t>(Z(point.z)*width+X(point.x))];
        if (g_navalPerformance.enabled) g_navalPerformance.obstacleCandidates += static_cast<unsigned>(result.size());
        return result;
    }
};
inline NavalDeckObstacleCache g_navalDeckObstacles;
