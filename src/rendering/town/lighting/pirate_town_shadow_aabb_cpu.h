#pragma once
#include "pirate_town_shadow_xy_bounds_cpu.h"

// Strict-zero XY support test. It never participates in CSM depth fitting.
namespace TownShadowAabbCpu {
using namespace TownShadowXYBoundsCpu;
inline Result Classify(const DirectX::XMFLOAT3& minimum,const DirectX::XMFLOAT3& maximum,
    const DirectX::XMFLOAT4X4& world,const DirectX::XMFLOAT4X4& light,const Projection& projection)
{
    const double lo[]{minimum.x,minimum.y,minimum.z},hi[]{maximum.x,maximum.y,maximum.z};
    double localAbs[3]{},worldAbs[3]{};
    for(unsigned i=0;i<3;++i){
        if(!std::isfinite(lo[i])||!std::isfinite(hi[i])||lo[i]>hi[i])return {Kind::Invalid,0};
        localAbs[i]=std::max(std::abs(lo[i]),std::abs(hi[i]));
    }
    for(unsigned i=0;i<4;++i)for(unsigned k=0;k<4;++k)
        if(!std::isfinite(world.m[i][k]))return {Kind::Invalid,0};
    if(world._14!=0||world._24!=0||world._34!=0||world._44!=1||
       !std::isfinite(projection.texelGuard)||projection.texelGuard<0)return {Kind::Invalid,0};
    for(unsigned k=0;k<3;++k){
        worldAbs[k]=std::abs(double(world.m[3][k]));
        for(unsigned i=0;i<3;++i)worldAbs[k]+=std::abs(double(world.m[i][k]))*localAbs[i];
        // Finite float inputs can still overflow in the vertex shader.
        if(!std::isfinite(worldAbs[k])||worldAbs[k]>std::numeric_limits<float>::max()/16.0)
            return {Kind::Invalid,0};
    }
    // Also bound the actual second float matrix multiply (including Z/W),
    // not just normalized planes. Undefined overflow must never justify culling.
    for(unsigned k=0;k<4;++k){
        double clipAbs=std::abs(double(light.m[3][k]));
        for(unsigned i=0;i<4;++i)if(!std::isfinite(light.m[i][k]))return {Kind::Invalid,0};
        for(unsigned i=0;i<3;++i)clipAbs+=std::abs(double(light.m[i][k]))*worldAbs[i];
        if(!std::isfinite(clipAbs)||clipAbs>std::numeric_limits<float>::max()/16.0)return {Kind::Invalid,0};
    }
    // Validate every plane before any rejection (fail open on malformed input).
    for(const auto& p:projection.planes)
        if(!Finite({p.x,p.y,p.z})||!std::isfinite(p.w))return {Kind::Invalid,0};
    for(const auto& p:projection.planes){
        const double n[]{p.x,p.y,p.z};
        double support=p.w,magnitude=std::abs(double(p.w))+1;
        for(unsigned k=0;k<3;++k){support+=double(world.m[3][k])*n[k];magnitude+=std::abs(n[k])*worldAbs[k];}
        for(unsigned i=0;i<3;++i){
            double coefficient=0;
            for(unsigned k=0;k<3;++k)coefficient+=double(world.m[i][k])*n[k];
            support+=coefficient*(coefficient>=0?hi[i]:lo[i]);
        }
        if(!std::isfinite(support)||!std::isfinite(magnitude))return {Kind::Invalid,0};
        const double guard=projection.texelGuard+std::max(.001,256.0*std::numeric_limits<float>::epsilon()*magnitude);
        if(support < -guard)return {Kind::Outside,float(std::min(-support-guard,double(std::numeric_limits<float>::max())))};
    }
    return {Kind::Inside,0};
}
}
