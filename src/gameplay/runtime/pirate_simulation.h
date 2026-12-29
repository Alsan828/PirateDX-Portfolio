#include "rendering/effects/pirate_explosion_water_motion.h"
#include "rendering/water/pirate_planing_return_water.h"
#include "rendering/water/pirate_ghost_water_events.h"
#include <limits>

int ActiveCrewCount()
{
    return std::min(g_game.crew.sailors, static_cast<int>(g_game.crewMembers.size()));
}

XMFLOAT3 Lerp3D(const XMFLOAT3& a, const XMFLOAT3& b, float t);

int FindMostInjuredCrewAboard()
{
    int best = -1;
    int bestMissingHealth = 0;
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (!member.aboardShip || member.health <= 0 || member.health >= member.maxHealth)
        {
            continue;
        }

        const int missingHealth = member.maxHealth - member.health;
        if (missingHealth > bestMissingHealth)
        {
            bestMissingHealth = missingHealth;
            best = i;
        }
    }
    return best;
}

bool IsCrewMemberReadyForStation(const CrewMember& member)
{
    return !member.needsTownRecovery && member.health > 0 && member.aboardShip && !member.returningToShip;
}

ShipArea DefaultShipAreaForStation(ShipStationKind kind)
{
    if (!StationAllowedInShipArea(kind, ShipArea::Deck) && StationAllowedInShipArea(kind, ShipArea::Interior))
    {
        return ShipArea::Interior;
    }
    return ShipArea::Deck;
}

int FindNearestStation(ShipStationKind kind, ShipArea area, const XMFLOAT3& from)
{
    int best = -1;
    float bestDistance = 9999.0f;
    for (size_t i = 0; i < g_game.shipStations.size(); ++i)
    {
        const ShipStation& station = g_game.shipStations[i];
        if (station.kind != kind || station.area != area || !IsShipStationAvailableForCurrentHull(station))
        {
            continue;
        }
        const float distance = Length2D(from, station.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

int FindNearestStation(ShipStationKind kind, const XMFLOAT3& from)
{
    const int preferred = FindNearestStation(kind, DefaultShipAreaForStation(kind), from);
    if (preferred >= 0)
    {
        return preferred;
    }

    int best = -1;
    float bestDistance = 9999.0f;
    for (size_t i = 0; i < g_game.shipStations.size(); ++i)
    {
        const ShipStation& station = g_game.shipStations[i];
        if (station.kind != kind || !IsShipStationAvailableForCurrentHull(station))
        {
            continue;
        }
        const float distance = Length2D(from, station.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

int FindNearestCannonStation(BroadsideSide side, const XMFLOAT3& from)
{
    int best = -1;
    float bestDistance = 9999.0f;
    for (size_t i = 0; i < g_game.shipStations.size(); ++i)
    {
        const ShipStation& station = g_game.shipStations[i];
        if (station.area != ShipArea::Deck ||
            !IsShipStationAvailableForCurrentHull(station) ||
            !CannonMatchesBroadside(station, side))
        {
            continue;
        }

        const float distance = Length2D(from, station.position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

int FindNearestSabotageStation(const XMFLOAT3& from)
{
    int best = -1;
    float bestScore = 9999.0f;
    for (size_t i = 0; i < g_game.shipStations.size(); ++i)
    {
        const ShipStation& station = g_game.shipStations[i];
        if (station.area != ShipArea::Deck || !IsShipStationAvailableForCurrentHull(station))
        {
            continue;
        }
        float priority = 1.0f;
        switch (station.kind)
        {
        case ShipStationKind::Cannon: priority = 0.0f; break;
        case ShipStationKind::RepairCrate: priority = 0.7f; break;
        case ShipStationKind::MedicineChest: priority = 0.9f; break;
        case ShipStationKind::FoodBarrel:
        case ShipStationKind::RumBarrel: priority = 1.3f; break;
        case ShipStationKind::Hammock:
        case ShipStationKind::Galley:
        case ShipStationKind::WashTub: priority = 1.6f; break;
        case ShipStationKind::FishingRod: priority = 2.0f; break;
        default: break;
        }

        const float score = Length2D(from, station.position) + priority * 2.0f;
        if (score < bestScore)
        {
            bestScore = score;
            best = static_cast<int>(i);
        }
    }
    return best;
}

void ApplySabotageAtStation(FootUnit& unit, const ShipStation& station)
{
    unit.specialCooldown = 4.6f - static_cast<float>(std::min(unit.tier, 4)) * 0.22f;
    unit.meleeCooldown = std::max(unit.meleeCooldown, 0.7f);
    unit.meleeAnim = 0.42f;
    unit.meleeCrit = true;
    if (station.kind == ShipStationKind::Cannon)
    {
        g_game.cannonCooldown += 0.95f + static_cast<float>(unit.tier) * 0.24f;
        g_game.cannonCrewFatigue = Clamp01(g_game.cannonCrewFatigue + 0.08f);
        g_game.effects.push_back({ShipStationScenePosition(station), Color(0.95f, 0.22f, 0.08f), 0.0f, 0.58f, 1.75f});
        LogMessage(L"Boarder jammed the cannon tackle.");
        return;
    }

    const int hullDamage = station.kind == ShipStationKind::RepairCrate ? 4 + unit.tier * 2 : 2 + unit.tier;
    ApplyPlayerShipHullDamage(hullDamage, station.position, 1);
    g_game.effects.push_back({ShipStationScenePosition(station), Color(1.0f, 0.42f, 0.12f), 0.0f, 0.58f, 1.65f});
    LogMessage(station.kind == ShipStationKind::RepairCrate ? L"Boarder smashed repair stores." : L"Boarder damaged deck supplies.");
}

int ReadyCannonCrewCount()
{
    int count = 0;
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if ((member.workPriority == CrewWorkPriority::Cannon ||
                (member.workPriority == CrewWorkPriority::Auto && IsShipBattleActive())) &&
            IsCrewMemberReadyForStation(member))
        {
            ++count;
        }
    }
    return count;
}

int ActiveCannonCrewCount(BroadsideSide side)
{
    if (NavalRuntimeActive()) return NavalStaffedCannonCount(side);
    int count = 0;
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if ((member.workPriority != CrewWorkPriority::Cannon &&
                !(member.workPriority == CrewWorkPriority::Auto && IsShipBattleActive())) ||
            !IsCrewMemberReadyForStation(member))
        {
            continue;
        }

        const XMFLOAT3& crewPos = g_game.deckCrewPositions[static_cast<size_t>(i)];
        for (const ShipStation& station : g_game.shipStations)
        {
            if (IsShipStationAvailableForCurrentHull(station) &&
                CannonMatchesBroadside(station, side) &&
                Length2D(crewPos, station.position) < 1.35f)
            {
                ++count;
                break;
            }
        }
    }
    return count;
}

float CannonCrewEfficiency(BroadsideSide side)
{
    if (NavalRuntimeActive()) return static_cast<float>(NavalStaffedCannonCount(side)) * 1.2f;
    const int readyGunners = ReadyCannonCrewCount();
    const int activeGunners = ActiveCannonCrewCount(side);
    const int sideCannons = MountedCannonCountForSide(side);
    const int staffedGunners = std::min(activeGunners, std::max(1, sideCannons));
    return static_cast<float>(readyGunners) * 0.35f + static_cast<float>(staffedGunners) * 0.85f;
}

bool MoveDeckActorToward(XMFLOAT3& position, const XMFLOAT3& target, float speed, float dt)
{
    const float distance = Length2D(position, target);
    if (distance < 0.08f)
    {
        return false;
    }

    const XMFLOAT3 direction = Direction2D(position, target);
    position.x += direction.x * std::min(distance, speed * dt);
    position.z += direction.z * std::min(distance, speed * dt);
    const ShipArea area = ShipAreaForY(position.y);
    const ShipAreaBounds bounds = ShipWalkBounds(area);
    position.x = std::clamp(position.x, bounds.minX + 0.14f, bounds.maxX - 0.14f);
    position.z = std::clamp(position.z, bounds.minZ + 0.14f, bounds.maxZ - 0.14f);
    position.y = ShipAreaGroundY(area);
    ResolveSceneCollisions(position, CrewCapsule());
    return true;
}

void GroundFootUnitToScene(FootUnit& unit, float actorRadius = kCrewCapsuleRadius);

bool MoveFootUnitTowardScenePoint(FootUnit& unit, const XMFLOAT3& target, float speed, float dt, float arriveDistance = 0.16f)
{
    const float distance = Length2D(unit.position, target);
    if (distance <= arriveDistance)
    {
        unit.position.x = target.x;
        unit.position.z = target.z;
        unit.moving = false;
        if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
        {
            GroundFootUnitToScene(unit);
        }
        return false;
    }

    const XMFLOAT3 direction = Direction2D(unit.position, target);
    const float step = std::min(distance, speed * dt);
    unit.position.x += direction.x * step;
    unit.position.z += direction.z * step;
    unit.yaw = std::atan2(direction.x, direction.z);
    unit.moving = true;
    unit.moveAnim += dt * speed * 5.0f;
    ResolveSceneCollisions(unit.position, CrewCapsule());
    if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
    {
        GroundFootUnitToScene(unit);
    }
    return true;
}

void GroundFootUnitToScene(FootUnit& unit, float actorRadius)
{
    if (unit.navalGangwayCrossing || NavalActorRecovering(unit)) return;
    if (NavalActorAttached(unit)) { ConstrainNavalFootActor(unit); return; }
    float sampledGroundY = unit.position.y;
    bool foundGround = false;
    if (g_game.scene == SceneKind::WorldMap && HasLoadedWorldIslandInteractions())
    {
        // NPCs must not use WorldIslandSurfaceSupportAt here: that function
        // carries the captain's continuity surface. Sharing it made enemies
        // snap to the player's previous triangle and visibly float.
        const float fastMoveStepUp = std::max(kWorldIslandMaxWalkStepUp, 0.62f + actorRadius * 0.45f);
        const CharacterSupportState support = QueryCharacterSupportDiagnostics(
            unit.position,
            actorRadius,
            unit.position.y + fastMoveStepUp);
        foundGround = support.supported;
        if (foundGround)
        {
            sampledGroundY = support.resolvedGroundY;
        }
    }
    else if (IsIslandInteractionScene())
    {
        sampledGroundY = SceneVisualGroundY(unit.position);
        foundGround = true;
    }

    if (!foundGround)
    {
        if (unit.groundHeightValid)
        {
            unit.position = unit.lastGroundedPosition;
            unit.position.y = unit.stableGroundY;
        }
        unit.groundHeightValid = false;
        return;
    }

    const float groundDrop = unit.groundHeightValid ? unit.stableGroundY - sampledGroundY : 0.0f;
    if (unit.groundHeightValid && groundDrop > 0.58f)
    {
        // Ground units do not step or dash directly down a cliff. Preserve the
        // last supported XZ so retreating AI cannot fall through to the beach
        // or water-level shelf in one frame.
        unit.position = unit.lastGroundedPosition;
        unit.position.y = unit.stableGroundY;
        return;
    }

    if (!unit.groundHeightValid || std::abs(sampledGroundY - unit.stableGroundY) > 0.60f)
    {
        unit.stableGroundY = sampledGroundY;
        unit.groundHeightValid = true;
    }
    else
    {
        const float delta = sampledGroundY - unit.stableGroundY;
        if (delta > 0.006f)
        {
            // Rising terrain is a hard constraint: delaying this correction
            // leaves enemies and crew partially below the slope.
            unit.stableGroundY = sampledGroundY;
        }
        else if (delta < -0.006f)
        {
            unit.stableGroundY = sampledGroundY;
        }
    }
    unit.position.y = unit.stableGroundY;
    unit.lastGroundedPosition = unit.position;
}

void ResolveFootUnitSceneCollisions(FootUnit& unit, float radius)
{
    if (unit.navalGangwayCrossing || NavalActorRecovering(unit)) return;
    if (NavalActorAttached(unit)) { ConstrainNavalFootActor(unit); return; }
    ActorCapsule capsule = CrewCapsule();
    capsule.radius = radius;
    ResolveSceneCollisions(unit.position, capsule);
    GroundFootUnitToScene(unit, radius);
}

float FollowGroundYForPosition(const XMFLOAT3& position)
{
    if (IsShipBattleActive() || IsLocalCombatScene())
    {
        return DeckGroundY();
    }
    if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
    {
        return SceneVisualGroundY(position);
    }
    return GroundY();
}

XMFLOAT3 CrewFollowTargetForSlot(int slotIndex)
{
    const float slot = static_cast<float>(slotIndex % 6);
    XMFLOAT3 target{
        g_game.captainPosition.x + (slot - 2.5f) * 0.55f,
        g_game.captainPosition.y,
        g_game.captainPosition.z + 1.05f + static_cast<float>(slotIndex / 6) * 0.42f};
    target.y = FollowGroundYForPosition(target);
    if (IsShipBattleActive() || g_game.scene == SceneKind::ShipDeck)
    {
        target.x = std::clamp(target.x, -3.05f, 3.05f);
        target.z = std::clamp(target.z, -5.25f, 3.05f);
    }
    return target;
}

bool CrewFollowPathLooksBlocked(const FootUnit& unit, const XMFLOAT3& target)
{
    XMFLOAT3 from = unit.position;
    XMFLOAT3 to = target;
    from.y += 0.42f;
    to.y += 0.42f;
    if (SceneSegmentHitsSolid(from, to, 0.12f))
    {
        return true;
    }
    const float dy = std::abs(target.y - unit.position.y);
    return dy > 1.15f && Length2D(unit.position, target) > 2.2f;
}

void BeginCrewFollowGrapple(FootUnit& unit, const XMFLOAT3& target)
{
    unit.followGrappleActive = true;
    unit.followGrappleTimer = 0.0f;
    unit.followGrappleDuration = std::clamp(Length2D(unit.position, target) / 13.5f, 0.22f, 0.58f);
    unit.followGrappleStart = unit.position;
    unit.followGrappleEnd = target;
    unit.followGrappleCooldown = 1.15f;
    unit.followStuckTimer = 0.0f;
    unit.followLastDistance = Length2D(unit.position, target);
    unit.knockbackVelocity = {0.0f, 0.0f, 0.0f};
    g_game.effects.push_back({unit.position, Color(0.22f, 0.64f, 0.95f), 0.0f, 0.30f, 1.05f});
}

bool UpdateCrewFollowGrapple(FootUnit& unit, float dt)
{
    if (!unit.followGrappleActive)
    {
        return false;
    }

    unit.followGrappleTimer += dt;
    const float t = Clamp01(unit.followGrappleTimer / std::max(unit.followGrappleDuration, 0.001f));
    const float ease = t * t * (3.0f - 2.0f * t);
    unit.position = Lerp3D(unit.followGrappleStart, unit.followGrappleEnd, ease);
    unit.position.y += std::sin(t * kPi) * 1.18f;
    unit.yaw = std::atan2(unit.followGrappleEnd.x - unit.followGrappleStart.x, unit.followGrappleEnd.z - unit.followGrappleStart.z);
    unit.moving = true;
    unit.moveAnim += dt * 8.0f;
    if (t >= 1.0f)
    {
        unit.followGrappleActive = false;
        unit.position = unit.followGrappleEnd;
        GroundFootUnitToScene(unit);
        unit.followLastDistance = 0.0f;
        unit.followStuckTimer = 0.0f;
    }
    return true;
}

bool UpdateCrewFollowMovement(FootUnit& unit, float speed, float dt, float arriveDistance = 0.58f)
{
    const int slotIndex = unit.crewIndex >= 0 ? unit.crewIndex : 0;
    XMFLOAT3 target = CrewFollowTargetForSlot(slotIndex);
    unit.commandPosition = target;
    unit.followGrappleCooldown = std::max(0.0f, unit.followGrappleCooldown - dt);
    if (UpdateCrewFollowGrapple(unit, dt))
    {
        return true;
    }

    const float beforeDistance = Length2D(unit.position, target);
    const bool blocked = beforeDistance > 3.0f && CrewFollowPathLooksBlocked(unit, target);
    if (beforeDistance > 3.0f && beforeDistance + 0.04f >= unit.followLastDistance)
    {
        unit.followStuckTimer += dt;
    }
    else
    {
        unit.followStuckTimer = std::max(0.0f, unit.followStuckTimer - dt * 1.8f);
    }
    unit.followLastDistance = beforeDistance;
    if (unit.followGrappleCooldown <= 0.0f &&
        (beforeDistance > 8.5f || (beforeDistance > 3.0f && unit.followStuckTimer > 0.70f) || blocked))
    {
        BeginCrewFollowGrapple(unit, target);
        UpdateCrewFollowGrapple(unit, dt);
        return true;
    }

    const bool moved = MoveFootUnitTowardScenePoint(unit, target, speed, dt, arriveDistance);
    if (!moved)
    {
        unit.followStuckTimer = 0.0f;
    }
    return moved;
}

void StopPlayerHullRepair()
{
    g_game.playerRepairing = false;
    g_game.playerRepairTimer = 0.0f;
    g_game.playerRepairDuration = 0.0f;
    g_game.playerRepairSpot = -1;
}

void UpdatePlayerHullRepair(float dt)
{
    if (!g_game.playerRepairing) return;
    const int spot=g_game.playerRepairSpot;
    if (!IsShipDeckInteraction() || g_game.inventoryOpen || g_game.pauseMenuOpen ||
        g_game.shopOpen || g_game.saveMenuOpen || spot<0 || spot>=kHullDamageSpotCount ||
        !ShipRepairNeeded(spot) || g_game.shipMaterials<ShipRepairCost(spot) ||
        g_game.playerRepairRevision != g_game.shipRepairRevision[static_cast<size_t>(spot)])
    { StopPlayerHullRepair(); return; }
    const XMFLOAT3 target=HullDamageSpotScenePosition(spot);
    if (Length3DLocal(Sub3D(InteractionPosition(),target))>1.10f)
    { StopPlayerHullRepair(); LogMessage(L"Repair interrupted. No supplies spent."); return; }
    g_game.playerRepairTimer+=dt;
    if (g_game.playerRepairTimer<g_game.playerRepairDuration) return;
    CompleteHullRepair(PlayerSkillLevel(SkillKind::Repair),target,true);
    StopPlayerHullRepair();
}

float CrewBookStudySeconds(const CrewMember& member, const ItemDef& book)
{
    const float focus = 1.0f + static_cast<float>(member.cunning + member.luck) * 0.018f + member.morale * 0.10f;
    return std::max(3.0f, book.studySeconds * 2.15f / focus);
}

SkillKind CrewPracticeSkill(const CrewMember& member, int crewIndex)
{
    switch (member.workPriority)
    {
    case CrewWorkPriority::Repair: return SkillKind::Repair;
    case CrewWorkPriority::Fishing: return SkillKind::Fishing;
    case CrewWorkPriority::Care: return crewIndex % 2 == 0 ? SkillKind::FirstAid : SkillKind::Medicine;
    case CrewWorkPriority::Cannon: return SkillKind::DeadEye;
    case CrewWorkPriority::Cooking: return SkillKind::Medicine;
    case CrewWorkPriority::Cleaning: return SkillKind::FirstAid;
    case CrewWorkPriority::Watch: return SkillKind::Sailor;
    case CrewWorkPriority::Auto:
    default: return SkillKind::Sailor;
    }
}

SkillKind PlayerPracticeSkill()
{
    if (g_game.playerRepairing)
    {
        return SkillKind::Repair;
    }
    if (g_game.mode == PlayerMode::ShipSteering)
    {
        return IsWorldMapUiOpen() ? SkillKind::Cartography : SkillKind::Sailor;
    }
    if (HasPlayerRanged())
    {
        return SkillKind::DeadEye;
    }
    return HasPlayerMelee() ? SkillKind::WeightyStrike : SkillKind::StrongBody;
}

bool IsPlayerLifeSkill(SkillKind skill)
{
    switch (skill)
    {
    case SkillKind::Cartography:
    case SkillKind::EagleEye:
    case SkillKind::Sailor:
    case SkillKind::FirstAid:
    case SkillKind::Medicine:
    case SkillKind::Fishing:
    case SkillKind::Repair:
        return true;
    case SkillKind::WeightyStrike:
    case SkillKind::StrongBody:
    case SkillKind::DeadEye:
    case SkillKind::Count:
    default:
        return false;
    }
}

void UpdatePersonalSkillPractice(float dt)
{
    g_game.playerSkillPracticeTimer += dt;
    if (g_game.playerSkillPracticeTimer >= 42.0f)
    {
        g_game.playerSkillPracticeTimer = 0.0f;
        const SkillKind skill = PlayerPracticeSkill();
        if (IsPlayerLifeSkill(skill) && PlayerSkillLevel(skill) < kSkillMaxLevel &&
            RandomFromPosition(g_game.captainPosition, g_game.timeSeconds + static_cast<float>(SkillIndex(skill)) * 1.37f) < 0.055f)
        {
            LearnSkill(g_game.playerStats, skill, 1);
            LogMessage(L"Practice paid off. Skill improved.");
        }
    }

    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        Equipment& equipment = g_game.crewEquipment[static_cast<size_t>(i)];
        if (member.health <= 0)
        {
            continue;
        }

        if (equipment.trinket >= 0 && Item(equipment.trinket).kind == ItemKind::Book && !IsWeaponTechniqueBook(Item(equipment.trinket)))
        {
            const ItemDef& book = Item(equipment.trinket);
            if (member.bookCharges <= 0)
            {
                member.bookCharges = std::max(1, book.studyCharges);
            }

            if (CrewSkillLevel(member, book.skill) < kSkillMaxLevel)
            {
                member.bookStudyTimer += dt;
                if (member.bookStudyTimer >= CrewBookStudySeconds(member, book))
                {
                    member.bookStudyTimer = 0.0f;
                    LearnSkill(member, book.skill, 1);
                    --member.bookCharges;
                    wchar_t message[128]{};
                    std::swprintf(message, std::size(message), L"%hs learned from a book.", member.name[0] ? member.name : "Crew");
                    LogMessage(message);
                    if (member.bookCharges <= 0)
                    {
                        equipment.trinket = -1;
                        member.bookCharges = 0;
                        member.bookStudyTimer = 0.0f;
                    }
                }
            }
        }
        else
        {
            member.bookStudyTimer = 0.0f;
            member.bookCharges = 0;
        }

        member.skillPracticeTimer += dt;
        const float practiceInterval = 36.0f + static_cast<float>(i % 4) * 5.0f;
        if (member.skillPracticeTimer < practiceInterval)
        {
            continue;
        }

        member.skillPracticeTimer = 0.0f;
        const SkillKind practicedSkill = CrewPracticeSkill(member, i);
        if (CrewSkillLevel(member, practicedSkill) < kSkillMaxLevel &&
            RandomFromPosition(g_game.deckCrewPositions[static_cast<size_t>(i)], g_game.timeSeconds + static_cast<float>(i) * 2.11f) < 0.070f)
        {
            LearnSkill(member, practicedSkill, 1);
            wchar_t message[128]{};
            std::swprintf(message, std::size(message), L"%hs picked up a skill.", member.name[0] ? member.name : "Crew");
            LogMessage(message);
        }
    }
}

void UseShipStation(size_t stationIndex, int crewIndex)
{
    if (stationIndex >= g_game.shipStations.size())
    {
        return;
    }

    ShipStation& station = g_game.shipStations[stationIndex];
    if (station.cooldown > 0.0f)
    {
        return;
    }

    CrewMember* member = nullptr;
    if (crewIndex >= 0 && crewIndex < ActiveCrewCount())
    {
        member = &g_game.crewMembers[static_cast<size_t>(crewIndex)];
    }

    switch (station.kind)
    {
    case ShipStationKind::StorageChest:
        if (!member)
        {
            g_game.storageChestOpen = true;
            g_game.activeStorageChestId = station.stableId;
            g_game.inventoryOpen = true;
            g_game.inventoryTab = kInventoryTabItems;
            g_game.inventorySelectionReady = false;
            if (g_renderer.hwnd) CaptureMouse(g_renderer.hwnd, false);
            LogMessage(L"Storage chest opened.");
            PlayUiSfx(UiSfxCue::Open);
        }
        return;
    case ShipStationKind::FoodBarrel:
        if(ApplyShipLifeService(station.kind,member?crewIndex:-1))station.cooldown=.7f;
        break;
    case ShipStationKind::RumBarrel:
        if (g_game.ship.rum > 0)
        {
            --g_game.ship.rum;
            if (member)
            {
                member->morale = Clamp01(member->morale + 0.34f);
            }
            else
            {
                g_game.playerMorale = Clamp01(g_game.playerMorale + 0.25f);
            }
            station.cooldown = 1.0f;
        }
        break;
    case ShipStationKind::FishingRod:
        if (PartySkillLevel(SkillKind::Fishing) <= 0)
        {
            LogMessage(L"Need fishing skill to use this station.");
            return;
        }
        g_game.ship.fish += 1 + FishingYieldBonus();
        if (member)
        {
            member->morale = Clamp01(member->morale + 0.03f);
        }
        station.cooldown = FishingCooldownSeconds();
        break;
    case ShipStationKind::Hammock:
        if(ApplyShipLifeService(station.kind,member?crewIndex:-1))station.cooldown=1.4f;
        break;
    case ShipStationKind::Galley:
        if(ApplyShipLifeService(station.kind,member?crewIndex:-1))station.cooldown=1.6f;
        break;
    case ShipStationKind::WashTub:
        if (g_game.ship.cleanliness < 0.995f)
        {
            g_game.ship.cleanliness = Clamp01(g_game.ship.cleanliness + (member ? 0.075f : 0.12f));
            if (member)
            {
                member->fatigue = Clamp01(member->fatigue + 0.025f);
                member->morale = Clamp01(member->morale + 0.025f);
            }
            else
            {
                SpendPlayerStamina(0.06f);
                g_game.playerMorale = Clamp01(g_game.playerMorale + 0.03f);
            }
            station.cooldown = 1.2f;
        }
        break;
    case ShipStationKind::MedicineChest:
    {
        bool used = false;
        if (!member && g_game.playerHealth < g_game.playerMaxHealth)
        {
            g_game.playerHealth = std::min(g_game.playerMaxHealth, g_game.playerHealth + 10);
            used = true;
        }
        else
        {
            const int patientIndex = FindMostInjuredCrewAboard();
            if (patientIndex >= 0)
            {
                CrewMember& patient = g_game.crewMembers[static_cast<size_t>(patientIndex)];
                const int careSkill = member
                    ? std::max(CrewSkillLevel(*member, SkillKind::FirstAid), CrewSkillLevel(*member, SkillKind::Medicine))
                    : PartySkillLevel(SkillKind::Medicine);
                patient.health = std::min(patient.maxHealth, patient.health + 2 + std::max(0, careSkill) / 2);
                if (member)
                {
                    member->morale = Clamp01(member->morale + 0.02f);
                }
                used = true;
            }
        }
        if (used)
        {
            station.cooldown = 0.9f;
        }
        break;
    }
    case ShipStationKind::RepairCrate:
    {
        if (g_game.ship.hull >= MaxHull())
        {
            if (!member)
            {
                LogMessage(L"Hull is already sound.");
            }
            break;
        }

        const XMFLOAT3 stationPosition = ShipStationScenePosition(station);
        int repairSpotIndex = NearestHullDamageSpot(stationPosition, 5.5f);
        if (repairSpotIndex < 0 && ActiveHullDamageSpotCount() > 0)
        {
            repairSpotIndex = 0;
        }

        const int repairSkill = member
            ? std::max(1, CrewSkillLevel(*member, SkillKind::Repair) + 1)
            : std::max(1, PlayerSkillLevel(SkillKind::Repair) + 1);
        const XMFLOAT3 repairPosition = repairSpotIndex >= 0
            ? HullDamageSpotScenePosition(repairSpotIndex)
            : stationPosition;
        CompleteHullRepair(repairSkill, repairPosition, member == nullptr);
        if (member)
        {
            member->fatigue = Clamp01(member->fatigue + 0.025f);
            member->morale = Clamp01(member->morale + 0.018f);
        }
        station.cooldown = member ? 3.0f : 1.8f;
        break;
    }
    case ShipStationKind::Cannon:
        if (!member) EnterPlayerCannon(stationIndex);
        break;
    case ShipStationKind::Anchor:
        if (g_game.shipAnchorDeployed || g_game.shipAnchorDrop > 0.45f)
        {
            g_game.shipAnchorDeployed = false;
            g_game.shipAnchorDrop = 0.0f;
            LogMessage(L"Anchor raised.");
        }
        else
        {
            g_game.shipAnchorDrop = 1.0f;
            g_game.shipAnchorDeployed = true;
            LogMessage(L"Anchor dropped. Ship holding position.");
        }
        station.cooldown = 0.9f;
        break;
    default:
        break;
    }
}

int FindNearestHullRepairSpot(const XMFLOAT3& crewPos)
{
    (void)crewPos;
    return -1;
}

int CrewCookingSkill(const CrewMember& member)
{
    return CrewSkillLevel(member, SkillKind::Medicine);
}

int CrewCareSkill(const CrewMember& member)
{
    return std::max(CrewSkillLevel(member, SkillKind::FirstAid), CrewSkillLevel(member, SkillKind::Medicine));
}

bool CrewCanFish(const CrewMember& member)
{
    return CrewSkillLevel(member, SkillKind::Fishing) > 0 || PartySkillLevel(SkillKind::Fishing) > 0;
}

bool HasInjuredCrewAboard()
{
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.aboardShip && member.health > 0 && member.health < member.maxHealth)
        {
            return true;
        }
    }
    return false;
}

void ApplyCrewNeedsDamage(
    int crewIndex,
    int damage,
    const XMFLOAT3& deckPosition,
    int minimumHealth = 0)
{
    if (crewIndex < 0 || crewIndex >= ActiveCrewCount() || damage <= 0) return;
    CrewMember& member = g_game.crewMembers[static_cast<size_t>(crewIndex)];
    for (size_t unitIndex = 0; unitIndex < g_game.footUnits.size(); ++unitIndex)
    {
        FootUnit& unit = g_game.footUnits[unitIndex];
        if (unit.team == UnitTeam::Ally && unit.crewIndex == crewIndex && unit.crewLifeState != CrewCombatLifeState::Dead)
        {
            const int appliedDamage = std::min(
                damage,
                std::max(0, unit.health - minimumHealth));
            if (appliedDamage > 0)
            {
                DamageFootUnit(unitIndex, appliedDamage, unit.position, 0.0f);
            }
            member.health = std::max(0, g_game.footUnits[unitIndex].health);
            return;
        }
    }
    damage = std::min(damage, std::max(0, member.health - minimumHealth));
    if (damage <= 0) return;
    if (member.health > damage)
    {
        member.health -= damage;
        return;
    }
    FootUnit casualty;
    casualty.team = UnitTeam::Ally;
    casualty.kind = FootUnitKind::Pirate;
    casualty.crewIndex = crewIndex;
    casualty.health = std::max(1, member.health);
    casualty.maxHealth = std::max(1, member.maxHealth);
    casualty.hostile = false;
    casualty.dropsLoot = false;
    casualty.position = (IsWorldDeckWalk() || IsShipBattleActive())
        ? ShipVisualLocalToWorld(deckPosition, g_game.shipPosition, g_game.shipYaw)
        : deckPosition;
    casualty.commandPosition = casualty.position;
    member.health = casualty.health;
    g_game.footUnits.push_back(casualty);
    DamageFootUnit(g_game.footUnits.size() - 1, damage, casualty.position, 0.0f);
}

void UpdateCrewNeedsAndJobs(float dt)
{
    for (ShipStation& station : g_game.shipStations)
    {
        station.cooldown = std::max(0.0f, station.cooldown - dt);
    }

    int foodCare = 0;
    int cleaningCare = 0;
    int living = 0;
    float moraleSum = 0.0f;
    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (!member.returningToShip)
        {
            continue;
        }

        member.returnTimer = std::max(0.0f, member.returnTimer - dt);
        if (member.returnTimer > 0.0f)
        {
            continue;
        }

        member.returningToShip = false;
        member.aboardShip = true;
        member.returnTimer = 0.0f;
        member.deckMoveAnim = 0.0f;
        member.deckYaw = 0.0f;
        member.deckMoving = false;
        member.workTimer = 0.0f;
        member.needTimer = 0.0f;
        g_game.deckCrewPositions[static_cast<size_t>(i)] = {0.0f, DeckGroundY(), 3.3f};
        g_game.deckCrewAreas[static_cast<size_t>(i)] = ShipArea::Deck;
    }

    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (!member.aboardShip || (IsShipBattleActive() && HasAliveAllyFootUnitForCrew(i)))
        {
            continue;
        }
        if (member.health > 0)
        {
            if (member.workPriority == CrewWorkPriority::Cooking)
            {
                foodCare += 2;
            }
            else if (member.workPriority == CrewWorkPriority::Auto && CrewCookingSkill(member) > 0)
            {
                ++foodCare;
            }

            if (member.workPriority == CrewWorkPriority::Cleaning)
            {
                cleaningCare += 2;
            }
            else if (member.workPriority == CrewWorkPriority::Auto && CrewCareSkill(member) > 0)
            {
                ++cleaningCare;
            }
        }
    }

    const float hungerRate = std::max(0.0020f, 0.0055f - static_cast<float>(std::min(foodCare, 5)) * 0.00045f);
    const float cleanlinessDecay = (0.00022f + static_cast<float>(crewCount) * 0.000035f) * dt;
    const float cleaningRecovery = static_cast<float>(std::min(cleaningCare, 5)) * 0.00055f * dt;
    g_game.ship.cleanliness = Clamp01(g_game.ship.cleanliness - cleanlinessDecay + cleaningRecovery);
    const float dirtyMoralePenalty = g_game.ship.cleanliness < 0.35f
        ? (0.35f - g_game.ship.cleanliness) * 0.018f
        : 0.0f;
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        XMFLOAT3& crewPos = g_game.deckCrewPositions[static_cast<size_t>(i)];
        ShipArea& crewArea = g_game.deckCrewAreas[static_cast<size_t>(i)];
        if (!member.deckClimbingLadder)
        {
            crewPos.y = ShipAreaGroundY(crewArea);
        }
        member.deckMoving = false;
        if (member.health <= 0)
        {
            MoveDeckActorToward(crewPos, {0.0f, ShipAreaGroundY(crewArea), 3.3f}, 1.0f, dt);
            continue;
        }

        const float fatigueRate = IsShipBattleActive() ? 0.0012f : 0.00045f;
        member.fatigue = Clamp01(member.fatigue + fatigueRate * dt);
        member.hunger = std::max(0.0f, member.hunger - hungerRate * dt);
        member.morale = Clamp01(member.morale - ((member.hunger < 0.25f ? 0.012f : 0.002f) + dirtyMoralePenalty) * dt + static_cast<float>(std::min(cleaningCare, 5)) * 0.0006f * dt);
        member.needTimer += dt;
        if (member.needTimer > 3.0f)
        {
            member.needTimer = 0.0f;
            if (CrewIsStarving(member))
            {
                ApplyCrewNeedsDamage(i, 1, crewPos, 1);
            }
            if (g_game.ship.cleanliness < 0.14f &&
                RandomFromPosition(crewPos, g_game.timeSeconds + static_cast<float>(i) * 3.73f) < 0.030f)
            {
                ApplyCrewNeedsDamage(i, 1, crewPos, 1);
            }
        }

        if (FootUnit* deployedUnit = FindAllyForCrew(i))
        {
            deployedUnit->health = std::min(deployedUnit->health, member.health);
            if (member.health <= 0)
            {
                deployedUnit->health = 0;
            }
        }
        if (IsShipBattleActive() && HasAliveAllyFootUnitForCrew(i))
        {
            continue;
        }

        int stationIndex = -1;
        int repairSpotIndex = -1;
        ShipArea targetArea = crewArea;
        const bool followingCaptainOnDeck = IsCrewFollowing() && IsShipDeckInteraction();
        const int repairSkill = CrewSkillLevel(member, SkillKind::Repair);
        const bool repairCrateAvailable = CountShipStations(ShipStationKind::RepairCrate) > 0;
        const bool canRepairHull = repairSkill > 0 ||
            (member.workPriority == CrewWorkPriority::Repair && repairCrateAvailable);
        const int effectiveRepairSkill = canRepairHull
            ? std::max(1, repairSkill + (repairCrateAvailable ? 1 : 0))
            : 0;
        if (!followingCaptainOnDeck && member.hunger < 0.45f && g_game.ship.food > 0)
        {
            stationIndex = FindNearestStation(ShipStationKind::FoodBarrel, crewPos);
        }
        else if (!followingCaptainOnDeck && member.morale < 0.36f && g_game.ship.rum > 0)
        {
            stationIndex = FindNearestStation(ShipStationKind::RumBarrel, crewPos);
        }
        else if (!followingCaptainOnDeck && member.fatigue > 0.62f)
        {
            stationIndex = FindNearestStation(ShipStationKind::Hammock, crewPos);
        }
        else if (!followingCaptainOnDeck)
        {
            switch (member.workPriority)
            {
            case CrewWorkPriority::Cannon:
                stationIndex = IsShipBattleActive()
                    ? FindNearestCannonStation(g_game.selectedBroadsideSide, crewPos)
                    : FindNearestStation(ShipStationKind::Cannon, crewPos);
                break;
            case CrewWorkPriority::Cooking:
                stationIndex = FindNearestStation(ShipStationKind::Galley, crewPos);
                if (stationIndex < 0)
                {
                    stationIndex = FindNearestStation(ShipStationKind::FoodBarrel, crewPos);
                }
                break;
            case CrewWorkPriority::Fishing:
                stationIndex = CrewCanFish(member) ? FindNearestStation(ShipStationKind::FishingRod, crewPos) : -1;
                break;
            case CrewWorkPriority::Repair:
                if (canRepairHull)
                {
                    repairSpotIndex = FindNearestHullRepairSpot(crewPos);
                }
                break;
            case CrewWorkPriority::Care:
                if (HasInjuredCrewAboard() && CrewCareSkill(member) > 0)
                {
                    stationIndex = FindNearestStation(ShipStationKind::MedicineChest, crewPos);
                }
                break;
            case CrewWorkPriority::Cleaning:
                if (g_game.ship.cleanliness < 0.96f)
                {
                    stationIndex = FindNearestStation(ShipStationKind::WashTub, crewPos);
                }
                break;
            case CrewWorkPriority::Watch:
                break;
            case CrewWorkPriority::Auto:
                if (IsShipBattleActive())
                {
                    stationIndex = FindNearestCannonStation(g_game.selectedBroadsideSide, crewPos);
                }
                else if (repairSkill > 0)
                {
                    repairSpotIndex = FindNearestHullRepairSpot(crewPos);
                }
                if (repairSpotIndex < 0 && stationIndex < 0 && g_game.ship.fish > 0 && CrewCookingSkill(member) > 0)
                {
                    stationIndex = FindNearestStation(ShipStationKind::Galley, crewPos);
                    if (stationIndex < 0)
                    {
                        stationIndex = FindNearestStation(ShipStationKind::FoodBarrel, crewPos);
                    }
                }
                if (repairSpotIndex < 0 && stationIndex < 0 && HasInjuredCrewAboard() && CrewCareSkill(member) > 0)
                {
                    stationIndex = FindNearestStation(ShipStationKind::MedicineChest, crewPos);
                }
                if (repairSpotIndex < 0 && stationIndex < 0 && g_game.ship.cleanliness < 0.72f)
                {
                    stationIndex = FindNearestStation(ShipStationKind::WashTub, crewPos);
                }
                if (repairSpotIndex < 0 && stationIndex < 0 && CrewCanFish(member))
                {
                    stationIndex = FindNearestStation(ShipStationKind::FishingRod, crewPos);
                }
                break;
            default: stationIndex = -1; break;
            }
        }

        XMFLOAT3 target{
            g_game.scene == SceneKind::ShipDeck ? g_game.captainPosition.x + (i % 2 == 0 ? -0.8f : 0.8f) : static_cast<float>(i % 2 == 0 ? -1.2f : 1.2f),
            ShipAreaGroundY(crewArea),
            g_game.scene == SceneKind::ShipDeck ? g_game.captainPosition.z + 1.1f + static_cast<float>(i / 2) * 0.35f : 2.6f - static_cast<float>(i / 2) * 0.45f};
        if (IsShipBattleActive())
        {
            targetArea = ShipArea::Deck;
            target = {
                -1.7f + static_cast<float>(i % 4) * 1.12f,
                DeckGroundY(),
                -3.15f + static_cast<float>(i / 4) * 0.95f};
        }
        if (followingCaptainOnDeck)
        {
            if (g_game.scene == SceneKind::ShipDeck)
            {
                targetArea = g_game.shipArea;
                target = {
                    g_game.captainPosition.x + (i % 2 == 0 ? -0.8f : 0.8f),
                    ShipAreaGroundY(targetArea),
                    g_game.captainPosition.z + 1.1f + static_cast<float>(i / 2) * 0.35f};
            }
            else
            {
                targetArea = ShipArea::Deck;
                XMFLOAT3 localCaptain = ShipVisualWorldToLocal(
                    g_game.captainPosition,
                    g_game.shipPosition,
                    g_game.shipYaw);
                target = {
                    localCaptain.x + (i % 2 == 0 ? -0.8f : 0.8f),
                    DeckGroundY(),
                    localCaptain.z + 1.1f + static_cast<float>(i / 2) * 0.35f};
            }
        }
        if (repairSpotIndex >= 0)
        {
            targetArea = ShipArea::Deck;
        }
        else if (stationIndex >= 0)
        {
            targetArea = g_game.shipStations[static_cast<size_t>(stationIndex)].area;
        }

        if (targetArea != crewArea)
        {
            const float crewSpeed = (member.deckClimbingLadder ? 1.0f : kCharacterGroundMoveScale) * (1.55f + member.morale * 0.7f) * (1.0f - member.fatigue * 0.32f) * CrewSpeedBonus(member);
            const XMFLOAT3 ladderEntry = crewArea == ShipArea::Deck ? ShipLadderTopPosition() : ShipLadderBottomPosition();
            if (!member.deckClimbingLadder)
            {
                target = ladderEntry;
                if (Length2D(crewPos, target) > 0.12f)
                {
                    member.deckYaw = std::atan2(target.x - crewPos.x, target.z - crewPos.z);
                }
                member.deckMoving = MoveDeckActorToward(crewPos, target, crewSpeed, dt);
                if (Length2D(crewPos, target) < 0.36f)
                {
                    member.deckClimbingLadder = true;
                    member.deckLadderTargetArea = targetArea;
                    crewPos.y = ladderEntry.y;
                    member.workTimer = 0.0f;
                }
            }
            else
            {
                const XMFLOAT3 ladderExit = member.deckLadderTargetArea == ShipArea::Deck ? ShipLadderTopPosition() : ShipLadderBottomPosition();
                const float dy = ladderExit.y - crewPos.y;
                const float step = std::min(std::abs(dy), crewSpeed * 0.92f * dt);
                crewPos.y += dy < 0.0f ? -step : step;
                member.deckYaw = dy < 0.0f ? kPi : 0.0f;
                member.deckMoving = step > 0.001f;
                if (std::abs(ladderExit.y - crewPos.y) < 0.025f)
                {
                    crewArea = member.deckLadderTargetArea;
                    member.deckClimbingLadder = false;
                    crewPos.y = ShipAreaGroundY(crewArea);
                    member.workTimer = 0.0f;
                }
            }
            if (member.deckMoving)
            {
                member.deckMoveAnim += dt * crewSpeed * 5.0f;
            }
            ++living;
            moraleSum += member.morale;
            continue;
        }
        if (member.deckClimbingLadder)
        {
            member.deckClimbingLadder = false;
            crewPos.y = ShipAreaGroundY(crewArea);
        }

        if (repairSpotIndex >= 0)
        {
            target = HullDamageSpotLocal(repairSpotIndex);
        }
        else if (stationIndex >= 0)
        {
            target = g_game.shipStations[static_cast<size_t>(stationIndex)].position;
        }

        const float crewSpeed = kCharacterGroundMoveScale * (1.55f + member.morale * 0.7f) * (1.0f - member.fatigue * 0.32f) * CrewSpeedBonus(member);
        if (Length2D(crewPos, target) > 0.08f)
        {
            member.deckYaw = std::atan2(target.x - crewPos.x, target.z - crewPos.z);
        }
        member.deckMoving = MoveDeckActorToward(crewPos, target, crewSpeed, dt);
        if (member.deckMoving)
        {
            member.deckMoveAnim += dt * crewSpeed * 5.0f;
        }
        member.workTimer += dt * (CrewIsHungry(member) ? 0.72f : 1.0f);
        if (repairSpotIndex >= 0 && Length2D(crewPos, target) < 1.08f && member.workTimer > RepairActionSeconds(effectiveRepairSkill))
        {
            member.workTimer = 0.0f;
            CompleteHullRepair(effectiveRepairSkill, HullDamageSpotScenePosition(repairSpotIndex), false);
            member.morale = Clamp01(member.morale + 0.025f);
            member.fatigue = Clamp01(member.fatigue + 0.018f);
        }
        else if (stationIndex >= 0 && Length2D(crewPos, target) < 1.08f && member.workTimer > 1.0f)
        {
            member.workTimer = 0.0f;
            UseShipStation(static_cast<size_t>(stationIndex), i);
        }

        if (stationIndex >= 0 &&
            g_game.shipStations[static_cast<size_t>(stationIndex)].kind != ShipStationKind::Galley &&
            (member.workPriority == CrewWorkPriority::Cooking ||
                (member.workPriority == CrewWorkPriority::Auto && CrewCookingSkill(member) > 0)) &&
            g_game.ship.fish > 0 &&
            member.workTimer > 1.8f)
        {
            --g_game.ship.fish;
            ++g_game.ship.food;
            member.fatigue = Clamp01(member.fatigue + 0.02f);
            member.workTimer = 0.0f;
        }
        else if ((member.workPriority == CrewWorkPriority::Care ||
                (member.workPriority == CrewWorkPriority::Auto && HasInjuredCrewAboard() && CrewCareSkill(member) > 0)) &&
            member.workTimer > 2.0f)
        {
            for (int j = 0; j < crewCount; ++j)
            {
                CrewMember& patient = g_game.crewMembers[static_cast<size_t>(j)];
                if (patient.health > 0 && patient.health < patient.maxHealth)
                {
                    patient.health = std::min(patient.maxHealth, patient.health + 1);
                    break;
                }
            }
            member.workTimer = 0.0f;
        }

        ++living;
        moraleSum += member.morale;
    }

    if (living > 0)
    {
        g_game.crew.morale = std::clamp(static_cast<int>((moraleSum / static_cast<float>(living)) * 10.0f + 0.5f), 0, 10);
    }
}

float Dot3D(const XMFLOAT3& a, const XMFLOAT3& b);

void SpawnMaterialExplosion(
    const XMFLOAT3& position,
    float burstDuration,
    float radius,
    float yaw,
    ExplosionStyle style,
    const XMFLOAT3& surfaceNormal = {0.0f, 0.0f, 0.0f});

float ExplosionCameraLateralBias(const XMFLOAT3& position)
{
    const XMFLOAT3 right = ShipRight(g_game.camera.yaw);
    const XMFLOAT3 delta = Sub3D(position, g_game.camera.position);
    const float distance = std::max(Length3D(delta), 0.001f);
    return std::clamp(Dot3D(delta, right) / distance, -1.0f, 1.0f);
}

void TriggerCameraImpulse(
    CameraImpulseKind kind,
    float amplitude,
    float frequency,
    float duration,
    float lateralBias)
{
    PirateCameraImpulse::Trigger(g_game.cameraImpulse, kind, amplitude, frequency, duration, lateralBias);
}

void DetonateExplosiveArrow(const FootShot& shot, const XMFLOAT3& surfaceNormal = {0.0f, 1.0f, 0.0f})
{
    constexpr float radius = 2.35f;
    const int blastDamage = std::max(12, static_cast<int>(std::round(static_cast<float>(shot.damage) * 0.72f)));
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        FootUnit& unit = g_game.footUnits[i];
        if (!unit.alive || !AreEnemies(shot.team, unit.team)) continue;
        const float distance = Length2D(shot.position, unit.position);
        if (distance > radius + 0.38f) continue;
        const float falloff = 1.0f - Clamp01(distance / radius);
        const int damage = std::max(5, static_cast<int>(std::round(blastDamage * (0.38f + falloff * 0.62f))));
        DamageFootUnit(i, damage, shot.position, 3.0f + falloff * 2.0f, false, true);
    }
    if (IsShipBattleActive()) DamageEnemyShipHull(std::max(4, blastDamage / 4), shot.position, radius);
    SpawnMaterialExplosion(shot.position, 1.52f, radius, std::atan2(shot.velocity.x, shot.velocity.z), ExplosionStyle::HighExplosive, surfaceNormal);
}

void UpdateFootShots(float dt)
{
    for (FootShot& shot : g_game.footShots)
    {
        const XMFLOAT3 previousPosition = shot.position;
        shot.previousPosition = previousPosition;
        shot.age += dt;
        shot.position.x += shot.velocity.x * dt;
        shot.position.y += shot.velocity.y * dt;
        shot.position.z += shot.velocity.z * dt;
        if (shot.family == RangedWeaponFamily::Bow)
        {
            shot.velocity.y -= 12.5f * dt;
        }
        AgeWeaponTrail(shot.trail, dt);
        const XMFLOAT3 trailColor = shot.team == UnitTeam::Enemy
            ? Color(1.0f, 0.24f, 0.06f)
            : (shot.family == RangedWeaponFamily::Bow ? Color(0.64f, 0.48f, 0.22f) : (shot.family == RangedWeaponFamily::DragonGun ? Color(1.0f, 0.34f, 0.08f) : Color(1.0f, 0.88f, 0.34f)));
        const float trailWidth = shot.family == RangedWeaponFamily::Bow
            ? 0.016f
            : (shot.family == RangedWeaponFamily::DragonGun
            ? 0.070f
            : (shot.family == RangedWeaponFamily::Musket ? 0.035f : 0.026f));
        CaptureProjectileRibbon(
            shot.trail,
            previousPosition,
            shot.position,
            shot.velocity,
            WeaponTrailKind::Bullet,
            trailColor,
            trailWidth,
            shot.family == RangedWeaponFamily::DragonGun ? 0.22f : 0.11f,
            shot.critical ? 1.45f : (shot.family == RangedWeaponFamily::DragonGun ? 1.35f : 0.92f));
        const float shotLifetime = shot.family == RangedWeaponFamily::Bow ? 4.0f : 2.4f;
        if (shot.age > shotLifetime)
        {
            if (shot.explosiveArrow) DetonateExplosiveArrow(shot);
            DetachFinishedTrail(shot.trail);
            continue;
        }

        XMFLOAT3 impact{};
        if (shot.team == UnitTeam::Player &&
            TryBreakSceneBarrelWithShot(previousPosition, shot.position))
        {
            if (shot.explosiveArrow) DetonateExplosiveArrow(shot);
            DetachFinishedTrail(shot.trail);
            shot.age = 99.0f;
            continue;
        }
        if (SceneSegmentHitsSolid(previousPosition, shot.position, 0.055f, &impact))
        {
            if (shot.trail.sampleCount > 0)
            {
                WeaponTrailSample& endSample = WeaponTrailSampleAt(shot.trail, shot.trail.sampleCount - 1);
                const XMFLOAT3 correction{
                    impact.x - shot.position.x,
                    impact.y - shot.position.y,
                    impact.z - shot.position.z};
                endSample.rootPosition.x += correction.x;
                endSample.rootPosition.y += correction.y;
                endSample.rootPosition.z += correction.z;
                endSample.tipPosition.x += correction.x;
                endSample.tipPosition.y += correction.y;
                endSample.tipPosition.z += correction.z;
            }
            shot.position = impact;
            if (shot.explosiveArrow)
            {
                const XMFLOAT3 impactNormal = Normalize3D(Scale3D(shot.velocity, -1.0f), {0.0f, 1.0f, 0.0f});
                DetonateExplosiveArrow(shot, impactNormal);
            }
            DetachFinishedTrail(shot.trail);
            const bool woodImpact = g_game.scene == SceneKind::ShipDeck || IsWorldDeckWalk() || IsShipBattleActive();
            const XMFLOAT3 primary = shot.team == UnitTeam::Enemy
                ? Color(0.82f, 0.12f, 0.06f)
                : (shot.family == RangedWeaponFamily::Bow
                    ? (woodImpact ? Color(0.62f, 0.38f, 0.12f) : Color(0.66f, 0.66f, 0.58f))
                    : (woodImpact ? Color(1.0f, 0.66f, 0.18f) : Color(0.72f, 0.70f, 0.64f)));
            const XMFLOAT3 debris = woodImpact ? Color(0.46f, 0.22f, 0.07f) : Color(0.34f, 0.32f, 0.28f);
            HitEffect impactEffect{impact, primary, 0.0f, shot.family == RangedWeaponFamily::Bow ? 0.14f : 0.22f, shot.family == RangedWeaponFamily::Bow ? 0.58f : (shot.family == RangedWeaponFamily::DragonGun ? 1.50f : (shot.family == RangedWeaponFamily::Musket ? 1.20f : 1.05f))};
            impactEffect.style = HitEffectStyle::RangedImpact;
            impactEffect.yaw = std::atan2(shot.velocity.x, shot.velocity.z);
            g_game.effects.push_back(impactEffect);
            g_game.effects.push_back({impact, debris, 0.0f, 0.38f, 0.62f});
            shot.age = 99.0f;
            continue;
        }

        if (!PirateControlledCreature::OwnsPlayer() && AreEnemies(shot.team, UnitTeam::Player) &&
            g_game.playerHealth > 0 &&
            Length2D(shot.position, g_game.captainPosition) < 0.75f &&
            std::abs(shot.position.y - (g_game.captainPosition.y + 0.48f)) < 0.86f)
        {
            DamagePlayer(shot.damage, previousPosition, shot.knockback, false, true);
            DetachFinishedTrail(shot.trail);
            HitEffect impactEffect{shot.position, shot.team == UnitTeam::Enemy ? Color(1.0f, 0.24f, 0.08f) : Color(1.0f, 0.72f, 0.20f), 0.0f, 0.18f, shot.family == RangedWeaponFamily::DragonGun ? 1.45f : 1.0f};
            impactEffect.style = HitEffectStyle::RangedImpact;
            impactEffect.yaw = std::atan2(shot.velocity.x, shot.velocity.z);
            g_game.effects.push_back(impactEffect);
            shot.age = 99.0f;
            continue;
        }

        for (size_t i = 0; i < g_game.footUnits.size(); ++i)
        {
            const FootUnit& unit = g_game.footUnits[i];
            const float segmentDistance = DistancePointToSegment2D(
                {unit.position.x, unit.position.z},
                {previousPosition.x, previousPosition.z},
                {shot.position.x, shot.position.z});
            const float segmentLengthSq =
                (shot.position.x - previousPosition.x) * (shot.position.x - previousPosition.x) +
                (shot.position.z - previousPosition.z) * (shot.position.z - previousPosition.z);
            const float segmentT = segmentLengthSq > 0.00001f
                ? std::clamp(
                    ((unit.position.x - previousPosition.x) * (shot.position.x - previousPosition.x) +
                     (unit.position.z - previousPosition.z) * (shot.position.z - previousPosition.z)) / segmentLengthSq,
                    0.0f,
                    1.0f)
                : 1.0f;
            const float segmentY = previousPosition.y + (shot.position.y - previousPosition.y) * segmentT;
            if (unit.alive &&
                AreEnemies(shot.team, unit.team) &&
                segmentDistance < 0.75f &&
                std::abs(segmentY - (unit.position.y + 0.48f)) < 0.86f)
            {
                DamageFootUnit(i, shot.damage, previousPosition, shot.knockback, shot.critical, true);
                if (shot.explosiveArrow) DetonateExplosiveArrow(shot);
                DetachFinishedTrail(shot.trail);
                if (shot.team == UnitTeam::Player)
                {
                    WeaponSkillProgress& progress = PlayerWeaponSkill(shot.playerSkill);
                    if (progress.level > 0)
                    {
                        ++progress.successfulActions;
                        GainWeaponSkillExperience(
                            shot.playerSkill,
                            shot.playerAction == PlayerRangedAction::Normal ? 0.70f : 3.0f);
                    }
                }
                const XMFLOAT3 hitColor = shot.family == RangedWeaponFamily::Bow ? Color(0.72f, 0.50f, 0.20f) : Color(1.0f, 0.68f, 0.18f);
                HitEffect impactEffect{shot.position, hitColor, 0.0f, shot.family == RangedWeaponFamily::Bow ? 0.14f : 0.18f, shot.family == RangedWeaponFamily::Bow ? 0.72f : (shot.family == RangedWeaponFamily::DragonGun ? 1.55f : (shot.family == RangedWeaponFamily::Musket ? 1.22f : 1.0f))};
                impactEffect.style = HitEffectStyle::RangedImpact;
                impactEffect.yaw = std::atan2(shot.velocity.x, shot.velocity.z);
                g_game.effects.push_back(impactEffect);
                shot.age = 99.0f;
                break;
            }
        }
    }

    g_game.footShots.erase(
        std::remove_if(
            g_game.footShots.begin(),
            g_game.footShots.end(),
            [](const FootShot& shot)
            {
                return shot.age >= (shot.family == RangedWeaponFamily::Bow ? 4.0f : 2.4f);
}),
        g_game.footShots.end());
}

enum class TrollSpecialState
{
    None = 0,
    Roar,
    GroundSlam,
    Sweep,
    Grab,
    ThrowRock
};

bool IsTrollBerserk(const FootUnit& troll)
{
    return troll.kind == FootUnitKind::Troll &&
        troll.health > 0 &&
        static_cast<float>(troll.health) <= static_cast<float>(std::max(1, troll.maxHealth)) * 0.30f;
}

float TrollSpeedScale(const FootUnit& troll)
{
    return IsTrollBerserk(troll) ? 1.34f : 1.0f;
}

float TrollDamageScale(const FootUnit& troll)
{
    return IsTrollBerserk(troll) ? 1.22f : 1.0f;
}

bool IsPointInForwardArc(const XMFLOAT3& origin, float yaw, const XMFLOAT3& target, float range, float arcRadians, float targetRadius = 0.38f)
{
    if (LengthSq2D(origin, target) > (range + targetRadius) * (range + targetRadius))
    {
        return false;
    }

    const XMFLOAT3 local = WorldDirectionToShipLocal({target.x - origin.x, 0.0f, target.z - origin.z}, yaw);
    if (local.z < -targetRadius)
    {
        return false;
    }

    const float distance = std::sqrt(std::max(0.0001f, local.x * local.x + local.z * local.z));
    if (distance <= targetRadius + 0.18f)
    {
        return true;
    }
    const float halfArc = std::clamp(arcRadians * 0.5f, 0.05f, kPi);
    return local.z / distance >= std::cos(halfArc);
}

void ApplyTrollControlToPlayer(float lockSeconds, float slowSeconds = 0.0f)
{
    g_game.playerControlLockTimer = std::max(g_game.playerControlLockTimer, lockSeconds);
    g_game.playerSlowTimer = std::max(g_game.playerSlowTimer, slowSeconds);
    ClearPlayerMeleeAction();
}

void ApplyTrollControlToFootUnit(FootUnit& target, float lockSeconds, float slowSeconds = 0.0f)
{
    target.statusTimer = std::max(target.statusTimer, lockSeconds);
    target.slowTimer = std::max(target.slowTimer, slowSeconds);
    target.meleeCooldown = std::max(target.meleeCooldown, lockSeconds);
    target.reload = std::max(target.reload, lockSeconds);
    target.knockbackVelocity = {0.0f, 0.0f, 0.0f};
}

void DamageTrollTarget(FootUnit& troll, int target, int damage, float knockback, float lockSeconds = 0.0f, float slowSeconds = 0.0f, bool unblockable = false)
{
    const int scaledDamage = std::max(1, static_cast<int>(std::round(static_cast<float>(damage) * TrollDamageScale(troll))));
    if (target == -2)
    {
        DamagePlayer(scaledDamage, troll.position, knockback, unblockable);
        if (lockSeconds > 0.0f || slowSeconds > 0.0f)
        {
            ApplyTrollControlToPlayer(lockSeconds, slowSeconds);
        }
    }
    else if (target >= 0 && target < static_cast<int>(g_game.footUnits.size()))
    {
        FootUnit& unit = g_game.footUnits[static_cast<size_t>(target)];
        DamageFootUnit(static_cast<size_t>(target), scaledDamage, troll.position, knockback, true);
        if (unit.alive && (lockSeconds > 0.0f || slowSeconds > 0.0f))
        {
            ApplyTrollControlToFootUnit(unit, lockSeconds, slowSeconds);
        }
    }
}

void ApplyTrollAreaControl(FootUnit& troll, float radius, float lockSeconds)
{
    if (g_game.playerHealth > 0 && AreEnemies(troll.team, UnitTeam::Player) && Length2D(troll.position, g_game.captainPosition) <= radius)
    {
        ApplyTrollControlToPlayer(lockSeconds);
        AddKnockback(g_game.playerKnockbackVelocity, g_game.captainPosition, troll.position, 1.2f);
    }

    for (FootUnit& target : g_game.footUnits)
    {
        if (!target.alive || &target == &troll || !AreEnemies(troll.team, target.team) || Length2D(troll.position, target.position) > radius)
        {
            continue;
        }
        ApplyTrollControlToFootUnit(target, lockSeconds);
        AddKnockback(target.knockbackVelocity, target.position, troll.position, 1.1f);
    }
}

void ApplyTrollArcDamage(FootUnit& troll, float range, float arcRadians, int damage, float knockback, float lockSeconds = 0.0f, float slowSeconds = 0.0f, bool unblockable = false)
{
    if (g_game.playerHealth > 0 &&
        AreEnemies(troll.team, UnitTeam::Player) &&
        IsPointInForwardArc(troll.position, troll.yaw, g_game.captainPosition, range, arcRadians, kCaptainCollisionRadius))
    {
        DamageTrollTarget(troll, -2, damage, knockback, lockSeconds, slowSeconds, unblockable);
    }

    for (int i = 0; i < static_cast<int>(g_game.footUnits.size()); ++i)
    {
        FootUnit& target = g_game.footUnits[static_cast<size_t>(i)];
        if (!target.alive || &target == &troll || !AreEnemies(troll.team, target.team))
        {
            continue;
        }
        if (IsPointInForwardArc(troll.position, troll.yaw, target.position, range, arcRadians, 0.38f))
        {
            DamageTrollTarget(troll, i, damage, knockback, lockSeconds, slowSeconds);
        }
    }
}

void ApplyTrollSplashDamage(FootUnit& troll, const XMFLOAT3& center, float radius, int damage, float knockback, float lockSeconds = 0.0f, float slowSeconds = 0.0f, bool unblockable = false)
{
    if (g_game.playerHealth > 0 && AreEnemies(troll.team, UnitTeam::Player) && Length2D(center, g_game.captainPosition) <= radius + kCaptainCollisionRadius)
    {
        DamageTrollTarget(troll, -2, damage, knockback, lockSeconds, slowSeconds, unblockable);
    }

    for (int i = 0; i < static_cast<int>(g_game.footUnits.size()); ++i)
    {
        FootUnit& target = g_game.footUnits[static_cast<size_t>(i)];
        if (!target.alive || &target == &troll || !AreEnemies(troll.team, target.team) || Length2D(center, target.position) > radius + 0.38f)
        {
            continue;
        }
        DamageTrollTarget(troll, i, damage, knockback, lockSeconds, slowSeconds);
    }
}

ExplosionSurfaceKind ExplosionSurfaceAt(const XMFLOAT3& position, XMFLOAT3* outNormal = nullptr)
{
    if (outNormal) *outNormal = {0.0f, 1.0f, 0.0f};
    if (g_game.scene == SceneKind::ActionArena)
    {
        return ExplosionSurfaceKind::Stone;
    }
    if (g_game.scene == SceneKind::ShipDeck || IsInsideWorldShipDeckPosition(position, 0.15f))
    {
        return ExplosionSurfaceKind::Wood;
    }
    const IslandSurfaceQueryDiagnostics surface = QueryIslandSurfaceDown(
        {position.x, position.y + 0.35f, position.z}, 0.10f, position.y + 0.35f,
        IslandSurfaceQueryMask::Solid | IslandSurfaceQueryMask::Walkable);
    if (!surface.hit.hit)
    {
        return g_game.scene == SceneKind::WorldMap ? ExplosionSurfaceKind::Water : ExplosionSurfaceKind::Mud;
    }
    if (g_game.scene == SceneKind::WorldMap && surface.hit.position.y <
        ShipPhysicsWaveHeightAt(position.x, position.z, g_game.timeSeconds) - 0.08f)
        return ExplosionSurfaceKind::Water;
    if (outNormal)
    {
        *outNormal = Normalize3D(surface.hit.normal, {0.0f, 1.0f, 0.0f});
    }
    if (surface.hit.colliderIndex >= 0)
    {
        const SceneCollider& collider = SceneColliderAt(static_cast<size_t>(surface.hit.colliderIndex));
        if (collider.ownShip || collider.landingShip) return ExplosionSurfaceKind::Wood;
    }
    switch (surface.hit.kind)
    {
    case IslandSurfaceKind::Grass: return ExplosionSurfaceKind::Grass;
    case IslandSurfaceKind::Bridge: return ExplosionSurfaceKind::Wood;
    case IslandSurfaceKind::Platform: return ExplosionSurfaceKind::Metal;
    case IslandSurfaceKind::Rock:
    case IslandSurfaceKind::RuinFloor:
    case IslandSurfaceKind::CaveFloor:
    case IslandSurfaceKind::CaveWall:
    case IslandSurfaceKind::CaveCeiling: return ExplosionSurfaceKind::Stone;
    case IslandSurfaceKind::Beach:
    case IslandSurfaceKind::BaseTerrain: return ExplosionSurfaceKind::Mud;
    default: return ExplosionSurfaceKind::Stone;
    }
}

struct ExplosionStyleTuning
{
    float duration;
    float intensity;
    float heat;
    float pressure;
    float smoke;
};

ExplosionStyleTuning ExplosionTuning(ExplosionStyle style)
{
    switch (style)
    {
    case ExplosionStyle::Incendiary: return {8.0f, 0.86f, 1.00f, 0.45f, 0.78f};
    case ExplosionStyle::Electrical: return {4.2f, 1.05f, 0.08f, 0.72f, 0.34f};
    case ExplosionStyle::BlackPowder: return {8.0f, 1.12f, 0.76f, 0.92f, 1.00f};
    case ExplosionStyle::GroundImpact: return {7.0f, 0.82f, 0.18f, 0.88f, 0.82f};
    case ExplosionStyle::RockImpact: return {7.5f, 0.94f, 0.24f, 0.96f, 0.90f};
    default: return {6.0f, 1.00f, 0.68f, 1.00f, 0.64f};
    }
}

void TrimExplosionParticlePool()
{
    constexpr size_t capacity = 2048;
    if (g_game.explosionParticles.size() > capacity)
        g_game.explosionParticles.erase(g_game.explosionParticles.begin(),
            g_game.explosionParticles.begin() + static_cast<std::vector<ExplosionParticle>::difference_type>(g_game.explosionParticles.size() - capacity));
}

// Battle-only secondary FX budget, authorized for combat frame rate. Main
// blast/crown/muzzle effects and gameplay projectiles use separate systems.
constexpr size_t kNavalSecondaryParticleBudget = 768;
int NavalSecondaryParticleCount(int fullCount)
{
    if (!IsShipBattleActive()) return fullCount;
    const float scale = g_game.explosionParticles.size() >= 320 ? 0.45f : 0.65f;
    return std::max(1,static_cast<int>(std::ceil(fullCount*scale)));
}
bool NavalSecondaryParticleRoom(size_t reservedSlots = 0)
{
    return !IsShipBattleActive() || g_game.explosionParticles.size() + reservedSlots < kNavalSecondaryParticleBudget;
}

// Reserve a small complete near-field group before emitting optional particles.
// Distant/late secondary effects yield first; a fresh nearby primary group is
// never removed just to satisfy another simultaneous group of equal priority.
int ReserveNavalPrimaryParticles(const XMFLOAT3& position, int requested)
{
    if (!IsShipBattleActive()) return 0;
    const XMFLOAT3 eye = ResolveGameplayRenderEyePosition();
    const float distance = Length3D(Sub3D(position, eye));
    if (distance > 80.0f) return 0;
    auto& particles = g_game.explosionParticles;
    while (particles.size() + static_cast<size_t>(requested) > kNavalSecondaryParticleBudget)
    {
        size_t victim = particles.size();
        float bestScore = -1.0f;
        for (size_t i = 0; i < particles.size(); ++i)
        {
            const auto& p = particles[i];
            const float candidateDistance = Length3D(Sub3D(p.position, eye));
            if (p.primaryVisual && p.age < 0.8f && candidateDistance <= distance + 25.0f)
                continue;
            const float life = Clamp01(p.age / std::max(p.lifetime, 0.001f));
            const float score = candidateDistance + life * 60.0f +
                (p.age >= p.lifetime ? 10000.0f : 0.0f) + (!p.primaryVisual ? 200.0f : 0.0f);
            if (score > bestScore) { bestScore = score; victim = i; }
        }
        if (victim == particles.size()) break;
        particles.erase(particles.begin() + static_cast<std::vector<ExplosionParticle>::difference_type>(victim));
    }
    return static_cast<int>(std::min(static_cast<size_t>(requested),
        particles.size() < kNavalSecondaryParticleBudget ? kNavalSecondaryParticleBudget - particles.size() : 0u));
}

// Water bubbles need the complete solid column, including high banks and
// steep terrain. A walkable query limited to wave height misses both.
float ExplosionBubbleSolidHeightAt(const XMFLOAT3& position, float margin)
{
    const auto solid = QueryIslandSurfaceDown(position, std::max(0.025f, margin),
        std::numeric_limits<float>::max(), IslandSurfaceQueryMask::Solid);
    float height = solid.hit.hit ? solid.hit.position.y : -std::numeric_limits<float>::max();
    if (g_game.scene == SceneKind::WorldMap)
    {
        const int island = ActiveWorldTerrainIslandAt(position, std::max(0.025f, margin));
        if (island >= 0)
            height = std::max(height, IslandWorldHeightAt(g_game.islands[static_cast<size_t>(island)],
                position.x, position.z));
    }
    return height;
}

void SpawnExplosionParticles(const ExplosionEffect& explosion)
{
    int primaryRemaining = explosion.surface == ExplosionSurfaceKind::Water && !explosion.secondaryWaterBurst
        ? ReserveNavalPrimaryParticles(explosion.position, 8) : 0;
    if (!NavalSecondaryParticleRoom()) return;
    uint32_t seed = explosion.seed ^ 0xD1B54A35u;
    const ExplosionTiming timing = ExplosionTimingFor(explosion.style);
    const XMFLOAT3 normal = Normalize3D(explosion.surfaceNormal, {0.0f, 1.0f, 0.0f});
    const XMVECTOR n = XMLoadFloat3(&normal);
    const XMVECTOR reference = std::abs(normal.y) < 0.92f ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0);
    XMFLOAT3 tangent{}, bitangent{};
    XMStoreFloat3(&tangent, XMVector3Normalize(XMVector3Cross(reference, n)));
    XMStoreFloat3(&bitangent, XMVector3Cross(n, XMLoadFloat3(&tangent)));
    const auto radialDirection = [&](float angle)
    {
        return Add3D(Scale3D(tangent, std::cos(angle)), Scale3D(bitangent, std::sin(angle)));
    };
    const bool electrical = explosion.style == ExplosionStyle::Electrical;
    const bool incendiary = explosion.style == ExplosionStyle::Incendiary;
    const bool metal = explosion.surface == ExplosionSurfaceKind::Metal;
    const bool wood = explosion.surface == ExplosionSurfaceKind::Wood;
    const bool grass = explosion.surface == ExplosionSurfaceKind::Grass;
    const bool mud = explosion.surface == ExplosionSurfaceKind::Mud;
    const float jetAngle = RandomRange(seed, 0.0f, XM_2PI);
    const auto emit = [&](ExplosionParticle particle, bool primary = false)
    {
        const bool reserved = primary && primaryRemaining > 0;
        if (!NavalSecondaryParticleRoom(reserved ? 0 : primaryRemaining)) return;
        if (reserved) --primaryRemaining;
        particle.primaryVisual = reserved;
        particle.previousPosition = particle.position;
        // Shorten only lingering smoke/mist during naval combat. Their size,
        // density shader and initial impact timing remain unchanged.
        if (IsShipBattleActive() && (particle.kind == ExplosionParticleKind::Smoke ||
            particle.kind == ExplosionParticleKind::SmokeOuter || particle.kind == ExplosionParticleKind::SmokeColumn ||
            particle.kind == ExplosionParticleKind::WaterMist)) particle.lifetime *= 0.8f;
        particle.seed = RandomRange(seed, 0.0f, 97.0f);
        particle.rotation = RandomRange(seed, -XM_PI, XM_PI);
        particle.style = explosion.style;
        g_game.explosionParticles.push_back(particle);
    };

    if (explosion.surface == ExplosionSurfaceKind::Water)
    {
        // Stable ordered slots preserve the six droplets/two wet-mist primary
        // group while optional spray keeps its own direction, size and timing.
        const auto airInput = ExplosionAirSplash::FromExplosion(explosion);
        const int airCount = std::max(8, NavalSecondaryParticleCount(ExplosionAirSplash::InitialCount(airInput)));
        for (int i = 0; i < airCount; ++i)
        {
            const bool primary = i < 8 && primaryRemaining > 0;
            if (!NavalSecondaryParticleRoom(primary ? 0 : primaryRemaining)) continue;
            const auto emission = ExplosionAirSplash::InitialEmission(i, airInput);
            ExplosionParticle particle;
            particle.kind = emission.motion.kind == ExplosionAirSplash::Class::Mist
                ? ExplosionParticleKind::WaterMist : ExplosionParticleKind::WaterDrop;
            particle.surface = ExplosionSurfaceKind::Water;
            particle.style = explosion.style;
            particle.primaryVisual = primary;
            if (primary) --primaryRemaining;
            particle.airSplash = emission.motion;
            particle.position = emission.position;
            particle.previousPosition = particle.position;
            particle.velocity = emission.velocity;
            particle.age = emission.age;
            particle.lifetime = emission.lifetime;
            if (particle.kind == ExplosionParticleKind::WaterDrop)
            {
                const float water = ShipPhysicsWaveHeightAt(particle.position.x, particle.position.z, g_game.timeSeconds);
                const float height = std::isfinite(water) ? particle.position.y - water : 0.0f;
                particle.lifetime = ExplosionAirSplash::FlightLifetime(particle.lifetime, height,
                    emission.velocity.y, emission.gravity, emission.drag, emission.buoyancy);
            }
            if (IsShipBattleActive() && particle.kind == ExplosionParticleKind::WaterMist)
                particle.lifetime *= 0.8f;
            particle.size = emission.size;
            particle.gravity = emission.gravity;
            particle.drag = emission.drag;
            particle.buoyancy = emission.buoyancy;
            particle.rotation = emission.rotation;
            particle.seed = emission.seed;
            particle.impactSound = !explosion.secondaryWaterBurst && i < 3;
            g_game.explosionParticles.push_back(particle);
        }
        // Optional entrained air shares the existing secondary pool. Enumerate
        // each slot once; recovering capacity never creates a delayed emitter.
        const auto bubbleInput = ExplosionWaterBubbles::FromExplosion(explosion);
        const int fullBubbleCount = ExplosionWaterBubbles::Count(bubbleInput);
        const int bubbleCount = fullBubbleCount>0 ? NavalSecondaryParticleCount(fullBubbleCount) : 0;
        for (int i = 0; i < bubbleCount && NavalSecondaryParticleRoom(primaryRemaining); ++i)
        {
            const auto emission = ExplosionWaterBubbles::MakeEmission(i, bubbleInput);
            const float water = ShipPhysicsWaveHeightAt(emission.position.x, emission.position.z, g_game.timeSeconds);
            if (!std::isfinite(water) || emission.position.y + emission.size >= water) continue;
            if (ExplosionBubbleSolidHeightAt(emission.position, emission.size) >=
                emission.position.y - emission.size) continue;
            ExplosionParticle bubble;
            bubble.kind = ExplosionParticleKind::WaterBubble;
            bubble.surface = ExplosionSurfaceKind::Water;
            bubble.style = explosion.style;
            bubble.waterBubble = emission.motion;
            bubble.position = emission.position;
            bubble.previousPosition = bubble.position;
            bubble.velocity = emission.velocity;
            bubble.age = emission.age;
            bubble.lifetime = emission.lifetime;
            bubble.size = emission.size;
            bubble.rotation = emission.rotation;
            bubble.seed = emission.seed;
            g_game.explosionParticles.push_back(bubble);
        }
        TrimExplosionParticlePool();
        return;
    }

    const int debrisCount = NavalSecondaryParticleCount(electrical ? 5 : std::clamp(static_cast<int>(10.0f + explosion.pressure * 12.0f), 10, 24));
    for (int i = 0; i < debrisCount; ++i)
    {
        // Uneven jets, with a few heavy pieces and more fast small fragments.
        const bool heavy = i % 5 == 0;
        const float angle = i % 3 == 0 ? RandomRange(seed, 0.0f, XM_2PI) :
            jetAngle + static_cast<float>(i % 3) * 2.35f + RandomRange(seed, -0.36f, 0.36f);
        const XMFLOAT3 radial = radialDirection(angle);
        ExplosionParticle particle;
        particle.kind = ExplosionParticleKind::Debris;
        particle.surface = grass && i % 3 != 0 ? ExplosionSurfaceKind::Mud : explosion.surface;
        particle.age = -RandomRange(seed, 0.026f, heavy ? 0.09f : 0.18f);
        particle.position = Add3D(explosion.position, Add3D(Scale3D(normal, 0.08f), Scale3D(radial, explosion.radius * RandomRange(seed, 0.01f, 0.10f))));
        const float speed = explosion.radius * RandomRange(seed, heavy ? 0.9f : 1.8f, heavy ? 2.0f : 4.2f);
        particle.velocity = Add3D(Scale3D(radial, speed * explosion.pressure),
            Scale3D(normal, explosion.radius * RandomRange(seed, 0.8f, heavy ? 2.0f : 3.4f)));
        particle.lifetime = RandomRange(seed, 3.2f, 5.8f);
        particle.size = RandomRange(seed, heavy ? 0.48f : 0.14f, heavy ? 0.92f : 0.44f);
        particle.shape = {RandomRange(seed, 0.65f, 1.35f), RandomRange(seed, 0.65f, 1.25f), RandomRange(seed, 0.7f, 1.4f)};
        particle.angularVelocity = RandomRange(seed, -16.0f, 16.0f) * (heavy ? 0.45f : 1.0f);
        particle.gravity = 9.81f;
        particle.drag = grass && particle.surface == ExplosionSurfaceKind::Grass ? 1.8f : RandomRange(seed, 0.12f, 0.45f);
        particle.restitution = metal ? 0.42f : (mud || grass ? 0.08f : (wood ? 0.23f : 0.30f));
        particle.friction = metal ? 0.72f : (mud || grass ? 0.30f : 0.52f);
        particle.impactSound = heavy;
        emit(particle);
    }

    const int sparkCount = NavalSecondaryParticleCount(electrical ? 18 : (metal ? 28 : (mud ? 10 : (incendiary ? 22 : 18))));
    for (int i = 0; i < sparkCount; ++i)
    {
        const XMFLOAT3 radial = radialDirection(jetAngle + RandomRange(seed, 0.0f, XM_2PI));
        ExplosionParticle particle;
        particle.kind = ExplosionParticleKind::Ember;
        particle.surface = explosion.surface;
        particle.age = -RandomRange(seed, 0.012f, 0.095f);
        particle.position = Add3D(explosion.position, Scale3D(normal, RandomRange(seed, 0.10f, 0.25f)));
        particle.velocity = Add3D(Scale3D(radial, explosion.radius * RandomRange(seed, 3.8f, 8.2f)),
            Scale3D(normal, explosion.radius * RandomRange(seed, 0.8f, 3.8f)));
        particle.lifetime = RandomRange(seed, 0.20f, metal ? 0.85f : 0.62f);
        particle.size = explosion.radius * RandomRange(seed, 0.009f, 0.021f);
        particle.gravity = 7.8f;
        particle.drag = RandomRange(seed, 1.0f, 2.4f);
        emit(particle);
    }

    // Three smoke histories: soot rolls out of the core, lighter air entrains
    // around it, then the delayed buoyant column takes over from the fireball.
    const int smokeCount = NavalSecondaryParticleCount(electrical ? 9 : 18);
    for (int i = 0; i < smokeCount; ++i)
    {
        const int layer = i % 3;
        const XMFLOAT3 radial = radialDirection(RandomRange(seed, 0.0f, XM_2PI));
        ExplosionParticle particle;
        particle.kind = layer == 0 ? ExplosionParticleKind::Smoke :
            (layer == 1 ? ExplosionParticleKind::SmokeOuter : ExplosionParticleKind::SmokeColumn);
        particle.surface = explosion.surface;
        particle.age = -(timing.smokeDelay + RandomRange(seed, 0.0f, layer == 2 ? 0.65f : 0.20f));
        particle.position = Add3D(explosion.position, Add3D(Scale3D(normal, explosion.radius * (layer == 2 ? 0.34f : 0.12f)),
            Scale3D(radial, explosion.radius * (layer == 1 ? 0.38f : 0.08f))));
        particle.velocity = Add3D(Scale3D(radial, explosion.radius * RandomRange(seed, 0.15f, layer == 1 ? 0.85f : 0.40f)),
            Scale3D(normal, explosion.radius * RandomRange(seed, 0.15f, 0.45f)));
        particle.lifetime = timing.smokeDuration * RandomRange(seed, 0.72f, 1.0f);
        particle.size = explosion.radius * RandomRange(seed, 0.17f, layer == 1 ? 0.30f : 0.25f);
        particle.shape = {RandomRange(seed, 0.90f, 1.25f), layer == 2 ? 1.25f : 0.92f, 1.0f};
        particle.angularVelocity = RandomRange(seed, -0.32f, 0.32f);
        particle.drag = RandomRange(seed, 0.65f, 1.05f);
        particle.buoyancy = layer == 2 ? RandomRange(seed, 0.65f, 1.1f) : RandomRange(seed, 0.18f, 0.48f);
        emit(particle);
    }

    // Surface dust starts at different radii as the pressure front reaches it.
    const int dustCount = NavalSecondaryParticleCount(metal ? 5 : 12);
    for (int i = 0; i < dustCount; ++i)
    {
        const XMFLOAT3 radial = radialDirection(RandomRange(seed, 0.0f, XM_2PI));
        const float reach = RandomRange(seed, 0.18f, 1.2f);
        ExplosionParticle particle;
        particle.kind = ExplosionParticleKind::Dust;
        particle.surface = explosion.surface;
        particle.age = -(timing.shockDelay + reach * 0.09f);
        const XMFLOAT3 candidate = Add3D(explosion.position, Scale3D(radial, explosion.radius * reach));
        const auto support = QueryIslandSurfaceDown(Add3D(candidate, Scale3D(normal, 0.4f)), 0.05f,
            candidate.y + 0.5f, IslandSurfaceQueryMask::Solid | IslandSurfaceQueryMask::Walkable);
        // Do not place suspended dust outside a ledge or against an absent floor.
        if (g_game.scene != SceneKind::ActionArena && (!support.hit.hit || std::abs(support.hit.position.y - candidate.y) > 0.6f)) continue;
        particle.position = support.hit.hit ? Add3D(support.hit.position, Scale3D(support.hit.normal, 0.08f)) : Add3D(candidate, Scale3D(normal, 0.08f));
        particle.velocity = Add3D(Scale3D(radial, explosion.radius * RandomRange(seed, 0.9f, 2.0f) * explosion.pressure), Scale3D(normal, 0.18f));
        particle.lifetime = RandomRange(seed, 1.6f, 3.4f);
        particle.size = explosion.radius * RandomRange(seed, 0.13f, 0.23f);
        particle.shape = {1.45f, RandomRange(seed, 0.35f, 0.55f), 1.0f};
        particle.drag = 1.6f;
        particle.buoyancy = 0.03f;
        particle.angularVelocity = RandomRange(seed, -0.22f, 0.22f);
        emit(particle);
    }
    // A bounded transient pool; long-lived smoke no longer causes every new
    // blast to evict all of the immediately preceding blast's settling debris.
    TrimExplosionParticlePool();
}

// Consume a resolved gameplay contact once, at birth. The surface effects,
// old wake history and physics retain ownership of their existing events.
void EmitColossusPlaningWaterReturn(const XMFLOAT3&,float,float,float,std::uint32_t,
    std::vector<ExplosionParticle>* deferred=nullptr,bool opticalOnly=false);

inline void QueueLocalWaterReturn(const XMFLOAT3& point,float width,float intensity)
{
    using namespace OceanInteractionV2Controls;
    if (!enabled || !contactSources || !contactFoamSpray || g_game.scene!=SceneKind::WorldMap ||
        g_game.flow!=GameFlow::Playing || g_game.debugShipWakeMapFrozen) return;
    if (OceanInteractionV2::AddDropletReturn({point.x,point.z},width,intensity))
        ++dropletImpulses;
}

inline void QueueLocalWaterContact(ExplosionEffect& event)
{
    using namespace OceanInteractionV2Controls;
    if (!enabled || !contactSources || event.surface!=ExplosionSurfaceKind::Water ||
        g_game.scene!=SceneKind::WorldMap || g_game.flow!=GameFlow::Playing ||
        !OceanInteractionV2::AcceptsShipInput()) return;
    const auto kind=event.waterContact.kind;
    const bool cannon=kind==WaterImpactKind::CannonEntry;
    const bool exiting=kind==WaterImpactKind::BodyExit;
    if (!cannon && !exiting && kind!=WaterImpactKind::BodyEntry) return;
    constexpr float metre=PirateCloudAltitude::WorldUnitsPerMetre;
    const auto& point=event.position;
    const float speed=(exiting ? 1.f : -1.f)*event.waterContact.incidentVelocity.y/metre;
    if (!(speed>0) || !std::isfinite(speed) || !(event.radius>0)) return;
    const float radius=std::clamp(event.radius/metre*.55f,.55f,cannon ? 2.0f : 5.0f);
    // Entry displaces water downward, exit lifts it. Limit the short component
    // to a fraction of the footprint; the existing long waves carry the swell.
    float height=std::min(radius*.12f,cannon ? .20f : .38f)*std::min(1.f,speed/5.f);
    if (exiting) {
        const float sea=ShipPhysicsWaveHeightAt(point.x,point.z,g_game.timeSeconds);
        height*=std::clamp(1.f-std::abs(point.y-sea)/(radius*metre),0.f,1.f);
    }
    const bool submitted=OceanInteractionV2::AddImpactContact({point.x,point.z},radius,exiting ? height : -height);
    event.localContactPlume = submitted && contactFoamSpray && !exiting && g_game.debugShipSprayEnabled;
    if (submitted && contactFoamSpray)
        EmitColossusPlaningWaterReturn(point,radius*metre,std::min(1.f,height/.25f),event.yaw,event.seed,nullptr,true);
}

void SpawnMaterialExplosion(
    const XMFLOAT3& position,
    float burstDuration,
    float radius,
    float yaw,
    ExplosionStyle style,
    const XMFLOAT3& suppliedSurfaceNormal,
    float soundDelay,
    int surfaceOverride = -1,
    const WaterImpactInput& waterInput)
{
    ExplosionEffect explosion;
    explosion.position = position;
    const ExplosionStyleTuning tuning = ExplosionTuning(style);
    const ExplosionTiming timing = ExplosionTimingFor(style);
    explosion.duration = std::max(tuning.duration, timing.smokeDelay + timing.smokeDuration + 0.7f);
    explosion.burstDuration = burstDuration;
    explosion.radius = radius;
    explosion.yaw = yaw;
    explosion.style = style;
    explosion.intensity = tuning.intensity;
    explosion.heat = tuning.heat;
    explosion.pressure = tuning.pressure;
    explosion.smokeAmount = tuning.smoke;
    XMFLOAT3 queriedNormal{0.0f, 1.0f, 0.0f};
    explosion.surface = surfaceOverride >= 0 ? static_cast<ExplosionSurfaceKind>(surfaceOverride) :
        ExplosionSurfaceAt(position, &queriedNormal);
    if (explosion.surface == ExplosionSurfaceKind::Water)
    {
        const float waterHeight = ShipPhysicsWaveHeightAt(position.x, position.z, g_game.timeSeconds);
        explosion.waterContact.sourcePosition = position;
        explosion.waterContact.incidentVelocity = waterInput.velocity;
        explosion.waterContact.depth = std::max(0.0f, waterHeight - position.y);
        explosion.waterContact.kind = waterInput.kind;
        if (waterInput.kind == WaterImpactKind::SurfaceBlast && explosion.waterContact.depth > 0.15f)
            explosion.waterContact.kind = WaterImpactKind::SubmergedBlast;
        explosion.position.y = waterHeight + 0.025f;
        queriedNormal = {0.0f, 1.0f, 0.0f};
    }
    explosion.soundDelay = std::max(0.0f, soundDelay);
    explosion.soundPlayed = explosion.soundDelay <= 0.0f;
    const float suppliedLengthSq = Dot3D(suppliedSurfaceNormal, suppliedSurfaceNormal);
    explosion.surfaceNormal = suppliedLengthSq > 0.01f
        ? Normalize3D(suppliedSurfaceNormal, queriedNormal)
        : queriedNormal;
    if (explosion.surface == ExplosionSurfaceKind::Water) explosion.surfaceNormal = {0.0f, 1.0f, 0.0f};
    uint32_t seed = g_game.worldSeed ^ (g_game.nextExplosionSeed++ * 0x9E3779B9u);
    seed ^= static_cast<uint32_t>(std::abs(position.x) * 8191.0f + 0.5f) * 0x85EBCA6Bu;
    seed ^= static_cast<uint32_t>(std::abs(position.y) * 4093.0f + 0.5f) * 0xC2B2AE35u;
    seed ^= static_cast<uint32_t>(std::abs(position.z) * 12289.0f + 0.5f) * 0x27D4EB2Fu;
    explosion.seed = seed == 0u ? 1u : seed;
    if (explosion.surface==ExplosionSurfaceKind::Stone || explosion.surface==ExplosionSurfaceKind::Mud ||
        explosion.surface==ExplosionSurfaceKind::Grass)
    {
        // Resolve a static receiving plane once, independently of the incoming
        // projectile normal. Ships/water and airbursts have no floor decal.
        const auto supportAt=[&](const XMFLOAT3& point, XMFLOAT3& support, XMFLOAT3& normal) {
            if (g_game.scene==SceneKind::ActionArena)
            {
                support={point.x,SceneVisualGroundY(point),point.z}; normal={0,1,0}; return true;
            }
            const auto query=QueryIslandSurfaceDown({point.x,point.y+0.35f,point.z},0.02f,
                point.y+0.35f,IslandSurfaceQueryMask::Solid | IslandSurfaceQueryMask::Walkable);
            if (!query.hit.hit) return false;
            if (query.hit.colliderIndex>=0)
            {
                const auto& collider=SceneColliderAt(static_cast<size_t>(query.hit.colliderIndex));
                if (collider.ownShip || collider.landingShip) return false;
            }
            support=query.hit.position;
            normal=Normalize3D(query.hit.normal,{0,1,0});
            return normal.y>0.75f;
        };
        XMFLOAT3 receiver{},normal{};
        if (supportAt(position,receiver,normal) && std::abs(position.y-receiver.y)<0.40f)
        {
            const float extent=std::clamp(radius*0.58f,0.20f,1.8f);
            bool supported=true;
            // Reject ledges/strong curvature instead of hanging a plane in air.
            for (int sample=0;sample<8 && supported;++sample)
            {
                const float angle=XM_2PI*static_cast<float>(sample)/8.0f;
                XMFLOAT3 point=Add3D(receiver,{std::cos(angle)*extent,0,std::sin(angle)*extent});
                point.y=receiver.y-(normal.x*(point.x-receiver.x)+normal.z*(point.z-receiver.z))/normal.y;
                XMFLOAT3 edge{},edgeNormal{};
                supported=supportAt(point,edge,edgeNormal) && std::abs(edge.y-point.y)<0.06f && Dot3D(normal,edgeNormal)>0.96f;
            }
            if (supported)
            {
                explosion.residuePosition=Add3D(receiver,Scale3D(normal,0.012f));
                explosion.residueNormal=normal;
                explosion.residueRadius=extent;
            }
        }
    }

    constexpr size_t kMaximumActiveExplosions = 64;
    if (g_game.explosions.size() >= kMaximumActiveExplosions)
    {
        g_game.explosions.erase(g_game.explosions.begin());
    }
    QueueLocalWaterContact(explosion);
    g_game.explosions.push_back(explosion);
    if(explosion.surface==ExplosionSurfaceKind::Water &&
        (explosion.waterContact.kind==WaterImpactKind::CannonEntry ||
         explosion.waterContact.kind==WaterImpactKind::SurfaceBlast ||
         explosion.waterContact.kind==WaterImpactKind::SubmergedBlast))
        WaterStyleEvents::Add(explosion.position,explosion.radius,explosion.pressure,false);
    SpawnExplosionParticles(explosion);
    if (Tidebreak::Running() && explosion.surface==ExplosionSurfaceKind::Wood)
    {
        // Preserve the original fragment and sound impulse. Keep the sum of
        // five transient lights below the range that clips the whole hull.
        auto& optical=g_game.explosions.back();
        optical.intensity*=.105f;
        optical.pressure*=.52f;
        optical.radius*=.82f;
    }
    if (explosion.soundPlayed)
    {
        const bool cannonWater=waterInput.kind==WaterImpactKind::CannonEntry &&
            explosion.surface==ExplosionSurfaceKind::Water;
        if(cannonWater && NavalSalvoProbe::enabled)++NavalSalvoProbe::current.audioCalls;
        if(cannonWater && CannonWaterSfxBatch::Queue(style, explosion.position, explosion.intensity))return;
        NavalSalvoProbe::Scope observe(NavalSalvoProbe::Stage::Audio,cannonWater);
        PlayExplosionSfx(style, explosion.surface, explosion.position, explosion.intensity);
    }
}

void SpawnMaterialExplosion(const XMFLOAT3& position, float burstDuration, float radius,
    float yaw, ExplosionStyle style, const XMFLOAT3& surfaceNormal)
{
    SpawnMaterialExplosion(position, burstDuration, radius, yaw, style, surfaceNormal, 0.0f);
}

// Body contacts reuse the bounded water burst and its particle handoff only.
// The caller owns the real sea-cut/skin position and the existing body waves;
// never project an exiting skin point back down onto the sea.
void SpawnWaterContactEffect(const XMFLOAT3& point,float radius,float yaw,
    const XMFLOAT3& velocity,bool exiting,std::uint32_t seed,float pressure)
{
    const auto finite=[](const XMFLOAT3& value) {
        return std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z);
    };
    if(!finite(point)||!finite(velocity)||!std::isfinite(radius)||radius<=0||
        !std::isfinite(yaw)||!std::isfinite(pressure)||pressure<=0)return;
    constexpr size_t maximumEvents=64;
    constexpr int maximumWaterOnlyEvents=16;
    if(!exiting && (g_game.explosions.size()>=maximumEvents ||
        std::count_if(g_game.explosions.begin(),g_game.explosions.end(),
            [](const ExplosionEffect& event){return event.waterOnly;})>=maximumWaterOnlyEvents))return;

    ExplosionEffect event;
    event.position=point;event.radius=std::clamp(radius,.1f,20.0f);
    event.yaw=yaw;event.style=ExplosionStyle::GroundImpact;
    event.surface=ExplosionSurfaceKind::Water;event.surfaceNormal={0,1,0};
    event.waterOnly=true;event.heat=event.smokeAmount=event.intensity=0;
    event.pressure=std::clamp(pressure,.35f,1.6f);
    event.soundPlayed=event.cameraImpulseApplied=true;
    event.waterImpulseApplied=event.waterCollapseApplied=true;
    event.waterContact.kind=exiting?WaterImpactKind::BodyExit:WaterImpactKind::BodyEntry;
    event.waterContact.sourcePosition=point;
    event.waterContact.incidentVelocity=velocity;event.waterContact.depth=0;
    event.seed=seed^g_game.worldSeed^(g_game.nextExplosionSeed++*0x9E3779B9u);
    if(event.seed==0)event.seed=1;

    QueueLocalWaterContact(event);
    if(!exiting) {
        // Only the attached body owns this event lifetime. Born droplets and
        // mist independently finish in the existing shared particle history.
        event.duration=.5f;
        const auto input=ExplosionWaterMotion::FromExplosion(event);
        for(int lane=0;lane<ExplosionWaterMotion::kLaneCount;++lane) {
            const auto path=ExplosionWaterMotion::DescribeLane(input,lane);
            event.duration=std::max(event.duration,path.detachAge+path.retractDuration+.15f);
        }
        event.burstDuration=event.duration;
        g_game.explosions.push_back(event);
    }
    if(exiting)WaterStyleEvents::Add(point,event.radius,event.pressure,true);
    // Exiting skin emits droplets/mist only; the true cut-line Drain owns its
    // water sheet. Both paths retain the shared pool, split and landing rules.
    SpawnExplosionParticles(event);
}

// A consumed pulse follow-up uses the open, directional beam water body.
// Its larger radius is independent of the body-entry helper's 20m cap. There
// is no second damage transaction, heat, blast flash or cannon-slot eviction.
void SpawnBeamWaterAfterburst(const BeamWaterBurstRequest& request)
{
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !ExplosionAirSplash::Finite(request.position) || !std::isfinite(request.radius) ||
        request.radius<=0 || !std::isfinite(request.yaw) || !std::isfinite(request.pressure) ||
        request.pressure<=0 || ShipWake::WetAt({request.position.x,request.position.z})<=0)return;
    constexpr size_t maximumEvents=64;
    constexpr int maximumWaterOnlyEvents=16;
    if(g_game.explosions.size()>=maximumEvents ||
        std::count_if(g_game.explosions.begin(),g_game.explosions.end(),
            [](const ExplosionEffect& event){return event.waterOnly;})>=maximumWaterOnlyEvents)return;
    const float water=ShipPhysicsWaveHeightAt(request.position.x,request.position.z,g_game.timeSeconds);
    if(!std::isfinite(water))return;
    XMFLOAT3 contact{request.position.x,water+.025f,request.position.z};
    if(ExplosionBubbleSolidHeightAt(contact,.025f)>=water)return;
    ExplosionEffect event;
    event.position=contact;event.radius=std::clamp(request.radius,.1f,64.0f);
    event.yaw=request.yaw;event.pressure=std::clamp(request.pressure,.35f,1.6f);
    event.seed=request.seed?request.seed:1u;
    event.style=ExplosionStyle::GroundImpact;event.surface=ExplosionSurfaceKind::Water;
    event.surfaceNormal={0,1,0};event.waterOnly=event.secondaryWaterBurst=true;
    event.heat=event.smokeAmount=event.intensity=0;
    event.soundPlayed=event.cameraImpulseApplied=event.waterCollapseApplied=true;
    // The shared shock-delay branch owns exactly one irregular ocean fan.
    // Later body/drop landings retain their existing local contact feedback.
    event.waterContact.kind=WaterImpactKind::BeamRibbon;
    event.waterContact.sourcePosition=contact;
    event.waterContact.ribbonBack=request.ribbonBack;
    const auto input=ExplosionWaterMotion::FromExplosion(event);
    event.duration=.5f;
    for(int lane=0;lane<ExplosionWaterMotion::kLaneCount;++lane) {
        const auto path=ExplosionWaterMotion::DescribeLane(input,lane);
        event.duration=std::max(event.duration,path.detachAge+path.retractDuration+.15f);
    }
    event.burstDuration=event.duration;
    g_game.explosions.push_back(event);
    SpawnExplosionParticles(event);
}

// One real return footprint, after temporal/spatial aggregation for small
// droplets. Surface records use the existing current-advected wake history;
// optional contact spray shares the cannon particle pool and ends silently.
// During that pool's traversal the caller supplies its deferred child vector.
void EmitColossusPlaningWaterReturn(const XMFLOAT3& point,float width,float intensity,float yaw,
    std::uint32_t seed,std::vector<ExplosionParticle>* deferred,bool opticalOnly)
{
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !ShipWake::state.initialized || !g_game.debugShipWakeWaveFieldEnabled ||
        !g_game.debugShipWakeEmissionEnabled || g_game.debugShipWakeMapFrozen ||
        g_game.pauseMenuOpen || !ExplosionAirSplash::Finite(point))return;
    const auto wet=[](XMFLOAT3& p) {
        if(ShipWake::WetAt({p.x,p.z})<=0)return false;
        const float sea=ShipPhysicsWaveHeightAt(p.x,p.z,g_game.timeSeconds);
        if(!std::isfinite(sea))return false;
        p.y=sea+.025f;
        return ExplosionBubbleSolidHeightAt(p,.025f)<sea;
    };
    auto contact=point;if(!wet(contact))return;
    const auto recipe=PlaningReturnWater::Make(width,intensity,yaw,seed);
    if(!recipe.valid)return;
    if(!opticalOnly) QueueLocalWaterReturn(contact,width,intensity);
    unsigned surfaceCount=0;
    const auto append=[&](ShipWake::Particle p,XMFLOAT2 offset) {
        XMFLOAT3 at{contact.x+offset.x,contact.y,contact.z+offset.y};
        if(!wet(at))return;
        p.source=ShipWake::ForwardWave::Source;
        p.origin={at.x-ShipWake::state.currentOffset.x,at.z-ShipWake::state.currentOffset.y};
        p.born=ShipWake::state.time;
        ShipWake::AppendParticle(ShipWake::state,p);
        ++ShipWake::state.emitted;++surfaceCount;
    };
    for(unsigned index=0;!opticalOnly && index<recipe.waveCount;++index) {
        const auto& wave=recipe.waves[index];ShipWake::Particle p;
        p.direction=wave.direction;p.radius=wave.radius;p.width=wave.width;
        p.energy=wave.amplitude/ShipWake::kWaveDisplacementGain;p.wavelength=wave.wavelength;
        p.life=wave.life;p.seed=wave.seed;
        append(p,wave.offset);
    }
    for(unsigned index=0;index<recipe.foamCount;++index) {
        const auto& foam=recipe.foam[index];ShipWake::Particle p;
        p.direction=foam.direction;p.radius=foam.radius;p.width=foam.width;
        p.energy=foam.energy;p.life=foam.life;p.seed=foam.seed;
        p.aeration=foam.aeration;p.shear=foam.shear;
        // Return foam uses the ordinary optical clock: it breaks into wet
        // residue sooner than the long fresh-white main planing trail.
        append(p,foam.offset);
    }
    if(opticalOnly) OceanInteractionV2Controls::contactFoam+=surfaceCount;
    if(surfaceCount) {++ShipWake::state.impacts;++ShipWake::state.revision;++g_game.waterImpactSerial;}
    // The primary contact already owns its airborne spray and ballistic returns.
    if(opticalOnly || !g_game.debugShipSprayEnabled)return;
    for(unsigned index=0;index<recipe.splashCount;++index) {
        const auto pending=deferred?deferred->size():0u;
        if(g_game.explosionParticles.size()+pending>=2048u || !NavalSecondaryParticleRoom(pending))break;
        const auto& emission=recipe.splashes[index];
        XMFLOAT3 at{contact.x+emission.position.x,contact.y,contact.z+emission.position.z};
        if(!wet(at))continue;
        at.y+=emission.position.y;
        ExplosionParticle p;
        p.kind=ExplosionParticleKind::WaterDrop;p.surface=ExplosionSurfaceKind::Water;
        p.style=ExplosionStyle::GroundImpact;p.airSplash=emission.motion;
        // Deferred children are born at this step's end; direct sheet returns
        // precede the shared update and must not advance for a whole extra dt.
        p.airSplash.firstStepSeconds=deferred?-1.0f:0.0f;
        p.position=p.previousPosition=at;
        p.velocity={emission.velocity.x+ShipWake::state.current.x,emission.velocity.y,
            emission.velocity.z+ShipWake::state.current.y};
        p.shape=emission.shape;p.lifetime=emission.lifetime;p.size=emission.size;
        p.gravity=emission.gravity;p.drag=emission.drag;p.buoyancy=emission.buoyancy;
        p.rotation=emission.rotation;p.angularVelocity=emission.angularVelocity;p.seed=emission.seed;
        p.needsFirstFrame=false;p.impactSound=false;
        if(deferred)deferred->push_back(p);else g_game.explosionParticles.push_back(p);
    }
}

// Each swept sheet owns three one-shot curl tears. Across all three groups
// this still adds only eight optional slots, without reserving/replacing
// fresh cannon FX or creating an explosion event, wave, bubble or sound.
void SpawnColossusPlaningSpray(const XMFLOAT3& point,const XMFLOAT3& velocity,float yaw,
    float bodyLength,float strength,std::uint32_t seed,unsigned group,float remainingSeconds)
{
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !g_game.debugShipSprayEnabled || g_game.debugShipWakeMapFrozen || g_game.pauseMenuOpen ||
        !ExplosionAirSplash::Finite(point) || !ExplosionAirSplash::Finite(velocity) ||
        !std::isfinite(yaw) || !std::isfinite(bodyLength) || bodyLength<=0 ||
        !std::isfinite(strength) || strength<=0 || group>=3 ||
        !std::isfinite(remainingSeconds) || remainingSeconds<0 || ShipWake::WetAt({point.x,point.z})<=0)return;
    const float sourceWater=ShipPhysicsWaveHeightAt(point.x,point.z,g_game.timeSeconds);
    if(!std::isfinite(sourceWater) || point.y<=sourceWater+.025f)return;
    if(g_game.explosionParticles.size()>=2048u || !NavalSecondaryParticleRoom())return;
    constexpr unsigned groupSlots[3]={(1u<<0)|(1u<<2)|(1u<<6),(1u<<3)|(1u<<4),(1u<<1)|(1u<<5)|(1u<<7)};
    for(int slot=0;slot<8;++slot) {
        if((groupSlots[group]&(1u<<slot))==0)continue;
        // The owner consumes the tear bit before this call. Capacity becoming
        // free later never replays an omitted slot or an entire old sheet.
        if(g_game.explosionParticles.size()>=2048u || !NavalSecondaryParticleRoom())break;
        const auto emission=ExplosionAirSplash::PlaningEmission(slot,point,velocity,yaw,
            bodyLength,strength,seed);
        if(emission.motion.kind==ExplosionAirSplash::Class::None ||
            !ExplosionAirSplash::Finite(emission.position) || !ExplosionAirSplash::Finite(emission.velocity) ||
            !std::isfinite(emission.size) || emission.size<=0 ||
            !std::isfinite(emission.lifetime) || emission.lifetime<=0 ||
            ShipWake::WetAt({emission.position.x,emission.position.z})<=0)continue;
        ExplosionParticle particle;
        particle.kind=ExplosionAirSplash::IsMist(emission.motion)?
            ExplosionParticleKind::WaterMist:ExplosionParticleKind::WaterDrop;
        particle.surface=ExplosionSurfaceKind::Water;
        particle.style=ExplosionStyle::GroundImpact;
        particle.primaryVisual=false;
        particle.airSplash=emission.motion;
        particle.airSplash.firstStepSeconds=remainingSeconds;
        particle.position=emission.position;
        particle.previousPosition=particle.position;
        particle.velocity=emission.velocity;
        particle.shape=emission.shape;
        particle.age=emission.age;
        particle.needsFirstFrame=false;
        particle.lifetime=emission.lifetime;
        if(particle.kind==ExplosionParticleKind::WaterDrop) {
            const float water=ShipPhysicsWaveHeightAt(particle.position.x,particle.position.z,g_game.timeSeconds);
            const float height=std::isfinite(water)?particle.position.y-water:0.0f;
            particle.lifetime=ExplosionAirSplash::FlightLifetime(particle.lifetime,height,
                emission.velocity.y,emission.gravity,emission.drag,emission.buoyancy);
        } else if(IsShipBattleActive())particle.lifetime*=.8f;
        particle.size=emission.size;
        particle.gravity=emission.gravity;
        particle.drag=emission.drag;
        particle.buoyancy=emission.buoyancy;
        particle.rotation=emission.rotation;
        particle.angularVelocity=emission.angularVelocity;
        particle.seed=emission.seed;
        particle.impactSound=false;
        g_game.explosionParticles.push_back(particle);
    }
    TrimExplosionParticlePool();
}

void StartTrollSpecial(FootUnit& troll, TrollSpecialState state, int target)
{
    const int stateValue = static_cast<int>(state);
    if (state == TrollSpecialState::GroundSlam || state == TrollSpecialState::Sweep || state == TrollSpecialState::Grab)
    {
        // Troll close combat uses a sequence cursor instead of re-rolling the
        // same high-weight move every time the target remains at one distance.
        troll.attackChainStep = (troll.attackChainStep + 1) % 12;
        troll.attackVariant = stateValue;
    }
    troll.specialState = stateValue;
    troll.specialTarget = target;
    troll.specialApplied = false;
    troll.moving = false;
    troll.meleeCrit = true;
    const bool berserk = IsTrollBerserk(troll);
    troll.windupDuration = 0.0f;
    switch (state)
    {
    case TrollSpecialState::Roar:
        troll.windupTimer = FootUnitLegacyWindupDuration(troll);
        troll.specialCooldown = 7.2f;
        troll.meleeCooldown = 1.05f;
        troll.meleeAnim = 0.92f;
        LogMessage(L"Troll roars and shakes the ground.");
        break;
    case TrollSpecialState::GroundSlam:
        troll.windupTimer = FootUnitLegacyWindupDuration(troll);
        troll.specialCooldown = berserk ? 3.8f : 4.8f;
        troll.meleeCooldown = troll.windupTimer + 0.34f;
        troll.meleeAnim = troll.windupTimer + 0.45f;
        LogMessage(L"Troll raises its hammer for a ground slam.");
        break;
    case TrollSpecialState::Sweep:
        troll.windupTimer = FootUnitLegacyWindupDuration(troll);
        troll.specialCooldown = berserk ? 2.3f : 3.1f;
        troll.meleeCooldown = troll.windupTimer + 0.45f;
        troll.meleeAnim = troll.windupTimer + 0.42f;
        break;
    case TrollSpecialState::Grab:
        troll.windupTimer = FootUnitLegacyWindupDuration(troll);
        troll.specialCooldown = berserk ? 5.6f : 6.8f;
        troll.meleeCooldown = troll.windupTimer + 0.62f;
        troll.meleeAnim = troll.windupTimer + 0.62f;
        LogMessage(L"Troll reaches out to grab.");
        break;
    case TrollSpecialState::ThrowRock:
        troll.windupTimer = FootUnitLegacyWindupDuration(troll);
        troll.specialCooldown = berserk ? 7.5f : 5.7f;
        troll.reload = berserk ? 7.0f : 4.8f;
        troll.meleeCooldown = troll.windupTimer + 0.40f;
        troll.rangedAnim = troll.windupTimer + 0.25f;
        LogMessage(L"Troll tears a stone from the ground.");
        break;
    case TrollSpecialState::None:
    default:
        troll.specialState = 0;
        troll.windupTimer = 0.0f;
        break;
    }
    troll.windupDuration = troll.windupTimer;
}

XMFLOAT3 TrollTargetPosition(int target)
{
    if (target == -2)
    {
        return g_game.captainPosition;
    }
    if (target >= 0 && target < static_cast<int>(g_game.footUnits.size()))
    {
        return g_game.footUnits[static_cast<size_t>(target)].position;
    }
    return g_game.captainPosition;
}

void ReleaseTrollSpecial(FootUnit& troll)
{
    const TrollSpecialState state = static_cast<TrollSpecialState>(troll.specialState);
    troll.specialApplied = true;
    troll.specialState = 0;
    switch (state)
    {
    case TrollSpecialState::Roar:
        ApplyTrollAreaControl(troll, 5.2f, 1.05f);
        {
            HitEffect effect{troll.position, Color(1.0f, 0.18f, 0.08f), 0.0f, 0.72f, 5.20f};
            effect.style = HitEffectStyle::TrollRoar;
            g_game.effects.push_back(effect);
        }
        TriggerCameraImpulse(CameraImpulseKind::EnemyHeavy, 0.11f, 48.0f, 0.22f);
        break;
    case TrollSpecialState::GroundSlam:
    {
        const XMFLOAT3 forward = ShipForward(troll.yaw);
        const XMFLOAT3 shockCenter{
            troll.position.x + forward.x * 2.8f,
            troll.position.y,
            troll.position.z + forward.z * 2.8f};
        ApplyTrollArcDamage(troll, 4.6f, XM_PIDIV2, 46 + troll.tier * 8, 4.8f, 0.72f, 0.0f, true);
        ApplyTrollSplashDamage(troll, shockCenter, 2.25f, 36 + troll.tier * 7, 5.5f, 0.90f, 0.0f, true);
        {
            HitEffect effect{shockCenter, Color(1.0f, 0.34f, 0.08f), 0.0f, 0.82f, 2.25f};
            effect.style = HitEffectStyle::TrollSlam;
            effect.yaw = troll.yaw;
            g_game.effects.push_back(effect);
        }
        SpawnMaterialExplosion(shockCenter, 1.55f, 2.55f, troll.yaw, ExplosionStyle::GroundImpact);
        ApplyFootUnitCombatHitStop(troll, 0.075f);
        LogMessage(L"Troll slams the ground.");
        break;
    }
    case TrollSpecialState::Sweep:
        ApplyTrollArcDamage(troll, 3.9f, XM_PI, 28 + troll.tier * 6, 4.2f, 0.18f, 0.0f);
        {
            HitEffect effect{troll.position, Color(0.96f, 0.58f, 0.12f), 0.0f, 0.42f, 3.90f};
            effect.style = HitEffectStyle::TrollSweep;
            effect.yaw = troll.yaw;
            g_game.effects.push_back(effect);
        }
        TriggerCameraImpulse(CameraImpulseKind::EnemyHeavy, 0.09f, 82.0f, 0.16f);
        break;
    case TrollSpecialState::Grab:
    {
        const int target = troll.specialTarget;
        const XMFLOAT3 targetPos = TrollTargetPosition(target);
        if (IsPointInForwardArc(troll.position, troll.yaw, targetPos, 2.85f, 0.70f, target == -2 ? kCaptainCollisionRadius : 0.38f))
        {
            DamageTrollTarget(troll, target, 58 + troll.tier * 9, 3.6f, 1.25f, 0.0f, true);
            g_game.effects.push_back({targetPos, Color(0.92f, 0.18f, 0.08f), 0.0f, 0.70f, 2.45f});
            LogMessage(L"Troll grabs and hurls its target down.");
        }
        break;
    }
    case TrollSpecialState::ThrowRock:
    {
        XMFLOAT3 impact = TrollTargetPosition(troll.specialTarget);
        if (troll.specialTarget < 0)
        {
            const XMFLOAT3 forward = ShipForward(troll.yaw);
            impact = {
                troll.position.x + forward.x * 8.0f,
                troll.position.y,
                troll.position.z + forward.z * 8.0f};
        }
        const XMFLOAT3 forward = ShipForward(troll.yaw);
        TrollRockProjectile rock;
        rock.start = {troll.position.x + forward.x * 0.55f, troll.position.y + 2.25f, troll.position.z + forward.z * 0.55f};
        rock.position = rock.start;
        rock.target = impact;
        rock.target.y = SceneVisualGroundY(rock.target);
        rock.duration = std::clamp(Length2D(rock.start, rock.target) / 13.0f, 0.58f, 1.05f);
        rock.yaw = troll.yaw;
        rock.tier = troll.tier;
        rock.team = troll.team;
        g_game.trollRocks.push_back(rock);
        LogMessage(L"Troll hurls the stone overhead.");
        break;
    }
    case TrollSpecialState::None:
    default:
        break;
    }

    // Preserve a readable recovery beat after contact. Previously the windup
    // consumed nearly all of meleeCooldown, so the close-range fallback could
    // immediately start the exact same move again on the next few frames.
    const float recovery = state == TrollSpecialState::GroundSlam ? 1.05f :
        (state == TrollSpecialState::Grab ? 0.92f :
            (state == TrollSpecialState::Sweep ? 0.72f : 0.48f));
    troll.actionStateTimer = std::max(troll.actionStateTimer, recovery);
    troll.meleeCooldown = std::max(troll.meleeCooldown, recovery + 0.32f);
}

void UpdateTrollRockProjectiles(float dt)
{
    for (TrollRockProjectile& rock : g_game.trollRocks)
    {
        rock.age += dt;
        const float t = Clamp01(rock.age / std::max(rock.duration, 0.001f));
        const float travel = t * t * (3.0f - 2.0f * t);
        rock.position = Lerp3D(rock.start, rock.target, travel);
        rock.position.y += std::sin(t * kPi) * (2.4f + Length2D(rock.start, rock.target) * 0.12f);
        if (rock.age < rock.duration)
        {
            continue;
        }
        const int damage = 26 + rock.tier * 7;
        if (g_game.playerHealth > 0 && AreEnemies(rock.team, UnitTeam::Player) && Length2D(rock.target, g_game.captainPosition) <= 1.75f + kCaptainCollisionRadius)
        {
            DamagePlayer(damage, rock.target, 2.7f, false);
            ApplyTrollControlToPlayer(0.16f, 3.4f);
        }
        for (size_t i = 0; i < g_game.footUnits.size(); ++i)
        {
            FootUnit& target = g_game.footUnits[i];
            if (!target.alive || !AreEnemies(rock.team, target.team) || Length2D(rock.target, target.position) > 2.13f)
            {
                continue;
            }
            DamageFootUnit(i, damage, rock.target, 2.7f, true);
            if (target.alive)
            {
                ApplyTrollControlToFootUnit(target, 0.16f, 3.4f);
            }
        }
        SpawnMaterialExplosion(rock.target, 1.85f, 2.25f, rock.yaw, ExplosionStyle::RockImpact);
        LogMessage(L"Troll's boulder bursts on impact.");
    }
    g_game.trollRocks.erase(
        std::remove_if(g_game.trollRocks.begin(), g_game.trollRocks.end(), [](const TrollRockProjectile& rock) { return rock.age >= rock.duration;
}),
        g_game.trollRocks.end());
}

// The cannon and hand-thrown explosive share the same world-space hull/water sweep.
bool FindNavalCannonContact(const Projectile& shot, int& hitShip, XMFLOAT3& point, float* hitFraction);

void DetonatePlayerThrowable(const PlayerThrowableProjectile& projectile, int hitEnemyShip, int surfaceOverride)
{
    const bool firePot = projectile.kind == PlayerThrowableKind::FirePot;
    const bool fireBottle = projectile.kind == PlayerThrowableKind::FireBottle;
    const bool lightningBottle = projectile.kind == PlayerThrowableKind::LightningBottle;
    const bool fireThrowable = firePot || fireBottle;
    const bool powderFlask = projectile.kind == PlayerThrowableKind::PowderFlask;
    const float radius = firePot ? 1.55f : (fireBottle ? 1.85f : (lightningBottle ? 3.05f : (powderFlask ? 2.05f : 2.65f)));
    const int baseDamage = firePot ? 18 : (fireBottle ? 24 : (lightningBottle ? 36 : (powderFlask ? 62 : 44)));
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        FootUnit& unit = g_game.footUnits[i];
        if (!unit.alive || !AreEnemies(UnitTeam::Player, unit.team))
        {
            continue;
        }
        const float distance = Length2D(projectile.position, unit.position);
        if (distance > radius + 0.38f)
        {
            continue;
        }
        const float falloff = 1.0f - Clamp01(distance / std::max(radius, 0.001f));
        int damage = std::max(4, static_cast<int>(std::round(baseDamage * (0.42f + falloff * 0.58f))));
        if (powderFlask && distance < radius * 0.48f)
        {
            damage += 22;
        }
        DamageFootUnit(i, damage, projectile.position, fireThrowable ? 1.4f : 4.2f, powderFlask || lightningBottle, true);
        if (lightningBottle)
        {
            DamageFootUnitPosture(unit, 30.0f + falloff * 22.0f);
            HitEffect shock{{unit.position.x, unit.position.y + 0.58f, unit.position.z}, Color(0.18f, 0.66f, 1.0f), 0.0f, 0.24f, 1.35f};
            shock.style = HitEffectStyle::HeavyHit;
            g_game.effects.push_back(shock);
        }
    }
    if (IsShipBattleActive() && hitEnemyShip >= 0)
    {
        DamageEnemyShipHull(hitEnemyShip, std::max(5, baseDamage / 3), projectile.position, radius, true);
    }
    const ExplosionStyle explosionStyle = fireThrowable
        ? ExplosionStyle::Incendiary
        : (lightningBottle
            ? ExplosionStyle::Electrical
            : (powderFlask ? ExplosionStyle::BlackPowder : ExplosionStyle::HighExplosive));
    // A known ship impact must not be reclassified as ocean by the terrain-only
    // surface query (which otherwise moves the visible blast down to sea level).
    SpawnMaterialExplosion(projectile.position, fireThrowable ? 1.25f : 1.72f, radius, 0.0f,
        explosionStyle, {0,1,0}, 0.0f, surfaceOverride,
        {WaterImpactKind::SurfaceBlast, projectile.velocity});
    if (fireThrowable)
    {
        BurningArea fire;
        fire.position = projectile.position;
        if (surfaceOverride < 0) fire.position.y = SceneVisualGroundY(fire.position);
        fire.duration = fireBottle ? 8.5f : 7.0f;
        fire.radius = fireBottle ? 2.45f : 2.20f;
        g_game.burningAreas.push_back(fire);
    }
}

void UpdatePlayerThrowables(float dt)
{
    const bool navalWorld = IsShipBattleActive() && g_game.scene == SceneKind::WorldMap;
    for (PlayerThrowableProjectile& projectile : g_game.playerThrowables)
    {
        const XMFLOAT3 previousPosition = projectile.position;
        projectile.age += dt;
        // Expired strays are removed below without an airborne detonation.
        if (projectile.age >= 90.0f) continue;
        projectile.velocity.y -= 11.5f * dt;
        projectile.position.x += projectile.velocity.x * dt;
        projectile.position.y += projectile.velocity.y * dt;
        projectile.position.z += projectile.velocity.z * dt;
        constexpr float radius = 0.08f;
        const XMFLOAT3 endPosition = projectile.position;
        int navalHitShip = -1;
        XMFLOAT3 navalImpact{};
        float navalFraction = 1.0f;
        bool navalContact = false;
        if (navalWorld)
        {
            Projectile sweep;
            sweep.fromPlayer = true;
            sweep.previousPosition = previousPosition;
            sweep.position = endPosition;
            navalContact = FindNavalCannonContact(sweep, navalHitShip, navalImpact, &navalFraction);
        }
        // Check other geometry only up to the shared ship/water time of impact.
        // Include t=0, as cannon contact does, for overlap at the start of a frame.
        const XMFLOAT3 sweepEnd = navalContact ? Lerp3D(previousPosition, endPosition, navalFraction) : endPosition;
        const int steps = std::max(1, static_cast<int>(std::ceil(Length3D(Sub3D(sweepEnd, previousPosition)) / radius)));
        for (int step = 0; step <= steps; ++step)
        {
            XMFLOAT3 impact = Lerp3D(previousPosition, sweepEnd, static_cast<float>(step) / static_cast<float>(steps));
            const bool atNavalContact = navalContact && step == steps;
            int hitEnemyShip = -1;
            // Rails/cabins/upper deck can be reached before the cannon hull volume.
            const bool enemyDeckContact = navalWorld && NavalEnemyPointSolid(impact, radius, &hitEnemyShip);
            bool contact = enemyDeckContact || ScenePointHitsSolid(impact, radius);
            int surfaceOverride = enemyDeckContact ? static_cast<int>(ExplosionSurfaceKind::Wood) : -1;
            if (atNavalContact && !contact)
            {
                contact = true;
                impact = navalImpact;
                hitEnemyShip = navalHitShip > 0 ? navalHitShip - 1 : -1;
                surfaceOverride = static_cast<int>(navalHitShip >= 0 ? ExplosionSurfaceKind::Wood : ExplosionSurfaceKind::Water);
            }
            else if (atNavalContact && navalHitShip > 0 && hitEnemyShip < 0)
            {
                hitEnemyShip = navalHitShip - 1;
                surfaceOverride = static_cast<int>(ExplosionSurfaceKind::Wood);
            }
            if (!contact)
            {
                float deckY = 0.0f;
                const bool deckSupport = g_game.scene == SceneKind::WorldMap
                    ? FixedShipWorldSupport(impact, impact.y + radius, deckY)
                    : (g_game.scene == SceneKind::ShipDeck && FixedShipLocalSupport(impact, impact.y + radius, deckY));
                if (deckSupport && std::abs(impact.y - deckY) <= radius)
                {
                    contact = true;
                    impact.y = deckY;
                    surfaceOverride = static_cast<int>(ExplosionSurfaceKind::Wood);
                }
            }
            if (!contact)
            {
                const bool water = g_game.scene == SceneKind::WorldMap &&
                    ExplosionSurfaceAt(impact) == ExplosionSurfaceKind::Water;
                // In naval play the cannon sweep already owns the visible water
                // crossing. A second filtered-physics sea level can eat a throw
                // above a visible wave trough before it reaches the enemy hull.
                if (!navalWorld || !water)
                {
                    const float ground = water ? ShipPhysicsWaveHeightAt(impact.x, impact.z, g_game.timeSeconds)
                        : SceneVisualGroundY(impact);
                    if (impact.y <= ground + radius)
                    {
                        contact = true;
                        impact.y = ground;
                    }
                }
            }
            if (!contact)
            {
                for (const FootUnit& unit : g_game.footUnits)
                {
                    if (!unit.alive || !AreEnemies(UnitTeam::Player, unit.team)) continue;
                    const float bodyRadius = FootUnitMeleeCollisionRadius(unit) + radius;
                    if (LengthSq2D(impact, unit.position) <= bodyRadius * bodyRadius &&
                        impact.y >= unit.position.y - radius &&
                        impact.y <= unit.position.y + FootUnitMeleeCollisionHeight(unit) + radius)
                    {
                        contact = true;
                        break;
                    }
                }
            }
            if (!contact) continue;
            projectile.position = impact;
            DetonatePlayerThrowable(projectile, hitEnemyShip, surfaceOverride);
            projectile.age = 99.0f;
            break;
        }
    }
    g_game.playerThrowables.erase(
        std::remove_if(g_game.playerThrowables.begin(), g_game.playerThrowables.end(), [](const PlayerThrowableProjectile& projectile) { return projectile.age >= 90.0f;
}),
        g_game.playerThrowables.end());

    for (BurningArea& fire : g_game.burningAreas)
    {
        fire.age += dt;
        fire.damageTick += dt;
        if (fire.damageTick < 0.45f)
        {
            continue;
        }
        fire.damageTick = 0.0f;
        for (size_t i = 0; i < g_game.footUnits.size(); ++i)
        {
            FootUnit& unit = g_game.footUnits[i];
            if (unit.alive && AreEnemies(UnitTeam::Player, unit.team) && Length2D(fire.position, unit.position) <= fire.radius + 0.38f)
            {
                DamageFootUnit(i, IsLargeMonsterKind(unit.kind) ? 5 : 8, fire.position, 0.35f, false, true);
                unit.fireSuppressionTimer = std::max(unit.fireSuppressionTimer, 2.0f);
            }
        }
    }
    g_game.burningAreas.erase(
        std::remove_if(g_game.burningAreas.begin(), g_game.burningAreas.end(), [](const BurningArea& fire) { return fire.age >= fire.duration;
}),
        g_game.burningAreas.end());
}

TrollSpecialState ChooseTrollCloseAttack(const FootUnit& troll, float distance, bool berserk)
{
    // Authored three-beat loops keep the fight learnable while the distance
    // checks prevent a grab from being selected when it cannot connect.
    static constexpr std::array<TrollSpecialState, 3> normalSequence{
        TrollSpecialState::Grab,
        TrollSpecialState::Sweep,
        TrollSpecialState::GroundSlam};
    static constexpr std::array<TrollSpecialState, 3> berserkSequence{
        TrollSpecialState::Sweep,
        TrollSpecialState::GroundSlam,
        TrollSpecialState::Grab};
    const auto& sequence = berserk ? berserkSequence : normalSequence;
    const int lastState = troll.attackVariant;
    const int start = std::max(0, troll.attackChainStep) % static_cast<int>(sequence.size());
    for (int offset = 0; offset < static_cast<int>(sequence.size()); ++offset)
    {
        const TrollSpecialState candidate = sequence[static_cast<size_t>((start + offset) % static_cast<int>(sequence.size()))];
        if (static_cast<int>(candidate) == lastState)
        {
            continue;
        }
        if (candidate == TrollSpecialState::Grab && distance > 2.80f)
        {
            continue;
        }
        return candidate;
    }
    return lastState == static_cast<int>(TrollSpecialState::Sweep)
        ? TrollSpecialState::GroundSlam
        : TrollSpecialState::Sweep;
}

void UpdateTrollRegeneration(FootUnit& troll, float dt)
{
    if (troll.health <= 0 || troll.health >= troll.maxHealth || troll.fireSuppressionTimer > 0.0f)
    {
        return;
    }

    const float regenPerSecond = static_cast<float>(troll.maxHealth) * (IsTrollBerserk(troll) ? 0.006f : 0.0045f);
    troll.regenAccumulator += regenPerSecond * dt;
    const int heal = static_cast<int>(troll.regenAccumulator);
    if (heal <= 0)
    {
        return;
    }
    troll.regenAccumulator -= static_cast<float>(heal);
    troll.health = std::min(troll.maxHealth, troll.health + heal);
    if (RandomFromPosition(troll.position, g_game.timeSeconds + troll.regenAccumulator) < dt * 0.22f)
    {
        g_game.effects.push_back({troll.position, Color(0.24f, 0.82f, 0.30f), 0.0f, 0.35f, 1.4f});
    }
}

bool UpdateTrollCombat(FootUnit& troll, size_t unitIndex, int target, const XMFLOAT3& targetPos, float distance, float dt)
{
    (void)unitIndex;
    UpdateTrollRegeneration(troll, dt);
    if (troll.statusTimer > 0.0f)
    {
        troll.moving = false;
        return true;
    }

    const bool berserk = IsTrollBerserk(troll);
    if (troll.specialState != 0)
    {
        if (target >= -2)
        {
            const XMFLOAT3 desired = Direction2D(troll.position, TrollTargetPosition(troll.specialTarget));
            if (LengthSq2D(troll.position, TrollTargetPosition(troll.specialTarget)) > 0.05f)
            {
                troll.yaw = std::atan2(desired.x, desired.z);
            }
        }
        troll.moving = false;
        if (troll.windupTimer <= 0.0f && !troll.specialApplied)
        {
            ReleaseTrollSpecial(troll);
        }
        return true;
    }

    if (troll.actionStateTimer > 0.0f)
    {
        // A short disengage/side-step breaks the stationary attack loop and
        // gives the player a visible punish/reset window between heavy moves.
        const XMFLOAT3 away = Direction2D(targetPos, troll.position);
        const XMFLOAT3 side{-away.z * troll.combatStrafeSide, 0.0f, away.x * troll.combatStrafeSide};
        const float retreatWeight = distance < 3.0f ? 0.78f : 0.30f;
        const float stepSpeed = berserk ? 1.28f : 0.92f;
        troll.position.x += (away.x * retreatWeight + side.x * (1.0f - retreatWeight)) * stepSpeed * dt;
        troll.position.z += (away.z * retreatWeight + side.z * (1.0f - retreatWeight)) * stepSpeed * dt;
        troll.yaw = std::atan2(-away.x, -away.z);
        troll.moveAnim += dt * stepSpeed * 3.0f;
        troll.moving = true;
        if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
        {
            ResolveFootUnitSceneCollisions(troll, 0.72f);
        }
        return true;
    }

    if (troll.specialCooldown <= 0.0f)
    {
        if (!troll.introSpecialUsed && distance <= 5.2f)
        {
            troll.introSpecialUsed = true;
            StartTrollSpecial(troll, TrollSpecialState::Roar, target);
            return true;
        }
        if (distance <= 3.85f)
        {
            StartTrollSpecial(troll, ChooseTrollCloseAttack(troll, distance, berserk), target);
            return true;
        }
        if (!berserk && distance > 5.2f && distance < 15.5f && troll.reload <= 0.0f)
        {
            StartTrollSpecial(troll, TrollSpecialState::ThrowRock, target);
            return true;
        }
        if (distance < 5.0f)
        {
            StartTrollSpecial(troll, TrollSpecialState::GroundSlam, target);
            return true;
        }
    }

    if (distance > 2.35f)
    {
        const XMFLOAT3 direction = Direction2D(troll.position, targetPos);
        const float speed = (berserk ? 3.10f : 2.35f) * (troll.slowTimer > 0.0f ? 0.58f : 1.0f);
        troll.position.x += direction.x * speed * dt;
        troll.position.z += direction.z * speed * dt;
        troll.yaw = std::atan2(direction.x, direction.z);
        troll.moveAnim += dt * speed * 3.6f;
        troll.moving = true;
        if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
        {
            ResolveFootUnitSceneCollisions(troll, 0.72f);
        }
        return true;
    }

    if (troll.meleeCooldown <= 0.0f)
    {
        StartTrollSpecial(troll, ChooseTrollCloseAttack(troll, distance, berserk), target);
    }
    return true;
}

int MonsterScaledDamage(const FootUnit& unit, float multiplier = 1.0f)
{
    const MonsterCombatProfile& profile = MonsterProfile(unit.kind);
    float enraged = 1.0f;
    if (profile.large && unit.health > 0 && unit.health <= std::max(1, unit.maxHealth) * 3 / 10)
    {
        enraged = 1.24f;
    }
    return std::max(1, static_cast<int>(std::round(
        static_cast<float>(profile.baseDamage + unit.tier * 4) * multiplier * enraged)));
}

void DamageMonsterTarget(FootUnit& monster, int target, int damage, float knockback, bool unblockable = false, float slowSeconds = 0.0f)
{
    if (target == -2)
    {
        DamagePlayer(damage, monster.position, knockback, unblockable);
        if (slowSeconds > 0.0f) ApplyTrollControlToPlayer(0.10f, slowSeconds);
    }
    else if (target >= 0 && target < static_cast<int>(g_game.footUnits.size()))
    {
        DamageFootUnit(static_cast<size_t>(target), damage, monster.position, knockback, true);
        if (slowSeconds > 0.0f && g_game.footUnits[static_cast<size_t>(target)].alive)
            ApplyTrollControlToFootUnit(g_game.footUnits[static_cast<size_t>(target)], 0.10f, slowSeconds);
    }
}

void ReleaseMonsterAction(FootUnit& monster)
{
    const int state = monster.specialState;
    const int target = monster.specialTarget;
    monster.specialApplied = true;
    monster.specialState = 0;
    const MonsterCombatProfile& profile = MonsterProfile(monster.kind);
    const XMFLOAT3 targetPos = TrollTargetPosition(target);
    switch (monster.kind)
    {
    case FootUnitKind::DrownedDeckhand:
    case FootUnitKind::TideTouchedIslander:
        if (IsPointInForwardArc(monster.position, monster.yaw, targetPos, profile.attackRange + 0.25f, 1.45f))
            DamageMonsterTarget(monster, target, MonsterScaledDamage(monster, monster.attackVariant == 1 ? 1.18f : 1.0f), 1.65f);
        break;
    case FootUnitKind::BilgeCrawler:
        if (IsPointInForwardArc(monster.position, monster.yaw, targetPos, 1.45f, 1.05f))
            DamageMonsterTarget(monster, target, MonsterScaledDamage(monster, monster.attackVariant == 2 ? 1.35f : 1.0f), 1.25f, false, 0.75f);
        break;
    case FootUnitKind::TideMutant:
        if (state == 24)
        {
            ApplyTrollAreaControl(monster, 4.2f, 0.72f);
            g_game.effects.push_back({monster.position, Color(0.18f, 0.84f, 0.45f), 0.0f, 0.58f, 3.8f});
        }
        else if (state == 23)
        {
            ApplyTrollSplashDamage(monster, monster.position, 2.25f, MonsterScaledDamage(monster, 1.32f), 3.0f, 0.24f);
            SpawnMaterialExplosion(monster.position, 0.82f, 1.75f, monster.yaw, ExplosionStyle::GroundImpact);
        }
        else
            ApplyTrollArcDamage(monster, 2.25f, state == 22 ? 2.75f : 1.65f, MonsterScaledDamage(monster, state == 22 ? 1.18f : 1.0f), 2.8f);
        break;
    case FootUnitKind::AnchorOgre:
        if (state == 34)
        {
            ApplyTrollAreaControl(monster, 5.0f, 0.55f);
            g_game.effects.push_back({monster.position, Color(0.10f, 0.86f, 0.82f), 0.0f, 0.78f, 4.2f});
        }
        else if (state == 32)
        {
            const XMFLOAT3 forward = ShipForward(monster.yaw);
            const XMFLOAT3 center{monster.position.x + forward.x * 2.1f, monster.position.y, monster.position.z + forward.z * 2.1f};
            ApplyTrollSplashDamage(monster, center, 2.65f, MonsterScaledDamage(monster, 1.48f), 5.2f, 0.68f, 0.0f, true);
            SpawnMaterialExplosion(center, 1.35f, 2.8f, monster.yaw, ExplosionStyle::GroundImpact);
        }
        else if (state == 31)
        {
            ApplyTrollSplashDamage(monster, monster.position, 4.15f, MonsterScaledDamage(monster, 1.05f), 4.2f, 0.22f);
            TriggerCameraImpulse(CameraImpulseKind::EnemyHeavy, 0.10f, 74.0f, 0.18f);
        }
        else
        {
            ApplyTrollArcDamage(monster, 4.15f, 1.75f, MonsterScaledDamage(monster, 1.22f), 4.8f, 0.22f, 0.0f, state == 30);
            TriggerCameraImpulse(CameraImpulseKind::EnemyHeavy, 0.10f, 74.0f, 0.18f);
        }
        break;
    case FootUnitKind::SeaWitch:
        if (state == 42)
        {
            MonsterTidePool pool;
            pool.position = targetPos;
            pool.position.y = SceneVisualGroundY(pool.position) + 0.02f;
            pool.damage = MonsterScaledDamage(monster, 0.55f);
            pool.team = monster.team;
            g_game.monsterTidePools.push_back(pool);
        }
        else if (state == 41)
        {
            ApplyTrollArcDamage(monster, 5.4f, 1.45f, MonsterScaledDamage(monster, 0.90f), 2.4f, 0.18f, 1.4f);
        }
        else
        {
            MonsterSpellProjectile spell;
            const XMFLOAT3 direction = Direction2D(monster.position, targetPos);
            spell.position = {monster.position.x + direction.x * 0.45f, monster.position.y + 1.15f, monster.position.z + direction.z * 0.45f};
            spell.velocity = {direction.x * 8.8f, 0.15f, direction.z * 8.8f};
            spell.damage = MonsterScaledDamage(monster, 0.86f);
            spell.team = monster.team;
            g_game.monsterSpells.push_back(spell);
        }
        break;
    default: break;
    }
    monster.actionStateTimer = profile.large ? 0.92f : 0.48f;
    monster.meleeCooldown = std::max(monster.meleeCooldown, profile.attackCooldown);
}

bool HasMonsterMeleeSlot(UnitTeam team, int target)
{
    int count = 0;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive && unit.team == team && unit.specialTarget == target && unit.specialState >= 20 && unit.specialState < 40)
        {
            if (++count >= 2) return false;
        }
    }
    return true;
}

bool UpdateMonsterCombat(FootUnit& monster, size_t unitIndex, int target, const XMFLOAT3& targetPos, float distance, float dt)
{
    (void)unitIndex;
    const MonsterCombatProfile& profile = MonsterProfile(monster.kind);
    if (!IsMonsterKind(monster.kind) || monster.team != UnitTeam::Enemy) return false;
    if (monster.statusTimer > 0.0f || monster.staggerTimer > 0.0f)
    {
        monster.moving = false;
        return true;
    }
    if (monster.specialState >= 20)
    {
        monster.moving = false;
        const XMFLOAT3 desired = Direction2D(monster.position, targetPos);
        monster.yaw = std::atan2(desired.x, desired.z);
        if (monster.windupTimer <= 0.0f && !monster.specialApplied) ReleaseMonsterAction(monster);
        return true;
    }
    if (monster.actionStateTimer > 0.0f)
    {
        monster.moving = false;
        return true;
    }

    const auto startAction = [&](int state, float windup, float cooldown, int variant)
    {
        monster.specialState = state;
        monster.specialTarget = target;
        monster.specialApplied = false;
        monster.windupTimer = windup;
        monster.windupDuration = windup;
        monster.specialCooldown = cooldown;
        monster.meleeCooldown = windup + 0.34f;
        monster.meleeAnim = windup + 0.42f;
        monster.attackVariant = variant;
        monster.moving = false;
    };

    if (monster.kind == FootUnitKind::SeaWitch)
    {
        if (monster.specialCooldown <= 0.0f && distance <= 12.5f)
        {
            const int cast = monster.attackChainStep++ % 3;
            startAction(40 + cast, cast == 2 ? 1.05f : 0.72f, cast == 2 ? 4.8f : 2.2f, cast);
            return true;
        }
        XMFLOAT3 direction = Direction2D(monster.position, targetPos);
        if (distance < 5.0f) { direction.x = -direction.x; direction.z = -direction.z; }
        if (distance < 5.0f || distance > 9.5f)
        {
            monster.position.x += direction.x * profile.moveSpeed * dt;
            monster.position.z += direction.z * profile.moveSpeed * dt;
            monster.yaw = std::atan2(Direction2D(monster.position, targetPos).x, Direction2D(monster.position, targetPos).z);
            monster.moveAnim += dt * profile.moveSpeed * 3.5f;
            monster.moving = true;
        }
        return true;
    }

    const bool largeBerserk = profile.large && monster.health <= std::max(1, monster.maxHealth) * 3 / 10;
    if (monster.kind == FootUnitKind::TideMutant && !monster.introSpecialUsed && distance <= 5.0f)
    {
        monster.introSpecialUsed = true;
        startAction(24, 0.76f, 5.5f, 0);
        return true;
    }
    if (monster.kind == FootUnitKind::AnchorOgre && largeBerserk && !monster.introSpecialUsed)
    {
        monster.introSpecialUsed = true;
        startAction(34, 1.05f, 3.8f, 2);
        g_game.effects.push_back({monster.position, Color(0.12f, 0.82f, 0.72f), 0.0f, 0.72f, 2.6f});
        return true;
    }
    if (distance <= profile.attackRange && monster.specialCooldown <= 0.0f && monster.meleeCooldown <= 0.0f &&
        (profile.large || HasMonsterMeleeSlot(monster.team, target)))
    {
        const int variant = monster.attackChainStep++ % 3;
        if (monster.kind == FootUnitKind::AnchorOgre)
            startAction(30 + variant, largeBerserk ? (variant == 2 ? 0.72f : 0.46f) : (variant == 2 ? 1.05f : 0.68f), 1.55f, variant);
        else if (monster.kind == FootUnitKind::TideMutant)
            startAction(21 + variant, variant == 2 ? 0.76f : 0.44f, variant == 2 ? 2.6f : 1.25f, variant);
        else
            startAction(20 + variant, monster.kind == FootUnitKind::BilgeCrawler ? 0.36f : 0.40f, profile.attackCooldown, variant);
        return true;
    }
    if (monster.kind == FootUnitKind::BilgeCrawler && distance > 1.45f && distance < 3.8f && monster.specialCooldown <= 0.0f)
    {
        const XMFLOAT3 leap = Direction2D(monster.position, targetPos);
        monster.position.x += leap.x * 1.15f;
        monster.position.z += leap.z * 1.15f;
        startAction(22, 0.28f, 2.45f, 2);
        return true;
    }
    if (distance > profile.attackRange * 0.76f)
    {
        const XMFLOAT3 direction = Direction2D(monster.position, targetPos);
        const float speed = profile.moveSpeed * (largeBerserk ? 1.25f : 1.0f) * (monster.slowTimer > 0.0f ? 0.58f : 1.0f);
        monster.position.x += direction.x * speed * dt;
        monster.position.z += direction.z * speed * dt;
        monster.yaw = std::atan2(direction.x, direction.z);
        monster.moveAnim += dt * speed * 3.8f;
        monster.moving = true;
        if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions()) ResolveFootUnitSceneCollisions(monster, profile.collisionRadius);
    }
    return true;
}

void UpdateMonsterSpells(float dt)
{
    for (MonsterSpellProjectile& spell : g_game.monsterSpells)
    {
        spell.age += dt;
        spell.position.x += spell.velocity.x * dt;
        spell.position.y += spell.velocity.y * dt;
        spell.position.z += spell.velocity.z * dt;
        bool hit = spell.position.y <= SceneVisualGroundY(spell.position) + 0.12f;
        if (g_game.playerHealth > 0 && AreEnemies(spell.team, UnitTeam::Player) && Length2D(spell.position, g_game.captainPosition) <= spell.radius + kCaptainCollisionRadius)
        {
            DamagePlayer(spell.damage, spell.position, 1.8f, false);
            g_game.playerSlowTimer = std::max(g_game.playerSlowTimer, 1.4f);
            hit = true;
        }
        for (size_t i = 0; !hit && i < g_game.footUnits.size(); ++i)
        {
            FootUnit& unit = g_game.footUnits[i];
            if (unit.alive && AreEnemies(spell.team, unit.team) && Length2D(spell.position, unit.position) <= spell.radius + 0.38f)
            {
                DamageFootUnit(i, spell.damage, spell.position, 1.8f, true);
                hit = true;
            }
        }
        if (hit)
        {
            g_game.effects.push_back({spell.position, Color(0.10f, 0.86f, 0.82f), 0.0f, 0.42f, 1.45f});
            spell.age = spell.duration;
        }
    }
    g_game.monsterSpells.erase(std::remove_if(g_game.monsterSpells.begin(), g_game.monsterSpells.end(), [](const MonsterSpellProjectile& spell) { return spell.age >= spell.duration; }), g_game.monsterSpells.end());

    for (MonsterTidePool& pool : g_game.monsterTidePools)
    {
        pool.age += dt;
        pool.damageTimer += dt;
        if (pool.age < 0.72f || pool.damageTimer < 0.65f) continue;
        pool.damageTimer = 0.0f;
        if (g_game.playerHealth > 0 && AreEnemies(pool.team, UnitTeam::Player) && Length2D(pool.position, g_game.captainPosition) <= pool.radius)
        {
            DamagePlayer(pool.damage, pool.position, 0.45f, false);
            g_game.playerSlowTimer = std::max(g_game.playerSlowTimer, 0.9f);
        }
        for (size_t i = 0; i < g_game.footUnits.size(); ++i)
        {
            FootUnit& unit = g_game.footUnits[i];
            if (unit.alive && AreEnemies(pool.team, unit.team) && Length2D(pool.position, unit.position) <= pool.radius)
                DamageFootUnit(i, pool.damage, pool.position, 0.45f, true);
        }
    }
    g_game.monsterTidePools.erase(std::remove_if(g_game.monsterTidePools.begin(), g_game.monsterTidePools.end(), [](const MonsterTidePool& pool) { return pool.age >= pool.duration; }), g_game.monsterTidePools.end());
}

bool HasActiveMeleeSlot(UnitTeam team, int target, int limit)
{
    if (limit <= 0) return false;
    int count = 0;
    for (const FootUnit& other : g_game.footUnits)
    {
        if (!other.alive || other.team != team || other.specialTarget != target)
        {
            continue;
        }
        if ((other.specialState >= 10 && other.specialState <= 11) || other.windupTimer > 0.0f)
        {
            // Only availability matters; later matches cannot reopen a slot.
            if (++count >= limit) return false;
        }
    }
    return true;
}

int CombatMeleeSlotLimit(UnitTeam team, int target)
{
    if (team == UnitTeam::Enemy && target == -2)
    {
        return 2;
    }
    return team == UnitTeam::Ally ? 2 : 1;
}

int FindFootCombatTarget(const FootUnit& attacker, float maxRange)
{
    int best = -1;
    float bestScore = maxRange;
    // Decisions remain sequential: rebuild counts for each attacker, not once
    // per frame. This call does not change any unit's team/alive/target fields.
    static std::vector<int> targetCounts;
    bool countsReady = false;
    int captainTargetCount = 0;
    const auto countTargeting = [&](int target)
    {
        if (!countsReady)
        {
            targetCounts.assign(g_game.footUnits.size(), 0);
            for (const FootUnit& other : g_game.footUnits)
            {
                if (!other.alive || other.team != attacker.team) continue;
                if (other.specialTarget == -2) ++captainTargetCount;
                else if (other.specialTarget >= 0 &&
                    static_cast<size_t>(other.specialTarget) < targetCounts.size())
                    ++targetCounts[static_cast<size_t>(other.specialTarget)];
            }
            countsReady = true;
        }
        // Callers request only the captain or an index from the current loop.
        return target == -2 ? captainTargetCount : targetCounts[static_cast<size_t>(target)];
    };
    if (!PirateControlledCreature::OwnsPlayer() && AreEnemies(attacker.team, UnitTeam::Player) && g_game.playerHealth > 0 && NavalGuardCanReachCaptain(attacker))
    {
        const float distance = Length2D(attacker.position, g_game.captainPosition);
        const float score = distance + static_cast<float>(countTargeting(-2)) * 1.15f;
        if (score < bestScore)
        {
            bestScore = score;
            best = -2;
        }
    }
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        const FootUnit& candidate = g_game.footUnits[i];
        if (NavalRuntimeActive() && candidate.navalGangwayCrossing) continue;
        if (NavalActorAttached(attacker) && candidate.navalFrameShip != attacker.navalFrameShip) continue;
        if (!candidate.alive || !AreEnemies(attacker.team, candidate.team) || (candidate.team == UnitTeam::Enemy && !candidate.hostile))
        {
            continue;
        }
        const float distance = Length2D(attacker.position, candidate.position);
        if (distance > maxRange)
        {
            continue;
        }
        const float pressure = static_cast<float>(countTargeting(static_cast<int>(i))) *
            (NavalActorAttached(attacker) ? 2.40f : 1.35f);
        const float woundedBonus = (1.0f - Clamp01(static_cast<float>(candidate.health) / static_cast<float>(std::max(1, candidate.maxHealth)))) * 0.45f;
        const float score = distance + pressure - woundedBonus;
        if (score < bestScore)
        {
            bestScore = score;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool HasUnresolvedCrewCasualties()
{
    return std::any_of(g_game.footUnits.begin(), g_game.footUnits.end(), [](const FootUnit& unit)
    {
        return unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead;
    });
}

bool BeginPlayerCrewRescue(int)
{
    // Retain the closed boundary used by the static naval connection contract.
    return false;
}

void RemoveCrewMemberAndRemap(int removedCrewIndex)
{
    const int count = ActiveCrewCount();
    if (removedCrewIndex < 0 || removedCrewIndex >= count) return;
    if(g_cabinMenu.open)CloseCabinMenu();
    for (int i = removedCrewIndex; i + 1 < count; ++i)
    {
        g_game.crewMembers[static_cast<size_t>(i)] = g_game.crewMembers[static_cast<size_t>(i + 1)];
        g_game.crewEquipment[static_cast<size_t>(i)] = g_game.crewEquipment[static_cast<size_t>(i + 1)];
        g_game.deckCrewPositions[static_cast<size_t>(i)] = g_game.deckCrewPositions[static_cast<size_t>(i + 1)];
        g_game.deckCrewAreas[static_cast<size_t>(i)] = g_game.deckCrewAreas[static_cast<size_t>(i + 1)];
    }
    g_game.crewMembers[static_cast<size_t>(count - 1)] = {};
    g_game.crewEquipment[static_cast<size_t>(count - 1)] = {};
    g_game.deckCrewPositions[static_cast<size_t>(count - 1)] = {};
    g_game.deckCrewAreas[static_cast<size_t>(count - 1)] = ShipArea::Deck;
    g_game.crew.sailors = std::max(0, g_game.crew.sailors - 1);
    g_game.crewSelection = std::clamp(g_game.crewSelection, 0, std::max(0, g_game.crew.sailors - 1));
    g_game.footUnits.erase(std::remove_if(g_game.footUnits.begin(), g_game.footUnits.end(), [removedCrewIndex](const FootUnit& unit)
    {
        return unit.team == UnitTeam::Ally && unit.crewIndex == removedCrewIndex && unit.crewLifeState == CrewCombatLifeState::Dead;
    }), g_game.footUnits.end());
    for (FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Ally && unit.crewIndex > removedCrewIndex) --unit.crewIndex;
}

void FinalizeAllPermanentCrewDeaths()
{
    std::vector<int> removals;
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead && unit.crewIndex >= 0)
        {
            SpawnCrewCorpseLoot(unit);
            removals.push_back(unit.crewIndex);
        }
    }
    std::sort(removals.begin(), removals.end(), std::greater<int>());
    removals.erase(std::unique(removals.begin(), removals.end()), removals.end());
    for (const int crewIndex : removals) RemoveCrewMemberAndRemap(crewIndex);
}

void UpdateCrewCasualties(float dt)
{
    for (FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead)
            unit.deathAnimationTimer += dt;
    // Preserve the existing safe roster-remap boundary while combat is active.
    if (!HasActiveCombatThreat())
    {
        std::vector<int> removals;
        for (const FootUnit& unit : g_game.footUnits)
            if (unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead &&
                unit.deathAnimationTimer >= 3.2f && unit.crewIndex >= 0)
                removals.push_back(unit.crewIndex);
        std::sort(removals.begin(), removals.end(), std::greater<int>());
        removals.erase(std::unique(removals.begin(), removals.end()), removals.end());
        for (const int crewIndex : removals) RemoveCrewMemberAndRemap(crewIndex);
    }
}

void ResetFootUnitMeleeContactTracking(FootUnit& unit)
{
    unit.meleeContactAccumulator = 0.0f;
    unit.meleeContactAttackProgress = 0.0f;
    unit.meleeContactBaselineValid = false;
    unit.meleeLogicPrevious = {};
    unit.meleeLogicCurrent = {};
    unit.meleePlayerGuardPrevious = {};
    unit.meleePlayerGuardCurrent = {};
    unit.meleePlayerGuardYaw = g_game.camera.yaw;
    unit.meleeRenderedBlade = {};
    unit.meleeClashDebug = {};
    unit.meleeBodyDebug = {};
    unit.meleeClashEvent = {};
    unit.meleeClashResolvedSerial = -1;
    unit.meleeBodyResolvedSerial = -1;
    unit.meleeGuardBrokenThisAttack = false;
    unit.meleePreviousPlayerPosition = CaptainWorldPosition();
}

WeaponFamily FootUnitCommittedMeleeFamily(
    const FootUnit& unit,
    size_t unitIndex)
{
    int itemIndex = FootUnitMeleeDisplayItemIndex(unit.kind, unit.tier);
    if (unit.team == UnitTeam::Ally)
    {
        const Equipment& equipment = CrewEquipmentFor(unitIndex);
        itemIndex = equipment.melee;
    }
    return IsValidItemIndex(itemIndex) &&
        Item(itemIndex).kind == ItemKind::Melee
        ? MeleeWeaponFamily(Item(itemIndex), true)
        : WeaponFamily::Cutlass;
}

void BeginFootUnitBasicMeleeAttack(
    FootUnit& unit,
    WeaponFamily family,
    const XMFLOAT3& targetPosition)
{
    ++unit.meleeAttackSerial;
    ResetFootUnitMeleeContactTracking(unit);
    const XMFLOAT3 direction = Direction2D(unit.position, targetPosition);
    const float targetYaw = std::atan2(direction.x, direction.z);
    const HumanoidMeleeActionDefinition& definition =
        HumanoidMeleeActionDefinitionFor(family, unit.attackVariant);
    unit.meleeActionFamily = family;
    unit.meleeActionOriginYaw = targetYaw;
    unit.meleeActionYaw = targetYaw;
    unit.meleeActionTarget = targetPosition;
    unit.meleeActionStartDistance = Length2D(unit.position, targetPosition);
    unit.meleeActionRootDriveApplied = 0.0f;
    unit.meleeActionBasisValid = definition.clipPath != nullptr;
    unit.yaw = targetYaw;
}

void UpdateFootUnitBasicMeleeMotion(
    FootUnit& unit,
    WeaponFamily family,
    const XMFLOAT3& targetPosition,
    float progress,
    float fixedStepSeconds)
{
    const HumanoidMeleeActionDefinition& definition =
        HumanoidMeleeActionDefinitionFor(family, unit.attackVariant);
    if (!unit.meleeActionBasisValid)
    {
        const XMFLOAT3 direction = Direction2D(unit.position, targetPosition);
        const float yaw = std::atan2(direction.x, direction.z);
        unit.meleeActionOriginYaw = yaw;
        unit.meleeActionYaw = yaw;
        unit.meleeActionTarget = targetPosition;
        unit.meleeActionStartDistance = Length2D(unit.position, targetPosition);
        unit.meleeActionRootDriveApplied = 0.0f;
        unit.meleeActionBasisValid = true;
    }

    // Track only during readable anticipation/early commitment.  Contact and
    // follow-through keep the submitted attack plane, so circling the enemy
    // remains a real dodge rather than causing a last-frame homing slash.
    if (progress < definition.turnLockProgress)
    {
        unit.meleeActionTarget = targetPosition;
        const XMFLOAT3 direction = Direction2D(unit.position, targetPosition);
        const float targetYaw = std::atan2(direction.x, direction.z);
        const float correction = std::clamp(
            WrapAngle(targetYaw - unit.meleeActionOriginYaw),
            -definition.maximumYawCorrection,
            definition.maximumYawCorrection);
        const float desiredYaw = WrapAngle(
            unit.meleeActionOriginYaw + correction);
        const float remaining = WrapAngle(desiredYaw - unit.meleeActionYaw);
        const float turnFade = 1.0f - SmoothStep01(Clamp01(
            progress / std::max(0.001f, definition.turnLockProgress)));
        const float maximumStep =
            (2.2f + turnFade * 7.2f) * std::max(0.0f, fixedStepSeconds);
        unit.meleeActionYaw = WrapAngle(
            unit.meleeActionYaw +
            std::clamp(remaining, -maximumStep, maximumStep));
    }
    unit.yaw = unit.meleeActionYaw;

    // Author-controlled gameplay drive moves the collision capsule and is
    // applied exactly once.  The source clip's horizontal Root Motion remains
    // stripped, preventing double movement and recovery snaps.
    const float desiredDrive = HumanoidMeleeRootDriveAt(definition, progress);
    const float driveDelta = std::max(
        0.0f,
        desiredDrive - unit.meleeActionRootDriveApplied);
    if (driveDelta > 0.00001f)
    {
        const XMFLOAT3 forward = ShipForward(unit.meleeActionYaw);
        unit.position.x += forward.x * driveDelta;
        unit.position.z += forward.z * driveDelta;
        unit.meleeActionRootDriveApplied += driveDelta;
        if (NavalActorAttached(unit) || IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
        {
            ResolveFootUnitSceneCollisions(unit, 0.38f);
        }
        else
        {
            unit.position.x = std::clamp(unit.position.x, -29.0f, 29.0f);
            unit.position.z = std::clamp(unit.position.z, -18.8f, 20.5f);
        }
    }
}

MeleeWeaponSegment EvaluatePlayerGuardMeleeSegmentAt(
    const XMFLOAT3& /*playerPosition*/,
    float /*guardYaw*/)
{
    // Preserve the existing third-person baseline in both views: no extra
    // camera-relative guard segment. Enemy blade/body contact and the existing
    // non-physical attack fallback are unchanged (no new facing-guard fallback).
    return {};
}

MeleeWeaponSegment EvaluatePlayerGuardMeleeSegment()
{
    return EvaluatePlayerGuardMeleeSegmentAt(
        CaptainWorldPosition(), g_game.camera.yaw);
}

MeleeWeaponSegment EvaluateFootUnitBasicMeleeSegment(
    const FootUnit& unit,
    float attackProgress)
{
    MeleeWeaponSegment segment;
    if (!unit.alive || unit.team != UnitTeam::Enemy ||
        IsMonsterKind(unit.kind) || unit.kind == FootUnitKind::Troll ||
        attackProgress < 0.0f || attackProgress > 1.0f)
    {
        return segment;
}

    const int meleeItemIndex = FootUnitMeleeDisplayItemIndex(unit.kind, unit.tier);
    if (!IsValidItemIndex(meleeItemIndex) ||
        Item(meleeItemIndex).kind != ItemKind::Melee)
    {
        return segment;
}
    const WeaponFamily meleeFamily = MeleeWeaponFamily(
        Item(meleeItemIndex), true);
    HumanoidMeleePoseSample actionSample;
    if (!SampleHumanoidNormalMeleeAction(
            meleeFamily,
            unit.attackVariant,
            attackProgress,
            actionSample))
    {
        return segment;
    }
    if (!actionSample.contactWindowOpen)
    {
        return segment;
    }
    const CubeRigModelPose& modelPose = actionSample.modelPose;

    float unitScale = unit.kind == FootUnitKind::PirateBrute
        ? 0.57f
        : 0.48f;
    if (unit.kind == FootUnitKind::PirateRaider)
    {
        unitScale = 0.44f;
    }
    else if (unit.kind == FootUnitKind::PirateSaboteur)
    {
        unitScale = 0.51f;
    }
    const XMFLOAT3 visualScale = ApplyEditorScale(
        {unitScale,
         unitScale * (unit.panicTimer > 0.0f ? 0.82f : 1.0f),
         unitScale},
        EditorTarget::Crew);
    constexpr float rigToPirateScale = 0.66f;
    const XMMATRIX actorWorld =
        XMMatrixScaling(
            visualScale.x * rigToPirateScale,
            visualScale.y * rigToPirateScale,
            visualScale.z * rigToPirateScale) *
        XMMatrixRotationY(unit.yaw) *
        XMMatrixTranslation(
            unit.position.x,
            unit.position.y - 0.03f * visualScale.y,
            unit.position.z);
    const float weaponScale = meleeFamily == WeaponFamily::Long
        ? 1.28f
        : (meleeFamily == WeaponFamily::Heavy
            ? 1.08f
            : (meleeFamily == WeaponFamily::LightBlade ? 0.92f : 1.18f));
    Object weapon;
    SetObjectWorldOverride(
        weapon,
        XMMatrixScaling(weaponScale, weaponScale, weaponScale) *
            modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)] *
            actorWorld);
    const float rootHeight = meleeFamily == WeaponFamily::Long
        ? 0.68f
        : (meleeFamily == WeaponFamily::Heavy ? 0.48f : 0.42f);
    const float tipHeight = MeleeWeaponTrailTipHeight(
        meleeFamily, meleeItemIndex);
    segment.root = TransformWeaponTrailPoint(
        weapon, {0.0f, rootHeight, 0.0f});
    segment.tip = TransformWeaponTrailPoint(
        weapon, {0.0f, tipHeight, 0.0f});
    segment.radius = 0.065f;
    segment.valid = true;
    return segment;
}

struct FootUnitMeleeContactStep
{
    MeleeContactSweepResult clash{};
    MeleeBodySweepResult body{};
};

FootUnitMeleeContactStep UpdateFootUnitMeleeContactDebug(
    FootUnit& unit,
    float previousAttackProgress,
    float attackProgress,
    float fixedStepSeconds)
{
    const MeleeWeaponSegment enemyCurrent = EvaluateFootUnitBasicMeleeSegment(
        unit, attackProgress);
    const XMFLOAT3 playerPosition = CaptainWorldPosition();
    const MeleeWeaponSegment livePlayerGuard =
        EvaluatePlayerGuardMeleeSegmentAt(playerPosition, g_game.camera.yaw);
    if (livePlayerGuard.valid &&
        (!unit.meleeContactBaselineValid ||
            !unit.meleePlayerGuardPrevious.valid))
    {
        unit.meleePlayerGuardYaw = g_game.camera.yaw;
    }
    MeleeWeaponSegment playerCurrent = livePlayerGuard.valid
        ? EvaluatePlayerGuardMeleeSegmentAt(
            playerPosition, unit.meleePlayerGuardYaw)
        : MeleeWeaponSegment{};

    if (!unit.meleeContactBaselineValid)
    {
        unit.meleeLogicPrevious = EvaluateFootUnitBasicMeleeSegment(
            unit, previousAttackProgress);
        if (!unit.meleeLogicPrevious.valid)
        {
            unit.meleeLogicPrevious = enemyCurrent;
        }
        unit.meleePlayerGuardPrevious = playerCurrent;
        unit.meleePreviousPlayerPosition = playerPosition;
        unit.meleeContactBaselineValid = enemyCurrent.valid;
    }

    unit.meleeLogicCurrent = enemyCurrent;
    unit.meleePlayerGuardCurrent = playerCurrent;
    unit.meleeContactAttackProgress = attackProgress;
    const MeleeContactSweepResult clashSample = SweepMeleeWeaponSegments(
        unit.meleeLogicPrevious,
        unit.meleeLogicCurrent,
        unit.meleePlayerGuardPrevious,
        unit.meleePlayerGuardCurrent,
        fixedStepSeconds);
    // Keep the first real impact visible for the remainder of this attack.
    // A one-tick contact at 60 Hz is otherwise too brief to inspect by eye.
    if (!unit.meleeClashDebug.contact || clashSample.contact)
    {
        unit.meleeClashDebug = clashSample;
    }

    // A small damage-only skin accounts for clothing/body volume and keeps the
    // authored blade from needing pixel-perfect centre-line overlap. Weapon
    // clash radii stay unchanged, so this cannot create an air block.
    constexpr float bodyRadius = kCaptainCollisionRadius + 0.08f;
    constexpr float bodyBottomOffset =
        std::min(bodyRadius, kCaptainCapsuleHeight * 0.5f);
    constexpr float bodyTopOffset =
        std::max(kCaptainCapsuleHeight - bodyRadius, kCaptainCapsuleHeight * 0.5f);
    const XMFLOAT3 previousBodyBottom{
        unit.meleePreviousPlayerPosition.x,
        unit.meleePreviousPlayerPosition.y + bodyBottomOffset,
        unit.meleePreviousPlayerPosition.z};
    const XMFLOAT3 previousBodyTop{
        unit.meleePreviousPlayerPosition.x,
        unit.meleePreviousPlayerPosition.y + bodyTopOffset,
        unit.meleePreviousPlayerPosition.z};
    const XMFLOAT3 currentBodyBottom{
        playerPosition.x,
        playerPosition.y + bodyBottomOffset,
        playerPosition.z};
    const XMFLOAT3 currentBodyTop{
        playerPosition.x,
        playerPosition.y + bodyTopOffset,
        playerPosition.z};
    unit.meleeBodyDebug = SweepMeleeWeaponAgainstBodyCapsule(
        unit.meleeLogicPrevious,
        unit.meleeLogicCurrent,
        previousBodyBottom,
        previousBodyTop,
        currentBodyBottom,
        currentBodyTop,
        bodyRadius);

    unit.meleeLogicPrevious = unit.meleeLogicCurrent;
    unit.meleePlayerGuardPrevious = unit.meleePlayerGuardCurrent;
    unit.meleePreviousPlayerPosition = playerPosition;
    unit.meleeContactSimulationTime += fixedStepSeconds;
    return {clashSample, unit.meleeBodyDebug};
}

WeaponClashEvent BuildWeaponClashEvent(
    const FootUnit& unit,
    size_t unitIndex,
    const MeleeContactSweepResult& clash)
{
    WeaponClashEvent event;
    event.attackerIndex = static_cast<int>(unitIndex);
    event.attackSerial = unit.meleeAttackSerial;
    event.contactPoint = clash.contactPoint;
    event.contactNormal = clash.contactNormal;
    event.enemyBladeVelocity = clash.enemyBladeVelocity;
    event.playerBladeVelocity = clash.playerBladeVelocity;
    event.relativeVelocity = MeleeSubtract(
        clash.enemyBladeVelocity, clash.playerBladeVelocity);
    event.incomingDirection = MeleeNormalize(
        clash.enemyBladeVelocity,
        Direction2D(unit.position, CaptainWorldPosition()));
    event.impactSpeed = clash.impactSpeed;
    event.playerBladeT = clash.playerBladeT;
    event.enemyBladeT = clash.enemyBladeT;
    event.contactTimeInStep = clash.toi;
    event.valid = clash.contact;
    return event;
}

PlayerDefenseResult ResolvePlayerWeaponClash(
    FootUnit& unit,
    size_t unitIndex,
    int damage,
    float knockback,
    const MeleeContactSweepResult& clash,
    float fixedStepSeconds)
{
    WeaponClashEvent event = BuildWeaponClashEvent(
        unit, unitIndex, clash);
    // UpdateWalking has already advanced the variable-frame parry timer. Rewind
    // to the actual contact TOI inside this fixed combat step.
    const float parryTimerAtContact = g_game.playerParryWindowTimer +
        (1.0f - Clamp01(clash.toi)) * fixedStepSeconds;
    if (parryTimerAtContact > 0.0f)
    {
        event.quality = WeaponClashQuality::PerfectParry;
        unit.meleeClashEvent = event;
        unit.meleeClashResolvedSerial = unit.meleeAttackSerial;
        g_game.stamina = std::min(PlayerMaxStamina(), g_game.stamina + 0.08f);
        ApplyPlayerCombatHitStop(0.055f);
        ApplyFootUnitCombatHitStop(unit, 0.055f);
        TriggerCameraImpulse(
            CameraImpulseKind::MeleeHit, 0.080f, 104.0f, 0.14f);
        g_game.playerParryRecoilTimer = 0.24f;
        g_game.playerGuardImpactTimer = 0.18f;
        HitEffect effect{
            clash.contactPoint,
            Color(1.0f, 0.84f, 0.24f),
            0.0f,
            0.20f,
            1.45f};
        effect.style = HitEffectStyle::Parry;
        g_game.effects.push_back(effect);
        g_game.playerParryCounterWindowTimer = 0.55f;
        g_game.playerParryCounterTarget = static_cast<int>(unitIndex);
        LogMessage(L"Perfect weapon parry.");
        return PlayerDefenseResult::Parried;
    }

    const float impactWeight = Clamp01(clash.impactSpeed / 10.0f);
    const float leverageWeight =
        0.90f + impactWeight * 0.18f + Clamp01(clash.playerBladeT) * 0.08f;
    const float guardCost = std::clamp(
        (0.075f + static_cast<float>(damage) * 0.0055f + knockback * 0.010f) *
            leverageWeight,
        0.09f,
        0.30f) * PlayerGuardStaminaCostMultiplier();
    if (g_game.stamina > guardCost)
    {
        event.quality = WeaponClashQuality::Block;
        unit.meleeClashEvent = event;
        unit.meleeClashResolvedSerial = unit.meleeAttackSerial;
        SpendPlayerStamina(guardCost);
        g_game.playerControlLockTimer = std::max(
            g_game.playerControlLockTimer, 0.10f);
        g_game.playerGuardImpactTimer = 0.20f;
        ApplyPlayerCombatHitStop(0.032f);
        ApplyFootUnitCombatHitStop(unit, 0.032f);
        HitEffect effect{
            clash.contactPoint,
            Color(0.72f, 0.76f, 0.82f),
            0.0f,
            0.18f,
            1.15f};
        effect.style = HitEffectStyle::Guard;
        g_game.effects.push_back(effect);
        LogMessage(L"Weapon contact blocked the attack.");
        return PlayerDefenseResult::Blocked;
    }

    event.quality = WeaponClashQuality::GuardBreak;
    unit.meleeClashEvent = event;
    unit.meleeClashResolvedSerial = unit.meleeAttackSerial;
    unit.meleeGuardBrokenThisAttack = true;
    SpendPlayerStamina(g_game.stamina);
    g_game.playerGuardActive = false;
    g_game.playerParryWindowTimer = 0.0f;
    g_game.playerGuardBreakTimer = 0.85f;
    g_game.playerControlLockTimer = std::max(
        g_game.playerControlLockTimer, 0.55f);
    ApplyPlayerCombatHitStop(0.042f);
    ApplyFootUnitCombatHitStop(unit, 0.042f);
    HitEffect effect{
        clash.contactPoint,
        Color(1.0f, 0.34f, 0.08f),
        0.0f,
        0.32f,
        2.0f};
    effect.style = HitEffectStyle::Guard;
    g_game.effects.push_back(effect);
    LogMessage(L"Weapon contact broke the guard.");
    return PlayerDefenseResult::GuardBroken;
}

void UpdateFootUnitBasicMeleeFixedTick(
    FootUnit& unit,
    size_t unitIndex,
    int target,
    const XMFLOAT3& targetPosition,
    float targetDistance,
    float fixedStepSeconds)
{
    if (unit.specialState < 10 || unit.specialState > 12)
    {
        return;
    }

    const int phaseAtStart = unit.specialState;
    const float previousAttackProgress = FootUnitBasicAttackProgress(unit);
    unit.actionStateTimer = std::max(0.0f, unit.actionStateTimer - fixedStepSeconds);
    const WeaponFamily actionFamily = unit.meleeActionBasisValid
        ? unit.meleeActionFamily
        : FootUnitCommittedMeleeFamily(unit, unitIndex);

    if (phaseAtStart == 10)
    {
        if (unit.actionStateTimer <= 0.0f)
        {
            unit.specialState = 11;
            unit.actionStateTimer = FootUnitAttackActiveDuration(unit);
            unit.meleeAnim = 0.22f;
            unit.meleeContactBaselineValid = false;
        }
    }

    UpdateFootUnitBasicMeleeMotion(
        unit,
        actionFamily,
        targetPosition,
        FootUnitBasicAttackProgress(unit),
        fixedStepSeconds);

    if (unit.specialState == 10 || unit.specialState == 11)
    {
        const float currentAttackProgress = FootUnitBasicAttackProgress(unit);
        const HumanoidMeleeActionDefinition& actionDefinition =
            HumanoidMeleeActionDefinitionFor(
                actionFamily,
                unit.attackVariant);
        const bool physicalPlayerContactCapable =
            target == -2 &&
            unit.team == UnitTeam::Enemy &&
            !IsMonsterKind(unit.kind) &&
            unit.kind != FootUnitKind::Troll &&
            actionDefinition.clipPath != nullptr &&
            GetCubeRigClip(actionDefinition.clipPath) != nullptr;
        FootUnitMeleeContactStep contactStep;
        if (physicalPlayerContactCapable &&
            currentAttackProgress >= actionDefinition.contactOpen &&
            previousAttackProgress <= actionDefinition.contactClose)
        {
            contactStep = UpdateFootUnitMeleeContactDebug(
                unit,
                previousAttackProgress,
                currentAttackProgress,
                fixedStepSeconds);
        }

        if (!unit.specialApplied)
        {
            const Equipment& actionEquipment = CrewEquipmentFor(unitIndex);
            const CrewMember* actionCrew = unit.team == UnitTeam::Ally &&
                unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount()
                ? &g_game.crewMembers[static_cast<size_t>(unit.crewIndex)]
                : nullptr;
            const int rawDamage = unit.team == UnitTeam::Enemy
                ? 6 + unit.tier * 5 +
                    (unit.attackVariant == 1 ? 3 : (unit.attackVariant == 2 ? 5 : 0))
                : ((actionEquipment.melee >= 0 &&
                    Item(actionEquipment.melee).kind == ItemKind::Melee)
                    ? Item(actionEquipment.melee).power
                    : 5) + g_game.crew.swordplay +
                        (actionCrew ? CrewMeleeBonus(*actionCrew) : 0);
            int damage = ApplyCrewHungerToDamage(rawDamage, actionCrew);
            const bool crewFireAffix = unit.team == UnitTeam::Ally &&
                EquipmentWeaponHasAffix(actionEquipment, ItemKind::Melee, WeaponAffix::Fire);
            if (crewFireAffix)
            {
                damage = std::max(1, static_cast<int>(std::round(static_cast<float>(damage) * 1.25f)));
            }
            const float knockback = unit.team == UnitTeam::Enemy
                ? 1.75f + static_cast<float>(unit.tier) * 0.30f +
                    (unit.attackVariant == 1 ? 0.45f : 0.0f)
                : 1.65f + static_cast<float>(damage) * 0.032f;

            if (physicalPlayerContactCapable)
            {
                const bool unresolvedClash =
                    unit.meleeClashResolvedSerial != unit.meleeAttackSerial &&
                    contactStep.clash.contact;
                const bool unresolvedBody =
                    unit.meleeBodyResolvedSerial != unit.meleeAttackSerial &&
                    contactStep.body.contact;
                const bool clashWins = unresolvedClash &&
                    (!unresolvedBody ||
                        contactStep.clash.toi <= contactStep.body.toi);

                if (clashWins)
                {
                    const PlayerDefenseResult defense = ResolvePlayerWeaponClash(
                        unit,
                        unitIndex,
                        damage,
                        knockback,
                        contactStep.clash,
                        fixedStepSeconds);
                    if (defense == PlayerDefenseResult::Parried)
                    {
                        DamageFootUnitPosture(
                            unit,
                            (IsLargeMonsterKind(unit.kind) ? 34.0f : 28.0f) *
                                PlayerPostureDamageMultiplier());
                        unit.specialState = 12;
                        unit.actionStateTimer = 0.78f;
                        unit.meleeCooldown = 1.35f;
                        unit.hitReactionDuration = 0.42f;
                        unit.hitReactionTimer = 0.42f;
                        unit.hitReactionYawOffset = 0.58f;
                        unit.hitReactionLean = 0.30f;
                        AddKnockback(
                            unit.knockbackVelocity,
                            unit.position,
                            g_game.captainPosition,
                            1.15f);
                    }
                    if (defense == PlayerDefenseResult::Blocked ||
                        defense == PlayerDefenseResult::Parried)
                    {
                        unit.specialApplied = true;
                    }
                    else if (defense == PlayerDefenseResult::GuardBroken &&
                        unresolvedBody &&
                        contactStep.body.toi >= contactStep.clash.toi)
                    {
                        DamagePlayer(
                            damage,
                            unit.position,
                            knockback,
                            false,
                            false,
                            true);
                        unit.meleeBodyResolvedSerial = unit.meleeAttackSerial;
                        unit.specialApplied = true;
                        InterruptShipBattleHelmByMelee();
                    }
                }
                else if (unresolvedBody)
                {
                    // The physical body sweep already decided that the blade
                    // arrived before any guard contact. Bypass DamagePlayer's
                    // legacy facing-only guard so an offset blade cannot block.
                    DamagePlayer(
                        damage,
                        unit.position,
                        knockback,
                        false,
                        false,
                        true);
                    unit.meleeBodyResolvedSerial = unit.meleeAttackSerial;
                    unit.specialApplied = true;
                    InterruptShipBattleHelmByMelee();
                }

                // Once an authored humanoid blade leaves its Contact window,
                // a miss stays a miss. The old code treated the now-invalid
                // segment as an unsupported attack and fell back to a broad
                // distance check, producing damage during the final recovery.
                if (!unit.specialApplied &&
                    currentAttackProgress > actionDefinition.contactClose)
                {
                    unit.specialApplied = true;
                    unit.meleeClashResolvedSerial = unit.meleeAttackSerial;
                    unit.meleeBodyResolvedSerial = unit.meleeAttackSerial;
                }
            }
            else if (unit.specialState == 11)
            {
                // Unsupported attacks retain the legacy decision so a missing
                // blade proxy cannot silently make an attacker harmless. Keep
                // that decision in Active; startup is now evaluated only for
                // authored physical blade contact.
                const float hitDistance = Length2D(unit.position, targetPosition);
                const XMFLOAT3 attackDirection = Direction2D(
                    unit.position, targetPosition);
                const XMFLOAT3 attackForward = ShipForward(unit.yaw);
                const float facing = attackDirection.x * attackForward.x +
                    attackDirection.z * attackForward.z;
                if (hitDistance < 1.95f && facing > 0.45f)
                {
                    if (target == -2)
                    {
                        DamagePlayer(damage, unit.position, knockback);
                    }
                    else if (target >= 0)
                    {
                        const bool allyCrit = unit.team == UnitTeam::Ally &&
                            actionCrew &&
                            RandomFromPosition(
                                unit.position,
                                g_game.timeSeconds +
                                    static_cast<float>(unitIndex) * 0.63f) <
                                CrewRangedCritChance(*actionCrew) * 0.72f;
                        DamageFootUnit(
                            static_cast<size_t>(target),
                            damage,
                            unit.position,
                            knockback,
                            allyCrit);
                        if (crewFireAffix)
                        {
                            const XMFLOAT3 fireHit = g_game.footUnits[static_cast<size_t>(target)].position;
                            g_game.effects.push_back({
                                {fireHit.x, fireHit.y + 0.72f, fireHit.z},
                                Color(1.0f, 0.24f, 0.02f),
                                0.0f,
                                0.34f,
                                1.55f});
                        }
                        if (unit.team == UnitTeam::Ally)
                        {
                            const float postureDamage =
                                actionEquipment.melee >= 0 &&
                                Item(actionEquipment.melee).kind == ItemKind::Melee
                                ? 7.0f + static_cast<float>(
                                    Item(actionEquipment.melee).power) * 0.32f
                                : 6.0f;
                            DamageFootUnitPosture(
                                g_game.footUnits[static_cast<size_t>(target)],
                                postureDamage);
                        }
                    }
                }
                unit.specialApplied = true;
            }
        }

        if (unit.specialState == 11 && unit.actionStateTimer <= 0.0f)
        {
            unit.specialState = 12;
            unit.actionStateTimer = FootUnitAttackRecoveryDuration(unit);
        }
        return;
    }

    if (unit.specialState == 12 && unit.actionStateTimer <= 0.0f)
    {
        unit.specialState = 0;
        unit.specialApplied = false;
        unit.meleeActionBasisValid = false;
        unit.meleeActionRootDriveApplied = 0.0f;
        unit.meleeContactBaselineValid = false;
        unit.weaponTrail.emitting = false;
        unit.weaponTrail.previousWeaponTransformValid = false;
        unit.meleeCooldown = std::max(unit.meleeCooldown, 0.62f);
        if (unit.kind == FootUnitKind::PirateRaider &&
            unit.attackChainStep == 0 && target >= -2 && targetDistance < 2.1f)
        {
            unit.attackChainStep = 1;
            unit.attackVariant = 0;
            unit.specialState = 10;
            BeginFootUnitBasicMeleeAttack(
                unit,
                actionFamily,
                targetPosition);
            unit.actionStateTimer = FootUnitAttackStartupDuration(unit);
            unit.meleeCooldown = unit.actionStateTimer + 0.55f;
        }
    }
}

void UpdateFootCombat(float dt, float playerDt)
{
    NavalPerformanceTimer navalCombatTimer(g_navalPerformance.combatMs);
    if (!IsWalkMode())
    {
        ClearPlayerMeleeAction();
        if (!NavalRuntimeActive()) return;
    }

    g_game.playerReload = std::max(0.0f, g_game.playerReload - playerDt);
    if (g_game.playerReload <= 0.0f)
    {
        g_game.playerRangedReloadDuration = 0.0f;
    }

    g_game.playerMeleeCooldown = std::max(0.0f, g_game.playerMeleeCooldown - playerDt);
    g_game.playerMeleeComboGrace = std::max(0.0f, g_game.playerMeleeComboGrace - playerDt);
    g_game.playerParryCounterWindowTimer = std::max(0.0f, g_game.playerParryCounterWindowTimer - playerDt);
    if (g_game.playerParryCounterWindowTimer <= 0.0f && !g_game.playerParryCounterActive)
    {
        g_game.playerParryCounterTarget = -1;
    }
    if ((g_game.narrative.open) || (g_game.inventoryOpen) || (g_game.pauseMenuOpen) || (g_game.shopOpen) || (g_game.lootContainerOpen) || (g_game.saveMenuOpen) || (g_game.playerHealth <= 0))
    {
        ClearPlayerMeleeAction();
    }
    if (playerDt > 0.0f && g_game.playerMeleeActive && g_game.playerWeaponAction == PlayerWeaponAction::CutlassCharge)
    {
        g_game.playerMeleeTimer = std::min(g_game.playerMeleeTimer + playerDt, 1.25f);
        if (!g_game.playerNormalAttackHeld)
        {
            const bool charged = g_game.playerMeleeTimer >= 0.72f;
            ClearPlayerMeleeAction();
            if (charged) StartPlayerWeaponAction(PlayerWeaponAction::CutlassWaveFinisher);
            else LogMessage(L"Wave charge canceled.");
        }
    }
    if (playerDt > 0.0f && g_game.playerMeleeActive && g_game.playerWeaponAction != PlayerWeaponAction::CutlassCharge)
    {
        const bool armed = g_game.playerMeleeArmed &&
            g_game.playerMeleeItemIndex >= 0 &&
            g_game.playerMeleeItemIndex < static_cast<int>(kItems.size()) &&
            Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
        const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
        const WeaponActionProfile& profile = MeleeActionProfile(melee, armed);
        const WeaponActionStep& step = PlayerWeaponActionStep(g_game.playerWeaponAction, melee, armed, g_game.playerMeleeComboIndex);

        const float previousMeleeTimer = g_game.playerMeleeTimer;
        g_game.playerMeleeTimer += playerDt;
        UpdatePlayerMeleeAssistFacing(step, melee, armed, playerDt);
        if (g_game.playerExecutionActive &&
            g_game.playerExecutionTarget >= 0 &&
            g_game.playerExecutionTarget < static_cast<int>(g_game.footUnits.size()))
        {
            const FootUnit& target = g_game.footUnits[static_cast<size_t>(g_game.playerExecutionTarget)];
            if (target.alive)
            {
                const XMFLOAT3 face = Direction2D(g_game.captainPosition, target.position);
                g_game.captainYaw = std::atan2(face.x, face.z);
            }
        }
        if ((step.lungeDistance > 0.001f || g_game.playerMeleeAssistTarget >= 0 ||
                g_game.playerSprintAttack || g_game.playerParryCounterActive) && IsWalkMode())
        {
            const float driveDuration = std::max(0.05f, PlayerMeleeStartupSeconds(step) + PlayerMeleeActiveSeconds(step));
            const float driveT = Clamp01(g_game.playerMeleeTimer / driveDuration);
            const float easedDrive = driveT * driveT * (3.0f - 2.0f * driveT);
            float sprintDrive = 0.0f;
            if (g_game.playerSprintAttack)
            {
                switch (MeleeWeaponFamily(melee, armed))
                {
                case WeaponFamily::LightBlade: sprintDrive = 1.20f; break;
                case WeaponFamily::Cutlass: sprintDrive = 1.10f; break;
                case WeaponFamily::Heavy: sprintDrive = 0.92f; break;
                case WeaponFamily::Long: sprintDrive = 1.34f; break;
                case WeaponFamily::Unarmed: sprintDrive = 1.05f; break;
                }
            }
            const WeaponFamily meleeFamily = MeleeWeaponFamily(melee, armed);
            const float assistDrive = PlayerMeleeSoftLungeBonus(meleeFamily);
            const float desiredLunge = (step.lungeDistance + assistDrive + sprintDrive + (g_game.playerParryCounterActive ? 0.72f : 0.0f)) * easedDrive;
            const float lungeDelta = std::max(0.0f, desiredLunge - g_game.playerMeleeLungeApplied);
            if (lungeDelta > 0.0001f)
            {
                const XMFLOAT3 forward = ShipForward(g_game.captainYaw);
                const XMFLOAT3 beforeDrive = g_game.captainPosition;
                MoveCaptainCapsuleHorizontal({forward.x * lungeDelta, 0.0f, forward.z * lungeDelta});
                HoldCaptainOutsidePendingTownDx11(beforeDrive);
                const float actualDrive = Length2D(beforeDrive, g_game.captainPosition);
                g_game.playerMeleeLungeApplied += actualDrive;
                if (g_game.playerSprintAttack && !g_game.playerSprintAttackBlocked && actualDrive < lungeDelta * 0.38f)
                {
                    g_game.playerSprintAttackBlocked = true;
                    // Consume the remaining authored drive so a blocked attack
                    // cannot keep pushing into the same wall every frame.
                    g_game.playerMeleeLungeApplied = desiredLunge;
                    TriggerCameraImpulse(
                        CameraImpulseKind::MeleeHit,
                        0.075f,
                        96.0f,
                        0.16f,
                        -MeleeComboSide(g_game.playerMeleeComboIndex) * 0.35f);
                    HitEffect wallImpact{
                        {beforeDrive.x + forward.x * 0.42f, beforeDrive.y + 0.70f, beforeDrive.z + forward.z * 0.42f},
                        Color(0.88f, 0.66f, 0.38f),
                        0.0f,
                        0.18f,
                        0.92f};
                    g_game.effects.push_back(wallImpact);
                    LogMessage(L"Sprint attack struck an obstacle.");
                }
            }
        }
        const float activeStart = PlayerMeleeStartupSeconds(step);
        const float activeSeconds = PlayerMeleeActiveSeconds(step);
        const float hitMoment = MeleeHitMomentSeconds(step);
        const bool crossedImpact =
            previousMeleeTimer < hitMoment &&
            g_game.playerMeleeTimer >= hitMoment;
        if (crossedImpact)
        {
            const float impactProgress = Clamp01(
                (hitMoment - activeStart) /
                std::max(activeSeconds, 0.001f));
            // Resolve one authoritative contact event at Impact. Sweep a short
            // leading section of the blade path so low frame rates cannot miss
            // the target, but never let the first Active frame/reticle corridor
            // damage an enemy while the visible weapon is still winding up.
            const float contactSweepStart = std::max(
                0.0f,
                impactProgress - 0.16f);
            ApplyPlayerMeleeSweep(contactSweepStart, impactProgress);
            g_game.playerMeleeSweepProgress = impactProgress;
        }

        // Retain the actual post-drive world pose for the next simulation
        // sample. The next sweep now includes lunge translation and soft-lock
        // rotation instead of rebuilding both ends at the new location.
        CapturePlayerMeleeSweepPose(profile.family);

        if (g_game.playerMeleeTimer >= g_game.playerMeleeDuration)
        {
            const bool canContinue = g_game.playerMeleeQueued && g_game.playerMeleeComboIndex + 1 < profile.comboCount;
            const int nextComboIndex = g_game.playerMeleeComboIndex + 1;
            const bool hasTechniqueQueued = g_game.playerWeaponActionQueued;
            PlayerWeaponAction queuedTechnique = g_game.playerQueuedWeaponAction;
            if (queuedTechnique == PlayerWeaponAction::CutlassCharge && !g_game.playerNormalAttackHeld &&
                PlayerHasWeaponSkillLevel(WeaponSkillId::Cutlass, 7))
            {
                queuedTechnique = PlayerWeaponAction::CutlassSpinFinisher;
            }
            const bool sprintAttackWasActive = g_game.playerSprintAttack;
            const bool sprintAttackLanded = g_game.playerMeleeHitApplied;
            const bool sprintAttackWasBlocked = g_game.playerSprintAttackBlocked;
            const bool executionWasActive = g_game.playerExecutionActive;
            g_game.playerMeleeActive = false;
            g_game.playerMeleeQueued = false;
            g_game.playerWeaponActionQueued = false;
            g_game.playerQueuedWeaponAction = PlayerWeaponAction::Normal;
            g_game.playerMeleeHitApplied = false;
            g_game.playerMeleeTimer = 0.0f;
            g_game.playerMeleeDuration = 0.0f;
            g_game.playerMeleeLungeApplied = 0.0f;
            g_game.playerMeleeSweepProgress = 0.0f;
            g_game.playerMeleePreviousSweepPoseValid = false;
            g_game.playerMeleePreviousSweepAttackSerial = -1;
            g_game.playerSprintAttack = false;
            g_game.playerSprintAttackBlocked = false;
            g_game.playerExecutionActive = false;
            g_game.playerExecutionTarget = -1;
            const bool counterWasActive = g_game.playerParryCounterActive;
            const bool counterLanded = g_game.playerParryCounterHit;
            g_game.playerParryCounterActive = false;
            g_game.playerParryCounterHit = false;
            g_game.playerParryCounterTarget = -1;
            if (hasTechniqueQueued && StartPlayerWeaponAction(queuedTechnique))
            {
                // Authored weapon transition owns the next action.
            }
            else if (canContinue && StartPlayerMeleeStep(nextComboIndex))
            {
                // The next combo step owns the recovery timing from here.
            }
            else
            {
                g_game.playerMeleeCooldown = 0.0f;
                g_game.playerMeleeComboGrace = g_game.playerMeleeComboIndex + 1 < profile.comboCount
                    ? MeleeComboGraceSeconds(melee, armed, step)
                    : 0.0f;
                g_game.playerMeleeGraceComboIndex = g_game.playerMeleeComboIndex;
                g_game.playerMeleeComboIndex = 0;
            }
            if (counterWasActive)
            {
                LogMessage(counterLanded ? L"Parry counter landed." : L"Parry counter missed.");
            }
            if (executionWasActive)
            {
                g_game.playerMeleeComboGrace = 0.0f;
            }
            else if (sprintAttackWasActive)
            {
                if (sprintAttackWasBlocked)
                {
                    LogMessage(L"Sprint attack rebounded.");
                }
                else if (!sprintAttackLanded)
                {
                    g_game.playerMeleeCooldown = std::max(g_game.playerMeleeCooldown, 0.12f);
                    LogMessage(L"Sprint attack overextended.");
                }
            }
        }
    }

    if (playerDt <= 0.0f && g_game.playerMeleeActive &&
        g_game.playerWeaponAction != PlayerWeaponAction::CutlassCharge)
    {
        // Mouse look remains live during local hit stop while the attack timer
        // is intentionally frozen. Refresh the sweep baseline without dealing
        // damage so the first resumed frame does not connect the pre-hit-stop
        // camera direction to a completely different post-hit-stop direction.
        const bool armed = g_game.playerMeleeArmed &&
            IsValidItemIndex(g_game.playerMeleeItemIndex) &&
            Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
        const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
        CapturePlayerMeleeSweepPose(MeleeWeaponFamily(melee, armed));
    }

    bool anyEnemyAlive = false;
    bool anyCombatEncounter = false;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if(unit.skyIslandIndex>=0)continue;
        anyEnemyAlive = anyEnemyAlive || IsHostileToCrew(unit);
        anyCombatEncounter = anyCombatEncounter || (unit.team == UnitTeam::Enemy && unit.dropsLoot && (unit.hostile || !unit.alive));
    }
    const bool townScene = IsActiveWorldIslandTown();
    const int tavernShopIndex = townScene ? FindSceneShopIndex(ShopKind::Tavern) : -1;
    if (!townScene && !anyEnemyAlive && anyCombatEncounter)
    {
        g_game.playerMorale = Clamp01(g_game.playerMorale + dt * 0.12f);
        g_game.crew.morale = std::min(10, g_game.crew.morale + 1);
    }

    const float crewMoraleRatio = Clamp01(static_cast<float>(g_game.crew.morale) / 10.0f);
    g_game.offscreenAttackWarningVisible = false;
    g_game.offscreenAttackWarningUrgency = 0.0f;
    g_game.offscreenAttackWarningUnblockable = false;
    for (size_t i = 0; i < g_game.footUnits.size(); ++i)
    {
        FootUnit& unit = g_game.footUnits[i];
        if(unit.skyIslandIndex>=0)continue; // Shore posts do not join the naval actor simulation.
        if (!unit.alive)
        {
            // Ally death/downed clocks are advanced by UpdateCrewCasualties.
            // Enemy clocks used to stop at zero here, so the authored death
            // clip never advanced before the corpse was eventually removed.
            if (unit.team != UnitTeam::Ally)
            {
                unit.deathAnimationTimer += dt;
            }
            if (NavalRuntimeActive() && unit.navalRecovery == NavalRecoveryPhase::Falling)
            {
                unit.navalFallSpeed -= 9.8f * dt;
                unit.position.y += unit.navalFallSpeed * dt;
                const float water = PlayerWaterSurfaceY(unit.position) + kSwimSurfaceOffset;
                if (unit.position.y <= water)
                { unit.position.y = water; unit.navalRecovery = NavalRecoveryPhase::Swimming; }
            }
            unit.moving = false;
            continue;
        }
        unit.deathAnimationTimer = 0.0f;
        if (UpdateNavalOverboardCrew(unit, dt)) continue;
        if (unit.combatHitStopTimer > 0.0f)
        {
            unit.combatHitStopTimer = std::max(0.0f, unit.combatHitStopTimer - dt);
            unit.moving = false;
            continue;
        }

        if (unit.combatStrafeSide == 1.0f && unit.meleeCooldown <= 0.0f)
        {
            unit.combatStrafeSide = RandomFromPosition(unit.position, static_cast<float>(i) * 0.73f + 4.0f) > 0.5f ? 1.0f : -1.0f;
        }

        const bool crewMotionInterruptedBeforeClocks = NavalCrewMotionInterrupted(unit);
        const bool boardingInterruptedBeforeClocks = NavalBoardingActionInterrupted(unit);
        unit.reload = std::max(0.0f, unit.reload - dt);
        unit.meleeCooldown = std::max(0.0f, unit.meleeCooldown - dt);
        unit.meleeAnim = std::max(0.0f, unit.meleeAnim - dt);
        unit.rangedAnim = std::max(0.0f, unit.rangedAnim - dt);
        unit.panicTimer = std::max(0.0f, unit.panicTimer - dt);
        unit.specialCooldown = std::max(0.0f, unit.specialCooldown - dt);
        unit.statusTimer = std::max(0.0f, unit.statusTimer - dt);
        unit.slowTimer = std::max(0.0f, unit.slowTimer - dt);
        unit.fireSuppressionTimer = std::max(0.0f, unit.fireSuppressionTimer - dt);
        unit.hitReactionTimer = std::max(0.0f, unit.hitReactionTimer - dt);
        const bool basicMeleeClockActive = unit.specialState >= 10 && unit.specialState <= 12;
        if (!basicMeleeClockActive)
        {
            unit.actionStateTimer = std::max(0.0f, unit.actionStateTimer - dt);
        }
        EnsureFootUnitPosture(unit);
        unit.postureRecoveryDelay = std::max(0.0f, unit.postureRecoveryDelay - dt);
        const bool wasStaggered = unit.staggerTimer > 0.0f;
        unit.staggerTimer = std::max(0.0f, unit.staggerTimer - dt);
        if (wasStaggered && unit.staggerTimer <= 0.0f && unit.alive)
        {
            unit.executionAvailable = false;
            unit.postureBreakPose = 0;
            unit.posture = unit.maxPosture;
            unit.postureRecoveryDelay = 1.0f;
            unit.specialState = 12;
            unit.specialApplied = true;
            unit.actionStateTimer = std::max(unit.actionStateTimer, 0.62f);
            unit.meleeCooldown = std::max(unit.meleeCooldown, 0.95f);
            unit.hitReactionLean = 0.0f;
        }
        else if (unit.staggerTimer <= 0.0f && unit.postureRecoveryDelay <= 0.0f && unit.posture < unit.maxPosture)
        {
            const float recoveryRate = IsLargeMonsterKind(unit.kind) ? 9.0f : 14.0f;
            unit.posture = std::min(unit.maxPosture, unit.posture + recoveryRate * dt);
        }
        const bool windupWasActive = unit.windupTimer > 0.0f;
        unit.windupTimer = std::max(0.0f, unit.windupTimer - dt);
        const bool windupReleased = windupWasActive && unit.windupTimer <= 0.0f;
        if (unit.team == UnitTeam::Enemy)
        {
            const HumanoidAttackTelegraphState basicTelegraph =
                FootUnitBasicAttackTelegraph(unit);
            const bool basicWarning = basicTelegraph.visible;
            const bool trollParryWarning = unit.kind == FootUnitKind::Troll && unit.specialState == 3 && unit.windupTimer > 0.0f;
            const bool monsterWarning = IsMonsterKind(unit.kind) && unit.specialState >= 20 && unit.windupTimer > 0.0f;
            const bool unblockableWarning = unit.windupTimer > 0.0f &&
                (unit.kind == FootUnitKind::PirateBrute || unit.kind == FootUnitKind::Primitive ||
                    (unit.kind == FootUnitKind::Troll && (unit.specialState == 2 || unit.specialState == 4)) ||
                    (unit.kind == FootUnitKind::AnchorOgre && (unit.specialState == 30 || unit.specialState == 32)));
            if (basicWarning || trollParryWarning || monsterWarning || unblockableWarning)
            {
                const XMFLOAT3 toAttacker = Direction2D(g_game.captainPosition, unit.position);
                const XMFLOAT3 cameraForward = ShipForward(g_game.camera.yaw);
                const XMFLOAT3 cameraRight = ShipRight(g_game.camera.yaw);
                const float forwardDot = toAttacker.x * cameraForward.x + toAttacker.z * cameraForward.z;
                const float rightDot = toAttacker.x * cameraRight.x + toAttacker.z * cameraRight.z;
                const float distance = Length2D(g_game.captainPosition, unit.position);
                const bool outsideView = forwardDot < 0.34f || std::abs(rightDot) > 0.78f;
                if (outsideView && distance < (IsLargeMonsterKind(unit.kind) ? 9.5f : 6.5f))
                {
                    float urgency = 0.35f;
                    if (basicWarning)
                    {
                        urgency = basicTelegraph.progress;
                    }
                    else
                    {
                        urgency = Clamp01(
                            1.0f - unit.windupTimer /
                                FootUnitLegacyWindupDuration(unit));
                    }
                    if (!g_game.offscreenAttackWarningVisible || urgency >= g_game.offscreenAttackWarningUrgency)
                    {
                        g_game.offscreenAttackWarningVisible = true;
                        g_game.offscreenAttackWarningAngle = std::atan2(rightDot, forwardDot);
                        g_game.offscreenAttackWarningUrgency = urgency;
                        g_game.offscreenAttackWarningUnblockable = unblockableWarning;
                    }
                }
            }
        }
        if (NavalWindMageChannelOwnsMovement(unit)) { unit.moving = false; continue; }
        if (UpdateNavalBoardingMovement(unit, static_cast<int>(i), dt, boardingInterruptedBeforeClocks)) continue;
        if (unit.navalGangwayCrossing)
        {
            // A bridge owns directed travel, never the reaction clocks. Finish
            // the existing recovery and actual knockback without running follow AI.
            unit.position.x += unit.knockbackVelocity.x * dt;
            unit.position.z += unit.knockbackVelocity.z * dt;
            const float damping = std::max(0.0f, 1.0f - dt * 7.5f);
            unit.knockbackVelocity.x *= damping;
            unit.knockbackVelocity.z *= damping;
            if (unit.specialState >= 10 && unit.specialState <= 12 && unit.staggerTimer <= 0.0f && unit.statusTimer <= 0.0f)
            {
                // Entry excludes attacks. Only the recovery clock is allowed
                // here: the full melee tick can add root motion in world space.
                unit.specialState = 12;
                unit.specialApplied = true;
                unit.actionStateTimer = std::max(0.0f, unit.actionStateTimer - dt);
                unit.meleeContactAccumulator = 0.0f;
                if (unit.actionStateTimer <= 0.0f)
                {
                    unit.specialState = 0;
                    unit.specialApplied = false;
                    unit.meleeActionBasisValid = unit.meleeContactBaselineValid = false;
                    unit.meleeActionRootDriveApplied = 0.0f;
                    unit.weaponTrail.emitting = unit.weaponTrail.previousWeaponTransformValid = false;
                    unit.meleeCooldown = std::max(unit.meleeCooldown, 0.62f);
                }
            }
            ConstrainNavalGangwayActor(unit);
            continue;
        }
        // Naval work owns the same FootUnit, including while the player is at
        // the helm. Never run a second follow/hold movement on that identity.
        // Finish the action/reaction's terminal frame before a job may resume,
        // even when its remaining timer has just reached zero above.
        if (!crewMotionInterruptedBeforeClocks && NavalCrewOwnsMovement(unit)) continue;
        if (NavalActorAttached(unit) && unit.navalFrameShip == 0 && unit.team == UnitTeam::Ally && !NavalCrewAssignedDefence(unit) && !NavalHomeDeckThreatened(unit) &&
            !crewMotionInterruptedBeforeClocks && !NavalCrewMotionInterrupted(unit))
        { unit.moving = false; continue; }
        if (NavalActorAttached(unit) && unit.team == UnitTeam::Enemy && !unit.hostile)
        { unit.moving = false; continue; }
        if (unit.kind == FootUnitKind::TrainingDummy)
        {
            unit.commandPosition = unit.position;
            unit.health = unit.maxHealth;
            unit.morale = 1.0f;
            unit.hostile = false;
            unit.moving = false;
            unit.specialCooldown = 0.0f;
            unit.windupTimer = 0.0f;
            unit.statusTimer = 0.0f;
            unit.slowTimer = 0.0f;
            unit.specialState = 0;
            unit.knockbackVelocity = {0.0f, 0.0f, 0.0f};
            continue;
        }
        if (g_game.playerGrappleActive &&
            g_game.playerGrapplePullsTarget &&
            g_game.playerGrappleTargetUnit == static_cast<int>(i))
        {
            continue;
        }
        if (unit.followGrappleActive)
        {
            UpdateCrewFollowGrapple(unit, dt);
            if (!unit.followGrappleActive)
            {
                unit.shipBattleBoarderGrappleActive = false;
                unit.commandPosition = unit.position;
            }
            continue;
        }
        if (IsShipBattleActive() &&
            g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice &&
            unit.team == UnitTeam::Enemy)
        {
            unit.moving = false;
            const ShipBattleEnemyShip* assault = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex(), g_game);
            unit.yaw = assault && assault->side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2;
            continue;
        }
        if (IsShipBattleActive() &&
            g_game.shipBattlePhase != ShipBattlePhase::Boarding &&
            g_game.shipBattlePhase != ShipBattlePhase::VictoryChoice &&
            unit.team == UnitTeam::Ally &&
            !NavalRuntimeActive() && !HasShipBattleEnemiesAlive())
        {
            float speed = kCharacterGroundMoveScale * (2.10f + unit.morale * 0.55f);
            if (unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
            {
                CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
                member.aboardShip = true;
                member.returningToShip = false;
                member.health = std::clamp(unit.health, 0, member.maxHealth);
                unit.maxHealth = member.maxHealth;
                unit.morale = std::min(unit.morale, std::max(0.12f, member.morale));
                speed *= CrewSpeedBonus(member);
            }
            // The lab starts its fighters on Hold; do not override that order with Follow.
            unit.moving = NavalRuntimeActive() && g_game.crewCommand == CrewCommand::Hold
                ? false : UpdateCrewFollowMovement(unit, speed, dt, 0.56f);
            if (unit.crewIndex >= 0 && unit.crewIndex < static_cast<int>(g_game.deckCrewPositions.size()))
            {
                g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = unit.position;
            }
            continue;
        }
        unit.position.x += unit.knockbackVelocity.x * dt;
        unit.position.z += unit.knockbackVelocity.z * dt;
        const float unitKnockbackDamping = std::max(0.0f, 1.0f - dt * 7.5f);
        unit.knockbackVelocity.x *= unitKnockbackDamping;
        unit.knockbackVelocity.z *= unitKnockbackDamping;
        if (NavalActorAttached(unit) || IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
        {
            ResolveFootUnitSceneCollisions(unit, IsMonsterKind(unit.kind) ? MonsterProfile(unit.kind).collisionRadius :
                (unit.kind == FootUnitKind::Troll ? 0.72f : 0.38f));
        }
        if (NavalActorRecovering(unit)) continue;
        if (unit.team == UnitTeam::Ally)
        {
            if (!townScene)
            {
                unit.morale = std::min(unit.morale, std::max(0.12f, crewMoraleRatio));
            }
            if (unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
            {
                CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
                member.health = std::clamp(unit.health, 0, member.maxHealth);
                unit.maxHealth = member.maxHealth;
                unit.morale = std::min(unit.morale, std::max(0.12f, member.morale));
            }
            if (g_game.crew.morale <= 1)
            {
                unit.panicTimer = std::max(unit.panicTimer, 2.0f);
            }
        }

        if (unit.statusTimer > 0.0f && unit.kind != FootUnitKind::Troll)
        {
            unit.moving = false;
            continue;
        }

        if (unit.team == UnitTeam::Enemy && !unit.hostile)
        {
            if (unit.aggroOnProximity)
            {
                bool shouldAggro = Length2D(unit.position, g_game.captainPosition) < 5.0f;
                for (const FootUnit& ally : g_game.footUnits)
                {
                    if (shouldAggro)
                    {
                        break;
                    }
                    if (ally.alive && ally.team == UnitTeam::Ally && Length2D(unit.position, ally.position) < 5.0f)
                    {
                        shouldAggro = true;
                    }
                }
                if (shouldAggro)
                {
                    unit.hostile = true;
                    unit.aggroOnProximity = false;
                    unit.panicTimer = 0.0f;
                    g_game.effects.push_back({unit.position, Color(0.92f, 0.16f, 0.10f), 0.0f, 0.52f, 1.45f});
                    LogMessage(L"Tribe warrior attacks.");
                }
            }

            if (!unit.hostile)
            {
                unit.wanderTimer -= dt;
                if (unit.wanderTimer <= 0.0f)
                {
                    unit.wanderAngle = RandomFromPosition(unit.position, g_game.timeSeconds + static_cast<float>(i) * 1.73f) * XM_2PI - XM_PI;
                    unit.wanderTimer = 1.2f + RandomFromPosition(unit.position, g_game.timeSeconds + static_cast<float>(i) * 0.37f) * 2.4f;
                }
                const float idleSpeed = unit.kind == FootUnitKind::Seabird ? 1.10f : (unit.kind == FootUnitKind::Crab ? 0.62f : 0.76f);
                const float drift = std::sin(g_game.timeSeconds * 0.9f + static_cast<float>(i)) > -0.35f ? 1.0f : 0.0f;
                unit.position.x += std::sin(unit.wanderAngle) * idleSpeed * drift * dt;
                unit.position.z += std::cos(unit.wanderAngle) * idleSpeed * drift * dt;
                unit.yaw = unit.wanderAngle;
                unit.moving = drift > 0.0f;
                if (unit.moving)
                {
                    unit.moveAnim += dt * idleSpeed * 4.0f;
                }
                if (NavalActorAttached(unit) || IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
                {
                    ResolveFootUnitSceneCollisions(unit, 0.30f);
                }
                continue;
            }
        }

        if (townScene && unit.team == UnitTeam::Ally && !IsCrewFollowing())
        {
            const XMFLOAT3 tavernTarget = tavernShopIndex >= 0
                ? g_game.sceneShopPositions[static_cast<size_t>(tavernShopIndex)]
                : g_game.captainPosition;
            const float orbitSeed = static_cast<float>(unit.crewIndex >= 0 ? unit.crewIndex : static_cast<int>(i));
            XMFLOAT3 targetPos = tavernTarget;
            const float tavernDistance = Length2D(unit.position, tavernTarget);
            if (tavernDistance > 1.65f)
            {
                unit.moveAnim += dt * (2.0f + unit.morale * 0.45f);
            }
            else
            {
                const float orbit = unit.moveAnim * 1.8f + orbitSeed * 0.67f;
                targetPos = {
                    tavernTarget.x + std::cos(orbit) * (0.92f + orbitSeed * 0.03f),
                    GroundY(),
                    tavernTarget.z + std::sin(orbit * 1.07f) * (0.58f + static_cast<float>(i % 3) * 0.08f)};
                unit.moveAnim += dt * (0.9f + unit.morale * 0.45f);
                unit.morale = Clamp01(unit.morale + dt * 0.014f);
                if (unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
                {
                    CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
                    member.morale = std::max(member.morale, unit.morale);
                }
            }

            XMFLOAT3 direction = Direction2D(unit.position, targetPos);
            float distance = Length2D(unit.position, targetPos);
            unit.yaw = std::atan2(direction.x, direction.z);
            unit.moving = false;

            const float townSpeed = kCharacterGroundMoveScale * (1.85f + unit.morale * 0.5f);
            if (distance > 0.88f)
            {
                unit.position.x += direction.x * townSpeed * dt;
                unit.position.z += direction.z * townSpeed * dt;
                unit.moveAnim += dt * townSpeed * 4.0f;
                unit.moving = true;
                ResolveFootUnitSceneCollisions(unit, 0.38f);
            }

            continue;
        }

        const bool allyFollowing = unit.team == UnitTeam::Ally && IsCrewFollowing() &&
            !(NavalActorAttached(unit) && unit.navalFrameShip > 0);
        const float targetRange = allyFollowing ? 5.2f : 36.0f;
        const bool enemySaboteur = unit.team == UnitTeam::Enemy && unit.kind == FootUnitKind::PirateSaboteur;
        int target = FindFootCombatTarget(unit, targetRange);
        XMFLOAT3 targetPos = g_game.captainPosition;
        if (allyFollowing && target >= 0 && Length2D(g_game.footUnits[static_cast<size_t>(target)].position, g_game.captainPosition) > 5.8f)
        {
            target = -1;
        }
        if (target >= 0)
        {
            targetPos = g_game.footUnits[static_cast<size_t>(target)].position;
        }
        else if (target != -2)
        {
            if (unit.team == UnitTeam::Ally && !(NavalActorAttached(unit) && unit.navalFrameShip > 0))
            {
                targetPos = CrewFollowTargetForSlot(unit.crewIndex >= 0 ? unit.crewIndex : static_cast<int>(i));
            }
            else if (NavalActorAttached(unit) && (unit.navalHomeShip > 0 || unit.navalFrameShip > 0))
            {
                targetPos = NavalTransformPoint(unit.navalGuardPost, NavalActorShipMatrix(unit));
                unit.specialTarget = -1;
                unit.specialState = 0;
                unit.meleeActionBasisValid = false;
                unit.meleeContactBaselineValid = false;
                unit.weaponTrail.emitting = false;
            }
            else if (enemySaboteur && IsShipBattleActive() && FindNearestSabotageStation(unit.position) >= 0)
            {
                target = -3;
            }
            else
            {
                continue;
            }
        }

        XMFLOAT3 direction = Direction2D(unit.position, targetPos);
        float distance = Length2D(unit.position, targetPos);
        if (unit.kind == FootUnitKind::Troll && unit.team == UnitTeam::Enemy)
        {
            if (UpdateTrollCombat(unit, i, target, targetPos, distance, dt))
            {
                continue;
            }
        }
        if (IsMonsterKind(unit.kind) && unit.team == UnitTeam::Enemy)
        {
            if (UpdateMonsterCombat(unit, i, target, targetPos, distance, dt))
            {
                continue;
            }
        }
        unit.specialTarget = target;
        if (unit.panicTimer > 0.0f)
        {
            direction.x = -direction.x;
            direction.z = -direction.z;
        }
        const bool enemyRangedSkirmisher = unit.team == UnitTeam::Enemy && unit.ammunition > 0 &&
            (unit.kind == FootUnitKind::PirateGunner || (unit.kind == FootUnitKind::Pirate && unit.tier > 1));
        const bool enemyGunnerReloading = unit.team == UnitTeam::Enemy &&
            unit.kind == FootUnitKind::PirateGunner && unit.ammunition > 0 &&
            unit.rangedReloadDuration > 0.0f && unit.reload > 0.0f;
        const bool enemyRetreating = enemyRangedSkirmisher && !enemyGunnerReloading &&
            unit.reload > 0.12f && distance < 5.2f;
        const bool enemyRaider = unit.team == UnitTeam::Enemy && unit.kind == FootUnitKind::PirateRaider;
        int sabotageStationIndex = -1;
        if (enemySaboteur && IsShipBattleActive())
        {
            sabotageStationIndex = FindNearestSabotageStation(unit.position);
            if (sabotageStationIndex >= 0)
            {
                targetPos = g_game.shipStations[static_cast<size_t>(sabotageStationIndex)].position;
                targetPos.y = DeckGroundY();
                direction = Direction2D(unit.position, targetPos);
                distance = Length2D(unit.position, targetPos);
            }
        }
        if (enemyRetreating)
        {
            direction.x = -direction.x;
            direction.z = -direction.z;
        }
        const bool basicMeleeAction =
            unit.specialState >= 10 && unit.specialState <= 12;
        const bool covePursuit = PiratePrologue::Active() && PiratePrologue::Stage()==4 &&
            unit.team==UnitTeam::Enemy && !NavalActorAttached(unit) &&
            (unit.kind==FootUnitKind::Pirate || unit.kind==FootUnitKind::PirateGunner);
        if (!basicMeleeAction)
        {
            const float desiredYaw=std::atan2(direction.x,direction.z);
            // Turn into long approaches instead of flipping in one frame.
            // Keep committed contact, aim and hit responses on their own basis.
            if(covePursuit && distance>2.4f && unit.windupTimer<=0.f &&
               unit.staggerTimer<=0.f && !enemyRetreating && !enemyRangedSkirmisher){
                const float change=std::remainder(desiredYaw-unit.yaw,XM_2PI);
                unit.yaw=std::remainder(unit.yaw+std::clamp(change,-7.8f*dt,7.8f*dt),XM_2PI);
            }else unit.yaw=desiredYaw;
        }
        unit.moving = false;

        if (unit.staggerTimer > 0.0f)
        {
            unit.moving = false;
            unit.windupTimer = 0.0f;
            if (unit.specialState >= 10 && unit.specialState <= 12)
            {
                unit.specialState = 0;
                unit.specialApplied = true;
                unit.actionStateTimer = 0.0f;
                unit.meleeActionBasisValid = false;
                unit.meleeContactBaselineValid = false;
                unit.weaponTrail.emitting = false;
                unit.weaponTrail.previousWeaponTransformValid = false;
            }
            continue;
        }

        if (basicMeleeAction)
        {
            unit.moving = false;
            constexpr float fixedCombatStep = 1.0f / 60.0f;
            constexpr int maximumCatchUpSteps = 6;
            unit.meleeContactAccumulator = std::min(
                unit.meleeContactAccumulator + dt,
                fixedCombatStep * static_cast<float>(maximumCatchUpSteps + 1));
            int fixedSteps = 0;
            while (unit.meleeContactAccumulator >= fixedCombatStep &&
                fixedSteps < maximumCatchUpSteps &&
                unit.specialState >= 10 && unit.specialState <= 12 &&
                unit.combatHitStopTimer <= 0.0f)
            {
                UpdateFootUnitBasicMeleeFixedTick(
                    unit,
                    i,
                    target,
                    targetPos,
                    distance,
                    fixedCombatStep);
                unit.meleeContactAccumulator = std::max(
                    0.0f,
                    unit.meleeContactAccumulator - fixedCombatStep);
                ++fixedSteps;
                if (unit.combatHitStopTimer > 0.0f)
                {
                    // Contact hit stop begins at its TOI. Do not spend queued
                    // fixed steps behind the freeze and then catch them up.
                    unit.meleeContactAccumulator = 0.0f;
                    break;
                }
            }
            if (fixedSteps >= maximumCatchUpSteps &&
                unit.meleeContactAccumulator >= fixedCombatStep)
            {
                // A long stall must not create an unbounded recovery sweep.
                unit.meleeContactAccumulator = 0.0f;
                unit.meleeContactBaselineValid = false;
            }
            continue;
        }

        if (unit.windupTimer > 0.0f && unit.team == UnitTeam::Enemy)
        {
            unit.moving = false;
            continue;
        }

        if (enemyGunnerReloading)
        {
            // Reloading is a committed vulnerability window. Gunners may keep
            // tracking the target, but cannot kite while preparing the next shot.
            const XMFLOAT3 aimDirection = Direction2D(unit.position, targetPos);
            unit.yaw = std::atan2(aimDirection.x, aimDirection.z);
            unit.moving = false;
            continue;
        }

        const bool hasMeleeSlot = HasActiveMeleeSlot(unit.team, target, CombatMeleeSlotLimit(unit.team, target));
        const float committedMeleeRange = unit.team == UnitTeam::Enemy
            ? 1.10f
            : 1.55f;
        const float desiredRange = NavalActorAttached(unit) && target == -1 ? 0.15f : enemyRetreating ? 999.0f : (unit.panicTimer > 0.0f ? 999.0f : (enemySaboteur && sabotageStationIndex >= 0 ? 0.86f : (allyFollowing && target == -1 ? 0.58f : (enemyRangedSkirmisher ? 6.4f : (hasMeleeSlot ? committedMeleeRange : 2.35f)))));
        if (distance > desiredRange || enemyRetreating)
        {
            float speed = ((unit.panicTimer > 0.0f ? 4.4f : 2.8f) + unit.morale * 0.7f) *
                (NavalActorAttached(unit) || IsMonsterKind(unit.kind) ? 1.0f : kCharacterGroundMoveScale);
            if (enemyRetreating)
            {
                speed *= 0.92f;
            }
            if (enemyRaider)
            {
                speed *= 1.22f;
            }
            else if (enemySaboteur)
            {
                speed *= 1.08f;
            }
                if (unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
                {
                    speed *= CrewSpeedBonus(g_game.crewMembers[static_cast<size_t>(unit.crewIndex)]);
                }
            if (NavalActorAttached(unit))
            {
                MoveNavalGuardOnDeck(unit, targetPos, std::min(speed, 1.8f), dt);
            }
            else if (allyFollowing && target == -1)
            {
                unit.moving = UpdateCrewFollowMovement(unit, speed, dt, 0.58f);
            }
            else
            {
                if (!hasMeleeSlot && distance < 3.3f)
                {
                    const XMFLOAT3 strafe = ShipRight(std::atan2(direction.x, direction.z));
                    const float strafeSide = unit.combatStrafeSide;
                    direction = {direction.x * 0.24f + strafe.x * strafeSide, 0.0f, direction.z * 0.24f + strafe.z * strafeSide};
                    const float strafeLength = std::sqrt(direction.x * direction.x + direction.z * direction.z);
                    if (strafeLength > 0.001f)
                    {
                        direction.x /= strafeLength;
                        direction.z /= strafeLength;
                    }
                }
                const auto beforeApproach=unit.position;
                if(covePursuit && !enemyRetreating && unit.panicTimer<=0.f){
                    auto& pace=unit.gullhookGait.approach;
                    const float room=std::max(0.f,distance-desiredRange);
                    const float brake=std::sqrt(.36f+23.f*room);
                    float wished=std::min(speed,brake);
                    if(distance>3.3f && !enemyRangedSkirmisher){
                        const float align=direction.x*std::sin(unit.yaw)+direction.z*std::cos(unit.yaw);
                        wished*=std::clamp(align,.14f,1.f);
                    }
                    pace+=std::clamp(wished-pace,-17.f*dt,13.f*dt);
                    speed=pace;
                }
                unit.position.x += direction.x * speed * dt;
                unit.position.z += direction.z * speed * dt;
                if(!covePursuit)unit.moveAnim += dt * speed * 5.0f;
                unit.moving = true;
                if (NavalActorAttached(unit) || IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
                {
                    ResolveFootUnitSceneCollisions(unit, 0.38f);
                }
                else
                {
                    unit.position.x = std::clamp(unit.position.x, -29.0f, 29.0f);
                    unit.position.z = std::clamp(unit.position.z, -18.8f, 20.5f);
                }
                if(covePursuit){
                    const float moved=Length2D(beforeApproach,unit.position);
                    unit.moving=moved>.01f*dt;
                    if(unit.moving && moved<speed*dt+.075f)
                        unit.moveAnim+=XM_2PI*moved/VoyageMotion::Stride(speed);
                }
            }
        }

        if (unit.panicTimer > 0.0f || target == -1)
        {
            continue;
        }

        distance = Length2D(unit.position, targetPos);
        if (enemySaboteur && sabotageStationIndex >= 0 && distance < 1.05f && unit.specialCooldown <= 0.0f)
        {
            ApplySabotageAtStation(unit, g_game.shipStations[static_cast<size_t>(sabotageStationIndex)]);
            continue;
        }
        if (enemyRaider &&
            distance > 1.45f &&
            distance < 4.4f &&
            unit.specialCooldown <= 0.0f)
        {
            const XMFLOAT3 rushDirection = Direction2D(unit.position, targetPos);
            const float rushDistance = 0.92f + static_cast<float>(unit.tier) * 0.12f;
            unit.position.x += rushDirection.x * rushDistance;
            unit.position.z += rushDirection.z * rushDistance;
            unit.yaw = std::atan2(rushDirection.x, rushDirection.z);
            unit.moveAnim += 1.6f;
            unit.meleeAnim = 0.28f;
            unit.specialCooldown = 2.0f;
            g_game.effects.push_back({unit.position, Color(1.0f, 0.64f, 0.16f), 0.0f, 0.28f, 1.1f});
            if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
            {
                ResolveFootUnitSceneCollisions(unit, 0.38f);
            }
            distance = Length2D(unit.position, targetPos);
        }
        const Equipment& crewEq = CrewEquipmentFor(i);
        const bool unitHasRanged = unit.team == UnitTeam::Enemy
            ? (unit.ammunition > 0 && ((unit.kind == FootUnitKind::Pirate && unit.tier > 1) || unit.kind == FootUnitKind::PirateGunner))
            : (crewEq.ranged >= 0 && Item(crewEq.ranged).kind == ItemKind::Ranged);
        const int unitRangedItemIndex = unit.team == UnitTeam::Enemy
            ? FootUnitRangedDisplayItemIndex(unit.kind, unit.tier)
            : crewEq.ranged;
        const RangedWeaponFamily unitRangedFamily =
            IsValidItemIndex(unitRangedItemIndex) &&
                Item(unitRangedItemIndex).kind == ItemKind::Ranged
            ? RangedFamily(Item(unitRangedItemIndex))
            : RangedWeaponFamily::Pistol;
        const CrewMember* crewMember = unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount()
            ? &g_game.crewMembers[static_cast<size_t>(unit.crewIndex)]
            : nullptr;
        const int enemyDamage = unit.kind == FootUnitKind::Primitive
            ? 5 + unit.tier * 4
            : (unit.kind == FootUnitKind::Crab ? 3 + unit.tier * 2 : (unit.kind == FootUnitKind::Seabird ? 2 + unit.tier * 2 : (unit.kind == FootUnitKind::PirateBrute ? 12 + unit.tier * 6 : (unit.kind == FootUnitKind::PirateRaider ? 5 + unit.tier * 5 : (unit.kind == FootUnitKind::PirateSaboteur ? 4 + unit.tier * 4 : 6 + unit.tier * 5)))));
        const int crewRangedDamage = unit.team == UnitTeam::Enemy
            ? enemyDamage
            : ApplyCrewHungerToDamage(Item(crewEq.ranged).power + 2 + g_game.crew.gunners + (crewMember ? CrewRangedBonus(*crewMember) : 0), crewMember);
        const float crewRangedSpeed = unit.team == UnitTeam::Enemy ? 1.0f : Item(crewEq.ranged).speed * (crewMember ? CrewSpeedBonus(*crewMember) : 1.0f);
        const float crewRangedKnockback = unit.team == UnitTeam::Enemy ? 1.35f + static_cast<float>(unit.tier) * 0.18f : 1.15f + static_cast<float>(Item(crewEq.ranged).power) * 0.025f;
        const bool crewRangedCrit = unit.team == UnitTeam::Ally && crewMember && RandomFromPosition(unit.position, unit.reload + static_cast<float>(i) * 0.33f) < CrewRangedCritChance(*crewMember);
        const bool enemyRangedTelegraph = unit.team == UnitTeam::Enemy && unitHasRanged &&
            distance < 13.5f && unit.reload > 0.0f && unit.reload <= 0.26f;
        if (enemyRangedTelegraph)
        {
            unit.moving = false;
            // `direction` may currently be reversed by close-range retreat.
            // Telegraph/aim must face the combat target, not the movement path.
            const XMFLOAT3 aimDirection = Direction2D(unit.position, targetPos);
            unit.yaw = std::atan2(aimDirection.x, aimDirection.z);
            unit.rangedAnim = std::max(unit.rangedAnim, 0.08f + (0.26f - unit.reload) * 0.35f);
        }
        if (unitHasRanged && distance < 13.5f && unit.reload <= 0.0f)
        {
            const int shotDamage = crewRangedDamage + (crewRangedCrit && crewMember ? crewMember->luck + 6 : 0);
            XMFLOAT3 shotDirection = Direction2D(unit.position, targetPos);
            if (unit.team == UnitTeam::Enemy)
            {
                const float accuracy = Clamp01(0.34f + static_cast<float>(unit.tier) * 0.13f + unit.morale * 0.34f);
                const float maxSpread = 0.44f * (1.0f - accuracy) + 0.025f;
                shotDirection = ApplyShotSpread2D(
                    shotDirection,
                    maxSpread,
                    unit.position,
                    g_game.timeSeconds + unit.reload + static_cast<float>(i) * 0.73f);
            }
            const XMFLOAT3 facingDirection = Direction2D(unit.position, targetPos);
            unit.yaw = std::atan2(facingDirection.x, facingDirection.z);
            FireFootShotDirection(
                unit.position,
                shotDirection,
                unit.team,
                shotDamage,
                crewRangedKnockback,
                crewRangedCrit,
                unitRangedFamily);
            if (unit.team == UnitTeam::Enemy)
            {
                unit.ammunition = std::max(0, unit.ammunition - 1);
            }
            if (unit.team == UnitTeam::Enemy)
            {
                unit.reload = unit.kind == FootUnitKind::PirateGunner
                    ? std::max(2.10f, 2.70f - static_cast<float>(unit.tier) * 0.15f)
                    : std::max(0.72f, 1.20f - static_cast<float>(unit.tier) * 0.08f);
            }
            else
            {
                unit.reload = std::max(
                    0.32f,
                    (1.00f - g_game.crew.gunners * 0.03f) / std::max(0.35f, crewRangedSpeed));
            }
            unit.rangedReloadDuration = unit.reload;
            unit.rangedAnim = 0.28f;
        }

        if (unit.team == UnitTeam::Enemy && windupReleased)
        {
            const bool heavyAttacker = unit.kind == FootUnitKind::PirateBrute || unit.kind == FootUnitKind::Primitive;
            const float heavyRange = heavyAttacker ? 2.35f : 1.95f;
            if (distance < heavyRange)
            {
                const int heavyDamage = enemyDamage + (heavyAttacker ? 9 + unit.tier * 4 : 4 + unit.tier * 2);
                const float heavyKnockback = 2.85f + static_cast<float>(unit.tier) * 0.55f;
                if (target == -2)
                {
                    DamagePlayer(heavyDamage, unit.position, heavyKnockback, true);
                    if (unit.team == UnitTeam::Enemy)
                    {
                        InterruptShipBattleHelmByMelee();
                    }
                }
                else if (target >= 0)
                {
                    DamageFootUnit(static_cast<size_t>(target), heavyDamage, unit.position, heavyKnockback);
                }
                g_game.effects.push_back({unit.position, Color(1.0f, 0.46f, 0.12f), 0.0f, 0.44f, 1.65f});
            }
            unit.meleeCooldown = heavyAttacker ? 1.55f : 1.20f;
            unit.meleeAnim = 0.44f;
            unit.meleeCrit = heavyAttacker;
            continue;
        }

        if (unit.team == UnitTeam::Enemy &&
            (unit.kind == FootUnitKind::PirateBrute || unit.kind == FootUnitKind::Primitive) &&
            distance < 2.45f &&
            unit.specialCooldown <= 0.0f &&
            unit.meleeCooldown <= 0.0f)
        {
            unit.windupDuration = 0.0f;
            unit.windupTimer = FootUnitLegacyWindupDuration(unit);
            unit.windupDuration = unit.windupTimer;
            unit.specialCooldown = unit.kind == FootUnitKind::PirateBrute ? 3.8f : 3.0f;
            unit.meleeCooldown = unit.windupTimer + 0.25f;
            unit.meleeAnim = unit.windupTimer + 0.20f;
            unit.meleeCrit = true;
            g_game.effects.push_back({unit.position, Color(1.0f, 0.32f, 0.10f), 0.0f, 0.36f, 1.35f});
            continue;
        }

        if (unit.team == UnitTeam::Enemy &&
            (unit.kind == FootUnitKind::Crab || unit.kind == FootUnitKind::Seabird) &&
            distance > 1.25f &&
            distance < 3.20f &&
            unit.specialCooldown <= 0.0f)
        {
            const XMFLOAT3 pounceDirection = Direction2D(unit.position, targetPos);
            const float pounceDistance = unit.kind == FootUnitKind::Seabird ? 0.92f : 0.68f;
            unit.position.x += pounceDirection.x * pounceDistance;
            unit.position.z += pounceDirection.z * pounceDistance;
            if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
            {
                ResolveFootUnitSceneCollisions(unit, 0.30f);
            }
            unit.yaw = std::atan2(pounceDirection.x, pounceDirection.z);
            unit.moveAnim += 1.4f;
            unit.meleeAnim = 0.28f;
            unit.specialCooldown = unit.kind == FootUnitKind::Seabird ? 2.1f : 2.5f;
            g_game.effects.push_back({unit.position, Color(0.92f, 0.72f, 0.22f), 0.0f, 0.25f, 1.0f});
            distance = Length2D(unit.position, targetPos);
        }

        const float variantRoll = RandomFromPosition(
            unit.position,
            g_game.timeSeconds + static_cast<float>(i) * 1.17f);
        const int selectedAttackVariant =
            g_game.actionTestArena && unit.team == UnitTeam::Enemy &&
                g_game.actionDebugForcedEnemyVariant >= 0
            ? std::clamp(g_game.actionDebugForcedEnemyVariant, 0, 2)
            : (unit.team == UnitTeam::Ally
                ? (variantRoll > 0.78f ? 2 : (variantRoll > 0.42f ? 1 : 0))
                : (variantRoll > 0.72f ? 2 : (variantRoll > 0.36f ? 1 : 0)));
        const WeaponFamily selectedActionFamily =
            FootUnitCommittedMeleeFamily(unit, i);
        const HumanoidMeleeActionDefinition& selectedActionDefinition =
            HumanoidMeleeActionDefinitionFor(
                selectedActionFamily, selectedAttackVariant);
        const float basicMeleeStartRange = unit.team == UnitTeam::Enemy
            ? selectedActionDefinition.startRange
            : 1.80f;
        if (distance < basicMeleeStartRange &&
            unit.meleeCooldown <= 0.0f && hasMeleeSlot)
        {
            if ((unit.team == UnitTeam::Enemy || unit.team == UnitTeam::Ally) &&
                unit.kind != FootUnitKind::PirateBrute &&
                unit.kind != FootUnitKind::Primitive &&
                unit.kind != FootUnitKind::Crab &&
                unit.kind != FootUnitKind::Seabird)
            {
                unit.attackVariant = selectedAttackVariant;
                unit.attackChainStep = 0;
                unit.specialState = 10;
                unit.specialApplied = false;
                BeginFootUnitBasicMeleeAttack(
                    unit,
                    selectedActionFamily,
                    targetPos);
                unit.actionStateTimer = FootUnitAttackStartupDuration(unit);
                unit.meleeCooldown = unit.actionStateTimer + 0.72f;
                unit.meleeAnim = unit.actionStateTimer + 0.26f;
                continue;
            }
            const int crewMeleeDamage = unit.team == UnitTeam::Enemy
                ? enemyDamage
                : ApplyCrewHungerToDamage(((crewEq.melee >= 0 && Item(crewEq.melee).kind == ItemKind::Melee) ? Item(crewEq.melee).power : 5) + g_game.crew.swordplay + (crewMember ? CrewMeleeBonus(*crewMember) : 0), crewMember);
            const float crewMeleeKnockback = unit.team == UnitTeam::Enemy
                ? 1.75f + static_cast<float>(unit.tier) * 0.30f
                : (1.85f + static_cast<float>(crewMeleeDamage) * 0.035f) * (crewMember ? WeightyStrikeMultiplier(CrewSkillLevel(*crewMember, SkillKind::WeightyStrike)) : 1.0f);
            if (target == -2)
            {
                const PlayerDefenseResult defense = DamagePlayer(unit.team == UnitTeam::Enemy ? crewMeleeDamage : 0, unit.position, crewMeleeKnockback);
                if (defense == PlayerDefenseResult::Parried)
                {
                    DamageFootUnitPosture(unit, (IsLargeMonsterKind(unit.kind) ? 34.0f : 28.0f) * PlayerPostureDamageMultiplier());
                    unit.meleeCooldown = 1.35f;
                    unit.specialCooldown = std::max(unit.specialCooldown, 0.85f);
                    unit.hitReactionDuration = 0.42f;
                    unit.hitReactionTimer = 0.42f;
                    unit.hitReactionYawOffset = 0.58f;
                    unit.hitReactionLean = 0.30f;
                    AddKnockback(unit.knockbackVelocity, unit.position, g_game.captainPosition, 1.15f);
                }
                if (unit.team == UnitTeam::Enemy)
                {
                    InterruptShipBattleHelmByMelee();
                }
            }
            else if (target >= 0)
            {
                DamageFootUnit(static_cast<size_t>(target), crewMeleeDamage, unit.position, crewMeleeKnockback);
            }
            if (unit.meleeCooldown <= 0.0f)
            {
                unit.meleeCooldown = enemyRaider ? 0.82f : (enemySaboteur ? 1.28f : 1.1f);
            }
            unit.meleeAnim = 0.34f;
            unit.meleeCrit = false;
        }
    }

}

bool HasActiveCombatThreat()
{
    if (IsShipBattleActive() && g_game.shipBattlePhase != ShipBattlePhase::VictoryChoice)
    {
        return true;
    }

    for (const FootUnit& unit : g_game.footUnits)
    {
        if (IsHostileToCrew(unit))
        {
            return true;
        }
    }

    for (const Projectile& projectile : g_game.projectiles)
    {
        if (projectile.age < 4.5f)
        {
            return true;
        }
    }

    for (const Captain& captain : g_game.captains)
    {
        if (captain.defeated)
        {
            continue;
        }
        const bool canFight = g_game.ship.hull > 0 && g_game.ship.infamy >= captain.requiredInfamy;
        if (canFight && Length2D(captain.position, g_game.shipPosition) <= 95.0f)
        {
            return true;
        }
    }

    return false;
}

void DamagePlayerShipInBattle(int damage, const XMFLOAT3* worldImpact = nullptr)
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }
    if (g_game.shipBattlePhase == ShipBattlePhase::Sighting ||
        g_game.shipBattlePhase == ShipBattlePhase::Preparation)
    {
        return;
    }

    const XMFLOAT3 localImpact=worldImpact ? ShipVisualWorldToLocal(*worldImpact,g_game.shipPosition,g_game.shipYaw) : XMFLOAT3{0,kDeckGroundY,-1};
    ApplyPlayerShipHullDamage(std::max(1,damage),localImpact,0);
    if (!worldImpact)
        g_game.effects.push_back({{0.0f,DeckGroundY()+1.3f,-1.0f},Color(0.86f,0.12f,0.08f),0.0f,0.75f,2.1f,true});
    if (g_game.ship.hull <= 0)
    {
        g_game.shipBattleLost = true;
        RecoverFromShipBattleDefeat();
    }
    else
    {
        LogMessage(L"Enemy cannon hit the hull.");
    }
}

XMFLOAT3 ShipBattleDeckPressurePoint(const ShipBattleEnemyShip& enemy, float salt)
{
    const float sideSign = ShipBattleSideSign(enemy.side);
    const float lane = RandomFromPosition(enemy.position, salt) * 6.4f - 3.2f;
    const float depth = RandomFromPosition(enemy.position, salt + 1.17f) * 8.2f - 4.9f;
    return {
        sideSign * (3.25f - RandomFromPosition(enemy.position, salt + 2.11f) * 1.4f),
        DeckGroundY() + 1.15f,
        std::clamp(depth + lane * 0.10f, -5.2f, 3.2f)};
}

void AddDeckHazard(DeckHazardKind kind, const XMFLOAT3& position, float radius, float duration, float intensity)
{
    if (!IsShipBattleActive())
    {
        return;
    }

    constexpr size_t kMaxDeckHazards = 10;
    if (g_game.deckHazards.size() >= kMaxDeckHazards)
    {
        auto weakest = std::min_element(
            g_game.deckHazards.begin(),
            g_game.deckHazards.end(),
            [](const DeckHazard& a, const DeckHazard& b)
            {
                return (a.duration - a.age) < (b.duration - b.age);
            });
        if (weakest != g_game.deckHazards.end())
        {
            g_game.deckHazards.erase(weakest);
        }
    }

    DeckHazard hazard;
    hazard.kind = kind;
    hazard.position = {
        std::clamp(position.x, -3.45f, 3.45f),
        DeckGroundY(),
        std::clamp(position.z, -5.1f, 3.1f)};
    hazard.radius = radius;
    hazard.duration = duration;
    hazard.intensity = intensity;
    g_game.deckHazards.push_back(hazard);
}

void AddShipBattleFireImpact(const ShipBattleEnemyShip& enemy, float salt)
{
    XMFLOAT3 impact = ShipBattleDeckPressurePoint(enemy, salt);
    impact.y = DeckGroundY();
    AddDeckHazard(DeckHazardKind::Fire, impact, 0.95f + enemy.approach * 0.35f, 5.5f + static_cast<float>(enemy.tier) * 0.9f, 0.75f + enemy.approach * 0.35f);
    AddDeckHazard(DeckHazardKind::Smoke, {impact.x * 0.86f, DeckGroundY(), impact.z + 0.25f}, 1.65f, 4.6f, 0.55f + enemy.approach * 0.25f);
    g_game.effects.push_back({{impact.x, DeckGroundY() + 0.55f, impact.z}, Color(1.0f, 0.32f, 0.08f), 0.0f, 0.62f, 2.1f, true});
}

void UpdateDeckHazards(float dt)
{
    g_game.shipBattleFirePressure = 0.0f;
    if (g_game.deckHazards.empty())
    {
        return;
    }

    for (DeckHazard& hazard : g_game.deckHazards)
    {
        hazard.age += dt;
        const float life = 1.0f - Clamp01(hazard.age / std::max(hazard.duration, 0.001f));
        const float strength = hazard.intensity * life;
        if (hazard.kind == DeckHazardKind::Fire)
        {
            g_game.shipBattleFirePressure += strength;
            if (Length2D(hazard.position, g_game.captainPosition) < hazard.radius && g_game.playerHealth > 0)
            {
                if (RandomFromPosition(hazard.position, g_game.shipBattleTimer + hazard.age) < dt * 0.42f * strength)
                {
                    DamagePlayer(2 + static_cast<int>(strength * 3.0f), hazard.position, 0.55f);
                }
            }

            for (size_t i = 0; i < g_game.footUnits.size(); ++i)
            {
                FootUnit& unit = g_game.footUnits[i];
                if (!unit.alive || Length2D(unit.position, hazard.position) >= hazard.radius)
                {
                    continue;
                }
                if (IsLargeMonsterKind(unit.kind))
                {
                    unit.fireSuppressionTimer = std::max(unit.fireSuppressionTimer, 4.5f);
                }
                unit.panicTimer = std::max(unit.panicTimer, 0.35f);
                if (RandomFromPosition(unit.position, hazard.age + static_cast<float>(i)) < dt * 0.30f * strength)
                {
                    DamageFootUnit(i, 1 + static_cast<int>(strength * 2.0f), hazard.position, 0.42f, false);
                }
            }
        }
        else
        {
            g_game.shipBattleFirePressure += strength * 0.35f;
        }
    }

    if (g_game.shipBattleFirePressure > 0.01f)
    {
        g_game.cannonCooldown += dt * std::min(0.65f, g_game.shipBattleFirePressure * 0.075f);
        g_game.cannonCrewFatigue = Clamp01(g_game.cannonCrewFatigue + dt * std::min(0.12f, g_game.shipBattleFirePressure * 0.020f));
    }

    g_game.deckHazards.erase(
        std::remove_if(
            g_game.deckHazards.begin(),
            g_game.deckHazards.end(),
            [](const DeckHazard& hazard)
            {
                return hazard.age >= hazard.duration;
}),
        g_game.deckHazards.end());
}

void EnterWorldSwimming(const XMFLOAT3& startPosition, bool preserveMotion = false);
bool UpdateBoardShipViaLadder(float dt);

void UpdateGrappleMovement(float dt)
{
    g_game.grappleCooldown = std::max(0.0f, g_game.grappleCooldown - dt);
    g_game.grappleActive = false;
    g_game.grappleTimer = 0.0f;
    g_game.grappleDuration = 0.0f;
}

float Length3D(const XMFLOAT3& value)
{
    return std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
}

XMFLOAT3 Normalize3D(const XMFLOAT3& value, const XMFLOAT3& fallback)
{
    const float length = Length3D(value);
    if (length < 0.001f)
    {
        return fallback;
    }
    return {value.x / length, value.y / length, value.z / length};
}

float Dot3D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

XMFLOAT3 Add3D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

XMFLOAT3 Sub3D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

XMFLOAT3 Scale3D(const XMFLOAT3& value, float scale)
{
    return {value.x * scale, value.y * scale, value.z * scale};
}

XMFLOAT3 ClampLength3D(const XMFLOAT3& value, float maxLength)
{
    const float length = Length3D(value);
    if (length <= maxLength || length < 0.001f)
    {
        return value;
    }
    return Scale3D(value, maxLength / length);
}

XMFLOAT3 ProjectOntoPlane(const XMFLOAT3& value, const XMFLOAT3& normal)
{
    return Sub3D(value, Scale3D(normal, Dot3D(value, normal)));
}

XMFLOAT3 Lerp3D(const XMFLOAT3& a, const XMFLOAT3& b, float t)
{
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t};
}

XMFLOAT3 PlayerGrapplePosition()
{
    if (g_game.mode == PlayerMode::ShipSteering && IsShipBattleActive())
    {
        return g_game.captainLocal;
    }
    XMFLOAT3 position = g_game.captainPosition;
    position.y = g_game.captainY;
    if (IsWorldIslandWalk())
    {
        position.y = g_game.captainPosition.y;
    }
    return position;
}

struct PlayerGrappleTuning
{
    float range = 10.0f;
    float hookSpeed = 30.0f;
    float minFireDuration = 0.10f;
    float maxFireDuration = 0.34f;
    float ropeLengthScale = 1.0f;
    float minRopeLength = 1.8f;
    float maxTime = 0.80f;
    float maxSpeed = 10.0f;
    float pullForce = 12.0f;
    float directInputForce = 2.0f;
    float swingInputForce = 5.0f;
    float forwardAssist = 0.0f;
    float gravity = 8.8f;
    float ropeTension = 8.0f;
    float releaseBoost = 1.0f;
    float cooldownBase = 3.0f;
    float cooldownDistanceScale = 0.0f;
    float damageKnockback = 1.8f;
};

PlayerGrappleTuning BuildPlayerGrappleTuning(const ItemDef& grapple)
{
    const float power = static_cast<float>(std::max(1, grapple.power));
    const float speed = std::max(0.10f, grapple.speed);
    PlayerGrappleTuning tuning{};
    switch (grapple.grappleStyle)
    {
    case GrappleStyle::Loader:
        tuning.range = 9.2f + power * 0.20f + speed * 1.40f;
        tuning.hookSpeed = 23.0f + speed * 5.0f;
        tuning.ropeLengthScale = 1.00f;
        tuning.minRopeLength = 1.70f;
        tuning.maxTime = 0.68f + speed * 0.10f;
        tuning.maxSpeed = 8.4f + speed * 0.65f + power * 0.045f;
        tuning.pullForce = 17.5f + power * 0.22f + speed * 2.2f;
        tuning.directInputForce = 2.0f + speed * 0.35f;
        tuning.swingInputForce = 2.2f;
        tuning.releaseBoost = 0.80f;
        tuning.cooldownBase = 3.35f;
        tuning.cooldownDistanceScale = 0.035f;
        tuning.damageKnockback = 2.30f;
        break;
    case GrappleStyle::SpiderSwing:
        tuning.range = 17.2f + power * 0.18f + speed * 4.6f;
        tuning.hookSpeed = 32.0f + speed * 8.0f;
        tuning.minFireDuration = 0.09f;
        tuning.maxFireDuration = 0.30f;
        tuning.ropeLengthScale = 0.94f;
        tuning.minRopeLength = 2.80f;
        tuning.maxTime = 4.10f + speed * 0.48f;
        tuning.maxSpeed = 11.2f + speed * 0.95f + power * 0.040f;
        tuning.pullForce = 3.4f + speed * 0.8f;
        tuning.directInputForce = 1.2f;
        tuning.swingInputForce = 10.6f + speed * 2.5f + power * 0.07f;
        tuning.forwardAssist = 2.1f + speed * 0.35f;
        tuning.gravity = 8.5f;
        tuning.ropeTension = 7.5f + speed * 1.1f;
        tuning.releaseBoost = 1.85f;
        tuning.cooldownBase = 1.05f;
        tuning.cooldownDistanceScale = 0.025f;
        tuning.damageKnockback = 1.45f;
        break;
    case GrappleStyle::Pathfinder:
        tuning.range = 13.4f + power * 0.24f + speed * 4.0f;
        tuning.hookSpeed = 38.0f + speed * 9.0f;
        tuning.minFireDuration = 0.08f;
        tuning.maxFireDuration = 0.26f;
        tuning.ropeLengthScale = 0.98f;
        tuning.minRopeLength = 1.75f;
        tuning.maxTime = 0.78f + speed * 0.18f;
        tuning.maxSpeed = 10.8f + speed * 1.0f + power * 0.050f;
        tuning.pullForce = 16.8f + power * 0.18f + speed * 2.1f;
        tuning.directInputForce = 3.2f;
        tuning.swingInputForce = 6.2f + speed * 0.65f;
        tuning.forwardAssist = 0.45f;
        tuning.releaseBoost = 1.30f;
        tuning.cooldownBase = 2.95f;
        tuning.cooldownDistanceScale = 0.095f;
        tuning.damageKnockback = 1.80f;
        break;
    case GrappleStyle::Titanfall:
        tuning.range = 14.6f + power * 0.25f + speed * 4.2f;
        tuning.hookSpeed = 45.0f + speed * 10.0f;
        tuning.minFireDuration = 0.07f;
        tuning.maxFireDuration = 0.23f;
        tuning.ropeLengthScale = 0.96f;
        tuning.minRopeLength = 1.90f;
        tuning.maxTime = 0.94f + speed * 0.17f;
        tuning.maxSpeed = 13.2f + speed * 1.00f + power * 0.065f;
        tuning.pullForce = 18.2f + power * 0.21f + speed * 2.5f;
        tuning.directInputForce = 4.6f;
        tuning.swingInputForce = 7.2f + speed * 0.80f;
        tuning.forwardAssist = 2.8f + speed * 0.45f;
        tuning.releaseBoost = 2.25f;
        tuning.cooldownBase = 2.20f;
        tuning.cooldownDistanceScale = 0.060f;
        tuning.damageKnockback = 2.05f;
        break;
    case GrappleStyle::None:
    default:
        break;
    }
    return tuning;
}

#include "gameplay/combat/pirate_player_grapple_state_original_declarations_cpu.h"

void CarryPlayerGrappleMomentum(bool applyReleaseBoost)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    CarryPlayerGrappleMomentumOriginalCpu(sources, applyReleaseBoost);
}

void StopPlayerGrapple(bool applyReleaseBoost)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    StopPlayerGrappleOriginalCpu(sources, applyReleaseBoost);
}

float PlayerGrappleRange(const ItemDef& grapple)
{
    return BuildPlayerGrappleTuning(grapple).range;
}

float PlayerGrappleBaseCooldown(const ItemDef& grapple, float distanceMoved)
{
    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(grapple);
    return tuning.cooldownBase + distanceMoved * tuning.cooldownDistanceScale;
}

void FinishPlayerGrappleCooldown()
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    FinishPlayerGrappleCooldownOriginalCpu(sources);
}

bool IsValidPlayerGrappleUnitIndex(int unitIndex)
{
    return unitIndex >= 0 && unitIndex < static_cast<int>(g_game.footUnits.size());
}

XMFLOAT3 PlayerGrappleUnitAnchor(const FootUnit& unit)
{
    return {unit.position.x, unit.position.y + 0.58f, unit.position.z};
}

float PlayerGrappleUnitResistance(const FootUnit& unit)
{
    float resistance = static_cast<float>(unit.maxHealth) * 0.016f + static_cast<float>(unit.tier) * 0.45f;
    switch (unit.kind)
    {
    case FootUnitKind::Troll:
        resistance += 4.8f;
        break;
    case FootUnitKind::PirateBrute:
        resistance += 1.25f;
        break;
    case FootUnitKind::Primitive:
        resistance += 0.82f;
        break;
    case FootUnitKind::PirateSaboteur:
        resistance += 0.18f;
        break;
    case FootUnitKind::PirateRaider:
    case FootUnitKind::PirateGunner:
        resistance -= 0.16f;
        break;
    case FootUnitKind::Crab:
    case FootUnitKind::Seabird:
        resistance -= 0.42f;
        break;
    case FootUnitKind::TrainingDummy:
        resistance += 4.0f;
        break;
    case FootUnitKind::Pirate:
    default:
        break;
    }
    return std::max(0.10f, resistance);
}

bool ShouldPlayerGrapplePullUnit(const FootUnit& unit, const ItemDef& grapple)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    return ShouldPlayerGrapplePullUnitOriginalCpu(sources, unit, grapple);
}

void AlertPlayerGrappleUnit(FootUnit& unit)
{
    if (unit.team != UnitTeam::Enemy || unit.hostile)
    {
        return;
    }

    unit.hostile = true;
    unit.panicTimer = 0.0f;
    unit.aggroOnProximity = false;
    g_game.effects.push_back({unit.position, Color(0.92f, 0.16f, 0.10f), 0.0f, 0.45f, 1.35f});
}

bool RefreshPlayerGrappleUnitAnchor()
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    return RefreshPlayerGrappleUnitAnchorOriginalCpu(sources);
}

void FacePlayerGrappleDirection(const XMFLOAT3& direction)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    FacePlayerGrappleDirectionOriginalCpu(sources, direction);
}

void ReleasePlayerGrapple()
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    ReleasePlayerGrappleOriginalCpu(sources);
}

bool IsPlayerGrappleSceneAllowed()
{
    const bool shipBattleHelmGrapple = IsShipBattleActive() && g_game.mode == PlayerMode::ShipSteering;
    return (IsWalkMode() || shipBattleHelmGrapple) &&
        !g_game.inventoryOpen &&
        !g_game.pauseMenuOpen &&
        !g_game.shopOpen &&
        !g_game.saveMenuOpen &&


        !g_game.playerClimbingShipLadder;
}

void RefreshWorldMovementCollision(int islandIndex)
{
    if (islandIndex >= 0)
    {
        if (g_sceneCollisionWorldIslandIndex != islandIndex ||
            g_worldShipLocalColliders.empty())
        {
            RebuildWorldIslandInteractionColliders(islandIndex);
        }
        else
        {
            UpdateWorldShipDeckColliderTransforms();
        }
        return;
    }

    if (g_sceneCollisionWorldIslandIndex >= 0 ||
        !g_sceneColliders.empty() ||
        !g_sceneTerrainTriangles.empty())
    {
        ClearSceneCollision();
        AddWorldShipDeckColliders();
    }
    else if (g_worldShipLocalColliders.empty())
    {
        AddWorldShipDeckColliders();
    }
    else
    {
        UpdateWorldShipDeckColliderTransforms();
    }
}

void RebuildPlayerGrappleCollision()
{
    if (IsLocalCombatScene())
    {
        RebuildShipDeckColliders();
    }
    else if (IsWorldDeckWalk())
    {
        RefreshWorldMovementCollision(g_game.autoLoadedWorldIslandIndex);
    }
    else if (IsWorldIslandWalk() && g_game.activeWorldIslandIndex >= 0)
    {
        if (g_sceneCollisionWorldIslandIndex != g_game.activeWorldIslandIndex)
        {
            RebuildWorldIslandInteractionColliders(g_game.activeWorldIslandIndex);
        }
    }
    else if (IsWorldSwimming())
    {
        RefreshWorldMovementCollision(
            HasLoadedWorldIslandInteractions() ? g_loadedWorldIslandInteractions : -1);
    }
}

#include "gameplay/combat/pirate_player_grapple_unit_queries_original_cpu.h"

bool FindPlayerGrappleUnitTarget(const XMFLOAT3& origin, const XMFLOAT3& aim, float range, XMFLOAT3& anchor, int& unitIndex)
{
    return FindPlayerGrappleUnitTargetOriginalCpu(PlayerGrappleUnitQueryDefaultSourcesCpu{}, origin, aim, range, anchor, unitIndex);
}

bool FindPlayerGrappleUnitHitAlongSegment(const XMFLOAT3& from, const XMFLOAT3& to, XMFLOAT3& anchor, int& unitIndex)
{
    return FindPlayerGrappleUnitHitAlongSegmentOriginalCpu(PlayerGrappleUnitQueryDefaultSourcesCpu{}, from, to, anchor, unitIndex);
}

#include "gameplay/combat/pirate_player_grapple_scene_queries_original_cpu.h"

bool FindPlayerGrappleSceneHitAlongSegment(const XMFLOAT3& from, const XMFLOAT3& to, XMFLOAT3& anchor)
{
    return FindPlayerGrappleSceneHitAlongSegmentOriginalCpu(PlayerGrappleSceneQueryDefaultSourcesCpu{}, from, to, anchor);
}

bool FindPlayerGrappleSceneAnchor(const XMFLOAT3& origin, const XMFLOAT3& aim, float range, XMFLOAT3& anchor)
{
    return FindPlayerGrappleSceneAnchorOriginalCpu(PlayerGrappleSceneQueryDefaultSourcesCpu{}, origin, aim, range, anchor);
}

bool FindPlayerGrappleAutoAnchor(const XMFLOAT3& origin, const XMFLOAT3& aim, float range, XMFLOAT3& anchor)
{
    return FindPlayerGrappleAutoAnchorOriginalCpu(PlayerGrappleSceneQueryDefaultSourcesCpu{}, origin, aim, range, anchor);
}

XMFLOAT3 EstimatePlayerGrappleLaunchVelocity()
{
    XMFLOAT3 velocity{g_game.playerKnockbackVelocity.x, std::max(g_game.jumpVelocity, 0.0f), g_game.playerKnockbackVelocity.z};
    if (!IsWalkMode() || g_game.playerControlLockTimer > 0.0f || g_game.playerHealth <= 0)
    {
        return velocity;
    }

    float moveForward = 0.0f;
    float moveRight = 0.0f;
    if (g_game.keys['W']) moveForward += 1.0f;
    if (g_game.keys['S']) moveForward -= 1.0f;
    if (g_game.keys['D']) moveRight += 1.0f;
    if (g_game.keys['A']) moveRight -= 1.0f;

    const float inputLength = std::sqrt(moveForward * moveForward + moveRight * moveRight);
    if (inputLength > 0.001f)
    {
        moveForward /= inputLength;
        moveRight /= inputLength;
    }
    else
    {
        return velocity;
    }

    const XMFLOAT3 viewForward = ShipForward(g_game.camera.yaw);
    const XMFLOAT3 viewRight = ShipRight(g_game.camera.yaw);
    XMFLOAT3 moveDir{
        viewForward.x * moveForward + viewRight.x * moveRight,
        0.0f,
        viewForward.z * moveForward + viewRight.z * moveRight};
    moveDir = Normalize3D(moveDir, {0.0f, 0.0f, 0.0f});

    if (g_game.mode == PlayerMode::Swimming)
    {
        velocity = Add3D(velocity, Scale3D(moveDir, kSwimMoveSpeed * PlayerHungerMoveScale()));
    }
    else
    {
        const bool wantsRun = g_game.keys[VK_SHIFT] && g_game.stamina > 0.05f;
        const float slowScale = g_game.playerSlowTimer > 0.0f ? 0.55f : 1.0f;
        const bool canRun = PlayerEncumbranceRatio() < 1.5f;
        const float walkSpeed = kCharacterGroundMoveScale * (((wantsRun && canRun) ? 5.8f : 3.4f) + static_cast<float>(g_game.crew.swordplay) * 0.04f) * PlayerMoveBonus() * slowScale * PlayerEncumbranceMoveScale() * PlayerHungerMoveScale();
        velocity = Add3D(velocity, Scale3D(moveDir, walkSpeed));
    }
    return velocity;
}

void TryUsePlayerGrapple()
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    TryUsePlayerGrappleOriginalCpu(sources);
}

void UpdatePlayerGrappleFiring(float dt)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    UpdatePlayerGrappleFiringOriginalCpu(sources, dt);
}

void UpdatePlayerGrappleRetracting(float dt)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    UpdatePlayerGrappleRetractingOriginalCpu(sources, dt);
}

void ApplyPlayerGrappleDamageIfNeeded()
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    ApplyPlayerGrappleDamageIfNeededOriginalCpu(sources);
}

bool MovePlayerGrappleTargetTowardPlayer(float dt)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    return MovePlayerGrappleTargetTowardPlayerOriginalCpu(sources, dt);
}

bool CompleteWorldShipDeckBoarding(const XMFLOAT3& worldPosition, bool fromGrapple)
{
    if (IsWorldDeckWalk())
    {
        g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
        return true;
    }

    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_game.playerClimbingShipLadder = false;
    g_game.playerBoardShipTimer = 0.0f;
    g_game.playerSwimAnimationBlend = 0.0f;
    g_game.captainPosition = worldPosition;
    g_game.captainLocal = ShipVisualWorldToLocal(worldPosition, g_game.shipPosition, g_game.shipYaw);
    g_game.captainY = worldPosition.y;
    if (fromGrapple)
    {
        StopPlayerGrapple(false);
        g_game.playerGrappleVelocity = {0.0f, 0.0f, 0.0f};
        FinishPlayerGrappleCooldown();
    }
    ClearSceneCollision();
    AddWorldShipDeckColliders();
    if (g_game.autoLoadedWorldIslandIndex >= 0)
    {
        AddWorldIslandInteractionColliders(g_game.autoLoadedWorldIslandIndex);
    }
    LogMessage(L"Back aboard.");
    return true;
}

#include "gameplay/naval/pirate_naval_boarding.h"

bool TryLandOnNavalEnemyDeck(const XMFLOAT3& previous, const XMFLOAT3& desired)
{
    if (!NavalRuntimeActive() || g_game.mode == PlayerMode::ShipSteering) return false;
    if (!g_game.playerGrappleActive && g_game.jumpVelocity == 0.0f &&
        !g_game.playerWasAirborne && g_navalCaptainLocation.supportedShip > 0) return false;
    XMFLOAT3 contact{};
    int index = -1;
    if (!NavalEnemyLandingContact(previous, desired, contact, index)) return false;
    if (!g_game.playerGrappleActive && g_game.jumpVelocity == 0.0f &&
        g_navalCaptainLocation.supportedShip == index + 1 && Length3D(Sub3D(previous, contact)) < 0.03f) return false;
    const bool boarding = g_navalBoarding.active;
    const bool grappleLanding = g_game.playerGrappleActive;
    const float impact = std::max(g_game.playerPeakFallSpeed, std::max(0.0f, -g_game.jumpVelocity));
    const XMFLOAT3 arrivalVelocity = g_game.playerGrappleVelocity;
    if (grappleLanding)
    {
        StopPlayerGrapple(false);
        FinishPlayerGrappleCooldown();
    }
    g_game.mode = PlayerMode::DeckWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = g_game.activeWorldIslandIndex = -1;
    g_game.playerClimbingShipLadder = false;
    g_game.playerBoardShipTimer = 0.0f;
    g_game.playerSwimAnimationBlend = 0.0f;
    g_game.captainPosition = contact;
    g_game.captainY = contact.y;
    g_game.jumpVelocity = 0.0f;
    g_game.captainLocal = ShipVisualWorldToLocal(contact, g_game.shipPosition, g_game.shipYaw);
    if (grappleLanding)
    {
        // StopPlayerGrapple carries release momentum. A deck landing instead
        // keeps only a small, bounded ship-relative planar continuation.
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(index)];
        const XMFLOAT3 relative = ClampLength3D({arrivalVelocity.x - enemy.worldVelocity.x, 0.0f,
            arrivalVelocity.z - enemy.worldVelocity.z}, boarding ? 0.0f : 1.4f);
        g_game.playerPlanarVelocity = {relative.x, relative.z};
        g_game.playerKnockbackVelocity = {};
        g_game.playerGrappleVelocity = {};
        g_game.playerGrappleMomentumTimer = 0.0f;
    }
    ApplyPlayerLandingFeedback(boarding ? 3.0f : impact);
    g_game.playerWasAirborne = false;
    g_game.playerAirborneTimer = g_game.playerPeakFallSpeed = 0.0f;
    UpdateNavalCaptainLocation();
    return true;
}

bool TryResolveWorldShipDeckBoarding(const XMFLOAT3& previous, const XMFLOAT3& desired, bool fromGrapple)
{
    if (PirateLeviathanRider::TryLand(previous, desired)) return true;
    if (TryLandOnNavalEnemyDeck(previous, desired)) return true;
    if (g_game.scene != SceneKind::WorldMap)
    {
        return false;
    }

    if (IsWorldSwimming())
    {
        // Swimming is valid only while the captain is in the water. Detect the
        // physical trajectory entering the ship's deck airspace before a rail,
        // hull, or mast collider can stop that movement. Ownership changes here
        // without snapping the captain to a deck coordinate.
        const XMFLOAT3 move = Sub3D(desired, previous);
        const int steps = std::clamp(
            static_cast<int>(std::ceil(Length3D(move) / 0.12f)),
            1,
            96);
        constexpr float kDeckOwnershipCaptureMargin =
            kCaptainCollisionRadius + 0.16f;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const XMFLOAT3 sample = Lerp3D(previous, desired, t);
            if (!IsInsideWorldShipDeckPosition(
                    sample,
                    kDeckOwnershipCaptureMargin))
            {
                continue;
            }

            const float deckPlaneY = WorldDeckGroundYAtWorldXZ(sample);
            if (sample.y >= deckPlaneY - 0.08f)
            {
                return CompleteWorldShipDeckBoarding(desired, fromGrapple);
            }
        }
    }

    if (!IsInsideWorldShipDeckPosition(desired, 0.02f))
    {
        return false;
    }

    float supportY = kWorldIslandFallGroundY;
    if (!WorldShipDeckSupportGroundY(
            desired,
            CaptainCapsule(),
            desired.y + 0.10f,
            supportY) ||
        desired.y < supportY - 0.06f ||
        desired.y > supportY + 0.14f)
    {
        return false;
}

    // Boarding changes only gameplay ownership. The grapple must physically
    // reach the deck; no nearest-tile or deck-height coordinate snap occurs.
    return CompleteWorldShipDeckBoarding(desired, fromGrapple);
}

bool TryResolveWorldIslandGrappleLanding(const XMFLOAT3& desired)
{
    if (g_game.scene != SceneKind::WorldMap || !HasLoadedWorldIslandInteractions())
    {
        return false;
    }

    const int islandIndex = ActiveWorldTerrainIslandAt(
        desired,
        kCaptainCollisionRadius * 1.10f);
    if (!IsValidWorldIslandIndex(islandIndex))
    {
        return false;
    }
    if (IsWorldIslandLandingBlockedByStreaming(islandIndex)) return false;

    float supportY = kWorldIslandFallGroundY;
    if (!WorldIslandSurfaceSupportAt(
            desired,
            kCaptainCollisionRadius,
            desired.y + kWorldIslandMaxWalkStepUp,
            supportY) ||
        desired.y < supportY - 0.08f ||
        desired.y > supportY + kWorldIslandMaxWalkStepUp)
    {
        return false;
    }

    const bool changedOwner = !IsWorldIslandWalk() ||
        g_game.activeWorldIslandIndex != islandIndex;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::IslandWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = islandIndex;
    g_game.activeWorldIslandIndex = islandIndex;
    g_game.autoLoadedWorldIslandIndex = islandIndex;
    g_game.captainPosition = desired;
    g_game.captainPosition.y = std::max(desired.y, supportY);
    g_game.captainY = g_game.captainPosition.y;
    g_game.playerClimbingShipLadder = false;
    g_game.playerBoardShipTimer = 0.0f;
    PrepareWorldIslandInteractions(islandIndex);
    RebuildWorldIslandInteractionColliders(islandIndex);
    if (changedOwner)
    {
        LogMessage(L"Grappled ashore.");
    }
    return true;
}

XMFLOAT3 ResolveWorldIslandGrappleTerrainMotion(
    const XMFLOAT3& previous,
    const XMFLOAT3& desired,
    XMFLOAT3& velocity)
{
    if (!IsWorldIslandWalk() || !HasLoadedWorldIslandInteractions())
    {
        return desired;
    }

    // Grapple movement can cover several terrain triangles in one frame. A
    // single support query at the destination allowed the captain's feet to
    // cross a rising slope before the normal grounding pass noticed it. Sweep
    // the requested motion in short steps so walkable inclines are followed
    // and steep terrain blocks the movement before penetration occurs.
    const XMFLOAT3 requestedDelta = Sub3D(desired, previous);
    const float requestedDistance = Length3D(requestedDelta);
    constexpr float kTerrainSweepStep = 0.10f;
    const int stepCount = std::clamp(
        static_cast<int>(std::ceil(requestedDistance / kTerrainSweepStep)),
        1,
        96);
    XMFLOAT3 resolved = previous;
    for (int stepIndex = 1; stepIndex <= stepCount; ++stepIndex)
    {
        const float t = static_cast<float>(stepIndex) / static_cast<float>(stepCount);
        XMFLOAT3 candidate = Lerp3D(previous, desired, t);
        const float solidQueryMaxY =
            std::max(resolved.y, candidate.y) + kCaptainCapsuleHeight + 0.05f;
        const IslandSurfaceQueryDiagnostics solidSurface = QueryIslandSurfaceDown(
            candidate,
            0.001f,
            solidQueryMaxY,
            IslandSurfaceQueryMask::Solid);
        if (!solidSurface.hit.hit ||
            candidate.y >= solidSurface.hit.position.y - 0.01f)
        {
            resolved = candidate;
            continue;
        }

        const CharacterSupportState walkSupport = QueryCharacterSupportDiagnostics(
            candidate,
            kCaptainCollisionRadius,
            solidSurface.hit.position.y + 0.02f,
            solidSurface.hit.surfaceId);
        const float stepUp = walkSupport.resolvedGroundY - resolved.y;
        if (walkSupport.supported &&
            walkSupport.primaryHit.walkable &&
            walkSupport.supportCoverage >= 0.60f &&
            stepUp <= kWorldIslandMaxWalkStepUp + 0.01f)
        {
            candidate.y = std::max(candidate.y, walkSupport.resolvedGroundY);
            const float intoSurface = Dot3D(velocity, walkSupport.averagedNormal);
            if (intoSurface < 0.0f)
            {
                velocity = Sub3D(
                    velocity,
                    Scale3D(walkSupport.averagedNormal, intoSurface));
            }
            resolved = candidate;
            continue;
        }

        const XMFLOAT3 surfaceNormal = Normalize3D(
            solidSurface.hit.normal,
            {0.0f, 1.0f, 0.0f});
        const float intoSurface = Dot3D(velocity, surfaceNormal);
        if (intoSurface < 0.0f)
        {
            velocity = Sub3D(velocity, Scale3D(surfaceNormal, intoSurface));
        }
        break;
    }
    return resolved;
}

bool ApplyPlayerGrapplePosition(
    const XMFLOAT3& previous,
    const XMFLOAT3& desired,
    XMFLOAT3& velocity)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    return ApplyPlayerGrapplePositionOriginalCpu(sources, previous, desired, velocity);
}

void UpdatePlayerGrappleMovement(float dt)
{
    PlayerGrappleStateDefaultSourcesCpu sources;
    UpdatePlayerGrappleMovementOriginalCpu(sources, dt);
}

#include "gameplay/creatures/leviathan/pirate_leviathan_rider.h"
#include "gameplay/combat/pirate_player_grapple_state_original_cpu.h"

bool HasAliveAllyDeckFighter()
{
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive && unit.team == UnitTeam::Ally)
        {
            return true;
        }
    }
    return false;
}

#include "gameplay/creatures/pirate_player_colossus_cannon.h"

void EnemyShipAiFire(int enemyIndex)
{
    ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(enemyIndex);
    if (enemy && enemy->cannons <= 0) return;
    if (!enemy || IsShipBattleEnemySinking(*enemy) || enemy->surrendered)
    {
        return;
    }

    const int baseDamage = 8 + enemy->tier * 5 + enemy->cannons * 2;
    const float enemyHullRatio = static_cast<float>(std::max(enemy->hull, 0)) / static_cast<float>(std::max(enemy->maxHull, 1));
    const float playerHullRatio = static_cast<float>(std::max(g_game.ship.hull, 0)) / static_cast<float>(std::max(MaxHull(), 1));
    const float roll = RandomFromPosition(enemy->position, g_game.shipBattleTimer + static_cast<float>(enemy->tier) * 1.7f);

    const int pressureDamage = (playerHullRatio < 0.35f || enemyHullRatio < 0.28f)
        ? baseDamage + 5 + enemy->tier * 2 : baseDamage;
    const XMFLOAT3 targetWorld = ShipVisualLocalToWorld({0,0.45f,0},g_game.shipPosition,g_game.shipYaw);
    const auto ownerWorld = NavalCannonEnemyWorldMatrix(*enemy);
    const auto ownerInverse = XMMatrixInverse(nullptr, ownerWorld);
    const XMFLOAT3 targetLocal = NavalTransformPoint(targetWorld, ownerInverse);
    float side=targetLocal.x < 0 ? -1.0f : 1.0f;
    float bodySide=side;
    const bool bodyAvailable=PiratePlayerColossusCannon::VolleySide(*enemy,bodySide);
    const bool targetBody=bodyAvailable && PiratePlayerColossusCannon::PreferBody(enemyIndex,enemy->approach>.18f);
    if(targetBody)side=bodySide;
    const bool fixedShipTarget = enemy->hullKind == ShipHullKind::Warship && !targetBody;
    if (fixedShipTarget && (NavalConnectionSuppressesFire(enemyIndex) || std::abs(enemy->angularVelocity) > 0.12f ||
        PendingNavalShipBroadside(enemyIndex))) return;
    const int guns=std::clamp(enemy->cannons,1,NavalEnemyCannonLimit(*enemy));
    int queued = 0;
    for (int gun=0;gun<guns;++gun)
    {
        if (fixedShipTarget && !NavalWarshipCannonCanTrain(gun, side, ownerWorld, ownerInverse,
            targetWorld, g_game.shipVelocity, kNavalEnemyCannonSpeed)) continue;
        Projectile shot;
        shot.cannonBase=NavalEnemyCannonBase(*enemy,gun,side);
        shot.cannonYaw=side*XM_PIDIV2;
        shot.cannonSide=side;
        shot.cannonGun=gun;
        shot.position=NavalTransformPoint(NavalCannonMuzzleLocal(enemy->hullKind,gun,side,
            shot.cannonBase,shot.cannonYaw,0),ownerWorld);
        shot.previousPosition=shot.position;
        // Split the existing volley budget, rather than multiplying enemy damage.
        shot.damage=pressureDamage/guns + (gun < pressureDamage%guns ? 1 : 0);
        shot.fromPlayer=false;
        shot.shipBattleShot=true;
        shot.sourceEnemyIndex=enemyIndex;
        shot.cannonTargetsColossus=targetBody;
        shot.age=-static_cast<float>(queued++)*0.095f;
        shot.cannonAmmo=roll<0.20f ? CannonAmmoKind::Grape :
            (enemy->tactic==EnemyShipTactic::Raider && g_game.playerRigging>25.0f ? CannonAmmoKind::Chain : CannonAmmoKind::Round);
        g_game.projectiles.push_back(shot);
    }

    if (!queued) return; // Keep the battery ready while the helm brings the target into arc.
    const float reloadBase = 4.35f - static_cast<float>(enemy->tier) * 0.30f - static_cast<float>(enemy->cannons) * 0.05f +
        (enemy->role == EnemyShipRole::Support ? 0.35f : 0.0f);
    enemy->reload = std::max(1.20f, reloadBase + RandomFromPosition(enemy->position, enemy->reload + 4.0f) * 0.65f);
    SyncPrimaryEnemyShipFields();
}

float ShipBattleApproachFromDistance(const ShipBattleEnemyShip& enemy)
{
    const float startDistance = enemy.role == EnemyShipRole::Support ? 34.0f : 36.0f;
    const float contactDistance = std::max(4.2f, enemy.targetDistance);
    return Clamp01((startDistance - ShipBattleEnemyDistance(enemy)) / std::max(1.0f, startDistance - contactDistance));
}

struct ShipBattleObb
{
    XMFLOAT3 center{0.0f, 0.0f, 0.0f};
    XMFLOAT3 axisX{1.0f, 0.0f, 0.0f};
    XMFLOAT3 axisZ{0.0f, 0.0f, 1.0f};
    XMFLOAT2 half{1.0f, 1.0f};
};

struct ShipBattleContact
{
    bool hit = false;
    XMFLOAT3 normal{1.0f, 0.0f, 0.0f};
    float penetration = 0.0f;
    XMFLOAT3 point{0.0f, 0.0f, 0.0f};
};

float ShipBattleEnemyYaw(const ShipBattleEnemyShip& enemy)
{
    return WrapAngle(enemy.yaw - g_game.shipYaw);
}

XMFLOAT3 ShipBattlePlayerLocalVelocityAt(const XMFLOAT3& localPoint)
{
    const XMFLOAT3 worldVelocity{
        g_game.shipVelocity.x,
        0.0f,
        g_game.shipVelocity.y};
    const XMFLOAT3 localVelocity = WorldDirectionToShipLocal(worldVelocity, g_game.shipYaw);
    return {
        localVelocity.x + g_game.shipAngularVelocity * localPoint.z,
        0.0f,
        localVelocity.z - g_game.shipAngularVelocity * localPoint.x};
}

XMFLOAT3 ShipBattleEnemyVelocityAt(const ShipBattleEnemyShip& enemy, const XMFLOAT3& localPoint)
{
    (void)localPoint;
    return enemy.velocity;
}

ShipBattleObb ShipBattlePlayerObb()
{
    if(OwnShipIsWarship()) return {{0,0,(ShipHullStern(g_ownShipHullKind)+ShipHullBow(g_ownShipHullKind))*.5f},
        {1,0,0},{0,0,1},{ShipHullWaterlineHalfWidth(g_ownShipHullKind),
        (ShipHullBow(g_ownShipHullKind)-ShipHullStern(g_ownShipHullKind))*.5f}};
    const ShipLayout layout = ShipLayoutForHull(g_game.ship.hullClass);
    const float halfWidth = std::clamp((layout.deck.maxX - layout.deck.minX) * 0.5f + 0.58f, 3.2f, 5.2f);
    const float halfLength = std::clamp((layout.deck.maxZ - layout.deck.minZ) * 0.5f + 0.78f, 4.0f, 6.8f);
    return {{0.0f, 0.0f, (layout.deck.minZ + layout.deck.maxZ) * 0.5f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {halfWidth, halfLength}};
}

ShipBattleObb ShipBattleEnemyObb(const ShipBattleEnemyShip& enemy)
{
    const float yaw = ShipBattleEnemyYaw(enemy);
    if(enemy.hullKind==ShipHullKind::Warship) {
        const float centerZ=(ShipHullBow(enemy.hullKind)+ShipHullStern(enemy.hullKind))*.5f;
        return {{enemy.position.x+std::sin(yaw)*centerZ,0,enemy.position.z+std::cos(yaw)*centerZ},
            {std::cos(yaw),0,-std::sin(yaw)},{std::sin(yaw),0,std::cos(yaw)},
            {ShipHullWaterlineHalfWidth(enemy.hullKind),(ShipHullBow(enemy.hullKind)-ShipHullStern(enemy.hullKind))*.5f}};
    }
    return {
        {enemy.position.x, 0.0f, enemy.position.z},
        {std::cos(yaw), 0.0f, -std::sin(yaw)},
        {std::sin(yaw), 0.0f, std::cos(yaw)},
        {enemy.role == EnemyShipRole::Support ? 2.35f : 2.65f, enemy.role == EnemyShipRole::Support ? 3.75f : 4.25f}};
}

void ShipBattleProjectObb(const ShipBattleObb& obb, const XMFLOAT3& axis, float& outMin, float& outMax)
{
    const float centerProjection = Dot2D(obb.center, axis);
    const float radius =
        std::abs(Dot2D(obb.axisX, axis)) * obb.half.x +
        std::abs(Dot2D(obb.axisZ, axis)) * obb.half.y;
    outMin = centerProjection - radius;
    outMax = centerProjection + radius;
}

ShipBattleContact ShipBattleFindContact(const ShipBattleObb& player, const ShipBattleObb& enemy)
{
    ShipBattleContact contact{};
    contact.hit = true;
    contact.penetration = 9999.0f;
    const std::array<XMFLOAT3, 4> axes{player.axisX, player.axisZ, enemy.axisX, enemy.axisZ};
    const XMFLOAT3 toEnemy{enemy.center.x - player.center.x, 0.0f, enemy.center.z - player.center.z};
    for (const XMFLOAT3& rawAxis : axes)
    {
        const float length = std::sqrt(rawAxis.x * rawAxis.x + rawAxis.z * rawAxis.z);
        if (length < 0.001f)
        {
            continue;
        }
        XMFLOAT3 axis{rawAxis.x / length, 0.0f, rawAxis.z / length};
        float playerMin = 0.0f;
        float playerMax = 0.0f;
        float enemyMin = 0.0f;
        float enemyMax = 0.0f;
        ShipBattleProjectObb(player, axis, playerMin, playerMax);
        ShipBattleProjectObb(enemy, axis, enemyMin, enemyMax);
        const float overlap = std::min(playerMax, enemyMax) - std::max(playerMin, enemyMin);
        if (overlap <= 0.0f)
        {
            contact.hit = false;
            return contact;
        }
        if (overlap < contact.penetration)
        {
            if (Dot2D(toEnemy, axis) < 0.0f)
            {
                axis = {-axis.x, 0.0f, -axis.z};
            }
            contact.penetration = overlap;
            contact.normal = axis;
        }
    }

    contact.point = {
        (player.center.x + enemy.center.x) * 0.5f - contact.normal.x * contact.penetration * 0.25f,
        DeckGroundY(),
        (player.center.z + enemy.center.z) * 0.5f - contact.normal.z * contact.penetration * 0.25f};
    return contact;
}

void ApplyShipBattlePlayerLocalImpulse(const XMFLOAT3& impulse, const XMFLOAT3& contactPoint)
{
    const XMFLOAT3 worldImpulse = ShipLocalToWorld({impulse.x, 0.0f, impulse.z}, {0.0f, 0.0f, 0.0f}, g_game.shipYaw);
    g_game.shipVelocity.x += worldImpulse.x;
    g_game.shipVelocity.y += worldImpulse.z;
    const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
    g_game.shipSpeed = g_game.shipVelocity.x * forward.x + g_game.shipVelocity.y * forward.z;
    const float torque = Cross2D(contactPoint, impulse);
    g_game.shipAngularVelocity += std::clamp(torque * 0.010f, -0.36f, 0.36f);
}

void MoveShipWithTerrainCollision(const XMFLOAT3& desiredPosition, float desiredYaw);

void ApplyShipBattlePlayerLocalPositionOffset(const XMFLOAT3& offset)
{
    const XMFLOAT3 worldOffset = ShipLocalToWorld({offset.x, 0.0f, offset.z}, {0.0f, 0.0f, 0.0f}, g_game.shipYaw);
    XMFLOAT3 desiredPosition = g_game.shipPosition;
    desiredPosition.x += worldOffset.x;
    desiredPosition.z += worldOffset.z;
    MoveShipWithTerrainCollision(desiredPosition, g_game.shipYaw);
    SyncShipGridFromWorldPosition();

}

void UpdateSinkingShipBattleEnemy(ShipBattleEnemyShip& enemy, float dt)
{
    if (!IsShipBattleEnemySinking(enemy))
    {
        return;
    }

    if (enemy.sinkingTimer <= 0.0f)
        SinkShipBattleEnemy(enemy, enemy.position);
    enemy.hull = 0;
    enemy.reload = 999.0f;
    enemy.grappleTimer = 0.0f;
    enemy.grappleLocked = false;
    enemy.worldVelocity = enemy.velocity = {};
    enemy.angularVelocity = 0.0f;
    const float previous = enemy.sinkingTimer;
    enemy.sinkingTimer = std::min(kNavalSinkingDuration, enemy.sinkingTimer + dt);
    // Preserve this world origin throughout the animation, including victory.
    enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
    enemy.approach = ShipBattleApproachFromDistance(enemy);
    if (previous < kNavalSinkingDuration &&
        static_cast<int>(previous / 0.8f) != static_cast<int>(enemy.sinkingTimer / 0.8f))
    {
        XMFLOAT3 water = enemy.worldPosition;
        water.y = ShipPhysicsWaveHeightAt(water.x, water.z, g_game.timeSeconds);
        AddWaterWake(WaterWakeKind::ImpactSplash, water, enemy.yaw, 1.5f, 0.7f, 2.0f, 3.8f, ShipWake::kIndependentImpactSource);
        AddWaterWake(WaterWakeKind::Ripple, water, enemy.yaw, 2.5f, 0.55f, 4.0f, 6.0f, ShipWake::kIndependentImpactSource);
    }
}

void ApplyShipBattleCollision(ShipBattleEnemyShip& enemy, float dt)
{
    enemy.contactCooldown = std::max(0.0f, enemy.contactCooldown - dt);
    if (IsShipBattleEnemySinking(enemy))
    {
        return;
    }

    const ShipBattleObb playerObb = ShipBattlePlayerObb();
    const ShipBattleObb enemyObb = ShipBattleEnemyObb(enemy);
    const ShipBattleContact contact = ShipBattleFindContact(playerObb, enemyObb);
    if (!contact.hit)
    {
        return;
    }

    const XMFLOAT3 playerVelocity = ShipBattlePlayerLocalVelocityAt(contact.point);
    const XMFLOAT3 enemyVelocity = ShipBattleEnemyVelocityAt(enemy, contact.point);
    const XMFLOAT3 relativeVelocity{
        enemyVelocity.x - playerVelocity.x,
        0.0f,
        enemyVelocity.z - playerVelocity.z};
    const float closingSpeed = std::max(0.0f, -Dot2D(relativeVelocity, contact.normal));
    const float penetrationPower = Clamp01(contact.penetration / 1.4f);
    const float collisionPower = Clamp01((closingSpeed * 0.42f + penetrationPower * 2.2f) / 3.3f);
    g_game.shipBattleFeedback.nearestRelativeSpeed = std::max(g_game.shipBattleFeedback.nearestRelativeSpeed, closingSpeed);
    g_game.shipBattleFeedback.collisionWarning = std::max(g_game.shipBattleFeedback.collisionWarning, Clamp01(collisionPower + contact.penetration * 0.18f));

    const float correction = std::min(contact.penetration, 1.25f);
    enemy.position.x += contact.normal.x * correction * 0.72f;
    enemy.position.z += contact.normal.z * correction * 0.72f;
    const XMFLOAT3 playerCorrection{
        -contact.normal.x * correction * 0.28f,
        0.0f,
        -contact.normal.z * correction * 0.28f};
    ApplyShipBattlePlayerLocalPositionOffset(playerCorrection);

    const float restitution = 0.22f + collisionPower * 0.28f;
    const float impulseMag = std::clamp((closingSpeed * (1.0f + restitution) + contact.penetration * 2.4f) * 0.34f, 0.08f, 4.4f);
    const XMFLOAT3 impulse{
        contact.normal.x * impulseMag,
        0.0f,
        contact.normal.z * impulseMag};
    enemy.velocity.x += impulse.x * 0.82f;
    enemy.velocity.z += impulse.z * 0.82f;
    ApplyShipBattlePlayerLocalImpulse({-impulse.x * 0.52f, 0.0f, -impulse.z * 0.52f}, contact.point);

    if (enemy.contactCooldown <= 0.0f && collisionPower > 0.13f)
    {
        int baseDamage = 3 + static_cast<int>(collisionPower * 32.0f) + enemy.tier * 2;
        if (closingSpeed > 4.8f)
        {
            baseDamage += 5;
        }
        const int playerDamage = std::clamp(baseDamage, 3, 38);
        const int enemyDamage = std::max(2, playerDamage - enemy.tier * 2 + static_cast<int>(ShipArmorProtection01() * 8.0f));
        const XMFLOAT3 impactLocal{
            std::clamp(contact.point.x, -3.25f, 3.25f),
            DeckGroundY(),
            std::clamp(contact.point.z, -4.5f, 3.0f)};
        ApplyPlayerShipHullDamage(playerDamage, impactLocal, 0);
        enemy.hull = std::max(0, enemy.hull - enemyDamage);
        g_game.effects.push_back({{impactLocal.x, DeckGroundY() + 0.75f, impactLocal.z}, Color(0.68f, 0.82f, 0.86f), 0.0f, 0.55f, 2.0f + collisionPower * 1.7f, true});
        g_game.effects.push_back({{enemy.position.x, DeckGroundY() + 0.65f, enemy.position.z}, Color(1.0f, 0.46f, 0.12f), 0.0f, 0.72f, 1.8f + collisionPower, true});
        g_game.shipBuoyancyRollVelocity += -contact.normal.x * (0.10f + collisionPower * 0.28f);
        g_game.shipBuoyancyPitchVelocity += contact.normal.z * (0.045f + collisionPower * 0.16f);
        g_game.shipBuoyancyBobVelocity -= 0.06f + collisionPower * 0.15f;
        g_game.shipBattleFeedback.collisionShake = std::max(g_game.shipBattleFeedback.collisionShake, collisionPower);
        TriggerCameraImpulse(
            CameraImpulseKind::ShipCollision,
            0.07f + Clamp01(collisionPower) * 0.13f,
            44.0f,
            0.30f);
        g_game.playerMorale = std::max(0.0f, g_game.playerMorale - 0.025f - collisionPower * 0.045f);
        enemy.contactCooldown = 1.05f;
        LogMessage(enemy.hull <= 0 ? L"Collision shattered the enemy hull." : L"Ships collide. Hulls grind together.");

        if (g_game.ship.hull <= 0)
        {
            g_game.shipBattleLost = true;
            RecoverFromShipBattleDefeat();
            return;
        }
        if (enemy.hull <= 0)
        {
            SinkShipBattleEnemy(enemy, {enemy.position.x, DeckGroundY() + 0.8f, enemy.position.z});
        }
    }
}

void UpdateShipBattleEnemyApproach(ShipBattleEnemyShip& enemy, float dt)
{
    enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
    if (IsShipBattleEnemySinking(enemy))
    {
        UpdateSinkingShipBattleEnemy(enemy, dt);
        return;
    }
    if (enemy.surrendered) { enemy.worldVelocity = {}; enemy.velocity = {}; return; }
    enemy.reload = std::max(0.0f, enemy.reload - dt);
    // Pirates can commit to boarding once close enough; armed warships first seek a firing position.
    const bool boardingTactic = enemy.faction == ShipEncounterFaction::Pirate;
    enemy.fleeing = boardingTactic ? false : (enemy.fleeing || (!enemy.grappleLocked && enemy.morale < 0.18f));
    const float distance = Length2D(enemy.worldPosition, g_game.shipPosition);
    const float bearing = std::atan2(g_game.shipPosition.x - enemy.worldPosition.x,
        g_game.shipPosition.z - enemy.worldPosition.z);
    const float range = boardingTactic ?
        (g_ownShipHullKind==ShipHullKind::Adventurer && enemy.hullKind==ShipHullKind::Adventurer ? NavalConnectionSeparation() :
            ((OwnShipIsWarship()?3.9f:2.65f)+(enemy.hullKind==ShipHullKind::Warship?3.9f:2.65f)+.10f)*kFixedShipAssetScale+.65f) : 20.0f;
    float desiredYaw = bearing;
    const float approachSpeed = enemy.tactic == EnemyShipTactic::Rusher ? 2.2f :
        (enemy.tactic == EnemyShipTactic::Gunner ? 1.8f : 2.0f);
    float speed = approachSpeed;
    const int enemySlot = static_cast<int>(&enemy - g_game.enemyShips.data());
    const bool connected = NavalConnectionTargetValid() &&
        &enemy == &g_game.enemyShips[static_cast<size_t>(g_navalConnection.enemy)];
    const float minimumGunneryRange = boardingTactic && enemy.tactic == EnemyShipTactic::Rusher ? 22.0f : 16.0f;
    const bool canManeuverForGuns = enemy.hullKind == ShipHullKind::Warship && enemy.cannons > 0 &&
        !enemy.fleeing && !enemy.grappleLocked && !NavalConnectionSuppressesFire(enemySlot) &&
        (g_game.shipBattlePhase == ShipBattlePhase::Combat || g_game.shipBattlePhase == ShipBattlePhase::Boarding) &&
        distance >= minimumGunneryRange && distance <= 72.0f;
    const Projectile* pendingBroadside = canManeuverForGuns ? PendingNavalShipBroadside(enemySlot) : nullptr;
    if (boardingTactic && connected && distance < 24.0f &&
        (g_navalControl.crewControl || g_navalConnection.phase >= NavalConnectionPhase::Lines))
    {
        // Establish a slow, stable berth; the player's helmsman closes the gap.
        // Both pilots chasing each other's changing headings never converge.
        desiredYaw = enemy.yaw;
        speed = distance > 18.0f ? 0.65f : 0.0f;
    }
    else if (canManeuverForGuns)
    {
        const XMFLOAT3 target = ShipVisualLocalToWorld({0, 0.45f, 0}, g_game.shipPosition, g_game.shipYaw);
        const auto headingFor = [&](float side, float muzzleZ) {
            return NavalWarshipBroadsideHeading(enemy.worldPosition, target, g_game.shipVelocity,
                kNavalEnemyCannonSpeed, side, muzzleZ);
        };
        const float gunRange = enemy.tactic == EnemyShipTactic::Gunner ? 37.0f :
            (enemy.tactic == EnemyShipTactic::Rusher ? 27.0f : 32.0f);
        if (pendingBroadside)
        {
            const float side = pendingBroadside->cannonSide;
            desiredYaw = headingFor(side, NavalWarshipCannonMuzzle(pendingBroadside->cannonGun, side).z);
            speed = 0.55f;
        }
        else
        {
            const int guns = std::min(enemy.cannons, NavalEnemyCannonLimit(enemy));
            float muzzleZ = 0.0f;
            for (int gun = 0; gun < guns; ++gun) muzzleZ += NavalWarshipCannonMuzzle(gun, 1.0f).z;
            muzzleZ /= guns;
            const float port = headingFor(-1.0f, muzzleZ), starboard = headingFor(1.0f, muzzleZ);
            const float portTurn = std::abs(WrapAngle(port - enemy.yaw));
            const float starboardTurn = std::abs(WrapAngle(starboard - enemy.yaw));
            // Start settling onto a firing heading before the reload completes.
            const float settleTime = std::min(1.55f, 0.28f + std::min(portTurn, starboardTurn) / 0.32f);
            const bool atFiringRange = distance >= gunRange - 8.0f && distance <= std::min(42.0f, gunRange + 7.0f);
            if (atFiringRange && enemy.reload <= settleTime)
            {
                desiredYaw = portTurn <= starboardTurn ? port : starboard;
                speed = 0.55f;
            }
            else
            {
                desiredYaw = NavalWarshipManeuverHeading(enemy.worldPosition, enemy.yaw, g_game.shipPosition,
                    g_game.shipYaw, g_game.shipVelocity, gunRange, g_game.windDirection);
                speed = std::abs(distance - gunRange) > 10.0f ? approachSpeed : 1.55f;
            }
        }
    }
    else if (boardingTactic)
    {
        const XMFLOAT3 right = ShipRight(g_game.shipYaw), forward = ShipForward(g_game.shipYaw);
        const float side = ShipBattleSideSign(enemy.side);
        const bool waiting = NavalConnectionTargetValid() && !connected;
        const float berthDistance = waiting ? 18.0f + enemySlot * 5.0f : range;
        const float longitudinal=(ShipHullBoardingDeck(g_ownShipHullKind,1).z-
            ShipHullBoardingDeck(enemy.hullKind,1).z)*kFixedShipAssetScale;
        const XMFLOAT3 berth{g_game.shipPosition.x + right.x * side * berthDistance+forward.x*longitudinal, 0.0f,
            g_game.shipPosition.z + right.z * side * berthDistance+forward.z*longitudinal};
        const float dx = berth.x - enemy.worldPosition.x, dz = berth.z - enemy.worldPosition.z;
        const float gap = std::hypot(dx, dz);
        desiredYaw = gap > 6.0f ? std::atan2(dx + forward.x * 2.0f, dz + forward.z * 2.0f) :
            g_game.shipYaw + std::clamp(std::atan2(dx * right.x + dz * right.z, 3.0f), -0.65f, 0.65f);
        const float ownSpeed = g_game.shipVelocity.x * forward.x + g_game.shipVelocity.y * forward.z;
        speed = gap > 6.0f ? approachSpeed : std::clamp(ownSpeed + (dx * forward.x + dz * forward.z) * 0.5f, -0.65f, 1.8f);
        if (waiting && gap < 2.0f) speed = 0.0f;
    }
    else if (enemy.fleeing || distance < range - 5.0f) { desiredYaw = bearing + XM_PI; speed = 2.4f; }
    else if (distance < range + 5.0f) { desiredYaw = bearing + XM_PIDIV2; speed = 0.5f; }
    speed *= std::clamp(1.0f - std::abs(WrapAngle(desiredYaw - enemy.yaw)) / XM_PI, 0.25f, 1.0f);
    if(enemy.hullKind==ShipHullKind::Warship)
    {
        speed*=.88f;
        const float desiredRate=std::clamp(WrapAngle(desiredYaw-enemy.yaw)*1.8f,-.32f,.32f);
        enemy.angularVelocity+=(desiredRate-enemy.angularVelocity)*(1.0f-std::exp(-dt*1.8f));
        enemy.angularVelocity=std::clamp(enemy.angularVelocity,-.32f,.32f);
        enemy.yaw=WrapAngle(enemy.yaw+enemy.angularVelocity*dt);
    }
    else
    {
        const float yawStep = std::clamp(WrapAngle(desiredYaw - enemy.yaw), -dt * 0.5f, dt * 0.5f);
        enemy.yaw = WrapAngle(enemy.yaw + yawStep);
        enemy.angularVelocity = dt > 0.0001f ? yawStep / dt : 0.0f;
    }
    speed *= std::clamp(enemy.rigging / std::max(1.0f, enemy.maxRigging), 0.18f, 1.0f);
    const XMFLOAT3 forward = ShipForward(enemy.yaw);
    const float blend = 1.0f - std::exp(-dt * (enemy.hullKind==ShipHullKind::Warship?.8f:1.5f));
    enemy.worldVelocity.x += (forward.x * speed - enemy.worldVelocity.x) * blend;
    enemy.worldVelocity.z += (forward.z * speed - enemy.worldVelocity.z) * blend;
    enemy.worldPosition.x += enemy.worldVelocity.x * dt;
    enemy.worldPosition.z += enemy.worldVelocity.z * dt;
    // No distance-to-player clamping. Steering the player ship cannot drag a
    // contact along, even during sighting/preparation or after it starts sinking.
    enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
    enemy.velocity = WorldDirectionToShipLocal(enemy.worldVelocity, g_game.shipYaw);
    enemy.side = enemy.position.x < 0.0f ? BroadsideSide::Port : BroadsideSide::Starboard;
    enemy.targetDistance = range;
    const bool carriesCaptain = NavalRuntimeActive() &&
        (g_navalCaptainLocation.supportedShip == enemySlot + 1 ||
         (g_game.playerGrappleActive && g_navalGrappleShip == enemySlot));
    if (enemy.fleeing && ShipBattleEnemyDistance(enemy) >= 220.0f && !carriesCaptain)
    {
        enemy.active = false;
        return;
    }
    enemy.approach = NavalRuntimeActive() ? Clamp01(1.0f - distance / 90.0f) : ShipBattleApproachFromDistance(enemy);

    if (NavalRuntimeActive() || g_game.shipBattlePhase == ShipBattlePhase::Sighting ||
        g_game.shipBattlePhase == ShipBattlePhase::Preparation)
    {
        enemy.grappleLocked = false;
        enemy.grappleTimer = 0.0f;
        return;
    }

    if (boardingTactic && enemy.hull > 0 && IsShipBattleEnemyInGrappleRange(enemy))
    {
        const float grappleRate = 0.55f + static_cast<float>(enemy.tier) * 0.09f + (distance < enemy.targetDistance + 0.65f ? 0.24f : 0.0f);
        enemy.grappleTimer += dt * grappleRate;
        if (enemy.grappleTimer >= 2.6f && !enemy.grappleLocked)
        {
            enemy.grappleLocked = true;
        }
    }
    else
    {
        enemy.grappleTimer = std::max(0.0f, enemy.grappleTimer - dt * 0.55f);
    }

    const XMFLOAT3 beforeContact = enemy.position;
    ApplyShipBattleCollision(enemy, dt);
    if (!IsShipBattleActive()) return;
    // Commit only the contact correction; converting the whole local pose back
    // after player recoil would also move the enemy with the player's hull.
    const XMFLOAT3 correction = ShipLocalToWorld(
        {enemy.position.x - beforeContact.x, 0.0f, enemy.position.z - beforeContact.z}, {}, g_game.shipYaw);
    enemy.worldPosition.x += correction.x;
    enemy.worldPosition.z += correction.z;
    enemy.worldVelocity = ShipLocalToWorld(enemy.velocity, {}, g_game.shipYaw);
    enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
}

bool ShipBattleAllEnemyShipsSunk()
{
    bool hadEnemy = false;
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (!enemy.active)
        {
            continue;
        }
        hadEnemy = true;
        if (!IsShipBattleEnemySinking(enemy))
        {
            return false;
        }
    }
    return hadEnemy;
}

bool ShipBattleCannonAmmoAvailable(CannonAmmoKind ammo, int required)
{
    return required > 0 && CannonAmmoStock(ammo) >= required;
}

CannonAmmoKind ChooseShipBattleAutoCannonAmmo(const ShipBattleEnemyShip& enemy, int sideCannons)
{
    if (g_game.fireDoctrine == FireDoctrine::AntiHull)
    {
        return ShipBattleCannonAmmoAvailable(CannonAmmoKind::Round, sideCannons) ? CannonAmmoKind::Round : CannonAmmoKind::Chain;
    }
    if (g_game.fireDoctrine == FireDoctrine::DisableRigging)
    {
        return ShipBattleCannonAmmoAvailable(CannonAmmoKind::Chain, sideCannons) ? CannonAmmoKind::Chain : CannonAmmoKind::Round;
    }
    if (g_game.fireDoctrine == FireDoctrine::ClearDeck)
    {
        return ShipBattleCannonAmmoAvailable(CannonAmmoKind::Grape, sideCannons) ? CannonAmmoKind::Grape : CannonAmmoKind::Round;
    }
    const float distance = ShipBattleEnemyDistance(enemy);
    const bool boardersOnDeck = AliveShipBattleBoarderCount() > 0;
    const bool closeThreat = distance <= enemy.targetDistance + 2.8f;
    if ((boardersOnDeck || closeThreat) &&
        ShipBattleCannonAmmoAvailable(CannonAmmoKind::Grape, sideCannons))
    {
        return CannonAmmoKind::Grape;
}

    const bool assaultClosing =
        enemy.role == EnemyShipRole::Assault &&
        (enemy.grappleTimer > 0.45f || enemy.approach > 0.54f || distance <= enemy.targetDistance + 6.0f);
    if (assaultClosing &&
        ShipBattleCannonAmmoAvailable(CannonAmmoKind::Chain, sideCannons))
    {
        return CannonAmmoKind::Chain;
}

    if (ShipBattleCannonAmmoAvailable(CannonAmmoKind::Round, sideCannons))
    {
        return CannonAmmoKind::Round;
    }
    if (ShipBattleCannonAmmoAvailable(CannonAmmoKind::Chain, sideCannons))
    {
        return CannonAmmoKind::Chain;
    }
    return CannonAmmoKind::Grape;
}

int SelectShipBattleAutoCannonTarget()
{
    int bestIndex = -1;
    float bestScore = 99999.0f;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
        if (!enemy || IsShipBattleEnemySinking(*enemy) || enemy->surrendered || NavalFriendlyAboardEnemy(i))
        {
            continue;
        }

        const int sideCannons = MountedCannonCountForSide(enemy->side);
        if (sideCannons <= 0)
        {
            continue;
        }

        const float distance = ShipBattleEnemyDistance(*enemy);
        const float broadsideAlignment = std::abs(enemy->position.x) / std::max(0.001f, distance);
        if (broadsideAlignment < 0.55f || distance > 72.0f)
        {
            continue;
        }
        if (enemy->approach < 0.18f && distance > 31.0f)
        {
            continue;
        }
        if (NavalRuntimeActive() && OwnShipIsWarship() && !FindTrainableWarshipGuns(*enemy, enemy->side)) continue;

        float score = distance;
        if (NavalRuntimeActive() && g_navalCommand.focusTarget == i) score -= 1000.0f;
        if (enemy->role == EnemyShipRole::Assault)
        {
            score -= 4.2f;
        }
        if (enemy->grappleTimer > 0.2f)
        {
            score -= enemy->grappleTimer * 3.0f;
        }
        if (enemy->contactCooldown > 0.05f)
        {
            score -= 2.0f;
        }
        if (AliveShipBattleBoarderCount() > 0 && enemy->role == EnemyShipRole::Support)
        {
            score += 2.5f;
        }

        if (score < bestScore)
        {
            bestScore = score;
            bestIndex = i;
        }
    }
    return bestIndex;
}

void UpdateShipBattleAutoCannons()
{
    if(PiratePrologue::ShipDisabled())return;
    if (!IsShipBattleActive() ||
        g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice ||
        g_game.fireDoctrine == FireDoctrine::HoldFire ||
        g_game.ship.cannons <= 0)
    {
        return;
    }
    if (NavalRuntimeActive() && OwnShipIsWarship() && PendingNavalShipBroadside(-1)) return;

    const int targetIndex = SelectShipBattleAutoCannonTarget();
    ShipBattleEnemyShip* target = ActiveShipBattleEnemy(targetIndex);
    if (!target || IsShipBattleEnemySinking(*target))
    {
        return;
    }

    const int sideCannons = NavalRuntimeActive() ? NavalReadyCannonCount(target->side) : MountedCannonCountForSide(target->side);
    if (sideCannons <= 0)
    {
        return;
    }

    g_game.selectedBroadsideSide = target->side;
    BroadsideRuntime& broadside = target->side == BroadsideSide::Port ? g_game.portBroadside : g_game.starboardBroadside;
    if (!NavalRuntimeActive() && broadside.reload > 0.05f)
    {
        return;
    }
    const int requiredAmmo=NavalRuntimeActive() && OwnShipIsWarship() ? 1 : sideCannons;
    g_game.selectedCannonAmmo = ChooseShipBattleAutoCannonAmmo(*target, requiredAmmo);
    if (!ShipBattleCannonAmmoAvailable(g_game.selectedCannonAmmo, requiredAmmo))
    {
        return;
    }

    g_game.cannonCooldown = 0.0f;
    FireShipBattleCannon(targetIndex);
    broadside.reload = g_game.cannonCooldown;
    broadside.loadedAmmo = g_game.selectedCannonAmmo;
    broadside.targetEnemyIndex = targetIndex;
}

void UpdateShipBattleAtmosphere(float dt)
{
    if (!IsShipBattleActive() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        return;
    }

    g_game.shipBattleArrowWarning = std::max(0.0f, g_game.shipBattleArrowWarning - dt);
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
        if (!enemy || IsShipBattleEnemySinking(*enemy) || enemy->surrendered || enemy->approach < 0.12f)
        {
            continue;
        }

        const float pulse = std::fmod(g_game.shipBattleTimer * (1.25f + enemy->approach * 1.2f) + enemy->bobSeed, 1.0f);
        if (pulse < dt * (0.9f + enemy->approach))
        {
            const float sideSign = ShipBattleSideSign(enemy->side);
            const float x = sideSign * (4.3f + RandomFromPosition(enemy->position, g_game.shipBattleTimer + 3.0f) * 3.0f);
            const float z = -4.8f + RandomFromPosition(enemy->position, g_game.shipBattleTimer + 7.0f) * 8.6f;
            const XMFLOAT3 color = enemy->role == EnemyShipRole::Support
                ? Color(0.90f, 0.42f, 0.12f)
                : Color(0.72f, 0.82f, 0.92f);
            g_game.effects.push_back({{x, DeckGroundY() + 0.34f, z}, color, 0.0f, 0.48f, 1.2f + enemy->approach * 1.4f, true});
            if (enemy->role == EnemyShipRole::Support || enemy->approach > 0.48f)
            {
                g_game.shipBattleArrowWarning = std::max(g_game.shipBattleArrowWarning, 1.15f);
                g_game.shipBattleArrowWarningPosition = {
                    std::clamp(x * 0.72f, -3.2f, 3.2f),
                    DeckGroundY(),
                    std::clamp(z, -5.0f, 3.0f)};
            }
        }
    }
}

void UpdateShipBattle(float dt)
{
    if (g_navalTestActive && (g_navalTestFinished || g_navalTestRunConfig.enemyCount == 0)) return;
    if (!IsShipBattleActive()) return;
    if (g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice)
    {
        bool submerged = true;
        for (ShipBattleEnemyShip& enemy : g_game.enemyShips)
        {
            if (!enemy.active) continue;
            if (IsShipBattleEnemySinking(enemy)) UpdateSinkingShipBattleEnemy(enemy, dt);
            else
            {
                enemy.worldPosition.x += enemy.worldVelocity.x * dt;
                enemy.worldPosition.z += enemy.worldVelocity.z * dt;
                const float damping = std::exp(-dt * 1.5f);
                enemy.worldVelocity.x *= damping;
                enemy.worldVelocity.z *= damping;
                enemy.angularVelocity *= damping;
            }
            if (IsShipBattleEnemySinking(enemy) && !NavalEnemyFullySubmerged(enemy)) submerged = false;
        }
        if (!g_navalTestActive && g_game.shipBattleScuttling && submerged)
            EndShipBattleToMap(g_game.shipBattleScuttleMessage.c_str());
        return;
    }
    if (g_game.shipBattlePhase == ShipBattlePhase::Sighting ||
        g_game.shipBattlePhase == ShipBattlePhase::Preparation)
    {
        for (ShipBattleEnemyShip& enemy : g_game.enemyShips)
            if (enemy.active) UpdateShipBattleEnemyApproach(enemy, dt);
        SyncPrimaryEnemyShipFields();
        return;
    }

    g_game.shipBattleTimer += dt;
    if (g_game.shipBattlePhase == ShipBattlePhase::Boarding && g_game.playerHealth <= 0 && !HasAliveAllyDeckFighter())
    {
        g_game.shipBattleLost = true;
        RecoverFromShipBattleDefeat();
        return;
    }
    g_game.portBroadside.reload = std::max(0.0f, g_game.portBroadside.reload - dt);
    g_game.starboardBroadside.reload = std::max(0.0f, g_game.starboardBroadside.reload - dt);
    if (g_game.playerFlooding > 0.02f &&
        std::fmod(g_game.shipBattleTimer, std::max(0.35f, 2.2f - g_game.playerFlooding * 1.5f)) < dt)
    {
        g_game.ship.hull=std::max(0,g_game.ship.hull-1); // Flooding is not a new impact.
        if (g_game.ship.hull <= 0)
        {
            g_game.shipBattleLost = true;
            RecoverFromShipBattleDefeat();
            return;
        }
    }
    g_game.cannonCommandCooldown = std::max(0.0f, g_game.cannonCommandCooldown - dt);
    g_game.shipBattleFeedback.nearestDistance = 9999.0f;
    g_game.shipBattleFeedback.nearestRelativeSpeed = 0.0f;
    g_game.shipBattleFeedback.collisionWarning = std::max(0.0f, g_game.shipBattleFeedback.collisionWarning - dt * 1.35f);
    g_game.shipBattleFeedback.collisionShake = std::max(0.0f, g_game.shipBattleFeedback.collisionShake - dt * 0.9f);
    g_game.shipBattleFeedback.playerGrappleProgress = g_game.playerGrappleFiring
        ? Clamp01(g_game.playerGrappleFireTimer / std::max(g_game.playerGrappleFireDuration, 0.001f))
        : (g_game.playerGrappleActive ? 1.0f : 0.0f);
    g_game.shipBattleFeedback.enemyGrappleProgress = 0.0f;
    g_game.shipBattleFeedback.boarderCount = AliveShipBattleBoarderCount();
    UpdateShipBattleAtmosphere(dt);
    bool assaultReadyToBoard = false;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i);
        if (!enemy)
        {
            continue;
        }

        enemy->position = ShipVisualWorldToLocal(enemy->worldPosition, g_game.shipPosition, g_game.shipYaw);
        if (enemy->fire > 0.0f || enemy->flooding > 0.0f)
        {
            const float pressure = enemy->fire * 0.55f + enemy->flooding * 0.75f;
            enemy->hull = std::max(0, enemy->hull - static_cast<int>(pressure * dt * 3.0f));
            enemy->morale = std::max(0.0f, enemy->morale - pressure * dt * 0.025f);
        }
        if (enemy->faction != ShipEncounterFaction::Pirate && enemy->morale <= 0.02f && enemy->hull > 0)
        {
            enemy->surrendered = true;
            enemy->worldVelocity = {};
            enemy->velocity = {};
            enemy->angularVelocity = 0.0f;
            enemy->reload = 999.0f;
            enemy->grappleTimer = 0.0f;
            enemy->grappleLocked = false;
            continue;
        }

        UpdateShipBattleEnemyApproach(*enemy, dt);
        if (!IsShipBattleEnemySinking(*enemy))
        {
            g_game.shipBattleFeedback.nearestDistance = std::min(g_game.shipBattleFeedback.nearestDistance, ShipBattleEnemyDistance(*enemy));
        }
        if (!IsShipBattleActive())
        {
            return;
        }
        if (enemy->role == EnemyShipRole::Assault && !IsShipBattleEnemySinking(*enemy))
        {
            g_game.shipBattleFeedback.enemyGrappleProgress = std::max(
                g_game.shipBattleFeedback.enemyGrappleProgress,
                Clamp01(enemy->grappleTimer / 2.6f));
            if (enemy->grappleLocked)
            {
                assaultReadyToBoard = true;
            }
        }
    }

    SyncPrimaryEnemyShipFields();

    if (g_game.shipBattlePhase == ShipBattlePhase::Pursuit)
    {
        return;
    }

    bool grappled = false;
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        grappled = grappled || (enemy.active && enemy.grappleLocked);
    }
    const bool canCompleteEscape = !NavalRuntimeActive() || (g_navalTestActive
        ? !HasShipBattleEnemiesAlive()
        : (AliveShipBattleBoarderCount() == 0 && g_navalConnection.phase == NavalConnectionPhase::None &&
            NavalConnectionCanCastOff()));
    if (!grappled && g_game.shipBattleFeedback.nearestDistance >= 180.0f && canCompleteEscape)
    {
        g_game.shipBattleEscapeTimer += dt;
        if (g_game.shipBattleEscapeTimer >= 8.0f)
        {
            EndShipBattleToMap(L"The enemy can no longer keep pace. Battle escaped.");
            return;
        }
    }
    else
    {
        g_game.shipBattleEscapeTimer = 0.0f;
    }

    if (ShipBattleAllEnemyShipsSunk() && (!NavalRuntimeActive() || !HasShipBattleEnemiesAlive()))
    {
        BeginShipBattleVictory();
        return;
    }

    if (assaultReadyToBoard)
    {
        SpawnShipBattleBoarders();
        g_game.shipBattleFeedback.boarderCount = AliveShipBattleBoarderCount();
        ShipBattleEnemyShip* assault = ActiveShipBattleEnemy(AssaultShipBattleEnemyIndex());
        if (assault && assault->boardersSpawned && !HasShipBattleEnemiesAlive())
        {
            if (g_game.enemyHelmSecured)
            {
                BeginShipBattleVictory();
                return;
            }
        }
    }
    else if (!HasShipBattleEnemyShipThreats() && !HasShipBattleEnemiesAlive())
    {
        bool defeatedEnemy = false;
        bool retreatedEnemy = false;
        for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
        {
            defeatedEnemy = defeatedEnemy || (enemy.hull <= 0 || enemy.surrendered);
            retreatedEnemy = retreatedEnemy || enemy.fleeing;
        }
        if (!defeatedEnemy && retreatedEnemy)
        {
            EndShipBattleToMap(L"The enemy breaks off and escapes beyond pursuit.");
            return;
        }
        BeginShipBattleVictory();
        return;
    }

    UpdateShipBattleAutoCannons();
    if (!IsShipBattleActive())
    {
        return;
    }

    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
        const bool enemyCanFire = enemy && !enemy->surrendered && !enemy->fleeing &&
            enemy->reload <= 0.0f && !IsShipBattleEnemySinking(*enemy) &&
            (enemy->approach > 0.18f || PiratePlayerColossusCannon::CanTarget(*enemy));
        if (enemyCanFire)
        {
            EnemyShipAiFire(i);
        }
    }
}

void UpdatePlayerSurvival(float dt)
{
    if (g_game.pauseMenuOpen || g_game.saveMenuOpen || g_game.narrative.open)
    {
        return;
    }
    if (g_game.actionTestArena || g_townGameplayTestActive)
    {
        g_game.playerHunger = 1.0f;
        g_game.playerHydration = 1.0f;
        g_game.playerStarvationDamageTimer = 0.0f;
        g_game.playerDehydrationDamageTimer = 0.0f;
        return;
    }

    // A full stomach lasts a little over eight minutes of active play. Hunger
    // is deliberately continuous across sailing, deck work and island travel.
    g_game.playerHunger = std::max(0.0f, g_game.playerHunger - dt * 0.0020f);
    // Hydration falls faster than hunger so fruit and waterskins remain useful
    // during ordinary exploration instead of becoming emergency-only loot.
    g_game.playerHydration = std::max(0.0f, g_game.playerHydration - dt * 0.0027f);
    if (PlayerIsStarving() && g_game.playerHealth > 0 && !g_game.debugCaptainInvincible)
    {
        g_game.playerStarvationDamageTimer += dt;
        while (g_game.playerStarvationDamageTimer >= 3.0f && g_game.playerHealth > 0)
        {
            g_game.playerStarvationDamageTimer -= 3.0f;
            g_game.playerHealth = std::max(1, g_game.playerHealth - 1);
            g_game.playerRecoveryTimer = 0.0f;
        }
    }
    else
    {
        g_game.playerStarvationDamageTimer = 0.0f;
    }
    if (PlayerIsDehydrated() && g_game.playerHealth > 0 && !g_game.debugCaptainInvincible)
    {
        g_game.playerDehydrationDamageTimer += dt;
        while (g_game.playerDehydrationDamageTimer >= 2.0f && g_game.playerHealth > 0)
        {
            g_game.playerDehydrationDamageTimer -= 2.0f;
            g_game.playerHealth = std::max(1, g_game.playerHealth - 1);
            g_game.playerRecoveryTimer = 0.0f;
        }
    }
    else
    {
        g_game.playerDehydrationDamageTimer = 0.0f;
    }
}

void UpdatePlayerWaterState()
{
    if (!IsWorldSwimming() || g_game.playerClimbingShipLadder) return;
    // Water contact always returns to surface swimming through buoyancy.
    g_game.playerWaterState = PlayerWaterState::SurfaceFloating;
}

void UpdatePlayerWaterExhaustion(float dt)
{
    if (g_game.pauseMenuOpen || g_game.saveMenuOpen || g_game.narrative.open) return;
    if (!IsWorldSwimmingInWater() || g_game.playerHealth <= 0)
    {
        g_game.playerWaterExhaustionTimer = 0.0f;
        return;
    }
    const float staminaBefore = g_game.stamina;
    SpendPlayerStamina(dt * kWaterStaminaCostPerSecond);
    if (g_game.stamina > 0.0f || g_game.debugCaptainInvincible)
    {
        g_game.playerWaterExhaustionTimer = 0.0f;
        return;
    }
    g_game.playerStaminaWarningTimer = std::max(g_game.playerStaminaWarningTimer, 0.25f);
    g_game.playerRecoveryTimer = 0.0f;
    // Only the fraction of this frame after stamina runs out causes damage.
    g_game.playerWaterExhaustionTimer += std::max(0.0f,
        dt - staminaBefore / kWaterStaminaCostPerSecond);
    while (g_game.playerWaterExhaustionTimer >= kWaterExhaustionDamageInterval && g_game.playerHealth > 0)
    {
        g_game.playerWaterExhaustionTimer -= kWaterExhaustionDamageInterval;
        g_game.playerHealth = std::max(0, g_game.playerHealth - kWaterExhaustionDamage);
        g_game.playerDamageFeedbackTimer = std::max(g_game.playerDamageFeedbackTimer, 0.35f);
        g_game.playerDamageFeedbackStrength = std::max(g_game.playerDamageFeedbackStrength, 0.20f);
        if (g_game.playerHealth == 0)
        {
            g_game.playerDeathAnimTimer = 0.0f;
            ReleasePlayerGrapple();
            EndPlayerRangedAim();
            EndPlayerGuard();
            ClearPlayerMeleeAction();
            LogMessage(L"Captain drowned from exhaustion.");
        }
    }
}

void UpdatePlayerStaminaRecovery(float dt)
{
    g_game.playerStaminaRecoveryDelay = std::max(0.0f, g_game.playerStaminaRecoveryDelay - dt);
    if (IsWorldSwimmingInWater() || g_game.playerStaminaRecoveryDelay > 0.0f || g_game.playerHealth <= 0)
    {
        return;
    }
    g_game.stamina = std::min(
        PlayerMaxStamina(),
        g_game.stamina + dt * 0.42f * PlayerStaminaRecoveryMultiplier());
}

void UpdatePassiveRecovery(float dt)
{
    if (HasActiveCombatThreat())
    {
        g_game.playerRecoveryTimer = 0.0f;
        for (CrewMember& member : g_game.crewMembers)
        {
            member.recoveryTimer = 0.0f;
        }
        return;
    }

    const float interval = MedicineRecoveryInterval();
    if (!IsWorldSwimmingInWater() && !PlayerIsStarving() && g_game.playerHealth > 0 && g_game.playerHealth < g_game.playerMaxHealth)
    {
        g_game.playerRecoveryTimer += dt;
        while (g_game.playerRecoveryTimer >= interval && g_game.playerHealth < g_game.playerMaxHealth)
        {
            g_game.playerRecoveryTimer -= interval;
            ++g_game.playerHealth;
        }
    }
    else
    {
        g_game.playerRecoveryTimer = 0.0f;
    }

    const int crewCount = ActiveCrewCount();
    for (int i = 0; i < crewCount; ++i)
    {
        CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.needsTownRecovery || member.health <= 0 || member.health >= member.maxHealth || CrewIsStarving(member))
        {
            member.recoveryTimer = 0.0f;
            continue;
        }

        member.recoveryTimer += dt;
        FootUnit* unit = FindAllyForCrew(i);
        while (member.recoveryTimer >= interval && member.health < member.maxHealth)
        {
            member.recoveryTimer -= interval;
            ++member.health;
            if (unit)
            {
                unit->maxHealth = member.maxHealth;
                unit->health = std::min(unit->maxHealth, unit->health + 1);
            }
        }
    }
}

void UpdateCaptainAI(float dt)
{
    for (size_t i = 0; i < g_game.captains.size(); ++i)
    {
        Captain& captain = g_game.captains[i];
        if (captain.defeated)
        {
            continue;
        }

        captain.reload = std::max(0.0f, captain.reload - dt);
        const float distance = Length2D(captain.position, g_game.shipPosition);
        const bool canFight = g_game.ship.hull > 0 && g_game.ship.infamy >= captain.requiredInfamy;
        if (!canFight || distance > 95.0f)
        {
            continue;
        }

        captain.yaw = std::atan2(g_game.shipPosition.x - captain.position.x, g_game.shipPosition.z - captain.position.z);
        if (distance > 34.0f)
        {
            const XMFLOAT3 forward = ShipForward(captain.yaw);
            const float speed = 2.7f + static_cast<float>(i) * 0.35f;
            captain.position.x += forward.x * speed * dt;
            captain.position.z += forward.z * speed * dt;
            captain.position.x = std::clamp(captain.position.x, -kWorldLimit, kWorldLimit);
            captain.position.z = std::clamp(captain.position.z, -kWorldLimit, kWorldLimit);
        }

        if (distance < 48.0f && captain.reload <= 0.0f)
        {
            const XMFLOAT3 direction = Direction2D(captain.position, g_game.shipPosition);
            Projectile shot;
            shot.position = {captain.position.x, 0.95f, captain.position.z};
            shot.previousPosition = shot.position;
            shot.velocity = {direction.x * 38.0f, 0.0f, direction.z * 38.0f};
            shot.damage = 8 + captain.requiredInfamy / 10;
            shot.fromPlayer = false;
            shot.captainIndex = i;
            g_game.projectiles.push_back(shot);
            captain.reload = std::max(1.45f, 3.8f - static_cast<float>(i) * 0.2f);
        }
    }
}

void EnsurePirateGridWorldPosition(PirateGrid& pirate)
{
    if (pirate.worldPositionInitialized)
    {
        return;
    }

    pirate.worldPosition = PirateGridSeededWorldPosition(pirate);
    pirate.worldPositionInitialized = true;
    pirate.alerted = false;
    pirate.alertTimer = 0.0f;
    pirate.reload = 1.4f + RandomFromPosition(pirate.worldPosition, static_cast<float>(pirate.tier) + 3.0f) * 1.2f;
}

void UpdateSeaEncounterDirector(float dt)
{
    if (g_navalTestActive || PirateControlledCreature::Active()) return;
    SeaEncounterDirectorState& director = g_game.seaEncounter;
    if (g_game.shipBattleActive)
    {
        if (g_game.shipBattlePhase == ShipBattlePhase::Sighting)
        {
            director.sightingTimer += dt;
            if (director.sightingTimer >= director.sightingDuration)
            {
                ResolveSeaEncounterChoice(
                    director.pending.faction == ShipEncounterFaction::Merchant
                        ? SeaEncounterChoice::Evade
                        : SeaEncounterChoice::Engage);
            }
        }
        else if (g_game.shipBattlePhase == ShipBattlePhase::Preparation)
        {
            director.preparationTimer = std::max(0.0f, director.preparationTimer - dt);
            if (director.preparationTimer <= 0.0f)
            {
                AdvanceShipEncounterPhase(ShipBattlePhase::Combat);
            }
        }
        else if (g_game.shipBattlePhase == ShipBattlePhase::Pursuit)
        {
            float nearest = 9999.0f;
            for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
            {
                if (enemy.active && !IsShipBattleEnemySinking(enemy))
                {
                    nearest = std::min(nearest, ShipBattleEnemyDistance(enemy));
                }
            }
            if (nearest >= 220.0f)
            {
                director.escapeHoldTimer += dt;
                if (director.escapeHoldTimer >= 5.0f)
                {
                    director.protectionDistance = 1200.0f;
                    EndShipBattleToMap(L"The sails vanish astern. Encounter evaded.");
                }
            }
            else
            {
                director.escapeHoldTimer = 0.0f;
                if (nearest <= 80.0f)
                {
                    AdvanceShipEncounterPhase(ShipBattlePhase::Combat);
                    LogMessage(L"The pursuers have closed to battle range.");
                }
            }
        }
        return;
    }

    if (g_game.scene != SceneKind::WorldMap || g_game.mode != PlayerMode::ShipSteering)
    {
        return;
    }

    if (PiratePrologue::Active()) return; // Encounters are scheduled by the voyage.
    const float sailed = Length2D(g_game.previousShipPosition, g_game.shipPosition);
    if (sailed <= 0.001f || ShipVelocityMagnitude() < 1.0f)
    {
        return;
    }
    if (director.protectionDistance > 0.0f)
    {
        director.protectionDistance = std::max(0.0f, director.protectionDistance - sailed);
        return;
    }
    if (g_game.firstContract.phase != FirstContractPhase::Completed ||
        g_game.inventoryOpen || g_game.narrative.open)
    {
        return;
    }

    for (const Island& island : g_game.islands)
    {
        const float safeRadius = island.kind == IslandKind::Town ? 280.0f : 160.0f;
        if (Length2D(island.position, g_game.shipPosition) <= safeRadius)
        {
            return;
        }
    }

    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const int tier = TierFromGrid(g_game.mapShipX, g_game.mapShipZ);
    float riskScale = 1.0f + static_cast<float>(tier - 1) * 0.10f +
        weather.storm * 0.25f + weather.night * 0.12f +
        std::min(0.25f, static_cast<float>(g_game.ship.infamy) / 500.0f);
    if (g_game.selectedSeaValue == 2)
    {
        riskScale *= 1.35f;
    }
    director.riskDistance += sailed * riskScale;
    if (director.riskDistance < director.nextEncounterDistance)
    {
        return;
    }

    director.riskDistance = 0.0f;
    director.nextEncounterDistance = 1500.0f + Random01(director.rngState) * 800.0f;
    if (g_game.selectedSeaValue == 2)
    {
        director.nextEncounterDistance *= 0.78f;
    }
    ShipEncounterSpec spec;
    spec.seed = director.rngState ^ ((director.encounterSerial + 1u) * 0x9E3779B9u);
    spec.tier = tier;
    const float pairChance = tier == 2 ? 0.20f : (tier == 3 ? 0.50f : (tier >= 4 ? 0.80f : 0.0f));
    spec.enemyCount = Random01(director.rngState) < pairChance ? 2 : 1;
    for (int i = 3; i >= 0; --i)
    {
        NamedCaptainProgress& captain = g_game.namedCaptains[static_cast<size_t>(i)];
        captain.unlocked = !captain.defeated &&
            g_game.ordinaryShipVictories > 0 &&
            g_game.ship.infamy >= captain.requiredInfamy;
        if (captain.unlocked && Random01(director.rngState) < 0.15f)
        {
            spec.namedCaptainIndex = i;
            spec.tier = captain.tier;
            spec.enemyCount = spec.tier >= 3 ? 2 : 1;
            ++captain.encounterCount;
            break;
        }
    }
    if (spec.namedCaptainIndex < 0 && Random01(director.rngState) < 0.24f)
    {
        spec.faction = ShipEncounterFaction::Merchant;
        spec.enemyCount = 1;
    }
    BeginShipEncounter(spec);
}

bool NavalCannonInsideHull(const XMFLOAT3& local)
{
    constexpr float radius = 0.07f;
    if (local.z < ShipHullWaterlineSternZ() - radius || local.z > ShipHullWaterlineBowZ() + radius) return false;
    const auto section = FixedShipSectionAtZ(local.z);
    if (local.y < section.bottom - radius || local.y > section.top + radius) return false;
    return std::abs(local.x) <= FixedShipHullHalfWidthAtHeight(local.z, local.y) + radius;
}

bool NavalCannonInsideEnemyHull(const XMFLOAT3& local, const ShipBattleEnemyShip& enemy)
{
    if (enemy.faction == ShipEncounterFaction::Pirate || enemy.hullKind==ShipHullKind::Warship) {
        constexpr float radius=.07f;
        if(local.z<ShipHullStern(enemy.hullKind)-radius||local.z>ShipHullBow(enemy.hullKind)+radius)return false;
        const auto section=ShipHullSectionAtZ(enemy.hullKind,local.z);
        if(local.y<section.bottom-radius||local.y>section.top+radius)return false;
        return std::abs(local.x)<=ShipHullHalfWidthAtHeight(enemy.hullKind,local.z,local.y)+radius;
    }
    // Main hull, bow, stern and deck from MakeShipMesh(false), in model units.
    const auto insideBox = [&](XMFLOAT3 center, XMFLOAT3 half)
    {
        return std::abs(local.x - center.x) <= half.x + 0.05f &&
            std::abs(local.y - center.y) <= half.y + 0.05f &&
            std::abs(local.z - center.z) <= half.z + 0.05f;
    };
    return insideBox({0.0f, 0.50f, -0.3f}, {2.25f, 0.42f, 4.6f}) ||
        insideBox({0.0f, 0.75f, 4.55f}, {1.15f, 0.36f, 0.8f}) ||
        insideBox({0.0f, 0.70f, -5.0f}, {1.55f, 0.34f, 0.65f}) ||
        insideBox({0.0f, 1.06f, -0.45f}, {1.85f, 0.18f, 3.75f});
}

// Walk the swept segment in flight order. Height matters, and an earlier sea
// contact consumes the ball before it can reach a ship behind that contact.
// hitShip: -1 = water, 0 = player, 1..N = enemy index + 1.
#include "gameplay/environment/pirate_cannon_water_sources.h"
bool FindNavalCannonContact(const Projectile& shot, int& hitShip, XMFLOAT3& point,
    float* hitFraction = nullptr)
{
    NavalSalvoProbe::Scope observe(NavalSalvoProbe::Stage::Sweep);
    CreaturePerformanceTimer sweepObserver(CreatureCpuStage::NavalCannonSweep);
    PirateCannonWater::Scope water(shot.shipBattleShot);
    // Preserve the original swept-segment parameter before a water impact is
    // snapped vertically to the surface. Other exact geometry can compare TOI.
    if (hitFraction) *hitFraction = 1.0f;
    const bool battleActive = IsShipBattleActive();
    const XMMATRIX playerInverse = battleActive && !shot.fromPlayer
        ? XMMatrixInverse(nullptr, ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw)) : XMMatrixIdentity();
    std::array<XMMATRIX, kMaxShipBattleEnemyShips> enemyInverse;
    if (battleActive && shot.fromPlayer)
        for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        {
            const auto& enemy = g_game.enemyShips[static_cast<size_t>(i)];
            if (!enemy.active || IsShipBattleEnemySinking(enemy)) continue;
            enemyInverse[static_cast<size_t>(i)] = enemy.faction == ShipEncounterFaction::Pirate
                ? XMLoadFloat4x4(&NavalEnemySupportCache(enemy).inverse)
                : XMMatrixInverse(nullptr, NavalCannonEnemyWorldMatrix(enemy));
        }
    const XMFLOAT3 delta{shot.position.x - shot.previousPosition.x,
        shot.position.y - shot.previousPosition.y, shot.position.z - shot.previousPosition.z};
    const int steps = std::max(1, static_cast<int>(std::ceil(
        std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z) / 0.10f)));
    XMFLOAT3 previous = shot.previousPosition;
    for (int step = 0; step <= steps; ++step)
    {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        point = {shot.previousPosition.x + delta.x * t, shot.previousPosition.y + delta.y * t,
            shot.previousPosition.z + delta.z * t};
        if (IsShipBattleActive())
        {
            if (!shot.fromPlayer && NavalCannonInsideHull(NavalTransformPoint(point, playerInverse)))
            { hitShip = 0; if (hitFraction) *hitFraction = t; return true; }
            if (shot.fromPlayer)
                for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
                {
                    const auto& enemy = g_game.enemyShips[static_cast<size_t>(i)];
                    if (!enemy.active || IsShipBattleEnemySinking(enemy)) continue;
                    if (NavalCannonInsideEnemyHull(NavalTransformPoint(point, enemyInverse[static_cast<size_t>(i)]), enemy))
                    { hitShip = i + 1; if (hitFraction) *hitFraction = t; return true; }
                }
        }
        if (point.y <= water.Height(point))
        {
            // Refine the water crossing so the spray starts on the surface.
            XMFLOAT3 low = previous, high = point;
            float lowT = static_cast<float>(std::max(0, step - 1)) / static_cast<float>(steps);
            float highT = t;
            for (int refine = 0; refine < 6; ++refine)
            {
                const XMFLOAT3 mid{(low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f, (low.z + high.z) * 0.5f};
                const float midT = (lowT + highT) * 0.5f;
                if (mid.y > water.Height(mid)) { low = mid; lowT = midT; }
                else { high = mid; highT = midT; }
            }
            point = high;
            point.y = water.Height(point);
            hitShip = -1;
            if (hitFraction) *hitFraction = highT;
            return true;
        }
        previous = point;
    }
    return false;
}

void EmitNavalVolleyFx(const Projectile& shot,XMFLOAT3 muzzle,XMFLOAT3 velocity,float yaw,float pitch,XMFLOAT3 firingShipVelocity)
{
    NavalCannonDischarge discharge;
    discharge.owner=shot.fromPlayer ? -1 : shot.sourceEnemyIndex;
    discharge.gun=shot.fromPlayer ? shot.cannonStationId : static_cast<uint64_t>(shot.cannonGun);
    discharge.side=shot.cannonSide;
    discharge.started=g_game.timeSeconds;
    discharge.yaw=yaw;
    discharge.pitch=pitch;
    discharge.muzzle=muzzle;
    discharge.direction=Normalize3D(velocity,{0,0,1});
    g_game.navalCannonDischarges.push_back(discharge);
    uint32_t seed=g_game.nextExplosionSeed++ * 0x9E3779B9u;
    int primarySmokeRemaining=ReserveNavalPrimaryParticles(muzzle,PirateCannonSmoke::kPrimaryLobes);
    const int smokeCount=std::max(PirateCannonSmoke::kPrimaryLobes,
        NavalSecondaryParticleCount(PirateCannonSmoke::kFullLobes));
    const int emberCount=NavalSecondaryParticleCount(8);
    for (int i=0;i<smokeCount && NavalSecondaryParticleRoom();++i)
    {
        const auto emission=PirateCannonSmoke::MakeEmission(i,seed,muzzle,discharge.direction,firingShipVelocity);
        ExplosionParticle particle;
        const bool primary=primarySmokeRemaining>0;
        if (!NavalSecondaryParticleRoom(primary ? 0 : primarySmokeRemaining)) continue;
        if (primary) --primarySmokeRemaining;
        particle.primaryVisual=primary;
        particle.kind=emission.outer ? ExplosionParticleKind::SmokeOuter : ExplosionParticleKind::Smoke;
        particle.style=ExplosionStyle::BlackPowder;
        particle.surface=ExplosionSurfaceKind::Metal;
        particle.cannonSmoke=emission.motion;
        particle.position=emission.position;
        particle.previousPosition=particle.position;
        particle.velocity=emission.velocity;
        particle.age=emission.age;
        particle.size=emission.size;
        particle.lifetime=emission.lifetime;
        particle.rotation=emission.rotation;
        particle.seed=emission.seed;
        g_game.explosionParticles.push_back(particle);
    }
    for (int i=0;i<emberCount && NavalSecondaryParticleRoom();++i)
    {
        ExplosionParticle particle;
        particle.kind=ExplosionParticleKind::Ember;
        particle.style=ExplosionStyle::BlackPowder;
        particle.surface=ExplosionSurfaceKind::Metal;
        particle.position=Add3D(muzzle,Scale3D(discharge.direction,0.04f));
        particle.previousPosition=particle.position;
        particle.velocity=Add3D(Scale3D(discharge.direction,RandomRange(seed,5.0f,11.0f)),
            {RandomRange(seed,-0.7f,0.7f),RandomRange(seed,-0.3f,0.9f),RandomRange(seed,-0.7f,0.7f)});
        particle.size=RandomRange(seed,0.008f,0.016f);
        particle.lifetime=RandomRange(seed,0.15f,0.40f);
        particle.drag=1.1f;
        particle.gravity=6.0f;
        particle.rotation=RandomRange(seed,0,XM_2PI);
        particle.angularVelocity=RandomRange(seed,-0.4f,0.4f);
        particle.seed=RandomRange(seed,0,1000);
        g_game.explosionParticles.push_back(particle);
    }
    TrimExplosionParticlePool();
    // Powder report only: no fake wood-impact sound at the muzzle.
    if (g_audio.initialized && g_audio.appActive)
    {
        const float attenuation=1.0f/(1.0f+Length3D(Sub3D(muzzle,g_game.camera.position))*0.045f);
        PlayExplosionSfxLayer(g_audio.explosionStylePaths[static_cast<size_t>(ExplosionStyle::BlackPowder)],
            ExplosionStyleSfxDuration(ExplosionStyle::BlackPowder),g_game.masterVolume*0.60f*attenuation);
    }
}

bool BeginNavalCannonShot(Projectile& shot,bool isolatedSalvo)
{
    CreaturePerformanceTimer cannonIgnitionObserver(CreatureCpuStage::NavalCannonIgnition);
    if(isolatedSalvo && (!NavalSalvoProbe::enabled || !g_navalTestActive || !IsShipBattleActive() ||
        !OwnShipIsWarship() || !shot.cannonManualAim || !shot.fromPlayer))return false;
    ShipHullKind hullKind=g_ownShipHullKind;
    XMMATRIX ownerWorld=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    XMFLOAT3 firingShipVelocity{g_game.shipVelocity.x,0.0f,g_game.shipVelocity.y};
    XMFLOAT3 target{};
    XMFLOAT2 targetVelocity{};
    if (shot.fromPlayer)
    {
        if (g_game.ship.hull<=0) return false;
        if (shot.cannonStationId!=0)
        {
            const ShipStation* mounted=nullptr;
            for (const ShipStation& station:g_game.shipStations)
                if (station.stableId==shot.cannonStationId && IsShipStationAvailableForCurrentHull(station))
                    { mounted=&station; break; }
            if (!mounted) return false;
            shot.cannonBase=mounted->position;
            shot.cannonGun=NavalPlayerCannonGun(*mounted);
            if (!shot.cannonManualAim) shot.cannonYaw=mounted->yaw;
        }
        if (shot.cannonManualAim)
        {
            if (!isolatedSalvo && (!PlayerCannonOwns(shot.cannonStationId) ||
                !PlayerCannonValid() || PlayerCannonProtectedTarget())) return false;
        }
        else
        {
            const ShipBattleEnemyShip* enemy=ActiveShipBattleEnemy(shot.targetEnemyIndex);
            if (!enemy || IsShipBattleEnemySinking(*enemy) || enemy->surrendered ||
                (NavalRuntimeActive() && NavalFriendlyAboardEnemy(shot.targetEnemyIndex))) return false;
            target=NavalCannonEnemyAimPoint(*enemy);
            targetVelocity={enemy->worldVelocity.x,enemy->worldVelocity.z};
        }
    }
    else
    {
        const ShipBattleEnemyShip* enemy=ActiveShipBattleEnemy(shot.sourceEnemyIndex);
        if (!enemy || enemy->surrendered || IsShipBattleEnemySinking(*enemy) || enemy->cannons<=shot.cannonGun) return false;
        ownerWorld=NavalCannonEnemyWorldMatrix(*enemy);
        hullKind=enemy->hullKind;
        firingShipVelocity=enemy->worldVelocity;
        shot.cannonBase=NavalEnemyCannonBase(*enemy,shot.cannonGun,shot.cannonSide);
        target=ShipVisualLocalToWorld({0,0.45f,0},g_game.shipPosition,g_game.shipYaw);
        targetVelocity=g_game.shipVelocity;
    }
    const XMFLOAT3 pivot=NavalTransformPoint(hullKind==ShipHullKind::Warship ?
        NavalCannonMuzzleLocal(hullKind,shot.cannonGun,shot.cannonSide,shot.cannonBase,shot.cannonYaw,0) :
        Add3D(shot.cannonBase,{0,kNavalGunTrunnionY*kNavalGunScale,0}),ownerWorld);
    const float speed=shot.fromPlayer ? kNavalFriendlyCannonSpeed : kNavalEnemyCannonSpeed;
    XMFLOAT3 aim{};
    float yaw=shot.cannonYaw, pitch=shot.cannonManualAim?shot.cannonPitch:0.0f;
    XMFLOAT3 muzzle=pivot, velocity{};
    PiratePlayerColossusCannon::Aim bodyAim;
    const bool aimedAtBody=!shot.fromPlayer && shot.cannonTargetsColossus;
    if(aimedAtBody) {
        // This delayed shot belongs to this physical broadside. If the body
        // leaves its legal arc, cancel instead of firing through our own hull
        // at a ship that may now be on the opposite side.
        if(!PiratePlayerColossusCannon::Solve(hullKind,shot.cannonGun,shot.cannonSide,shot.cannonBase,
            ownerWorld,g_game.shipBattleTimer+shot.cannonGun*1.73f+7.19f,bodyAim))return false;
        aim=bodyAim.target;muzzle=bodyAim.muzzle;velocity=bodyAim.velocity;
        yaw=bodyAim.yaw;pitch=bodyAim.pitch;
    }
    else if (shot.cannonManualAim)
    {
        muzzle=NavalTransformPoint(NavalCannonMuzzleLocal(hullKind,shot.cannonGun,shot.cannonSide,
            shot.cannonBase,yaw,pitch),ownerWorld);
        velocity=Scale3D(NavalCannonBoreDirection(yaw,pitch,ownerWorld),speed);
    }
    else
    {
        const auto ownerInverse = XMMatrixInverse(nullptr, ownerWorld);
        if (!shot.fromPlayer && hullKind == ShipHullKind::Warship &&
            (NavalConnectionSuppressesFire(shot.sourceEnemyIndex) ||
                !NavalWarshipCannonCanTrain(shot.cannonGun, shot.cannonSide, ownerWorld, ownerInverse,
                    target, targetVelocity, speed))) return false;
        velocity=NavalCannonLaunchVelocity(pivot,target,targetVelocity,speed,
            g_game.shipBattleTimer+shot.cannonGun*1.73f+(shot.fromPlayer ? 0 : 7.19f),
            shot.fromPlayer ? g_game.cannonCrewFatigue : 0, &aim);
        // Scatter once; refine the same aimed point from the protruding muzzle.
        for (int iteration=0;iteration<3;++iteration)
        {
            XMFLOAT3 localDirection;
            XMStoreFloat3(&localDirection,XMVector3TransformNormal(XMLoadFloat3(&velocity),ownerInverse));
            yaw=std::atan2(localDirection.x,localDirection.z);
            pitch=-std::atan2(localDirection.y,std::sqrt(localDirection.x*localDirection.x+localDirection.z*localDirection.z));
            muzzle=NavalTransformPoint(NavalCannonMuzzleLocal(hullKind,shot.cannonGun,shot.cannonSide,
                shot.cannonBase,yaw,pitch),ownerWorld);
            const float flight=std::max(0.05f,Length2D(muzzle,aim)/speed);
            velocity=Scale3D(Sub3D(aim,muzzle),1.0f/flight);
            velocity.y+=0.5f*kNavalCannonGravity*flight;
        }
    }
    if(hullKind==ShipHullKind::Warship) {
        // These are fixed gun ports. Preserve the real firing arc even when
        // automatic target prediction lies ahead of or astern of the broadside.
        const float center=shot.cannonSide*XM_PIDIV2;
        const float limit=NavalCannonYawLimit(hullKind);
        yaw=center+std::clamp(WrapAngle(yaw-center),-limit,limit);
        pitch=std::clamp(pitch,NavalCannonMinimumPitch(hullKind),NavalCannonMaximumPitch(hullKind));
        velocity=Scale3D(NavalCannonBoreDirection(yaw,pitch,ownerWorld),speed);
    }
    shot.position=muzzle;
    shot.previousPosition=muzzle;
    shot.velocity=velocity;
    shot.cannonLaunched=true;
    EmitNavalVolleyFx(shot,muzzle,velocity,yaw,pitch,firingShipVelocity);
    return true;
}

bool BeginNavalCannonShot(Projectile& shot) { return BeginNavalCannonShot(shot,false); }

void SpawnNavalCannonImpact(const Projectile& shot, int hitShip, const XMFLOAT3& impact)
{
    CreaturePerformanceTimer cannonImpactObserver(CreatureCpuStage::NavalCannonImpact);
    const bool water=hitShip<0;
    NavalSalvoProbe::Scope observe(NavalSalvoProbe::Stage::Impact,water);
    if(NavalSalvoProbe::enabled && shot.fromPlayer)
    {
        if(water){++NavalSalvoProbe::waterHits;++NavalSalvoProbe::current.waterHits;}
        else {++NavalSalvoProbe::shipHits;++NavalSalvoProbe::current.shipHits;}
    }
    const float radius=shot.cannonAmmo==CannonAmmoKind::Round ? 1.45f :
        (shot.cannonAmmo==CannonAmmoKind::Chain ? 1.05f : 0.85f);
    const XMFLOAT3 normal=water ? XMFLOAT3{0,1,0} : Normalize3D(Scale3D(shot.velocity,-1),{0,1,0});
    SpawnMaterialExplosion(impact,1.4f,radius,std::atan2(shot.velocity.x,shot.velocity.z),
        shot.cannonAmmo==CannonAmmoKind::Round ? ExplosionStyle::BlackPowder : ExplosionStyle::GroundImpact,
        normal,0.0f,static_cast<int>(water ? ExplosionSurfaceKind::Water : ExplosionSurfaceKind::Wood),
        {WaterImpactKind::CannonEntry, shot.velocity});
}

// Real cannon/body contact reuses the existing bounded explosion pool and
// metal fragment/audio layer. Explicit Metal prevents a low body hit from
// being reclassified as Water and moved away from the actual mesh contact.
void SpawnLeviathanCannonImpact(const Projectile& shot, const PirateLeviathanContact::Contact& contact)
{
    XMFLOAT3 normal = Normalize3D(contact.normal, Normalize3D(Scale3D(shot.velocity,-1),{0,1,0}));
    if (Dot3D(normal,shot.velocity)>0) normal=Scale3D(normal,-1);
    const float radius=shot.cannonAmmo==CannonAmmoKind::Round ? 1.45f :
        (shot.cannonAmmo==CannonAmmoKind::Chain ? 1.05f : 0.85f);
    SpawnMaterialExplosion(contact.point,1.4f,radius,std::atan2(shot.velocity.x,shot.velocity.z),
        shot.cannonAmmo==CannonAmmoKind::Round ? ExplosionStyle::BlackPowder : ExplosionStyle::GroundImpact,
        normal,0.0f,static_cast<int>(ExplosionSurfaceKind::Metal));
    PirateLeviathanCombat::RecordCannonHit(contact,shot.damage,shot.cannonAmmo);
}

void SpawnPlayerColossusCannonImpact(const Projectile& shot,
    const PiratePlayerColossusContact::Contact& contact)
{
    XMFLOAT3 normal=Normalize3D(contact.normal,Normalize3D(Scale3D(shot.velocity,-1),{0,1,0}));
    if(Dot3D(normal,shot.velocity)>0)normal=Scale3D(normal,-1);
    const float radius=shot.cannonAmmo==CannonAmmoKind::Round?1.45f:
        shot.cannonAmmo==CannonAmmoKind::Chain?1.05f:.85f;
    // Explicit solid material keeps a low skin hit at its true position.
    // Explosion damage is zero: the original cannon budget commits once below.
    SpawnMaterialExplosion(contact.point,1.4f,radius,std::atan2(shot.velocity.x,shot.velocity.z),
        shot.cannonAmmo==CannonAmmoKind::Round?ExplosionStyle::BlackPowder:ExplosionStyle::GroundImpact,
        normal,0.0f,static_cast<int>(ExplosionSurfaceKind::Metal));
    PirateColossusHealth::ApplyCannonHit(contact,shot.damage,shot.cannonAmmo);
}

void SpawnColossusCannonLandImpact(const Projectile& shot,const XMFLOAT3& point,
    const XMFLOAT3& surfaceNormal)
{
    auto normal=Normalize3D(surfaceNormal,Normalize3D(Scale3D(shot.velocity,-1),{0,1,0}));
    if(Dot3D(normal,shot.velocity)>0)normal=Scale3D(normal,-1);
    const float radius=shot.cannonAmmo==CannonAmmoKind::Round?1.45f:
        shot.cannonAmmo==CannonAmmoKind::Chain?1.05f:.85f;
    SpawnMaterialExplosion(point,1.4f,radius,std::atan2(shot.velocity.x,shot.velocity.z),
        ExplosionStyle::GroundImpact,normal,0.0f,static_cast<int>(ExplosionSurfaceKind::Stone));
}

#include "rendering/effects/pirate_material_explosion_update.h"
#include "rendering/effects/pirate_cannon_ammo_effects.h"

void UpdateProjectiles(float dt)
{
    g_game.navalCannonDischarges.erase(std::remove_if(g_game.navalCannonDischarges.begin(),
        g_game.navalCannonDischarges.end(),[](const NavalCannonDischarge& discharge) {
            const float age=g_game.timeSeconds-discharge.started;
            return age<0 || age>1.7f;
        }),g_game.navalCannonDischarges.end());
    CannonWaterSfxBatch cannonWaterAudio(IsShipBattleActive());
    for (Projectile& projectile : g_game.projectiles)
    {
        projectile.previousPosition = projectile.position;
        const float flightStep = projectile.age < 0.0f ? std::max(0.0f, dt + projectile.age) : dt;
        projectile.age += dt;
        if (projectile.age < 0.0f)
        {
            continue;
        }
        if (projectile.shipBattleShot && !projectile.cannonLaunched && !BeginNavalCannonShot(projectile))
        {
            projectile.age=99.0f;
            continue;
        }
        projectile.position.x += projectile.velocity.x * flightStep;
        projectile.position.y += projectile.velocity.y * flightStep;
        projectile.position.z += projectile.velocity.z * flightStep;
        if (projectile.shipBattleShot)
        {
            projectile.position.y -= 0.5f * kNavalCannonGravity * flightStep * flightStep;
            projectile.velocity.y -= kNavalCannonGravity * flightStep;
        }
        AgeWeaponTrail(projectile.trail, dt);
        if (!projectile.shipBattleShot)
        {
            CaptureProjectileRibbon(
                projectile.trail,
                projectile.previousPosition,
                projectile.position,
                projectile.velocity,
                WeaponTrailKind::Bullet,
                projectile.fromPlayer ? Color(1.0f, 0.84f, 0.28f) : Color(1.0f, 0.20f, 0.05f),
                0.075f,
                0.16f,
                1.18f);
        }

        if (projectile.age > (projectile.shipBattleShot ? kNavalCannonLifetime : 4.5f) ||
            std::abs(projectile.position.x) > kWorldLimit + 35.0f ||
            std::abs(projectile.position.z) > kWorldLimit + 35.0f)
        {
            projectile.age = 99.0f;
            DetachFinishedTrail(projectile.trail);
            continue;
        }

        if (projectile.shipBattleShot)
        {
            int hitShip = -1;
            XMFLOAT3 impact;
            float worldFraction = 1.0f;
            const bool hitWorld = FindNavalCannonContact(projectile, hitShip, impact, &worldFraction);
            PirateLeviathanContact::Contact bodyContact;
            const bool hitBody = projectile.fromPlayer && PirateLeviathanContact::Active() &&
                PirateLeviathanContact::Trace(projectile.previousPosition,projectile.position,bodyContact) &&
                bodyContact.valid;
            PiratePlayerColossusContact::Contact playerContact;
            const float bodyFrameStart=dt>0?std::clamp(1.0f-flightStep/dt,0.0f,1.0f):1.0f;
            const bool hitPlayerBody=!projectile.fromPlayer && PiratePlayerColossusContact::Active() &&
                PiratePlayerColossusContact::Trace(projectile.previousPosition,projectile.position,playerContact,bodyFrameStart) &&
                playerContact.valid;
            float landFraction=1;
            XMFLOAT3 landPoint{},landNormal{};
            const bool hitLand=[&]{
                CreaturePerformanceTimer landObserver(CreatureCpuStage::NavalCannonLand);
                return FindColossusCannonLandContact(projectile.previousPosition,
                    projectile.position,landFraction,landPoint,landNormal);
            }();
            // All events use the original flight segment. The old ship/water
            // result wins near-equal ties, then solid land, NPC and player skin.
            // Land is checked on every flight step, before any future body hit.
            enum class CannonContact {None,World,Land,Encounter,Player};
            auto first=hitWorld?CannonContact::World:CannonContact::None;
            float firstFraction=hitWorld?worldFraction:1.0f;
            const auto consider=[&](bool hit,float fraction,CannonContact kind) {
                if(hit && (first==CannonContact::None || fraction<firstFraction-1.e-5f))
                    {first=kind;firstFraction=fraction;}
            };
            consider(hitLand,landFraction,CannonContact::Land);
            consider(hitBody,bodyContact.fraction,CannonContact::Encounter);
            consider(hitPlayerBody,playerContact.fraction,CannonContact::Player);
            const bool landFirst=first==CannonContact::Land;
            const bool playerFirst=first==CannonContact::Player;
            const bool bodyFirst=first==CannonContact::Encounter;
            if(landFirst)projectile.position=landPoint;
            else if(playerFirst)projectile.position=playerContact.point;
            else if(bodyFirst)projectile.position=bodyContact.point;
            else if(hitWorld)projectile.position=impact;
            if(landFirst) {
                SpawnColossusCannonLandImpact(projectile,landPoint,landNormal);
                projectile.age=99.0f;
            }
            else if(playerFirst) {
                SpawnPlayerColossusCannonImpact(projectile,playerContact);
                projectile.age=99.0f;
            }
            else if (bodyFirst)
            {
                SpawnLeviathanCannonImpact(projectile,bodyContact);
                projectile.age = 99.0f;
            }
            else if (hitWorld)
            {
                SpawnNavalCannonImpact(projectile,hitShip,impact);
                if (hitShip > 0)
                {
                    const int enemyIndex = hitShip - 1;
                    ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(enemyIndex);
                    if (enemy && !enemy->surrendered)
                    {
                        int hullDamage = projectile.damage;
                        if (projectile.cannonAmmo == CannonAmmoKind::Chain)
                        {
                            hullDamage = std::max(1, hullDamage / 2);
                            enemy->rigging = std::max(0.0f, enemy->rigging - static_cast<float>(projectile.damage) * 2.2f);
                            enemy->velocity.x *= 0.72f;
                            enemy->velocity.z *= 0.72f;
                        }
                        else if (projectile.cannonAmmo == CannonAmmoKind::Grape)
                        {
                            hullDamage = std::max(1, hullDamage / 3);
                            enemy->morale = std::max(0.0f, enemy->morale - 0.06f - static_cast<float>(projectile.damage) * 0.006f);
                        }
                        else
                        {
                            enemy->flooding = Clamp01(enemy->flooding + static_cast<float>(projectile.damage) * 0.0045f);
                            if (RandomFromPosition(impact, projectile.age + g_game.shipBattleTimer) > 0.88f)
                                enemy->fire = Clamp01(enemy->fire + 0.16f);
                        }
                        DamageEnemyShipHull(enemyIndex,hullDamage,impact,projectile.cannonAmmo==CannonAmmoKind::Grape ? 1.8f : 1.1f,true);
                    }
                }
                else if (hitShip == 0)
                {
                    if (projectile.cannonAmmo == CannonAmmoKind::Chain)
                        g_game.playerRigging = std::max(0.0f, g_game.playerRigging - static_cast<float>(projectile.damage) * 2.0f);
                    else if (projectile.cannonAmmo == CannonAmmoKind::Grape)
                    {
                        const auto* source=ActiveShipBattleEnemy(projectile.sourceEnemyIndex);
                        const int volleyGuns=source ? std::clamp(source->cannons,1,4) : 1;
                        g_game.playerMorale=std::max(0.0f,g_game.playerMorale-0.08f/volleyGuns);
                        const XMFLOAT3 actorImpact=NavalRuntimeActive() ? impact :
                            ShipVisualWorldToLocal(impact,g_game.shipPosition,g_game.shipYaw);
                        for (size_t unitIndex=0;unitIndex<g_game.footUnits.size();++unitIndex)
                        {
                            const FootUnit& unit=g_game.footUnits[unitIndex];
                            if (unit.alive && unit.team==UnitTeam::Ally && Length3D(Sub3D(unit.position,actorImpact))<1.8f)
                                DamageFootUnit(unitIndex,std::max(1,projectile.damage/2),actorImpact,1.2f,false);
                        }
                    }
                    else
                        g_game.playerFlooding = Clamp01(g_game.playerFlooding + static_cast<float>(projectile.damage) * 0.004f);
                    DamagePlayerShipInBattle(projectile.damage,&impact);
                    // Defeat recovery may clear projectiles; do not reuse an invalid reference.
                    if (!IsShipBattleActive()) return;
                }
                projectile.age = 99.0f;
            }
            switch (PirateCannonAmmoEffects::TrailFor(projectile.cannonAmmo))
            {
            case PirateCannonAmmoEffects::Trail::None:
                break;
            case PirateCannonAmmoEffects::Trail::BlackSmoke:
                CaptureProjectileRibbon(projectile.trail,projectile.previousPosition,projectile.position,
                    projectile.velocity,WeaponTrailKind::CannonSmoke,Color(0.70f,0.68f,0.60f),0.027f,0.22f,0.38f);
                break;
            }
            if (projectile.age>=kNavalCannonLifetime) DetachFinishedTrail(projectile.trail);
            continue;
        }

        if (projectile.fromPlayer)
        {
            for (size_t i = 0; i < g_game.captains.size(); ++i)
            {
                const Captain& captain = g_game.captains[i];
                if (!captain.defeated && Length2D(projectile.position, captain.position) < 4.0f + static_cast<float>(i) * 0.35f)
                {
                    DamageCaptain(i, projectile.damage, projectile.position);
                    projectile.age = 99.0f;
                    DetachFinishedTrail(projectile.trail);
                    break;
                }
            }
        }
        else if (IsInsideShipHullWaterlineWorld(projectile.position, 0.34f))
        {
            const XMFLOAT3 localImpact = ShipVisualWorldToLocal(projectile.position, g_game.shipPosition, g_game.shipYaw);
            ApplyPlayerShipHullDamage(projectile.damage, localImpact, 0);
            g_game.effects.push_back({ShipLocalToWorld({0.0f, 1.0f, 0.0f}, g_game.shipPosition, g_game.shipYaw), Color(0.86f, 0.12f, 0.08f), 0.0f, 0.7f, 2.2f});
            projectile.age = 99.0f;
            DetachFinishedTrail(projectile.trail);
            if (g_game.ship.hull <= 0)
            {
                StopShipMotion();
                LogMessage(L"Hull breached. Patch damaged deck spots.");
            }
            else
            {
                LogMessage(L"Enemy shot hit the hull.");
            }
        }
    }
    cannonWaterAudio.Finish();

    g_game.projectiles.erase(
        std::remove_if(
            g_game.projectiles.begin(),
            g_game.projectiles.end(),
            [](const Projectile& projectile)
            {
                return projectile.age >= (projectile.shipBattleShot ? kNavalCannonLifetime : 4.5f);
}),
        g_game.projectiles.end());

    for (HitEffect& effect : g_game.effects)
    {
        effect.age += dt;
    }
    g_game.effects.erase(
        std::remove_if(
            g_game.effects.begin(),
            g_game.effects.end(),
            [](const HitEffect& effect)
            {
                return effect.age >= effect.duration;
}),
        g_game.effects.end());

    UpdateMaterialExplosionEffects(dt);

    for (DamageNumber& number : g_game.damageNumbers)
    {
        number.age += dt;
        number.position.y += dt * 0.42f;
    }
    g_game.damageNumbers.erase(
        std::remove_if(
            g_game.damageNumbers.begin(),
            g_game.damageNumbers.end(),
            [](const DamageNumber& number)
            {
                return number.age >= number.duration;
}),
        g_game.damageNumbers.end());
}

bool ShouldHoldShipDeckEdge(
    const XMFLOAT3& previousPosition,
    XMFLOAT3& candidatePosition,
    float dt)
{
    if (PirateLeviathanRider::OwnsVisual())
    { g_game.playerShipEdgeExitIntentTimer=0.0f; return false; }
    float bridgeY=0.0f;
    if (NavalGangwaySupport(candidatePosition,candidatePosition.y+0.18f,bridgeY))
    { g_game.playerShipEdgeExitIntentTimer=0.0f; return false; }
    const bool leftSupportedDeck =
        IsInsideWorldShipDeckPosition(previousPosition, 0.04f) &&
        !IsInsideWorldShipDeckPosition(candidatePosition, 0.04f);
    if (!leftSupportedDeck)
    {
        g_game.playerShipEdgeExitIntentTimer = 0.0f;
        return false;
    }

    if (g_game.jumpVelocity != 0.0f ||
        g_game.playerDodgeActive ||
        g_game.playerGrappleActive ||
        g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting ||
        g_game.playerMeleeActive ||
        g_game.playerExecutionActive)
    {
        g_game.playerShipEdgeExitIntentTimer = 0.0f;
        return false;
    }
    const float knockbackSpeedSq =
        g_game.playerKnockbackVelocity.x * g_game.playerKnockbackVelocity.x +
        g_game.playerKnockbackVelocity.z * g_game.playerKnockbackVelocity.z;
    if (knockbackSpeedSq > 0.01f)
    {
        g_game.playerShipEdgeExitIntentTimer = 0.0f;
        return false;
    }

    const XMFLOAT3 previousLocal = ShipVisualWorldToLocal(
        previousPosition,
        g_game.shipPosition,
        g_game.shipYaw);
    const XMFLOAT3 candidateLocal = ShipVisualWorldToLocal(
        candidatePosition,
        g_game.shipPosition,
        g_game.shipYaw);

    for (const int side : {-1, 1})
    {
        if (!ShipBoardingLadderDeployed(0, side)) continue;
        const XMFLOAT3 ladder = ShipSideLadderLocalPosition(side);
        const float dx = candidateLocal.x - ladder.x;
        const float dz = candidateLocal.z - ladder.z;
        if (dx * dx + dz * dz <= 1.0f)
        {
            g_game.playerShipEdgeExitIntentTimer = 0.0f;
            return false;
        }
    }

    XMFLOAT3 nearestDeckLocal{};
    if (!NearestWorldShipDeckLocal(
            candidateLocal,
            2.0f,
            nearestDeckLocal))
    {
        g_game.playerShipEdgeExitIntentTimer = 0.0f;
        return false;
    }
    const float moveX = candidateLocal.x - previousLocal.x;
    const float moveZ = candidateLocal.z - previousLocal.z;
    const float moveLength = std::sqrt(moveX * moveX + moveZ * moveZ);
    const float outwardX = candidateLocal.x - nearestDeckLocal.x;
    const float outwardZ = candidateLocal.z - nearestDeckLocal.z;
    const float outwardLength =
        std::sqrt(outwardX * outwardX + outwardZ * outwardZ);
    const float outwardDot =
        moveLength > 0.0001f && outwardLength > 0.0001f
        ? (moveX * outwardX + moveZ * outwardZ) /
            (moveLength * outwardLength)
        : 0.0f;
    const bool deliberateExit =
        g_game.playerMoving && outwardDot >= 0.78f;
    if (deliberateExit)
    {
        g_game.playerShipEdgeExitIntentTimer += dt;
    }
    else
    {
        g_game.playerShipEdgeExitIntentTimer = 0.0f;
    }

    constexpr float kEdgeGraceDuration = 0.16f;
    if (g_game.playerShipEdgeExitIntentTimer < kEdgeGraceDuration)
    {
        const XMFLOAT3 xOnlyLocal{
            candidateLocal.x,
            kDeckGroundY,
            previousLocal.z};
        const XMFLOAT3 zOnlyLocal{
            previousLocal.x,
            kDeckGroundY,
            candidateLocal.z};
        const bool xOnlySafe =
            IsInsideWorldShipDeckLocal(xOnlyLocal, 0.04f);
        const bool zOnlySafe =
            IsInsideWorldShipDeckLocal(zOnlyLocal, 0.04f);
        XMFLOAT3 heldLocal{
            previousLocal.x,
            kDeckGroundY,
            previousLocal.z};
        if (xOnlySafe || zOnlySafe)
        {
            const float xTravel = std::abs(
                candidateLocal.x - previousLocal.x);
            const float zTravel = std::abs(
                candidateLocal.z - previousLocal.z);
            heldLocal =
                xOnlySafe && (!zOnlySafe || xTravel >= zTravel)
                ? xOnlyLocal
                : zOnlyLocal;
        }
        const XMFLOAT3 origin = g_game.shipPosition;
        const float yaw = g_game.shipYaw;
        const XMFLOAT3 right = ShipRight(yaw);
        const XMFLOAT3 forward = ShipForward(yaw);
        candidatePosition = {
            origin.x + right.x * heldLocal.x +
                forward.x * heldLocal.z,
            previousPosition.y,
            origin.z + right.z * heldLocal.x +
                forward.z * heldLocal.z};
        return true;
    }
    return false;
}

bool UpdateShipLadderMovement(float dt, float moveForward, float moveRight, const XMFLOAT3& worldMove, float walkSpeed, bool broken)
{
    (void)dt;
    (void)moveForward;
    (void)moveRight;
    (void)worldMove;
    (void)walkSpeed;
    (void)broken;
    if (g_game.playerClimbingShipLadder)
    {
        return UpdateBoardShipViaLadder(dt);
    }
    if (IsWorldSwimming())
    {
        return false;
    }
    g_game.playerClimbingShipLadder = false;
    return false;
}

int NearestAutoLoadWorldIsland()
{
    int best = -1;
    float bestDistance = 999999.0f;
    const XMFLOAT3 focus = (g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::Swimming)
        ? CaptainWorldPosition()
        : g_game.shipPosition;
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        const Island& island = g_game.islands[i];
        if (IslandOmittedForOceanInspection(island)) continue;
        const float shipDistance = Length2D(g_game.shipPosition, island.position);
        const float focusDistance = Length2D(focus, island.position);
        const float distance = std::min(shipDistance, focusDistance);
        const float radius = island.radius + (g_game.autoLoadedWorldIslandIndex == static_cast<int>(i)
            ? kWorldIslandInteractionUnloadRadius
            : kWorldIslandInteractionLoadRadius);
        if (distance <= radius && distance < bestDistance)
        {
            best = static_cast<int>(i);
            bestDistance = distance;
        }
    }
    return best;
}

void ClearLoadedWorldIslandInteractions()
{
    g_game.autoLoadedWorldIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_game.landedIslandIndex = -1;
    g_loadedWorldIslandInteractions = -1;
    ClearSceneCollision();
    g_game.footUnits.clear();
    g_game.footShots.clear();
    g_game.scenePickups.clear();
    g_game.sceneBreakableBarrels.clear();
    g_game.lootContainers.clear();
    g_game.lootContainerOpen = false;
    g_game.activeLootContainer = -1;
    g_game.sceneRecruits.clear();
    g_game.pendingRecruitIndex = -1;
    ClearSceneShops();
}

void UpdateWorldIslandAutoload()
{
    if (g_game.scene != SceneKind::WorldMap || IsShipBattleActive())
    {
        if (g_game.autoLoadedWorldIslandIndex >= 0 && !IsWorldIslandWalk())
        {
            ClearLoadedWorldIslandInteractions();
        }
        return;
    }

    const int islandIndex = NearestAutoLoadWorldIsland();
    if (islandIndex < 0)
    {
        if (!IsWorldIslandWalk() && g_game.autoLoadedWorldIslandIndex >= 0)
        {
            ClearLoadedWorldIslandInteractions();
        }
        return;
    }

    // Install original ground/solid interactions as soon as the core is ready.
    // Decorative building uploads can continue after the captain goes ashore.
    if (IsWorldIslandLandingBlockedByStreaming(islandIndex)) return;

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    island.charted = true;
    if (g_game.autoLoadedWorldIslandIndex != islandIndex || g_loadedWorldIslandInteractions != islandIndex)
    {
        g_game.autoLoadedWorldIslandIndex = islandIndex;
        g_game.activeWorldIslandIndex = IsWorldIslandWalk() ? islandIndex : -1;
        PrepareWorldIslandInteractions(islandIndex);
        island.visited = true;
        LogMessage(L"Island loaded nearby.");
    }
}

bool TryStepFromWorldDeckToIsland()
{
    if (!IsWorldDeckWalk())
    {
        return false;
    }

    float groundY = kWorldIslandFallGroundY;
    if (!WorldIslandTerrainSupportGroundY(
        g_game.captainPosition,
        kCaptainCollisionRadius,
        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
        groundY) ||
        std::abs(g_game.captainPosition.y - groundY) > 0.08f)
    {
        return false;
}

    const int islandIndex = ActiveWorldTerrainIslandAt(g_game.captainPosition, kCaptainCollisionRadius);
    if (!IsValidWorldIslandIndex(islandIndex))
    {
        return false;
    }
    if (IsWorldIslandLandingBlockedByStreaming(islandIndex)) return false;
    g_game.mode = PlayerMode::IslandWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = islandIndex;
    g_game.activeWorldIslandIndex = islandIndex;
    g_game.autoLoadedWorldIslandIndex = islandIndex;
    g_game.captainY = g_game.captainPosition.y;
    PrepareWorldIslandInteractions(islandIndex);
    RebuildWorldIslandInteractionColliders(islandIndex);
    LogMessage(L"Ashore.");
    return true;
}

bool TryStepFromIslandToWorldDeck()
{
    if (!IsWorldIslandWalk())
    {
        return false;
    }

    float deckY = kWorldIslandFallGroundY;
    if (!WorldShipDeckSupportGroundY(
        g_game.captainPosition,
            CaptainCapsule(),
            g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
            deckY) ||
        std::abs(g_game.captainPosition.y - deckY) > 0.08f)
    {
        return false;
}

    CompleteWorldShipBoarding(g_game.captainPosition);
    LogMessage(L"Back aboard.");
    return true;
}

XMFLOAT3 WorldShipBoardingLocalForSide(int side, float localY)
{
    {
        const XMFLOAT3 lower = FixedShipPoint(pirate::fixed_ship::kBoardingLower);
        const XMFLOAT3 upper = FixedShipPoint(pirate::fixed_ship::kBoardingLadder);
        const float t = Clamp01((localY-lower.y)/std::max(0.001f,upper.y-lower.y));
        XMFLOAT3 p = Lerp3D(lower,upper,t);
        p.x *= side < 0 ? -1.0f : 1.0f;
        const XMFLOAT3 offset = ShipSoftLadderBoardingOffset(p.y,side);
        p.x += offset.x;
        p.y += offset.y;
        p.z += offset.z;
        return p;
    }
}

XMFLOAT3 WorldShipBoardingPointForSide(int side, float localY)
{
    return ShipVisualLocalToWorld(WorldShipBoardingLocalForSide(side, localY), g_game.shipPosition, g_game.shipYaw);
}

XMFLOAT3 WorldShipBoardingSnapLocalForSide(int side)
{
    return WorldShipBoardingLocalForSide(side, ShipSideLadderBoardingSnapLocalY());
}

XMFLOAT3 WorldShipBoardingDeckLocalForSide(int side)
{
    {
        XMFLOAT3 target = FixedShipPoint(pirate::fixed_ship::kBoardingDeck);
        target.x *= side < 0 ? -1.0f : 1.0f;
        FixedShipLocalSupport(target, target.y+0.10f, target.y);
        return target;
    }
}

XMFLOAT3 WorldShipBoardingSnapPointForSide(int side)
{
    if (IsWorldIslandWalk())
    {
        // Catch the rope at the shore actor's feet, without pulling them down
        // to the swimming entry. Solve in world height to include ship tilt
        // and the current rope deformation; endpoints bound the reachable span.
        float lowerY = ShipSideLadderBottomLocalY();
        float upperY = ShipSideLadderTopLocalY();
        for (int i = 0; i < 12; ++i)
        {
            const float middleY = (lowerY + upperY) * 0.5f;
            if (WorldShipBoardingPointForSide(side, middleY).y < g_game.captainPosition.y)
                lowerY = middleY;
            else
                upperY = middleY;
        }
        return WorldShipBoardingPointForSide(side, (lowerY + upperY) * 0.5f);
    }
    {
        const XMFLOAT3 lower = WorldShipBoardingPointForSide(side,ShipSideLadderBottomLocalY());
        const XMFLOAT3 upper = WorldShipBoardingPointForSide(side,ShipSideLadderTopLocalY());
        const float waterFeet = PlayerWaterSurfaceY(lower)+kSwimSurfaceOffset;
        const float t = Clamp01((waterFeet-lower.y)/std::max(0.001f,upper.y-lower.y));
        return WorldShipBoardingPointForSide(side,
            ShipSideLadderBottomLocalY()+(ShipSideLadderTopLocalY()-ShipSideLadderBottomLocalY())*t);
    }
}

XMFLOAT3 WorldShipBoardingDeckPointForSide(int side)
{
    return ShipVisualLocalToWorld(WorldShipBoardingDeckLocalForSide(side), g_game.shipPosition, g_game.shipYaw);
}

XMFLOAT3 WorldShipBoardingLadderTopPointForSide(int side)
{
    const float topInset = 0.0f;
    return WorldShipBoardingPointForSide(side, ShipSideLadderTopLocalY() - topInset);
}

bool WorldCaptainHasStandingSupport(float tolerance);

bool FindNearestWorldShipBoardingSide(float maxDistance, int& outSide, XMFLOAT3& outSnapWorld, XMFLOAT3& outDeckWorld)
{
    if (g_game.scene != SceneKind::WorldMap || !ShipHasSideBoardingLadders())
    {
        return false;
    }
    if (IsWorldIslandWalk())
    {
        if (g_game.jumpVelocity != 0.0f || !WorldCaptainHasStandingSupport(0.14f))
            return false;
    }
    else if (!IsWorldSwimming())
    {
        return false;
    }

    int ship = 0;
    return FindNavalLadderForActor(g_game.captainPosition, maxDistance, IsWorldIslandWalk(),
        ship, outSide, outSnapWorld, outDeckWorld, -1, true);
}

bool StartBoardShipViaLadder(bool showFailure)
{
    // Preserve the shore hand-off rule: no airborne capture from land.
    if ((!IsWorldSwimming() && !IsWorldIslandWalk()) ||
        (IsWorldIslandWalk() && (g_game.jumpVelocity != 0.0f || !WorldCaptainHasStandingSupport(0.14f)))) return false;
    int side = 1;
    int ship = 0;
    XMFLOAT3 snap{};
    XMFLOAT3 deck{};
    if (!FindNavalLadderForActor(g_game.captainPosition, kWorldShipBoardingInteractionDistance,
        IsWorldIslandWalk(), ship, side, snap, deck, -1, true))
    {
        if (showFailure)
        {
            if (IsWorldIslandWalk())
            {
                LogMessage(L"Stand closer to a reachable boarding ladder.");
                return false;
            }
            int hintSide = 1;
            XMFLOAT3 hintSnap{};
            XMFLOAT3 hintDeck{};
            if (FindNearestWorldShipBoardingSide(
                    kWorldShipBoardingHintDistance,
                    hintSide,
                    hintSnap,
                    hintDeck))
            {
                LogMessage(
                    hintSide < 0
                        ? L"Swim closer to the port boarding ladder."
                        : L"Swim closer to the starboard boarding ladder.");
            }
            else
            {
                LogMessage(L"Swim alongside a ship to reach a boarding ladder.");
            }
        }
        return false;
    }

    if (!ShipBoardingLadderDeployed(ship, side))
    {
        if (!SetShipBoardingLadderDeployed(ship, side, true)) return false;
        LogMessage(L"Release rope pulled. Ladder lowered; press E again to climb.");
        return true;
    }
    for (const FootUnit& unit : g_game.footUnits)
        if (unit.alive && unit.navalRecovery == NavalRecoveryPhase::Climbing &&
            unit.navalHomeShip == ship && unit.navalRecoverySide == side)
        { LogMessage(L"A crew member is using this ladder."); return false; }
    g_game.playerBoardShipTarget = ship;
    g_game.playerClimbingShipLadder = true;
    g_game.playerBoardShipTimer = 0.0f;
    constexpr float kTopMountDuration = 0.56f;
    constexpr float kClimbSpeed = 1.05f;
    const float snapDistance = Length2D(g_game.captainPosition, snap);
    g_game.playerBoardShipSnapDuration = std::clamp(
        0.16f + snapDistance * 0.09f,
        0.22f,
        0.40f);
    const XMFLOAT3 ladderTop = NavalLadderPoint(ship, side, NavalLadderTopLocalY(ship));
    const float climbDistance = std::max(0.0f, ladderTop.y - snap.y);
    const float climbDuration = std::max(0.78f, climbDistance / kClimbSpeed);
    g_game.playerBoardShipDuration =
        g_game.playerBoardShipSnapDuration + climbDuration + kTopMountDuration;
    g_game.playerBoardShipSide = side;
    g_game.playerBoardShipStartYaw = g_game.captainYaw;
    g_game.playerBoardShipStart = g_game.captainPosition;
    g_game.playerBoardShipSnap = snap;
    g_game.playerBoardShipAttachLocal = NavalTransformPoint(snap, XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship)));
    // Store an undeformed attachment; evaluate the rope again each frame so
    // its motion never accumulates into the saved climbing path.
    const float ropeSourceY = NavalLadderSourceY(ship, g_game.playerBoardShipAttachLocal.y, side);
    const XMFLOAT3 ropeOffset = NavalLadderOffset(ship, ropeSourceY, side);
    g_game.playerBoardShipAttachLocal.x -= ropeOffset.x;
    g_game.playerBoardShipAttachLocal.y = ropeSourceY;
    g_game.playerBoardShipAttachLocal.z -= ropeOffset.z;
    g_game.playerBoardShipEnd = deck;
    g_game.playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
    g_game.playerGrappleActive = false;
    g_game.playerGrappleFiring = false;
    g_game.playerGrappleRetracting = false;
    g_game.playerGrappleHoldRequired = false;
    g_game.playerGrapplePullsTarget = false;

    UpdateNavalCaptainLocation();
    LogMessage(ship > 0 ? L"Climbing enemy boarding ladder." : L"Boarding ladder.");
    return true;
}

bool UpdateBoardShipViaLadder(float dt)
{
    if (!g_game.playerClimbingShipLadder)
    {
        return false;
    }

    const int ship = g_game.playerBoardShipTarget;
    if (!NavalLadderShipValid(ship) || !ShipBoardingLadderDeployed(ship, g_game.playerBoardShipSide))
    {
        g_game.playerClimbingShipLadder = false;
        g_game.playerBoardShipTimer = 0.0f;
        g_game.mode = PlayerMode::Swimming;
        g_game.playerWaterState = PlayerWaterState::SurfaceFloating;
        g_game.jumpVelocity = 0.0f;
        g_game.playerPlanarVelocity = {};
        LogMessage(L"Ladder lost. Back in the water.");
        return false;
    }

    constexpr float kTopMountDuration = 0.56f;
    const float snapDuration = std::max(0.05f, g_game.playerBoardShipSnapDuration);
    const float climbDuration = std::max(
        0.20f,
        g_game.playerBoardShipDuration - snapDuration - kTopMountDuration);
    g_game.playerBoardShipTimer += dt;
    XMFLOAT3 entryLocal = g_game.playerBoardShipAttachLocal;
    const XMFLOAT3 entryOffset = NavalLadderOffset(ship, entryLocal.y, g_game.playerBoardShipSide);
    entryLocal.x += entryOffset.x;
    entryLocal.y += entryOffset.y;
    entryLocal.z += entryOffset.z;
    const XMFLOAT3 ladderEntry = NavalTransformPoint(entryLocal, NavalLadderShipMatrix(ship));
    const XMFLOAT3 ladderTop = NavalLadderPoint(ship, g_game.playerBoardShipSide, NavalLadderTopLocalY(ship));
    const XMFLOAT3 deck = NavalLadderDeckPoint(ship, g_game.playerBoardShipSide);

    XMFLOAT3 position{};
    if (g_game.playerBoardShipTimer < snapDuration)
    {
        const float t = SmoothStep01(Clamp01(
            g_game.playerBoardShipTimer / snapDuration));
        position = Lerp3D(g_game.playerBoardShipStart, ladderEntry, t);
    }
    else if (g_game.playerBoardShipTimer < snapDuration + climbDuration)
    {
        const float t = SmoothStep01(Clamp01(
            (g_game.playerBoardShipTimer - snapDuration) / climbDuration));
        const float localY = g_game.playerBoardShipAttachLocal.y+
            (NavalLadderTopLocalY(ship)-g_game.playerBoardShipAttachLocal.y)*t;
        position = NavalLadderPoint(ship, g_game.playerBoardShipSide, localY);
    }
    else
    {
        const float t = SmoothStep01(Clamp01(
            (g_game.playerBoardShipTimer - snapDuration - climbDuration) /
            kTopMountDuration));
        position = Lerp3D(ladderTop, deck, t);
    }

    const XMFLOAT3 outward = ShipRight(ship == 0 ? g_game.shipYaw : g_game.enemyShips[static_cast<size_t>(ship - 1)].yaw);
    const float ladderYaw = std::atan2(
        -outward.x * static_cast<float>(g_game.playerBoardShipSide),
        -outward.z * static_cast<float>(g_game.playerBoardShipSide));
    if (g_game.playerBoardShipTimer < snapDuration)
    {
        const float turnBlend = SmoothStep01(Clamp01(
            g_game.playerBoardShipTimer / snapDuration));
        g_game.captainYaw = WrapAngle(
            g_game.playerBoardShipStartYaw +
            WrapAngle(ladderYaw - g_game.playerBoardShipStartYaw) *
                turnBlend);
    }
    else
    {
        g_game.captainYaw = ladderYaw;
    }
    g_game.captainPosition = position;
    g_game.captainY = position.y;
    g_game.jumpVelocity = 0.0f;
    g_game.playerMoving = true;
    g_game.playerMoveAnim += dt * 4.8f;

    if (g_game.playerBoardShipTimer >= g_game.playerBoardShipDuration)
    {
        g_game.playerClimbingShipLadder = false;
        g_game.playerBoardShipTimer = 0.0f;
        CompleteWorldShipBoarding(g_game.captainPosition);
        g_game.playerMoving = false;
        g_game.playerSwimAnimationBlend = 0.0f;
        g_game.playerPlanarVelocity = {0.0f, 0.0f};
        UpdateNavalCaptainLocation();
        LogMessage(ship > 0 ? L"On the enemy deck." : L"Back aboard.");
    }

    return true;
}

void EnterWorldSwimming(const XMFLOAT3& startPosition, bool preserveMotion)
{
    const float waterContactY =
        PlayerSwimDecisionWaterY(startPosition) +
        kSwimSurfaceOffset + 0.03f;
    if (startPosition.y > waterContactY)
    {
        return;
    }

    PirateLeviathanRider::Detach();
    const bool keepGrapple = g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::Swimming;
    g_game.playerWaterState = PlayerWaterState::SurfaceFloating;
    g_game.playerWaterExhaustionTimer = 0.0f;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = -1;
    g_game.activeWorldIslandIndex = -1;
    g_game.playerClimbingShipLadder = false;
    g_game.playerBoardShipTimer = 0.0f;

    g_game.captainPosition = startPosition;
    g_game.captainY = g_game.captainPosition.y;
    if (!preserveMotion)
    {
        g_game.jumpVelocity = 0.0f;
    }
    g_game.playerSwimAnimationBlend = 0.0f;
    g_game.screenWaterSplash = std::max(g_game.screenWaterSplash, 1.0f);
    g_game.screenWaterWetness = std::max(g_game.screenWaterWetness, 0.92f);
    g_game.screenWaterSide = 0.0f;
    g_game.screenWaterSeed += 1.73f;
    if (!keepGrapple && !preserveMotion)
    {
        g_game.playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
        g_game.playerGrappleActive = false;
        g_game.playerGrappleFiring = false;
        g_game.playerGrappleRetracting = false;
        g_game.playerGrappleHoldRequired = false;
        g_game.playerGrapplePullsTarget = false;
    }
    LogMessage(L"In the water. Hold Shift while moving to swim faster (uses stamina).");
}

bool QueryWorldSwimmingTerrainSurface(const XMFLOAT3& position, IslandSurfaceHit& outHit)
{
    outHit = {};
    if (g_game.scene != SceneKind::WorldMap ||
        g_sceneTerrainTriangles.empty())
    {
        return false;
    }

    const IslandSurfaceQueryDiagnostics diagnostics = QueryIslandSurfaceDown(
        position,
        0.001f,
        10000.0f,
        IslandSurfaceQueryMask::Solid,
        0,
        false);
    if (!diagnostics.hit.hit || diagnostics.hit.triangleIndex < 0)
    {
        return false;
    }

    outHit = diagnostics.hit;
    return true;
}

bool ResolveWorldSwimmingTerrainContact(IslandSurfaceHit& outContact)
{
    constexpr float kContactTolerance = 0.025f;
    IslandSurfaceHit surface;
    if (!QueryWorldSwimmingTerrainSurface(g_game.captainPosition, surface))
    {
        outContact = {};
        return false;
    }

    if (g_game.captainPosition.y < surface.position.y)
    {
        // This is physical depenetration, not an island-transition snap. It
        // also repairs positions left inside terrain by an older build.
        g_game.captainPosition.y = surface.position.y;
    }
    if (g_game.captainPosition.y <= surface.position.y + kContactTolerance)
    {
        outContact = surface;
        return true;
    }

    outContact = {};
    return false;
}

bool MoveWorldSwimmingHorizontal(
    const XMFLOAT3& delta,
    IslandSurfaceHit& outContact)
{
    constexpr float kContactTolerance = 0.025f;
    ResolveWorldSwimmingTerrainContact(outContact);

    const float distance = std::sqrt(delta.x * delta.x + delta.z * delta.z);
    if (distance <= 0.0001f)
    {
        return ResolveWorldSwimmingTerrainContact(outContact);
    }

    const ActorCapsule actor = CaptainCapsule();
    const int steps = std::clamp(
        static_cast<int>(std::ceil(distance / std::max(0.045f, actor.radius * 0.38f))),
        1,
        96);
    const XMFLOAT3 step{
        delta.x / static_cast<float>(steps),
        0.0f,
        delta.z / static_cast<float>(steps)};
    const float stepDistance = std::sqrt(step.x * step.x + step.z * step.z);

    for (int i = 0; i < steps; ++i)
    {
        const XMFLOAT3 previous = g_game.captainPosition;
        MoveSceneCapsuleHorizontal(g_game.captainPosition, step, actor);

        IslandSurfaceHit surface;
        if (!QueryWorldSwimmingTerrainSurface(g_game.captainPosition, surface))
        {
            continue;
        }

        const float penetration = surface.position.y - g_game.captainPosition.y;
        if (penetration <= kContactTolerance)
        {
            if (penetration > 0.0f)
            {
                g_game.captainPosition.y = surface.position.y;
            }
            continue;
        }

        // Follow an ordinary continuous seabed/shore slope in small physical
        // increments. A steep face removes the into-surface component instead,
        // so the swimmer slides along it rather than being lifted over it.
        const float maximumFollowRise =
            kContactTolerance +
            stepDistance * (surface.walkable ? 1.35f : 0.25f);
        if (penetration <= maximumFollowRise)
        {
            g_game.captainPosition.y = surface.position.y;
            continue;
        }

        g_game.captainPosition = previous;
        const float horizontalNormalLength = std::sqrt(
            surface.normal.x * surface.normal.x +
            surface.normal.z * surface.normal.z);
        if (horizontalNormalLength <= 0.0001f)
        {
            continue;
        }

        const XMFLOAT2 horizontalNormal{
            surface.normal.x / horizontalNormalLength,
            surface.normal.z / horizontalNormalLength};
        const float intoSurface =
            step.x * horizontalNormal.x +
            step.z * horizontalNormal.y;
        if (intoSurface >= -0.00001f)
        {
            continue;
        }

        const XMFLOAT3 tangentStep{
            step.x - horizontalNormal.x * intoSurface,
            0.0f,
            step.z - horizontalNormal.y * intoSurface};
        XMFLOAT3 tangentCandidate = previous;
        MoveSceneCapsuleHorizontal(tangentCandidate, tangentStep, actor);
        IslandSurfaceHit tangentSurface;
        if (QueryWorldSwimmingTerrainSurface(tangentCandidate, tangentSurface) &&
            tangentSurface.position.y > tangentCandidate.y + kContactTolerance)
        {
            continue;
        }
        g_game.captainPosition = tangentCandidate;
    }

    return ResolveWorldSwimmingTerrainContact(outContact);
}

bool MoveWorldSwimmingVertical(float deltaY, IslandSurfaceHit& outContact)
{
    g_game.captainPosition.y += deltaY;
    return ResolveWorldSwimmingTerrainContact(outContact);
}

bool TryStandFromSwimming(const IslandSurfaceHit& terrainContact)
{
    constexpr float kFootContactTolerance = 0.035f;
    constexpr float kHeadWaterClearance = 0.015f;
    if (!IsWorldSwimming() ||
        !terrainContact.hit ||
        !terrainContact.walkable ||
        std::abs(g_game.captainPosition.y - terrainContact.position.y) > kFootContactTolerance)
    {
        return false;
}

    const float headY = g_game.captainPosition.y + kCaptainEyeHeight;
    const float waterY = PlayerWaterSurfaceY(g_game.captainPosition);
    if (headY < waterY + kHeadWaterClearance)
    {
        return false;
    }

    const int islandIndex = ActiveWorldTerrainIslandAt(
        g_game.captainPosition,
        kCaptainCollisionRadius * 1.4f);
    if (!IsValidWorldIslandIndex(islandIndex))
    {
        return false;
    }
    if (IsWorldIslandLandingBlockedByStreaming(islandIndex)) return false;

    float groundY = terrainContact.position.y;
    if (!WorldIslandSurfaceSupportAt(
            g_game.captainPosition,
            kCaptainCollisionRadius,
            g_game.captainPosition.y + kFootContactTolerance,
            groundY) ||
        std::abs(g_game.captainPosition.y - groundY) > kFootContactTolerance)
    {
        return false;
}

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    const bool keepGrapple = g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting;
    island.visited = true;
    island.charted = true;
    g_game.mode = PlayerMode::IslandWalk;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = islandIndex;
    g_game.activeWorldIslandIndex = islandIndex;
    g_game.autoLoadedWorldIslandIndex = islandIndex;
    g_game.captainPosition.y = groundY;
    g_game.captainY = groundY;
    g_game.jumpVelocity = 0.0f;
    g_game.playerSwimAnimationBlend = 0.0f;
    if (!keepGrapple)
    {
        g_game.playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
        g_game.playerGrappleActive = false;
        g_game.playerGrappleFiring = false;
        g_game.playerGrappleRetracting = false;
        g_game.playerGrappleHoldRequired = false;
        g_game.playerGrapplePullsTarget = false;
    }
    PrepareWorldIslandInteractions(islandIndex);
    RebuildWorldIslandInteractionColliders(islandIndex);
    LogMessage(L"Ashore.");
    return true;
}

bool TryBoardShipViaLadder()
{
    if (!IsWorldSwimming() && !IsWorldIslandWalk())
    {
        return false;
    }
    if (g_game.playerClimbingShipLadder)
    {
        return true;
    }
    if (IsWorldSwimming())
    {
        const float surfaceY = PlayerWaterSurfaceY(g_game.captainPosition) + kSwimSurfaceOffset;
        if (g_game.captainPosition.y > surfaceY + 0.18f)
        {
            LogMessage(L"Reach the water before using the boarding ladder.");
            return false;
        }
    }
    return StartBoardShipViaLadder(true);
}

void SyncWorldWalkModeToSupport()
{
    if (g_game.scene != SceneKind::WorldMap ||
        !(g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::IslandWalk))
    {
        return;
    }

    if (PirateLeviathanRider::SyncSupport()) return;
    const float maxY = g_game.captainPosition.y + kWorldIslandMaxWalkStepUp;
    float supportY = kWorldIslandFallGroundY;
    int enemyDeck = -1;
    if ((NavalGangwaySupport(g_game.captainPosition, maxY, supportY) ||
        NavalEnemyDeckSupport(g_game.captainPosition, maxY, supportY, enemyDeck)) &&
        std::abs(g_game.captainPosition.y - supportY) <= 0.14f)
    {
        g_game.mode = PlayerMode::DeckWalk;
        g_game.captainY = g_game.captainPosition.y;
        UpdateNavalCaptainLocation();
        return;
    }
    if (WorldShipDeckSupportGroundY(g_game.captainPosition, CaptainCapsule(), maxY, supportY) &&
        std::abs(g_game.captainPosition.y - supportY) <= 0.12f)
    {
        if (g_game.mode != PlayerMode::DeckWalk)
        {
            CompleteWorldShipBoarding(g_game.captainPosition);
            LogMessage(L"Back aboard.");
        }
        g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
        g_game.captainY = g_game.captainPosition.y;
        return;
    }

    if (g_game.mode == PlayerMode::DeckWalk && TryStepFromWorldDeckToIsland())
    {
        return;
    }
    if (g_game.mode == PlayerMode::IslandWalk && TryStepFromIslandToWorldDeck())
    {
        return;
    }

    if (WorldIslandTerrainSupportGroundY(g_game.captainPosition, kCaptainCollisionRadius, maxY, supportY) &&
        std::abs(g_game.captainPosition.y - supportY) <= 0.12f)
    {
        const int islandIndex = ActiveWorldTerrainIslandAt(g_game.captainPosition, kCaptainCollisionRadius);
        if (IsValidWorldIslandIndex(islandIndex))
        {
            if (IsWorldIslandLandingBlockedByStreaming(islandIndex)) return;
            if (g_game.mode != PlayerMode::IslandWalk || g_game.activeWorldIslandIndex != islandIndex)
            {
                g_game.mode = PlayerMode::IslandWalk;
                g_game.shipArea = ShipArea::Deck;
                g_game.landedIslandIndex = islandIndex;
                g_game.activeWorldIslandIndex = islandIndex;
                PrepareWorldIslandInteractions(islandIndex);
                LogMessage(L"Ashore.");
            }
            g_game.captainY = g_game.captainPosition.y;
        }
    }
}

bool WorldCaptainHasStandingSupport(float tolerance)
{
    if (PirateLeviathanRider::Supported(tolerance)) return true;
    const float maxY = g_game.captainPosition.y + kWorldIslandMaxWalkStepUp;
    float supportY = kWorldIslandFallGroundY;
    int enemyDeck = -1;
    if ((NavalGangwaySupport(g_game.captainPosition, maxY, supportY) ||
        NavalEnemyDeckSupport(g_game.captainPosition, maxY, supportY, enemyDeck)) &&
        std::abs(g_game.captainPosition.y - supportY) <= tolerance) return true;
    if (WorldShipDeckSupportGroundY(
            g_game.captainPosition,
            CaptainCapsule(),
            maxY,
            supportY) &&
        std::abs(g_game.captainPosition.y - supportY) <= tolerance)
    {
        return true;
}
    if (WorldIslandTerrainSupportGroundY(
            g_game.captainPosition,
            kCaptainCollisionRadius,
            maxY,
            supportY) &&
        std::abs(g_game.captainPosition.y - supportY) <= tolerance)
    {
        return true;
}
    return SceneActorSupportGroundY(
               g_game.captainPosition,
               CaptainCapsule(),
               maxY,
               supportY) &&
        std::abs(g_game.captainPosition.y - supportY) <= tolerance;
}

bool ReconcileWorldCaptainModeWithEnvironment(const XMFLOAT3& previousPosition)
{
    if (g_game.scene != SceneKind::WorldMap)
    {
        return false;
    }

    // Hold only while core ground/support is unavailable. Visual building
    // uploads must not pull a grounded captain back onto the boat.
    if (HoldCaptainOutsidePendingTownDx11(previousPosition)) return true;

    if (g_game.mode != PlayerMode::IslandWalk)
    {
        g_game.landedIslandIndex = -1;
        g_game.activeWorldIslandIndex = -1;
    }
    if (g_game.mode == PlayerMode::ShipSteering ||
        g_game.playerClimbingShipLadder)
    {
        return false;
    }

    const PlayerMode modeBefore = g_game.mode;
    if (PirateLeviathanRider::TryLand(previousPosition, g_game.captainPosition)) return true;
    if (TryLandOnNavalEnemyDeck(previousPosition, g_game.captainPosition)) return true;
    if (IsWorldSwimming())
    {
        const bool fromGrapple =
            g_game.playerGrappleActive ||
            g_game.playerGrappleFiring ||
            g_game.playerGrappleRetracting;
        return TryResolveWorldShipDeckBoarding(
            previousPosition,
            g_game.captainPosition,
            fromGrapple);
    }

    if (g_game.mode != PlayerMode::DeckWalk &&
        g_game.mode != PlayerMode::IslandWalk)
    {
        return false;
    }

    // DeckWalk and IslandWalk also own their ordinary airborne phase. First
    // reconcile a real landing onto the other solid domain, then enter
    // Swimming only after all standing support is gone and the body physically
    // reaches the water band.
    SyncWorldWalkModeToSupport();
    if (WorldCaptainHasStandingSupport(0.14f))
    {
        return g_game.mode != modeBefore;
    }

    const float waterContactY =
        PlayerSwimDecisionWaterY(g_game.captainPosition) +
        kSwimSurfaceOffset + 0.03f;
    if (g_game.captainPosition.y <= waterContactY)
    {
        const bool preserveMotion =
            g_game.playerGrappleActive ||
            g_game.playerGrappleFiring ||
            g_game.playerGrappleRetracting;
        EnterWorldSwimming(g_game.captainPosition, preserveMotion);
        return true;
    }
    return g_game.mode != modeBefore;
}

float PlayerMomentumDamping(float dt)
{
    const bool grappleMomentum = g_game.playerGrappleMomentumTimer > 0.0f;
    if (grappleMomentum)
    {
        g_game.playerGrappleMomentumTimer = std::max(0.0f, g_game.playerGrappleMomentumTimer - dt);
    }
    const float damping = grappleMomentum ? 1.85f : 7.0f;
    return std::max(0.0f, 1.0f - dt * damping);
}

XMFLOAT2 MovePlanarVelocityTowards(
    const XMFLOAT2& current,
    const XMFLOAT2& target,
    float maxDelta)
{
    const float deltaX = target.x - current.x;
    const float deltaZ = target.y - current.y;
    const float distance = std::sqrt(deltaX * deltaX + deltaZ * deltaZ);
    if (distance <= maxDelta || distance <= 0.000001f)
    {
        return target;
    }

    const float scale = std::max(0.0f, maxDelta) / distance;
    return {
        current.x + deltaX * scale,
        current.y + deltaZ * scale};
}

float MoveYawTowards(float currentYaw, float targetYaw, float maxDelta)
{
    const float delta = WrapAngle(targetYaw - currentYaw);
    if (std::abs(delta) <= maxDelta)
    {
        return WrapAngle(targetYaw);
    }
    return WrapAngle(currentYaw + std::copysign(std::max(0.0f, maxDelta), delta));
}

float PlayerGroundTurnRate(bool running)
{
    float turnRate = running ? 10.47198f : 12.56637f; // 600/720 degrees per second.
    if (!HasPlayerMelee())
    {
        return turnRate * 1.10f;
    }

    const WeaponFamily family = MeleeWeaponFamily(
        Item(g_game.playerEquipment.melee),
        true);
    switch (family)
    {
    case WeaponFamily::LightBlade: return turnRate * 1.20f;
    case WeaponFamily::Heavy: return turnRate * 0.72f;
    case WeaponFamily::Long: return turnRate * 0.85f;
    case WeaponFamily::Unarmed: return turnRate * 1.10f;
    default: return turnRate;
    }
}

void UpdatePlayerGroundFacing(float dt, bool running, bool aimLocked)
{
    PlayerMovementDebugState& debug = g_game.playerMovementDebug;
    debug.turnRateDegrees = 0.0f;

    if (aimLocked || g_game.playerGuardActive)
    {
        g_game.desiredFacingYaw = g_game.camera.yaw;
        g_game.captainYaw = g_game.camera.yaw;
    }
    else if (!g_game.playerMeleeActive && !g_game.playerExecutionActive)
    {
        const float speedSq =
            g_game.playerPlanarVelocity.x * g_game.playerPlanarVelocity.x +
            g_game.playerPlanarVelocity.y * g_game.playerPlanarVelocity.y;
        if (speedSq > 0.0025f)
        {
            g_game.desiredFacingYaw = std::atan2(
                g_game.playerPlanarVelocity.x,
                g_game.playerPlanarVelocity.y);
            const float turnRate = PlayerGroundTurnRate(running);
            debug.turnRateDegrees = turnRate * 57.29578f;
            g_game.captainYaw = g_game.debugPlayerFacingSmoothingEnabled
                ? MoveYawTowards(g_game.captainYaw, g_game.desiredFacingYaw, turnRate * dt)
                : g_game.desiredFacingYaw;
        }
    }

    debug.desiredFacingYaw = g_game.desiredFacingYaw;
    debug.facingErrorDegrees =
        WrapAngle(g_game.desiredFacingYaw - g_game.captainYaw) * 57.29578f;
}

void UpdatePlayerMovementLean(
    float dt,
    const XMFLOAT2& previousVelocity,
    float controlledSpeed,
    bool movementAllowed)
{
    float targetPitch = 0.0f;
    float targetRoll = 0.0f;
    if (g_game.debugPlayerMovementLeanEnabled &&
        movementAllowed &&
        controlledSpeed > 0.05f)
    {
        const float safeDt = std::max(dt, 0.000001f);
        const XMFLOAT2 acceleration{
            (g_game.playerPlanarVelocity.x - previousVelocity.x) / safeDt,
            (g_game.playerPlanarVelocity.y - previousVelocity.y) / safeDt};
        const XMFLOAT3 forward = ShipForward(g_game.captainYaw);
        const XMFLOAT3 right = ShipRight(g_game.captainYaw);
        const float forwardAcceleration =
            acceleration.x * forward.x + acceleration.y * forward.z;
        const float lateralAcceleration =
            acceleration.x * right.x + acceleration.y * right.z;
        const float speed01 = Clamp01(controlledSpeed / 5.8f);
        targetPitch = std::clamp(
            -0.018f * speed01 -
                0.040f * std::clamp(forwardAcceleration / 18.0f, -1.0f, 1.0f),
            -0.070f,
            0.070f);
        targetRoll = std::clamp(
            -0.085f * std::clamp(lateralAcceleration / 18.0f, -1.0f, 1.0f),
            -0.090f,
            0.090f);
    }

    const float response = movementAllowed && controlledSpeed > 0.05f ? 10.0f : 7.0f;
    const float blend = 1.0f - std::exp(-std::max(0.0f, dt) * response);
    g_game.playerMovementLeanPitch +=
        (targetPitch - g_game.playerMovementLeanPitch) * blend;
    g_game.playerMovementLeanRoll +=
        (targetRoll - g_game.playerMovementLeanRoll) * blend;
    if (std::abs(g_game.playerMovementLeanPitch) < 0.0001f)
    {
        g_game.playerMovementLeanPitch = 0.0f;
    }
    if (std::abs(g_game.playerMovementLeanRoll) < 0.0001f)
    {
        g_game.playerMovementLeanRoll = 0.0f;
    }

    g_game.playerMovementDebug.leanPitchDegrees =
        g_game.playerMovementLeanPitch * 57.29578f;
    g_game.playerMovementDebug.leanRollDegrees =
        g_game.playerMovementLeanRoll * 57.29578f;
}

void StopPlayerPlanarMovement()
{
    g_game.playerPlanarVelocity = {0.0f, 0.0f};
}

void StopNegligiblePlayerMomentum()
{
    const float horizontalSpeedSq =
        g_game.playerKnockbackVelocity.x * g_game.playerKnockbackVelocity.x +
        g_game.playerKnockbackVelocity.z * g_game.playerKnockbackVelocity.z;
    if (horizontalSpeedSq < 0.0004f)
    {
        g_game.playerKnockbackVelocity.x = 0.0f;
        g_game.playerKnockbackVelocity.z = 0.0f;
    }
}

void UpdateSwimming(float dt, float moveForward, float moveRight, const XMFLOAT3& worldMove, bool broken)
{
    // The grapple movement owner handles buoyancy/collisions until release.
    if (g_game.playerGrappleActive) return;

    if (UpdateBoardShipViaLadder(dt))
    {
        return;
    }

    if (broken)
    {
        moveForward = 0.0f;
        moveRight = 0.0f;
    }

    const float inputLength = std::sqrt(moveForward * moveForward + moveRight * moveRight);
    const float swimWeightScale = std::max(0.35f, PlayerEncumbranceMoveScale());
    g_game.playerMoving = inputLength > 0.001f;
    const bool wantsFastSwim = !broken && g_game.playerMoving &&
        IsWorldSurfaceFloating() && g_game.keys[VK_SHIFT];
    float fastSwimFraction = 0.0f;
    if (wantsFastSwim && dt > 0.0f)
    {
        const float fastSwimCost = dt * kFastSwimStaminaCostPerSecond *
            PlayerEncumbranceStaminaCostScale();
        // Use only the part of this frame the remaining stamina can pay for.
        fastSwimFraction = g_game.playerStaminaPotionTimer > 0.0f
            ? 1.0f : Clamp01(g_game.stamina / fastSwimCost);
        if (fastSwimFraction > 0.0f)
            SpendPlayerStamina(fastSwimCost * fastSwimFraction);
        else
            g_game.playerStaminaWarningTimer = std::max(g_game.playerStaminaWarningTimer, 0.20f);
    }
    const float swimSpeed = (broken ? kSwimMoveSpeed * 0.55f : kSwimMoveSpeed) *
        swimWeightScale * PlayerHungerMoveScale() *
        (1.0f + (kFastSwimSpeedMultiplier - 1.0f) * fastSwimFraction);
    g_game.playerMovementDebug.desiredSpeed = g_game.playerMoving ? swimSpeed : 0.0f;
    g_game.playerMovementDebug.running = fastSwimFraction > 0.0f;
    const float swimBlendTarget = g_game.playerMoving && IsWorldSwimmingInWater() ? 1.0f : 0.0f;
    g_game.playerSwimAnimationBlend +=
        (swimBlendTarget - g_game.playerSwimAnimationBlend) *
        (1.0f - std::exp(-dt * 7.5f));
    if (g_game.playerMoving)
    {
        g_game.playerMoveAnim += dt * swimSpeed * 4.2f;
        g_game.captainYaw = g_game.camera.yaw;
    }

    RefreshWorldMovementCollision(
        HasLoadedWorldIslandInteractions() ? g_loadedWorldIslandInteractions : -1);
    if (TryResolveWorldShipDeckBoarding(
            g_game.captainPosition,
            g_game.captainPosition,
            false))
    {
        return;
    }

    const XMFLOAT2 current = OceanCurrentAt(GameClockSeconds());
    const XMFLOAT3 swimHorizontalDelta{
        (broken ? 0.0f : worldMove.x * swimSpeed * dt) + current.x * dt * 0.16f + g_game.playerKnockbackVelocity.x * dt,
        0.0f,
        (broken ? 0.0f : worldMove.z * swimSpeed * dt) + current.y * dt * 0.16f + g_game.playerKnockbackVelocity.z * dt};
    IslandSurfaceHit terrainContact;
    const XMFLOAT3 positionBeforeHorizontalMove = g_game.captainPosition;
    MoveWorldSwimmingHorizontal(swimHorizontalDelta, terrainContact);
    PirateLeviathanRider::ResolveMotion(positionBeforeHorizontalMove, g_game.captainPosition);
    if (TryResolveWorldShipDeckBoarding(
            positionBeforeHorizontalMove,
            g_game.captainPosition,
            false))
    {
        return;
    }
    const float swimMomentumDamping = PlayerMomentumDamping(dt);
    g_game.playerKnockbackVelocity.x *= swimMomentumDamping;
    g_game.playerKnockbackVelocity.z *= swimMomentumDamping;
    StopNegligiblePlayerMomentum();

    const float waterY = PlayerWaterSurfaceY(g_game.captainPosition);
    const float surfaceY = waterY + kSwimSurfaceOffset;
    if (TryStandFromSwimming(terrainContact))
    {
        return;
    }
    if (g_game.captainPosition.y > surfaceY + 0.03f &&
        (g_game.jumpVelocity != 0.0f || g_game.captainPosition.y > surfaceY + 0.35f))
    {
        // A swimmer can be pulled above the surface by grapple momentum. Keep
        // real airborne motion here; presentation uses IsWorldSwimmingInWater,
        // and the shared environment reconciler transfers ownership as soon as
        // the body reaches a solid ship/island domain.
        g_game.jumpVelocity -= 14.0f * dt;
        const XMFLOAT3 positionBeforeVerticalMove = g_game.captainPosition;
        // Water contact arrests downward travel through the same collision sweep.
        const float fallingDelta = g_game.jumpVelocity * dt;
        const float waterContactDelta = g_game.jumpVelocity < 0.0f
            ? std::max(fallingDelta, surfaceY - g_game.captainPosition.y)
            : fallingDelta;
        MoveWorldSwimmingVertical(waterContactDelta, terrainContact);
        if (PirateLeviathanRider::TryLand(positionBeforeVerticalMove, g_game.captainPosition)) return;
        PirateLeviathanRider::ResolveMotion(positionBeforeVerticalMove, g_game.captainPosition);
        if (TryResolveWorldShipDeckBoarding(
                positionBeforeVerticalMove,
                g_game.captainPosition,
                false))
        {
            return;
        }
        ResolveSceneCollisions(g_game.captainPosition, CaptainCapsule());
        ResolveWorldSwimmingTerrainContact(terrainContact);
        g_game.captainY = g_game.captainPosition.y;
        TryStandFromSwimming(terrainContact);
        return;
    }

    float desiredY = g_game.captainPosition.y;
    // Return to the surface continuously, including submerged collision or
    // grapple positions; swimming input never commands downward motion.
    desiredY += std::clamp(surfaceY - desiredY,
        -kSwimVerticalSpeed * dt, kSwimSurfaceRiseSpeed * dt);

    const XMFLOAT3 positionBeforeVerticalMove = g_game.captainPosition;
    MoveWorldSwimmingVertical(desiredY - g_game.captainPosition.y, terrainContact);
    PirateLeviathanRider::ResolveMotion(positionBeforeVerticalMove, g_game.captainPosition);
    if (TryResolveWorldShipDeckBoarding(
            positionBeforeVerticalMove,
            g_game.captainPosition,
            false))
    {
        return;
    }
    g_game.jumpVelocity = 0.0f;

    ResolveSceneCollisions(g_game.captainPosition, CaptainCapsule());
    ResolveWorldSwimmingTerrainContact(terrainContact);
    g_game.captainY = g_game.captainPosition.y;
    TryStandFromSwimming(terrainContact);
}


void UpdateIslandSafeGround(float dt)
{
    SafeGroundState& safe = g_game.islandSafeGround;
    if (!IsWorldIslandWalk())
    {
        safe.valid = false;
        safe.stableTime = 0.0f;
        safe.age = 0.0f;
        safe.unsupportedTime = 0.0f;
        return;
    }

    safe.age += dt;
    const bool protectedMovement =
        g_game.jumpVelocity != 0.0f ||
        g_game.playerDodgeActive ||
        g_game.playerGrappleActive ||
        g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting ||
        g_game.playerClimbingShipLadder;

    float groundY = kWorldIslandFallGroundY;
    const bool foundGround = WorldIslandSurfaceSupportAt(
        g_game.captainPosition,
        kCaptainCollisionRadius,
        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
        groundY);
    const CharacterSupportState support = QueryCharacterSupportDiagnostics(
        g_game.captainPosition,
        kCaptainCollisionRadius,
        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp);
    const bool stableSupport =
        !protectedMovement &&
        foundGround &&
        std::abs(g_game.captainPosition.y - groundY) <= 0.08f &&
        support.centerSupported &&
        support.supportCoverage >= 0.60f &&
        support.heightSpread <= kWorldIslandMaxFootHeightDelta &&
        !support.steep;

    if (stableSupport)
    {
        safe.stableTime += dt;
        safe.unsupportedTime = 0.0f;
        if (safe.stableTime >= 0.20f)
        {
            safe.valid = true;
            safe.position = {g_game.captainPosition.x, groundY + 0.02f, g_game.captainPosition.z};
            safe.surfaceId = support.primaryHit.surfaceId;
            safe.age = 0.0f;
            safe.lastRecoveryReason = 0;
        }
        return;
    }

    safe.stableTime = 0.0f;
    if (!foundGround && !protectedMovement)
    {
        safe.unsupportedTime += dt;
    }
    else
    {
        safe.unsupportedTime = 0.0f;
    }

    if (!g_game.debugIslandSafeRecoveryEnabled || !safe.valid || protectedMovement)
    {
        return;
    }

    const float waterY = PlayerSwimDecisionWaterY(g_game.captainPosition);
    const bool belowRuntimeBound = g_game.captainPosition.y < kWorldIslandFallGroundY - 1.25f;
    const bool invalidBelowWaterWalk =
        safe.unsupportedTime >= 0.35f &&
        g_game.captainPosition.y < waterY - 0.85f;
    if (!belowRuntimeBound && !invalidBelowWaterWalk)
    {
        return;
    }

    const int reason = belowRuntimeBound ? 1 : 2;
    const XMFLOAT3 fallPosition = g_game.captainPosition;
    EnterWorldSwimming(fallPosition, false);
    safe.unsupportedTime = 0.0f;
    safe.stableTime = 0.0f;
    safe.age = 0.0f;
    safe.lastRecoveryReason = reason;
    ++safe.recoveryCount;
    LogMessage(reason == 1 ? L"Fell below the island into open water." : L"Entered deep water.");
}

struct PlayerMovementDebugFrame
{
    XMFLOAT3 startPosition{};
    float dt = 0.0f;
    float previousSpeed = 0.0f;

    explicit PlayerMovementDebugFrame(float frameDt)
        : startPosition(g_game.captainPosition),
          dt(std::max(0.0f, frameDt)),
          previousSpeed(g_game.playerMovementDebug.actualSpeed)
    {
        PlayerMovementDebugState& debug = g_game.playerMovementDebug;
        debug.rawInput = {
            (g_game.keys['D'] ? 1.0f : 0.0f) - (g_game.keys['A'] ? 1.0f : 0.0f),
            (g_game.keys['W'] ? 1.0f : 0.0f) - (g_game.keys['S'] ? 1.0f : 0.0f)};
        debug.desiredDirection = {0.0f, 0.0f};
        debug.desiredSpeed = 0.0f;
        debug.running = false;
        debug.slopeProjected = false;
        debug.slopeHorizontalScale = 1.0f;
        debug.stepAttempted = false;
        debug.steppedUp = false;
        debug.stepHeight = 0.0f;
        debug.stepForwardDistance = 0.0f;
        debug.frameDt = dt;
    }

    ~PlayerMovementDebugFrame()
    {
        PlayerMovementDebugState& debug = g_game.playerMovementDebug;
        const float safeDt = std::max(dt, 0.000001f);
        debug.actualPlanarVelocity = {
            (g_game.captainPosition.x - startPosition.x) / safeDt,
            (g_game.captainPosition.z - startPosition.z) / safeDt};
        debug.actualSpeed = std::sqrt(
            debug.actualPlanarVelocity.x * debug.actualPlanarVelocity.x +
            debug.actualPlanarVelocity.y * debug.actualPlanarVelocity.y);
        const float speedDelta = (debug.actualSpeed - previousSpeed) / safeDt;
        debug.acceleration = std::max(0.0f, speedDelta);
        debug.deceleration = std::max(0.0f, -speedDelta);

        if (g_game.playerGrappleActive ||
            g_game.playerGrappleFiring ||
            g_game.playerGrappleRetracting)
        {
            debug.mode = PlayerMovementDebugMode::Grapple;
        }
        else if (g_game.playerDodgeActive)
        {
            debug.mode = PlayerMovementDebugMode::Dodge;
        }
        else if (g_game.playerClimbingShipLadder)
        {
            debug.mode = PlayerMovementDebugMode::Ladder;
        }
        else if (g_game.mode == PlayerMode::Swimming)
        {
            debug.mode = PlayerMovementDebugMode::Swimming;
        }
        else if (g_game.mode == PlayerMode::DeckWalk)
        {
            debug.mode = PlayerMovementDebugMode::Deck;
        }
        else
        {
            debug.mode = PlayerMovementDebugMode::Ground;
        }

        debug.movingDeck =
            debug.mode == PlayerMovementDebugMode::Deck &&
            g_game.scene == SceneKind::WorldMap;
        if (!g_game.debugPanelOpen)
        {
            return;
        }
        if (debug.mode == PlayerMovementDebugMode::Swimming ||
            debug.mode == PlayerMovementDebugMode::Ladder ||
            debug.mode == PlayerMovementDebugMode::Grapple)
        {
            debug.grounded = false;
            debug.surfaceId = 0;
            debug.groundNormal = {0.0f, 1.0f, 0.0f};
            debug.groundSlopeDegrees = 0.0f;
            debug.supportCoverage = 0.0f;
            return;
        }

        const CharacterSupportState support = QueryCharacterSupportDiagnostics(
            g_game.captainPosition,
            kCaptainCollisionRadius,
            g_game.captainPosition.y + kWorldIslandMaxWalkStepUp);
        debug.grounded = support.supported && g_game.jumpVelocity == 0.0f;
        debug.surfaceId = support.primaryHit.surfaceId;
        debug.groundNormal = support.averagedNormal;
        debug.groundSlopeDegrees = support.averagedSlopeDegrees;
        debug.supportCoverage = support.supportCoverage;
    }
};

void ProjectPlayerMoveOntoWalkableSlope(XMFLOAT3& worldMove)
{
    PlayerMovementDebugState& debug = g_game.playerMovementDebug;
    if (!g_game.debugPlayerSlopeProjectionEnabled ||
        !IsWorldIslandWalk() ||
        g_game.jumpVelocity != 0.0f)
    {
        return;
    }

    const float inputLength = std::sqrt(
        worldMove.x * worldMove.x +
        worldMove.z * worldMove.z);
    if (inputLength <= 0.001f)
    {
        return;
    }

    const CharacterSupportState support = QueryCharacterSupportDiagnostics(
        g_game.captainPosition,
        kCaptainCollisionRadius,
        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
        g_game.islandSupportContinuity.valid
            ? g_game.islandSupportContinuity.surfaceId
            : 0);
    if (!support.supported ||
        !support.primaryHit.walkable ||
        support.supportCoverage < 0.60f ||
        support.averagedSlopeDegrees < 1.0f)
    {
        return;
    }

    const XMFLOAT3& normal = support.averagedNormal;
    const float alongNormal =
        worldMove.x * normal.x +
        worldMove.z * normal.z;
    XMFLOAT3 projected{
        worldMove.x - normal.x * alongNormal,
        -normal.y * alongNormal,
        worldMove.z - normal.z * alongNormal};
    const float projectedLength = std::sqrt(
        projected.x * projected.x +
        projected.y * projected.y +
        projected.z * projected.z);
    if (projectedLength <= 0.001f)
    {
        return;
    }

    projected.x /= projectedLength;
    projected.z /= projectedLength;
    const float horizontalLength = std::sqrt(
        projected.x * projected.x +
        projected.z * projected.z);
    if (horizontalLength > 1.0f)
    {
        projected.x /= horizontalLength;
        projected.z /= horizontalLength;
    }
    worldMove.x = projected.x;
    worldMove.z = projected.z;
    debug.slopeProjected = true;
    debug.slopeHorizontalScale = std::min(1.0f, horizontalLength);
}

bool PlayerCapsuleHasStepClearanceAt(const XMFLOAT3& position)
{
    const ActorCapsule actor = CaptainCapsule();
    const float actorBottom = position.y;
    const float actorTop = position.y + actor.height;
    for (size_t colliderIndex = 0; colliderIndex < SceneColliderCount(); ++colliderIndex)
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        if (collider.trigger ||
            !collider.blocksActors ||
            !IsSceneColliderActive(collider) ||
            !SceneColliderContainsXZ(collider, position, actor.radius))
        {
            continue;
        }
        if (!collider.heightLimited)
        {
            return false;
        }
        const float colliderBottom = collider.centerY - collider.halfY;
        const float colliderTop = collider.centerY + collider.halfY;
        if (actorTop <= colliderBottom + 0.01f ||
            actorBottom >= colliderTop - 0.02f)
        {
            continue;
        }
        return false;
    }
    return true;
}

bool MoveCaptainCapsuleHorizontalWithStep(const XMFLOAT3& delta, bool allowStepUp)
{
    const XMFLOAT3 start = g_game.captainPosition;
    MoveCaptainCapsuleHorizontal(delta);
    if (!allowStepUp ||
        !g_game.debugPlayerStepUpEnabled ||
        !IsWorldIslandWalk() ||
        g_game.jumpVelocity != 0.0f)
    {
        return false;
    }

    const float requestedDistance = std::sqrt(delta.x * delta.x + delta.z * delta.z);
    if (requestedDistance <= 0.0005f)
    {
        return false;
    }
    const XMFLOAT3 direction{
        delta.x / requestedDistance,
        0.0f,
        delta.z / requestedDistance};
    const float normalForwardProgress =
        (g_game.captainPosition.x - start.x) * direction.x +
        (g_game.captainPosition.z - start.z) * direction.z;
    if (normalForwardProgress >= requestedDistance * 0.72f)
    {
        return false;
    }

    PlayerMovementDebugState& debug = g_game.playerMovementDebug;
    debug.stepAttempted = true;

    const float probeDistance =
        requestedDistance +
        kCaptainCollisionRadius +
        0.035f;
    XMFLOAT3 candidate{
        start.x + direction.x * probeDistance,
        start.y,
        start.z + direction.z * probeDistance};
    const CharacterSupportState proposedSupport = QueryCharacterSupportDiagnostics(
        candidate,
        kCaptainCollisionRadius,
        start.y + kWorldIslandMaxWalkStepUp + 0.01f);
    const float stepHeight = proposedSupport.resolvedGroundY - start.y;
    if (!proposedSupport.supported ||
        !proposedSupport.primaryHit.walkable ||
        proposedSupport.supportCoverage < 0.80f ||
        stepHeight < 0.08f ||
        stepHeight > kWorldIslandMaxWalkStepUp)
    {
        return false;
    }

    candidate.y = proposedSupport.resolvedGroundY;
    if (!PlayerCapsuleHasStepClearanceAt(candidate))
    {
        return false;
    }

    XMFLOAT3 resolvedCandidate = candidate;
    ResolveSceneCollisions(resolvedCandidate, CaptainCapsule());
    if (Length2D(resolvedCandidate, candidate) > 0.025f)
    {
        return false;
    }
    const CharacterSupportState confirmedSupport = QueryCharacterSupportDiagnostics(
        resolvedCandidate,
        kCaptainCollisionRadius,
        resolvedCandidate.y + 0.03f);
    if (!confirmedSupport.supported ||
        confirmedSupport.supportCoverage < 0.80f ||
        confirmedSupport.primaryHit.surfaceId != proposedSupport.primaryHit.surfaceId ||
        std::abs(confirmedSupport.resolvedGroundY - proposedSupport.resolvedGroundY) > 0.025f)
    {
        return false;
}

    g_game.captainPosition = resolvedCandidate;
    g_game.captainY = confirmedSupport.resolvedGroundY;
    g_game.captainPosition.y = g_game.captainY;
    debug.steppedUp = true;
    debug.stepHeight = stepHeight;
    debug.stepForwardDistance = probeDistance;
    return true;
}

void ApplyPlayerLandingFeedback(float impactSpeed)
{
    g_game.playerLastLandingImpactSpeed = std::max(0.0f, impactSpeed);
    g_game.playerLandingDisplayTimer = 0.65f;
    g_game.playerJumpAnimationActive = false;
    g_game.playerJumpAnimationTimer = 0.0f;

    if (!g_game.debugPlayerLandingFeedbackEnabled)
    {
        g_game.playerLandingKind = 1;
        g_game.playerLandAnimationDuration = 0.28f;
        g_game.playerLandAnimationTimer = g_game.playerLandAnimationDuration;
        return;
    }

    if (impactSpeed < 6.20f)
    {
        g_game.playerLandingKind = 1;
        g_game.playerLandAnimationDuration = 0.20f;
    }
    else if (impactSpeed < 9.00f)
    {
        g_game.playerLandingKind = 2;
        g_game.playerLandAnimationDuration = 0.30f;
        g_game.playerPlanarVelocity.x *= 0.72f;
        g_game.playerPlanarVelocity.y *= 0.72f;
    }
    else
    {
        g_game.playerLandingKind = 3;
        g_game.playerLandAnimationDuration = 0.44f;
        g_game.playerPlanarVelocity.x *= 0.38f;
        g_game.playerPlanarVelocity.y *= 0.38f;
        g_game.playerControlLockTimer = std::max(
            g_game.playerControlLockTimer,
            0.18f);
        TriggerCameraImpulse(CameraImpulseKind::Landing, 0.055f, 58.0f, 0.18f);
    }
    g_game.playerLandAnimationTimer = g_game.playerLandAnimationDuration;
}

void UpdatePlayerAirborneLandingState(float dt, bool grounded)
{
    if (!grounded)
    {
        g_game.playerAirborneTimer += std::max(0.0f, dt);
        g_game.playerPeakFallSpeed = std::max(
            g_game.playerPeakFallSpeed,
            std::max(0.0f, -g_game.jumpVelocity));
        if (g_game.playerAirborneTimer >= 0.03f ||
            std::abs(g_game.jumpVelocity) >= 0.65f)
        {
            g_game.playerWasAirborne = true;
        }
        return;
    }

    if (g_game.playerWasAirborne &&
        (g_game.debugPlayerLandingFeedbackEnabled ||
         g_game.playerJumpAnimationActive))
    {
        ApplyPlayerLandingFeedback(g_game.playerPeakFallSpeed);
    }
    g_game.playerWasAirborne = false;
    g_game.playerAirborneTimer = 0.0f;
    g_game.playerPeakFallSpeed = 0.0f;
}

void UpdateWalking(float dt)
{
    if (dt <= 0.0f)
    {
        // A local hit stop holds the player's current pose and input queues.
        // The world update still runs with its normal dt.
        StopPlayerPlanarMovement();
        g_game.playerMoving = false;
        return;
    }
    // WM_KEYUP can be lost when focus changes, the debug panel opens, or the
    // executable is relaunched while a movement key is held. Reconcile the
    // four continuous movement keys with their physical state so a stale key
    // cannot make the captain drift forever after landing on an island.
    for (const int movementKey : {'W', 'A', 'S', 'D'})
    {
        g_game.keys[movementKey] = !PlayerCannonActive() &&
            (PiratePrologue::Active() && PiratePrologue::Review()
                ? PiratePrologue::story.reviewWalk[movementKey] : IsGameplayPhysicalKeyDown(movementKey));
    }
    if (g_townGameplayTestActive && g_townGameplayTestAutoWalk &&
        !g_game.pauseMenuOpen && GetForegroundWindow() == g_renderer.hwnd) g_game.keys['W'] = true;
    PlayerMovementDebugFrame movementDebugFrame(dt);
    g_game.playerJumpAssistDisplayTimer = std::max(
        0.0f,
        g_game.playerJumpAssistDisplayTimer - dt);
    g_game.playerLandingDisplayTimer = std::max(
        0.0f,
        g_game.playerLandingDisplayTimer - dt);
    if (g_game.playerLandingDisplayTimer <= 0.0f)
    {
        g_game.playerLandingKind = 0;
    }
    if (g_game.playerJumpAssistDisplayTimer <= 0.0f)
    {
        g_game.playerJumpAssistKind = 0;
    }
    if (g_game.debugPlayerJumpForgivenessEnabled)
    {
        g_game.playerJumpBufferTimer = std::max(
            0.0f,
            g_game.playerJumpBufferTimer - dt);
        g_game.playerCoyoteTimer = std::max(
            0.0f,
            g_game.playerCoyoteTimer - dt);
    }
    else
    {
        g_game.playerJumpBufferTimer = 0.0f;
        g_game.playerCoyoteTimer = 0.0f;
    }
    if (g_game.mode == PlayerMode::Swimming ||
        g_game.playerClimbingShipLadder || g_game.townLadder.active ||
        g_game.playerDodgeActive ||
        g_game.playerGrappleActive ||
        g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting)
    {
        g_game.playerWasAirborne = false;
        g_game.playerAirborneTimer = 0.0f;
        g_game.playerPeakFallSpeed = 0.0f;
    }
    g_game.playerMovementDebug.rawInput = {
        (g_game.keys['D'] ? 1.0f : 0.0f) - (g_game.keys['A'] ? 1.0f : 0.0f),
        (g_game.keys['W'] ? 1.0f : 0.0f) - (g_game.keys['S'] ? 1.0f : 0.0f)};
    g_game.playerControlLockTimer = std::max(0.0f, g_game.playerControlLockTimer - dt);
    g_game.playerSlowTimer = std::max(0.0f, g_game.playerSlowTimer - dt);
    g_game.playerStaminaWarningTimer = std::max(0.0f, g_game.playerStaminaWarningTimer - dt);
    g_game.playerLandAnimationTimer = std::max(0.0f, g_game.playerLandAnimationTimer - dt);
    if (g_game.playerJumpAnimationActive)
    {
        g_game.playerJumpAnimationTimer += dt;
    }
    g_game.playerHitReactionTimer = std::max(0.0f, g_game.playerHitReactionTimer - dt);
    g_game.playerDamageFeedbackTimer = std::max(0.0f, g_game.playerDamageFeedbackTimer - dt);
    if (g_game.playerDamageFeedbackTimer <= 0.0f)
    {
        g_game.playerDamageFeedbackStrength = 0.0f;
    }
    if (g_game.playerHealth <= 0)
    {
        g_game.playerDeathAnimTimer += dt;
    }
    else
    {
        g_game.playerDeathAnimTimer = 0.0f;
    }
    if (g_game.townLadder.active)
    {
        UpdateTownCellarLadder(dt);
        return;
    }
    g_game.playerDodgeCooldown = std::max(0.0f, g_game.playerDodgeCooldown - dt);
    g_game.playerDodgeInvulnerableTimer = std::max(0.0f, g_game.playerDodgeInvulnerableTimer - dt);
    g_game.playerDodgeCounterWindowTimer = std::max(0.0f, g_game.playerDodgeCounterWindowTimer - dt);
    g_game.playerParryWindowTimer = std::max(0.0f, g_game.playerParryWindowTimer - dt);
    g_game.playerGuardBreakTimer = std::max(0.0f, g_game.playerGuardBreakTimer - dt);
    g_game.playerGuardImpactTimer = std::max(0.0f, g_game.playerGuardImpactTimer - dt);
    g_game.playerParryRecoilTimer = std::max(0.0f, g_game.playerParryRecoilTimer - dt);
    if (g_game.playerDodgeInputBufferTimer > 0.0f)
    {
        g_game.playerDodgeInputBufferTimer = std::max(0.0f, g_game.playerDodgeInputBufferTimer - dt);
        if (g_game.playerDodgeInputBufferTimer > 0.0f)
        {
            TryPlayerDodge();
        }
    }
    if (g_game.playerGuardInputBufferTimer > 0.0f)
    {
        g_game.playerGuardInputBufferTimer = std::max(0.0f, g_game.playerGuardInputBufferTimer - dt);
        if (!g_game.playerSpecialHeld)
        {
            g_game.playerGuardInputBufferTimer = 0.0f;
        }
        else if (g_game.playerGuardInputBufferTimer > 0.0f)
        {
            BeginPlayerGuard();
        }
    }
    if (g_game.playerAttackInputBufferTimer > 0.0f)
    {
        g_game.playerAttackInputBufferTimer = std::max(0.0f, g_game.playerAttackInputBufferTimer - dt);
        if (!IsWalkMode() || PlayerWaterBlocksWeapons() || g_game.playerHealth <= 0)
        {
            g_game.playerAttackInputBufferTimer = 0.0f;
        }
        else if (g_game.playerAttackInputBufferTimer > 0.0f &&
            g_game.playerControlLockTimer <= 0.0f && g_game.playerMeleeCooldown <= 0.0f &&
            !g_game.playerDodgeActive && !g_game.playerItemUseActive)
        {
            g_game.playerAttackInputBufferTimer = 0.0f;
            TryPlayerMelee();
        }
    }
    if (g_game.playerItemUseActive)
    {
        g_game.playerRangedAiming = false;
        g_game.playerGuardActive = false;
        g_game.playerAttackInputBufferTimer = 0.0f;
        g_game.playerDodgeInputBufferTimer = 0.0f;
        g_game.playerGuardInputBufferTimer = 0.0f;
        g_game.playerRangedAimBlend += (0.0f - g_game.playerRangedAimBlend) * (1.0f - std::exp(-dt * 15.0f));
    }
    const float guardBlendTarget = g_game.playerGuardActive ? 1.0f : 0.0f;
    const float guardBlendSpeed = g_game.playerGuardActive ? 18.0f : 12.0f;
    g_game.playerGuardBlend += (guardBlendTarget - g_game.playerGuardBlend) * (1.0f - std::exp(-dt * guardBlendSpeed));
    const bool canAimRanged = g_game.playerRangedAiming && HasPlayerRanged() && !g_game.playerDodgeActive && g_game.playerHealth > 0;
    const float aimTarget = canAimRanged ? 1.0f : 0.0f;
    g_game.playerRangedAimBlend += (aimTarget - g_game.playerRangedAimBlend) * (1.0f - std::exp(-dt * 15.0f));
    g_game.playerRangedRecoil = std::max(0.0f, g_game.playerRangedRecoil - dt * 5.8f);
    if (!canAimRanged)
    {
        g_game.playerRangedAiming = false;
        g_game.playerBowCharging = false;
        g_game.playerBowCharge = 0.0f;
        g_game.playerBowExplosiveCharging = false;
    }
    else
    {
        const bool drawingBow = g_game.playerBowCharging &&
            RangedFamily(Item(g_game.playerEquipment.ranged)) == RangedWeaponFamily::Bow;
        if (drawingBow)
        {
            SpendPlayerStamina(dt * 0.10f * PlayerEncumbranceStaminaCostScale() * kPlayerAttackStaminaCostScale);
            if (g_game.stamina <= 0.0f)
            {
                g_game.playerRangedAiming = false;
                g_game.playerBowCharging = false;
                g_game.playerBowCharge = 0.0f;
                g_game.playerBowExplosiveCharging = false;
            }
        }
        g_game.captainYaw = g_game.camera.yaw;
        if (drawingBow && g_game.playerBowCharging)
        {
            g_game.playerBowCharge = std::min(
                1.0f,
                g_game.playerBowCharge + dt * PlayerAttackSpeedMultiplier() / 1.05f);
        }
    }
    if (g_game.playerGuardActive)
    {
        g_game.captainYaw = g_game.camera.yaw;
    }

    if (PlayerCannonActive())
    {
        StopPlayerPlanarMovement();
        g_game.playerMoving = false;
        return;
    }

    if (g_game.playerDodgeActive)
    {
        StopPlayerPlanarMovement();
        if (IsWorldDeckWalk())
        {
            // The dodge branch returns before the normal world-deck rebuild
            // below. Keep moving-ship collision current for every roll frame.
            RefreshWorldMovementCollision(g_game.autoLoadedWorldIslandIndex);
        }

        g_game.playerDodgeTimer += dt;
        const float t = Clamp01(g_game.playerDodgeTimer / std::max(g_game.playerDodgeDuration, 0.001f));
        // Arena clips play over their source duration. Ease into travel rather
        // than spending most of the distance before the roll has started.
        const float travel = ArenaCharacterActionsActive()
            ? t * t * (3.0f - 2.0f * t)
            : 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        const float desiredDistance = g_game.playerDodgeDistance * PlayerEncumbranceMoveScale() * travel;
        const float deltaDistance = std::max(0.0f, desiredDistance - g_game.playerDodgeApplied);
        if (deltaDistance > 0.0001f)
        {
            const XMFLOAT3 beforeDodgeStep = g_game.captainPosition;
            if (IsWorldIslandWalk())
            {
                // Validate the terrain after every short part of the dodge.
                // A final-position-only test can tunnel across a thin ridge or
                // unsupported seam even though capsule/wall collision is swept.
                const int surfaceSteps = std::clamp(
                    static_cast<int>(std::ceil(deltaDistance / 0.065f)),
                    1,
                    48);
                const float stepDistance = deltaDistance / static_cast<float>(surfaceSteps);
                bool acceptedDodge = true;
                for (int stepIndex = 0; stepIndex < surfaceSteps; ++stepIndex)
                {
                    const XMFLOAT3 beforeSurfaceStep = g_game.captainPosition;
                    MoveCaptainCapsuleHorizontal({
                        g_game.playerDodgeDirection.x * stepDistance,
                        0.0f,
                        g_game.playerDodgeDirection.z * stepDistance});
                    const CharacterSupportState dodgeSupport = QueryCharacterSupportDiagnostics(
                        g_game.captainPosition,
                        kCaptainCollisionRadius,
                        beforeSurfaceStep.y + kWorldIslandMaxWalkStepUp);
                    const float groundDelta = dodgeSupport.supported
                        ? dodgeSupport.resolvedGroundY - beforeSurfaceStep.y
                        : -999.0f;
                    const float totalGroundDrop = dodgeSupport.supported
                        ? g_game.playerDodgeStartGroundY - dodgeSupport.resolvedGroundY
                        : 999.0f;
                    if (!dodgeSupport.supported ||
                        dodgeSupport.primaryHit.normal.y < kWorldIslandWalkableNormalY ||
                        groundDelta > kWorldIslandMaxWalkStepUp ||
                        groundDelta < -0.18f ||
                        totalGroundDrop > 0.26f)
                    {
                        g_game.captainPosition = beforeSurfaceStep;
                        g_game.captainY = beforeSurfaceStep.y;
                        acceptedDodge = false;
                        break;
                    }
                    g_game.captainPosition.y = dodgeSupport.resolvedGroundY;
                    g_game.captainY = dodgeSupport.resolvedGroundY;
                }

                if (acceptedDodge)
                {
                    float committedGroundY = g_game.captainY;
                    WorldIslandSurfaceSupportAt(
                        g_game.captainPosition,
                        kCaptainCollisionRadius,
                        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
                        committedGroundY,
                        nullptr,
                        true);
                }
                else
                {
                    // Consume the remaining authored travel after a terrain
                    // rejection. Otherwise every later dodge frame retries the
                    // same cliff edge and can eventually leak through it.
                    g_game.playerDodgeApplied = g_game.playerDodgeDistance * PlayerEncumbranceMoveScale();
                }
            }
            else
            {
                MoveCaptainCapsuleHorizontal({
                    g_game.playerDodgeDirection.x * deltaDistance,
                    0.0f,
                    g_game.playerDodgeDirection.z * deltaDistance});
            }
            g_game.playerDodgeApplied = std::max(g_game.playerDodgeApplied, desiredDistance);
        }
        if (IsWorldDeckWalk())
        {
            // Passive ship drift runs later in the same frame and reconstructs
            // the passenger's world position from captainLocal. Without this
            // sync it used the pre-roll local point and erased the entire dodge
            // displacement while leaving only the animation visible.
            g_game.captainLocal = ShipVisualWorldToLocal(
                g_game.captainPosition,
                g_game.shipPosition,
                g_game.shipYaw);
            g_game.captainY = g_game.captainPosition.y;
        }
        g_game.playerMoving = true;
        g_game.playerMoveAnim += dt * 24.0f;
        if (g_game.playerDodgeTimer >= g_game.playerDodgeDuration)
        {
            g_game.playerDodgeActive = false;
            g_game.playerDodgeTimer = 0.0f;
            g_game.playerDodgeApplied = 0.0f;
            // The dodge branch marks movement for its animation and returns
            // before normal input is evaluated. Do not leak that marker into
            // next frame's buffered melee/sprint classification.
            g_game.playerMoving = false;
        }
        return;
    }

    const bool broken = g_game.playerControlLockTimer > 0.0f || g_game.playerHealth <= 0;
    float moveForward = 0.0f;
    float moveRight = 0.0f;
    if (g_game.keys['W']) moveForward += 1.0f;
    if (g_game.keys['S']) moveForward -= 1.0f;
    if (g_game.keys['D']) moveRight += 1.0f;
    if (g_game.keys['A']) moveRight -= 1.0f;

    const float inputLength = std::sqrt(moveForward * moveForward + moveRight * moveRight);
    if (inputLength > 0.001f)
    {
        moveForward /= inputLength;
        moveRight /= inputLength;
    }

    const XMFLOAT3 viewForward = ShipForward(g_game.camera.yaw);
    const XMFLOAT3 viewRight = ShipRight(g_game.camera.yaw);
    XMFLOAT3 worldMove{
        viewForward.x * moveForward + viewRight.x * moveRight,
        0.0f,
        viewForward.z * moveForward + viewRight.z * moveRight};

    const float moveLength = std::sqrt(worldMove.x * worldMove.x + worldMove.z * worldMove.z);
    if (moveLength > 0.001f)
    {
        worldMove.x /= moveLength;
        worldMove.z /= moveLength;
    }

    const bool runDirectionAllowed = PlayerRunDirectionAllowedFromInput();
    const bool wantsRun = g_game.mode != PlayerMode::Swimming &&
        g_game.keys[VK_SHIFT] && runDirectionAllowed &&
        g_game.stamina > 0.05f && !broken && !g_game.playerMeleeActive &&
        PlayerEncumbranceRatio() < 1.5f;
    if (g_game.keys[VK_SHIFT] && runDirectionAllowed && g_game.stamina <= 0.05f)
    {
        g_game.playerStaminaWarningTimer = std::max(g_game.playerStaminaWarningTimer, 0.20f);
    }
    if (wantsRun)
    {
        constexpr float kRunStaminaCostPerSecond = 0.28f * (2.0f / 3.0f);
        SpendPlayerStamina(dt * kRunStaminaCostPerSecond * PlayerEncumbranceStaminaCostScale());
    }

    const float panicSpeed = broken ? 1.85f : 1.0f;
    const float slowScale = g_game.playerSlowTimer > 0.0f ? 0.55f : 1.0f;
    const float aimMoveScale = 1.0f - g_game.playerRangedAimBlend * 0.48f;
    const float meleeMoveScale = PlayerMeleeMovementScale();
    const float walkSpeed = kCharacterGroundMoveScale * ((wantsRun ? 5.8f : 3.4f) + static_cast<float>(g_game.crew.swordplay) * 0.04f) * panicSpeed * PlayerMoveBonus() * slowScale * aimMoveScale * meleeMoveScale * PlayerEncumbranceMoveScale() * PlayerHungerMoveScale();
    const bool hasMoveInput = inputLength > 0.001f && !broken;
    ProjectPlayerMoveOntoWalkableSlope(worldMove);
    g_game.playerMoving = hasMoveInput;
    g_game.playerMovementDebug.desiredDirection = {worldMove.x, worldMove.z};
    g_game.playerMovementDebug.desiredSpeed = hasMoveInput ? walkSpeed : 0.0f;
    g_game.playerMovementDebug.running = wantsRun;
    const XMFLOAT2 desiredPlanarVelocity{
        worldMove.x * g_game.playerMovementDebug.desiredSpeed,
        worldMove.z * g_game.playerMovementDebug.desiredSpeed};
    const XMFLOAT2 previousPlanarVelocity = g_game.playerPlanarVelocity;
    if (broken)
    {
        StopPlayerPlanarMovement();
    }
    else if (!g_game.debugPlayerPlanarSmoothingEnabled)
    {
        g_game.playerPlanarVelocity = desiredPlanarVelocity;
    }
    else
    {
        const float currentSpeed = std::sqrt(
            g_game.playerPlanarVelocity.x * g_game.playerPlanarVelocity.x +
            g_game.playerPlanarVelocity.y * g_game.playerPlanarVelocity.y);
        const float desiredSpeed = g_game.playerMovementDebug.desiredSpeed;
        const float directionDot =
            g_game.playerPlanarVelocity.x * desiredPlanarVelocity.x +
            g_game.playerPlanarVelocity.y * desiredPlanarVelocity.y;
        const bool aimOrGuard =
            g_game.playerGuardActive ||
            g_game.playerRangedAimBlend > 0.01f;
        const bool slowing =
            desiredSpeed <= 0.001f ||
            directionDot < 0.0f ||
            desiredSpeed < currentSpeed;
        const float acceleration = aimOrGuard ? 20.0f : (wantsRun ? 14.0f : 18.0f);
        const float deceleration = aimOrGuard ? 28.0f : (wantsRun ? 22.0f : 24.0f);
        const float response = slowing ? deceleration : acceleration;
        g_game.playerPlanarVelocity = MovePlanarVelocityTowards(
            g_game.playerPlanarVelocity,
            desiredPlanarVelocity,
            response * dt);
    }
    const float controlledSpeed = std::sqrt(
        g_game.playerPlanarVelocity.x * g_game.playerPlanarVelocity.x +
        g_game.playerPlanarVelocity.y * g_game.playerPlanarVelocity.y);
    g_game.playerMoving = controlledSpeed > 0.05f && !broken;
    UpdatePlayerGroundFacing(dt, wantsRun, canAimRanged);
    UpdatePlayerMovementLean(
        dt,
        previousPlanarVelocity,
        controlledSpeed,
        !broken &&
            !g_game.playerMeleeActive &&
            !g_game.playerExecutionActive &&
            !canAimRanged &&
            !g_game.playerGuardActive);
    if (g_game.playerMoving)
    {
        g_game.playerMoveAnim += dt * controlledSpeed * 5.2f;
    }
    if (UpdateShipLadderMovement(dt, moveForward, moveRight, worldMove, walkSpeed, broken))
    {
        StopPlayerPlanarMovement();
        return;
    }
    if (g_game.mode == PlayerMode::Swimming)
    {
        StopPlayerPlanarMovement();
        g_game.playerJumpAnimationActive = false;
        g_game.playerJumpAnimationTimer = 0.0f;
        g_game.playerLandAnimationTimer = 0.0f;
        UpdateSwimming(dt, moveForward, moveRight, worldMove, broken);
        return;
    }

    if (IsWorldDeckWalk())
    {
        RefreshWorldMovementCollision(g_game.autoLoadedWorldIslandIndex);
    }
    else if (IsWorldIslandWalk() && g_game.activeWorldIslandIndex >= 0)
    {
        if (g_sceneCollisionWorldIslandIndex != g_game.activeWorldIslandIndex)
        {
            RebuildWorldIslandInteractionColliders(g_game.activeWorldIslandIndex);
        }
    }

    const float previousWalkSurfaceY = IsLocalCombatScene()
        ? CurrentWalkGroundY()
        : kCaptainGroundY;
    if (IsWorldIslandWalk())
    {
        g_game.captainY = g_game.captainPosition.y;
    }
    const float walkGroundY = CurrentWalkGroundY();
    const bool worldCollisionWalk = IsWorldDeckWalk() || IsWorldIslandWalk();
    const bool hasWalkGround = !worldCollisionWalk || walkGroundY > kWorldIslandFallGroundY + 0.10f;
    float ownShipGroundY = kWorldIslandFallGroundY;
    int enemyGroundIndex = -1;
    const bool onGangway = NavalGangwaySupport(g_game.captainPosition,
        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp, ownShipGroundY);
    const bool hasLeviathanGround = PirateLeviathanRider::Supported();
    const bool hasOwnShipGround =
        !hasLeviathanGround && IsWorldDeckWalk() &&
        (onGangway || NavalEnemyDeckSupport(g_game.captainPosition,
            g_game.captainPosition.y + kWorldIslandMaxWalkStepUp, ownShipGroundY, enemyGroundIndex) ||
        WorldShipDeckSupportGroundY(
            g_game.captainPosition,
            CaptainCapsule(),
            g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
            ownShipGroundY)) &&
        std::abs(g_game.captainPosition.y - ownShipGroundY) <= 0.14f;
    const float ownShipDeckPlaneY = IsWorldDeckWalk()
        ? WorldDeckGroundYAtWorldXZ(g_game.captainPosition)
        : kWorldIslandFallGroundY;
    const bool ownShipSupportIsDeckPlane =
        hasOwnShipGround && !onGangway && enemyGroundIndex < 0 && std::abs(ownShipGroundY - ownShipDeckPlaneY) <= 0.10f;
    const bool jumpGroundContact =
        g_game.jumpVelocity <= 0.0f &&
        ((IsLocalCombatScene() &&
          g_game.captainY <= walkGroundY + 0.025f &&
          g_game.captainY >= walkGroundY - 0.10f) ||
         (IsWorldDeckWalk() &&
          (hasOwnShipGround || hasLeviathanGround) &&
          g_game.captainPosition.y <= (hasLeviathanGround ? walkGroundY : ownShipGroundY) + 0.025f &&
          g_game.captainPosition.y >= (hasLeviathanGround ? walkGroundY : ownShipGroundY) - 0.10f) ||
         (IsWorldIslandWalk() &&
          hasWalkGround &&
          g_game.captainY <= walkGroundY + 0.025f &&
          g_game.captainY >= walkGroundY - 0.10f) ||
         (!worldCollisionWalk &&
          !IsLocalCombatScene() &&
          g_game.captainY <= walkGroundY + 0.01f));
    if (g_game.debugPlayerJumpForgivenessEnabled &&
        PlayerJumpForgivenessEligible() &&
        jumpGroundContact &&
        !g_game.playerJumpAnimationActive)
    {
        g_game.playerCoyoteTimer = kPlayerCoyoteDuration;
    }
    TryConsumeBufferedPlayerJump(jumpGroundContact);
    const bool standingOnMovingDeck =
        (IsLocalCombatScene() || hasOwnShipGround || hasLeviathanGround) &&
        g_game.jumpVelocity == 0.0f;
    const bool groundedIslandSnap =
        IsWorldIslandWalk() &&
        hasWalkGround &&
        g_game.jumpVelocity <= 0.0f &&
        std::abs(g_game.captainY - walkGroundY) <= 0.10f;
    if (standingOnMovingDeck)
    {
        if (IsWorldDeckWalk())
        {
            // Only authored deck tiles project to the pitched/rolled deck
            // plane. Rails and other standable ship blocks keep their own top
            // height while still following the moving ship.
            g_game.captainPosition.y = hasLeviathanGround ? walkGroundY :
                ownShipSupportIsDeckPlane ? ownShipDeckPlaneY : ownShipGroundY;
            g_game.captainY = g_game.captainPosition.y;
            g_game.captainLocal = ShipVisualWorldToLocal(
                g_game.captainPosition,
                g_game.shipPosition,
                g_game.shipYaw);
        }
        else
        {
            g_game.captainY = walkGroundY;
        }
    }
    else if (groundedIslandSnap)
    {
        // Treat small downward differences as grounded contact. Applying one
        // gravity frame for every millimetre of triangle interpolation error,
        // then snapping back up on the next frame, caused the persistent idle
        // bobbing on flat ground and slopes.
        g_game.captainY = walkGroundY;
        g_game.captainPosition.y = walkGroundY;
        g_game.jumpVelocity = 0.0f;
    }
    else if (!hasWalkGround || g_game.captainY > walkGroundY || g_game.jumpVelocity > 0.0f)
    {
        const XMFLOAT3 previousFeet{g_game.captainPosition.x, g_game.captainY, g_game.captainPosition.z};
        g_game.jumpVelocity -= 14.0f * dt;
        g_game.captainY += g_game.jumpVelocity * dt;
        if (ClampTownCapsuleRise(previousFeet, g_game.captainY, CaptainCapsule()))
        {
            // Stay airborne after a head impact: zero denotes standing in the
            // step/snap code and could promote the actor onto nearby support.
            g_game.jumpVelocity = -0.10f;
        }
        if (hasWalkGround && g_game.captainY <= walkGroundY)
        {
            g_game.captainY = walkGroundY;
            g_game.jumpVelocity = 0.0f;
        }
    }
    else if (hasWalkGround && g_game.captainY < walkGroundY)
    {
        g_game.captainY = walkGroundY;
        g_game.jumpVelocity = 0.0f;
    }

    if (PirateLeviathanContact::Active() && worldCollisionWalk)
    {
        const XMFLOAT3 previousFeet = g_game.captainPosition;
        XMFLOAT3 desiredFeet{previousFeet.x, g_game.captainY, previousFeet.z};
        if (!PirateLeviathanRider::TryLand(previousFeet, desiredFeet))
        {
            const float desiredY = desiredFeet.y;
            PirateLeviathanRider::ResolveMotion(previousFeet, desiredFeet);
            if (g_game.jumpVelocity > 0.0f && desiredFeet.y < desiredY - 0.01f)
                g_game.jumpVelocity = -0.10f;
            g_game.captainPosition = desiredFeet;
            g_game.captainY = desiredFeet.y;
        }
    }
    const bool groundedAfterVerticalResolution =
        hasWalkGround &&
        g_game.jumpVelocity == 0.0f &&
        std::abs(g_game.captainY - walkGroundY) <= 0.025f;
    UpdatePlayerAirborneLandingState(
        dt,
        groundedAfterVerticalResolution);

    if (worldCollisionWalk && !hasWalkGround)
    {
        const float swimSurfaceY = PlayerSwimDecisionWaterY(g_game.captainPosition) + kSwimSurfaceOffset;
        if (g_game.captainY <= swimSurfaceY + 0.03f)
        {
            g_game.captainPosition.y = g_game.captainY;
            EnterWorldSwimming(g_game.captainPosition, false);
            return;
        }
    }

    if (g_game.mode == PlayerMode::DeckWalk)
    {
        if (IsLocalCombatScene())
        {
            RebuildShipDeckColliders();
            g_game.captainPosition.y = g_game.captainY;
            MoveCaptainCapsuleHorizontal({
                g_game.playerPlanarVelocity.x * dt + g_game.playerKnockbackVelocity.x * dt,
                0.0f,
                g_game.playerPlanarVelocity.y * dt + g_game.playerKnockbackVelocity.z * dt});
            const float knockbackDamping = PlayerMomentumDamping(dt);
            g_game.playerKnockbackVelocity.x *= knockbackDamping;
            g_game.playerKnockbackVelocity.z *= knockbackDamping;
            StopNegligiblePlayerMomentum();
            g_game.captainPosition.y = g_game.captainY;
            ResolveSceneCollisions(g_game.captainPosition, CaptainCapsule());
            const float newWalkSurfaceY = CurrentWalkGroundY();
            if (g_game.jumpVelocity == 0.0f &&
                g_game.captainY <= previousWalkSurfaceY + 0.05f &&
                previousWalkSurfaceY > newWalkSurfaceY + 0.12f)
            {
                g_game.captainY = previousWalkSurfaceY;
                g_game.jumpVelocity = -0.10f;
                g_game.captainPosition.y = g_game.captainY;
            }
            g_game.shipArea = ShipArea::Deck;
            return;
        }

        const XMFLOAT3 positionBeforeDeckMove = g_game.captainPosition;
        g_game.captainPosition.y = g_game.captainY;
        MoveCaptainCapsuleHorizontal({
            g_game.playerPlanarVelocity.x * dt + g_game.playerKnockbackVelocity.x * dt,
            0.0f,
            g_game.playerPlanarVelocity.y * dt + g_game.playerKnockbackVelocity.z * dt});
        const float knockbackDamping = PlayerMomentumDamping(dt);
        g_game.playerKnockbackVelocity.x *= knockbackDamping;
        g_game.playerKnockbackVelocity.z *= knockbackDamping;
        StopNegligiblePlayerMomentum();
        g_game.captainPosition.y = g_game.captainY;
        ResolveSceneCollisions(g_game.captainPosition, CaptainCapsule());
        if (ShouldHoldShipDeckEdge(
                positionBeforeDeckMove,
                g_game.captainPosition,
                dt))
        {
            g_game.captainY = g_game.captainPosition.y;
        }
        XMFLOAT3 resolvedLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
        // This is only a coordinate conversion. Keep it current even after
        // support is lost; leaving the hull must not preserve a stale deck
        // point that can pull the rendered actor back for one frame.
        g_game.captainLocal = resolvedLocal;
        SyncWorldWalkModeToSupport();
        // Do not enter Swimming merely because the hull boundary was crossed.
        // The unsupported DeckWalk state above continues applying gravity; the
        // water-contact test at the start of this update performs the mode
        // transition only when the actor's feet physically reach the surface.
    }
    else if (g_game.mode == PlayerMode::IslandWalk)
    {
        const float previousGroundY = CurrentWalkGroundY();
        g_game.captainPosition.y = g_game.captainY;
        const XMFLOAT3 islandHorizontalDelta{
            g_game.playerPlanarVelocity.x * dt + g_game.playerKnockbackVelocity.x * dt,
            0.0f,
            g_game.playerPlanarVelocity.y * dt + g_game.playerKnockbackVelocity.z * dt};
        const bool movedHorizontally =
            islandHorizontalDelta.x * islandHorizontalDelta.x +
            islandHorizontalDelta.z * islandHorizontalDelta.z > 0.00000025f;
        if (movedHorizontally)
        {
            const float knockbackSpeedSq =
                g_game.playerKnockbackVelocity.x * g_game.playerKnockbackVelocity.x +
                g_game.playerKnockbackVelocity.z * g_game.playerKnockbackVelocity.z;
            const bool allowStepUp =
                knockbackSpeedSq < 0.0025f &&
                !g_game.playerMeleeActive &&
                !g_game.playerExecutionActive &&
                !g_game.playerGrappleActive &&
                !g_game.playerDodgeActive &&
                g_game.playerControlLockTimer <= 0.0f;
            MoveCaptainCapsuleHorizontalWithStep(islandHorizontalDelta, allowStepUp);
        }
        const float knockbackDamping = PlayerMomentumDamping(dt);
        g_game.playerKnockbackVelocity.x *= knockbackDamping;
        g_game.playerKnockbackVelocity.z *= knockbackDamping;
        StopNegligiblePlayerMomentum();

        if (g_game.scene == SceneKind::WorldMap)
        {
            g_game.captainPosition.y = g_game.captainY;
            // Island obstacles are static. Resolving a stationary capsule every
            // frame lets overlapping neighbouring boxes alternately push it,
            // producing visible one-direction drift with no player input.
            if (movedHorizontally)
            {
                ResolveSceneCollisions(g_game.captainPosition, CaptainCapsule());
            }
            if (g_game.activeWorldIslandIndex >= 0 &&
                g_game.activeWorldIslandIndex < static_cast<int>(g_game.islands.size()))
            {
                const Island& island = g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)];
                float newWalkGroundY = kWorldIslandFallGroundY;
                const bool foundWalkGround = WorldIslandSurfaceSupportAt(
                    g_game.captainPosition,
                    kCaptainCollisionRadius,
                    (g_townCollisionIndexActive && g_game.jumpVelocity != 0.0f)
                        ? g_game.captainY
                        : std::max(g_game.captainY, previousGroundY) + kWorldIslandMaxWalkStepUp,
                    newWalkGroundY,
                    nullptr,
                    true);
                const float waterY = PlayerSwimDecisionWaterY(g_game.captainPosition);
                if (!foundWalkGround)
                {
                    SyncWorldWalkModeToSupport();
                    if (g_game.mode != PlayerMode::IslandWalk)
                    {
                        return;
                    }
                    if (g_game.captainY <= waterY + kSwimSurfaceOffset + 0.03f)
                    {
                        g_game.captainPosition.y = g_game.captainY;
                        EnterWorldSwimming(g_game.captainPosition, false);
                    }
                    return;
                }
                if (newWalkGroundY < waterY - kSwimShoreStandDepth)
                {
                    SyncWorldWalkModeToSupport();
                    if (g_game.mode != PlayerMode::IslandWalk)
                    {
                        return;
                    }
                    if (g_game.captainY <= waterY + kSwimSurfaceOffset + 0.03f)
                    {
                        g_game.captainPosition.y = g_game.captainY;
                        EnterWorldSwimming(g_game.captainPosition, false);
                    }
                    return;
                }
                if (g_game.jumpVelocity == 0.0f && g_game.captainY <= newWalkGroundY + 0.08f)
                {
                    g_game.captainY = newWalkGroundY;
                    g_game.captainPosition.y = g_game.captainY;
                }
                if (Length2D(g_game.captainPosition, g_game.shipPosition) < island.radius * 0.55f + 6.0f)
                {
                    g_game.nearbyIslandIndex = g_game.activeWorldIslandIndex;
                }
                SyncWorldWalkModeToSupport();
            }
        }
    }
}

float SailPowerCurve(float windDot)
{
    windDot = std::clamp(windDot, -1.0f, 1.0f);
    if (windDot <= -0.20f)
    {
        return 0.04f;
    }
    if (windDot <= 0.0f)
    {
        const float t = (windDot + 0.20f) / 0.20f;
        return 0.04f + t * 0.36f;
    }
    if (windDot <= 0.70f)
    {
        const float t = windDot / 0.70f;
        return 0.40f + t * 0.46f;
    }

    const float t = (windDot - 0.70f) / 0.30f;
    return 0.86f + t * 0.14f;
}

float ShipSailOpenFactor()
{
    return Clamp01(g_game.fixedShipSailOpen);
}

void ToggleSailInteractionTarget(const SailInteractionTarget& target)
{
    if (target.kind == SailInteractionTargetKind::FixedMain)
    {
        g_game.fixedShipSailTarget = g_game.fixedShipSailTarget>0.5f ? 0.0f : 1.0f;
        LogMessage(g_game.fixedShipSailTarget>0.5f ? L"Raising main sail." : L"Reefing main sail.");
        return;
    }
    if (target.kind == SailInteractionTargetKind::BuiltIn &&
        target.index >= 0 &&
        target.index < static_cast<int>(g_game.builtInSailTargetOpenAmounts.size()))
    {
        float& targetOpen = g_game.builtInSailTargetOpenAmounts[static_cast<size_t>(target.index)];
        const float current = g_game.builtInSailOpenAmounts[static_cast<size_t>(target.index)];
        targetOpen = current > 0.50f ? 0.0f : 1.0f;
        g_game.shipPhysics.signature = 0;
        LogMessage(targetOpen > 0.5f ? L"Raising sail." : L"Reefing sail.");
        return;
    }
    if (target.kind == SailInteractionTargetKind::Station &&
        target.index >= 0 &&
        target.index < static_cast<int>(g_game.shipStations.size()))
    {
        ShipStation& station = g_game.shipStations[static_cast<size_t>(target.index)];
        if (station.kind != ShipStationKind::Sail)
        {
            return;
        }
        station.targetSailOpenAmount = station.sailOpenAmount > 0.50f ? 0.0f : 1.0f;
        g_game.shipPhysics.signature = 0;
        LogMessage(station.targetSailOpenAmount > 0.5f ? L"Raising sail." : L"Reefing sail.");
    }
}

void UpdateSailOpenAnimation(float dt)
{
    {
        const float step = std::max(0.0f,dt)/2.4f;
        g_game.fixedShipSailOpen += std::clamp(g_game.fixedShipSailTarget-g_game.fixedShipSailOpen,-step,step);
        return;
    }
}

void UpdateSailHoldInteraction(float dt)
{
    UpdateSailOpenAnimation(dt);
    if ((!g_game.keys['E']) || (g_game.inventoryOpen) || (g_game.pauseMenuOpen) || (g_game.shopOpen) || (g_game.saveMenuOpen))
    {
        if (!g_game.keys['E'])
        {
            ReleaseSailHoldInteraction();
        }
        else
        {
            ResetSailHoldInteraction();
        }
        return;
    }
    if (g_game.sailHoldConsumed || !g_game.sailHoldArmed)
    {
        ResetSailHoldInteraction();
        return;
    }

    WalkInteractionTarget focus;
    if(!FindSelectedWalkInteractionTarget(focus)||focus.kind!=WalkInteractionKind::Sail){
        ResetSailHoldInteraction();return;
    }
    const SailInteractionTarget& target=focus.sail;

    const int targetKind = static_cast<int>(target.kind);
    if (g_game.sailHoldTargetKind != targetKind || g_game.sailHoldTargetIndex != target.index)
    {
        g_game.sailHoldTargetKind = targetKind;
        g_game.sailHoldTargetIndex = target.index;
        g_game.sailHoldTimer = 0.0f;
    }

    g_game.sailHoldTimer += dt;
    g_game.sailHoldProgress = Clamp01(g_game.sailHoldTimer / std::max(g_game.sailHoldRequired, 0.001f));
    if (g_game.sailHoldProgress >= 1.0f)
    {
        ToggleSailInteractionTarget(target);
        ResetSailHoldInteraction();
        g_game.sailHoldConsumed = true;
    }
}

bool ShouldUpdateShipPassiveDrift()
{
    return g_game.scene == SceneKind::WorldMap &&
        (IsWorldDeckWalk() || IsWorldSwimming());
}

bool CaptainHasOwnShipDeckSupport()
{
    if (PirateLeviathanRider::OwnsVisual()) return false;
    if (!IsWorldDeckWalk() || g_game.jumpVelocity != 0.0f)
    {
        return false;
    }

    float deckGroundY = kWorldIslandFallGroundY;
    const bool supported = WorldShipDeckSupportGroundY(
        g_game.captainPosition,
        CaptainCapsule(),
        g_game.captainPosition.y + kWorldIslandMaxWalkStepUp,
        deckGroundY);
    return supported && std::abs(g_game.captainPosition.y - deckGroundY) <= 0.14f;
}

struct ShipGroundingProbe
{
    float amount = 0.0f;
    float minimumWaterDepth = 9999.0f;
    XMFLOAT2 seaward{0.0f, 0.0f};
    int islandIndex = -1;
};

ShipGroundingProbe SampleShipGrounding(const ShipPhysicsCache& shipPhysics)
{
    ShipGroundingProbe result;
    const float sternZ = ShipHullWaterlineSternZ();
    const float bowZ = ShipHullWaterlineBowZ();
    const float hullLength = std::max(1.0f, bowZ - sternZ);
    const float sternSampleZ = sternZ + hullLength * 0.10f;
    const float midSampleZ = (sternZ + bowZ) * 0.50f;
    const float bowSampleZ = bowZ - hullLength * 0.08f;
    const float sternHalfWidth = ShipHullWaterlineHalfWidthAtZ(sternSampleZ) * 0.68f;
    const float midHalfWidth = ShipHullWaterlineHalfWidthAtZ(midSampleZ) * 0.76f;
    const float bowHalfWidth = ShipHullWaterlineHalfWidthAtZ(bowSampleZ) * 0.62f;
    const XMFLOAT3 localSamples[] = {
        {0.0f, 0.0f, sternSampleZ},
        {-sternHalfWidth, 0.0f, sternSampleZ},
        {sternHalfWidth, 0.0f, sternSampleZ},
        {-midHalfWidth, 0.0f, midSampleZ},
        {midHalfWidth, 0.0f, midSampleZ},
        {0.0f, 0.0f, bowSampleZ},
        {-bowHalfWidth, 0.0f, bowSampleZ},
        {bowHalfWidth, 0.0f, bowSampleZ}};

    // Island terrain is authored around a stable zero-metre waterline. Waves
    // must not toggle grounding contact every crest, so use that still-water
    // datum and let buoyancy continue handling the visible wave response.
    const float requiredDepth = std::max(0.18f, shipPhysics.draft + 0.08f);
    for (const XMFLOAT3& local : localSamples)
    {
        const XMFLOAT3 world = ShipLocalToWorld(local, g_game.shipPosition, g_game.shipYaw);
        for (size_t islandIndex = 0; islandIndex < g_game.islands.size(); ++islandIndex)
        {
            const Island& island = g_game.islands[islandIndex];
            const float localX = world.x - island.position.x;
            const float localZ = world.z - island.position.z;
            const float distance = std::sqrt(localX * localX + localZ * localZ);
            const float angle = std::atan2(localZ, localX);
            const IslandCoastSample coast = SampleIslandCoastAtAngle(island, angle);
            if (distance > coast.seabedRadius + hullLength * 0.18f)
            {
                continue;
            }

            const float seabedY = IslandWorldHeightAt(island, world.x, world.z);
            const float waterDepth = -seabedY;
            const float contact = SmoothStep01((requiredDepth - waterDepth + 0.10f) / 0.28f);
            if (contact <= result.amount)
            {
                continue;
            }

            result.amount = contact;
            result.minimumWaterDepth = waterDepth;
            result.islandIndex = static_cast<int>(islandIndex);
            const float outwardLength = std::max(distance, 0.001f);
            result.seaward = {localX / outwardLength, localZ / outwardLength};
        }
    }
    return result;
}

void UpdateShipGroundingStatus(const ShipGroundingProbe& probe, float dt)
{
    const float response = probe.amount > g_game.shipGroundingAmount ? 7.5f : 2.8f;
    g_game.shipGroundingAmount +=
        (probe.amount - g_game.shipGroundingAmount) * (1.0f - std::exp(-response * dt));
    g_game.shipGroundingAmount = Clamp01(g_game.shipGroundingAmount);
    g_game.shipGroundedIslandIndex = probe.amount > 0.05f ? probe.islandIndex : -1;

    if (!g_game.shipGrounded && g_game.shipGroundingAmount >= 0.58f)
    {
        g_game.shipGrounded = true;
        TriggerCameraImpulse(CameraImpulseKind::ShipGrounding, 0.075f, 38.0f, 0.26f);
        LogMessage(L"Ship grounded! Reverse toward deep water to break free.");
    }
    else if (g_game.shipGrounded && g_game.shipGroundingAmount <= 0.16f)
    {
        g_game.shipGrounded = false;
        g_game.shipGroundedIslandIndex = -1;
        LogMessage(L"Hull clear. Back in deep water.");
    }
}

void ApplyShipGroundingResistance(
    const ShipGroundingProbe& probe,
    float dt,
    const XMFLOAT3& forward,
    const XMFLOAT3& right,
    float& localForwardSpeed,
    float& localSideSpeed)
{
    if (probe.amount <= 0.001f)
    {
        return;
    }

    const float seawardSpeed =
        (forward.x * localForwardSpeed + right.x * localSideSpeed) * probe.seaward.x +
        (forward.z * localForwardSpeed + right.z * localSideSpeed) * probe.seaward.y;
    const bool escaping = seawardSpeed > 0.01f;
    const float effectiveContact = probe.amount * (escaping ? 0.34f : 1.0f);
    const float forwardGrip = 2.2f + effectiveContact * 13.0f;
    const float sideGrip = 3.8f + effectiveContact * 18.0f;
    localForwardSpeed -= localForwardSpeed * std::min(forwardGrip * effectiveContact * dt, 0.96f);
    localSideSpeed -= localSideSpeed * std::min(sideGrip * effectiveContact * dt, 0.98f);
    g_game.shipAngularVelocity -=
        g_game.shipAngularVelocity * std::min((2.0f + effectiveContact * 8.0f) * effectiveContact * dt, 0.92f);
}

struct ShipTerrainContact
{
    XMFLOAT3 point{0.0f, 0.0f, 0.0f};
    XMFLOAT3 normal{0.0f, 0.0f, 0.0f};
    float heightExcess = 0.0f;
    int islandIndex = -1;
};

struct ShipTerrainContactSet
{
    std::array<ShipTerrainContact, 16> contacts{};
    int count = 0;
    XMFLOAT3 combinedNormal{0.0f, 0.0f, 0.0f};
    float maxHeightExcess = 0.0f;
    float contactTorque = 0.0f;
};

constexpr float kShipHardTerrainHeight = 0.075f;
constexpr float kShipTerrainNormalSample = 0.32f;
constexpr float kShipTerrainMaxSubstepTravel = 0.18f;
constexpr int kShipTerrainResolveIterations = 8;

XMFLOAT3 ShipTerrainOutwardNormal(const Island& island, const XMFLOAT3& point)
{
    const float epsilon = kShipTerrainNormalSample;
    const float heightL = IslandWorldHeightAt(island, point.x - epsilon, point.z);
    const float heightR = IslandWorldHeightAt(island, point.x + epsilon, point.z);
    const float heightD = IslandWorldHeightAt(island, point.x, point.z - epsilon);
    const float heightU = IslandWorldHeightAt(island, point.x, point.z + epsilon);
    XMFLOAT3 normal{
        heightL - heightR,
        0.0f,
        heightD - heightU};
    float length = std::sqrt(normal.x * normal.x + normal.z * normal.z);
    if (length <= 0.0005f)
    {
        normal = {
            point.x - island.position.x,
            0.0f,
            point.z - island.position.z};
        length = std::sqrt(normal.x * normal.x + normal.z * normal.z);
    }
    if (length <= 0.0005f)
    {
        return {1.0f, 0.0f, 0.0f};
    }
    return {normal.x / length, 0.0f, normal.z / length};
}

ShipTerrainContactSet SampleShipHullTerrainContacts(const XMFLOAT3& shipPosition, float shipYaw)
{
    ShipTerrainContactSet result;
    if (g_game.islands.empty())
    {
        return result;
    }

    const float sternZ = ShipHullWaterlineSternZ();
    const float bowZ = ShipHullWaterlineBowZ();
    const float hullLength = std::max(1.0f, bowZ - sternZ);
    std::array<XMFLOAT3, 16> localSamples{};
    int sampleCount = 0;
    for (int row = 0; row < 7; ++row)
    {
        const float t = 0.04f + static_cast<float>(row) * (0.92f / 6.0f);
        const float z = sternZ + hullLength * t;
        const float halfWidth = std::max(
            0.0f,
            ShipHullWaterlineHalfWidthAtZ(z) * 0.94f);
        localSamples[static_cast<size_t>(sampleCount++)] = {-halfWidth, 0.0f, z};
        localSamples[static_cast<size_t>(sampleCount++)] = {halfWidth, 0.0f, z};
    }
    localSamples[static_cast<size_t>(sampleCount++)] = {0.0f, 0.0f, sternZ};
    localSamples[static_cast<size_t>(sampleCount++)] = {0.0f, 0.0f, bowZ};

    float normalWeight = 0.0f;
    float torqueWeight = 0.0f;
    for (int sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        const XMFLOAT3 world = ShipLocalToWorld(
            localSamples[static_cast<size_t>(sampleIndex)],
            shipPosition,
            shipYaw);
        for (size_t islandIndex = 0; islandIndex < g_game.islands.size(); ++islandIndex)
        {
            const Island& island = g_game.islands[islandIndex];
            const float localX = world.x - island.position.x;
            const float localZ = world.z - island.position.z;
            const float distance = std::sqrt(localX * localX + localZ * localZ);
            const float angle = std::atan2(localZ, localX);
            const IslandCoastSample coast = SampleIslandCoastAtAngle(island, angle);
            if (distance > (IsRebuiltGoldenwake(island) ? island.radius + 18.f : coast.waterlineRadius) + kShipShoreContactMargin)
            {
                continue;
            }

            const float terrainHeight = IslandWorldHeightAt(island, world.x, world.z);
            const float heightExcess = terrainHeight - kShipHardTerrainHeight;
            if (heightExcess <= 0.0f)
            {
                continue;
            }

            const XMFLOAT3 normal = ShipTerrainOutwardNormal(island, world);
            const float weight = 0.025f + std::min(heightExcess, 1.0f);
            result.combinedNormal.x += normal.x * weight;
            result.combinedNormal.z += normal.z * weight;
            normalWeight += weight;
            result.maxHeightExcess = std::max(result.maxHeightExcess, heightExcess);

            const XMFLOAT3 lever{
                world.x - shipPosition.x,
                0.0f,
                world.z - shipPosition.z};
            result.contactTorque += Cross2D(lever, normal) * weight;
            torqueWeight += weight;
            if (result.count < static_cast<int>(result.contacts.size()))
            {
                result.contacts[static_cast<size_t>(result.count++)] = {
                    world,
                    normal,
                    heightExcess,
                    static_cast<int>(islandIndex)};
            }
        }
    }

    if (normalWeight > 0.0f)
    {
        const float length = std::sqrt(
            result.combinedNormal.x * result.combinedNormal.x +
            result.combinedNormal.z * result.combinedNormal.z);
        if (length > 0.0005f)
        {
            result.combinedNormal.x /= length;
            result.combinedNormal.z /= length;
        }
    }
    if (torqueWeight > 0.0f)
    {
        result.contactTorque /= torqueWeight;
    }
    return result;
}

bool ResolveShipTerrainCandidate(
    const XMFLOAT3& safePosition,
    float safeYaw,
    const XMFLOAT3& attemptedStep,
    float attemptedYawStep,
    XMFLOAT3& inOutPosition,
    float& inOutYaw,
    ShipTerrainContactSet& outContact)
{
    ShipTerrainContactSet contact = SampleShipHullTerrainContacts(inOutPosition, inOutYaw);
    if (contact.count == 0)
    {
        return true;
    }

    outContact = contact;
    const float attemptedTravel = std::sqrt(
        attemptedStep.x * attemptedStep.x +
        attemptedStep.z * attemptedStep.z);
    const float angularEdgeTravel =
        std::abs(attemptedYawStep) *
        std::max(std::abs(ShipHullWaterlineSternZ()), std::abs(ShipHullWaterlineBowZ()));
    float correctionBudget = std::clamp(
        attemptedTravel + angularEdgeTravel + 0.06f,
        0.08f,
        0.42f);
    for (int iteration = 0; iteration < kShipTerrainResolveIterations; ++iteration)
    {
        const float requestedCorrection = std::clamp(
            0.035f + contact.maxHeightExcess * 0.30f,
            0.045f,
            0.22f);
        const float correction = std::min(requestedCorrection, correctionBudget);
        if (correction <= 0.001f)
        {
            break;
        }
        inOutPosition.x += contact.combinedNormal.x * correction;
        inOutPosition.z += contact.combinedNormal.z * correction;
        correctionBudget -= correction;
        contact = SampleShipHullTerrainContacts(inOutPosition, inOutYaw);
        if (contact.count == 0)
        {
            return true;
        }
        outContact = contact;
    }

    // The previous substep pose is guaranteed to have been accepted. If a
    // corner or a nearly flat height-field patch defeats iterative push-out,
    // retry only the tangential part of this substep from that known-safe pose.
    const XMFLOAT3 normal = outContact.combinedNormal;
    const float intoSurface = attemptedStep.x * normal.x + attemptedStep.z * normal.z;
    XMFLOAT3 slide = attemptedStep;
    if (intoSurface < 0.0f)
    {
        slide.x -= normal.x * intoSurface;
        slide.z -= normal.z * intoSurface;
    }
    inOutPosition = {
        safePosition.x + slide.x,
        safePosition.y,
        safePosition.z + slide.z};
    inOutYaw = safeYaw + attemptedYawStep;
    contact = SampleShipHullTerrainContacts(inOutPosition, inOutYaw);
    if (contact.count == 0)
    {
        return true;
    }

    // Rotation alone may put a bow or stern sample into land. Retry the slide
    // without the angular step before falling back to the exact safe pose.
    inOutYaw = safeYaw;
    contact = SampleShipHullTerrainContacts(inOutPosition, inOutYaw);
    if (contact.count == 0)
    {
        return true;
    }

    inOutPosition = safePosition;
    inOutYaw = safeYaw;
    return false;
}

void MoveShipWithTerrainCollision(const XMFLOAT3& desiredPosition, float desiredYaw)
{
    const bool carryLadder = g_game.playerClimbingShipLadder && g_game.playerBoardShipTarget == 0;
    const XMFLOAT3 ladderLocal = carryLadder
        ? ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw)
        : XMFLOAT3{};
    const XMFLOAT3 startPosition = g_game.shipPosition;
    const float startYaw = g_game.shipYaw;
    const XMFLOAT3 totalDelta{
        desiredPosition.x - startPosition.x,
        0.0f,
        desiredPosition.z - startPosition.z};
    const float yawDelta = WrapAngle(desiredYaw - startYaw);
    const float translation = std::sqrt(totalDelta.x * totalDelta.x + totalDelta.z * totalDelta.z);
    const float hullRadius = std::max(
        std::abs(ShipHullWaterlineSternZ()),
        std::abs(ShipHullWaterlineBowZ()));
    const float sweptDistance = std::max(translation, std::abs(yawDelta) * hullRadius);
    const int steps = std::max(
        1,
        static_cast<int>(std::ceil(sweptDistance / kShipTerrainMaxSubstepTravel)));
    const XMFLOAT3 stepDelta{
        totalDelta.x / static_cast<float>(steps),
        0.0f,
        totalDelta.z / static_cast<float>(steps)};
    const float yawStep = yawDelta / static_cast<float>(steps);

    XMFLOAT3 resolvedPosition = startPosition;
    float resolvedYaw = startYaw;
    bool collided = false;
    XMFLOAT3 accumulatedNormal{0.0f, 0.0f, 0.0f};
    float accumulatedTorque = 0.0f;
    int collisionSteps = 0;
    for (int step = 0; step < steps; ++step)
    {
        const XMFLOAT3 safePosition = resolvedPosition;
        const float safeYaw = resolvedYaw;
        resolvedPosition.x += stepDelta.x;
        resolvedPosition.z += stepDelta.z;
        resolvedYaw = WrapAngle(resolvedYaw + yawStep);

        ShipTerrainContactSet contact;
        if (!ResolveShipTerrainCandidate(
                safePosition,
                safeYaw,
                stepDelta,
                yawStep,
                resolvedPosition,
                resolvedYaw,
                contact))
        {
            collided = true;
        }
        else if (contact.count > 0)
        {
            collided = true;
        }

        if (contact.count > 0)
        {
            accumulatedNormal.x += contact.combinedNormal.x;
            accumulatedNormal.z += contact.combinedNormal.z;
            accumulatedTorque += contact.contactTorque;
            ++collisionSteps;
        }
    }

    g_game.shipPosition = resolvedPosition;
    g_game.shipYaw = WrapAngle(resolvedYaw);
    if (carryLadder)
    {
        g_game.captainPosition = ShipVisualLocalToWorld(ladderLocal, g_game.shipPosition, g_game.shipYaw);
        g_game.captainY = g_game.captainPosition.y;
    }
    UpdateWorldShipDeckColliderTransforms();
    if (!collided || collisionSteps <= 0)
    {
        return;
    }

    const float normalLength = std::sqrt(
        accumulatedNormal.x * accumulatedNormal.x +
        accumulatedNormal.z * accumulatedNormal.z);
    if (normalLength > 0.0005f)
    {
        accumulatedNormal.x /= normalLength;
        accumulatedNormal.z /= normalLength;
        const float normalVelocity =
            g_game.shipVelocity.x * accumulatedNormal.x +
            g_game.shipVelocity.y * accumulatedNormal.z;
        if (normalVelocity < -1.2f && g_game.shipImpactCooldown<=0.0f)
        {
            const XMFLOAT3 hit=FixedShipPoint({0.0f,-0.6f,3.0f});
            ApplyPlayerShipHullDamage(std::clamp(static_cast<int>(-normalVelocity*3.0f),4,18),hit);
            g_game.shipImpactCooldown=4.0f;
        }
        if (normalVelocity < 0.0f)
        {
            g_game.shipVelocity.x -= accumulatedNormal.x * normalVelocity;
            g_game.shipVelocity.y -= accumulatedNormal.z * normalVelocity;
        }
        // Preserve coastwise motion while removing just enough energy to keep
        // repeated contact stable.
        g_game.shipVelocity.x *= 0.985f;
        g_game.shipVelocity.y *= 0.985f;
    }

    const float averageTorque = accumulatedTorque / static_cast<float>(collisionSteps);
    g_game.shipAngularVelocity += std::clamp(averageTorque * 0.045f, -0.085f, 0.085f);
    g_game.shipAngularVelocity *= 0.90f;
    const XMFLOAT3 finalForward = ShipForward(g_game.shipYaw);
    g_game.shipSpeed =
        g_game.shipVelocity.x * finalForward.x +
        g_game.shipVelocity.y * finalForward.z;
}

void UpdateShipPassiveDrift(float dt, bool carryDeckPassenger)
{
    if (dt > 0.017f)
    {
        // Substepping keeps wave/grounding integration stable, but every
        // substep re-runs the full ocean spectrum sampling and the hull
        // terrain-collision sweep. Never repay a slow frame's debt with several
        // full physics passes: the clamped 50 ms frame debt used to subdivide
        // into up to four passes, multiplying the very cost that made the frame
        // slow and pinning sailing at ~12 FPS. Two passes bound the worst-case
        // cost while keeping each step inside the stable 16 ms budget.
        const int steps = 2;
        const float stepDt = dt / static_cast<float>(steps);
        const float leafDt = std::min(stepDt, 0.016f);
        for (int i = 0; i < steps; ++i)
        {
            UpdateShipPassiveDrift(leafDt, carryDeckPassenger);
        }
        return;
    }

    SyncShipGridFromWorldPosition();

    g_game.previousShipPosition = g_game.shipPosition;

    const ShipPhysicsCache& shipPhysics = EnsureShipPhysicsCache();

    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float sailWind = g_game.localEnvironment.initialized
        ? g_game.localEnvironment.sailForce
        : std::max(weather.wind, g_game.windStrength);
    const float sailStorm = g_game.localEnvironment.initialized
        ? Clamp01(g_game.localEnvironment.field.convection * g_game.localEnvironment.field.instability)
        : weather.storm;
    const XMFLOAT3 windDirection = NavalMageSailWindDirection({g_game.windDirection.x, 0.0f, g_game.windDirection.y});
    const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
    const XMFLOAT3 right = ShipRight(g_game.shipYaw);
    const XMFLOAT2 current = OceanCurrentAt(GameClockSeconds());
    g_game.oceanCurrent = current;

    const float windAlignment = forward.x * windDirection.x + forward.z * windDirection.z;
    const float sideWind = right.x * windDirection.x + right.z * windDirection.z;
    const float forwardCurrent = forward.x * current.x + forward.z * current.y;
    const float sideCurrent = right.x * current.x + right.z * current.y;
    const float sailOpenFactor = ShipSailOpenFactor();
    const float sailPower01 = SailPowerCurve(windAlignment);
    g_game.shipSailEfficiency = std::clamp(
        0.42f + sailPower01 * (0.46f + sailWind * 0.14f) * (0.20f + sailOpenFactor * 0.80f),
        0.26f,
        1.08f);
    g_game.shipSailPower01 = Clamp01(sailPower01 * sailWind * sailOpenFactor);

    const float bowWaveSet = OceanWaveSetAt(g_game.shipPosition.x, g_game.shipPosition.z, g_game.timeSeconds);
    const float seaEnergy = Clamp01(
        SeaWaveIntensity(g_game.timeSeconds) * 0.54f +
        bowWaveSet * 0.28f +
        sailWind * 0.12f +
        sailStorm * 0.30f);
    g_game.oceanWaveSet = bowWaveSet;
    g_game.oceanWaveImpact = std::max(g_game.oceanWaveImpact * (1.0f - std::min(dt * 1.8f, 1.0f)), seaEnergy * 0.34f);
    g_game.oceanImpactDrag = std::max(g_game.oceanImpactDrag * (1.0f - std::min(dt * 2.0f, 1.0f)), seaEnergy * 0.035f);

    float localForwardSpeed = g_game.shipVelocity.x * forward.x + g_game.shipVelocity.y * forward.z;
    float localSideSpeed = g_game.shipVelocity.x * right.x + g_game.shipVelocity.y * right.z;
    const ShipGroundingProbe grounding = SampleShipGrounding(shipPhysics);
    UpdateShipGroundingStatus(grounding, dt);

    const bool hasAnchor = shipPhysics.anchorHold > 0.01f;
    const float anchorHold01 = Clamp01(g_game.shipAnchorDrop);
    const float anchorGrip01 = hasAnchor
        ? SmoothStep01(anchorHold01) * Clamp01(0.55f + shipPhysics.anchorHold * 0.70f)
        : 0.0f;
    const float passiveScale = 1.0f - anchorGrip01;
    if (passiveScale > 0.001f)
    {
        const float windPush = sailWind;
        const float downwind = std::max(0.0f, windAlignment);
        const float sailWeatherOpen = 0.16f + sailOpenFactor * 0.84f;
        const float targetForwardDrift =
            forwardCurrent * 0.62f +
            windPush * sailWeatherOpen * (windAlignment * 0.052f + downwind * 0.105f) +
            seaEnergy * windAlignment * 0.052f;
        const float targetSideDrift =
            sideCurrent * 0.62f +
            sideWind * windPush * (0.056f + sailWeatherOpen * 0.062f) +
            seaEnergy * sideWind * 0.040f;
        const float follow = std::min(dt * (0.30f + windPush * 0.24f + seaEnergy * 0.18f), 1.0f) * passiveScale;
        const float maxPassiveSpeed = kShipManualMaxSpeed * (0.034f + windPush * 0.018f + seaEnergy * 0.014f);
        localForwardSpeed += std::clamp(targetForwardDrift - localForwardSpeed, -maxPassiveSpeed, maxPassiveSpeed) * follow;
        localSideSpeed += std::clamp(targetSideDrift - localSideSpeed, -maxPassiveSpeed, maxPassiveSpeed) * follow;
    }

    if (g_game.shipAnchorDeployed || g_game.shipAnchorDrop > 0.05f)
    {
        const float anchorGrip = Clamp01(g_game.shipAnchorDrop) * (1.6f + shipPhysics.anchorHold * 1.4f);
        localForwardSpeed -= localForwardSpeed * std::min(anchorGrip * 3.8f * dt, 1.0f);
        localSideSpeed -= localSideSpeed * std::min(anchorGrip * 4.6f * dt, 1.0f);
        g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min(anchorGrip * 3.2f * dt, 1.0f);
    }

    const float forwardDrag = shipPhysics.forwardDrag * localForwardSpeed +
        kShipQuadraticDrag * localForwardSpeed * std::abs(localForwardSpeed) * (0.72f + shipPhysics.draft * 0.40f);
    const float sideDrag = shipPhysics.sideDrag * localSideSpeed +
        0.052f * localSideSpeed * std::abs(localSideSpeed);
    localForwardSpeed -= forwardDrag * dt;
    localSideSpeed -= sideDrag * dt;
    ApplyShipGroundingResistance(grounding, dt, forward, right, localForwardSpeed, localSideSpeed);

    // Leaving the new helm must preserve sailing momentum; water drag above
    // slows the vessel naturally instead of snapping it to drift speed.
    const float maxPassiveClamp = std::max(0.42f, shipPhysics.maxSpeed * ShipBreachSpeedScale());
    localForwardSpeed = std::clamp(localForwardSpeed, -maxPassiveClamp * 0.55f, maxPassiveClamp);
    localSideSpeed = std::clamp(localSideSpeed, -maxPassiveClamp * 0.70f, maxPassiveClamp * 0.70f);
    if (std::abs(localForwardSpeed) < 0.010f && std::abs(localSideSpeed) < 0.010f && passiveScale < 0.05f)
    {
        localForwardSpeed = 0.0f;
        localSideSpeed = 0.0f;
    }

    g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min((shipPhysics.angularDrag + 0.18f) * dt, 1.0f);
    const float desiredYaw = std::abs(g_game.shipAngularVelocity) > 0.0005f
        ? WrapAngle(g_game.shipYaw + g_game.shipAngularVelocity * dt)
        : g_game.shipYaw;
    const XMFLOAT3 movedForward = ShipForward(desiredYaw);
    const XMFLOAT3 movedRight = ShipRight(desiredYaw);
    const float movedSideWind = movedRight.x * windDirection.x + movedRight.z * windDirection.z;
    const float movedSideCurrent = movedRight.x * current.x + movedRight.z * current.y;
    localSideSpeed += (movedSideWind * sailWind * 0.055f + movedSideCurrent * 0.22f) * (1.0f - anchorGrip01) * dt;
    g_game.oceanLeeway = localSideSpeed;

    g_game.shipVelocity = {
        movedForward.x * localForwardSpeed + movedRight.x * localSideSpeed,
        movedForward.z * localForwardSpeed + movedRight.z * localSideSpeed};
    g_game.shipSpeed = localForwardSpeed;
    const float debugShipSpeedScale = g_game.debugShipSpeed10x ? kDebugShipSpeedMultiplier : 1.0f;
    const float currentInfluence = 0.08f * (1.0f - anchorGrip01);
    XMFLOAT3 desiredPosition = g_game.shipPosition;
    desiredPosition.x += g_game.shipVelocity.x * dt * debugShipSpeedScale;
    desiredPosition.z += g_game.shipVelocity.y * dt * debugShipSpeedScale;
    desiredPosition.x += current.x * currentInfluence * dt;
    desiredPosition.z += current.y * currentInfluence * dt;

    const float worldLimit = static_cast<float>(kWorldGridRadius) * kWorldGridStep;
    desiredPosition.x = std::clamp(desiredPosition.x, -worldLimit, worldLimit);
    desiredPosition.z = std::clamp(desiredPosition.z, -worldLimit, worldLimit);
    MoveShipWithTerrainCollision(desiredPosition, desiredYaw);

    if (carryDeckPassenger)
    {
        g_game.captainPosition = ShipVisualLocalToWorld(g_game.captainLocal, g_game.shipPosition, g_game.shipYaw);
        g_game.captainY = g_game.captainPosition.y;
    }

    SyncShipGridFromWorldPosition();

    MarkCurrentGridVisited();
}

void UpdateShipSteering(float dt)
{
    if (dt > 0.017f)
    {
        // See UpdateShipPassiveDrift: never repay a slow frame's debt with
        // several full physics passes. Bound the cost at two stable 16 ms
        // substeps so a slow frame cannot multiply the per-step ocean sampling
        // and hull collision sweep into a self-reinforcing frame-time spiral.
        const int steps = 2;
        const float stepDt = dt / static_cast<float>(steps);
        const float leafDt = std::min(stepDt, 0.016f);
        for (int i = 0; i < steps; ++i)
        {
            UpdateShipSteering(leafDt);
        }
        return;
    }

    if(!Tidebreak::HelmActive() && g_game.mode==PlayerMode::ShipSteering){
        ReconcileDx11HelmKeys();
        // Match the shore input path for the isolated, hidden prologue replay.
        if(PiratePrologue::Active() && PiratePrologue::Review() && !PiratePrologue::Auto()){
            for(const int key : {'W','A','S','D'})
                g_game.keys[key]=PiratePrologue::story.reviewWalk[key];
        }
    }
    PirateGraphics::helmDt=dt;PirateGraphics::helmDriveBlock="none";
    PirateGraphics::helmConsumedThisFrame=true;
    SyncShipGridFromWorldPosition();


    g_game.previousShipPosition = g_game.shipPosition;
    const ShipPhysicsCache& shipPhysics = EnsureShipPhysicsCache();

    float throttle = 0.0f;
    float rudderInput = 0.0f;
    const auto& handling=ShipHandlingForHull(g_ownShipHullKind);
    const bool manualInput =
        g_game.mode == PlayerMode::ShipSteering &&
        (g_game.keys['W'] || g_game.keys['S'] || g_game.keys['A'] || g_game.keys['D'] || g_game.keys[VK_SPACE]);

    if (manualInput)
    {
        if (g_game.keys['W']) throttle += 1.0f;
        if (g_game.keys['S']) throttle -= 1.0f;
        if (g_game.keys['A']) rudderInput -= 1.0f;
        if (g_game.keys['D']) rudderInput += 1.0f;
    }
    else if (NavalRuntimeActive() && g_navalControl.crewControl)
    {
        throttle = g_navalControl.throttle;
        rudderInput = g_navalControl.rudder;
    }

    ApplyNavalHelmReplay(throttle, rudderInput);
    if(Tidebreak::HelmActive()) Tidebreak::Helm(throttle,rudderInput);
    PiratePerformanceSuite::ApplyHelm(throttle, rudderInput);
    if (PiratePrologue::Active() && PiratePrologue::Stage()==6) PiratePrologue::BattleHelm(throttle,rudderInput);
    PirateGraphics::helmThrottle=throttle;PirateGraphics::helmRudder=rudderInput;

    g_game.shipAnchorWarningTimer = std::max(0.0f, g_game.shipAnchorWarningTimer - dt);
    const bool hasAnchor = shipPhysics.anchorHold > 0.01f;
    const bool anchorKeyHeld = g_game.mode == PlayerMode::ShipSteering && g_game.keys[VK_SPACE] && hasAnchor && std::abs(throttle) <= 0.001f;
    if (anchorKeyHeld)
    {
        g_game.shipAnchorDrop = Clamp01(g_game.shipAnchorDrop + dt * 1.85f);
        if (!g_game.shipAnchorDeployed && g_game.shipAnchorDrop >= 0.72f)
        {
            g_game.shipAnchorDeployed = true;
            LogMessage(L"Anchor dropped. Ship holding position.");
        }
    }
    else if (std::abs(throttle) > 0.01f || !hasAnchor)
    {
        if (g_game.shipAnchorDeployed && std::abs(throttle) > 0.01f)
        {
            LogMessage(L"Anchor raised.");
        }
        g_game.shipAnchorDeployed = false;
        g_game.shipAnchorDrop = std::max(0.0f, g_game.shipAnchorDrop - dt * 2.35f);
    }
    else
    {
        g_game.shipAnchorDrop = std::max(0.0f, g_game.shipAnchorDrop - dt * 0.25f);
        if (g_game.shipAnchorDrop <= 0.01f) g_game.shipAnchorDeployed = false;
    }
    if (g_game.mode == PlayerMode::ShipSteering && g_game.keys[VK_SPACE] && !hasAnchor && g_game.shipAnchorWarningTimer <= 0.0f)
    {
        LogMessage(L"No anchor fitted.");
        g_game.shipAnchorWarningTimer = 5.0f;
    }

    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float sailWind = g_game.localEnvironment.initialized
        ? g_game.localEnvironment.sailForce
        : std::max(weather.wind, g_game.windStrength);
    const float sailStorm = g_game.localEnvironment.initialized
        ? Clamp01(g_game.localEnvironment.field.convection * g_game.localEnvironment.field.instability)
        : weather.storm;
    const XMFLOAT3 windDirection = NavalMageSailWindDirection({g_game.windDirection.x, 0.0f, g_game.windDirection.y});
    const XMFLOAT3 forwardBeforeTurn = ShipForward(g_game.shipYaw);
    const XMFLOAT3 rightBeforeTurn = ShipRight(g_game.shipYaw);
    const XMFLOAT2 current = OceanCurrentAt(GameClockSeconds());
    g_game.oceanCurrent = current;
    const float windAlignment = forwardBeforeTurn.x * windDirection.x + forwardBeforeTurn.z * windDirection.z;
    const float sideWindBeforeTurn = rightBeforeTurn.x * windDirection.x + rightBeforeTurn.z * windDirection.z;
    const float forwardCurrentBeforeTurn = forwardBeforeTurn.x * current.x + forwardBeforeTurn.z * current.y;
    const float sideCurrentBeforeTurn = rightBeforeTurn.x * current.x + rightBeforeTurn.z * current.y;
    const float headSea = Clamp01(-windAlignment);
    const float windPush = sailWind;
    const float sailRaised = g_game.mode == PlayerMode::ShipSteering && g_game.keys[VK_SHIFT] && throttle > 0.0f ? 1.14f : 1.0f;
    const float sailPower01 = SailPowerCurve(windAlignment);
    const float sailOpenFactor = ShipSailOpenFactor();
    if(throttle>0&&sailOpenFactor<.001f)PirateGraphics::helmDriveBlock="sails fully closed";
    // Wind still rewards a good heading, but manual throttle must remain useful
    // for the starter raft. The old full headwind load could cancel nearly all
    // thrust and make the first voyage feel stuck.
    const float headwindSailLoad = Clamp01(
        headSea * sailOpenFactor * (0.48f + windPush * 0.52f) * 0.62f);
    const float reefedDriveFactor = 0.46f + sailOpenFactor * 0.54f;
    const float sailDriveFactor = 0.28f + sailOpenFactor * 0.72f;
    const float sailEfficiency = std::clamp(
        (0.50f + sailPower01 * (0.64f + sailWind * 0.16f) * sailDriveFactor - headwindSailLoad * 0.28f - sailStorm * 0.06f) * sailRaised,
        0.30f,
        1.36f);
    g_game.shipSailEfficiency = sailEfficiency;
    g_game.shipSailPower01 = Clamp01(sailPower01 * sailWind * sailRaised * sailOpenFactor);
    const float headwindSpeedLimitFactor = 1.0f - headwindSailLoad * 0.20f;
    const float battleRiggingScale = IsShipBattleActive()
        ? std::clamp(0.18f + (g_game.playerRigging / std::max(1.0f, g_game.playerMaxRigging)) * 0.82f, 0.18f, 1.0f)
        : 1.0f;
    const float speedLimit = std::max(1.0f, std::min(kShipManualMaxSpeed, shipPhysics.maxSpeed) * SailorTravelMultiplier() * (0.72f + sailEfficiency * 0.28f) * headwindSpeedLimitFactor * battleRiggingScale * ShipBreachSpeedScale());
    g_game.shipRudder += (rudderInput - g_game.shipRudder) * std::min(handling.rudderResponse * dt, 1.0f);

    const float bowZ = ShipHullWaterlineBowZ();
    const XMFLOAT3 bow = ShipLocalToWorld({0.0f, 0.0f, bowZ}, g_game.shipPosition, g_game.shipYaw);
    const float bowCrest = ShipPhysicsWaveCrestAt(bow.x, bow.z, g_game.timeSeconds);
    const float bowWaveSet = OceanWaveSetAt(bow.x, bow.z, g_game.timeSeconds);
    const float bowNow = ShipPhysicsWaveHeightAt(bow.x, bow.z, g_game.timeSeconds);
    const float bowSoon = ShipPhysicsWaveHeightAt(
        bow.x + forwardBeforeTurn.x * 1.45f,
        bow.z + forwardBeforeTurn.z * 1.45f,
        g_game.timeSeconds + 0.18f);
    const float waveRise = std::max(0.0f, bowSoon - bowNow);
    float localForwardSpeed = g_game.shipVelocity.x * forwardBeforeTurn.x + g_game.shipVelocity.y * forwardBeforeTurn.z;
    float localSideSpeed = g_game.shipVelocity.x * rightBeforeTurn.x + g_game.shipVelocity.y * rightBeforeTurn.z;
    const ShipGroundingProbe grounding = SampleShipGrounding(shipPhysics);
    UpdateShipGroundingStatus(grounding, dt);
    const float speed01ForImpact = Clamp01(std::abs(localForwardSpeed) / std::max(speedLimit, 0.001f));
    const float stormVulnerability = ShipStormVulnerability01(shipPhysics);
    const float deepDraft = Clamp01((shipPhysics.draft - 0.42f) / 0.85f);
    const float bowRisePressure = Clamp01(waveRise * 1.80f);
    const float waveImpact = Clamp01(
        bowCrest * (0.54f + headSea * 0.22f) +
        bowWaveSet * (0.18f + headSea * 0.10f) +
        waveRise * (0.42f + headSea * 0.22f) +
        SeaWaveIntensity(g_game.timeSeconds) * 0.11f +
        sailStorm * (0.10f + stormVulnerability * 0.12f));
    const float impactDragScale =
        0.075f +
        headSea * 0.28f +
        sailStorm * (0.10f + stormVulnerability * 0.12f) +
        deepDraft * 0.14f +
        bowRisePressure * 0.10f +
        g_game.shipBowImpact * 0.08f +
        std::max(0.0f, 1.08f - shipPhysics.floatRatio) * 0.18f;
    const float impactDrag = waveImpact * speed01ForImpact * impactDragScale;
    g_game.oceanWaveImpact = waveImpact;
    g_game.oceanImpactDrag = impactDrag;
    g_game.oceanWaveSet = bowWaveSet;

    const float thrustAcceleration = throttle >= 0.0f ? handling.acceleration : handling.reverseAcceleration;
    const float windThrust = throttle > 0.0f ? sailEfficiency : 1.0f;
    g_game.shipEngineFuelWarningTimer = std::max(0.0f, g_game.shipEngineFuelWarningTimer - dt);
    float enginePropulsion = shipPhysics.enginePropulsion;
    if (throttle > 0.0f && enginePropulsion > 0.01f)
    {
        if (g_game.ship.fuel > 0)
        {
            const float fuelUse = dt * throttle * enginePropulsion * (0.030f + static_cast<float>(std::max(0, shipPhysics.engineModules)) * 0.010f);
            g_game.shipEngineFuelAccumulator += fuelUse;
            const int consumedFuel = static_cast<int>(g_game.shipEngineFuelAccumulator);
            if (consumedFuel > 0)
            {
                g_game.shipEngineFuelAccumulator -= static_cast<float>(consumedFuel);
                g_game.ship.fuel = std::max(0, g_game.ship.fuel - consumedFuel);
                g_game.shipPhysics.signature = 0;
                if (g_game.ship.fuel == 0)
                {
                    LogMessage(L"Engine fuel spent. Sailing on wind power.");
                }
            }
        }
        else
        {
            enginePropulsion = 0.0f;
            if (g_game.shipEngineFuelWarningTimer <= 0.0f)
            {
                LogMessage(L"Out of engine fuel.");
                g_game.shipEngineFuelWarningTimer = 5.0f;
            }
        }
    }
    const float minimumManualPropulsion = 0.72f;
    const float effectivePropulsion = throttle > 0.0f
        ? std::clamp(
            shipPhysics.sailPropulsion * std::max(0.24f, 0.52f + std::max(0.0f, windThrust - 0.46f) * reefedDriveFactor - headwindSailLoad * 0.20f) +
                enginePropulsion,
            minimumManualPropulsion,
            2.60f)
        : shipPhysics.propulsion;
    const float fixedSailDrive = throttle>0.0f ? sailOpenFactor : 1.0f;
    localForwardSpeed += throttle * thrustAcceleration * effectivePropulsion * fixedSailDrive * SailorTravelMultiplier() * ShipBreachSpeedScale() * dt;
    if (throttle > 0.0f && headwindSailLoad > 0.001f && localForwardSpeed > 0.0f)
    {
        const float clothBrake = headwindSailLoad * (0.34f + windPush * 0.28f);
        localForwardSpeed -= localForwardSpeed * std::min(clothBrake * dt, 0.72f);
    }
    const float manualPower = Clamp01(std::abs(throttle) + std::abs(rudderInput) * 0.35f);
    const float anchorHold01 = Clamp01(g_game.shipAnchorDrop);
    const float anchorGrip01 = hasAnchor
        ? SmoothStep01(anchorHold01) * Clamp01(0.55f + shipPhysics.anchorHold * 0.70f)
        : 0.0f;
    const float passiveScale = (1.0f - anchorGrip01) * (1.0f - manualPower * 0.68f);
    bool passiveDriftActive = false;
    if (passiveScale > 0.001f)
    {
        const float seaEnergy = Clamp01(
            SeaWaveIntensity(g_game.timeSeconds) * 0.52f +
            bowWaveSet * 0.26f +
            sailWind * 0.12f +
            sailStorm * 0.30f);
        const float sailWeatherOpen = 0.16f + sailOpenFactor * 0.84f;
        const float downwind = std::max(0.0f, windAlignment);
        const float targetForwardDrift =
            forwardCurrentBeforeTurn * 0.64f +
            windPush * sailWeatherOpen * (windAlignment * 0.060f + downwind * 0.135f) +
            seaEnergy * windAlignment * 0.070f;
        const float targetSideDrift =
            sideCurrentBeforeTurn * 0.64f +
            sideWindBeforeTurn * windPush * (0.065f + sailWeatherOpen * 0.075f) +
            seaEnergy * sideWindBeforeTurn * 0.050f;
        const float follow = std::min(dt * (0.38f + windPush * 0.30f + seaEnergy * 0.24f), 1.0f) * passiveScale;
        const float maxPassiveSpeed = kShipManualMaxSpeed * (0.045f + windPush * 0.022f + seaEnergy * 0.018f);
        passiveDriftActive = std::abs(targetForwardDrift) + std::abs(targetSideDrift) > 0.012f;
        localForwardSpeed += std::clamp(targetForwardDrift - localForwardSpeed, -maxPassiveSpeed, maxPassiveSpeed) * follow;
        localSideSpeed += std::clamp(targetSideDrift - localSideSpeed, -maxPassiveSpeed, maxPassiveSpeed) * follow;
    }
    if (g_game.keys[VK_SPACE])
    {
        localForwardSpeed -= localForwardSpeed * std::min(handling.brakeForward * dt, 1.0f);
        localSideSpeed -= localSideSpeed * std::min(handling.brakeSide * dt, 1.0f);
    }
    if (g_game.shipAnchorDeployed || g_game.shipAnchorDrop > 0.05f)
    {
        const float anchorGrip = Clamp01(g_game.shipAnchorDrop) * (1.6f + shipPhysics.anchorHold * 1.4f);
        localForwardSpeed -= localForwardSpeed * std::min(anchorGrip * 3.8f * dt, 1.0f);
        localSideSpeed -= localSideSpeed * std::min(anchorGrip * 4.6f * dt, 1.0f);
        g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min(anchorGrip * 3.2f * dt, 1.0f);
    }

    const float forwardDrag = (shipPhysics.forwardDrag * localForwardSpeed +
        kShipQuadraticDrag * localForwardSpeed * std::abs(localForwardSpeed) * (0.72f + shipPhysics.draft * 0.40f));
    const float sideDrag = (shipPhysics.sideDrag * localSideSpeed +
        0.052f * localSideSpeed * std::abs(localSideSpeed));
    localForwardSpeed -= forwardDrag * dt;
    localSideSpeed -= sideDrag * dt;
    localForwardSpeed -= localForwardSpeed * impactDrag * dt;
    const float impactSideDrag = impactDrag * (0.26f + headSea * 0.20f + bowRisePressure * 0.12f);
    localSideSpeed -= localSideSpeed * impactSideDrag * dt;
    ApplyShipGroundingResistance(
        grounding,
        dt,
        forwardBeforeTurn,
        rightBeforeTurn,
        localForwardSpeed,
        localSideSpeed);

    localForwardSpeed = std::clamp(localForwardSpeed, -speedLimit * handling.reverseSpeedFraction, speedLimit);
    localSideSpeed = std::clamp(localSideSpeed, -speedLimit * 0.30f, speedLimit * 0.30f);
    if (shipPhysics.floatRatio < 1.0f)
    {
        const float sinkPenalty = std::min(0.95f, (1.0f - shipPhysics.floatRatio) * 1.65f);
        localForwardSpeed *= 1.0f - sinkPenalty * dt;
        localSideSpeed *= 1.0f - sinkPenalty * dt;
    }
    if (!passiveDriftActive &&
        std::abs(localForwardSpeed) < 0.018f &&
        std::abs(localSideSpeed) < 0.018f &&
        std::abs(throttle) < 0.001f)
    {
        localForwardSpeed = 0.0f;
        localSideSpeed = 0.0f;
    }

    const float incomingYawRate = g_game.shipAngularVelocity;
    const float speedTurnAuthority = handling.lowSpeedAuthority + Clamp01(std::abs(localForwardSpeed) / std::max(speedLimit, 0.001f)) * 1.02f;
    const float reverseTurn = localForwardSpeed < -0.05f ? -1.0f : 1.0f;
    const float rudderTorque = g_game.shipRudder * kShipRudderTorque * shipPhysics.steering * speedTurnAuthority * reverseTurn * handling.torqueScale;
    g_game.shipAngularVelocity += rudderTorque * dt;
    g_game.shipAngularVelocity += throttle * windThrust * shipPhysics.propulsionYawBias * dt;
    const float imbalanceTorque = std::clamp(shipPhysics.listBalance * 0.012f - shipPhysics.trimBalance * g_game.shipRudder * 0.004f, -0.10f, 0.10f);
    g_game.shipAngularVelocity += imbalanceTorque * dt;
    const float impactYawDamping = impactDrag * (0.10f + headSea * 0.10f + bowRisePressure * 0.04f);
    g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min(impactYawDamping * dt, 0.45f);
    const float angularDrag = shipPhysics.angularDrag + std::abs(localForwardSpeed) * kShipAngularWaterDrag;
    g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min(angularDrag * dt, 1.0f);
    const float angularLimit = std::min(handling.maxYawRate,
        kShipMaxAngularVelocity * std::clamp(0.70f + shipPhysics.steering * 0.28f, 0.55f, 1.35f));
    g_game.shipAngularVelocity = std::clamp(g_game.shipAngularVelocity, -angularLimit, angularLimit);

    if(Tidebreak::HelmActive()){
        // Playable battles supply a whole rudder model. Applying the voyage
        // torque as well allows pivoting with furled sails and zero headway.
        if(Tidebreak::Playable())g_game.shipAngularVelocity=incomingYawRate;
        Tidebreak::Handling(localForwardSpeed,rudderInput,dt,bowNow-bowSoon);
    }
    const float desiredYaw = std::abs(g_game.shipAngularVelocity) > 0.0005f
        ? WrapAngle(g_game.shipYaw + g_game.shipAngularVelocity * dt)
        : g_game.shipYaw;
    const XMFLOAT3 forward = ShipForward(desiredYaw);
    const XMFLOAT3 right = ShipRight(desiredYaw);
    const float sideWind = right.x * windDirection.x + right.z * windDirection.z;
    const float sideCurrent = right.x * current.x + right.z * current.y;
    const float steerAuthority = Clamp01(std::abs(localForwardSpeed) / std::max(speedLimit, 0.001f));
    const float leeway = (sideWind * sailWind * (0.10f + sailStorm * (0.08f + stormVulnerability * 0.06f)) + sideCurrent * 0.34f) *
        (0.35f + steerAuthority * 0.65f) * (1.0f + std::max(0.0f, 1.0f - shipPhysics.stability) * 0.45f);
    localSideSpeed += leeway * dt;
    g_game.oceanLeeway = localSideSpeed;

    g_game.shipVelocity = {
        forward.x * localForwardSpeed + right.x * localSideSpeed,
        forward.z * localForwardSpeed + right.z * localSideSpeed};
    g_game.shipSpeed = localForwardSpeed;
    const float debugShipSpeedScale = g_game.debugShipSpeed10x ? kDebugShipSpeedMultiplier : 1.0f;
    const float currentInfluence = (g_game.mode == PlayerMode::ShipSteering ? 0.16f : 0.08f) * (1.0f - anchorGrip01);
    XMFLOAT3 desiredPosition = g_game.shipPosition;
    desiredPosition.x += g_game.shipVelocity.x * dt * debugShipSpeedScale;
    desiredPosition.z += g_game.shipVelocity.y * dt * debugShipSpeedScale;
    desiredPosition.x += current.x * currentInfluence * dt;
    desiredPosition.z += current.y * currentInfluence * dt;
    const float worldLimit = static_cast<float>(kWorldGridRadius) * kWorldGridStep;
    desiredPosition.x = std::clamp(desiredPosition.x, -worldLimit, worldLimit);
    desiredPosition.z = std::clamp(desiredPosition.z, -worldLimit, worldLimit);
    MoveShipWithTerrainCollision(desiredPosition, desiredYaw);

    SyncShipGridFromWorldPosition();

    MarkCurrentGridVisited();
}

void QueueWaterImpact(
    WaterWakeKind kind,
    const XMFLOAT3& position,
    float yaw,
    float intensity,
    float width,
    float length,
    uint32_t source)
{
    const bool isImpact = kind == WaterWakeKind::ImpactSplash;
    const bool isDroplet = kind == WaterWakeKind::DropletLanding;
    const bool isRipple = kind == WaterWakeKind::Ripple;
    const bool isSideContact = kind == WaterWakeKind::SideContact;
    if (!isImpact && !isDroplet && !isRipple && !isSideContact)
    {
        return;
    }

    const float eventIntensity = Clamp01(intensity);
    const XMFLOAT2 eventForward{std::sin(yaw), std::cos(yaw)};
    const XMFLOAT2 eventRight{std::cos(yaw), -std::sin(yaw)};
    const float halfSegment = isSideContact
        ? std::max(0.16f, length * 0.34f)
        : (isImpact ? std::max(0.12f, width * 0.32f) : std::max(0.05f, length * 0.18f));
    const XMFLOAT2 segmentDirection = isImpact ? eventRight : eventForward;

    WakeWaveImpulse impulse;
    impulse.source = source;
    impulse.start = {
        position.x - segmentDirection.x * halfSegment,
        position.z - segmentDirection.y * halfSegment};
    impulse.end = {
        position.x + segmentDirection.x * halfSegment,
        position.z + segmentDirection.y * halfSegment};
    impulse.radius = std::max(
        isDroplet ? 0.24f : 0.30f,
        width * (isImpact ? 0.64f : (isSideContact ? 0.48f : 0.56f)));
    impulse.heightImpulse =
        (isImpact ? 0.0040f : (isDroplet ? 0.0012f : 0.0018f)) +
        eventIntensity * (isImpact ? 0.0140f : (isDroplet ? 0.0042f : 0.0055f));
    impulse.velocityImpulse =
        (isImpact ? 0.060f : (isDroplet ? 0.018f : 0.026f)) +
        eventIntensity * (isImpact ? 0.260f : (isDroplet ? 0.095f : 0.125f));
    impulse.aeration = Clamp01(
        (isImpact ? 0.34f : (isDroplet ? 0.16f : (isSideContact ? 0.14f : 0.035f))) +
        eventIntensity * (isImpact ? 0.58f : (isDroplet ? 0.42f : (isSideContact ? 0.34f : 0.08f))));
    QueueRebuiltWakeImpact(impulse);
    ++g_game.waterImpactSerial;
}

void AddWaterWake(
    WaterWakeKind kind,
    const XMFLOAT3& position,
    float yaw,
    float duration,
    float intensity,
    float width,
    float length,
    uint32_t source)
{
    if (intensity <= 0.025f || duration <= 0.05f)
    {
        return;
    }

    QueueWaterImpact(kind, position, yaw, intensity, width, length, source);
}

// One frame-local source of truth for CPU ship/water queries. Ocean spectrum
// evaluation is substantially more expensive than the lookup, and several
// systems often ask for the same particle/contact position in one update.
// Keep this outside GameState: it is transient derived data and must never be
// serialized or migrated with saves.
#include "gameplay/ships/pirate_ship_water_cache_original_cpu.h"

void BeginShipWaterFrameCache()
{
    BeginShipWaterFrameCacheOriginalCpu(ShipWaterDefaultSourcesOriginalCpu{});
}

ShipWaterFrameCacheEntry& CachedShipWaterFrameEntry(float x, float z)
{
    return CachedShipWaterFrameEntryOriginalCpu(ShipWaterDefaultSourcesOriginalCpu{},x,z);
}

const OceanSample& CachedShipPhysicsWaveSampleAt(float x, float z)
{
    return CachedShipPhysicsWaveSampleAtOriginalCpu(ShipWaterDefaultSourcesOriginalCpu{},x,z);
}

float CachedShipPhysicsWaveHeightAt(float x, float z)
{
    return CachedShipPhysicsWaveHeightAtOriginalCpu(ShipWaterDefaultSourcesOriginalCpu{},x,z);
}

float CachedShipVisibleWaterHeightAt(float x, float z)
{
    return CachedShipVisibleWaterHeightAtOriginalCpu(ShipWaterDefaultSourcesOriginalCpu{},x,z);
}

void AddBowImpactSplash(const XMFLOAT3& position, float yaw, float impact, float hullHalfWidth)
{
    // The new contact event owns the VFX and wake impulse. The caller remains
    // the sole owner of the established ship-motion feedback.
    if (g_game.debugRebuiltShipSplashEnabled) return;
    if (impact <= 0.05f)
    {
        return;
    }

    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 origin{
        position.x + forward.x * (0.34f + impact * 0.36f),
        0.055f,
        position.z + forward.z * (0.34f + impact * 0.36f)};
    AddWaterWake(
        WaterWakeKind::ImpactSplash,
        origin,
        yaw,
        1.35f + impact * 0.55f,
        Clamp01(0.12f + impact * 0.24f),
        std::max(0.46f, hullHalfWidth * (0.70f + impact * 0.18f)),
        1.15f + impact * 1.50f);

    const XMFLOAT3 mistPosition{origin.x, 0.38f + impact * 0.34f, origin.z};
    g_game.effects.push_back({mistPosition, Color(0.68f, 0.82f, 0.86f), 0.0f, 0.26f + impact * 0.10f, 0.52f + impact * 0.42f});
}

void AddSideImpactSplash(const XMFLOAT3& position, float yaw, float side, float impact)
{
    if (g_game.debugRebuiltShipSplashEnabled) return;
    if (impact <= 0.05f)
    {
        return;
    }

    const XMFLOAT3 right = ShipRight(yaw);
    const XMFLOAT3 origin{
        position.x + right.x * side * (0.18f + impact * 0.24f),
        0.052f,
        position.z + right.z * side * (0.18f + impact * 0.24f)};
    AddWaterWake(
        WaterWakeKind::ImpactSplash,
        origin,
        yaw + side * (0.34f + impact * 0.22f),
        1.18f + impact * 0.45f,
        Clamp01(0.10f + impact * 0.22f),
        0.34f + impact * 0.36f,
        1.32f + impact * 1.25f);

    const XMFLOAT3 mistPosition{origin.x, 0.30f + impact * 0.30f, origin.z};
    g_game.effects.push_back({mistPosition, Color(0.64f, 0.80f, 0.86f), 0.0f, 0.20f + impact * 0.10f, 0.44f + impact * 0.36f});
}

void UpdateBowImpactEvents(float dt)
{
    g_game.shipBowImpactCooldown = std::max(0.0f, g_game.shipBowImpactCooldown - dt);
    g_game.shipBowImpactImpulse = std::max(0.0f, g_game.shipBowImpactImpulse - dt * 2.8f);
    if (g_game.scene != SceneKind::WorldMap || g_game.shipBattleActive)
    {
        g_game.shipBowPointAboveWater = {};
        return;
    }

    const float storm = g_game.stormOcean.stormIntensity;
    const float sea = SeaWaveIntensity(g_game.timeSeconds);
    if (storm < 0.18f && sea < 0.50f)
    {
        return;
    }

    const float bowZ = ShipHullWaterlineBowZ();
    const float hullLength = std::max(1.0f, bowZ - ShipHullWaterlineSternZ());
    const float bowHalfWidth = ShipHullWaterlineHalfWidthAtZ(bowZ - hullLength * 0.045f);
    const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
    const XMFLOAT3 right = ShipRight(g_game.shipYaw);
    const float speed01 = Clamp01(ShipVelocityMagnitude() / std::max(kShipManualMaxSpeed, 0.001f));
    const float localXs[3] = {0.0f, -bowHalfWidth * 0.56f, bowHalfWidth * 0.56f};
    const float localZs[3] = {bowZ + 0.10f, bowZ - hullLength * 0.045f, bowZ - hullLength * 0.045f};
    float strongestImpact = 0.0f;
    XMFLOAT3 strongestPoint{0.0f, 0.0f, 0.0f};

    for (int i = 0; i < 3; ++i)
    {
        const float localX = localXs[i];
        const float localZ = localZs[i];
        const XMFLOAT3 world = ShipVisualLocalToWorld({localX, ShipHullPhysicsLocalY() - 0.04f, localZ}, g_game.shipPosition, g_game.shipYaw);
        const XMFLOAT3 pointVelocity{
            g_game.shipVelocity.x + right.x * (g_game.shipAngularVelocity * localZ) - forward.x * (g_game.shipAngularVelocity * localX),
            g_game.shipBuoyancyBobVelocity +
                g_game.shipBuoyancyPitchVelocity * localZ -
                g_game.shipBuoyancyRollVelocity * localX,
            g_game.shipVelocity.y + right.z * (g_game.shipAngularVelocity * localZ) - forward.z * (g_game.shipAngularVelocity * localX)};
        const float water = CachedShipPhysicsWaveHeightAt(world.x, world.z);
        const float depth = water - world.y;
        const float downwardSpeed = std::max(0.0f, -pointVelocity.y);
        const bool aboveNow = depth <= 0.02f;
        const float depthFactor = Clamp01((depth - 0.10f) / (0.52f + storm * 0.18f));
        const float velocityFactor = Clamp01((downwardSpeed - 0.16f) / (0.92f + storm * 0.16f));
        const float impact = depthFactor * velocityFactor * (0.62f + speed01 * 0.52f + storm * 0.30f);

        if (g_game.shipBowPointAboveWater[static_cast<size_t>(i)] && impact > strongestImpact)
        {
            strongestImpact = impact;
            strongestPoint = world;
        }
        g_game.shipBowPointAboveWater[static_cast<size_t>(i)] = aboveNow;
    }

    if (strongestImpact <= 0.22f || g_game.shipBowImpactCooldown > 0.0f)
    {
        return;
    }

    const float impact = Clamp01(strongestImpact);
    g_game.shipBowImpact = std::max(g_game.shipBowImpact, impact);
    g_game.shipBowImpactImpulse = std::max(g_game.shipBowImpactImpulse, impact);
    g_game.oceanWaveImpact = std::max(g_game.oceanWaveImpact, 0.48f + impact * 0.42f);
    g_game.oceanImpactDrag = std::max(g_game.oceanImpactDrag, impact * (0.12f + storm * 0.08f));
    g_game.shipBuoyancyBobVelocity -= impact * (0.16f + storm * 0.08f);
    g_game.shipBuoyancyPitchVelocity += impact * (0.055f + speed01 * 0.035f);

    const float forwardSpeed = g_game.shipVelocity.x * forward.x + g_game.shipVelocity.y * forward.z;
    if (forwardSpeed > 0.05f)
    {
        const float dragImpulse = std::min(forwardSpeed * 0.18f, impact * (0.18f + storm * 0.12f));
        g_game.shipVelocity.x -= forward.x * dragImpulse;
        g_game.shipVelocity.y -= forward.z * dragImpulse;
        g_game.shipSpeed = std::max(0.0f, g_game.shipSpeed - dragImpulse);
    }
    const float impactSide =
        (strongestPoint.x - g_game.shipPosition.x) * right.x +
        (strongestPoint.z - g_game.shipPosition.z) * right.z;
    // Forward drag on an off-centre bow creates yaw proportional to its lever
    // arm. A centre hit has no yaw; the old sign-only branch always turned it.
    if (forwardSpeed > 0.05f)
    {
        const float bowLever = std::clamp(impactSide/std::max(bowHalfWidth,0.10f),-1.0f,1.0f);
        g_game.shipAngularVelocity += bowLever * impact * 0.018f;
    }

    if (impact > 0.48f)
    {
        g_game.screenWaterSplash = std::max(g_game.screenWaterSplash, Clamp01((impact - 0.38f) / 0.62f) * 0.72f);
        g_game.screenWaterWetness = std::max(g_game.screenWaterWetness, 0.28f + impact * 0.42f);
        g_game.screenWaterSide = impactSide >= 0.0f ? 1.0f : -1.0f;
        g_game.screenWaterSeed += 0.91f + impact * 1.37f;
    }

    AddBowImpactSplash(strongestPoint, g_game.shipYaw, impact, bowHalfWidth);
    g_game.shipBowImpactCooldown = 0.42f;
}

void UpdateSideImpactEvents(float dt)
{
    g_game.shipSideImpactCooldown = std::max(0.0f, g_game.shipSideImpactCooldown - dt);
    g_game.shipSideImpactImpulse = std::max(0.0f, g_game.shipSideImpactImpulse - dt * 2.35f);
    g_game.shipSideImpact += (0.0f - g_game.shipSideImpact) * (1.0f - std::exp(-dt * 4.0f));
    if (g_game.shipSideImpactImpulse <= 0.001f)
    {
        g_game.shipSideImpactSide += (0.0f - g_game.shipSideImpactSide) * (1.0f - std::exp(-dt * 3.2f));
    }
    if (g_game.scene != SceneKind::WorldMap || g_game.shipBattleActive)
    {
        g_game.shipSidePointAboveWater = {};
        return;
    }

    const float storm = g_game.stormOcean.stormIntensity;
    const float sea = SeaWaveIntensity(g_game.timeSeconds);
    if (storm < 0.12f && sea < 0.42f)
    {
        return;
    }

    const float bowZ = ShipHullWaterlineBowZ();
    const float sternZ = ShipHullWaterlineSternZ();
    const float hullLength = std::max(1.0f, bowZ - sternZ);
    const float sampleZs[2] = {
        sternZ + hullLength * 0.40f,
        sternZ + hullLength * 0.68f};
    const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
    const XMFLOAT3 right = ShipRight(g_game.shipYaw);
    const float speed01 = Clamp01(ShipVelocityMagnitude() / std::max(kShipManualMaxSpeed, 0.001f));
    float strongestImpact = 0.0f;
    float strongestSide = 0.0f;
    XMFLOAT3 strongestPoint{0.0f, 0.0f, 0.0f};

    for (int zIndex = 0; zIndex < 2; ++zIndex)
    {
        const float localZ = sampleZs[zIndex];
        const float halfWidth = ShipHullWaterlineHalfWidthAtZ(localZ);
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            const float side = sideIndex == 0 ? -1.0f : 1.0f;
            const float localX = side * (halfWidth + 0.05f);
            const int pointIndex = zIndex * 2 + sideIndex;
            const XMFLOAT3 world = ShipVisualLocalToWorld({localX, ShipHullPhysicsLocalY() - 0.03f, localZ}, g_game.shipPosition, g_game.shipYaw);
            const XMFLOAT3 pointVelocity{
                g_game.shipVelocity.x + right.x * (g_game.shipAngularVelocity * localZ) - forward.x * (g_game.shipAngularVelocity * localX),
                g_game.shipBuoyancyBobVelocity +
                    g_game.shipBuoyancyPitchVelocity * localZ -
                    g_game.shipBuoyancyRollVelocity * localX,
                g_game.shipVelocity.y + right.z * (g_game.shipAngularVelocity * localZ) - forward.z * (g_game.shipAngularVelocity * localX)};
            const float water = CachedShipPhysicsWaveHeightAt(world.x, world.z);
            const float depth = water - world.y;
            const float sideSpeed =
                pointVelocity.x * right.x * side +
                pointVelocity.z * right.z * side;
            const float downwardSpeed = std::max(0.0f, -pointVelocity.y);
            const bool aboveNow = depth <= 0.025f;
            const float depthFactor = Clamp01((depth - 0.08f) / (0.46f + storm * 0.18f));
            const float verticalFactor = Clamp01((downwardSpeed - 0.10f) / (0.72f + storm * 0.14f));
            const float lateralFactor = Clamp01((std::max(0.0f, -sideSpeed) - 0.05f) / (1.65f + storm * 0.35f));
            const float impact = depthFactor *
                (0.54f + verticalFactor * 0.30f + lateralFactor * 0.34f) *
                (0.52f + speed01 * 0.30f + storm * 0.28f + sea * 0.12f);

            if (g_game.shipSidePointAboveWater[static_cast<size_t>(pointIndex)] && impact > strongestImpact)
            {
                strongestImpact = impact;
                strongestSide = side;
                strongestPoint = world;
            }
            g_game.shipSidePointAboveWater[static_cast<size_t>(pointIndex)] = aboveNow;
        }
    }

    if (strongestImpact <= 0.18f || g_game.shipSideImpactCooldown > 0.0f)
    {
        return;
    }

    const float impact = Clamp01(strongestImpact);
    g_game.shipSideImpact = std::max(g_game.shipSideImpact, impact);
    g_game.shipSideImpactImpulse = std::max(g_game.shipSideImpactImpulse, impact);
    g_game.shipSideImpactSide = strongestSide;
    g_game.oceanWaveImpact = std::max(g_game.oceanWaveImpact, 0.34f + impact * 0.36f);
    g_game.oceanImpactDrag = std::max(g_game.oceanImpactDrag, impact * (0.055f + storm * 0.05f));
    g_game.shipBuoyancyBobVelocity -= impact * (0.055f + storm * 0.035f);
    g_game.shipBuoyancyRollVelocity += strongestSide * impact * (0.080f + speed01 * 0.030f + storm * 0.025f);
    // A real side impact also moves the hull away from the struck side.
    // Bound only the new wave impulse, never clamp away existing wind/current
    // velocity or steering input. Cooldown below limits repeated impulses.
    const float pushSign = -strongestSide;
    const float sideSpeed = g_game.shipVelocity.x*right.x+g_game.shipVelocity.y*right.z;
    const float sideImpulse = std::min(impact*(0.08f+Clamp01(storm)*0.08f),
        std::max(0.0f,0.28f-sideSpeed*pushSign));
    g_game.shipVelocity.x += right.x*pushSign*sideImpulse;
    g_game.shipVelocity.y += right.z*pushSign*sideImpulse;
    // Yaw moment is local forward distance * lateral impulse. A wave striking
    // the aft half turns the bow oppositely to the same wave at the fore half.
    const float forwardLever = std::clamp(
        ((strongestPoint.x-g_game.shipPosition.x)*forward.x+
            (strongestPoint.z-g_game.shipPosition.z)*forward.z)/std::max(0.5f,hullLength*0.5f),-1.0f,1.0f);
    g_game.shipAngularVelocity += std::clamp(forwardLever*pushSign*sideImpulse*0.08f,-0.012f,0.012f);
    g_game.shipSpeed = g_game.shipVelocity.x*forward.x+g_game.shipVelocity.y*forward.z;
    AddSideImpactSplash(strongestPoint, g_game.shipYaw, strongestSide, impact);
    g_game.shipSideImpactCooldown = 0.36f;
}

#include "gameplay/ships/pirate_ship_water_response_original_cpu.h"

void EmitShipWaterResponse(float dt)
{
    EmitShipWaterResponseOriginalCpu(ShipWaterResponseDefaultSourcesOriginalCpu{},dt);
}

void UpdateShipLadderWetness(float dt)
{
    if (g_game.scene != SceneKind::WorldMap)
    {
        g_shipAsset.ladderWetness = {};
        g_shipAsset.ladderWetnessInitialized = false;
        return;
    }
    if (g_shipAsset.ladderWetnessInitialized && dt <= 0.0f) return;
    const auto previous = g_shipAsset.ladderWetness;
    const float elapsed = std::max(0.0f,dt);
    const float retain = std::exp(-elapsed/36.0f);
    const float rain = Clamp01(g_game.surfaceWetness)*0.82f;
    const XMMATRIX sourceToWorld = XMMatrixScaling(kFixedShipAssetScale,kFixedShipAssetScale,kFixedShipAssetScale)*
        ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
    {
        const int side = sideIndex == 0 ? -1 : 1;
        const bool deployed = ShipBoardingLadderDeployed(0, side);
        const auto& pose = CurrentShipLadderPose(side);
        for (int node = 0; node < kShipLadderNodes; ++node)
        {
            for (int rope = 0; rope < 2; ++rope)
            {
                const auto read = [rope](XMFLOAT2 value) { return rope == 0 ? value.x : value.y; };
                const auto& frame = pose.nodes[node];
                const XMFLOAT3 local = LadderAdd(frame.center,LadderScale(frame.forward,rope == 0 ? -0.56f : 0.56f));
                XMFLOAT3 world;
                XMStoreFloat3(&world,XMVector3TransformCoord(XMLoadFloat3(&local),sourceToWorld));
                float waterSoak = 0.0f;
                if (deployed && ShipWake::WetAt({world.x,world.z}) > 0.0f)
                    waterSoak = SmoothStep01((CachedShipVisibleWaterHeightAt(world.x,world.z)-world.y+0.015f)/0.08f);
                // Read the previous frame on both ropes, so capillary spread
                // is symmetric and independent of iteration order.
                float neighbor = 0.0f;
                if (node > 0) neighbor = std::max(neighbor,read(previous[sideIndex][node-1]));
                if (node+1 < kShipLadderNodes) neighbor = std::max(neighbor,read(previous[sideIndex][node+1]));
                const float oldValue = read(previous[sideIndex][node]);
                const float target = std::max(std::max(waterSoak,rain),neighbor*0.65f);
                const float absorb = 1.0f-std::exp(-elapsed*(waterSoak > oldValue ? 12.0f : 0.65f));
                const float value = g_shipAsset.ladderWetnessInitialized
                    ? std::max(oldValue*retain,oldValue+(target-oldValue)*absorb) : std::max(waterSoak,rain);
                XMFLOAT2& result = g_shipAsset.ladderWetness[sideIndex][node];
                (rope == 0 ? result.x : result.y) = Clamp01(value);
            }
        }
    }
    g_shipAsset.ladderWetnessInitialized = true;
}

void UpdateShipTimberWaveWetness(float dt)
{
    if (g_game.scene != SceneKind::WorldMap || g_game.shipBattleActive)
    {
        g_shipTimberWaveWetness = {};
        return;
    }
    auto& wetness = g_shipTimberWaveWetness;
    const auto washGrid = CurrentShipTimberWashGrid();
    if (wetness.initialized && dt <= 0.0f) return;
    const float retain = std::exp(-std::max(0.0f,dt)/18.0f);
    for (int station=0; station<9; ++station)
    {
        const float z = (washGrid.x+station*washGrid.y)*kFixedShipAssetScale;
        const auto section = FixedShipSectionAtZ(z);
        for (int level=0; level<8; ++level)
        {
            const float y = (washGrid.z+level*washGrid.w)*kFixedShipAssetScale;
            XMFLOAT4& packed = wetness.samples[station*4+level/2];
            for (int side=0; side<2; ++side)
            {
                float& value = level%2 == 0 ? (side == 0 ? packed.x : packed.y)
                    : (side == 0 ? packed.z : packed.w);
                value *= retain;
                if (y < section.bottom || y > section.top) continue;
                const float x = (side == 0 ? -1.0f : 1.0f)*FixedShipHullHalfWidthAtHeight(z,y);
                const XMFLOAT3 point = ShipVisualLocalToWorld({x,y,z},g_game.shipPosition,g_game.shipYaw);
                if (ShipWake::WetAt({point.x,point.z}) <= 0.0f) continue;
                const float water = CachedShipVisibleWaterHeightAt(point.x,point.z);
                const float soaked = SmoothStep01((water-point.y+0.02f)/0.07f);
                value = std::max(value,soaked);
            }
        }
    }
    wetness.initialized = true;
}

template<typename WaterHeight>
FixedShipWaterSupportFit FitFixedShipDistributedSupport(WaterHeight water)
{
    return FitFixedShipDistributedSupportOriginalCpu(water);
}

#include "gameplay/ships/pirate_ship_buoyancy_original_cpu.h"

void UpdateShipBuoyancy(float dt)
{
    UpdateShipBuoyancyOriginalCpu(ShipBuoyancyDefaultSourcesOriginalCpu{},dt);
}

void UpdateArrivalTransition(float dt)
{
    if (!g_game.arrivalTransitionActive)
    {
        return;
    }

    g_game.arrivalTransitionTimer += dt;
    const float halfDuration = std::max(g_game.arrivalTransitionDuration * 0.5f, 0.001f);
    if (!g_game.arrivalTransitionSceneSwitched && g_game.arrivalTransitionTimer >= halfDuration)
    {
        g_game.arrivalTransitionSceneSwitched = true;
        EnterCurrentGridScene();
    }

    if (g_game.arrivalTransitionTimer >= g_game.arrivalTransitionDuration)
    {
        g_game.arrivalTransitionActive = false;
        g_game.arrivalTransitionSceneSwitched = false;
        g_game.arrivalTransitionTimer = 0.0f;
    }
}

float FollowCameraMinimumY(const XMFLOAT3& position)
{
    if (IsLocalCombatScene())
    {
        return ShipAreaGroundY(ShipAreaForY(g_game.captainY)) + 0.28f;
    }
    if (IsWorldIslandWalk())
    {
        return SceneSupportGroundY(position, kWorldIslandFallGroundY) + 0.32f;
    }
    return -1000.0f;
}

XMFLOAT3 ResolveFollowCameraPosition(const XMFLOAT3& focus, const XMFLOAT3& desired, float radius)
{
    g_game.cameraOccluded = false;
    g_game.cameraOcclusionAmount = 0.0f;

    XMFLOAT3 impact{};
    if (!SceneSegmentHitsSolid(focus, desired, radius, &impact))
    {
        XMFLOAT3 clearPosition = desired;
        clearPosition.y = std::max(clearPosition.y, FollowCameraMinimumY(clearPosition));
        return clearPosition;
    }

    const float dx = desired.x - focus.x;
    const float dy = desired.y - focus.y;
    const float dz = desired.z - focus.z;
    const float desiredLength = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (desiredLength <= 0.001f)
    {
        return desired;
    }

    const float hitDx = impact.x - focus.x;
    const float hitDy = impact.y - focus.y;
    const float hitDz = impact.z - focus.z;
    const float hitLength = std::sqrt(hitDx * hitDx + hitDy * hitDy + hitDz * hitDz);
    const float safeLength = std::clamp(hitLength - 0.30f, 0.42f, desiredLength);
    const float t = safeLength / desiredLength;

    g_game.cameraOccluded = true;
    g_game.cameraOcclusionAmount = Clamp01(1.0f - t);
    XMFLOAT3 resolved{
        focus.x + dx * t,
        focus.y + dy * t,
        focus.z + dz * t};
    resolved.y = std::max(resolved.y, FollowCameraMinimumY(resolved));
    return resolved;
}

XMFLOAT3 ApplyPlayerCameraOcclusionRecovery(
    const XMFLOAT3& focus,
    const XMFLOAT3& resolved,
    float dt)
{
    const float dx = resolved.x - focus.x;
    const float dy = resolved.y - focus.y;
    const float dz = resolved.z - focus.z;
    const float targetDistance = std::sqrt(dx * dx + dy * dy + dz * dz);
    g_game.playerCameraArmTargetDistance = targetDistance;

    if (targetDistance <= 0.001f)
    {
        g_game.playerCameraArmDistance = targetDistance;
        g_game.playerCameraArmInitialized = true;
        g_game.playerCameraOcclusionRecoveryActive = false;
        return resolved;
    }

    if (!g_game.debugPlayerCameraOcclusionRecoveryEnabled ||
        g_game.mode == PlayerMode::Swimming ||
        !g_game.cameraDesiredInitialized ||
        !g_game.playerCameraArmInitialized)
    {
        g_game.playerCameraArmDistance = targetDistance;
        g_game.playerCameraArmInitialized = true;
        g_game.playerCameraOcclusionRecoveryActive = false;
        return resolved;
    }

    if (targetDistance <= g_game.playerCameraArmDistance)
    {
        // Never smooth toward a newly detected obstruction. The camera arm
        // contracts immediately so visual polish cannot permit wall clipping.
        g_game.playerCameraOcclusionContractedThisFrame =
            targetDistance + 0.005f < g_game.playerCameraArmDistance;
        g_game.playerCameraArmDistance = targetDistance;
        g_game.playerCameraOcclusionRecoveryActive = false;
        return resolved;
    }

    const float aimTightness = Clamp01(g_game.playerRangedAimBlend);
    const float recoveryResponse = 6.5f + aimTightness * 11.5f;
    const float recoveryBlend = 1.0f - std::exp(-dt * recoveryResponse);
    g_game.playerCameraArmDistance +=
        (targetDistance - g_game.playerCameraArmDistance) * recoveryBlend;
    g_game.playerCameraArmDistance = std::min(
        g_game.playerCameraArmDistance,
        targetDistance);
    g_game.playerCameraOcclusionRecoveryActive =
        targetDistance - g_game.playerCameraArmDistance > 0.005f;

    const float armScale = g_game.playerCameraArmDistance / targetDistance;
    XMFLOAT3 recovered{
        focus.x + dx * armScale,
        focus.y + dy * armScale,
        focus.z + dz * armScale};
    recovered.y = std::max(recovered.y, FollowCameraMinimumY(recovered));
    return recovered;
}

void SmoothCameraTo(const XMFLOAT3& desired, float blend)
{
    if (!g_game.cameraDesiredInitialized)
    {
        g_game.camera.position = desired;
        g_game.cameraDesiredPosition = desired;
        g_game.cameraDesiredInitialized = true;
        return;
    }

    const float dx = desired.x - g_game.camera.position.x;
    const float dy = desired.y - g_game.camera.position.y;
    const float dz = desired.z - g_game.camera.position.z;
    const float distanceSq = dx * dx + dy * dy + dz * dz;
    const float snapDistance = g_game.mode == PlayerMode::ShipSteering ? 24.0f : 1.35f;
    const float t = distanceSq > snapDistance * snapDistance ? 1.0f : std::clamp(blend, 0.0f, 1.0f);
    g_game.cameraDesiredPosition = desired;
    g_game.camera.position = {
        g_game.camera.position.x + (desired.x - g_game.camera.position.x) * t,
        g_game.camera.position.y + (desired.y - g_game.camera.position.y) * t,
        g_game.camera.position.z + (desired.z - g_game.camera.position.z) * t};
}

XMFLOAT3 UpdatePlayerCameraLookAhead(float dt)
{
    const bool ordinaryWalkMode =
        g_game.mode == PlayerMode::IslandWalk ||
        g_game.mode == PlayerMode::DeckWalk;
    const bool specialAction =
        g_game.playerHealth <= 0 ||
        g_game.playerHitReactionTimer > 0.0f ||
        g_game.playerJumpAnimationActive ||
        g_game.playerLandAnimationTimer > 0.0f ||
        g_game.playerItemUseActive ||
        g_game.playerMeleeActive ||
        g_game.playerGuardActive ||
        g_game.playerDodgeActive ||
        g_game.playerExecutionActive ||
        g_game.playerRangedAimBlend > 0.01f ||
        g_game.playerGrappleActive ||
        g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting ||
        g_game.playerClimbingShipLadder ||
        g_game.playerBoardShipTimer > 0.0f;

    XMFLOAT2 target{};
    if (g_game.debugPlayerCameraLookAheadEnabled &&
        ordinaryWalkMode &&
        !specialAction)
    {
        const float vx = g_game.playerPlanarVelocity.x;
        const float vz = g_game.playerPlanarVelocity.y;
        const float speed = std::sqrt(vx * vx + vz * vz);
        if (speed > 0.65f)
        {
            const float speed01 = Clamp01((speed - 0.65f) / (5.8f - 0.65f));
            const float distance = speed01 * 0.22f;
            target = {vx / speed * distance, vz / speed * distance};
        }
    }

    g_game.playerCameraLookAheadTarget = target;
    const bool returning =
        target.x * target.x + target.y * target.y < 0.000001f;
    const float response = returning ? 10.0f : 7.5f;
    const float blend = 1.0f - std::exp(-dt * response);
    g_game.playerCameraLookAheadOffset.x +=
        (target.x - g_game.playerCameraLookAheadOffset.x) * blend;
    g_game.playerCameraLookAheadOffset.y +=
        (target.y - g_game.playerCameraLookAheadOffset.y) * blend;

    if (returning &&
        g_game.playerCameraLookAheadOffset.x * g_game.playerCameraLookAheadOffset.x +
            g_game.playerCameraLookAheadOffset.y * g_game.playerCameraLookAheadOffset.y <
        0.000025f)
    {
        g_game.playerCameraLookAheadOffset = {0.0f, 0.0f};
    }

    g_game.playerCameraLookAheadActive =
        g_game.playerCameraLookAheadOffset.x * g_game.playerCameraLookAheadOffset.x +
            g_game.playerCameraLookAheadOffset.y * g_game.playerCameraLookAheadOffset.y >
        0.000025f;
    return {
        g_game.playerCameraLookAheadOffset.x,
        0.0f,
        g_game.playerCameraLookAheadOffset.y};
}

float UpdatePlayerCameraVerticalAnchor(float rawTargetY, float dt)
{
    const bool specialAction =
        g_game.playerHealth <= 0 ||
        g_game.playerHitReactionTimer > 0.0f ||
        g_game.playerJumpAnimationActive ||
        g_game.playerLandAnimationTimer > 0.0f ||
        g_game.playerItemUseActive ||
        g_game.playerMeleeActive ||
        g_game.playerGuardActive ||
        g_game.playerDodgeActive ||
        g_game.playerExecutionActive ||
        g_game.playerRangedAimBlend > 0.01f ||
        g_game.playerGrappleActive ||
        g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting ||
        g_game.playerClimbingShipLadder ||
        g_game.playerBoardShipTimer > 0.0f;
    const bool ordinaryGroundedWalk =
        g_game.mode == PlayerMode::IslandWalk &&
        g_game.jumpVelocity == 0.0f &&
        !g_game.playerWasAirborne &&
        !specialAction;

    if (!g_game.debugPlayerCameraVerticalDampingEnabled ||
        !ordinaryGroundedWalk ||
        !g_game.cameraDesiredInitialized ||
        !g_game.playerCameraVerticalAnchorInitialized)
    {
        g_game.playerCameraVerticalAnchorY = rawTargetY;
        g_game.playerCameraVerticalVelocity = 0.0f;
        g_game.playerCameraVerticalAnchorInitialized = true;
        g_game.playerCameraVerticalDampingActive = false;
        g_game.playerCameraVerticalLag = 0.0f;
        return rawTargetY;
    }

    const float currentY = g_game.playerCameraVerticalAnchorY;
    const float originalTargetY = rawTargetY;
    const float smoothTime = rawTargetY >= currentY ? 0.26f : 0.20f;
    const float omega = 2.0f / smoothTime;
    const float x = omega * std::max(0.0f, dt);
    const float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
    float change = currentY - rawTargetY;
    change = std::clamp(change, -0.30f, 0.30f);
    const float clampedTargetY = currentY - change;
    const float temporary =
        (g_game.playerCameraVerticalVelocity + omega * change) * dt;
    g_game.playerCameraVerticalVelocity =
        (g_game.playerCameraVerticalVelocity - omega * temporary) * decay;
    float smoothedY =
        clampedTargetY + (change + temporary) * decay;

    const bool targetAbove = originalTargetY > currentY;
    if ((targetAbove && smoothedY > originalTargetY) ||
        (!targetAbove && smoothedY < originalTargetY))
    {
        smoothedY = originalTargetY;
        g_game.playerCameraVerticalVelocity = 0.0f;
    }

    const float limitedY = std::clamp(
        smoothedY,
        rawTargetY - 0.30f,
        rawTargetY + 0.30f);
    if (limitedY != smoothedY)
    {
        g_game.playerCameraVerticalVelocity = 0.0f;
    }
    g_game.playerCameraVerticalAnchorY = limitedY;

    g_game.playerCameraVerticalLag =
        rawTargetY - g_game.playerCameraVerticalAnchorY;
    if (std::abs(g_game.playerCameraVerticalLag) < 0.002f &&
        std::abs(g_game.playerCameraVerticalVelocity) < 0.01f)
    {
        g_game.playerCameraVerticalAnchorY = rawTargetY;
        g_game.playerCameraVerticalLag = 0.0f;
    }
    g_game.playerCameraVerticalDampingActive =
        std::abs(g_game.playerCameraVerticalLag) >= 0.002f;
    return g_game.playerCameraVerticalAnchorY;
}

void UpdateGameplayCameraFov(float dt)
{
    float targetFov = 62.0f;
    if (g_game.debugGameplayCameraFovEnabled)
    {
        if (g_game.mode == PlayerMode::ShipSteering)
        {
            if (!g_game.shipTopDownCamera)
            {
                const float speed01 = Clamp01(
                    ShipVelocityMagnitude() /
                    std::max(kShipManualMaxSpeed, 0.001f));
                targetFov = 62.0f + speed01 * 4.0f;
            }
        }
        else if (g_game.mode == PlayerMode::IslandWalk ||
                 g_game.mode == PlayerMode::DeckWalk)
        {
            const float playerSpeed = std::sqrt(
                g_game.playerPlanarVelocity.x * g_game.playerPlanarVelocity.x +
                g_game.playerPlanarVelocity.y * g_game.playerPlanarVelocity.y);
            const float speed01 = Clamp01(playerSpeed / 5.8f);
            const float runExpansion = g_game.firstPerson ? 2.0f : 3.5f;
            targetFov = 62.0f + speed01 * runExpansion;
            targetFov +=
                (57.5f - targetFov) * Clamp01(g_game.playerRangedAimBlend);
        }
    }

    targetFov = std::clamp(targetFov, 57.5f, 66.0f);
    g_game.gameplayCameraFovTargetDegrees = targetFov;
    const bool narrowing = targetFov < g_game.gameplayCameraFovDegrees;
    const float response = narrowing ? 8.0f : 5.0f;
    const float blend = 1.0f - std::exp(-std::max(0.0f, dt) * response);
    g_game.gameplayCameraFovDegrees +=
        (targetFov - g_game.gameplayCameraFovDegrees) * blend;
    if (std::abs(targetFov - g_game.gameplayCameraFovDegrees) < 0.01f)
    {
        g_game.gameplayCameraFovDegrees = targetFov;
    }
    g_game.gameplayCameraFovActive =
        std::abs(g_game.gameplayCameraFovDegrees - 62.0f) >= 0.01f;
}

float PlayerThirdPersonCameraBlend(const XMFLOAT3& desired, float dt)
{
    const float dx = desired.x - g_game.camera.position.x;
    const float dy = desired.y - g_game.camera.position.y;
    const float dz = desired.z - g_game.camera.position.z;
    const float positionError = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float playerSpeed = std::sqrt(
        g_game.playerPlanarVelocity.x * g_game.playerPlanarVelocity.x +
        g_game.playerPlanarVelocity.y * g_game.playerPlanarVelocity.y);

    g_game.playerCameraFollowError = positionError;
    g_game.playerCameraFollowSpeed = playerSpeed;

    if (g_game.playerCameraOcclusionContractedThisFrame)
    {
        g_game.playerCameraAdaptiveDampingActive = false;
        g_game.playerCameraFollowResponse = 0.0f;
        return 1.0f;
    }

    if (!g_game.debugPlayerCameraDampingEnabled || g_game.mode == PlayerMode::Swimming)
    {
        g_game.playerCameraAdaptiveDampingActive = false;
        g_game.playerCameraFollowResponse = 42.0f;
        return 1.0f - std::exp(-dt * 42.0f);
    }

    // Position error controls catch-up independently from player speed:
    // idle framing settles softly, while movement and larger gaps tighten the
    // follow without changing the camera's orbit or occlusion solution.
    const float error01 = Clamp01(positionError / 0.75f);
    const float speed01 = Clamp01(playerSpeed / 5.8f);
    float response = 12.0f + error01 * error01 * 14.0f + speed01 * 8.0f;

    // Combat aiming keeps the old tight response so camera polish does not
    // introduce reticle lag. Normal walking returns to adaptive damping.
    response += (42.0f - response) * Clamp01(g_game.playerRangedAimBlend);
    response = std::clamp(response, 12.0f, 42.0f);

    g_game.playerCameraAdaptiveDampingActive = true;
    g_game.playerCameraFollowResponse = response;
    return 1.0f - std::exp(-dt * response);
}

void PublishPlayerThirdPersonCamera(const XMFLOAT3& target, const XMFLOAT3& cameraForward)
{
    g_game.playerThirdPersonCameraPosition = g_game.camera.position;
    g_game.playerThirdPersonCameraValid = true;
    if (g_game.firstPerson && (IsLocalCombatScene() || IsWorldDeckWalk() ||
        g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::Swimming))
    {
        // Display only. Keep follow/occlusion/look-ahead state advancing exactly
        // as in third person, so changing view cannot change an attack target.
        g_game.camera.position = {
            target.x + cameraForward.x * 0.10f,
            target.y + kCaptainEyeHeight,
            target.z + cameraForward.z * 0.10f};
    }
}

void UpdateFollowCamera(float dt)
{
    UpdateGameplayCameraFov(dt);
    g_game.cameraOccluded = false;
    g_game.cameraOcclusionAmount = 0.0f;
    g_game.playerCameraAdaptiveDampingActive = false;
    g_game.playerCameraFollowError = 0.0f;
    g_game.playerCameraFollowSpeed = 0.0f;
    g_game.playerCameraFollowResponse = 0.0f;
    g_game.playerCameraOcclusionRecoveryActive = false;
    g_game.playerCameraOcclusionContractedThisFrame = false;
    g_game.playerCameraArmTargetDistance = 0.0f;
    g_game.playerCameraLookAheadActive = false;
    g_game.playerCameraLookAheadTarget = {0.0f, 0.0f};
    g_game.playerCameraVerticalDampingActive = false;
    g_game.playerCameraVerticalLag = 0.0f;
    g_game.cameraHintVisible = false;
    if(!OwnShipIsWarship() || g_game.mode!=PlayerMode::ShipSteering)
    {
        if(OwnShipIsWarship() && g_game.warshipCameraActive && g_game.warshipCameraWasTopDown &&
            IsWorldDeckWalk() && !PlayerCannonActive())
            g_game.camera.pitch=g_game.warshipChaseCameraPitch;
        g_game.warshipCameraActive=false;
        g_game.warshipCameraWasTopDown=false;
    }

    const XMFLOAT3 cameraForward = CameraForward(g_game.camera.yaw, g_game.camera.pitch);
    if (g_game.playerThirdPersonCameraValid && g_game.cameraDesiredInitialized)
        g_game.camera.position = g_game.playerThirdPersonCameraPosition;
    if (IsWorldIslandWalk() && g_game.pendingRecruitIndex >= 0)
    {
        const int nearestRecruit = FindNearestSceneRecruit(2.60f);
        if (nearestRecruit != g_game.pendingRecruitIndex)
        {
            g_game.pendingRecruitIndex = -1;
        }
    }
    if (g_game.mode == PlayerMode::ShipSteering)
    {
        g_game.playerThirdPersonCameraValid = false;
        g_game.playerCameraArmInitialized = false;
        g_game.playerCameraArmDistance = 0.0f;
        g_game.playerCameraLookAheadOffset = {0.0f, 0.0f};
        g_game.playerCameraVerticalAnchorInitialized = false;
        g_game.playerCameraVerticalVelocity = 0.0f;
        if(OwnShipIsWarship())
        {
            if(!g_game.warshipCameraActive)
            {
                g_game.warshipCameraActive=true;
                g_game.camera.pitch=g_game.warshipChaseCameraPitch;
            }
            if(!g_game.shipTopDownCamera)
            {
                if(g_game.warshipCameraWasTopDown)g_game.camera.pitch=g_game.warshipChaseCameraPitch;
                g_game.camera.pitch=std::clamp(g_game.camera.pitch,-.80f,-.08f);
                g_game.warshipChaseCameraPitch=g_game.camera.pitch;
            }
            g_game.warshipCameraWasTopDown=g_game.shipTopDownCamera;
            const float centerZ=(ShipHullBow(g_ownShipHullKind)+ShipHullStern(g_ownShipHullKind))*.5f;
            const XMFLOAT3 focus=ShipVisualLocalToWorld(
                {0,g_game.shipTopDownCamera?3.5f*kFixedShipAssetScale:6.0f,centerZ},
                g_game.shipPosition,g_game.shipYaw);
            float radius=std::clamp(g_game.warshipChaseCameraDistance,18.0f,36.0f);
            if(g_game.shipTopDownCamera)
            {
                radius=std::clamp(g_game.shipTopDownCameraDistance,16.0f,86.0f)*1.5f;
                g_game.camera.pitch=-1.18f;
            }
            const XMFLOAT3 orbit=CameraForward(g_game.camera.yaw,g_game.camera.pitch);
            const XMFLOAT3 desired{focus.x-orbit.x*radius,focus.y-orbit.y*radius,focus.z-orbit.z*radius};
            SmoothCameraTo(desired,1.0f-std::exp(-dt*(g_game.shipTopDownCamera?8.0f:6.0f)));
            return;
        }
        // Sailing cameras orbit the vessel itself. The captain stands at the
        // aft helm while steering, so using the captain as the focus shifts
        // the whole view toward the stern, especially on larger hulls.
        const XMFLOAT3 target = ShipVisualLocalToWorld(
            {0.0f, kDeckGroundY, 0.0f},
            g_game.shipPosition,
            g_game.shipYaw);
        if (g_game.shipTopDownCamera)
        {
            const float distance = std::clamp(g_game.shipTopDownCameraDistance, 16.0f, 86.0f);
            g_game.camera.pitch = -1.18f;
            const XMFLOAT3 shipForward = CameraForward(g_game.camera.yaw, 0.0f);
            const float horizontalDistance = distance * 0.42f;
            const float height = distance * 0.86f;
            SmoothCameraTo({
                target.x - shipForward.x * horizontalDistance,
                target.y + height,
                target.z - shipForward.z * horizontalDistance},
                1.0f - std::exp(-dt * 12.0f));
            return;
        }

        const float distance = 9.4f * g_game.shipChaseZoom;
        const float height = 4.8f * g_game.shipChaseZoom;
        const float speed01 = Clamp01(ShipVelocityMagnitude() / std::max(kShipManualMaxSpeed, 0.001f));
        const float waveKick = Clamp01(
            g_game.oceanWaveImpact * 0.62f +
            g_game.shipBowImpact * 0.58f +
            g_game.oceanImpactDrag * 2.35f);
        const float seaSway = SeaWaveIntensity(g_game.timeSeconds) * (0.35f + speed01 * 0.65f) + waveKick * 0.28f;
        const XMFLOAT3 shipForward = CameraForward(g_game.camera.yaw, 0.0f);
        const XMFLOAT3 shipRight = ShipRight(g_game.shipYaw);
        const float cameraBob = ShipPhysicsWaveHeightAt(g_game.shipPosition.x, g_game.shipPosition.z, g_game.timeSeconds) * 0.18f +
            std::sin(g_game.timeSeconds * 2.35f) * 0.055f * seaSway -
            g_game.shipBowImpact * (0.10f + speed01 * 0.06f) +
            std::sin(g_game.timeSeconds * 6.70f) * 0.032f * waveKick;
        const float cameraSide =
            std::sin(g_game.timeSeconds * 1.37f) * 0.08f * seaSway +
            std::sin(g_game.timeSeconds * 9.10f) * 0.030f * waveKick;
        SmoothCameraTo({
            target.x - shipForward.x * distance + shipRight.x * cameraSide,
            target.y + height + cameraBob,
            target.z - shipForward.z * distance + shipRight.z * cameraSide},
            1.0f - std::exp(-dt * 9.5f));
        return;
    }

    const XMFLOAT3 target = CaptainVisualBasePosition();
    if (IsLocalCombatScene() || IsWorldDeckWalk())
    {
        g_game.playerCameraVerticalAnchorInitialized = false;
        g_game.playerCameraVerticalVelocity = 0.0f;
        const XMFLOAT3 lookAhead = UpdatePlayerCameraLookAhead(dt);
        // Leave room for the whole body and weapon arcs in the action arena.
        const float baseDistance = g_game.actionTestArena ? 2.20f : 1.12f;
        const float distance = baseDistance + g_game.playerRangedAimBlend * 0.48f;
        const float targetHeight = kCaptainEyeHeight + 0.16f;
        const XMFLOAT3 focus{
            target.x,
            target.y + targetHeight,
            target.z};
        const XMFLOAT3 aimRight = ShipRight(g_game.camera.yaw);
        const float shoulderOffset = g_game.playerRangedAimBlend * 0.34f;
        const XMFLOAT3 desired{
            target.x - cameraForward.x * distance + aimRight.x * shoulderOffset + lookAhead.x,
            target.y + targetHeight - cameraForward.y * distance,
            target.z - cameraForward.z * distance + aimRight.z * shoulderOffset + lookAhead.z};
        const XMFLOAT3 resolved = ResolveFollowCameraPosition(focus, desired, 0.12f);
        const XMFLOAT3 recovered = ApplyPlayerCameraOcclusionRecovery(focus, resolved, dt);
        SmoothCameraTo(recovered, PlayerThirdPersonCameraBlend(recovered, dt));
        PublishPlayerThirdPersonCamera(target, cameraForward);
        return;
    }

    const XMFLOAT3 lookAhead = UpdatePlayerCameraLookAhead(dt);
    const float cameraTargetY = UpdatePlayerCameraVerticalAnchor(target.y, dt);
    const float distance = g_game.mode == PlayerMode::DeckWalk ? 4.2f : 7.2f;
    const bool closeCharacterCamera = g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::Swimming;
    const float walkDistance = closeCharacterCamera ? 1.18f : distance;
    const float targetHeight = closeCharacterCamera ? kCaptainEyeHeight + 0.16f : 1.1f;
    const XMFLOAT3 focus{
        target.x,
        cameraTargetY + targetHeight,
        target.z};
    const XMFLOAT3 desired{
        target.x - cameraForward.x * walkDistance + lookAhead.x,
        cameraTargetY + targetHeight - cameraForward.y * walkDistance,
        target.z - cameraForward.z * walkDistance + lookAhead.z};
    const XMFLOAT3 resolved = ResolveFollowCameraPosition(focus, desired, 0.14f);
    const XMFLOAT3 recovered = ApplyPlayerCameraOcclusionRecovery(focus, resolved, dt);
    SmoothCameraTo(recovered, PlayerThirdPersonCameraBlend(recovered, dt));
    PublishPlayerThirdPersonCamera(target, cameraForward);
}

void UpdateShopHours()
{
    if (g_game.shopOpen && !IsShopOpenNow(g_game.activeShop))
    {
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"%hs closed for the night.", ShopName(g_game.activeShop));
        CloseShop(false);
        LogMessage(message);
    }
}

void UpdateLocalEnvironmentState(float dt)
{
    LocalEnvironmentState& local = g_game.localEnvironment;
    const XMFLOAT3 focus = WeatherSampleFocusPosition();
    local.field = SampleWeatherFieldCpu({focus.x, focus.z});
    local.cloud = ResolveCloudState(local.field);
    local.highCloud = ResolveHighCloudState(local.field);
    local.rain = ResolveRainState(local.field, local.cloud);
    local.fog = ResolveFogState(local.field);
    local.lighting = ResolveLightingState(local.field, local.cloud, local.rain);

    const float stormEnergy = Clamp01(local.field.convection * local.field.instability);
    local.targetSurfaceWind = Clamp01(
        0.14f + local.field.instability * 0.78f + local.field.convection * 0.18f +
        local.rain.precipitation * 0.08f);
    local.targetSeaEnergy = Clamp01(
        0.18f + local.targetSurfaceWind * 0.42f + local.rain.precipitation * 0.18f +
        stormEnergy * 0.30f);
    const float rainTestWeight = DebugRainTestPresetWeight();
    if (rainTestWeight > 0.0f)
    {
        // These three inspection profiles own weak wind and calm sea energy;
        // their explicit heavy rainfall must not manufacture storm conditions.
        local.targetSurfaceWind = local.targetSurfaceWind * (1.0f - rainTestWeight) + 0.05f * rainTestWeight;
        local.targetSeaEnergy = local.targetSeaEnergy * (1.0f - rainTestWeight) + 0.05f * rainTestWeight;
    }
    local.targetVisibility = Clamp01(1.0f - std::max(local.rain.visibilityLoss, local.fog.visibilityLoss));
    local.targetSailForce = local.targetSurfaceWind;

    if (!local.initialized)
    {
        local.surfaceWind = g_game.debugWindSimulationPaused && g_game.debugWindFrozenSurfaceWindValid
            ? g_game.debugWindFrozenSurfaceWind
            : local.targetSurfaceWind;
        if (g_game.debugWindSimulationPaused && g_game.debugWindFrozenSurfaceWindValid && rainTestWeight > 0.0f)
            local.surfaceWind = local.surfaceWind * (1.0f - rainTestWeight) + 0.05f * rainTestWeight;
        local.seaEnergy = local.targetSeaEnergy;
        local.visibility = local.targetVisibility;
        local.sailForce = local.surfaceWind;
        local.initialized = true;
        return;
    }

    const float safeDt = std::max(dt, 0.0f);
    const auto follow = [safeDt](float current, float target, float rate)
    {
        return current + (target - current) * (1.0f - std::exp(-safeDt * rate));
    };
    if (!g_game.debugWindSimulationPaused)
    {
        local.surfaceWind = follow(local.surfaceWind, local.targetSurfaceWind, 0.80f);
        local.sailForce = follow(local.sailForce, local.targetSailForce, 1.20f);
    }
    else if (rainTestWeight > 0.0f)
    {
        const float frozenWind = g_game.debugWindFrozenSurfaceWindValid
            ? g_game.debugWindFrozenSurfaceWind : local.surfaceWind;
        local.surfaceWind = frozenWind * (1.0f - rainTestWeight) + 0.05f * rainTestWeight;
        local.sailForce = local.surfaceWind;
    }
    local.visibility = follow(local.visibility, local.targetVisibility, 1.10f);
    const float seaRate = local.targetSeaEnergy > local.seaEnergy ? 0.12f : 0.055f;
    local.seaEnergy = follow(local.seaEnergy, local.targetSeaEnergy, seaRate);
}

void UpdateWorldWind(float dt)
{
    if (g_game.debugWindSimulationPaused)
    {
        return;
    }

    const float gameClock = GameClockSeconds();
    const WeatherState weather = WeatherStateAtTime(gameClock);
    const LocalEnvironmentState& local = g_game.localEnvironment;
    const float localWind = LocalWeatherWind(weather);
    const float localStorm = local.initialized
        ? Clamp01(local.field.convection * local.field.instability)
        : weather.storm;
    const float localRain = local.initialized ? local.rain.precipitation : weather.rain;
    const XMFLOAT2 desiredDirection = OceanWindDirection(gameClock);
    const auto normalize2 = [](XMFLOAT2 value, XMFLOAT2 fallback)
    {
        const float length = std::sqrt(value.x * value.x + value.y * value.y);
        if (length > 0.001f)
        {
            return XMFLOAT2{value.x / length, value.y / length};
        }
        return fallback;
    };
    const auto smooth01 = [](float value)
    {
        value = Clamp01(value);
        return value * value * (3.0f - 2.0f * value);
    };

    const float directionFollow = 0.42f + localWind * 0.34f + localStorm * 0.55f;
    const float directionBlend = 1.0f - std::exp(-dt * directionFollow);
    g_game.windDirection = normalize2(
        {
            g_game.windDirection.x + (desiredDirection.x - g_game.windDirection.x) * directionBlend,
            g_game.windDirection.y + (desiredDirection.y - g_game.windDirection.y) * directionBlend},
        desiredDirection);

    const float gustBroad = 0.5f + 0.5f * std::sin(g_game.timeSeconds * 0.37f + gameClock * 0.00011f + 1.7f);
    const float gustFine = 0.5f + 0.5f * std::sin(g_game.timeSeconds * 1.63f + gameClock * 0.00031f + 4.2f);
    const float gustRaw = gustBroad * 0.72f + gustFine * 0.28f;
    const float gustTarget = smooth01((gustRaw - 0.48f) / 0.52f) * Clamp01(0.28f + localWind * 0.58f + localStorm * 0.46f);
    const float strengthTarget = Clamp01(localWind * (0.82f + gustTarget * 0.26f) + localStorm * 0.12f + localRain * 0.04f);
    const float turbulenceTarget = Clamp01(localWind * 0.22f + gustTarget * 0.48f + localStorm * 0.56f + localRain * 0.10f);

    const float gustBlend = 1.0f - std::exp(-dt * (1.25f + localStorm * 1.55f));
    const float strengthBlend = 1.0f - std::exp(-dt * 0.82f);
    g_game.windGust += (gustTarget - g_game.windGust) * gustBlend;
    g_game.windStrength += (strengthTarget - g_game.windStrength) * strengthBlend;
    g_game.windTurbulence += (turbulenceTarget - g_game.windTurbulence) * (1.0f - std::exp(-dt * 1.10f));
}

void UpdateAtmosphericWindLayers(float dt)
{
    AtmosphericWindState& wind = g_game.atmosphericWind;
    if (g_game.debugWindSimulationPaused)
    {
        return;
    }
    wind.surface.direction = Normalize2D(g_game.windDirection, {0.0f, 1.0f});

    const XMFLOAT3 focus = WeatherSampleFocusPosition();
    const WeatherFieldSample field = SampleWeatherFieldCpu({focus.x, focus.z});
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const float windEnergy = Clamp01(std::max(LocalWeatherWind(weather), g_game.windStrength));
    const float slowEvolution = std::sin(GameClockSeconds() * 0.000071f + 1.83f);
    const float lowTurnDegrees = 3.0f + field.instability * 7.0f + slowEvolution * 2.5f;
    const float shearDegrees = std::clamp(
        13.0f + field.instability * 25.0f + field.convection * 13.0f + slowEvolution * 4.0f,
        9.0f,
        54.0f);
    const auto rotateDirection = [](const XMFLOAT2& direction, float degrees)
    {
        const float radians = XMConvertToRadians(degrees);
        const float cosine = std::cos(radians);
        const float sine = std::sin(radians);
        return Normalize2D(
            {direction.x * cosine + direction.y * sine,
             direction.y * cosine - direction.x * sine},
            direction);
    };
    const auto followDirection = [](const XMFLOAT2& current, const XMFLOAT2& target, float blend)
    {
        return Normalize2D(Lerp2D(current, target, blend), target);
    };

    const XMFLOAT2 lowTargetDirection = rotateDirection(wind.surface.direction, lowTurnDegrees);
    const XMFLOAT2 highTargetDirection = rotateDirection(lowTargetDirection, shearDegrees);
    // Direction changes must read as a broad weather evolution, not as the
    // cloud's internal noise rotating in place. High cirrus is especially
    // sensitive because its long fibers expose even a small basis rotation.
    const float lowDirectionBlend = 1.0f - std::exp(-std::max(dt, 0.0f) * (0.18f + windEnergy * 0.10f));
    const float highDirectionBlend = 1.0f - std::exp(-std::max(dt, 0.0f) * (0.055f + field.instability * 0.035f));
    wind.lowCloud.direction = followDirection(wind.lowCloud.direction, lowTargetDirection, lowDirectionBlend);
    wind.highCloud.direction = followDirection(wind.highCloud.direction, highTargetDirection, highDirectionBlend);

    constexpr float kCloudAdvectionSpeedScale = 0.72f;
    // Long cirrus fibers expose translation much more strongly than compact
    // low-cloud bodies. Keep the physically distinct upper-level direction and
    // shear, but slow its presentation-scale advection so it reads as a broad
    // weather layer instead of racing texture. Under strong convection it may
    // still move slightly faster than the low deck.
    constexpr float kHighCloudVisualSpeedScale = 0.62f;
    const float lowTargetSpeed = kCloudAdvectionSpeedScale *
        (0.018f + windEnergy * 0.056f + field.convection * 0.032f + g_game.windGust * 0.010f);
    const float highTargetSpeed = lowTargetSpeed *
        (1.18f + field.instability * 0.42f + field.convection * 0.22f) *
        kHighCloudVisualSpeedScale;
    wind.lowCloud.speed += (lowTargetSpeed - wind.lowCloud.speed) *
        (1.0f - std::exp(-std::max(dt, 0.0f) * 0.78f));
    wind.highCloud.speed += (highTargetSpeed - wind.highCloud.speed) *
        (1.0f - std::exp(-std::max(dt, 0.0f) * 0.46f));
    wind.surface.speed = windEnergy;

    const float safeDt = std::max(dt, 0.0f);
    wind.surface.advection.x += wind.surface.direction.x * wind.surface.speed * safeDt;
    wind.surface.advection.y += wind.surface.direction.y * wind.surface.speed * safeDt;
    wind.lowCloud.advection.x += wind.lowCloud.direction.x * wind.lowCloud.speed * safeDt;
    wind.lowCloud.advection.y += wind.lowCloud.direction.y * wind.lowCloud.speed * safeDt;
    wind.highCloud.advection.x += wind.highCloud.direction.x * wind.highCloud.speed * safeDt;
    wind.highCloud.advection.y += wind.highCloud.direction.y * wind.highCloud.speed * safeDt;

    const float dot = std::clamp(
        wind.lowCloud.direction.x * wind.highCloud.direction.x +
            wind.lowCloud.direction.y * wind.highCloud.direction.y,
        -1.0f,
        1.0f);
    const float cross =
        wind.lowCloud.direction.x * wind.highCloud.direction.y -
        wind.lowCloud.direction.y * wind.highCloud.direction.x;
    wind.verticalShearDegrees = std::abs(std::atan2(cross, dot) * 57.2957795f);
}


void UpdateShipWaterInteraction(float dt)
{
    UpdateShipWaterInteractionOriginalCpu(ShipWaterResponseDefaultSourcesOriginalCpu{},dt);
}

#include "rendering/water/pirate_ship_splash.h"
#include "rendering/water/pirate_ship_deck_water.h"

void UpdateShipSprayParticles(float dt)
{
    {ShipWaterObservation::Scope timer(ShipWaterObservation::Stage::Deck);ShipDeckWater::Update(dt);}
    if (g_game.debugRebuiltShipSplashEnabled)
    {
        ShipSplash::Advance(dt);
        return;
    }
    // Bow breakers now use a dedicated, non-depositing source below.  Their
    // airborne silhouette is independent from the persistent wake map, so the
    // visual can be enabled without restoring the old hull-wide foam stamp.
    static bool playerBowBreakSprayEnabled = true;
    const float cameraDx = g_renderCameraPosition.x - g_game.shipPosition.x;
    const float cameraDy = g_renderCameraPosition.y - g_game.shipPosition.y;
    const float cameraDz = g_renderCameraPosition.z - g_game.shipPosition.z;
    const float cameraDistance = std::sqrt(cameraDx * cameraDx + cameraDy * cameraDy + cameraDz * cameraDz);
    // Hysteresis prevents rapid particle-kind changes when a zoomed camera
    // hovers near a boundary. The previous frame's render camera is sufficient
    // here; exact per-particle distance is applied again during rendering.
    int sprayLod = g_game.shipSprayLodLevel;
    if (sprayLod <= 0 && cameraDistance > 30.0f) sprayLod = 1;
    else if (sprayLod == 1 && cameraDistance < 24.0f) sprayLod = 0;
    else if (sprayLod == 1 && cameraDistance > 72.0f) sprayLod = 2;
    else if (sprayLod >= 2 && cameraDistance < 60.0f) sprayLod = 1;
    sprayLod = std::clamp(sprayLod, 0, 2);
    // AI-authored sheets carry substantially more silhouette than the old
    // procedural wisps. Fewer simultaneous particles preserve continuity
    // while avoiding a large translucent overdraw stack around the ship.
    const size_t shipSprayParticleBudget = sprayLod == 0 ? 30u : (sprayLod == 1 ? 16u : 6u);
    g_game.shipSprayLodLevel = sprayLod;
    g_game.shipSprayLodBudget = static_cast<int>(shipSprayParticleBudget);
    if (sprayLod >= 1)
    {
        g_game.shipSprayParticles.erase(
            std::remove_if(
                g_game.shipSprayParticles.begin(),
                g_game.shipSprayParticles.end(),
                [sprayLod](const ShipSprayParticle& spray)
                {
                    return spray.kind == ShipSprayKind::Droplet ||
                        spray.kind == ShipSprayKind::Mist ||
                        (sprayLod >= 2 && spray.kind == ShipSprayKind::Stream);
}),
            g_game.shipSprayParticles.end());
    }
    while (g_game.shipSprayParticles.size() > shipSprayParticleBudget)
    {
        auto removeIt = std::max_element(
            g_game.shipSprayParticles.begin(),
            g_game.shipSprayParticles.end(),
            [](const ShipSprayParticle& a, const ShipSprayParticle& b)
            {
                const float aLife = a.age / std::max(a.duration, 0.001f);
                const float bLife = b.age / std::max(b.duration, 0.001f);
                return aLife < bLife;
            });
        g_game.shipSprayParticles.erase(removeIt);
    }
    if (!g_game.debugShipSprayEnabled)
    {
        g_game.shipSprayParticles.clear();
        return;
    }
    if (g_game.scene != SceneKind::WorldMap || g_game.shipBattleActive)
    {
        g_game.shipSprayParticles.clear();
        return;
    }

    const ShipWaterInteractionState& interaction = g_game.shipWaterInteraction;
    const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
    const XMFLOAT3 right = ShipRight(g_game.shipYaw);
    const float localForwardSpeed = interaction.forwardSpeed;
    const float localSideSpeed = g_game.shipVelocity.x * right.x + g_game.shipVelocity.y * right.z;
    const float forward01 = Clamp01(std::max(0.0f, localForwardSpeed) / std::max(kShipManualMaxSpeed, 0.001f));
    const float reverse01 = Clamp01(std::max(0.0f, -localForwardSpeed) / std::max(kShipManualMaxSpeed * 0.34f, 0.001f));
    const float lateral01 = Clamp01(std::abs(localSideSpeed) / std::max(kShipManualMaxSpeed * 0.26f, 0.001f));
    const float speed01 = std::max(forward01, reverse01 * 0.48f);
    static float sprayEmitter = 0.0f;
    static float nextSpraySide = -1.0f;
    static int nextSprayAtlasVariant = 0;
    static int nextBowAtlasSequence = 0;
    if (interaction.valid && speed01 > 0.075f)
    {
        float totalEnergy = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const ShipWaterContactSample& left = interaction.sideLeft[static_cast<size_t>(i)];
            const ShipWaterContactSample& rightSample = interaction.sideRight[static_cast<size_t>(i)];
            totalEnergy += Clamp01((left.immersion + 0.08f) / 0.55f) * Clamp01(left.tangentialSpeed / 5.5f);
            totalEnergy += Clamp01((rightSample.immersion + 0.08f) / 0.55f) * Clamp01(rightSample.tangentialSpeed / 5.5f);
        }
        // Stable forward motion always peels a low sheet from both shoulders.
        // Contact energy adds bursts, but is no longer allowed to switch the
        // whole effect off on calm water.
        const float cruiseCarrierBase = SmoothStep01((forward01 - 0.10f) / 0.52f);
        const float cruiseCarrier = cruiseCarrierBase * (0.22f + forward01 * 0.78f);
        const float reverseCarrier = SmoothStep01((reverse01 - 0.10f) / 0.48f) * 0.34f;
        const float contactCarrier = Clamp01(totalEnergy * 0.27f);
        const float lodEmissionScale = sprayLod == 0 ? 1.0f : (sprayLod == 1 ? 0.48f : 0.20f);
        sprayEmitter += dt * ((7.2f + forward01 * 21.0f) * cruiseCarrier +
            (2.2f + reverse01 * 4.0f) * reverseCarrier +
            (3.0f + interaction.turnEnergy * 0.90f + lateral01 * 3.2f) * contactCarrier) * lodEmissionScale;
    }
    else
    {
        sprayEmitter = std::max(0.0f, sprayEmitter - dt * 2.0f);
    }

    // Partition the budget so the rebuilt bow tongues cannot starve the
    // established narrow side spray, and side sheets cannot consume every slot
    // immediately before a bow emission.
    const size_t bowParticleReserve = forward01 > 0.13f
        ? (sprayLod == 0 ? 8u : (sprayLod == 1 ? 4u : 2u))
        : 0u;
    const size_t sideParticleLimit = shipSprayParticleBudget - bowParticleReserve;
    int emitGuard = 0;
    while (sprayEmitter >= 1.0f && emitGuard < 7 && g_game.shipSprayParticles.size() < sideParticleLimit)
    {
        sprayEmitter -= 1.0f;
        ++emitGuard;
        const float seed = g_game.timeSeconds * 7.13f + static_cast<float>(g_game.shipSprayParticles.size()) * 1.37f;
        // Bias the carrier sheets toward the forward shoulder.  The aft side is
        // represented mainly by lower foam and landed wake, avoiding a rigid
        // full-length wall alongside the hull.
        const int index = std::clamp(1 + static_cast<int>(std::abs(std::sin(seed * 0.73f)) * 2.99f), 1, 3);
        const ShipWaterContactSample& left = interaction.sideLeft[static_cast<size_t>(index)];
        const ShipWaterContactSample& rightSample = interaction.sideRight[static_cast<size_t>(index)];
        const auto energyFor = [&](const ShipWaterContactSample& sample)
        {
            const float immersion = Clamp01((sample.immersion + 0.08f) / 0.58f);
            return immersion * Clamp01(sample.tangentialSpeed / 5.2f) * 0.62f +
                Clamp01(sample.normalImpact / 1.45f) * 0.28f +
                sample.crest * 0.10f;
        };
        const float cruiseEnergy = SmoothStep01((forward01 - 0.06f) / 0.58f) * 0.42f +
            SmoothStep01((reverse01 - 0.10f) / 0.56f) * 0.16f;
        const float leftEnergy = std::max(energyFor(left), cruiseEnergy) + Clamp01(g_game.shipAngularVelocity / std::max(kShipMaxAngularVelocity, 0.001f)) * 0.20f;
        const float rightEnergy = std::max(energyFor(rightSample), cruiseEnergy) + Clamp01(-g_game.shipAngularVelocity / std::max(kShipMaxAngularVelocity, 0.001f)) * 0.20f;
        // Reserve alternating carrier slots for both sides. The sampled energy
        // still controls size and lift, but a persistent wave bias can no
        // longer starve the weaker side of all visible spray.
        const float side = nextSpraySide;
        nextSpraySide = -nextSpraySide;
        const ShipWaterContactSample& contact = side < 0.0f ? left : rightSample;
        const float incomingSide = localSideSpeed > 0.0f ? 1.0f : -1.0f;
        const float lateralScale = side == incomingSide
            ? (1.0f + lateral01 * 0.58f)
            : (1.0f - lateral01 * 0.42f);
        const float energy = Clamp01((side < 0.0f ? leftEnergy : rightEnergy) * lateralScale);
        if (energy < 0.075f)
        {
            continue;
        }

        ShipSprayParticle spray{};
        spray.origin = ShipSprayOrigin::HullSide;
        // Side sheets should leave a narrow streak along their momentum, not
        // stamp a broad circular impact patch onto the wake map.
        spray.depositMode = ShipSprayDepositMode::Directional;
        spray.position = contact.worldPosition;
        spray.position.x += right.x * side * (0.42f + speed01 * 0.08f) - forward.x * (0.10f + speed01 * 0.18f);
        spray.position.z += right.z * side * (0.42f + speed01 * 0.08f) - forward.z * (0.10f + speed01 * 0.18f);
        spray.position.y = CachedShipPhysicsWaveHeightAt(spray.position.x, spray.position.z) - 0.08f;
        const float impactLift = Clamp01(contact.normalImpact / 1.55f);
        const float outward = 0.34f + energy * 0.72f;
        const float trailSign = reverse01 > forward01 ? 1.0f : -1.0f;
        const float backward = 0.82f + speed01 * 1.42f;
        spray.velocity = {
            right.x * side * outward + forward.x * backward * trailSign,
            0.10f + energy * 0.30f + impactLift * 0.46f,
            right.z * side * outward + forward.z * backward * trailSign};
        spray.yaw = g_game.shipYaw - side * XM_PIDIV2;
        spray.duration = 0.92f + energy * 0.46f;
        spray.landedDuration = 0.46f + energy * 0.22f;
        spray.width = 0.90f + speed01 * 0.40f + energy * 0.68f;
        spray.height = 0.44f + speed01 * 0.26f + energy * 0.62f + impactLift * 0.34f;
        spray.length = 1.02f + speed01 * 1.26f + energy * 0.50f;
        spray.curl = 0.42f + energy * 0.50f;
        spray.intensity = 0.62f + energy * 0.44f;
        spray.side = side;
        spray.phase = seed;
        // AI atlas roles: 0-2 bow breakers, 3-5 low side sheets, 6-7
        // upturned curls. Most side emissions use the long low sheet; every
        // fourth carrier rolls one lip upward so the silhouettes do not read
        // as a row of identical cards.
        const int sideVariantSlot = nextSprayAtlasVariant++;
        spray.atlasVariant = (sideVariantSlot & 3) == 3
            ? 6 + ((sideVariantSlot >> 2) & 1)
            : 3 + (sideVariantSlot % 3);
        spray.taper = 0.72f + 0.28f * std::abs(std::sin(seed * 1.91f));
        g_game.shipSprayParticles.push_back(spray);

        // A real side sheet breaks as a small family of lobes rather than one
        // isolated card.  Add a lower follower with shared momentum but a
        // different phase, position and lifetime so the group reads as flowing
        // water while remaining fully detached in world space.
        if (sprayLod <= 1 && energy > (sprayLod == 0 ? 0.18f : 0.48f) && g_game.shipSprayParticles.size() < sideParticleLimit)
        {
            ShipSprayParticle follower = spray;
            const float followerSign = std::sin(seed * 2.77f) < 0.0f ? -1.0f : 1.0f;
            follower.position.x += right.x * side * (0.12f + energy * 0.10f) - forward.x * followerSign * (0.18f + speed01 * 0.12f);
            follower.position.z += right.z * side * (0.12f + energy * 0.10f) - forward.z * followerSign * (0.18f + speed01 * 0.12f);
            follower.position.y -= 0.035f;
            follower.velocity.x *= 0.86f + followerSign * 0.035f;
            follower.velocity.z *= 0.86f + followerSign * 0.035f;
            follower.velocity.y *= 0.68f;
            follower.duration *= 0.88f;
            follower.landedDuration *= 0.88f;
            follower.width *= 0.54f + energy * 0.10f;
            follower.height *= 0.58f;
            follower.length *= 0.64f;
            follower.curl *= 0.78f;
            follower.intensity *= 0.76f;
            follower.phase += 1.83f + followerSign * 0.61f;
            follower.taper *= 0.82f;
            g_game.shipSprayParticles.push_back(follower);
        }

        if (sprayLod <= 1 && energy > (sprayLod == 0 ? 0.48f : 0.66f) && g_game.shipSprayParticles.size() + 4 < sideParticleLimit)
        {
            ShipSprayParticle stream = spray;
            stream.kind = ShipSprayKind::Stream;
            stream.depositMode = ShipSprayDepositMode::Directional;
            stream.position.x += right.x * side * spray.width * 0.18f;
            stream.position.z += right.z * side * spray.width * 0.18f;
            stream.velocity.x *= 1.08f;
            stream.velocity.z *= 1.08f;
            stream.velocity.y += 0.10f + energy * 0.16f;
            stream.duration *= 0.84f;
            stream.landedDuration = 0.34f + energy * 0.16f;
            stream.width *= 0.46f;
            stream.height *= 0.72f;
            stream.length *= 0.70f;
            stream.phase += 2.17f;
            g_game.shipSprayParticles.push_back(stream);
        }
        if (sprayLod == 0 && energy > 0.64f && (contact.normalImpact > 0.38f || interaction.turnEnergy > 0.70f) && g_game.shipSprayParticles.size() + 4 < sideParticleLimit)
        {
            const int dropletCount = energy > 0.78f ? 4 : 3;
            for (int dropIndex = 0; dropIndex < dropletCount; ++dropIndex)
            {
                ShipSprayParticle drop = spray;
                const float dropPhase = seed + static_cast<float>(dropIndex) * 2.41f;
                drop.kind = ShipSprayKind::Droplet;
                drop.depositMode = ShipSprayDepositMode::Droplet;
                drop.position.y += 0.12f + 0.10f * static_cast<float>(dropIndex);
                drop.velocity.x += right.x * side * std::sin(dropPhase) * 0.48f;
                drop.velocity.z += right.z * side * std::sin(dropPhase) * 0.48f;
                drop.velocity.y += 0.38f + std::abs(std::cos(dropPhase)) * 0.52f;
                drop.duration = 0.68f + energy * 0.36f;
                drop.landedDuration = 0.24f + energy * 0.12f;
                drop.width = 0.23f + energy * 0.15f;
                drop.height = 0.30f + energy * 0.20f;
                drop.length = drop.width;
                drop.phase = dropPhase;
                g_game.shipSprayParticles.push_back(drop);
            }
        }
        const float storm = g_game.stormOcean.stormIntensity;
        if (sprayLod == 0 && (energy > 0.80f || (storm > 0.60f && energy > 0.56f)) && g_game.shipSprayParticles.size() + 2 < sideParticleLimit)
        {
            ShipSprayParticle mist = spray;
            mist.kind = ShipSprayKind::Mist;
            // Airborne mist disperses before reaching the surface. Letting it
            // inherit the carrier deposit creates detached white islands.
            mist.depositMode = ShipSprayDepositMode::None;
            mist.position.y += spray.height * 0.22f;
            mist.velocity.x *= 0.42f;
            mist.velocity.z *= 0.42f;
            mist.velocity.y = 0.34f + energy * 0.35f;
            mist.duration = 0.46f + storm * 0.28f;
            mist.landedDuration = 0.24f + storm * 0.10f;
            mist.width *= 0.88f;
            mist.height *= 0.76f;
            mist.length *= 0.64f;
            mist.phase += 4.31f;
            g_game.shipSprayParticles.push_back(mist);
        }
    }

    // Reverse travel is uncommon and intentionally cheaper than the forward
    // bow system: two small stern sheets, no mist burst and no mirrored V wake.
    static float reverseSternSprayCooldown = 0.0f;
    reverseSternSprayCooldown = std::max(0.0f, reverseSternSprayCooldown - dt);
    if (reverse01 > 0.16f && reverseSternSprayCooldown <= 0.0f && g_game.shipSprayParticles.size() + 2 < shipSprayParticleBudget)
    {
        for (float side : {-1.0f, 1.0f})
        {
            const ShipWaterContactSample& contact = side < 0.0f ? interaction.sternLeft : interaction.sternRight;
            const float impact = Clamp01(reverse01 * 0.58f + Clamp01(contact.normalImpact / 1.55f) * 0.24f + contact.crest * 0.18f);
            ShipSprayParticle sternSpray{};
            sternSpray.kind = ShipSprayKind::Sheet;
            sternSpray.origin = ShipSprayOrigin::SternReverse;
            sternSpray.depositMode = ShipSprayDepositMode::SheetImpact;
            sternSpray.position = contact.worldPosition;
            sternSpray.position.x += right.x * side * 0.14f + forward.x * 0.18f;
            sternSpray.position.z += right.z * side * 0.14f + forward.z * 0.18f;
            sternSpray.position.y = CachedShipPhysicsWaveHeightAt(sternSpray.position.x, sternSpray.position.z) - 0.065f;
            sternSpray.velocity = {
                right.x * side * (0.42f + impact * 0.48f) + forward.x * (0.52f + reverse01 * 0.74f),
                0.20f + impact * 0.48f,
                right.z * side * (0.42f + impact * 0.48f) + forward.z * (0.52f + reverse01 * 0.74f)};
            sternSpray.yaw = g_game.shipYaw + XM_PI - side * XM_PIDIV2;
            sternSpray.duration = 0.62f + impact * 0.30f;
            sternSpray.landedDuration = 0.34f + impact * 0.12f;
            sternSpray.width = 0.54f + impact * 0.44f;
            sternSpray.height = 0.28f + impact * 0.38f;
            sternSpray.length = 0.70f + reverse01 * 0.68f;
            sternSpray.curl = 0.46f + impact * 0.32f;
            sternSpray.intensity = 0.54f + impact * 0.30f;
            sternSpray.side = side;
            sternSpray.phase = g_game.timeSeconds * 6.7f + side * 2.1f;
            sternSpray.atlasVariant = 3 + (nextSprayAtlasVariant++ % 3);
            sternSpray.taper = 0.78f;
            g_game.shipSprayParticles.push_back(sternSpray);
        }
        reverseSternSprayCooldown = 0.22f + (1.0f - reverse01) * 0.16f;
    }

    static float bowSprayCooldown = 0.0f;
    static float nextFarBowSide = -1.0f;
    bowSprayCooldown = std::max(0.0f, bowSprayCooldown - dt);
    const float bowSpeedCarrier = SmoothStep01((forward01 - 0.14f) / 0.58f);
    const float speedWeightedImpact = interaction.waveImpactEnergy * (0.24f + bowSpeedCarrier * 0.76f);
    const float bowParticleEnergy = Clamp01(std::max(speedWeightedImpact, bowSpeedCarrier * bowSpeedCarrier * 0.72f));
    if (playerBowBreakSprayEnabled &&
        bowParticleEnergy > 0.12f &&
        forward01 > 0.10f &&
        bowSprayCooldown <= 0.0f &&
        g_game.shipSprayParticles.size() < shipSprayParticleBudget)
    {
        const int firstSideIndex = sprayLod >= 2
            ? (nextFarBowSide < 0.0f ? 0 : 1)
            : (nextBowAtlasSequence & 1);
        const int sideCount = sprayLod >= 2 ? 1 : 2;
        for (int sidePass = 0; sidePass < sideCount && g_game.shipSprayParticles.size() < shipSprayParticleBudget; ++sidePass)
        {
            const int sideIndex = (firstSideIndex + sidePass) % 2;
            const float side = sideIndex == 0 ? -1.0f : 1.0f;
            const ShipWaterContactSample& contact = side < 0.0f ? interaction.bowLeft : interaction.bowRight;
            const float contactImpact = Clamp01(contact.normalImpact / 1.55f);
            const float incomingSide = localSideSpeed > 0.0f ? 1.0f : -1.0f;
            const float lateralBias = side == incomingSide
                ? 1.0f + lateral01 * 0.24f
                : 1.0f - lateral01 * 0.18f;
            const float impact = Clamp01(
                (bowParticleEnergy * 0.66f + contactImpact * 0.24f + contact.crest * 0.10f) *
                lateralBias);

            ShipSprayParticle bowSpray{};
            bowSpray.kind = ShipSprayKind::Sheet;
            bowSpray.origin = ShipSprayOrigin::BowBreak;
            bowSpray.depositMode = ShipSprayDepositMode::None;
            bowSpray.position = contact.worldPosition;
            // Start just behind the knife edge and only a little outside the
            // hull. The old source began as several broad, overlapping lobes;
            // this one reads as water being peeled from each bow shoulder.
            const float outwardRoot = 0.10f + forward01 * 0.055f;
            const float aftRoot = 0.14f + forward01 * 0.10f;
            bowSpray.position.x += right.x * side * outwardRoot - forward.x * aftRoot;
            bowSpray.position.z += right.z * side * outwardRoot - forward.z * aftRoot;
            bowSpray.position.y = CachedShipPhysicsWaveHeightAt(bowSpray.position.x, bowSpray.position.z) - 0.035f;
            bowSpray.rootLocalPosition = ShipVisualWorldToLocal(bowSpray.position, g_game.shipPosition, g_game.shipYaw);
            bowSpray.bowRoot = true;

            // The tongue leaves along the hull tangent: outward enough to clear
            // the bow, mostly aft, and with restrained lift. It becomes a short
            // world-space arc instead of a fan that remains glued to the ship.
            const float outward = 0.54f + impact * 0.68f + lateral01 * 0.14f;
            const float backward = 0.72f + forward01 * 0.78f + impact * 0.22f;
            bowSpray.velocity = {
                right.x * side * outward - forward.x * backward,
                0.38f + impact * 0.78f,
                right.z * side * outward - forward.z * backward};
            bowSpray.yaw = g_game.shipYaw - side * XM_PIDIV2 - side * 0.08f;
            bowSpray.duration = 0.72f + impact * 0.26f;
            bowSpray.landedDuration = 0.10f + impact * 0.08f;
            bowSpray.width = 0.58f + forward01 * 0.16f + impact * 0.42f;
            bowSpray.height = 0.50f + forward01 * 0.24f + impact * 0.62f;
            bowSpray.length = 0.82f + forward01 * 0.50f + impact * 0.38f;
            bowSpray.curl = 0.38f + impact * 0.30f;
            bowSpray.intensity = 0.68f + impact * 0.32f;
            bowSpray.side = side;
            bowSpray.phase = g_game.timeSeconds * 6.4f + side * 1.9f;
            static constexpr std::array<int, 6> kBowVariantOrder{
                0, 2, 1, 0, 1, 2};
            const int bowVariantSlot = (nextBowAtlasSequence + sideIndex * 3) % static_cast<int>(kBowVariantOrder.size());
            bowSpray.atlasVariant = kBowVariantOrder[static_cast<size_t>(bowVariantSlot)];
            ++nextBowAtlasSequence;
            bowSpray.taper = 0.72f + impact * 0.16f;
            bowSpray.impactClass = 0.24f + impact * 0.38f;
            bowSpray.bowLiftEnergy = impact;
            g_game.shipSprayParticles.push_back(bowSpray);
        }
        nextFarBowSide = -nextFarBowSide;
        const float lodIntervalScale = sprayLod == 0 ? 1.0f : (sprayLod == 1 ? 1.55f : 2.50f);
        bowSprayCooldown = (0.15f + (1.0f - bowSpeedCarrier) * 0.14f + (1.0f - bowParticleEnergy) * 0.05f) * lodIntervalScale;
    }

    static std::vector<ShipSprayParticle> shedParticles;
    shedParticles.clear(); // Scratch only; all emitted particles still join the live pool below.
    shedParticles.reserve(16);
    for (ShipSprayParticle& spray : g_game.shipSprayParticles)
    {
        spray.age += dt;
        if (spray.landed)
        {
            spray.landedAge += dt;
        }
        if (spray.kind == ShipSprayKind::Sheet && !spray.landed)
        {
            const bool bowBreakSheet = spray.origin == ShipSprayOrigin::BowBreak;
            const float lifeT = Clamp01(spray.age / std::max(spray.duration, 0.001f));
            const float sheddingWindow = bowBreakSheet
                ? SmoothStep01((lifeT - 0.18f) / 0.16f) *
                    (1.0f - SmoothStep01((lifeT - 0.62f) / 0.16f))
                : SmoothStep01((lifeT - 0.24f) / 0.20f) *
                    (1.0f - SmoothStep01((lifeT - 0.76f) / 0.18f));
            const float sheddingRate = bowBreakSheet
                ? (3.4f + spray.intensity * 1.8f + spray.bowLiftEnergy * 2.2f)
                : (2.2f + spray.intensity * 4.2f + spray.impactClass * 3.8f);
            spray.shedTimer += dt * sheddingWindow * sheddingRate;
            int shedGuard = 0;
            const int shedLimit = bowBreakSheet ? 1 : (sprayLod == 0 ? 3 : 1);
            while (sprayLod <= 1 && spray.shedTimer >= 1.0f && shedGuard < shedLimit && g_game.shipSprayParticles.size() + shedParticles.size() < shipSprayParticleBudget)
            {
                spray.shedTimer -= 1.0f;
                ++shedGuard;
                const float seed = spray.phase + spray.age * 17.3f + static_cast<float>(shedParticles.size()) * 2.17f;
                const float jitter = std::sin(seed);
                const float bowTear = spray.bowRoot
                    ? SmoothStep01((spray.bowLiftEnergy - 0.18f) / 0.66f)
                    : 0.45f;
                ShipSprayParticle filament = spray;
                filament.kind = ShipSprayKind::Stream;
                // Bow fragments are purely airborne breakup. They must never
                // recreate the broad landing foam that caused the old white
                // pool around the front half of the vessel.
                filament.depositMode = bowBreakSheet
                    ? ShipSprayDepositMode::None
                    : ShipSprayDepositMode::Directional;
                filament.bowRoot = false;
                filament.bowLiftEnergy = 0.0f;
                filament.age = 0.0f;
                filament.duration = (bowBreakSheet ? 0.34f : 0.40f) +
                    spray.intensity * 0.26f + bowTear * 0.10f;
                filament.landedDuration = 0.28f + spray.intensity * 0.12f;
                // Tear from the lifted outer rim, not from the sheet centre.
                // Calm water sheds short threads; impact energy moves the
                // tear point upward and gives the strand a stronger outward arc.
                const float rimOut = spray.width * (0.18f + std::abs(jitter) * 0.12f);
                const float rimBack = spray.length * jitter * 0.10f;
                filament.position.x += right.x * spray.side * rimOut - forward.x * rimBack;
                filament.position.z += right.z * spray.side * rimOut - forward.z * rimBack;
                filament.position.y += spray.height * (0.42f + bowTear * 0.22f + std::abs(jitter) * 0.16f);
                filament.velocity.x += right.x * spray.side * (0.18f + bowTear * 0.32f + jitter * 0.20f);
                filament.velocity.z += right.z * spray.side * (0.18f + bowTear * 0.32f + jitter * 0.20f);
                filament.velocity.y += 0.14f + bowTear * 0.34f + std::abs(jitter) * 0.18f;
                filament.width = spray.width * (0.13f + std::abs(jitter) * 0.065f);
                filament.height = spray.height * (0.36f + bowTear * 0.15f);
                filament.length = std::min(0.96f, spray.length * (0.29f + std::abs(jitter) * 0.14f));
                filament.intensity *= 0.72f;
                filament.phase = seed;
                filament.shedTimer = 0.0f;
                shedParticles.push_back(filament);

                const bool allowBowDroplet = !bowBreakSheet || bowTear > 0.34f;
                if (sprayLod == 0 && spray.intensity > 0.62f && allowBowDroplet && shedParticles.size() < 28 && g_game.shipSprayParticles.size() + shedParticles.size() < shipSprayParticleBudget)
                {
                    ShipSprayParticle drop = filament;
                    drop.kind = ShipSprayKind::Droplet;
                    drop.depositMode = bowBreakSheet
                        ? ShipSprayDepositMode::None
                        : ShipSprayDepositMode::Droplet;
                    drop.bowRoot = false;
                    // Rim droplets are launched upward. Keep them alive long
                    // enough to complete the ballistic arc and actually reach
                    // the water; previously many expired in mid-air.
                    drop.duration = 0.92f + spray.intensity * 0.34f + bowTear * 0.16f;
                    drop.landedDuration = 0.22f + spray.intensity * 0.10f;
                    drop.velocity.x += right.x * spray.side * (0.22f + std::abs(jitter) * 0.30f);
                    drop.velocity.z += right.z * spray.side * (0.22f + std::abs(jitter) * 0.30f);
                    drop.velocity.y += 0.30f + std::abs(jitter) * 0.34f;
                    drop.width = 0.10f + spray.intensity * 0.065f + bowTear * 0.020f;
                    drop.height = 0.14f + spray.intensity * 0.085f + bowTear * 0.028f;
                    drop.length = drop.width;
                    drop.phase += 1.93f;
                    shedParticles.push_back(drop);
                }
            }
        }
        const float windLength = std::max(0.001f, std::sqrt(
            g_game.windDirection.x * g_game.windDirection.x +
            g_game.windDirection.y * g_game.windDirection.y));
        const XMFLOAT2 windDir{
            g_game.windDirection.x / windLength,
            g_game.windDirection.y / windLength};
        const float lifeT = Clamp01(spray.age / std::max(spray.duration, 0.001f));
        const float kindAirResponse =
            spray.kind == ShipSprayKind::Mist ? 1.00f :
            spray.kind == ShipSprayKind::Droplet ? 0.56f :
            spray.kind == ShipSprayKind::Stream ? 0.40f : 0.18f;
        const float windEnergy = Clamp01(g_game.windStrength * 0.76f + g_game.windGust * 0.46f);
        const float turbulentPhase = spray.phase + g_game.timeSeconds * (4.1f + kindAirResponse * 3.8f);
        const float turbulence = std::sin(turbulentPhase) * 0.68f + std::sin(turbulentPhase * 1.73f + 2.1f) * 0.32f;
        const XMFLOAT2 crossWind{-windDir.y, windDir.x};
        const float windAcceleration = (0.34f + windEnergy * 1.85f) * kindAirResponse * (0.36f + lifeT * 0.64f);
        spray.velocity.x += (windDir.x * windAcceleration + crossWind.x * turbulence * g_game.windTurbulence * kindAirResponse * 0.62f) * dt;
        spray.velocity.z += (windDir.y * windAcceleration + crossWind.y * turbulence * g_game.windTurbulence * kindAirResponse * 0.62f) * dt;
        const float drag =
            spray.kind == ShipSprayKind::Mist ? 2.60f :
            spray.kind == ShipSprayKind::Droplet ? 0.78f :
            spray.kind == ShipSprayKind::Stream ? 1.22f : 0.46f;
        const float dragFactor = std::exp(-dt * drag * (0.72f + lifeT * 0.48f));
        spray.velocity.x *= dragFactor;
        spray.velocity.z *= dragFactor;
        if (spray.landed)
        {
            const float surfaceDrag = std::exp(-dt * (3.2f + kindAirResponse * 1.6f));
            spray.velocity.x = spray.velocity.x * surfaceDrag + g_game.oceanCurrent.x * (1.0f - surfaceDrag) * 0.72f;
            spray.velocity.z = spray.velocity.z * surfaceDrag + g_game.oceanCurrent.y * (1.0f - surfaceDrag) * 0.72f;
            spray.velocity.y = 0.0f;
        }
        else
        {
            spray.velocity.y -= (spray.kind == ShipSprayKind::Mist ? 1.18f : spray.kind == ShipSprayKind::Droplet ? 5.3f : 4.35f) * dt;
        }
        spray.position.x += spray.velocity.x * dt;
        spray.position.y += spray.velocity.y * dt;
        spray.position.z += spray.velocity.z * dt;
        if (spray.landed)
        {
            spray.position.y = CachedShipPhysicsWaveHeightAt(spray.position.x, spray.position.z) + 0.018f;
        }
        if (spray.kind == ShipSprayKind::Sheet || spray.kind == ShipSprayKind::Stream || spray.kind == ShipSprayKind::Mist)
        {
            XMFLOAT3 local = ShipVisualWorldToLocal(spray.position, g_game.shipPosition, g_game.shipYaw);
            const float sternZ = ShipHullWaterlineSternZ() - 0.35f;
            const float bowZ = ShipHullWaterlineBowZ() + 0.35f;
            if (local.z >= sternZ && local.z <= bowZ)
            {
                const float hullHalfWidth = ShipHullWaterlineHalfWidthAtZ(std::clamp(local.z, ShipHullWaterlineSternZ(), ShipHullWaterlineBowZ()));
                const float bowRoot = Clamp01(spray.impactClass) *
                    (1.0f - SmoothStep01(spray.age / 0.24f));
                // During the first moments, allow the bow sheet to overlap the
                // waterline slightly. Soft depth blending hides the intersection
                // and preserves a connected root instead of pushing the whole
                // card away from the hull.
                const float hullClearance = 0.32f + (0.06f - 0.32f) * bowRoot;
                const float widthClearance = 0.18f + (0.04f - 0.18f) * bowRoot;
                const float requiredX = hullHalfWidth + hullClearance + spray.width * widthClearance;
                if (std::abs(local.x) < requiredX)
                {
                    local.x = spray.side * requiredX;
                    spray.position = ShipVisualLocalToWorld(local, g_game.shipPosition, g_game.shipYaw);
                    const float localWater = CachedShipPhysicsWaveHeightAt(spray.position.x, spray.position.z);
                    spray.position.y = std::min(spray.position.y, localWater + spray.height * (0.46f + spray.impactClass * 0.32f));
                }
            }
        }
        const float water = CachedShipPhysicsWaveHeightAt(spray.position.x, spray.position.z);
        const bool bowBreakParticle = spray.origin == ShipSprayOrigin::BowBreak;
        const float minimumLandingAge = bowBreakParticle
            ? spray.duration * 0.62f
            : 0.16f;
        const float landingWaterOffset = bowBreakParticle ? -0.035f : 0.03f;
        if (!spray.landed && spray.age > minimumLandingAge &&
            spray.position.y <= water + landingWaterOffset && spray.velocity.y < 0.0f)
        {
            spray.landed = true;
            spray.landedAge = 0.0f;
            const float landingEnergy = Clamp01(spray.intensity * 0.58f + std::abs(spray.velocity.y) * 0.16f);
            const XMFLOAT3 landingPosition{spray.position.x, 0.04f, spray.position.z};
            if (spray.kind==ShipSprayKind::Droplet && WaterStyleEvents::InkActive() &&
                ShipWake::WetAt({landingPosition.x,landingPosition.z})>0)
                WaterStyleEvents::AddInkDrop(landingPosition,spray.width*1.35f,.45f+landingEnergy*.45f);
            const float horizontalSpeed = std::sqrt(spray.velocity.x * spray.velocity.x + spray.velocity.z * spray.velocity.z);
            const float landingYaw = horizontalSpeed > 0.08f
                ? std::atan2(spray.velocity.x, spray.velocity.z)
                : spray.yaw;
            if (spray.depositMode == ShipSprayDepositMode::Droplet)
            {
                // Droplets leave a tiny broken pair of aerated spots rather
                // than a full circular ring. Their slight separation follows
                // the actual horizontal landing direction.
                // The wake map covers 256 m at 512 px (0.5 m/texel). Keep the
                // validation footprint above one texel or it disappears during
                // rasterization regardless of event intensity.
                const float spotSize = 0.56f + landingEnergy * 0.20f;
                const float spotLength = spotSize * (1.55f + horizontalSpeed * 0.16f);
                AddWaterWake(
                    WaterWakeKind::DropletLanding,
                    landingPosition,
                    landingYaw,
                    0.88f + landingEnergy * 0.34f,
                    0.18f + landingEnergy * 0.30f,
                    spotSize,
                    spotLength);
                if (landingEnergy > 0.34f)
                {
                    XMFLOAT3 secondarySpot = landingPosition;
                    const float splitSide = std::sin(spray.phase) < 0.0f ? -1.0f : 1.0f;
                    secondarySpot.x += std::cos(landingYaw) * splitSide * spotSize * 0.92f;
                    secondarySpot.z -= std::sin(landingYaw) * splitSide * spotSize * 0.92f;
                    AddWaterWake(
                        WaterWakeKind::DropletLanding,
                        secondarySpot,
                        landingYaw + splitSide * 0.34f,
                        0.72f + landingEnergy * 0.24f,
                        0.12f + landingEnergy * 0.20f,
                        spotSize * 0.78f,
                        spotLength * 0.68f);
                }
                // A faint directional lace connects the two broken spots and
                // makes the droplet's incoming momentum readable at gameplay
                // camera distance. This is deliberately exaggerated for the
                // current structure-validation pass.
                AddWaterWake(
                    WaterWakeKind::SideContact,
                    landingPosition,
                    landingYaw,
                    0.78f + landingEnergy * 0.26f,
                    0.10f + landingEnergy * 0.18f,
                    spotSize * 0.42f,
                    spotLength * 1.45f);
            }
            else if (spray.depositMode == ShipSprayDepositMode::Directional)
            {
                // A filament touches down as a short directional lace mark.
                const bool sideSheet = spray.origin == ShipSprayOrigin::HullSide &&
                    spray.kind == ShipSprayKind::Sheet;
                const float depositWidth = sideSheet
                    ? std::max(0.18f, spray.width * (0.38f + landingEnergy * 0.10f))
                    : std::max(0.11f, spray.width * 0.72f);
                const float depositLength = sideSheet
                    ? std::max(0.65f, spray.length * (1.05f + landingEnergy * 0.35f) + horizontalSpeed * 0.12f)
                    : std::max(0.34f, spray.length * (0.74f + landingEnergy * 0.42f));
                AddWaterWake(
                    WaterWakeKind::SideContact,
                    landingPosition,
                    landingYaw,
                    sideSheet ? 1.02f + landingEnergy * 0.30f : 1.05f + landingEnergy * 0.38f,
                    sideSheet ? 0.17f + landingEnergy * 0.27f : 0.16f + landingEnergy * 0.30f,
                    depositWidth,
                    depositLength);
            }
            else if (spray.depositMode == ShipSprayDepositMode::SheetImpact)
            {
                AddWaterWake(WaterWakeKind::ImpactSplash, landingPosition, spray.yaw, 1.28f + landingEnergy * 0.42f, 0.20f + landingEnergy * 0.48f, spray.width * (0.62f + landingEnergy * 0.42f), spray.length * (0.58f + landingEnergy * 0.54f));
            }
            if (spray.depositMode == ShipSprayDepositMode::SheetImpact &&
                (spray.kind == ShipSprayKind::Sheet || (spray.kind == ShipSprayKind::Mist && landingEnergy > 0.58f)))
            {
                const float skidLength = spray.length * (0.72f + landingEnergy * 0.78f) + horizontalSpeed * 0.14f;
                const float skidWidth = spray.width * (0.34f + landingEnergy * 0.28f);
                // Convert the descending sheet into directional lace before the
                // slower circular ripple.  This preserves its momentum and
                // visually connects airborne spray to the surface wake.
                AddWaterWake(
                    WaterWakeKind::SideContact,
                    landingPosition,
                    landingYaw,
                    1.10f + landingEnergy * 0.46f,
                    0.18f + landingEnergy * 0.38f,
                    std::max(0.16f, skidWidth),
                    std::max(0.42f, skidLength));
                AddWaterWake(WaterWakeKind::Ripple, landingPosition, spray.yaw, 1.05f + landingEnergy * 0.38f, 0.12f + landingEnergy * 0.26f, spray.width * (0.72f + landingEnergy * 0.36f), spray.width * (0.72f + landingEnergy * 0.36f));
                const int reboundCount = sprayLod == 0 ? 3 : (sprayLod == 1 ? 1 : 0);
                for (int reboundIndex = 0; reboundIndex < reboundCount && g_game.shipSprayParticles.size() + shedParticles.size() < shipSprayParticleBudget; ++reboundIndex)
                {
                    ShipSprayParticle rebound{};
                    const float reboundSide = reboundIndex == 0 ? -1.0f : 1.0f;
                    rebound.kind = ShipSprayKind::Stream;
                    rebound.origin = spray.origin;
                    rebound.depositMode = ShipSprayDepositMode::Directional;
                    rebound.position = landingPosition;
                    rebound.position.y = water + 0.015f;
                    rebound.velocity = {
                        right.x * spray.side * (0.28f + landingEnergy * 0.42f) + forward.x * reboundSide * 0.18f,
                        0.28f + landingEnergy * 0.46f,
                        right.z * spray.side * (0.28f + landingEnergy * 0.42f) + forward.z * reboundSide * 0.18f};
                    rebound.yaw = spray.yaw + reboundSide * 0.28f;
                    rebound.duration = 0.32f + landingEnergy * 0.20f;
                    rebound.landedDuration = 0.20f + landingEnergy * 0.10f;
                    rebound.width = 0.10f + landingEnergy * 0.08f;
                    rebound.height = 0.20f + landingEnergy * 0.22f;
                    rebound.length = 0.28f + landingEnergy * 0.30f;
                    rebound.curl = 0.55f;
                    rebound.intensity = landingEnergy * 0.72f;
                    rebound.side = spray.side;
                    rebound.phase = spray.phase + reboundSide * 2.3f;
                    shedParticles.push_back(rebound);
                }
            }
        }
    }
    g_game.shipSprayParticles.insert(g_game.shipSprayParticles.end(), shedParticles.begin(), shedParticles.end());
    g_game.shipSprayParticles.erase(
        std::remove_if(g_game.shipSprayParticles.begin(), g_game.shipSprayParticles.end(), [](const ShipSprayParticle& spray)
        {
            return spray.landed
                ? spray.landedAge >= spray.landedDuration
                : spray.age >= spray.duration;
}),
        g_game.shipSprayParticles.end());
}

void UpdateGameSimulation(float dt)
{
    ++g_simulationPerformanceObservation.serial;
    ShipWaterObservation::Begin(g_navalPerformanceCapture);
    g_simulationPerformanceObservation.buoyancyObserved = false;
    g_simulationPerformanceObservation.waterResponseObserved = false;
    if(g_navalPerformanceCapture) {
        g_simulationPerformanceObservation.creatureMs={};
        g_simulationPerformanceObservation.creatureCalls={};
        g_simulationPerformanceObservation.seaContactCounts={};
        SkyWaterFftObservation::Reset(g_simulationPerformanceObservation.serial);
    }
    g_navalPerformance = {};
    NavalSimulationPhaseTimer navalSimulationTimer;
    ResolvePlayerColossusDefeat();
    PirateLeviathanRider::Validate();
    UpdatePlayerCannon(dt);
    if(PirateColossusFormWheel::open){ResetGameKeys();return;}
    BeginPlayerColossusContactFrame(dt);
    if(PirateControlledCreature::OwnsPlayer())ResetGameKeys();
    if(!OceanQuery::Active()){OceanQuery::current.valid=false;OceanQuery::previous.valid=false;}
    // Cancel even on modal/transition early returns; never resume a hidden windup.
    if (PlayerThrowInterrupted()) ClearPlayerThrowAction();
    if(g_cabinMenu.open){UpdateCabinMenu(dt);return;}
    g_navalPerformance.enabled = IsShipBattleActive() && (g_game.debugFpsVisible || g_navalPerformanceCapture);
    TownUpdatePhaseTimer townUpdateTimer(g_townPerfEnabled);
    if (g_navalTestActive && g_game.flow == GameFlow::Playing)
    {
        if(!Tidebreak::Active()) UpdateNavalTestSession(dt);
        if (g_navalTestFinished || g_game.pauseMenuOpen || g_navalWheel.open) return;
    }
    if (g_navalVoyageActive && (g_game.pauseMenuOpen || g_navalWheel.open)) return;
    townUpdateTimer.Next(TownUpdatePhase::Streaming);
    navalSimulationTimer.Next(CreatureCpuStage::NavalStreaming);
    g_game.debugFftOceanCpuMs = 0.0f;
    const auto streamStart = std::chrono::steady_clock::now();
    PreloadNearestWorldIslandAssets(dt);
    const auto streamEnd = std::chrono::steady_clock::now();
    g_game.debugSysStreamCpuMs = std::chrono::duration<float, std::milli>(streamEnd - streamStart).count();
    townUpdateTimer.Next(TownUpdatePhase::WeatherInput);
    navalSimulationTimer.Next(CreatureCpuStage::NavalWeatherInput);
    BeginWeaponTrailFrame(dt);
    g_game.messageTimer = std::max(0.0f, g_game.messageTimer - dt);
    PiratePickupNotifications::Update(dt);
    if (g_game.arrivalTransitionActive)
    {
        StopPlayerPlanarMovement();
        UpdateArrivalTransition(dt);
        return;
    }
    if (g_game.flow != GameFlow::Playing)
    {
        StopPlayerPlanarMovement();
        return;
    }
    g_game.playerRagePotionTimer = std::max(0.0f, g_game.playerRagePotionTimer - dt);
    g_game.playerToughnessPotionTimer = std::max(0.0f, g_game.playerToughnessPotionTimer - dt);
    g_game.playerStaminaPotionTimer = std::max(0.0f, g_game.playerStaminaPotionTimer - dt);
    g_game.playerFireEnchantTimer = std::max(0.0f, g_game.playerFireEnchantTimer - dt);
    g_game.playerLightningEnchantTimer = std::max(0.0f, g_game.playerLightningEnchantTimer - dt);
    g_game.screenWaterSplash = std::max(0.0f, g_game.screenWaterSplash - dt * 1.45f);
    UpdateRainExposure(dt);
    const XMFLOAT3 screenWeatherFocus = WeatherSampleFocusPosition();
    const WeatherFieldSample screenWeatherField = SampleWeatherFieldCpu({screenWeatherFocus.x, screenWeatherFocus.z});
    const CloudState screenCloud = ResolveCloudState(screenWeatherField);
    const RainState screenRainState = ResolveRainState(screenWeatherField, screenCloud);
    const float screenRain = PirateViewRain::Amount(screenRainState.precipitation) * g_game.rainExposure;
    // Sustained heavy rain must be able to build a genuinely wet lens. The old
    // 0.58 ceiling kept the procedural beads and their refraction permanently
    // in the subtle range even when precipitation was fully saturated.
    const float rainWetnessFloor = SmoothStep01((screenRain - 0.06f) / 0.70f) * 0.84f;
    if (g_game.screenWaterWetness < rainWetnessFloor)
    {
        g_game.screenWaterWetness += (rainWetnessFloor - g_game.screenWaterWetness) * (1.0f - std::exp(-dt * (0.55f + screenRain * 1.20f)));
    }
    else
    {
        g_game.screenWaterWetness = std::max(rainWetnessFloor, g_game.screenWaterWetness - dt * 0.115f);
    }
    g_game.screenWaterSide += (0.0f - g_game.screenWaterSide) * (1.0f - std::exp(-dt * 0.72f));
    UpdateShopHours();
    SyncRealtimeGameKeys();
    {
        const bool windowActive = !PirateControlledCreature::OwnsPlayer() &&
            g_renderer.hwnd && GetForegroundWindow() == g_renderer.hwnd;
        const bool interactDown = IsPhysicalKeyDown('E');
        const bool jumpDown = IsPhysicalKeyDown(VK_SPACE);
        const bool modalUiOpen =
            g_game.narrative.open || g_game.pauseMenuOpen ||
            g_game.shopOpen || g_game.lootContainerOpen ||
            g_game.inventoryOpen || g_game.saveMenuOpen ||
            g_game.debugPanelOpen;

        // WM_KEYDOWN remains the zero-latency path. These physical edges are a
        // fallback for IME/child-focus routing: the visible HUD and the action
        // now consume the same selected WalkInteractionTarget even when the
        // main HWND never receives the virtual-key message.
        if (windowActive && !modalUiOpen && interactDown &&
            !g_game.playerInteractPhysicalHeld && WalkInteractionListAvailable())
        {
            PressSelectedWalkInteraction();
        }
        if (windowActive && !modalUiOpen && jumpDown &&
            !g_game.playerJumpPhysicalHeld && IsWalkMode() && !PlayerCannonActive())
        {
            TryPlayerJump();
        }
        g_game.playerInteractPhysicalHeld = interactDown;
        g_game.playerJumpPhysicalHeld = jumpDown;
    }
    navalSimulationTimer.Next(CreatureCpuStage::NavalWeatherField);
    // Fixed diagnostic weather only; boat/captain/wind/wave updates still run.
    if(!TownAboardEnvironment::Active())
        UpdateWeatherBlobs(dt * (g_game.debugWorldTime10x ? 10.0f : 1.0f));
    else if(dt>0)
    {
        ++TownAboardEnvironment::simulationSteps;
        TownAboardEnvironment::simulationSeconds+=dt;
    }
    navalSimulationTimer.Next(CreatureCpuStage::NavalWeatherLocal);
    UpdateLocalEnvironmentState(dt);
    {
        const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
        const XMFLOAT3 weatherFocus = WeatherSampleFocusPosition();
        const WeatherFieldSample field = SampleWeatherFieldCpu({weatherFocus.x, weatherFocus.z});
        const CloudState cloud = ResolveCloudState(field);
        const RainState rain = ResolveRainState(field, cloud);
        const float rainInput = Clamp01(rain.precipitation * 0.86f + field.convection * field.instability * 0.22f);
        const float sunDrying = Clamp01(weather.day * WeatherSunVisible(weather));
        const float windDrying = Clamp01(std::max(LocalWeatherWind(weather), g_game.windStrength));
        const float humidity = Clamp01(LocalWeatherFog(weather) * 0.42f + field.moisture * 0.44f + rain.precipitation * 0.42f);
        g_game.surfaceWetnessRainInput = rainInput;

        if (rainInput > 0.025f)
        {
            // Light rain builds a damp color state gradually; a full storm can
            // saturate exposed surfaces in roughly twenty to thirty seconds.
            const float absorptionRate = 0.010f + rainInput * 0.032f;
            const float saturationSlowdown = 0.52f + (1.0f - g_game.surfaceWetness) * 0.48f;
            g_game.surfaceWetness += dt * absorptionRate * saturationSlowdown;
            g_game.surfaceWetnessDryingRate = 0.0f;

            // Standing water begins only after the ordinary porous wet film is
            // established. This keeps drizzle damp while sustained rain and
            // storms gradually fill shallow basins.
            const float runoffInput = SmoothStep01((rainInput - 0.16f) / 0.72f);
            const float saturatedGround = SmoothStep01((g_game.surfaceWetness - 0.46f) / 0.46f);
            const float puddleFillRate = runoffInput * saturatedGround * (0.0045f + rainInput * 0.0105f);
            g_game.surfacePuddleAmount += dt * puddleFillRate * (0.58f + (1.0f - g_game.surfacePuddleAmount) * 0.42f);
        }
        else
        {
            // Clear sun and moving air dry the world in player-scale minutes.
            // Fog and lingering overcast slow evaporation without freezing it.
            float dryingRate = 0.0032f + sunDrying * 0.0048f + windDrying * 0.0022f;
            dryingRate *= 1.0f - humidity * 0.62f;
            dryingRate *= 0.62f + (1.0f - g_game.surfaceWetness) * 0.38f;
            g_game.surfaceWetness -= dt * dryingRate;
            g_game.surfaceWetnessDryingRate = dryingRate;

            // Puddles drain and evaporate more slowly than the thin material
            // film, leaving a visible memory after the rain has stopped.
            float puddleDryingRate = 0.00065f + sunDrying * 0.00145f + windDrying * 0.00055f;
            puddleDryingRate *= 1.0f - humidity * 0.48f;
            g_game.surfacePuddleAmount -= dt * puddleDryingRate;
        }
        g_game.surfaceWetness = Clamp01(g_game.surfaceWetness);
        g_game.surfacePuddleAmount = Clamp01(g_game.surfacePuddleAmount);
    }
    navalSimulationTimer.Next(CreatureCpuStage::NavalWeatherWind);
    UpdateWorldWind(dt);
    UpdateAtmosphericWindLayers(dt);
    if(PirateColossusTest::RuntimeEnabled())
        PirateAtmosphereCut::Advance(dt,g_game.atmosphericWind.lowCloud.advection);
    g_game.stormOcean = ResolveStormOceanParams(g_game.timeSeconds);
    g_game.oceanCurrent = OceanCurrentAt(GameClockSeconds());
    g_game.oceanWaveSet = OceanWaveSetAt(g_game.shipPosition.x, g_game.shipPosition.z, g_game.timeSeconds);
    ProcessColossusFormRequest(dt);
    const bool creaturePlayer=PirateColossusTest::navalForms && PirateControlledCreature::OwnsPlayer();
    if(PirateSkyRavager::OwnsPlayer() && !PirateColossusTest::navalForms)
    {
        UpdateSkyRavagerWorld(dt);
        return;
    }
    if(PirateColossusTest::OwnsPlayer() && !PirateColossusTest::navalForms)
    {
        UpdateColossusControlledWorld(dt);
        return;
    }
    townUpdateTimer.Next(TownUpdatePhase::WorldAutoload);
    navalSimulationTimer.Next(CreatureCpuStage::NavalWorldAutoload);
    UpdateWorldIslandAutoload();
    if(!creaturePlayer)UpdateSailHoldInteraction(dt);
    if (!creaturePlayer && IsWorldIslandWalk())
    {
        if (IsCrewFollowing())
        {
            MoveFollowingCrewAshore(g_game.captainPosition);
        }
        else
        {
            MoveFollowingCrewAboard();
        }
    }
    townUpdateTimer.Next(TownUpdatePhase::PlayerState);
    navalSimulationTimer.Next(CreatureCpuStage::NavalPlayerState);
    g_game.cannonCooldown = std::max(0.0f, g_game.cannonCooldown - dt);
    g_game.cannonCrewFatigue = std::max(0.0f, g_game.cannonCrewFatigue - dt * (IsShipBattleActive() ? 0.030f : 0.090f));
    g_game.meleeAnim = std::max(0.0f, g_game.meleeAnim - dt);
    g_game.playerRangedAnim = std::max(0.0f, g_game.playerRangedAnim - dt);
    g_game.playerBowReleaseTimer = std::max(0.0f, g_game.playerBowReleaseTimer - dt);
    if (g_game.playerBowReleaseTimer <= 0.0f)
    {
        g_game.playerBowReleaseStrength = 0.0f;
    }
    g_game.heldWeaponTimer = std::max(0.0f, g_game.heldWeaponTimer - dt);
    if (g_game.heldWeaponTimer <= 0.0f)
    {
        g_game.heldWeapon = HeldWeaponKind::None;
    }
    if(!creaturePlayer) {
    GainExperience(dt * 0.55f);
    const int maxHealth = PlayerMaxHealth();
    if (maxHealth != g_game.playerMaxHealth)
    {
        const int healthDelta = maxHealth - g_game.playerMaxHealth;
        g_game.playerMaxHealth = maxHealth;
        g_game.playerHealth = std::clamp(g_game.playerHealth + std::max(healthDelta, 0), 0, g_game.playerMaxHealth);
    }
    UpdatePlayerSurvival(dt);
    UpdatePlayerWaterState();
    }

    townUpdateTimer.Next(TownUpdatePhase::Movement);
    navalSimulationTimer.Next(CreatureCpuStage::NavalMovement);
    const bool playerHitStopped = g_game.playerCombatHitStopTimer > 0.0f;
    g_game.playerCombatHitStopTimer = std::max(0.0f, g_game.playerCombatHitStopTimer - dt);
    const float playerDt = playerHitStopped || creaturePlayer ? 0.0f : dt;

    // The normal backpack is an in-world overlay: walking input remains live
    // while the player sorts items. Contextual storage and other modal screens
    // still stop character/ship control.
    const bool inventoryBlocksMovement = g_game.inventoryOpen &&
        (g_game.storageChestOpen || !IsWalkMode());
    const bool arenaBlocksMovement = g_game.actionTestArena &&
        (g_game.actionArenaPhase == ActionArenaPhase::RewardChoice ||
            g_game.actionArenaPhase == ActionArenaPhase::Defeat);
    const XMFLOAT3 captainPositionBeforeWorldMovement = g_game.captainPosition;
    if (NavalRuntimeActive() && !g_game.inventoryOpen && !g_game.shopOpen && !g_game.lootContainerOpen &&
        !g_game.saveMenuOpen && !g_game.narrative.open)
    {
        if(!Tidebreak::Running()) UpdateFormalNavalSession();
        ApplyNavalMooringForces(dt);
        CarryNavalFootActors();
        UpdateNavalWindMages(dt);
        UpdateNavalBoardingOrders(dt);
        if(!Tidebreak::Running()) {
            UpdateNavalCrewJobs(dt);
            UpdateNavalDirector();
        }
    }
    if ((g_game.narrative.open) || (inventoryBlocksMovement) || (arenaBlocksMovement) || (g_game.pauseMenuOpen) || (g_game.shopOpen) || (g_game.lootContainerOpen) || (g_game.saveMenuOpen))
    {
        StopPlayerPlanarMovement();
        g_game.shipVelocity.x -= g_game.shipVelocity.x * std::min(4.0f * dt, 1.0f);
        g_game.shipVelocity.y -= g_game.shipVelocity.y * std::min(4.0f * dt, 1.0f);
        g_game.shipSpeed -= g_game.shipSpeed * std::min(4.0f * dt, 1.0f);
        g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min(4.0f * dt, 1.0f);
        g_game.shipRudder -= g_game.shipRudder * std::min(4.0f * dt, 1.0f);
        SyncShipGridFromWorldPosition();

    }
    else if(creaturePlayer)
    {
        // The creature owns player movement. The real ship retains its crew
        // pilot or passive drift and remains vulnerable to the live battle.
        g_game.playerMoving=false;
        if(g_navalControl.crewControl)UpdateShipSteering(dt);
        else UpdateShipPassiveDrift(dt,false);
        g_game.captainPosition=CaptainWorldPositionFromShipLocal();
        g_game.captainY=g_game.captainPosition.y;
    }
    else if (g_game.mode == PlayerMode::ShipSteering)
    {
        StopPlayerPlanarMovement();
        if (IsShipBattleActive() && !NavalRuntimeActive())
        {
            g_game.captainLocal.y = DeckGroundY();
            g_game.captainPosition = g_game.captainLocal;
            g_game.captainY = DeckGroundY();
        }
        const auto steeringStart = std::chrono::steady_clock::now();
        UpdateShipSteering(dt);
        const auto steeringEnd = std::chrono::steady_clock::now();
        g_game.debugSysSteeringCpuMs = std::chrono::duration<float, std::milli>(steeringEnd - steeringStart).count();
        if (g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting)
        {
            if (g_game.playerGrappleActive)
            {
                UpdatePlayerGrappleMovement(dt);
            }
            else if (g_game.playerGrappleFiring)
            {
                UpdatePlayerGrappleFiring(dt);
                if (g_game.playerGrappleActive)
                {
                    UpdatePlayerGrappleMovement(dt);
                }
            }
            else
            {
                UpdatePlayerGrappleRetracting(dt);
            }
        }
    }
    else
    {
        const bool passiveShipDrift = ShouldUpdateShipPassiveDrift();
        if (NavalRuntimeActive() && g_navalControl.crewControl)
        {
            const bool carryCaptain = CaptainHasOwnShipDeckSupport();
            UpdateShipSteering(dt);
            if (carryCaptain)
            {
                g_game.captainPosition = ShipVisualLocalToWorld(g_game.captainLocal, g_game.shipPosition, g_game.shipYaw);
                g_game.captainY = g_game.captainPosition.y;
            }
        }
        else if (passiveShipDrift)
        {
            // DeckWalk is a gameplay state, not proof of physical attachment.
            // During the ship/island hand-off it can remain true for a frame;
            // carrying from that flag alone overwrote the ashore captain with
            // the moving ship transform and dragged them across the island.
            UpdateShipPassiveDrift(dt, CaptainHasOwnShipDeckSupport());
        }
        else
        {
            g_game.shipVelocity.x -= g_game.shipVelocity.x * std::min(4.0f * dt, 1.0f);
            g_game.shipVelocity.y -= g_game.shipVelocity.y * std::min(4.0f * dt, 1.0f);
            g_game.shipSpeed -= g_game.shipSpeed * std::min(4.0f * dt, 1.0f);
            g_game.shipAngularVelocity -= g_game.shipAngularVelocity * std::min(4.0f * dt, 1.0f);
            g_game.shipRudder -= g_game.shipRudder * std::min(4.0f * dt, 1.0f);
            SyncShipGridFromWorldPosition();

        }
        if (g_game.playerGrappleActive && (!g_game.playerGrapplePullsTarget || IsWorldSwimming()))
        {
            UpdatePlayerGrappleMovement(dt);
        }
        else if (g_game.playerGrappleActive)
        {
            UpdateWalking(playerDt);
            UpdatePlayerGrappleMovement(dt);
        }
        else if (g_game.playerGrappleFiring)
        {
            UpdateWalking(playerDt);
            UpdatePlayerGrappleFiring(dt);
            if (g_game.playerGrappleActive && !g_game.playerGrapplePullsTarget)
            {
                UpdatePlayerGrappleMovement(dt);
            }
            else if (g_game.playerGrappleActive)
            {
                UpdatePlayerGrappleMovement(dt);
            }
            else if (g_game.playerGrappleRetracting)
            {
                UpdatePlayerGrappleRetracting(dt);
            }
        }
        else if (g_game.playerGrappleRetracting)
        {
            UpdateWalking(playerDt);
            UpdatePlayerGrappleRetracting(dt);
        }
        else
        {
            UpdateWalking(playerDt);
            UpdatePlayerGrappleMovement(dt);
        }
        UpdateGrappleMovement(dt);
    }
    townUpdateTimer.Next(TownUpdatePhase::GroundReconcile);
    navalSimulationTimer.Next(CreatureCpuStage::NavalGroundReconcile);
    if(!creaturePlayer) {
        ReconcileWorldCaptainModeWithEnvironment(captainPositionBeforeWorldMovement);
        UpdateIslandSafeGround(dt);
    }
    townUpdateTimer.Next(TownUpdatePhase::Buoyancy);
    navalSimulationTimer.Next(CreatureCpuStage::NavalBuoyancy);
    // Advance existing wake history once before external-wave ship support.
    // Ordinary wake captures current XZ and the preceding frame's fitted tilt.
    const auto rebuiltWakeSourceStart = std::chrono::steady_clock::now();
    navalSimulationTimer.Next(CreatureCpuStage::NavalWakeAdvance);
    ShipWake::Advance(dt);
    const auto buoyancyStart = std::chrono::steady_clock::now();
    const float rebuiltWakeAdvanceCpuMs = std::chrono::duration<float, std::milli>(
        buoyancyStart - rebuiltWakeSourceStart).count();
    {ShipWaterObservation::Scope timer(ShipWaterObservation::Stage::Buoyancy);
    navalSimulationTimer.Next(CreatureCpuStage::NavalBuoyancy);
    BeginShipWaterFrameCache();
    UpdateShipBuoyancy(dt);}
    const auto waterContactStart = std::chrono::steady_clock::now();
    g_game.debugSysBuoyancyCpuMs = std::chrono::duration<float, std::milli>(waterContactStart - buoyancyStart).count();
    g_simulationPerformanceObservation.buoyancyObserved = true;
    townUpdateTimer.Next(TownUpdatePhase::WaterResponse);
    navalSimulationTimer.Next(CreatureCpuStage::NavalWaterResponse);
    {ShipWaterObservation::Scope timer(ShipWaterObservation::Stage::Contacts);UpdateShipWaterInteraction(dt);}
    // The duel owns both the hull totals and the post-battle clock.
    if(!Tidebreak::Running()) {
        UpdateShipMaintenance(dt);
        if (g_game.ship.hull<=0) RecoverFromShipBattleDefeat();
    }
    if (NavalRuntimeFinished()) return;
    const auto residualWakeSourceStart = std::chrono::steady_clock::now();
    AdvanceColossusResidualWater(dt);
    AdvanceSkyRavagerResidualWater(dt);
    AdvanceColossusTestUnits(dt);
    UpdateNavalColossusPlayer(dt);
    SwimmerWater::Advance(dt);
    const float rebuiltWakeSourceCpuMs = rebuiltWakeAdvanceCpuMs + std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - residualWakeSourceStart).count();
    const auto waterSprayStart = std::chrono::steady_clock::now();
    UpdateShipSprayParticles(dt);
    const auto waterWakeStart = std::chrono::steady_clock::now();
    UpdateBowImpactEvents(dt);
    UpdateSideImpactEvents(dt);
    EmitShipWaterResponse(dt);
    if (ShipWake::state.debugSerial < g_game.debugShipWakeWaveImpulseSerial)
    {
        WakeWaveImpulse impulse;
        impulse.source = ShipWake::kIndependentImpactSource;
        const auto pose = ShipWake::PlayerPose();
        impulse.start = impulse.end = {pose.p.x, pose.p.z};
        impulse.radius = 3.0f;
        impulse.heightImpulse = g_game.debugShipWakeWaveImpulseSign * 0.12f;
        impulse.velocityImpulse = g_game.debugShipWakeWaveImpulseSign * 0.5f;
        QueueRebuiltWakeImpact(impulse);
        ShipWake::state.debugSerial = g_game.debugShipWakeWaveImpulseSerial;
    }
    if (ShipWake::state.debugSerial > g_game.debugShipWakeWaveImpulseSerial)
        ShipWake::state.debugSerial = g_game.debugShipWakeWaveImpulseSerial;
    const auto waterCpuEnd = std::chrono::steady_clock::now();
    const float contactCpuMs = std::max(0.0f,
        std::chrono::duration<float, std::milli>(waterSprayStart - waterContactStart).count() - rebuiltWakeSourceCpuMs);
    const float sprayCpuMs = std::chrono::duration<float, std::milli>(waterWakeStart - waterSprayStart).count();
    const float wakeCpuMs = std::chrono::duration<float, std::milli>(waterCpuEnd - waterWakeStart).count() + rebuiltWakeSourceCpuMs;
    g_game.debugSysWaterContactCpuMs = contactCpuMs;
    g_game.debugSysSprayCpuMs = sprayCpuMs;
    g_game.debugSysWakeCpuMs = wakeCpuMs;
    g_simulationPerformanceObservation.waterResponseObserved = true;
    const float shipWaterCpuMs = g_game.debugSysBuoyancyCpuMs + contactCpuMs + sprayCpuMs + wakeCpuMs;
    g_game.debugShipWaterContactCpuMs = contactCpuMs;
    g_game.debugShipWaterSprayCpuMs = sprayCpuMs;
    g_game.debugShipWaterWakeCpuMs = wakeCpuMs;
    g_game.debugShipWaterCpuMs = shipWaterCpuMs;
    g_game.debugShipWaterCpuAverageMs = g_game.debugShipWaterCpuAverageMs > 0.0f
        ? g_game.debugShipWaterCpuAverageMs + (shipWaterCpuMs - g_game.debugShipWaterCpuAverageMs) * 0.08f
        : shipWaterCpuMs;
    g_game.debugShipWaterCpuSamplePeakMs = std::max(g_game.debugShipWaterCpuSamplePeakMs, shipWaterCpuMs);
    g_game.debugShipWaterCpuSampleTime += dt;
    if (g_game.debugShipWaterCpuSampleTime >= 1.0f)
    {
        g_game.debugShipWaterCpuPeakMs = g_game.debugShipWaterCpuSamplePeakMs;
        g_game.debugShipWaterCpuSamplePeakMs = 0.0f;
        g_game.debugShipWaterCpuSampleTime = 0.0f;
    }

    townUpdateTimer.Next(TownUpdatePhase::Items);
    navalSimulationTimer.Next(CreatureCpuStage::NavalItems);
    if(!PirateControlledCreature::OwnsPlayer()) {
        UpdatePersonalSkillPractice(dt);
        UpdateBookStudy(dt);
        UpdatePlayerHullRepair(dt);
        UpdateScenePickups(dt);
        UpdateLootContainers(dt);
    }
    if (NavalRuntimeActive())
    {
        UpdateNavalCaptainLocation();
        UpdateNavalDeckGuardOutcomes();
    }
    townUpdateTimer.Next(TownUpdatePhase::ShipBattle);
    navalSimulationTimer.Next(CreatureCpuStage::NavalShipBattle);
    if(Tidebreak::InStory()) Tidebreak::SeaStep(dt);
    else if(Tidebreak::Active()) Tidebreak::Update(dt);
    else UpdateShipBattle(dt);
    if (NavalRuntimeActive() && !NavalRuntimeFinished())
    {
        ResolveNavalShipContacts();
        if(!Tidebreak::Running()) UpdateNavalConnection(dt);
        CarryNavalCaptainWithEnemyDeck();
        UpdateNavalCaptainLocation();
        UpdateNavalDeckGuardOutcomes();
        CarryNavalFootActors();
    }
    if (NavalRuntimeFinished()) return;
    if(!Tidebreak::InStory())UpdateSeaEncounterDirector(dt);
    UpdateDeckHazards(dt);

    townUpdateTimer.Next(TownUpdatePhase::Combat);
    navalSimulationTimer.Next(CreatureCpuStage::NavalCombat);
    navalSimulationTimer.Next(CreatureCpuStage::NavalProjectiles);
    UpdateProjectiles(dt);
    navalSimulationTimer.Next(CreatureCpuStage::NavalCombatActors);
    if (NavalRuntimeActive()) UpdateNavalDeckGuardOutcomes();
    if (!NavalRuntimeActive() && (g_game.scene == SceneKind::ShipDeck || IsIslandInteractionScene() || g_game.mode == PlayerMode::ShipSteering))
    {
        UpdateCrewNeedsAndJobs(dt);
    }
    UpdateCrewCasualties(dt);
    UpdateFootCombat(dt, playerDt);
    if (NavalRuntimeActive())
    {
        for (FootUnit& unit : g_game.footUnits) ConstrainNavalFootActor(unit);
        UpdateNavalDeckGuardOutcomes();
    }

    UpdateTrollRockProjectiles(dt);
    UpdateMonsterSpells(dt);
    UpdatePlayerThrowables(dt);
    if(!PirateControlledCreature::OwnsPlayer()) {
        UpdatePlayerWaterState();
        UpdatePlayerWaterExhaustion(dt);
        UpdatePlayerStaminaRecovery(dt);
        UpdatePassiveRecovery(dt);
    }
    UpdateFootShots(dt);
    if(!PirateControlledCreature::OwnsPlayer())UpdatePlayerThrowAction(playerDt);
    townUpdateTimer.Next(TownUpdatePhase::Camera);
    navalSimulationTimer.Next(CreatureCpuStage::NavalCamera);
    if(!PirateControlledCreature::OwnsPlayer())UpdateFollowCamera(dt);
    if(Tidebreak::Playable()) Tidebreak::AlignEye();
    // Only the explicit no-save frame-target harness pins its observation
    // point. Ordinary Release play and interactive visual checks stay movable;
    // NPCs, weather, collision, simulation and rendering still run normally.
    static const bool fixedTargetPose = TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_FIXED_POSE", false);
    static const bool fixedAboardCamera = TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_ABOARD_CAMERA", false);
    static bool targetPoseCaptured = false;
    static PlayerMode targetMode=PlayerMode::IslandWalk;
    static XMFLOAT3 targetEye{}, targetCaptain{};
    static float targetYaw=0, targetPitch=0, targetCaptainYaw=0;
    const bool pinWalkingActor=fixedTargetPose && g_game.mode==PlayerMode::IslandWalk;
    const bool pinAboardCamera=fixedAboardCamera &&
        (g_game.mode==PlayerMode::ShipSteering || g_game.mode==PlayerMode::DeckWalk);
    if ((pinWalkingActor || pinAboardCamera) && g_directGameplaySession &&
        g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap)
    {
        if (!targetPoseCaptured || targetMode!=g_game.mode)
        {
            targetEye=g_game.camera.position; targetCaptain=g_game.captainPosition;
            targetYaw=g_game.camera.yaw; targetPitch=g_game.camera.pitch; targetCaptainYaw=g_game.captainYaw;
            if(pinAboardCamera && TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_HARBOR_ABOARD",false))
            {
                const int island=IslandIndexAtGrid(kGoldenSliceHomePortGridX,kGoldenSliceHomePortGridZ);
                if(island>=0 && static_cast<size_t>(island)<g_game.islands.size())
                {
                    const auto& town=g_game.islands[static_cast<size_t>(island)];
                    // Fixed observer off the starboard quarter, looking past
                    // the sail at the town. Do not pin/move the live vessel.
                    targetEye={town.position.x+14.f,10.f,town.position.z-town.radius-40.f};
                    targetYaw=-.23f;targetPitch=-.06f;
                }
            }
            targetPoseCaptured=true;
            targetMode=g_game.mode;
        }
        g_game.camera.position=targetEye; g_game.camera.yaw=targetYaw; g_game.camera.pitch=targetPitch;
        // Aboard measurements pin only the observer. Ship/captain physics,
        // buoyancy and waves remain live; do not fabricate island ownership.
        if(pinWalkingActor)
        {
            g_game.captainPosition=targetCaptain; g_game.captainY=targetCaptain.y; g_game.captainYaw=targetCaptainYaw;
        }
    }
    else targetPoseCaptured=false;
}
