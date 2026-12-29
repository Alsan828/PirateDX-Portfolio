#pragma once
#include "pirate_render_gameplay_hud_hierarchy_cpu.h"
#include "rendering/mesh/pirate_render_mesh_upload.h"
#include <array>
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace PirateRender
{
// Exact twelve original DrawHud calls; Absent includes Cabin/labs/flow/hidden/wheel.
enum class OriginalDebugFpsCallSite85uCpu : std::uint8_t
{ Absent,EarlyNarrative,EarlyQuest,EarlyShop,EarlyLoot,EarlySave,EarlyInventory,EarlyPause,
  LateNarrative,LateShop,LateLoot,LateSave,Tail };
enum class OriginalDebugFpsPalette85uCpu : std::uint8_t { Dark,Gold,Crew,Reload,Enemy };
inline DirectX::XMFLOAT4 OriginalDebugFpsColor85uCpu(OriginalDebugFpsPalette85uCpu p,bool text=false)
{
    switch(p) {
    case OriginalDebugFpsPalette85uCpu::Dark:return text?DirectX::XMFLOAT4{.17f,.095f,.035f,1}:DirectX::XMFLOAT4{.012f,.020f,.026f,1};
    case OriginalDebugFpsPalette85uCpu::Gold:return {.96f,.68f,.20f,1};
    case OriginalDebugFpsPalette85uCpu::Crew:return text?DirectX::XMFLOAT4{.26f,.76f,.94f,1}:DirectX::XMFLOAT4{.24f,.60f,.78f,1};
    case OriginalDebugFpsPalette85uCpu::Reload:return text?DirectX::XMFLOAT4{.88f,.86f,.76f,1}:DirectX::XMFLOAT4{.86f,.84f,.74f,1};
    case OriginalDebugFpsPalette85uCpu::Enemy:return text?DirectX::XMFLOAT4{.94f,.24f,.18f,1}:DirectX::XMFLOAT4{.90f,.20f,.12f,1};
    }
    throw std::runtime_error("FPS85u unknown original palette.");
}
struct OriginalDebugFpsDraw85uCpu
{
    enum class Kind : std::uint8_t { BitmapBatch,PaletteQuad,UnicodeText };
    Kind kind=Kind::BitmapBatch;
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    DirectX::XMFLOAT4X4 originalWorld{};
    std::wstring localized;
    std::uint64_t geometrySignature=0;
};
inline std::uint64_t OriginalDebugFpsDrawSignature85uCpu(const OriginalDebugFpsDraw85uCpu& d)
{
    if(d.vertices.empty()||d.indices.empty()||d.vertices.size()>65532u||d.indices.size()%3||
        static_cast<unsigned>(d.kind)>2||!std::all_of(d.indices.begin(),d.indices.end(),
            [&](auto i){return i<d.vertices.size();}))throw std::runtime_error("FPS85u original R16 geometry invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* p,std::size_t n){const auto* b=static_cast<const unsigned char*>(p);for(std::size_t i=0;i<n;++i){hash^=b[i];hash*=1099511628211ull;}};
    bytes(&d.kind,sizeof(d.kind));bytes(d.vertices.data(),d.vertices.size()*sizeof(MeshVertex));
    bytes(d.indices.data(),d.indices.size()*sizeof(std::uint16_t));bytes(&d.originalWorld,sizeof(d.originalWorld));
    bytes(d.localized.data(),d.localized.size()*sizeof(wchar_t));return hash?hash:1;
}
struct OriginalDebugFpsSource85uCpu
{
    OriginalHudHierarchyFrameCpu hierarchy;
    OriginalDebugFpsCallSite85uCpu callSite=OriginalDebugFpsCallSite85uCpu::Absent;
    std::uintptr_t gameOwner=0,actualFrameOwner=0,windowOwner=0;
    std::uint64_t serial=0,generation=0,metricsSignature=0,signature=0;
    std::uint32_t threadId=0,producerInvocations=0,flushInvocations=0;
    bool visible=false,batchActiveAtEnd=false;
    std::vector<OriginalDebugFpsDraw85uCpu> draws;
};
inline std::uint64_t OriginalDebugFpsSignature85uCpu(const OriginalDebugFpsSource85uCpu& s)
{
    if(!s.gameOwner||!s.actualFrameOwner||!s.windowOwner||!s.threadId||!s.serial||!s.generation||
        !s.metricsSignature||static_cast<unsigned>(s.callSite)>12||s.batchActiveAtEnd||
        s.producerInvocations!=(s.callSite==OriginalDebugFpsCallSite85uCpu::Absent?0u:1u)||
        ((!s.visible||s.callSite==OriginalDebugFpsCallSite85uCpu::Absent)&&(!s.draws.empty()||s.flushInvocations)))
        throw std::runtime_error("FPS85u original display source/phase invalid.");
    std::uint64_t hash=OriginalHudHierarchySignatureCpu(s.hierarchy);
    const auto add=[&](const auto& value){const auto* p=reinterpret_cast<const unsigned char*>(&value);for(std::size_t i=0;i<sizeof(value);++i){hash^=p[i];hash*=1099511628211ull;}};
    add(s.callSite);add(s.gameOwner);add(s.actualFrameOwner);add(s.windowOwner);add(s.serial);add(s.generation);
    add(s.threadId);add(s.metricsSignature);add(s.visible);add(s.producerInvocations);add(s.flushInvocations);add(s.batchActiveAtEnd);
    for(const auto& draw:s.draws){if(!draw.geometrySignature||draw.geometrySignature!=OriginalDebugFpsDrawSignature85uCpu(draw))
        throw std::runtime_error("FPS85u full original ordered draw changed.");add(draw.geometrySignature);}
    return hash?hash:1;
}
// Shared complete original nested adopted-status producer; read-only metric adapters.
template<class GameFunctions, class DrawSink>
inline void ProduceOriginalDebugFpsAdopted85uCpu(const GameFunctions& game, DrawSink& draw, float top)
{
    using OceanGpuPass = typename GameFunctions::GpuPassType;
    const auto& state = game.CurrentState();
    const auto reflectionBudget = game.ReflectionBudgetMetrics();
    const auto townHlod = game.TownHlodMetrics();
    const auto shipLadderGpu = game.ShipLadderGpuMetrics();
    constexpr auto goldPalette = OriginalDebugFpsPalette85uCpu::Gold;

    char line[256]{};
    std::snprintf(line,sizeof(line),"OPT 0916 RFL %s ASSETS %llu FAIL %llu FALLBACK %llu",
        reflectionBudget.active?"SILHOUETTE":(reflectionBudget.requested?"IDLE":"ORIGINAL"),
        static_cast<unsigned long long>(reflectionBudget.assetsLoaded),
        static_cast<unsigned long long>(reflectionBudget.assetsFailed),
        static_cast<unsigned long long>(reflectionBudget.fallbacks));
    draw.DrawHudText(0.028f,top,line,0.00068f,goldPalette);
    std::snprintf(line,sizeof(line),"LOD %llu/%llu MERGE %llu SHADOW CLIP %llu FAIL %llu",
        static_cast<unsigned long long>(townHlod.counts.selected),
        static_cast<unsigned long long>(townHlod.counts.groups),
        static_cast<unsigned long long>(townHlod.mergeActive),
        static_cast<unsigned long long>(townHlod.shadowClipCulled),
        static_cast<unsigned long long>(townHlod.failed+townHlod.farFailed+townHlod.mergeFailures));
    draw.DrawHudText(0.028f,top+.022f,line,0.00068f,goldPalette);
    const auto& shadow=state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Shadow)];
    const auto& ladder=state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::LadderDeform)];
    std::snprintf(line,sizeof(line),"SHADOW GPU %.3F LADDER %s CPU %.3F GPU %.3F VTX %llu",
        shadow.hasResult&&shadow.executed?shadow.ms:-1.f,shipLadderGpu.requested?"GPU":"CPU",
        shipLadderGpu.totalCpuMs,ladder.hasResult&&ladder.executed?ladder.ms:-1.f,
        static_cast<unsigned long long>(shipLadderGpu.verticesUpdated));
    draw.DrawHudText(0.028f,top+.044f,line,0.00068f,goldPalette);

}
// Shared complete original DrawDebugFpsOverlay body, not a synthetic counter.
template<class GameFunctions, class DrawSink>
inline void ProduceOriginalDebugFpsOverlay85uCpu(const GameFunctions& game, DrawSink& draw)
{
    using Island = typename GameFunctions::IslandType;
    using WorldIslandInstance = typename GameFunctions::WorldIslandType;
    using IslandSizeKind = typename GameFunctions::IslandSizeType;
    using DebugGpuPassTiming = typename GameFunctions::DebugGpuTimingType;
    using OceanGpuPass = typename GameFunctions::GpuPassType;
    const auto& state = game.CurrentState();
    const auto& rendererMetrics = game.CurrentRendererMetrics();
    const auto& worldIslands = game.WorldIslands();
    const auto& islandBaselines = game.IslandBaselines();
    const auto& goldenwakeWorld = game.GoldenwakeWorld();
    const auto& navalPerformance = game.NavalPerformance();
    const auto typography = game.Typography();
    const auto oceanQualityLow = game.OceanQualityLow();
    const auto oceanQualityMedium = game.OceanQualityMedium();
    const auto oceanQualityHigh = game.OceanQualityHigh();
    const auto renderWidth = game.RenderWidth();
    const auto renderHeight = game.RenderHeight();
    const auto townBakedLighting = game.TownBakedLightingMetrics();
    const auto shipWakeRender = game.ShipWakeRenderMetrics();
    const auto townStaticVertex = game.TownStaticVertexMetrics();
    const auto townGwalkStaticVertex = game.TownGwalkStaticVertexMetrics();
    const auto townCompactVertex = game.TownCompactVertexMetrics();
    constexpr auto darkPalette = OriginalDebugFpsPalette85uCpu::Dark;
    constexpr auto goldPalette = OriginalDebugFpsPalette85uCpu::Gold;
    constexpr auto crewPalette = OriginalDebugFpsPalette85uCpu::Crew;
    constexpr auto reloadPalette = OriginalDebugFpsPalette85uCpu::Reload;
    constexpr auto enemyPalette = OriginalDebugFpsPalette85uCpu::Enemy;

    if (!state.debugFpsVisible)
    {
        return;
    }

    // Bitmap strokes batch per line. Localized mesh draws flush/fall through;
    // themed typography retains its existing rendering path.
    draw.SetBatchActive(typography == game.DefaultTypography());
    char centerDistanceLine[48]{};
    if (rendererMetrics.debugCenterDepthHit)
    {
        std::snprintf(
            centerDistanceLine,
            sizeof(centerDistanceLine),
            "CENTER %.1f m",
            rendererMetrics.debugCenterDepthMeters);
    }
    else
    {
        std::snprintf(centerDistanceLine, sizeof(centerDistanceLine), "CENTER SKY");
    }
    draw.DrawHudQuad(darkPalette, 0.800f, 0.515f, 0.150f, 0.036f);
    draw.DrawHudText(0.817f, 0.523f, centerDistanceLine, 0.00185f, goldPalette);

    char line[160]{};
    const float fps = state.debugFps > 0.0f
        ? state.debugFps
        : (state.debugFrameTimeMs > 0.001f ? 1000.0f / state.debugFrameTimeMs : 0.0f);
    const float avgMs = state.debugAverageFrameTimeMs > 0.001f ? state.debugAverageFrameTimeMs : state.debugFrameTimeMs;
    const auto fpsColor = fps >= 55.0f ? crewPalette : (fps >= 30.0f ? goldPalette : enemyPalette);

    int islandIndex = state.activeWorldIslandIndex;
    if (islandIndex < 0)
    {
        islandIndex = state.autoLoadedWorldIslandIndex;
    }
    if (islandIndex < 0)
    {
        islandIndex = state.nearbyIslandIndex;
    }
    if (islandIndex < 0 && !state.islands.empty())
    {
        float nearestDistanceSq = FLT_MAX;
        for (int i = 0; i < static_cast<int>(state.islands.size()); ++i)
        {
            const Island& candidate = state.islands[static_cast<size_t>(i)];
            const float dx = candidate.position.x - state.shipPosition.x;
            const float dz = candidate.position.z - state.shipPosition.z;
            const float distanceSq = dx * dx + dz * dz;
            if (distanceSq < nearestDistanceSq)
            {
                nearestDistanceSq = distanceSq;
                islandIndex = i;
            }
        }
    }

    const bool showIsland = islandIndex >= 0 && islandIndex < static_cast<int>(state.islands.size());
    draw.DrawHudQuad(darkPalette, 0.014f, 0.270f, 0.720f, showIsland ? 0.580f : 0.490f);
    std::snprintf(line, sizeof(line), "FPS %03d", static_cast<int>(fps + 0.5f));
    draw.DrawHudText(0.028f, 0.284f, line, 0.00225f, fpsColor);
    std::snprintf(
        line,
        sizeof(line),
        "MS %.1f  AVG %.1f  MAX %.1f",
        state.debugFrameTimeMs,
        avgMs,
        state.debugFrameTimeMaxMs);
    draw.DrawHudText(0.028f, 0.316f, line, 0.00128f, reloadPalette);

    if (showIsland)
    {
        const Island& island = state.islands[static_cast<size_t>(islandIndex)];
        const int baselineIndex = game.IslandBaselineSampleIndex(island.gridX, island.gridZ);
        const WorldIslandInstance* instance = nullptr;
        for (const WorldIslandInstance& candidate : worldIslands)
        {
            if (candidate.islandIndex == islandIndex)
            {
                instance = &candidate;
                break;
            }
        }
        const char* sizeName = island.sizeKind == IslandSizeKind::Small
            ? "SMALL"
            : (island.sizeKind == IslandSizeKind::Large ? "LARGE" : "MEDIUM");
        std::snprintf(
            line,
            sizeof(line),
            "%s  IDX %d  GRID %d %d",
            baselineIndex >= 0 ? islandBaselines[static_cast<size_t>(baselineIndex)].label : "ISLAND",
            islandIndex,
            island.gridX,
            island.gridZ);
        draw.DrawHudText(0.028f, 0.344f, line, 0.00112f, baselineIndex >= 0 ? goldPalette : crewPalette);
        std::snprintf(
            line,
            sizeof(line),
            "%s  %s  %s  R %.1f  TIER %d  SEED %08X",
            game.IslandPrefabName(island.prefabKind),
            sizeName,
            game.IslandEcosystemName(island.ecosystem),
            island.radius,
            island.tier,
            island.seed);
        draw.DrawHudText(0.028f, 0.366f, line, 0.00088f, reloadPalette);
        std::snprintf(
            line,
            sizeof(line),
            "LOD %s %d/7  OBJ %d  PREVIEW %d  RES %d",
            instance && instance->streamed
                ? "NEAR"
                : (instance && instance->assetsBuilt
                    ? "CACHED"
                    : (instance && instance->assetBuildStage > 0 ? "LOAD" : "UNLOADED")),
            instance ? instance->assetBuildStage : 0,
            instance ? static_cast<int>(instance->objects.size()) : 0,
            instance ? static_cast<int>(instance->previewObjects.size()) : 0,
            island.resourceCount);
        draw.DrawHudText(0.028f, 0.388f, line, 0.00088f, instance && instance->streamed ? crewPalette : reloadPalette);
        std::snprintf(
            line,
            sizeof(line),
            "GEN MODULES %d  REJECTED %d  PATH %.1FM",
            instance ? instance->generatedModuleCount : 0,
            instance ? instance->rejectedModuleSlotCount : 0,
            game.BuildIslandTraversalLayout(island).pathHalfWidth * 2.0f);
        draw.DrawHudText(0.028f, 0.410f, line, 0.00088f, goldPalette);
    }

    constexpr std::array<const char*, 7> kStreamStageNames{{
        "TG", "TU", "SG", "SU", "MOD", "TREE", "OBJ"}};
    const int lastStreamStage = state.debugIslandStreamLastStage;
    const char* lastStreamStageName =
        lastStreamStage >= 0 && lastStreamStage < static_cast<int>(kStreamStageNames.size())
        ? kStreamStageNames[static_cast<size_t>(lastStreamStage)]
        : "IDLE";
    const float streamLineTop = showIsland ? 0.438f : 0.344f;
    std::snprintf(
        line,
        sizeof(line),
        "STREAM %s I%d %.2FMS  MAIN PEAK %.2FMS",
        lastStreamStageName,
        state.debugIslandStreamLastIsland,
        state.debugIslandStreamLastCpuMs,
        state.debugIslandStreamPeakCpuMs);
    draw.DrawHudText(0.028f, streamLineTop, line, 0.00092f,
        state.debugIslandStreamPeakCpuMs <= 4.0f ? crewPalette : enemyPalette);
    std::snprintf(
        line,
        sizeof(line),
        "TG %.1F TU %.1F SG %.1F SU %.1F MOD %.1F TREE %.1F OBJ %.1F",
        state.debugIslandStreamStagePeakCpuMs[0],
        state.debugIslandStreamStagePeakCpuMs[1],
        state.debugIslandStreamStagePeakCpuMs[2],
        state.debugIslandStreamStagePeakCpuMs[3],
        state.debugIslandStreamStagePeakCpuMs[4],
        state.debugIslandStreamStagePeakCpuMs[5],
        state.debugIslandStreamStagePeakCpuMs[6]);
    draw.DrawHudText(0.028f, streamLineTop + 0.022f, line, 0.00078f, reloadPalette);
    std::snprintf(
        line,
        sizeof(line),
        "CPU SIM UPD %.1F  BUO %.2F  FFT %.2F/%.2F/%.2F  CON %.2F  SPR %.2F  WAK %.2F",
        state.debugSysUpdateGameCpuMs,
        state.debugSysBuoyancyCpuMs,
        state.debugFftOceanCpuMs,
        state.debugFftOceanCpuAverageMs,
        state.debugFftOceanCpuPeakMs,
        state.debugSysWaterContactCpuMs,
        state.debugSysSprayCpuMs,
        state.debugSysWakeCpuMs);
    draw.DrawHudText(0.028f, streamLineTop + 0.042f, line, 0.00078f, reloadPalette);
    std::snprintf(
        line,
        sizeof(line),
        "CPU SUB REN %.1F SHD %.1F RFL %.1F WAK %.1F OPA %.1F SEA %.1F SHR %.1F PRT %.1F PST %.1F PRS %.1F",
        state.debugSysRenderCpuMs,
        state.debugPassShadowCpuMs,
        state.debugPassReflectCpuMs,
        state.debugPassWakeCpuMs,
        state.debugPassSceneCpuMs,
        state.debugPassOceanCpuMs,
        state.debugPassShorelineCpuMs,
        state.debugPassWaterParticlesCpuMs,
        state.debugPassPostCpuMs,
        state.debugPassPresentCpuMs);
    draw.DrawHudText(0.028f, streamLineTop + 0.062f, line, 0.00072f, enemyPalette);

    const DebugGpuPassTiming& reflectionGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Reflection)];
    const DebugGpuPassTiming& wakeGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Wake)];
    const DebugGpuPassTiming& opaqueGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Opaque)];
    const DebugGpuPassTiming& oceanGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Ocean)];
    const DebugGpuPassTiming& shorelineGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Shoreline)];
    const DebugGpuPassTiming& particlesGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::WaterParticles)];
    const DebugGpuPassTiming& windGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::WindVisual)];
    const DebugGpuPassTiming& atmosphereGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::AtmosphereRaymarch)];
    const DebugGpuPassTiming& temporalGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::CloudVolumeTemporal)];
    const DebugGpuPassTiming& compositeGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::AtmosphereComposite)];
    const auto gpuState = [&state](const DebugGpuPassTiming& timing)
    {
        return !timing.hasResult
            ? (state.debugOceanGpuQueriesPending > 0 ? "WAIT" : "N/A")
            : (timing.executed ? "RUN" : "SKIP");
    };
    std::snprintf(
        line,
        sizeof(line),
        "GPU LAST RFL %.2F WAK %.2F OPA %.2F SEA %.2F SHR %.2F PRT %.2F  Q%u",
        reflectionGpu.ms,
        wakeGpu.ms,
        opaqueGpu.ms,
        oceanGpu.ms,
        shorelineGpu.ms,
        particlesGpu.ms,
        state.debugOceanGpuQueriesPending);
    draw.DrawHudText(0.028f, streamLineTop + 0.082f, line, 0.00072f, crewPalette);
    std::snprintf(
        line,
        sizeof(line),
        "GPU AVG/PK R %.2F/%.2F W %.2F/%.2F O %.2F/%.2F S %.2F/%.2F H %.2F/%.2F P %.2F/%.2F",
        reflectionGpu.averageMs, reflectionGpu.peakMs,
        wakeGpu.averageMs, wakeGpu.peakMs,
        opaqueGpu.averageMs, opaqueGpu.peakMs,
        oceanGpu.averageMs, oceanGpu.peakMs,
        shorelineGpu.averageMs, shorelineGpu.peakMs,
        particlesGpu.averageMs, particlesGpu.peakMs);
    draw.DrawHudText(0.028f, streamLineTop + 0.102f, line, 0.00068f, reloadPalette);
    std::snprintf(
        line,
        sizeof(line),
        "GPU STATE RFL %s WAK %s OPA %s SEA %s SHR %s PRT %s GQ %s WQ %s RBASE%dX%d S%s D%d T%d W%d",
        gpuState(reflectionGpu),
        gpuState(wakeGpu),
        gpuState(opaqueGpu),
        gpuState(oceanGpu),
        gpuState(shorelineGpu),
        gpuState(particlesGpu),
        state.debugOceanQuality == oceanQualityLow
            ? "LOW"
            : (state.debugOceanQuality == oceanQualityMedium ? "MED" : "HIGH"),
        game.TownWaterQualityName(game.TownWaterActiveQuality()),
        state.debugOceanQuality == oceanQualityLow
            ? renderWidth / 2
            : (state.debugOceanQuality == oceanQualityMedium ? renderWidth * 3 / 4 : renderWidth),
        state.debugOceanQuality == oceanQualityLow
            ? renderHeight / 2
            : (state.debugOceanQuality == oceanQualityMedium ? renderHeight * 3 / 4 : renderHeight),
        game.TownWaterActiveQuality() == oceanQualityLow
            ? "10L"
            : (game.TownWaterActiveQuality() == oceanQualityMedium ? "14L" : "18"),
        game.TownWaterActiveQuality() == oceanQualityHigh ? 6 : 4,
        game.TownWaterActiveQuality() == oceanQualityHigh ? 4 :
            (game.TownWaterActiveQuality() == oceanQualityMedium ? 3 : 2),
        game.TownWaterActiveQuality() == oceanQualityHigh ? 10 :
            (game.TownWaterActiveQuality() == oceanQualityMedium ? 8 : 5));
    draw.DrawHudText(0.028f, streamLineTop + 0.122f, line, 0.00068f, reloadPalette);
    std::snprintf(
        line,
        sizeof(line),
        "GPU ATM MIX %.2F/%.2F CLOUD TMP %.2F/%.2F CMP %.2F/%.2F %s/%s/%s",
        atmosphereGpu.averageMs, atmosphereGpu.peakMs,
        temporalGpu.averageMs, temporalGpu.peakMs,
        compositeGpu.averageMs, compositeGpu.peakMs,
        gpuState(atmosphereGpu), gpuState(temporalGpu), gpuState(compositeGpu));
    draw.DrawHudText(0.028f, streamLineTop + 0.142f, line, 0.00068f, crewPalette);
    std::snprintf(
        line,
        sizeof(line),
        "WIND CPU %.3F/%.3F/%.3F  GPU %.3F/%.3F/%.3F %s",
        state.debugWindVisualCpuMs,
        state.debugWindVisualCpuAverageMs,
        state.debugWindVisualCpuPeakMs,
        windGpu.ms,
        windGpu.averageMs,
        windGpu.peakMs,
        gpuState(windGpu));
    draw.DrawHudText(0.028f, streamLineTop + 0.162f, line, 0.00068f, goldPalette);
    std::snprintf(
        line,
        sizeof(line),
        "WIND A%u V%u DRAW%u SW%u CB%u VTX%u TRI%u SPN%.1F LIFE%.2F SCR%.3F OV%.3F",
        state.debugWindVisualActiveCount,
        state.debugWindVisualVisibleCount,
        state.debugWindVisualDrawCalls,
        state.debugWindVisualMeshSwitches,
        state.debugWindVisualConstantUpdates,
        state.debugWindVisualVertices,
        state.debugWindVisualTriangles,
        state.debugWindVisualSpawnRate,
        state.debugWindVisualAverageLifetime,
        state.debugWindVisualAverageScreenSize,
        state.debugWindVisualOverdrawEstimate);
    draw.DrawHudText(0.028f, streamLineTop + 0.182f, line, 0.00060f, crewPalette);
    const auto childMs = [](const DebugGpuPassTiming& timing)
    {
        return timing.hasResult && timing.executed ? timing.ms : 0.0f;
    };
    const auto& copyGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::OceanCopy)];
    const auto& farGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::OceanFar)];
    const auto& nearGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::OceanNear)];
    std::snprintf(line, sizeof(line),
        "SEA LAST CP %.2F FAR %.2F NEAR %.2F  %s/%s/%s",
        childMs(copyGpu), childMs(farGpu), childMs(nearGpu),
        gpuState(copyGpu), gpuState(farGpu), gpuState(nearGpu));
    draw.DrawHudText(0.028f, streamLineTop + 0.202f, line, 0.00068f, goldPalette);
    std::snprintf(line, sizeof(line),
        "SEA AVG/PK CP %.2F/%.2F FAR %.2F/%.2F NEAR %.2F/%.2F  GUARD %s BAKE %s C%u M%u",
        copyGpu.averageMs, copyGpu.peakMs, farGpu.averageMs, farGpu.peakMs,
        nearGpu.averageMs, nearGpu.peakMs, game.WaterOccludedPixelHudStatus(), townBakedLighting.Hud(),
        townBakedLighting.chartCount,static_cast<unsigned>(townBakedLighting.textureBytes/(1024*1024)));
    draw.DrawHudText(0.028f, streamLineTop + 0.222f, line, 0.00068f, goldPalette);
    const auto& wakeWork = shipWakeRender.resources;
    std::snprintf(line, sizeof(line),
        "WAKE P%llu U%llu T%llu D%u INST%llu REP%.1F UP%u KB%llu",
        static_cast<unsigned long long>(wakeWork.activeParticles),
        static_cast<unsigned long long>(wakeWork.upload.size()),
        static_cast<unsigned long long>(wakeWork.tiles.size()),
        wakeWork.drawCalls,
        static_cast<unsigned long long>(wakeWork.submittedInstances),
        !wakeWork.upload.empty()
            ? static_cast<double>(wakeWork.submittedInstances) / wakeWork.upload.size() : 0.0,
        wakeWork.bufferUploads,
        static_cast<unsigned long long>(wakeWork.uploadedBytes / 1024));
    draw.DrawHudText(0.028f, streamLineTop + 0.242f, line, 0.00068f, crewPalette);
    std::snprintf(line, sizeof(line), "WAKE CPU IDX %.2F MS LEAF %llu BASE %llu",
        wakeWork.indexCpuMs,
        static_cast<unsigned long long>(wakeWork.indexLeafChecks),
        static_cast<unsigned long long>(wakeWork.bufferUploads > 0
            ? static_cast<uint64_t>(wakeWork.upload.size()) * (wakeWork.tiles.size() + 1) : 0));
    draw.DrawHudText(0.028f, streamLineTop + 0.262f, line, 0.00068f, goldPalette);
    const bool seaTownOptimization = game.TownSeaViewGoldenwakeOptimizationScope();
    std::snprintf(line, sizeof(line), "SEA TOWN %s RFL EARLY %s AUTH VS %s D%llu GWALK VS %s D%llu IDX %s",
        seaTownOptimization ? "ON" : "INACTIVE",
        seaTownOptimization && game.TownReflectionEarlyDepthActive() ? "ON" : "OFF",
        seaTownOptimization && townStaticVertex.enabled ? "ON" : "OFF",
        static_cast<unsigned long long>(townStaticVertex.draws[0] + townStaticVertex.draws[1]),
        seaTownOptimization && townGwalkStaticVertex.enabled ? "ON" : "OFF",
        static_cast<unsigned long long>(townGwalkStaticVertex.counts[0].draws + townGwalkStaticVertex.counts[1].draws),
        seaTownOptimization && game.GoldenwakeIndexReuseRequested() && goldenwakeWorld.indexReusePrepared ? "ON" : "OFF");
    draw.DrawHudText(0.028f, streamLineTop + 0.282f, line, 0.00068f, crewPalette);
    std::snprintf(line, sizeof(line), "TOWN VTX %s D%llu/%llu FALL%llu CULL %llu/%llu EXTRA %.0FMB %s",
        townCompactVertex.enabled ? "20+28 ON" : "72B",
        static_cast<unsigned long long>(townCompactVertex.counts[0].draws),
        static_cast<unsigned long long>(townCompactVertex.counts[1].draws),
        static_cast<unsigned long long>(townCompactVertex.counts[0].fallback + townCompactVertex.counts[1].fallback),
        static_cast<unsigned long long>(townGwalkStaticVertex.counts[0].tightCullRejected +
            townGwalkStaticVertex.counts[1].tightCullRejected),
        static_cast<unsigned long long>(townGwalkStaticVertex.counts[0].tightCullTested +
            townGwalkStaticVertex.counts[1].tightCullTested),
        static_cast<double>(townCompactVertex.loads.extraPayloadBytes) / 1048576.0,
        townCompactVertex.reason);
    draw.DrawHudText(0.028f, streamLineTop + 0.302f, line, 0.00068f, crewPalette);
    ProduceOriginalDebugFpsAdopted85uCpu(game, draw, streamLineTop + 0.324f);
    if (game.IsShipBattleActive())
    {
        const auto& naval = navalPerformance;
        const auto& transparentGpu = state.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::TransparentEffects)];
        draw.DrawHudQuad(darkPalette,0.744f,0.192f,0.242f,0.306f);
        float navalTop = 0.203f;
        const auto navalLine = [&](const char* text)
        {
            draw.DrawHudText(0.751f,navalTop,text,0.00065f,crewPalette);
            navalTop += 0.024f;
        };
        navalLine("NAVAL CPU MS / GPU MS");
        std::snprintf(line,sizeof(line),"RAIL %.2F Q%u TRI%u RE%u",naval.railMs,naval.railQueries,naval.railCandidates,naval.railRebuilds);
        navalLine(line);
        std::snprintf(line,sizeof(line),"CREW %.2F PATH %.2F",naval.crewMs,naval.pathMs);
        navalLine(line);
        std::snprintf(line,sizeof(line),"PATH Q%u HIT%u BUILD%u",naval.pathQueries,naval.pathTreeHits,naval.pathTreeBuilds);
        navalLine(line);
        std::snprintf(line,sizeof(line),"ACTOR %.2F LADDER %.2F",naval.actorsMs,naval.ladderMs);
        navalLine(line);
        std::snprintf(line,sizeof(line),"TRANS CPU %.2F REFL %.2F",naval.transparentMainMs,naval.transparentReflectionMs);
        navalLine(line);
        std::snprintf(line,sizeof(line),"TRANS GPU %.2F/%.2F %s",transparentGpu.averageMs,transparentGpu.peakMs,gpuState(transparentGpu));
        navalLine(line);
        std::snprintf(line,sizeof(line),"FX DRAW%u RUN%u SKIP%u",naval.smokeDraws,naval.smokeRuns,naval.reflectionParticlesSkipped);
        navalLine(line);
        std::snprintf(line,sizeof(line),"OPA DRAW%u RUN%u",naval.opaqueDraws,naval.opaqueRuns);
        navalLine(line);
        std::snprintf(line,sizeof(line),"COMBAT %.2F GUARD %.2F",naval.combatMs,naval.guardMs);
        navalLine(line);
        std::snprintf(line,sizeof(line),"OBS Q%u BOX%u",naval.obstacleQueries,naval.obstacleCandidates);
        navalLine(line);
        std::snprintf(line,sizeof(line),"POSE HIT%u MISS%u",naval.poseHits,naval.poseMisses);
        navalLine(line);
    }
    draw.Flush();
    draw.SetBatchActive(false);

}
}
