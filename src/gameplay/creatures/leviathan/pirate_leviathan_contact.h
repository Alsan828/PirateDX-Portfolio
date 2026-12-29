#pragma once
#include "gameplay/creatures/colossus/pirate_colossus_test_state.h"
#include <directxmath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

// The encounter's rendered eight-part mesh is the only contact source. Local
// acceleration structures survive ordinary animation; only committed matrices
// are published. This early header has no GameState or renderer dependencies.
namespace PirateLeviathanContact
{
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4X4;
inline constexpr std::size_t PartCount=8;
inline constexpr float WalkNormalY=.55f;
struct Contact
{
    bool valid=false;
    float fraction=1;
    XMFLOAT3 point{},normal{},localPoint{};
    int part=-1;
    std::uint64_t generation=0;
};
inline std::uint64_t generation=1;
namespace Detail
{
inline XMFLOAT3 Add(XMFLOAT3 a,XMFLOAT3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline XMFLOAT3 Sub(XMFLOAT3 a,XMFLOAT3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline XMFLOAT3 Mul(XMFLOAT3 a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float Dot(XMFLOAT3 a,XMFLOAT3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline double DotD(XMFLOAT3 a,XMFLOAT3 b){return double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z;}
inline XMFLOAT3 Cross(XMFLOAT3 a,XMFLOAT3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool Finite(XMFLOAT3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline XMFLOAT3 Unit(XMFLOAT3 v){return Mul(v,1/std::sqrt(std::max(1.e-20f,Dot(v,v))));}
inline float Axis(XMFLOAT3 p,int i){return i==0?p.x:i==1?p.y:p.z;}
inline void Expand(XMFLOAT3& lo,XMFLOAT3& hi,XMFLOAT3 p)
{
    lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
    hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
}
inline XMFLOAT3 Point(XMFLOAT3 p,const XMFLOAT4X4& m)
{XMFLOAT3 v;DirectX::XMStoreFloat3(&v,DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&p),DirectX::XMLoadFloat4x4(&m)));return v;}
inline XMFLOAT3 Vector(XMFLOAT3 p,const XMFLOAT4X4& m)
{XMFLOAT3 v;DirectX::XMStoreFloat3(&v,DirectX::XMVector3TransformNormal(DirectX::XMLoadFloat3(&p),DirectX::XMLoadFloat4x4(&m)));return v;}
struct Triangle {XMFLOAT3 a{},b{},c{},normal{},center{};};
struct Node {XMFLOAT3 lo{},hi{};int first=0,count=0,left=-1,right=-1;};
struct Part
{
    std::vector<Triangle> triangles;
    std::vector<Node> nodes;
    XMFLOAT4X4 world{},inverse{};
    XMFLOAT3 lo{},hi{};
    float scale=1;
    bool posed=false;
};
inline std::array<Part,PartCount> parts;
inline bool poseReady=false;
inline int BuildNode(Part& p,int first,int count)
{
    const int index=static_cast<int>(p.nodes.size());p.nodes.push_back({});
    const float inf=std::numeric_limits<float>::infinity();
    Node node;node.lo={inf,inf,inf};node.hi={-inf,-inf,-inf};node.first=first;node.count=count;
    for(int i=first;i<first+count;++i) {
        const auto& t=p.triangles[static_cast<std::size_t>(i)];
        Expand(node.lo,node.hi,t.a);Expand(node.lo,node.hi,t.b);Expand(node.lo,node.hi,t.c);
    }
    if(count>10) {
        const auto span=Sub(node.hi,node.lo);
        const int axis=span.x>span.y?(span.x>span.z?0:2):(span.y>span.z?1:2);
        const int middle=first+count/2;
        std::nth_element(p.triangles.begin()+first,p.triangles.begin()+middle,p.triangles.begin()+first+count,
            [axis](const Triangle& a,const Triangle& b){return Axis(a.center,axis)<Axis(b.center,axis);});
        node.left=BuildNode(p,first,middle-first);node.right=BuildNode(p,middle,first+count-middle);node.count=0;
    }
    p.nodes[static_cast<std::size_t>(index)]=node;return index;
}
inline bool BoxSegment(XMFLOAT3 from,XMFLOAT3 delta,XMFLOAT3 lo,XMFLOAT3 hi,float limit)
{
    double low=0,high=limit;
    for(int axis=0;axis<3;++axis) {
        const double d=Axis(delta,axis),o=Axis(from,axis);
        if(std::abs(d)<1.e-15) {if(o<Axis(lo,axis)-1.e-6 || o>Axis(hi,axis)+1.e-6)return false;}
        else {
            double a=(Axis(lo,axis)-o)/d,b=(Axis(hi,axis)-o)/d;
            if(a>b)std::swap(a,b);low=std::max(low,a);high=std::min(high,b);
            if(low>high+1.e-8)return false;
        }
    }
    return true;
}
inline bool SegmentTriangle(XMFLOAT3 from,XMFLOAT3 delta,const Triangle& tri,float limit,float& fraction)
{
    const auto e1=Sub(tri.b,tri.a),e2=Sub(tri.c,tri.a);
    const auto h=Cross(delta,e2),s=Sub(from,tri.a);
    const double det=DotD(e1,h);if(std::abs(det)<1.e-16)return false;
    const double u=DotD(s,h)/det;if(u< -1.e-6 || u>1.000001)return false;
    const auto q=Cross(s,e1);const double v=DotD(delta,q)/det;
    if(v< -1.e-6 || u+v>1.000001)return false;
    const double t=DotD(e2,q)/det;
    if(!std::isfinite(t)||t< -1.e-7 || t>limit)return false;
    fraction=static_cast<float>(std::max(0.0,t));return true;
}
inline bool TracePart(std::size_t index,XMFLOAT3 from,XMFLOAT3 delta,float& limit,Contact& contact,bool standing)
{
    const auto& p=parts[index];if(!p.posed || p.nodes.empty())return false;
    const auto origin=Point(from,p.inverse),direction=Vector(delta,p.inverse);
    std::array<int,128> stack{};int size=1;bool found=false;
    while(size) {
        const auto& node=p.nodes[static_cast<std::size_t>(stack[--size])];
        if(!BoxSegment(origin,direction,node.lo,node.hi,limit))continue;
        if(node.count) {
            for(int i=node.first;i<node.first+node.count;++i) {
                const auto& tri=p.triangles[static_cast<std::size_t>(i)];float t=0;
                if(!SegmentTriangle(origin,direction,tri,limit,t))continue;
                // Preserve winding. Flipping normals toward the ray would make
                // the underside of the belly/fins a false walkable floor.
                const auto normal=Unit(Vector(tri.normal,p.world));
                if(standing && normal.y<WalkNormalY)continue;
                limit=t;found=true;contact.valid=true;contact.part=static_cast<int>(index);
                contact.fraction=t;contact.localPoint=Add(origin,Mul(direction,t));
                contact.point=Add(from,Mul(delta,t));contact.normal=normal;contact.generation=generation;
            }
        } else {stack[static_cast<std::size_t>(size++)]=node.left;stack[static_cast<std::size_t>(size++)]=node.right;}
    }
    return found;
}
inline XMFLOAT3 ClosestPoint(XMFLOAT3 p,const Triangle& t)
{
    const auto ab=Sub(t.b,t.a),ac=Sub(t.c,t.a),ap=Sub(p,t.a);
    const float d1=Dot(ab,ap),d2=Dot(ac,ap);if(d1<=0 && d2<=0)return t.a;
    const auto bp=Sub(p,t.b);const float d3=Dot(ab,bp),d4=Dot(ac,bp);if(d3>=0 && d4<=d3)return t.b;
    const float vc=d1*d4-d3*d2;
    if(vc<=0 && d1>=0 && d3<=0)return Add(t.a,Mul(ab,d1/(d1-d3)));
    const auto cp=Sub(p,t.c);const float d5=Dot(ab,cp),d6=Dot(ac,cp);if(d6>=0 && d5<=d6)return t.c;
    const float vb=d5*d2-d1*d6;
    if(vb<=0 && d2>=0 && d6<=0)return Add(t.a,Mul(ac,d2/(d2-d6)));
    const float va=d3*d6-d5*d4;
    if(va<=0 && d4-d3>=0 && d5-d6>=0)return Add(t.b,Mul(Sub(t.c,t.b),(d4-d3)/(d4-d3+d5-d6)));
    const float inv=1/(va+vb+vc);return Add(t.a,Add(Mul(ab,vb*inv),Mul(ac,vc*inv)));
}
inline void ClosestSegments(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT3& p,XMFLOAT3& q)
{
    const auto first=Sub(b,a),second=Sub(d,c),r=Sub(a,c);
    const float aa=Dot(first,first),ee=Dot(second,second),ff=Dot(second,r);
    float s=0,t=0;
    if(aa<=1.e-20f && ee<=1.e-20f){p=a;q=c;return;}
    if(aa<=1.e-20f)t=std::clamp(ff/ee,0.0f,1.0f);
    else {
        const float cc=Dot(first,r);
        if(ee<=1.e-20f)s=std::clamp(-cc/aa,0.0f,1.0f);
        else {
            const float bb=Dot(first,second),denominator=aa*ee-bb*bb;
            if(denominator>aa*ee*1.e-7f)s=std::clamp((bb*ff-cc*ee)/denominator,0.0f,1.0f);
            t=(bb*s+ff)/ee;
            if(t<0){t=0;s=std::clamp(-cc/aa,0.0f,1.0f);}
            else if(t>1){t=1;s=std::clamp((bb-cc)/aa,0.0f,1.0f);}
        }
    }
    p=Add(a,Mul(first,s));q=Add(c,Mul(second,t));
}
inline void ClosestCapsuleAxis(XMFLOAT3 a,XMFLOAT3 b,const Triangle& tri,XMFLOAT3& axis,XMFLOAT3& surface)
{
    float t=0;
    if(SegmentTriangle(a,Sub(b,a),tri,1,t)){axis=surface=Add(a,Mul(Sub(b,a),t));return;}
    axis=a;surface=ClosestPoint(a,tri);float best=Dot(Sub(axis,surface),Sub(axis,surface));
    const auto consider=[&](XMFLOAT3 p,XMFLOAT3 q) {
        const float distance=Dot(Sub(p,q),Sub(p,q));if(distance<best){best=distance;axis=p;surface=q;}
    };
    consider(b,ClosestPoint(b,tri));
    const std::array<XMFLOAT3,3> vertices{{tri.a,tri.b,tri.c}};
    for(std::size_t edge=0;edge<3;++edge) {
        XMFLOAT3 p,q;ClosestSegments(a,b,vertices[edge],vertices[(edge+1)%3],p,q);consider(p,q);
    }
}
inline bool Overlap(XMFLOAT3 lo,XMFLOAT3 hi,XMFLOAT3 otherLo,XMFLOAT3 otherHi)
{return lo.x<=otherHi.x&&hi.x>=otherLo.x&&lo.y<=otherHi.y&&hi.y>=otherLo.y&&lo.z<=otherHi.z&&hi.z>=otherLo.z;}
} // namespace Detail

inline bool Active()
{return PirateColossusTest::active && PirateColossusTest::encounterNpcActive && Detail::poseReady;}
inline void DeactivatePose()
{Detail::poseReady=false;for(auto& p:Detail::parts)p.posed=false;++generation;}
inline void Clear()
{for(auto& p:Detail::parts)p={};Detail::poseReady=false;++generation;}
inline bool InitializePart(std::size_t part,const std::vector<XMFLOAT3>& vertices,const std::vector<std::uint16_t>& indices)
{
    using namespace Detail;
    if(part>=PartCount || vertices.empty() || indices.empty() || indices.size()%3)return false;
    auto& p=parts[part];p={};poseReady=false;p.triangles.reserve(indices.size()/3);
    for(std::size_t i=0;i<indices.size();i+=3) {
        const auto a=indices[i],b=indices[i+1],c=indices[i+2];
        if(a>=vertices.size()||b>=vertices.size()||c>=vertices.size())return false;
        Triangle t;t.a=vertices[a];t.b=vertices[b];t.c=vertices[c];
        if(!Finite(t.a)||!Finite(t.b)||!Finite(t.c))return false;
        t.normal=Cross(Sub(t.b,t.a),Sub(t.c,t.a));
        if(Dot(t.normal,t.normal)<1.e-20f)continue;
        t.normal=Unit(t.normal);t.center=Mul(Add(t.a,Add(t.b,t.c)),1.0f/3);
        p.triangles.push_back(t);
    }
    if(p.triangles.empty() || p.triangles.size()>static_cast<std::size_t>((std::numeric_limits<int>::max)()))return false;
    p.nodes.reserve(p.triangles.size()/4+1);BuildNode(p,0,static_cast<int>(p.triangles.size()));return true;
}
inline void Publish(const std::array<XMFLOAT4X4,PartCount>& matrices)
{
    using namespace Detail;
    poseReady=false;
    for(std::size_t i=0;i<PartCount;++i) {
        auto& p=parts[i];p.posed=false;if(p.nodes.empty())return;
        const auto& m=matrices[i];for(int row=0;row<4;++row)for(int col=0;col<4;++col)if(!std::isfinite(m.m[row][col]))return;
        DirectX::XMVECTOR determinant;
        const auto inverse=DirectX::XMMatrixInverse(&determinant,DirectX::XMLoadFloat4x4(&m));
        const float det=DirectX::XMVectorGetX(determinant);if(!std::isfinite(det)||det<=1.e-10f)return;
        p.scale=std::sqrt(m._11*m._11+m._12*m._12+m._13*m._13);if(!std::isfinite(p.scale)||p.scale<=0)return;
        p.world=m;DirectX::XMStoreFloat4x4(&p.inverse,inverse);
        const float inf=std::numeric_limits<float>::infinity();p.lo={inf,inf,inf};p.hi={-inf,-inf,-inf};
        const auto& bounds=p.nodes.front();
        for(int corner=0;corner<8;++corner)
            Expand(p.lo,p.hi,Point({corner&1?bounds.hi.x:bounds.lo.x,corner&2?bounds.hi.y:bounds.lo.y,corner&4?bounds.hi.z:bounds.lo.z},m));
        p.posed=true;
    }
    poseReady=true;
}
inline bool ToLocal(int part,XMFLOAT3 world,XMFLOAT3& local)
{
    if(!Active() || part<0 || part>=static_cast<int>(PartCount) || !Detail::Finite(world))return false;
    local=Detail::Point(world,Detail::parts[static_cast<std::size_t>(part)].inverse);return Detail::Finite(local);
}
inline bool ToWorld(int part,XMFLOAT3 local,XMFLOAT3& world)
{
    if(!Active() || part<0 || part>=static_cast<int>(PartCount) || !Detail::Finite(local))return false;
    world=Detail::Point(local,Detail::parts[static_cast<std::size_t>(part)].world);return Detail::Finite(world);
}
inline bool Trace(XMFLOAT3 from,XMFLOAT3 to,Contact& contact)
{
    using namespace Detail;contact={};
    if(!Active() || !Finite(from)||!Finite(to))return false;
    const auto delta=Sub(to,from);if(Dot(delta,delta)<1.e-12f)return false;
    float limit=1;
    for(std::size_t part=0;part<PartCount;++part)
        if(BoxSegment(from,delta,parts[part].lo,parts[part].hi,limit))TracePart(part,from,delta,limit,contact,false);
    return contact.valid;
}
inline bool Support(XMFLOAT3 position,float radius,float maxY,Contact& contact)
{
    using namespace Detail;contact={};
    if(!Active() || !Finite(position)||!std::isfinite(radius)||radius<0 || !std::isfinite(maxY))return false;
    const float foot=std::max(0.0f,radius*.70f);
    const std::array<XMFLOAT3,5> samples{{{0,0,0},{foot,0,0},{-foot,0,0},{0,0,foot},{0,0,-foot}}};
    float best=-std::numeric_limits<float>::infinity();
    for(std::size_t sample=0;sample<(foot>0?samples.size():1);++sample) {
        const auto offset=samples[sample];
        const XMFLOAT3 origin{position.x+offset.x,maxY,position.z+offset.z};
        for(std::size_t part=0;part<PartCount;++part) {
            const auto& p=parts[part];
            if(origin.x<p.lo.x || origin.x>p.hi.x || origin.z<p.lo.z || origin.z>p.hi.z || maxY<p.lo.y)continue;
            const XMFLOAT3 delta{0,p.lo.y-.1f-maxY,0};float limit=1;Contact candidate;
            if(TracePart(part,origin,delta,limit,candidate,true) && candidate.point.y>best) {
                best=candidate.point.y;contact=candidate;
            }
        }
    }
    return contact.valid;
}
inline void ResolveCapsule(XMFLOAT3& position,float radius,float height)
{
    using namespace Detail;
    if(!Active() || !Finite(position) || !std::isfinite(radius) || radius<=0 || !std::isfinite(height))return;
    height=std::max(height,radius*2);
    // Exact closest pair between the capsule axis and each candidate triangle
    // (face intersection, endpoints and edges). Existing horizontal movement
    // supplies swept substeps; no gaps between sampled spheres or box proxy.
    for(int iteration=0;iteration<3;++iteration) {
        XMFLOAT3 strongest{};float depth=0;
        for(std::size_t part=0;part<PartCount;++part) {
            const auto& p=parts[part];
            if(!Overlap({position.x-radius,position.y,position.z-radius},
                {position.x+radius,position.y+height,position.z+radius},p.lo,p.hi))continue;
            const float localRadius=radius/p.scale;
            const auto bottom=Point(Add(position,{0,radius,0}),p.inverse);
            const auto top=Point(Add(position,{0,height-radius,0}),p.inverse);
            const XMFLOAT3 extent{localRadius,localRadius,localRadius};
            auto lo=bottom,hi=bottom;Expand(lo,hi,top);lo=Sub(lo,extent);hi=Add(hi,extent);
                std::array<int,128> stack{};int size=1;
                while(size) {
                    const auto& node=p.nodes[static_cast<std::size_t>(stack[--size])];
                    if(!Overlap(lo,hi,node.lo,node.hi))continue;
                    if(!node.count) {stack[static_cast<std::size_t>(size++)]=node.left;stack[static_cast<std::size_t>(size++)]=node.right;continue;}
                    for(int i=node.first;i<node.first+node.count;++i) {
                        const auto& tri=p.triangles[static_cast<std::size_t>(i)];XMFLOAT3 center,closest;
                        ClosestCapsuleAxis(bottom,top,tri,center,closest);
                        const auto delta=Sub(center,closest);const float distanceSq=Dot(delta,delta);
                        if(distanceSq>=localRadius*localRadius)continue;
                        const auto normal=Unit(Vector(tri.normal,p.world));const auto surface=Point(closest,p.world);
                        // Standing/step-up is resolved by the player's support
                        // path, not by lateral repulsion from an upward face.
                        if(normal.y>=WalkNormalY && position.y>=surface.y-.10f)continue;
                        const float signedDistance=Dot(delta,tri.normal)*p.scale;
                        const float push=signedDistance<0 ? radius-signedDistance : radius-std::sqrt(distanceSq)*p.scale;
                        if(push<=depth)continue;
                        auto direction=signedDistance<=0 || distanceSq<1.e-16f ? normal : Unit(Vector(delta,p.world));
                        strongest=Mul(direction,std::min(push,radius*1.5f));depth=push;
                    }
                }
        }
        if(depth<=.0001f)break;
        position=Add(position,strongest);
    }
}
} // namespace PirateLeviathanContact
