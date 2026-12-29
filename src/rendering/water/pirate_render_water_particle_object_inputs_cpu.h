#pragma once

// Exact water branch of PrepareMeshObjectDraw. No frame b0, shader selection,
// depth copy or GPU ownership is implied by these per-object values.
#include "rendering/mesh/pirate_render_mesh_inputs.h"
#include "rendering/scene/pirate_render_original_object_materialization_cpu.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace PirateRender
{
struct WaterParticleShaderFieldsCpu
{
    bool softWaterParticle=false;
    float age=0,kind=0,strength=1,layer=1,lodFade=1;
    float effectOpacity=1,effectAge=0,effectSeed=0,sailFill=0;
    float windStrokeStart=0,windStrokeEnd=1,distantAtmosphereDistance=0,distantAtmosphereClass=0;
};
inline MeshObjectInputs BuildOriginalWaterParticleObjectInputsCpu(const DirectX::XMMATRIX& world,
    const WaterParticleShaderFieldsCpu& fields,bool sprayHighlight,float sprayColorGain,float sprayAlphaGain,
    float materialSelector=0)
{
    const auto clamp=[](float value){return std::clamp(value,0.0f,1.0f);};
    MeshObjectInputs input{};input.world=world;input.materialSelector=materialSelector;
    input.volumeFogParams={fields.effectAge,fields.effectSeed,0.0f,1.0f-clamp(fields.effectOpacity)};
    input.sailFill=fields.sailFill;
    input.sailAnimParams={sprayHighlight ? 1.0f : 0.0f,sprayColorGain,sprayAlphaGain,fields.layer};
    input.grassInteractionParams={
        fields.softWaterParticle ? clamp(fields.age) : clamp(fields.windStrokeStart),
        fields.softWaterParticle ? fields.kind : clamp(fields.windStrokeEnd),
        fields.softWaterParticle ? fields.strength : std::max(fields.distantAtmosphereDistance,0.018f),
        fields.softWaterParticle ? clamp(fields.lodFade) : clamp(fields.distantAtmosphereClass)};
    return input;
}
struct WaterParticleObjectInputsCpu
{
    bool captured=false;
    MeshObjectInputs values{};
};
inline std::uint64_t WaterParticleObjectInputsSignatureCpu(const WaterParticleObjectInputsCpu& original)
{
    if(!original.captured)throw std::runtime_error("Original water object has no captured mesh parameters.");
    std::uint64_t hash=14695981039346656037ull;
    const auto scalar=[&](float value) {
        if(!std::isfinite(value))throw std::runtime_error("Original water mesh parameter is nonfinite.");
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    const auto add4=[&](const DirectX::XMFLOAT4& value){scalar(value.x);scalar(value.y);scalar(value.z);scalar(value.w);};
    DirectX::XMFLOAT4X4 world{};DirectX::XMStoreFloat4x4(&world,original.values.world);
    for(const auto& row:world.m)for(float value:row)scalar(value);
    add4(original.values.volumeFogParams);add4(original.values.sailAnimParams);
    add4(original.values.grassInteractionParams);scalar(original.values.sailFill);scalar(original.values.materialSelector);
    return hash ? hash : 1;
}
inline bool SameWaterParticleObjectInputsCpu(const WaterParticleObjectInputsCpu& a,
    const WaterParticleObjectInputsCpu& b)
{
    const auto same4=[](const DirectX::XMFLOAT4& x,const DirectX::XMFLOAT4& y) {
        return x.x==y.x && x.y==y.y && x.z==y.z && x.w==y.w;
    };
    DirectX::XMFLOAT4X4 aw{},bw{};DirectX::XMStoreFloat4x4(&aw,a.values.world);DirectX::XMStoreFloat4x4(&bw,b.values.world);
    for(std::size_t row=0;row<4;++row)for(std::size_t column=0;column<4;++column)
        if(aw.m[row][column]!=bw.m[row][column])return false;
    return a.captured==b.captured && same4(a.values.volumeFogParams,b.values.volumeFogParams) &&
        same4(a.values.sailAnimParams,b.values.sailAnimParams) && same4(a.values.grassInteractionParams,b.values.grassInteractionParams) &&
        a.values.sailFill==b.values.sailFill && a.values.materialSelector==b.values.materialSelector;
}
template<class Original>
inline void RequireOriginalWaterObjectCpu79q(const Original& original,bool soft,bool spray,
    bool useOverride,const DirectX::XMFLOAT4X4& overrideWorld)
{
    const auto& p=original.originalObject79q;const auto& f=p.fields;
    if(!p.captured || f.authoredSurface || p.thinGlass || p.collisionOnly || p.firstPersonViewmodel ||
        p.directionalShadowDisabled || p.renderAfterWeather || f.foliageSurface || f.windResponsive ||
        f.alphaBlended || f.additiveBlended || f.explosionTransparent || f.stylizedEffectKind>0.5f ||
        f.softWaterParticle!=soft || f.waterSpray!=spray || p.useWorldOverride!=useOverride ||
        std::memcmp(&p.position,&original.placement.position,sizeof(p.position)) ||
        std::memcmp(&p.rotation,&original.placement.rotation,sizeof(p.rotation)) ||
        std::memcmp(&p.scale,&original.placement.scale,sizeof(p.scale)) ||
        (useOverride && std::memcmp(&p.worldOverride,&overrideWorld,sizeof(p.worldOverride))) ||
        f.softParticleAge!=original.age || f.softParticleKind!=original.kindParameter ||
        f.softParticleStrength!=original.strength || p.softParticleLayer!=original.layer ||
        f.softParticleLodFade!=original.lodFade)
        throw std::runtime_error("Water source lost its actual complete Object pose/flags/particle fields.");
    VisitOriginalObjectMaterializationCpu41(p,[](const auto& value) {
        if constexpr(std::is_floating_point_v<std::decay_t<decltype(value)>>)
            if(!std::isfinite(value))throw std::runtime_error("Complete water Object field is nonfinite.");
    });
    WaterParticleShaderFieldsCpu fields;
    fields.softWaterParticle=f.softWaterParticle;fields.age=f.softParticleAge;fields.kind=f.softParticleKind;
    fields.strength=f.softParticleStrength;fields.layer=p.softParticleLayer;fields.lodFade=f.softParticleLodFade;
    fields.effectOpacity=f.effectOpacity;fields.effectAge=f.effectAge;fields.effectSeed=f.effectSeed;
    fields.sailFill=std::clamp(p.sailFill,0.f,1.f);fields.windStrokeStart=f.windStrokeStart;fields.windStrokeEnd=f.windStrokeEnd;
    fields.distantAtmosphereDistance=f.distantAtmosphereDistance;fields.distantAtmosphereClass=f.distantAtmosphereClass;
    const auto& values=original.meshObjectInputs.values;const auto& debug=values.sailAnimParams;
    if(debug.x!=0.f && debug.x!=1.f)throw std::runtime_error("Water Object lost its resolved original debug switch.");
    const WaterParticleObjectInputsCpu expected{true,BuildOriginalWaterParticleObjectInputsCpu(
        OriginalObjectWorldCpu41(p),fields,debug.x==1.f,debug.y,debug.z,values.materialSelector)};
    if(!SameWaterParticleObjectInputsCpu(original.meshObjectInputs,expected))
        throw std::runtime_error("Water b0 differs from its complete original Object and resolved debug values.");
}
} // namespace PirateRender
