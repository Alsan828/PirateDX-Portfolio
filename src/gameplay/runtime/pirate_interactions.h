#include "gameplay/ui/pirate_interaction_focus_cpu.h"
void AddStartingCrew(int count, CrewWorkPriority workPriority = CrewWorkPriority::Auto);
int ActiveCrewCount();
void MoveCrewMemberAshore(int crewIndex, const XMFLOAT3& nearPosition);
void MoveFollowingCrewAshore(const XMFLOAT3& nearPosition);
void MoveFollowingCrewAboard();
bool IsCrewFollowing();
void SetCrewBehaviorState(CrewBehaviorState state);
void ToggleCrewBehaviorState();
void RebuildCrewCharacterMesh(int crewIndex);
void EnterDeckWalk();
void EnterWorldIslandWalk(int islandIndex);
bool ReturnToWorldShipDeck();
void PrepareWorldIslandInteractions(int islandIndex);
bool IsWorldIslandModelStreamingPending(int islandIndex);
bool IsWorldIslandLandingBlockedByStreaming(int islandIndex);
void EnterIslandScene(int islandIndex);
void EnterShipBattle(int pirateGridIndex);
bool BeginNearestCrewNarrative();
bool BeginCrewNarrative(int crewIndex);
bool BeginMerchantNarrative(int shopIndex);
void ResetNarrativeState();
bool CrewAvailableForNarrative(int crewIndex);
XMFLOAT3 CrewNarrativePosition(int crewIndex);
XMFLOAT3 Sub3D(const XMFLOAT3& a, const XMFLOAT3& b);
bool FindNearestWorldShipBoardingSide(
    float maxDistance,
    int& outSide,
    XMFLOAT3& outSnapWorld,
    XMFLOAT3& outDeckWorld);
void ClearPlayerMeleeAction();

void TryTrain()
{
    const int cost = 10 + (g_game.crew.swordplay + g_game.crew.gunners + g_game.crew.navigation) * 2;
    if (g_game.ship.gold < cost)
    {
        LogMessage(L"Not enough gold to train.");
        PlayUiSfx(UiSfxCue::Error);
        return;
    }
    g_game.ship.gold -= cost;
    if (g_game.crew.gunners <= g_game.crew.navigation && g_game.crew.gunners <= g_game.crew.swordplay)
    {
        ++g_game.crew.gunners;
    }
    else if (g_game.crew.navigation <= g_game.crew.swordplay)
    {
        ++g_game.crew.navigation;
    }
    else
    {
        ++g_game.crew.swordplay;
    }
    ++g_game.crew.morale;
    g_game.ship.infamy += 1;
    g_game.effects.push_back({ShipLocalToWorld({0.0f, 1.15f, 0.0f}, g_game.shipPosition, g_game.shipYaw), Color(0.26f, 0.55f, 0.86f), 0.0f, 0.65f, 1.5f});
    LogMessage(L"Crew trained.");
    PlayUiSfx(UiSfxCue::Coin);
}

int FollowCrewCount()
{
    int count = 0;
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.health > 0)
        {
            ++count;
        }
    }
    return count;
}

bool IsCrewFollowing()
{
    return g_game.crewBehaviorState == CrewBehaviorState::Follow;
}

const char* CrewBehaviorStateName(CrewBehaviorState state)
{
    switch (state)
    {
    case CrewBehaviorState::Follow: return "FOLLOW";
    case CrewBehaviorState::FreeAction:
    default:
        return "FREE";
    }
}

void SetCrewBehaviorState(CrewBehaviorState state)
{
    if (g_game.crewBehaviorState == state)
    {
        return;
    }

    g_game.crewBehaviorState = state;
    g_game.crewFollowMode = state == CrewBehaviorState::Follow;
    g_game.crewCommand = CrewCommand::Follow;
    g_game.crewCommandSquad = CrewCommandSquad::All;
    if (IsCrewFollowing())
    {
        if (IsWorldIslandWalk())
        {
            MoveFollowingCrewAshore(g_game.captainPosition);
        }
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"Crew follow: %d sailors.", FollowCrewCount());
        LogMessage(message);
        return;
    }

    if (IsWorldIslandWalk())
    {
        MoveFollowingCrewAboard();
    }
    LogMessage(L"Crew free action. Sailors return to ship work.");
}

void SetCrewFollowMode(bool active)
{
    SetCrewBehaviorState(active ? CrewBehaviorState::Follow : CrewBehaviorState::FreeAction);
}

void ToggleCrewBehaviorState()
{
    SetCrewBehaviorState(IsCrewFollowing() ? CrewBehaviorState::FreeAction : CrewBehaviorState::Follow);
}

void ToggleCrewFollowMode()
{
    ToggleCrewBehaviorState();
}

void CycleCrewCommandSquad()
{
    LogMessage(L"Crew now uses C: follow/free action.");
}

void SetCrewGuardZoneHere()
{
    LogMessage(L"Guard zones removed. C toggles follow/free action.");
}

int AssignBoardingCommandPositions()
{
    g_game.crewCommandSquad = CrewCommandSquad::All;
    g_game.crewCommand = CrewCommand::Follow;
    int assigned = 0;
    const ShipBattleEnemyShip* assault = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex(), g_game);
    const float sideSign = assault ? ShipBattleSideSign(assault->side) : 1.0f;
    const float bridgeZ = assault ? assault->position.z - 0.55f : 0.0f;
    for (FootUnit& unit : g_game.footUnits)
    {
        if (!unit.alive || unit.team != UnitTeam::Ally || !FootUnitMatchesCommandSquad(unit))
        {
            continue;
        }
        unit.commandPosition = {
            sideSign * (5.1f + static_cast<float>(assigned % 3) * 0.48f),
            DeckGroundY(),
            std::clamp(bridgeZ + static_cast<float>(assigned / 3) * 0.42f, -4.8f, 3.0f)};
        ++assigned;
    }
    return assigned;
}

void OrderCrewBoarding()
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        LogMessage(L"No enemy ship close enough to board.");
        return;
    }
    ShipBattleEnemyShip* target = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex());
    if (!target || IsShipBattleEnemySinking(*target) || target->surrendered)
    {
        LogMessage(L"No active boarding target.");
        return;
    }
    const float distance = ShipBattleEnemyDistance(*target);
    const float relativeSpeed = std::sqrt(target->velocity.x * target->velocity.x + target->velocity.z * target->velocity.z);
    if (distance > 8.0f)
    {
        LogMessage(L"Bring the ships within eight metres before grappling.");
        return;
    }
    if (relativeSpeed > 2.0f)
    {
        LogMessage(L"Match speed before throwing the boarding lines.");
        return;
    }

    target->grappleLocked = true;
    target->grappleTimer = 2.6f;
    target->velocity = {0.0f, 0.0f, 0.0f};
    target->position.x = ShipBattleSideSign(target->side) * 6.05f;
    target->position.z = 0.55f;
    g_game.shipBattlePhase = ShipBattlePhase::Boarding;
    SpawnShipBattleCrew();
    const int assigned = AssignBoardingCommandPositions();
    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"Boarding lines secure. %d crew advancing.", assigned);
    LogMessage(message);
}


void TryRepair()
{
    LogMessage(L"Walk to a damaged spot on deck and press E. Repairs use universal supplies.");
}

void CompleteHullRepair(int repairSkill, const XMFLOAT3& spotPosition, bool playerAction)
{
    // Only the active player repair action may use this legacy wrapper.
    // Naval crew use the checked, indexed transaction directly after arrival.
    if (!playerAction || !g_game.playerRepairing) return;
    const int spot=NearestHullDamageSpot(spotPosition,0.10f);
    if (spot != g_game.playerRepairSpot) return;
    if (TryCommitShipHullRepair(spot, repairSkill, g_game.playerRepairRevision)) GainExperience(1.6f);
}

bool TryStartPlayerHullRepair()
{
    if (!IsShipDeckInteraction()) return false;
    const int spot=NearestHullDamageSpot(InteractionPosition(),0.95f);
    if (spot<0) return false;
    if (g_game.playerRepairing) return true;
    if (g_game.shipMaterials<ShipRepairCost(spot))
    { LogMessage(L"Not enough universal supplies to repair this spot."); return true; }
    g_game.playerRepairing=true;
    g_game.playerRepairSpot=spot;
    g_game.playerRepairRevision=g_game.shipRepairRevision[static_cast<size_t>(spot)];
    g_game.playerRepairTimer=0.0f;
    g_game.playerRepairDuration=std::max(1.2f,2.5f-0.08f*PlayerSkillLevel(SkillKind::Repair));
    LogMessage(spot>=2 ? L"Repairing a bottom breach through the deck access. Stay nearby." : L"Repairing the deck. Stay nearby.");
    return true;
}

bool IsAtCaptainCabin()
{
    return CabinMenuAtEntrance();
}

bool IsAtShipHelm()
{
    if (!IsShipDeckInteraction() || g_game.mode != PlayerMode::DeckWalk ||
        g_game.shipArea != ShipArea::Deck)
    {
        return false;
    }
    const XMFLOAT3 helmLocal = ShipHelmLocalPosition();
    const XMFLOAT3 actorPosition = g_game.scene == SceneKind::WorldMap
        ? g_game.captainLocal
        : g_game.captainPosition;
    return Length2D(actorPosition, helmLocal) < 0.48f && std::abs(actorPosition.y-helmLocal.y) < 0.16f;
}

void CaptureMouse(HWND hwnd, bool capture);

void MarkCurrentGridVisited()
{
    SyncShipGridFromWorldPosition();

    const int revealRadius = std::max(1, g_game.mapRevealRadius);
    for (int dz = -revealRadius; dz <= revealRadius; ++dz)
    {
        for (int dx = -revealRadius; dx <= revealRadius; ++dx)
        {
            if (dx * dx + dz * dz <= revealRadius * revealRadius)
            {
                RevealMapGrid(g_game.mapShipX + dx, g_game.mapShipZ + dz);
            }
        }
    }
    for (Island& island : g_game.islands)
    {
        if (island.gridX == g_game.mapShipX && island.gridZ == g_game.mapShipZ)
        {
            island.visited = true;
            island.charted = true;
        }
        else if (GridDistanceSq(g_game.mapShipX, g_game.mapShipZ, island.gridX, island.gridZ) <= g_game.mapRevealRadius * g_game.mapRevealRadius)
        {
            island.charted = true;
        }
    }
}

void BeginArrivalTransition()
{
    g_game.arrivalTransitionActive = false;
    g_game.arrivalTransitionSceneSwitched = false;
    g_game.arrivalTransitionTimer = 0.0f;
}

void EnterCurrentGridScene()
{
    MarkCurrentGridVisited();
    const int pirateGridIndex = PirateGridIndexAtGrid(g_game.mapShipX, g_game.mapShipZ);
    if (pirateGridIndex >= 0)
    {
        EnterShipBattle(pirateGridIndex);
        return;
    }
    const int islandIndex = IslandIndexAtGrid(g_game.mapShipX, g_game.mapShipZ);
    if (islandIndex >= 0)
    {
        EnterWorldIslandWalk(islandIndex);
        return;
    }
    LogMessage(L"Open sea. Keep sailing.");
}

int FindLandableIsland()
{
    int best = -1;
    float bestDistance = 9999.0f;
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        const Island& island = g_game.islands[i];
        const float distance = Length2D(g_game.shipPosition, island.position);
        if (distance < island.radius + 24.0f && distance < bestDistance)
        {
            best = static_cast<int>(i);
            bestDistance = distance;
        }
    }
    return best;
}

void EnterWorldIslandWalk(int islandIndex)
{
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        LogMessage(L"No island close enough to dock.");
        return;
    }

    if (IslandOmittedForOceanInspection(g_game.islands[static_cast<size_t>(islandIndex)])) return;

    // Keep physical support checks; deferred visual buildings do not bar landing.
    if (IsWorldIslandLandingBlockedByStreaming(islandIndex))
    {
        if (g_game.messageTimer <= 0.0f)
            LogMessage(L"Island ground is still loading. Wait before going ashore.");
        return;
    }

    if (ShipVelocityMagnitude() > kDockingMaxSpeed)
    {
        LogMessage(L"Slow the ship before docking.");
        return;
    }

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    const XMFLOAT3 currentWorldPosition = CaptainWorldPosition();
    float currentGroundY = kWorldIslandFallGroundY;
    if (!WorldIslandSurfaceSupportAt(currentWorldPosition, CaptainCapsule().radius, currentWorldPosition.y + kWorldIslandMaxWalkStepUp, currentGroundY) ||
        std::abs(currentWorldPosition.y - currentGroundY) > 0.08f)
    {
        LogMessage(L"Walk onto the island surface to go ashore.");
        return;
    }

    CancelCabinMenuForTransition();
    island.visited = true;
    island.charted = true;
    g_game.shopOpen = false;
    g_game.inventoryOpen = false;

    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::IslandWalk;
    g_game.shipArea = ShipArea::Deck;
    StopShipMotion();
    g_game.landedIslandIndex = islandIndex;
    g_game.activeWorldIslandIndex = islandIndex;
    g_game.firstPerson = true;
    g_game.projectiles.clear();
    g_game.navalCannonDischarges.clear();
    g_game.effects.clear();
    g_game.explosions.clear();
    g_game.beamWaterPulses.clear();
    g_game.explosionParticles.clear();
    ResetRebuiltShipWake();
    g_game.damageNumbers.clear();
    PrepareWorldIslandInteractions(islandIndex);
    g_game.captainPosition = currentWorldPosition;
    g_game.captainY = g_game.captainPosition.y;
    g_game.jumpVelocity = 0.0f;
    g_game.camera.pitch = -0.04f;
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    LogMessage(L"Docked. Walk ashore.");
}

// Used only after physical deck support or the ladder's top-mount is confirmed.
// Retain nearby island interaction data until the island autoloader unloads it.
// Clearing entities alone leaves its loaded marker valid and prevents reload.
void CompleteWorldShipBoarding(const XMFLOAT3& worldPosition)
{
    CancelCabinMenuForTransition();
    const XMFLOAT3 position = worldPosition; // May alias g_game.captainPosition.
    g_game.shopOpen = false;
    g_game.inventoryOpen = false;
    g_game.lootContainerOpen = false;
    g_game.activeLootContainer = -1;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.firstPerson = true;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_game.captainPosition = position;
    g_game.captainLocal = ShipVisualWorldToLocal(position, g_game.shipPosition, g_game.shipYaw);
    g_game.captainY = position.y; // World-map movement stores world-space height.
    g_game.jumpVelocity = 0.0f;
    if (IsValidWorldIslandIndex(g_game.autoLoadedWorldIslandIndex) &&
        g_loadedWorldIslandInteractions == g_game.autoLoadedWorldIslandIndex)
        RebuildWorldIslandInteractionColliders(g_game.autoLoadedWorldIslandIndex);
    else
    {
        ClearSceneCollision();
        AddWorldShipDeckColliders();
    }
}

bool ReturnToWorldShipDeck()
{
    const XMFLOAT3 currentWorldPosition = CaptainWorldPosition();
    float deckY = kWorldIslandFallGroundY;
    if (!WorldShipDeckSupportGroundY(
            currentWorldPosition,
            CaptainCapsule(),
            currentWorldPosition.y + kWorldIslandMaxWalkStepUp,
            deckY) ||
        std::abs(currentWorldPosition.y - deckY) > 0.08f)
    {
        LogMessage(L"Walk onto the ship deck to board.");
        return false;
    }

    CompleteWorldShipBoarding(currentWorldPosition);
    g_game.camera.pitch = -0.04f;
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    LogMessage(L"Back aboard.");
    return true;
}

void EnterShipSteering()
{
    if (!IsShipDeckInteraction())
    {
        return;
    }
    if (g_game.scene == SceneKind::WorldMap && g_game.mode != PlayerMode::DeckWalk)
    {
        SyncCaptainShipLocalFromWorld(CaptainWorldPosition());
    }
    else if (g_game.scene == SceneKind::ShipDeck)
    {
        g_game.captainLocal = g_game.captainPosition;
        g_game.captainY = g_game.captainLocal.y;
    }
    else if (g_game.scene != SceneKind::WorldMap)
    {
        LogMessage(L"Walk onto the ship deck to steer.");
        return;
    }

    CancelCabinMenuForTransition();
    g_game.shopOpen = false;
    g_game.inventoryOpen = false;

    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::ShipSteering;
    g_game.shipArea = ShipArea::Deck;
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainY = g_game.captainLocal.y;
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
    g_game.firstPerson = false;
    const bool keepLoadedIsland =
        g_game.autoLoadedWorldIslandIndex >= 0 &&
        g_game.autoLoadedWorldIslandIndex == g_loadedWorldIslandInteractions;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    if (!keepLoadedIsland && !NavalRuntimeActive())
    {
        g_loadedWorldIslandInteractions = -1;
        SyncActiveAllyFootUnitsToCrew();
        g_game.footUnits.clear();
        g_game.footShots.clear();
        g_game.scenePickups.clear();
        g_game.sceneBreakableBarrels.clear();
        g_game.lootContainers.clear();
        g_game.lootContainerOpen = false;
        g_game.activeLootContainer = -1;
        g_game.sceneRecruits.clear();
        ClearSceneShops();
    }
    g_game.damageNumbers.clear();
    g_game.pendingRecruitIndex = -1;
    g_game.mapHasSelection = false;
    SyncWorldMapViewToShip();
    g_game.jumpVelocity = 0.0f;
    g_game.camera.pitch = std::min(g_game.camera.pitch, -0.18f);
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    LogMessage(L"At the helm. Open the pack CHART to check waters.");
}

void ConfigureTrainingDummyUnit(FootUnit& dummy, const XMFLOAT3& position)
{
    dummy.team = UnitTeam::Enemy;
    dummy.kind = FootUnitKind::TrainingDummy;
    dummy.position = position;
    dummy.commandPosition = position;
    dummy.yaw = kPi;
    dummy.health = 999999;
    dummy.maxHealth = 999999;
    dummy.morale = 1.0f;
    dummy.reload = 0.0f;
    dummy.meleeCooldown = 0.0f;
    dummy.moving = false;
    dummy.alive = true;
    dummy.hostile = false;
    dummy.aggroOnProximity = false;
    dummy.dropsLoot = false;
}

void EnsureTrainingDummyOnDeck()
{
    if (IsShipBattleActive())
    {
        return;
    }
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.kind == FootUnitKind::TrainingDummy)
        {
            ConfigureTrainingDummyUnit(unit, {0.0f, DeckGroundY(), 0.0f});
            return;
        }
    }

    FootUnit dummy;
    ConfigureTrainingDummyUnit(dummy, {0.0f, DeckGroundY(), 0.0f});
    g_game.footUnits.push_back(dummy);
}

void EnterDeckWalk()
{
    const bool fromWorldHelm = g_game.scene == SceneKind::WorldMap && g_game.mode == PlayerMode::ShipSteering;
    const float previousCameraYaw = g_game.camera.yaw;
    const float previousCameraPitch = g_game.camera.pitch;
    const XMFLOAT3 currentWorldPosition = CaptainWorldPosition();
    if (g_game.scene == SceneKind::WorldMap && g_game.mode != PlayerMode::DeckWalk)
    {
        SyncCaptainShipLocalFromWorld(CaptainWorldPosition());
    }
    else if (g_game.scene == SceneKind::ShipDeck)
    {
        g_game.captainLocal = g_game.captainPosition;
        g_game.captainY = g_game.captainLocal.y;
    }
    else if (g_game.scene != SceneKind::WorldMap)
    {
        LogMessage(L"Walk onto the ship deck to board.");
        return;
    }

    CancelCabinMenuForTransition();
    g_game.shopOpen = false;
    g_game.inventoryOpen = false;

    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.firstPerson = true;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    const bool keepLoadedIsland =
        fromWorldHelm &&
        g_game.autoLoadedWorldIslandIndex >= 0 &&
        g_game.autoLoadedWorldIslandIndex == g_loadedWorldIslandInteractions;
    if (!keepLoadedIsland && !IsShipBattleActive())
    {
        g_loadedWorldIslandInteractions = -1;
        g_game.scenePickups.clear();
        g_game.sceneBreakableBarrels.clear();
        g_game.lootContainers.clear();
        g_game.lootContainerOpen = false;
        g_game.activeLootContainer = -1;
        g_game.sceneRecruits.clear();
        g_game.footUnits.clear();
        g_game.footShots.clear();
        ClearSceneShops();
    }
    g_game.captainPosition = currentWorldPosition;
    g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
    g_game.jumpVelocity = 0.0f;
    g_game.camera.yaw = fromWorldHelm ? previousCameraYaw : 0.0f;
    g_game.camera.pitch = fromWorldHelm ? previousCameraPitch : -0.04f;
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    LogMessage(L"1:1 ship deck entered.");
}

void EnterIslandScene(int islandIndex)
{
    EnterWorldIslandWalk(islandIndex);
}

void EnterTownScene()
{
    if (!PirateTownContent::Enabled()) return;
    int townIsland = -1;
    float bestDistance = 999999.0f;
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        const Island& island = g_game.islands[i];
        if (island.kind != IslandKind::Town)
        {
            continue;
        }
        const float distance = Length2D(g_game.shipPosition, island.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            townIsland = static_cast<int>(i);
        }
    }
    EnterWorldIslandWalk(townIsland);
}

const char* OriginName(int origin)
{
    switch (origin)
    {
    case 0: return "A DOCK WORKER";
    case 1: return "A SAILOR";
    case 2: return "A SCHOLAR";
    case 3: return "A MERCHANT";
    default: return "A DOCK WORKER";
    }
}

const char* OriginSummary(int origin)
{
    switch (origin)
    {
    case 0: return "HARD LABOR FORGED BODY AND REPAIR CRAFT";
    case 1: return "SEA LEGS SAILING CRAFT AND EVERY ISLAND CHARTED";
    case 2: return "BOOK LEARNING CHARTS AND A FLAME SCROLL";
    case 3: return "SHARP WITS GOOD FORTUNE AND KEEN EYES";
    default: return "";
    }
}

const char* AspirationName(int choice)
{
    switch (choice)
    {
    case 0: return "FREEDOM";
    case 1: return "TREASURE";
    case 2: return "LEGEND";
    case 3: return "ADVENTURE";
    default: return "FREEDOM";
    }
}

const char* AspirationSummary(int choice)
{
    switch (choice)
    {
    case 0: return "WRITE YOUR OWN FATE  +2 ATTRIBUTE POINTS";
    case 1: return "AN OLD MAP POINTS TO FORGOTTEN GOLD";
    case 2: return "NO GREAT PIRATE CAN HIDE FROM YOU";
    case 3: return "TAKE A TIER II SKYHOOK INTO THE UNKNOWN";
    default: return "";
    }
}

const char* SeaValueName(int choice)
{
    switch (choice)
    {
    case 0: return "STORMS";
    case 1: return "LONG NIGHTS";
    case 2: return "DANGER";
    case 3: return "MYSTERIOUS REALMS";
    default: return "STORMS";
    }
}

const char* SeaValueSummary(int choice)
{
    switch (choice)
    {
    case 0: return "THE TEMPEST WILL TEST YOUR SHIP OFTEN";
    case 1: return "DARKNESS LINGERS AND DAWN COMES LATE";
    case 2: return "MORE UNINVITED SAILS CROSS YOUR COURSE";
    case 3: return "MORE UNKNOWN ISLES WAIT BEYOND THE MIST";
    default: return "";
    }
}

const char* AdventurePriorityName(int choice)
{
    switch (choice)
    {
    case 0: return "RELIABLE CREW";
    case 1: return "A PISTOL";
    case 2: return "SUPPLIES";
    case 3: return "BEARINGS";
    default: return "RELIABLE CREW";
    }
}

const char* AdventurePrioritySummary(int choice)
{
    switch (choice)
    {
    case 0: return "LOYAL HANDS ASK A FAIRER PRICE  20 PERCENT OFF";
    case 1: return "A PISTOL AND TEN SHOTS ARE READY";
    case 2: return "COIN IN YOUR PURSE AND FOOD IN THE HOLD";
    case 3: return "TRUST THE STARS AND CURRENT  +2 NAVIGATION";
    default: return "";
    }
}

const char* KeepsakeName(int choice)
{
    switch (choice)
    {
    case 0: return "A PISTOL";
    case 1: return "ROOMY POCKET";
    case 2: return "FATHERS SWORD";
    case 3: return "LUCKY CHARM";
    default: return "A PISTOL";
    }
}

const char* KeepsakeSummary(int choice)
{
    switch (choice)
    {
    case 0: return "A PISTOL AND TEN SHOTS ARE READY";
    case 1: return "SIX EXTRA SLOTS AND TEN OF EACH THROWABLE";
    case 2: return "AN HEIRLOOM EDGE  TIER II SABER";
    case 3: return "MAY FORTUNE WEATHER EVERY STORM  +LUCK";
    default: return "";
    }
}

void RecalculateCrewStats();
int ActiveCrewCount();

int* EquipmentSlotFor(Equipment& equipment, ItemKind kind)
{
    switch (kind)
    {
    case ItemKind::Melee:
        return &equipment.melee;
    case ItemKind::Ranged:
        return &equipment.ranged;
    case ItemKind::Grapple:
        return &equipment.grapple;
    case ItemKind::Trinket:
        return &equipment.trinket;
    case ItemKind::Clothing:
        return &equipment.clothing;
    case ItemKind::Pocket:
        if (equipment.pocketA < 0)
        {
            return &equipment.pocketA;
        }
        if (equipment.pocketB < 0)
        {
            return &equipment.pocketB;
        }
        return &equipment.pocketA;
    default:
        return nullptr;
    }
}

int FindInventorySlotOfKind(ItemKind kind, int startAfterSlot)
{
    const int inventorySize = static_cast<int>(g_game.inventory.size());
    const int start = std::clamp(startAfterSlot, -1, inventorySize - 1);
    for (int offset = 1; offset <= inventorySize; ++offset)
    {
        const int index = (start + offset) % inventorySize;
        const int itemIndex = g_game.inventory[static_cast<size_t>(index)];
        if (itemIndex >= 0 && Item(itemIndex).kind == kind &&
            g_game.inventoryContainer[static_cast<size_t>(index)] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[static_cast<size_t>(index)] <= kInventoryContainerPocketB)
        {
            return index;
        }
    }
    return -1;
}

int FindEmptyInventorySlot()
{
    for (int i = 0; i < static_cast<int>(g_game.inventory.size()); ++i)
    {
        if (g_game.inventory[static_cast<size_t>(i)] < 0)
        {
            return i;
        }
    }
    return -1;
}

uint32_t* EquipmentAffixSlotFor(Equipment& equipment, ItemKind kind)
{
    switch (kind)
    {
    case ItemKind::Melee: return &equipment.meleeAffixes;
    case ItemKind::Ranged: return &equipment.rangedAffixes;
    case ItemKind::Grapple: return &equipment.grappleAffixes;
    case ItemKind::Trinket: return &equipment.trinketAffixes;
    default: return nullptr;
    }
}

int* PlayerWearableSlot(ItemKind kind, int pocketSlot = 0)
{
    if (kind == ItemKind::Clothing)
    {
        return &g_game.playerEquipment.clothing;
    }
    if (kind == ItemKind::Pocket)
    {
        return pocketSlot == 1 ? &g_game.playerEquipment.pocketB : &g_game.playerEquipment.pocketA;
    }
    return nullptr;
}

int PlayerEquipmentUiItemIndex(int slot)
{
    switch (slot)
    {
    case 0: return g_game.playerEquipment.clothing;
    case 1: return g_game.playerEquipment.pocketA;
    case 2: return g_game.playerEquipment.pocketB;
    case 3: return g_game.playerEquipment.grapple;
    case 4: return g_game.playerEquipment.trinket;
    default: return -1;
    }
}

bool MoveInventorySlotToEquipment(int inventorySlot, Equipment& equipment, const wchar_t* successMessage)
{
    if (inventorySlot < 0 || inventorySlot >= static_cast<int>(g_game.inventory.size()))
    {
        return false;
    }

    int& packSlot = g_game.inventory[static_cast<size_t>(inventorySlot)];
    if (packSlot < 0)
    {
        LogMessage(L"Empty inventory slot.");
        return false;
    }

    const ItemDef& item = Item(packSlot);
    int* equipmentSlot = EquipmentSlotFor(equipment, item.kind);
    if (!equipmentSlot)
    {
        LogMessage(L"Select equipment, not supplies.");
        return false;
    }

    uint32_t* equipmentAffixes = EquipmentAffixSlotFor(equipment, item.kind);
    const int previousItem = *equipmentSlot;
    const uint32_t previousAffixes = equipmentAffixes ? *equipmentAffixes : 0u;
    *equipmentSlot = packSlot;
    if (equipmentAffixes)
    {
        *equipmentAffixes = g_game.inventoryAffixes[static_cast<size_t>(inventorySlot)];
    }
    packSlot = previousItem;
    g_game.inventoryAffixes[static_cast<size_t>(inventorySlot)] = previousAffixes;
    LogMessage(successMessage);
    PlayUiSfx(UiSfxCue::Equip);
    return true;
}

bool MoveInventorySlotToPlayerWearable(int inventorySlot, ItemKind expectedKind, int pocketSlot, const wchar_t* successMessage)
{
    if (inventorySlot < 0 || inventorySlot >= static_cast<int>(g_game.inventory.size()))
    {
        return false;
    }
    int& packSlot = g_game.inventory[static_cast<size_t>(inventorySlot)];
    if (!IsValidItemIndex(packSlot) || Item(packSlot).kind != expectedKind)
    {
        LogMessage(expectedKind == ItemKind::Clothing ? L"Select clothing." : L"Select a pocket.");
        return false;
    }
    int* equipmentSlot = PlayerWearableSlot(expectedKind, pocketSlot);
    if (!equipmentSlot)
    {
        return false;
    }
    const int container = expectedKind == ItemKind::Clothing
        ? kInventoryContainerClothing
        : (pocketSlot == 1 ? kInventoryContainerPocketB : kInventoryContainerPocketA);
    if (*equipmentSlot >= 0 && InventoryContainerHasItems(container))
    {
        LogMessage(L"Empty that wearable storage before changing it.");
        return false;
    }
    int nextClothing = g_game.playerEquipment.clothing;
    int nextPocketA = g_game.playerEquipment.pocketA;
    int nextPocketB = g_game.playerEquipment.pocketB;
    if (expectedKind == ItemKind::Clothing) nextClothing = packSlot;
    else if (pocketSlot == 1) nextPocketB = packSlot;
    else nextPocketA = packSlot;
    const int nextQuickSlots = HeldItemSlotCountForWearables(nextClothing, nextPocketA, nextPocketB);
    if (!CanReduceHeldItemSlotsTo(nextQuickSlots))
    {
        LogMessage(L"Clear the extra quick slots before changing that wearable.");
        return false;
    }
    const auto inventoryBefore = g_game.inventory;
    const auto chargesBefore = g_game.inventoryCharges;
    const auto affixesBefore = g_game.inventoryAffixes;
    const auto gridXBefore = g_game.inventoryGridX;
    const auto gridYBefore = g_game.inventoryGridY;
    const auto rotatedBefore = g_game.inventoryGridRotated;
    const int equipmentBefore = *equipmentSlot;
    std::swap(*equipmentSlot, packSlot);
    AutoArrangeLegacyInventoryGrid();
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        if (IsValidItemIndex(g_game.inventory[i]) &&
            (g_game.inventoryGridX[i] < 0 || g_game.inventoryGridY[i] < 0))
        {
            g_game.inventory = inventoryBefore;
            g_game.inventoryCharges = chargesBefore;
            g_game.inventoryAffixes = affixesBefore;
            g_game.inventoryGridX = gridXBefore;
            g_game.inventoryGridY = gridYBefore;
            g_game.inventoryGridRotated = rotatedBefore;
            *equipmentSlot = equipmentBefore;
            LogMessage(L"That wearable would leave items without storage.");
            return false;
        }
    }
    LogMessage(successMessage);
    PlayUiSfx(UiSfxCue::Equip);
    return true;
}

bool MoveEquipmentItemToInventory(int& equipmentSlot, const wchar_t* successMessage, int charges = 0, uint32_t* equipmentAffixes = nullptr)
{
    if (equipmentSlot < 0)
    {
        LogMessage(L"Nothing equipped.");
        return false;
    }

    const int emptySlot = FindEmptyInventorySlot();
    if (emptySlot < 0)
    {
        LogMessage(L"Pack is full.");
        return false;
    }

    g_game.inventory[static_cast<size_t>(emptySlot)] = equipmentSlot;
    g_game.inventoryCharges[static_cast<size_t>(emptySlot)] = std::max(0, charges);
    g_game.inventoryAffixes[static_cast<size_t>(emptySlot)] = equipmentAffixes ? *equipmentAffixes : 0u;
    g_game.inventoryContainer[static_cast<size_t>(emptySlot)] = kInventoryContainerBackpack;
    if (!TryPlaceInventorySlotFirstFit(emptySlot))
    {
        g_game.inventory[static_cast<size_t>(emptySlot)] = -1;
        g_game.inventoryCharges[static_cast<size_t>(emptySlot)] = 0;
        g_game.inventoryAffixes[static_cast<size_t>(emptySlot)] = 0u;
        LogMessage(L"Pack has no space for that item.");
        return false;
    }
    equipmentSlot = -1;
    if (equipmentAffixes)
    {
        *equipmentAffixes = 0u;
    }
    g_game.inventorySelection = emptySlot;
    g_game.inventorySelectionReady = false;
    LogMessage(successMessage);
    PlayUiSfx(UiSfxCue::Equip);
    return true;
}

bool MoveNextWearableToPlayer(ItemKind kind, int pocketSlot, const wchar_t* successMessage)
{
    const int slot = FindInventorySlotOfKind(kind, g_game.inventorySelection);
    if (slot < 0)
    {
        LogMessage(L"No matching wearable in the pack.");
        return false;
    }
    g_game.inventorySelection = slot;
    return MoveInventorySlotToPlayerWearable(slot, kind, pocketSlot, successMessage);
}

bool UnequipPlayerWearable(ItemKind kind, int pocketSlot, const wchar_t* successMessage)
{
    int* equipmentSlot = PlayerWearableSlot(kind, pocketSlot);
    if (!equipmentSlot || !IsValidItemIndex(*equipmentSlot))
    {
        LogMessage(L"Nothing equipped.");
        return false;
    }

    const int container = kind == ItemKind::Clothing
        ? kInventoryContainerClothing
        : (pocketSlot == 1 ? kInventoryContainerPocketB : kInventoryContainerPocketA);
    if (InventoryContainerHasItems(container))
    {
        LogMessage(L"Empty that wearable storage before removing it.");
        return false;
    }

    int nextClothing = g_game.playerEquipment.clothing;
    int nextPocketA = g_game.playerEquipment.pocketA;
    int nextPocketB = g_game.playerEquipment.pocketB;
    if (kind == ItemKind::Clothing) nextClothing = -1;
    else if (pocketSlot == 1) nextPocketB = -1;
    else nextPocketA = -1;
    if (!CanReduceHeldItemSlotsTo(HeldItemSlotCountForWearables(nextClothing, nextPocketA, nextPocketB)))
    {
        LogMessage(L"Clear the extra quick slots before removing that wearable.");
        return false;
    }
    return MoveEquipmentItemToInventory(*equipmentSlot, successMessage);
}

bool MoveEquipmentSlotToInventory(Equipment& equipment, ItemKind kind, const wchar_t* successMessage, int charges = 0)
{
    int* equipmentSlot = EquipmentSlotFor(equipment, kind);
    if (!equipmentSlot)
    {
        return false;
    }

    return MoveEquipmentItemToInventory(
        *equipmentSlot,
        successMessage,
        charges,
        EquipmentAffixSlotFor(equipment, kind));
}

int FindInventorySlotForCrewCharm(int startAfterSlot)
{
    const int inventorySize = static_cast<int>(g_game.inventory.size());
    const int start = std::clamp(startAfterSlot, -1, inventorySize - 1);
    for (int offset = 1; offset <= inventorySize; ++offset)
    {
        const int index = (start + offset) % inventorySize;
        const int itemIndex = g_game.inventory[static_cast<size_t>(index)];
        if (itemIndex < 0 ||
            g_game.inventoryContainer[static_cast<size_t>(index)] < kInventoryContainerBackpack ||
            g_game.inventoryContainer[static_cast<size_t>(index)] > kInventoryContainerPocketB)
        {
            continue;
        }

        const ItemKind kind = Item(itemIndex).kind;
        if (kind == ItemKind::Trinket || kind == ItemKind::Book)
        {
            return index;
        }
    }
    return -1;
}

void ClearCrew()
{
    g_game.crew.sailors = 0;
    g_game.crew.gunners = 0;
    for (size_t i = 0; i < g_game.crewMembers.size(); ++i)
    {
        g_game.crewMembers[i] = CrewMember{};
        g_game.crewEquipment[i] = Equipment{};
        g_game.deckCrewPositions[i] = {static_cast<float>(i % 2 == 0 ? -1.5f : 1.5f), DeckGroundY(), -2.6f + static_cast<float>(i / 2) * 1.0f};
    }
}

void ApplyCrewWorkPrioritySkills(CrewMember& member, CrewWorkPriority priority)
{
    auto raiseSkill = [&](SkillKind skill, int level)
    {
        member.skills[static_cast<size_t>(SkillIndex(skill))] =
            std::max(member.skills[static_cast<size_t>(SkillIndex(skill))], std::clamp(level, 1, kSkillMaxLevel));
    };

    const int workLevel = 1 + std::max(0, member.level - 1) / 2;
    raiseSkill(SkillKind::Sailor, std::max(1, workLevel - 1));
    switch (priority)
    {
    case CrewWorkPriority::Repair:
        raiseSkill(SkillKind::Repair, workLevel);
        break;
    case CrewWorkPriority::Fishing:
        raiseSkill(SkillKind::Fishing, workLevel);
        break;
    case CrewWorkPriority::Care:
        raiseSkill(SkillKind::FirstAid, workLevel);
        if (member.level >= 3)
        {
            raiseSkill(SkillKind::Medicine, workLevel - 1);
        }
        break;
    case CrewWorkPriority::Cannon:
        raiseSkill(SkillKind::DeadEye, workLevel);
        break;
    case CrewWorkPriority::Watch:
        raiseSkill(SkillKind::Sailor, workLevel);
        if (member.level >= 2)
        {
            raiseSkill(SkillKind::Cartography, workLevel - 1);
        }
        break;
    case CrewWorkPriority::Cooking:
        raiseSkill(SkillKind::Medicine, std::max(1, workLevel - 1));
        break;
    case CrewWorkPriority::Cleaning:
        raiseSkill(SkillKind::FirstAid, std::max(1, workLevel - 1));
        break;
    case CrewWorkPriority::Auto:
    default:
        break;
    }
}

CrewJob FixedCrewProfession(CrewWorkPriority priority)
{
    switch (priority)
    {
    case CrewWorkPriority::Cannon: return CrewJob::Gunner;
    case CrewWorkPriority::Cooking: return CrewJob::Cook;
    case CrewWorkPriority::Fishing: return CrewJob::Fisher;
    case CrewWorkPriority::Repair: return CrewJob::Carpenter;
    case CrewWorkPriority::Care: return CrewJob::Doctor;
    case CrewWorkPriority::Cleaning: return CrewJob::Cleaner;
    default: return CrewJob::Sailor;
    }
}

Equipment FixedCrewProfessionEquipment(CrewJob profession)
{
    Equipment result;
    result.melee = kDaggerItemIndex;
    if (profession == CrewJob::Gunner) result.ranged = kPistolItemIndex;
    return result;
}

void AddStartingCrew(int count, CrewWorkPriority workPriority)
{
    const int start = g_game.crew.sailors;
    g_game.crew.sailors = std::min(static_cast<int>(g_game.crewMembers.size()), g_game.crew.sailors + count);
    for (int i = start; i < g_game.crew.sailors; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        member.workPriority = i == start ? workPriority : CrewWorkPriority::Auto;
        member.job = FixedCrewProfession(member.workPriority);
        member.level = 1;
        member.statPoints = 1;
        member.strength = member.workPriority == CrewWorkPriority::Repair ? 4 : 3;
        member.vitality = 3;
        member.agility = (member.workPriority == CrewWorkPriority::Watch || member.workPriority == CrewWorkPriority::Fishing) ? 4 : 3;
        member.cunning = (member.workPriority == CrewWorkPriority::Cannon || member.workPriority == CrewWorkPriority::Cooking) ? 4 : 3;
        member.luck = member.workPriority == CrewWorkPriority::Cleaning ? 4 : 3;
        member.appearance = CrewAppearanceFromSeed(i + static_cast<int>(workPriority) * 13);
        NameCrewMember(member, i + static_cast<int>(workPriority) * 3, member.workPriority);
        ApplyCrewWorkPrioritySkills(member, member.workPriority);
        member.maxHealth = CrewMaxHealth(member);
        member.health = member.maxHealth;
        member.hunger = 0.85f;
        member.morale = 0.70f;
        g_game.crewEquipment[static_cast<size_t>(i)] = FixedCrewProfessionEquipment(member.job);
        RebuildCrewCharacterMesh(i);
    }
    RecalculateCrewStats();
}

void RecalculateCrewStats()
{
    g_game.crew.gunners = 0;
    g_game.crew.swordplay = 1;
    g_game.crew.navigation = 1;
    for (int i = 0; i < g_game.crew.sailors && i < static_cast<int>(g_game.crewMembers.size()); ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.needsTownRecovery) continue;
        if (member.workPriority == CrewWorkPriority::Cannon)
        {
            g_game.crew.gunners += std::max(1, member.level);
        }
        g_game.crew.navigation += std::max(1, member.level / 2);
        g_game.crew.swordplay += std::max(0, member.level - 1);
    }
}

bool AddCrewMemberFromRecruit(const SceneRecruit& recruit)
{
    if (g_game.crew.sailors >= static_cast<int>(g_game.crewMembers.size()))
    {
        LogMessage(L"Crew roster is full.");
        return false;
    }

    const int index = g_game.crew.sailors++;
    CrewMember& member = g_game.crewMembers[static_cast<size_t>(index)];
    member = CrewMember{};
    member.workPriority = recruit.workPriority;
    member.job = FixedCrewProfession(member.workPriority);
    member.level = recruit.level;
    member.statPoints = 1 + recruit.level / 2;
    member.strength = 3 + (recruit.workPriority == CrewWorkPriority::Repair ? 1 : 0);
    member.vitality = 3 + (recruit.workPriority == CrewWorkPriority::Care ? 1 : 0);
    member.agility = 3 + (recruit.workPriority == CrewWorkPriority::Watch || recruit.workPriority == CrewWorkPriority::Fishing ? 1 : 0);
    member.cunning = 3 + (recruit.workPriority == CrewWorkPriority::Cannon || recruit.workPriority == CrewWorkPriority::Cooking ? 1 : 0);
    member.luck = 3 + (recruit.workPriority == CrewWorkPriority::Cleaning ? 1 : 0);
    member.appearance = recruit.appearance;
    ApplyCrewWorkPrioritySkills(member, member.workPriority);
    std::snprintf(member.name, sizeof(member.name), "%s", recruit.name[0] ? recruit.name : "MATE");
    std::snprintf(member.bio, sizeof(member.bio), "%s", recruit.bio[0] ? recruit.bio : "NEWLY SIGNED TO THE CREW");
    member.maxHealth = CrewMaxHealth(member);
    member.health = member.maxHealth;
    member.hunger = 0.86f;
    member.morale = 0.76f;
    member.followCombat = true;
    member.aboardShip = true;
    member.returningToShip = false;
    member.returnTimer = 0.0f;
    g_game.crewEquipment[static_cast<size_t>(index)] = FixedCrewProfessionEquipment(member.job);
    g_game.deckCrewPositions[static_cast<size_t>(index)] = {
        static_cast<float>(index % 2 == 0 ? -1.5f : 1.5f),
        DeckGroundY(),
        -2.6f + static_cast<float>(index / 2) * 1.0f};
    RecalculateCrewStats();
    RebuildCrewCharacterMesh(index);
    g_game.crew.morale = std::min(10, g_game.crew.morale + 1);
    return true;
}

FootUnit* FindAllyForCrew(int crewIndex)
{
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive && unit.team == UnitTeam::Ally && unit.crewIndex == crewIndex)
        {
            return &unit;
        }
    }
    return nullptr;
}

void SyncActiveAllyFootUnitsToCrew()
{
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount())
        {
            continue;
        }
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
        member.health = std::clamp(unit.health, 0, member.maxHealth);
        member.aboardShip = true;
        member.returningToShip = false;
        member.returnTimer = 0.0f;
        member.deckMoving = false;
        if (static_cast<size_t>(unit.crewIndex) < g_game.deckCrewPositions.size())
        {
            g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = {
                static_cast<float>(unit.crewIndex % 2 == 0 ? -1.5f : 1.5f),
                DeckGroundY(),
                -2.6f + static_cast<float>(unit.crewIndex / 2) * 1.0f};
        }
    }
}

const char* CharacterCreationStoryLine(GameFlow flow, int choice)
{
    if (flow == GameFlow::OriginSelect)
    {
        switch (choice)
        {
        case 0: return "BY HIS SIDE I GREW UP AMONG ROPES CRATES AND TIDE";
        case 1: return "BY HIS SIDE I LEARNED THE CURRENTS AND EVERY DISTANT SHORE";
        case 2: return "BY HIS SIDE I LEARNED THAT A CHART CAN OPEN A CLOSED WORLD";
        default: return "BY HIS SIDE I LEARNED TO READ PEOPLE BEFORE I READ PRICES";
        }
    }
    if (flow == GameFlow::AspirationSelect)
    {
        switch (choice)
        {
        case 0: return "I WENT TO SEA SO NO ONE ELSE COULD WRITE MY FATE";
        case 1: return "I WENT TO SEA WITH AN OLD MAP AND GOLD ON MY MIND";
        case 2: return "I WENT TO SEA TO CARVE A NAME EVEN PIRATES WOULD REMEMBER";
        default: return "I WENT TO SEA BECAUSE THE UNKNOWN WAS REASON ENOUGH";
        }
    }
    if (flow == GameFlow::SeaValueSelect)
    {
        switch (choice)
        {
        case 0: return "TO ME THE SEA IS A STORM THAT NEVER STOPS TESTING A CAPTAIN";
        case 1: return "TO ME THE SEA IS A LONG NIGHT WITH DAWN BEYOND THE HORIZON";
        case 2: return "TO ME THE SEA IS DANGER FLYING A STRANGE FLAG";
        default: return "TO ME THE SEA IS A MYSTERY HIDDEN BEHIND EVERY BANK OF MIST";
        }
    }
    if (flow == GameFlow::AdventurePrioritySelect)
    {
        switch (choice)
        {
        case 0: return "ON A LONG VOYAGE I TRUST THE HANDS WHO STAND BESIDE ME";
        case 1: return "ON A LONG VOYAGE I TRUST A LOADED PISTOL AND A STEADY HAND";
        case 2: return "ON A LONG VOYAGE I TRUST A FULL HOLD AND A HEAVY PURSE";
        default: return "ON A LONG VOYAGE I TRUST THE STARS THE CURRENT AND MY BEARINGS";
        }
    }
    switch (choice)
    {
    case 0: return "ON A LONG VOYAGE I TRUST A LOADED PISTOL AND A STEADY HAND";
    case 1: return "WHEN I LEFT HOME I TOOK A DEEP POCKET FOR WHATEVER THE SEA GAVE ME";
    case 2: return "WHEN I LEFT HOME I TOOK MY FATHERS SWORD AND HIS UNFINISHED STORY";
    default: return "WHEN I LEFT HOME I TOOK A CHARM THAT HAD WEATHERED MANY STORMS";
    }
}

XMFLOAT3 DefaultDeckCrewPosition(int crewIndex)
{
    return {
        static_cast<float>(crewIndex % 2 == 0 ? -1.5f : 1.5f),
        DeckGroundY(),
        -2.6f + static_cast<float>(crewIndex / 2) * 1.0f};
}

void MoveCrewMemberAshore(int crewIndex, const XMFLOAT3& nearPosition)
{
    if ((!IsIslandInteractionScene() && !HasLoadedWorldIslandInteractions()) || crewIndex < 0 || crewIndex >= ActiveCrewCount() || FindAllyForCrew(crewIndex))
    {
        return;
    }

    CrewMember& member = g_game.crewMembers[static_cast<size_t>(crewIndex)];
    if (member.needsTownRecovery || !member.aboardShip || member.returningToShip || member.health <= 0)
    {
        return;
    }

    FootUnit ally;
    ally.team = UnitTeam::Ally;
    ally.crewIndex = crewIndex;
    const float slot = static_cast<float>(crewIndex % 6);
    ally.position = {
        nearPosition.x + (slot - 2.5f) * 0.55f,
        nearPosition.y,
        nearPosition.z + 1.15f + static_cast<float>(crewIndex / 6) * 0.45f};
    ally.position.y = SceneVisualGroundY(ally.position);
    ally.commandPosition = ally.position;
    ally.yaw = g_game.captainYaw;
    ally.health = member.health;
    ally.maxHealth = member.maxHealth;
    ally.morale = Clamp01(member.morale);
    ally.reload = 0.25f;
    ally.dropsLoot = false;
    g_game.footUnits.push_back(ally);
    member.aboardShip = false;
    member.returningToShip = false;
    member.returnTimer = 0.0f;
    member.deckMoving = false;
}

void MoveFollowingCrewAshore(const XMFLOAT3& nearPosition)
{
    (void)nearPosition;
    if (!IsCrewFollowing() || (!IsIslandInteractionScene() && !HasLoadedWorldIslandInteractions()))
    {
        return;
    }

    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.health <= 0)
        {
            continue;
        }
        MoveCrewMemberAshore(i, g_game.captainPosition);
    }
}

void MoveFollowingCrewAboard()
{
    if (!IsWorldIslandWalk())
    {
        return;
    }

    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount())
        {
            continue;
        }
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
        member.health = std::max(0, unit.health);
        member.aboardShip = true;
        member.returningToShip = false;
        member.returnTimer = 0.0f;
        member.deckMoving = false;
        unit.alive = false;
    }
}

void AddCrewStatPoint(int crewIndex, int statIndex)
{
    if (crewIndex < 0 || crewIndex >= ActiveCrewCount())
    {
        return;
    }
    CrewMember& member = g_game.crewMembers[static_cast<size_t>(crewIndex)];
    if (member.health <= 0) return;
    if (member.statPoints <= 0)
    {
        LogMessage(L"No crew stat points.");
        return;
    }

    switch (statIndex)
    {
    case 0: ++member.strength; break;
    case 1: ++member.vitality; break;
    case 2: ++member.agility; break;
    case 3: ++member.cunning; break;
    case 4: ++member.luck; break;
    default: return;
    }
    --member.statPoints;
    const int oldMax = member.maxHealth;
    member.maxHealth = CrewMaxHealth(member);
    if (!member.needsTownRecovery)
        member.health = std::min(member.maxHealth, member.health + std::max(0, member.maxHealth - oldMax));
    RecalculateCrewStats();
    LogMessage(L"Crew stat increased.");
}

void AddStartingInventoryItem(int itemIndex, int charges = -1)
{
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        int& slot = g_game.inventory[i];
        if (slot < 0)
        {
            slot = itemIndex;
            g_game.inventoryContainer[i] = kInventoryContainerBackpack;
            g_game.inventoryCharges[i] = charges >= 0
                ? charges
                : DefaultItemCharges(itemIndex);
            g_game.inventoryAffixes[i] = 0u;
            if (!TryPlaceInventorySlotFirstFit(static_cast<int>(i)))
            {
                slot = -1;
                g_game.inventoryCharges[i] = 0;
                g_game.inventoryAffixes[i] = 0u;
            }
            return;
        }
    }
}

bool StartingInventoryHasItem(int itemIndex)
{
    for (int slot : g_game.inventory)
    {
        if (slot == itemIndex)
        {
            return true;
        }
    }
    return false;
}

void AddAllTestingWeaponsToInventory()
{
    for (int i = 0; i < static_cast<int>(kItems.size()); ++i)
    {
        const ItemDef& item = kItems[static_cast<size_t>(i)];
        if ((item.kind != ItemKind::Melee && item.kind != ItemKind::Ranged && item.kind != ItemKind::Grapple) ||
            StartingInventoryHasItem(i))
        {
            continue;
        }
        AddStartingInventoryItem(i);
    }
}

void ApplyOrigin(int origin)
{
    g_game.playerStats = CharacterStats{};
    g_game.playerEquipment = Equipment{};
    g_game.playerEquipment.clothing = -1;
    g_game.inventory.fill(-1);
    g_game.inventoryCharges.fill(0);
    g_game.inventoryAffixes.fill(0u);
    g_game.inventoryContainer.fill(kInventoryContainerBackpack);
    g_game.inventoryGridX.fill(0);
    g_game.inventoryGridY.fill(0);
    g_game.inventoryGridRotated.fill(false);
    g_game.inventoryContainer.fill(kInventoryContainerBackpack);
    g_game.inventoryChestId.fill(0);
    g_game.shipStations.clear();
    g_game.nextShipStationId = 1;
    g_game.shipMaterials=16;
    g_game.shipBreaches.fill(false);
    g_game.shipLeakAccumulator=g_game.shipStormStress=g_game.shipImpactCooldown=0.0f;
    g_game.shipDamageStress=0;
    g_game.shipBuildSelected=false;
    g_game.playerRepairing=false;
    g_game.playerRepairSpot=-1;
    g_game.playerRepairTimer=g_game.playerRepairDuration=0.0f;
    g_game.ship = ShipStats{};
    g_game.fixedShipSailOpen = g_game.fixedShipSailTarget = 1.0f;
    g_game.shipAnchorDeployed = true;
    g_game.shipAnchorDrop = 1.0f;
    ConfigureFixedPlayerShip(g_game.ship);
    g_game.ship.hull = g_game.ship.maxHull;
    g_game.ship.hull = g_game.ship.maxHull;
    ResetAllBuiltInSails();


    g_game.ship.gold = 100;
    g_game.ship.food = 0;
    g_game.ship.rum = 0;
    g_game.ship.fish = 0;
    g_game.ship.fuel = 12;
    g_game.ship.cannons = 0;
    ClearCrew();

    // Every new captain begins with a modest personal loadout.  Authored
    // choices below replace these pieces instead of adding duplicates.
    g_game.playerEquipment.melee = kDaggerItemIndex;
    g_game.playerEquipment.clothing = kPlainShirtItemIndex;
    AddStartingInventoryItem(kBreadItemIndex);
    AddStartingInventoryItem(kBreadItemIndex);
    AddStartingInventoryItem(kSmallWaterskinItemIndex);
    AddStartingInventoryItem(kLanternItemIndex);

    // Parent background: modest attribute and skill identity only. Every
    // background starts unarmed and without crew.
    switch (origin)
    {
    case 0:
        ++g_game.playerStats.strength;
        ++g_game.playerStats.vitality;
        LearnSkill(g_game.playerStats, SkillKind::Repair, 1);
        break;
    case 1:
        ++g_game.playerStats.vitality;
        ++g_game.playerStats.agility;
        LearnSkill(g_game.playerStats, SkillKind::Sailor, 1);
        // A sailor begins with inherited route knowledge. This marks island
        // positions only: fog remains intact and no island counts as visited.
        for (Island& island : g_game.islands)
        {
            island.charted = true;
        }
        break;
    case 2:
        g_game.playerStats.cunning += 2;
        LearnSkill(g_game.playerStats, SkillKind::Cartography, 1);
        AddStartingInventoryItem(kFireScrollItemIndex);
        AddStartingInventoryItem(kLightningScrollItemIndex);
        break;
    case 3:
        ++g_game.playerStats.cunning;
        ++g_game.playerStats.luck;
        LearnSkill(g_game.playerStats, SkillKind::EagleEye, 1);
        break;
    default:
        break;
    }

    switch (g_game.selectedAspiration)
    {
    case 0:
        g_game.playerStats.statPoints += 2;
        break;
    case 1:
        AddStartingInventoryItem(17); // Treasure map / chart book.
        break;
    case 2:
        for (Island& island : g_game.islands)
        {
            if (island.boss) island.charted = true;
        }
        break;
    case 3:
        // Adventure is the only authored start with a grapple. Equipment is
        // reset at the top of ApplyOrigin, so every other aspiration begins
        // without one and must buy or find it later.
        g_game.playerEquipment.grapple = kTierTwoGrappleItemIndex;
        break;
    default:
        break;
    }

    // The sea-nature choice changes world/runtime frequency rather than
    // granting starting cargo. Mysterious realms uses Haunted islands as the
    // current mystery-island implementation.
    if (g_game.selectedSeaValue == 3)
    {
        for (Island& island : g_game.islands)
        {
            if (island.kind != IslandKind::Wild || island.tier < 2 || island.banditCamp) continue;
            const uint32_t roll = static_cast<uint32_t>(island.gridX * 73856093) ^
                static_cast<uint32_t>(island.gridZ * 19349663) ^ g_game.worldSeed;
            if ((roll & 3u) <= 1u)
            {
                island.flavor = WildIslandFlavor::Haunted;
                island.prefabKind = IslandPrefabFor(island);
            }
        }
    }
    else if (g_game.selectedSeaValue == 2)
    {
        // GenerateWorld runs before the authored choices are restored, so
        // apply the danger spacing once the chosen sea is known.
        g_game.seaEncounter.nextEncounterDistance *= 0.78f;
    }

    switch (g_game.selectedKeepsake)
    {
    case 0:
        g_game.playerEquipment.ranged = kPistolItemIndex;
        AddStartingInventoryItem(kAmmoItemIndex, kAmmoStackLimit);
        break;
    case 1:
        g_game.playerEquipment.pocketA = 50; // Tool belt: six active cells.
        // Every throwable in the item catalog: ten charges, split into legal stacks.
        for (int itemIndex = 0; itemIndex < kItemCount; ++itemIndex)
        {
            if (Item(itemIndex).kind != ItemKind::Throwable) continue;
            for (int remaining = 10; remaining > 0;)
            {
                const int count = std::min(remaining, kThrowableStackLimit);
                AddStartingInventoryItem(itemIndex, count);
                remaining -= count;
            }
        }
        break;
    case 2:
        g_game.playerEquipment.melee = kSaberItemIndex; // Replaces the dagger.
        break;
    case 3:
        g_game.playerEquipment.trinket = 12;
        ++g_game.playerStats.luck;
        break;
    default:
        break;
    }

    AutoArrangeLegacyInventoryGrid();
    InitializeDefaultHeldItemSlots();
    g_game.playerMaxHealth = PlayerMaxHealth();
    g_game.playerHealth = g_game.playerMaxHealth;
    RecalculateCrewStats();
    g_game.crew.morale = g_game.crew.sailors > 0 ? 7 : 5;
    RecalculateSkillDerivedState();
}

void PrepareCaptainAppearanceRuntime()
{
    // Appearance replacement is also the existing successful-load boundary.
    // Keep old-session pose clocks and attachment samples out of the new actor.
    ResetPolygonArenaBodyPoses();
    g_arenaCharacterPoseBlend = {};
    if (CharacterRevisionEnabled() && !g_arenaCharacterPackReady && !PreloadArenaCharacterActions())
        LogMessage(L"Character revision actions unavailable; existing actions retained.");
}

#include "rendering/animation/pirate_character_rebuild_original_cpu.h"
struct OriginalCharacterRebuildDx11HostCpu
{
    void RebuildCaptainGraphics() const
    {
        if (g_renderer.device)
        {
            if (SharedVoyageAssetsReusable())
            {
                RefreshSharedCaptainVisual();
                return;
            }
            g_captainMesh = CreateStaticHumanVisualMesh(g_game.appearance);
            g_captainArmMesh = CreateFirstPersonOriginalRenderMeshCpu(PirateRender::FirstPersonViewmodelMeshKindCpu::CaptainArm,MakeFirstPersonCaptainArmMesh(g_game.appearance));
            g_captainCubeRigMeshes = CreateHumanVisualMeshes(g_game.appearance);
        }
    }
    bool CrewGraphicsAvailable() const { return bool(g_renderer.device); }
    void RebuildCrewGraphics(int crewIndex, const CharacterAppearance& appearance) const
    {
        if (SharedVoyageAssetsReusable())
        {
            PirateSharedScenePart34Original85exCpu::DefaultDx11Backend backend;
            RefreshSharedCrewMember(backend,static_cast<size_t>(crewIndex));
            return;
        }
        g_crewCharacterMeshes[static_cast<size_t>(crewIndex)] =
            CreateStaticHumanVisualMesh(appearance);
        g_crewCubeRigMeshes[static_cast<size_t>(crewIndex)] = CreateHumanVisualMeshes(
            appearance, &g_crewFootActorBodyGeometryCpu[static_cast<size_t>(crewIndex)]);
    }
};
void RebuildCaptainAppearanceMesh()
{
    OriginalCharacterRebuildDx11HostCpu host;
    PirateOriginalCharacterRebuildCpu::RebuildCaptainAppearance(host);
}

void RebuildCrewCharacterMesh(int crewIndex)
{
    OriginalCharacterRebuildDx11HostCpu host;
    PirateOriginalCharacterRebuildCpu::RebuildCrewCharacter(host, crewIndex);
}

void RebuildRecruitCharacterMesh(int recruitIndex)
{
    if (g_renderer.device && recruitIndex >= 0 && recruitIndex < static_cast<int>(g_recruitCharacterMeshes.size()) && recruitIndex < static_cast<int>(g_game.sceneRecruits.size()))
    {
        const CharacterAppearance& appearance =
            g_game.sceneRecruits[static_cast<size_t>(recruitIndex)].appearance;
        g_recruitCharacterMeshes[static_cast<size_t>(recruitIndex)] =
            CreateStaticHumanVisualMesh(appearance);
        g_recruitCubeRigMeshes[static_cast<size_t>(recruitIndex)] =
            CreateHumanVisualMeshes(appearance,
                &g_recruitSceneHumanGeometryCpu[static_cast<size_t>(recruitIndex)]);
    }
}

#include "gameplay/scenes/pirate_new_voyage_sea_approach_original83q_cpu.h"
bool EnterNewGameSeaApproach()
{
    const int islandIndex = IslandIndexAtGrid(kGoldenSliceHomePortGridX, kGoldenSliceHomePortGridZ);
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return false;
    }

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    island.charted = true;
    // Explicit temporary profiling fixture only. Production entry and saves
    // retain the ordinary offshore approach until the frame targets pass.
    const bool harborTarget=g_directGameplaySession &&
        TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_HARBOR_ABOARD",false);
    const auto originalOpening = OriginalNewVoyageSeaApproachInputs83q(islandIndex,island,harborTarget);
    g_game.shipPosition = originalOpening.shipPosition;
    g_game.shipYaw = originalOpening.shipYaw;
    StopShipMotion();
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::ShipSteering;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_game.autoLoadedWorldIslandIndex = -1;
    g_game.firstPerson = false;
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
    g_game.captainY = g_game.captainLocal.y;
    g_game.captainYaw = g_game.shipYaw;
    g_game.jumpVelocity = 0.0f;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position = {
        g_game.shipPosition.x,
        10.0f,
        g_game.shipPosition.z - 20.0f};
    g_game.camera.yaw = g_game.shipYaw;
    g_game.camera.pitch = -0.20f;
    SyncShipGridFromWorldPosition();

    g_game.mapSelectedX = kGoldenSliceHomePortGridX;
    g_game.mapSelectedZ = kGoldenSliceHomePortGridZ;
    g_game.mapHasSelection = true;
    LogMessage(OceanInspectionOmitsHomePort()
        ? L"Ocean inspection: initial town island is temporarily unloaded."
        : L"Goldenwake Harbor lies ahead. Raise anchor with Space, then sail for supplies.");
    return true;
}

#include "gameplay/scenes/pirate_new_voyage_start_original83r_cpu.h"
struct OriginalNewVoyageStartBackend83rCpu
{
    void GenerateWorld(uint32_t worldSeed) const { ::GenerateWorld(worldSeed); }
    void RebuildCaptainAppearanceMesh() const { ::RebuildCaptainAppearanceMesh(); }
    void BuildSceneFromPreparedAssets() const { ::BuildSceneFromPreparedAssets(); }
    void SetWindowTitle() const { ::SetWindowTitle(); }
};

void StartNewGame(uint32_t worldSeed = 0u)
{
    OriginalNewVoyageStartBackend83rCpu backend;
    PirateNewVoyageStartOriginalCpu::StartNewGameImpl(backend,worldSeed);
}

void ConfigureActionTestInventory()
{
    g_game.inventory.fill(-1);
    g_game.inventoryCharges.fill(0);
    g_game.inventoryAffixes.fill(0u);
    g_game.inventoryContainer.fill(kInventoryContainerBackpack);
    g_game.inventoryGridX.fill(-20);
    g_game.inventoryGridY.fill(-20);
    g_game.inventoryGridRotated.fill(false);
    g_game.inventoryChestId.fill(0);
    g_game.heldItemSlots.fill({});
    g_game.heldItemSlot = 0;
    g_game.playerEquipment = Equipment{};
    SyncPlayerEquipmentFromHeldItem();
    g_game.inventorySelection = 0;
    g_game.inventorySelectionReady = false;
    g_game.inventoryTab = kInventoryTabItems;

    // The arena starts with empty hands. Weapon routes remain unlocked so a
    // reward can be used immediately without adding progression friction to
    // the combat loop.
    for (WeaponSkillProgress& skill : g_game.playerStats.weaponSkills)
    {
        skill.level = kWeaponSkillMaxLevel;
        skill.experience = 0.0f;
        skill.successfulActions = 0;
    }
    g_game.actionTestWeaponSkillIndex = static_cast<int>(WeaponSkillId::Cutlass);
}

WeaponSkillId SelectedActionTestWeaponSkill()
{
    const int index = std::clamp(g_game.actionTestWeaponSkillIndex, 0, kWeaponSkillCount - 1);
    return static_cast<WeaponSkillId>(index);
}


void SetActionTestWeaponSkillLevel(int level)
{
    WeaponSkillProgress& progress = PlayerWeaponSkill(SelectedActionTestWeaponSkill());
    progress.level = std::clamp(level, 0, kWeaponSkillMaxLevel);
    progress.experience = 0.0f;
    progress.successfulActions = 0;
    LogMessage(progress.level > 0 ? L"Action test weapon skill level changed." : L"Action test weapon skill set to unlearned.");
}




void CycleArenaCharacterBody()
{
    if (!g_game.actionTestArena) return;
    const int next=(g_polygonArenaSelection+1)%3;
    if (next && !LoadPolygonArenaAsset(static_cast<size_t>(next-1)))
    {
        OutputDebugStringA(("Arena character: "+g_polygonArenaError+"\n").c_str());
        LogMessage(L"Character could not load. Current character kept.");
        return;
    }
    g_polygonArenaSelection=next;
    g_game.firstPerson=false;
    LogMessage(next==1 ? L"Character: Rogue. F6: next character."
        : next==2 ? L"Character: Peasant. F6: next character."
        : L"Character: Original. F6: next character.");
}

void ResetCharacterInstanceLab()
{
    if (!PolygonInstanceLabEnabled()) return;
    ResetPolygonArenaBodyPoses();
    g_arenaCharacterPoseBlend = {};
    g_arenaDodgeAction = "dodge";
    g_arenaNextRunningPunchLeft = false;
    g_arenaRunningPunch = "punch_right";
    g_game.footUnits.clear();
    g_game.footShots.clear();
    g_game.monsterSpells.clear();
    g_game.monsterTidePools.clear();
    g_game.projectiles.clear();
    g_game.navalCannonDischarges.clear();
    g_game.effects.clear();
    g_game.explosions.clear();
    g_game.beamWaterPulses.clear();
    g_game.explosionParticles.clear();
    g_game.explosionWaterLandings = {};
    g_game.damageNumbers.clear();
    ClearPlayerMeleeAction();
    g_game.playerDodgeActive = false;
    g_game.playerDodgeTimer = 0.0f;
    g_game.playerDodgeApplied = 0.0f;
    g_game.playerDodgeCooldown = 0.0f;
    g_game.playerDodgeInvulnerableTimer = 0.0f;
    g_game.playerGuardActive = false;
    g_game.playerParryWindowTimer = 0.0f;
    g_game.playerGuardBreakTimer = 0.0f;
    g_game.playerGuardBlend = 0.0f;
    g_game.playerGuardImpactTimer = 0.0f;
    g_game.playerParryRecoilTimer = 0.0f;
    g_game.playerParryCounterWindowTimer = 0.0f;
    g_game.playerParryCounterTarget = -1;
    g_game.playerParryCounterActive = false;
    g_game.playerParryCounterHit = false;
    g_game.playerRangedAiming = false;
    g_game.playerRangedItemIndex = -1;
    g_game.playerRangedAimBlend = 0.0f;
    g_game.playerRangedRecoil = 0.0f;
    g_game.playerMeleeComboGrace = 0.0f;
    g_game.meleeAnim = 0.0f;
    g_game.playerHealth = g_game.playerMaxHealth;
    g_game.playerHitReactionTimer = 0.0f;
    g_game.playerDamageFeedbackTimer = 0.0f;
    g_game.playerDamageFeedbackDuration = 0.0f;
    g_game.playerDamageFeedbackStrength = 0.0f;
    g_game.playerDamageFeedbackFront = 0.0f;
    g_game.playerDamageFeedbackSide = 0.0f;
    g_game.playerDamageFeedbackRanged = false;
    g_game.playerDamageFeedbackUnblockable = false;
    g_game.playerDeathAnimTimer = 0.0f;
    g_game.playerMorale = 0.5f;
    g_game.stamina = PlayerMaxStamina();
    g_game.playerRagePotionTimer = 0.0f;
    g_game.playerToughnessPotionTimer = 0.0f;
    g_game.playerStaminaPotionTimer = 0.0f;
    g_game.playerFireEnchantTimer = 0.0f;
    g_game.playerLightningEnchantTimer = 0.0f;
    g_game.playerHunger = 1.0f;
    g_game.playerHydration = 1.0f;
    g_game.playerStarvationDamageTimer = 0.0f;
    g_game.playerStaminaRecoveryDelay = 0.0f;
    g_game.playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
    g_game.jumpVelocity = 0.0f;
    g_game.playerJumpAnimationActive = false;
    g_game.playerJumpAnimationTimer = 0.0f;
    g_game.playerLandAnimationTimer = 0.0f;
    g_game.playerSwimAnimationBlend = 0.0f;
    g_game.captainLocal = g_game.scene == SceneKind::ActionArena
        ? XMFLOAT3{0.0f, DeckGroundY(), -5.0f} : ShipHelmLocalPosition();
    g_game.captainPosition = g_game.scene == SceneKind::ActionArena
        ? g_game.captainLocal
        : ShipVisualLocalToWorld(g_game.captainLocal, g_game.shipPosition, g_game.shipYaw);
    g_game.captainY = g_game.captainPosition.y;
    g_game.captainYaw = 0.0f;
    g_game.camera.yaw = 0.0f;
    g_game.camera.pitch = -0.18f;
    // Every fresh arena run starts with the full-body inspection camera.
    // V remains available for first/third-person comparisons during the run.
    g_game.firstPerson = false;
    g_game.cameraDesiredInitialized = false;
    g_game.playerCameraArmInitialized = false;
    g_game.playerCameraLookAheadOffset = {0.0f, 0.0f};
    ConfigureActionTestInventory();
    g_game.actionTestEnemiesAttack = true;
    g_game.actionArenaPhase = ActionArenaPhase::Combat;
    g_game.actionArenaWave = 0;
    g_game.actionArenaPreparationTimer = 0.0f;
    g_game.actionArenaRewardItems.fill(-1);
    g_game.actionArenaRewardRarities.fill(0);
    g_game.actionArenaExtraRewardItems.fill(-1);
    g_game.actionTestEnemiesAttack = false;
    if (g_renderer.hwnd) CaptureMouse(g_renderer.hwnd, false);
    LogMessage(L"CHARACTER LAB: F4 equipment, F6 body, F7 reset, F9 pause, F11 fault, F12 leave/reenter, V camera.");
}

const std::array<FootUnitKind, 13> kActionTestEnemyKinds{
    FootUnitKind::Pirate,
    FootUnitKind::PirateRaider,
    FootUnitKind::PirateBrute,
    FootUnitKind::PirateSaboteur,
    FootUnitKind::PirateGunner,
    FootUnitKind::Primitive,
    FootUnitKind::Troll,
    FootUnitKind::DrownedDeckhand,
    FootUnitKind::BilgeCrawler,
    FootUnitKind::TideMutant,
    FootUnitKind::AnchorOgre,
    FootUnitKind::SeaWitch,
    FootUnitKind::TideTouchedIslander};


int ActionArenaLivingEnemyCount()
{
    return static_cast<int>(std::count_if(
        g_game.footUnits.begin(),
        g_game.footUnits.end(),
        [](const FootUnit& unit)
        {
            return unit.alive && unit.team == UnitTeam::Enemy && unit.kind != FootUnitKind::TrainingDummy;
        }));
}





































FootUnitKind SelectedActionTestEnemyKind()
{
    const int index = std::clamp(g_game.actionTestEnemyKindIndex, 0, static_cast<int>(kActionTestEnemyKinds.size()) - 1);
    return kActionTestEnemyKinds[static_cast<size_t>(index)];
}

void CycleActionTestEnemyKind(int delta)
{
    const int count = static_cast<int>(kActionTestEnemyKinds.size());
    g_game.actionTestEnemyKindIndex = (g_game.actionTestEnemyKindIndex + delta) % count;
    if (g_game.actionTestEnemyKindIndex < 0)
    {
        g_game.actionTestEnemyKindIndex += count;
    }
    LogMessage(L"Action test enemy type changed.");
}

void AddActionTestEnemy()
{
    if (!g_game.actionTestArena)
    {
        return;
    }
    int activeEnemies = 0;
    for (const FootUnit& unit : g_game.footUnits)
    {
        activeEnemies += unit.alive && unit.team == UnitTeam::Enemy && unit.kind != FootUnitKind::TrainingDummy ? 1 : 0;
    }
    if (activeEnemies >= 12)
    {
        LogMessage(L"Action test enemy limit reached.");
        return;
    }

    const FootUnitKind kind = SelectedActionTestEnemyKind();
    const float angle = static_cast<float>(activeEnemies) * 2.39996f;
    const float radius = 4.8f + static_cast<float>(activeEnemies % 3) * 1.15f;
    FootUnit enemy;
    enemy.team = UnitTeam::Enemy;
    enemy.kind = kind;
    enemy.tier = kind == FootUnitKind::AnchorOgre ? 3 :
        (kind == FootUnitKind::SeaWitch || kind == FootUnitKind::TideMutant || kind == FootUnitKind::PirateGunner ? 2 : 1);
    enemy.position = {std::sin(angle) * radius, DeckGroundY(), 3.5f + std::cos(angle) * radius};
    enemy.commandPosition = enemy.position;
    enemy.yaw = std::atan2(-enemy.position.x, -enemy.position.z);
    enemy.maxHealth = IsMonsterKind(kind)
        ? MonsterProfile(kind).baseHealth + MonsterProfile(kind).healthPerTier * enemy.tier
        : (kind == FootUnitKind::Troll ? 520 : (kind == FootUnitKind::PirateBrute ? 220 : (kind == FootUnitKind::Primitive ? 180 : 120)));
    enemy.health = enemy.maxHealth;
    enemy.morale = 1.0f;
    enemy.reload = 0.8f;
    enemy.meleeCooldown = 0.65f + static_cast<float>(activeEnemies % 3) * 0.20f;
    enemy.specialCooldown = IsMonsterKind(kind) ? 0.45f :
        (kind == FootUnitKind::Troll ? 0.45f : (kind == FootUnitKind::PirateBrute || kind == FootUnitKind::Primitive ? 0.85f : 0.0f));
    enemy.ammunition = kind == FootUnitKind::PirateGunner ? 5 : 0;
    enemy.hostile = g_game.actionTestEnemiesAttack;
    if (kind == FootUnitKind::TideTouchedIslander && !g_game.actionTestEnemiesAttack)
    {
        enemy.hostile = false;
        enemy.aggroOnProximity = false;
    }
    enemy.aggroOnProximity = false;
    enemy.dropsLoot = false;
    g_game.footUnits.push_back(enemy);
    LogMessage(L"Action test enemy added.");
}

void ClearActionTestEnemies()
{
    ClearPlayerMeleeAction();
    g_game.footUnits.erase(
        std::remove_if(
            g_game.footUnits.begin(),
            g_game.footUnits.end(),
            [](const FootUnit& unit)
            {
                return unit.team == UnitTeam::Enemy && unit.kind != FootUnitKind::TrainingDummy;
}),
        g_game.footUnits.end());
    LogMessage(L"Action test enemies cleared.");
}

void ToggleActionTestEnemyAttack()
{
    g_game.actionTestEnemiesAttack = !g_game.actionTestEnemiesAttack;
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team == UnitTeam::Enemy && unit.kind != FootUnitKind::TrainingDummy)
        {
            unit.hostile = g_game.actionTestEnemiesAttack;
            unit.moving = false;
            unit.specialState = 0;
            unit.windupTimer = 0.0f;
            unit.actionStateTimer = 0.0f;
        }
    }
    LogMessage(g_game.actionTestEnemiesAttack ? L"Action test enemies attacking." : L"Action test enemies passive.");
}

void StartCharacterInstanceLab(uint32_t worldSeed = 0u)
{
    if (!PolygonInstanceLabEnabled())
        throw std::runtime_error("The retired arena is unavailable; enable the dedicated character lab.");
    GenerateWorld(worldSeed);
    PreloadMonsterCubeRigRuntime();
    g_game.flow = GameFlow::Playing;
    g_game.actionTestArena = true;
    if (!PreloadArenaCharacterActions())
        OutputDebugStringA((g_arenaCharacterPackError + "\n").c_str());
    // Keep the arena clean by default. F8 and F3 remain available when an
    // animation range or collision diagnostic is explicitly needed.
    g_game.actionDebugVisible = false;
    g_game.debugCollision = false;
    g_game.actionDebugPaused = false;
    g_game.actionDebugStepRequested = false;
    g_game.debugTimeScale = 1.0f;
    // Daylight makes full-body poses and equipment readable during inspection.
    g_game.gameTimeSeconds = 12.0f * 60.0f * 60.0f;
    ApplyOrigin(0);
    // Action Test uses meshes that are already created with the title scene.
    // Avoid rebuilding the entire world and every GPU resource when entering
    // the arena; retain a safe full-build fallback for nonstandard startup
    // paths where those shared resources do not exist yet.
    const bool reusableTitleScene =
        g_sharedSceneAssetsReady &&
        g_actionTestGroundMesh.vertexBuffer &&
        g_actionTestWallMesh.vertexBuffer &&
        g_trainingDummyMesh.vertexBuffer;
    if (!reusableTitleScene)
    {
        BuildSceneFromPreparedAssets();
    }
    // Arena is its own scene. It reuses the local walk/combat surface without
    // entering the ship-deck state or initializing any procedural ship hotspot.
    g_game.shopOpen = false;
    g_game.inventoryOpen = false;

    g_game.scene = SceneKind::ActionArena;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_loadedWorldIslandInteractions = -1;
    g_game.jumpVelocity = 0.0f;
    g_game.shipStations.clear();
    g_game.nextShipStationId = 1;
    ResetRebuiltShipWake();
    g_game.shipSprayParticles.clear();
    g_game.deckHazards.clear();
    g_game.shipVelocity = {0.0f, 0.0f};
    g_game.shipSpeed = 0.0f;
    g_game.shipAngularVelocity = 0.0f;
    g_game.shipRudder = 0.0f;
    g_waterObjects.clear();
    g_fireVolumes.clear();
    ClearCrew();
    g_shipDeckObjects.clear();
    Object arenaFloor;
    arenaFloor.mesh = g_actionTestGroundMesh;
    arenaFloor.position = {0.0f, DeckGroundY() - 0.10f, 0.0f};
    g_shipDeckObjects.push_back(arenaFloor);

    const auto addArenaWall = [](XMFLOAT3 position, XMFLOAT3 scale)
    {
        Object wall;
        wall.mesh = g_actionTestWallMesh;
        wall.position = position;
        wall.scale = scale;
        g_shipDeckObjects.push_back(wall);
    };
    const float wallY = DeckGroundY() + 0.75f;
    addArenaWall({0.0f, wallY, -12.5f}, {25.0f, 1.0f, 0.60f});
    addArenaWall({0.0f, wallY, 12.5f}, {25.0f, 1.0f, 0.60f});
    addArenaWall({-12.5f, wallY, 0.0f}, {0.60f, 1.0f, 25.0f});
    addArenaWall({12.5f, wallY, 0.0f}, {0.60f, 1.0f, 25.0f});

    // Keep one fixed hero campfire with nearby ground and walls as the stable
    // reference for comparing flame, smoke, depth and lighting revisions.
    const XMFLOAT3 heroFireBase{5.6f, DeckGroundY() + 0.22f, 8.7f};
    const int campfireAssetIndex = IslandCatalogIndexById("F5");
    if (campfireAssetIndex >= 0 &&
        g_islandCatalogMeshes[static_cast<size_t>(campfireAssetIndex)].vertexBuffer)
    {
        const IslandCatalogDefinition& definition =
            kIslandCatalogDefinitions[static_cast<size_t>(campfireAssetIndex)];
        Object campfire;
        campfire.mesh = g_islandCatalogMeshes[static_cast<size_t>(campfireAssetIndex)];
        campfire.position = {heroFireBase.x, DeckGroundY(), heroFireBase.z};
        const float campfireScale = definition.scale * 0.72f;
        campfire.scale = {campfireScale, campfireScale, campfireScale};
        g_shipDeckObjects.push_back(campfire);
    }

    FireVolume heroFire;
    heroFire.position = heroFireBase;
    heroFire.radius = 0.64f;
    heroFire.height = 1.62f;
    heroFire.intensity = 1.0f;
    heroFire.extinction = 4.25f;
    heroFire.smokeIntensity = 0.32f;
    heroFire.desiredStepLength = 0.040f;
    heroFire.wind = {0.11f, 0.035f};
    heroFire.seed = 17.3f;
    heroFire.maxSteps = 48.0f;
    g_fireVolumes.push_back(heroFire);
    RebuildShipDeckColliders();
    ResetCharacterInstanceLab();
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    SetWindowTitle();
}

void LeaveIslandScene()
{
    FinalizeAllPermanentCrewDeaths();
    float returnOffset = 0.0f;
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.health <= 0 || member.aboardShip || member.returningToShip)
        {
            continue;
        }
        member.returningToShip = true;
        member.returnTimer = 0.25f + returnOffset * 0.22f;
        ++returnOffset;
    }
    ReturnToWorldShipDeck();
}

int FindNearestSceneShop(float maxDistance)
{
    int nearest = -1;
    float best = maxDistance;
    for (int i = 0; i < g_game.sceneShopCount; ++i)
    {
        const XMFLOAT3 merchantPosition = ShopMerchantPosition(i);
        const float distance = Length2D(g_game.captainPosition, merchantPosition);
        if (distance < best)
        {
            best = distance;
            nearest = i;
        }
    }
    return nearest;
}

int FindNearestSceneRecruit(float maxDistance)
{
    int nearest = -1;
    float best = maxDistance;
    for (int i = 0; i < static_cast<int>(g_game.sceneRecruits.size()); ++i)
    {
        const SceneRecruit& recruit = g_game.sceneRecruits[static_cast<size_t>(i)];
        if (recruit.hired)
        {
            continue;
        }
        const float distance = Length2D(g_game.captainPosition, recruit.position);
        if (distance < best)
        {
            best = distance;
            nearest = i;
        }
    }
    return nearest;
}

bool TryHireSceneRecruit(int recruitIndex)
{
    if (!IsIslandInteractionScene())
    {
        return false;
    }

    if (recruitIndex < 0 || recruitIndex >= static_cast<int>(g_game.sceneRecruits.size()) ||
        g_game.sceneRecruits[static_cast<size_t>(recruitIndex)].hired ||
        Length2D(g_game.captainPosition, g_game.sceneRecruits[static_cast<size_t>(recruitIndex)].position) > 1.95f)
    {
        g_game.pendingRecruitIndex = -1;
        return false;
    }

    SceneRecruit& recruit = g_game.sceneRecruits[static_cast<size_t>(recruitIndex)];
    if (g_game.pendingRecruitIndex != recruitIndex)
    {
        g_game.pendingRecruitIndex = recruitIndex;
        wchar_t line[128]{};
        wchar_t name[32]{};
        size_t converted = 0;
        mbstowcs_s(&converted, name, recruit.name[0] ? recruit.name : "MATE", _TRUNCATE);
        std::swprintf(line, std::size(line), L"%ls Lv%d: pay me %d gold.", name, recruit.level, recruit.cost);
        LogMessage(line);
        return true;
    }

    if (g_game.ship.gold < recruit.cost)
    {
        LogMessage(L"Not enough gold to hire this sailor.");
        PlayUiSfx(UiSfxCue::Error);
        return true;
    }

    if (!AddCrewMemberFromRecruit(recruit))
    {
        return true;
    }

    const int crewIndex = g_game.crew.sailors - 1;
    g_game.ship.gold -= recruit.cost;
    recruit.hired = true;
    g_game.pendingRecruitIndex = -1;
    if (IsCrewFollowing() && !IsOnLandingDeck(g_game.captainPosition))
    {
        MoveCrewMemberAshore(crewIndex, g_game.captainPosition);
    }
    g_game.effects.push_back({recruit.position, Color(0.25f, 0.76f, 0.42f), 0.0f, 0.8f, 1.8f});
    GainExperience(2.5f + static_cast<float>(recruit.level));
    LogMessage(L"New sailor hired.");
    PlayUiSfx(UiSfxCue::Coin);
    return true;
}

bool TryHireSceneRecruit()
{
    return TryHireSceneRecruit(FindNearestSceneRecruit(1.95f));
}

void OpenShop(int shopIndex)
{
    if (shopIndex < 0 || shopIndex >= g_game.sceneShopCount)
    {
        return;
    }

    g_game.pendingRecruitIndex = -1;
    g_game.activeShop = g_game.sceneShopKinds[static_cast<size_t>(shopIndex)];
    if (!IsShopOpenNow(g_game.activeShop))
    {
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"%hs is closed. Open 08:00-20:00.", ShopName(g_game.activeShop));
        LogMessage(message);
        PlayUiSfx(UiSfxCue::Error);
        return;
    }
    CancelCabinMenuForTransition();
    g_game.activeShopTier = std::clamp(g_game.sceneTier, 1, 4);
    g_game.activeShopIndex = shopIndex;
    g_game.activeShopStockCycle = CurrentShopStockCycle();
    g_game.activeShopSeed = SceneShopSeed(shopIndex, g_game.activeShop);
    g_game.activeShopPricePercent = ShopPricePercentFromSeed(g_game.activeShopSeed, g_game.activeShop);
    const int demand = 50 + static_cast<int>(MixShopSeed(g_game.activeShopSeed ^ 0xA53u) % 61u);
    const int lineVariant = static_cast<int>(MixShopSeed(g_game.activeShopSeed ^ 0xC0DEC0DEu) % 3u);
    const char* shopLine = "Fresh stock, fair coin.";
    switch (g_game.activeShop)
    {
    case ShopKind::Melee:
        shopLine = lineVariant == 0 ? "Blades are sharp today." : (lineVariant == 1 ? "A light blade wins late." : "Heavy steel asks patience.");
        break;
    case ShopKind::Ranged:
        shopLine = lineVariant == 0 ? "Dry powder, honest shot." : (lineVariant == 1 ? "Cannon crews pay for calm hands." : "Keep your barrel out of rain.");
        break;
    case ShopKind::Tavern:
        shopLine = lineVariant == 0 ? "Rum talks before sailors do." : (lineVariant == 1 ? "Crews brag when coin listens." : "Quiet crews want loud captains.");
        break;
    case ShopKind::General:
        shopLine = lineVariant == 0 ? "I buy odd cargo if it sings." : (lineVariant == 1 ? "Every island coughs up goods." : "Trade well and sail farther.");
        break;
    case ShopKind::Shipyard:
        shopLine = lineVariant == 0 ? "Hull work costs less than sinking." : (lineVariant == 1 ? "Keep the hull sound before sailing." : "Salt water finds every crack.");
        break;
    case ShopKind::Food:
        shopLine = lineVariant == 0 ? "Good biscuits beat brave speeches." : (lineVariant == 1 ? "Hungry crews mutiny quietly." : "Food spoils slower than morale.");
        break;
    case ShopKind::Trinket:
        shopLine = lineVariant == 0 ? "Charms choose their captains." : (lineVariant == 1 ? "Luck favors heavy pockets." : "Small things change long voyages.");
        break;
    case ShopKind::Bookstore:
        shopLine = lineVariant == 0 ? "Quiet pages make loud legends." : (lineVariant == 1 ? "Read first, swing better." : "Skills outlive lucky shots.");
        break;
    default: break;
    }
    std::snprintf(
        g_game.activeShopDialogue,
        sizeof(g_game.activeShopDialogue),
        "%s  DAY %d BUY %d%% DEMAND %d%%",
        shopLine,
        g_game.activeShopStockCycle,
        g_game.activeShopPricePercent,
        demand);
    g_game.shopSelection = 0;
    g_game.shopSelectionReady = false;
    g_game.shopSellMode = false;
    g_game.shopDragging = false;
    g_game.shopDragPending = false;
    g_game.shopDragFromOffer = false;
    g_game.shopDragOfferIndex = -1;
    g_game.shopDragInventorySlot = -1;
    g_game.shopHoverOfferIndex = -1;
    g_game.shopHoverInventorySlot = -1;
    g_game.shopStorageContainer = kInventoryContainerBackpack;
    g_game.shopStorageChestId = BuiltInStorageChestId();
    g_game.shopOpen = true;
    g_game.inventoryOpen = false;

    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
    wchar_t message[128]{};
    std::swprintf(message, std::size(message), L"%hs opened. Prices shift with stock.", ShopName(g_game.activeShop));
    LogMessage(message);
    PlayUiSfx(UiSfxCue::Open);
}

void OpenDynamicMerchantShop(int tier, uint32_t seed)
{
    CancelCabinMenuForTransition();
    g_game.pendingRecruitIndex = -1;
    g_game.activeShop = ShopKind::General;
    g_game.activeShopTier = std::clamp(tier, 1, 4);
    g_game.activeShopIndex = -1;
    g_game.activeShopStockCycle = CurrentShopStockCycle();
    g_game.activeShopSeed = MixShopSeed(seed ^ 0x4D455243u);
    g_game.activeShopPricePercent = std::max(82, ShopPricePercentFromSeed(g_game.activeShopSeed, g_game.activeShop) - 4);
    std::snprintf(
        g_game.activeShopDialogue,
        sizeof(g_game.activeShopDialogue),
        "Blue flag trader alongside. DAY %d BUY %d%%",
        g_game.activeShopStockCycle,
        g_game.activeShopPricePercent);
    g_game.shopSelection = 0;
    g_game.shopSelectionReady = false;
    g_game.shopSellMode = false;
    g_game.shopDragging = false;
    g_game.shopDragPending = false;
    g_game.shopDragFromOffer = false;
    g_game.shopDragOfferIndex = -1;
    g_game.shopDragInventorySlot = -1;
    g_game.shopHoverOfferIndex = -1;
    g_game.shopHoverInventorySlot = -1;
    g_game.shopStorageContainer = kInventoryContainerBackpack;
    g_game.shopStorageChestId = BuiltInStorageChestId();
    g_game.shopOpen = true;
    g_game.inventoryOpen = false;

    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, false);
    }
    LogMessage(L"Merchant ship opened trade alongside.");
    PlayUiSfx(UiSfxCue::Open);
}

void CloseShop(bool recaptureMouse)
{
    g_game.shopOpen = false;
    g_game.shopSellMode = false;
    g_game.shopSelection = 0;
    g_game.shopSelectionReady = false;
    g_game.shopDragging = false;
    g_game.shopDragPending = false;
    g_game.shopDragOfferIndex = -1;
    g_game.shopDragInventorySlot = -1;
    g_game.shopHoverOfferIndex = -1;
    g_game.shopHoverInventorySlot = -1;
    g_game.shopStorageContainer = kInventoryContainerBackpack;
    g_game.shopStorageChestId = 0;
    if (recaptureMouse && g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
}

bool TryUseShipDeckStation();

void UseShipStation(size_t stationIndex, int crewIndex);
int FindNearestUsableStation(float maxDistance);
bool TryBoardShipViaLadder();

enum class WalkInteractionKind : uint8_t
{
    None,
    RescueCrew,
    BoardShip,
    NoticeBoard,
    CourierDispatcher,
    QuestCourier,
    HarborGuide,
    LootContainer,
    ScenePickup,
    ShipHelm,
    EnemyHelm,
    HullRepair,
    Sail,
    ShipStation,
    Recruit,
    Merchant,
    CrewMate,
    TownCellarLadder,
    DeathDropBag,
    CabinMenu,
    BoardingLadderControl,
    PlayerCannon,
    LeavePlayerCannon,
};

struct WalkInteractionTarget
{
    WalkInteractionKind kind = WalkInteractionKind::None;
    int index = -1;
    int secondaryIndex = -1;
    float distance = 0.0f;
    bool hold = false;
    uint64_t key = 0;
    SailInteractionTarget sail{};
    char label[128]{};
};

uint64_t g_selectedWalkInteractionKey = 0;

// The renderer publishes its final presentation camera and pointer queries.
// Input revalidates nearby targets, then focuses the same circle the HUD uses.
using WalkInteractionProjectQuery=bool(*)(const WalkInteractionTarget&,float&,float&);
using WalkInteractionPointerQuery=bool(*)(PirateInteractionFocus::Pointer&);
inline WalkInteractionProjectQuery g_walkInteractionProject=nullptr;
inline WalkInteractionPointerQuery g_walkInteractionPointer=nullptr;


bool WalkInteractionListAvailable()
{
    return !PirateControlledCreature::OwnsPlayer() && IsWalkMode() && g_game.playerHealth > 0 && !g_game.debugPanelOpen && !g_cabinMenu.open &&
        !g_game.narrative.open &&
        !g_game.questBoard.open &&
        !g_game.inventoryOpen &&
        !g_game.pauseMenuOpen &&
        !g_game.shopOpen &&
        !g_game.lootContainerOpen &&
        !g_game.saveMenuOpen;
}

uint64_t WalkInteractionKey(WalkInteractionKind kind, int index, int secondaryIndex = -1)
{
    return (static_cast<uint64_t>(kind) << 56) |
        (static_cast<uint64_t>(static_cast<uint32_t>(index + 1)) << 24) |
        static_cast<uint64_t>(static_cast<uint32_t>(secondaryIndex + 1) & 0x00FFFFFFu);
}

void AddWalkInteractionTarget(
    std::vector<WalkInteractionTarget>& targets,
    WalkInteractionKind kind,
    int index,
    float distance,
    const char* label,
    bool hold = false,
    int secondaryIndex = -1)
{
    WalkInteractionTarget target;
    target.kind = kind;
    target.index = index;
    target.secondaryIndex = secondaryIndex;
    target.distance = distance;
    target.hold = hold;
    target.key = WalkInteractionKey(kind, index, secondaryIndex);
    std::snprintf(target.label, sizeof(target.label), "%s", label ? label : "INTERACT");
    targets.push_back(target);
}

bool FindNearbySailInteractionTarget(SailInteractionTarget& target)
{
    target={};
    if(!IsShipDeckInteraction()||g_game.shipArea!=ShipArea::Deck||!IsWorldDeckWalk())return false;
    const auto center=ShipVisualLocalToWorld(FixedShipPoint(OwnShipIsWarship()?
        pirate::fixed_ship::Point{1.55f,4.10f,0.f}:pirate::fixed_ship::Point{0.f,2.10f,.20f}),
        g_game.shipPosition,g_game.shipYaw);
    if(Length3DLocal(Sub3D(center,CaptainWorldPosition()))>1.30f)return false;
    target.kind=SailInteractionTargetKind::FixedMain;target.index=0;
    target.position=center;target.openAmount=g_game.fixedShipSailOpen;return true;
}

std::vector<WalkInteractionTarget> GatherNearbyWalkInteractionCandidates()
{
    std::vector<WalkInteractionTarget> targets;
    if (!WalkInteractionListAvailable())
    {
        return targets;
    }

    if (PlayerCannonActive())return targets;
    if (NavalRuntimeActive() && IsWorldDeckWalk())
        for (size_t i=0;i<g_game.shipStations.size();++i)
        {
            const float distance=PlayerCannonInteractionDistance(i);
            if(distance<=1.35f)AddWalkInteractionTarget(targets,WalkInteractionKind::PlayerCannon,static_cast<int>(i),distance,"OPERATE CANNON");
        }
    if (TownCellarLadderActive()) return targets;
    if (g_game.playerHealth > 0)
    {
        const auto player = ProgressionPlayerWorldPosition();
        for (int i = 0; i < static_cast<int>(g_game.deathDropBags.size()); ++i)
        {
            const auto& bag = g_game.deathDropBags[static_cast<size_t>(i)];
            const XMFLOAT3 world{bag.x, bag.floating ? PlayerWaterSurfaceY({bag.x, bag.y, bag.z}) : bag.y, bag.z};
            const float distance = Length2D(player, world);
            if (bag.worldSeed == g_game.worldSeed && distance <= 2.6f && std::abs(player.y - world.y) <= 3.0f)
                AddWalkInteractionTarget(targets, WalkInteractionKind::DeathDropBag, i, distance, "RECOVER BELONGINGS");
        }
    }
    for (const bool ascending : {true,false})
    {
        float distance=0;
        if (TownCellarLadderCanStart(ascending,distance))
            AddWalkInteractionTarget(targets,WalkInteractionKind::TownCellarLadder,ascending?1:0,
                distance,ascending?"CLIMB UP TO ROOM":"CLIMB DOWN TO CELLAR");
    }

    if (IsShipBattleActive())
    {
        if (g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
        {
            for (int i = 0; i < static_cast<int>(g_game.lootContainers.size()); ++i)
            {
                const LootContainer& container = g_game.lootContainers[static_cast<size_t>(i)];
                const float distance = Length2D(g_game.captainPosition, container.position);
                if (!container.emptied && distance <= 2.2f)
                    AddWalkInteractionTarget(targets, WalkInteractionKind::LootContainer, i, distance, "SEARCH BODY");
            }
        }
        if (g_game.shipBattlePhase == ShipBattlePhase::Boarding && !HasShipBattleEnemiesAlive())
        {
            ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex());
            if (enemy && enemy->grappleLocked && enemy->hull > 0)
            {
                const XMFLOAT3 enemyOrigin = ShipVisualLocalToWorld(enemy->position, g_game.shipPosition, g_game.shipYaw);
                const XMFLOAT3 enemyHelm = ShipVisualLocalToWorld({0.0f, DeckGroundY(), -3.6f}, enemyOrigin, enemy->yaw);
                const float distance = Length2D(g_game.captainPosition, enemyHelm);
                if (distance <= 3.0f)
                    AddWalkInteractionTarget(targets, WalkInteractionKind::EnemyHelm, 0, distance, "SECURE ENEMY HELM");
            }
        }
    }
    if (IsWorldSwimming() || IsWorldIslandWalk())
    {
        int side = 1;
        int ship = 0;
        XMFLOAT3 snap{};
        XMFLOAT3 deck{};
        if (!g_game.playerClimbingShipLadder && FindNearestWorldShipBoardingSide(
                kWorldShipBoardingInteractionDistance, side, snap, deck))
        {
            FindNavalLadderForActor(g_game.captainPosition, kWorldShipBoardingInteractionDistance,
                IsWorldIslandWalk(), ship, side, snap, deck, -1, true);
            AddWalkInteractionTarget(
                targets,
                WalkInteractionKind::BoardShip,
                side,
                Length2D(g_game.captainPosition, snap),
                !ShipBoardingLadderDeployed(ship, side) ? "PULL LADDER RELEASE ROPE" :
                    ship > 0 ? (side < 0 ? "CLIMB ENEMY PORT LADDER" : "CLIMB ENEMY STARBOARD LADDER") :
                        (side < 0 ? "CLIMB PORT LADDER" : "CLIMB STARBOARD LADDER"), false, ship);
        }
    }
    {
        int ship = 0, side = 1;
        float distance = 0.0f;
        if (FindNavalLadderDeckControl(CaptainWorldPosition(), ship, side, distance))
        {
            const bool deployed = ShipBoardingLadderDeployed(ship, side);
            AddWalkInteractionTarget(targets, WalkInteractionKind::BoardingLadderControl, side, distance,
                deployed ? (side < 0 ? "STOW PORT LADDER" : "STOW STARBOARD LADDER") :
                    (side < 0 ? "LOWER PORT LADDER" : "LOWER STARBOARD LADDER"), false, ship);
        }
    }
    if (!IsShipBattleActive() &&
        !IsWorldSwimming())
    {
        if (HomePortNoticeBoardIsAvailable())
        {
            const float distance = Length2D(g_game.captainPosition, HomePortNoticeBoardWorldPosition());
            if (distance <= 2.7f)
                AddWalkInteractionTarget(targets, WalkInteractionKind::NoticeBoard, 0, distance, "OPEN QUEST BOARD");
        }
        if (HarborCourierDispatcherIsAvailable())
        {
            const float distance = Length2D(
                g_game.captainPosition,
                HarborCourierDispatcherWorldPosition());
            if (distance <= 2.5f)
            {
                AddWalkInteractionTarget(
                    targets,
                    WalkInteractionKind::CourierDispatcher,
                    0,
                    distance,
                    "TALK TO HARBOR DISPATCHER");
            }
        }
        constexpr std::array<SideQuestId, 2> courierQuests{
            SideQuestId::TownCourier,
            SideQuestId::PriorityCourier};
        for (SideQuestId courierId : courierQuests)
        {
            if (!QuestCourierContactIsAvailable(courierId))
            {
                continue;
            }
            const float distance = Length2D(
                g_game.captainPosition,
                QuestCourierContactWorldPosition(courierId));
            if (distance <= 2.6f)
            {
                AddWalkInteractionTarget(
                    targets,
                    WalkInteractionKind::QuestCourier,
                    static_cast<int>(courierId),
                    distance,
                    courierId == SideQuestId::PriorityCourier
                        ? "DELIVER LOCKED PRIORITY CARGO"
                        : "DELIVER SEALED PARCEL");
            }
        }
        if (IsIslandInteractionScene() || IsLocalCombatScene() || IsWorldDeckWalk())
        {
            for (int i = 0; i < static_cast<int>(g_game.lootContainers.size()); ++i)
            {
                const LootContainer& container = g_game.lootContainers[static_cast<size_t>(i)];
                if (container.emptied || (container.crewCorpse && HasActiveCombatThreat())) continue;
                const float distance = Length2D(g_game.captainPosition, container.position);
                if (distance <= 2.2f)
                    AddWalkInteractionTarget(targets, WalkInteractionKind::LootContainer, i, distance, "SEARCH BODY");
            }
        }
        for (int i = 0; i < static_cast<int>(g_game.scenePickups.size()); ++i)
        {
            const ScenePickup& pickup = g_game.scenePickups[static_cast<size_t>(i)];
            if (pickup.collected || pickup.pickupLockTimer > 0.0f || !PirateHarvest::CanCollect(pickup)) continue;
            const float distance = Length2D(g_game.captainPosition, pickup.position);
            if (distance <= 2.0f)
                AddWalkInteractionTarget(targets, WalkInteractionKind::ScenePickup, i, distance, ScenePickupInteractionLabel(pickup));
        }

        if (IsAtShipHelm())
        {
            const XMFLOAT3 actorLocal = g_game.scene == SceneKind::WorldMap
                ? g_game.captainLocal
                : g_game.captainPosition;
            AddWalkInteractionTarget(
                targets,
                WalkInteractionKind::ShipHelm,
                0,
                Length2D(actorLocal, ShipHelmLocalPosition()),
                "TAKE HELM");
        }

        if(CabinMenuAtEntrance())
            AddWalkInteractionTarget(targets,WalkInteractionKind::CabinMenu,0,
                Length2D(g_game.captainLocal,FixedShipPoint({0,1.34f,-3.18f})),"CABIN MANAGEMENT");

        if (IsShipDeckInteraction())
        {
            const int damageSpot = NearestHullDamageSpot(InteractionPosition(), 0.95f);
            if (damageSpot >= 0)
            {
                AddWalkInteractionTarget(
                    targets,
                    WalkInteractionKind::HullRepair,
                    damageSpot,
                    Length2D(InteractionPosition(), HullDamageSpotScenePosition(damageSpot)),
                    damageSpot>=2 ? "PATCH BOTTOM -3 SUPPLIES" : "PATCH DECK -2 SUPPLIES");
            }

            SailInteractionTarget sail;
            if (FindNearbySailInteractionTarget(sail))
            {
                WalkInteractionTarget target;
                target.kind = WalkInteractionKind::Sail;
                target.index = sail.index;
                target.secondaryIndex = static_cast<int>(sail.kind);
                target.distance = Length3DLocal(Sub3D(sail.position, CaptainWorldPosition()));
                target.hold = true;
                target.key = WalkInteractionKey(target.kind, target.index, target.secondaryIndex);
                target.sail = sail;
                std::snprintf(target.label, sizeof(target.label), "%s", sail.openAmount > 0.50f ? "REEF SAIL" : "RAISE SAIL");
                targets.push_back(target);
            }

            const XMFLOAT3 actor = IsWorldDeckWalk() ? CaptainWorldPosition() : g_game.captainPosition;
            for (int i = 0; i < static_cast<int>(g_game.shipStations.size()); ++i)
            {
                const ShipStation& station = g_game.shipStations[static_cast<size_t>(i)];
                if (!IsShipStationAvailableForCurrentHull(station) || station.area != g_game.shipArea) continue;
                if (station.kind == ShipStationKind::Sail &&
                    sail.kind == SailInteractionTargetKind::Station &&
                    sail.index == i)
                {
                    continue;
                }
                const float distance = Length3DLocal(Sub3D(actor, ShipStationScenePosition(station)));
                if (distance > 1.35f) continue;
                char label[128]{};
                std::snprintf(
                    label,
                    sizeof(label),
                    station.kind == ShipStationKind::StorageChest ? "OPEN SHIP CHEST" : "USE %s",
                    station.kind == ShipStationKind::StorageChest ? "" : StationName(station.kind));
                AddWalkInteractionTarget(targets, WalkInteractionKind::ShipStation, i, distance, label);
            }
        }

        if (IsIslandInteractionScene())
        {
            for (int i = 0; i < static_cast<int>(g_game.sceneRecruits.size()); ++i)
            {
                const SceneRecruit& recruit = g_game.sceneRecruits[static_cast<size_t>(i)];
                if (recruit.hired) continue;
                const float distance = Length2D(g_game.captainPosition, recruit.position);
                if (distance <= 1.95f)
                {
                    char label[128]{};
                    std::snprintf(label, sizeof(label), "TALK TO %s", recruit.name[0] ? recruit.name : "SAILOR");
                    AddWalkInteractionTarget(targets, WalkInteractionKind::Recruit, i, distance, label);
                }
            }
            for (int i = 0; i < g_game.sceneShopCount; ++i)
            {
                const XMFLOAT3 merchantPosition = ShopMerchantPosition(i);
                const float distance = Length2D(g_game.captainPosition, merchantPosition);
                if (distance <= kMerchantInteractionRange)
                {
                    char label[128]{};
                    const ShopKind shop = g_game.sceneShopKinds[static_cast<size_t>(i)];
                    std::snprintf(label, sizeof(label), "TALK TO %s", ShopName(shop));
                    AddWalkInteractionTarget(targets, WalkInteractionKind::Merchant, i, distance, label);
                }
            }
        }

        if (!HasAliveLandingEnemy())
        {
            const XMFLOAT3 actor = CaptainWorldPosition();
            for (int i = 0; i < ActiveCrewCount(); ++i)
            {
                if (!CrewAvailableForNarrative(i)) continue;
                const float distance = Length2D(actor, CrewNarrativePosition(i));
                if (distance > 1.85f) continue;
                const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
                char label[128]{};
                std::snprintf(label, sizeof(label), "TALK TO %s", member.name[0] ? member.name : "CREW MATE");
                AddWalkInteractionTarget(targets, WalkInteractionKind::CrewMate, i, distance, label);
            }
        }
    }

    return targets;
}

inline bool WalkInteractionWorldPoint(const WalkInteractionTarget& target,XMFLOAT3& point)
{
    const auto valid=[](int i,size_t count){return i>=0&&size_t(i)<count;};
    const auto ownShip=[](XMFLOAT3 local){return g_game.scene==SceneKind::WorldMap?
        ShipVisualLocalToWorld(local,g_game.shipPosition,g_game.shipYaw):local;};
    switch(target.kind){
    case WalkInteractionKind::ScenePickup:
        if(!valid(target.index,g_game.scenePickups.size()))return false;
        point=g_game.scenePickups[size_t(target.index)].position;point.y+=.10f;return true;
    case WalkInteractionKind::LootContainer:
        if(!valid(target.index,g_game.lootContainers.size()))return false;
        point=g_game.lootContainers[size_t(target.index)].position;point.y+=.28f;return true;
    case WalkInteractionKind::DeathDropBag:{
        if(!valid(target.index,g_game.deathDropBags.size()))return false;
        const auto& bag=g_game.deathDropBags[size_t(target.index)];
        point={bag.x,bag.floating?PlayerWaterSurfaceY({bag.x,bag.y,bag.z}):bag.y,bag.z};point.y+=.20f;return true;}
    case WalkInteractionKind::NoticeBoard:point=HomePortNoticeBoardWorldPosition();point.y+=1.f;return true;
    case WalkInteractionKind::CourierDispatcher:point=HarborCourierDispatcherWorldPosition();point.y+=.38f;return true;
    case WalkInteractionKind::QuestCourier:point=QuestCourierContactWorldPosition(static_cast<SideQuestId>(target.index));point.y+=.38f;return true;
    case WalkInteractionKind::ShipHelm:
        // Match the rendered wheel pivots, rather than the captain's standing point.
        point=ownShip(ShipHullPoint(g_ownShipHullKind,OwnShipIsWarship()?
            pirate::fixed_ship::Point{0.f,8.9100008f,-11.5200005f}:pirate::fixed_ship::Point{0.f,4.24f,-4.48f}));
        return true;
    case WalkInteractionKind::CabinMenu:point=ownShip(FixedShipPoint({0,1.34f,-3.18f}));point.y+=.65f;return true;
    case WalkInteractionKind::HullRepair:point=HullDamageSpotScenePosition(target.index);point.y+=.15f;return true;
    case WalkInteractionKind::Sail:point=target.sail.position;return true;
    case WalkInteractionKind::ShipStation:
    case WalkInteractionKind::PlayerCannon:
        if(!valid(target.index,g_game.shipStations.size()))return false;
        point=ShipStationScenePosition(g_game.shipStations[size_t(target.index)]);point.y+=.40f;return true;
    case WalkInteractionKind::Recruit:
        if(!valid(target.index,g_game.sceneRecruits.size()))return false;
        point=g_game.sceneRecruits[size_t(target.index)].position;point.y+=.38f;return true;
    case WalkInteractionKind::Merchant:
        if(target.index<0||target.index>=g_game.sceneShopCount)return false;
        point=ShopMerchantPosition(target.index);point.y+=.38f;return true;
    case WalkInteractionKind::CrewMate:
        if(target.index<0||target.index>=ActiveCrewCount())return false;
        point=CrewNarrativePosition(target.index);point.y+=.38f;return true;
    case WalkInteractionKind::TownCellarLadder:{
        const auto* building=TownCellarLadderBuilding();if(!building)return false;
        point=TownCellarFoot(*building,target.index==1?0:pirate::town_cellar::kAscendingFeet.size()-1);point.y+=.45f;return true;}
    case WalkInteractionKind::BoardingLadderControl:
        if(!NavalLadderShipValid(target.secondaryIndex))return false;
        point=NavalLadderDeckPoint(target.secondaryIndex,target.index);point.y+=.25f;return true;
    case WalkInteractionKind::BoardShip:
        if(!NavalLadderShipValid(target.secondaryIndex))return false;
        point=ShipBoardingLadderDeployed(target.secondaryIndex,target.index)?
            NavalLadderEntry(target.secondaryIndex,target.index,CaptainWorldPosition(),IsWorldIslandWalk()):
            NavalLadderReleaseEntry(target.secondaryIndex,target.index,CaptainWorldPosition(),IsWorldIslandWalk());
        point.y+=.35f;return true;
    case WalkInteractionKind::EnemyHelm:{
        const auto* enemy=ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex());if(!enemy)return false;
        const auto origin=ShipVisualLocalToWorld(enemy->position,g_game.shipPosition,g_game.shipYaw);
        point=ShipVisualLocalToWorld({0,DeckGroundY(),-3.6f},origin,enemy->yaw);point.y+=.60f;return true;}
    // Leaving a gun is an action on the current camera, without a false pin.
    default:return false;
    }
}
uint64_t RefreshWalkInteractionHover(const std::vector<WalkInteractionTarget>& targets)
{
    g_selectedWalkInteractionKey=0;
    if(targets.empty()||!g_walkInteractionProject||!g_walkInteractionPointer)return 0;
    PirateInteractionFocus::Pointer pointer;
    if(!g_walkInteractionPointer(pointer))return 0;
    float best=2.f,bestDistance=0.f;
    for(const auto& target:targets){
        float x=0,y=0;if(!g_walkInteractionProject(target,x,y))continue;
        const float score=PirateInteractionFocus::HoverDistance(pointer,x,y);
        if(score<0)continue;
        const bool closer=score<best-.00001f;
        const bool tied=std::abs(score-best)<=.00001f;
        if(closer||(tied&&(target.distance<bestDistance||
            (target.distance==bestDistance&&target.key<g_selectedWalkInteractionKey)))){
            best=score;bestDistance=target.distance;g_selectedWalkInteractionKey=target.key;
        }
    }
    return g_selectedWalkInteractionKey;
}
std::vector<WalkInteractionTarget> GatherWalkInteractionTargets()
{
    auto targets=GatherNearbyWalkInteractionCandidates();
    const auto key=RefreshWalkInteractionHover(targets);
    if(!key){targets.clear();return targets;}
    const auto selected=std::find_if(targets.begin(),targets.end(),[&](const auto& target){return target.key==key;});
    if(selected==targets.end()){targets.clear();return targets;}
    const auto index=size_t(selected-targets.begin());
    if(index)targets[0]=targets[index];
    targets.resize(1);return targets;
}

bool FindSelectedWalkInteractionTarget(WalkInteractionTarget& selected)
{
    const std::vector<WalkInteractionTarget> targets = GatherWalkInteractionTargets();
    const auto it = std::find_if(
        targets.begin(),
        targets.end(),
        [](const WalkInteractionTarget& target)
        {
            return target.key == g_selectedWalkInteractionKey;
        });
    if (it == targets.end())
    {
        selected = {};
        return false;
    }
    selected = *it;
    return true;
}

bool ActivateWalkInteractionTarget(const WalkInteractionTarget& target)
{
    switch (target.kind)
    {
    case WalkInteractionKind::PlayerCannon:
        return target.index>=0 && EnterPlayerCannon(static_cast<size_t>(target.index));
    case WalkInteractionKind::LeavePlayerCannon:
        if(g_playerCannonInteractHeld)return false;
        g_playerCannonInteractHeld=true;ExitPlayerCannon(true);return true;
    case WalkInteractionKind::DeathDropBag:
        return CollectDeathDropBag(target.index);
    case WalkInteractionKind::BoardShip:
        return TryBoardShipViaLadder();
    case WalkInteractionKind::BoardingLadderControl:
    {
        int ship = 0, side = 1;
        float distance = 0.0f;
        if (!FindNavalLadderDeckControl(CaptainWorldPosition(), ship, side, distance) ||
            ship != target.secondaryIndex || side != target.index) return false;
        const bool deployed = !ShipBoardingLadderDeployed(ship, side);
        if (!SetShipBoardingLadderDeployed(ship, side, deployed, true)) return false;
        LogMessage(deployed ? L"Boarding ladder lowered. Gate open." : L"Boarding ladder stowed. Gate closed.");
        return true;
    }
    case WalkInteractionKind::TownCellarLadder:
        return BeginTownCellarLadder(target.index==1);
    case WalkInteractionKind::NoticeBoard:
        return BeginHomePortNoticeBoardNarrative();
    case WalkInteractionKind::CourierDispatcher:
        return BeginHarborCourierDispatcherNarrative();
    case WalkInteractionKind::QuestCourier:
        return CompleteCourierDelivery(static_cast<SideQuestId>(target.index));
    case WalkInteractionKind::LootContainer:
        OpenLootContainer(target.index);
        return true;
    case WalkInteractionKind::ScenePickup:
        return CollectScenePickup(target.index);
    case WalkInteractionKind::ShipHelm:
        EnterShipSteering();
        return true;
    case WalkInteractionKind::EnemyHelm:
    {
        ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex());
        if (!enemy) return false;
        enemy->surrendered = true;
        g_game.enemyHelmSecured = true;
        BeginShipBattleVictory();
        LogMessage(L"Enemy helm secured. The ship is under your control.");
        return true;
    }
    case WalkInteractionKind::HullRepair:
        return TryStartPlayerHullRepair();
    case WalkInteractionKind::CabinMenu:
        return OpenCabinMenu();
    case WalkInteractionKind::ShipStation:
        if (target.index < 0 || target.index >= static_cast<int>(g_game.shipStations.size())) return false;
        g_game.pendingRecruitIndex = -1;
        UseShipStation(static_cast<size_t>(target.index), -1);
        LogMessage(L"Station used.");
        return true;
    case WalkInteractionKind::Recruit:
        return TryHireSceneRecruit(target.index);
    case WalkInteractionKind::Merchant:
        return BeginMerchantNarrative(target.index);
    case WalkInteractionKind::CrewMate:
        return BeginCrewNarrative(target.index);
    case WalkInteractionKind::Sail:
    case WalkInteractionKind::None:
    default:
        return false;
    }
}

void TryUse()
{
    WalkInteractionTarget selected;
    if(FindSelectedWalkInteractionTarget(selected)&&selected.kind!=WalkInteractionKind::Sail)
        ActivateWalkInteractionTarget(selected);
}

void PressSelectedWalkInteraction()
{
    WalkInteractionTarget selectedTarget;
    const bool hasSelectedTarget = FindSelectedWalkInteractionTarget(selectedTarget);

    // A new physical press starts a new interaction transaction. Clear a
    // consumed/missed-key-up sail state before acting on the target that the
    // HUD currently highlights.
    ReleaseSailHoldInteraction();
    if (hasSelectedTarget && selectedTarget.kind == WalkInteractionKind::Sail)
    {
        g_game.sailHoldRequired = 0.75f;
        g_game.sailHoldTimer = 0.0f;
        g_game.sailHoldProgress = 0.0f;
        g_game.sailHoldArmed = true;
        return;
    }
    if (hasSelectedTarget)
    {
        ActivateWalkInteractionTarget(selectedTarget);
        return;
    }

    // A missed gaze is a miss: no proximity-only fallback may activate.
}
