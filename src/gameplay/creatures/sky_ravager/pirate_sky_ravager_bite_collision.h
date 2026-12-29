#pragma once
#include "rendering/animation/pirate_sky_ravager_model.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

// Include after pirate_leviathan_beam_collision.h. Its authored geometry/BVH
// is shared, but bite queries never use the beam's water-surface termination.
namespace PirateSkyRavager::BiteCollision
{
using Kind=PirateColossusTest::BeamCollision::Kind;
struct Hit
{
    Kind kind=Kind::None;
    XMFLOAT3 point{},normal{0,1,0};
    float fraction=1,distance=0;
    int enemyIndex=-1;
};
inline constexpr float MaxStepLength=64.0f;

namespace Detail
{
namespace Shared=PirateColossusTest::BeamCollision::Detail;
inline XMFLOAT3 RotateYaw(const XMFLOAT3& p,float yaw)
{
    const float c=std::cos(yaw),s=std::sin(yaw);
    return {p.x*c+p.z*s,p.y,-p.x*s+p.z*c};
}
// Double precision keeps the quadratic roots useful for small teeth beside a
// distant island. Inputs and returned contacts still use the authored floats.
struct Vec
{
    double x=0,y=0,z=0;
    Vec()=default;
    Vec(double a,double b,double c):x(a),y(b),z(c){}
    explicit Vec(const XMFLOAT3& p):x(p.x),y(p.y),z(p.z){}
    Vec operator+(const Vec& p)const{return {x+p.x,y+p.y,z+p.z};}
    Vec operator-(const Vec& p)const{return {x-p.x,y-p.y,z-p.z};}
    Vec operator*(double s)const{return {x*s,y*s,z*s};}
    double Dot(const Vec& p)const{return x*p.x+y*p.y+z*p.z;}
    Vec Cross(const Vec& p)const{return {y*p.z-z*p.y,z*p.x-x*p.z,x*p.y-y*p.x};}
    XMFLOAT3 Float()const{return {float(x),float(y),float(z)};}
};
struct GeometryHit
{
    double fraction=1;
    XMFLOAT3 point{},normal{0,1,0};
    bool found=false;
};
inline Vec Unit(const Vec& p,const Vec& fallback)
{
    const double square=p.Dot(p);
    return square>1.e-20?p*(1.0/std::sqrt(square)):fallback;
}
inline Vec SegmentClosest(const Vec& p,const Vec& a,const Vec& b)
{
    const Vec e=b-a;const double square=e.Dot(e);
    return a+e*(square>1.e-20?std::clamp((p-a).Dot(e)/square,0.0,1.0):0.0);
}
inline Vec TriangleClosest(const Vec& p,const Vec& a,const Vec& b,const Vec& c)
{
    const Vec ab=b-a,ac=c-a,ap=p-a;
    if(ab.Cross(ac).Dot(ab.Cross(ac))<=1.e-24) {
        Vec q=SegmentClosest(p,a,b);
        for(const Vec candidate:{SegmentClosest(p,b,c),SegmentClosest(p,c,a)})
            if((p-candidate).Dot(p-candidate)<(p-q).Dot(p-q))q=candidate;
        return q;
    }
    const double d1=ab.Dot(ap),d2=ac.Dot(ap);
    if(d1<=0 && d2<=0)return a;
    const Vec bp=p-b;const double d3=ab.Dot(bp),d4=ac.Dot(bp);
    if(d3>=0 && d4<=d3)return b;
    const double vc=d1*d4-d3*d2;
    if(vc<=0 && d1>=0 && d3<=0)return a+ab*(d1/(d1-d3));
    const Vec cp=p-c;const double d5=ab.Dot(cp),d6=ac.Dot(cp);
    if(d6>=0 && d5<=d6)return c;
    const double vb=d5*d2-d1*d6;
    if(vb<=0 && d2>=0 && d6<=0)return a+ac*(d2/(d2-d6));
    const double va=d3*d6-d5*d4;
    if(va<=0 && d4-d3>=0 && d5-d6>=0)return b+(c-b)*((d4-d3)/((d4-d3)+(d5-d6)));
    const double sum=va+vb+vc;
    if(std::abs(sum)>1.e-24)return a+ab*(vb/sum)+ac*(vc/sum);
    // Shared meshes discard degenerate faces. Retain a bounded fallback for
    // obstacle faces too, should an authored half-extent ever become zero.
    Vec q=SegmentClosest(p,a,b);
    for(const Vec candidate:{SegmentClosest(p,b,c),SegmentClosest(p,c,a)})
        if((p-candidate).Dot(p-candidate)<(p-q).Dot(p-q))q=candidate;
    return q;
}
inline bool InTriangle(const Vec& p,const Vec& a,const Vec& b,const Vec& c)
{
    const Vec u=b-a,v=c-a,w=p-a;
    const double uu=u.Dot(u),uv=u.Dot(v),vv=v.Dot(v),wu=w.Dot(u),wv=w.Dot(v);
    const double denominator=uu*vv-uv*uv;
    if(denominator<=1.e-24)return false;
    const double s=(wu*vv-wv*uv)/denominator,t=(wv*uu-wu*uv)/denominator;
    return s>=-1.e-8 && t>=-1.e-8 && s+t<=1.00000001;
}
inline bool Root(double a,double b,double c,double limit,double& t)
{
    if(a<=1.e-24)return false;
    double discriminant=b*b-4*a*c;
    const double tolerance=1.e-12*(b*b+std::abs(4*a*c)+1);
    if(discriminant < -tolerance)return false;
    discriminant=std::max(0.0,discriminant);
    const double q=-.5*(b+std::copysign(std::sqrt(discriminant),b));
    double first=0,second=0;
    if(std::abs(q)>1.e-24){first=q/a;second=c/q;}
    else first=second=-b/(2*a);
    if(first>second)std::swap(first,second);
    const double candidate=first>=-1.e-9?first:second;
    if(!std::isfinite(candidate) || candidate< -1.e-9 || candidate>limit+1.e-9)return false;
    t=std::clamp(candidate,0.0,limit);return true;
}
inline void Accept(const Vec& origin,const Vec& motion,const Vec& contact,
    const Vec& fallback,double t,GeometryHit& hit)
{
    if(!std::isfinite(t) || t< -1.e-9 || t>hit.fraction+1.e-9 ||
        (hit.found && t>=hit.fraction-1.e-9))return;
    hit.fraction=std::clamp(t,0.0,hit.fraction);hit.point=contact.Float();
    hit.normal=Unit(origin+motion*hit.fraction-contact,fallback).Float();hit.found=true;
}
inline void Triangle(const XMFLOAT3& from,const XMFLOAT3& displacement,double radius,
    const XMFLOAT3& av,const XMFLOAT3& bv,const XMFLOAT3& cv,GeometryHit& hit)
{
    const Vec origin(from),motion(displacement),a(av),b(bv),c(cv);
    const Vec raw=(b-a).Cross(c-a);
    Vec normal=Unit(raw,{0,1,0});if(normal.Dot(motion)>0)normal=normal*(-1);
    const Vec closest=TriangleClosest(origin,a,b,c);
    const double radiusSquare=radius*radius;
    if((origin-closest).Dot(origin-closest)<=radiusSquare+1.e-8) {
        Accept(origin,motion,closest,normal,0,hit);return;
    }
    // Triangle faces, finite edge cylinders, and vertex spheres together are
    // the exact Minkowski sum. Enlarged AABBs below only prune candidates.
    const double planeDistance=(origin-a).Dot(normal),planeSpeed=motion.Dot(normal);
    if(raw.Dot(raw)>1.e-24 && std::abs(planeSpeed)>1.e-12) {
        for(double side:{-1.0,1.0}) {
            const double t=(side*radius-planeDistance)/planeSpeed;
            if(t< -1.e-9 || t>hit.fraction+1.e-9)continue;
            const Vec contact=origin+motion*t-normal*(side*radius);
            if(InTriangle(contact,a,b,c))Accept(origin,motion,contact,normal*side,t,hit);
        }
    }
    const std::array<Vec,3> vertices{a,b,c};
    for(std::size_t i=0;i<vertices.size();++i) {
        const Vec start=vertices[i],edge=vertices[(i+1)%3]-start,offset=origin-start;
        const double edgeSquare=edge.Dot(edge);double t=0;
        if(edgeSquare>1.e-24) {
            const Vec across=offset-edge*(offset.Dot(edge)/edgeSquare);
            const Vec travel=motion-edge*(motion.Dot(edge)/edgeSquare);
            if(Root(travel.Dot(travel),2*across.Dot(travel),across.Dot(across)-radiusSquare,hit.fraction,t)) {
                const double along=(offset+motion*t).Dot(edge)/edgeSquare;
                if(along>=-1.e-9 && along<=1.000000001)
                    Accept(origin,motion,start+edge*std::clamp(along,0.0,1.0),normal,t,hit);
            }
        }
        if(Root(motion.Dot(motion),2*offset.Dot(motion),offset.Dot(offset)-radiusSquare,hit.fraction,t))
            Accept(origin,motion,start,normal,t,hit);
    }
}
inline XMFLOAT3 Transform(const XMFLOAT3& p,const XMMATRIX& world)
{
    XMFLOAT3 result;XMStoreFloat3(&result,XMVector3TransformCoord(XMLoadFloat3(&p),world));return result;
}
inline void Mesh(const Shared::Mesh& mesh,const XMFLOAT3& from,const XMFLOAT3& displacement,
    float radius,GeometryHit& hit,const XMMATRIX* world=nullptr)
{
    if(mesh.nodes.empty())return;
    XMFLOAT3 localOrigin=from,localMotion=displacement;
    float localRadius=radius;
    if(world) {
        XMVECTOR determinant;const XMMATRIX inverse=XMMatrixInverse(&determinant,*world);
        const float d=XMVectorGetX(determinant);
        if(!std::isfinite(d) || std::abs(d)<1.e-10f)return;
        localOrigin=Transform(from,inverse);
        XMStoreFloat3(&localMotion,XMVector3TransformNormal(XMLoadFloat3(&displacement),inverse));
        XMFLOAT4X4 matrix;XMStoreFloat4x4(&matrix,inverse);
        // Frobenius norm bounds any inverse scale/shear. Narrow phase remains
        // in world metres, including the ship's actual buoyancy/sinking pose.
        const double norm=double(matrix._11)*matrix._11+double(matrix._12)*matrix._12+double(matrix._13)*matrix._13+
            double(matrix._21)*matrix._21+double(matrix._22)*matrix._22+double(matrix._23)*matrix._23+
            double(matrix._31)*matrix._31+double(matrix._32)*matrix._32+double(matrix._33)*matrix._33;
        localRadius=float(radius*std::sqrt(norm));
        if(!Model::Finite(localOrigin)||!Model::Finite(localMotion)||!std::isfinite(localRadius))return;
    }
    const XMFLOAT3 expansion{localRadius,localRadius,localRadius};
    std::array<int,128> stack{};int size=1;
    while(size) {
        const auto& node=mesh.nodes[static_cast<std::size_t>(stack[--size])];float entry=0;
        if(!Shared::RayBox(localOrigin,localMotion,Model::Sub(node.lo,expansion),
            Model::Add(node.hi,expansion),float(hit.fraction),entry))continue;
        if(node.count) {
            for(int i=node.first;i<node.first+node.count;++i) {
                const auto& triangle=mesh.triangles[static_cast<std::size_t>(i)];
                if(world)Triangle(from,displacement,radius,Transform(triangle.a,*world),
                    Transform(triangle.b,*world),Transform(triangle.c,*world),hit);
                else Triangle(from,displacement,radius,triangle.a,triangle.b,triangle.c,hit);
            }
        } else {
            // Shared median-split int-sized meshes have depth below 32.
            stack[static_cast<std::size_t>(size++)]=node.left;
            stack[static_cast<std::size_t>(size++)]=node.right;
        }
    }
}
inline void Ship(const XMFLOAT3& from,const XMFLOAT3& displacement,float radius,
    const XMMATRIX& world,GeometryHit& hit,ShipHullKind kind=ShipHullKind::Adventurer)
{
    Mesh(Shared::HullFor(kind),from,displacement,radius,hit,&world);
    XMVECTOR determinant;const XMMATRIX inverse=XMMatrixInverse(&determinant,world);
    const float d=XMVectorGetX(determinant);
    if(!std::isfinite(d)||std::abs(d)<1.e-10f)return;
    const XMFLOAT3 localOrigin=Transform(from,inverse);
    constexpr std::array<std::array<int,3>,12> faces{{
        {{0,2,3}},{{0,3,1}},{{4,5,7}},{{4,7,6}},
        {{0,1,5}},{{0,5,4}},{{2,6,7}},{{2,7,3}},
        {{0,4,6}},{{0,6,2}},{{1,3,7}},{{1,7,5}}}};
    for(const auto& box:ShipHullObstacles(kind)) {
        const auto center=ShipHullPoint(kind,box.center),half=ShipHullPoint(kind,box.half);
        std::array<XMFLOAT3,8> corners;
        const float infinity=std::numeric_limits<float>::infinity();
        XMFLOAT3 lo{infinity,infinity,infinity},hi{-infinity,-infinity,-infinity};
        for(int i=0;i<8;++i)corners[static_cast<std::size_t>(i)]=Transform(Model::Add(center,
            RotateYaw({i&1?half.x:-half.x,i&2?half.y:-half.y,i&4?half.z:-half.z},box.yaw)),world);
        for(const auto& corner:corners){lo=Shared::Minimum(lo,corner);hi=Shared::Maximum(hi,corner);}
        const XMFLOAT3 expansion{radius,radius,radius};float entry=0;
        if(!Shared::RayBox(from,displacement,Model::Sub(lo,expansion),Model::Add(hi,expansion),float(hit.fraction),entry))continue;
        // Starting within a solid cabin/mast is an overlap even when every
        // triangle face is farther than the mouth radius from its centre.
        const auto p=RotateYaw(Model::Sub(localOrigin,center),-box.yaw);
        if(std::abs(p.x)<=half.x && std::abs(p.y)<=half.y && std::abs(p.z)<=half.z) {
            Vec nearest;double square=std::numeric_limits<double>::infinity();
            for(const auto& face:faces) {
                const Vec contact=TriangleClosest(Vec(from),Vec(corners[face[0]]),Vec(corners[face[1]]),Vec(corners[face[2]]));
                const double candidate=(Vec(from)-contact).Dot(Vec(from)-contact);
                if(candidate<square){square=candidate;nearest=contact;}
            }
            if(!hit.found || hit.fraction>1.e-9) {
                Accept(Vec(from),Vec(displacement),nearest,Unit(Vec(displacement)*(-1),{0,1,0}),0,hit);
                hit.normal=Unit(nearest-Vec(from),{0,1,0}).Float();
            }
        }
        for(const auto& face:faces)Triangle(from,displacement,radius,
            corners[face[0]],corners[face[1]],corners[face[2]],hit);
    }
}
inline void SimpleShip(const ShipBattleEnemyShip& enemy,const XMFLOAT3& from,
    const XMFLOAT3& displacement,float radius,GeometryHit& hit)
{
    using MeshKind=PirateRender::WorldShipSimpleMeshCpu;
    const MeshKind kind=enemy.faction==ShipEncounterFaction::Merchant ? MeshKind::MerchantHull :
        (Length2D(enemy.worldPosition,g_renderCameraPosition)>85.0f ? MeshKind::LegacyDistant : MeshKind::LegacyCaptain);
    const auto& source=PirateRender::WorldShipSimpleGeometryStorageCpu()[static_cast<std::size_t>(kind)];
    // These are the retained CPU copies of the actual uploaded hulls. Never
    // substitute the much larger authored pirate hull for a merchant vessel.
    if(!source)return;
    struct Cache {Shared::Mesh mesh;std::uint64_t hash=0;};
    static std::array<Cache,3> caches;
    auto& cache=caches[kind==MeshKind::MerchantHull?0:kind==MeshKind::LegacyCaptain?1:2];
    if(cache.hash!=source->contentHash) {
        try {
            if(!Shared::FromSource(*source,{},cache.mesh)){cache={};return;}
            cache.hash=source->contentHash;
        } catch(...) {cache={};return;}
    }
    const XMMATRIX world=NavalCannonEnemyWorldMatrix(enemy);
    Mesh(cache.mesh,from,displacement,radius,hit,&world);
}
} // namespace Detail

// Optional live-actor narrow phase. The caller supplies the actor's accepted
// world capsule and compares this fraction with terrain/ship contact fractions.
// Its point lies on the actor capsule, not on the enlarged query capsule.
inline bool SweepCapsule(const XMFLOAT3& from,const XMFLOAT3& to,float mouthRadius,
    const XMFLOAT3& axisA,const XMFLOAT3& axisB,float actorRadius,Hit& output)
{
    using namespace Detail;
    output={};
    if(!Model::Finite(from)||!Model::Finite(to)||!Model::Finite(axisA)||!Model::Finite(axisB)||
        !std::isfinite(mouthRadius)||mouthRadius<=0||mouthRadius>8||
        !std::isfinite(actorRadius)||actorRadius<0||actorRadius>8)return false;
    const Vec origin(from),motion=Vec(to)-origin,a(axisA),b(axisB),edge=b-a,offset=origin-a;
    const double motionSquare=motion.Dot(motion),edgeSquare=edge.Dot(edge);
    if(!std::isfinite(motionSquare)||motionSquare>double(MaxStepLength)*MaxStepLength)return false;
    const double radius=double(mouthRadius)+actorRadius,radiusSquare=radius*radius;
    const Vec closest=SegmentClosest(origin,a,b),fallback=Unit(motion*(-1),{0,1,0});
    GeometryHit hit;
    if((origin-closest).Dot(origin-closest)<=radiusSquare+1.e-8)
        Accept(origin,motion,closest,fallback,0,hit);
    else {
        double t=0;
        if(edgeSquare>1.e-24) {
            const Vec across=offset-edge*(offset.Dot(edge)/edgeSquare);
            const Vec travel=motion-edge*(motion.Dot(edge)/edgeSquare);
            if(Root(travel.Dot(travel),2*across.Dot(travel),across.Dot(across)-radiusSquare,hit.fraction,t)) {
                const double along=(offset+motion*t).Dot(edge)/edgeSquare;
                if(along>=-1.e-9 && along<=1.000000001)
                    Accept(origin,motion,a+edge*std::clamp(along,0.0,1.0),fallback,t,hit);
            }
        }
        for(const Vec endpoint:{a,b}) {
            const Vec relative=origin-endpoint;
            if(Root(motionSquare,2*relative.Dot(motion),relative.Dot(relative)-radiusSquare,hit.fraction,t))
                Accept(origin,motion,endpoint,fallback,t,hit);
        }
    }
    if(!hit.found)return false;
    output.fraction=float(hit.fraction);output.distance=float(std::sqrt(motionSquare)*hit.fraction);
    output.normal=hit.normal;
    output.point=(Vec(hit.point)+Vec(hit.normal)*actorRadius).Float();
    return Model::Finite(output.point)&&Model::Finite(output.normal);
}

inline bool Sweep(const XMFLOAT3& from,const XMFLOAT3& to,float radius,Hit& output)
{
    using namespace Detail;
    output={};
    if(!Shared::ready || !Model::Finite(from)||!Model::Finite(to)||
        !std::isfinite(radius)||radius<=0||radius>8)return false;
    const auto displacement=Model::Sub(to,from);
    const double lengthSquare=Vec(displacement).Dot(Vec(displacement));
    if(!std::isfinite(lengthSquare)||lengthSquare>double(MaxStepLength)*MaxStepLength)return false;
    const float length=float(std::sqrt(lengthSquare));
    Hit result;result.point=to;result.distance=length;
    const auto commit=[&](const GeometryHit& candidate,Kind kind,int enemyIndex=-1) {
        if(!candidate.found || (result.kind!=Kind::None && candidate.fraction>=double(result.fraction)-1.e-7))return;
        result.kind=kind;result.fraction=float(candidate.fraction);result.distance=length*result.fraction;
        result.point=candidate.point;result.normal=candidate.normal;result.enemyIndex=enemyIndex;
    };
    GeometryHit land;
    if(PirateColossusTest::navalForms) {
        // Sweep the complete mouth/tail sphere against each nearby island's
        // original triangles. A zero-radius ray would miss grazing contacts.
        const XMFLOAT3 expansion{radius,radius,radius};
        const auto lo=Model::Sub(Shared::Minimum(from,to),expansion);
        const auto hi=Model::Add(Shared::Maximum(from,to),expansion);
        const bool prepared=PirateColossusTest::BeamCollision::VisitNavalLand(lo,hi,
            [&](const Shared::Mesh& terrain) {Mesh(terrain,from,displacement,radius,land);});
        if(!prepared) {
            // Missing collision data cannot turn a blocked lunge into a hit
            // through an island. Stop at its accepted start without damage.
            land={};land.found=true;land.fraction=0;land.point=from;
            land.normal=Unit(Vec(displacement)*(-1),{0,1,0}).Float();
        }
    } else {
        Mesh(Shared::island,from,displacement,radius,land);
    }
    Mesh(Shared::bed,from,displacement,radius,land);
    commit(land,Kind::Land);
    GeometryHit own;own.fraction=result.fraction;
    Ship(from,displacement,radius,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw),own,g_ownShipHullKind);
    commit(own,Kind::OwnShip);
    for(int i=0;i<kMaxShipBattleEnemyShips;++i) {
        const auto& enemy=g_game.enemyShips[static_cast<std::size_t>(i)];
        // Neutral/surrendered hulls are still physical. Damage eligibility is
        // resolved separately by the caller after the earliest contact wins.
        if(!enemy.active || NavalEnemyFullySubmerged(enemy))continue;
        GeometryHit ship;ship.fraction=result.fraction;
        if(enemy.faction==ShipEncounterFaction::Pirate)
            Ship(from,displacement,radius,NavalEnemyWorldMatrix(enemy),ship,enemy.hullKind);
        else SimpleShip(enemy,from,displacement,radius,ship);
        commit(ship,Kind::EnemyShip,i);
    }
    if(result.kind==Kind::None || !Model::Finite(result.point)||!Model::Finite(result.normal))return false;
    output=result;return true;
}
} // namespace PirateSkyRavager::BiteCollision
