#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <vector>

// Include after the model, ambient water contract, and original ship combat
// functions. Queries consume the accepted world pose; no render list or GPU
// streaming state is a collision source.
namespace PirateColossusTest::BeamCollision
{
enum class Kind { None,Land,Water,OwnShip,EnemyShip };
struct Hit
{
    Kind kind=Kind::None;
    XMFLOAT3 point{},normal{0,1,0};
    float distance=0;
    int enemyIndex=-1;
};
struct HullContact
{
    float distance=(std::numeric_limits<float>::infinity)();
    XMFLOAT3 point{};
};

namespace Detail
{
struct Triangle { XMFLOAT3 a{},b{},c{},lo{},hi{},center{}; };
struct Node { XMFLOAT3 lo{},hi{};int first=0,count=0,left=-1,right=-1; };
struct Mesh { std::vector<Triangle> triangles;std::vector<Node> nodes; };
inline Mesh island,bed,hull,warshipHull;
inline Mesh& HullFor(ShipHullKind kind)
{return kind==ShipHullKind::Warship?warshipHull:hull;}
struct NavalIsland { std::size_t index=0; Mesh mesh; };
inline std::vector<NavalIsland> navalIslands;
inline std::vector<float> navalIslandRadii;
inline bool ready=false;
inline bool targetOwned=false;
inline std::uint32_t targetWorldSeed=0;

inline float Axis(const XMFLOAT3& p,int n) {return n==0?p.x:n==1?p.y:p.z;}
inline XMFLOAT3 Minimum(const XMFLOAT3& a,const XMFLOAT3& b)
{return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
inline XMFLOAT3 Maximum(const XMFLOAT3& a,const XMFLOAT3& b)
{return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
inline XMFLOAT3 At(const XMFLOAT3& origin,const XMFLOAT3& direction,float t)
{return Model::Add(origin,Model::Mul(direction,t));}

inline bool Add(Mesh& mesh,const XMFLOAT3& a,const XMFLOAT3& b,const XMFLOAT3& c)
{
    if(!Model::Finite(a)||!Model::Finite(b)||!Model::Finite(c))return false;
    if(Model::Dot(Model::Cross(Model::Sub(b,a),Model::Sub(c,a)),
                  Model::Cross(Model::Sub(b,a),Model::Sub(c,a)))<1.e-16f)return true;
    mesh.triangles.push_back({a,b,c,Minimum(a,Minimum(b,c)),Maximum(a,Maximum(b,c)),
        Model::Mul(Model::Add(a,Model::Add(b,c)),1.0f/3)});
    return true;
}

inline int BuildNode(Mesh& mesh,int first,int count)
{
    const int index=static_cast<int>(mesh.nodes.size());mesh.nodes.push_back({});
    Node node;node.first=first;node.count=count;
    const float infinity=std::numeric_limits<float>::infinity();
    node.lo={infinity,infinity,infinity};node.hi={-infinity,-infinity,-infinity};
    for(int i=first;i<first+count;++i) {
        node.lo=Minimum(node.lo,mesh.triangles[static_cast<std::size_t>(i)].lo);
        node.hi=Maximum(node.hi,mesh.triangles[static_cast<std::size_t>(i)].hi);
    }
    if(count>12) {
        const XMFLOAT3 extent=Model::Sub(node.hi,node.lo);
        const int axis=extent.x>extent.y?(extent.x>extent.z?0:2):(extent.y>extent.z?1:2);
        const int middle=first+count/2;
        std::nth_element(mesh.triangles.begin()+first,mesh.triangles.begin()+middle,
            mesh.triangles.begin()+first+count,[axis](const Triangle& a,const Triangle& b) {
                return Axis(a.center,axis)<Axis(b.center,axis);
            });
        node.left=BuildNode(mesh,first,middle-first);
        node.right=BuildNode(mesh,middle,first+count-middle);node.count=0;
    }
    mesh.nodes[static_cast<std::size_t>(index)]=node;return index;
}
inline bool Finish(Mesh& mesh)
{
    if(mesh.triangles.empty() || mesh.triangles.size()>static_cast<std::size_t>((std::numeric_limits<int>::max)()))return false;
    mesh.nodes.clear();mesh.nodes.reserve(mesh.triangles.size()/4+1);
    BuildNode(mesh,0,static_cast<int>(mesh.triangles.size()));return true;
}
template<class Source>
inline bool FromSource(const Source& source,const XMFLOAT3& translation,Mesh& mesh)
{
    mesh={};if(source.indices.size()%3)return false;
    mesh.triangles.reserve(source.indices.size()/3);
    for(std::size_t n=0;n<source.indices.size();n+=3) {
        const auto a=source.indices[n],b=source.indices[n+1],c=source.indices[n+2];
        if(a>=source.vertices.size()||b>=source.vertices.size()||c>=source.vertices.size())return false;
        if(!Add(mesh,Model::Add(source.vertices[a].position,translation),
            Model::Add(source.vertices[b].position,translation),
            Model::Add(source.vertices[c].position,translation)))return false;
    }
    return Finish(mesh);
}
inline bool RayBox(const XMFLOAT3& origin,const XMFLOAT3& direction,
    const XMFLOAT3& lo,const XMFLOAT3& hi,float limit,float& entry)
{
    double entryDistance=0,exitDistance=limit;
    for(int axis=0;axis<3;++axis) {
        const double p=Axis(origin,axis),d=Axis(direction,axis);
        if(std::abs(d)<1.e-12) {
            if(p<Axis(lo,axis)-1.e-5 || p>Axis(hi,axis)+1.e-5)return false;
        } else {
            double a=(Axis(lo,axis)-p)/d,b=(Axis(hi,axis)-p)/d;if(a>b)std::swap(a,b);
            entryDistance=std::max(entryDistance,a);exitDistance=std::min(exitDistance,b);
            if(entryDistance>exitDistance+1.e-6)return false;
        }
    }
    entry=static_cast<float>(std::max(0.0,entryDistance));return true;
}
inline bool RayTriangle(const XMFLOAT3& origin,const XMFLOAT3& direction,
    const Triangle& triangle,float limit,float& distance,XMFLOAT3& normal)
{
    // Two sided Moller-Trumbore. Double dot products keep distant thin faces
    // stable while the input vertices remain identical to the source mesh.
    const auto e1=Model::Sub(triangle.b,triangle.a),e2=Model::Sub(triangle.c,triangle.a);
    const auto p=Model::Cross(direction,e2),t=Model::Sub(origin,triangle.a);
    const auto dot=[](const XMFLOAT3& a,const XMFLOAT3& b) {
        return double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z;
    };
    const double determinant=dot(e1,p);if(std::abs(determinant)<1.e-10)return false;
    const double u=dot(t,p)/determinant;if(u< -1.e-6 || u>1.000001)return false;
    const auto q=Model::Cross(t,e1);
    const double v=dot(direction,q)/determinant;if(v< -1.e-6 || u+v>1.000001)return false;
    const double d=dot(e2,q)/determinant;
    if(d< -1.e-5 || d>limit || !std::isfinite(d))return false;
    distance=static_cast<float>(std::max(0.0,d));normal=Model::Unit(Model::Cross(e1,e2));
    if(Model::Dot(normal,direction)>0)normal=Model::Mul(normal,-1);return true;
}
inline bool MeshHit(const Mesh& mesh,const XMFLOAT3& origin,const XMFLOAT3& direction,
    float& limit,XMFLOAT3& normal)
{
    if(mesh.nodes.empty())return false;
    std::array<int,128> stack{};int size=1;bool hit=false;
    while(size) {
        const Node& node=mesh.nodes[static_cast<std::size_t>(stack[--size])];float entry=0;
        if(!RayBox(origin,direction,node.lo,node.hi,limit,entry))continue;
        if(node.count) {
            for(int i=node.first;i<node.first+node.count;++i) {
                float d=0;XMFLOAT3 n;
                if(RayTriangle(origin,direction,mesh.triangles[static_cast<std::size_t>(i)],limit,d,n))
                    {limit=d;normal=n;hit=true;}
            }
        } else {
            // Median splitting keeps depth below 32 for an int-sized mesh.
            stack[static_cast<std::size_t>(size++)]=node.left;
            stack[static_cast<std::size_t>(size++)]=node.right;
        }
    }
    return hit;
}
template<int Sides>
inline bool BuildHullKind(ShipHullKind kind,Mesh& mesh)
{
    mesh={};
    const auto& sections=ShipHullSections(kind);
    if(sections.size()<2)return false;
    std::vector<std::array<XMFLOAT3,Sides+1>> rows;
    rows.reserve(sections.size());
    for(const auto& section:sections) {
        std::array<XMFLOAT3,Sides+1> row;
        for(int i=0;i<=Sides;++i) {
            const float angle=-DirectX::XM_PIDIV2+float(i)*DirectX::XM_PI/Sides;
            const float y=section.bottom+(section.top-section.bottom)*(1-std::cos(angle));
            // Keep the accepted Adventurer section exactly. Warship's real
            // 37-point cross-section has tumblehome; widest-row sine scaling
            // would invent a rounded upper hull outside its authored skin.
            const float x=kind==ShipHullKind::Warship?
                (i<Sides/2?-1.0f:1.0f)*WarshipProfileHalfWidthAtHeight(section.forward,y):
                section.halfWidth*std::sin(angle);
            row[static_cast<std::size_t>(i)]=ShipHullPoint(kind,{x,y,section.forward});
        }
        rows.push_back(row);
    }
    for(std::size_t r=1;r<rows.size();++r) {
        for(int i=0;i<=Sides;++i) {
            const int j=(i+1)%(Sides+1);
            if(!Add(mesh,rows[r-1][i],rows[r][i],rows[r][j]) ||
               !Add(mesh,rows[r-1][i],rows[r][j],rows[r-1][j]))return false;
        }
    }
    for(std::size_t r:{std::size_t(0),rows.size()-1}) {
        XMFLOAT3 center{};for(const auto& p:rows[r])center=Model::Add(center,p);
        center=Model::Mul(center,1.0f/(Sides+1));
        for(int i=0;i<=Sides;++i)if(!Add(mesh,center,rows[r][i],rows[r][(i+1)%(Sides+1)]))return false;
    }
    for(const auto& tri:ShipHullSupportTriangles(kind))
        if(!Add(mesh,ShipHullPoint(kind,tri.a),ShipHullPoint(kind,tri.b),ShipHullPoint(kind,tri.c)))return false;
    return Finish(mesh);
}
inline bool BuildHull()
{
    // Both immutable authoring variants are ready before any ray/sweep uses
    // them; selecting a live ship never copies or rebuilds its BVH.
    return BuildHullKind<32>(ShipHullKind::Adventurer,hull) &&
        BuildHullKind<36>(ShipHullKind::Warship,warshipHull);
}
inline bool ShipHit(const XMFLOAT3& origin,const XMFLOAT3& direction,
    const XMMATRIX& world,float& limit,XMFLOAT3& normal,ShipHullKind kind=ShipHullKind::Adventurer)
{
    XMVECTOR determinant;const XMMATRIX inverse=XMMatrixInverse(&determinant,world);
    if(!std::isfinite(XMVectorGetX(determinant)) || std::abs(XMVectorGetX(determinant))<1.e-10f)return false;
    XMFLOAT3 localOrigin,localDirection;
    XMStoreFloat3(&localOrigin,XMVector3TransformCoord(XMLoadFloat3(&origin),inverse));
    XMStoreFloat3(&localDirection,XMVector3TransformNormal(XMLoadFloat3(&direction),inverse));
    XMFLOAT3 localNormal;bool hit=MeshHit(HullFor(kind),localOrigin,localDirection,limit,localNormal);
    // Cabin, rail and mast solids from the same authoring collision contract.
    for(const auto& box:ShipHullObstacles(kind)) {
        const auto center=ShipHullPoint(kind,box.center),half=ShipHullPoint(kind,box.half);
        const auto p=Model::RotateYaw(Model::Sub(localOrigin,center),-box.yaw);
        const auto d=Model::RotateYaw(localDirection,-box.yaw);float entry=0;
        if(!RayBox(p,d,Model::Mul(half,-1),half,limit,entry))continue;
        const auto contact=At(p,d,entry);
        int face=0;float best=std::numeric_limits<float>::infinity();
        for(int axis=0;axis<3;++axis) {
            const float gap=std::abs(std::abs(Axis(contact,axis))-Axis(half,axis));
            if(gap<best){face=axis;best=gap;}
        }
        XMFLOAT3 n{};const float sign=Axis(contact,face)<0?-1.0f:1.0f;
        if(face==0)n.x=sign;else if(face==1)n.y=sign;else n.z=sign;
        localNormal=Model::RotateYaw(n,box.yaw);limit=entry;hit=true;
    }
    if(hit) {
        XMStoreFloat3(&normal,XMVector3TransformNormal(XMLoadFloat3(&localNormal),XMMatrixTranspose(inverse)));
        normal=Model::Unit(normal);if(Model::Dot(normal,direction)>0)normal=Model::Mul(normal,-1);
    }
    return hit;
}

// Water damage uses the actual authored waterline, projected with the live
// rigid ship pose. A ship's centre or a circumscribed circle is not its edge.
inline std::vector<XMFLOAT3> WaterHullPolygon(ShipHullKind kind,const XMMATRIX& world)
{
    const auto& rows=ShipHullWaterline(kind);
    std::vector<XMFLOAT3> polygon;
    if(rows.size()<2)return polygon;
    polygon.reserve(rows.size()*2);
    const auto append=[&](const auto& row,float side) {
        const auto point=NavalTransformPoint(ShipHullPoint(kind,{side*row.halfWidth,0,row.forward}),world);
        if(!Model::Finite(point))return false;
        polygon.push_back(point);return true;
    };
    for(const auto& row:rows)if(!append(row,1))return {};
    for(auto row=rows.rbegin();row!=rows.rend();++row)if(!append(*row,-1))return {};
    return polygon;
}
inline HullContact ClosestWaterPolygon(const std::vector<XMFLOAT3>& polygon,const XMFLOAT3& point)
{
    HullContact result;
    if(polygon.size()<3||!Model::Finite(point))return result;
    bool inside=false;double best=(std::numeric_limits<double>::infinity)();
    for(std::size_t index=0;index<polygon.size();++index) {
        const auto& a=polygon[index];const auto& b=polygon[(index+1)%polygon.size()];
        const double dx=double(b.x)-a.x,dz=double(b.z)-a.z;
        const double squared=dx*dx+dz*dz;
        const double t=squared>1.e-16?std::clamp(((double(point.x)-a.x)*dx+
            (double(point.z)-a.z)*dz)/squared,0.0,1.0):0.0;
        const double x=double(a.x)+dx*t,z=double(a.z)+dz*t;
        const double px=double(point.x)-x,pz=double(point.z)-z,distance=px*px+pz*pz;
        if(distance<best) {
            best=distance;result.point={float(x),float(double(a.y)+(double(b.y)-a.y)*t),float(z)};
        }
        if((a.z>point.z)!=(b.z>point.z)) {
            const double crossing=double(a.x)+(double(point.z)-a.z)*dx/dz;
            if(double(point.x)<crossing)inside=!inside;
        }
    }
    if(std::isfinite(best))result.distance=inside?0.0f:float(std::sqrt(best));
    return result;
}
}

inline void ClearTargets()
{
    using namespace Detail;
    if(targetOwned && active && g_game.worldSeed==targetWorldSeed) {
        g_game.enemyShips[0]={};g_game.shipBattleActive=false;
        g_game.shipBattlePhase=ShipBattlePhase::None;g_game.activePirateGridIndex=-1;
        g_game.shipBattleWon=g_game.shipBattleLost=g_game.shipBattleBoardersSpawned=false;
        g_game.shipBattleScuttling=false;g_game.shipBattleScuttleMessage.clear();
        g_game.enemyHelmSecured=false;g_game.navalHudHidden=false;
        g_game.shipBattleTimer=g_game.shipBattleEscapeTimer=0;
        g_game.seaEncounter.choiceOpen=false;SyncPrimaryEnemyShipFields();
    }
    targetOwned=false;targetWorldSeed=0;
}
inline void Clear()
{ClearTargets();Detail::island={};Detail::bed={};Detail::hull={};Detail::warshipHull={};Detail::navalIslands.clear();Detail::navalIslandRadii.clear();Detail::ready=false;}
// Naval tests use the existing islands and ships. This resource preparation
// never creates a target, starts a battle, or rewrites any enemy ship state.
inline bool InitializeNaval()
{
    Clear();if(!navalForms || !RuntimeEnabled())return false;
    try {
        if(!Detail::FromSource(Model::floorSource,Model::FloorView().translation,Detail::bed) ||
            !Detail::BuildHull()) {Clear();return false;}
        Detail::navalIslandRadii.reserve(g_game.islands.size());
        for(const auto& value:g_game.islands) {
            // MakeIslandMesh's generated outer ring samples these same 96
            // directions. Authored formal meshes keep an unbounded broad phase
            // until their exact source BVH has been captured once below.
            float radius=0;
            if(IsFormalExplorationIsland(value))radius=(std::numeric_limits<float>::max)();
            else for(int n=0;n<96;++n)
                radius=std::max(radius,SampleIslandCoastAtAngle(value,float(n)*DirectX::XM_2PI/96).seabedRadius);
            Detail::navalIslandRadii.push_back(radius+.01f);
        }
        Detail::ready=true;return true;
    } catch(...) {Clear();return false;}
}
template<class Visitor>
inline bool VisitNavalLand(const XMFLOAT3& lo,const XMFLOAT3& hi,const Visitor& visit)
{
    using namespace Detail;
    if(!navalForms || !Model::Finite(lo) || !Model::Finite(hi) || lo.x>hi.x || lo.z>hi.z)return false;
    try {for(std::size_t n=0;n<g_game.islands.size();++n) {
        const auto& value=g_game.islands[n];
        if(IslandOmittedForOceanInspection(value))continue;
        const float radius=n<navalIslandRadii.size()?navalIslandRadii[n]:(std::numeric_limits<float>::max)();
        if(value.position.x+radius<lo.x || value.position.x-radius>hi.x ||
            value.position.z+radius<lo.z || value.position.z-radius>hi.z)continue;
        auto found=std::find_if(navalIslands.begin(),navalIslands.end(),[n](const NavalIsland& entry){return entry.index==n;});
        if(found==navalIslands.end()) {
            NavalIsland entry;entry.index=n;
            const auto source=MakeIslandMesh(value);
            if(!FromSource(source,value.position,entry.mesh))return false;
            navalIslands.push_back(std::move(entry));found=navalIslands.end()-1;
        }
        visit(found->mesh);
    }} catch(...) {return false;}
    return true;
}
inline bool LandHit(const XMFLOAT3& origin,const XMFLOAT3& direction,float& distance,XMFLOAT3& normal)
{
    using namespace Detail;
    if(!navalForms)return MeshHit(island,origin,direction,distance,normal);
    const auto endpoint=At(origin,direction,distance);
    bool hit=false;
    const bool landQueryReady=VisitNavalLand(Minimum(origin,endpoint),Maximum(origin,endpoint),[&](const Mesh& terrain) {
        if(MeshHit(terrain,origin,direction,distance,normal))hit=true;
    });
    if(!landQueryReady) {distance=0;normal=Model::Mul(direction,-1);return true;}
    return hit;
}
inline bool Initialize()
{
    Clear();if(!active || g_game.islands.size()!=1)return false;
    try {
        // Keep every original triangle, including vertical faces dropped by
        // the navigation height field. Both sources are independent of loading.
        const auto source=MakeIslandMesh(g_game.islands.front());
        const auto offset=g_game.islands.front().position;
        if(!Detail::FromSource(source,offset,Detail::island) ||
           !Detail::FromSource(Model::floorSource,offset,Detail::bed) || !Detail::BuildHull())
            {Clear();return false;}
        Detail::ready=true;return true;
    } catch(...) {Clear();return false;}
}

inline HullContact ClosestWaterHull(const ShipBattleEnemyShip& enemy,const XMFLOAT3& worldPoint)
{
    return Detail::ClosestWaterPolygon(Detail::WaterHullPolygon(enemy.hullKind,
        NavalEnemyWorldMatrix(enemy)),worldPoint);
}

// The hull and sea are not occluders for their own receiving water pulse.
inline bool WaterDamageLineClear(const XMFLOAT3& from,const XMFLOAT3& hullPoint)
{
    using namespace Detail;
    if(!ready||!Model::Finite(from)||!Model::Finite(hullPoint))return false;
    auto origin=from,end=hullPoint;origin.y+=.12f;end.y+=.12f;
    const auto delta=Model::Sub(end,origin);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    if(!std::isfinite(distance))return false;
    if(distance<=.001f)return true;
    const auto direction=Model::Mul(delta,1/distance);
    float limit=distance;XMFLOAT3 normal;
    if(LandHit(origin,direction,limit,normal))return false;
    limit=distance;
    return !MeshHit(bed,origin,direction,limit,normal);
}

// Follow an already committed surface chain without treating the sea itself
// as an obstacle. Exact solid segments retain thin shores/hulls between the
// sampled wet points; no live head, render object or damage query is used.
inline bool WaterChainSegmentClear(const XMFLOAT3& from,XMFLOAT3& to,Hit* blocker=nullptr)
{
    using namespace Detail;
    if(blocker)*blocker={};
    if(!ready || !Model::Finite(from) || !Model::Finite(to))return false;
    const float span=std::hypot(to.x-from.x,to.z-from.z);
    if(!std::isfinite(span)||span<=.001f||span>4000)return false;
    // The live poses do not change within this call. Keep each actual kind's
    // prepared closed BVH and current world matrix for every wet segment.
    struct ShipBoundary {XMFLOAT4X4 world;Kind kind;int enemyIndex;ShipHullKind hullKind;};
    std::vector<ShipBoundary> boundaries;
    boundaries.reserve(g_game.enemyShips.size()+1);
    boundaries.push_back({{},Kind::OwnShip,-1,g_ownShipHullKind});
    XMStoreFloat4x4(&boundaries.back().world,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw));
    for(std::size_t index=0;index<g_game.enemyShips.size();++index) {
        const auto& enemy=g_game.enemyShips[index];
        if(!enemy.active||NavalEnemyFullySubmerged(enemy))continue;
        boundaries.push_back({{},Kind::EnemyShip,static_cast<int>(index),enemy.hullKind});
        XMStoreFloat4x4(&boundaries.back().world,NavalEnemyWorldMatrix(enemy));
    }
    const int steps=std::max(1,static_cast<int>(std::ceil(span)));
    XMFLOAT3 previous{};float travelled=0;
    for(int index=0;index<=steps;++index) {
        const float t=float(index)/float(steps);
        XMFLOAT3 point{from.x+(to.x-from.x)*t,0,from.z+(to.z-from.z)*t};
        const float sea=ShipPhysicsWaveHeightAt(point.x,point.z,g_game.timeSeconds);
        if(!std::isfinite(sea))return false;
        point.y=sea+.12f;
        const bool wet=ShipWake::WetAt({point.x,point.z})>0 &&
            ExplosionBubbleSolidHeightAt(point,.025f)<sea;
        if(index>0) {
            const auto delta=Model::Sub(point,previous);
            const float distance=std::sqrt(Model::Dot(delta,delta));
            if(!std::isfinite(distance)||distance<=0)return false;
            const auto direction=Model::Mul(delta,1/distance);
            float limit=distance;XMFLOAT3 normal;Hit nearest;
            if(LandHit(previous,direction,limit,normal)) {
                nearest.kind=Kind::Land;nearest.normal=normal;
            }
            if(MeshHit(bed,previous,direction,limit,normal)) {
                nearest.kind=Kind::Land;nearest.normal=normal;
            }
            for(const auto& ship:boundaries) {
                float candidate=limit;XMFLOAT3 shipNormal;
                if(!ShipHit(previous,direction,XMLoadFloat4x4(&ship.world),candidate,shipNormal,ship.hullKind))continue;
                // A coincident land edge wins. Otherwise compare actual
                // contact distance rather than short-circuit/container order.
                if(nearest.kind!=Kind::None && candidate>=limit-1.e-5f)continue;
                limit=candidate;nearest.kind=ship.kind;nearest.normal=shipNormal;
                nearest.enemyIndex=ship.enemyIndex;
            }
            if(nearest.kind!=Kind::None) {
                nearest.distance=travelled+limit;nearest.point=At(previous,direction,limit);
                if(blocker)*blocker=nearest;
                auto contact=At(previous,direction,std::max(0.0f,limit-.15f));
                const float water=ShipPhysicsWaveHeightAt(contact.x,contact.z,g_game.timeSeconds);
                if(std::isfinite(water)&&ShipWake::WetAt({contact.x,contact.z})>0 &&
                    ExplosionBubbleSolidHeightAt(contact,.025f)<water) {
                    contact.y=water+.025f;to=contact;
                } else {
                    to=previous;to.y-=.095f;
                }
                return false;
            }
            travelled+=distance;
        }
        if(!wet) {
            if(blocker) {blocker->kind=Kind::Land;blocker->point=point;blocker->distance=travelled;}
            if(index>0) {to=previous;to.y-=.095f;}
            return false;
        }
        previous=point;
        if(index==steps)to.y=sea+.025f;
    }
    return true;
}

inline bool Trace(const XMFLOAT3& origin,const XMFLOAT3& unitDirection,float maxDistance,Hit& output)
{
    using namespace Detail;
    const float norm=Model::Dot(unitDirection,unitDirection);
    if(!ready || !Model::Finite(origin) || !Model::Finite(unitDirection) ||
        !std::isfinite(maxDistance) || maxDistance<=0 || maxDistance>4000 ||
        !std::isfinite(norm) || std::abs(norm-1)>0.002f)return false;
    Hit hit;hit.distance=maxDistance;hit.point=At(origin,unitDirection,maxDistance);
    XMFLOAT3 normal;
    if(LandHit(origin,unitDirection,hit.distance,normal)) {hit.kind=Kind::Land;hit.normal=normal;}
    if(MeshHit(bed,origin,unitDirection,hit.distance,normal)) {hit.kind=Kind::Land;hit.normal=normal;}
    if(ShipHit(origin,unitDirection,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw),hit.distance,normal,g_ownShipHullKind))
        {hit.kind=Kind::OwnShip;hit.normal=normal;}
    for(int i=0;i<kMaxShipBattleEnemyShips;++i) {
        const auto& enemy=g_game.enemyShips[static_cast<std::size_t>(i)];
        if(!enemy.active || enemy.faction!=ShipEncounterFaction::Pirate || NavalEnemyFullySubmerged(enemy))continue;
        if(ShipHit(origin,unitDirection,NavalEnemyWorldMatrix(enemy),hit.distance,normal,enemy.hullKind))
            {hit.kind=Kind::EnemyShip;hit.normal=normal;hit.enemyIndex=i;}
    }
    // Bounded 0.5m samples find an above-to-underwater transition; binary
    // refinement places the endpoint on the same ambient surface as the body.
    const float waterLimit=hit.distance;
    const int steps=std::max(1,static_cast<int>(std::ceil(waterLimit/.5f)));
    float previous=0;
    for(int i=0;i<=steps;++i) {
        const float t=waterLimit*float(i)/float(steps);const auto point=At(origin,unitDirection,t);
        const float height=Contacts::AmbientHeight(point);if(!std::isfinite(height))return false;
        if(point.y<=height) {
            float lo=previous,hi=t;
            for(int n=0;n<12 && hi-lo>.002f;++n) {
                const float middle=(lo+hi)*.5f;const auto sample=At(origin,unitDirection,middle);
                const float y=Contacts::AmbientHeight(sample);if(!std::isfinite(y))return false;
                if(sample.y>y)lo=middle;else hi=middle;
            }
            hit.kind=Kind::Water;hit.enemyIndex=-1;hit.distance=hi;
            const auto pointAtHit=At(origin,unitDirection,hi);
            const auto motion=Contacts::AmbientMotion(pointAtHit);
            if(!motion.valid)return false;
            hit.normal=Model::Unit({-motion.gradientX,1,-motion.gradientZ});break;
        }
        previous=t;
    }
    hit.point=At(origin,unitDirection,hit.distance);
    if(!Model::Finite(hit.point)||!Model::Finite(hit.normal))return false;
    output=hit;return true;
}

inline bool CreateTarget(const XMFLOAT3& centre,float heading,const XMFLOAT3& sightOrigin)
{
    using namespace Detail;
    if(navalForms || !active || (!transformed && !PirateSkyRavager::OwnsPlayer()) || !ready || !Model::Finite(centre) ||
        !Model::Finite(sightOrigin) || !std::isfinite(heading))return false;
    if(targetOwned)return true;
    if(IsShipBattleActive() || std::any_of(g_game.enemyShips.begin(),g_game.enemyShips.end(),
        [](const ShipBattleEnemyShip& enemy){return enemy.active;}))return false;
    XMFLOAT3 position{};bool found=false;
    for(float angle:{0.0f,.65f,-.65f,1.25f,-1.25f,DirectX::XM_PI}) {
        position={centre.x+std::sin(heading+angle)*500.0f,0,
                  centre.z+std::cos(heading+angle)*500.0f};
        const auto& islandBounds=island.nodes.front();
        const bool overlaps=position.x>=islandBounds.lo.x-70 && position.x<=islandBounds.hi.x+70 &&
            position.z>=islandBounds.lo.z-70 && position.z<=islandBounds.hi.z+70;
        if(overlaps || Length2D(position,g_game.shipPosition)<=80)continue;
        // An offshore destination can still sit beyond the island. Keep the
        // first stationary target visible from the accepted mouth, not the
        // crown reference (which sits high enough to see over some ridges).
        const auto aim=Model::Sub(Model::Add(position,{0,2*kFixedShipAssetScale,0}),sightOrigin);
        float distance=std::sqrt(Model::Dot(aim,aim));XMFLOAT3 normal;
        if(!std::isfinite(distance) || distance<=0)continue;
        const auto direction=Model::Mul(aim,1/distance);
        if(MeshHit(island,sightOrigin,direction,distance,normal) ||
            ShipHit(sightOrigin,direction,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw),distance,normal,g_ownShipHullKind))continue;
        found=true;break;
    }
    if(!found)return false;
    auto enemy=MakeShipBattleEnemyShip(1,EnemyShipRole::Assault,BroadsideSide::Port,0,WorldSeed^0xBEA14u);
    enemy.cannons=0;enemy.reload=999;enemy.worldPosition=position;
    enemy.yaw=std::atan2(centre.x-position.x,centre.z-position.z)+DirectX::XM_PIDIV2;
    enemy.position=ShipVisualWorldToLocal(position,g_game.shipPosition,g_game.shipYaw);
    enemy.worldVelocity=enemy.velocity={};enemy.angularVelocity=0;
    g_game.enemyShips[0]=enemy;g_game.shipBattleActive=true;
    g_game.shipBattlePhase=ShipBattlePhase::Combat;g_game.activePirateGridIndex=-1;
    g_game.shipBattleTimer=g_game.shipBattleEscapeTimer=0;
    g_game.shipBattleWon=g_game.shipBattleLost=g_game.shipBattleBoardersSpawned=false;
    g_game.shipBattleScuttling=false;g_game.shipBattleScuttleMessage.clear();
    g_game.navalHudHidden=true;g_game.seaEncounter.choiceOpen=false;
    SyncPrimaryEnemyShipFields();targetOwned=true;targetWorldSeed=g_game.worldSeed;return true;
}
inline void AdvanceTargets(float dt)
{
    using namespace Detail;
    if(navalForms || !targetOwned || !active || (!transformed && !PirateSkyRavager::OwnsPlayer()) ||
        g_game.worldSeed!=targetWorldSeed ||
        !std::isfinite(dt) || dt<=0)return;
    auto& enemy=g_game.enemyShips[0];if(!enemy.active)return;
    if(IsShipBattleEnemySinking(enemy))UpdateSinkingShipBattleEnemy(enemy,std::min(dt,.1f));
    else enemy.position=ShipVisualWorldToLocal(enemy.worldPosition,g_game.shipPosition,g_game.shipYaw);
    SyncPrimaryEnemyShipFields();
}
} // namespace PirateColossusTest::BeamCollision
