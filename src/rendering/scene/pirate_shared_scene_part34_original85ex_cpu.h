#pragma once
#include "rendering/ui/pirate_voyage_palette.h"
// Game TU at full original Part3 definition, after full EV/ET/helper prerequisites.
#include "pirate_shared_scene_part34_target85fg_cpu.h"
namespace PirateSharedScenePart34Original85exCpu
{
template<class Backend>
void BuildCrewVisual(Backend& backend, size_t i, const CharacterAppearance& appearance)
{
    backend.Publish(Target::CrewCharacter,i,0,PirateSharedScenePart2Original85evCpu::CreateStaticHumanVisualMesh(backend,appearance));
    backend.PublishHuman(Target::CrewCubeRig,i,PirateSharedScenePart2Original85evCpu::CreateHumanVisualMeshes(backend,
        appearance, &g_crewFootActorBodyGeometryCpu[i]));
}
template<class Backend>
void BuildRecruitVisual(Backend& backend, size_t i, const CharacterAppearance& appearance)
{
    backend.Publish(Target::RecruitCharacter,i,0,PirateSharedScenePart2Original85evCpu::CreateStaticHumanVisualMesh(backend,appearance));
    backend.PublishHuman(Target::RecruitCubeRig,i,PirateSharedScenePart2Original85evCpu::CreateHumanVisualMeshes(backend,
        appearance, &g_recruitSceneHumanGeometryCpu[i]));
}
template<class Backend>
void RebuildSharedSceneAssetsPart3(Backend& backend)
{
    for (size_t i = 0; i < g_crewCharacterMeshes.size(); ++i)
    {
        BuildCrewVisual(backend,i,g_game.crewMembers[i].appearance);
        BuildRecruitVisual(backend,i,CrewAppearanceFromSeed(static_cast<int>(i)*19+7));
    }
    backend.NormalizeSailRuntimeState();
    backend.Publish(Target::ShipLadder,0,0,backend.CreateRenderMesh(MakeShipLadderMesh()));
    CpuMesh foodBarrelFallback = MakeFoodBarrelMesh();
    g_editorDefaultPrimitives[static_cast<size_t>(EditorTarget::FoodBarrel)] =
        foodBarrelFallback.editablePrimitives;
    auto foodBarrelOriginal = MakeSceneBreakableBarrelOriginalGeometryCpu(
        std::move(foodBarrelFallback));
    backend.Publish(Target::FoodBarrel,0,0,backend.CreateRenderMesh(CpuMesh(foodBarrelOriginal.mesh.mesh)));
    PirateRender::WorldMapBreakableBarrelOriginalGeometryStorageCpu<CpuMesh>() =
        std::move(foodBarrelOriginal);
    backend.Publish(Target::RumBarrel,0,0,PirateSharedWeatherOriginal85etCpu::CreateEditorAwareRenderMesh(backend,EditorTarget::RumBarrel, MakeRumBarrelMesh()));
    backend.Publish(Target::FishingRod,0,0,backend.CreateRenderMesh(MakeFishingRodMesh()));
    backend.Publish(Target::RepairCrate,0,0,PirateSharedWeatherOriginal85etCpu::CreateEditorAwareRenderMesh(backend,EditorTarget::RepairCrate, MakeRepairCrateMesh()));
    backend.Publish(Target::CannonStation,0,0,backend.CreateRenderMesh(MakeCannonStationMesh()));
    backend.Publish(Target::NavalCannonCarriage,0,0,PirateSharedEnemyAttachmentOriginal85exCpu::CreateEnemyShipAttachmentRenderMeshCpu(backend,
        PirateRender::EnemyShipAttachmentMeshCpu::Carriage,MakeNavalCannonCarriageMesh()));
    backend.Publish(Target::NavalCannonBarrel,0,0,PirateSharedEnemyAttachmentOriginal85exCpu::CreateEnemyShipAttachmentRenderMeshCpu(backend,
        PirateRender::EnemyShipAttachmentMeshCpu::Barrel,MakeNavalCannonBarrelMesh()));
    backend.Publish(Target::NavalRoundShot,0,0,PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldProjectileRenderMeshCpu(backend,PirateRender::WorldProjectileMeshCpu::NavalRound,MakeNavalShotMesh(CannonAmmoKind::Round)));
    backend.Publish(Target::NavalChainShot,0,0,PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldProjectileRenderMeshCpu(backend,PirateRender::WorldProjectileMeshCpu::NavalChain,MakeNavalShotMesh(CannonAmmoKind::Chain)));
    backend.Publish(Target::NavalGrapeShot,0,0,PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldProjectileRenderMeshCpu(backend,PirateRender::WorldProjectileMeshCpu::NavalGrape,MakeNavalShotMesh(CannonAmmoKind::Grape)));
    backend.Publish(Target::NavalMuzzleFlame,0,0,PirateSharedNavalDischargeOriginal85exCpu::CreateNavalCannonDischargeRenderMeshCpu(backend,MakeNavalMuzzleFlameMesh()));
    backend.Publish(Target::SailStation,0,0,backend.CreateRenderMesh(MakeSailStationMesh()));
    backend.Publish(Target::EngineStation,0,0,backend.CreateRenderMesh(MakeEngineStationMesh()));
    backend.Publish(Target::RudderStation,0,0,backend.CreateRenderMesh(MakeRudderStationMesh()));
    backend.Publish(Target::AnchorStation,0,0,backend.CreateRenderMesh(MakeAnchorStationMesh()));
    backend.Publish(Target::Hammock,0,0,backend.CreateRenderMesh(MakeHammockMesh()));
    backend.Publish(Target::Galley,0,0,backend.CreateRenderMesh(MakeGalleyMesh()));
    backend.Publish(Target::WashTub,0,0,backend.CreateRenderMesh(MakeWashTubMesh()));
    backend.Publish(Target::MedicineChest,0,0,backend.CreateRenderMesh(MakeMedicineChestMesh()));
    backend.Publish(Target::StorageChest,0,0,backend.CreateRenderMesh(MakeStorageChestMesh()));
    const auto& deathDropOriginal =
        PirateRender::WorldMapDeathDropOriginalGeometryStorageCpu<CpuMesh>();
    if (!deathDropOriginal)
        throw std::runtime_error("WorldMap death-drop CPU source was not prepared.");
    PirateRender::StoreWorldPickupLootGeometryCpu(
        {PirateRender::WorldPickupLootMeshCpu::LootChest, -1}, deathDropOriginal->chest);
    backend.Publish(Target::LootChest,0,0,backend.CreateRenderMesh(CpuMesh(deathDropOriginal->chest.mesh)));
    backend.Publish(Target::LandingRamp,0,0,backend.CreateRenderMesh(MakeLandingRampMesh()));
    // Loot markers express the existing container tier (1..4). The original
    // brass compass is reserved for tier 3; ordinary interactions use timber.
    for (size_t tier = 0; tier < g_lootTierMarkerMeshes.size(); ++tier)
    {
        auto markerSource = MakeWorldLootTierMarkerSourceCpu(static_cast<int>(tier + 1));
        PirateRender::StoreWorldPickupLootGeometryCpu(
            {PirateRender::WorldPickupLootMeshCpu::LootTierMarker, static_cast<int>(tier + 1)}, markerSource);
        if (tier == 0)
        {
            g_landingMarkerGeometryCpu =
                PirateRender::CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(markerSource);
        }
        backend.Publish(Target::LootTierMarker,tier,0,backend.CreateRenderMesh(std::move(markerSource.mesh)));
    }
    backend.AliasLandingMarker();
    for (std::size_t kind = 0; kind < kMerchantShopMarkerCount; ++kind)
    {
        auto markerSource = MakeWorldHumanMarkerSourceCpu(static_cast<int>(kind));
        g_merchantShopMarkerGeometryCpu[kind] =
            PirateRender::CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(markerSource);
        backend.Publish(Target::MerchantShopMarker,kind,0,backend.CreateRenderMesh(std::move(markerSource.mesh)));
    }
    PirateSharedWeatherOriginal85etCpu::RebuildSharedWeatherPart3(backend);
    backend.Publish(Target::WeatherStar,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(0).mesh));
    // Legacy distant weather cards are intentionally not uploaded. Cloud,
    // rain-cell and fog-bank silhouettes now come from continuous post-process
    // density fields, so no rectangular proxy resource can reach rendering.

}

template<class Backend>
void RebuildSharedSceneAssetsPart4(Backend& backend)
{
    PirateSharedWeatherOriginal85etCpu::RebuildSharedWeatherPart4(backend);
    backend.Publish(Target::Sun,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(1).mesh));
    backend.Publish(Target::SunGlow,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(2).mesh));
    backend.Publish(Target::SunHalo,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(3).mesh));
    backend.Publish(Target::SunAtmosphereHalo,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(4).mesh));
    backend.Publish(Target::SunGlare,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(5).mesh));
    for (int i = 0; i < 8; ++i)
    {
        backend.Publish(Target::MoonPhase,static_cast<size_t>(i),0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(6+i).mesh));
    }
    backend.Publish(Target::MoonGlow,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(14).mesh));
    backend.Publish(Target::MoonHalo,0,0,backend.CreateRenderMesh(OriginalWeatherSkyPreparedCpu(15).mesh));
    backend.Publish(Target::ColliderDebug,0,0,backend.CreateRenderMesh(MakeWireBoxMesh(Color(0.95f, 0.88f, 0.14f))));
    backend.Publish(Target::CapsuleDebug,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(0.18f, 0.85f, 0.96f))));
    backend.Publish(Target::MeleeDebugEnemyPrevious,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(0.88f, 0.10f, 0.08f))));
    backend.Publish(Target::MeleeDebugEnemyCurrent,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(1.0f, 0.48f, 0.06f))));
    backend.Publish(Target::MeleeDebugPlayerPrevious,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(0.10f, 0.28f, 1.0f))));
    backend.Publish(Target::MeleeDebugPlayerCurrent,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(0.05f, 0.92f, 1.0f))));
    backend.Publish(Target::MeleeDebugContact,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(1.0f, 1.0f, 1.0f))));
    backend.Publish(Target::MeleeDebugRendered,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(0.30f, 1.0f, 0.24f))));
    backend.Publish(Target::MeleeDebugPlayerRendered,0,0,backend.CreateRenderMesh(MakeWireCapsuleMesh(Color(1.0f, 0.18f, 0.92f))));
    backend.Publish(Target::EditorSelection,0,0,backend.CreateRenderMesh(MakeWireBoxMesh(Color(1.0f, 0.82f, 0.18f))));
    backend.Publish(Target::EditorHandleX,0,0,backend.CreateRenderMesh(MakeBoxMesh({0.50f, 0.50f, 0.50f}, Color(0.92f, 0.18f, 0.12f))));
    backend.Publish(Target::EditorHandleY,0,0,backend.CreateRenderMesh(MakeBoxMesh({0.50f, 0.50f, 0.50f}, Color(0.18f, 0.78f, 0.28f))));
    backend.Publish(Target::EditorHandleZ,0,0,backend.CreateRenderMesh(MakeBoxMesh({0.50f, 0.50f, 0.50f}, Color(0.22f, 0.48f, 0.95f))));
    backend.Publish(Target::HudDark,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Dark)));
    backend.Publish(Target::HudGold,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Gold)));
    backend.Publish(Target::HudCrew,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Crew)));
    backend.Publish(Target::HudHunger,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Hunger)));
    backend.Publish(Target::HudHull,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Hull)));
    backend.Publish(Target::HudReload,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Reload)));
    backend.Publish(Target::HudEnemy,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Enemy)));
    backend.Publish(Target::HudKeyActive,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::KeyActive)));
    backend.Publish(Target::HudStamina,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.420f,0.790f,0.800f))));
    backend.Publish(Target::HudMorale,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Morale)));
    backend.Publish(Target::HudPanel,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::Panel)));
    backend.Publish(Target::HudPanelRaised,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::PanelRaised)));
    backend.Publish(Target::HudGridCell,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.175f,0.210f,0.245f))));
    backend.Publish(Target::HudGridDisabled,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.032f,0.044f,0.062f))));
    backend.Publish(Target::HudBrassDim,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(PirateVoyageInk::BrassDim)));
    backend.Publish(Target::HudRarityCommon,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.58f, 0.62f, 0.62f))));
    backend.Publish(Target::HudRarityUncommon,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.22f, 0.72f, 0.38f))));
    backend.Publish(Target::HudRarityRare,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.20f, 0.48f, 0.94f))));
    backend.Publish(Target::HudRarityEpic,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.68f, 0.32f, 0.92f))));
    backend.Publish(Target::HudFogDim,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.07f, 0.08f, 0.11f))));
    backend.Publish(Target::HudFade,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.0f, 0.0f, 0.0f))));
    backend.Publish(Target::HudChartSea,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.075f, 0.25f, 0.30f))));
    backend.Publish(Target::HudChartSeaDeep,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.018f, 0.055f, 0.082f))));
    backend.Publish(Target::HudChartGrid,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.16f, 0.50f, 0.54f))));
    backend.Publish(Target::HudChartInk,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.82f, 0.93f, 0.90f))));
    backend.Publish(Target::HudChartFoam,0,0,PirateSharedPacketMeshOriginal85exCpu::CreatePacketRenderMesh(backend,MakeHudQuadMesh(Color(0.22f, 0.86f, 0.88f))));
    backend.Publish(Target::ItemPickup,0,0,PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldPickupLootRenderMesh(backend,
        {PirateRender::WorldPickupLootMeshCpu::ItemPickup, -1}, MakeItemPickupMesh()));
    backend.Publish(Target::FoodPickup,0,0,PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldPickupLootRenderMesh(backend,
        {PirateRender::WorldPickupLootMeshCpu::Food, -1}, MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::Food)));
    backend.Publish(Target::TradeGoodPickup,0,0,PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldPickupLootRenderMesh(backend,
        {PirateRender::WorldPickupLootMeshCpu::TradeGood, -1}, MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::TradeGood)));
    backend.Publish(Target::Crab,0,0,PirateSharedScenePart2Original85evCpu::CreateFootActorPrimitiveRenderMeshCpu(backend,PirateRender::WorldFootActorPrimitiveKindCpu::Crab,
        MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::Crab)));
    backend.Publish(Target::Seabird,0,0,PirateSharedScenePart2Original85evCpu::CreateFootActorPrimitiveRenderMeshCpu(backend,PirateRender::WorldFootActorPrimitiveKindCpu::Seabird,
        MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::Seabird)));
    backend.Publish(Target::Primitive,0,0,backend.CreateRenderMesh(MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::Primitive)));
    backend.Publish(Target::PrimitiveHostile,0,0,PirateSharedScenePart2Original85evCpu::CreateFootActorPrimitiveRenderMeshCpu(backend,
        PirateRender::WorldFootActorPrimitiveKindCpu::LegacyHumanBody, MakeStaticCubeRigCharacterMesh({1,3,2,1})));

    backend.RecordOriginalSharedBookkeeping(g_game.ship.hullClass);
}

struct DefaultDx11Backend
{
    using Result=RenderMesh;
    using HumanResult=HumanVisualMeshes;
    Result CreateRenderMesh(CpuMesh&& mesh,bool packet=false){return ::CreateRenderMesh(std::move(mesh),packet);}
    Result CreateRenderMesh(const CpuMesh& mesh){return ::CreateRenderMesh(mesh);}
    Result CreatePreparedRenderMesh(PirateRender::PreparedRenderMeshCpu<CpuMesh>&& mesh){return ::CreateRenderMesh(std::move(mesh.mesh));}
    Result CreateFreshRenderMesh(PirateRender::FreshPreparedRenderMeshUploadCpu<CpuMesh> fresh){return ::CreateFreshRenderMesh(std::move(fresh));}
    void Publish(Target target,std::size_t index,std::size_t part,Result mesh)
    {
        switch(target)
        {
        case Target::ShipLadder: g_shipLadderMesh=std::move(mesh);break;
        case Target::FoodBarrel: g_foodBarrelMesh=std::move(mesh);break;
        case Target::RumBarrel: g_rumBarrelMesh=std::move(mesh);break;
        case Target::FishingRod: g_fishingRodMesh=std::move(mesh);break;
        case Target::RepairCrate: g_repairCrateMesh=std::move(mesh);break;
        case Target::CannonStation: g_cannonStationMesh=std::move(mesh);break;
        case Target::NavalCannonCarriage: g_navalCannonCarriageMesh=std::move(mesh);break;
        case Target::NavalCannonBarrel: g_navalCannonBarrelMesh=std::move(mesh);break;
        case Target::NavalRoundShot: g_navalRoundShotMesh=std::move(mesh);break;
        case Target::NavalChainShot: g_navalChainShotMesh=std::move(mesh);break;
        case Target::NavalGrapeShot: g_navalGrapeShotMesh=std::move(mesh);break;
        case Target::NavalMuzzleFlame: g_navalMuzzleFlameMesh=std::move(mesh);break;
        case Target::SailStation: g_sailStationMesh=std::move(mesh);break;
        case Target::EngineStation: g_engineStationMesh=std::move(mesh);break;
        case Target::RudderStation: g_rudderStationMesh=std::move(mesh);break;
        case Target::AnchorStation: g_anchorStationMesh=std::move(mesh);break;
        case Target::Hammock: g_hammockMesh=std::move(mesh);break;
        case Target::Galley: g_galleyMesh=std::move(mesh);break;
        case Target::WashTub: g_washTubMesh=std::move(mesh);break;
        case Target::MedicineChest: g_medicineChestMesh=std::move(mesh);break;
        case Target::StorageChest: g_storageChestMesh=std::move(mesh);break;
        case Target::LootChest: g_lootChestMesh=std::move(mesh);break;
        case Target::LandingRamp: g_landingRampMesh=std::move(mesh);break;
        case Target::WeatherRain: g_weatherRainMesh=std::move(mesh);break;
        case Target::WeatherRainRipple: g_weatherRainRippleMesh=std::move(mesh);break;
        case Target::WeatherStar: g_weatherStarMesh=std::move(mesh);break;
        case Target::CrewCubeRig: g_crewCubeRigMeshes[index][part]=std::move(mesh);break;
        case Target::RecruitCubeRig: g_recruitCubeRigMeshes[index][part]=std::move(mesh);break;
        case Target::CrewCharacter: g_crewCharacterMeshes[index]=std::move(mesh);break;
        case Target::RecruitCharacter: g_recruitCharacterMeshes[index]=std::move(mesh);break;
        case Target::LootTierMarker: g_lootTierMarkerMeshes[index]=std::move(mesh);break;
        case Target::MerchantShopMarker: g_merchantShopMarkerMeshes[index]=std::move(mesh);break;
        case Target::WeatherLightningBolt: g_weatherLightningBoltMeshes[index]=std::move(mesh);break;
        case Target::WeatherLightningGlow: g_weatherLightningGlowMeshes[index]=std::move(mesh);break;
        case Target::WeatherLightningLeader: g_weatherLightningLeaderMeshes[index]=std::move(mesh);break;
        case Target::Sun: g_sunMesh=std::move(mesh);break;
        case Target::SunGlow: g_sunGlowMesh=std::move(mesh);break;
        case Target::SunHalo: g_sunHaloMesh=std::move(mesh);break;
        case Target::SunAtmosphereHalo: g_sunAtmosphereHaloMesh=std::move(mesh);break;
        case Target::SunGlare: g_sunGlareMesh=std::move(mesh);break;
        case Target::MoonGlow: g_moonGlowMesh=std::move(mesh);break;
        case Target::MoonHalo: g_moonHaloMesh=std::move(mesh);break;
        case Target::ColliderDebug: g_colliderDebugMesh=std::move(mesh);break;
        case Target::CapsuleDebug: g_capsuleDebugMesh=std::move(mesh);break;
        case Target::MeleeDebugEnemyPrevious: g_meleeDebugEnemyPreviousMesh=std::move(mesh);break;
        case Target::MeleeDebugEnemyCurrent: g_meleeDebugEnemyCurrentMesh=std::move(mesh);break;
        case Target::MeleeDebugPlayerPrevious: g_meleeDebugPlayerPreviousMesh=std::move(mesh);break;
        case Target::MeleeDebugPlayerCurrent: g_meleeDebugPlayerCurrentMesh=std::move(mesh);break;
        case Target::MeleeDebugContact: g_meleeDebugContactMesh=std::move(mesh);break;
        case Target::MeleeDebugRendered: g_meleeDebugRenderedMesh=std::move(mesh);break;
        case Target::MeleeDebugPlayerRendered: g_meleeDebugPlayerRenderedMesh=std::move(mesh);break;
        case Target::EditorSelection: g_editorSelectionMesh=std::move(mesh);break;
        case Target::EditorHandleX: g_editorHandleXMesh=std::move(mesh);break;
        case Target::EditorHandleY: g_editorHandleYMesh=std::move(mesh);break;
        case Target::EditorHandleZ: g_editorHandleZMesh=std::move(mesh);break;
        case Target::HudDark: g_hudDarkMesh=std::move(mesh);break;
        case Target::HudGold: g_hudGoldMesh=std::move(mesh);break;
        case Target::HudCrew: g_hudCrewMesh=std::move(mesh);break;
        case Target::HudHunger: g_hudHungerMesh=std::move(mesh);break;
        case Target::HudHull: g_hudHullMesh=std::move(mesh);break;
        case Target::HudReload: g_hudReloadMesh=std::move(mesh);break;
        case Target::HudEnemy: g_hudEnemyMesh=std::move(mesh);break;
        case Target::HudKeyActive: g_hudKeyActiveMesh=std::move(mesh);break;
        case Target::HudStamina: g_hudStaminaMesh=std::move(mesh);break;
        case Target::HudMorale: g_hudMoraleMesh=std::move(mesh);break;
        case Target::HudPanel: g_hudPanelMesh=std::move(mesh);break;
        case Target::HudPanelRaised: g_hudPanelRaisedMesh=std::move(mesh);break;
        case Target::HudGridCell: g_hudGridCellMesh=std::move(mesh);break;
        case Target::HudGridDisabled: g_hudGridDisabledMesh=std::move(mesh);break;
        case Target::HudBrassDim: g_hudBrassDimMesh=std::move(mesh);break;
        case Target::HudRarityCommon: g_hudRarityCommonMesh=std::move(mesh);break;
        case Target::HudRarityUncommon: g_hudRarityUncommonMesh=std::move(mesh);break;
        case Target::HudRarityRare: g_hudRarityRareMesh=std::move(mesh);break;
        case Target::HudRarityEpic: g_hudRarityEpicMesh=std::move(mesh);break;
        case Target::HudFogDim: g_hudFogDimMesh=std::move(mesh);break;
        case Target::HudFade: g_hudFadeMesh=std::move(mesh);break;
        case Target::HudChartSea: g_hudChartSeaMesh=std::move(mesh);break;
        case Target::HudChartSeaDeep: g_hudChartSeaDeepMesh=std::move(mesh);break;
        case Target::HudChartGrid: g_hudChartGridMesh=std::move(mesh);break;
        case Target::HudChartInk: g_hudChartInkMesh=std::move(mesh);break;
        case Target::HudChartFoam: g_hudChartFoamMesh=std::move(mesh);break;
        case Target::ItemPickup: g_itemPickupMesh=std::move(mesh);break;
        case Target::FoodPickup: g_foodPickupMesh=std::move(mesh);break;
        case Target::TradeGoodPickup: g_tradeGoodPickupMesh=std::move(mesh);break;
        case Target::Crab: g_crabMesh=std::move(mesh);break;
        case Target::Seabird: g_seabirdMesh=std::move(mesh);break;
        case Target::Primitive: g_primitiveMesh=std::move(mesh);break;
        case Target::PrimitiveHostile: g_primitiveHostileMesh=std::move(mesh);break;
        case Target::MoonPhase: g_moonPhaseMeshes[index]=std::move(mesh);break;
        case Target::WindVisualStroke: g_windVisualStrokeMeshes[index]=std::move(mesh);break;
        }
    }
    void PublishHuman(Target target,std::size_t index,HumanResult&& meshes)
    {
        switch(target) {
        case Target::CrewCubeRig:g_crewCubeRigMeshes[index]=std::move(meshes);return;
        case Target::RecruitCubeRig:g_recruitCubeRigMeshes[index]=std::move(meshes);return;
        default:throw std::runtime_error("Invalid original Part3 DX11 full human array assignment.");
        }
    }
    void PublishRain(Result mesh){Publish(Target::WeatherRain,0,0,std::move(mesh));}
    void PublishRainRipple(PirateRender::PreparedRenderMeshCpu<CpuMesh>&& mesh){Publish(Target::WeatherRainRipple,0,0,CreatePreparedRenderMesh(std::move(mesh)));}
    void PublishWind(std::size_t index,PirateRender::PreparedRenderMeshCpu<CpuMesh>&& mesh){Publish(Target::WindVisualStroke,index,0,CreatePreparedRenderMesh(std::move(mesh)));}
    void NormalizeSailRuntimeState(){::NormalizeSailRuntimeState();}
    void AliasLandingMarker(){g_landingMarkerMesh=g_lootTierMarkerMeshes[0];}
    void RecordOriginalSharedBookkeeping(ShipHullClass hull){g_sharedSceneAssetsReady=true;g_sharedSceneAssetsHullClass=hull;}
};
}
