#pragma once
// Shared full fixed-ship Object producer. Parents remain the real RenderMesh
// or immutable validated PTOWN part; this product grants no GPU/High gate.
#include "pirate_render_original_object_scalars_cpu.h"
#include "pirate_render_ship_rig_motion.h"
#include <cstddef>
#include <string_view>
namespace PirateRender
{
struct FixedShipOriginalMeshFactsCpu45
{
    bool authored=false,thinGlass=false;
    std::string_view sourceName;
};
template<class Parts,class Facts,class Emit>
inline void EmitFixedShipBaseOriginalObjectsCpu45(const Parts& parts,float assetScale,Facts&& facts,Emit&& emit)
{
    std::size_t ordinal=0;
    for(const auto& parent:parts) {
        const auto mesh=facts(parent);
        // Same declarations/initializers as real Object, never a fabricated
        // DX11 mesh/default read. Only original fixed asset scale is set.
        OriginalObjectScalarsCpu42 scalar;
        scalar.scale={assetScale,assetScale,assetScale};
        const auto full=CaptureOriginalObjectMaterializationFromScalarsCpu42(
            scalar,mesh.authored,mesh.thinGlass);
        emit(ordinal++,parent,full);
    }
}
inline OriginalObjectMaterializationCpu41 BuildFixedShipRenderOriginalObjectCpu45(
    const OriginalObjectMaterializationCpu41& base,std::string_view sourceName,
    const FixedShipRigInputs& rig,const DirectX::XMMATRIX& shipWorld)
{
    using namespace DirectX;
    if(!base.captured)throw std::runtime_error("Own-ship original full Object is Missing.");
    auto full=base;
    // Exact ConfigureSailVisualObject(false), including shader fill/open.
    full.fields.windResponsive=false;full.sailFill=0;full.fields.sailOpen=1;
    const auto scale=XMMatrixScaling(base.scale.x,base.scale.y,base.scale.z);
    const auto rotation=XMMatrixRotationRollPitchYaw(base.rotation.x,base.rotation.y,base.rotation.z);
    const auto translation=XMMatrixTranslation(base.position.x,base.position.y,base.position.z);
    const auto motion=base.fields.authoredSurface ? FixedShipRigMotionForSource(sourceName,rig) : XMMatrixIdentity();
    // Preserve original rig * ShipVisualObjectWorldMatrix grouping and every
    // identity rotation/translation operation; no reassociation shortcut.
    const auto world=motion*(scale*rotation*translation*shipWorld);
    XMStoreFloat4x4(&full.worldOverride,world);full.useWorldOverride=true;
    // SetObjectWorldOverride also writes position, not only the matrix.
    XMStoreFloat3(&full.position,XMVector3TransformCoord(XMVectorZero(),world));
    return full;
}
} // namespace PirateRender
