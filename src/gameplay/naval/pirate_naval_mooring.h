#pragma once

void ClearNavalConnection(const wchar_t* reason)
{
    g_navalConnection = {};
    if (reason) LogMessage(reason);
}

void ApplyNavalMooringForces(float dt)
{
    if (!NavalConnectionTargetValid() || g_navalConnection.phase < NavalConnectionPhase::Deploying) return;
    ShipBattleEnemyShip& enemy=g_game.enemyShips[static_cast<size_t>(g_navalConnection.enemy)];
    XMFLOAT3 a,b; NavalConnectionEnds(a,b);
    const float dx=b.x-a.x,dz=b.z-a.z,length=std::max(0.01f,std::sqrt(dx*dx+dz*dz));
    const XMFLOAT3 n{dx/length,0,dz/length};
    const float opening=(enemy.worldVelocity.x-g_game.shipVelocity.x)*n.x+(enemy.worldVelocity.z-g_game.shipVelocity.y)*n.z;
    const float stretch=length-g_navalConnection.restLength;
    // Rope pulls only under tension. Equal/opposite bounded impulses retain
    // both vessels' motion; hull contact handles compression independently.
    const float tension=stretch>0.0f?std::clamp(stretch*4.0f+opening*1.8f,0.0f,3.0f):0.0f;
    const float impulse=tension*std::min(dt,0.05f);
    g_game.shipVelocity.x+=n.x*impulse;
    g_game.shipVelocity.y+=n.z*impulse;
    enemy.worldVelocity.x-=n.x*impulse;
    enemy.worldVelocity.z-=n.z*impulse;
    // Fore/aft lines resist shear and relative yaw without setting headings.
    const XMFLOAT3 forward=ShipForward(enemy.yaw);
    const float shear=(b.x-a.x)*forward.x+(b.z-a.z)*forward.z;
    const float sliding=(enemy.worldVelocity.x-g_game.shipVelocity.x)*forward.x+(enemy.worldVelocity.z-g_game.shipVelocity.y)*forward.z;
    const float correction=std::clamp(shear*1.4f+sliding*1.1f,-1.4f,1.4f)*std::min(dt,0.05f);
    g_game.shipVelocity.x+=forward.x*correction;
    g_game.shipVelocity.y+=forward.z*correction;
    enemy.worldVelocity.x-=forward.x*correction;
    enemy.worldVelocity.z-=forward.z*correction;
    const float turn=std::clamp(WrapAngle(enemy.yaw-g_game.shipYaw)*0.7f,-0.15f,0.15f)*std::min(dt,0.05f);
    g_game.shipAngularVelocity+=turn;
    enemy.angularVelocity-=turn;
    enemy.yaw=WrapAngle(enemy.yaw-turn*std::min(dt,0.05f));
}

void ResolveNavalShipContacts()
{
    if (!NavalRuntimeActive()) return;
    const XMFLOAT3 ownBefore=g_game.shipPosition;
    for (ShipBattleEnemyShip& enemy:g_game.enemyShips)
    {
        if (!NavalEnemyDeckEnabled(enemy)) continue;
        const XMFLOAT3 pr=ShipRight(g_game.shipYaw),pf=ShipForward(g_game.shipYaw);
        const XMFLOAT3 er=ShipRight(enemy.yaw),ef=ShipForward(enemy.yaw);
        const auto ownKind=g_ownShipHullKind,enemyKind=enemy.hullKind;
        const float pw=(ownKind==ShipHullKind::Warship?3.9f:2.65f)*kFixedShipAssetScale;
        const float ew=(enemyKind==ShipHullKind::Warship?3.9f:2.65f)*kFixedShipAssetScale;
        const float pl=ownKind==ShipHullKind::Warship?(ShipHullBow(ownKind)-ShipHullStern(ownKind))*.5f:6.75f*kFixedShipAssetScale;
        const float el=enemyKind==ShipHullKind::Warship?(ShipHullBow(enemyKind)-ShipHullStern(enemyKind))*.5f:6.75f*kFixedShipAssetScale;
        const float pc=ownKind==ShipHullKind::Warship?(ShipHullBow(ownKind)+ShipHullStern(ownKind))*.5f:.25f*kFixedShipAssetScale;
        const float ec=enemyKind==ShipHullKind::Warship?(ShipHullBow(enemyKind)+ShipHullStern(enemyKind))*.5f:.25f*kFixedShipAssetScale;
        const float dx=enemy.worldPosition.x-g_game.shipPosition.x+ef.x*ec-pf.x*pc;
        const float dz=enemy.worldPosition.z-g_game.shipPosition.z+ef.z*ec-pf.z*pc;
        float depth=1e30f; XMFLOAT3 normal{}; bool overlap=true;
        for (const XMFLOAT3& axis:{pr,pf,er,ef})
        {
            const float p=pw*std::abs(axis.x*pr.x+axis.z*pr.z)+pl*std::abs(axis.x*pf.x+axis.z*pf.z);
            const float e=ew*std::abs(axis.x*er.x+axis.z*er.z)+el*std::abs(axis.x*ef.x+axis.z*ef.z);
            const float signedDistance=dx*axis.x+dz*axis.z;
            const float penetration=p+e-std::abs(signedDistance);
            if (penetration<=0.0f) { overlap=false; break; }
            if (penetration<depth) { depth=penetration; normal={axis.x*(signedDistance<0?-1.0f:1.0f),0,axis.z*(signedDistance<0?-1.0f:1.0f)}; }
        }
        if (!overlap) continue;
        const float displacement=std::min(depth*0.5f+0.002f,0.15f);
        g_game.shipPosition.x-=normal.x*displacement; g_game.shipPosition.z-=normal.z*displacement;
        enemy.worldPosition.x+=normal.x*displacement; enemy.worldPosition.z+=normal.z*displacement;
        const float closing=(enemy.worldVelocity.x-g_game.shipVelocity.x)*normal.x+(enemy.worldVelocity.z-g_game.shipVelocity.y)*normal.z;
        if (closing<0.0f)
        {
            const float impulse=-closing*0.5f;
            g_game.shipVelocity.x-=normal.x*impulse; g_game.shipVelocity.y-=normal.z*impulse;
            enemy.worldVelocity.x+=normal.x*impulse; enemy.worldVelocity.z+=normal.z*impulse;
        }
        enemy.position=ShipVisualWorldToLocal(enemy.worldPosition,g_game.shipPosition,g_game.shipYaw);
    }
    // Collision displacement carries a supported captain only, never someone
    // jumping, swimming or on the other ship.
    if (g_navalCaptainLocation.supportedShip==0 && g_game.jumpVelocity==0.0f && !g_game.playerGrappleActive)
    {
        g_game.captainPosition.x+=g_game.shipPosition.x-ownBefore.x;
        g_game.captainPosition.z+=g_game.shipPosition.z-ownBefore.z;
    }
    UpdateWorldShipDeckColliderTransforms();
    SyncShipGridFromWorldPosition();
    for (ShipBattleEnemyShip& enemy:g_game.enemyShips)
        if (enemy.active)
        {
            enemy.position=ShipVisualWorldToLocal(enemy.worldPosition,g_game.shipPosition,g_game.shipYaw);
            enemy.velocity=WorldDirectionToShipLocal(enemy.worldVelocity,g_game.shipYaw);
        }
    SyncPrimaryEnemyShipFields();
}

void UpdateNavalConnection(float dt)
{
    if (!NavalRuntimeActive() || NavalRuntimeFinished() || g_navalConnection.phase==NavalConnectionPhase::None ||
        !std::isfinite(dt) || dt <= 0.0f) return;
    if (!NavalConnectionTargetValid()) { ClearNavalConnection(L"Boarding connection lost."); return; }
    const ShipBattleEnemyShip& enemy=g_game.enemyShips[static_cast<size_t>(g_navalConnection.enemy)];
    XMFLOAT3 a,b; NavalConnectionEnds(a,b);
    const float span=Length2D(a,b),height=std::abs(b.y-a.y);
    const float angle=std::abs(WrapAngle(enemy.yaw-g_game.shipYaw));
    const XMFLOAT3 forward=ShipForward(enemy.yaw),right=ShipRight(enemy.yaw);
    const float dx=enemy.worldPosition.x-g_game.shipPosition.x,dz=enemy.worldPosition.z-g_game.shipPosition.z;
    const float along=std::abs(dx*forward.x+dz*forward.z+NavalConnectionLongitudinalOffset());
    const float sideError=std::abs((dx*right.x+dz*right.z)*g_navalConnection.side-NavalConnectionSeparation());
    const float vx=enemy.worldVelocity.x-g_game.shipVelocity.x,vz=enemy.worldVelocity.z-g_game.shipVelocity.y;
    const float relativeSpeed=std::sqrt(vx*vx+vz*vz);
    // Enter a workable berth; keep a wider envelope once lines are being handled.
    const bool handlingLines = g_navalConnection.phase >= NavalConnectionPhase::Lines;
    const float relativeTurn = std::abs(enemy.angularVelocity - g_game.shipAngularVelocity);
    const float authoredHeight=std::abs(NavalConnectionDeckPoint(true).y-NavalConnectionDeckPoint(false).y);
    const float excessHeight=std::max(0.0f,height-authoredHeight);
    const bool aligned = angle < (handlingLines ? 0.40f : 0.30f) &&
        along < (handlingLines ? 1.45f : 1.10f) && sideError < (handlingLines ? 1.20f : 0.90f) &&
        excessHeight < (handlingLines ? 0.65f : 0.55f) && height<span*.9f+.1f &&
        span < (handlingLines ? 5.10f : 4.80f) &&
        relativeSpeed < (handlingLines ? 1.70f : 1.25f) && relativeTurn < (handlingLines ? 0.65f : 0.45f);
    const bool crewReady=g_navalConnection.handStaffed &&
        (NavalHelmStaffed() || g_game.mode==PlayerMode::ShipSteering);
    const bool overstretched=span>g_navalConnection.restLength+1.50f || span>5.8f || angle>0.65f || excessHeight>0.95f || relativeSpeed>3.2f;
    static ULONGLONG nextDiagnostic = 0;
    static int lastPhase = -1;
    const int phase = static_cast<int>(g_navalConnection.phase);
    const ULONGLONG now = GetTickCount64();
    if (phase != lastPhase || (phase != static_cast<int>(NavalConnectionPhase::Open) && now >= nextDiagnostic))
    {
        char detail[384];
        std::snprintf(detail, sizeof(detail), "phase=%d target=%d aligned=%d crew=%d helm=%d lines=%d angle=%.3f along=%.3f side=%.3f span=%.3f height=%.3f speed=%.3f turn=%.3f release=%d",
            phase, g_navalConnection.enemy, aligned, crewReady, NavalHelmStaffed() || g_game.mode==PlayerMode::ShipSteering,
            g_navalConnection.handStaffed, angle, along, sideError, span, height, relativeSpeed, relativeTurn, g_navalConnection.releaseRequested);
        WriteRuntimeDiagnostic("boarding_connection", detail);
        lastPhase = phase; nextDiagnostic = now + 3000;
    }
    const NavalConnectionFrame frame{true, aligned, crewReady, NavalConnectionCanCastOff(),
        NavalCaptainAtLines(), overstretched, span, excessHeight};
    const auto event = AdvanceNavalConnection(g_navalConnection, frame, dt);
    if (g_navalConnection.phase >= NavalConnectionPhase::Deploying && NavalConnectionTargetValid())
    {
        // The gangway uses the same two boarding openings as the rope ladders.
        // Open both gates before anybody is admitted across the bridge.
        const int ownSide = g_navalConnection.side < 0.0f ? -1 : 1;
        SetShipBoardingLadderDeployed(0, ownSide, true);
        SetShipBoardingLadderDeployed(g_navalConnection.enemy + 1, -ownSide, true);
    }
    switch (event)
    {
    case NavalConnectionEvent::Lost: LogMessage(L"Boarding connection lost."); break;
    case NavalConnectionEvent::Canceled: LogMessage(L"Boarding approach canceled."); break;
    case NavalConnectionEvent::Parted: LogMessage(L"Mooring lines parted. Gangway lost."); break;
    case NavalConnectionEvent::Opened: LogMessage(L"Gangway ready. Walk across to board."); break;
    case NavalConnectionEvent::Released: LogMessage(L"Lines released. Resuming captain's order."); break;
    default: break;
    }
}
