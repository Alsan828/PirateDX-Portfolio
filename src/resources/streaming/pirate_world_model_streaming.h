#pragma once

void LogMessage(const wchar_t* message);

// DX11 new-voyage visual work only. Terrain, ship, tavern and the original
// support/collision sources have already completed the normal launch path.
// No task retains a reference into GameState or the island-instance vector.
namespace PirateWorldModelStreaming
{
struct PendingTown
{
    uint32_t worldSeed = 0;
    uint64_t geometryGeneration = 0;
    int islandIndex = -1;
    size_t nextBuilding = 0, insertionOffset = 0;
    float warmup = 1.5f, cooldown = 0.0f;
    bool failed = false;
    unsigned slowFrames = 0;
    uint64_t openingSignature = 0;
    bool performancePrepared = false;
    std::shared_ptr<const PirateWorldData::GoldenwakeBuildingInstanceSourceCpu76b> source;
    std::shared_ptr<pirate::town::TextureLibrary> textures;
    std::unique_ptr<PirateAuthoredStreaming::Building> loading;
};
inline std::unique_ptr<PendingTown> pending;

inline bool MatchesWorld()
{
    return pending && pending->worldSeed == g_game.worldSeed &&
        pending->geometryGeneration == g_goldenwakeRawHeightGeneration &&
        pending->islandIndex >= 0 &&
        static_cast<size_t>(pending->islandIndex) < g_worldIslandInstances.size() &&
        static_cast<size_t>(pending->islandIndex) < g_game.islands.size() &&
        g_worldIslandInstances[static_cast<size_t>(pending->islandIndex)].goldenwakeBuildingInstances76b == pending->source;
}
}

inline void ResetWorldModelStreamingDx11()
{
    if (PirateWorldModelStreaming::pending && PirateWorldModelStreaming::pending->loading)
        PirateWorldModelStreaming::pending->loading->Cancel();
    PirateWorldModelStreaming::pending.reset();
}

bool IsWorldIslandModelStreamingPending(int islandIndex)
{
    return PirateWorldModelStreaming::MatchesWorld() &&
        PirateWorldModelStreaming::pending->islandIndex == islandIndex;
}

bool IsWorldIslandLandingBlockedByStreaming(int islandIndex)
{
    if (!IsWorldIslandModelStreamingPending(islandIndex)) return false;
    // Deferred buildings are visual work. The original terrain and complete
    // authored support/solid source must be ready, but landing never waits for
    // all 39 visual uploads (including a failed optional visual queue).
    const auto& instance = g_worldIslandInstances[static_cast<size_t>(islandIndex)];
    return !instance.assetsBuilt || !g_goldenwakeWorld.loaded ||
        g_goldenwakeWorld.support.empty();
}

inline bool CaptainEnteredPendingTownGroundDx11(const XMFLOAT3& position)
{
    if (!PirateWorldModelStreaming::MatchesWorld() ||
        !IsWorldIslandLandingBlockedByStreaming(PirateWorldModelStreaming::pending->islandIndex) ||
        g_game.scene != SceneKind::WorldMap || g_game.mode == PlayerMode::ShipSteering)
        return false;
    float deckY = 0.0f;
    if (WorldShipDeckSupportGroundY(position, CaptainCapsule(),
            position.y + kWorldIslandMaxWalkStepUp, deckY) &&
        std::abs(position.y - deckY) < kWorldIslandMaxWalkStepUp)
        return false;
    const auto& island = g_game.islands[static_cast<size_t>(PirateWorldModelStreaming::pending->islandIndex)];
    return GoldenwakeContainsLocal(position.x - island.position.x,
        position.z - island.position.z, kCaptainCollisionRadius);
}

inline bool HoldCaptainOutsidePendingTownDx11(const XMFLOAT3& previousPosition)
{
    if (!CaptainEnteredPendingTownGroundDx11(g_game.captainPosition)) return false;
    g_game.captainPosition = previousPosition;
    g_game.captainY = previousPosition.y;
    if (g_game.mode == PlayerMode::DeckWalk)
        g_game.captainLocal = ShipVisualWorldToLocal(previousPosition, g_game.shipPosition, g_game.shipYaw);
    g_game.playerPlanarVelocity = {0.0f, 0.0f};
    g_game.playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
    g_game.playerMoving = false;
    if (g_game.messageTimer <= 0.0f)
        LogMessage(L"Island ground is not ready yet. Wait before going ashore.");
    return true;
}

inline void EnqueueGoldenwakeBuildingModelsDx11(WorldIslandInstance& instance, size_t insertionOffset)
{
    ResetWorldModelStreamingDx11();
    if (!instance.goldenwakeBuildingInstances76b ||
        instance.goldenwakeBuildingInstances76b->instances.empty()) return;
    auto state = std::make_unique<PirateWorldModelStreaming::PendingTown>();
    state->worldSeed = g_game.worldSeed;
    state->geometryGeneration = g_goldenwakeRawHeightGeneration;
    state->islandIndex = instance.islandIndex;
    state->insertionOffset = insertionOffset;
    state->source = instance.goldenwakeBuildingInstances76b;
    state->textures = std::make_shared<pirate::town::TextureLibrary>(g_renderer.device.Get(), true);
    PirateWorldModelStreaming::pending = std::move(state);
    WriteRuntimeDiagnostic("model-stream-start", "Goldenwake buildings queued after core scene preparation");
}

inline void TickWorldModelStreamingDx11(float dt)
{
    using namespace PirateWorldModelStreaming;
    if (!pending) return;
    if (!MatchesWorld()) { ResetWorldModelStreamingDx11(); return; }
    if (pending->failed || !g_renderer.device || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || g_game.pauseMenuOpen ||
        GetForegroundWindow() != g_renderer.hwnd || IsIconic(g_renderer.hwnd)) return;
    const float elapsed = std::clamp(dt, 0.0f, 0.1f);
    pending->warmup = std::max(0.0f, pending->warmup - elapsed);
    if (pending->warmup > 0.0f) return;
    pending->cooldown = std::max(0.0f, pending->cooldown - elapsed);
    // Do not extend an existing cooldown on every slow frame: alternating
    // slow/fast frames could otherwise keep the visual queue paused forever.
    if (pending->cooldown > 0.0f) return;
    // Yield after an already slow frame; never try to catch up by uploading
    // several models in the next one. CPU preparation owns private data only.
    if (dt > 0.06f && ++pending->slowFrames < 8)
    { pending->cooldown = std::max(pending->cooldown, 0.12f); return; }
    if (dt <= 0.06f) pending->slowFrames = 0;
    pending->slowFrames = 0;
    const auto start = std::chrono::steady_clock::now();
    try
    {
        auto& work = *pending;
        if (work.nextBuilding >= work.source->instances.size() ||
            work.source->instances.size() != g_goldenwakeWorld.buildings.size())
            throw std::runtime_error("Deferred town model source count changed");
        const auto& scene = work.source->instances[work.nextBuilding];
        auto& building = g_goldenwakeWorld.buildings[work.nextBuilding];
        const auto signature = TownStaticOpeningBatchSignature(scene.sourceSignature);
        const bool performance = TownShadowPositionReuse::Requested() &&
            IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(work.islandIndex)]);
        if (scene.instanceId != building.id || scene.sourceModelPath != building.path ||
            scene.sourceSignature != building.signature)
            throw std::runtime_error("Deferred town building/collision identity changed");
        if (work.loading && (work.openingSignature != signature || work.performancePrepared != performance))
        {
            work.loading->Cancel(); work.loading.reset();
        }
        if (building.meshOpeningBatchSignature != signature || building.meshPerformancePrepared != performance)
            building.meshes.clear();
        if (building.meshes.empty())
        {
            if (!work.loading)
            {
                work.openingSignature = signature; work.performancePrepared = performance;
                work.loading = std::make_unique<PirateAuthoredStreaming::Building>();
                const auto path = std::filesystem::u8path(ResolveCubeRigAssetPath(scene.sourceModelPath.c_str()));
                if (!work.loading->Begin(path, scene.sourceSignature, work.textures, scene.physicalLighting))
                    throw std::runtime_error("Cannot queue deferred town model: " + work.loading->Error());
                return;
            }
            const auto status = work.loading->Tick();
            if (status == PirateAuthoredStreaming::Building::Status::Failed ||
                status == PirateAuthoredStreaming::Building::Status::Cancelled)
                throw std::runtime_error("Deferred town model failed: " + work.loading->Error());
            if (!work.loading->Complete())
            {
                const float cost = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
                work.cooldown = std::clamp(cost * 8.0f, 0.008f, 0.25f);
                return;
            }
            building.meshes = work.loading->TakeCompleted();
            building.meshOpeningBatchSignature = signature;
            building.meshPerformancePrepared = performance;
            work.loading.reset();
        }
        // A complete building is inserted before the tavern, preserving the
        // original GWALK -> streets -> GBUILD -> GREF object order at completion.
        std::vector<Object> objects;
        objects.reserve(building.meshes.size());
        for (const auto& mesh : building.meshes)
        {
            if (!OriginalRenderMeshPairMatchesFactory(mesh))
                throw std::runtime_error("Deferred town model lost its actual fresh upload identity");
            Object object; object.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
            PirateRender::ApplyGoldenwakeGbuildOriginalObjectCpu66(object, scene);
            objects.push_back(std::move(object));
        }
        auto& instance = g_worldIslandInstances[static_cast<size_t>(work.islandIndex)];
        if (work.insertionOffset > instance.objects.size())
            throw std::runtime_error("Deferred town model insertion no longer belongs to its world");
        instance.objects.insert(instance.objects.begin() + work.insertionOffset,
            std::make_move_iterator(objects.begin()), std::make_move_iterator(objects.end()));
        ++instance.assetLifecycleEpoch;
        work.insertionOffset += objects.size();
        ++work.nextBuilding;
        WriteRuntimeDiagnostic("model-stream-building", std::to_string(work.nextBuilding) + "/" +
            std::to_string(work.source->instances.size()) + " " + scene.instanceId);
        if (work.nextBuilding == work.source->instances.size())
        {
            ResetWorldModelStreamingDx11();
            WriteRuntimeDiagnostic("model-stream-ready", "Goldenwake visual models complete; island entry uses core terrain readiness");
            return;
        }
        const float cost = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        work.cooldown = std::clamp(cost * 8.0f, 0.025f, 0.25f);
    }
    catch (const std::exception& error)
    {
        if (pending)
        {
            if (pending->loading) pending->loading->Cancel();
            pending->loading.reset(); pending->failed = true;
        }
        WriteRuntimeDiagnostic("model-stream-failed", error.what());
        // Keep the playable sea and the original complete collision sources.
        // A failed visual queue must not lock the existing ground/interactions
        // or trigger a blocking retry on the gameplay thread.
        LogMessage(L"Town models could not finish loading. Island ground remains available; see the runtime log.");
    }
}
