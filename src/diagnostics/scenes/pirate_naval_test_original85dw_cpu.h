#pragma once
void SetDebugWeatherPreset(int preset);
// Game TU only: COMPLETE original Prepare/Start, every value and original order.
// Backend owns only the original Generate/collision/window callbacks. This is
// CPU recipe, never a native resource/adoption/first-Frame permission.
namespace PirateNavalTestOriginal85dwCpu
{
template<class Backend>
void PrepareNavalTestWorld(Backend& backend)
{
    ShipAudio::Silence();
    for (int i = 0; i < static_cast<int>(g_audio.explosionSfxChannels.size()); ++i) CloseExplosionSfxChannel(i);
    SanitizeNavalTestConfig(g_navalTestConfig);
    g_navalTestRunConfig = g_navalTestConfig;
    g_navalBoardingNextDiagnostic = 0;
    char setupDetail[384];
    std::snprintf(setupDetail, sizeof(setupDetail),
        "revision=boarding-test-20260924 entry=NAVAL_TEST guide=%d crew=%d enemies=%d guards=%d playerCannons=%d enemyCannons=%d distance=%d seed=%d god=%d infinite=%d",
        g_navalBoardingCheckGuide, g_navalTestRunConfig.crewCount, g_navalTestRunConfig.enemyCount,
        g_navalTestRunConfig.enemyGuards, g_navalTestRunConfig.cannonPairs, g_navalTestRunConfig.enemyCannons,
        g_navalTestRunConfig.distance, g_navalTestRunConfig.seed, g_navalTestRunConfig.invulnerable, g_navalTestRunConfig.infiniteSupplies);
    WriteRuntimeDiagnostic("naval_test_start", setupDetail);
    // Set isolation before any reset/build work. GenerateWorld never loads a save.
    g_navalTestActive = true;
    g_navalTestFinished = false;
    ResetNavalDirector();
    const auto revision = g_game.weatherRevision;
    backend.GenerateWorld(static_cast<uint32_t>(g_navalTestRunConfig.seed));
    g_game.weatherRevision = revision + 1;
    g_game.flow = GameFlow::NavalTestSetup;
    g_loadedWorldIslandInteractions = -1;
    g_game.onboarding.phase = OnboardingPhase::ContractReady;
    g_game.onboarding.objectiveFlags = OnboardingOpeningPlayed | OnboardingTrainingCompleted |
        OnboardingTrainingSkipped | OnboardingNoticeBoardRead;
    g_game.shipStations.clear();
    g_game.nextShipStationId = 1;
    g_game.crew.sailors = g_navalTestRunConfig.crewCount;
    g_game.crew.gunners = 0;
    g_game.crewFollowMode = false;
    g_game.crewBehaviorState = CrewBehaviorState::FreeAction;
    g_game.crewCommand = CrewCommand::Hold;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        CrewMember& crew = g_game.crewMembers[static_cast<size_t>(i)];
        CrewWorkPriority role = CrewWorkPriority::Auto;
        if (g_navalTestRunConfig.crewRoles == 1 ||
            (g_navalTestRunConfig.crewRoles == 0 && (i == 1 || i == 2))) role = CrewWorkPriority::Cannon;
        else if (g_navalTestRunConfig.crewRoles == 0 && i == 3) role = CrewWorkPriority::Repair;
        crew = CrewMember{};
        NameCrewMember(crew, i + g_navalTestRunConfig.seed, role);
        crew.workPriority = role;
        crew.followCombat = false;
        crew.health = std::max(1, crew.maxHealth * g_navalTestRunConfig.crewHealth / 100);
        crew.skills[static_cast<size_t>(SkillIndex(SkillKind::Repair))] = 1;
        g_game.deckCrewPositions[static_cast<size_t>(i)] = NavalTestDeckPoint(
            i % 2 == 0 ? -0.70f : 0.70f, -0.6f + static_cast<float>(i / 2) * 0.7f);
        g_game.deckCrewAreas[static_cast<size_t>(i)] = ShipArea::Deck;
        if (role == CrewWorkPriority::Cannon) ++g_game.crew.gunners;
    }
    for (int pair = 0; pair < g_navalTestRunConfig.cannonPairs; ++pair)
    {
        for (int side : {-1, 1})
        {
            ShipStation cannon;
            cannon.stableId = g_game.nextShipStationId++;
            cannon.kind = ShipStationKind::Cannon;
            cannon.builtIn = true;
            cannon.cannonLoaded = OwnShipIsWarship();
            cannon.position = OwnShipIsWarship() ? NavalPlayerCannonMount(pair*2+(side>0 ? 1 : 0)) :
                NavalTestDeckPoint(static_cast<float>(side) * 1.65f,static_cast<float>(pair) * 1.5f);
            cannon.yaw = static_cast<float>(side) * XM_PIDIV2;
            g_game.shipStations.push_back(cannon);
        }
    }
    RefreshMountedCannons();
    g_game.ship.hull = std::max(1, MaxHull() * g_navalTestRunConfig.hull / 100);
    for (int spot = 0; spot < g_navalTestRunConfig.initialBreaches; ++spot)
    {
        g_game.shipBreaches[static_cast<size_t>(spot)] = true;
        ++g_game.shipRepairRevision[static_cast<size_t>(spot)];
    }
    g_game.ship.roundShot = g_game.ship.chainShot = g_game.ship.grapeShot = g_navalTestRunConfig.ammunition;
    g_game.shipMaterials = g_navalTestRunConfig.materials;
    g_game.ship.food = 30;
    g_game.ship.rum = 10;
    g_game.shipAnchorDeployed = false;
    g_game.shipAnchorDrop = 0.0f;
    // Stay inside the sailing boundary; maximize clearance from generated islands.
    const float worldLimit = static_cast<float>(kWorldGridRadius) * kWorldGridStep;
    const float limit = worldLimit - 250.0f;
    float bestClearance = -1.0f;
    for (int z = -8; z <= 8; ++z)
    {
        for (int x = -8; x <= 8; ++x)
        {
            const XMFLOAT3 candidate{limit * static_cast<float>(x) / 8.0f, 0.0f,
                limit * static_cast<float>(z) / 8.0f};
            float clearance = worldLimit;
            for (const Island& island : g_game.islands)
                clearance = std::min(clearance, Length2D(candidate, island.position) - island.radius);
            if (clearance > bestClearance)
            {
                bestClearance = clearance;
                g_game.shipPosition = candidate;
            }
        }
    }
    g_game.shipYaw = static_cast<float>(g_navalTestRunConfig.heading) * XM_PIDIV2;
    StopShipMotion();
    SyncShipGridFromWorldPosition();
    ConfigureActionTestInventory();
    g_game.playerEquipment.clothing = kPlainShirtItemIndex;
    if (g_navalTestRunConfig.loadout != 2)
    {
        const int melee = g_navalTestRunConfig.loadout == 0 ? kSaberItemIndex : kDaggerItemIndex;
        g_game.heldItemSlots[0] = {HeldItemSlotKind::EquippedItem, melee, DefaultItemCharges(melee)};
        g_game.heldItemSlots[1] = {HeldItemSlotKind::EquippedItem, kPistolItemIndex, DefaultItemCharges(kPistolItemIndex)};
    }
    // Recording kit: every existing throwable is immediately selectable, with
    // legal full stacks in hand and three more stacks per type in the backpack.
    constexpr int bombs[]{kGrenadoItemIndex,kFirePotItemIndex,kPowderFlaskItemIndex,
        kFireBottleItemIndex,kLightningBottleItemIndex};
    for (int i=0;i<static_cast<int>(std::size(bombs));++i)
    {
        g_game.heldItemSlots[static_cast<size_t>(i+2)] =
            {HeldItemSlotKind::EquippedItem,bombs[i],kThrowableStackLimit};
        for (int reserve=0;reserve<3;++reserve)
            AddInventoryItem(bombs[i],kThrowableStackLimit);
    }
    if (g_navalTestRunConfig.loadout==2)
    {
        // The no-sword/no-pistol preset still fills all nine recording cells.
        g_game.heldItemSlots[0]={HeldItemSlotKind::EquippedItem,kGrenadoItemIndex,kThrowableStackLimit};
        g_game.heldItemSlots[1]={HeldItemSlotKind::EquippedItem,kFireBottleItemIndex,kThrowableStackLimit};
    }
    g_game.heldItemSlots[7]={HeldItemSlotKind::EquippedItem,kHealthPotionItemIndex,DefaultItemCharges(kHealthPotionItemIndex)};
    g_game.heldItemSlots[8]={HeldItemSlotKind::EquippedItem,kAmmoItemIndex,kAmmoStackLimit};
    for (int reserve=0;reserve<3;++reserve)
    {
        AddInventoryItem(kHealthPotionItemIndex,DefaultItemCharges(kHealthPotionItemIndex));
        AddInventoryItem(kAmmoItemIndex,kAmmoStackLimit);
    }
    g_game.playerEquipment.grapple = kTierFourGrappleItemIndex;
    SyncPlayerEquipmentFromHeldItem();
    g_game.playerMaxHealth = PlayerMaxHealth();
    g_game.playerHealth = std::max(1, g_game.playerMaxHealth * g_navalTestRunConfig.playerHealth / 100);
    const int weather = g_navalTestRunConfig.weather;
    g_game.debugWeatherPreset = weather;
    g_game.debugWeatherPresetWeights.fill(0.0f);
    g_game.debugWeatherPresetWeights[static_cast<size_t>(weather)] = 1.0f;
    g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha = 1.0f;
    g_game.weatherPresetUsesVoyageClock = weather == 1;
    g_game.gameTimeSeconds = g_game.weatherPresetUsesVoyageClock || weather == 0
        ? kVoyageStartClockSeconds : DebugWeatherPresetCycle(weather) * kWeatherDayCycleSeconds;
    g_game.targetWeatherBlend = TargetWeatherBlobBlend();
    g_game.currentWeatherBlend = g_game.targetWeatherBlend;
    g_game.windDirection = OceanWindDirection(GameClockSeconds());
    g_game.windStrength = Clamp01(g_game.currentWeatherBlend.wind);
    InvalidateOriginalFftOcean();
    if (weather >= 10 && weather <= 12)
        SetDebugWeatherPreset(weather);
    g_game.cameraDesiredInitialized = false;
    ResetGameKeys();
}

template<class Backend>
void StartPreparedNavalTest(Backend& backend)
{
    ShipEncounterSpec spec;
    spec.seed = static_cast<uint32_t>(g_navalTestRunConfig.seed);
    spec.tier = g_navalTestRunConfig.enemyTier;
    spec.enemyCount = std::max(1, g_navalTestRunConfig.enemyCount);
    spec.openingDistance = static_cast<float>(g_navalTestRunConfig.distance);
    spec.forced = true;
    g_game.seaEncounter.pending = spec;
    g_game.flow = GameFlow::Playing;
    backend.StartPendingShipEncounter(ShipBattlePhase::Combat);
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(i)];
        if (i >= g_navalTestRunConfig.enemyCount) { enemy = {}; continue; }
        const float side = (g_navalTestRunConfig.side == 0 ? -1.0f : 1.0f) * (i == 0 ? 1.0f : -1.0f);
        enemy.hullKind = g_navalTestRunConfig.enemyShipKind ? ShipHullKind::Warship : ShipHullKind::Adventurer;
        enemy.side = side < 0.0f ? BroadsideSide::Port : BroadsideSide::Starboard;
        enemy.tactic = static_cast<EnemyShipTactic>(g_navalTestRunConfig.enemyTactic);
        enemy.cannons = g_navalTestRunConfig.enemyCannons >= 0 ? g_navalTestRunConfig.enemyCannons :
            (((g_navalTestRunConfig.seed + i) & 1) == 0 ? 0 : std::clamp(enemy.tier, 1, 4));
        enemy.hull = std::max(1, enemy.maxHull * g_navalTestRunConfig.enemyHull / 100);
        enemy.rigging = enemy.maxRigging * static_cast<float>(g_navalTestRunConfig.enemyRigging) / 100.0f;
        enemy.position = {side * spec.openingDistance * 0.8f, 0.0f, spec.openingDistance * 0.6f};
        enemy.worldPosition = ShipLocalToWorld(enemy.position, g_game.shipPosition, g_game.shipYaw);
        enemy.worldPosition.y = 0.0f;
        enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
        enemy.yaw = g_game.shipYaw + (side < 0.0f ? XM_PIDIV2 : -XM_PIDIV2);
    }
    g_game.enemyShipCount = g_navalTestRunConfig.enemyCount;
    SyncPrimaryEnemyShipFields();
    g_game.playerRigging = g_game.playerMaxRigging * static_cast<float>(g_navalTestRunConfig.rigging) / 100.0f;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.captainLocal = g_navalTestRunConfig.spawn == 0 ? NavalTestDeckPoint(0.85f, 2.5f) : ShipHelmLocalPosition();
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
    g_game.captainY = g_game.captainPosition.y;
    g_game.captainYaw = g_game.shipYaw;
    g_game.firstPerson = true;
    g_game.camera.yaw = g_game.shipYaw;
    g_game.camera.pitch = -0.08f;
    g_game.cameraDesiredInitialized = false;
    backend.RebuildShipDeckColliders();
    backend.AddWorldShipDeckColliders();
    ResetNavalCrewTasks();
    // Preserve the authored support in both the actor and its grounding cache.
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount()) continue;
        float height = unit.navalDeckLocal.y;
        if (FixedShipLocalSupport(unit.navalDeckLocal, (OwnShipIsWarship() ? 5.8f : 2.0f) * kFixedShipAssetScale, height)) unit.navalDeckLocal.y = height;
        PublishNavalActorPose(unit);
        g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = unit.navalDeckLocal;
    }
    // Optional manual recovery setup: keep the first crew at their stations,
    // place the final N swimmers outside opposite sides of the real hull.
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewIndex < ActiveCrewCount() - g_navalTestRunConfig.overboardCrew ||
            unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount()) continue;
        const int side = unit.crewIndex % 2 ? 1 : -1;
        const XMFLOAT3 local{side * (ShipHullWaterlineHalfWidth(g_ownShipHullKind) + 1.0f), 0.0f,
            -1.0f + static_cast<float>(unit.crewIndex % 3) * 0.65f};
        unit.position = NavalTransformPoint(local, NavalLadderShipMatrix(0));
        unit.position.y = PlayerWaterSurfaceY(unit.position) + kSwimSurfaceOffset;
        DetachNavalActorToWater(unit);
    }
    SpawnNavalDeckGuards();
    if (g_navalTestRunConfig.spawn == 2 && g_navalTestRunConfig.enemyCount > 0)
    {
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[0];
        XMFLOAT3 local = FixedShipPoint({0.85f,1.6f,2.5f});
        ShipHullLocalSupport(enemy.hullKind,local,5.8f*kFixedShipAssetScale,local.y);
        g_game.captainPosition = NavalTransformPoint(local, NavalEnemyWorldMatrix(enemy));
        g_game.captainY = g_game.captainPosition.y;
        g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
        g_game.captainYaw = g_game.camera.yaw = enemy.yaw;
    }
    UpdateNavalCaptainLocation();
    ResetGameKeys();
    backend.CapturePointer(true);
    LogMessage(L"Battle stations: crew man cannons and guard the deck. Esc: restart / setup.");
    if (g_navalBoardingCheckGuide)
        LogMessage(L"Boarding check: hold C, choose BOARD SHIP, release C. Keep the gangway clear. WITHDRAW recalls crew.");
    backend.SetWindowTitle();
}
}

