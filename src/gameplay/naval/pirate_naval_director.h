#pragma once

// Session-owned command state. Ship slots are stable within a lab session;
// restarting clears all target references rather than migrating old orders.
enum class NavalSailingIntent { Autonomous, Board, KeepDistance, Withdraw };
enum class NavalControlStatus { Manual, NoHelmsman, NoTarget, Sailing, ReturningForCaptain, AwaitCaptain };
struct NavalCommandState
{
    NavalSailingIntent intent = NavalSailingIntent::Autonomous;
    int approachTarget = -1;
    int focusTarget = -1;
    uint64_t revision = 0;
    float withdrawalYaw = 0.0f;
    bool pickupWaiting = false;
};
struct NavalControlFrame
{
    float throttle = 0.0f;
    float rudder = 0.0f;
    NavalControlStatus status = NavalControlStatus::NoHelmsman;
    int navigationTarget = -1;
    bool crewControl = false;
};
struct NavalCommandWheel
{
    bool open = false;
    bool restoreCapture = false;
    int hovered = -1;
    int target = -1;
};
NavalCommandState g_navalCommand;
NavalControlFrame g_navalControl;
NavalCommandWheel g_navalWheel;
constexpr const char* kNavalOrderLabels[]{"AUTONOMOUS", "BOARD SHIP", "KEEP DISTANCE", "WITHDRAW", "FOCUS FIRE"};

bool NavalTargetValid(int index)
{
    const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(index, g_game);
    return enemy && !IsShipBattleEnemySinking(*enemy) && !enemy->surrendered;
}

int NearestNavalTarget()
{
    int best = -1;
    float distance = 1e30f;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        if (NavalTargetValid(i))
        {
            const float d = Length2D(g_game.shipPosition, g_game.enemyShips[static_cast<size_t>(i)].worldPosition);
            if (d < distance) { distance = d; best = i; }
        }
    return best;
}

int NavalTargetUnderViewCpu(const XMFLOAT3& originalMainEye)
{
    int best = -1;
    float bestAlignment = 0.965f;
    const XMFLOAT3 forward = ShipForward(g_game.camera.yaw);
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
        if (NavalTargetValid(i))
        {
            const XMFLOAT3 target = g_game.enemyShips[static_cast<size_t>(i)].worldPosition;
            const XMFLOAT3 direction = Direction2D(originalMainEye, target);
            const float alignment = direction.x * forward.x + direction.z * forward.z;
            if (alignment > bestAlignment && Length2D(originalMainEye, target) < 220.0f)
            { best = i; bestAlignment = alignment; }
        }
    if (best < 0)
    {
        const int nearest = NearestNavalTarget();
        if (nearest >= 0 && Length2D(g_game.shipPosition, g_game.enemyShips[static_cast<size_t>(nearest)].worldPosition) <= 220.0f)
            best = nearest;
    }
    return best;
}

int NavalTargetUnderView() {return NavalTargetUnderViewCpu(g_renderCameraPosition);}

// Same original angular sectors: five real orders and center/ESC cancellation.
int NavalCommandWheelHoverCpu(float normalizedX,float normalizedY,float widthPerHeight)
{
    const float x=(normalizedX-0.5f)*widthPerHeight;
    const float y=normalizedY-0.5f;
    const float radius=std::sqrt(x*x+y*y);
    float angle=std::atan2(x,-y);if(angle<0)angle+=XM_2PI;
    return radius<0.065f||radius>0.36f?-1:static_cast<int>((angle+XM_PI/5.0f)/(XM_2PI/5.0f))%5;
}
void OpenNavalCommandWheelCpu(const XMFLOAT3& originalMainEye)
{
    if(PiratePrologue::ShipDisabled())return;
    g_navalWheel.open=true;g_navalWheel.restoreCapture=g_game.mouseCaptured;
    g_navalWheel.target=NavalTargetUnderViewCpu(originalMainEye);g_navalWheel.hovered=-1;
    ResetGameKeys();g_game.playerNormalAttackHeld=false;g_game.playerSpecialHeld=false;
}

void ResetNavalDirector()
{
    DiscardPlayerCannon(); // A new GameState may already have replaced the old world.
    g_navalTestStage = NavalTestStage::Battle;
    g_navalDisengageStart = {};
    g_navalDisengageStableTime = 0.0f;
    g_navalConnection = {};
    g_navalBoarding = {};
    g_navalCommand = {};
    g_navalControl = {};
    g_navalWheel = {};
    g_navalCaptainLocation = {};
    g_navalGrappleShip = -1;
    g_navalGrappleLocal = {};
}

void StartNavalConnectionToShip(int target)
{
    if (target < 0 || target >= kMaxShipBattleEnemyShips ||
        !NavalEnemyDeckEnabled(g_game.enemyShips[static_cast<size_t>(target)])) return;
    if (g_navalConnection.enemy != target || g_navalConnection.phase == NavalConnectionPhase::None)
    {
        g_navalConnection = {};
        g_navalConnection.enemy = target;
        g_navalConnection.phase = NavalConnectionPhase::Closing;
        for (NavalCrewTask& task : g_navalCrewTasks) if (task.boarding) task = {};
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(target)];
        const XMFLOAT3 right = ShipRight(enemy.yaw);
        const float side = (enemy.worldPosition.x-g_game.shipPosition.x)*right.x +
            (enemy.worldPosition.z-g_game.shipPosition.z)*right.z;
        g_navalConnection.side = side < 0.0f ? -1.0f : 1.0f;
    }
}

bool IssueNavalOrder(int order, int target)
{
    if (!NavalRuntimeActive() || NavalRuntimeFinished() || order < 0 || order >= 5) return false;
    if (order == 1 && !NavalTargetValid(target))
    {
        target = NearestNavalTarget();
        if (target >= 0 && Length2D(g_game.shipPosition, g_game.enemyShips[static_cast<size_t>(target)].worldPosition) > 220.0f)
            target = -1;
    }
    if ((order == 1 || order == 4) && !NavalTargetValid(target))
    {
        LogMessage(L"No pirate target in range. Look toward a ship within 220 metres.");
        WriteRuntimeDiagnostic("boarding_order_rejected", "no_target_in_range");
        return false;
    }
    if (order == 1)
    {
        if (g_navalConnection.phase == NavalConnectionPhase::Releasing)
        { LogMessage(L"Finish casting off before starting another boarding approach."); return false; }
        if (g_navalConnection.phase >= NavalConnectionPhase::Deploying && g_navalConnection.enemy != target)
        { LogMessage(L"Cast off the existing connection before boarding another ship."); return false; }
        StartNavalConnectionToShip(target);
        g_navalConnection.releaseRequested = false;
        g_navalConnection.captainCastOff = false;
    }
    else if (order != 4 && g_navalConnection.phase != NavalConnectionPhase::None)
    {
        g_navalConnection.releaseRequested = true;
        if (order == 3 && NavalCaptainAtLines()) g_navalConnection.captainCastOff = true;
    }
    if (order == 4) g_navalCommand.focusTarget = target;
    else
    {
        g_navalCommand.intent = static_cast<NavalSailingIntent>(order);
        g_navalCommand.approachTarget = order == 1 ? target : -1;
        g_navalCommand.pickupWaiting = false;
        if (order == 0) g_navalCommand.focusTarget = -1;
        if (order == 3)
        {
            const int threat = NearestNavalTarget();
            g_navalCommand.withdrawalYaw = threat < 0 ? g_game.shipYaw :
                std::atan2(g_game.shipPosition.x - g_game.enemyShips[static_cast<size_t>(threat)].worldPosition.x,
                    g_game.shipPosition.z - g_game.enemyShips[static_cast<size_t>(threat)].worldPosition.z);
        }
    }
    ++g_navalCommand.revision;
    WriteRuntimeDiagnostic("naval_order", std::string(kNavalOrderLabels[order]) + " target=" + std::to_string(target));
    wchar_t message[128];
    std::swprintf(message, std::size(message), L"Captain's order: %hs", kNavalOrderLabels[order]);
    LogMessage(message);
    return true;
}

bool NavalCrewNeedsPickup()
{
    if (g_navalConnection.phase >= NavalConnectionPhase::Deploying) return false;
    for (const FootUnit& unit : g_game.footUnits)
        if (unit.alive && unit.health > 0 && unit.team == UnitTeam::Ally && unit.navalHomeShip == 0 &&
            unit.crewLifeState == CrewCombatLifeState::Active && NavalActorRecovering(unit)) return true;
    return false;
}

void SetNavalHelmControl(float desiredYaw, float throttle)
{
    const float error = WrapAngle(desiredYaw - g_game.shipYaw);
    g_navalControl.throttle = throttle * (std::abs(error) > 1.4f ? 0.45f : 1.0f);
    g_navalControl.rudder = std::clamp(error * 1.4f - g_game.shipAngularVelocity * (OwnShipIsWarship()?1.3f:.8f), -1.0f, 1.0f);
}

float NavalWarshipCrewBroadsideHeading(const ShipBattleEnemyShip& target)
{
    const XMFLOAT3 point = NavalCannonEnemyAimPoint(target);
    const XMFLOAT2 velocity{target.worldVelocity.x, target.worldVelocity.z};
    float bestHeading = g_game.shipYaw;
    float bestScore = 1e30f;
    for (const auto side : {BroadsideSide::Port, BroadsideSide::Starboard})
    {
        const float sign = ShipBattleSideSign(side);
        std::array<float, pirate::warship_cannons::kGunsPerSide> muzzlePositions{};
        float totalZ = 0.0f;
        int loaded = 0;
        for (const ShipStation& station : g_game.shipStations)
        {
            if (!IsShipStationAvailableForCurrentHull(station) || !CannonMatchesBroadside(station, side) ||
                !NavalCannonReady(station.stableId)) continue;
            const int gun = NavalPlayerCannonGun(station);
            if (gun < 0) continue;
            const float muzzleZ = NavalWarshipCannonMuzzle(gun, sign).z;
            totalZ += muzzleZ;
            muzzlePositions[loaded++] = muzzleZ;
            if (loaded == static_cast<int>(muzzlePositions.size())) break;
        }
        if (!loaded) continue;
        const float centerZ = totalZ / loaded;
        // If only bow and stern guns are loaded, don't aim the empty middle.
        const float muzzleZ = *std::min_element(muzzlePositions.begin(), muzzlePositions.begin() + loaded,
            [&](float a, float b) { return std::abs(a - centerZ) < std::abs(b - centerZ); });
        const float heading = NavalWarshipBroadsideHeading(g_game.shipPosition, point, velocity,
            kNavalFriendlyCannonSpeed, sign, muzzleZ);
        const float score = std::abs(WrapAngle(heading - g_game.shipYaw)) - 0.025f * loaded;
        if (score < bestScore) { bestScore = score; bestHeading = heading; }
    }
    return bestHeading;
}

void UpdateNavalDirector()
{
    g_navalControl = {};
    if (!NavalRuntimeActive() || NavalRuntimeFinished()) return;
    CarryNavalCaptainWithEnemyDeck();
    UpdateNavalCaptainLocation();
    if (!NavalTargetValid(g_navalCommand.focusTarget)) g_navalCommand.focusTarget = -1;
    const bool captainHelm = g_game.mode == PlayerMode::ShipSteering;
    const bool staffedHelm = !captainHelm && NavalHelmStaffed();
    const bool warshipGunnery = staffedHelm && OwnShipIsWarship() && NavalRuntimeBattlePhase() &&
        (g_navalCommand.intent == NavalSailingIntent::Autonomous || g_navalCommand.intent == NavalSailingIntent::KeepDistance) &&
        g_game.fireDoctrine != FireDoctrine::HoldFire;
    const Projectile* pendingBroadside = warshipGunnery ? PendingNavalShipBroadside(-1) : nullptr;
    const bool hasGunneryAmmo = warshipGunnery && g_game.ship.cannons > 0 &&
        (CannonAmmoStock(CannonAmmoKind::Round) > 0 || CannonAmmoStock(CannonAmmoKind::Chain) > 0 ||
            CannonAmmoStock(CannonAmmoKind::Grape) > 0);
    const bool loadedBattery = hasGunneryAmmo &&
        (NavalReadyCannonCount(BroadsideSide::Port) > 0 || NavalReadyCannonCount(BroadsideSide::Starboard) > 0);
    const bool canManeuverForGuns = loadedBattery || (hasGunneryAmmo && !pendingBroadside &&
        (NavalStaffedCannonCount(BroadsideSide::Port) > 0 || NavalStaffedCannonCount(BroadsideSide::Starboard) > 0));
    if (NavalRuntimeBattlePhase() && g_navalCommand.intent == NavalSailingIntent::Autonomous &&
        g_navalConnection.phase == NavalConnectionPhase::None)
    {
        const int incoming = NearestNavalTarget();
        if (incoming >= 0)
        {
            const float distance = Length2D(g_game.shipPosition, g_game.enemyShips[static_cast<size_t>(incoming)].worldPosition);
            // Let a functioning battery finish its maneuver before committing to automatic boarding.
            if (distance < 32.0f && (distance < 20.0f || (!canManeuverForGuns && !pendingBroadside) || NavalFriendlyAboardEnemy(incoming)))
                StartNavalConnectionToShip(incoming);
        }
    }
    const bool manualInput = captainHelm && (g_game.keys['W'] || g_game.keys['S'] || g_game.keys['A'] || g_game.keys['D'] || g_game.keys[VK_SPACE]);
    const bool commandedApproach = g_navalCommand.intent == NavalSailingIntent::Board && NavalConnectionTargetValid();
    if (captainHelm && (manualInput || !commandedApproach))
    { g_navalControl.status = NavalControlStatus::Manual; return; }
    if (g_navalCommand.intent == NavalSailingIntent::Board && !NavalConnectionTargetValid())
    {
        g_navalControl.status = NavalControlStatus::NoTarget;
        return; // An explicit approach never silently switches to another ship.
    }
    if (!captainHelm && !staffedHelm) return;
    g_navalControl.crewControl = true;
    if (g_navalTestActive && g_navalTestStage == NavalTestStage::WatchingSink)
    {
        SetNavalHelmControl(g_game.shipYaw, std::clamp(-g_game.shipSpeed * 0.55f, -0.65f, 0.65f));
        g_navalControl.status = NavalControlStatus::Sailing;
        return;
    }
    if (NavalCrewNeedsPickup())
    {
        // Keep the manual helm available. An autonomous helmsman slows down
        // until swimmers are aboard, then resumes the captain's existing order.
        const float speed = g_game.shipSpeed;
        SetNavalHelmControl(g_game.shipYaw, std::clamp(-speed * 0.45f, -0.55f, 0.55f));
        return;
    }
    if (NavalConnectionTargetValid() && g_navalConnection.phase != NavalConnectionPhase::None)
    {
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(g_navalConnection.enemy)];
        const XMFLOAT3 forward = ShipForward(enemy.yaw), right = ShipRight(enemy.yaw);
        const float separation = NavalConnectionSeparation();
        const float longitudinal=NavalConnectionLongitudinalOffset();
        const XMFLOAT3 berth{enemy.worldPosition.x-right.x*g_navalConnection.side*separation+forward.x*longitudinal, 0.0f,
            enemy.worldPosition.z-right.z*g_navalConnection.side*separation+forward.z*longitudinal};
        const float dx=berth.x-g_game.shipPosition.x, dz=berth.z-g_game.shipPosition.z;
        const float lateral=dx*right.x+dz*right.z, along=dx*forward.x+dz*forward.z;
        float desiredYaw=enemy.yaw;
        const float enemySpeed=enemy.worldVelocity.x*forward.x+enemy.worldVelocity.z*forward.z;
        float desiredSpeed = 0.0f;
        float ownSpeed = g_game.shipVelocity.x*forward.x+g_game.shipVelocity.y*forward.z;
        if (g_navalConnection.phase == NavalConnectionPhase::Closing && !g_navalConnection.releaseRequested)
        {
            // Enter from the quarter, then sail parallel into the final berth.
            // A lateral gap alone must not result in zero forward throttle.
            if (std::abs(lateral) > 2.2f || along < -2.0f) g_navalConnection.approachLinedUp = false;
            const float sx = dx - forward.x * 5.0f, sz = dz - forward.z * 5.0f;
            const float stagingDistance = std::hypot(sx, sz);
            if (stagingDistance < 1.6f || (std::abs(lateral) < 0.95f && along > -0.35f && along < 6.0f))
                g_navalConnection.approachLinedUp = true;
            if (!g_navalConnection.approachLinedUp)
            {
                desiredYaw = std::atan2(sx, sz);
                const XMFLOAT3 heading = ShipForward(desiredYaw);
                ownSpeed = g_game.shipVelocity.x*heading.x+g_game.shipVelocity.y*heading.z;
                desiredSpeed = std::clamp(stagingDistance * 0.45f, 0.0f, 2.8f);
            }
            else
            {
                desiredYaw += std::clamp(std::atan2(lateral, std::max(1.5f, along)), -0.45f, 0.45f);
                desiredSpeed = std::clamp(enemySpeed + along * 0.45f, -0.5f, 1.4f);
                if (std::abs(along) < 0.80f && std::abs(lateral) > 1.60f)
                    g_navalConnection.approachLinedUp = false;
            }
        }
        else desiredSpeed = std::clamp(enemySpeed + along * 0.45f, -0.5f, 1.0f);
        const float throttle=std::clamp(desiredSpeed*0.12f+(desiredSpeed-ownSpeed)*0.55f,-0.65f,0.85f);
        SetNavalHelmControl(desiredYaw,throttle);
        g_navalControl.navigationTarget=g_navalConnection.enemy;
        g_navalControl.status=NavalControlStatus::Sailing;
        return;
    }
    if (g_navalCommand.intent == NavalSailingIntent::Withdraw && g_navalCaptainLocation.supportedShip != 0)
    {
        g_navalControl.status = NavalControlStatus::AwaitCaptain;
        if (g_navalCaptainLocation.place == NavalCaptainPlace::Water)
        {
            const XMFLOAT3 captain = g_navalCaptainLocation.worldPosition;
            const float distance = Length2D(captain, g_game.shipPosition);
            // Approach a stand-off area, not the swimmer's body. The existing
            // swim/rope-ladder interaction completes boarding; no actor snap.
            if (distance <= 10.0f) g_navalCommand.pickupWaiting = true;
            else if (distance > 14.0f) g_navalCommand.pickupWaiting = false;
            if (!g_navalCommand.pickupWaiting)
            {
                g_navalControl.status = NavalControlStatus::ReturningForCaptain;
                SetNavalHelmControl(std::atan2(captain.x - g_game.shipPosition.x, captain.z - g_game.shipPosition.z),
                    std::clamp((distance - 10.0f) / 24.0f, 0.0f, 0.65f));
            }
        }
        // Ladder/airborne/ashore: no thrust while awaiting physical support.
        // Open-water rendezvous is not an island or enemy-deck route planner.
        return;
    }
    g_navalCommand.pickupWaiting = false;
    int target = g_navalCommand.intent == NavalSailingIntent::Board ?
        g_navalCommand.approachTarget : NearestNavalTarget();
    if (canManeuverForGuns && g_navalCommand.focusTarget >= 0 && !NavalFriendlyAboardEnemy(g_navalCommand.focusTarget))
        target = g_navalCommand.focusTarget;
    if (pendingBroadside && NavalTargetValid(pendingBroadside->targetEnemyIndex) &&
        !NavalFriendlyAboardEnemy(pendingBroadside->targetEnemyIndex))
    {
        target = pendingBroadside->targetEnemyIndex;
        const auto& enemy = g_game.enemyShips[static_cast<size_t>(target)];
        const float side = pendingBroadside->cannonSide;
        SetNavalHelmControl(NavalWarshipBroadsideHeading(g_game.shipPosition, NavalCannonEnemyAimPoint(enemy),
            {enemy.worldVelocity.x, enemy.worldVelocity.z}, kNavalFriendlyCannonSpeed, side,
            NavalWarshipCannonMuzzle(pendingBroadside->cannonGun, side).z), 0.12f);
        g_navalControl.navigationTarget = target;
        g_navalControl.status = NavalControlStatus::Sailing;
        return;
    }
    g_navalControl.navigationTarget = target;
    float desiredYaw = g_game.shipYaw;
    float throttle = 0.0f;
    if (g_navalCommand.intent == NavalSailingIntent::Withdraw)
    {
        desiredYaw = g_navalCommand.withdrawalYaw;
        throttle = 1.0f;
    }
    else if (target >= 0)
    {
        const auto& enemyShip = g_game.enemyShips[static_cast<size_t>(target)];
        const XMFLOAT3 enemy = enemyShip.worldPosition;
        const float bearing = std::atan2(enemy.x - g_game.shipPosition.x, enemy.z - g_game.shipPosition.z);
        const float distance = Length2D(enemy, g_game.shipPosition);
        const float range = g_navalCommand.intent == NavalSailingIntent::KeepDistance ? 48.0f : 36.0f;
        if (canManeuverForGuns && !NavalFriendlyAboardEnemy(target) && distance <= 72.0f)
        {
            if (loadedBattery && std::abs(distance - range) <= 6.0f)
            {
                desiredYaw = NavalWarshipCrewBroadsideHeading(enemyShip);
                throttle = 0.12f;
            }
            else
            {
                const auto wind = NavalMageSailWindDirection({g_game.windDirection.x, 0.0f, g_game.windDirection.y});
                desiredYaw = NavalWarshipManeuverHeading(g_game.shipPosition, g_game.shipYaw, enemy, enemyShip.yaw,
                    {enemyShip.worldVelocity.x, enemyShip.worldVelocity.z}, range, {wind.x, wind.z});
                throttle = std::abs(distance - range) > 10.0f ? 0.65f : 0.32f;
            }
        }
        else if (distance > range + 5.0f) { desiredYaw = bearing; throttle = 0.8f; }
        else if (distance < range - 5.0f && g_navalCommand.intent == NavalSailingIntent::KeepDistance) { desiredYaw = bearing + XM_PI; throttle = 0.7f; }
        else { desiredYaw = bearing + XM_PIDIV2; throttle = 0.12f; }
    }
    else { g_navalControl.status = NavalControlStatus::NoTarget; return; }
    SetNavalHelmControl(desiredYaw, throttle);
    g_navalControl.status = NavalControlStatus::Sailing;
}

const char* NavalControlLabel()
{
    if (g_navalControl.crewControl && NavalCrewNeedsPickup()) return "SLOWING FOR OVERBOARD CREW";
    if (g_navalConnection.phase != NavalConnectionPhase::None && NavalConnectionTargetValid())
    {
        if (g_navalConnection.releaseRequested && !NavalConnectionCanCastOff()) return "WAITING FOR CAPTAIN / CREW / GANGWAY";
        if (g_navalConnection.releaseRequested && !g_navalConnection.handStaffed)
            return g_navalConnection.captainCastOff && NavalCaptainAtLines() ? "CAPTAIN CASTING OFF" :
                "AT LINE POST: C > WITHDRAW TO CAST OFF";
        if (g_navalControl.status == NavalControlStatus::Manual) return "CONNECTION: MANUAL HELM";
        if (!NavalHelmStaffed() && g_game.mode != PlayerMode::ShipSteering) return "BOARDING: WAITING FOR HELMSMAN";
        if (!g_navalConnection.handStaffed) return "BOARDING: WAITING FOR LINE HANDLER";
        switch (g_navalConnection.phase)
        {
        case NavalConnectionPhase::Closing: return "MATCHING COURSE AND SPEED";
        case NavalConnectionPhase::Lines: return "CREW SECURING LINES";
        case NavalConnectionPhase::Deploying: return "CREW LOWERING GANGWAY";
        case NavalConnectionPhase::Open: return "GANGWAY OPEN / WALK ACROSS";
        case NavalConnectionPhase::Releasing: return "CREW CASTING OFF";
        default: break;
        }
    }

    switch (g_navalControl.status)
    {
    case NavalControlStatus::Manual: return "CAPTAIN AT HELM";
    case NavalControlStatus::NoHelmsman: return "WAITING FOR HELMSMAN";
    case NavalControlStatus::NoTarget: return "NO NAVIGATION TARGET";
    case NavalControlStatus::ReturningForCaptain: return "RETURNING FOR CAPTAIN";
    case NavalControlStatus::AwaitCaptain: return "WAITING FOR CAPTAIN TO BOARD";
    default: return "CREW SAILING";
    }
}

// Backend-independent close writes the real wheel/keys and invokes the actual
// IssueNavalOrder once. The caller alone owns its real HWND capture policy.
bool CloseNavalCommandWheelCpu(bool execute)
{
    if(!g_navalWheel.open)return false;
    const NavalCommandWheel closing=g_navalWheel;g_navalWheel={};
    ResetGameKeys();g_game.playerNormalAttackHeld=false;
    g_game.playerSpecialHeld=false;g_game.playerMeleeQueued=false;
    if(execute)IssueNavalOrder(closing.hovered,closing.target);
    return closing.restoreCapture;
}
void CloseNavalCommandWheel(bool execute,bool restoreCapture)
{
    if(!g_navalWheel.open)return;
    const bool wasCaptured=CloseNavalCommandWheelCpu(execute);
    CaptureMouse(g_renderer.hwnd,restoreCapture&&wasCaptured&&GetForegroundWindow()==g_renderer.hwnd);
}
