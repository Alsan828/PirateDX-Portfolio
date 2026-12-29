#pragma once
#include "resources/world/pirate_goldenwake_gwalk_original_cpu.h"
#include "rendering/scene/pirate_render_original_object_scalars_cpu.h"
#include "rendering/mesh/pirate_render_mesh_factory_original_cpu.h"
#include <memory>

namespace PirateRender
{
template<class Object>
inline void ApplyGoldenwakeGwalkOriginalObjectCpu65(Object& object,
    const GoldenwakeGwalkOriginalObjectCpu& original)
{
    object.position={original.position[0],original.position[1],original.position[2]};
    object.rotation={original.rotation[0],original.rotation[1],original.rotation[2]};
    object.scale={original.scale[0],original.scale[1],original.scale[2]};
    object.collisionOnly=original.collisionOnly;
    object.firstPersonViewmodel=original.firstPersonViewmodel;
    object.directionalShadowDisabled=original.directionalShadowDisabled;
}
struct GoldenwakeGwalkOriginalProductCpu65
{
    std::shared_ptr<const OriginalObjectMaterializationCpu41> object;
    OriginalRenderMeshFactoryCpu selectedFactory;
    std::uint64_t geometryGeneration=0;
    std::size_t sourceOrdinal=0;
    bool originalCpuGeometryPresent=false;
};
// Same 16,384 bound as the actual GWALK loader. Charge payload, the source
// product slots (packed owner, temporary handoff, native original) and a
// conservative allocator/control-block reserve. This is NOT a Ready gate.
class GoldenwakeGwalkOriginalBudgetCpu65
{
public:
    static constexpr std::size_t kPerOriginalBytes=sizeof(OriginalObjectMaterializationCpu41)+
        3*sizeof(GoldenwakeGwalkOriginalProductCpu65)+64;
    static constexpr std::size_t kMaxOriginals=16384;
    void Charge()
    {
        if(count_==kMaxOriginals)throw std::runtime_error("GWALK complete original field family exceeded loader budget.");
        bytes_+=kPerOriginalBytes;++count_;
    }
    std::size_t Bytes() const noexcept { return bytes_; }
private:
    std::size_t bytes_=0,count_=0;
};
inline GoldenwakeGwalkOriginalProductCpu65 CaptureGoldenwakeGwalkOriginalProductCpu65(
    const GoldenwakeGwalkOriginalObjectCpu& original,
    const OriginalRenderMeshFactoryCpu& actualFreshFactory,
    bool originalCpuGeometryPresent,std::uint64_t geometryGeneration,
    GoldenwakeGwalkOriginalBudgetCpu65& budget)
{
    if(!geometryGeneration || !originalCpuGeometryPresent ||
        !actualFreshFactory.HasFreshPairAllocationRecipe() ||
        actualFreshFactory.kind!=OriginalRenderMeshFactoryKindCpu::IndependentPair ||
        actualFreshFactory.pairCopyRecipe ||
        actualFreshFactory.allocation->operation!=OriginalRenderMeshPairAllocationRecipeCpu::FreshPreparedR16Pair)
        throw std::runtime_error("GWALK full Object has no genuine original fresh owned R16 product.");
    budget.Charge(); // BEFORE allocation; never truncate a source family.
    OriginalObjectScalarsCpu42 scalar;
    ApplyGoldenwakeGwalkOriginalObjectCpu65(scalar,original);
    GoldenwakeGwalkOriginalProductCpu65 result;
    result.object=std::make_shared<const OriginalObjectMaterializationCpu41>(
        CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false));
    result.selectedFactory=actualFreshFactory;result.geometryGeneration=geometryGeneration;
    result.sourceOrdinal=original.source.sourceMeshOrdinal;
    result.originalCpuGeometryPresent=originalCpuGeometryPresent;
    return result;
}
} // namespace PirateRender
