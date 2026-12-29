#pragma once

// Shared source-order kernel. Backend owners supply actual model membership
// and component-transform equality; no catalog, bounds or draw flag alone
// can invent membership. Independent objects precede first-seen groups.
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

namespace TownHlodSelectionCpu
{
inline constexpr std::size_t kNoMediumPart=std::numeric_limits<std::size_t>::max();
struct Group
{
    std::size_t representativeOrdinal=0;
    std::vector<std::size_t> members;
};
struct Groups
{
    std::vector<std::size_t> independent;
    std::vector<Group> groups;
};
template<class Independent,class SameGroup>
inline Groups BuildGroups(std::size_t count,Independent independent,SameGroup sameGroup)
{
    Groups result;
    for(std::size_t ordinal=0;ordinal<count;++ordinal)
    {
        if(independent(ordinal)){result.independent.push_back(ordinal);continue;}
        auto found=std::find_if(result.groups.begin(),result.groups.end(),[&](const Group& group){
            return sameGroup(ordinal,group.representativeOrdinal);});
        if(found==result.groups.end())result.groups.push_back({ordinal,{ordinal}});
        else found->members.push_back(ordinal);
    }
    return result;
}
struct SelectedSource
{
    std::size_t sourceObjectOrdinal=0,representativeOrdinal=0;
    int replacementLevel=0;
    std::size_t mediumPartOrdinal=kNoMediumPart;
};
template<class IndependentRange,class GroupRange,class EmitIndependent,class EmitGroup>
inline void VisitIndependentThenGroups(const IndependentRange& independent,const GroupRange& groups,
    EmitIndependent emitIndependent,EmitGroup emitGroup)
{
    for(auto ordinal:independent)emitIndependent(ordinal);
    for(std::size_t group=0;group<groups.size();++group)emitGroup(group);
}
template<class GroupRange,class PartCount,class Emit>
inline void VisitSelectedSources(const std::vector<std::size_t>& independent,
    const GroupRange& groups,const std::vector<int>& choices,PartCount partCount,Emit emit)
{
    if(groups.size()!=choices.size())throw std::runtime_error("Town HLOD group choice count differs");
    VisitIndependentThenGroups(independent,groups,
    [&](auto ordinal){emit(SelectedSource{ordinal,ordinal,0,kNoMediumPart});},
    [&](std::size_t groupOrdinal) {
        const auto& group=groups[groupOrdinal];const int level=choices[groupOrdinal];
        if(level<0)return;
        if(level==0)
        {
            for(auto ordinal:group.members)emit(SelectedSource{ordinal,group.representativeOrdinal,0,kNoMediumPart});
            return;
        }
        if(level!=1 && level!=2)throw std::runtime_error("Town HLOD replacement level is invalid");
        const auto count=partCount(groupOrdinal,level);
        for(std::size_t part=0;part<count;++part)emit(SelectedSource{
            group.representativeOrdinal,group.representativeOrdinal,level,level==1 ? part : kNoMediumPart});
    });
}

// Same float plane extraction/normalization and sphere test as the original
// BuildRenderFrustum/IsSphereVisibleInFrustum. Not the conservative double
// main-color preview visibility helper and not ShadowCSM::Visible's OBB test.
inline std::array<DirectX::XMFLOAT4,6> ShadowFrustum(const DirectX::XMFLOAT4X4& m)
{
    std::array<DirectX::XMFLOAT4,6> planes{{
        {m._14+m._11,m._24+m._21,m._34+m._31,m._44+m._41},
        {m._14-m._11,m._24-m._21,m._34-m._31,m._44-m._41},
        {m._14+m._12,m._24+m._22,m._34+m._32,m._44+m._42},
        {m._14-m._12,m._24-m._22,m._34-m._32,m._44-m._42},
        {m._13,m._23,m._33,m._43},
        {m._14-m._13,m._24-m._23,m._34-m._33,m._44-m._43}}};
    for(auto& plane:planes)
    {
        const float length=std::sqrt(plane.x*plane.x+plane.y*plane.y+plane.z*plane.z);
        if(length<=.00001f)continue;
        const float invLength=1.f/length;
        plane={plane.x*invLength,plane.y*invLength,plane.z*invLength,plane.w*invLength};
    }
    return planes;
}
inline bool SphereVisible(const std::array<DirectX::XMFLOAT4,6>& planes,
    const DirectX::XMFLOAT3& center,float radius)
{
    radius=std::max(0.f,radius);
    for(const auto& plane:planes)
    {
        const float distance=plane.x*center.x+plane.y*center.y+plane.z*center.z+plane.w;
        if(distance < -radius)return false;
    }
    return true;
}
} // namespace TownHlodSelectionCpu
