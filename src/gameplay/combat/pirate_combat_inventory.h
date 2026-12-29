#include "gameplay/inventory/pirate_inventory_drop_original_cpu.h"
#include "gameplay/inventory/pirate_inventory_insert.h"
#include "gameplay/inventory/pirate_inventory_consume.h"

void TryFire()
{
    if (IsShipBattleActive())
    {
        FireShipBattleCannon();
        return;
    }
    LogMessage(L"Sea battle controls are disabled for the grid map.");
}

void DamageCaptain(size_t captainIndex, int damage, const XMFLOAT3& impactPosition)
{
    if (captainIndex >= g_game.captains.size())
    {
        return;
    }

    Captain& captain = g_game.captains[captainIndex];
    if (captain.defeated)
    {
        return;
    }

    captain.hull -= damage;
    g_game.effects.push_back({impactPosition, Color(1.0f, 0.74f, 0.18f), 0.0f, 0.55f, 1.8f});
    if (captain.hull <= 0)
    {
        captain.defeated = true;
        g_game.ship.gold += 80 + captain.requiredInfamy;
        g_game.ship.infamy += 30;
        g_game.effects.push_back({{captain.position.x, 1.0f, captain.position.z}, Color(1.0f, 0.32f, 0.12f), 0.0f, 1.1f, 4.0f});
        LogMessage(L"Captain defeated.");
    }
    else
    {
        LogMessage(L"Cannon shot hit.");
    }
}

XMFLOAT3 EnemyShipImpactPosition(int enemyIndex, float deckOffset = 0.0f)
{
    const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(enemyIndex, g_game);
    if (!enemy)
    {
        enemy = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex(), g_game);
    }
    const XMFLOAT3 position = enemy ? enemy->position : g_game.enemyShipPosition;
    const float sideNudge = enemy ? ShipBattleSideSign(enemy->side) * deckOffset : deckOffset;
    return {
        position.x + sideNudge,
        DeckGroundY() + 1.4f,
        position.z - 0.8f};
}

XMFLOAT3 EnemyShipImpactPosition(float sideOffset = 0.0f)
{
    return EnemyShipImpactPosition(AssaultShipBattleEnemyIndex(), sideOffset);
}

void DamageFootUnit(size_t unitIndex, int damage, const XMFLOAT3& sourcePosition, float knockbackForce, bool critical = false, bool rangedHit = false);
void ClearPlayerMeleeAction();
float FootUnitMeleeCollisionHeight(const FootUnit& unit);
void TryUsePlayerGrapple();
int PlayerAmmoCount();
bool ConsumePlayerAmmo();
int PlayerArrowCount();
bool ConsumePlayerArrow();
int PlayerPowderFlaskCount();
bool ConsumePlayerPowderFlask();

void ReturnShipBattleCrewAboard()
{
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewLifeState == CrewCombatLifeState::Dead ||
            unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount())
        {
            continue;
        }

        CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
        member.health = std::clamp(unit.health, 0, member.maxHealth);
        member.aboardShip = true;
        member.returningToShip = false;
        member.returnTimer = 0.0f;
        if (g_navalVoyageActive)
        {
            g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = unit.navalDeckLocal;
            g_game.deckCrewAreas[static_cast<size_t>(unit.crewIndex)] = ShipArea::Deck;
            member.deckYaw = unit.navalDeckYaw;
            continue;
        }
        g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = {
            static_cast<float>(unit.crewIndex % 2 == 0 ? -1.5f : 1.5f),
            DeckGroundY(),
            -2.6f + static_cast<float>(unit.crewIndex / 2) * 1.0f};
    }
}

bool EndShipBattleToMap(const wchar_t* message, bool captainRecovery = false)
{
    if (g_navalTestActive) { FinishNavalTest(message); return true; }
    if (!IsShipBattleActive() || g_game.ship.hull <= 0) return false;
    if (g_navalVoyageActive)
    {
        UpdateNavalCaptainLocation();
        if (captainRecovery)
        {
            // The recovery owner has already captured the death bag. This is
            // the only nonphysical exit, and it must not grant any reward.
            if (g_game.playerHealth > 0 || !ResolveNavalCrewForRecovery()) return false;
        }
        else if (!CanCompleteFormalNavalSession()) return false;
    }
    if (g_navalVoyageActive)
    {
        const auto outcome = captainRecovery ? PirateProgression::EncounterOutcome::Cancelled :
            (g_game.shipBattleWon && g_game.shipBattleScuttling ? PirateProgression::EncounterOutcome::Victory :
                PirateProgression::EncounterOutcome::Retreated);
        const auto event = CurrentFormalNavalOutcome(outcome);
        if (!event.temporarySession && !ConsumeEncounterResolved(event)) return false;
    }
    // Keep the settlement latch intact on every rejected exit.
    g_game.shipBattleScuttling = false;
    if (g_game.scene == SceneKind::ShipDeck)
    {
        g_game.captainLocal = g_game.captainPosition;
        g_game.captainY = g_game.captainPosition.y;
    }
    ReturnShipBattleCrewAboard();
    ClearFormalNavalSession();
    // EnterShipBattle took ownership of the shared actor vectors. Force the
    // next normal island preparation even if the nearest island did not change.
    g_loadedWorldIslandInteractions = -1;
    if (g_game.activePirateGridIndex >= 0 &&
        g_game.activePirateGridIndex < static_cast<int>(g_game.pirateGrids.size()))
    {
        PirateGrid& contact = g_game.pirateGrids[static_cast<size_t>(g_game.activePirateGridIndex)];
        const ShipBattleEnemyShip& primary = g_game.enemyShips[0];
        if (!contact.defeated && primary.hull > 0)
        {
            contact.worldPosition = primary.worldPosition;
            contact.worldPositionInitialized = true;
        }
    }
    if (g_game.activePirateGridIndex >= 0 &&
        g_game.activePirateGridIndex < static_cast<int>(g_game.pirateGrids.size()) &&
        g_game.pirateGrids[static_cast<size_t>(g_game.activePirateGridIndex)].gridX == 999)
    {
        g_game.pirateGrids.erase(g_game.pirateGrids.begin() + g_game.activePirateGridIndex);
    }
    g_game.shipBattleActive = false;
    g_game.navalHudHidden = false;
    g_game.shipBattlePhase = ShipBattlePhase::None;
    g_game.activePirateGridIndex = -1;
    g_game.enemyShips = {};
    g_game.enemyShipCount = 0;
    g_game.boardingEnemyShipIndex = 0;
    SyncPrimaryEnemyShipFields();
    g_game.shipBattleBoardersSpawned = false;
    g_game.shipBattleWon = false;
    g_game.shipBattleLost = false;
    g_game.enemyHelmSecured = false;
    g_game.seaEncounter.choiceOpen = false;
    g_game.seaEncounter.sightingTimer = 0.0f;
    g_game.seaEncounter.preparationTimer = 0.0f;
    g_game.seaEncounter.escapeHoldTimer = 0.0f;
    g_game.seaEncounter.protectionDistance = std::max(g_game.seaEncounter.protectionDistance, 1200.0f);
    g_game.selectedBroadsideSide = BroadsideSide::Port;
    g_game.selectedCannonAmmo = CannonAmmoKind::Round;
    g_game.cannonCommandCooldown = 0.0f;
    g_game.footUnits.clear();
    g_game.footShots.clear();
    g_game.scenePickups.clear();
    g_game.lootContainers.clear();
    g_game.lootContainerOpen = false;
    g_game.activeLootContainer = -1;
    g_game.sceneRecruits.clear();
    g_game.deckHazards.clear();
    g_game.shipBattleFirePressure = 0.0f;
    g_game.shipBattleArrowWarning = 0.0f;
    g_game.grappleActive = false;
    g_game.grappleCooldown = 0.0f;
    g_game.grappleTimer = 0.0f;
    g_game.grappleDuration = 0.0f;
    g_game.playerGrappleActive = false;
    g_game.playerGrappleFiring = false;
    g_game.playerGrappleRetracting = false;
    g_game.playerGrappleCooldown = 0.0f;
    g_game.playerGrappleCooldownMax = 0.0f;
    g_game.playerGrappleCooldownFlashTimer = 0.0f;
    g_game.playerGrappleTimer = 0.0f;
    g_game.playerGrappleFireTimer = 0.0f;
    g_game.playerGrappleFireDuration = 0.0f;
    g_game.playerGrappleRetractTimer = 0.0f;
    g_game.playerGrappleRetractDuration = 0.0f;
    g_game.playerGrappleTargetUnit = -1;
    g_game.playerGrappleHitUnit = -1;
    g_game.playerGrappleHasAnchor = false;
    g_game.playerGrappleAutoAnchor = false;
    g_game.playerGrappleHoldRequired = false;
    g_game.playerGrapplePullsTarget = false;
    g_game.projectiles.clear();
    g_game.navalCannonDischarges.clear();
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::ShipSteering;
    g_game.firstPerson = false;
    g_game.mapHasSelection = false;
    SyncWorldMapViewToShip();
    if (g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, true);
    }
    LogMessage(message);
    return true;
}

void BeginShipBattleVictory()
{
    if (g_navalTestActive) { BeginNavalTestReturn(); return; }
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }

    g_game.enemyHelmSecured = false;
    if (g_navalVoyageActive)
    {
        BeginFormalNavalReturn();
        return;
    }

    ReturnShipBattleCrewAboard();
    g_game.footUnits.erase(
        std::remove_if(
            g_game.footUnits.begin(),
            g_game.footUnits.end(),
            [](const FootUnit& unit)
            {
                return unit.team == UnitTeam::Enemy;
}),
        g_game.footUnits.end());
    g_game.footShots.clear();
    g_game.shipBattlePhase = ShipBattlePhase::VictoryChoice;
    g_game.shipBattleWon = true;
    SyncPrimaryEnemyShipFields();
    g_game.enemyShipHull = std::max(0, g_game.enemyShipHull);
    LogMessage(L"Enemy ship beaten. Choose 1 sink or 2 loot.");
}

bool HasShipBattleEnemyShipThreats()
{
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (enemy.active && !IsShipBattleEnemySinking(enemy) && !enemy.surrendered)
        {
            return true;
        }
    }
    return false;
}

// Implemented in simulation; explicit normal keeps the shared declaration's default there.
void SpawnMaterialExplosion(const XMFLOAT3& position, float burstDuration, float radius,
    float yaw, ExplosionStyle style, const XMFLOAT3& surfaceNormal);
void SpawnMaterialExplosion(const XMFLOAT3& position, float burstDuration, float radius,
    float yaw, ExplosionStyle style, const XMFLOAT3& surfaceNormal, float soundDelay, int surfaceOverride,
    const WaterImpactInput& waterInput = {});

void SinkShipBattleEnemy(ShipBattleEnemyShip& enemy, const XMFLOAT3& impactPosition)
{
    if (enemy.sinkingTimer <= 0.0f)
    {
        enemy.hull = 0;
        enemy.sinkingTimer = 0.001f;
        enemy.worldVelocity = {};
        enemy.angularVelocity = 0.0f;
        enemy.reload = 999.0f;
        enemy.grappleTimer = 0.0f;
        enemy.grappleLocked = false;
        enemy.velocity = {0.0f, 0.0f, 0.0f};
        // Anchor the blast in world space so sailing away cannot carry it along.
        const bool worldBattle = IsShipBattleActive() && g_game.scene == SceneKind::WorldMap;
        const XMFLOAT3 blast = worldBattle ? ShipVisualLocalToWorld(impactPosition, g_game.shipPosition, g_game.shipYaw) : impactPosition;
        SpawnMaterialExplosion(blast,1.8f,3.2f,enemy.yaw,ExplosionStyle::HighExplosive,
            {0,1,0},0.0f,static_cast<int>(ExplosionSurfaceKind::Wood));
        LogMessage(enemy.role == EnemyShipRole::Support ? L"Support ship is sinking." : L"Assault ship is sinking.");
    }
}

void DamageEnemyShipHull(int enemyIndex, int damage, const XMFLOAT3& impactPosition, float blastRadius = 3.0f,
    bool worldImpact = false, bool damageCrew = true)
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }

    ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(enemyIndex);
    if (!enemy || IsShipBattleEnemySinking(*enemy))
    {
        return;
    }
    const int finalDamage = std::max(1, damage);
    enemy->hull = std::max(0, enemy->hull - finalDamage);
    const bool shipLocal = !worldImpact && g_game.scene == SceneKind::WorldMap;
    if (!worldImpact) // Naval cannon impacts already emitted the material explosion.
        g_game.effects.push_back({impactPosition, Color(1.0f,0.48f,0.12f),0.0f,0.85f,2.4f,shipLocal});
    const XMFLOAT3 actorImpact = worldImpact && !NavalRuntimeActive()
        ? ShipVisualWorldToLocal(impactPosition,g_game.shipPosition,g_game.shipYaw) : impactPosition;

    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        FootUnit& unit = g_game.footUnits[i];
        if (!damageCrew || !unit.alive || unit.team != UnitTeam::Enemy)
        {
            continue;
        }
        const float distance = worldImpact ? Length3D(Sub3D(unit.position,actorImpact)) : Length2D(unit.position,actorImpact);
        if (distance <= blastRadius)
        {
            DamageFootUnit(i, std::max(4, finalDamage / 2), actorImpact, 2.6f, false);
        }
    }

    if (enemy->hull <= 0)
    {
        SinkShipBattleEnemy(*enemy,worldImpact ?
            ShipVisualWorldToLocal(impactPosition,g_game.shipPosition,g_game.shipYaw) : impactPosition);
    }
    SyncPrimaryEnemyShipFields();
}

void DamageEnemyShipHull(int damage, const XMFLOAT3& impactPosition, float blastRadius = 3.0f)
{
    DamageEnemyShipHull(AssaultShipBattleEnemyIndex(), damage, impactPosition, blastRadius);
}

void CycleBroadsideSide()
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }

    g_game.selectedBroadsideSide = g_game.selectedBroadsideSide == BroadsideSide::Port
        ? BroadsideSide::Starboard
        : BroadsideSide::Port;
    wchar_t message[128]{};
    std::swprintf(message, std::size(message), L"Broadside selected: %hs.", BroadsideSideName(g_game.selectedBroadsideSide));
    LogMessage(message);
}

void CycleCannonAmmo()
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }

    switch (g_game.selectedCannonAmmo)
    {
    case CannonAmmoKind::Round:
        g_game.selectedCannonAmmo = CannonAmmoKind::Chain;
        break;
    case CannonAmmoKind::Chain:
        g_game.selectedCannonAmmo = CannonAmmoKind::Grape;
        break;
    case CannonAmmoKind::Grape:
    default:
        g_game.selectedCannonAmmo = CannonAmmoKind::Round;
        break;
    }

    wchar_t message[128]{};
    std::swprintf(message, std::size(message), L"Cannon shot: %hs.", CannonAmmoName(g_game.selectedCannonAmmo));
    LogMessage(message);
}

void OrderCannonReload()
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }
    if (g_game.cannonCooldown <= 0.05f)
    {
        LogMessage(L"Cannons are already ready.");
        return;
    }
    if (g_game.cannonCommandCooldown > 0.0f)
    {
        LogMessage(L"Cannon crew is still responding.");
        return;
    }

    const float crewEfficiency = CannonCrewEfficiency(g_game.selectedBroadsideSide);
    const float commandBoost = 0.75f + std::max(0.45f, crewEfficiency) * 0.20f + static_cast<float>(PartySkillLevel(SkillKind::Sailor)) * 0.08f;
    g_game.cannonCooldown = std::max(0.0f, g_game.cannonCooldown - commandBoost);
    g_game.cannonCommandCooldown = 3.0f;
    g_game.cannonCrewFatigue = Clamp01(g_game.cannonCrewFatigue + 0.08f + std::max(0.0f, crewEfficiency) * 0.010f);
    g_game.playerMorale = Clamp01(g_game.playerMorale - 0.02f);
    LogMessage(L"Reload command shouted.");
}

// Scatter the actual point of aim, then solve a low ballistic arc. Both sides
// share these errors: nearby shots are steadier, range and deflection worsen
// with distance, and movement prediction is deliberately imperfect.
XMFLOAT3 NavalCannonLaunchVelocity(const XMFLOAT3& muzzle, XMFLOAT3 target,
    const XMFLOAT2& targetVelocity, float speed, float seed, float fatigue = 0.0f, XMFLOAT3* aimedPoint = nullptr)
{
    const float distance = std::max(0.1f, Length2D(muzzle, target));
    const float dx = (target.x - muzzle.x) / distance;
    const float dz = (target.z - muzzle.z) / distance;
    const float errorScale = 1.0f + Clamp01(fatigue) * 0.5f;
    const float deflection = (RandomFromPosition(muzzle, seed + 11.7f) * 2.0f - 1.0f) *
        (0.35f + distance * 0.035f) * errorScale;
    const float rangeError = (RandomFromPosition(muzzle, seed + 37.1f) * 2.0f - 1.0f) *
        (0.50f + distance * 0.065f) * errorScale;
    const float leadTime = NavalCannonLeadTime(distance, speed);
    target.x += targetVelocity.x * leadTime + dz * deflection + dx * rangeError;
    target.z += targetVelocity.y * leadTime - dx * deflection + dz * rangeError;
    target.y += (RandomFromPosition(muzzle, seed + 61.3f) * 2.0f - 1.0f) *
        (0.10f + distance * 0.003f) * errorScale;
    if (aimedPoint) *aimedPoint = target;
    const float flightTime = std::max(0.05f, Length2D(muzzle, target) / speed);
    return {(target.x - muzzle.x) / flightTime,
        (target.y - muzzle.y) / flightTime + 0.5f * kNavalCannonGravity * flightTime,
        (target.z - muzzle.z) / flightTime};
}

using NavalWarshipGunList = std::array<const ShipStation*, pirate::warship_cannons::kGunsPerSide>;

int FindTrainableWarshipGuns(const ShipBattleEnemyShip& target, BroadsideSide broadside,
    NavalWarshipGunList* guns = nullptr)
{
    if (std::abs(g_game.shipAngularVelocity) > 0.12f) return 0;
    const auto world = ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw);
    const auto inverse = XMMatrixInverse(nullptr, world);
    const auto aim = NavalCannonEnemyAimPoint(target);
    const XMFLOAT2 velocity{target.worldVelocity.x, target.worldVelocity.z};
    const float side = ShipBattleSideSign(broadside);
    int count = 0;
    for (const ShipStation& station : g_game.shipStations)
    {
        if (!IsShipStationAvailableForCurrentHull(station) || !CannonMatchesBroadside(station, broadside) ||
            !NavalCannonReady(station.stableId)) continue;
        const int gun = NavalPlayerCannonGun(station);
        if (gun < 0 || !NavalWarshipCannonCanTrain(gun, side, world, inverse, aim, velocity, kNavalFriendlyCannonSpeed)) continue;
        if (!guns) return 1;
        (*guns)[count++] = &station;
        if (count == static_cast<int>(guns->size())) break;
    }
    return count;
}

void FireShipBattleCannon(int commandedTarget)
{
    if (PlayerCannonActive() && !NavalRuntimeActive()) return;
    if (!IsShipBattleActive())
    {
        return;
    }
    if (g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        LogMessage(L"Choose the enemy ship's fate.");
        return;
    }
    if (g_game.ship.cannons <= 0)
    {
        LogMessage(L"No cannons ready on this ship.");
        return;
    }
    int sideCannons = NavalRuntimeActive() ? NavalReadyCannonCount(g_game.selectedBroadsideSide) :
        MountedCannonCountForSide(g_game.selectedBroadsideSide);
    if (sideCannons <= 0)
    {
        if (NavalRuntimeActive()) { LogMessage(L"No staffed, loaded cannon on the selected side."); return; }
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"No cannons on %hs side.", BroadsideSideName(g_game.selectedBroadsideSide));
        LogMessage(message);
        return;
    }
    if (!NavalRuntimeActive() && g_game.cannonCooldown > 0.0f)
    {
        LogMessage(L"Cannons are reloading.");
        return;
    }
    int targetEnemyIndex = commandedTarget >= 0 ? commandedTarget : ShipBattleEnemyIndexForSide(g_game.selectedBroadsideSide);
    if (NavalRuntimeActive() && targetEnemyIndex >= 0)
    {
        const ShipBattleEnemyShip* candidate = ActiveShipBattleEnemy(targetEnemyIndex, g_game);
        if (!candidate || candidate->surrendered || NavalFriendlyAboardEnemy(targetEnemyIndex)) targetEnemyIndex = -1;
    }
    if (targetEnemyIndex < 0)
    {
        float bestDistance = 9999.0f;
        for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        {
            const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
            if (!enemy || IsShipBattleEnemySinking(*enemy) ||
                (NavalRuntimeActive() && (enemy->surrendered || NavalFriendlyAboardEnemy(i))))
            {
                continue;
            }
            const float distance = ShipBattleEnemyDistance(*enemy);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                targetEnemyIndex = i;
            }
        }
    }
    ShipBattleEnemyShip* targetEnemy = ActiveShipBattleEnemy(targetEnemyIndex);
    if (!targetEnemy || IsShipBattleEnemySinking(*targetEnemy) ||
        (NavalRuntimeActive() && (targetEnemy->surrendered || NavalFriendlyAboardEnemy(targetEnemyIndex))))
    {
        if (NavalRuntimeActive())
            for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
            {
                const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
                if (enemy && !IsShipBattleEnemySinking(*enemy) && !enemy->surrendered && NavalFriendlyAboardEnemy(i))
                {
                    LogMessage(L"Cannon safety: lines, gangway or friendlies aboard. Cast off and recall friendlies before firing.");
                    return;
                }
            }
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"No enemy ship on %hs side.", BroadsideSideName(g_game.selectedBroadsideSide));
        LogMessage(message);
        return;
    }
    const bool automaticWarship = commandedTarget >= 0 && NavalRuntimeActive() && OwnShipIsWarship();
    const int readyCannons = sideCannons;
    NavalWarshipGunList trainableGuns{};
    if (automaticWarship)
    {
        sideCannons = FindTrainableWarshipGuns(*targetEnemy, g_game.selectedBroadsideSide, &trainableGuns);
        if (sideCannons == 0) return;
    }
    int& ammoStock = CannonAmmoStock(g_game.selectedCannonAmmo);
    // A large battery may have more loaded guns than the remaining stock.
    // Fire the affordable guns and retain the other physical loads.
    if (NavalRuntimeActive() && OwnShipIsWarship() && ammoStock > 0)
        sideCannons = std::min(sideCannons, ammoStock);
    if (ammoStock < sideCannons)
    {
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"Need %d %hs shot.", sideCannons, CannonAmmoName(g_game.selectedCannonAmmo));
        LogMessage(message);
        return;
    }
    // Keep the original per-gun damage when only part of a loaded broadside can aim.
    const int damageCannons = automaticWarship ? std::min(readyCannons, ammoStock) : sideCannons;
    ammoStock -= sideCannons;

    const int activeGunners = ActiveCannonCrewCount(g_game.selectedBroadsideSide);
    const float crewEfficiency = CannonCrewEfficiency(g_game.selectedBroadsideSide);
    int damage = 14 + damageCannons * 8 + activeGunners * 4 + static_cast<int>(crewEfficiency * 1.5f) + g_game.playerStats.cunning;
    if (g_game.selectedCannonAmmo == CannonAmmoKind::Chain)
    {
        damage = std::max(8, damage * 2 / 3);
    }
    else if (g_game.selectedCannonAmmo == CannonAmmoKind::Grape)
    {
        damage = std::max(6, damage / 2);
    }
    const float sideSign = ShipBattleSideSign(g_game.selectedBroadsideSide);
    std::vector<uint64_t> firedWarshipStations;
    for (int shotIndex = 0; shotIndex < sideCannons; ++shotIndex)
    {
        const float lane = static_cast<float>(shotIndex) - static_cast<float>(sideCannons - 1) * 0.5f;
        Projectile shot;
        shot.cannonBase = {sideSign * 3.0f, DeckGroundY(), -1.2f + lane * 1.05f};
        shot.cannonYaw = sideSign * XM_PIDIV2;
        shot.cannonSide = sideSign;
        shot.cannonGun = shotIndex;
        XMFLOAT3 muzzleLocal{};
        if (automaticWarship)
        {
            const ShipStation& station = *trainableGuns[shotIndex];
            shot.cannonStationId = station.stableId;
            shot.cannonBase = station.position;
            shot.cannonYaw = station.yaw;
            shot.cannonGun = NavalPlayerCannonGun(station);
        }
        else if (NavalRuntimeActive())
        {
            int slot = 0;
            for (const ShipStation& station : g_game.shipStations)
            {
                if (!IsShipStationAvailableForCurrentHull(station) || !NavalCannonReady(station.stableId) ||
                    !CannonMatchesBroadside(station, g_game.selectedBroadsideSide)) continue;
                if (slot++ != shotIndex) continue;
                shot.cannonStationId = station.stableId;
                shot.cannonBase = station.position;
                shot.cannonYaw = station.yaw;
                shot.cannonGun = NavalPlayerCannonGun(station);
                break;
            }
        }
        muzzleLocal = NavalCannonMuzzleLocal(g_ownShipHullKind,shot.cannonGun,
            shot.cannonSide,shot.cannonBase,shot.cannonYaw,0);
        const XMFLOAT3 muzzleWorld = ShipVisualLocalToWorld(muzzleLocal, g_game.shipPosition, g_game.shipYaw);
        shot.position = muzzleWorld;
        shot.previousPosition = muzzleWorld;
        shot.age = -static_cast<float>(shotIndex) * 0.075f;
        shot.damage = std::max(2, damage / damageCannons);
        shot.fromPlayer = true;
        shot.shipBattleShot = true;
        shot.targetEnemyIndex = targetEnemyIndex;
        shot.cannonAmmo = g_game.selectedCannonAmmo;
        g_game.projectiles.push_back(shot);
        if (NavalRuntimeActive() && OwnShipIsWarship() && shot.cannonStationId != 0)
            firedWarshipStations.push_back(shot.cannonStationId);
    }
    // Consume after collecting every muzzle; changing readiness inside the loop
    // would shift the slot indexes and skip guns in a multi-cannon broadside.
    if (NavalRuntimeActive())
    {
        if (OwnShipIsWarship())
            for (uint64_t stationId : firedWarshipStations) ConsumeNavalCannonLoad(stationId);
        else
            for (const ShipStation& station : g_game.shipStations)
                if (CannonMatchesBroadside(station, g_game.selectedBroadsideSide) && NavalCannonReady(station.stableId))
                    ConsumeNavalCannonLoad(station.stableId);
    }
    g_game.cannonCooldown = CannonReloadSeconds();
    if (g_game.selectedCannonAmmo == CannonAmmoKind::Grape)
    {
        g_game.cannonCooldown *= 0.88f;
    }
    else if (g_game.selectedCannonAmmo == CannonAmmoKind::Chain)
    {
        g_game.cannonCooldown *= 1.08f;
    }
    g_game.cannonCrewFatigue = Clamp01(g_game.cannonCrewFatigue + 0.08f + static_cast<float>(sideCannons) * 0.025f + static_cast<float>(activeGunners) * 0.012f);
    const ShipPhysicsCache& shipPhysics = EnsureShipPhysicsCache();
    const XMFLOAT3 shipRight = ShipRight(g_game.shipYaw);
    const float recoilSide = -ShipBattleSideSign(g_game.selectedBroadsideSide);
    const float ballastDamp = std::clamp(0.52f + shipPhysics.stability * 0.16f + ShipBallastStabilityBonus() * 0.9f + shipPhysics.armorProtection * 0.18f, 0.48f, 0.90f);
    const float recoilImpulse = static_cast<float>(sideCannons) * 0.42f * (1.0f - ballastDamp);
    g_game.shipVelocity.x += shipRight.x * recoilSide * recoilImpulse;
    g_game.shipVelocity.y += shipRight.z * recoilSide * recoilImpulse;
    g_game.shipAngularVelocity += recoilSide * static_cast<float>(sideCannons) * 0.030f * (1.0f - ballastDamp);
    g_game.shipBuoyancyRoll = std::clamp(g_game.shipBuoyancyRoll + recoilSide * static_cast<float>(sideCannons) * 0.010f, -0.22f, 0.22f);
    TriggerCameraImpulse(
        CameraImpulseKind::Cannon,
        std::min(0.18f, 0.065f + static_cast<float>(sideCannons) * 0.018f),
        54.0f,
        0.24f,
        recoilSide * 0.55f);
    g_game.playerMorale = Clamp01(g_game.playerMorale + 0.04f);
    GainExperience(3.0f);
    wchar_t message[128]{};
    std::swprintf(message, std::size(message), L"%hs %hs broadside fired.", BroadsideSideName(g_game.selectedBroadsideSide), CannonAmmoName(g_game.selectedCannonAmmo));
    LogMessage(message);
}

void PositionShipBattleEnemiesOnDeck()
{
    const ShipBattleEnemyShip* assault = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex(), g_game);
    if (!assault)
    {
        return;
    }

    int enemySlot = 0;
    for (FootUnit& unit : g_game.footUnits)
    {
        if (!unit.alive || unit.team != UnitTeam::Enemy)
        {
            continue;
        }

        const float lane = static_cast<float>(enemySlot % 5) * 1.05f;
        const float sideSign = ShipBattleSideSign(assault->side);
        unit.position = {
            assault->position.x - sideSign * (1.4f + lane),
            DeckGroundY(),
            assault->position.z - 2.2f + static_cast<float>(enemySlot / 5) * 0.65f};
        unit.knockbackVelocity = {0.0f, 0.0f, 0.0f};
        unit.yaw = assault->side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2;
        unit.moving = false;
        ++enemySlot;
    }
}

void SpawnShipBattleEnemies()
{
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.team == UnitTeam::Enemy)
        {
            return;
        }
    }

    const ShipBattleEnemyShip* assault = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex(), g_game);
    const XMFLOAT3 seedPosition = assault ? assault->position : g_game.enemyShipPosition;
    const int enemyCount = 3 + g_game.enemyShipTier * 2;
    for (int i = 0; i < enemyCount; ++i)
    {
        FootUnit enemy;
        enemy.team = UnitTeam::Enemy;
        const float roleRoll = RandomFromPosition({static_cast<float>(i), 0.0f, seedPosition.z}, 9.0f + static_cast<float>(g_game.enemyShipTier));
        if (g_game.enemyShipTier >= 3 && roleRoll > 0.88f)
        {
            enemy.kind = FootUnitKind::PirateSaboteur;
        }
        else if (g_game.enemyShipTier >= 2 && roleRoll > 0.70f)
        {
            enemy.kind = FootUnitKind::PirateRaider;
        }
        else if (g_game.enemyShipTier >= 2 && roleRoll < 0.24f)
        {
            enemy.kind = FootUnitKind::PirateGunner;
        }
        else if (g_game.enemyShipTier >= 3 && roleRoll > 0.58f)
        {
            enemy.kind = FootUnitKind::PirateBrute;
        }
        else
        {
            enemy.kind = FootUnitKind::Pirate;
        }
        enemy.tier = g_game.enemyShipTier;
        enemy.position = {seedPosition.x, DeckGroundY(), seedPosition.z};
        enemy.yaw = assault && assault->side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2;
        enemy.health = 24 + g_game.enemyShipTier * 16 + static_cast<int>(RandomFromPosition({static_cast<float>(i), 0.0f, seedPosition.z}, static_cast<float>(i)) * 9.0f);
        if (enemy.kind == FootUnitKind::PirateBrute)
        {
            enemy.health += 22 + g_game.enemyShipTier * 8;
        }
        else if (enemy.kind == FootUnitKind::PirateRaider)
        {
            enemy.health = std::max(18, enemy.health - 8);
        }
        else if (enemy.kind == FootUnitKind::PirateSaboteur)
        {
            enemy.health += 8 + g_game.enemyShipTier * 3;
        }
        enemy.maxHealth = enemy.health;
        enemy.morale = 0.66f + RandomFromPosition({static_cast<float>(i), 0.0f, seedPosition.z}, static_cast<float>(i) * 0.41f) * 0.28f;
        enemy.reload = enemy.kind == FootUnitKind::PirateGunner
            ? 0.15f + RandomFromPosition({static_cast<float>(i), 0.0f, seedPosition.z}, 3.0f + static_cast<float>(i)) * 0.65f
            : 0.45f + RandomFromPosition({static_cast<float>(i), 0.0f, seedPosition.z}, 3.0f + static_cast<float>(i)) * 1.3f;
        enemy.ammunition = (enemy.kind == FootUnitKind::PirateGunner || (enemy.kind == FootUnitKind::Pirate && enemy.tier > 1))
            ? 3 + static_cast<int>(RandomFromPosition(enemy.position, 17.0f + static_cast<float>(i)) * 3.0f)
            : 0;
        if (enemy.kind == FootUnitKind::PirateRaider)
        {
            enemy.specialCooldown = 0.55f + RandomFromPosition(enemy.position, static_cast<float>(i) + 5.0f) * 0.8f;
        }
        else if (enemy.kind == FootUnitKind::PirateSaboteur)
        {
            enemy.specialCooldown = 1.2f + RandomFromPosition(enemy.position, static_cast<float>(i) + 7.0f) * 1.1f;
        }
        enemy.hostile = true;
        enemy.dropsLoot = false;
        g_game.footUnits.push_back(enemy);
    }

    PositionShipBattleEnemiesOnDeck();
}

const char* FireDoctrineName(FireDoctrine doctrine)
{
    switch (doctrine)
    {
    case FireDoctrine::Balanced: return "BALANCED";
    case FireDoctrine::AntiHull: return "ANTI-HULL";
    case FireDoctrine::DisableRigging: return "DISABLE";
    case FireDoctrine::ClearDeck: return "CLEAR DECK";
    case FireDoctrine::HoldFire: return "HOLD FIRE";
    default: return "BALANCED";
    }
}

void CycleFireDoctrine()
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }
    int value = static_cast<int>(g_game.fireDoctrine) + 1;
    if (value > static_cast<int>(FireDoctrine::ClearDeck))
    {
        value = static_cast<int>(FireDoctrine::Balanced);
    }
    g_game.fireDoctrine = static_cast<FireDoctrine>(value);
    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"Fire doctrine: %hs.", FireDoctrineName(g_game.fireDoctrine));
    LogMessage(message);
}

void RecoverFromShipBattleDefeat()
{
    if (g_navalTestActive) { FinishNavalTest(L"Naval test defeated. Restart or change setup."); return; }
    // Do not repair the hull, charge gold, clear casualties or change scenes
    // inside a damage callback. The completed step arbitrates ship loss before
    // personal death; a boarding defeat with an afloat ship is not a sinking.
    if (g_game.ship.hull <= 0) PirateVoyage::QueueShipLoss();
}

void ToggleHoldFire()
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }
    g_game.fireDoctrine = g_game.fireDoctrine == FireDoctrine::HoldFire
        ? FireDoctrine::Balanced
        : FireDoctrine::HoldFire;
    LogMessage(g_game.fireDoctrine == FireDoctrine::HoldFire ? L"Gunners holding fire." : L"Gunners free to fire.");
}

FootUnit MakeShipBattleBoarderUnit(int slot, const ShipBattleEnemyShip& assault)
{
    FootUnit enemy;
    enemy.team = UnitTeam::Enemy;
    const XMFLOAT3 seedPosition = assault.position;
    const float roleRoll = RandomFromPosition(
        {static_cast<float>(slot), 0.0f, seedPosition.z},
        9.0f + static_cast<float>(assault.tier) + assault.bobSeed);
    if (assault.tier >= 3 && roleRoll > 0.88f)
    {
        enemy.kind = FootUnitKind::PirateSaboteur;
    }
    else if (assault.tier >= 2 && roleRoll > 0.70f)
    {
        enemy.kind = FootUnitKind::PirateRaider;
    }
    else if (assault.tier >= 2 && roleRoll < 0.24f)
    {
        enemy.kind = FootUnitKind::PirateGunner;
    }
    else if (assault.tier >= 3 && roleRoll > 0.58f)
    {
        enemy.kind = FootUnitKind::PirateBrute;
    }
    else
    {
        enemy.kind = FootUnitKind::Pirate;
    }
    if (assault.namedCaptain && slot == 0)
    {
        enemy.kind = FootUnitKind::PirateBrute;
    }

    enemy.tier = assault.tier;
    enemy.health = 24 + assault.tier * 16 + static_cast<int>(RandomFromPosition({static_cast<float>(slot), 0.0f, seedPosition.z}, static_cast<float>(slot)) * 9.0f);
    if (enemy.kind == FootUnitKind::PirateBrute)
    {
        enemy.health += 22 + assault.tier * 8;
        if (assault.namedCaptain && slot == 0)
        {
            enemy.health += 45 + assault.tier * 18;
            enemy.morale = 1.0f;
        }
    }
    else if (enemy.kind == FootUnitKind::PirateRaider)
    {
        enemy.health = std::max(18, enemy.health - 8);
    }
    else if (enemy.kind == FootUnitKind::PirateSaboteur)
    {
        enemy.health += 8 + assault.tier * 3;
    }
    // Applies once at creation, including deck guards, boarders and wind mages.
    constexpr float kNavalEnemyCrewHealthMultiplier = 2.5f;
    enemy.health = static_cast<int>(std::ceil(enemy.health * kNavalEnemyCrewHealthMultiplier));
    enemy.maxHealth = enemy.health;
    enemy.morale = 0.66f + RandomFromPosition({static_cast<float>(slot), 0.0f, seedPosition.z}, static_cast<float>(slot) * 0.41f) * 0.28f;
    if (assault.namedCaptain && slot == 0)
    {
        enemy.morale = 1.0f;
    }
    enemy.reload = enemy.kind == FootUnitKind::PirateGunner
        ? 0.15f + RandomFromPosition({static_cast<float>(slot), 0.0f, seedPosition.z}, 3.0f + static_cast<float>(slot)) * 0.65f
        : 0.45f + RandomFromPosition({static_cast<float>(slot), 0.0f, seedPosition.z}, 3.0f + static_cast<float>(slot)) * 1.3f;
    enemy.ammunition = (enemy.kind == FootUnitKind::PirateGunner || (enemy.kind == FootUnitKind::Pirate && enemy.tier > 1))
        ? 3 + static_cast<int>(RandomFromPosition(enemy.position, 17.0f + static_cast<float>(slot)) * 3.0f)
        : 0;
    if (enemy.kind == FootUnitKind::PirateRaider)
    {
        enemy.specialCooldown = 0.55f + RandomFromPosition(enemy.position, static_cast<float>(slot) + 5.0f) * 0.8f;
    }
    else if (enemy.kind == FootUnitKind::PirateSaboteur)
    {
        enemy.specialCooldown = 1.2f + RandomFromPosition(enemy.position, static_cast<float>(slot) + 7.0f) * 1.1f;
    }
    enemy.hostile = true;
    enemy.dropsLoot = false;
    return enemy;
}

XMFLOAT3 ShipBattleCrewStartPosition(int crewIndex)
{
    if (crewIndex >= 0 && crewIndex < static_cast<int>(g_game.deckCrewPositions.size()))
    {
        XMFLOAT3 position = g_game.deckCrewPositions[static_cast<size_t>(crewIndex)];
        if (NavalRuntimeActive()) return position;
        position.y = DeckGroundY();
        position.x = std::clamp(position.x, -3.05f, 3.05f);
        position.z = std::clamp(position.z, -5.25f, 2.95f);
        return position;
    }

    return {
        static_cast<float>(crewIndex % 2 == 0 ? -1.35f : 1.35f),
        DeckGroundY(),
        -2.4f + static_cast<float>(crewIndex / 2) * 0.55f};
}

void SpawnShipBattleCrew()
{
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (g_navalVoyageActive && (!member.aboardShip || member.returningToShip)) continue;
        member.aboardShip = true;
        member.returningToShip = false;
        member.returnTimer = 0.0f;

        const bool shouldSpawnCrew = (NavalRuntimeActive() || IsCrewFollowing())
            ? member.health > 0
            : IsShipBattleCrewFighter(member);
        if (member.needsTownRecovery || !shouldSpawnCrew || HasAliveAllyFootUnitForCrew(i))
        {
            continue;
        }

        FootUnit ally;
        ally.team = UnitTeam::Ally;
        ally.kind = FootUnitKind::Pirate;
        ally.crewIndex = i;
        if (NavalRuntimeActive()) { ally.navalHomeShip = 0; ally.navalFrameShip = 0; }
        ally.position = ShipBattleCrewStartPosition(i);
        ally.commandPosition = ally.position;
        ally.yaw = member.deckYaw;
        if (NavalRuntimeActive())
        {
            ally.navalDeckLocal = ally.position;
            ally.navalDeckYaw = ally.yaw;
            PublishNavalActorPose(ally);
        }
        ally.health = member.health;
        ally.maxHealth = member.maxHealth;
        ally.morale = Clamp01(member.morale);
        ally.reload = 0.25f + static_cast<float>(i % 3) * 0.2f;
        ally.dropsLoot = false;
        g_game.footUnits.push_back(ally);
        g_game.deckCrewPositions[static_cast<size_t>(i)] = NavalRuntimeActive() ? ally.navalDeckLocal : ally.position;
    }
}

int AliveShipBattleBoarderCount()
{
    int count = 0;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive && unit.team == UnitTeam::Enemy && (!NavalRuntimeActive() || unit.navalFrameShip == 0))
        {
            ++count;
        }
    }
    return count;
}

void SpawnShipBattleBoarders()
{
    if (!IsShipBattleActive())
    {
        return;
    }

    SpawnShipBattleCrew();
    ShipBattleEnemyShip* assault = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex());
    if (!assault || IsShipBattleEnemySinking(*assault))
    {
        return;
    }

    const int desiredBoarders = 3 + assault->tier * 2;
    if (assault->boardersLaunched >= desiredBoarders)
    {
        assault->boardersSpawned = true;
        g_game.shipBattleBoardersSpawned = true;
        return;
    }

    const int waveSize = std::min(desiredBoarders - assault->boardersLaunched, 1 + assault->tier / 2);
    const float sideSign = ShipBattleSideSign(assault->side);
    for (int i = 0; i < waveSize; ++i)
    {
        const int slot = assault->boardersLaunched + i;
        FootUnit boarder = MakeShipBattleBoarderUnit(slot, *assault);
        const float lane = static_cast<float>(slot % 4);
        const XMFLOAT3 start{
            sideSign * (5.9f + lane * 0.38f),
            DeckGroundY() + 0.15f,
            std::clamp(assault->position.z - 0.95f + static_cast<float>(slot / 4) * 0.44f, -4.6f, 2.8f)};
        const XMFLOAT3 landing{
            sideSign * (2.70f - lane * 0.34f),
            DeckGroundY(),
            std::clamp(-3.55f + static_cast<float>((slot * 5) % 8) * 0.78f, -4.75f, 2.75f)};
        boarder.position = start;
        boarder.commandPosition = landing;
        boarder.yaw = -sideSign * XM_PIDIV2;
        boarder.knockbackVelocity = {0.0f, 0.0f, 0.0f};
        boarder.followGrappleActive = true;
        boarder.followGrappleTimer = 0.0f;
        boarder.followGrappleDuration = 0.38f + RandomFromPosition(landing, assault->bobSeed + static_cast<float>(slot)) * 0.22f;
        boarder.followGrappleStart = start;
        boarder.followGrappleEnd = landing;
        boarder.followGrappleCooldown = 0.0f;
        boarder.shipBattleBoarderGrappleActive = true;
        g_game.footUnits.push_back(boarder);
        g_game.effects.push_back({start, Color(0.72f, 0.82f, 0.92f), 0.0f, 0.38f, 1.25f, true});
    }

    assault->boardersLaunched += waveSize;
    g_game.shipBattleBoardersSpawned = assault->boardersLaunched >= desiredBoarders;
    assault->boardersSpawned = g_game.shipBattleBoardersSpawned;
    assault->grappleLocked = true;
    if (assault->side == BroadsideSide::Starboard)
    {
        LogMessage(L"Boarders grappling in from starboard.");
    }
    else
    {
        LogMessage(L"Boarders grappling in from port.");
    }
}

bool HasShipBattleEnemiesAlive()
{
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.skyIslandIndex<0 && unit.alive && unit.team == UnitTeam::Enemy && (!NavalRuntimeActive() || unit.hostile))
        {
            return true;
        }
    }
    return false;
}

ShipBattleEnemyShip MakeShipBattleEnemyShip(
    int tier,
    EnemyShipRole role,
    BroadsideSide side,
    int slot,
    uint32_t seed)
{
    ShipBattleEnemyShip enemy;
    enemy.active = true;
    enemy.role = role;
    enemy.side = side;
    enemy.tier = std::clamp(tier, 1, 4);
    const ShipHullClass enemyHullClass = ShipHullClassForTier(enemy.tier);
    enemy.maxHull = BaseShipMaxHull(enemyHullClass) - 20 + enemy.tier * 14;
    if (role == EnemyShipRole::Support)
    {
        enemy.maxHull = std::max(70, enemy.maxHull * 3 / 4);
    }
    enemy.maxHull *= kNavalHullDurabilityMultiplier;
    enemy.hull = enemy.maxHull;
    const int minimumCannons = enemyHullClass == ShipHullClass::Sloop ? 0 : 1;
    enemy.cannons = std::max(minimumCannons, BaseShipCannonSlots(enemyHullClass) - 1 + enemy.tier / 2);
    if (role == EnemyShipRole::Support)
    {
        enemy.cannons = std::max(minimumCannons, enemy.cannons - 1);
    }
    // Stable per encounter; adjacent ships alternate boarding-only and armed.
    enemy.cannons = ((seed + static_cast<uint32_t>(slot)) & 1u) == 0u ? 0 : std::max(1, enemy.cannons);
    enemy.sideOffset = ShipBattleSideSign(side) * (role == EnemyShipRole::Support ? 22.0f : 12.2f);
    enemy.rangeZ = role == EnemyShipRole::Support ? 13.5f : -0.55f;
    enemy.position = {
        enemy.sideOffset + ShipBattleSideSign(side) * static_cast<float>(slot) * 2.8f,
        0.0f,
        role == EnemyShipRole::Support ? 31.0f : 34.0f};
    enemy.velocity = {0.0f, 0.0f, 0.0f};
    enemy.approach = 0.0f;
    enemy.targetDistance = role == EnemyShipRole::Support ? 16.0f : 5.8f;
    enemy.reload = std::max(1.5f, 4.4f - static_cast<float>(enemy.tier) * 0.35f + (role == EnemyShipRole::Support ? 0.55f : 0.0f));
    enemy.bobSeed = static_cast<float>((seed >> (slot * 5)) & 0xffu) * 0.037f + static_cast<float>(slot) * 1.71f;
    enemy.contactCooldown = 0.0f;
    enemy.grappleTimer = 0.0f;
    enemy.grappleLocked = false;
    enemy.boardersSpawned = false;
    enemy.boardersLaunched = 0;
    enemy.sinkingTimer = 0.0f;
    enemy.worldPosition = ShipLocalToWorld(enemy.position, g_game.shipPosition, g_game.shipYaw);
    enemy.worldPosition.y = 0.0f;
    enemy.yaw = g_game.shipYaw + (side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2);
    return enemy;
}

#include "gameplay/naval/pirate_ship_battle_start_original85ed_cpu.h"
void EnterShipBattle(int pirateGridIndex)
{
    struct Backend
    {
        void EnterDeckWalk()const {::EnterDeckWalk();}
        void CaptureBattlePointer()const
        {
            if (g_renderer.hwnd)
            {
                CaptureMouse(g_renderer.hwnd, true);
            }
        }
    } backend;
    PirateShipBattleStartOriginal85edCpu::EnterShipBattle(backend,pirateGridIndex);
}

void StartPendingShipEncounter(ShipBattlePhase phase)
{
    struct Backend
    {
        void EnterShipBattle(int pirateGridIndex)const {::EnterShipBattle(pirateGridIndex);}
    } backend;
    PirateShipBattleStartOriginal85edCpu::StartPendingShipEncounter(backend,phase);
}

void AdvanceShipEncounterPhase(ShipBattlePhase phase)
{
    // Choices only change intent. Preserve position, velocity, damage, crew,
    // projectiles and reloads across sighting/preparation/pursuit/combat.
    if (!g_game.shipBattleActive) return;
    g_game.shipBattlePhase = phase;
    g_game.seaEncounter.choiceOpen = false;
    g_game.seaEncounter.escapeHoldTimer = 0.0f;
    EnsureFormalNavalCombatActors();
}

void BeginShipEncounter(const ShipEncounterSpec& spec)
{
    if (g_game.shipBattleActive)
    {
        return;
    }
    g_game.seaEncounter.pending = spec;
    StartPendingShipEncounter(ShipBattlePhase::Sighting);
    g_game.shipBattleActive = true;
    g_game.navalHudHidden = false;
    g_game.shipBattlePhase = ShipBattlePhase::Sighting;
    g_game.seaEncounter.choiceOpen = true;
    g_game.seaEncounter.sightingTimer = 0.0f;
    int watchers = 0;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        if (g_game.crewMembers[static_cast<size_t>(i)].health > 0 &&
            g_game.crewMembers[static_cast<size_t>(i)].workPriority == CrewWorkPriority::Watch)
        {
            ++watchers;
        }
    }
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    g_game.seaEncounter.sightingDuration = std::clamp(
        12.0f + static_cast<float>(watchers) * 2.0f - weather.fog * 7.0f - weather.rain * 3.0f,
        6.0f,
        20.0f);
    LogMessage(spec.faction == ShipEncounterFaction::Merchant
        ? L"Blue merchant flag on the horizon. Choose 1 trade or 2 sail on."
        : L"Pirate flag on the horizon. Choose 1 engage, 2 evade, or 3 prepare.");
}

void ResolveSeaEncounterChoice(SeaEncounterChoice choice)
{
    if (!g_game.shipBattleActive || g_game.shipBattlePhase != ShipBattlePhase::Sighting)
    {
        return;
    }
    g_game.seaEncounter.choiceOpen = false;
    if (g_game.seaEncounter.pending.faction == ShipEncounterFaction::Merchant)
    {
        const int tier = g_game.seaEncounter.pending.tier;
        const uint32_t seed = g_game.seaEncounter.pending.seed;
        if (choice == SeaEncounterChoice::Engage)
        {
            if (EndShipBattleToMap(L"The merchant heaves to under a blue-and-gold flag."))
                OpenDynamicMerchantShop(tier, seed);
            else g_game.seaEncounter.choiceOpen = true;
        }
        else
        {
            if (!EndShipBattleToMap(L"The merchant ship continues over the horizon."))
                g_game.seaEncounter.choiceOpen = true;
        }
        return;
    }
    if (choice == SeaEncounterChoice::Prepare)
    {
        AdvanceShipEncounterPhase(ShipBattlePhase::Preparation);
        g_game.seaEncounter.preparationTimer = 8.0f;
        LogMessage(L"Eight seconds to prepare the ship.");
        return;
    }
    if (choice == SeaEncounterChoice::Evade)
    {
        AdvanceShipEncounterPhase(ShipBattlePhase::Pursuit);
        LogMessage(L"Evading the sighted ship. Open the distance to escape.");
        return;
    }
    AdvanceShipEncounterPhase(ShipBattlePhase::Combat);
    LogMessage(L"Battle stations. Gunners firing by doctrine.");
}

float CoinDropChanceForTier(int tier)
{
    constexpr std::array<float, 4> chances{{0.65f, 0.75f, 0.85f, 0.95f}};
    return chances[static_cast<size_t>(std::clamp(tier, 1, 4) - 1)];
}

float ItemDropChanceForTier(int tier)
{
    constexpr std::array<float, 4> chances{{0.10f, 0.14f, 0.18f, 0.22f}};
    return chances[static_cast<size_t>(std::clamp(tier, 1, 4) - 1)];
}

CoinSize RollCoinSize(int tier, const XMFLOAT3& position, float salt)
{
    const float roll = RandomFromPosition(position, salt);
    switch (std::clamp(tier, 1, 4))
    {
    case 1: return roll < 0.74f ? CoinSize::Small : (roll < 0.96f ? CoinSize::Medium : CoinSize::Large);
    case 2: return roll < 0.56f ? CoinSize::Small : (roll < 0.88f ? CoinSize::Medium : CoinSize::Large);
    case 3: return roll < 0.38f ? CoinSize::Small : (roll < 0.78f ? CoinSize::Medium : CoinSize::Large);
    default: return roll < 0.26f ? CoinSize::Small : (roll < 0.70f ? CoinSize::Medium : CoinSize::Large);
    }
}

int CoinGoldValue(CoinSize size, int tier, const XMFLOAT3& position, float salt)
{
    const int clampedTier = std::clamp(tier, 1, 4);
    const int bonus = static_cast<int>(RandomFromPosition(position, salt) * static_cast<float>(2 + clampedTier * 3));
    switch (size)
    {
    case CoinSize::Small: return 3 + clampedTier * 2 + bonus;
    case CoinSize::Medium: return 8 + clampedTier * 5 + bonus;
    case CoinSize::Large: return 18 + clampedTier * 9 + bonus;
    default: return 3 + clampedTier;
    }
}

int RollLootItemIndex(int tier, const XMFLOAT3& position, float salt)
{
    std::array<int, kItems.size()> candidates{};
    int candidateCount = 0;
    const int clampedTier = std::clamp(tier, 1, 4);
    for (int i = 0; i < static_cast<int>(kItems.size()); ++i)
    {
        const ItemDef& item = kItems[static_cast<size_t>(i)];
        if ((item.kind == ItemKind::Consumable || item.kind == ItemKind::Throwable) &&
            item.tier <= clampedTier)
        {
            candidates[static_cast<size_t>(candidateCount++)] = i;
            continue;
        }
        if ((item.kind == ItemKind::Melee || item.kind == ItemKind::Ranged || item.kind == ItemKind::Trinket || item.kind == ItemKind::Book) &&
            item.tier > 0 &&
            item.tier <= clampedTier)
        {
            candidates[static_cast<size_t>(candidateCount++)] = i;
        }
    }
    if (candidateCount == 0)
    {
        return -1;
    }

    const int index = std::min(candidateCount - 1, static_cast<int>(RandomFromPosition(position, salt) * static_cast<float>(candidateCount)));
    return candidates[static_cast<size_t>(index)];
}

bool ItemMatchesEnemyRoleLoot(const ItemDef& item, FootUnitKind kind)
{
    if (kind == FootUnitKind::PirateGunner)
    {
        return item.kind == ItemKind::Ranged ||
            (item.kind == ItemKind::Book && item.skill == SkillKind::DeadEye);
    }
    if (kind == FootUnitKind::PirateRaider)
    {
        return (item.kind == ItemKind::Melee && (MeleeWeaponFamily(item, true) == WeaponFamily::LightBlade || MeleeWeaponFamily(item, true) == WeaponFamily::Cutlass)) ||
            (item.kind == ItemKind::Book && (item.skill == SkillKind::Sailor || item.skill == SkillKind::StrongBody));
    }
    if (kind == FootUnitKind::PirateSaboteur)
    {
        return item.kind == ItemKind::Consumable ||
            item.kind == ItemKind::Throwable ||
            (item.kind == ItemKind::Book && (item.skill == SkillKind::Repair || item.skill == SkillKind::DeadEye));
    }
    if (kind == FootUnitKind::PirateBrute)
    {
        return (item.kind == ItemKind::Melee && MeleeWeaponFamily(item, true) == WeaponFamily::Heavy) ||
            (item.kind == ItemKind::Book && item.skill == SkillKind::WeightyStrike);
    }
    if (kind == FootUnitKind::Primitive)
    {
        return (item.kind == ItemKind::Melee && MeleeWeaponFamily(item, true) == WeaponFamily::Long) ||
            (item.kind == ItemKind::Book && (item.skill == SkillKind::EagleEye || item.skill == SkillKind::StrongBody));
    }
    if (kind == FootUnitKind::Pirate)
    {
        return item.kind == ItemKind::Melee ||
            item.kind == ItemKind::Ranged ||
            (item.kind == ItemKind::Book && (item.skill == SkillKind::WeightyStrike || item.skill == SkillKind::DeadEye || item.skill == SkillKind::Sailor));
    }
    return item.kind == ItemKind::Consumable;
}

int RollRoleLootItemIndex(int tier, FootUnitKind kind, const XMFLOAT3& position, float salt)
{
    std::array<int, kItems.size()> candidates{};
    int candidateCount = 0;
    const int clampedTier = std::clamp(tier, 1, 4);
    for (int i = 0; i < static_cast<int>(kItems.size()); ++i)
    {
        const ItemDef& item = kItems[static_cast<size_t>(i)];
        if (item.tier > clampedTier || item.tier < 0)
        {
            continue;
        }
        if (ItemMatchesEnemyRoleLoot(item, kind))
        {
            candidates[static_cast<size_t>(candidateCount++)] = i;
        }
    }

    if (candidateCount == 0)
    {
        return RollLootItemIndex(tier, position, salt + 0.73f);
    }

    const int index = std::min(candidateCount - 1, static_cast<int>(RandomFromPosition(position, salt) * static_cast<float>(candidateCount)));
    return candidates[static_cast<size_t>(index)];
}

void SpawnFootUnitLoot(const FootUnit& unit)
{
    if (!IsIslandInteractionScene() || unit.team != UnitTeam::Enemy || !unit.dropsLoot)
    {
        return;
    }

    const int tier = std::clamp(unit.tier, 1, 4);
    LootContainer container;
    container.position = unit.position;
    container.position.y = GroundY();
    container.tier = tier;
    if (RandomFromPosition(unit.position, static_cast<float>(unit.maxHealth) * 0.17f + 1.0f) < CoinDropChanceForTier(tier))
    {
        LootEntry& coin = container.entries[static_cast<size_t>(container.entryCount++)];
        coin.kind = LootEntryKind::Gold;
        coin.amount = CoinGoldValue(RollCoinSize(tier, unit.position, 2.0f), tier, unit.position, 3.0f);
    }

    if (RandomFromPosition(unit.position, static_cast<float>(unit.maxHealth) * 0.23f + 5.0f) < ItemDropChanceForTier(tier))
    {
        const bool roleDrop = RandomFromPosition(unit.position, static_cast<float>(unit.maxHealth) * 0.31f + 8.0f) < 0.58f;
        const int itemIndex = roleDrop
            ? RollRoleLootItemIndex(tier, unit.kind, unit.position, 6.0f)
            : RollLootItemIndex(tier, unit.position, 6.0f);
        if (itemIndex >= 0)
        {
            LootEntry& item = container.entries[static_cast<size_t>(container.entryCount++)];
            item.kind = LootEntryKind::Item;
            item.itemIndex = itemIndex;
            item.charges = DefaultItemCharges(itemIndex);
        }
    }
    if (container.entryCount == 0)
    {
        LootEntry& coin = container.entries[0];
        coin.kind = LootEntryKind::Gold;
        coin.amount = 2 + tier * 2;
        container.entryCount = 1;
    }
    g_game.lootContainers.push_back(container);
}

int FindNearestLootContainer(float maxDistance)
{
    int best = -1;
    float bestDistance = maxDistance;
    for (int i = 0; i < static_cast<int>(g_game.lootContainers.size()); ++i)
    {
        const LootContainer& container = g_game.lootContainers[static_cast<size_t>(i)];
        if (container.emptied) continue;
        if (container.crewCorpse && HasActiveCombatThreat()) continue;
        const float distance = Length2D(g_game.captainPosition, container.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

#include "gameplay/inventory/pirate_loot_input_original_cpu.h"
void CloseLootContainer(bool recaptureMouse)
{ PirateLootInputOriginalCpu::Close(recaptureMouse,PirateLootInputOriginalCpu::ActualHostWindow()); }

void OpenLootContainer(int index)
{ PirateLootInputOriginalCpu::Open(index,PirateLootInputOriginalCpu::ActualHostWindow()); }

void UpdateLootContainers(float dt)
{
    for (LootContainer& container : g_game.lootContainers)
    {
        if (container.searchingEntry < 0 || container.searchingEntry >= container.entryCount) continue;
        container.searchTimer += dt;
        if (container.searchTimer >= container.searchDuration)
        {
            container.entries[static_cast<size_t>(container.searchingEntry)].revealed = true;
            container.searchingEntry = -1;
            container.searchTimer = 0.0f;
            container.searchDuration = 0.0f;
            LogMessage(L"Loot identified.");
        }
    }
}

void ActivateLootEntry(int entryIndex)
{ PirateLootInputOriginalCpu::ActivateEntry(entryIndex); }

float PlayerGuardDamageReduction(bool rangedAttack)
{
    if (!HasPlayerMelee())
    {
        return 0.0f;
    }
    const WeaponFamily family = MeleeWeaponFamily(Item(g_game.playerEquipment.melee), true);
    float reduction = 0.55f;
    switch (family)
    {
    case WeaponFamily::LightBlade: reduction = 0.42f; break;
    case WeaponFamily::Cutlass: reduction = 0.62f; break;
    case WeaponFamily::Heavy: reduction = 0.76f; break;
    case WeaponFamily::Long: reduction = 0.52f; break;
    case WeaponFamily::Unarmed: reduction = 0.28f; break;
    }
    if (rangedAttack)
    {
        reduction = std::max(0.20f, reduction - 0.12f);
    }
    return reduction;
}

void ApplyPlayerCombatHitStop(float seconds)
{
    const float duration = std::max(0.0f, seconds);
    g_game.playerCombatHitStopTimer = std::max(g_game.playerCombatHitStopTimer, duration);
    g_game.combatHitStopTimer = std::max(g_game.combatHitStopTimer, duration);
}

void ApplyFootUnitCombatHitStop(FootUnit& unit, float seconds)
{
    const float duration = std::max(0.0f, seconds);
    unit.combatHitStopTimer = std::max(unit.combatHitStopTimer, duration);
    g_game.combatHitStopTimer = std::max(g_game.combatHitStopTimer, duration);
}

void ApplyNearbyMeleeAttackerHitStop(const XMFLOAT3& sourcePosition, float seconds)
{
    int nearest = -1;
    float nearestDistanceSq = 1.35f * 1.35f;
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        const FootUnit& unit = g_game.footUnits[i];
        if (!unit.alive || unit.team != UnitTeam::Enemy)
        {
            continue;
        }
        const float distanceSq = LengthSq2D(unit.position, sourcePosition);
        if (distanceSq <= nearestDistanceSq)
        {
            nearestDistanceSq = distanceSq;
            nearest = static_cast<int>(i);
        }
    }
    if (nearest >= 0)
    {
        ApplyFootUnitCombatHitStop(g_game.footUnits[static_cast<size_t>(nearest)], seconds);
    }
}

PlayerDefenseResult DamagePlayer(
    int damage,
    const XMFLOAT3& sourcePosition,
    float knockbackForce,
    bool unblockable = false,
    bool rangedAttack = false,
    bool bypassDirectionalGuard = false)
{
    // While a test creature is controlled there is no damageable human body.
    if(PirateColossusTest::navalForms && PirateControlledCreature::OwnsPlayer())return PlayerDefenseResult::Hit;
    if (g_navalTestActive && g_navalTestRunConfig.invulnerable) return PlayerDefenseResult::Hit;
    if (g_game.playerHealth <= 0)
    {
        return PlayerDefenseResult::Hit;
    }

    // Defense is deterministic: only the authored active portion of a player
    // dodge avoids damage. The previous attribute-driven passive evade could
    // make identical attacks randomly hit or miss and obscured timing reads.
    constexpr float dodgeInvulnerabilityStart = 0.035f;
    constexpr float dodgeInvulnerabilityEnd = 0.225f;
    const bool activeDodgeInvulnerability = g_game.playerDodgeActive &&
        g_game.playerDodgeTimer >= dodgeInvulnerabilityStart &&
        g_game.playerDodgeTimer <= dodgeInvulnerabilityEnd;
    if (activeDodgeInvulnerability)
    {
        g_game.effects.push_back({g_game.captainPosition, Color(0.18f, 0.72f, 0.92f), 0.0f, 0.18f, 0.75f});
        if (HasPlayerMelee() && WeaponSkillForMelee(Item(g_game.playerEquipment.melee), true) == WeaponSkillId::LightBlade &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::LightBlade, 10))
        {
            g_game.playerDodgeCounterWindowTimer = 0.48f;
            LogMessage(L"Dodge counter ready.");
        }
        return PlayerDefenseResult::Dodged;
    }

    const XMFLOAT3 toSource = Direction2D(g_game.captainPosition, sourcePosition);
    const XMFLOAT3 guardForward = ShipForward(g_game.captainYaw);
    const float guardFacing = toSource.x * guardForward.x + toSource.z * guardForward.z;
    if (!bypassDirectionalGuard && !unblockable &&
        g_game.playerGuardActive && g_game.playerGuardBreakTimer <= 0.0f &&
        guardFacing > 0.15f && PlayerUsesCutlassGuard())
    {
        if (g_game.playerParryWindowTimer > 0.0f)
        {
            g_game.stamina = std::min(PlayerMaxStamina(), g_game.stamina + 0.08f);
            ApplyPlayerCombatHitStop(0.070f);
            if (!rangedAttack)
            {
                ApplyNearbyMeleeAttackerHitStop(sourcePosition, 0.070f);
            }
            TriggerCameraImpulse(CameraImpulseKind::MeleeHit, 0.085f, 104.0f, 0.14f);
            g_game.playerParryRecoilTimer = 0.24f;
            g_game.playerGuardImpactTimer = 0.18f;
            const XMFLOAT3 parryContact{
                g_game.captainPosition.x + toSource.x * 0.48f,
                g_game.captainPosition.y + 0.72f,
                g_game.captainPosition.z + toSource.z * 0.48f};
            HitEffect parryEffect{parryContact, Color(1.0f, 0.84f, 0.24f), 0.0f, 0.20f, 1.45f};
            parryEffect.style = HitEffectStyle::Parry;
            g_game.effects.push_back(parryEffect);
            g_game.playerParryCounterWindowTimer = rangedAttack ? 0.0f : 0.55f;
            g_game.playerParryCounterTarget = -1;
            if (!rangedAttack)
            {
                float nearestCounterTargetDistanceSq = 1.10f * 1.10f;
                for (size_t i = 0; i < g_game.footUnits.size(); ++i)
                {
                    const FootUnit& unit = g_game.footUnits[i];
                    if (!unit.alive || unit.team != UnitTeam::Enemy)
                    {
                        continue;
                    }
                    const float distanceSq = LengthSq2D(unit.position, sourcePosition);
                    if (distanceSq <= nearestCounterTargetDistanceSq)
                    {
                        nearestCounterTargetDistanceSq = distanceSq;
                        g_game.playerParryCounterTarget = static_cast<int>(i);
                    }
                }
            }
            LogMessage(rangedAttack ? L"Projectile deflected." : L"Perfect parry.");
            return PlayerDefenseResult::Parried;
        }
        const float reduction = PlayerGuardDamageReduction(rangedAttack);
        const float guardCost = std::clamp(
            (rangedAttack ? 0.055f : 0.075f) + static_cast<float>(damage) * (rangedAttack ? 0.0045f : 0.0055f) + knockbackForce * 0.010f,
            rangedAttack ? 0.07f : 0.09f,
            rangedAttack ? 0.24f : 0.30f) * PlayerGuardStaminaCostMultiplier();
        if (g_game.stamina > guardCost)
        {
            SpendPlayerStamina(guardCost);
            g_game.playerControlLockTimer = std::max(g_game.playerControlLockTimer, 0.10f);
            g_game.playerGuardImpactTimer = 0.20f;
            HitEffect guardEffect{g_game.captainPosition, Color(0.72f, 0.76f, 0.82f), 0.0f, 0.18f, 1.15f};
            guardEffect.position.y += 0.58f;
            guardEffect.style = HitEffectStyle::Guard;
            g_game.effects.push_back(guardEffect);
            const int guardedDamage = std::max(0, static_cast<int>(std::round(static_cast<float>(damage) * (1.0f - reduction))));
            if (guardedDamage <= 0)
            {
                ApplyPlayerCombatHitStop(0.035f);
                if (!rangedAttack)
                {
                    ApplyNearbyMeleeAttackerHitStop(sourcePosition, 0.035f);
                }
                LogMessage(rangedAttack ? L"Projectile blocked." : L"Attack blocked.");
                return PlayerDefenseResult::Blocked;
            }
            damage = guardedDamage;
            knockbackForce *= 1.0f - reduction * 0.72f;
            LogMessage(rangedAttack ? L"Projectile damage reduced." : L"Guard absorbed part of the blow.");
        }
        else
        {
            SpendPlayerStamina(g_game.stamina);
            g_game.playerGuardActive = false;
            g_game.playerGuardBreakTimer = 0.85f;
            g_game.playerControlLockTimer = std::max(g_game.playerControlLockTimer, 0.55f);
            g_game.effects.push_back({g_game.captainPosition, Color(1.0f, 0.34f, 0.08f), 0.0f, 0.32f, 2.0f});
            LogMessage(L"Guard broken.");
        }
    }

    const int armoredDamage = std::max(1, damage - PlayerArmor());
    const int finalDamage = g_game.playerToughnessPotionTimer > 0.0f
        ? std::max(1, static_cast<int>(std::round(static_cast<float>(armoredDamage) * 0.5f)))
        : armoredDamage;

    const bool shipBattleHelmLocalHit = !NavalRuntimeActive() && IsShipBattleActive() && g_game.mode == PlayerMode::ShipSteering && g_game.scene == SceneKind::WorldMap;
    ExitPlayerCannon(false);
    ClearPlayerThrowAction();
    if (!g_game.debugCaptainInvincible)
    {
        g_game.playerHealth = std::max(0, g_game.playerHealth - finalDamage);
    }
    if (g_game.playerMeleeActive)
    {
        // Hit has higher action priority than Attack.  Leaving the gameplay
        // timer alive while the renderer showed a hit reaction allowed an
        // invisible swing to deal damage after the captain had been struck.
        ClearPlayerMeleeAction();
    }
    const float receivedHitStop = rangedAttack
        ? 0.025f
        : std::clamp(0.030f + knockbackForce * 0.006f, 0.032f, 0.060f);
    ApplyPlayerCombatHitStop(receivedHitStop);
    if (!rangedAttack)
    {
        ApplyNearbyMeleeAttackerHitStop(sourcePosition, receivedHitStop);
    }
    const XMFLOAT3 playerForward = ShipForward(g_game.captainYaw);
    const XMFLOAT3 playerRight = ShipRight(g_game.captainYaw);
    const float sourceFront = toSource.x * playerForward.x + toSource.z * playerForward.z;
    const float sourceSide = toSource.x * playerRight.x + toSource.z * playerRight.z;
    const float damageWeight = static_cast<float>(finalDamage) /
        static_cast<float>(std::max(1, g_game.playerMaxHealth));
    const float reactionWeight = Clamp01(0.16f + damageWeight * 2.6f + knockbackForce * 0.075f);
    g_game.playerHitReactionWeight = reactionWeight;
    g_game.playerHitReactionDuration = 0.22f + reactionWeight * 0.25f;
    g_game.playerHitReactionTimer = g_game.playerHitReactionDuration;
    const XMFLOAT3 viewForward = ShipForward(g_game.camera.yaw);
    const XMFLOAT3 viewRight = ShipRight(g_game.camera.yaw);
    const float viewSourceFront = toSource.x * viewForward.x + toSource.z * viewForward.z;
    const float viewSourceSide = toSource.x * viewRight.x + toSource.z * viewRight.z;
    const float feedbackStrength = Clamp01(
        0.22f + damageWeight * 3.2f + knockbackForce * 0.08f + (unblockable ? 0.12f : 0.0f));
    const float feedbackDuration = rangedAttack
        ? 0.62f + feedbackStrength * 0.14f
        : 0.72f + feedbackStrength * 0.18f;
    g_game.playerDamageFeedbackTimer = feedbackDuration;
    g_game.playerDamageFeedbackDuration = feedbackDuration;
    g_game.playerDamageFeedbackStrength = std::max(
        feedbackStrength,
        g_game.playerDamageFeedbackStrength * 0.65f);
    g_game.playerDamageFeedbackFront = viewSourceFront;
    g_game.playerDamageFeedbackSide = viewSourceSide;
    g_game.playerDamageFeedbackRanged = rangedAttack;
    g_game.playerDamageFeedbackUnblockable = unblockable;
    TriggerCameraImpulse(
        CameraImpulseKind::PlayerDamage,
        rangedAttack
            ? 0.045f + feedbackStrength * 0.045f
            : 0.060f + feedbackStrength * 0.070f,
        rangedAttack ? 116.0f : 76.0f,
        rangedAttack
            ? 0.12f + feedbackStrength * 0.05f
            : 0.17f + feedbackStrength * 0.07f,
        std::clamp(-viewSourceSide, -1.0f, 1.0f));
    // Turn and lean away from the impact source. The animation layer consumes
    // these authored values without changing gameplay facing.
    g_game.playerHitReactionYawOffset = std::clamp(
        -sourceSide * (0.16f + reactionWeight * 0.30f),
        -0.46f,
        0.46f);
    g_game.playerHitReactionPitch = std::clamp(
        -sourceFront * (0.08f + reactionWeight * 0.18f),
        -0.26f,
        0.26f);
    g_game.playerHitReactionRoll = std::clamp(
        -sourceSide * (0.07f + reactionWeight * 0.16f),
        -0.23f,
        0.23f);
    g_game.playerControlLockTimer = std::max(
        g_game.playerControlLockTimer,
        0.055f + reactionWeight * 0.19f);
    AddKnockback(g_game.playerKnockbackVelocity, g_game.captainPosition, sourcePosition, knockbackForce);
    g_game.effects.push_back({g_game.captainPosition, Color(0.86f, 0.12f, 0.08f), 0.0f, 0.45f, 1.4f, shipBattleHelmLocalHit});
    g_game.damageNumbers.push_back({{g_game.captainPosition.x, g_game.captainPosition.y + 0.46f, g_game.captainPosition.z}, finalDamage, 0.0f, 0.85f, false, false, shipBattleHelmLocalHit});
    if (g_game.playerHealth <= 0)
    {
        const float surviveChance = FirstAidChance();
        if (surviveChance > 0.0f && RandomFromPosition(g_game.captainPosition, g_game.playerMorale + g_game.playerReload + static_cast<float>(g_game.playerStats.luck) * 0.31f) < surviveChance)
        {
            g_game.playerHealth = 1;
            g_game.playerMorale = Clamp01(g_game.playerMorale + 0.12f);
            g_game.effects.push_back({g_game.captainPosition, Color(0.26f, 0.78f, 0.42f), 0.0f, 0.65f, 1.6f});
            LogMessage(L"First aid kept the captain alive.");
            return PlayerDefenseResult::Hit;
        }
    }
    if (g_game.playerHealth <= 0)
    {
        // Start once after survival effects have had their chance. The visual
        // death clock is independent from defeat/respawn gameplay state.
        g_game.playerDeathAnimTimer = 0.0f;
    }
    LogMessage(g_game.playerHealth <= 0 ? L"Captain down. The crew is shaken." : L"Captain hit.");
    return PlayerDefenseResult::Hit;
}

void BeginPlayerGuard()
{
    if (g_game.playerThrowActive) return;
    SyncPlayerEquipmentFromHeldItem();
    if (!IsWalkMode() || PlayerWaterBlocksWeapons() || !HasPlayerMelee() ||
        g_game.playerHealth <= 0 || g_game.playerItemUseActive)
    {
        g_game.playerGuardInputBufferTimer = 0.0f;
        return;
    }
    if (g_game.playerGuardActive)
    {
        g_game.playerGuardInputBufferTimer = 0.0f;
        return;
    }
    if (g_game.playerControlLockTimer > 0.0f || g_game.playerGuardBreakTimer > 0.0f ||
        g_game.playerDodgeActive || !CanPlayerMeleeCancelToGuard())
    {
        // These are short-lived locks. Keep a recent held input alive until
        // the requested guard cancel window opens.
        return;
    }
    ClearPlayerMeleeAction();
    g_game.playerGuardInputBufferTimer = 0.0f;
    g_game.playerGuardActive = true;
    g_game.playerParryWindowTimer = 0.16f;
    g_game.captainYaw = g_game.camera.yaw;
    g_game.heldWeapon = HeldWeaponKind::Melee;
    g_game.heldWeaponTimer = 5.0f;
}

void EndPlayerGuard()
{
    g_game.playerGuardInputBufferTimer = 0.0f;
    g_game.playerGuardActive = false;
    g_game.playerParryWindowTimer = 0.0f;
}

void RequestPlayerGuard()
{
    if (!IsWalkMode() || PlayerWaterBlocksWeapons() || !HasPlayerMelee() || g_game.playerHealth <= 0)
    {
        return;
    }
    // Match the dodge buffer: ten frames at 60 Hz is enough to catch a press
    // near recovery without turning an old input into a delayed guard.
    g_game.playerGuardInputBufferTimer = 0.1666667f;
    BeginPlayerGuard();
}

void TryPlayerDodge()
{
    if (!IsWalkMode() || g_game.mode == PlayerMode::Swimming ||
        g_game.playerHealth <= 0 || g_game.playerItemUseActive)
    {
        g_game.playerDodgeInputBufferTimer = 0.0f;
        return;
    }
    if (g_game.playerControlLockTimer > 0.0f || g_game.playerDodgeActive || g_game.playerDodgeCooldown > 0.0f)
    {
        return;
    }
    if (!CanPlayerMeleeCancelToDodge())
    {
        // Preserve the recent press; UpdateWalking retries it until either the
        // family-specific cancel window opens or the short buffer expires.
        return;
    }
    if (PlayerEncumbranceMoveScale() <= 0.0f)
    {
        g_game.playerDodgeInputBufferTimer = 0.0f;
        LogMessage(L"Too overloaded to dodge.");
        return;
    }
    const float kDodgeStaminaCost = 0.14f * (1.0f - std::min(0.18f, static_cast<float>(g_game.playerStats.agility) * 0.010f));
    if (g_game.stamina < kDodgeStaminaCost)
    {
        g_game.playerDodgeInputBufferTimer = 0.0f;
        g_game.playerStaminaWarningTimer = 0.72f;
        LogMessage(L"Too winded to dodge.");
        return;
    }

    float forwardInput = (g_game.keys['W'] ? 1.0f : 0.0f) - (g_game.keys['S'] ? 1.0f : 0.0f);
    float rightInput = (g_game.keys['D'] ? 1.0f : 0.0f) - (g_game.keys['A'] ? 1.0f : 0.0f);
    if (std::abs(forwardInput) + std::abs(rightInput) < 0.01f)
    {
        forwardInput = -1.0f;
    }
    const XMFLOAT3 forward = ShipForward(g_game.camera.yaw);
    const XMFLOAT3 right = ShipRight(g_game.camera.yaw);
    XMFLOAT3 direction{
        forward.x * forwardInput + right.x * rightInput,
        0.0f,
        forward.z * forwardInput + right.z * rightInput};
    const float length = std::sqrt(direction.x * direction.x + direction.z * direction.z);
    if (length > 0.001f)
    {
        direction.x /= length;
        direction.z /= length;
    }

    ClearPlayerMeleeAction();
    g_game.playerDodgeInputBufferTimer = 0.0f;
    EndPlayerGuard();
    SpendPlayerStamina(kDodgeStaminaCost);
    g_game.playerDodgeActive = true;
    g_game.playerDodgeTimer = 0.0f;
    g_game.playerDodgeApplied = 0.0f;
    g_game.playerDodgeStartPosition = g_game.captainPosition;
    g_game.playerDodgeStartGroundY = g_game.captainPosition.y;
    if (IsWorldIslandWalk())
    {
        const CharacterSupportState startSupport = QueryCharacterSupportDiagnostics(
            g_game.captainPosition,
            kCaptainCollisionRadius,
            g_game.captainPosition.y + kWorldIslandMaxWalkStepUp);
        if (startSupport.supported)
        {
            g_game.playerDodgeStartGroundY = startSupport.resolvedGroundY;
            g_game.playerDodgeStartPosition.y = startSupport.resolvedGroundY;
        }
    }
    g_game.playerDodgeDistance = 2.20f * PlayerDodgeDistanceMultiplier();
    g_game.playerDodgeDuration = SelectArenaDodge(forwardInput, rightInput, g_game.keys[VK_SHIFT]);
    g_game.playerDodgeCooldown = 0.42f;
    // Retained as debug telemetry; damage resolution uses the explicit action
    // window in DamagePlayer so its opening and closing edges are reproducible.
    g_game.playerDodgeInvulnerableTimer = 0.225f;
    g_game.playerDodgeDirection = direction;
    // Directional clips face the camera's forward axis, including back/side
    // dodges. Turning to travel direction would turn a back roll forwards.
    if (ArenaCharacterActionsActive())
    {
        const float clipDirection = std::abs(rightInput) > std::abs(forwardInput)
            ? (rightInput > 0.0f ? XM_PIDIV2 : -XM_PIDIV2)
            : (forwardInput < 0.0f ? XM_PI : 0.0f);
        g_game.captainYaw = std::atan2(direction.x, direction.z) - clipDirection;
    }
    else g_game.captainYaw = std::atan2(direction.x, direction.z);
}

void RequestPlayerDodge()
{
    if (!IsWalkMode() || g_game.mode == PlayerMode::Swimming || g_game.playerHealth <= 0)
    {
        return;
    }
    // Preserve a deliberate press made just before a short recovery/cooldown
    // ends. This covers ten frames at 60 Hz without enabling long queued rolls.
    g_game.playerDodgeInputBufferTimer = 0.1666667f;
    TryPlayerDodge();
}

void InterruptShipBattleHelmByMelee()
{
    if (!IsShipBattleActive() || g_game.mode != PlayerMode::ShipSteering)
    {
        return;
    }

    g_game.mode = PlayerMode::DeckWalk;
    g_game.scene = SceneKind::WorldMap;
    g_game.shipArea = ShipArea::Deck;
    g_game.firstPerson = false;
    g_game.captainLocal.x = std::clamp(g_game.captainLocal.x, -3.0f, 3.0f);
    g_game.captainLocal.z = std::clamp(g_game.captainLocal.z, -4.6f, 2.8f);
    g_game.captainLocal.y = DeckGroundY();
    g_game.captainPosition = ShipVisualLocalToWorld(g_game.captainLocal, g_game.shipPosition, g_game.shipYaw);
    g_game.captainY = g_game.captainPosition.y;
    g_game.jumpVelocity = 0.0f;
    g_game.playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
    LogMessage(L"Helm interrupted by a boarding strike.");
}

void SpawnCrewCorpseLoot(FootUnit& unit)
{
    if (unit.crewCorpseLootCreated || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount()) return;
    unit.crewCorpseLootCreated = true;
    const CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
    const Equipment& equipment = g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)];
    LootContainer container;
    container.position = unit.position;
    container.position.y = unit.position.y;
    container.crewCorpse = true;
    std::snprintf(container.ownerName, sizeof(container.ownerName), "%s", member.name);
    const int equipped[] = {equipment.melee, equipment.ranged, equipment.grapple, equipment.trinket,
        equipment.clothing, equipment.pocketA, equipment.pocketB};
    const uint32_t equippedAffixes[] = {equipment.meleeAffixes, equipment.rangedAffixes,
        equipment.grappleAffixes, equipment.trinketAffixes, 0u, 0u, 0u};
    for (size_t equippedIndex = 0; equippedIndex < std::size(equipped); ++equippedIndex)
    {
        const int itemIndex = equipped[equippedIndex];
        if (!IsValidItemIndex(itemIndex) || container.entryCount >= static_cast<int>(container.entries.size())) continue;
        LootEntry& entry = container.entries[static_cast<size_t>(container.entryCount++)];
        entry.kind = LootEntryKind::Item;
        entry.itemIndex = itemIndex;
        entry.amount = 1;
        entry.charges = Item(itemIndex).kind == ItemKind::Ammo ? kAmmoStackLimit : 0;
        entry.affixes = equippedAffixes[equippedIndex];
        entry.revealed = true;
    }
    g_game.lootContainers.push_back(container);
}

void BeginFootUnitDeathAnimation(FootUnit& unit)
{
    unit.deathAnimationTimer = 0.0f;
    unit.deathYaw = unit.yaw;
    unit.moving = false;

    // Dead units leave the gameplay update immediately. Clear transient
    // combat state now, otherwise the fatal attack/reload/hit pose remains
    // frozen and can leak into the corpse or fallback renderer.
    unit.reload = 0.0f;
    unit.rangedReloadDuration = 0.0f;
    unit.meleeAnim = 0.0f;
    unit.rangedAnim = 0.0f;
    unit.windupTimer = 0.0f;
    unit.specialState = 0;
    unit.specialTarget = -1;
    unit.specialApplied = false;
    unit.actionStateTimer = 0.0f;
    unit.hitReactionTimer = 0.0f;
    unit.hitReactionDuration = 0.0f;
    unit.hitReactionYawOffset = 0.0f;
    unit.hitReactionLean = 0.0f;
    unit.combatHitStopTimer = 0.0f;
    unit.meleeActionBasisValid = false;
    unit.meleeActionRootDriveApplied = 0.0f;
    unit.meleeContactBaselineValid = false;
    unit.staggerTimer = 0.0f;
    unit.executionAvailable = false;
    unit.postureBreakPose = 0;
    unit.knockbackVelocity = {0.0f, 0.0f, 0.0f};
    unit.weaponTrail = WeaponTrail{};
}

void InterruptFootUnitBasicMeleeForHit(
    FootUnit& unit,
    float recoverySeconds)
{
    if (unit.specialState < 10 || unit.specialState > 11)
    {
        return;
    }
    unit.specialState = 12;
    unit.specialApplied = true;
    unit.actionStateTimer = std::max(
        unit.actionStateTimer, recoverySeconds);
    unit.windupTimer = 0.0f;
    unit.meleeAnim = 0.0f;
    unit.meleeCooldown = std::max(
        unit.meleeCooldown, recoverySeconds + 0.28f);
    unit.meleeContactBaselineValid = false;
    unit.meleeClashResolvedSerial = unit.meleeAttackSerial;
    unit.meleeBodyResolvedSerial = unit.meleeAttackSerial;
    unit.weaponTrail.emitting = false;
    unit.weaponTrail.previousWeaponTransformValid = false;
}

void MakeCrewDeathPermanent(FootUnit& unit, const wchar_t* message)
{
    if (unit.team != UnitTeam::Ally || unit.crewLifeState == CrewCombatLifeState::Dead) return;
    unit.crewLifeState = CrewCombatLifeState::Dead;
    unit.navalGangwayCrossing = false;
    unit.navalGangwayShip = -1;
    unit.navalBoardingDestination = -1;
    unit.navalBoardingAdmitted = false;
    unit.navalCarrierValid = false;
    unit.navalPath.clear();
    unit.followGrappleActive = unit.shipBattleBoarderGrappleActive = false;
    unit.navalRecovery = NavalRecoveryPhase::None;
    unit.moving = false;
    unit.alive = false;
    unit.health = 0;
    unit.bleedoutRemaining = 0.0f;
    unit.rescueClaimCrewIndex = -1;
    unit.rescueProgress = 0.0f;
    BeginFootUnitDeathAnimation(unit);
    SpawnCrewCorpseLoot(unit);
    if (unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
        member.health = 0;
        member.morale = std::max(0.0f, member.morale - 0.22f);
    }
    g_game.crew.morale = std::max(0, g_game.crew.morale - 1);
    if (message) LogMessage(message);
}

void DamageFootUnit(size_t unitIndex, int damage, const XMFLOAT3& sourcePosition, float knockbackForce, bool critical, bool rangedHit)
{
    if (unitIndex >= g_game.footUnits.size())
    {
        return;
    }

    FootUnit& unit = g_game.footUnits[unitIndex];
    if (!unit.alive)
    {
        return;
    }
    const XMFLOAT3 hitDirection = Direction2D(sourcePosition, unit.position);
    const XMFLOAT3 unitRight = ShipRight(unit.yaw);
    const float hitSide = hitDirection.x * unitRight.x + hitDirection.z * unitRight.z;
    unit.hitReactionDuration = rangedHit ? (critical ? 0.40f : 0.31f) : (critical ? 0.34f : 0.26f);
    unit.hitReactionTimer = unit.hitReactionDuration;
    unit.hitReactionYawOffset = std::clamp(hitSide * (rangedHit ? (critical ? 0.64f : 0.48f) : (critical ? 0.56f : 0.38f)), -0.72f, 0.72f);
    unit.hitReactionLean = rangedHit ? (critical ? 0.36f : 0.26f) : (critical ? 0.30f : 0.21f);
    if (unit.specialState >= 10 && unit.specialState <= 11)
    {
        InterruptFootUnitBasicMeleeForHit(
            unit,
            critical ? 0.72f : (rangedHit ? 0.52f : 0.42f));
    }
    if (unit.kind == FootUnitKind::SeaWitch && unit.specialState >= 40 && unit.windupTimer > 0.0f)
    {
        unit.specialState = 0;
        unit.specialApplied = true;
        unit.windupTimer = 0.0f;
        unit.meleeAnim = 0.0f;
        unit.actionStateTimer = std::max(unit.actionStateTimer, 0.55f);
        unit.specialCooldown = std::max(unit.specialCooldown, 1.25f);
        LogMessage(L"The sea witch's spell was interrupted.");
    }
    if (unit.kind == FootUnitKind::TrainingDummy)
    {
        const int finalDamage = std::max(1, damage);
        unit.health = unit.maxHealth;
        unit.morale = 1.0f;
        unit.knockbackVelocity = {0.0f, 0.0f, 0.0f};
        const XMFLOAT3 impact{unit.position.x, unit.position.y + 0.82f, unit.position.z};
        g_game.effects.push_back({impact, rangedHit ? Color(1.0f, 0.88f, 0.42f) : Color(1.0f, 0.72f, 0.18f), 0.0f, rangedHit ? 0.16f : 0.24f, critical ? 2.05f : 1.55f});
        g_game.effects.push_back({impact, rangedHit ? Color(0.92f, 0.28f, 0.08f) : Color(1.0f, 0.28f, 0.08f), 0.0f, 0.13f, critical ? 1.25f : 0.90f});
        g_game.damageNumbers.push_back({{unit.position.x, unit.position.y + 0.92f, unit.position.z}, finalDamage, 0.0f, 0.85f, true, critical});
        return;
    }
    if (unit.team == UnitTeam::Enemy && !unit.hostile)
    {
        unit.hostile = true;
        unit.panicTimer = 0.0f;
        unit.aggroOnProximity = false;
        g_game.effects.push_back({unit.position, Color(0.92f, 0.16f, 0.10f), 0.0f, 0.45f, 1.35f});
        if (unit.kind == FootUnitKind::TideTouchedIslander)
        {
            for (FootUnit& nearby : g_game.footUnits)
            {
                if (nearby.alive && nearby.kind == FootUnitKind::TideTouchedIslander && Length2D(nearby.position, unit.position) <= 8.0f)
                {
                    nearby.hostile = true;
                    nearby.aggroOnProximity = false;
                    nearby.panicTimer = 0.0f;
                }
            }
            LogMessage(L"The tide-touched islanders answer the attack.");
        }
        else
            LogMessage(unit.kind == FootUnitKind::Primitive ? L"Tribe warrior enraged." : L"Wildlife provoked.");
    }

    int finalDamage = std::max(1, damage);

    if (unit.kind == FootUnitKind::Troll &&
        unit.health > 0 &&
        static_cast<float>(unit.health) <= static_cast<float>(std::max(1, unit.maxHealth)) * 0.30f)
    {
        finalDamage = std::max(1, static_cast<int>(std::round(static_cast<float>(finalDamage) * 1.18f)));
    }
    unit.health -= finalDamage;
    unit.morale = std::max(0.0f, unit.morale - 0.12f - static_cast<float>(damage) * 0.006f);
    AddKnockback(unit.knockbackVelocity, unit.position, sourcePosition, knockbackForce);
    if (unit.morale < 0.22f && unit.health > 0)
    {
        unit.panicTimer = 4.2f;
    }
    const XMFLOAT3 impact{unit.position.x, unit.position.y + 0.72f, unit.position.z};
    HitEffect bodyHit{impact, rangedHit ? Color(1.0f, 0.84f, 0.34f) : (unit.team == UnitTeam::Enemy ? Color(0.76f, 0.08f, 0.045f) : Color(0.26f, 0.55f, 0.86f)), 0.0f, rangedHit ? 0.17f : (critical ? 0.28f : 0.20f), critical ? 1.70f : 1.18f};
    bodyHit.style = rangedHit ? HitEffectStyle::RangedImpact : (critical || IsLargeMonsterKind(unit.kind) ? HitEffectStyle::HeavyHit : HitEffectStyle::FleshHit);
    bodyHit.yaw = std::atan2(hitDirection.x, hitDirection.z);
    g_game.effects.push_back(bodyHit);
    g_game.damageNumbers.push_back({{unit.position.x, unit.position.y + 0.44f, unit.position.z}, finalDamage, 0.0f, 0.85f, unit.team == UnitTeam::Enemy, critical});

    if (unit.health <= 0)
    {
        if (unit.team == UnitTeam::Ally)
        {
            MakeCrewDeathPermanent(unit, L"A crew member died.");
            return;
        }
        unit.alive = false;
        BeginFootUnitDeathAnimation(unit);
        g_game.effects.push_back({unit.position, Color(1.0f, 0.74f, 0.18f), 0.0f, 0.7f, 1.7f});
        NotifySideQuestUnitDefeated(unit);
        SpawnFootUnitLoot(unit);
        const bool defeatedContractBandit = unit.team == UnitTeam::Enemy &&
            (unit.kind == FootUnitKind::Pirate || unit.kind == FootUnitKind::PirateGunner);
        if (defeatedContractBandit && unit.skyIslandIndex<0)
        {
            NotifyFirstContractBanditDefeated(unit.position);
        }
        const bool defeatedTroll = unit.team == UnitTeam::Enemy && unit.kind == FootUnitKind::Troll;
        const bool defeatedLargeMonster = unit.team == UnitTeam::Enemy && IsLargeMonsterKind(unit.kind);
        if (unit.team == UnitTeam::Enemy && unit.dropsLoot)
        {
            const bool eliteMonster = defeatedTroll || defeatedLargeMonster;
            g_game.ship.infamy += eliteMonster ? 8 : 1;
            if (eliteMonster)
            {
                g_game.ship.gold += 90 + unit.tier * 35;
                g_game.effects.push_back({unit.position, Color(0.95f, 0.70f, 0.16f), 0.0f, 1.0f, 3.2f});
                LogMessage(defeatedTroll ? L"Troll defeated. A heavy bounty purse spills out." : L"Large monster defeated. A heavy bounty purse spills out.");
            }
            g_game.crew.morale = std::min(10, g_game.crew.morale + (eliteMonster ? 2 : 1));
            g_game.playerMorale = Clamp01(g_game.playerMorale + (eliteMonster ? 0.18f : 0.08f));
            const float monsterExperience = IsMonsterKind(unit.kind) ? MonsterProfile(unit.kind).experience : 9.0f;
            GainExperience((eliteMonster ? std::max(24.0f, monsterExperience) : monsterExperience) + static_cast<float>(unit.maxHealth) * 0.12f);
        }
        else if (unit.team == UnitTeam::Ally)
        {
            if (unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
            {
                CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
                member.health = 0;
                member.morale = std::max(0.0f, member.morale - 0.22f);
            }
            g_game.crew.morale = std::max(0, g_game.crew.morale - 1);
        }
    }
}

XMFLOAT3 PlayerAimDirection2D()
{
    XMFLOAT3 direction = CameraForward(g_game.camera.yaw, 0.0f);
    direction.y = 0.0f;
    const float length = std::sqrt(direction.x * direction.x + direction.z * direction.z);
    if (length < 0.001f)
    {
        return ShipForward(g_game.captainYaw);
    }
    return {direction.x / length, 0.0f, direction.z / length};
}

XMFLOAT3 NormalizeShotDirection3D(const XMFLOAT3& direction, const XMFLOAT3& fallback = {0.0f, 0.0f, 1.0f})
{
    const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    if (length < 0.001f)
    {
        return fallback;
    }
    return {direction.x / length, direction.y / length, direction.z / length};
}

XMFLOAT3 PlayerAimDirection3D()
{
    // Hip-fire follows the free-look orientation. Third-person ADS uses the
    // actual rendered LookAt ray through PlayerAimedShotDirection3D below.
    return NormalizeShotDirection3D(
        CameraForward(g_game.camera.yaw, g_game.camera.pitch),
        PlayerAimDirection2D());
}

XMFLOAT3 PlayerAimedShotDirection3D(const XMFLOAT3& shotOrigin)
{
    const XMFLOAT3 cameraDirection = NormalizeShotDirection3D(
        GameplayCameraCenterDirection(),
        PlayerAimDirection2D());
    constexpr float kAimRange = 60.0f;
    const XMFLOAT3 cameraEnd{
        g_game.camera.position.x + cameraDirection.x * kAimRange,
        g_game.camera.position.y + cameraDirection.y * kAimRange,
        g_game.camera.position.z + cameraDirection.z * kAimRange};

    float targetDistance = kAimRange;
    XMFLOAT3 solidImpact{};
    if (SceneSegmentHitsSolid(g_game.camera.position, cameraEnd, 0.025f, &solidImpact))
    {
        const float dx = solidImpact.x - g_game.camera.position.x;
        const float dy = solidImpact.y - g_game.camera.position.y;
        const float dz = solidImpact.z - g_game.camera.position.z;
        targetDistance = std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // Scene solids do not include FootUnits. Select the nearest living unit
    // whose gameplay hit volume crosses the centre camera ray, but never one
    // hidden behind the already selected solid impact.
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (!unit.alive || !AreEnemies(UnitTeam::Player, unit.team)) continue;
        const XMFLOAT3 center{unit.position.x, unit.position.y + 0.48f, unit.position.z};
        const float toX = center.x - g_game.camera.position.x;
        const float toY = center.y - g_game.camera.position.y;
        const float toZ = center.z - g_game.camera.position.z;
        const float along =
            toX * cameraDirection.x +
            toY * cameraDirection.y +
            toZ * cameraDirection.z;
        if (along <= 0.05f || along >= targetDistance) continue;
        const XMFLOAT3 closest{
            g_game.camera.position.x + cameraDirection.x * along,
            g_game.camera.position.y + cameraDirection.y * along,
            g_game.camera.position.z + cameraDirection.z * along};
        const float horizontalDx = closest.x - center.x;
        const float horizontalDz = closest.z - center.z;
        if (horizontalDx * horizontalDx + horizontalDz * horizontalDz <= 0.75f * 0.75f &&
            std::abs(closest.y - center.y) <= 0.86f)
        {
            targetDistance = along;
        }
    }

    const XMFLOAT3 target{
        g_game.camera.position.x + cameraDirection.x * targetDistance,
        g_game.camera.position.y + cameraDirection.y * targetDistance,
        g_game.camera.position.z + cameraDirection.z * targetDistance};
    return NormalizeShotDirection3D(
        {target.x - shotOrigin.x, target.y - shotOrigin.y, target.z - shotOrigin.z},
        cameraDirection);
}

XMFLOAT3 RotateDirection2D(const XMFLOAT3& direction, float radians)
{
    const float s = std::sin(radians);
    const float c = std::cos(radians);
    return {
        direction.x * c + direction.z * s,
        0.0f,
        direction.z * c - direction.x * s};
}

float PlayerRangedCrosshairRadius(const ItemDef& ranged)
{
    const float heavyWeaponSpread = std::max(0.0f, static_cast<float>(ranged.power - 12)) * 0.00045f;
    const float speedSpread = std::max(0.0f, 1.12f - ranged.speed) * 0.020f;
    const float skillTightening =
        static_cast<float>(g_game.playerStats.agility) * 0.00055f +
        static_cast<float>(g_game.playerStats.cunning) * 0.00045f;
    const float baseRadius = std::clamp(0.026f + heavyWeaponSpread + speedSpread - skillTightening, 0.010f, 0.056f);
    float hipFireScale = 2.05f;
    switch (RangedFamily(ranged))
    {
    case RangedWeaponFamily::Pistol: hipFireScale = 1.78f; break;
    case RangedWeaponFamily::Carbine: hipFireScale = 2.08f; break;
    case RangedWeaponFamily::Musket: hipFireScale = 2.38f; break;
    case RangedWeaponFamily::DragonGun: hipFireScale = 1.92f; break;
    case RangedWeaponFamily::Bow: hipFireScale = 1.0f; break;
    }
    const float movementPenalty = g_game.playerMoving ? 0.34f : 0.0f;
    const float hipRadius = baseRadius * (hipFireScale + movementPenalty);
    const float aimedRadius = baseRadius * 0.38f;
    const float aimT = Clamp01(g_game.playerRangedAimBlend);
    const float stableAim = aimT * aimT * (3.0f - 2.0f * aimT);
    return hipRadius + (aimedRadius - hipRadius) * stableAim;
}

float PlayerRangedCrosshairRadius()
{
    return HasPlayerRanged() ? PlayerRangedCrosshairRadius(Item(g_game.playerEquipment.ranged)) : 0.018f;
}

float FootUnitPostureCapacity(const FootUnit& unit)
{
    if (IsMonsterKind(unit.kind))
    {
        return MonsterProfile(unit.kind).maxPosture + static_cast<float>(unit.tier) * (MonsterProfile(unit.kind).large ? 22.0f : 8.0f);
    }
    if (unit.kind == FootUnitKind::Troll)
    {
        return 150.0f + static_cast<float>(unit.tier) * 25.0f;
    }
    if (unit.kind == FootUnitKind::PirateBrute || unit.kind == FootUnitKind::Primitive)
    {
        return 82.0f + static_cast<float>(unit.tier) * 12.0f;
    }
    return 52.0f + static_cast<float>(unit.tier) * 9.0f;
}

void EnsureFootUnitPosture(FootUnit& unit)
{
    if (unit.maxPosture <= 0.0f)
    {
        unit.maxPosture = FootUnitPostureCapacity(unit);
    }
    if (unit.posture < 0.0f)
    {
        unit.posture = unit.maxPosture;
    }
}

void DamageFootUnitPosture(FootUnit& unit, float amount)
{
    if (!unit.alive || unit.kind == FootUnitKind::TrainingDummy)
    {
        return;
    }
    EnsureFootUnitPosture(unit);
    if (unit.staggerTimer > 0.0f)
    {
        return;
    }
    unit.posture = std::max(0.0f, unit.posture - std::max(0.0f, amount));
    unit.postureRecoveryDelay = IsLargeMonsterKind(unit.kind) ? 2.8f : 2.1f;
    if (unit.posture <= 0.0f)
    {
        unit.staggerTimer = IsLargeMonsterKind(unit.kind) ? 4.2f : 3.4f;
        unit.executionAvailable = true;
        unit.postureBreakPose =
            (IsLargeMonsterKind(unit.kind) || unit.kind == FootUnitKind::PirateBrute || unit.kind == FootUnitKind::Primitive)
                ? 1
                : 2;
        unit.specialState = 12;
        unit.specialApplied = true;
        unit.actionStateTimer = unit.staggerTimer;
        unit.windupTimer = 0.0f;
        unit.meleeContactBaselineValid = false;
        unit.meleeClashResolvedSerial = unit.meleeAttackSerial;
        unit.meleeBodyResolvedSerial = unit.meleeAttackSerial;
        unit.weaponTrail.emitting = false;
        unit.weaponTrail.previousWeaponTransformValid = false;
        unit.meleeCooldown = std::max(unit.meleeCooldown, unit.staggerTimer + 0.35f);
        unit.hitReactionDuration = std::max(unit.hitReactionDuration, unit.staggerTimer);
        unit.hitReactionTimer = unit.hitReactionDuration;
        unit.hitReactionLean = unit.postureBreakPose == 2 ? 1.08f : 0.52f;
        HitEffect breakEffect{{unit.position.x, unit.position.y + 0.78f, unit.position.z}, Color(1.0f, 0.74f, 0.18f), 0.0f, 0.32f, IsLargeMonsterKind(unit.kind) ? 1.85f : 1.35f};
        breakEffect.style = HitEffectStyle::Parry;
        g_game.effects.push_back(breakEffect);
        LogMessage(IsLargeMonsterKind(unit.kind) ? L"Large monster posture broken. Strike the weak point!" : L"Enemy staggered. Attack to execute!");
    }
}

int FindExecutableEnemy(float range)
{
    int best = -1;
    float bestDistance = range;
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        const FootUnit& unit = g_game.footUnits[i];
        if (!unit.alive || unit.team != UnitTeam::Enemy || unit.staggerTimer <= 0.0f || !unit.executionAvailable)
        {
            continue;
        }
        const float distance = Length2D(g_game.captainPosition, unit.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

float PlayerRangedReloadDuration(const ItemDef& ranged)
{
    float familyScale = 1.0f;
    switch (RangedFamily(ranged))
    {
    case RangedWeaponFamily::Pistol: familyScale = 0.82f; break;
    case RangedWeaponFamily::Musket: familyScale = 1.34f; break;
    case RangedWeaponFamily::Carbine: familyScale = 1.02f; break;
    case RangedWeaponFamily::DragonGun: familyScale = 1.52f; break;
    case RangedWeaponFamily::Bow: familyScale = 0.0f; break;
    }
    return std::max(
        0.14f,
        familyScale * 1.05f /
            std::max(0.35f, ranged.speed + static_cast<float>(g_game.playerStats.agility) * 0.045f) /
            PlayerAttackSpeedMultiplier());
}

template<class OriginalState>
float PlayerRangedReloadProgressOriginalCpu(const OriginalState& state)
{
    if (state.playerReload <= 0.0f || state.playerRangedReloadDuration <= 0.001f)
    {
        return 1.0f;
    }
    return Clamp01(1.0f - state.playerReload / state.playerRangedReloadDuration);
}

float PlayerRangedReloadProgress()
{
    return PlayerRangedReloadProgressOriginalCpu(g_game);
}

XMFLOAT3 ApplyShotSpread2D(const XMFLOAT3& direction, float maxRadians, const XMFLOAT3& seedPosition, float salt)
{
    if (maxRadians <= 0.001f)
    {
        return direction;
    }
    const float a = RandomFromPosition(seedPosition, salt);
    const float b = RandomFromPosition(seedPosition, salt + 1.731f);
    const float angle = (a - b) * maxRadians;
    return RotateDirection2D(direction, angle);
}

XMFLOAT3 ApplyShotSpread3D(const XMFLOAT3& direction, float maxRadians, const XMFLOAT3& seedPosition, float salt)
{
    if (maxRadians <= 0.001f)
    {
        return NormalizeShotDirection3D(direction, {0.0f, 0.0f, 1.0f});
    }

    const XMFLOAT3 forward = NormalizeShotDirection3D(direction, {0.0f, 0.0f, 1.0f});
    const XMFLOAT3 yawedFlat = RotateDirection2D(forward, (RandomFromPosition(seedPosition, salt) - RandomFromPosition(seedPosition, salt + 1.731f)) * maxRadians);
    const XMFLOAT3 yawed{yawedFlat.x, forward.y, yawedFlat.z};
    const float pitchOffset = (RandomFromPosition(seedPosition, salt + 2.417f) - RandomFromPosition(seedPosition, salt + 3.113f)) * maxRadians * 0.46f;
    return NormalizeShotDirection3D({yawed.x, yawed.y + pitchOffset, yawed.z}, forward);
}

float RangedMuzzleForwardOffset(RangedWeaponFamily family)
{
    switch (family)
    {
    case RangedWeaponFamily::Pistol: return 0.38f;
    case RangedWeaponFamily::Carbine: return 0.47f;
    case RangedWeaponFamily::Musket: return 0.53f;
    case RangedWeaponFamily::DragonGun: return 0.55f;
    case RangedWeaponFamily::Bow: return 0.46f;
    }
    return 0.38f;
}

XMFLOAT3 RangedMuzzleFromActor(
    const XMFLOAT3& actorOrigin,
    const XMFLOAT3& direction,
    RangedWeaponFamily family)
{
    const XMFLOAT3 aim = NormalizeShotDirection3D(
        direction,
        ShipForward(g_game.captainYaw));
    const float flatLength = std::sqrt(aim.x * aim.x + aim.z * aim.z);
    const XMFLOAT3 flatForward = flatLength > 0.001f
        ? XMFLOAT3{aim.x / flatLength, 0.0f, aim.z / flatLength}
        : ShipForward(g_game.captainYaw);
    const XMFLOAT3 right{flatForward.z, 0.0f, -flatForward.x};
    const float forwardOffset = RangedMuzzleForwardOffset(family);
    const float handSide = family == RangedWeaponFamily::Bow ? -0.04f : 0.055f;
    return {
        actorOrigin.x + flatForward.x * forwardOffset + right.x * handSide,
        actorOrigin.y + 0.58f + aim.y * forwardOffset,
        actorOrigin.z + flatForward.z * forwardOffset + right.z * handSide};
}

XMFLOAT3 PlayerRangedMuzzlePosition(
    RangedWeaponFamily family,
    const XMFLOAT3& direction)
{
    if (!g_game.firstPerson)
    {
        return RangedMuzzleFromActor(g_game.captainPosition, direction, family);
    }

    const XMFLOAT3 aim = NormalizeShotDirection3D(
        direction,
        CameraForward(g_game.camera.yaw, g_game.camera.pitch));
    const XMFLOAT3 right = ShipRight(g_game.camera.yaw);
    const XMFLOAT3 up = CameraUp(g_game.camera.yaw, g_game.camera.pitch);
    const bool longGun = family == RangedWeaponFamily::Musket ||
        family == RangedWeaponFamily::Carbine ||
        family == RangedWeaponFamily::DragonGun;
    const float forwardOffset = family == RangedWeaponFamily::DragonGun
        ? 1.22f
        : (family == RangedWeaponFamily::Musket
            ? 1.20f
            : (family == RangedWeaponFamily::Carbine
                ? 1.11f
                : (family == RangedWeaponFamily::Bow ? 0.92f : 1.00f)));
    const float rightOffset = longGun ? 0.11f :
        (family == RangedWeaponFamily::Bow ? 0.17f : 0.27f);
    const float upOffset = longGun ? -0.015f :
        (family == RangedWeaponFamily::Bow ? -0.08f : -0.07f);
    return {
        g_game.camera.position.x + aim.x * forwardOffset +
            right.x * rightOffset + up.x * upOffset,
        g_game.camera.position.y + aim.y * forwardOffset +
            right.y * rightOffset + up.y * upOffset,
        g_game.camera.position.z + aim.z * forwardOffset +
            right.z * rightOffset + up.z * upOffset};
}

void FireFootShotDirection3D(
    const XMFLOAT3& origin,
    const XMFLOAT3& direction,
    UnitTeam team,
    int damage,
    float knockback,
    bool critical = false,
    RangedWeaponFamily family = RangedWeaponFamily::Pistol,
    PlayerRangedAction playerAction = PlayerRangedAction::Normal,
    WeaponSkillId playerSkill = WeaponSkillId::Handgun)
{
    const XMFLOAT3 shotDirection = NormalizeShotDirection3D(direction, {0.0f, 0.0f, 1.0f});

    FootShot shot;
    // `origin` is the physical muzzle/nock, not the actor root. Keeping this
    // single origin for the projectile and its effects prevents shots and
    // smoke from visibly emerging from the torso.
    shot.position = origin;
    shot.previousPosition = shot.position;
    const float projectileSpeed = RangedProjectileSpeed(family);
    shot.velocity = {shotDirection.x * projectileSpeed, shotDirection.y * projectileSpeed, shotDirection.z * projectileSpeed};
    shot.team = team;
    shot.damage = damage;
    shot.knockback = knockback;
    shot.critical = critical;
    shot.family = family;
    shot.playerAction = team == UnitTeam::Player ? playerAction : PlayerRangedAction::Normal;
    shot.playerSkill = playerSkill;
    g_game.footShots.push_back(shot);
    const XMFLOAT3 muzzle = shot.position;
    if (family == RangedWeaponFamily::Bow)
    {
        HitEffect releaseEffect{muzzle, Color(0.72f, 0.82f, 0.58f), 0.0f, 0.10f, 0.62f};
        g_game.effects.push_back(releaseEffect);
        return;
    }
    HitEffect muzzleEffect{muzzle, team == UnitTeam::Enemy ? Color(1.0f, 0.34f, 0.08f) : Color(1.0f, 0.86f, 0.30f), 0.0f, family == RangedWeaponFamily::DragonGun ? 0.18f : 0.12f, critical ? 1.45f : 1.05f};
    muzzleEffect.style = HitEffectStyle::RangedMuzzle;
    muzzleEffect.yaw = std::atan2(shotDirection.x, shotDirection.z);
    muzzleEffect.scale *= family == RangedWeaponFamily::DragonGun ? 1.80f : (family == RangedWeaponFamily::Musket ? 1.25f : 1.0f);
    g_game.effects.push_back(muzzleEffect);
    HitEffect smokeEffect{muzzle, Color(0.46f, 0.44f, 0.40f), 0.0f, family == RangedWeaponFamily::DragonGun ? 0.48f : 0.34f, family == RangedWeaponFamily::DragonGun ? 1.45f : 0.90f};
    smokeEffect.style = HitEffectStyle::RangedSmoke;
    smokeEffect.yaw = muzzleEffect.yaw;
    g_game.effects.push_back(smokeEffect);
}

bool TryQueuePlayerRangedAction(PlayerRangedAction action)
{
    if (!HasPlayerRanged()) return false;
    const ItemDef& weapon = Item(g_game.playerEquipment.ranged);
    if (!IsRangedActionCompatible(action, weapon)) return false;
    const WeaponSkillId skill = WeaponSkillForRanged(weapon);
    if (!PlayerHasWeaponSkillLevel(skill, RequiredWeaponSkillLevel(action))) return false;
    g_game.playerQueuedRangedAction = action;
    return true;
}

PlayerRangedAction ResolvePlayerRangedAction(const ItemDef& weapon)
{
    const PlayerRangedAction queued = g_game.playerQueuedRangedAction;
    g_game.playerQueuedRangedAction = PlayerRangedAction::Normal;
    if (!IsRangedActionCompatible(queued, weapon)) return PlayerRangedAction::Normal;
    const WeaponSkillId skill = WeaponSkillForRanged(weapon);
    return PlayerHasWeaponSkillLevel(skill, RequiredWeaponSkillLevel(queued)) ? queued : PlayerRangedAction::Normal;
}

// Central activation boundary for future firearm techniques.  Concrete skills
// should queue an authored PlayerRangedAction here; TryPlayerRanged remains the
// only place that spends ammunition and starts the projectile/reload cycle.
bool TryActivatePlayerRangedTechnique(PlayerRangedAction action)
{
    if (!IsWalkMode() || !HasPlayerRanged() || g_game.playerReload > 0.0f) return false;
    if (!g_game.playerRangedAiming || g_game.playerRangedAimBlend < 0.30f) return false;
    return TryQueuePlayerRangedAction(action);
}

void FireFootShotDirection(const XMFLOAT3& origin, const XMFLOAT3& direction, UnitTeam team, int damage, float knockback, bool critical = false, RangedWeaponFamily family = RangedWeaponFamily::Pistol)
{
    XMFLOAT3 shotDirection = direction;
    shotDirection.y = 0.0f;
    const XMFLOAT3 muzzle = RangedMuzzleFromActor(origin, shotDirection, family);
    FireFootShotDirection3D(muzzle, shotDirection, team, damage, knockback, critical, family);
}

void FireFootShot(const XMFLOAT3& origin, const XMFLOAT3& target, UnitTeam team, int damage, float knockback, bool critical = false)
{
    FireFootShotDirection(origin, Direction2D(origin, target), team, damage, knockback, critical);
}

void TryPlayerRanged()
{
    if (g_game.playerThrowActive) return;
    SyncPlayerEquipmentFromHeldItem();
    if (!IsWalkMode() || PlayerWaterBlocksWeapons())
    {
        return;
    }
    if (g_game.playerReload > 0.0f)
    {
        LogMessage(L"Ranged weapon is reloading.");
        return;
    }
    if (!HasPlayerRanged())
    {
        LogMessage(L"No ranged weapon equipped.");
        return;
    }
    if (g_game.playerHealth <= 0)
    {
        return;
    }
    if (g_game.playerControlLockTimer > 0.0f)
    {
        LogMessage(L"Captain is staggered.");
        return;
    }

    const ItemDef& ranged = Item(g_game.playerEquipment.ranged);
    const RangedWeaponFamily family = RangedFamily(ranged);
    if (family == RangedWeaponFamily::Bow)
    {
        if (!g_game.playerRangedAiming)
        {
            LogMessage(L"Aim the bow before drawing.");
            return;
        }
        if (PlayerArrowCount() <= 0)
        {
            LogMessage(L"Out of arrows.");
            return;
        }
        if (!g_game.playerBowCharging)
        {
            const bool explosive = g_game.keys[VK_SHIFT];
            if (explosive && !PlayerHasWeaponSkillLevel(WeaponSkillId::Bow, 1))
            {
                LogMessage(L"Read the Powder Arrow Manual first.");
                return;
            }
            if (explosive && PlayerPowderFlaskCount() <= 0)
            {
                LogMessage(L"An explosive arrow needs a powder flask.");
                return;
            }
            g_game.playerBowCharging = true;
            g_game.playerBowCharge = 0.0f;
            g_game.playerBowExplosiveCharging = explosive;
            g_game.playerBowReleaseTimer = 0.0f;
            g_game.playerBowReleaseStrength = 0.0f;
            LogMessage(explosive ? L"Explosive arrow nocked." : L"Drawing bow.");
        }
        return;
    }
    if (PlayerAmmoCount() <= 0)
    {
        LogMessage(L"Out of ammunition.");
        return;
    }
    const bool hipFire = !g_game.playerRangedAiming || g_game.playerRangedAimBlend < 0.30f;
    const WeaponSkillId weaponSkill = WeaponSkillForRanged(ranged);
    const PlayerRangedAction rangedAction = ResolvePlayerRangedAction(ranged);
    g_game.playerRangedAction = rangedAction;
    g_game.playerRangedItemIndex = g_game.playerEquipment.ranged;
    const bool shoulderAim = !g_game.firstPerson &&
        g_game.playerRangedAiming &&
        g_game.playerRangedAimBlend >= 0.30f;
    const XMFLOAT3 provisionalDirection = PlayerAimDirection3D();
    XMFLOAT3 muzzle = PlayerRangedMuzzlePosition(family, provisionalDirection);
    XMFLOAT3 baseDirection = shoulderAim
        ? PlayerAimedShotDirection3D(muzzle)
        : provisionalDirection;
    muzzle = PlayerRangedMuzzlePosition(family, baseDirection);
    if (shoulderAim)
    {
        // Re-converge on the centre-camera target after moving the ballistic
        // origin from the torso to the actual third-person muzzle.
        baseDirection = PlayerAimedShotDirection3D(muzzle);
    }
    const float crosshairRadius = PlayerRangedCrosshairRadius(ranged);
    const XMFLOAT3 shotDirection = ApplyShotSpread3D(
        baseDirection,
        crosshairRadius * 2.85f,
        g_game.captainPosition,
        g_game.timeSeconds + g_game.playerReload + static_cast<float>(ranged.power) * 0.17f);
    g_game.captainYaw = std::atan2(baseDirection.x, baseDirection.z);
    const XMFLOAT3 aimPoint{
        muzzle.x + shotDirection.x * 18.0f,
        muzzle.y + shotDirection.y * 18.0f,
        muzzle.z + shotDirection.z * 18.0f};
    const bool crit = RandomFromPosition(aimPoint, g_game.playerReload + 5.0f) < PlayerRangedCritChance();
    const int damage = EnchantedPlayerWeaponDamage(
        ranged.power + g_game.playerStats.cunning * 2 + g_game.playerStats.agility +
        (crit ? g_game.playerStats.luck + 8 : 0));
    if (!ConsumePlayerAmmo())
    {
        LogMessage(L"Out of ammunition.");
        return;
    }
    if (family == RangedWeaponFamily::DragonGun)
    {
        constexpr int pelletCount = 6;
        for (int pellet = 0; pellet < pelletCount; ++pellet)
        {
            const XMFLOAT3 pelletDirection = ApplyShotSpread3D(
                baseDirection,
                crosshairRadius * 5.6f + 0.035f,
                g_game.captainPosition,
                g_game.timeSeconds + 20.0f + static_cast<float>(pellet) * 1.73f);
            FireFootShotDirection3D(muzzle, pelletDirection, UnitTeam::Player, std::max(1, damage / 3), RangedKnockbackForce(ranged) * 0.62f, crit && pellet == 0, family, rangedAction, weaponSkill);
        }
    }
    else
    {
        FireFootShotDirection3D(muzzle, shotDirection, UnitTeam::Player, damage, RangedKnockbackForce(ranged), crit, family, rangedAction, weaponSkill);
    }
    g_game.playerRangedReloadDuration = PlayerRangedReloadDuration(ranged);
    g_game.playerReload = g_game.playerRangedReloadDuration;
    g_game.playerRangedAnim = family == RangedWeaponFamily::DragonGun ? 0.46f : (family == RangedWeaponFamily::Musket ? 0.38f : 0.28f);
    g_game.playerRangedRecoil = RangedRecoilStrength(family);
    TriggerCameraImpulse(
        CameraImpulseKind::RangedRecoil,
        (0.050f + static_cast<float>(ranged.power) * 0.0012f) *
            RangedRecoilStrength(family),
        108.0f,
        0.13f,
        RandomFromPosition(g_game.captainPosition, g_game.timeSeconds + 9.0f) >
                0.5f
            ? 1.0f
            : -1.0f);
    g_game.heldWeapon = HeldWeaponKind::Ranged;
    g_game.heldWeaponTimer = 5.0f;
    GainExperience(2.0f);
    LogMessage(crit ? L"Critical shot fired." : (hipFire ? L"Hip-fire shot fired." : L"Ranged weapon fired."));
}

void BeginPlayerRangedAim()
{
    SyncPlayerEquipmentFromHeldItem();
    if (!IsWalkMode() || PlayerWaterBlocksWeapons() || !HasPlayerRanged() || g_game.playerDodgeActive || g_game.playerHealth <= 0)
    {
        return;
    }
    EndPlayerGuard();
    ClearPlayerMeleeAction();
    g_game.playerRangedAiming = true;
    g_game.playerRangedAction = PlayerRangedAction::Normal;
    g_game.playerQueuedRangedAction = PlayerRangedAction::Normal;
    g_game.playerRangedItemIndex = g_game.playerEquipment.ranged;
    g_game.heldWeapon = HeldWeaponKind::Ranged;
    g_game.heldWeaponTimer = 5.0f;
}

void EndPlayerRangedAim()
{
    g_game.playerRangedAiming = false;
    g_game.playerBowCharging = false;
    g_game.playerBowCharge = 0.0f;
    g_game.playerBowExplosiveCharging = false;
    g_game.playerQueuedRangedAction = PlayerRangedAction::Normal;
}

void ReleasePlayerBowShot()
{
    if (PlayerWaterBlocksWeapons())
    {
        EndPlayerRangedAim();
        return;
    }
    if (!g_game.playerBowCharging || !HasPlayerRanged() || RangedFamily(Item(g_game.playerEquipment.ranged)) != RangedWeaponFamily::Bow)
    {
        return;
    }
    const float charge = Clamp01(g_game.playerBowCharge);
    const bool explosive = g_game.playerBowExplosiveCharging;
    g_game.playerBowCharging = false;
    g_game.playerBowCharge = 0.0f;
    g_game.playerBowExplosiveCharging = false;
    if (charge < 0.18f)
    {
        LogMessage(L"Bow draw was too weak.");
        return;
    }
    if (!ConsumePlayerArrow())
    {
        LogMessage(L"Out of arrows.");
        return;
    }
    if (explosive && !ConsumePlayerPowderFlask())
    {
        // The availability check happens when drawing starts, so this is only
        // a defensive fallback for inventory changes during the draw.
        AddInventoryItem(kArrowItemIndex, 1);
        LogMessage(L"The powder flask is missing.");
        return;
    }

    const ItemDef& bow = Item(g_game.playerEquipment.ranged);
    const XMFLOAT3 shotOrigin{
        g_game.captainPosition.x,
        g_game.captainPosition.y + 0.72f,
        g_game.captainPosition.z};
    const XMFLOAT3 direction = !g_game.firstPerson && g_game.playerRangedAiming
        ? PlayerAimedShotDirection3D(shotOrigin)
        : PlayerAimDirection3D();
    FootShot shot;
    shot.position = shotOrigin;
    shot.previousPosition = shot.position;
    const float speed = 8.5f + charge * 18.5f;
    shot.velocity = {
        direction.x * speed,
        direction.y * speed + (1.0f - charge) * 1.6f,
        direction.z * speed};
    shot.team = UnitTeam::Player;
    shot.damage = EnchantedPlayerWeaponDamage(std::max(
        1,
        static_cast<int>(static_cast<float>(bow.power + g_game.playerStats.cunning * 2 + g_game.playerStats.agility) *
            (0.45f + charge * 0.85f) * (explosive ? 0.78f : 1.0f))));
    shot.knockback = 0.55f + charge * 1.15f;
    shot.critical = charge > 0.92f && RandomFromPosition(g_game.captainPosition, g_game.timeSeconds + 4.0f) < PlayerRangedCritChance();
    shot.explosiveArrow = explosive;
    shot.family = RangedWeaponFamily::Bow;
    shot.playerAction = ResolvePlayerRangedAction(bow);
    shot.playerSkill = WeaponSkillId::Bow;
    g_game.footShots.push_back(shot);
    g_game.playerBowReleaseTimer = 0.24f;
    g_game.playerBowReleaseStrength = charge;
    g_game.playerRangedAnim = 0.24f;
    g_game.playerRangedRecoil = 0.08f;
    g_game.captainYaw = std::atan2(direction.x, direction.z);
    GainExperience(1.5f);
    LogMessage(explosive ? L"Explosive arrow released." : (charge > 0.92f ? L"Fully drawn arrow released." : L"Arrow released."));
}

bool TryThrowPlayerExplosive(HeldItemSlot& slot)
{
    if (!IsWalkMode() || PlayerWaterBlocksWeapons() || g_game.playerHealth <= 0 || g_game.playerControlLockTimer > 0.0f)
    {
        return false;
    }
    if (g_game.playerThrowActive || g_game.playerMeleeActive || g_game.playerDodgeActive ||
        g_game.playerItemUseActive || g_game.playerHitReactionTimer > 0.0f ||
        g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting ||
        g_game.playerClimbingShipLadder || g_game.townLadder.active ||
        g_game.pauseMenuOpen || g_game.inventoryOpen ||
        g_game.narrative.open || g_game.shopOpen || g_game.lootContainerOpen ||
        g_game.saveMenuOpen || g_game.debugPanelOpen || g_game.questBoard.open ||
        (g_game.actionTestArena && (g_game.actionArenaPhase == ActionArenaPhase::RewardChoice ||
            g_game.actionArenaPhase == ActionArenaPhase::Defeat)) ||
        g_game.arrivalTransitionActive || g_game.flow != GameFlow::Playing ||
        slot.kind != HeldItemSlotKind::EquippedItem || slot.charges <= 0 ||
        !IsValidItemIndex(slot.index) || Item(slot.index).kind != ItemKind::Throwable)
    {
        return false;
    }
    g_game.playerThrowActive = true;
    g_game.playerThrowReleased = false;
    g_game.playerThrowTimer = 0.0f;
    g_game.playerRangedAnim = 0.0f;
    g_game.playerThrowItem = slot.index;
    g_game.playerThrowSlot = g_game.heldItemSlot;
    g_game.playerThrowCharges = slot.charges;
    g_game.playerThrowAffixes = slot.affixes;
    g_game.playerThrowStartHealth = g_game.playerHealth;
    g_game.playerThrowScene = g_game.scene;
    g_game.playerThrowMode = g_game.mode;
    g_game.playerThrowIsland = g_game.activeWorldIslandIndex;
    g_game.playerThrowLastPosition = g_game.captainPosition;
    return true;
}

bool PlayerThrowInterrupted()
{
    if (!g_game.playerThrowActive) return false;
    if (g_cabinMenu.open || g_game.flow != GameFlow::Playing || g_game.arrivalTransitionActive ||
        g_game.scene != g_game.playerThrowScene || g_game.mode != g_game.playerThrowMode ||
        g_game.activeWorldIslandIndex != g_game.playerThrowIsland ||
        !IsWalkMode() || PlayerWaterBlocksWeapons() || g_game.playerHealth <= 0 ||
        g_game.playerHealth < g_game.playerThrowStartHealth || g_game.playerControlLockTimer > 0.0f ||
        g_game.playerHitReactionTimer > 0.0f || g_game.playerDodgeActive ||
        g_game.playerMeleeActive || g_game.playerItemUseActive ||
        g_game.playerClimbingShipLadder || g_game.townLadder.active ||
        g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting ||
        g_game.pauseMenuOpen || g_game.inventoryOpen || g_game.shopOpen ||
        g_game.lootContainerOpen || g_game.saveMenuOpen || g_game.narrative.open ||
        g_game.debugPanelOpen || g_game.questBoard.open ||
        (g_game.actionTestArena && (g_game.actionArenaPhase == ActionArenaPhase::RewardChoice ||
            g_game.actionArenaPhase == ActionArenaPhase::Defeat))) return true;
    const XMFLOAT3 travel = Sub3D(g_game.captainPosition, g_game.playerThrowLastPosition);
    if (travel.x * travel.x + travel.y * travel.y + travel.z * travel.z > 9.0f) return true;
    // After release the hand slot may be empty; keep the committed display context.
    if (g_game.playerThrowReleased) return false;
    if (!IsValidHeldItemSlotIndex(g_game.playerThrowSlot) ||
        g_game.heldItemSlot != g_game.playerThrowSlot) return true;
    const HeldItemSlot& source = g_game.heldItemSlots[static_cast<size_t>(g_game.playerThrowSlot)];
    return source.kind != HeldItemSlotKind::EquippedItem || source.index != g_game.playerThrowItem ||
        source.charges != g_game.playerThrowCharges || source.affixes != g_game.playerThrowAffixes;
}

void UpdatePlayerThrowAction(float dt)
{
    if (!g_game.playerThrowActive) return;
    if (PlayerThrowInterrupted()) { ClearPlayerThrowAction(); return; }
    g_game.playerThrowLastPosition = g_game.captainPosition;
    g_game.captainYaw = g_game.camera.yaw;
    g_game.playerThrowTimer = std::min(kPlayerThrowDuration,
        g_game.playerThrowTimer + std::max(0.0f, dt));
    if (g_game.playerThrowReleased)
    {
        if (g_game.playerThrowTimer >= kPlayerThrowDuration) ClearPlayerThrowAction();
        return;
    }
    if (g_game.playerThrowTimer < kPlayerThrowReleaseTime) return;
    HeldItemSlot& slot = g_game.heldItemSlots[static_cast<size_t>(g_game.playerThrowSlot)];
    PlayerThrowableProjectile projectile;
    projectile.kind = slot.index == kFirePotItemIndex
        ? PlayerThrowableKind::FirePot
        : (slot.index == kPowderFlaskItemIndex
            ? PlayerThrowableKind::PowderFlask
            : (slot.index == kFireBottleItemIndex
                ? PlayerThrowableKind::FireBottle
                : (slot.index == kLightningBottleItemIndex ? PlayerThrowableKind::LightningBottle : PlayerThrowableKind::Grenado)));
    const XMFLOAT3 aim = PlayerAimDirection3D();
    const XMFLOAT3 right = ShipRight(g_game.camera.yaw);
    projectile.position = {
        g_game.captainPosition.x + aim.x * 0.55f + right.x * 0.18f,
        g_game.captainPosition.y + 0.72f,
        g_game.captainPosition.z + aim.z * 0.55f + right.z * 0.18f};
    const bool fireThrowable = projectile.kind == PlayerThrowableKind::FirePot || projectile.kind == PlayerThrowableKind::FireBottle;
    const float speed = fireThrowable ? 10.2f : 11.5f;
    projectile.velocity = {aim.x * speed, aim.y * speed + 3.6f, aim.z * speed};
    g_game.playerThrowables.push_back(projectile);
    // This single-threaded event owns both consumption and emission. Set the
    // latch before sanitizing the last item; no input/render path emits again.
    g_game.playerThrowReleased = true;
    --slot.charges;
    if (slot.charges <= 0)
    {
        slot = {};
        SanitizeHeldItemSlots();
        SyncPlayerEquipmentFromHeldItem();
    }
    TriggerCameraImpulse(CameraImpulseKind::RangedRecoil, 0.035f, 86.0f, 0.12f);
    LogMessage(projectile.kind == PlayerThrowableKind::LightningBottle
        ? L"Lightning bottle thrown."
        : (fireThrowable ? L"Fire bottle thrown." : L"Explosive thrown."));
    if (g_game.playerThrowTimer >= kPlayerThrowDuration) ClearPlayerThrowAction();
}

void ClearPlayerMeleeAction()
{
    g_game.playerMeleeActive = false;
    g_game.playerMeleeQueued = false;
    g_game.playerWeaponAction = PlayerWeaponAction::Normal;
    g_game.playerQueuedWeaponAction = PlayerWeaponAction::Normal;
    g_game.playerWeaponActionQueued = false;
    g_game.playerMeleeHitApplied = false;
    g_game.playerMeleeArmed = false;
    g_game.playerMeleeItemIndex = -1;
    g_game.playerMeleeComboIndex = 0;
    g_game.playerMeleeGraceComboIndex = 0;
    g_game.playerMeleeTimer = 0.0f;
    g_game.playerMeleeDuration = 0.0f;
    g_game.playerMeleeLungeApplied = 0.0f;
    g_game.playerMeleeComboGrace = 0.0f;
    g_game.playerMeleeSweepProgress = 0.0f;
    g_game.playerMeleePreviousSweepPoseValid = false;
    g_game.playerMeleePreviousSweepAttackSerial = -1;
    g_game.playerMeleeAssistTarget = -1;
    g_game.playerMeleeAssistOriginYaw = g_game.captainYaw;
    g_game.playerSprintAttack = false;
    g_game.playerSprintAttackBlocked = false;
    g_game.playerParryCounterActive = false;
    g_game.playerParryCounterHit = false;
    g_game.playerExecutionActive = false;
    g_game.playerExecutionTarget = -1;
    g_game.playerRenderedBladeValid = false;
}

bool CanStartPlayerMelee()
{
    if (!IsWalkMode() || PlayerWaterBlocksWeapons())
    {
        LogMessage(L"Open the pack chart.");
        return false;
    }
    if (g_game.playerMeleeCooldown > 0.0f)
    {
        LogMessage(L"Blade is recovering.");
        return false;
    }
    if (g_game.playerHealth <= 0)
    {
        return false;
    }
    if (g_game.playerControlLockTimer > 0.0f)
    {
        LogMessage(L"Captain is staggered.");
        return false;
    }
    return true;
}

float PlayerMeleeAssistAcquisitionRadians(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::LightBlade: return 36.0f * (kPi / 180.0f);
    case WeaponFamily::Cutlass: return 34.0f * (kPi / 180.0f);
    case WeaponFamily::Heavy: return 26.0f * (kPi / 180.0f);
    case WeaponFamily::Long: return 22.0f * (kPi / 180.0f);
    case WeaponFamily::Unarmed:
    default: return 38.0f * (kPi / 180.0f);
    }
}

float PlayerMeleeAssistMaximumCorrectionRadians(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::LightBlade: return 26.0f * (kPi / 180.0f);
    case WeaponFamily::Cutlass: return 24.0f * (kPi / 180.0f);
    case WeaponFamily::Heavy: return 18.0f * (kPi / 180.0f);
    case WeaponFamily::Long: return 15.0f * (kPi / 180.0f);
    case WeaponFamily::Unarmed:
    default: return 28.0f * (kPi / 180.0f);
    }
}

float PlayerMeleeSoftLockReleaseRadians(WeaponFamily family)
{
    // Wider than acquisition to provide hysteresis: small camera corrections
    // keep the target, while a deliberate turn breaks the lock immediately.
    switch (family)
    {
    case WeaponFamily::LightBlade: return 56.0f * (kPi / 180.0f);
    case WeaponFamily::Cutlass: return 54.0f * (kPi / 180.0f);
    case WeaponFamily::Heavy: return 48.0f * (kPi / 180.0f);
    case WeaponFamily::Long: return 44.0f * (kPi / 180.0f);
    case WeaponFamily::Unarmed:
    default: return 58.0f * (kPi / 180.0f);
    }
}

float PlayerMeleeTargetViewAngleRadians(const FootUnit& target)
{
    const XMFLOAT3 targetPoint{
        target.position.x,
        target.position.y + FootUnitMeleeCollisionHeight(target) * 0.60f,
        target.position.z};
    const XMFLOAT3& origin = g_game.playerThirdPersonCameraValid
        ? g_game.playerThirdPersonCameraPosition : g_game.camera.position;
    const float dx = targetPoint.x - origin.x;
    const float dy = targetPoint.y - origin.y;
    const float dz = targetPoint.z - origin.z;
    const float length = std::max(0.001f, std::sqrt(dx * dx + dy * dy + dz * dz));
    const XMFLOAT3 viewForward = CameraForward(g_game.camera.yaw, g_game.camera.pitch);
    const float dot = std::clamp(
        (dx * viewForward.x + dy * viewForward.y + dz * viewForward.z) / length,
        -1.0f,
        1.0f);
    return std::acos(dot);
}

float CurrentPlayerMeleeSweepYaw(WeaponFamily /*family*/)
{
    // Both views use the existing third-person simulation-facing basis.
    return g_game.captainYaw;
}

void CapturePlayerMeleeSweepPose(WeaponFamily family)
{
    g_game.playerMeleePreviousSweepOrigin = g_game.captainPosition;
    g_game.playerMeleePreviousSweepYaw = CurrentPlayerMeleeSweepYaw(family);
    g_game.playerMeleePreviousSweepPoseValid = true;
    g_game.playerMeleePreviousSweepAttackSerial = g_game.playerMeleeAttackSerial;
}

float PlayerMeleeSoftLungeBonus(WeaponFamily family)
{
    if (g_game.playerMeleeAssistTarget < 0 ||
        g_game.playerMeleeAssistTarget >= static_cast<int>(g_game.footUnits.size()) ||
        !IsHostileToCrew(g_game.footUnits[static_cast<size_t>(g_game.playerMeleeAssistTarget)]))
    {
        return 0.0f;
    }
    switch (family)
    {
    case WeaponFamily::LightBlade: return 0.09f;
    case WeaponFamily::Cutlass: return 0.08f;
    case WeaponFamily::Heavy: return 0.06f;
    case WeaponFamily::Long: return 0.05f;
    case WeaponFamily::Unarmed:
    default: return 0.12f;
    }
}

int FindPlayerMeleeAssistTarget(
    const WeaponActionStep& step,
    WeaponFamily family,
    float originYaw)
{
    const float acquisitionAngle = PlayerMeleeAssistAcquisitionRadians(family);
    const float acquisitionRange = std::max(
        1.45f,
        step.range + std::max(0.0f, step.lungeDistance) + 0.70f);
    int bestTarget = -1;
    float bestScore = 9999.0f;
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        const FootUnit& unit = g_game.footUnits[i];
        if (!IsHostileToCrew(unit))
        {
            continue;
        }
        const float distance = Length2D(g_game.captainPosition, unit.position);
        if (distance > acquisitionRange)
        {
            continue;
        }
        const XMFLOAT3 direction = Direction2D(g_game.captainPosition, unit.position);
        const float targetYaw = std::atan2(direction.x, direction.z);
        const float angle = std::abs(WrapAngle(targetYaw - originYaw));
        const float viewAngle = PlayerMeleeTargetViewAngleRadians(unit);
        const float verticalViewLimit = std::max(acquisitionAngle, 42.0f * (kPi / 180.0f));
        if (angle > acquisitionAngle || viewAngle > verticalViewLimit)
        {
            continue;
        }

        // Screen-centred intent wins first; distance only resolves otherwise
        // similar candidates so assistance does not jump across the formation.
        const float angleScore = angle / std::max(acquisitionAngle, 0.001f);
        const float distanceScore = distance / std::max(acquisitionRange, 0.001f);
        const float score = angleScore * 0.72f + distanceScore * 0.28f;
        if (score < bestScore)
        {
            bestScore = score;
            bestTarget = static_cast<int>(i);
        }
    }
    return bestTarget;
}

void BeginPlayerMeleeAssistFacing(
    const WeaponActionStep& step,
    const ItemDef& melee,
    bool armed)
{
    const WeaponFamily family = MeleeWeaponFamily(melee, armed);
    const float originYaw = g_game.camera.yaw;
    g_game.playerMeleeAssistOriginYaw = originYaw;
    g_game.playerMeleeAssistTarget = FindPlayerMeleeAssistTarget(step, family, originYaw);
    g_game.captainYaw = originYaw;
    if (g_game.playerMeleeAssistTarget < 0)
    {
        return;
    }

    const FootUnit& target = g_game.footUnits[static_cast<size_t>(g_game.playerMeleeAssistTarget)];
    const XMFLOAT3 direction = Direction2D(g_game.captainPosition, target.position);
    const float targetYaw = std::atan2(direction.x, direction.z);
    const float maximumCorrection = PlayerMeleeAssistMaximumCorrectionRadians(family);
    const float correction = std::clamp(
        WrapAngle(targetYaw - originYaw),
        -maximumCorrection,
        maximumCorrection);
    // Give immediate acknowledgement without snapping the full correction on
    // the input frame; startup blending completes the authored turn.
    g_game.captainYaw = WrapAngle(originYaw + correction * 0.42f);
}

void UpdatePlayerMeleeAssistFacing(
    const WeaponActionStep& step,
    const ItemDef& melee,
    bool armed,
    float dt)
{
    if (g_game.playerExecutionActive || g_game.playerMeleeAssistTarget < 0 ||
        g_game.playerMeleeAssistTarget >= static_cast<int>(g_game.footUnits.size()))
    {
        return;
    }
    const FootUnit& target = g_game.footUnits[static_cast<size_t>(g_game.playerMeleeAssistTarget)];
    if (!IsHostileToCrew(target))
    {
        g_game.playerMeleeAssistTarget = -1;
        return;
    }

    const WeaponFamily family = MeleeWeaponFamily(melee, armed);
    const float maximumRange = std::max(
        1.45f,
        step.range + std::max(0.0f, step.lungeDistance) + 0.90f);
    const bool pulledAway = PlayerMeleeTargetViewAngleRadians(target) >
        PlayerMeleeSoftLockReleaseRadians(family);
    if (Length2D(g_game.captainPosition, target.position) > maximumRange || pulledAway)
    {
        g_game.playerMeleeAssistTarget = -1;
        return;
    }

    if (g_game.playerMeleeTimer >= PlayerMeleeStartupSeconds(step) * 0.92f)
    {
        return;
    }
    const XMFLOAT3 direction = Direction2D(g_game.captainPosition, target.position);
    const float targetYaw = std::atan2(direction.x, direction.z);
    const float maximumCorrection = PlayerMeleeAssistMaximumCorrectionRadians(family);
    const float correction = std::clamp(
        WrapAngle(targetYaw - g_game.playerMeleeAssistOriginYaw),
        -maximumCorrection,
        maximumCorrection);
    const float assistedYaw = WrapAngle(g_game.playerMeleeAssistOriginYaw + correction);
    const float remaining = WrapAngle(assistedYaw - g_game.captainYaw);
    const float maximumStep = 7.5f * std::max(0.0f, dt);
    g_game.captainYaw = WrapAngle(
        g_game.captainYaw + std::clamp(remaining, -maximumStep, maximumStep));
}

bool StartPlayerMeleeStep(int comboIndex, bool sprintAttack = false)
{
    if (PlayerWaterBlocksWeapons()) return false;
    const bool armed = HasPlayerMelee();
    const ItemDef& melee = armed ? Item(g_game.playerEquipment.melee) : kItems[0];
    const WeaponActionProfile& profile = MeleeActionProfile(melee, armed);
    const int clampedCombo = std::clamp(comboIndex, 0, std::max(1, profile.comboCount) - 1);
    const WeaponActionStep& step = MeleeActionStep(melee, armed, clampedCombo);
    const float sprintStaminaCost = sprintAttack ? 0.055f * kPlayerAttackStaminaCostScale : 0.0f;
    const float staminaCost = PlayerMeleeStaminaCost(melee, armed, step) + sprintStaminaCost;
    if (g_game.stamina < staminaCost)
    {
        g_game.playerStaminaWarningTimer = 0.72f;
        LogMessage(L"Too winded to attack.");
        return false;
    }

    SpendPlayerStamina(staminaCost);
    EndPlayerGuard();
    BeginPlayerMeleeAssistFacing(step, melee, armed);
    g_game.playerMeleeActive = true;
    g_game.playerWeaponAction = PlayerWeaponAction::Normal;
    g_game.playerQueuedWeaponAction = PlayerWeaponAction::Normal;
    g_game.playerWeaponActionQueued = false;
    g_game.playerMeleeQueued = false;
    g_game.playerMeleeHitApplied = false;
    g_game.playerMeleeArmed = armed;
    g_game.playerMeleeItemIndex = armed ? g_game.playerEquipment.melee : -1;
    g_game.playerMeleeComboIndex = clampedCombo;
    g_game.playerMeleeGraceComboIndex = clampedCombo;
    g_game.playerMeleeTimer = 0.0f;
    g_game.playerMeleeDuration = MeleeActionDurationSeconds(melee, armed, step);
    g_game.playerMeleeLungeApplied = 0.0f;
    ++g_game.playerMeleeAttackSerial;
    g_game.playerBladeProxyError = 0.0f;
    g_game.playerMeleeSweepProgress = 0.0f;
    g_game.playerSprintAttack = sprintAttack;
    if (sprintAttack && !armed) SelectArenaRunningPunch();
    CapturePlayerMeleeSweepPose(profile.family);
    g_game.playerSprintAttackBlocked = false;
    g_game.playerMeleeComboGrace = 0.0f;
    g_game.playerMeleeCooldown = 0.0f;
    g_game.meleeAnim = std::max(0.12f, g_game.playerMeleeDuration);
    g_game.meleeCrit = false;
    g_game.heldWeapon = armed ? HeldWeaponKind::Melee : HeldWeaponKind::None;
    g_game.heldWeaponTimer = armed ? 5.0f : 0.0f;
    if (sprintAttack)
    {
        TriggerCameraImpulse(
            CameraImpulseKind::MeleeHit,
            0.040f,
            74.0f,
            0.18f,
            MeleeComboSide(clampedCombo) * 0.45f);
        LogMessage(armed ? L"Sprint attack committed." : L"Running strike committed.");
    }
    else
    {
        LogMessage(armed ? L"Melee wind-up." : L"Punch wind-up.");
    }
    return true;
}

bool StartPlayerWeaponAction(PlayerWeaponAction action)
{
    const bool armed = HasPlayerMelee();
    const bool unarmedAction = action >= PlayerWeaponAction::UnarmedPush && action <= PlayerWeaponAction::UnarmedFinisher;
    if ((!armed && !unarmedAction) || !CanStartPlayerMelee()) return false;
    const ItemDef& melee = armed ? Item(g_game.playerEquipment.melee) : kItems[0];
    const WeaponActionStep& step = PlayerWeaponActionStep(action, melee, armed, 0);
    const float staminaCost = PlayerMeleeStaminaCost(melee, armed, step);
    if (g_game.stamina < staminaCost)
    {
        g_game.playerStaminaWarningTimer = 0.72f;
        LogMessage(L"Too winded for that technique.");
        return false;
    }
    SpendPlayerStamina(staminaCost);
    EndPlayerGuard();
    if (PlayerWeaponActionDealsDamage(action))
    {
        BeginPlayerMeleeAssistFacing(step, melee, armed);
    }
    else
    {
        g_game.playerMeleeAssistTarget = -1;
        g_game.playerMeleeAssistOriginYaw = g_game.camera.yaw;
        g_game.captainYaw = g_game.camera.yaw;
    }
    g_game.playerMeleeActive = true;
    g_game.playerMeleeQueued = false;
    g_game.playerWeaponAction = action;
    g_game.playerQueuedWeaponAction = PlayerWeaponAction::Normal;
    g_game.playerWeaponActionQueued = false;
    g_game.playerMeleeHitApplied = false;
    g_game.playerMeleeArmed = armed;
    g_game.playerMeleeItemIndex = armed ? g_game.playerEquipment.melee : -1;
    g_game.playerMeleeComboIndex = 0;
    g_game.playerMeleeGraceComboIndex = 0;
    g_game.playerMeleeTimer = 0.0f;
    g_game.playerMeleeDuration = action == PlayerWeaponAction::CutlassCharge
        ? 60.0f
        : MeleeActionDurationSeconds(melee, armed, step);
    g_game.playerMeleeLungeApplied = 0.0f;
    ++g_game.playerMeleeAttackSerial;
    g_game.playerBladeProxyError = 0.0f;
    g_game.playerMeleeSweepProgress = 0.0f;
    CapturePlayerMeleeSweepPose(MeleeWeaponFamily(melee, armed));
    g_game.playerSprintAttack = false;
    g_game.playerSprintAttackBlocked = false;
    g_game.playerMeleeComboGrace = 0.0f;
    g_game.playerMeleeCooldown = 0.0f;
    g_game.meleeAnim = std::max(0.12f, g_game.playerMeleeDuration);
    g_game.meleeCrit = false;
    g_game.heldWeapon = armed ? HeldWeaponKind::Melee : HeldWeaponKind::None;
    g_game.heldWeaponTimer = armed ? 5.0f : 0.0f;
    wchar_t message[96]{};
    std::swprintf(message, std::size(message), L"%hs.", PlayerWeaponActionName(action));
    LogMessage(message);
    return true;
}

void QueuePlayerWeaponAction(PlayerWeaponAction action)
{
    g_game.playerQueuedWeaponAction = action;
    g_game.playerWeaponActionQueued = true;
}

bool TryPlayerWeaponSpecial()
{
    SyncPlayerEquipmentFromHeldItem();
    if (!HasPlayerMelee())
    {
        if (g_game.playerMeleeActive && g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex + 1 >= MeleeActionProfile(kItems[0], false).comboCount &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::Unarmed, 7))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::UnarmedThrow);
            return true;
        }
        if (!g_game.playerMeleeActive) return StartPlayerWeaponAction(PlayerWeaponAction::UnarmedPush);
        return false;
    }
    const ItemDef& melee = Item(g_game.playerEquipment.melee);
    const WeaponSkillId skill = WeaponSkillForMelee(melee, true);
    if (skill == WeaponSkillId::Cutlass)
    {
        if (g_game.playerMeleeActive && g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex == 1 && PlayerHasWeaponSkillLevel(skill, 4))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::CutlassTurningGuard);
            return true;
        }
        RequestPlayerGuard();
        return true;
    }
    if (skill == WeaponSkillId::Axe)
    {
        if (g_game.playerMeleeActive && g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex + 1 >= MeleeActionProfile(melee, true).comboCount &&
            PlayerHasWeaponSkillLevel(skill, 4))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::AxeExecutionChop);
            return true;
        }
        if (!g_game.playerMeleeActive) return StartPlayerWeaponAction(PlayerWeaponAction::AxeHeavyChop);
        return false;
    }
    if (skill == WeaponSkillId::Long)
    {
        if (g_game.playerMeleeActive && g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex + 1 >= MeleeActionProfile(melee, true).comboCount &&
            PlayerHasWeaponSkillLevel(skill, 7))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LongRetreatThrust);
            return true;
        }
        RequestPlayerGuard();
        return true;
    }
    if (skill == WeaponSkillId::LightBlade)
    {
        // RMB owns the old third combo beat outright. It can be buffered from
        // either slash, so a deliberate LMB -> RMB or LMB -> LMB -> RMB string
        // always ends in the same readable downward thrust.
        if (g_game.playerMeleeActive &&
            g_game.playerWeaponAction == PlayerWeaponAction::Normal)
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LightSpecialThrust);
            return true;
        }
        // Preserve the learned side-cut follow-up without allowing it to
        // replace the new base RMB action at the end of the normal combo.
        if (g_game.playerMeleeActive &&
            g_game.playerWeaponAction == PlayerWeaponAction::LightSpecialThrust &&
            g_game.playerMeleeHitApplied &&
            PlayerHasWeaponSkillLevel(skill, 4))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LightSideCut);
            return true;
        }
        if (!g_game.playerMeleeActive) return StartPlayerWeaponAction(PlayerWeaponAction::LightSpecialThrust);
        return false;
    }
    RequestPlayerGuard();
    return true;
}

bool StartPlayerParryCounter()
{
    if (g_game.playerParryCounterWindowTimer <= 0.0f || !HasPlayerMelee())
    {
        return false;
    }

    const int targetIndex = g_game.playerParryCounterTarget;
    if (targetIndex >= 0 && targetIndex < static_cast<int>(g_game.footUnits.size()))
    {
        const FootUnit& target = g_game.footUnits[static_cast<size_t>(targetIndex)];
        if (target.alive && target.team == UnitTeam::Enemy)
        {
            const XMFLOAT3 direction = Direction2D(g_game.captainPosition, target.position);
            g_game.captainYaw = std::atan2(direction.x, direction.z);
        }
    }

    EndPlayerGuard();
    if (!StartPlayerMeleeStep(0))
    {
        return false;
    }
    if (targetIndex >= 0 && targetIndex < static_cast<int>(g_game.footUnits.size()))
    {
        const FootUnit& target = g_game.footUnits[static_cast<size_t>(targetIndex)];
        if (target.alive && target.team == UnitTeam::Enemy)
        {
            const XMFLOAT3 direction = Direction2D(g_game.captainPosition, target.position);
            g_game.captainYaw = std::atan2(direction.x, direction.z);
            g_game.playerMeleeAssistTarget = targetIndex;
            g_game.playerMeleeAssistOriginYaw = g_game.captainYaw;
        }
    }
    g_game.playerParryCounterActive = true;
    g_game.playerParryCounterHit = false;
    g_game.playerParryCounterWindowTimer = 0.0f;
    g_game.meleeCrit = true;
    LogMessage(L"Parry counter committed.");
    return true;
}

float Cross2D(const XMFLOAT2& a, const XMFLOAT2& b, const XMFLOAT2& point)
{
    return (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x);
}

bool PointInTriangle2D(const XMFLOAT2& point, const XMFLOAT2& a, const XMFLOAT2& b, const XMFLOAT2& c)
{
    if (std::abs(Cross2D(a, b, c)) <= 0.000001f)
    {
        return false;
    }
    const float ab = Cross2D(a, b, point);
    const float bc = Cross2D(b, c, point);
    const float ca = Cross2D(c, a, point);
    const bool hasNegative = ab < 0.0f || bc < 0.0f || ca < 0.0f;
    const bool hasPositive = ab > 0.0f || bc > 0.0f || ca > 0.0f;
    return !(hasNegative && hasPositive);
}

float DistanceToSweptBlade2D(
    const XMFLOAT2& point,
    const XMFLOAT2& previousRoot,
    const XMFLOAT2& previousTip,
    const XMFLOAT2& currentRoot,
    const XMFLOAT2& currentTip)
{
    // Two triangles cover the blade's continuous volume between simulation
    // samples. This preserves contact during a slow frame without granting
    // the entire authored attack fan as a hit.
    if (PointInTriangle2D(point, previousRoot, previousTip, currentTip) ||
        PointInTriangle2D(point, previousRoot, currentTip, currentRoot))
    {
        return 0.0f;
}
    return std::min({
        DistancePointToSegment2D(point, previousRoot, previousTip),
        DistancePointToSegment2D(point, previousTip, currentTip),
        DistancePointToSegment2D(point, currentTip, currentRoot),
        DistancePointToSegment2D(point, currentRoot, previousRoot)});
}

float FootUnitMeleeCollisionRadius(const FootUnit& unit)
{
    if (unit.kind == FootUnitKind::Troll)
    {
        return 0.72f;
    }
    if (IsMonsterKind(unit.kind))
    {
        return MonsterProfile(unit.kind).collisionRadius;
    }
    if (unit.kind == FootUnitKind::PirateBrute)
    {
        return 0.46f;
    }
    return 0.38f;
}

float PlayerMeleeBladeThickness(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::LightBlade: return 0.055f;
    case WeaponFamily::Cutlass: return 0.070f;
    case WeaponFamily::Heavy: return 0.110f;
    case WeaponFamily::Long: return 0.080f;
    case WeaponFamily::Unarmed:
    default: return 0.160f;
    }
}

float FootUnitMeleeCollisionHeight(const FootUnit& unit)
{
    if (unit.kind == FootUnitKind::Troll)
    {
        return 2.70f;
    }
    if (IsMonsterKind(unit.kind))
    {
        const MonsterCombatProfile& monster = MonsterProfile(unit.kind);
        return monster.large
            ? 3.20f
            : std::clamp(1.65f * (monster.renderScale / 0.48f), 0.85f, 2.35f);
    }
    return unit.kind == FootUnitKind::PirateBrute ? 1.90f : kCollisionActorHeight;
}

struct PlayerMeleeReachCue
{
    int targetIndex = -1;
    float targetDistance = 0.0f;
    float strikeReach = 0.0f;
    bool inReach = false;
};

PlayerMeleeReachCue QueryFirstPersonMeleeReachCue()
{
    PlayerMeleeReachCue cue;
    if (!g_game.firstPerson || !IsWalkMode() || g_game.playerHealth <= 0)
    {
        return cue;
    }

    const bool armed = g_game.playerMeleeActive
        ? g_game.playerMeleeArmed && IsValidItemIndex(g_game.playerMeleeItemIndex) &&
            Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee
        : HasPlayerMelee();
    const ItemDef& melee = g_game.playerMeleeActive && armed
        ? Item(g_game.playerMeleeItemIndex)
        : (armed ? Item(g_game.playerEquipment.melee) : kItems[0]);
    const int comboIndex = g_game.playerMeleeActive ? g_game.playerMeleeComboIndex : 0;
    const PlayerWeaponAction action = g_game.playerMeleeActive
        ? g_game.playerWeaponAction
        : PlayerWeaponAction::Normal;
    const WeaponActionStep& step = PlayerWeaponActionStep(action, melee, armed, comboIndex);
    const WeaponFamily family = MeleeWeaponFamily(melee, armed);
    const XMFLOAT3 planarForward = ShipForward(g_game.camera.yaw);
    const XMFLOAT3 viewForward = CameraForward(g_game.camera.yaw, g_game.camera.pitch);
    const float viewPlanarLength = std::max(
        0.05f,
        std::sqrt(viewForward.x * viewForward.x + viewForward.z * viewForward.z));
    const float viewHeightPerMetre = viewForward.y / viewPlanarLength;
    float bestScore = std::numeric_limits<float>::max();

    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        const FootUnit& unit = g_game.footUnits[i];
        if (!IsHostileToCrew(unit))
        {
            continue;
        }

        const float dx = unit.position.x - g_game.captainPosition.x;
        const float dz = unit.position.z - g_game.captainPosition.z;
        const float targetDistance = std::sqrt(dx * dx + dz * dz);
        const float forwardDistance = dx * planarForward.x + dz * planarForward.z;
        if (forwardDistance <= 0.05f)
        {
            continue;
        }

        const float lateralDistance = std::abs(dx * planarForward.z - dz * planarForward.x);
        const float collisionRadius = FootUnitMeleeCollisionRadius(unit);
        const float strikeReach = step.range + std::max(0.0f, step.lungeDistance) +
            collisionRadius + PlayerMeleeBladeThickness(family);
        const float awarenessReach = strikeReach + (family == WeaponFamily::Unarmed ? 0.78f : 0.92f);
        if (targetDistance > awarenessReach)
        {
            continue;
        }

        // Test the actual reticle ray against the target's upright body volume.
        // This prevents a nearby enemy at the edge of the screen from lighting
        // the reach cue just because the horizontal melee assist can see it.
        const float reticleHeight = g_game.camera.position.y + viewHeightPerMetre * forwardDistance;
        const float bodyBottom = unit.position.y - 0.10f;
        const float bodyTop = unit.position.y + FootUnitMeleeCollisionHeight(unit) + 0.12f;
        if (reticleHeight < bodyBottom || reticleHeight > bodyTop)
        {
            continue;
        }
        const float reticleWidth = collisionRadius + 0.12f + forwardDistance * 0.045f;
        if (lateralDistance > reticleWidth)
        {
            continue;
        }

        const float score =
            lateralDistance / std::max(reticleWidth, 0.001f) * 0.72f +
            targetDistance / std::max(awarenessReach, 0.001f) * 0.28f;
        if (score < bestScore)
        {
            bestScore = score;
            cue.targetIndex = static_cast<int>(i);
            cue.targetDistance = targetDistance;
            cue.strikeReach = strikeReach;
            cue.inReach = targetDistance <= strikeReach;
        }
    }
    return cue;
}

float DistanceToSweptBladeCapsule(
    const FootUnit& unit,
    const XMFLOAT3& previousRoot,
    const XMFLOAT3& previousTip,
    const XMFLOAT3& currentRoot,
    const XMFLOAT3& currentTip)
{
    const float radius = FootUnitMeleeCollisionRadius(unit);
    const float height = FootUnitMeleeCollisionHeight(unit);
    const float axisBottom = unit.position.y + std::min(radius, height * 0.5f);
    const float axisTop = unit.position.y + std::max(height - radius, height * 0.5f);
    float minimumDistanceSq = std::numeric_limits<float>::max();

    // Bilinear samples cover the complete blade section across the simulation
    // step. Nine time slices keep a full active-window jump below a normal
    // target diameter even at the capped low-frame dt.
    constexpr int timeSamples = 9;
    constexpr int bladeSamples = 9;
    for (int timeIndex = 0; timeIndex < timeSamples; ++timeIndex)
    {
        const float timeT = static_cast<float>(timeIndex) / static_cast<float>(timeSamples - 1);
        const XMFLOAT3 root{
            previousRoot.x + (currentRoot.x - previousRoot.x) * timeT,
            previousRoot.y + (currentRoot.y - previousRoot.y) * timeT,
            previousRoot.z + (currentRoot.z - previousRoot.z) * timeT};
        const XMFLOAT3 tip{
            previousTip.x + (currentTip.x - previousTip.x) * timeT,
            previousTip.y + (currentTip.y - previousTip.y) * timeT,
            previousTip.z + (currentTip.z - previousTip.z) * timeT};
        for (int bladeIndex = 0; bladeIndex < bladeSamples; ++bladeIndex)
        {
            const float bladeT = static_cast<float>(bladeIndex) / static_cast<float>(bladeSamples - 1);
            const XMFLOAT3 point{
                root.x + (tip.x - root.x) * bladeT,
                root.y + (tip.y - root.y) * bladeT,
                root.z + (tip.z - root.z) * bladeT};
            const float closestY = std::clamp(point.y, axisBottom, axisTop);
            const float dx = point.x - unit.position.x;
            const float dy = point.y - closestY;
            const float dz = point.z - unit.position.z;
            minimumDistanceSq = std::min(minimumDistanceSq, dx * dx + dy * dy + dz * dz);
        }
    }
    return std::sqrt(minimumDistanceSq);
}

void SpawnBreakableBarrelDrop(const SceneBreakableBarrel& barrel)
{
    const float salt =
        17.0f +
        static_cast<float>(barrel.sourceIslandIndex) * 31.0f +
        static_cast<float>(barrel.sourceBarrelIndex) * 13.0f;
    const float dropRoll = RandomFromPosition(barrel.position, salt);
    if (dropRoll < 0.42f)
    {
        return;
    }

    ScenePickup pickup;
    pickup.position = barrel.position;
    pickup.position.y += 0.05f;
    pickup.pickupLockTimer = 0.16f;
    if (dropRoll < 0.78f)
    {
        pickup.kind = PickupKind::Coin;
        pickup.coinSize = CoinSize::Small;
        pickup.gold = 1 + static_cast<int>(RandomFromPosition(barrel.position, salt + 1.71f) * 4.0f);
    }
    else
    {
        constexpr std::array<int, 4> supplies{{
            7,
            9,
            kCoconutItemIndex,
            kSmallWaterskinItemIndex}};
        const int supplyIndex = std::min(
            static_cast<int>(supplies.size()) - 1,
            static_cast<int>(RandomFromPosition(barrel.position, salt + 3.29f) * static_cast<float>(supplies.size())));
        pickup.kind = PickupKind::Item;
        pickup.itemIndex = supplies[static_cast<size_t>(supplyIndex)];
        pickup.charges = DefaultItemCharges(pickup.itemIndex);
    }
    g_game.scenePickups.push_back(pickup);
}

bool DestroySceneBreakableBarrel(size_t barrelIndex)
{
    if (barrelIndex >= g_game.sceneBreakableBarrels.size())
    {
        return false;
    }

    SceneBreakableBarrel& barrel = g_game.sceneBreakableBarrels[barrelIndex];
    if (barrel.destroyed)
    {
        return false;
    }

    barrel.destroyed = true;
    if (barrel.sourceIslandIndex >= 0 &&
        barrel.sourceIslandIndex < static_cast<int>(g_game.islands.size()) &&
        barrel.sourceBarrelIndex >= 0 &&
        barrel.sourceBarrelIndex < 32)
    {
        g_game.islands[static_cast<size_t>(barrel.sourceIslandIndex)].destroyedBarrelMask |=
            1u << static_cast<uint32_t>(barrel.sourceBarrelIndex);
    }
    SpawnBreakableBarrelDrop(barrel);

    HitEffect breakEffect{
        {barrel.position.x, barrel.position.y + 0.24f, barrel.position.z},
        Color(0.52f, 0.25f, 0.07f),
        0.0f,
        0.42f,
        0.78f};
    breakEffect.style = HitEffectStyle::HeavyHit;
    g_game.effects.push_back(breakEffect);
    g_game.effects.push_back({
        {barrel.position.x, barrel.position.y + 0.18f, barrel.position.z},
        Color(0.24f, 0.10f, 0.025f),
        0.0f,
        0.34f,
        0.58f});
    return true;
}

bool BreakSceneBarrelsInMeleeSweep(
    const XMFLOAT3& previousRoot,
    const XMFLOAT3& previousTip,
    const XMFLOAT3& currentRoot,
    const XMFLOAT3& currentTip,
    WeaponFamily family)
{
    if (family == WeaponFamily::Unarmed)
    {
        return false;
    }
    bool destroyedAny = false;
    for (size_t i = 0; i < g_game.sceneBreakableBarrels.size(); ++i)
    {
        const SceneBreakableBarrel& barrel = g_game.sceneBreakableBarrels[i];
        if (barrel.destroyed)
        {
            continue;
        }
        const float distance = DistanceToSweptBlade2D(
            {barrel.position.x, barrel.position.z},
            {previousRoot.x, previousRoot.z},
            {previousTip.x, previousTip.z},
            {currentRoot.x, currentRoot.z},
            {currentTip.x, currentTip.z});
        const float contactRadius = 0.50f * barrel.scale + PlayerMeleeBladeThickness(family);
        if (distance <= contactRadius)
        {
            destroyedAny = DestroySceneBreakableBarrel(i) || destroyedAny;
        }
    }
    if (destroyedAny && g_loadedWorldIslandInteractions >= 0)
    {
        RebuildWorldIslandInteractionColliders(g_loadedWorldIslandInteractions);
    }
    return destroyedAny;
}

bool TryBreakSceneBarrelWithShot(const XMFLOAT3& from, const XMFLOAT3& to)
{
    const float segmentLengthSq =
        (to.x - from.x) * (to.x - from.x) +
        (to.z - from.z) * (to.z - from.z);
    for (size_t i = 0; i < g_game.sceneBreakableBarrels.size(); ++i)
    {
        const SceneBreakableBarrel& barrel = g_game.sceneBreakableBarrels[i];
        if (barrel.destroyed)
        {
            continue;
        }
        const float segmentDistance = DistancePointToSegment2D(
            {barrel.position.x, barrel.position.z},
            {from.x, from.z},
            {to.x, to.z});
        if (segmentDistance > 0.50f * barrel.scale + 0.07f)
        {
            continue;
        }
        const float segmentT = segmentLengthSq > 0.00001f
            ? std::clamp(
                ((barrel.position.x - from.x) * (to.x - from.x) +
                 (barrel.position.z - from.z) * (to.z - from.z)) / segmentLengthSq,
                0.0f,
                1.0f)
            : 1.0f;
        const float segmentY = from.y + (to.y - from.y) * segmentT;
        const float barrelHeight = 0.90f * barrel.scale;
        if (segmentY < barrel.position.y - 0.08f ||
            segmentY > barrel.position.y + barrelHeight + 0.08f)
        {
            continue;
        }
        if (DestroySceneBreakableBarrel(i) && g_loadedWorldIslandInteractions >= 0)
        {
            RebuildWorldIslandInteractionColliders(g_loadedWorldIslandInteractions);
        }
        return true;
    }
    return false;
}

void ApplyPlayerMeleeSweep(float previousActiveProgress, float activeProgress)
{
    if (!g_game.playerMeleeActive)
    {
        return;
    }

    const bool armed = g_game.playerMeleeArmed &&
        g_game.playerMeleeItemIndex >= 0 &&
        g_game.playerMeleeItemIndex < static_cast<int>(kItems.size()) &&
        Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
    const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
    const WeaponActionProfile& profile = MeleeActionProfile(melee, armed);
    const WeaponActionStep& step = PlayerWeaponActionStep(g_game.playerWeaponAction, melee, armed, g_game.playerMeleeComboIndex);
    const bool lanternBrand = !armed && PlayerHasLantern();

    const float comboSide = MeleeComboSide(g_game.playerMeleeComboIndex);
    const bool thrust = step.shape == WeaponHitShape::Thrust;
    const float startAngle = comboSide * step.arcRadians * 0.52f;
    const float endAngle = -comboSide * step.arcRadians * 0.52f;
    const float previousAngle = startAngle + (endAngle - startAngle) * SmoothMeleeProgress(previousActiveProgress);
    const float currentAngle = startAngle + (endAngle - startAngle) * SmoothMeleeProgress(activeProgress);
    const float attackYaw = CurrentPlayerMeleeSweepYaw(profile.family);
    const bool hasPreviousWorldPose =
        g_game.playerMeleePreviousSweepPoseValid &&
        g_game.playerMeleePreviousSweepAttackSerial == g_game.playerMeleeAttackSerial;
    const XMFLOAT3 previousOrigin = hasPreviousWorldPose
        ? g_game.playerMeleePreviousSweepOrigin
        : g_game.captainPosition;
    const float previousAttackYaw = hasPreviousWorldPose
        ? g_game.playerMeleePreviousSweepYaw
        : attackYaw;
    const auto bladePoint = [](const XMFLOAT3& origin, float baseYaw, float angle, float radius, float height)
    {
        const float yaw = baseYaw + angle;
        return XMFLOAT3{
            origin.x + std::sin(yaw) * radius,
            origin.y + height,
            origin.z + std::cos(yaw) * radius};
    };
    // TODO(combat-hit-detection): players report anomalous melee hits/misses.
    // Phase 1 now tests the continuous swept blade volume instead of a large
    // tip circle plus a broad fan. The remaining follow-up is to validate this
    // authored proxy against captured WeaponGrip/WeaponTip socket trajectories.
    const float previousTipRadius = thrust
        ? step.range * (0.45f + previousActiveProgress * 0.55f)
        : step.range;
    const float currentTipRadius = thrust
        ? step.range * (0.45f + activeProgress * 0.55f)
        : step.range;
    // Keep the swept volume solid from the hand/haft to the damaging tip.
    // The old roots started 0.50-0.80 m in front of the captain and thrust
    // roots followed just 0.12 m behind the extending tip. That turned every
    // melee proxy into a hollow shell: an enemy pressed against the player
    // could sit behind the root and be missed by an otherwise centred swing.
    // These roots stay forward of the body (so targets behind cannot be hit)
    // but fill the close-range gap without extending the authored max reach.
    const float bladeRootRadius = profile.family == WeaponFamily::Long
        ? 0.28f
        : (profile.family == WeaponFamily::Heavy
            ? 0.22f
            : (profile.family == WeaponFamily::Unarmed ? 0.16f : 0.20f));
    const auto bladeHeights = [&](float progress, float& rootHeight, float& tipHeight)
    {
        const float eased = SmoothMeleeProgress(progress);
        rootHeight = profile.family == WeaponFamily::Long ? 0.72f : 0.76f;
        tipHeight = profile.family == WeaponFamily::Unarmed ? 0.88f : 0.84f;
        if (profile.family == WeaponFamily::Heavy)
        {
            rootHeight = 0.88f;
            tipHeight = 1.52f - eased * 1.02f;
        }
        else if (profile.family == WeaponFamily::Long)
        {
            tipHeight = 0.80f + std::sin(progress * kPi) * 0.06f;
        }
        else if (profile.family == WeaponFamily::Cutlass && g_game.playerMeleeComboIndex >= 2)
        {
            tipHeight = 1.10f - eased * 0.42f;
        }
    };
    float previousRootHeight = 0.0f;
    float previousTipHeight = 0.0f;
    float currentRootHeight = 0.0f;
    float currentTipHeight = 0.0f;
    bladeHeights(previousActiveProgress, previousRootHeight, previousTipHeight);
    bladeHeights(activeProgress, currentRootHeight, currentTipHeight);
    const XMFLOAT3 previousRoot = bladePoint(
        previousOrigin,
        previousAttackYaw,
        thrust ? 0.0f : previousAngle,
        std::min(bladeRootRadius, previousTipRadius),
        previousRootHeight);
    const XMFLOAT3 previousTip = bladePoint(
        previousOrigin,
        previousAttackYaw,
        thrust ? 0.0f : previousAngle,
        previousTipRadius,
        previousTipHeight);
    const XMFLOAT3 currentRoot = bladePoint(
        g_game.captainPosition,
        attackYaw,
        thrust ? 0.0f : currentAngle,
        std::min(bladeRootRadius, currentTipRadius),
        currentRootHeight);
    const XMFLOAT3 currentTip = bladePoint(
        g_game.captainPosition,
        attackYaw,
        thrust ? 0.0f : currentAngle,
        currentTipRadius,
        currentTipHeight);

    if (g_game.playerRenderedBladeValid &&
        !g_game.playerRenderedBladeFirstPerson &&
        g_game.playerRenderedBladeAttackSerial == g_game.playerMeleeAttackSerial)
    {
        const auto pointDistance = [](const XMFLOAT3& a, const XMFLOAT3& b)
        {
            const float dx = a.x - b.x;
            const float dy = a.y - b.y;
            const float dz = a.z - b.z;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        };
        g_game.playerBladeProxyError = std::max(
            pointDistance(previousRoot, g_game.playerRenderedBladeRoot),
            pointDistance(previousTip, g_game.playerRenderedBladeTip));
    }

    const bool barrelHit = BreakSceneBarrelsInMeleeSweep(
        previousRoot,
        previousTip,
        currentRoot,
        currentTip,
        profile.family);
    bool hit = barrelHit;
    bool unitHit = false;
    bool critSwing = false;
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        FootUnit& unit = g_game.footUnits[i];
        if (g_game.playerExecutionActive && g_game.playerExecutionTarget != static_cast<int>(i))
        {
            continue;
        }
        if (!unit.alive || unit.team != UnitTeam::Enemy || unit.lastPlayerMeleeAttackSerial == g_game.playerMeleeAttackSerial)
        {
            continue;
        }
        const float sweepDistance = DistanceToSweptBlade2D(
            {unit.position.x, unit.position.z},
            {previousRoot.x, previousRoot.z},
            {previousTip.x, previousTip.z},
            {currentRoot.x, currentRoot.z},
            {currentTip.x, currentTip.z});
        const float contactRadius = FootUnitMeleeCollisionRadius(unit) +
            PlayerMeleeBladeThickness(profile.family);
        const bool sweptBladeContact = sweepDistance <= contactRadius &&
            DistanceToSweptBladeCapsule(unit, previousRoot, previousTip, currentRoot, currentTip) <= contactRadius;

        // The third-person swept volume is the shared rule. Camera reticle,
        // display model size and viewmodel trajectories never add contacts.
        if (sweptBladeContact)
        {
            unit.lastPlayerMeleeAttackSerial = g_game.playerMeleeAttackSerial;
            const bool crit = RandomFromPosition(unit.position, g_game.playerMeleeCooldown + 3.0f) < PlayerCritChance();
            const int baseDamage = armed ? melee.power : 6;
            const bool counterHit = g_game.playerParryCounterActive &&
                (g_game.playerParryCounterTarget < 0 || g_game.playerParryCounterTarget == static_cast<int>(i));
            const bool executionHit = g_game.playerExecutionActive &&
                g_game.playerExecutionTarget == static_cast<int>(i) && unit.staggerTimer > 0.0f && unit.executionAvailable;
            const bool techniqueHit = g_game.playerWeaponAction != PlayerWeaponAction::Normal;
            const float counterDamageMultiplier = counterHit ? 1.32f : 1.0f;
            const float sprintDamageMultiplier = g_game.playerSprintAttack ? 1.16f : 1.0f;
            const float executionMultiplier = executionHit ? (IsLargeMonsterKind(unit.kind) ? 2.25f : 4.5f) * PlayerExecutionDamageMultiplier() : 1.0f;
            int damage = EnchantedPlayerWeaponDamage(
                std::max(1, static_cast<int>(static_cast<float>(baseDamage + g_game.playerStats.strength * 3) * step.damageMultiplier * counterDamageMultiplier * sprintDamageMultiplier * executionMultiplier)) +
                (crit ? g_game.playerStats.luck + 6 : 0));
            if (executionHit && !IsLargeMonsterKind(unit.kind))
            {
                damage = std::max(damage, unit.health);
            }
            if (lanternBrand && unit.kind == FootUnitKind::Troll)
            {
                unit.fireSuppressionTimer = std::max(unit.fireSuppressionTimer, 5.0f);
                g_game.effects.push_back({unit.position, Color(1.0f, 0.28f, 0.05f), 0.0f, 0.55f, 1.85f});
            }
            DamageFootUnit(i, damage, g_game.captainPosition, MeleeKnockbackForceForStep(melee, armed, step) * (counterHit ? 1.38f : 1.0f) * (g_game.playerSprintAttack ? 1.24f : 1.0f), crit || counterHit);
            const bool fireEnchant = PlayerFireEnchantActive();
            const bool lightningEnchant = g_game.playerLightningEnchantTimer > 0.0f;
            if (fireEnchant || lightningEnchant)
            {
                const XMFLOAT3 hitDirection = Direction2D(g_game.captainPosition, unit.position);
                HitEffect elementalHit{
                    {unit.position.x, unit.position.y + (IsLargeMonsterKind(unit.kind) ? 1.02f : 0.74f), unit.position.z},
                    fireEnchant ? Color(1.0f, 0.24f, 0.02f) : Color(0.34f, 0.76f, 1.0f),
                    0.0f,
                    fireEnchant ? 0.34f : 0.23f,
                    (crit || counterHit ? 1.48f : 1.16f) * (IsLargeMonsterKind(unit.kind) ? 1.18f : 1.0f)};
                elementalHit.style = fireEnchant ? HitEffectStyle::FireHit : HitEffectStyle::LightningHit;
                elementalHit.yaw = std::atan2(hitDirection.x, hitDirection.z);
                if (!fireEnchant)
                {
                    // Put the fine discharge on the struck surface rather than
                    // burying it at the victim's center. Damage is unchanged.
                    const float surfaceOffset = FootUnitMeleeCollisionRadius(unit) + 0.025f;
                    elementalHit.position.x -= hitDirection.x * surfaceOffset;
                    elementalHit.position.z -= hitDirection.z * surfaceOffset;
                }
                g_game.effects.push_back(elementalHit);

                // Keep the damage model unchanged, but make each element read
                // differently in the victim pose: fire drives a heavier recoil,
                // lightning produces a short, sharp interruption.
                unit.hitReactionDuration = std::max(
                    unit.hitReactionDuration,
                    fireEnchant ? (crit ? 0.40f : 0.31f) : (crit ? 0.46f : 0.36f));
                unit.hitReactionTimer = unit.hitReactionDuration;
                unit.hitReactionLean = std::max(unit.hitReactionLean, fireEnchant ? 0.28f : 0.34f);
            }
            if (unit.kind == FootUnitKind::TrainingDummy)
            {

            }
            const float familyPosture = profile.family == WeaponFamily::Heavy
                ? 22.0f
                : (profile.family == WeaponFamily::Long ? 16.0f : (profile.family == WeaponFamily::Cutlass ? 12.0f : 9.0f));
            DamageFootUnitPosture(unit, familyPosture * step.damageMultiplier * PlayerPostureDamageMultiplier() * (counterHit ? 2.2f : 1.0f) * (g_game.playerSprintAttack ? 1.35f : 1.0f));
            if (executionHit)
            {
                unit.executionAvailable = false;
                unit.postureBreakPose = 0;
                unit.staggerTimer = 0.0f;
                unit.posture = unit.maxPosture;
                unit.postureRecoveryDelay = 1.0f;
                unit.specialState = 12;
                unit.specialApplied = true;
                unit.actionStateTimer = std::max(unit.actionStateTimer, 0.72f);
                unit.meleeCooldown = std::max(unit.meleeCooldown, 1.05f);
                unit.hitReactionTimer = 0.0f;
                unit.hitReactionLean = 0.0f;
                const float executionHitStop = IsLargeMonsterKind(unit.kind) ? 0.145f : 0.175f;
                ApplyPlayerCombatHitStop(executionHitStop);
                ApplyFootUnitCombatHitStop(unit, executionHitStop);
                TriggerCameraImpulse(
                    CameraImpulseKind::MeleeHit,
                    IsLargeMonsterKind(unit.kind) ? 0.21f : 0.24f,
                    62.0f,
                    0.30f,
                    -MeleeComboSide(g_game.playerMeleeComboIndex) * 0.45f);
                HitEffect executeEffect{{unit.position.x, unit.position.y + (IsLargeMonsterKind(unit.kind) ? 1.05f : 0.62f), unit.position.z}, Color(1.0f, 0.58f, 0.12f), 0.0f, 0.36f, IsLargeMonsterKind(unit.kind) ? 2.25f : 1.85f};
                executeEffect.style = HitEffectStyle::HeavyHit;
                executeEffect.yaw = g_game.captainYaw;
                g_game.effects.push_back(executeEffect);
                LogMessage(IsLargeMonsterKind(unit.kind) ? L"Weak point punished." : L"Execution strike.");
            }
            if (g_game.playerSprintAttack)
            {
                const XMFLOAT3 direction = Direction2D(g_game.captainPosition, unit.position);
                HitEffect driveImpact{
                    {unit.position.x - direction.x * 0.20f, unit.position.y + 0.76f, unit.position.z - direction.z * 0.20f},
                    Color(1.0f, 0.66f, 0.16f),
                    0.0f,
                    0.16f,
                    1.08f};
                g_game.effects.push_back(driveImpact);
            }
            if (counterHit)
            {
                unit.specialState = 12;
                unit.specialApplied = true;
                unit.actionStateTimer = std::max(unit.actionStateTimer, 0.92f);
                unit.meleeCooldown = std::max(unit.meleeCooldown, 1.45f);
                unit.hitReactionDuration = std::max(unit.hitReactionDuration, 0.58f);
                unit.hitReactionTimer = unit.hitReactionDuration;
                unit.hitReactionYawOffset = -comboSide * 0.68f;
                unit.hitReactionLean = 0.38f;
                g_game.playerParryCounterHit = true;
                HitEffect counterEffect{unit.position, Color(1.0f, 0.76f, 0.18f), 0.0f, 0.18f, 1.15f};
                counterEffect.position.y += 0.72f;
                counterEffect.style = HitEffectStyle::Parry;
                g_game.effects.push_back(counterEffect);
            }
            const bool finisher = g_game.playerMeleeComboIndex >= 2;
            const bool unarmedHit = !armed;
            const float hitStop = counterHit
                ? 0.085f
                : (crit ? 0.080f : (finisher ? (unarmedHit ? 0.078f : 0.065f) : (unarmedHit ? 0.058f : 0.042f)));
            ApplyPlayerCombatHitStop(hitStop);
            ApplyFootUnitCombatHitStop(unit, hitStop);
            TriggerCameraImpulse(
                CameraImpulseKind::MeleeHit,
                counterHit ? 0.145f : (crit ? 0.14f : (finisher ? (unarmedHit ? 0.132f : 0.105f) : (unarmedHit ? 0.092f : 0.065f))),
                counterHit ? 82.0f : (crit ? 88.0f : (unarmedHit ? 86.0f : 96.0f)),
                counterHit ? 0.18f : (crit ? 0.17f : (finisher ? (unarmedHit ? 0.18f : 0.15f) : (unarmedHit ? 0.145f : 0.11f))),
                comboSide);
            hit = true;
            unitHit = true;
            critSwing = critSwing || crit;
            if (techniqueHit)
            {
                const WeaponSkillId skill = WeaponSkillForMelee(melee, armed);
                WeaponSkillProgress& progress = PlayerWeaponSkill(skill);
                ++progress.successfulActions;
                GainWeaponSkillExperience(skill, 3.0f);
            }
        }
    }

    g_game.playerMeleeHitApplied = hit || g_game.playerMeleeHitApplied;
    g_game.meleeCrit = g_game.meleeCrit || critSwing;
    if (unitHit)
    {
        GainExperience(2.4f);
        GainWeaponSkillExperience(WeaponSkillForMelee(melee, armed), g_game.playerWeaponAction == PlayerWeaponAction::Normal ? 0.65f : 0.0f);
    }
    if (unitHit)
    {
        wchar_t message[128]{};
        std::swprintf(
            message,
            std::size(message),
            lanternBrand ? L"Lantern flame seared the wound." : (g_game.playerWeaponAction != PlayerWeaponAction::Normal ? L"%hs landed." : (armed ? L"%hs combo %d landed." : L"%hs hit landed.")),
            g_game.playerWeaponAction != PlayerWeaponAction::Normal ? PlayerWeaponActionName(g_game.playerWeaponAction) : profile.familyName,
            g_game.playerMeleeComboIndex + 1);
        LogMessage(message);
    }
}

void TryPlayerMelee()
{
    if (g_game.playerThrowActive) return;
    if (PlayerWaterBlocksWeapons()) return;
    SyncPlayerEquipmentFromHeldItem();
    if (!HasPlayerMelee() && !g_game.playerMeleeActive && PlayerHasWeaponSkillLevel(WeaponSkillId::Unarmed, 10))
    {
        const int target = FindExecutableEnemy(1.75f);
        if (target >= 0)
        {
            const XMFLOAT3 direction = Direction2D(g_game.captainPosition, g_game.footUnits[static_cast<size_t>(target)].position);
            g_game.captainYaw = std::atan2(direction.x, direction.z);
            if (StartPlayerWeaponAction(PlayerWeaponAction::UnarmedFinisher))
            {
                g_game.playerExecutionActive = true;
                g_game.playerExecutionTarget = target;
                return;
            }
        }
    }
    if (!g_game.playerMeleeActive && HasPlayerMelee() &&
        WeaponSkillForMelee(Item(g_game.playerEquipment.melee), true) == WeaponSkillId::LightBlade &&
        PlayerHasWeaponSkillLevel(WeaponSkillId::LightBlade, 10) && g_game.playerDodgeCounterWindowTimer > 0.0f)
    {
        g_game.playerDodgeCounterWindowTimer = 0.0f;
        StartPlayerWeaponAction(PlayerWeaponAction::LightDodgeFlurry);
        return;
    }
    if (g_game.playerGuardActive && HasPlayerMelee())
    {
        const ItemDef& held = Item(g_game.playerEquipment.melee);
        const WeaponSkillId heldSkill = WeaponSkillForMelee(held, true);
        if (heldSkill == WeaponSkillId::Cutlass && PlayerHasWeaponSkillLevel(WeaponSkillId::Cutlass, 1))
        {
            StartPlayerWeaponAction(PlayerWeaponAction::CutlassCounterSlash);
            return;
        }
        if (heldSkill == WeaponSkillId::Long && PlayerHasWeaponSkillLevel(WeaponSkillId::Long, 1))
        {
            StartPlayerWeaponAction(PlayerWeaponAction::LongBraceThrust);
            return;
        }
        // Guard owns the attack input. If this weapon has no unlocked guard
        // derivative, consume the press silently instead of falling through to
        // a normal swing while the defensive pose is still active.
        return;
    }
    if (!g_game.playerMeleeActive && HasPlayerMelee())
    {
        const int executionTarget = FindExecutableEnemy(2.15f);
        if (executionTarget >= 0 && CanStartPlayerMelee())
        {
            const XMFLOAT3 direction = Direction2D(g_game.captainPosition, g_game.footUnits[static_cast<size_t>(executionTarget)].position);
            g_game.captainYaw = std::atan2(direction.x, direction.z);
            if (StartPlayerWeaponAction(PlayerWeaponAction::ExecutionStrike))
            {
                g_game.playerExecutionActive = true;
                g_game.playerExecutionTarget = executionTarget;
                g_game.captainYaw = std::atan2(direction.x, direction.z);
                g_game.playerMeleeAssistTarget = executionTarget;
                g_game.playerMeleeAssistOriginYaw = g_game.captainYaw;
                g_game.playerControlLockTimer = std::max(g_game.playerControlLockTimer, g_game.playerMeleeDuration);
                FootUnit& target = g_game.footUnits[static_cast<size_t>(executionTarget)];
                target.staggerTimer = std::max(target.staggerTimer, g_game.playerMeleeDuration + 0.20f);
                target.actionStateTimer = target.staggerTimer;
                target.moving = false;
                LogMessage(L"Execution committed.");
                return;
            }
        }
    }
    if (!g_game.playerMeleeActive && g_game.playerParryCounterWindowTimer > 0.0f && StartPlayerParryCounter())
    {
        return;
    }
    if (g_game.playerMeleeComboGrace > 0.0f)
    {
        const bool armed = HasPlayerMelee();
        const ItemDef& melee = armed ? Item(g_game.playerEquipment.melee) : kItems[0];
        const WeaponActionProfile& profile = MeleeActionProfile(melee, armed);
        if (g_game.playerMeleeGraceComboIndex + 1 < profile.comboCount)
        {
            StartPlayerMeleeStep(g_game.playerMeleeGraceComboIndex + 1);
            LogMessage(L"Combo recovered.");
            return;
        }
    }

    if (g_game.playerMeleeActive)
    {
        const bool armed = g_game.playerMeleeArmed &&
            g_game.playerMeleeItemIndex >= 0 &&
            g_game.playerMeleeItemIndex < static_cast<int>(kItems.size()) &&
            Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
        const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
        const WeaponActionProfile& profile = MeleeActionProfile(melee, armed);
        const WeaponActionStep& step = PlayerWeaponActionStep(g_game.playerWeaponAction, melee, armed, g_game.playerMeleeComboIndex);
        const WeaponSkillId skill = WeaponSkillForMelee(melee, armed);
        if (g_game.playerWeaponAction == PlayerWeaponAction::AxeHeavyChop && g_game.playerMeleeHitApplied &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::Axe, 1))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::AxeHeavyFollowup);
            return;
        }
        if (g_game.playerWeaponAction == PlayerWeaponAction::AxeHeavyFollowup && g_game.playerMeleeHitApplied &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::Axe, 10))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::AxeWhirlwind);
            return;
        }
        if (g_game.playerWeaponAction == PlayerWeaponAction::LongBraceThrust && g_game.playerMeleeHitApplied &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::Long, 10))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LongPiercingRush);
            return;
        }
        if (g_game.playerWeaponAction == PlayerWeaponAction::LightSpecialThrust && g_game.playerMeleeHitApplied &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::LightBlade, 1))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LightTurningCut);
            return;
        }
        if (g_game.playerWeaponAction == PlayerWeaponAction::UnarmedPush && g_game.playerMeleeHitApplied &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::Unarmed, 1))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::UnarmedKnee);
            return;
        }
        const float queueEnd = MeleeComboQueueEndSeconds(melee, armed, step);
        // A distinct press during any committed portion of the current normal
        // attack is an explicit request for the next combo step. The old lower
        // bound discarded early presses, which made fast three-click strings
        // stop after step one even though the later queue machinery was valid.
        if (g_game.playerMeleeTimer <= queueEnd &&
            g_game.playerMeleeComboIndex + 1 < profile.comboCount)
        {
            if (skill == WeaponSkillId::Axe && g_game.playerMeleeComboIndex == 1 &&
                PlayerHasWeaponSkillLevel(WeaponSkillId::Axe, 7))
            {
                QueuePlayerWeaponAction(PlayerWeaponAction::AxeUppercut);
                return;
            }
            if (skill == WeaponSkillId::Unarmed && g_game.playerMeleeComboIndex == 1 &&
                PlayerHasWeaponSkillLevel(WeaponSkillId::Unarmed, 4))
            {
                QueuePlayerWeaponAction(PlayerWeaponAction::UnarmedElbow);
                return;
            }
            if (!g_game.playerMeleeQueued)
            {
                g_game.playerMeleeQueued = true;
                LogMessage(L"Combo queued.");
            }
        }
        else if (g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex + 1 >= profile.comboCount && skill == WeaponSkillId::Cutlass)
        {
            if (PlayerHasWeaponSkillLevel(WeaponSkillId::Cutlass, 10))
            {
                QueuePlayerWeaponAction(PlayerWeaponAction::CutlassCharge);
            }
            else if (PlayerHasWeaponSkillLevel(WeaponSkillId::Cutlass, 7))
            {
                QueuePlayerWeaponAction(PlayerWeaponAction::CutlassSpinFinisher);
            }
        }
        else if (g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex + 1 >= profile.comboCount && skill == WeaponSkillId::LightBlade &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::LightBlade, 7))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LightPassThrough);
        }
        else if (g_game.playerWeaponAction == PlayerWeaponAction::Normal &&
            g_game.playerMeleeComboIndex + 1 >= profile.comboCount && skill == WeaponSkillId::Long &&
            PlayerHasWeaponSkillLevel(WeaponSkillId::Long, 4))
        {
            QueuePlayerWeaponAction(PlayerWeaponAction::LongSweep);
        }
        return;
    }

    if (!CanStartPlayerMelee())
    {
        return;
    }
    const float planarSpeedSq =
        g_game.playerPlanarVelocity.x * g_game.playerPlanarVelocity.x +
        g_game.playerPlanarVelocity.y * g_game.playerPlanarVelocity.y;
    const bool sprintAttack = g_game.keys[VK_SHIFT] &&
        PlayerRunDirectionAllowedFromInput() &&
        planarSpeedSq >= 4.2f * 4.2f && g_game.mode != PlayerMode::Swimming &&
        PlayerEncumbranceRatio() < 1.5f;
    StartPlayerMeleeStep(0, sprintAttack);
}

void RequestPlayerMeleeAttack()
{
    if (g_game.playerThrowActive) return;
    if (!IsWalkMode() || PlayerWaterBlocksWeapons() || g_game.playerHealth <= 0)
    {
        g_game.playerAttackInputBufferTimer = 0.0f;
        return;
    }

    // Active attacks and guard derivatives already own a deterministic input
    // queue. Consume this press there immediately so retry polling cannot add
    // an accidental second combo input.
    if (g_game.playerMeleeActive || g_game.playerGuardActive || g_game.playerMeleeComboGrace > 0.0f)
    {
        g_game.playerAttackInputBufferTimer = 0.0f;
        TryPlayerMelee();
        return;
    }

    g_game.playerAttackInputBufferTimer = 0.1666667f;
    if (g_game.playerControlLockTimer > 0.0f || g_game.playerMeleeCooldown > 0.0f ||
        g_game.playerDodgeActive || g_game.playerItemUseActive)
    {
        return;
    }

    g_game.playerAttackInputBufferTimer = 0.0f;
    TryPlayerMelee();
}

bool PlayerJumpForgivenessEligible()
{
    const float knockbackSpeedSq =
        g_game.playerKnockbackVelocity.x * g_game.playerKnockbackVelocity.x +
        g_game.playerKnockbackVelocity.z * g_game.playerKnockbackVelocity.z;
    return IsWalkMode() &&
        g_game.mode != PlayerMode::Swimming &&
        !g_game.playerClimbingShipLadder &&
        !g_game.playerDodgeActive &&
        !g_game.playerGrappleActive &&
        !g_game.playerGrappleFiring &&
        !g_game.playerGrappleRetracting &&
        knockbackSpeedSq < 0.0025f;
}

void StartPlayerGroundJump(float jumpScale, int assistKind)
{
    g_game.jumpVelocity = 5.2f * jumpScale;
    PirateLeviathanRider::Detach(true);
    g_game.playerJumpAnimationActive = true;
    g_game.playerJumpAnimationTimer = 0.0f;
    g_game.playerLandAnimationTimer = 0.0f;
    g_game.playerJumpBufferTimer = 0.0f;
    g_game.playerCoyoteTimer = 0.0f;
    g_game.playerJumpAssistKind = assistKind;
    g_game.playerJumpAssistDisplayTimer = assistKind == 0 ? 0.0f : 0.45f;
    g_game.playerWasAirborne = false;
    g_game.playerAirborneTimer = 0.0f;
    g_game.playerPeakFallSpeed = 0.0f;
    SpendPlayerStamina(0.12f * PlayerEncumbranceStaminaCostScale());
}

bool TryConsumeBufferedPlayerJump(bool groundedContact)
{
    if (!g_game.debugPlayerJumpForgivenessEnabled ||
        g_game.playerJumpBufferTimer <= 0.0f ||
        !groundedContact ||
        !PlayerJumpForgivenessEligible())
    {
        return false;
    }

    const float jumpScale = PlayerEncumbranceJumpScale();
    if (jumpScale <= 0.0f)
    {
        g_game.playerJumpBufferTimer = 0.0f;
        LogMessage(L"Too overloaded to jump.");
        return false;
    }
    StartPlayerGroundJump(jumpScale, 1);
    return true;
}

void TryPlayerJump()
{
    if (PlayerCannonActive() || !IsWalkMode() ||
        g_game.mode == PlayerMode::Swimming ||
        g_game.playerClimbingShipLadder || g_game.townLadder.active)
    {
        return;
    }

    const float jumpScale = PlayerEncumbranceJumpScale();
    if (jumpScale <= 0.0f)
    {
        LogMessage(L"Too overloaded to jump.");
        return;
    }

    const float jumpGroundY = CurrentWalkGroundY();
    const float captainFootY = IsWorldIslandWalk() ? g_game.captainPosition.y : g_game.captainY;
    if (captainFootY <= jumpGroundY + 0.01f)
    {
        StartPlayerGroundJump(jumpScale, 0);
        return;
    }
    if (!g_game.debugPlayerJumpForgivenessEnabled ||
        !PlayerJumpForgivenessEligible())
    {
        return;
    }
    if (g_game.playerCoyoteTimer > 0.0f)
    {
        StartPlayerGroundJump(jumpScale, 2);
        return;
    }
    g_game.playerJumpBufferTimer = kPlayerJumpBufferDuration;
}

bool AddInventoryItem(int itemIndex, int charges, uint32_t affixes)
{
    if (itemIndex < 0 || itemIndex >= static_cast<int>(kItems.size()))
    {
        return false;
    }
    const ItemDef& item = Item(itemIndex);
    if (item.kind == ItemKind::Ammo || item.kind == ItemKind::Throwable)
    {
        const auto inventoryBefore = g_game.inventory;
        const auto chargesBefore = g_game.inventoryCharges;
        const auto affixesBefore = g_game.inventoryAffixes;
        const auto containerBefore = g_game.inventoryContainer;
        const auto chestIdsBefore = g_game.inventoryChestId;
        const auto gridXBefore = g_game.inventoryGridX;
        const auto gridYBefore = g_game.inventoryGridY;
        const auto rotatedBefore = g_game.inventoryGridRotated;
        const int stackLimit = item.kind == ItemKind::Throwable ? kThrowableStackLimit : kAmmoStackLimit;
        int remaining = charges >= 0 ? charges : stackLimit;
        if (remaining <= 0)
        {
            return false;
        }
        if (!PirateInventoryInsert::TryInsertStacks(
            {g_game.inventory.data(), g_game.inventoryCharges.data(), g_game.inventoryAffixes.data(),
                g_game.inventoryContainer.data(), g_game.inventory.size()},
            itemIndex, remaining, stackLimit, kInventoryContainerBackpack, kInventoryContainerPocketB,
            TryPlaceInventorySlotFirstFit))
        {
            g_game.inventory = inventoryBefore;
            g_game.inventoryCharges = chargesBefore;
            g_game.inventoryAffixes = affixesBefore;
            g_game.inventoryContainer = containerBefore;
            g_game.inventoryChestId = chestIdsBefore;
            g_game.inventoryGridX = gridXBefore;
            g_game.inventoryGridY = gridYBefore;
            g_game.inventoryGridRotated = rotatedBefore;
            return false;
        }
        return true;
    }
    if (item.kind == ItemKind::TradeGood && static_cast<float>(InventoryTradeGoodCount() + 1) > ShipCargoCapacity())
    {
        LogMessage(L"Cargo holds are full.");
        return false;
    }

    return PirateInventoryInsert::TryInsertFirstEmpty(
        {g_game.inventory.data(), g_game.inventoryCharges.data(), g_game.inventoryAffixes.data(),
            g_game.inventoryContainer.data(), g_game.inventory.size()},
        itemIndex, charges, affixes, kInventoryContainerBackpack,
        DefaultItemCharges, TryPlaceInventorySlotFirstFit);
}

int PlayerAmmoCount()
{
    int total = 0;
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        if (g_game.inventory[i] == kAmmoItemIndex &&
            g_game.inventoryContainer[i] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[i] <= kInventoryContainerPocketB)
        {
            total += std::clamp(g_game.inventoryCharges[i], 0, kAmmoStackLimit);
        }
    }
    for (const HeldItemSlot& slot : g_game.heldItemSlots)
    {
        if (slot.kind == HeldItemSlotKind::EquippedItem && slot.index == kAmmoItemIndex)
        {
            total += std::clamp(slot.charges, 0, kAmmoStackLimit);
        }
    }
    return total;
}

namespace
{
bool ConsumeCarriedInventoryUnit(int itemIndex)
{
    return PirateInventoryConsume::TryConsumeOne(
        {g_game.heldItemSlots.data(), g_game.heldItemSlots.size()},
        {g_game.inventory.data(), g_game.inventoryCharges.data(), g_game.inventoryAffixes.data(),
            g_game.inventoryContainer.data(), g_game.inventoryGridX.data(), g_game.inventoryGridY.data(),
            g_game.inventoryGridRotated.data(), g_game.inventory.size()},
        itemIndex, kInventoryContainerBackpack, kInventoryContainerPocketB);
}
} // namespace

bool ConsumePlayerAmmo()
{
    return ConsumeCarriedInventoryUnit(kAmmoItemIndex);
}

int PlayerArrowCount()
{
    int total = 0;
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        if (g_game.inventory[i] == kArrowItemIndex &&
            g_game.inventoryContainer[i] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[i] <= kInventoryContainerPocketB)
        {
            total += std::clamp(g_game.inventoryCharges[i], 0, kAmmoStackLimit);
        }
    }
    for (const HeldItemSlot& slot : g_game.heldItemSlots)
    {
        if (slot.kind == HeldItemSlotKind::EquippedItem && slot.index == kArrowItemIndex) total += std::max(0, slot.charges);
    }
    return total;
}

bool ConsumePlayerArrow()
{
    return ConsumeCarriedInventoryUnit(kArrowItemIndex);
}

int PlayerPowderFlaskCount()
{
    int total = 0;
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        if (g_game.inventory[i] == kPowderFlaskItemIndex &&
            g_game.inventoryContainer[i] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[i] <= kInventoryContainerPocketB)
        {
            total += std::clamp(g_game.inventoryCharges[i], 0, kThrowableStackLimit);
        }
    }
    for (const HeldItemSlot& slot : g_game.heldItemSlots)
    {
        if (slot.kind == HeldItemSlotKind::EquippedItem && slot.index == kPowderFlaskItemIndex) total += std::max(0, slot.charges);
    }
    return total;
}

bool ConsumePlayerPowderFlask()
{
    return ConsumeCarriedInventoryUnit(kPowderFlaskItemIndex);
}


void MarkScenePickupSourceCollected(const ScenePickup& pickup)
{
    if (pickup.sourceIslandIndex < 0 ||
        pickup.sourceIslandIndex >= static_cast<int>(g_game.islands.size()) ||
        pickup.sourceResourceIndex < 0)
    {
        return;
    }

    Island& island = g_game.islands[static_cast<size_t>(pickup.sourceIslandIndex)];
    if (pickup.sourceResourceIndex >= island.resourceCount ||
        pickup.sourceResourceIndex >= static_cast<int>(island.resources.size()))
    {
        return;
    }

    island.resources[static_cast<size_t>(pickup.sourceResourceIndex)].collected = true;
}

int FindNearestScenePickup(float maxDistance)
{
    if (!IsWalkMode())
    {
        return -1;
    }

    int nearest = -1;
    float nearestDistance = maxDistance;
    for (int i = 0; i < static_cast<int>(g_game.scenePickups.size()); ++i)
    {
        const ScenePickup& pickup = g_game.scenePickups[static_cast<size_t>(i)];
        if (pickup.collected || !PirateHarvest::CanCollect(pickup))
        {
            continue;
        }
        if (pickup.pickupLockTimer > 0.0f)
        {
            continue;
        }
        const float distance = Length2D(g_game.captainPosition, pickup.position);
        if (distance <= nearestDistance)
        {
            nearest = i;
            nearestDistance = distance;
        }
    }
    return nearest;
}

const char* ScenePickupInteractionLabel(const ScenePickup& pickup)
{
    if(PirateHarvest::IsBoundPickup(pickup))return "HARVEST HERB BUNDLE";
    switch (pickup.kind)
    {
    case PickupKind::Coin: return "PICK UP COINS";
    case PickupKind::QuestItem: return "PICK UP GANG TOKEN";
    case PickupKind::Item:
        if (pickup.itemIndex >= 0 && Item(pickup.itemIndex).kind == ItemKind::TradeGood) return "PICK UP TRADE GOODS";
        if (pickup.itemIndex >= 0 && Item(pickup.itemIndex).kind == ItemKind::Consumable) return "PICK UP SUPPLIES";
        return "PICK UP ITEM";
    default: return "PICK UP";
    }
}

bool CollectScenePickup(int index)
{
    if (index < 0 || index >= static_cast<int>(g_game.scenePickups.size()))
    {
        return false;
    }

    ScenePickup& pickup = g_game.scenePickups[static_cast<size_t>(index)];
    if (pickup.collected || pickup.pickupLockTimer > 0.0f || !PirateHarvest::CanCollect(pickup))
    {
        return false;
    }

    if (pickup.kind == PickupKind::Coin)
    {
        g_game.ship.gold += std::max(1, pickup.gold);
        pickup.collected = true;
        PiratePickupNotifications::Push(AcquisitionNoticeKind::Gold, -1, std::max(1, pickup.gold));
        MarkScenePickupSourceCollected(pickup);
        g_game.effects.push_back({pickup.position, Color(0.95f, 0.70f, 0.16f), 0.0f, 0.42f, 1.15f});
        LogMessage(L"Coins collected.");
        PlayUiSfx(UiSfxCue::Coin);
        return true;
    }
    if (pickup.kind == PickupKind::QuestItem)
    {
        if (!SecureFirstContractTrophy())
        {
            pickup.blockedMessageTimer = 1.5f;
            PlayUiSfx(UiSfxCue::Error);
            return false;
        }
        pickup.collected = true;
        g_game.effects.push_back({pickup.position, Color(1.0f, 0.78f, 0.18f), 0.0f, 0.68f, 1.55f});
        PlayUiSfx(UiSfxCue::Pickup);
        return true;
    }
    if (!PiratePickupNotifications::CollectItem(pickup.itemIndex, pickup.charges, pickup.affixes))
    {
        pickup.blockedMessageTimer = 1.5f;
        LogMessage(L"Pack is full.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }

    pickup.collected = true;
    MarkScenePickupSourceCollected(pickup);
    const bool tradeGood = pickup.itemIndex >= 0 && Item(pickup.itemIndex).kind == ItemKind::TradeGood;
    g_game.effects.push_back({pickup.position, tradeGood ? Color(0.72f, 0.56f, 0.24f) : Color(0.26f, 0.68f, 0.86f), 0.0f, 0.50f, 1.25f});
    LogMessage(tradeGood ? L"Trade goods packed." : L"Item picked up.");
    PlayUiSfx(UiSfxCue::Pickup);
    return true;
}

void UpdateScenePickups(float dt)
{
    for (ScenePickup& pickup : g_game.scenePickups)
    {
        pickup.age += dt;
        pickup.blockedMessageTimer = std::max(0.0f, pickup.blockedMessageTimer - dt);
        pickup.pickupLockTimer = std::max(0.0f, pickup.pickupLockTimer - dt);
    }
    g_game.scenePickups.erase(
        std::remove_if(
            g_game.scenePickups.begin(),
            g_game.scenePickups.end(),
            [](const ScenePickup& pickup)
            {
                return pickup.collected;
}),
        g_game.scenePickups.end());
}


void ResolveShipBattleReward(ShipBattleReward reward)
{
    if (g_navalTestActive) return; // The isolated test completes through physical return and disengagement.
    if (g_navalVoyageActive) UpdateNavalCaptainLocation();
    if (!IsShipBattleChoiceOpen() ||
        (reward != ShipBattleReward::Destroy && reward != ShipBattleReward::Loot))
    {
        return;
    }
    if (HasUnresolvedCrewCasualties())
    {
        LogMessage(L"Wait for all downed or fallen crew to finish resolving.");
        return;
    }
    const bool unrecoveredCrewEquipment = std::any_of(g_game.lootContainers.begin(), g_game.lootContainers.end(), [](const LootContainer& container)
    {
        return container.crewCorpse && !container.emptied;
    });
    if (unrecoveredCrewEquipment)
        LogMessage(L"Warning: unrecovered fallen crew equipment will be lost when you leave.");

    int itemsTaken = 0;
    if (!ApplyNavalVictoryReward(reward, itemsTaken)) return;
    const bool temporary = CurrentFormalNavalOutcome(PirateProgression::EncounterOutcome::Victory).temporarySession;
    g_game.shipBattleScuttling = true;

    if (reward == ShipBattleReward::Destroy)
    {
        g_game.shipBattleScuttling = true;
        g_game.shipBattleScuttleMessage = temporary ? L"Temporary encounter complete. No voyage rewards." :
            (itemsTaken > 0 ? L"Enemy ship destroyed. Gold and trade goods taken." : L"Enemy ship destroyed. Gold taken.");
        for (ShipBattleEnemyShip& enemy : g_game.enemyShips)
        {
            if (!enemy.active || IsShipBattleEnemySinking(enemy)) continue;
            const XMFLOAT3 blast = NavalTransformPoint(FixedShipPoint({0.0f, 1.4f, 0.0f}), NavalEnemyWorldMatrix(enemy));
            SinkShipBattleEnemy(enemy, g_game.scene == SceneKind::WorldMap ?
                ShipVisualWorldToLocal(blast, g_game.shipPosition, g_game.shipYaw) : enemy.position);
        }
        return;
    }

    if (reward == ShipBattleReward::Loot)
    {
        const wchar_t* message = temporary ? L"Temporary encounter complete. No voyage rewards." :
            (itemsTaken > 0 ? L"Enemy ship looted. Universal supplies recovered." : L"Pack full. Gold and universal supplies recovered.");
        const bool wreckStillSinking = std::any_of(g_game.enemyShips.begin(), g_game.enemyShips.end(),
            [](const ShipBattleEnemyShip& enemy) { return enemy.active && IsShipBattleEnemySinking(enemy) && !NavalEnemyFullySubmerged(enemy); });
        if (wreckStillSinking)
        {
            g_game.shipBattleScuttling = true;
            g_game.shipBattleScuttleMessage = message;
        }
        else
        {
            g_game.shipBattleScuttleMessage = message;
            EndShipBattleToMap(message);
        }
        return;
    }

}


bool BeginPlayerItemUse(int inventorySlot, int heldSlot)
{
    if (g_game.playerThrowActive) return false;
    if (g_game.playerItemUseActive)
    {
        LogMessage(L"Already using an item.");
        return false;
    }
    int itemIndex = -1;
    if (inventorySlot >= 0 && inventorySlot < static_cast<int>(g_game.inventory.size()))
        itemIndex = g_game.inventory[static_cast<size_t>(inventorySlot)];
    else if (IsValidHeldItemSlotIndex(heldSlot))
        itemIndex = HeldItemIndex(g_game.heldItemSlots[static_cast<size_t>(heldSlot)]);
    if (!IsValidItemIndex(itemIndex)) return false;
    const ItemDef& item = Item(itemIndex);
    if (item.kind != ItemKind::Consumable && item.kind != ItemKind::Book) return false;
    if (item.kind == ItemKind::Book)
    {
        if (IsWeaponTechniqueBook(item) && PlayerWeaponSkillProgress(WeaponSkillFromBook(item)).level > 0)
        {
            LogMessage(L"That weapon technique is already learned.");
            return false;
        }
        if (!IsWeaponTechniqueBook(item) && SkillLevel(g_game.playerStats.skills, item.skill) >= kSkillMaxLevel)
        {
            LogMessage(L"That skill is already mastered.");
            return false;
        }
    }
    g_game.playerItemUseActive = true;
    g_game.playerItemUseInventorySlot = inventorySlot;
    g_game.playerItemUseHeldSlot = heldSlot;
    g_game.playerItemUseItemIndex = itemIndex;
    g_game.playerItemUseTimer = 0.0f;
    g_game.playerItemUseDuration = item.kind == ItemKind::Book ? 2.60f :
        (std::strcmp(item.name, "BANDAGE") == 0 ? 1.85f : 1.35f);
    g_game.playerItemUseStartHealth = g_game.playerHealth;
    g_game.playerItemUseScene = g_game.scene;
    const bool inventoryWasOpen = g_game.inventoryOpen;
    g_game.inventoryOpen = false;
    g_game.inventorySelectionReady = false;
    if (inventoryWasOpen && g_renderer.hwnd)
    {
        CaptureMouse(g_renderer.hwnd, ShouldCaptureMouseForGameplay());
    }
    LogMessage(item.kind == ItemKind::Book ? L"Reading..." : L"Using item...");
    return true;
}

void StartBookStudy(int inventorySlot)
{
    if (!g_game.inventoryOpen)
    {
        return;
    }
    if (inventorySlot < 0 || inventorySlot >= static_cast<int>(g_game.inventory.size()))
    {
        return;
    }

    const int itemIndex = g_game.inventory[static_cast<size_t>(inventorySlot)];
    if (itemIndex < 0)
    {
        LogMessage(L"Empty inventory slot.");
        return;
    }

    const ItemDef& item = Item(itemIndex);
    if (item.kind != ItemKind::Book)
    {
        LogMessage(L"Select a book to read.");
        return;
    }

    if (IsWeaponTechniqueBook(item) && PlayerWeaponSkillProgress(WeaponSkillFromBook(item)).level > 0)
    {
        LogMessage(L"That weapon technique is already learned.");
        return;
    }
    if (!IsWeaponTechniqueBook(item) && SkillLevel(g_game.playerStats.skills, item.skill) >= kSkillMaxLevel)
    {
        LogMessage(L"That skill is already mastered.");
        return;
    }

    BeginPlayerItemUse(inventorySlot, -1);
}

void UpdateBookStudy(float dt)
{
    if (!g_game.playerItemUseActive) return;
    const int inventorySlot = g_game.playerItemUseInventorySlot;
    const int heldSlot = g_game.playerItemUseHeldSlot;
    const int expectedItem = g_game.playerItemUseItemIndex;
    int currentItem = -1;
    if (inventorySlot >= 0 && inventorySlot < static_cast<int>(g_game.inventory.size()))
        currentItem = g_game.inventory[static_cast<size_t>(inventorySlot)];
    else if (IsValidHeldItemSlotIndex(heldSlot))
        currentItem = HeldItemIndex(g_game.heldItemSlots[static_cast<size_t>(heldSlot)]);
    if (currentItem != expectedItem || g_game.scene != g_game.playerItemUseScene || g_game.playerHealth < g_game.playerItemUseStartHealth)
    {
        ClearPlayerItemUseAction();
        LogMessage(L"Item use interrupted.");
        return;
    }
    g_game.playerItemUseTimer += dt;
    if (g_game.playerItemUseTimer < g_game.playerItemUseDuration) return;

    const ItemDef& item = Item(expectedItem);
    bool success = true;
    const wchar_t* effectMessage = nullptr;
    if (item.kind == ItemKind::Book)
        success = IsWeaponTechniqueBook(item) ? LearnWeaponSkill(WeaponSkillFromBook(item)) : LearnSkill(g_game.playerStats, item.skill, 1);
    else if (std::strcmp(item.name, "BANDAGE") == 0)
        g_game.playerHealth = std::min(g_game.playerMaxHealth, g_game.playerHealth + 36 + g_game.playerStats.vitality * 2);
    else if (expectedItem == kSmallExperiencePotionItemIndex ||
        expectedItem == kMediumExperiencePotionItemIndex ||
        expectedItem == kLargeExperiencePotionItemIndex)
    {
        const float experience = expectedItem == kSmallExperiencePotionItemIndex
            ? 20.0f
            : (expectedItem == kMediumExperiencePotionItemIndex ? 65.0f : 180.0f);
        GainExperience(experience);
        effectMessage = L"Experience potion absorbed.";
    }
    else if (expectedItem == kHealthPotionItemIndex)
    {
        g_game.playerHealth = std::min(
            g_game.playerMaxHealth,
            g_game.playerHealth + 60 + g_game.playerStats.vitality * 3);
        effectMessage = L"Health restored.";
    }
    else if (expectedItem == kRagePotionItemIndex)
    {
        g_game.playerRagePotionTimer = std::max(g_game.playerRagePotionTimer, 18.0f);
        effectMessage = L"Rage: attack speed doubled for 18 seconds.";
    }
    else if (expectedItem == kToughnessPotionItemIndex)
    {
        g_game.playerToughnessPotionTimer = std::max(g_game.playerToughnessPotionTimer, 18.0f);
        effectMessage = L"Toughness: incoming damage halved for 18 seconds.";
    }
    else if (expectedItem == kStaminaPotionItemIndex)
    {
        g_game.playerStaminaPotionTimer = std::max(g_game.playerStaminaPotionTimer, 20.0f);
        g_game.stamina = PlayerMaxStamina();
        g_game.playerStaminaRecoveryDelay = 0.0f;
        effectMessage = L"Endurance: stamina costs removed for 20 seconds.";
    }
    else if (expectedItem == kFireScrollItemIndex)
    {
        success = AddAffixToActivePlayerMeleeWeapon(WeaponAffix::Fire);
        if (success)
        {
            g_game.playerFireEnchantTimer = 0.0f;
            effectMessage = L"Flame affix permanently bound to this weapon.";
        }
        else
        {
            LogMessage(L"Hold a melee weapon without the Flame affix first.");
        }
    }
    else if (expectedItem == kLightningScrollItemIndex)
    {
        g_game.playerLightningEnchantTimer = std::max(g_game.playerLightningEnchantTimer, 25.0f);
        g_game.playerFireEnchantTimer = 0.0f;
        effectMessage = L"Lightning enchant active for 25 seconds.";
    }
    else
    {
        g_game.playerHunger = Clamp01(g_game.playerHunger + item.hungerRestore);
        g_game.playerHydration = Clamp01(g_game.playerHydration + item.hydrationRestore);
        g_game.playerMorale = Clamp01(g_game.playerMorale + item.moraleRestore);
        if (item.morale > 0)
        {
            g_game.crew.morale = std::min(10, g_game.crew.morale + item.morale);
        }
    }
    if (success)
    {
        int usesRemaining = 1;
        if (item.kind == ItemKind::Consumable)
        {
            const int storedCharges = inventorySlot >= 0
                ? g_game.inventoryCharges[static_cast<size_t>(inventorySlot)]
                : (IsValidHeldItemSlotIndex(heldSlot) ? g_game.heldItemSlots[static_cast<size_t>(heldSlot)].charges : 0);
            usesRemaining = ConsumableUsesRemaining(expectedItem, storedCharges);
        }
        const bool consumeWholeItem = item.kind != ItemKind::Consumable || usesRemaining <= 1;
        if (inventorySlot >= 0)
        {
            if (consumeWholeItem)
            {
                g_game.inventory[static_cast<size_t>(inventorySlot)] = -1;
                g_game.inventoryCharges[static_cast<size_t>(inventorySlot)] = 0;
                g_game.inventoryAffixes[static_cast<size_t>(inventorySlot)] = 0u;
                g_game.inventoryGridX[static_cast<size_t>(inventorySlot)] = -20;
                g_game.inventoryGridY[static_cast<size_t>(inventorySlot)] = -20;
                g_game.inventoryGridRotated[static_cast<size_t>(inventorySlot)] = false;
                for (HeldItemSlot& quickSlot : g_game.heldItemSlots)
                    if (quickSlot.kind == HeldItemSlotKind::InventoryItem && quickSlot.index == inventorySlot) quickSlot = {};
            }
            else
            {
                g_game.inventoryCharges[static_cast<size_t>(inventorySlot)] = usesRemaining - 1;
            }
        }
        else if (IsValidHeldItemSlotIndex(heldSlot))
        {
            if (consumeWholeItem) g_game.heldItemSlots[static_cast<size_t>(heldSlot)] = {};
            else g_game.heldItemSlots[static_cast<size_t>(heldSlot)].charges = usesRemaining - 1;
        }
        SanitizeHeldItemSlots();
        SyncPlayerEquipmentFromHeldItem();
        const bool experiencePotion = expectedItem == kSmallExperiencePotionItemIndex ||
            expectedItem == kMediumExperiencePotionItemIndex ||
            expectedItem == kLargeExperiencePotionItemIndex;
        if (!experiencePotion)
        {
            GainExperience(item.kind == ItemKind::Book ? 2.0f : 1.5f);
        }
        LogMessage(effectMessage
            ? effectMessage
            : (item.kind == ItemKind::Book
                ? L"Book learned and consumed."
                : (consumeWholeItem ? L"Item used." : L"Item used. More servings remain.")));
    }
    ClearPlayerItemUseAction();
}

int PendingCaptainAttributeTotal()
{
    int total = 0;
    for (int value : g_game.pendingCaptainAttributes) total += std::max(0, value);
    return total;
}

int RemainingCaptainAttributePoints()
{
    return std::max(0, g_game.playerStats.statPoints - PendingCaptainAttributeTotal());
}

void ClearPendingCaptainAttributes()
{
    g_game.pendingCaptainAttributes.fill(0);
}

void QueueCaptainAttributePoint(int statIndex)
{
    if (!g_game.inventoryOpen || g_game.inventoryTab != kInventoryTabAttributes ||
        statIndex < 0 || statIndex >= static_cast<int>(g_game.pendingCaptainAttributes.size()) ||
        RemainingCaptainAttributePoints() <= 0)
    {
        return;
}

    ++g_game.pendingCaptainAttributes[static_cast<size_t>(statIndex)];
    g_game.captainAttributeSelection = statIndex;
    LogMessage(L"Attribute point queued. Confirm to apply.");
}

void ConfirmPendingCaptainAttributes()
{
    if (!g_game.inventoryOpen || g_game.inventoryTab != kInventoryTabAttributes)
    {
        return;
    }
    const int total = PendingCaptainAttributeTotal();
    if (total <= 0 || total > g_game.playerStats.statPoints)
    {
        return;
    }

    g_game.playerStats.strength += g_game.pendingCaptainAttributes[0];
    g_game.playerStats.vitality += g_game.pendingCaptainAttributes[1];
    g_game.playerStats.agility += g_game.pendingCaptainAttributes[2];
    g_game.playerStats.cunning += g_game.pendingCaptainAttributes[3];
    g_game.playerStats.luck += g_game.pendingCaptainAttributes[4];
    g_game.playerStats.statPoints -= total;
    const float newMaxStamina = PlayerMaxStamina();
    g_game.stamina = std::min(newMaxStamina, g_game.stamina + static_cast<float>(g_game.pendingCaptainAttributes[1]) * 0.10f);
    g_game.playerMaxHealth = PlayerMaxHealth();
    ClearPendingCaptainAttributes();
    GainExperience(static_cast<float>(total));
    LogMessage(L"Captain attributes confirmed.");
}

void UseSelectedItem()
{
    if (!g_game.inventoryOpen)
    {
        return;
    }

    int& itemIndex = g_game.inventory[static_cast<size_t>(g_game.inventorySelection)];
    if (itemIndex < 0)
    {
        LogMessage(L"Empty inventory slot.");
        return;
    }

    const ItemDef& item = Item(itemIndex);
    if (item.kind == ItemKind::Book)
    {
        StartBookStudy(g_game.inventorySelection);
        return;
    }

    if (item.kind == ItemKind::TradeGood)
    {
        LogMessage(L"Trade goods sell at town shops.");
        return;
    }

    if (item.kind != ItemKind::Consumable)
    {
        LogMessage(L"Select a consumable to use.");
        return;
    }

    BeginPlayerItemUse(g_game.inventorySelection, -1);
}

bool BuyShopOffer(const ShopOffer& offer)
{
    if (IsNavalShipyardOffer(offer.type)) return BuyNavalShipyardOffer(offer);
    if (!ShopOfferInStock(offer))
    {
        LogMessage(L"That offer is sold out.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }
    if (g_game.ship.gold < offer.price)
    {
        LogMessage(L"Not enough gold.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }


    if (offer.type==ShopOfferType::ShipMaterials && g_game.shipMaterials>kShipMaterialLimit-offer.amount)
    { LogMessage(L"Universal supplies are full."); return false; }
    const int itemCharges = offer.type == ShopOfferType::Item
        ? (Item(offer.itemIndex).kind == ItemKind::Book
            ? 1
            : ((Item(offer.itemIndex).kind == ItemKind::Ammo || Item(offer.itemIndex).kind == ItemKind::Throwable) ? offer.amount : 0))
        : 0;
    if (offer.type == ShopOfferType::Item && !AddInventoryItem(offer.itemIndex, itemCharges))
    {
        LogMessage(L"Inventory is full.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }

    g_game.ship.gold -= offer.price;
    switch (offer.type)
    {
    case ShopOfferType::Item: break;
    case ShopOfferType::ShipMaterials: AddShipMaterials(offer.amount); break;
    case ShopOfferType::Food: g_game.ship.food += offer.amount; break;
    case ShopOfferType::Rum: g_game.ship.rum += offer.amount; break;
    case ShopOfferType::Fuel:
        g_game.ship.fuel += offer.amount;
        g_game.shipPhysics.signature = 0;
        break;
    case ShopOfferType::Repair:
    {
        g_game.ship.hull = std::min(MaxHull(), g_game.ship.hull + offer.amount);

        break;
    }
    default: break;
    }

    GainExperience(1.0f);
    LogMessage(L"Bought goods.");
    PlayUiSfx(UiSfxCue::Coin);
    return true;
}

bool DropItemToWorld(int itemIndex, int charges, uint32_t affixes = 0u)
{
    if (!IsWalkMode() || !IsValidItemIndex(itemIndex)) return false;
    if (Item(itemIndex).kind == ItemKind::QuestItem)
    {
        LogMessage(L"Quest items cannot be dropped.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }
    const XMFLOAT3 forward = CameraForward(g_game.camera.yaw, 0.0f);
    const auto original=PirateInventoryDropOriginalCpu::Build<ScenePickup,HitEffect>(
        itemIndex,charges,affixes,g_game.captainPosition,forward,PickupKind::Item);
    g_game.scenePickups.push_back(original.pickup);
    g_game.effects.push_back(original.effect);
    return true;
}

bool BuyShopItemAt(const ShopOffer& offer, int container, uint64_t chestId, int gridX, int gridY, bool rotated)
{
    if (offer.type != ShopOfferType::Item || !IsValidItemIndex(offer.itemIndex)) return false;
    if (!ShopOfferInStock(offer))
    {
        LogMessage(L"That item is sold out.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }
    if (g_game.ship.gold < offer.price)
    {
        LogMessage(L"Not enough gold.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }
    if (Item(offer.itemIndex).kind == ItemKind::TradeGood &&
        static_cast<float>(InventoryTradeGoodCount() + 1) > ShipCargoCapacity())
    {
        LogMessage(L"Cargo holds are full.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }
    const int slot = FindEmptyInventorySlot();
    if (!ShopStorageContainerAvailable(container) ||
        slot < 0 || !BackpackItemPlacementFits(offer.itemIndex, rotated, gridX, gridY, container))
    {
        LogMessage(L"That purchase does not fit there.");
        PlayUiSfx(UiSfxCue::Error);
        return false;
    }
    g_game.inventory[static_cast<size_t>(slot)] = offer.itemIndex;
    g_game.inventoryCharges[static_cast<size_t>(slot)] = DefaultItemCharges(offer.itemIndex);
    g_game.inventoryAffixes[static_cast<size_t>(slot)] = 0u;
    g_game.inventoryContainer[static_cast<size_t>(slot)] = container;
    g_game.inventoryChestId[static_cast<size_t>(slot)] = container == kInventoryContainerShipChest ? chestId : 0;
    g_game.inventoryGridX[static_cast<size_t>(slot)] = gridX;
    g_game.inventoryGridY[static_cast<size_t>(slot)] = gridY;
    g_game.inventoryGridRotated[static_cast<size_t>(slot)] = rotated;
    g_game.ship.gold -= offer.price;
    g_game.inventorySelection = slot;
    GainExperience(1.0f);
    LogMessage(container == kInventoryContainerShipChest ? L"Purchase placed in the ship chest." : L"Purchase placed in carried storage.");
    PlayUiSfx(UiSfxCue::Coin);
    return true;
}

void SellInventorySlot(int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= static_cast<int>(g_game.inventory.size()))
    {
        return;
    }

    int& slot = g_game.inventory[static_cast<size_t>(slotIndex)];
    if (slot < 0)
    {
        LogMessage(L"Empty slot.");
        PlayUiSfx(UiSfxCue::Error);
        return;
    }

    const int soldItem = slot;
    if (Item(soldItem).kind == ItemKind::QuestItem)
    {
        LogMessage(L"Quest items cannot be sold.");
        PlayUiSfx(UiSfxCue::Error);
        return;
    }
    const int sellPrice = ItemSellPrice(soldItem);
    g_game.ship.gold += sellPrice;
    if (g_game.studyingInventorySlot == slotIndex)
    {
        g_game.studyingInventorySlot = -1;
        g_game.studyTimer = 0.0f;
        g_game.studyDuration = 0.0f;
    }
    slot = -1;
    g_game.inventoryCharges[static_cast<size_t>(slotIndex)] = 0;
    g_game.inventoryAffixes[static_cast<size_t>(slotIndex)] = 0u;
    g_game.inventoryContainer[static_cast<size_t>(slotIndex)] = kInventoryContainerBackpack;
    g_game.inventoryChestId[static_cast<size_t>(slotIndex)] = 0;
    g_game.inventoryGridX[static_cast<size_t>(slotIndex)] = -20;
    g_game.inventoryGridY[static_cast<size_t>(slotIndex)] = -20;
    g_game.inventoryGridRotated[static_cast<size_t>(slotIndex)] = false;
    for (HeldItemSlot& quickSlot : g_game.heldItemSlots)
    {
        if (quickSlot.kind == HeldItemSlotKind::InventoryItem && quickSlot.index == slotIndex) quickSlot = {};
    }

    GainExperience(0.8f);
    wchar_t message[128]{};
    std::swprintf(message, std::size(message), L"Sold item for %d gold.", sellPrice);
    LogMessage(message);
    PlayUiSfx(UiSfxCue::Coin);
}

const Equipment& CrewEquipmentFor(size_t unitIndex)
{
    if (unitIndex < g_game.footUnits.size())
    {
        const FootUnit& unit = g_game.footUnits[unitIndex];
        if (unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < static_cast<int>(g_game.crewEquipment.size()))
        {
            return g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)];
        }
    }
    return g_game.crewEquipment[unitIndex % g_game.crewEquipment.size()];
}
