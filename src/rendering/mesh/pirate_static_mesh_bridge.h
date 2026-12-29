#pragma once

#include "rendering/passes/pirate_render_opaque_pass_dx11.h"

// The water-query implementation is declared later in the legacy render TU.
bool StaticMeshBridgeReflectionConsumerActive();

namespace StaticMeshBridge
{
inline const bool enabled = TownEnvironmentFlag(L"PIRATEDX_STATIC_MESH_PACKETS", true);
struct Statistics { uint64_t draws = 0, fallback = 0, culled = 0; };
inline Statistics stats;
}

inline void DrawStaticMeshBridgeStatus(float top)
{
    const auto& resources = PirateRenderDX11::MeshTable()->Statistics();
    char line[192]{};
    std::snprintf(line, sizeof(line), "STATIC PACKETS %s  DRAW %llu  LEGACY %llu  CULL %llu | CREATE %llu IMPORT %llu LIVE %llu",
        StaticMeshBridge::enabled ? "ON" : "OFF",
        static_cast<unsigned long long>(StaticMeshBridge::stats.draws),
        static_cast<unsigned long long>(StaticMeshBridge::stats.fallback),
        static_cast<unsigned long long>(StaticMeshBridge::stats.culled),
        static_cast<unsigned long long>(resources.created),
        static_cast<unsigned long long>(resources.imported),
        static_cast<unsigned long long>(resources.live));
    DrawHudText(0.052f, top, line, 0.00108f, g_hudCrewMesh);
}

// Capture the inputs of the enclosing ShipLampPass/TownLightingPass/baked
// scope from their owners, not from D3D11 context getters. Only called for
// the main local-scene static lists, after these light scopes are entered.
inline OpaqueMeshBindingsDX11 CaptureLocalOpaqueMeshBindings()
{
    OpaqueMeshBindingsDX11 b;
    b.device = g_renderer.device.Get(); b.context = g_renderer.context.Get();
    b.meshes = PirateRenderDX11::MeshTable();
    b.targets = {g_renderer.lowResRtv.Get(), g_renderer.stylizedNormalMaskRtv.Get()};
    b.depth = g_renderer.depthView.Get();
    b.vs = g_renderer.meshVs.Get(); b.ps = g_renderer.meshPs.Get();
    b.layout = g_renderer.inputLayout.Get(); b.raster = g_renderer.rasterState.Get();
    b.depthState = g_renderer.depthState.Get(); b.constants = g_renderer.constants.Get();
    b.sceneMaps = {g_renderer.shadowDepthSrv.Get(), nullptr, g_renderer.weatherFieldSrv.Get()};
    b.sceneSamplers = {g_renderer.shadowSampler.Get(), g_renderer.linearSampler.Get(), g_renderer.weatherFieldSampler.Get()};
    b.shadowConstants = ShadowCSM::constants.Get();
    b.shadowComparison = g_renderer.shadowComparisonSampler.Get();
    b.lightConstants = {g_townLighting.constants.Get(), g_shipLampConstants.Get(),
        g_townWorldLighting.loaded ? g_townWorldLighting.constants.Get() : nullptr};
    b.townMaps = {g_townLighting.sky.Get(), g_townLighting.shadows.Get(), g_townLighting.roof.Get()};
    b.townSamplers = {g_townLighting.linearSampler.Get(), g_townLighting.pointSampler.Get()};
    if (g_townWorldLighting.loaded)
    {
        for (size_t i = 0; i < 8; ++i) b.worldMaps[i] = g_townWorldLighting.resources[i].Get();
        b.worldMaps[8] = g_townWorldLighting.shadowMaxima.Get();
    }
    b.bakedConstants = TownBakedLighting::constants.Get();
    for (size_t i = 0; i < 4; ++i) b.bakedMaps[i] = TownBakedLighting::resources[i].Get();
    b.bakedSampler = TownBakedLighting::sampler.Get();
    return b;
}

inline bool CanPacketLocalStaticMesh(const Object& object)
{
    return StaticMeshBridge::enabled && !g_authoredMaterial.reflectionPass &&
        !StaticMeshBridgeReflectionConsumerActive() &&
        !g_townAuthoredBinding.bound && !g_townAuthoredBinding.scoped &&
        g_renderWaterClip.x == 0.0f && !object.mesh.authoredSurface &&
        !object.mesh.goldenwakeStaticZeroSailFlags && object.mesh.vertexBuffer && object.mesh.indexBuffer &&
        !object.collisionOnly && !object.windResponsive && !object.foliageSurface &&
        !object.softWaterParticle && !object.waterSpray && !object.explosionTransparent &&
        !object.alphaBlended && !object.additiveBlended && !object.firstPersonViewmodel &&
        !object.renderAfterWeather && object.stylizedEffectKind == 0.0f &&
        object.sailFill == 0.0f && object.sailOpen == 1.0f;
}

inline void DrawVisibleLocalStaticMesh(OpaqueMeshRunDX11& run, const Object& object,
    const XMMATRIX& view, const XMMATRIX& projection, const RenderFrustum& frustum,
    const PirateRender::MeshFrameInputs& frame)
{
    if(!PirateGraphicsDX11::AllowObject(object))return;
    if(PirateGraphics::showcase.meshView||PirateGraphics::showcase.wireframe||!PirateGraphics::showcase.cullBackFaces) {
        DrawVisibleObject(object,view,projection,frustum);return;
    }

    if (!IsObjectVisibleInFrustum(object, frustum)) { ++StaticMeshBridge::stats.culled; return; }
    if (!CanPacketLocalStaticMesh(object))
    {
        run.Invalidate();
        ++StaticMeshBridge::stats.fallback;
        DrawObject(object, view, projection);
        return;
    }
    PirateRender::MeshDrawPacket packet{};
    // Preserve the original object constants, including local fog, ground
    // visibility auditing and dynamic frame lighting. Capture does not upload.
    PrepareMeshObjectDraw(object, view, projection, false, nullptr, &packet.constants, &frame);
    // The legacy pre-draw hook runs during preparation; resolve its final
    // geometry only afterwards, just as the original path did when binding.
    packet.mesh = PirateRenderDX11::RetainMesh(object.mesh);
    packet.indexCount = object.mesh.indexCount;
    // All other DrawPreparedMeshObject hooks require authored/GWALK geometry
    // or an authored bound state, excluded above. Keep the generic audit.
    RecordTownEarlyDepthDraw(0);
    run.Submit(packet);
    ++StaticMeshBridge::stats.draws;
}
