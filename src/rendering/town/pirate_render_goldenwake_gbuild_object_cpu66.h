#pragma once
#include "rendering/mesh/pirate_render_authored_scene_instance.h"
#include "rendering/scene/pirate_render_original_object_scalars_cpu.h"
#include <memory>
#include <tuple>
#include <cstring>

namespace PirateRender
{
// Exact actual GBUILD Object assignments, shared with the original DX11 append.
template<class Object>
inline void ApplyGoldenwakeGbuildOriginalObjectCpu66(Object& object,
    const AuthoredStaticSceneInstance& placement)
{
    object.position={placement.worldPosition[0],placement.worldPosition[1],placement.worldPosition[2]};
    object.rotation={0,placement.yaw,0};
    object.scale={placement.uniformScale,placement.uniformScale,placement.uniformScale};
}
inline OriginalObjectMaterializationCpu41 CaptureGoldenwakeGbuildOriginalObjectCpu66(
    const AuthoredStaticSceneInstance& placement,bool actualThinGlass)
{
    OriginalObjectScalarsCpu42 scalar;
    ApplyGoldenwakeGbuildOriginalObjectCpu66(scalar,placement);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,true,actualThinGlass);
}
// Per genuine post-batch source product: scalar heap, original/GPU/b0/source-index
// pointer slots and allocator reserve. Actual source profile bounds the count.
inline constexpr std::size_t kGoldenwakeGbuildOriginalFieldBytesCpu66=
    sizeof(OriginalObjectMaterializationCpu41)+
    4*sizeof(std::shared_ptr<const OriginalObjectMaterializationCpu41>)+64;

// ONLY b0 inputs, not Object/material equivalence. Each immutable full product
// retains its TRUE per-part thinGlass and all exclusion/material source fields.
inline bool SameGoldenwakeGbuildB0InputsCpu66(
    const OriginalObjectMaterializationCpu41& a,const OriginalObjectMaterializationCpu41& b)
{
    DirectX::XMFLOAT4X4 aw{},bw{};
    DirectX::XMStoreFloat4x4(&aw,OriginalObjectWorldCpu41(a));
    DirectX::XMStoreFloat4x4(&bw,OriginalObjectWorldCpu41(b));
    if(!a.captured || !b.captured || std::memcmp(&aw,&bw,sizeof(aw)) || a.sailFill!=b.sailFill)return false;
    const auto fields=[](const OriginalMeshObjectShaderFieldsCpu& f) {
        return std::tie(f.authoredSurface,f.foliageSurface,f.windResponsive,
            f.softWaterParticle,f.waterSpray,f.explosionTransparent,f.alphaBlended,f.additiveBlended,
            f.effectAge,f.effectSeed,f.effectOpacity,f.stylizedEffectKind,f.sailOpen,f.foliageWindPhase,
            f.windStrokeStart,f.windStrokeEnd,f.distantAtmosphereDistance,f.distantAtmosphereClass,
            f.softParticleAge,f.softParticleKind,f.softParticleStrength,f.softParticleLodFade);
    };
    return fields(a.fields)==fields(b.fields);
}
} // namespace PirateRender
