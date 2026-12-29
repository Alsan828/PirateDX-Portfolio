#pragma once
#include "gameplay/creatures/leviathan/pirate_leviathan_contact.h"
#include "pirate_controlled_creature_state.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

// Player-only contact. Geometry and accepted poses never borrow the encounter
// actor's globals, nor temporary render/NPC pose selections.
namespace PiratePlayerColossusContact
{
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
using DirectX::XMFLOAT4X4;
enum class Form { None,Leviathan,SkyRavager };
struct Contact
{
    bool valid=false;
    float fraction=1;
    XMFLOAT3 point{},normal{},localPoint{};
    int part=-1;
    Form form=Form::None;
    std::uint64_t generation=0;
};
namespace Detail
{
namespace Geometry=PirateLeviathanContact::Detail;
using Geometry::Add;using Geometry::Sub;using Geometry::Mul;
using Geometry::Dot;using Geometry::Cross;using Geometry::Finite;
using Geometry::Unit;using Geometry::Point;using Geometry::Vector;
using Geometry::Expand;using Geometry::BoxSegment;
struct Pose
{
    XMFLOAT4X4 world{},inverse{};
    XMFLOAT4 rotation{0,0,0,1};
    XMFLOAT3 translation{},lo{},hi{};
    float scale=1;
    bool valid=false;
};
struct Part
{
    Geometry::Part geometry;
    Pose current,previous;
    float radius=0;
};
struct Body
{
    std::vector<Part> parts;
    std::uint64_t generation=1;
    bool poseReady=false,history=false;
    XMFLOAT3 lo{},hi{};
};
inline Body sea,sky;
inline Form previousFrameForm=Form::None;
inline Body* Select(Form form)
{return form==Form::Leviathan?&sea:form==Form::SkyRavager?&sky:nullptr;}
inline bool ReadPose(const XMFLOAT4X4& matrix,const Geometry::Part& mesh,Pose& out)
{
    out={};
    for(const auto& row:matrix.m)for(const float value:row)if(!std::isfinite(value))return false;
    DirectX::XMVECTOR determinant,scale,rotation,translation;
    const auto world=DirectX::XMLoadFloat4x4(&matrix);
    const auto inverse=DirectX::XMMatrixInverse(&determinant,world);
    const float det=DirectX::XMVectorGetX(determinant);
    if(!std::isfinite(det) || det<=1.e-10f ||
        !DirectX::XMMatrixDecompose(&scale,&rotation,&translation,world))return false;
    XMFLOAT3 axes;
    DirectX::XMStoreFloat3(&axes,scale);
    if(!Finite(axes)||axes.x<=0 || std::abs(axes.x-axes.y)>axes.x*.001f ||
        std::abs(axes.x-axes.z)>axes.x*.001f)return false;
    out.world=matrix;DirectX::XMStoreFloat4x4(&out.inverse,inverse);
    DirectX::XMStoreFloat4(&out.rotation,DirectX::XMQuaternionNormalize(rotation));
    DirectX::XMStoreFloat3(&out.translation,translation);out.scale=axes.x;
    const float infinity=std::numeric_limits<float>::infinity();
    out.lo={infinity,infinity,infinity};out.hi={-infinity,-infinity,-infinity};
    const auto& box=mesh.nodes.front();
    for(int corner=0;corner<8;++corner)Expand(out.lo,out.hi,Point(
        {corner&1?box.hi.x:box.lo.x,corner&2?box.hi.y:box.lo.y,corner&4?box.hi.z:box.lo.z},matrix));
    out.valid=Finite(out.lo)&&Finite(out.hi);return out.valid;
}
inline Pose Interpolate(const Pose& before,const Pose& after,float fraction)
{
    if(fraction<=0)return before;
    if(fraction>=1)return after;
    using namespace DirectX;
    Pose result;
    result.translation=Add(before.translation,Mul(Sub(after.translation,before.translation),fraction));
    result.scale=before.scale+(after.scale-before.scale)*fraction;
    const auto quaternion=XMQuaternionSlerp(XMLoadFloat4(&before.rotation),XMLoadFloat4(&after.rotation),fraction);
    XMStoreFloat4(&result.rotation,quaternion);
    const auto matrix=XMMatrixScaling(result.scale,result.scale,result.scale)*
        XMMatrixRotationQuaternion(quaternion)*XMMatrixTranslation(result.translation.x,result.translation.y,result.translation.z);
    XMStoreFloat4x4(&result.world,matrix);
    XMStoreFloat4x4(&result.inverse,XMMatrixInverse(nullptr,matrix));
    result.valid=true;return result;
}
inline bool TraceLocal(const Geometry::Part& mesh,const XMFLOAT3& from,const XMFLOAT3& delta,
    float& limit,XMFLOAT3& point,XMFLOAT3& normal)
{
    if(mesh.nodes.empty() || !Finite(from) || !Finite(delta) || Dot(delta,delta)<1.e-20f)return false;
    std::array<int,128> stack{};int count=1;bool found=false;
    while(count) {
        const auto& node=mesh.nodes[static_cast<std::size_t>(stack[--count])];
        if(!BoxSegment(from,delta,node.lo,node.hi,limit))continue;
        if(node.count)for(int n=node.first;n<node.first+node.count;++n) {
            const auto& triangle=mesh.triangles[static_cast<std::size_t>(n)];float fraction=0;
            if(!Geometry::SegmentTriangle(from,delta,triangle,limit,fraction))continue;
            limit=fraction;point=Add(from,Mul(delta,fraction));normal=triangle.normal;found=true;
        } else {
            stack[static_cast<std::size_t>(count++)]=node.left;
            stack[static_cast<std::size_t>(count++)]=node.right;
        }
    }
    return found;
}
inline int MotionSteps(const Part& part,XMFLOAT3 from,XMFLOAT3 to,float frameStartFraction)
{
    const auto& before=part.previous;const auto& after=part.current;
    const float cosine=std::clamp(std::abs(DirectX::XMVectorGetX(DirectX::XMVector4Dot(
        DirectX::XMLoadFloat4(&before.rotation),DirectX::XMLoadFloat4(&after.rotation)))),0.0f,1.0f);
    const float angle=2*std::acos(cosine)*(1-frameStartFraction);
    const auto startPivot=Add(before.translation,Mul(Sub(after.translation,before.translation),frameStartFraction));
    const auto first=Sub(from,startPivot),last=Sub(to,after.translation);
    const float radius=std::max({part.radius*std::max(before.scale,after.scale),
        std::sqrt(Dot(first,first)),std::sqrt(Dot(last,last))});
    const auto travel=Sub(last,first);
    // Bound inverse rigid-motion curve curvature, including the cross term
    // from a translating projectile in a rotating frame. Using only the mesh
    // radius underestimates this when a fast round starts outside the body.
    // Target one-centimetre chord error; pathological turns remain capped at
    // 32 slices. Fixed-attitude translation is one exact relative local ray.
    const float curvature=angle*angle*radius+2*angle*std::sqrt(Dot(travel,travel));
    const float wanted=std::ceil(std::sqrt(std::max(0.0f,curvature)/.08f));
    return !std::isfinite(wanted)||wanted>=32?32:std::max(1,static_cast<int>(wanted));
}
inline bool TraceBody(Body& body,Form form,XMFLOAT3 from,XMFLOAT3 to,Contact& out,bool moving,
    float frameStartFraction=0)
{
    if(!body.poseReady || !Finite(from)||!Finite(to) || !std::isfinite(frameStartFraction) ||
        frameStartFraction<0 || frameStartFraction>1)return false;
    const auto delta=Sub(to,from);if(!Finite(delta))return false;float best=1;
    for(std::size_t slot=0;slot<body.parts.size();++slot) {
        const auto& part=body.parts[slot];const auto& current=part.current;
        if(!current.valid || part.geometry.nodes.empty())continue;
        const bool history=moving&&body.history&&part.previous.valid &&
            std::abs(current.scale-part.previous.scale)<=current.scale*.001f;
        XMFLOAT3 lo=current.lo,hi=current.hi;
        if(history) {
            // The whole rigid part stays inside this sphere swept between its
            // bind pivots, even when a fin swings beyond both endpoint AABBs.
            const float radius=part.radius*std::max(current.scale,part.previous.scale);
            const auto& a=part.previous.translation;const auto& b=current.translation;
            lo={std::min(a.x,b.x)-radius,std::min(a.y,b.y)-radius,std::min(a.z,b.z)-radius};
            hi={std::max(a.x,b.x)+radius,std::max(a.y,b.y)+radius,std::max(a.z,b.z)+radius};
        }
        if(!BoxSegment(from,delta,lo,hi,best))continue;
        const int steps=history?MotionSteps(part,from,to,frameStartFraction):1;
        for(int step=0;step<steps;++step) {
            const float begin=float(step)/steps,end=std::min(best,float(step+1)/steps);
            if(begin>=end)break;
            const float bodyBegin=frameStartFraction+(1-frameStartFraction)*begin;
            const float bodyEnd=frameStartFraction+(1-frameStartFraction)*end;
            const Pose first=history?Interpolate(part.previous,current,bodyBegin):current;
            const Pose last=history?Interpolate(part.previous,current,bodyEnd):current;
            const auto localFrom=Point(Add(from,Mul(delta,begin)),first.inverse);
            const auto localTo=Point(Add(from,Mul(delta,end)),last.inverse);
            float localLimit=1;XMFLOAT3 localPoint,localNormal;
            if(!TraceLocal(part.geometry,localFrom,Sub(localTo,localFrom),localLimit,localPoint,localNormal))continue;
            const float fraction=begin+(end-begin)*localLimit;
            const float bodyFraction=frameStartFraction+(1-frameStartFraction)*fraction;
            const Pose at=history?Interpolate(part.previous,current,bodyFraction):current;
            auto worldNormal=Unit(Vector(localNormal,at.world));
            if(Dot(worldNormal,delta)>0)worldNormal=Mul(worldNormal,-1);
            best=fraction;out.valid=true;out.form=form;out.generation=body.generation;
            out.fraction=fraction;out.part=static_cast<int>(slot);out.localPoint=localPoint;
            out.point=Point(localPoint,at.world);out.normal=worldNormal;
            break; // Remaining time slices for this part are later contacts.
        }
    }
    return out.valid;
}
}

inline Form CurrentForm()
{
    if(!PirateColossusTest::RuntimeEnabled())return Form::None;
    if(PirateSkyRavager::OwnsPlayer())return Form::SkyRavager;
    return PirateColossusTest::OwnsPlayer()?Form::Leviathan:Form::None;
}
inline bool Active()
{
    const auto* body=Detail::Select(CurrentForm());
    return body && body->poseReady;
}
inline std::uint64_t Generation()
{
    const auto* body=Detail::Select(CurrentForm());
    return body&&body->poseReady?body->generation:0;
}
inline void Clear(Form form)
{
    auto* body=Detail::Select(form);if(!body)return;
    body->parts.clear();body->poseReady=body->history=false;body->lo=body->hi={};
    if(++body->generation==0)++body->generation;
    if(Detail::previousFrameForm==form)Detail::previousFrameForm=Form::None;
}
inline void Clear()
{Clear(Form::Leviathan);Clear(Form::SkyRavager);}
inline bool Begin(Form form,std::size_t count)
{
    Clear(form);auto* body=Detail::Select(form);
    if(!body || count==0 || count>32)return false;
    body->parts.resize(count);return true;
}
inline bool InitializePart(Form form,std::size_t slot,const std::vector<XMFLOAT3>& vertices,
    const std::vector<std::uint16_t>& indices)
{
    using namespace Detail;
    auto* body=Select(form);
    if(!body || slot>=body->parts.size() || vertices.empty() || indices.empty() || indices.size()%3)return false;
    auto& part=body->parts[slot];part={};auto& mesh=part.geometry;body->poseReady=false;
    mesh.triangles.reserve(indices.size()/3);
    for(std::size_t n=0;n<indices.size();n+=3) {
        const auto a=indices[n],b=indices[n+1],c=indices[n+2];
        if(a>=vertices.size() || b>=vertices.size() || c>=vertices.size())return false;
        Geometry::Triangle triangle;triangle.a=vertices[a];triangle.b=vertices[b];triangle.c=vertices[c];
        if(!Finite(triangle.a)||!Finite(triangle.b)||!Finite(triangle.c))return false;
        triangle.normal=Cross(Sub(triangle.b,triangle.a),Sub(triangle.c,triangle.a));
        if(Dot(triangle.normal,triangle.normal)<1.e-20f)continue;
        triangle.normal=Unit(triangle.normal);triangle.center=Mul(Add(triangle.a,Add(triangle.b,triangle.c)),1.0f/3);
        mesh.triangles.push_back(triangle);
    }
    if(mesh.triangles.empty() || mesh.triangles.size()>static_cast<std::size_t>((std::numeric_limits<int>::max)()))return false;
    mesh.nodes.reserve(mesh.triangles.size()/4+1);Geometry::BuildNode(mesh,0,static_cast<int>(mesh.triangles.size()));
    const auto& bounds=mesh.nodes.front();
    for(int corner=0;corner<8;++corner) {
        const XMFLOAT3 point{corner&1?bounds.hi.x:bounds.lo.x,corner&2?bounds.hi.y:bounds.lo.y,corner&4?bounds.hi.z:bounds.lo.z};
        part.radius=std::max(part.radius,std::sqrt(Dot(point,point)));
    }
    return std::isfinite(part.radius);
}
template<class Source>
inline bool InitializeMeshPart(Form form,std::size_t slot,const Source& source)
{
    std::vector<XMFLOAT3> vertices;vertices.reserve(source.vertices.size());
    for(const auto& vertex:source.vertices)vertices.push_back(vertex.position);
    return InitializePart(form,slot,vertices,source.indices);
}
inline bool Publish(Form form,const XMFLOAT4X4* matrices,std::size_t count)
{
    using namespace Detail;
    auto* body=Select(form);if(!body || !matrices || count!=body->parts.size())return false;
    body->poseReady=false;
    const float infinity=std::numeric_limits<float>::infinity();body->lo={infinity,infinity,infinity};body->hi={-infinity,-infinity,-infinity};
    for(std::size_t n=0;n<count;++n) {
        auto& part=body->parts[n];
        if(part.geometry.nodes.empty() || !ReadPose(matrices[n],part.geometry,part.current))return false;
        Expand(body->lo,body->hi,part.current.lo);Expand(body->lo,body->hi,part.current.hi);
    }
    body->poseReady=true;return true;
}
inline void BeginFrame()
{
    const auto current=CurrentForm();
    for(const auto form:{Form::Leviathan,Form::SkyRavager}) {
        auto* body=Detail::Select(form);
        body->history=form==current && form==Detail::previousFrameForm && body->poseReady;
        for(auto& part:body->parts)part.previous=part.current;
    }
    Detail::previousFrameForm=current;
}
inline bool Trace(XMFLOAT3 from,XMFLOAT3 to,Contact& contact,float frameStartFraction=0)
{
    contact={};const auto form=CurrentForm();auto* body=Detail::Select(form);
    return body&&Detail::TraceBody(*body,form,from,to,contact,true,frameStartFraction);
}
inline bool Bounds(XMFLOAT3& lo,XMFLOAT3& hi)
{
    const auto* body=Detail::Select(CurrentForm());if(!body || !body->poseReady)return false;
    lo=body->lo;hi=body->hi;return true;
}
inline bool AimPoint(const XMFLOAT3& firingOrigin,XMFLOAT3& point,
    float minimumY=-(std::numeric_limits<float>::max)())
{
    using namespace Detail;
    const auto form=CurrentForm();auto* body=Select(form);
    if(!body || !body->poseReady || !Finite(firingOrigin) || !std::isfinite(minimumY))return false;
    float best=std::numeric_limits<float>::infinity();bool found=false;
    for(const auto& part:body->parts) {
        if(!part.current.valid || part.geometry.nodes.empty())continue;
        const auto& pose=part.current;
        if(pose.hi.y<minimumY)continue;
        const float height=pose.hi.y-pose.lo.y;
        const XMFLOAT3 centre=Mul(Add(pose.lo,pose.hi),.5f);
        // The caller can supply its real local water line. Aim high enough
        // on the visible upper side instead of continually selecting the
        // submerged belly. These are ray destinations, never returned hits.
        const float wanted=std::max(firingOrigin.y,minimumY+std::max(.5f,height*.12f));
        const std::array<XMFLOAT3,3> choices{{
            {centre.x,std::clamp(wanted,pose.lo.y+height*.3f,pose.hi.y-height*.08f),centre.z},
            {centre.x,pose.lo.y+height*.84f,centre.z},centre}};
        for(const auto candidate:choices) {
            Contact contact;
            const auto beyond=Add(firingOrigin,Mul(Sub(candidate,firingOrigin),1.0001f));
            if(!TraceBody(*body,form,firingOrigin,beyond,contact,false) || contact.point.y<minimumY)continue;
            const auto delta=Sub(contact.point,firingOrigin);
            const float score=Dot(delta,delta)+delta.y*delta.y*3;
            if(!std::isfinite(score)||score>=best)continue;
            best=score;point=contact.point;found=true;
        }
    }
    return found;
}
}
