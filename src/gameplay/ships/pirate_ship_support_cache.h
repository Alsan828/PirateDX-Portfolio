#pragma once
#include <cstring>
#include "diagnostics/performance/pirate_naval_performance.h"

inline bool FixedShipRailTriangleHeight(const XMFLOAT3&, const XMFLOAT3&,
    const XMFLOAT3&, const XMFLOAT3&, float&);

// Pose-keyed support geometry. The grid only rejects triangles whose expanded
// XZ bounds cannot contain the query; the original barycentric test is retained.
template<const auto& SourceTriangles, bool Rail = false>
struct FixedShipTriangleCache
{
    struct Triangle { XMFLOAT3 a, b, c; float minX, maxX, minZ, maxZ; };
    static constexpr int width = 16, depth = 32;
    XMFLOAT4X4 pose{}, inverse{};
    bool ready = false;
    std::array<Triangle, std::size(SourceTriangles)> triangles{};
    std::array<std::vector<int>, width * depth> cells;
    float minX = 0, maxX = 0, minZ = 0, maxZ = 0;

    int CellX(float x) const
    { return std::clamp(static_cast<int>((x-minX) / std::max(0.001f,maxX-minX) * width),0,width-1); }
    int CellZ(float z) const
    { return std::clamp(static_cast<int>((z-minZ) / std::max(0.001f,maxZ-minZ) * depth),0,depth-1); }

    void Refresh(const XMMATRIX& world)
    {
        XMFLOAT4X4 key;
        XMStoreFloat4x4(&key,world);
        // Compare the actual pose, not frame/time: ships can move twice in a
        // simulation frame, and a new encounter can reuse an enemy slot.
        if (ready && std::memcmp(&key,&pose,sizeof(key)) == 0) return;
        if constexpr (Rail) if (g_navalPerformance.enabled) ++g_navalPerformance.railRebuilds;
        pose = key;
        XMStoreFloat4x4(&inverse,XMMatrixInverse(nullptr,world));
        minX = minZ = 1e30f; maxX = maxZ = -1e30f;
        for (auto& cell : cells) cell.clear();
        const auto transform = [&](const auto& point)
        {
            const XMFLOAT3 local = FixedShipPoint({point.x,point.y,point.z});
            XMFLOAT3 result;
            XMStoreFloat3(&result,XMVector3TransformCoord(XMLoadFloat3(&local),world));
            return result;
        };
        for (size_t i=0;i<triangles.size();++i)
        {
            const auto& source = SourceTriangles[i];
            Triangle& t = triangles[i];
            t.a=transform(source.a); t.b=transform(source.b); t.c=transform(source.c);
            // Enclose the barycentric tolerance as well as rounding at an edge.
            const float padX=Rail ? 0.035f : 0.0001f+0.00002f*(std::abs(t.b.x-t.a.x)+std::abs(t.c.x-t.a.x));
            const float padZ=Rail ? 0.035f : 0.0001f+0.00002f*(std::abs(t.b.z-t.a.z)+std::abs(t.c.z-t.a.z));
            t.minX=std::min({t.a.x,t.b.x,t.c.x})-padX; t.maxX=std::max({t.a.x,t.b.x,t.c.x})+padX;
            t.minZ=std::min({t.a.z,t.b.z,t.c.z})-padZ; t.maxZ=std::max({t.a.z,t.b.z,t.c.z})+padZ;
            minX=std::min(minX,t.minX); maxX=std::max(maxX,t.maxX);
            minZ=std::min(minZ,t.minZ); maxZ=std::max(maxZ,t.maxZ);
        }
        for (int i=0;i<static_cast<int>(triangles.size());++i)
        {
            const Triangle& t=triangles[static_cast<size_t>(i)];
            for (int z=CellZ(t.minZ);z<=CellZ(t.maxZ);++z)
                for (int x=CellX(t.minX);x<=CellX(t.maxX);++x)
                    cells[static_cast<size_t>(z*width+x)].push_back(i);
        }
        ready = true;
    }

    bool Query(const XMFLOAT3& point, float maxY, float& best, float& lowest) const
    {
        best=-1e30f; lowest=1e30f;
        if constexpr (Rail) if (g_navalPerformance.enabled) ++g_navalPerformance.railQueries;
        if (point.x<minX || point.x>maxX || point.z<minZ || point.z>maxZ) return false;
        bool found=false;
        for (int index : cells[static_cast<size_t>(CellZ(point.z)*width+CellX(point.x))])
        {
            const Triangle& t=triangles[static_cast<size_t>(index)];
            if (point.x<t.minX || point.x>t.maxX || point.z<t.minZ || point.z>t.maxZ) continue;
            float y=0;
            if constexpr (Rail)
            {
                if (g_navalPerformance.enabled) ++g_navalPerformance.railCandidates;
                if (!FixedShipRailTriangleHeight(point,t.a,t.b,t.c,y)) continue;
            }
            else if (!FixedShipTriangleHeight(point,t.a,t.b,t.c,y)) continue;
            lowest=std::min(lowest,y);
            if (y<=maxY && y>best) { best=y; found=true; }
        }
        return found;
    }
};

using FixedShipSupportCache = FixedShipTriangleCache<pirate::fixed_ship::kSupportTriangles>;
using WarshipSupportCache = FixedShipTriangleCache<pirate::warship::kSupportTriangles>;
using WarshipRailSupportCache = FixedShipTriangleCache<pirate::warship::kRailSupportTriangles,true>;

// The kind participates in cache identity even when two hulls share a pose.
struct ShipHullSupportCache
{
    FixedShipSupportCache adventurer;
    WarshipSupportCache warship;
    ShipHullKind kind=ShipHullKind::Adventurer;
    XMFLOAT4X4 pose{},inverse{};
    bool ready=false;
    void Refresh(ShipHullKind selected,const XMMATRIX& world)
    {
        kind=selected;
        if(kind==ShipHullKind::Warship){warship.Refresh(world);pose=warship.pose;inverse=warship.inverse;}
        else {adventurer.Refresh(world);pose=adventurer.pose;inverse=adventurer.inverse;}
        ready=true;
    }
    bool Query(const XMFLOAT3& point,float maxY,float& best,float& lowest) const
    {return kind==ShipHullKind::Warship?warship.Query(point,maxY,best,lowest):adventurer.Query(point,maxY,best,lowest);}
};
struct ShipHullRailSupportCache
{
    FixedShipTriangleCache<pirate::fixed_ship::kRailSupportTriangles,true> adventurer;
    WarshipRailSupportCache warship;
    ShipHullKind kind=ShipHullKind::Adventurer;
    void Refresh(ShipHullKind selected,const XMMATRIX& world)
    {kind=selected;if(kind==ShipHullKind::Warship)warship.Refresh(world);else adventurer.Refresh(world);}
    bool Query(const XMFLOAT3& point,float maxY,float& best,float& lowest) const
    {return kind==ShipHullKind::Warship?warship.Query(point,maxY,best,lowest):adventurer.Query(point,maxY,best,lowest);}
};
