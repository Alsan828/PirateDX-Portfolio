#pragma once

// A captain reserves one existing physical mount. Other mounts keep their AI.
// Include after naval crew/director definitions, before simulation.
#include "pirate_player_cannon_state.h"

void ReleasePlayerCannonEscapeExit()
{
    if (g_playerCannonEscapeExit == PlayerCannonEscapeExit::Held)
        g_playerCannonEscapeExit = PlayerCannonEscapeExit::Released;
}

bool PlayerCannonActive() { return g_playerCannon.stationId != 0; }
bool PlayerCannonOwns(uint64_t stationId)
{ return stationId != 0 && g_playerCannon.stationId == stationId; }

ShipStation* PlayerCannonStation()
{
    if (!PlayerCannonActive()) return nullptr;
    for (ShipStation& station : g_game.shipStations)
        if (station.stableId == g_playerCannon.stationId && station.kind == ShipStationKind::Cannon &&
            station.area == ShipArea::Deck && IsShipStationAvailableForCurrentHull(station)) return &station;
    return nullptr;
}

// Use the same world barrel direction as the real projectile, including ship roll.
XMFLOAT3 PlayerCannonDirection(const ShipStation& station)
{
    (void)station;
    return NavalCannonBoreDirection(g_playerCannon.yaw,g_playerCannon.pitch,
        ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw));
}

void FacePlayerCannon()
{
    if (const ShipStation* station=PlayerCannonStation())
    {
        const XMFLOAT3 direction=PlayerCannonDirection(*station);
        g_game.camera.yaw=std::atan2(direction.x,direction.z);
        g_game.camera.pitch=std::asin(std::clamp(direction.y,-1.0f,1.0f));
        g_game.captainYaw=g_game.camera.yaw;
        g_game.desiredFacingYaw=g_game.captainYaw;
    }
}

float PlayerCannonInteractionDistance(size_t index)
{
    if (!NavalRuntimeActive() || NavalRuntimeFinished() || !IsWorldDeckWalk() ||
        !CaptainHasOwnShipDeckSupport() || index >= g_game.shipStations.size()) return 1e20f;
    const ShipStation& station = g_game.shipStations[index];
    if (!station.stableId || station.kind != ShipStationKind::Cannon || station.area != ShipArea::Deck ||
        !IsShipStationAvailableForCurrentHull(station)) return 1e20f;
    const XMFLOAT3 rear = NavalCannonWorkingPoint(station);
    return Length3D(Sub3D(CaptainWorldPosition(), ShipVisualLocalToWorld(rear,g_game.shipPosition,g_game.shipYaw)));
}

void DiscardPlayerCannon()
{
    // Session reset may follow GenerateWorld with the same seed and station IDs.
    // Never write old camera/load state into the replacement world.
    g_playerCannon = {};
    g_playerCannonInteractHeld = false;
    ReleasePlayerCannonEscapeExit();
}

void ExitPlayerCannon(bool notify)
{
    if (!PlayerCannonActive()) return;
    if (ShipStation* station = PlayerCannonStation())
        station->manualCannonHandOff = true;
    g_game.firstPerson = g_playerCannon.previousFirstPerson;
    g_game.camera.yaw = g_playerCannon.previousYaw;
    g_game.camera.pitch = g_playerCannon.previousPitch;
    g_game.cameraDesiredInitialized = false;
    g_playerCannon = {};
    ResetGameKeys();
    g_game.playerNormalAttackHeld = g_game.playerSpecialHeld = false;
    if (notify) LogMessage(L"Left cannon. Crew may resume this mount.");
}

bool EnterPlayerCannon(size_t index)
{
    if (g_playerCannonInteractHeld) return false;
    if (PlayerCannonActive()) { g_playerCannonInteractHeld=true;ExitPlayerCannon(true);return true; }
    if (g_game.flow != GameFlow::Playing || g_game.playerHealth <= 0 || g_game.ship.hull <= 0 ||
        g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice || PlayerCannonInteractionDistance(index) > 1.35f)
        return false;
    if (g_game.jumpVelocity != 0.0f || g_game.playerRepairing || g_game.playerThrowActive || g_game.playerMeleeActive ||
        g_game.playerDodgeActive || g_game.playerGrappleActive || g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting || g_game.playerClimbingShipLadder)
    { LogMessage(L"Finish your current action before taking the cannon."); return false; }
    ShipStation& station = g_game.shipStations[index];
    for (const Projectile& shot : g_game.projectiles)
        if (shot.fromPlayer && shot.shipBattleShot && !shot.cannonLaunched && shot.cannonStationId == station.stableId)
        { LogMessage(L"This cannon is already firing. Wait for ignition before taking over."); return false; }
    float remainingLoad=3.0f;
    if (OwnShipIsWarship() && station.cannonCooldownRemaining>0.0f)
        remainingLoad=std::min(remainingLoad,station.cannonCooldownRemaining);
    for (NavalCrewTask& task : g_navalCrewTasks)
        if (task.stationId == station.stableId)
        {
            if (OwnShipIsWarship() &&
                (task.state==NavalCrewTaskState::Loading || task.state==NavalCrewTaskState::Ready))
                remainingLoad=std::min(remainingLoad,std::clamp(3.0f-task.workSeconds,0.0f,3.0f));
            task = {}; // The player alone owns this mount; its cooldown stays on the station.
        }
    if (OwnShipIsWarship() && !station.cannonLoaded)
        station.cannonCooldownRemaining=remainingLoad;
    station.manualCannonHandOff = false;
    g_playerCannonInteractHeld = true;
    g_playerCannon.stationId = station.stableId;
    g_playerCannon.worldSeed = g_game.worldSeed;
    g_playerCannon.yaw = station.yaw;
    g_playerCannon.pitch = 0.0f;
    g_playerCannon.previousFirstPerson = g_game.firstPerson;
    g_playerCannon.previousYaw = g_game.camera.yaw;
    g_playerCannon.previousPitch = g_game.camera.pitch;
    g_game.firstPerson = false;
    FacePlayerCannon();
    g_game.cameraDesiredInitialized = false;
    ResetGameKeys();
    g_game.playerNormalAttackHeld = g_game.playerSpecialHeld = false;
    g_game.playerAttackInputBufferTimer=0.0f;
    g_game.playerJumpBufferTimer=0.0f;
    ClearPlayerMeleeAction();EndPlayerRangedAim();EndPlayerGuard();
    LogMessage(OwnShipIsWarship() ?
        L"Gun-deck control: mouse fine aim, left click fire, E or Esc leave. Shot exits the matching hull gun port." :
        L"Cannon: mouse aim, left click fire, E or Esc leave. Round shot, 3-second cooldown.");
    return true;
}

bool PlayerCannonValid()
{
    if (!PlayerCannonActive() || !NavalRuntimeActive() || NavalRuntimeFinished() ||
        g_playerCannon.worldSeed != g_game.worldSeed || g_game.flow != GameFlow::Playing ||
        g_game.playerHealth <= 0 || g_game.ship.hull <= 0 || !IsWorldDeckWalk() ||
        !CaptainHasOwnShipDeckSupport() || g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice ||
        g_game.pauseMenuOpen || g_game.inventoryOpen || g_game.shopOpen || g_game.lootContainerOpen ||
        g_game.narrative.open || g_game.questBoard.open || g_game.saveMenuOpen || g_game.debugPanelOpen ||
        g_cabinMenu.open || g_navalWheel.open || PirateColossusFormWheel::open || PirateGraphics::workbench.open || PirateGraphics::flyCamera.enabled ||
        g_game.playerDodgeActive || g_game.playerGrappleActive || g_game.playerClimbingShipLadder ||
        g_game.jumpVelocity != 0.0f) return false;
    for (size_t i=0;i<g_game.shipStations.size();++i)
        if (g_game.shipStations[i].stableId == g_playerCannon.stationId)
            return PlayerCannonInteractionDistance(i) <= 1.55f;
    return false;
}

void UpdatePlayerCannon(float dt)
{
    if (!IsPhysicalKeyDown('E')) g_playerCannonInteractHeld=false;
    if (!IsPhysicalKeyDown(VK_ESCAPE)) ReleasePlayerCannonEscapeExit();
    // This update runs before the simulation's modal early returns. Advance all
    // mount cooldowns only in live gameplay, including while the captain is away.
    if (NavalRuntimeActive() && !NavalRuntimeFinished() && g_game.flow == GameFlow::Playing &&
        !g_game.pauseMenuOpen && !g_navalWheel.open && !g_cabinMenu.open && !PirateColossusFormWheel::open &&
        dt > 0.0f && std::isfinite(dt))
        for (ShipStation& station : g_game.shipStations)
            station.cannonCooldownRemaining = std::max(0.0f,station.cannonCooldownRemaining-dt);
    if (!PlayerCannonActive()) return;
    if (!PlayerCannonValid()) { ExitPlayerCannon(false); return; }
    if (OwnShipIsWarship())
        if (ShipStation* station=PlayerCannonStation())
            if (station->cannonCooldownRemaining<=0.0f) station->cannonLoaded=true;
    FacePlayerCannon();
    g_game.playerNormalAttackHeld = g_game.playerSpecialHeld = false;
}

void PlayerCannonLook(float dx,float dy)
{
    if (ShipStation* station = PlayerCannonStation())
    {
        const float yawLimit=NavalCannonYawLimit(g_ownShipHullKind);
        g_playerCannon.yaw = station->yaw + std::clamp(WrapAngle(g_playerCannon.yaw-station->yaw)+dx*0.0025f,-yawLimit,yawLimit);
        // NavalGunBarrelMatrix's negative pitch elevates the muzzle.
        g_playerCannon.pitch = std::clamp(g_playerCannon.pitch+dy*0.0025f,
            NavalCannonMinimumPitch(g_ownShipHullKind),NavalCannonMaximumPitch(g_ownShipHullKind));
        FacePlayerCannon();
    }
}

bool PlayerCannonAim(uint64_t id,float& yaw,float& pitch)
{
    if (!PlayerCannonOwns(id)) return false;
    yaw=g_playerCannon.yaw;pitch=g_playerCannon.pitch;return true;
}

bool PlayerCannonProtectedTarget()
{
    // Free aim has no selected target. Conservatively retain the full existing
    // boarding/crew/captain safety contract instead of guessing a safe target.
    for (int i=0;i<kMaxShipBattleEnemyShips;++i)
        if (ActiveShipBattleEnemy(i,g_game) && NavalFriendlyAboardEnemy(i)) return true;
    return false;
}

bool BeginNavalCannonShot(Projectile& shot);
bool FirePlayerCannon()
{
    if (!PlayerCannonValid()) { ExitPlayerCannon(false); LogMessage(L"Cannon control ended: leave menus and stand at the mount on your deck."); return false; }
    if (PlayerCannonProtectedTarget())
    { LogMessage(L"Cannon safety: boarding or friendlies aboard. Hold C and choose KEEP DISTANCE to cast off; recall friendlies first."); return false; }
    ShipStation* station=PlayerCannonStation();
    if (!station) return false;
    if (station->cannonCooldownRemaining > 0.0f)
    { LogMessage(L"Cannon cooling down. Wait for READY."); return false; }
    if (OwnShipIsWarship() && !station->cannonLoaded)
    { LogMessage(L"This gun is loading. Stay at the control until READY."); return false; }
    int& roundShotStock = CannonAmmoStock(CannonAmmoKind::Round);
    if (roundShotStock <= 0)
    { LogMessage(L"No round shot remaining for this cannon."); return false; }
    Projectile shot;
    shot.fromPlayer=true;shot.shipBattleShot=true;shot.cannonManualAim=true;
    shot.cannonStationId=station->stableId;shot.cannonBase=station->position;
    shot.cannonGun=NavalPlayerCannonGun(*station);
    shot.cannonYaw=g_playerCannon.yaw;shot.cannonPitch=g_playerCannon.pitch;
    shot.cannonSide=CannonMatchesBroadside(*station,BroadsideSide::Port)?-1.0f:1.0f;
    shot.cannonAmmo=CannonAmmoKind::Round;
    const BroadsideSide side=shot.cannonSide<0?BroadsideSide::Port:BroadsideSide::Starboard;
    // Existing one-gun damage formula; no projectile or hit shortcut.
    shot.damage=22+ActiveCannonCrewCount(side)*4+static_cast<int>(CannonCrewEfficiency(side)*1.5f)+g_game.playerStats.cunning;
    if (!BeginNavalCannonShot(shot)) { LogMessage(L"Cannon could not fire."); return false; }
    g_game.projectiles.push_back(std::move(shot));
    --roundShotStock;
    station->cannonCooldownRemaining=3.0f;
    if (OwnShipIsWarship()) station->cannonLoaded=false;
    g_game.cannonCrewFatigue=Clamp01(g_game.cannonCrewFatigue+0.105f);
    return true;
}

XMFLOAT3 ResolveFollowCameraPosition(const XMFLOAT3& focus,const XMFLOAT3& desired,float radius);

bool ApplyPlayerCannonCamera(XMMATRIX& view,XMFLOAT3& eye)
{
    if (!PlayerCannonValid()) return false;
    const ShipStation* station=PlayerCannonStation();if(!station)return false;
    const XMMATRIX shipWorld=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    const float side=CannonMatchesBroadside(*station,BroadsideSide::Port)?-1.0f:1.0f;
    const XMFLOAT3 muzzle=NavalTransformPoint(NavalCannonMuzzleLocal(g_ownShipHullKind,
        NavalPlayerCannonGun(*station),side,station->position,g_playerCannon.yaw,g_playerCannon.pitch),shipWorld);
    const XMFLOAT3 direction=PlayerCannonDirection(*station);
    // Center the camera arm on the physical cannon, never the captain's shoulder.
    // The trunnion and ship-up vector use the same owner transform as the barrel.
    // A gun-deck control camera stays at its reachable upper-deck work post;
    // the reticle still follows the matching physical mouth below that deck.
    const XMFLOAT3 pivot=NavalTransformPoint(Add3D(station->position,
        {0,OwnShipIsWarship()?1.0f:kNavalGunTrunnionY*kNavalGunScale,0}),shipWorld);
    XMFLOAT3 shipUp;
    XMStoreFloat3(&shipUp,XMVector3Normalize(XMVector3TransformNormal(XMVectorSet(0,1,0,0),shipWorld)));
    // Start the collision sweep above the barrel; retain a rear third-person arm.
    const XMFLOAT3 focus=Add3D(pivot,Scale3D(shipUp,0.35f));
    const XMFLOAT3 desired=Add3D(Add3D(focus,Scale3D(direction,-2.10f)),Scale3D(shipUp,0.75f));
    eye=ResolveFollowCameraPosition(focus,desired,0.12f);
    // The center reticle references the bore at 40 m, not an invented hit point.
    // Mouse input still rotates the barrel; gravity and real contact remain unchanged.
    const XMFLOAT3 target=Add3D(muzzle,Scale3D(direction,40.0f));
    view=XMMatrixLookAtLH(XMLoadFloat3(&eye),XMLoadFloat3(&target),XMVectorSet(0,1,0,0));
    return true;
}
