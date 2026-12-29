#pragma once
// Included in simulation after boarding/grapple declarations and collision
// definitions. All geometry queries use the latest accepted NPC part matrices.
namespace PirateLeviathanRider
{
inline void Reset()
{
    // Cancel the gameplay rope before discarding its moving-part identity.
    // StopPlayerGrapple calls the trivial ClearHook(), never Reset().
    if(hook.valid)StopPlayerGrapple(false);
    rider={};hook={};relativeSweep={};
}
inline bool Eligible()
{
    const bool controlled=PirateColossusTest::processingNpc?
        PirateColossusTest::Encounter::playerControlled:PirateControlledCreature::OwnsPlayer();
    return !controlled && PirateLeviathanContact::Active() && g_game.scene==SceneKind::WorldMap &&
        g_game.flow==GameFlow::Playing && g_game.playerHealth>0 &&
        (g_game.mode==PlayerMode::DeckWalk || g_game.mode==PlayerMode::IslandWalk ||
         g_game.mode==PlayerMode::Swimming) && !g_game.playerClimbingShipLadder;
}
inline bool Ground(const XMFLOAT3& feet,float maxY,Contact& result)
{
    if(!Eligible())return false;
    Contact center;
    if(!PirateLeviathanContact::Support(feet,0,maxY,center) || center.normal.y<.55f ||
        center.point.y<PlayerSwimDecisionWaterY(center.point)-kSwimShoreStandDepth)return false;
    // The centre must be supported; a nearby spike or a single corner is not a
    // walk plane. Require three of five probes on one continuous local surface.
    result=center;
    int count=1;
    const float radius=kCaptainCollisionRadius*.70f;
    const XMFLOAT3 offsets[]{{radius,0,0},{-radius,0,0},{0,0,radius},{0,0,-radius}};
    for(const auto& offset:offsets) {
        Contact sample;
        if(PirateLeviathanContact::Support(Add3D(feet,offset),0,maxY,sample) &&
            sample.normal.y>=.55f && std::abs(sample.point.y-center.point.y)<=kWorldIslandMaxWalkStepUp) {
            ++count;
            if(sample.point.y>result.point.y)result=sample;
        }
    }
    if(count<3)return false;
    // Anchor the actual capsule foot, not the off-centre probe's XZ.
    result.point.x=feet.x;result.point.z=feet.z;
    return PirateLeviathanContact::ToLocal(result.part,result.point,result.localPoint);
}
inline bool Supported(float tolerance)
{
    if(!Eligible() || g_game.mode!=PlayerMode::DeckWalk || g_game.jumpVelocity!=0 ||
        g_game.playerGrappleActive)return false;
    Contact hit;
    return Ground(g_game.captainPosition,g_game.captainPosition.y+tolerance,hit) &&
        std::abs(hit.point.y-g_game.captainPosition.y)<=tolerance;
}
inline bool OwnsVisual()
{
    return Eligible() && g_game.mode==PlayerMode::DeckWalk &&
        ((rider.valid && rider.generation==PirateLeviathanContact::generation) || Supported());
}
inline void Detach(bool inheritVelocity)
{
    if(rider.valid && inheritVelocity && Eligible()) {
        const auto velocity=ClampLength3D(rider.velocity,18.0f);
        g_game.playerKnockbackVelocity.x+=velocity.x;
        g_game.playerKnockbackVelocity.z+=velocity.z;
        g_game.jumpVelocity+=std::clamp(velocity.y,-8.0f,8.0f);
    }
    rider={};
}
inline void Validate()
{
    if(!Eligible()) {Reset();return;}
    if(rider.valid && (rider.generation!=PirateLeviathanContact::generation ||
        g_game.mode!=PlayerMode::DeckWalk || g_game.jumpVelocity!=0 || g_game.playerGrappleActive))Detach();
    if(hook.valid && (!g_game.playerGrappleActive && !g_game.playerGrappleFiring &&
        !g_game.playerGrappleRetracting))ClearHook();
}
inline bool SyncSupport()
{
    Contact hit;
    if(!Eligible() || g_game.jumpVelocity!=0 || g_game.playerGrappleActive ||
        (g_game.mode!=PlayerMode::DeckWalk && g_game.mode!=PlayerMode::IslandWalk) ||
        !Ground(g_game.captainPosition,g_game.captainPosition.y+.14f,hit) ||
        std::abs(hit.point.y-g_game.captainPosition.y)>.14f)return false;
    g_game.mode=PlayerMode::DeckWalk;
    g_game.shipArea=ShipArea::Deck;
    g_game.landedIslandIndex=g_game.activeWorldIslandIndex=-1;
    g_game.captainY=g_game.captainPosition.y;
    return true;
}
inline void ResolveMotion(const XMFLOAT3& previous,XMFLOAT3& desired)
{
    if(!Eligible())return;
    const auto delta=Sub3D(desired,previous);
    const float distance=Length3D(delta);
    const int steps=std::clamp(int(std::ceil(distance/std::max(.06f,kCaptainCollisionRadius*.55f))),1,128);
    // Refuse an unreasonably long untested remainder rather than tunnelling.
    const auto step=Scale3D(delta,1.0f/float(steps));
    if(Length3D(step)>std::max(.06f,kCaptainCollisionRadius*.55f)*1.05f){desired=previous;return;}
    XMFLOAT3 current=previous;
    for(int i=0;i<steps;++i) {
        XMFLOAT3 candidate=Add3D(current,step);
        PirateLeviathanContact::ResolveCapsule(candidate,kCaptainCollisionRadius,kCaptainCapsuleHeight);
        ResolveSceneCollisions(candidate,CaptainCapsule());
        current=candidate;
    }
    desired=current;
}
inline void MoveHorizontal(const XMFLOAT3& delta)
{
    if(!Eligible()) {MoveSceneCapsuleHorizontal(g_game.captainPosition,delta,CaptainCapsule());return;}
    const float distance=std::sqrt(delta.x*delta.x+delta.z*delta.z);
    const float maxStep=std::max(.06f,kCaptainCollisionRadius*.55f);
    const int steps=std::clamp(int(std::ceil(distance/maxStep)),1,128);
    if(distance/float(steps)>maxStep*1.05f)return;
    const auto step=Scale3D(delta,1.0f/float(steps));
    for(int i=0;i<steps;++i) {
        const auto previous=g_game.captainPosition;
        Contact oldSupport,newSupport;
        const bool grounded=g_game.jumpVelocity==0 && !g_game.playerGrappleActive &&
            Ground(previous,previous.y+.14f,oldSupport) && std::abs(oldSupport.point.y-previous.y)<=.14f;
        auto candidate=Add3D(previous,step);
        if(grounded && Ground(candidate,previous.y+kWorldIslandMaxWalkStepUp,newSupport) &&
            std::abs(newSupport.point.y-previous.y)<=kWorldIslandMaxWalkStepUp)candidate.y=newSupport.point.y;
        ResolveSceneCollisions(candidate,CaptainCapsule());
        PirateLeviathanContact::ResolveCapsule(candidate,kCaptainCollisionRadius,kCaptainCapsuleHeight);
        g_game.captainPosition=candidate;
        g_game.captainY=candidate.y;
        if(grounded && (!Ground(candidate,candidate.y+.14f,newSupport) ||
            std::abs(newSupport.point.y-candidate.y)>.14f)) {
            Detach(true);
            if(g_game.jumpVelocity==0)g_game.jumpVelocity=-.10f;
        }
    }
}
inline bool TryLand(const XMFLOAT3& previous,const XMFLOAT3& desired,bool fromMovingSupport)
{
    if(!Eligible())return false;
    // A grounded walk already follows the surface through MoveHorizontal.
    // Replaying its whole-frame chord can hit t=0 on a convex back and undo
    // that walk. Likewise, an accepted landing must not fire again when the
    // environment reconciler sees the same frame's downward segment at t=1.
    if(fromMovingSupport) {
        if(!relativeSweep.valid || relativeSweep.generation!=PirateLeviathanContact::generation)return false;
    } else if(!g_game.playerGrappleActive && g_game.jumpVelocity==0 && !g_game.playerWasAirborne)return false;
    const auto travel=Sub3D(desired,previous);
    Contact hit;
    // Only a genuine downward/front-face crossing of the foot trajectory can
    // change ownership. A side hook never snaps the captain onto the back.
    if(!PirateLeviathanContact::Trace(previous,desired,hit) || hit.normal.y<.55f ||
        Dot3D(travel,hit.normal)>=-.00001f)return false;
    Contact support;
    if(!Ground(hit.point,hit.point.y+.08f,support) ||
        std::abs(support.point.y-hit.point.y)>.12f)return false;
    XMFLOAT3 feet=support.point;
    XMFLOAT3 clear=feet;
    // Use actor capsule clearance, not a shot ray on the foot plane: the latter
    // treats the supporting deck itself as an obstruction at its inclusive top.
    const float distance=Length3D(Sub3D(feet,g_game.captainPosition));
    const int steps=std::clamp(int(std::ceil(distance/.15f)),1,256);
    if(distance/float(steps)>.16f)return false;
    for(int i=1;i<=steps;++i) {
        const auto target=Lerp3D(g_game.captainPosition,feet,float(i)/float(steps));
        auto sample=target;
        ResolveSceneCollisions(sample,CaptainCapsule());
        if(Length3D(Sub3D(sample,target))>.08f)return false;
    }
    ResolveSceneCollisions(clear,CaptainCapsule());
    PirateLeviathanContact::ResolveCapsule(clear,kCaptainCollisionRadius,kCaptainCapsuleHeight);
    if(Length3D(Sub3D(clear,feet))>.18f)return false;
    const bool grappling=g_game.playerGrappleActive;
    const float impact=std::max(g_game.playerPeakFallSpeed,std::max(0.0f,-g_game.jumpVelocity));
    const auto arrival=g_game.playerGrappleVelocity;
    if(grappling){StopPlayerGrapple(false);FinishPlayerGrappleCooldown();}
    g_game.mode=PlayerMode::DeckWalk;g_game.shipArea=ShipArea::Deck;
    g_game.landedIslandIndex=g_game.activeWorldIslandIndex=-1;
    g_game.playerClimbingShipLadder=false;g_game.playerBoardShipTimer=0;
    g_game.playerSwimAnimationBlend=0;
    g_game.captainPosition=feet;g_game.captainY=feet.y;g_game.jumpVelocity=0;
    g_game.captainLocal=ShipVisualWorldToLocal(feet,g_game.shipPosition,g_game.shipYaw);
    if(grappling) {
        const auto relative=ClampLength3D({arrival.x,0,arrival.z},1.4f);
        g_game.playerPlanarVelocity={relative.x,relative.z};
        g_game.playerKnockbackVelocity={};g_game.playerGrappleVelocity={};
        g_game.playerGrappleMomentumTimer=0;
    }
    ApplyPlayerLandingFeedback(impact);
    g_game.playerWasAirborne=false;
    g_game.playerAirborneTimer=g_game.playerPeakFallSpeed=0;
    // Consume the explicit moving-platform transition as well as the ordinary
    // airborne/grapple state; a later reconcile has no pending landing left.
    relativeSweep.valid=false;
    rider={true,support.part,support.generation,support.localPoint,feet,{}};
    return true;
}
inline void CaptureBeforePose()
{
    Validate();
    relativeSweep={};
    if(Eligible() && !Supported() && (g_game.jumpVelocity!=0 || g_game.playerWasAirborne ||
        g_game.mode==PlayerMode::Swimming || g_game.playerGrappleActive)) {
        relativeSweep.valid=true;relativeSweep.generation=PirateLeviathanContact::generation;
        relativeSweep.feet=g_game.captainPosition;
        for(std::size_t i=0;i<relativeSweep.local.size();++i)
            relativeSweep.mapped[i]=PirateLeviathanContact::ToLocal(int(i),relativeSweep.feet,relativeSweep.local[i]);
    }
    if(!Supported()){Detach();return;}
    Contact hit;
    if(!Ground(g_game.captainPosition,g_game.captainPosition.y+.14f,hit)){Detach();return;}
    const auto velocity=rider.valid?rider.velocity:XMFLOAT3{};
    rider={true,hit.part,hit.generation,hit.localPoint,g_game.captainPosition,velocity};
}
inline void CarryAfterPose(float dt)
{
    Validate();
    if(hook.valid && g_game.playerGrappleActive) {
        if(RefreshHook(g_game.playerGrappleAnchor))g_game.playerGrappleTip=g_game.playerGrappleAnchor;
        else {StopPlayerGrapple(false);FinishPlayerGrappleCooldown();}
    }
    if(!rider.valid) {
        // Express the same pre-pose foot in each new part frame. Tracing that
        // point back to the world-stationary foot detects a back rising beneath
        // an airborne captain, without updating the controller a second time.
        // A hit must belong to the part whose motion produced the segment.
        if(Eligible() && relativeSweep.valid && relativeSweep.generation==PirateLeviathanContact::generation) {
            float first=2.0f;XMFLOAT3 start{};bool found=false;
            for(std::size_t i=0;i<relativeSweep.local.size();++i) {
                XMFLOAT3 moved;Contact hit;
                if(!relativeSweep.mapped[i] ||
                    !PirateLeviathanContact::ToWorld(int(i),relativeSweep.local[i],moved) ||
                    Length3D(Sub3D(moved,relativeSweep.feet))>20.0f ||
                    !PirateLeviathanContact::Trace(moved,relativeSweep.feet,hit) || hit.part!=int(i) ||
                    hit.normal.y<.55f || Dot3D(Sub3D(relativeSweep.feet,moved),hit.normal)>=-.00001f ||
                    hit.fraction>=first)continue;
                first=hit.fraction;start=moved;found=true;
            }
            if(found)TryLand(start,relativeSweep.feet,true);
        }
        relativeSweep={};
        return;
    }
    relativeSweep={};
    XMFLOAT3 desired;
    if(!PirateLeviathanContact::ToWorld(rider.part,rider.local,desired) ||
        !std::isfinite(dt) || dt<=0){Detach();return;}
    const auto movement=Sub3D(desired,rider.before);
    // This bound rejects a discontinuous scene/model teleport. Ordinary motion
    // is copied once, including local head/tail animation, without rotating view.
    if(Length3D(movement)>20.0f){Detach();return;}
    rider.velocity=Scale3D(movement,1.0f/dt);
    XMFLOAT3 resolved=rider.before;
    bool obstructed=false;
    const int steps=std::clamp(int(std::ceil(Length3D(movement)/.15f)),1,160);
    for(int i=1;i<=steps;++i) {
        const auto target=Lerp3D(rider.before,desired,float(i)/float(steps));
        auto candidate=target;
        ResolveSceneCollisions(candidate,CaptainCapsule());
        resolved=candidate;
        if(Length3D(Sub3D(candidate,target))>.12f){obstructed=true;break;}
    }
    PirateLeviathanContact::ResolveCapsule(resolved,kCaptainCollisionRadius,kCaptainCapsuleHeight);
    const auto beforeWorldResolve=resolved;
    ResolveSceneCollisions(resolved,CaptainCapsule());
    obstructed=obstructed || Length3D(Sub3D(resolved,beforeWorldResolve))>.02f;
    g_game.captainPosition=resolved;g_game.captainY=resolved.y;
    Contact support;
    if(obstructed || Length3D(Sub3D(resolved,desired))>.20f ||
        !Ground(resolved,resolved.y+.16f,support) || std::abs(support.point.y-resolved.y)>.16f) {
        Detach(true);
        if(g_game.jumpVelocity==0)g_game.jumpVelocity=-.10f;
        return;
    }
    g_game.captainPosition.y=g_game.captainY=support.point.y;
    g_game.captainLocal=ShipVisualWorldToLocal(g_game.captainPosition,g_game.shipPosition,g_game.shipYaw);
    rider.part=support.part;rider.local=support.localPoint;rider.before=g_game.captainPosition;
}
inline void SetHook(const Contact& hit)
{
    hook={true,hit.part,hit.generation,hit.localPoint,hit.point,{}};
    Detach();
}
inline bool RefreshHook(XMFLOAT3& anchor)
{
    return hook.valid && Eligible() && hook.generation==PirateLeviathanContact::generation &&
        PirateLeviathanContact::ToWorld(hook.part,hook.local,anchor);
}
}
