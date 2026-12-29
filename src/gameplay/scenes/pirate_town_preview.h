#pragma once
#include "resources/town/pirate_town_asset_reader.h"
#include "rendering/effects/pirate_render_fire_volume_cpu.h"

void LogMessage(const wchar_t* message);
inline std::filesystem::path GoldenwakeWorldDataPath(const char* filename);

inline bool TownWorldSourceOverrideEnabled()
{
    wchar_t option[2]{};
    if (GetEnvironmentVariableW(L"PIRATEDX_TOWN_WORLD_LIGHT_LAB",option,2)==1 && option[0]==L'1') return true;
    return GetEnvironmentVariableW(L"PIRATEDX_TOWN_TEST_CANDIDATE",option,2)==1 && option[0]==L'1';
}

struct TownAssetBindingSourceIdentityCpu
{
    std::filesystem::path bindingPath;
    uint64_t bindingSignature=0;
};
inline TownAssetBindingSourceIdentityCpu g_townAssetBindingSourceIdentityCpu;

inline std::filesystem::path TownAssetResourcePath(const wchar_t* extension)
{
    static const std::filesystem::path model=[]()
    {
        const auto binding=GoldenwakeWorldDataPath("central_tavern.gref");
        if (!std::filesystem::exists(binding))
            return std::filesystem::u8path(ResolveCubeRigAssetPath("assets/models/town_kit/p1/goldenwake_tavern.ptown"));
        pirate::town::Reader reader(binding);
        reader.header("GWTAV001");
        const auto name=reader.string();
        const auto relative=std::filesystem::u8path(name);
        if (relative.is_absolute() || relative.extension()!=L".ptown")
            throw std::runtime_error("Invalid central tavern model binding");
        for (const auto& part:relative)
            if (part==L"..") throw std::runtime_error("Central tavern model escapes the asset root");
        const auto signature=reader.scalar<uint64_t>();reader.finish();
        const auto path=std::filesystem::u8path(ResolveCubeRigAssetPath(name.c_str()));
        if (TownLightingFileSignature(path)!=signature)
            throw std::runtime_error("Central tavern model does not match its world binding");
        // Retain the actual GREF reader bytes with the same cached model
        // selection. Re-reading the current file cannot identify an old cache.
        g_townAssetBindingSourceIdentityCpu.bindingPath=std::filesystem::absolute(binding).lexically_normal();
        g_townAssetBindingSourceIdentityCpu.bindingSignature=pirate::town::SourceBytesFnv64(reader.sourceBytes());
        return path;
    }();
    auto path=model;path.replace_extension(extension);return path;
}

inline constexpr uint32_t kMaxTownFireEmitters = 32;

// Actual PTFIRE reader bytes and local anchors, frozen for native preparation.
// This package alone is not an active fixture roster or a GPU fire receipt.
struct TownFireEmitterSourceCpu
{
    std::filesystem::path sourcePath;
    uint64_t modelSourceSignature=0;
    uint64_t sourceBytesSignature=0;
    std::vector<FireVolume> volumes;
};

inline TownFireEmitterSourceCpu ReadTownFireEmitterSourceCpu(
    const std::filesystem::path& path,uint64_t expectedModelSignature)
{
    pirate::town::Reader reader(path);
    reader.header("PTFIRE01");
    const uint32_t count = reader.count(kMaxTownFireEmitters);
    if (!count || reader.scalar<uint64_t>() != expectedModelSignature)
        throw std::runtime_error("Town fire anchors do not match the loaded model; re-export the bundle");
    TownFireEmitterSourceCpu result;
    result.volumes.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        reader.string(); // Stable source object ID; seed is exported from it.
        float values[7]{};
        for (float& value : values) { value = reader.scalar<float>(); pirate::town::RequireFinite(value); }
        if (values[3] <= 0 || values[4] <= 0 || values[5] <= 0)
            throw std::runtime_error("Invalid town fire dimensions/intensity");
        FireVolume fire;
        fire.position = {values[0], values[1], values[2]};
        fire.radius = values[3]; fire.height = values[4];
        fire.intensity = values[5]; fire.seed = values[6];
        fire.townFixture = true;
        result.volumes.push_back(fire);
    }
    reader.finish();
    result.sourcePath=path;
    result.modelSourceSignature=expectedModelSignature;
    result.sourceBytesSignature=pirate::town::SourceBytesFnv64(reader.sourceBytes());
    return result;
}

inline std::vector<FireVolume> LoadTownFireEmitters(const std::filesystem::path& path)
{
    return ReadTownFireEmitterSourceCpu(path,g_townLighting.sourceSignature).volumes;
}

// P1 material inspection instance. Placement is temporary and never serialized.
struct TownPreviewRuntime
{
    std::vector<RenderMesh> meshes;
    std::shared_ptr<const PirateRender::TownNoticeModelCpu> originalCpuModel;
    uint64_t meshOpeningBatchSignature = 0;
    uint64_t meshPerformanceSourceSignature = 0;
    std::vector<FireVolume> fireSources; // Asset-local coordinates, never live hazards.
    std::shared_ptr<const TownFireEmitterSourceCpu> nativeFireSource;
    bool enabled = false;
    bool worldInstance = false;
    uint32_t worldSeed = 0;
    int islandIndex = -1;
    XMFLOAT3 position{};
    float yaw = 0.0f;
};
inline TownPreviewRuntime g_townPreview;

inline std::shared_ptr<PirateRender::TownNoticeModelCpu>
MakeTownPreviewOriginalCpuDescriptor(uint64_t verifiedSourceSignature, uint64_t actualSourceSignature=0)
{
    if(!actualSourceSignature)actualSourceSignature=g_townLighting.sourceSignature;
    if(!actualSourceSignature ||
        (verifiedSourceSignature && actualSourceSignature!=verifiedSourceSignature))
        throw std::runtime_error("Town preview CPU model has no matching lighting/model identity.");
    auto source=std::make_shared<PirateRender::TownNoticeModelCpu>();
    source->modelPath=std::filesystem::absolute(TownAssetResourcePath(L".ptown")).lexically_normal();
    source->sourceSignature=actualSourceSignature;
    source->verifiedHomeportSignature=verifiedSourceSignature;
    source->openingSignature=TownStaticOpeningBatchSignature(verifiedSourceSignature);
    source->performanceSignature=TownShadowPositionReuse::Requested()?verifiedSourceSignature:0;
    source->batchEnabled=g_townBatchEnabled;
    source->batchProfile=pirate::town::GetTownBatchParameters().profile;
    source->indexReuseEnabled=TownAuthoredIndexReuseEnabledCpu();
    return source;
}

// Native retains the SAME post-batch part sequence, selected index aliases,
// packing, material emission, basis and raw sphere as LoadTownAssetResources.
// This is CPU construction, not a substitute DX11 device or GPU-ready claim.
inline std::shared_ptr<const PirateRender::TownNoticeModelCpu>
ReadTownPreviewOriginalCpuModel(uint64_t verifiedSourceSignature)
{
    auto descriptor=MakeTownPreviewOriginalCpuDescriptor(verifiedSourceSignature,verifiedSourceSignature);
    if(g_renderer.device || g_renderer.context)
        throw std::runtime_error("Town preview CPU source must be retained by its actual DX11 loader.");
    if(TownLightingFileSignature(descriptor->modelPath)!=descriptor->sourceSignature)
        throw std::runtime_error("Town preview CPU model bytes differ from the current anchor/lighting source.");
    auto asset=pirate::town::LoadAsset(descriptor->modelPath);
    if(descriptor->batchEnabled)pirate::town::BatchStaticTownMeshes(asset,descriptor->openingSignature);
    const PirateRender::AuthoredStaticModelPacketView packets(asset);
    descriptor->parts.reserve(packets.PartCount());
    for(std::size_t i=0;i<packets.PartCount();++i) {
        const auto& mesh=asset.meshes[i];auto packet=packets.Part(i);
        TownVertexIndexReuse::IndexedPlan<uint32_t> aliases;
        if(descriptor->indexReuseEnabled && verifiedSourceSignature)
            aliases=TownVertexIndexReuse::Prepare(mesh.vertices,mesh.indices);
        const auto& indices=aliases.indices.empty()?mesh.indices:aliases.indices;
        std::vector<uint16_t> packed;
        const bool use16=pirate::town::TryPackTownIndices16(indices,packed);
        const std::array<float,4> emission=packet.sourceMaterialName=="town_ember_glow"?
            std::array<float,4>{.91f,.168f,.035f,1}:std::array<float,4>{};
        descriptor->parts.push_back(PirateRender::BuildTownNoticeModelPartCpu(std::move(packet),indices,emission,use16,packed));
    }
    descriptor->contentHash=PirateRender::TownNoticeModelSignatureCpu(*descriptor);
    return descriptor;
}
inline std::shared_ptr<const PirateRender::TownNoticeModelCpu>
EnsureTownPreviewOriginalCpuModel(uint64_t verifiedSourceSignature)
{
    auto descriptor=MakeTownPreviewOriginalCpuDescriptor(verifiedSourceSignature);
    const auto& current=g_townPreview.originalCpuModel;
    if(current && current->modelPath==descriptor->modelPath && current->sourceSignature==descriptor->sourceSignature &&
        current->verifiedHomeportSignature==descriptor->verifiedHomeportSignature &&
        current->openingSignature==descriptor->openingSignature && current->performanceSignature==descriptor->performanceSignature &&
        current->batchEnabled==descriptor->batchEnabled && current->batchProfile==descriptor->batchProfile &&
        current->indexReuseEnabled==descriptor->indexReuseEnabled)return current;
    g_townPreview.originalCpuModel=ReadTownPreviewOriginalCpuModel(verifiedSourceSignature);
    return g_townPreview.originalCpuModel;
}

// Explicit opt-in visual lab. It uses the actual scene/material/fire passes,
// but freezes gameplay and cannot write a normal save.
struct TownVisualLabRuntime
{
    bool enabled = false;
    int view = 0;
    bool night = true;
};
inline TownVisualLabRuntime g_townVisualLab;

inline XMFLOAT3 TownLabEye()
{
    const XMFLOAT3 eyes[] = {{0, 1.65f, -6.5f}, {2.5f, 4.8f, -2.8f},
        {-5.4f, 1.65f, 1.0f}, {7.85f, 1.65f, -3.1f}, {0, 2.0f, -15.0f}};
    const XMFLOAT3 p = eyes[g_townVisualLab.view];
    return {p.x*kTownPreviewScale, p.y*kTownPreviewScale+1.0f, p.z*kTownPreviewScale};
}

inline XMFLOAT3 TownLabTarget()
{
    const XMFLOAT3 targets[] = {{0, 2.8f, 2.5f}, {0, 5.7f, .6f},
        {-8.2f, 1.05f, 2.2f}, {9.35f, 1.65f, -3.1f}, {0, 3.2f, 0}};
    const XMFLOAT3 p = targets[g_townVisualLab.view];
    return {p.x*kTownPreviewScale, p.y*kTownPreviewScale+1.0f, p.z*kTownPreviewScale};
}

inline void LoadTownAssetResources(pirate::town::TextureLibrary* sharedTextures = nullptr, uint64_t verifiedSourceSignature = 0)
{
    if (!PirateTownContent::Enabled())
        throw std::runtime_error("Town models are available only in the town test.");
    // The lighting loader verifies the actual PTOWN bytes. Check the world
    // binding before handing a signature to the exact static-part allowlist.
    if (!g_townLighting.sourceSignature)
        LoadTownLighting(TownAssetResourcePath(L".ptlight"));
    if (verifiedSourceSignature && g_townLighting.sourceSignature != verifiedSourceSignature)
        throw std::runtime_error("Goldenwake collision/tavern revision mismatch");
    const uint64_t openingSignature = TownStaticOpeningBatchSignature(verifiedSourceSignature);
    const uint64_t performanceSignature = TownShadowPositionReuse::Requested() ? verifiedSourceSignature : 0;
    // A preceding unbound inspection preview is not a prepared homeport asset.
    if (g_townPreview.meshOpeningBatchSignature != openingSignature ||
        g_townPreview.meshPerformanceSourceSignature != performanceSignature) {
        g_townPreview.meshes.clear();g_townPreview.originalCpuModel.reset();
    }
    if (g_townPreview.meshes.empty())
    {
        auto original=MakeTownPreviewOriginalCpuDescriptor(verifiedSourceSignature);
        g_townPreview.meshes = LoadAuthoredMeshes(TownAssetResourcePath(L".ptown"),
            [](const pirate::town::Material& material) -> XMFLOAT4
            {
                if (material.name == "town_ember_glow") return {0.91f, 0.168f, 0.035f, 1.0f};
                return {};
            }, true, false, nullptr, true, sharedTextures, verifiedSourceSignature, verifiedSourceSignature != 0,
            nullptr,nullptr,nullptr,&original->parts);
        original->fromDx11Upload=true;
        original->contentHash=PirateRender::TownNoticeModelSignatureCpu(*original);
        g_townPreview.originalCpuModel=std::move(original);
        g_townPreview.meshOpeningBatchSignature = openingSignature;
        g_townPreview.meshPerformanceSourceSignature = performanceSignature;
    }
    if (g_townPreview.fireSources.empty())
        g_townPreview.fireSources = LoadTownFireEmitters(TownAssetResourcePath(L".ptfire"));
}

inline void ToggleTownAssetPreview()
{
    if (g_townPreview.worldInstance) return;
    if (g_townPreview.enabled)
    {
        g_townPreview.enabled = false;
        g_townLighting.active = false;
        DeactivateTownWorldLighting();
        LogMessage(L"Tavern material preview off.");
        return;
    }
    if (!IsWorldIslandWalk())
    {
        LogMessage(L"Tavern preview: land on an island and find an open area first.");
        return;
    }
    try
    {
        LoadTownAssetResources();
        g_townPreview.worldSeed = g_game.worldSeed;
        g_townPreview.islandIndex = g_game.activeWorldIslandIndex;
        g_townPreview.yaw = g_game.captainYaw;
        const XMFLOAT3 captain = CaptainWorldPosition();
        const float yaw = g_townPreview.yaw;
        g_townPreview.position = {captain.x + std::sin(yaw) * 18.0f, 0.0f,
            captain.z + std::cos(yaw) * 18.0f};
        g_townPreview.position.y = IslandWorldHeightAt(
            g_game.islands[static_cast<size_t>(g_townPreview.islandIndex)],
            g_townPreview.position.x, g_townPreview.position.z);
        g_townLighting.position = g_townPreview.position;
        g_townLighting.yaw = g_townPreview.yaw;
        g_townLighting.worldSeed = g_game.worldSeed;
        g_townLighting.islandIndex = g_game.activeWorldIslandIndex;
        g_townLighting.effectsEnabled = true;
        g_townLighting.active = true;
        g_townPreview.enabled = true;
        LogMessage(L"Tavern preview ahead (actor-calibrated scale, about 40%). Visual only: no collision, stairs or shop interactions. Ctrl+F11 closes; Ctrl+Shift+F11 toggles lighting/roof shelter.");
    }
    catch (const std::exception& error)
    {
        OutputDebugStringA(error.what());
        LogMessage(L"Tavern preview failed to load. See debugger output.");
    }
}

inline void AppendGoldenwakeWorldFireVolumes(std::vector<FireVolume>& volumes);

template<class FixtureEmit,class WorldEmit>
inline bool EmitTownFireVolumesOriginalCpu(FixtureEmit&& fixtureEmit,WorldEmit&& worldEmit)
{
    const bool visibleWorldTown=g_townPreview.worldInstance && g_game.scene==SceneKind::WorldMap;
    if (!g_townPreview.enabled || (!visibleWorldTown && !IsWorldIslandWalk()) ||
        g_game.worldSeed != g_townPreview.worldSeed || (!visibleWorldTown && g_game.activeWorldIslandIndex != g_townPreview.islandIndex))
        return false;
    const XMMATRIX world = XMMatrixScaling(kTownPreviewScale, kTownPreviewScale, kTownPreviewScale) *
        XMMatrixRotationY(g_townPreview.yaw) * XMMatrixTranslation(
            g_townPreview.position.x, g_townPreview.position.y, g_townPreview.position.z);
    for (const FireVolume& source : g_townPreview.fireSources)
    {
        fixtureEmit(PirateRender::TransformOriginalTownFixtureFireVolumeCpu(
            source,world,kTownPreviewScale));
    }
    if (visibleWorldTown) worldEmit();
    return true;
}

inline void AppendTownFireVolumes(std::vector<FireVolume>& volumes)
{
    EmitTownFireVolumesOriginalCpu(
        [&](const FireVolume& fire) { volumes.push_back(fire); },
        [&] { AppendGoldenwakeWorldFireVolumes(volumes); });
}
