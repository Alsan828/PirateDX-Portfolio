#pragma once

// Device-free original XY predicate. Supply actual material/Object fields
// and the original world sphere, not the enlarged CSM depth-fit bound.
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace TownShadowXYBoundsCpu
{
struct Projection { std::array<DirectX::XMFLOAT4,4> planes{}; float texelGuard=0; };
enum class Kind { Ineligible, Invalid, Inside, Outside };
struct Result { Kind kind; float gap; };
struct Material
{
    bool sourcePresent=false,townBuilding=false,townStaticZeroFlags=false,physicalLighting=false;
    float alphaCutoff=0,baseAlpha=0,emissionW=0;
    bool thinGlass=false,shipBreachCutout=false,shipTimberWeathering=false,shipRopeWeathering=false;
};
struct ObjectFlags
{
    bool collisionOnly=false,useWorldOverride=false,windResponsive=false,foliageSurface=false;
    bool firstPersonViewmodel=false,renderAfterWeather=false;
    float stylizedEffectKind=0,sailOpen=1,effectOpacity=1;
    bool alphaBlended=false,additiveBlended=false,softWaterParticle=false,waterSpray=false,explosionTransparent=false;
};
template<class Visit>
inline void VisitMaterial(const Material& m,Visit&& visit)
{
    visit(m.sourcePresent);visit(m.townBuilding);visit(m.townStaticZeroFlags);visit(m.physicalLighting);
    visit(m.alphaCutoff);visit(m.baseAlpha);visit(m.emissionW);visit(m.thinGlass);visit(m.shipBreachCutout);
    visit(m.shipTimberWeathering);visit(m.shipRopeWeathering);
}
inline bool SameMaterial(const Material& a,const Material& b) noexcept
{
    return a.sourcePresent==b.sourcePresent && a.townBuilding==b.townBuilding &&
        a.townStaticZeroFlags==b.townStaticZeroFlags && a.physicalLighting==b.physicalLighting &&
        a.alphaCutoff==b.alphaCutoff && a.baseAlpha==b.baseAlpha && a.emissionW==b.emissionW &&
        a.thinGlass==b.thinGlass && a.shipBreachCutout==b.shipBreachCutout &&
        a.shipTimberWeathering==b.shipTimberWeathering && a.shipRopeWeathering==b.shipRopeWeathering;
}
inline bool Eligible(const Material& source,const ObjectFlags& object) noexcept
{
    return source.sourcePresent && source.townBuilding && source.townStaticZeroFlags &&
        source.physicalLighting && source.alphaCutoff==0 && source.baseAlpha==1 &&
        std::isfinite(source.emissionW) && source.emissionW<=.5f && !source.thinGlass && !source.shipBreachCutout &&
        !source.shipTimberWeathering && !source.shipRopeWeathering &&
        !object.collisionOnly && !object.useWorldOverride && !object.windResponsive && !object.foliageSurface &&
        !object.firstPersonViewmodel && !object.renderAfterWeather && object.stylizedEffectKind==0 &&
        object.sailOpen==1 && object.effectOpacity==1 && !object.alphaBlended && !object.additiveBlended &&
        !object.softWaterParticle && !object.waterSpray && !object.explosionTransparent;
}
inline bool Finite(const DirectX::XMFLOAT3& p) noexcept
{
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
inline bool Prepare(Projection& projection,const DirectX::XMFLOAT4X4& m,unsigned mapSize)
{
    projection={};
    for(unsigned row=0;row<4;++row)
        for(unsigned column=0;column<4;++column)
            if(!std::isfinite(m.m[row][column]))return false;
    if(m._14!=0 || m._24!=0 || m._34!=0 || m._44!=1 || !mapSize)return false;
    projection.planes={{
        {m._14+m._11,m._24+m._21,m._34+m._31,m._44+m._41},
        {m._14-m._11,m._24-m._21,m._34-m._31,m._44-m._41},
        {m._14+m._12,m._24+m._22,m._34+m._32,m._44+m._42},
        {m._14-m._12,m._24-m._22,m._34-m._32,m._44-m._42}}};
    for(auto& plane:projection.planes) {
        const float length=std::sqrt(plane.x*plane.x+plane.y*plane.y+plane.z*plane.z);
        if(!std::isfinite(length) || length<=0.000001f)return false;
        projection.texelGuard=std::max(projection.texelGuard,4.0f/(length*mapSize));
        plane={plane.x/length,plane.y/length,plane.z/length,plane.w/length};
        if(!std::isfinite(plane.w))return false;
    }
    return std::isfinite(projection.texelGuard);
}
inline Result ClassifySphere(const DirectX::XMFLOAT3& center,float radius,
    bool actualBoundsValid,const Projection& projection)
{
    if(!actualBoundsValid || !Finite(center) || !std::isfinite(radius) || radius<0)return {Kind::Invalid,0};
    for(const auto& plane:projection.planes) {
        const float distance=plane.x*center.x+plane.y*center.y+plane.z*center.z+plane.w;
        const float magnitude=std::abs(plane.x*center.x)+std::abs(plane.y*center.y)+
            std::abs(plane.z*center.z)+std::abs(plane.w)+radius+1;
        const float roundingGuard=std::max(.001f,64*std::numeric_limits<float>::epsilon()*magnitude);
        const float gap=-distance-radius-projection.texelGuard-roundingGuard;
        if(std::isfinite(gap) && gap>0)return {Kind::Outside,gap};
    }
    return {Kind::Inside,0};
}
// Preserve ObjectScaledLocalBoundsCenter's tiny-value branches, arithmetic
// grouping and ObjectBoundsScale's .05 padding. Never decompose a world matrix.
inline bool OriginalNonOverrideSphere(const DirectX::XMFLOAT3& position,
    const DirectX::XMFLOAT3& rotation,const DirectX::XMFLOAT3& scale,
    const DirectX::XMFLOAT3& localCenter,float localRadius,bool actualBuffers,
    DirectX::XMFLOAT3& center,float& radius)
{
    using namespace DirectX;
    if(!Finite(position) || !Finite(rotation) || !Finite(scale) || !Finite(localCenter) ||
        !std::isfinite(localRadius) || localRadius<0 || !actualBuffers)return false;
    XMFLOAT3 rotatedCenter{};
    if(std::abs(localCenter.x)+std::abs(localCenter.y)+std::abs(localCenter.z)>0.00001f) {
        const XMFLOAT3 scaledCenter{localCenter.x*scale.x,localCenter.y*scale.y,localCenter.z*scale.z};
        if(std::abs(rotation.x)+std::abs(rotation.y)+std::abs(rotation.z)<=0.00001f)rotatedCenter=scaledCenter;
        else {
            const XMMATRIX matrix=XMMatrixRotationRollPitchYaw(rotation.x,rotation.y,rotation.z);
            XMStoreFloat3(&rotatedCenter,XMVector3TransformNormal(XMLoadFloat3(&scaledCenter),matrix));
        }
    }
    center={position.x+rotatedCenter.x,position.y+rotatedCenter.y,position.z+rotatedCenter.z};
    radius=localRadius*std::max(std::max(std::abs(scale.x),std::abs(scale.y)),std::abs(scale.z))+0.05f;
    return true;
}
} // namespace TownShadowXYBoundsCpu
