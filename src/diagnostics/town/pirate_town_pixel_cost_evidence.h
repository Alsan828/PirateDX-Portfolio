#pragma once

// Included after depth replay; called only after a hardware sample has ended.
namespace TownPixelCostProbe
{
inline void DrawLightingEvidence(std::ostream& out,Sample& sample)
{
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11Buffer> baked,world;
    c->PSGetConstantBuffers(10,1,&baked);c->PSGetConstantBuffers(7,1,&world);
    if(baked.Get()!=TownBakedLighting::constants.Get()||world.Get()!=g_townWorldLighting.constants.Get())Unknown(sample,"baked_or_world_lighting_binding_mismatch");
    out<<"bake:"<<TownBakedLighting::mode<<':'<<TownBakedLighting::active<<':'<<TownBakedLighting::sourceSha<<':'
       <<TownBakedLighting::indexSha<<';';
    // CPU data is the exact most recent b10 upload; diagnostic never changes it.
    out.write(reinterpret_cast<const char*>(&TownBakedLighting::data),sizeof(TownBakedLighting::data));
    ID3D11ShaderResourceView* maps[8]{};c->PSGetShaderResources(24,8,maps);
    for(size_t i=0;i<8;++i){if(maps[i]!=g_townWorldLighting.resources[i].Get())Unknown(sample,"baked_or_world_lighting_binding_mismatch");if(maps[i])maps[i]->Release();}
    c->PSGetShaderResources(47,4,maps);
    for(size_t i=0;i<4;++i){if(maps[i]!=TownBakedLighting::resources[i].Get())Unknown(sample,"baked_or_world_lighting_binding_mismatch");if(maps[i])maps[i]->Release();}
    ComPtr<ID3D11SamplerState> sampler;c->PSGetSamplers(12,1,&sampler);
    if(sampler.Get()!=TownBakedLighting::sampler.Get())Unknown(sample,"baked_or_world_lighting_binding_mismatch");
    out<<"world:"<<g_townWorldLighting.gridAudit.sourceSha256<<':'<<g_townWorldLighting.worldSeed<<':'
       <<g_townWorldLighting.islandIndex<<':'<<g_townWorldLighting.active<<':'<<TownShadowQuality()<<';';
}
inline std::string RuntimeEvidence(unsigned pass)
{
    std::ostringstream out;
    const auto& r=TownDepthPrepass::record;
    out<<"{\"mask\":"<<mask<<",\"active\":"<<ready<<",\"failed\":"<<failed
       <<",\"global_material_diagnostic\":"<<g_townMaterialDiagnostic
       <<",\"main_early_depth\":"<<g_townEarlyDepthEnabled<<",\"reflection_early_depth\":"<<TownReflectionEarlyDepthActive()
       <<",\"aboard_packets_requested\":"<<TownDepthPrepass::aboardRequested
       <<",\"main_packets\":"<<r.aboardMainPackets<<",\"reflection_packets\":"<<r.aboardReflectionPackets
       <<",\"depth_draws\":"<<r.depthDraws<<",\"reflection_depth_draws\":"<<r.reflectionDepthDraws
       <<",\"color_draws\":"<<r.colorDraws<<",\"reflection_color_draws\":"<<r.reflectionColorDraws
       <<",\"aboard_color_only\":"<<TownDepthPrepass::aboardColorOnlyRequested
       <<",\"compact_packets\":"<<r.compactPackets<<",\"lod_submitted\":"<<TownModelLod::submitted[pass]
       <<",\"lod_indices\":"<<TownModelLod::submittedIndices[pass]<<",\"bake_mode\":"<<TownBakedLighting::mode
       <<",\"bake_loaded\":"<<TownBakedLighting::loaded<<",\"bake_active_at_region_end\":"<<TownBakedLighting::active
       <<",\"bake_source_sha256\":";Quote(out,TownBakedLighting::sourceSha);
    out<<",\"bake_index_sha256\":";Quote(out,TownBakedLighting::indexSha);
    out<<",\"bake_status\":";Quote(out,TownBakedLighting::status);
    out<<",\"packet_fallbacks\":[";for(size_t i=0;i<r.fallback.size();++i){if(i)out<<',';out<<r.fallback[i];}
    out<<"],\"diagnostic_process\":true,\"fps_acceptance_allowed\":false}";
    return out.str();
}
}
