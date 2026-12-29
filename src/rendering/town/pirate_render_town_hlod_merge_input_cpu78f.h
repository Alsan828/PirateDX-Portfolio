#pragma once
// Actual HLOD upload inputs, not a second PTOWN decode or a native GPU receipt.
#include "rendering/mesh/pirate_render_authored_static_packet.h"
#include "rendering/scene/pirate_render_original_object_materialization_cpu.h"
#include "rendering/scene/pirate_render_world_texture.h"
#include <memory>
#include <new>

namespace PirateRender
{
// Read at the original process-life flag owner; never read the environment twice.
bool CaptureOriginalTownHlodMergeRequestedCpu78f() noexcept;
// Scalars of the SAME fresh default Object used by original BuildMerged,
// with its real authored surface category; not an original uploaded mesh.
OriginalObjectMaterializationCpu41 CaptureOriginalTownHlodFreshObjectCpu78h() noexcept;

template<class Surface,class Object,class Fields>
inline bool OriginalTownHlodObjectEligibleCpu78f(const Surface& s,const Object& object,const Fields& fields)
{
    return s.townBuilding && s.townStaticZeroFlags && s.physicalLighting &&
        s.baseAlpha==1.0f && s.surface.w==0.0f && !s.thinGlass && !s.shipBreachCutout &&
        !object.collisionOnly && !object.useWorldOverride && !fields.windResponsive && !fields.foliageSurface &&
        !object.firstPersonViewmodel && !object.renderAfterWeather && !fields.additiveBlended &&
        !fields.alphaBlended && !fields.softWaterParticle && !fields.waterSpray && !fields.explosionTransparent &&
        fields.stylizedEffectKind==0.0f && fields.sailOpen==1.0f;
}
struct NativeTownHlodMergeGeometryCpu78f
{
    std::vector<MeshVertex> vertices;
    std::vector<AuthoredBasis> basis;
    std::vector<std::uint32_t> indices;
};
struct NativeTownHlodMergeMaterialCpu78f
{
    std::array<WorldTextureRef,3> worldTextures;
    DirectX::XMFLOAT4 surface{},emission{};
    float baseAlpha=1;
    bool townBuilding=false,townStaticZeroFlags=false,physicalLighting=false;
    bool shipTimberWeathering=false,shipRopeWeathering=false,shipBreachCutout=false,thinGlass=false;
};
// Shares the existing process-wide 512 MiB accounting with optional original
// CPU Assets. Old Frames/workers keep their charges; scene replacement never
// resets a live budget or silently admits a sampled/truncated merge family.
struct NativeTownHlodMergeBudgetLeaseCpu78f
{
    std::shared_ptr<AuthoredAssetRetentionBudgetCpu77b> budget;
    std::uint64_t bytes=0;
    ~NativeTownHlodMergeBudgetLeaseCpu78f(){if(budget)budget->Release(bytes);}
};
inline std::shared_ptr<const NativeTownHlodMergeBudgetLeaseCpu78f> AcquireNativeTownHlodMergeBytesCpu78f(std::uint64_t bytes)
{
    auto budget=AuthoredAssetBudgetCpu77b();if(!budget || !budget->TryAcquire(bytes))return {};
    std::shared_ptr<NativeTownHlodMergeBudgetLeaseCpu78f> lease;
    try {lease=std::make_shared<NativeTownHlodMergeBudgetLeaseCpu78f>();}
    catch(const std::bad_alloc&){budget->Release(bytes);return {};}
    lease->budget=std::move(budget);lease->bytes=bytes;return lease;
}
struct NativeTownHlodMergeInputCpu78f
{
    NativeTownHlodMergeGeometryCpu78f geometry;
    NativeTownHlodMergeMaterialCpu78f material;
    std::shared_ptr<const NativeTownHlodMergeBudgetLeaseCpu78f> retention;
    std::size_t partOrdinal=static_cast<std::size_t>(-1),partCount=0;
};
inline std::shared_ptr<const NativeTownHlodMergeInputCpu78f> TakeNativeTownHlodMergeInputCpu78f(
    AuthoredStaticPartPacket& packet,std::size_t ordinal,std::size_t count,
    NativeTownHlodMergeMaterialCpu78f material)
{
    if(!CaptureOriginalTownHlodMergeRequestedCpu78f())return {};
    // These are the SAME complete medium/far packet vectors AFTER recorded
    // copy/geometry-source capture. Never read a retired borrowed index pointer.
    if(!count || ordinal>=count || packet.vertices.empty() || packet.basis.size()!=packet.vertices.size() ||
        packet.ownedIndices.empty() || packet.ownedIndices.size()%3)
        throw std::runtime_error("Native HLOD merge input lost its actual owned upload packet.");
    const auto bytes=sizeof(NativeTownHlodMergeInputCpu78f)+128+
        std::uint64_t(packet.vertices.capacity())*sizeof(MeshVertex)+
        std::uint64_t(packet.basis.capacity())*sizeof(AuthoredBasis)+
        std::uint64_t(packet.ownedIndices.capacity())*sizeof(std::uint32_t);
    auto retention=AcquireNativeTownHlodMergeBytesCpu78f(bytes);if(!retention)return {};
    std::shared_ptr<NativeTownHlodMergeInputCpu78f> input;
    try {input=std::make_shared<NativeTownHlodMergeInputCpu78f>();}
    catch(const std::bad_alloc&){return {};}
    input->retention=std::move(retention);input->material=std::move(material);
    input->partOrdinal=ordinal;input->partCount=count;
    input->geometry.vertices=std::move(packet.vertices);input->geometry.basis=std::move(packet.basis);
    input->geometry.indices=std::move(packet.ownedIndices);packet.sourceIndices=nullptr;packet.sourceIndexCount=0;
    return input; // Real CPU input only; no Execute/Signal/Fence/Draw claim.
}
} // namespace PirateRender
