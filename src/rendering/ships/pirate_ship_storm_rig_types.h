#pragma once
#include <DirectXMath.h>
#include <array>
#include <cstdint>

namespace ShipStormRig
{
struct DrawConstants
{
    DirectX::XMFLOAT4 wind{}, weather{}, control{}, response{};
    DirectX::XMFLOAT4 tuning{1,1,1,1}, diagnostic{};
};
struct VertexBinding
{
    DirectX::XMFLOAT4 coord{}, gradU{}, gradV{}, extra{};
};
struct RopeBinding
{
    DirectX::XMFLOAT4 endpointA{},endpointB{},shape{},anchors{},sailPivotA{},sailPivotB{};
};
static_assert(sizeof(DrawConstants)==96 && sizeof(VertexBinding)==64 && sizeof(RopeBinding)==96);
struct Surface;
struct Controls
{
    bool enabled=true,sails=true,ropes=true,freeze=false,showBindings=false;
    float belly=1,edges=1,tight=1,loose=1;
    float responseSpeed=1,settlingDamping=1;
};
inline Controls controls;
inline std::uint32_t loadedSails=0,loadedRopes=0,loadedVertices=0;
struct GeometryStatus
{
    std::uint64_t vertices=0,movableVertices=0,ropeCurves=0,referenceSegments=0;
    float sailEnvelope=0,ropeEnvelope=0;
};
struct FrameStatus
{
    std::array<std::array<std::uint32_t,2>,3> submitted{}; // main/reflection/shadow, sail/rope
    std::array<GeometryStatus,3> geometry{}; // sums per binding, not unique geometry or VS invocations
    DrawConstants ownShip;
    bool hasOwnShip=false;
};
inline FrameStatus frameStatus;
}
