#pragma once
#include "pirate_ship_kind.h"
#include "resources/ships/generated/pirate_ship_geometry.generated.h"
#include "resources/ships/generated/pirate_ship_boarding_geometry.generated.h"

// The ship was authored against the original 0.52 captain reference. Keep
// its hull, doors and ladders fixed when the player body size changes.
inline constexpr float kFixedShipAuthoringCaptainScale = 0.52f;
inline constexpr float kFixedShipAssetScale =
    1.5f * (kCharacterAuthoredHeight * kFixedShipAuthoringCaptainScale) /
    pirate::fixed_ship::kReferencePersonHeight;

inline XMFLOAT3 FixedShipPoint(pirate::fixed_ship::Point p)
{
    return {p.x * kFixedShipAssetScale, p.y * kFixedShipAssetScale, p.z * kFixedShipAssetScale};
}

inline pirate::fixed_ship::Obstacle FixedShipBoardingGateObstacle(int side, bool open)
{
    const auto center = pirate::ship_boarding::kGateClosedCenterStarboard;
    const auto half = pirate::ship_boarding::kGateClosedHalfExtents;
    const auto hinge = pirate::ship_boarding::kGateHingeStarboard;
    const float yaw = open ? pirate::ship_boarding::kGateOpenYawStarboard * side : 0.0f;
    const float dx = (center.x-hinge.x)*side, dz = center.z-hinge.z;
    return {{hinge.x*side+dx*std::cos(yaw)+dz*std::sin(yaw),center.y,
        hinge.z-dx*std::sin(yaw)+dz*std::cos(yaw)}, {half.x,half.y,half.z},yaw};
}

#include "pirate_ship_hull_geometry.h"

inline pirate::fixed_ship::HullSection FixedShipSectionAtZ(float localZ)
{
    if (OwnShipIsWarship()) return ShipHullSectionAtZ(g_ownShipHullKind,localZ);
    // Returned section is in game-local units, unlike the generated source rows.
    const auto& rows = pirate::fixed_ship::kHullSections;
    const size_t last = std::size(rows) - 1;
    const float row = std::clamp((localZ / kFixedShipAssetScale - rows[0].forward) /
        (rows[last].forward - rows[0].forward) * static_cast<float>(last), 0.0f, static_cast<float>(last));
    const size_t i = std::min(last - 1, static_cast<size_t>(row));
    const float t = row - static_cast<float>(i);
    return {localZ, (rows[i].halfWidth + (rows[i + 1].halfWidth - rows[i].halfWidth) * t) * kFixedShipAssetScale,
        (rows[i].bottom + (rows[i + 1].bottom - rows[i].bottom) * t) * kFixedShipAssetScale,
        (rows[i].top + (rows[i + 1].top - rows[i].top) * t) * kFixedShipAssetScale};
}

inline float FixedShipSprayShoulderZ()
{
    if (OwnShipIsWarship())
    {
        const auto& rows=ShipHullWaterline(g_ownShipHullKind);
        float maximumWidth=0;
        for(const auto& row:rows)maximumWidth=std::max(maximumWidth,row.halfWidth);
        const float target=maximumWidth*.36f;
        for(size_t i=rows.size()-1;i>0;--i)if(rows[i-1].halfWidth>=target&&rows[i].halfWidth<target) {
            const float t=(rows[i-1].halfWidth-target)/std::max(.000001f,rows[i-1].halfWidth-rows[i].halfWidth);
            return (rows[i-1].forward+(rows[i].forward-rows[i-1].forward)*t)*kFixedShipAssetScale;
        }
        return ShipHullBow(g_ownShipHullKind)*.70f;
    }
    // The upturned stem ends above nominal water. Put the two breaker sources
    // on the forward shoulder of the actual waterline, not the dry model tip.
    static const float shoulder = []()
    {
        const auto& rows = pirate::fixed_ship::kWaterline;
        float maximumWidth = 0.0f;
        for (const auto& row : rows) maximumWidth = std::max(maximumWidth, row.halfWidth);
        const float target = maximumWidth * 0.36f;
        for (size_t i = std::size(rows) - 1; i > 0; --i)
        {
            if (rows[i - 1].halfWidth >= target && rows[i].halfWidth < target)
            {
                const float t = (rows[i - 1].halfWidth - target) /
                    std::max(0.000001f, rows[i - 1].halfWidth - rows[i].halfWidth);
                return (rows[i - 1].forward + (rows[i].forward - rows[i - 1].forward) * t) * kFixedShipAssetScale;
            }
        }
        return pirate::fixed_ship::kHullBow * 0.70f * kFixedShipAssetScale;
    }();
    return shoulder;
}

inline float FixedShipHullHalfWidthAtHeight(float localZ, float localY)
{
    if (OwnShipIsWarship())
    {
        return WarshipProfileHalfWidthAtHeight(localZ/kFixedShipAssetScale,
            localY/kFixedShipAssetScale)*kFixedShipAssetScale;
    }
    const auto& rows = pirate::fixed_ship::kHullSections;
    const float z = localZ / kFixedShipAssetScale;
    const float row = std::clamp((z - rows[0].forward) /
        (rows[108].forward - rows[0].forward) * 108.0f, 0.0f, 108.0f);
    const int i = std::min(107, static_cast<int>(row));
    const float t = row - static_cast<float>(i);
    const float bottom = rows[i].bottom + (rows[i+1].bottom-rows[i].bottom)*t;
    const float top = rows[i].top + (rows[i+1].top-rows[i].top)*t;
    const float width = rows[i].halfWidth + (rows[i+1].halfWidth-rows[i].halfWidth)*t;
    const float h = std::clamp((localY/kFixedShipAssetScale-bottom)/(top-bottom), 0.0f, 1.0f);
    constexpr float segmentAngle = 3.14159265f/32.0f;
    const int segment = std::min(15, static_cast<int>(std::acos(1.0f-h)/segmentAngle));
    const float a = segment*segmentAngle, b = a+segmentAngle;
    const float fraction = std::clamp((h-(1.0f-std::cos(a)))/(std::cos(a)-std::cos(b)),0.0f,1.0f);
    return width * (std::sin(a)+(std::sin(b)-std::sin(a))*fraction) * kFixedShipAssetScale;
}

inline bool FixedShipTriangleHeight(const XMFLOAT3& p, const XMFLOAT3& a,
    const XMFLOAT3& b, const XMFLOAT3& c, float& height)
{
    const float determinant = (b.x-a.x)*(c.z-a.z) - (c.x-a.x)*(b.z-a.z);
    if (std::abs(determinant) < 1e-9f) return false;
    const float u = ((p.x-a.x)*(c.z-a.z) - (c.x-a.x)*(p.z-a.z)) / determinant;
    const float v = ((b.x-a.x)*(p.z-a.z) - (p.x-a.x)*(b.z-a.z)) / determinant;
    if (u < -1e-5f || v < -1e-5f || u+v > 1.00001f) return false;
    height = a.y + u*(b.y-a.y) + v*(c.y-a.y);
    return true;
}

inline float ShipHullHalfWidthAtHeight(ShipHullKind kind,float localZ,float localY)
{
    if(kind==ShipHullKind::Warship)
        return WarshipProfileHalfWidthAtHeight(localZ/kFixedShipAssetScale,localY/kFixedShipAssetScale)*kFixedShipAssetScale;
    const auto& rows=pirate::fixed_ship::kHullSections;
    const float z=localZ/kFixedShipAssetScale;
    const float row=std::clamp((z-rows[0].forward)/(rows[108].forward-rows[0].forward)*108.0f,0.0f,108.0f);
    const int i=std::min(107,static_cast<int>(row));const float t=row-static_cast<float>(i);
    const float bottom=rows[i].bottom+(rows[i+1].bottom-rows[i].bottom)*t;
    const float top=rows[i].top+(rows[i+1].top-rows[i].top)*t;
    const float width=rows[i].halfWidth+(rows[i+1].halfWidth-rows[i].halfWidth)*t;
    const float h=std::clamp((localY/kFixedShipAssetScale-bottom)/(top-bottom),0.0f,1.0f);
    constexpr float segmentAngle=3.14159265f/32.0f;
    const int segment=std::min(15,static_cast<int>(std::acos(1.0f-h)/segmentAngle));
    const float a=segment*segmentAngle,b=a+segmentAngle;
    const float fraction=std::clamp((h-(1.0f-std::cos(a)))/(std::cos(a)-std::cos(b)),0.0f,1.0f);
    return width*(std::sin(a)+(std::sin(b)-std::sin(a))*fraction)*kFixedShipAssetScale;
}

#include "pirate_ship_support_cache.h"

#include "pirate_fixed_ship_local_support_original_cpu.h"

inline bool ShipHullLocalSupport(ShipHullKind kind,const XMFLOAT3& local,float maxY,float& height)
{
    if(kind==ShipHullKind::Adventurer)
        return FixedShipLocalSupportOriginalCpu(FixedShipLocalSupportDefaultSourcesCpu{},local,maxY,height);
    static WarshipSupportCache cache;
    if(!cache.ready)cache.Refresh(XMMatrixIdentity());
    float best,lowest;
    if(!cache.Query(local,maxY,best,lowest))return false;
    height=best;
    return true;
}

inline bool FixedShipLocalSupport(const XMFLOAT3& local, float maxY, float& height)
{
    return ShipHullLocalSupport(g_ownShipHullKind,local,maxY,height);
}

// A small sole overlap helps the player land on a rounded, narrow rail.
// This margin applies only to authored rail tops, never to open deck edges.
inline bool FixedShipRailTriangleHeight(const XMFLOAT3& p, const XMFLOAT3& a,
    const XMFLOAT3& b, const XMFLOAT3& c, float& height)
{
    constexpr float margin = 0.035f;
    if (p.x < std::min({a.x,b.x,c.x})-margin || p.x > std::max({a.x,b.x,c.x})+margin ||
        p.z < std::min({a.z,b.z,c.z})-margin || p.z > std::max({a.z,b.z,c.z})+margin) return false;
    if (FixedShipTriangleHeight(p,a,b,c,height)) return true;
    const XMFLOAT3 vertices[] = {a,b,c};
    float nearest = margin*margin;
    bool found = false;
    for (int i = 0; i < 3; ++i)
    {
        const XMFLOAT3& start = vertices[i];
        const XMFLOAT3& end = vertices[(i+1)%3];
        const float dx = end.x-start.x, dz = end.z-start.z;
        const float lengthSq = dx*dx+dz*dz;
        if (lengthSq < 1e-12f) continue;
        const float t = std::clamp(((p.x-start.x)*dx+(p.z-start.z)*dz)/lengthSq,0.0f,1.0f);
        const float ex = p.x-start.x-dx*t, ez = p.z-start.z-dz*t;
        const float distanceSq = ex*ex+ez*ez;
        if (distanceSq <= nearest)
        {
            height = start.y+(end.y-start.y)*t;
            nearest = distanceSq;
            found = true;
        }
    }
    return found;
}

using FixedShipRailSupportCache = FixedShipTriangleCache<pirate::fixed_ship::kRailSupportTriangles, true>;

inline bool ShipHullLocalWalkSupport(ShipHullKind kind,const XMFLOAT3& local,float maxY,float& height)
{
    float best=-1e30f;
    bool found=ShipHullLocalSupport(kind,local,maxY,best);
    if(kind==ShipHullKind::Adventurer) {
        auto& cache=FixedShipLocalSupportDefaultSourcesCpu{}.RailCache();
        float railBest,lowest;
        if(cache.Query(local,maxY,railBest,lowest)){best=std::max(best,railBest);found=true;}
    } else {
        static WarshipRailSupportCache cache;
        if(!cache.ready)cache.Refresh(XMMatrixIdentity());
        float railBest,lowest;
        if(cache.Query(local,maxY,railBest,lowest)){best=std::max(best,railBest);found=true;}
    }
    if(found)height=best;
    return found;
}

inline bool FixedShipLocalWalkSupport(const XMFLOAT3& local, float maxY, float& height)
{
    if(!OwnShipIsWarship())
        return FixedShipLocalWalkSupportOriginalCpu(FixedShipLocalSupportDefaultSourcesCpu{},local,maxY,height);
    return ShipHullLocalWalkSupport(g_ownShipHullKind,local,maxY,height);
}
