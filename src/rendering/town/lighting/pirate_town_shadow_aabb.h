#pragma once
#include "pirate_town_shadow_aabb_cpu.h"

namespace TownShadowAabb {
inline bool enabled=false,validate=false,passEnabled=false;
inline TownShadowXYBounds::Projection projection;
inline XMFLOAT4X4 light{};
struct Counts {uint64_t checked=0,eligible=0,invalid=0,skipped=0,indices=0;};
inline std::array<Counts,3> counts{};
inline uint64_t checks=0,pixels=0,mismatches=0;
inline std::array<uint64_t,3> covered{};
inline void PreparePass(){
    passEnabled=false;if(!enabled)return;
    XMStoreFloat4x4(&light,g_renderLightViewProjection);
    passEnabled=TownShadowXYBoundsCpu::Prepare(projection,light,ShadowCSM::kSize);
}
inline bool Skip(const Object& object)
{
    if(!passEnabled)return false;
    auto& c=counts[ShadowCSM::activeLayer];++c.checked;
    const auto& source=object.mesh.authoredSurface;
    if(!source||source->stormRig||!OriginalRenderMeshPairMatchesFactory(object.mesh))return false;
    const TownShadowXYBoundsCpu::Material material{true,source->townBuilding,source->townStaticZeroFlags,source->physicalLighting,
        source->surface.w,source->baseAlpha,source->emission.w,source->thinGlass,source->shipBreachCutout,
        source->shipTimberWeathering,source->shipRopeWeathering};
    const TownShadowXYBoundsCpu::ObjectFlags flags{object.collisionOnly,object.useWorldOverride,
        object.windResponsive,object.foliageSurface,object.firstPersonViewmodel,object.renderAfterWeather,
        object.stylizedEffectKind,object.sailOpen,object.effectOpacity,object.alphaBlended,object.additiveBlended,
        object.softWaterParticle,object.waterSpray,object.explosionTransparent};
    if(!TownShadowXYBoundsCpu::Eligible(material,flags))return false;
    ++c.eligible;
    XMFLOAT4X4 world{};XMStoreFloat4x4(&world,ObjectWorld(object));
    const auto result=TownShadowAabbCpu::Classify(source->localBoundsMinimum,source->localBoundsMaximum,world,light,projection);
    if(result.kind==TownShadowXYBounds::Kind::Invalid)++c.invalid;
    if(result.kind!=TownShadowXYBounds::Kind::Outside)return false;
    ++c.skipped;c.indices+=object.mesh.indexCount;return true;
}
inline void Write(std::ostream& out){
    out<<",\"town_aabb_enabled\":"<<(enabled?"true":"false")
       <<",\"town_aabb_validation\":"<<(validate?"true":"false")
       <<",\"town_aabb_performance_evidence_eligible\":"<<(validate?"false":"true")
       <<",\"town_aabb_checks\":"<<checks<<",\"town_aabb_pixels\":"<<pixels
       <<",\"town_aabb_mismatches\":"<<mismatches<<",\"town_aabb_layers\":[";
    for(unsigned i=0;i<3;++i){const auto& c=counts[i];if(i)out<<',';
        out<<"{\"checked\":"<<c.checked<<",\"eligible\":"<<c.eligible<<",\"invalid\":"<<c.invalid
           <<",\"skipped\":"<<c.skipped<<",\"indices\":"<<c.indices<<",\"covered_pixels\":"<<covered[i]<<'}';}
    out<<']';
}
}
