#pragma once

// Explicit opt-in, isolated naval test only. Checks the real command/actor/
// mooring adapters after assets load; never reads or writes a voyage save.
bool NavalConnectionLabRequested()
{
    wchar_t value[8]{};
    return GetEnvironmentVariableW(L"PIRATEDX_NAVAL_CONNECTION_LAB", value, 8) == 1 && value[0] == L'1';
}
bool g_navalConnectionLabHeld = false;

void RunNavalConnectionRuntimeChecks()
{
    if (!NavalConnectionLabRequested()) return;
    if (!g_navalTestActive) throw std::runtime_error("Naval connection lab requires isolated session");
    std::ofstream log("naval_connection_runtime_checks.tsv", std::ios::trunc);
    const auto require = [&log](bool condition, const char* name)
    {
        log << name << '\t' << (condition ? "PASS" : "FAIL") << '\n';
        log.flush();
        if (!condition) throw std::runtime_error(std::string("Naval connection runtime check: ") + name);
    };
    // Exercise the real normal encounter initializer in this fresh, private
    // process fixture. No frame/input/save runs between changing these flags.
    // Restore isolation before any assertion can throw or the event loop resumes.
    g_game.shipBattleActive = false;
    g_game.playerRigging = 37.0f;
    g_game.playerFlooding = 0.35f;
    g_game.portBroadside.reload = 1.75f;
    g_game.starboardBroadside.reload = 2.25f;
    const int initialRoster = g_game.crew.sailors;
    const auto initialCrewCommand = g_game.crewCommand;
    g_game.crewCommand = CrewCommand::Follow;
    g_game.crew.sailors = 3;
    g_game.crewMembers[0] = CrewMember{};
    g_game.crewMembers[0].aboardShip = true;
    g_game.crewMembers[1] = CrewMember{};
    g_game.crewMembers[1].aboardShip = false;
    g_game.crewMembers[2] = CrewMember{};
    g_game.crewMembers[2].aboardShip = true;
    g_game.deckCrewPositions[2] = FixedShipPoint({0.8f, 3.5f, -4.8f});
    const auto serialBefore = g_game.seaEncounter.encounterSerial;
    g_navalTestActive = false;
    try
    {
        StartPendingShipEncounter(ShipBattlePhase::Sighting);
        require(g_navalVoyageActive && g_formalNavalEncounterId == serialBefore + 1 &&
            !g_formalNavalGuardsSpawned && g_game.footUnits.size() == 2 &&
            !g_game.crewMembers[1].aboardShip, "formal_sighting_owns_only_present_crew_without_hostile_guards");
        log << "formal_crew_support_position\t" << g_game.footUnits[0].navalDeckLocal.x << ','
            << g_game.footUnits[0].navalDeckLocal.y << ',' << g_game.footUnits[0].navalDeckLocal.z << '\n';
        require(NavalCrewOwnsMovement(g_game.footUnits[0]), "formal_jobs_accept_default_follow_command");
        require(g_game.footUnits[1].navalDeckLocal.y > 2.0f * kFixedShipAssetScale &&
            NavalCrewOwnsMovement(g_game.footUnits[1]), "formal_upper_deck_support_is_not_flattened");
        const auto localBefore = g_game.footUnits[0].navalDeckLocal;
        PrepareWorldIslandInteractions(-1);
        require(g_game.footUnits.size() == 2, "island_stream_switch_cannot_clear_live_naval_actors");
        AdvanceShipEncounterPhase(ShipBattlePhase::Preparation);
        require(g_game.footUnits.size() == 2 && !g_formalNavalGuardsSpawned &&
            Length3D(Sub3D(localBefore, g_game.footUnits[0].navalDeckLocal)) < 0.0001f,
            "preparation_does_not_recreate_or_move_crew");
        AdvanceShipEncounterPhase(ShipBattlePhase::Combat);
        const auto battleActorCount = g_game.footUnits.size();
        BeginFormalNavalSession();
        EnsureFormalNavalCombatActors();
        require(g_formalNavalGuardsSpawned && battleActorCount > 2 &&
            g_game.footUnits.size() == battleActorCount && g_game.seaEncounter.encounterSerial == serialBefore + 1,
            "formal_combat_spawns_guards_once_without_second_encounter_id");
        for (auto& ship : g_game.enemyShips) if (ship.active) ship.surrendered = true;
        for (auto& unit : g_game.footUnits) if (unit.team == UnitTeam::Enemy) unit.hostile = false;
        g_game.mode = PlayerMode::DeckWalk;
        g_game.captainPosition = NavalTransformPoint(NavalTestDeckPoint(0.85f, 2.5f),
            NavalEnemyWorldMatrix(g_game.enemyShips[0]));
        g_game.captainY = g_game.captainPosition.y;
        g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
        g_game.jumpVelocity = 0.0f;
        UpdateNavalCaptainLocation();
        const auto captainBefore = g_game.captainPosition;
        BeginShipBattleVictory();
        require(g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice &&
            g_game.footUnits.size() == battleActorCount &&
            Length3D(Sub3D(captainBefore, g_game.captainPosition)) < 0.0001f && !IsShipBattleChoiceOpen(),
            "victory_preserves_scene_and_requires_physical_return");
        const int goldBeforeReturn = g_game.ship.gold;
        ResolveShipBattleReward(ShipBattleReward::Loot);
        require(!EndShipBattleToMap(L"lab must remain aboard enemy") &&
            g_game.ship.gold == goldBeforeReturn && g_navalVoyageActive,
            "off_ship_exit_and_early_reward_are_rejected");
        g_game.mode = PlayerMode::ShipSteering;
        g_game.captainLocal = ShipHelmLocalPosition();
        g_game.captainPosition = CaptainWorldPositionFromShipLocal();
        g_game.captainY = g_game.captainPosition.y;
        UpdateNavalCaptainLocation();
        g_navalConnection = {};
        require(IsShipBattleChoiceOpen(), "returned_and_disconnected_opens_settlement");
        const int winsBefore = g_game.ordinaryShipVictories;
        ResolveShipBattleReward(ShipBattleReward::Loot);
        const int goldAfter = g_game.ship.gold;
        ResolveShipBattleReward(ShipBattleReward::Loot);
        require(!g_navalVoyageActive && !IsShipBattleActive() &&
            g_game.ordinaryShipVictories == winsBefore + 1 && g_game.ship.gold == goldAfter &&
            g_navalDeckNodes.empty() && g_navalConnection.phase == NavalConnectionPhase::None,
            "settlement_once_then_clears_session_transients");
        StartPendingShipEncounter(ShipBattlePhase::Combat);
        g_navalConnection.enemy = 0;
        g_navalConnection.phase = NavalConnectionPhase::Open;
        g_navalBoarding.active = true;
        g_navalWheel.open = true;
        g_game.shipBattleScuttling = true;
        const int afloatHull = g_game.ship.hull;
        g_game.ship.hull = 0;
        g_game.playerHealth = 0;
        require(!EndShipBattleToMap(L"lab sinking", true) && g_navalVoyageActive &&
            g_navalBoarding.active && g_game.shipBattleScuttling,
            "sinking_rejects_recovery_without_clearing_settlement_latch");
        g_game.ship.hull = afloatHull;
        require(EndShipBattleToMap(L"lab captain rescue", true) && !g_navalVoyageActive &&
            !g_navalBoarding.active && !g_navalWheel.open &&
            g_navalConnection.phase == NavalConnectionPhase::None && !g_game.playerClimbingShipLadder,
            "captain_rescue_clears_connection_boarding_and_wheel");
        g_game.playerHealth = g_game.playerMaxHealth;
    }
    catch (...) { g_navalTestActive = true; throw; }
    g_navalTestActive = true;
    require(g_game.playerRigging == 37.0f && g_game.playerFlooding == 0.35f,
        "formal_encounter_preserves_rigging_and_flooding");
    require(g_game.portBroadside.reload == 1.75f && g_game.starboardBroadside.reload == 2.25f,
        "formal_encounter_preserves_broadside_reload");
    ClearFormalNavalSession();
    g_game.crew.sailors = initialRoster;
    g_game.crewCommand = initialCrewCommand;
    g_game.shipBattleActive = false;
    StartPreparedNavalTest();
    g_game.shipBattlePhase = ShipBattlePhase::Combat;
    g_game.playerFlooding = 0.0f;
    g_game.footUnits.clear();
    g_game.shipVelocity = {};
    g_game.shipSpeed = g_game.shipAngularVelocity = 0.0f;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.jumpVelocity = 0.0f;
    ShipBattleEnemyShip& enemy = g_game.enemyShips[0];
    enemy.worldVelocity = enemy.velocity = {};
    enemy.angularVelocity = 0.0f;
    enemy.yaw = g_game.shipYaw;
    const XMFLOAT3 right = ShipRight(enemy.yaw);
    enemy.worldPosition = {g_game.shipPosition.x + right.x * NavalConnectionSeparation(), 0.0f,
        g_game.shipPosition.z + right.z * NavalConnectionSeparation()};
    enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
    g_navalConnection = {};
    g_navalConnection.enemy = 0;
    g_navalConnection.side = 1.0f;
    g_navalConnection.phase = NavalConnectionPhase::Open;
    g_navalConnection.progress = 1.0f;
    XMFLOAT3 a, b;
    NavalConnectionEnds(a, b);
    g_navalConnection.restLength = Length2D(a, b);
    XMFLOAT3 station = NavalConnectionDeckPoint(false);
    station.x -= g_navalConnection.side * 0.40f;
    station.z -= 0.80f * kFixedShipAssetScale;
    FixedShipLocalSupport(station, station.y + 0.2f, station.y);
    g_game.captainPosition = NavalTransformPoint(station, ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw));
    g_game.captainY = g_game.captainPosition.y;
    g_game.captainLocal = station;
    UpdateNavalCaptainLocation();
    require(NavalCaptainAtLines(), "captain_real_deck_support_at_lines");
    require(NavalConnectionCanCastOff(), "empty_gangway_can_release");

    FootUnit boarder;
    boarder.team = UnitTeam::Enemy;
    boarder.alive = true;
    boarder.health = 10;
    boarder.navalHomeShip = 1;
    boarder.navalFrameShip = -2;
    boarder.navalGangwayCrossing = true;
    boarder.position = NavalGangwayPoint(0.5f, 0.0f);
    g_game.footUnits.push_back(boarder);
    require(!NavalConnectionCanCastOff(), "living_enemy_on_bridge_blocks_release");
    g_game.footUnits[0].alive = false;
    g_game.footUnits[0].health = 0;
    require(NavalConnectionCanCastOff(), "dead_enemy_stale_crossing_does_not_lock_release");
    g_game.footUnits.clear();

    require(IssueNavalOrder(3, -1), "withdraw_at_lines_accepted");
    require(g_navalConnection.captainCastOff, "captain_claimed_castoff");
    g_game.playerMeleeActive = true;
    UpdateNavalConnection(0.05f);
    require(g_navalConnection.phase == NavalConnectionPhase::Open, "melee_interrupt_keeps_bridge_open");
    g_game.playerMeleeActive = false;
    g_game.playerHitReactionTimer = 0.5f;
    UpdateNavalConnection(0.05f);
    require(g_navalConnection.phase == NavalConnectionPhase::Open, "hit_reaction_interrupts_manual_work");
    g_game.playerHitReactionTimer = 0.0f;
    UpdateNavalConnection(0.05f);
    require(g_navalConnection.phase == NavalConnectionPhase::Releasing, "captain_starts_real_mooring_adapter");
    require(!IssueNavalOrder(1, 0), "board_during_retraction_rejected");
    const float before = g_navalConnection.progress;
    g_game.playerRangedAiming = true;
    UpdateNavalConnection(0.05f);
    require(g_navalConnection.progress == before, "aiming_pauses_retraction");
    g_game.playerRangedAiming = false;
    for (int i = 0; i < 30; ++i) UpdateNavalConnection(0.05f);
    require(g_navalConnection.phase == NavalConnectionPhase::None, "manual_castoff_completes_without_crew");
    require(g_navalTestActive, "test_isolation_retained");

    // Leave the actual two-ship geometry visible for the prescribed screenshot.
    g_navalConnection.enemy = 0;
    g_navalConnection.side = 1.0f;
    g_navalConnection.phase = NavalConnectionPhase::Open;
    g_navalConnection.progress = 1.0f;
    g_navalConnection.restLength = Length2D(a, b);
    // Validate the shared connection/actor capability without inheriting any
    // test-only configuration. Formal voyage main-loop activation is a later
    // handoff; this synchronous fixture does not claim a playable voyage.
    g_navalVoyageActive = true;
    g_navalTestActive = false;
    const bool formalAtLines = NavalCaptainAtLines();
    const bool formalCanRelease = NavalConnectionCanCastOff();
    const bool formalOrderAccepted = IssueNavalOrder(3, -1);
    UpdateNavalConnection(0.05f);
    const bool formalReleasing = g_navalConnection.phase == NavalConnectionPhase::Releasing;
    g_navalTestActive = true;
    g_navalVoyageActive = false;
    require(formalAtLines && formalCanRelease && formalOrderAccepted && formalReleasing,
        "shared_connection_adapter_without_laboratory_flag");

    // The real lethal-damage entry point now creates a permanent casualty.
    // These checks are retained for the user's isolated lab; Codex does not run it.
    const int rosterBefore = g_game.crew.sailors;
    const bool battleBefore = g_game.shipBattleActive;
    g_game.crew.sailors = 1;
    g_game.crewMembers[0] = CrewMember{};
    g_game.crewMembers[0].health = 1;
    g_game.crewMembers[0].statPoints = 1;
    g_game.crewEquipment[0].melee = kDaggerItemIndex;
    const size_t lootBefore = g_game.lootContainers.size();
    FootUnit patient;
    patient.team = UnitTeam::Ally;
    patient.crewIndex = 0;
    patient.alive = true;
    patient.health = 1;
    patient.navalHomeShip = 0;
    patient.navalFrameShip = -2;
    patient.navalGangwayCrossing = true;
    patient.position = NavalGangwayPoint(0.5f, 0.0f);
    g_game.footUnits.push_back(patient);
    DamageFootUnit(0, 10000, g_game.captainPosition, 0.0f);
    require(!g_game.footUnits[0].alive && g_game.footUnits[0].health == 0 &&
        g_game.footUnits[0].crewLifeState == CrewCombatLifeState::Dead,
        "lethal_naval_damage_is_permanent");
    require(!g_game.footUnits[0].navalGangwayCrossing &&
        g_game.footUnits[0].bleedoutRemaining == 0 && !BeginPlayerCrewRescue(0),
        "dead_crew_has_no_crossing_bleedout_or_rescue");
    const size_t lootAfter = g_game.lootContainers.size();
    require(lootAfter == lootBefore + 1, "crew_corpse_loot_once");
    MakeCrewDeathPermanent(g_game.footUnits[0], nullptr);
    require(g_game.lootContainers.size() == lootAfter, "repeated_death_has_no_duplicate_loot");
    AddCrewStatPoint(0, 1);
    UpdatePassiveRecovery(31.0f);
    require(g_game.crewMembers[0].health == 0 && g_game.crewMembers[0].statPoints == 1,
        "stats_and_passive_recovery_cannot_revive_dead_crew");
    require(ResolveNavalCrewForRecovery(), "captain_recovery_finalizes_dead_crew");
    require(g_game.crew.sailors == 0 && g_game.footUnits.empty(), "dead_crew_removed_before_scene_return");
    const int hullBefore = g_game.ship.hull;
    g_game.ship.hull = 0;
    require(!ResolveNavalCrewForRecovery() && g_game.ship.hull == 0,
        "ship_sinking_rejects_crew_recovery_exit");
    g_game.ship.hull = hullBefore;
    g_game.crew.sailors = rosterBefore;
    g_game.footUnits.clear();
    // Formal ownership uses the same real mounts without laboratory supplies.
    // Keep assertions inside the isolated process and restore the lab flag on error.
    const auto stationsBefore = g_game.shipStations;
    const auto nextStationBefore = g_game.nextShipStationId;
    const auto connectionBefore = g_navalConnection;
    const int goldBefore = g_game.ship.gold;
    const int roundBefore = g_game.ship.roundShot;
    const int chainBefore = g_game.ship.chainShot;
    const int grapeBefore = g_game.ship.grapeShot;
    g_navalConnection = {};
    g_game.shipBattleActive = false;
    g_game.shipStations.clear();
    RefreshMountedCannons();
    g_navalTestActive = false;
    try
    {
        require(MountedCannonCount() == 0 && CanInstallNavalCannon() == NavalCannonInstallResult::Ready,
            "formal_empty_ship_has_no_free_cannons");
        for (int gun = 0; gun < 4; ++gun)
        {
            require(TryInstallNavalCannon() == NavalCannonInstallResult::Installed &&
                MountedCannonCount() == gun + 1 && NavalCannonStationSlot(g_game.shipStations.back()) == gun,
                "formal_install_uses_next_physical_mount");
        }
        const auto nextFull = g_game.nextShipStationId;
        require(TryInstallNavalCannon() == NavalCannonInstallResult::Full &&
            g_game.nextShipStationId == nextFull && MountedCannonCount() == 4 &&
            MountedCannonCountForSide(BroadsideSide::Port) == 2 &&
            MountedCannonCountForSide(BroadsideSide::Starboard) == 2,
            "full_ship_rejects_fifth_gun_without_mutation");
        require(g_game.ship.gold == goldBefore && g_game.ship.roundShot == roundBefore &&
            g_game.ship.chainShot == chainBefore && g_game.ship.grapeShot == grapeBefore,
            "install_does_not_pay_reward_repair_or_supply_ammo");
        g_game.shipBuildSelected = true;
        g_game.shipBuildPosition = g_game.shipStations[0].position;
        require(SelectedShipChestIndex() == -1, "chest_dismantle_cannot_select_a_cannon");
        g_game.shipBuildSelected = false;
        g_game.shipBattleActive = true;
        require(TryInstallNavalCannon() == NavalCannonInstallResult::Unsafe,
            "combat_install_is_rejected");
        g_game.shipBattleActive = false;
        ShipStation invalid = g_game.shipStations[0];
        invalid.yaw += 0.2f;
        require(NavalCannonStationSlot(invalid) == -1, "save_validator_rejects_relocated_mount");
    }
    catch (...) { g_navalTestActive = true; throw; }
    g_navalTestActive = true;
    g_game.shipBattleActive = battleBefore;
    g_game.shipStations = stationsBefore;
    g_game.nextShipStationId = nextStationBefore;
    g_navalConnection = connectionBefore;
    RefreshMountedCannons();
    AddWorldShipDeckColliders();
    log << "ALL_PASS\n";
    g_navalConnection.phase = NavalConnectionPhase::Open;
    g_navalConnection.progress = 1.0f;
    g_navalConnection.releaseRequested = g_navalConnection.captainCastOff = false;
    g_game.camera.yaw = g_game.shipYaw + XM_PIDIV2;
    g_game.camera.pitch = -0.12f;
    g_game.cameraDesiredInitialized = false;
    UpdateFollowCamera(0.016f);
    g_navalConnectionLabHeld = true;
    CaptureMouse(g_renderer.hwnd, false);
    LogMessage(L"NAVAL CONNECTION LAB: runtime checks passed. Isolated frozen fixture; no voyage saves.");
}
