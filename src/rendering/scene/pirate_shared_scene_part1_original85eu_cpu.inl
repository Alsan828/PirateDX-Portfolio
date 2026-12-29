#pragma once
// Full original Part1 and owned CPU helpers. 85ET/85EV provide the sole
// existing shared editor/effect/first-person/foot helper definitions before this include.
#include <type_traits>
namespace PirateSharedScenePart1Original85euCpu
{
template<class Backend>
typename Backend::Result CreateExplosionOriginalRenderMeshCpu(Backend& backend,PirateRender::ExplosionMeshKindCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::ExplosionMeshGeometryStorageCpu().at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kExplosionMeshPartBytesCpu>(prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}

template<class Backend>
typename Backend::Result CreateSceneInventoryChartMapIconRenderMeshCpu(Backend& backend,size_t iconIndex)
{
    auto prepared=MakeSceneInventoryChartMapIconSourceCpu(iconIndex);
    if(!prepared) {
        PirateRender::ObserveInventoryChartMeshAbsenceCpu(iconIndex);
        return {};
    }
    PirateRender::RetainInventoryChartMeshOriginalCpu(iconIndex,*prepared);
    return backend.CreateRenderMesh(std::move(prepared->mesh));
}

template<class Backend>
typename Backend::Result CreateSceneItemIconRenderMeshCpu(Backend& backend,size_t itemIndex)
{
    auto& original=g_itemIconGeometryOriginalCpu.at(itemIndex);
    original.reset();g_itemIconSourceObservedCpu.at(itemIndex)=true;
    auto prepared=MakeSceneItemIconSourceCpu(itemIndex);
    if (!prepared) return {};
    original=PirateRender::CaptureSceneHumanPartGeometryCpu(*prepared);
    return backend.CreateRenderMesh(std::move(prepared->mesh));
}

template<class Backend>
typename Backend::Result CreateSceneInventoryItemIconRenderMeshCpu(Backend& backend,size_t itemIndex)
{
    auto& original=g_itemInventoryIconGeometryOriginalCpu.at(itemIndex);
    original.reset();g_itemInventoryIconSourceObservedCpu.at(itemIndex)=true;
    CpuMesh mesh;
    if (!LoadPmeshCpu(SceneInventoryItemIconPathCpu(itemIndex).c_str(),mesh)) return {};
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    original=PirateRender::CaptureSceneHumanPartGeometryCpu<512u*1024u>(prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}

template<class Backend>
typename Backend::Result CreateWorldShipSimpleRenderMeshCpu(Backend& backend,PirateRender::WorldShipSimpleMeshCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::StoreWorldShipSimpleGeometryCpu(kind,prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}

template<class Backend>
typename Backend::Result CreateWorldPickupLootEditorRenderMesh(Backend& backend,
    PirateRender::WorldPickupLootGeometryKeyCpu key, EditorTarget target, CpuMesh fallback)
{
    g_editorDefaultPrimitives[static_cast<std::size_t>(target)] = fallback.editablePrimitives;
    auto source = MakeWorldPickupLootEditorSourceCpu(target, std::move(fallback));
    PirateRender::StoreWorldPickupLootGeometryCpu(key, source);
    return backend.CreateRenderMesh(std::move(source.mesh));
}

template<class Backend>
inline typename Backend::Result CreateThrowableOriginalRenderMeshCpu(Backend& backend,PirateRender::WorldThrowableGeometryKindCpu kind)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(MakeThrowableOriginalGeometryCpu(kind));
    g_throwableGeometryOriginalCpu.at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}

template<class Backend>
void BuildIslandCatalogMeshes(Backend& backend)
{
    static_assert(kIslandCatalogDefinitions.size() <= UINT32_MAX);
    const auto factoryGeneration = std::make_shared<const PirateRender::OriginalRenderMeshCatalogGenerationCpu>();
    g_islandCatalogFactoryGeneration = factoryGeneration;
    g_islandCatalogLoadedCount = 0;
    g_islandCatalogMetadataErrorCount = 0;
    for (size_t i = 0; i < kIslandCatalogDefinitions.size(); ++i)
    {
        const IslandAssetProfile profile = IslandCatalogProfile(kIslandCatalogDefinitions[i]);
        if (profile.zoneMask == 0 ||
            profile.roleMask == 0 ||
            profile.footprintRadius <= 0.0f ||
            profile.clearanceRadius < profile.footprintRadius ||
            profile.minScale <= 0.0f ||
            profile.maxScale < profile.minScale ||
            profile.spawnWeight <= 0.0f ||
            profile.minTier > profile.maxTier)
        {
            ++g_islandCatalogMetadataErrorCount;
        }
        CpuMesh cpu;
        if (LoadPmeshCpu(kIslandCatalogDefinitions[i].meshPath, cpu))
        {
            AttachIslandCatalogCollision(cpu, profile);
            backend.g_islandCatalogMeshes[i] = backend.CreateRenderMesh(cpu);
            if (!backend.IsOriginalCatalogCpuRecipe85eu(backend.g_islandCatalogMeshes[i]))
                throw std::runtime_error("Original catalog upload lost its actual factory VB/IB pair.");
            backend.g_islandCatalogMeshes[i].originalBufferFactory =
                PirateRender::OriginalRenderMeshFactoryCpu::WithIslandCatalog(
                    backend.g_islandCatalogMeshes[i].originalBufferFactory,
                    static_cast<std::uint32_t>(i),factoryGeneration);
            ++g_islandCatalogLoadedCount;
        }
        else
        {
            backend.g_islandCatalogMeshes[i] = typename Backend::Result{};
        }
        backend.g_islandCatalogLabelMeshes[i] = backend.CreateRenderMesh(
            MakeIslandCatalogLabelMesh(kIslandCatalogDefinitions[i].id));
        if (std::strcmp(kIslandCatalogDefinitions[i].id, "H3") == 0)
        {
            // One authored palm model is used by the editor, towns, wild
            // islands and showcase islands so their silhouettes stay unified.
            backend.g_palmTrunkMesh = PirateRender::CopyOriginalRenderMeshProductCpu(backend.g_islandCatalogMeshes[i]);
        }
    }

    const std::array<const char*, 2> islandBodyPaths{{
        "assets/models/external_trials/pmesh/I1.pmesh",
        "assets/models/external_trials/pmesh/I2.pmesh",
    }};
    for (size_t i = 0; i < islandBodyPaths.size(); ++i)
    {
        CpuMesh bodyCpu;
        backend.g_externalIslandBodyMeshes[i] = LoadPmeshCpu(islandBodyPaths[i], bodyCpu)
            ? backend.CreateRenderMesh(bodyCpu)
            : typename Backend::Result{};
    }
}
}
namespace PirateRender
{
struct OriginalSharedPart1Dx11Backend85eu
{
    using Result = ::RenderMesh;
    decltype(::g_actionTestGroundMesh)& g_actionTestGroundMesh = ::g_actionTestGroundMesh;
    decltype(::g_actionTestWallMesh)& g_actionTestWallMesh = ::g_actionTestWallMesh;
    decltype(::g_attackWarningHaloMesh)& g_attackWarningHaloMesh = ::g_attackWarningHaloMesh;
    decltype(::g_attackWarningMesh)& g_attackWarningMesh = ::g_attackWarningMesh;
    decltype(::g_attackWarningSlashMesh)& g_attackWarningSlashMesh = ::g_attackWarningSlashMesh;
    decltype(::g_attackWarningSparkMesh)& g_attackWarningSparkMesh = ::g_attackWarningSparkMesh;
    decltype(::g_bowStringMesh)& g_bowStringMesh = ::g_bowStringMesh;
    decltype(::g_captainShipMesh)& g_captainShipMesh = ::g_captainShipMesh;
    decltype(::g_coinMarkerMesh)& g_coinMarkerMesh = ::g_coinMarkerMesh;
    decltype(::g_combatGuardArcMesh)& g_combatGuardArcMesh = ::g_combatGuardArcMesh;
    decltype(::g_combatImpactCoreMesh)& g_combatImpactCoreMesh = ::g_combatImpactCoreMesh;
    decltype(::g_combatImpactShardMesh)& g_combatImpactShardMesh = ::g_combatImpactShardMesh;
    decltype(::g_combatSmokePuffMesh)& g_combatSmokePuffMesh = ::g_combatSmokePuffMesh;
    decltype(::g_distantEnemyShipMesh)& g_distantEnemyShipMesh = ::g_distantEnemyShipMesh;
    decltype(::g_distantShipContactMesh)& g_distantShipContactMesh = ::g_distantShipContactMesh;
    decltype(::g_explosionDustMesh)& g_explosionDustMesh = ::g_explosionDustMesh;
    decltype(::g_explosionElectricRingMesh)& g_explosionElectricRingMesh = ::g_explosionElectricRingMesh;
    decltype(::g_explosionFlashMesh)& g_explosionFlashMesh = ::g_explosionFlashMesh;
    decltype(::g_explosionGrassDebrisMesh)& g_explosionGrassDebrisMesh = ::g_explosionGrassDebrisMesh;
    decltype(::g_explosionGrassTraceMesh)& g_explosionGrassTraceMesh = ::g_explosionGrassTraceMesh;
    decltype(::g_explosionMetalDebrisMesh)& g_explosionMetalDebrisMesh = ::g_explosionMetalDebrisMesh;
    decltype(::g_explosionMudDebrisMesh)& g_explosionMudDebrisMesh = ::g_explosionMudDebrisMesh;
    decltype(::g_explosionMudTraceMesh)& g_explosionMudTraceMesh = ::g_explosionMudTraceMesh;
    decltype(::g_explosionSmokeCoreMesh)& g_explosionSmokeCoreMesh = ::g_explosionSmokeCoreMesh;
    decltype(::g_explosionSmokeOuterMesh)& g_explosionSmokeOuterMesh = ::g_explosionSmokeOuterMesh;
    decltype(::g_explosionSparkTrailMesh)& g_explosionSparkTrailMesh = ::g_explosionSparkTrailMesh;
    decltype(::g_explosionStoneDebrisMesh)& g_explosionStoneDebrisMesh = ::g_explosionStoneDebrisMesh;
    decltype(::g_explosionStoneTraceMesh)& g_explosionStoneTraceMesh = ::g_explosionStoneTraceMesh;
    decltype(::g_explosionWaterMesh)& g_explosionWaterMesh = ::g_explosionWaterMesh;
    decltype(::g_explosionWaterMistMesh)& g_explosionWaterMistMesh = ::g_explosionWaterMistMesh;
    decltype(::g_explosionWoodDebrisMesh)& g_explosionWoodDebrisMesh = ::g_explosionWoodDebrisMesh;
    decltype(::g_externalIslandBodyMeshes)& g_externalIslandBodyMeshes = ::g_externalIslandBodyMeshes;
    decltype(::g_fireBottleMesh)& g_fireBottleMesh = ::g_fireBottleMesh;
    decltype(::g_firePotMesh)& g_firePotMesh = ::g_firePotMesh;
    decltype(::g_firstPersonArrowMesh)& g_firstPersonArrowMesh = ::g_firstPersonArrowMesh;
    decltype(::g_firstPersonBowMesh)& g_firstPersonBowMesh = ::g_firstPersonBowMesh;
    decltype(::g_grappleLineMesh)& g_grappleLineMesh = ::g_grappleLineMesh;
    decltype(::g_grenadoMesh)& g_grenadoMesh = ::g_grenadoMesh;
    decltype(::g_homePortMarketDressingMesh)& g_homePortMarketDressingMesh = ::g_homePortMarketDressingMesh;
    decltype(::g_hudMapIconMeshes)& g_hudMapIconMeshes = ::g_hudMapIconMeshes;
    decltype(::g_hudStatusIconMeshes)& g_hudStatusIconMeshes = ::g_hudStatusIconMeshes;
    decltype(::g_islandCatalogLabelMeshes)& g_islandCatalogLabelMeshes = ::g_islandCatalogLabelMeshes;
    decltype(::g_islandCatalogMeshes)& g_islandCatalogMeshes = ::g_islandCatalogMeshes;
    decltype(::g_islandMarkerMesh)& g_islandMarkerMesh = ::g_islandMarkerMesh;
    decltype(::g_itemDisplayMeshes)& g_itemDisplayMeshes = ::g_itemDisplayMeshes;
    decltype(::g_itemIconMeshes)& g_itemIconMeshes = ::g_itemIconMeshes;
    decltype(::g_itemInventoryIconMeshes)& g_itemInventoryIconMeshes = ::g_itemInventoryIconMeshes;
    decltype(::g_lanternMesh)& g_lanternMesh = ::g_lanternMesh;
    decltype(::g_lightningBottleMesh)& g_lightningBottleMesh = ::g_lightningBottleMesh;
    decltype(::g_meleeDisplayMesh)& g_meleeDisplayMesh = ::g_meleeDisplayMesh;
    decltype(::g_meleeSlashMesh)& g_meleeSlashMesh = ::g_meleeSlashMesh;
    decltype(::g_meleeSoftLockMesh)& g_meleeSoftLockMesh = ::g_meleeSoftLockMesh;
    decltype(::g_merchantShipFlagMesh)& g_merchantShipFlagMesh = ::g_merchantShipFlagMesh;
    decltype(::g_merchantShipMesh)& g_merchantShipMesh = ::g_merchantShipMesh;
    decltype(::g_outerSeaMesh)& g_outerSeaMesh = ::g_outerSeaMesh;
    decltype(::g_palmTrunkMesh)& g_palmTrunkMesh = ::g_palmTrunkMesh;
    decltype(::g_parryCueMesh)& g_parryCueMesh = ::g_parryCueMesh;
    decltype(::g_parryFlashMesh)& g_parryFlashMesh = ::g_parryFlashMesh;
    decltype(::g_parryRingMesh)& g_parryRingMesh = ::g_parryRingMesh;
    decltype(::g_pirateShipFlagMesh)& g_pirateShipFlagMesh = ::g_pirateShipFlagMesh;
    decltype(::g_powderFlaskMesh)& g_powderFlaskMesh = ::g_powderFlaskMesh;
    decltype(::g_rangedDisplayMesh)& g_rangedDisplayMesh = ::g_rangedDisplayMesh;
    decltype(::g_seaMesh)& g_seaMesh = ::g_seaMesh;
    decltype(::g_shipwreckBeachDebrisMesh)& g_shipwreckBeachDebrisMesh = ::g_shipwreckBeachDebrisMesh;
    decltype(::g_shipwreckCampSignalMesh)& g_shipwreckCampSignalMesh = ::g_shipwreckCampSignalMesh;
    decltype(::g_shipwreckLandmarkMesh)& g_shipwreckLandmarkMesh = ::g_shipwreckLandmarkMesh;
    decltype(::g_shopBuildingMeshes)& g_shopBuildingMeshes = ::g_shopBuildingMeshes;
    decltype(::g_shopDoorMesh)& g_shopDoorMesh = ::g_shopDoorMesh;
    decltype(::g_treasureMesh)& g_treasureMesh = ::g_treasureMesh;
    decltype(::g_trollDangerVolumeMesh)& g_trollDangerVolumeMesh = ::g_trollDangerVolumeMesh;
    decltype(::g_trollDebrisMesh)& g_trollDebrisMesh = ::g_trollDebrisMesh;
    decltype(::g_trollDustRingMesh)& g_trollDustRingMesh = ::g_trollDustRingMesh;
    decltype(::g_trollSweepImpactMesh)& g_trollSweepImpactMesh = ::g_trollSweepImpactMesh;
    decltype(::g_unblockableWarningMesh)& g_unblockableWarningMesh = ::g_unblockableWarningMesh;
    decltype(::g_weaponRackMesh)& g_weaponRackMesh = ::g_weaponRackMesh;
    decltype(::g_worldSeaMesh)& g_worldSeaMesh = ::g_worldSeaMesh;
    template<class... Args> decltype(auto) CreateExplosionOriginalRenderMeshCpu(Args&&... args)
    { return ::CreateExplosionOriginalRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateSceneInventoryChartMapIconRenderMeshCpu(Args&&... args)
    { return ::CreateSceneInventoryChartMapIconRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateSceneItemIconRenderMeshCpu(Args&&... args)
    { return ::CreateSceneItemIconRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateSceneInventoryItemIconRenderMeshCpu(Args&&... args)
    { return ::CreateSceneInventoryItemIconRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateWorldShipSimpleRenderMeshCpu(Args&&... args)
    { return ::CreateWorldShipSimpleRenderMeshCpu(std::forward<Args>(args)...); }
    decltype(auto) CreateWorldPickupLootEditorRenderMesh(
        PirateRender::WorldPickupLootGeometryKeyCpu key, EditorTarget target, CpuMesh fallback)
    { return ::CreateWorldPickupLootEditorRenderMesh(key, target, std::move(fallback)); }
    template<class... Args> decltype(auto) CreateThrowableOriginalRenderMeshCpu(Args&&... args)
    { return ::CreateThrowableOriginalRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateWorldHitEffectRenderMeshCpu(Args&&... args)
    { return ::CreateWorldHitEffectRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateFirstPersonOriginalRenderMeshCpu(Args&&... args)
    { return ::CreateFirstPersonOriginalRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateFootActorPrimitiveRenderMeshCpu(Args&&... args)
    { return ::CreateFootActorPrimitiveRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateFootActorCueRenderMeshCpu(Args&&... args)
    { return ::CreateFootActorCueRenderMeshCpu(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateEditorAwareRenderMesh(Args&&... args)
    { return ::CreateEditorAwareRenderMesh(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateRenderMesh(Args&&... args)
    { return ::CreateRenderMesh(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreateFreshRenderMesh(Args&&... args)
    { return ::CreateFreshRenderMesh(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) CreatePacketRenderMesh(Args&&... args)
    { return ::CreatePacketRenderMesh(std::forward<Args>(args)...); }
    template<class... Args> decltype(auto) BuildIslandCatalogMeshes(Args&&... args)
    { return ::BuildIslandCatalogMeshes(std::forward<Args>(args)...); }
};

template<class Backend>
void RebuildSharedSceneAssetsPart1Original85euCpu(Backend& backend)
{
    static_assert(std::is_same_v<Backend,OriginalSharedPart1Dx11Backend85eu>);
    backend.g_shipwreckLandmarkMesh = backend.CreateRenderMesh(MakeShipwreckLandmarkMesh());
    backend.g_shipwreckBeachDebrisMesh = backend.CreateRenderMesh(MakeShipwreckBeachDebrisMesh());
    backend.g_shipwreckCampSignalMesh = backend.CreateRenderMesh(MakeShipwreckCampSignalMesh());
    backend.g_seaMesh = backend.CreateRenderMesh(MakeSeaMesh(kSeaMeshHalfSize, 0x5EAF00Du));
    backend.g_outerSeaMesh = backend.CreateRenderMesh(MakeOuterSeaMesh(kOuterSeaMeshHalfSize, 0x0CEAA11u));
    backend.g_worldSeaMesh = backend.CreateRenderMesh(MakeWorldSeaMesh(kWorldSeaMeshHalfSize, 0x071D5EAu));
    backend.g_captainShipMesh = backend.CreateEditorAwareRenderMesh(EditorTarget::EnemyShip, MakeShipMesh(true));
    auto merchantShipOriginal = PirateRender::BuildWorldMapMerchantShipOriginalGeometryCpu(
        MakeShipMesh(false), MakeShipFactionFlagMesh(ShipEncounterFaction::Merchant));
    PirateRender::StoreWorldShipSimpleGeometryCpu(PirateRender::WorldShipSimpleMeshCpu::MerchantHull,merchantShipOriginal.hull);
    PirateRender::StoreWorldShipSimpleGeometryCpu(PirateRender::WorldShipSimpleMeshCpu::MerchantFlag,merchantShipOriginal.factionFlag);
    backend.g_merchantShipMesh = backend.CreateRenderMesh(CpuMesh(merchantShipOriginal.hull.mesh));
    backend.g_distantEnemyShipMesh = backend.CreateWorldShipSimpleRenderMeshCpu(PirateRender::WorldShipSimpleMeshCpu::LegacyDistant,MakeDistantEnemyShipMesh());
    backend.g_distantShipContactMesh = backend.CreateWorldShipSimpleRenderMeshCpu(PirateRender::WorldShipSimpleMeshCpu::Contact,MakeDistantShipContactMesh());
    backend.g_pirateShipFlagMesh = backend.CreateWorldShipSimpleRenderMeshCpu(PirateRender::WorldShipSimpleMeshCpu::PirateFlag,MakeShipFactionFlagMesh(ShipEncounterFaction::Pirate));
    backend.g_merchantShipFlagMesh = backend.CreateRenderMesh(CpuMesh(merchantShipOriginal.factionFlag.mesh));
    PirateRender::WorldMapMerchantShipOriginalGeometryStorageCpu<CpuMesh>() =
        std::move(merchantShipOriginal);
    backend.g_treasureMesh = backend.CreateEditorAwareRenderMesh(EditorTarget::Treasure, MakeTreasureMesh());
    if (PirateTownContent::Enabled())
        backend.g_homePortMarketDressingMesh = backend.CreateRenderMesh(MakeHomePortMarketDressingMesh());
    else backend.g_homePortMarketDressingMesh = {};
    auto deathDropOriginal = PirateRender::BuildWorldMapDeathDropOriginalGeometryCpu(
        MakeLootChestMesh(), MakeMarkerMesh(Color(0.95f, 0.95f, 0.18f)));
    PirateRender::StoreWorldPickupLootGeometryCpu(
        {PirateRender::WorldPickupLootMeshCpu::QuestMarker, -1}, deathDropOriginal.marker);
    backend.g_islandMarkerMesh = backend.CreateRenderMesh(CpuMesh(deathDropOriginal.marker.mesh));
    PirateRender::WorldMapDeathDropOriginalGeometryStorageCpu<CpuMesh>() =
        std::move(deathDropOriginal);
    auto coinMarkerSource = MakeWorldHumanMarkerSourceCpu(-1);
    g_coinMarkerGeometryCpu = PirateRender::CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(coinMarkerSource);
    PirateRender::StoreWorldPickupLootGeometryCpu(
        {PirateRender::WorldPickupLootMeshCpu::CoinMarker, -1}, coinMarkerSource);
    backend.g_coinMarkerMesh = backend.CreateRenderMesh(std::move(coinMarkerSource.mesh));
    if (PirateTownContent::Enabled()) {
    auto shopDoorOriginal = MakeSceneShopDoorOriginalGeometryCpu();
    backend.g_shopDoorMesh = backend.CreateRenderMesh(CpuMesh(shopDoorOriginal.mesh.mesh));
    PirateRender::WorldMapShopDoorOriginalGeometryStorageCpu<CpuMesh>() =
        std::move(shopDoorOriginal);
    for (size_t i = 0; i < backend.g_shopBuildingMeshes.size(); ++i)
    {
        backend.g_shopBuildingMeshes[i] = backend.CreateRenderMesh(MakeShopMesh(static_cast<ShopKind>(i)));
    }
    auto weaponRackSource = MakeSceneShopInteriorPropSourceCpu(
        PirateRender::ShopInteriorPropKindCpu::WeaponRack);
    auto weaponRackUpload = PirateRender::RetainShopInteriorFreshUploadCpu(
        PirateRender::ShopInteriorPropKindCpu::WeaponRack, -1, std::move(weaponRackSource));
    backend.g_weaponRackMesh = backend.CreateFreshRenderMesh(std::move(weaponRackUpload));
    } else {
        backend.g_shopDoorMesh = {};
        backend.g_shopBuildingMeshes = {};
        backend.g_weaponRackMesh = {};
    }
    backend.g_meleeDisplayMesh = backend.CreateWorldPickupLootEditorRenderMesh(
        {PirateRender::WorldPickupLootMeshCpu::ItemDisplay, -2},
        EditorTarget::MeleeWeapon, MakeMeleeDisplayMesh());
    backend.g_rangedDisplayMesh = backend.CreateWorldPickupLootEditorRenderMesh(
        {PirateRender::WorldPickupLootMeshCpu::ItemDisplay, -3},
        EditorTarget::RangedWeapon, MakeRangedDisplayMesh());
    CpuMesh lanternFallback = MakeLanternMesh();
    g_editorDefaultPrimitives[static_cast<size_t>(EditorTarget::Lantern)] =
        lanternFallback.editablePrimitives;
    auto lanternOriginal = MakeSceneLanternOriginalGeometryCpu(std::move(lanternFallback));
    auto lanternUpload = PirateRender::RetainShopInteriorFreshUploadCpu(
        PirateRender::ShopInteriorPropKindCpu::Lantern, -1,
        PirateRender::PreparedRenderMeshCpu<CpuMesh>(lanternOriginal.mesh));
    PirateRender::StoreWorldPickupLootGeometryCpu(
        {PirateRender::WorldPickupLootMeshCpu::Lantern, -1}, lanternOriginal.mesh);
    backend.g_lanternMesh = backend.CreateFreshRenderMesh(std::move(lanternUpload));
    PirateRender::PlayerLanternOriginalGeometryStorageCpu<CpuMesh>() =
        std::move(lanternOriginal);
    backend.g_grappleLineMesh = backend.CreateFootActorPrimitiveRenderMeshCpu(
        PirateRender::WorldFootActorPrimitiveKindCpu::GrappleLine, MakeGrappleLineMesh());
    backend.g_bowStringMesh = backend.CreateFirstPersonOriginalRenderMeshCpu(PirateRender::FirstPersonViewmodelMeshKindCpu::BowString,MakeBowStringMesh());
    backend.g_firstPersonBowMesh = backend.CreateFirstPersonOriginalRenderMeshCpu(PirateRender::FirstPersonViewmodelMeshKindCpu::Bow,MakeFirstPersonBowMesh());
    backend.g_firstPersonArrowMesh = backend.CreateFirstPersonOriginalRenderMeshCpu(PirateRender::FirstPersonViewmodelMeshKindCpu::Arrow,MakeFirstPersonArrowMesh());
    for (size_t i = 0; i < kItems.size(); ++i)
    {
        auto source = MakeSceneItemDisplaySourceCpu(i);
        if (source)
        {
            PirateRender::StoreWorldPickupLootGeometryCpu(
                {PirateRender::WorldPickupLootMeshCpu::ItemDisplay, static_cast<int>(i)}, *source);
            if (kItems[i].kind == ItemKind::Melee || kItems[i].kind == ItemKind::Ranged)
            {
                auto displayUpload = PirateRender::RetainShopInteriorFreshUploadCpu(
                    PirateRender::ShopInteriorPropKindCpu::ItemDisplay,
                    static_cast<int>(i), std::move(*source));
                backend.g_itemDisplayMeshes[i] = backend.CreateFreshRenderMesh(std::move(displayUpload));
            }
            else
                backend.g_itemDisplayMeshes[i] = backend.CreateRenderMesh(std::move(source->mesh));
        }
        else
        {
            PirateRender::WorldPickupLootGeometryStorageCpu().erase(
                {PirateRender::WorldPickupLootMeshCpu::ItemDisplay, static_cast<int>(i)});
            // A cable segment is not a hook head; absent sources stay absent.
            backend.g_itemDisplayMeshes[i] = typename Backend::Result{};
        }
    }
    for (size_t i = 0; i < backend.g_itemIconMeshes.size(); ++i)
    {
        backend.g_itemIconMeshes[i] = backend.CreateSceneItemIconRenderMeshCpu(i);

        backend.g_itemInventoryIconMeshes[i] = backend.CreateSceneInventoryItemIconRenderMeshCpu(i);
    }
    constexpr const char* statusIconNames[5]{"health", "stamina", "food", "water", "morale"};
    for (size_t i = 0; i < backend.g_hudStatusIconMeshes.size(); ++i)
    {
        char path[128]{};
        std::snprintf(path, sizeof(path), "assets/ui/hud_icons/pmesh/%s.pmesh", statusIconNames[i]);
        CpuMesh cpu;
        backend.g_hudStatusIconMeshes[i] = LoadPmeshCpu(path, cpu) ? backend.CreateRenderMesh(cpu) : typename Backend::Result{};
    }
    for(size_t i=0;i<backend.g_hudMapIconMeshes.size();++i)
        backend.g_hudMapIconMeshes[i]=backend.CreateSceneInventoryChartMapIconRenderMeshCpu(i);
    backend.g_meleeSlashMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::MeleeSlash,MakeMeleeSlashMesh());
    backend.g_combatImpactCoreMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::CombatImpactCore,MakeCombatImpactCoreMesh());
    backend.g_combatImpactShardMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::CombatImpactShard,MakeCombatImpactShardMesh());
    backend.g_combatSmokePuffMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::CombatSmokePuff,MakeCombatSmokePuffMesh());
    backend.g_combatGuardArcMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::CombatGuardArc,MakeCombatGuardArcMesh());
    backend.g_parryFlashMesh = backend.CreateFirstPersonOriginalRenderMeshCpu(PirateRender::FirstPersonViewmodelMeshKindCpu::ParryFlash,MakeParryFlashMesh());
    backend.g_parryRingMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::NavalWindMageRing,MakeParryRingMesh());
    backend.g_parryCueMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::Parry,MakeParryCueMesh());
    backend.g_meleeSoftLockMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::SoftLock,MakeMeleeSoftLockMesh());
    backend.g_attackWarningMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::WarningCore,MakeParryAttackCueMesh());
    backend.g_attackWarningHaloMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::WarningHalo,MakeAttackWarningHaloMesh());
    backend.g_attackWarningSlashMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::WarningSlash,MakeAttackWarningSlashMesh());
    backend.g_attackWarningSparkMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::WarningSpark,MakeAttackWarningSparkMesh());
    backend.g_unblockableWarningMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::Unblockable,MakeUnblockableWarningMesh());
    backend.g_trollDangerVolumeMesh = backend.CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu::TrollDanger,MakeTrollDangerVolumeMesh());
    backend.g_trollDustRingMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::TrollDustRing,MakeTrollDustRingMesh());
    backend.g_trollSweepImpactMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::TrollSweepImpact,MakeTrollSweepImpactMesh());
    backend.g_trollDebrisMesh = backend.CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu::TrollDebris,MakeTrollDebrisMesh());
    backend.g_explosionStoneDebrisMesh = backend.CreateFootActorPrimitiveRenderMeshCpu(
        PirateRender::WorldFootActorPrimitiveKindCpu::TrollHeldRock,
        MakeExplosionDebrisMesh(Color(0.34f, 0.32f, 0.29f), 0));
    backend.g_explosionSmokeCoreMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::SmokeCore,MakeExplosionSmokeMesh(Color(0.12f, 0.105f, 0.095f)));
    backend.g_explosionSmokeOuterMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::SmokeOuter,MakeExplosionSmokeMesh(Color(0.43f, 0.42f, 0.39f)));
    backend.g_explosionWaterMistMesh = backend.CreateRenderMesh(MakeExplosionSmokeMesh(Color(0.72f, 0.83f, 0.88f)));
    backend.g_explosionDustMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::Dust,MakeExplosionSmokeMesh(Color(0.40f, 0.32f, 0.23f)));
    backend.g_explosionSparkTrailMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::SparkTrail,MakeExplosionSparkTrailMesh());
    backend.g_explosionFlashMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::Flash,MakeExplosionFlashMesh());
    backend.g_explosionMudDebrisMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::MudDebris,MakeExplosionDebrisMesh(Color(0.25f, 0.12f, 0.055f), 0));
    backend.g_fireBottleMesh = backend.CreateThrowableOriginalRenderMeshCpu(PirateRender::WorldThrowableGeometryKindCpu::FireBottle);
    backend.g_lightningBottleMesh = backend.CreateThrowableOriginalRenderMeshCpu(PirateRender::WorldThrowableGeometryKindCpu::LightningBottle);
    backend.g_grenadoMesh = backend.CreateThrowableOriginalRenderMeshCpu(PirateRender::WorldThrowableGeometryKindCpu::Grenado);
    backend.g_firePotMesh = backend.CreateThrowableOriginalRenderMeshCpu(PirateRender::WorldThrowableGeometryKindCpu::FirePot);
    backend.g_powderFlaskMesh = backend.CreateThrowableOriginalRenderMeshCpu(PirateRender::WorldThrowableGeometryKindCpu::PowderFlask);
    backend.g_explosionGrassDebrisMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::GrassDebris,MakeExplosionDebrisMesh(Color(0.28f, 0.48f, 0.10f), 2));
    backend.g_explosionWoodDebrisMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::WoodDebris,MakeExplosionDebrisMesh(Color(0.58f, 0.30f, 0.09f), 3));
    backend.g_explosionMetalDebrisMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::MetalDebris,MakeExplosionDebrisMesh(Color(0.62f, 0.68f, 0.72f), 4));
    backend.g_explosionWaterMesh = backend.CreateRenderMesh(MakeExplosionWaterMesh());
    backend.g_explosionStoneTraceMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::StoneTrace,MakeExplosionResidueMesh(Color(0.095f,0.083f,0.072f),0.4f));
    backend.g_explosionMudTraceMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::MudTrace,MakeExplosionResidueMesh(Color(0.19f,0.12f,0.07f),1.7f));
    backend.g_explosionGrassTraceMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::GrassTrace,MakeExplosionResidueMesh(Color(0.14f,0.115f,0.065f),2.8f));
    backend.g_explosionElectricRingMesh = backend.CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu::ElectricRing,MakeExplosionElectricRingMesh());
    backend.g_actionTestGroundMesh = backend.CreatePacketRenderMesh(MakeBoxMesh({12.5f, 0.10f, 12.5f}, Color(0.18f, 0.20f, 0.22f)));
    backend.g_actionTestWallMesh = backend.CreatePacketRenderMesh(MakeBoxMesh({0.5f, 0.75f, 0.5f}, Color(0.30f, 0.24f, 0.18f)));
    backend.BuildIslandCatalogMeshes();
}

} // namespace PirateRender
