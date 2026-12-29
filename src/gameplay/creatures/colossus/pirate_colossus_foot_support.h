#pragma once

// Colossus placement against the ACTUAL rendered seabed triangles.
// MeshView permits translation only; retain the same source uploaded with unit
// scale and zero rotation. The mesh must be a non-overlapping, single-valued
// height field. A sole outline is a convex local XZ polygon at local Y=0.
// Frame uses row-vector placement:
//   world = local.x*right + local.y*up + local.z*forward + origin.
// Its orthonormal orientation satisfies right x up = forward, within float
// roundoff. Coverage compares areas in world XZ, including the slope projection.
// No pose, collision, world state, mesh upload or terrain mutation occurs here.
#include "rendering/mesh/pirate_render_mesh_upload.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace PirateColossusFootSupport
{
struct MeshView
{
    const PirateRender::MeshVertex* vertices = nullptr;
    std::size_t vertexCount = 0;
    const std::uint16_t* indices = nullptr;
    std::size_t indexCount = 0;
    DirectX::XMFLOAT3 translation{0, 0, 0};
};

struct Surface
{
    bool valid = false;
    float height = 0;
    DirectX::XMFLOAT3 normal{0, 1, 0};
};

struct Frame
{
    bool valid = false;
    DirectX::XMFLOAT3 origin{0, 0, 0};
    DirectX::XMFLOAT3 right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, 1};
    float centerHeight = 0;
    float minTerrainHeight = 0, maxTerrainHeight = 0;
    float footprintArea = 0, coveredArea = 0;
    float minClearance = 0, maxGap = 0;
    std::size_t triangleCount = 0;
};

namespace Detail
{
struct V2 { double x = 0, z = 0; };
struct V3 { double x = 0, y = 0, z = 0; };
inline V3 Sub(V3 a, V3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline V3 Mul(V3 a, double s) { return {a.x*s, a.y*s, a.z*s}; }
inline double Dot(V3 a, V3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline V3 Cross(V3 a, V3 b)
{ return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
inline double Cross2(V2 a, V2 b, V2 c)
{ return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x); }
inline bool Finite(V3 a)
{ return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
inline bool Normalize(V3& v)
{
    const double length2 = Dot(v, v);
    if (!std::isfinite(length2) || length2 <= 1.e-24) return false;
    v = Mul(v, 1.0/std::sqrt(length2));
    return Finite(v);
}
inline DirectX::XMFLOAT3 Float(V3 v)
{ return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }
inline V3 Double(const DirectX::XMFLOAT3& v) { return {v.x, v.y, v.z}; }
inline V2 XZ(V3 v) { return {v.x, v.z}; }

inline bool ValidView(const MeshView& view)
{
    if (!view.vertices || !view.indices || view.vertexCount < 3 ||
        view.indexCount < 3 || view.indexCount % 3 || !Finite(Double(view.translation))) return false;
    for (std::size_t n = 0; n < view.vertexCount; ++n)
        if (!Finite(Double(view.vertices[n].position))) return false;
    for (std::size_t n = 0; n < view.indexCount; ++n)
        if (view.indices[n] >= view.vertexCount) return false;
    return true;
}

// Match the float addition used by the unit-scale, translation-only Object.
inline V3 VertexAt(const MeshView& view, std::size_t index)
{
    const auto& p = view.vertices[index].position;
    const DirectX::XMFLOAT3 world{p.x+view.translation.x,
        p.y+view.translation.y, p.z+view.translation.z};
    return Double(world);
}

struct Triangle
{
    V3 a{}, b{}, c{}, normal{};
    double denominator = 0;
};
inline bool ReadTriangle(const MeshView& view, std::size_t index, Triangle& tri)
{
    tri.a = VertexAt(view, view.indices[index]);
    tri.b = VertexAt(view, view.indices[index+1]);
    tri.c = VertexAt(view, view.indices[index+2]);
    if (!Finite(tri.a) || !Finite(tri.b) || !Finite(tri.c)) return false;
    tri.denominator = Cross2(XZ(tri.a), XZ(tri.b), XZ(tri.c));
    const V3 ab = Sub(tri.b, tri.a), ac = Sub(tri.c, tri.a);
    const double scale = std::max({1.0, Dot(ab,ab), Dot(ac,ac)});
    if (!std::isfinite(tri.denominator) || std::abs(tri.denominator) <= scale*1.e-12) return false;
    tri.normal = Cross(ab, ac);
    if (tri.normal.y < 0) tri.normal = Mul(tri.normal, -1);
    return Normalize(tri.normal);
}

inline double Height(const Triangle& tri, V2 p)
{
    // Positive normal.y follows from the height-field triangle contract.
    return tri.a.y-(tri.normal.x*(p.x-tri.a.x)+tri.normal.z*(p.z-tri.a.z))/tri.normal.y;
}

inline double SignedArea(const std::vector<V2>& points)
{
    if (points.size() < 3) return 0;
    // Relative coordinates reduce cancellation for small intersections at a
    // large world offset. This remains double throughout clipping and summing.
    const V2 origin = points.front();
    double twiceArea = 0;
    for (std::size_t n=1; n+1<points.size(); ++n)
        twiceArea += Cross2(origin, points[n], points[n+1]);
    return twiceArea*.5;
}

inline bool Convex(std::vector<V2>& polygon)
{
    const double area = SignedArea(polygon);
    if (!std::isfinite(area) || std::abs(area) <= 1.e-10) return false;
    if (area < 0) std::reverse(polygon.begin(), polygon.end());
    double extent = 1;
    for (const auto& p:polygon)
        extent=std::max({extent, std::abs(p.x-polygon[0].x), std::abs(p.z-polygon[0].z)});
    const double tolerance = extent*extent*1.e-12;
    for (std::size_t n=0; n<polygon.size(); ++n)
    {
        for (std::size_t other=n+1; other<polygon.size(); ++other)
        {
            const double dx=polygon[n].x-polygon[other].x;
            const double dz=polygon[n].z-polygon[other].z;
            if (dx*dx+dz*dz<=tolerance) return false;
        }
        const V2 a=polygon[n], b=polygon[(n+1)%polygon.size()];
        const double dx=b.x-a.x, dz=b.z-a.z;
        if (dx*dx+dz*dz <= tolerance) return false;
        // Checking every point against every edge also rejects crossed/star
        // outlines; consecutive turn signs alone would not suffice.
        for (const auto& p:polygon)
            if (Cross2(a,b,p) < -tolerance) return false;
    }
    return true;
}

inline bool Clip(std::vector<V2>& polygon, V2 a, V2 b, std::vector<V2>& scratch)
{
    scratch.clear();
    if (polygon.empty()) return true;
    V2 previous=polygon.back();
    double previousSide=Cross2(a,b,previous);
    for (const V2 current:polygon)
    {
        const double currentSide=Cross2(a,b,current);
        const bool previousInside=previousSide>=0, currentInside=currentSide>=0;
        if (previousInside != currentInside)
        {
            const double denominator=previousSide-currentSide;
            if (!std::isfinite(denominator) || denominator==0) return false;
            const double t=std::clamp(previousSide/denominator, 0.0, 1.0);
            const V2 crossing{previous.x+(current.x-previous.x)*t,
                previous.z+(current.z-previous.z)*t};
            if (!std::isfinite(crossing.x) || !std::isfinite(crossing.z)) return false;
            scratch.push_back(crossing);
        }
        if (currentInside) scratch.push_back(current);
        previous=current;
        previousSide=currentSide;
    }
    polygon.swap(scratch);
    return true;
}
} // namespace Detail

// Optional immutable-mesh acceleration. Rebuild after any source-buffer or
// translation change; matching pointers do not authorize in-place mesh edits.
// Cached triangles retain the same double geometry and order as a full scan.
struct TriangleIndex
{
    struct Entry
    {
        Detail::Triangle triangle;
        double minX=0, maxX=0, minZ=0, maxZ=0;
    };
    MeshView source;
    std::vector<Entry> triangles;
    std::vector<std::vector<std::size_t>> bins;
    double minX=0, minZ=0, maxX=0, maxZ=0, cellSize=80, pointPadding=0;
    std::size_t columns=0, rows=0;
    bool valid=false;
};

inline bool BuildTriangleIndex(const MeshView& view, TriangleIndex& output,
    float cellSize=80.0f) noexcept
{
    using namespace Detail;
    output={};
    try
    {
        if (!ValidView(view) || !std::isfinite(cellSize) || cellSize<=0) return false;
        TriangleIndex result;
        result.source=view;
        result.cellSize=cellSize;
        result.minX=result.minZ=std::numeric_limits<double>::infinity();
        result.maxX=result.maxZ=-std::numeric_limits<double>::infinity();
        result.triangles.reserve(view.indexCount/3);
        double maxExtent=0;
        for (std::size_t n=0; n<view.indexCount; n+=3)
        {
            TriangleIndex::Entry entry;
            if (!ReadTriangle(view,n,entry.triangle)) return false;
            const auto& tri=entry.triangle;
            entry.minX=std::min({tri.a.x,tri.b.x,tri.c.x});
            entry.maxX=std::max({tri.a.x,tri.b.x,tri.c.x});
            entry.minZ=std::min({tri.a.z,tri.b.z,tri.c.z});
            entry.maxZ=std::max({tri.a.z,tri.b.z,tri.c.z});
            result.minX=std::min(result.minX,entry.minX);
            result.maxX=std::max(result.maxX,entry.maxX);
            result.minZ=std::min(result.minZ,entry.minZ);
            result.maxZ=std::max(result.maxZ,entry.maxZ);
            maxExtent=std::max({maxExtent,entry.maxX-entry.minX,entry.maxZ-entry.minZ});
            result.triangles.push_back(entry);
        }
        const double columns=std::floor((result.maxX-result.minX)/result.cellSize)+1;
        const double rows=std::floor((result.maxZ-result.minZ)/result.cellSize)+1;
        if (!std::isfinite(columns) || !std::isfinite(rows) || columns<1 || rows<1 ||
            columns>4096 || rows>4096 || columns*rows>1048576) return false;
        result.columns=static_cast<std::size_t>(columns);
        result.rows=static_cast<std::size_t>(rows);
        result.bins.resize(result.columns*result.rows);
        const auto cell=[](double value,double origin,double size,std::size_t count) {
            return static_cast<std::size_t>(std::clamp(std::floor((value-origin)/size),0.0,double(count-1)));
        };
        for (std::size_t n=0; n<result.triangles.size(); ++n)
        {
            const auto& entry=result.triangles[n];
            const auto x0=cell(entry.minX,result.minX,result.cellSize,result.columns);
            const auto x1=cell(entry.maxX,result.minX,result.cellSize,result.columns);
            const auto z0=cell(entry.minZ,result.minZ,result.cellSize,result.rows);
            const auto z1=cell(entry.maxZ,result.minZ,result.cellSize,result.rows);
            for (std::size_t z=z0; z<=z1; ++z)
                for (std::size_t x=x0; x<=x1; ++x)
                    result.bins[z*result.columns+x].push_back(n);
        }
        // SurfaceAt accepts barycentrics down to -1e-9. Include adjacent bins
        // for that same tiny edge tolerance, including at exact grid borders.
        const double coordinateScale=std::max({1.0,std::abs(result.minX),std::abs(result.maxX),
            std::abs(result.minZ),std::abs(result.maxZ)});
        result.pointPadding=maxExtent*4.e-9+coordinateScale*16*std::numeric_limits<double>::epsilon();
        result.valid=true;
        output=std::move(result);
        return true;
    }
    catch (...) { return false; }
}

namespace Detail
{
inline bool Matches(const TriangleIndex& index, const MeshView& view) noexcept
{
    const auto& source=index.source;
    return index.valid && source.vertices==view.vertices && source.indices==view.indices &&
        source.vertexCount==view.vertexCount && source.indexCount==view.indexCount &&
        source.translation.x==view.translation.x && source.translation.y==view.translation.y &&
        source.translation.z==view.translation.z;
}

template<class Fn>
inline bool ForEachTriangle(const MeshView& view, const TriangleIndex* index,
    double minX, double maxX, double minZ, double maxZ, Fn&& visit)
{
    if (!index || !Matches(*index,view))
    {
        // A stale or absent index is never used for another mesh. The full
        // path retains its original all-geometry validation and ordering.
        if (!ValidView(view)) return false;
        for (std::size_t n=0; n<view.indexCount; n+=3)
        {
            Triangle triangle;
            if (!ReadTriangle(view,n,triangle) || !visit(triangle)) return false;
        }
        return true;
    }
    if (maxX<index->minX || minX>index->maxX || maxZ<index->minZ || minZ>index->maxZ) return true;
    const auto cell=[&](double value,double origin,std::size_t count) {
        return static_cast<std::size_t>(std::clamp(std::floor((value-origin)/index->cellSize),0.0,double(count-1)));
    };
    const auto x0=cell(minX,index->minX,index->columns),x1=cell(maxX,index->minX,index->columns);
    const auto z0=cell(minZ,index->minZ,index->rows),z1=cell(maxZ,index->minZ,index->rows);
    std::vector<std::size_t> candidates;
    for (std::size_t z=z0; z<=z1; ++z)
        for (std::size_t x=x0; x<=x1; ++x)
        {
            const auto& bin=index->bins[z*index->columns+x];
            candidates.insert(candidates.end(),bin.begin(),bin.end());
        }
    std::sort(candidates.begin(),candidates.end());
    candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
    for (const auto n:candidates)
        if (!visit(index->triangles[n].triangle)) return false;
    return true;
}
} // namespace Detail

inline Surface SurfaceAt(const MeshView& view, float worldX, float worldZ,
    const TriangleIndex* index=nullptr) noexcept
{
    using namespace Detail;
    Surface result;
    if (!std::isfinite(worldX) || !std::isfinite(worldZ)) return result;
    try
    {
        const V2 point{worldX,worldZ};
        double selectedHeight=0, bestInterior=-std::numeric_limits<double>::infinity();
        V3 selectedNormal{};
        bool found=false;
        const double padding=index && Matches(*index,view) ? index->pointPadding : 0;
        const bool completed=ForEachTriangle(view,index,worldX-padding,worldX+padding,
            worldZ-padding,worldZ+padding,[&](const Triangle& tri) {
            const double w0=Cross2(point,XZ(tri.b),XZ(tri.c))/tri.denominator;
            const double w1=Cross2(XZ(tri.a),point,XZ(tri.c))/tri.denominator;
            const double w2=1-w0-w1;
            const double interior=std::min({w0,w1,w2});
            if (interior < -1.e-9) return true;
            if (tri.normal.y < .5) return false;
            const double height=Height(tri,point);
            if (!std::isfinite(height)) return false;
            if (found && std::abs(height-selectedHeight)>1.e-4+std::abs(height)*1.e-6) return false;
            if (!found || interior>bestInterior)
            {
                bestInterior=interior;
                selectedHeight=height;
                selectedNormal=tri.normal;
            }
            found=true;
            return true;
        });
        if (!completed || !found) return result;
        result.height=static_cast<float>(selectedHeight);
        result.normal=Float(selectedNormal);
        result.valid=std::isfinite(result.height);
        return result;
    }
    catch (...) { return {}; }
}

inline Frame Resolve(const MeshView& view, const DirectX::XMFLOAT2* soleOutline,
    std::size_t count, DirectX::XMFLOAT2 centerWorldXZ, float worldScale,
    float yaw=0, float gap=.02f, const TriangleIndex* index=nullptr) noexcept
{
    using namespace Detail;
    try
    {
        if (!soleOutline || count<3 || count>256 || !std::isfinite(worldScale) || worldScale<=0 ||
            !std::isfinite(yaw) || !std::isfinite(gap) || gap<0 ||
            !std::isfinite(centerWorldXZ.x) || !std::isfinite(centerWorldXZ.y)) return {};
        const Surface center=SurfaceAt(view,centerWorldXZ.x,centerWorldXZ.y,index);
        if (!center.valid || center.normal.y<.5f) return {};
        V3 up=Double(center.normal);
        if (!Normalize(up)) return {};
        V3 forward{std::sin(double(yaw)),0,std::cos(double(yaw))};
        forward=Sub(forward,Mul(up,Dot(forward,up)));
        if (!Normalize(forward)) return {};
        V3 right=Cross(up,forward);
        if (!Normalize(right)) return {};
        forward=Cross(right,up);
        if (!Normalize(forward)) return {};

        Frame frame;
        frame.right=Float(right);
        frame.forward=Float(forward);
        // Use the final float drawing axes to derive the actual sole plane.
        // Their cross, rather than the unrounded original normal, determines
        // every clearance calculation below.
        right=Double(frame.right);
        forward=Double(frame.forward);
        up=Cross(forward,right);
        if (!Normalize(up) || up.y<.5) return {};
        frame.up=Float(up);
        frame.centerHeight=center.height;
        frame.origin={centerWorldXZ.x,center.height,centerWorldXZ.y};

        std::vector<V2> footprint;
        footprint.reserve(count);
        for (std::size_t n=0; n<count; ++n)
        {
            const auto& local=soleOutline[n];
            if (!std::isfinite(local.x) || !std::isfinite(local.y)) return {};
            const V2 p{double(centerWorldXZ.x)+double(worldScale)*(double(local.x)*right.x+double(local.y)*forward.x),
                double(centerWorldXZ.y)+double(worldScale)*(double(local.x)*right.z+double(local.y)*forward.z)};
            if (!std::isfinite(p.x) || !std::isfinite(p.z)) return {};
            footprint.push_back(p);
        }
        if (!Convex(footprint)) return {};
        const double footprintArea=SignedArea(footprint);
        double minX=footprint[0].x,maxX=minX,minZ=footprint[0].z,maxZ=minZ;
        for (const auto& p:footprint)
        {
            minX=std::min(minX,p.x); maxX=std::max(maxX,p.x);
            minZ=std::min(minZ,p.z); maxZ=std::max(maxZ,p.z);
        }

        double coveredArea=0;
        double maxRequiredY=-std::numeric_limits<double>::infinity();
        double minRequiredY=std::numeric_limits<double>::infinity();
        double minTerrainY=std::numeric_limits<double>::infinity();
        double maxTerrainY=-std::numeric_limits<double>::infinity();
        std::vector<V2> clipped,scratch;
        clipped.reserve(count+3); scratch.reserve(count+3);
        const bool completed=ForEachTriangle(view,index,minX,maxX,minZ,maxZ,[&](const Triangle& tri) {
            if (std::max({tri.a.x,tri.b.x,tri.c.x})<minX ||
                std::min({tri.a.x,tri.b.x,tri.c.x})>maxX ||
                std::max({tri.a.z,tri.b.z,tri.c.z})<minZ ||
                std::min({tri.a.z,tri.b.z,tri.c.z})>maxZ) return true;
            V2 a=XZ(tri.a),b=XZ(tri.b),c=XZ(tri.c);
            if (tri.denominator<0) std::swap(b,c);
            clipped=footprint;
            if (!Clip(clipped,a,b,scratch) || !Clip(clipped,b,c,scratch) || !Clip(clipped,c,a,scratch)) return false;
            if (clipped.empty()) return true;
            const double area=std::abs(SignedArea(clipped));
            if (!std::isfinite(area)) return false;
            if (area>footprintArea*1.e-12)
            {
                if (tri.normal.y<.5) return false;
                coveredArea+=area;
                ++frame.triangleCount;
            }
            for (const auto& p:clipped)
            {
                const double groundY=Height(tri,p);
                minTerrainY=std::min(minTerrainY,groundY);
                maxTerrainY=std::max(maxTerrainY,groundY);
                const double requiredY=groundY+(up.x*(p.x-frame.origin.x)+up.z*(p.z-frame.origin.z))/up.y;
                if (!std::isfinite(requiredY)) return false;
                maxRequiredY=std::max(maxRequiredY,requiredY);
                minRequiredY=std::min(minRequiredY,requiredY);
            }
            return true;
        });
        if (!completed) return {};
        const double areaTolerance=std::max(1.e-5,footprintArea*5.e-7);
        // A hole, sample boundary, or appreciable duplicate coverage cannot be
        // accepted as a planted sole. The supplied seabed has no overlaps.
        if (!frame.triangleCount || std::abs(coveredArea-footprintArea)>areaTolerance ||
            !std::isfinite(maxRequiredY) || !std::isfinite(minRequiredY)) return {};

        const double coordinateScale=std::max({1.0,std::abs(minX),std::abs(maxX),
            std::abs(minZ),std::abs(maxZ),std::abs(maxRequiredY),double(worldScale)});
        const double guard=std::max(1.e-5,16.0*std::numeric_limits<float>::epsilon()*coordinateScale);
        const float originY=std::nextafter(static_cast<float>(maxRequiredY+double(gap)+guard),
            std::numeric_limits<float>::infinity());
        if (!std::isfinite(originY) || double(originY)-maxRequiredY<double(gap)) return {};
        frame.origin.y=originY;
        frame.footprintArea=static_cast<float>(footprintArea);
        frame.coveredArea=static_cast<float>(coveredArea);
        frame.minClearance=static_cast<float>(double(originY)-maxRequiredY);
        frame.maxGap=static_cast<float>(double(originY)-minRequiredY);
        frame.minTerrainHeight=static_cast<float>(minTerrainY);
        frame.maxTerrainHeight=static_cast<float>(maxTerrainY);
        if (!std::isfinite(frame.footprintArea) || frame.footprintArea<=0 ||
            !std::isfinite(frame.coveredArea) || !std::isfinite(frame.minClearance) ||
            !std::isfinite(frame.maxGap) || frame.minClearance<gap || frame.maxGap<frame.minClearance) return {};
        frame.valid=true;
        return frame;
    }
    catch (...)
    {
        // Resource-invalid and allocation-failure paths never publish a pose.
        return {};
    }
}

template<std::size_t N>
inline Frame Resolve(const MeshView& view, const std::array<DirectX::XMFLOAT2,N>& soleOutline,
    DirectX::XMFLOAT2 centerWorldXZ, float worldScale, float yaw=0, float gap=.02f,
    const TriangleIndex* index=nullptr) noexcept
{
    return Resolve(view,soleOutline.data(),soleOutline.size(),centerWorldXZ,worldScale,yaw,gap,index);
}
} // namespace PirateColossusFootSupport
