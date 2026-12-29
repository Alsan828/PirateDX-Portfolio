#pragma once

// Included after the original CPU clip/pose math. Both backends use this
// unchanged placement/priority body; the sink alone selects original geometry,
// emits Objects or records pending blade writes. No native GPU pass is implied.
template<class Sink>
void SetFirstPersonMeleeWeaponFrame(Sink& sink,
    typename Sink::ObjectType& weapon,
    const FirstPersonBlockClip& clip,
    WeaponFamily family,
    float progress,
    float guard,
    float guardImpact,
    float parryRecoil,
    const XMFLOAT3& cameraForward,
    const XMFLOAT3& cameraRight,
    const XMFLOAT3& cameraUp)
{
    FirstPersonMeleeAxes axes = FirstPersonMeleeActionAxes(clip, family, progress);
    if (guard > 0.001f)
    {
        FirstPersonMeleeAxes guardAxes{};
        switch (family)
        {
        case WeaponFamily::Long: guardAxes = {{0.46f, 0.22f, 0.86f}, {-0.74f, 0.55f, 0.38f}}; break;
        case WeaponFamily::Heavy: guardAxes = {{-0.42f, 0.82f, 0.38f}, {-0.80f, -0.05f, 0.60f}}; break;
        case WeaponFamily::LightBlade: guardAxes = {{-0.48f, 0.76f, 0.44f}, {-0.76f, -0.12f, 0.64f}}; break;
        case WeaponFamily::Cutlass:
        default: guardAxes = {{-0.54f, 0.76f, 0.36f}, {-0.74f, -0.08f, 0.67f}}; break;
        }
        guardAxes.tip.z -= guardImpact * 0.12f;
        guardAxes.tip.x += parryRecoil * 0.18f;
        axes.tip = BlendFirstPersonAxis(axes.tip, guardAxes.tip, guard);
        axes.sharp = BlendFirstPersonAxis(axes.sharp, guardAxes.sharp, guard);
    }

    const auto cameraToWorld = [&](const XMFLOAT3& local)
    {
        return XMVector3Normalize(
            XMLoadFloat3(&cameraRight) * local.x +
            XMLoadFloat3(&cameraUp) * local.y +
            XMLoadFloat3(&cameraForward) * local.z);
    };
    XMVECTOR localY = cameraToWorld(axes.tip);
    XMVECTOR localX = -cameraToWorld(axes.sharp);
    localX = XMVector3Normalize(localX - localY * XMVectorGetX(XMVector3Dot(localX, localY)));
    XMVECTOR localZ = XMVector3Normalize(XMVector3Cross(localX, localY));
    localX = XMVector3Normalize(XMVector3Cross(localY, localZ));
    const XMMATRIX weaponOrientation(
        localX,
        localY,
        localZ,
        XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f));
    sink.SetWorld(
        weapon,
        XMMatrixScaling(weapon.scale.x, weapon.scale.y, weapon.scale.z) *
            weaponOrientation *
            XMMatrixTranslation(weapon.position.x, weapon.position.y, weapon.position.z));
}

enum class CaptainViewHandPose { Grip, Fist, Palm };

template<class Sink>
void AddFirstPersonArmToHandTarget(Sink& sink,
    const XMFLOAT3& handWorld, const XMFLOAT3& shoulderLocal, float wristRoll, float thickness,
    const XMFLOAT3& cameraForward, const XMFLOAT3& cameraRight, const XMFLOAT3& cameraUp,
    CaptainViewHandPose pose = CaptainViewHandPose::Grip, const XMFLOAT3* handleAxis = nullptr)
{
    using Kind = PirateRender::FirstPersonViewmodelMeshKindCpu;
    const bool left = shoulderLocal.x < 0;
    const auto right = XMLoadFloat3(&cameraRight), up = XMLoadFloat3(&cameraUp);
    const auto shoulder = XMLoadFloat3(&sink.State().camera.position) + right * shoulderLocal.x
        + up * shoulderLocal.y + XMLoadFloat3(&cameraForward) * shoulderLocal.z;
    const auto target = XMLoadFloat3(&handWorld);
    if (XMVectorGetX(XMVector3LengthSq(shoulder-target)) < .0001f) return;
    const auto armY = XMVector3Normalize(shoulder-target);
    const auto transverse = [](XMVECTOR axis, XMVECTOR guide, XMVECTOR fallback) {
        auto result = guide-axis*XMVectorGetX(XMVector3Dot(guide,axis));
        if (XMVectorGetX(XMVector3LengthSq(result)) < .0001f)
            result = fallback-axis*XMVectorGetX(XMVector3Dot(fallback,axis));
        return XMVector3Normalize(result);
    };
    auto handY = armY;
    auto handX = transverse(handY, right*std::cos(wristRoll) + up*std::sin(wristRoll),
        up*std::cos(wristRoll) - right*std::sin(wristRoll));
    if (handleAxis)
    {
        // The index finger sits closest to the blade guard throughout the swing.
        handX = XMLoadFloat3(handleAxis) * (left ? 1.0f : -1.0f);
        const auto fallback = std::abs(XMVectorGetX(XMVector3Dot(handX,up))) < .8f ? up : right;
        handY = transverse(handX, armY, fallback);
    }
    const auto handZ = XMVector3Cross(handX,handY);
    const float handScale = .80f;
    const auto cuff = target + (handY*.094f + handZ*.022f)*handScale;
    const auto cuffToShoulder = shoulder-cuff;
    const float sleeveLength = XMVectorGetX(XMVector3Length(cuffToShoulder));
    if (sleeveLength < .001f) return;
    const auto sleeveY = cuffToShoulder/sleeveLength;
    const auto sleeveX = transverse(sleeveY,right,up);
    const auto origin = XMVectorSet(0,0,0,1);
    auto draw = [&](Kind kind, XMFLOAT3 scale, XMMATRIX frame, XMVECTOR position) {
        typename Sink::ObjectType part;
        part.mesh = sink.StaticMesh(kind);
        part.firstPersonViewmodel = true;
        part.scale = scale;
        XMStoreFloat3(&part.position,position);
        sink.SetWorld(part,XMMatrixScaling(scale.x,scale.y,scale.z)*frame*XMMatrixTranslationFromVector(position));
        sink.Push(part);
    };
    draw(Kind::Sleeve, {thickness,sleeveLength/.30f,thickness},
        XMMATRIX(sleeveX,sleeveY,XMVector3Cross(sleeveX,sleeveY),origin), shoulder);
    Kind kind = left ? Kind::LeftGrip : Kind::RightGrip;
    if (pose==CaptainViewHandPose::Fist) kind=left ? Kind::LeftFist : Kind::RightFist;
    if (pose==CaptainViewHandPose::Palm) kind=left ? Kind::LeftPalm : Kind::RightPalm;
    draw(kind, {handScale,handScale,handScale}, XMMATRIX(handX,handY,handZ,origin), target);
}

template<class Sink>
void AddFirstPersonMeleeGripArms(Sink& sink, const typename Sink::ObjectType& weapon, bool twoHanded,
    const XMFLOAT3& cameraForward, const XMFLOAT3& cameraRight, const XMFLOAT3& cameraUp)
{
    const auto world = sink.World(weapon);
    XMFLOAT3 axis;
    XMStoreFloat3(&axis, XMVector3Normalize(world.r[1]));
    for (int i=0; i<(twoHanded ? 2 : 1); ++i)
    {
        const bool primary = i==0;
        XMFLOAT3 grip;
        XMStoreFloat3(&grip,XMVector3TransformCoord(
            XMVectorSet(0,primary ? .055f : .20f,primary ? 0 : .012f,1),world));
        AddFirstPersonArmToHandTarget(sink,grip,primary ? XMFLOAT3{.43f,-.43f,.16f} : XMFLOAT3{-.34f,-.41f,.18f},
            0,.68f,cameraForward,cameraRight,cameraUp,CaptainViewHandPose::Grip,&axis);
    }
}

struct FirstPersonBowDrawPose
{
    float draw = 0.0f;
    float stringSnap = 0.0f;
    XMFLOAT3 nock{0.0f, 0.0f, 0.0f};
};

template<class Sink>
FirstPersonBowDrawPose FirstPersonBowDrawPoseForObject(Sink& sink,
    const typename Sink::ObjectType& bow,
    const XMFLOAT3& cameraForward,
    const XMFLOAT3& cameraRight,
    const XMFLOAT3& cameraUp)
{
    const float releaseT = Clamp01(1.0f - sink.State().playerBowReleaseTimer / 0.24f);
    const float releaseReturn = sink.State().playerBowReleaseTimer > 0.0f
        ? (1.0f - SmoothMeleeProgress(Clamp01(releaseT / 0.32f))) * sink.State().playerBowReleaseStrength
        : 0.0f;
    FirstPersonBowDrawPose pose;
    pose.draw = sink.State().playerBowCharging
        ? SmoothMeleeProgress(Clamp01(sink.State().playerBowCharge))
        : releaseReturn;
    pose.stringSnap = sink.State().playerBowReleaseTimer > 0.0f
        ? std::sin(releaseT * kPi * 5.0f) * (1.0f - releaseT) * 0.028f * sink.State().playerBowReleaseStrength
        : 0.0f;
    const XMMATRIX bowWorld = sink.World(bow);
    XMFLOAT3 restNock{};
    XMStoreFloat3(
        &restNock,
        XMVector3TransformCoord(
            XMVectorSet(-0.170f, 0.40f, 0.0f, 1.0f),
            bowWorld));
    // Use a camera-space cheek anchor instead of accumulating an arbitrary
    // backward/right offset from the bow. The latter magnified both axes as
    // the nock approached the near plane and sent a full draw off-screen.
    const XMFLOAT3 cheekAnchor{
        sink.State().camera.position.x + cameraForward.x * 0.42f + cameraRight.x * 0.24f - cameraUp.x * 0.17f,
        sink.State().camera.position.y + cameraForward.y * 0.42f + cameraRight.y * 0.24f - cameraUp.y * 0.17f,
        sink.State().camera.position.z + cameraForward.z * 0.42f + cameraRight.z * 0.24f - cameraUp.z * 0.17f};
    pose.nock = {
        restNock.x + (cheekAnchor.x - restNock.x) * pose.draw,
        restNock.y + (cheekAnchor.y - restNock.y) * pose.draw,
        restNock.z + (cheekAnchor.z - restNock.z) * pose.draw};
    pose.nock.x += (-cameraForward.x + cameraRight.x * 0.12f) * pose.stringSnap;
    pose.nock.y += (-cameraForward.y + cameraRight.y * 0.12f) * pose.stringSnap;
    pose.nock.z += (-cameraForward.z + cameraRight.z * 0.12f) * pose.stringSnap;
    return pose;
}

template<class Sink>
void AddFirstPersonBowArms(Sink& sink,
    const typename Sink::ObjectType& bow,
    const XMFLOAT3& cameraForward,
    const XMFLOAT3& cameraRight,
    const XMFLOAT3& cameraUp)
{
    const XMMATRIX bowWorld = sink.World(bow);
    XMFLOAT3 grip{};
    XMStoreFloat3(
        &grip,
        XMVector3TransformCoord(
            XMVectorSet(0.0f, 0.40f, 0.0f, 1.0f),
            bowWorld));
    const FirstPersonBowDrawPose drawPose =
        FirstPersonBowDrawPoseForObject(sink,bow, cameraForward, cameraRight, cameraUp);

    AddFirstPersonArmToHandTarget(sink,
        grip,
        {-0.44f, -0.48f, 0.34f},
        -0.10f,
        0.48f,
        cameraForward,
        cameraRight,
        cameraUp);
    AddFirstPersonArmToHandTarget(sink,
        drawPose.nock,
        {0.34f, -0.40f, 0.38f},
        0.12f + drawPose.draw * 0.08f,
        0.46f,
        cameraForward,
        cameraRight,
        cameraUp);
}

template<class Sink>
void AddFirstPersonUnarmedArms(Sink& sink,
    const XMFLOAT3& forward,
    const XMFLOAT3& right,
    const XMFLOAT3& up)
{
    const bool attacking = sink.State().playerMeleeActive && !sink.State().playerMeleeArmed;
    // Off duty on the island the captain's hands rest below the frame.
    // Fade up as a guard engages or a strike coils. Item views are separate.
    const bool walking=PiratePrologue::Anchorage::control();
    if(walking && !attacking && sink.State().playerGuardBlend<=.001f)return;
    const float t = attacking ? sink.PlayerRenderMeleeProgress() : 0.0f;
    // The gameplay hit moment is mapped to render progress 0.62.  Build the
    // first-person punch around that exact beat: a readable coil, a short and
    // violent release, then either a contact bounce or a longer whiff follow-
    // through.  The previous pair of broad sine-like blends overlapped for
    // most of the action, so the hand drifted toward the target at one speed.
    const float coil = attacking
        ? SmoothMeleeProgress(Clamp01(t / 0.32f)) *
            (1.0f - SmoothMeleeProgress(Clamp01((t - 0.42f) / 0.20f)))
        : 0.0f;
    const float release = attacking
        ? SmoothMeleeProgress(Clamp01((t - 0.40f) / 0.20f))
        : 0.0f;
    const float recovery = attacking
        ? SmoothMeleeProgress(Clamp01((t - 0.68f) / 0.28f))
        : 0.0f;
    const float extension = release * (1.0f - recovery);
    const float contactBounce = attacking && sink.State().playerMeleeHitApplied
        ? std::sin(Clamp01((t - 0.60f) / 0.20f) * kPi)
        : 0.0f;
    const float whiffDrive = attacking && !sink.State().playerMeleeHitApplied
        ? SmoothMeleeProgress(Clamp01((t - 0.58f) / 0.12f)) * (1.0f - recovery)
        : 0.0f;
    const int combo = std::clamp(sink.State().playerMeleeComboIndex, 0, 2);
    const PlayerWeaponAction action = sink.State().playerWeaponAction;
    const bool push = action == PlayerWeaponAction::UnarmedPush;
    const bool knee = action == PlayerWeaponAction::UnarmedKnee;
    const bool elbow = action == PlayerWeaponAction::UnarmedElbow;
    const bool throwing = action == PlayerWeaponAction::UnarmedThrow;
    const bool finisher = action == PlayerWeaponAction::UnarmedFinisher;
    const float guard = Clamp01(sink.State().playerGuardBlend);
    const float moveAmount = Clamp01(sink.State().playerMoving ? 1.0f : 0.0f);
    const float moveBob = std::sin(sink.State().playerMoveAnim * 0.50f) * 0.010f * moveAmount;
    const float moveSide = std::sin(sink.State().playerMoveAnim) * 0.008f * moveAmount;
    const float breathe = std::sin(sink.State().timeSeconds * 1.85f) * 0.006f;

    const auto blend = [](const XMFLOAT3& a, const XMFLOAT3& b, float amount)
    {
        return XMFLOAT3{
            a.x + (b.x - a.x) * amount,
            a.y + (b.y - a.y) * amount,
            a.z + (b.z - a.z) * amount};
    };
    const auto cameraPoint = [&](const XMFLOAT3& local)
    {
        return XMFLOAT3{
            sink.State().camera.position.x + right.x * local.x + up.x * local.y + forward.x * local.z,
            sink.State().camera.position.y + right.y * local.x + up.y * local.y + forward.y * local.z,
            sink.State().camera.position.z + right.z * local.x + up.z * local.y + forward.z * local.z};
    };

    // The revision's ordinary fists sample the same source pose and Impact
    // mapping as third person. Camera installation is presentation-only;
    // neither hand coordinates nor model scale feed melee contact rules.
    CubeRigPose sourcePose, referencePose;
    const CubeRigClip* sourceIdle = CharacterRevisionEnabled() && sink.OriginalVisualActionsActive()
        ? sink.OriginalIdleClip() : nullptr;
    const bool sourceArms = sourceIdle &&
        (!attacking || action == PlayerWeaponAction::Normal) &&
        sink.CopyOriginalClipPose(*sourceIdle,0.0f,referencePose) &&
        (attacking ? sink.OriginalUnarmedPose(sink.State().timeSeconds,sourcePose)
                   : sink.CopyOriginalClipPose(*sourceIdle,sink.State().timeSeconds,sourcePose));
    CubeRigModelPose sourceModel, referenceModel;
    if (sourceArms)
    {
        sourceModel=EvaluateCubeRigModelPose(sourcePose);
        referenceModel=EvaluateCubeRigModelPose(referencePose);
    }
    const auto sourceOffset = [&](CubeRigNodeId node) {
        const size_t i=static_cast<size_t>(node);
        XMFLOAT3 delta{};
        // The guard owns progressively more of the hand trajectory as it rises.
        XMStoreFloat3(&delta,(sourceModel.nodes[i].r[3]-referenceModel.nodes[i].r[3])*
            (.66f * (1.0f - SmoothStep01(guard))));
        return delta;
    };

    for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
    {
        const float side = sideIndex == 0 ? -1.0f : 1.0f;
        const bool lead = sourceArms && attacking && sink.State().playerSprintAttack
            ? (std::strcmp(sink.RunningPunch(),"punch_left")==0 ? side < 0.0f : side > 0.0f)
            : (combo == 0 ? side > 0.0f : (combo == 1 ? side < 0.0f : side > 0.0f));
        float wristRoll = side * 0.10f;
        XMFLOAT3 shoulderLocal{
            side * 0.43f + moveSide * side,
            -0.46f + moveBob * 0.35f,
            0.13f};
        XMFLOAT3 fistLocal{
            side * 0.235f + moveSide,
            -0.225f + moveBob + breathe,
            0.48f};

        if (guard > 0.0f)
        {
            const XMFLOAT3 guardFist{side * 0.115f, -0.035f, 0.56f};
            fistLocal = blend(fistLocal, guardFist, guard);
        }
        if (attacking && !sourceArms)
        {
            if (push || throwing)
            {
                const XMFLOAT3 contact{side * (push ? 0.12f : 0.075f), push ? -0.06f : -0.18f, push ? 0.80f : 0.67f};
                fistLocal = blend(fistLocal, contact, extension);
                shoulderLocal.x -= side * extension * 0.075f;
                shoulderLocal.z += extension * 0.12f;
                wristRoll += side * extension * 0.16f;
            }
            else if (knee)
            {
                const XMFLOAT3 clinch{side * 0.105f, -0.19f, 0.58f};
                fistLocal = blend(fistLocal, clinch, extension);
                shoulderLocal.x -= side * extension * 0.045f;
                shoulderLocal.z += extension * 0.06f;
            }
            else if (elbow)
            {
                const XMFLOAT3 elbowCover{side * 0.045f, -0.045f, 0.52f};
                fistLocal = blend(fistLocal, elbowCover, lead ? extension : extension * 0.20f);
                if (lead)
                {
                    shoulderLocal.x -= side * extension * 0.14f;
                    shoulderLocal.z += extension * 0.17f;
                    wristRoll += side * extension * 0.52f;
                }
            }
            else if (finisher)
            {
                const XMFLOAT3 highWindup{side * 0.10f, 0.12f, 0.44f};
                const XMFLOAT3 finish{side * 0.025f, -0.015f, 0.86f};
                if (lead)
                {
                    fistLocal = blend(blend(fistLocal, highWindup, coil), finish, extension);
                    shoulderLocal.y += coil * 0.035f - extension * 0.055f;
                    shoulderLocal.z += extension * 0.19f;
                    wristRoll += side * (coil * -0.32f + extension * 0.44f);
                }
            }
            else if (lead)
            {
                XMFLOAT3 punchWindup{};
                XMFLOAT3 punchContact{};
                if (combo == 0)
                {
                    punchWindup = {0.425f, -0.075f, 0.260f};
                    punchContact = {0.012f, 0.015f, 0.965f};
                }
                else if (combo == 1)
                {
                    punchWindup = {-0.455f, -0.095f, 0.235f};
                    punchContact = {-0.008f, 0.020f, 1.005f};
                }
                else
                {
                    punchWindup = {0.505f, 0.105f, 0.285f};
                    punchContact = {-0.205f, 0.015f, 0.805f};
                }
                fistLocal = blend(blend(fistLocal, punchWindup, coil), punchContact, extension);

                // Bring the striking shoulder through the punch.  This is the
                // first-person substitute for visible hip/chest rotation and
                // stops the arm reading as an elastic forearm detached from a
                // body.  The cross and hook commit more torso than the jab.
                const float shoulderCommit = combo == 0 ? 0.105f : (combo == 1 ? 0.165f : 0.145f);
                shoulderLocal.x += side * (coil * 0.045f - extension * (combo == 2 ? 0.13f : 0.075f));
                shoulderLocal.y += coil * -0.020f + extension * (combo == 2 ? 0.050f : 0.025f);
                shoulderLocal.z += coil * -0.045f + extension * shoulderCommit;
                wristRoll += side * (coil * -0.22f + extension * (combo == 2 ? 0.62f : 0.28f));

                // A landed blow compresses back toward the shoulder while a
                // miss carries a little farther across/through the target.
                fistLocal.z -= contactBounce * (combo == 2 ? 0.105f : 0.080f);
                fistLocal.y += contactBounce * 0.022f;
                fistLocal.x -= side * contactBounce * (combo == 2 ? 0.055f : 0.018f);
                shoulderLocal.z -= contactBounce * 0.035f;
                fistLocal.z += whiffDrive * (combo == 2 ? 0.025f : 0.055f);
                fistLocal.x -= side * whiffDrive * (combo == 2 ? 0.105f : 0.025f);
            }
            else
            {
                // The non-striking fist protects the face instead of weakly
                // copying the active arm and creating a two-handed "swim" pose.
                const XMFLOAT3 cover{side * 0.135f, -0.055f, 0.54f};
                fistLocal = blend(fistLocal, cover, std::max(coil, extension) * 0.88f);
                shoulderLocal.x -= side * extension * 0.025f;
                shoulderLocal.z += extension * 0.035f;
                wristRoll -= side * extension * 0.12f;
            }
        }

        if (sourceArms)
        {
            const auto shoulderDelta=sourceOffset(sideIndex==0 ? CubeRigNodeId::LeftShoulder : CubeRigNodeId::RightShoulder);
            const auto handDelta=sourceOffset(sideIndex==0 ? CubeRigNodeId::LeftHandSocket : CubeRigNodeId::RightHandSocket);
            shoulderLocal.x+=shoulderDelta.x; shoulderLocal.y+=shoulderDelta.y; shoulderLocal.z+=shoulderDelta.z;
            fistLocal.x+=handDelta.x; fistLocal.y+=handDelta.y; fistLocal.z+=handDelta.z;
        }

        if(walking){
            const float ready=attacking?SmoothStep01(Clamp01(t/.165f))*(1.f-SmoothStep01(Clamp01((t-.792f)/.208f))):0.f;
            const float rest=1.f-std::max(ready,SmoothStep01(Clamp01(guard/.59f)));
            fistLocal.y-=.316f*rest;
            fistLocal.z-=.094f*rest;
        }
        const XMFLOAT3 fistWorld = cameraPoint(fistLocal);
        const auto pose = (push || throwing) && attacking && extension > .15f
            ? CaptainViewHandPose::Palm : CaptainViewHandPose::Fist;
        AddFirstPersonArmToHandTarget(sink,fistWorld,shoulderLocal,wristRoll,.76f,forward,right,up,pose);

        if (attacking && lead && release > 0.05f && recovery < 0.88f &&
            !push && !knee && !elbow && !throwing && !finisher)
        {
            typename Sink::ObjectType airTrail;
            airTrail.mesh = sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::ThrustTrail);
            airTrail.position = {
                fistWorld.x - forward.x * 0.24f + right.x * side * 0.055f,
                fistWorld.y - forward.y * 0.24f + right.y * side * 0.055f,
                fistWorld.z - forward.z * 0.24f + right.z * side * 0.055f};
            airTrail.rotation = {
                sink.State().camera.pitch,
                CharacterRenderYaw(sink.State().camera.yaw),
                side * (combo == 2 ? 0.72f : 0.30f)};
            const float trailStrength = release * (1.0f - recovery);
            airTrail.scale = {
                (combo == 2 ? 0.70f : 0.52f) * trailStrength,
                (combo == 2 ? 0.36f : 0.20f) * trailStrength,
                0.44f};
            airTrail.alphaBlended = true;
            airTrail.additiveBlended = true;
            airTrail.renderAfterWeather = true;
            airTrail.firstPersonViewmodel = true;
            sink.Push(airTrail);
        }
    }
}

template<class Sink>
void AddFirstPersonUsableItem(Sink& sink,int itemIndex, bool usingItem)
{
    if (!IsValidItemIndex(itemIndex))
    {
        return;
    }

    const ItemDef& itemDef = Item(itemIndex);
    const bool reading = itemDef.kind == ItemKind::Book;
    bool twoHanded = reading || std::strcmp(itemDef.name, "BANDAGE") == 0 ||
        std::strcmp(itemDef.name, "BREAD") == 0;
    const float progress = usingItem
        ? Clamp01(sink.State().playerItemUseTimer / std::max(0.001f, sink.State().playerItemUseDuration))
        : 0.0f;
    const float raise = usingItem ? SmoothStep01(Clamp01(progress / 0.12f)) : 0.0f;
    const float lower = usingItem ? SmoothStep01(Clamp01((progress - 0.90f) / 0.10f)) : 0.0f;
    const float held = raise * (1.0f - lower);
    const float usePulse = usingItem ? PlayerItemUsePulse(progress, reading) : 0.0f;
    const float readingBreath = reading
        ? std::sin((usingItem ? progress * kPi * 2.0f : sink.State().timeSeconds * 1.6f)) * 0.012f
        : 0.0f;

    const XMFLOAT3 forward = CameraForward(sink.State().camera.yaw, sink.State().camera.pitch);
    const XMFLOAT3 right = ShipRight(sink.State().camera.yaw);
    const XMFLOAT3 up = CameraUp(sink.State().camera.yaw, sink.State().camera.pitch);
    const float forwardOffset = reading ? 0.56f : 0.55f - usePulse * 0.13f;
    const float rightOffset = reading ? 0.02f : 0.25f - usePulse * 0.15f;
    const float upOffset = reading
        ? -0.14f + readingBreath
        : -0.28f + held * 0.055f + usePulse * 0.24f;
    XMFLOAT3 itemPosition{
        sink.State().camera.position.x + forward.x * forwardOffset + right.x * rightOffset + up.x * upOffset,
        sink.State().camera.position.y + forward.y * forwardOffset + right.y * rightOffset + up.y * upOffset,
        sink.State().camera.position.z + forward.z * forwardOffset + right.z * rightOffset + up.z * upOffset};
    CubeRigPose revisionPose, revisionReference;
    if (usingItem && sink.OriginalItemPose(itemIndex, progress, revisionPose, revisionReference))
    {
        const size_t hand = static_cast<size_t>(CubeRigNodeId::RightHandSocket);
        XMFLOAT3 delta;
        XMStoreFloat3(&delta, EvaluateCubeRigModelPose(revisionPose).nodes[hand].r[3] -
            EvaluateCubeRigModelPose(revisionReference).nodes[hand].r[3]);
        itemPosition = Add3D(sink.State().camera.position,
            Add3D(Scale3D(forward, 0.55f + delta.z * 0.34f),
                Add3D(Scale3D(right, 0.25f + delta.x * 0.34f),
                    Scale3D(up, -0.28f + delta.y * 0.34f))));
        twoHanded = false;
    }

    typename Sink::ObjectType usedItem;
    usedItem.mesh = sink.ItemUseDisplayMesh(itemIndex);
    usedItem.firstPersonViewmodel = true;
    sink.Billboard(
        usedItem,
        itemPosition,
        reading ? 0.34f : 0.30f + usePulse * 0.035f,
        reading ? 0.02f : 0.10f + usePulse * 0.12f);
    sink.Push(usedItem);

    const XMFLOAT3 rightHand{
        itemPosition.x + right.x * 0.055f - up.x * 0.075f,
        itemPosition.y + right.y * 0.055f - up.y * 0.075f,
        itemPosition.z + right.z * 0.055f - up.z * 0.075f};
    AddFirstPersonArmToHandTarget(sink,
        rightHand,
        {0.34f, -0.47f, 0.32f},
        0.10f + usePulse * 0.10f,
        0.50f,
        forward,
        right,
        up);
    if (twoHanded)
    {
        const XMFLOAT3 leftHand{
            itemPosition.x - right.x * 0.105f - up.x * 0.055f,
            itemPosition.y - right.y * 0.105f - up.y * 0.055f,
            itemPosition.z - right.z * 0.105f - up.z * 0.055f};
        AddFirstPersonArmToHandTarget(sink,
            leftHand,
            {-0.34f, -0.47f, 0.32f},
            -0.10f,
            0.50f,
            forward,
            right,
            up);
    }
}

template<class Sink>
void AddFirstPersonGrapple(Sink& sink)
{
    const int itemIndex = sink.PlayerRenderGrappleItemIndex();
    if (!IsValidItemIndex(itemIndex)) return;
    // Reuse the authored transparent 2D art, as with held books/consumables.
    // Never substitute the cable box for a missing hand sprite.
    const auto& sprite = sink.IconMesh(static_cast<size_t>(itemIndex));
    if (sprite.indexCount == 0) return;
    const XMFLOAT3 forward = CameraForward(sink.State().camera.yaw, sink.State().camera.pitch);
    const XMFLOAT3 right = ShipRight(sink.State().camera.yaw);
    const XMFLOAT3 up = CameraUp(sink.State().camera.yaw, sink.State().camera.pitch);
    const float fire = sink.State().playerGrappleFiring
        ? std::sin(Clamp01(sink.State().playerGrappleFireTimer /
            std::max(0.001f, sink.State().playerGrappleFireDuration)) * kPi) : 0.0f;
    const float retract = sink.State().playerGrappleRetracting
        ? std::sin(Clamp01(sink.State().playerGrappleRetractTimer /
            std::max(0.001f, sink.State().playerGrappleRetractDuration)) * kPi) : 0.0f;
    const float bob = sink.State().playerMoving ? std::sin(sink.State().playerMoveAnim) * 0.006f : 0.0f;
    const XMFLOAT3 muzzle = sink.PlayerGrappleMuzzlePosition();
    const XMFLOAT3 center = Add3D(muzzle,
        Add3D(Scale3D(up, 0.045f + bob), Scale3D(forward, -fire * 0.025f - retract * 0.015f)));
    typename Sink::ObjectType grapple;
    grapple.mesh = sprite;
    grapple.firstPersonViewmodel = true;
    sink.Billboard(grapple, center, 0.29f, -0.10f + fire * 0.12f - retract * 0.08f);
    sink.Push(grapple);
    const XMFLOAT3 hand = Add3D(center, Add3D(Scale3D(up, -0.10f), Scale3D(right, 0.01f)));
    AddFirstPersonArmToHandTarget(sink,hand, {0.34f, -0.47f, 0.32f},
        0.10f, 0.50f, forward, right, up);
}

template<class Sink>
bool ApplyPlayerRevisionFirstPersonMelee(Sink& sink,typename Sink::ObjectType& weapon,
    const FirstPersonBlockClip& readyClip, WeaponFamily family,
    const XMFLOAT3& forward, const XMFLOAT3& right, const XMFLOAT3& up,
    float sideSway, float upSway, bool& twoHanded)
{
    const float guard = SmoothStep01(Clamp01(sink.State().playerGuardBlend));
    if (guard >= 1.0f) return false;
    CubeRigPose pose, reference;
    const PlayerRevisionMeleeBinding* binding = nullptr;
    if (!sink.OriginalMeleePose(pose, reference, binding)) return false;
    XMMATRIX relative=XMMatrixIdentity();
    XMFLOAT3 travel{};
    const bool cut=family==WeaponFamily::Cutlass && !sink.State().actionTestArena &&
        sink.State().playerWeaponAction==PlayerWeaponAction::Normal;
    VoyageMotion::Beat beat{};
    if(cut){
        const auto& state=sink.State();
        const auto& step=PlayerWeaponActionStep(state.playerWeaponAction,Item(state.playerMeleeItemIndex),
            true,state.playerMeleeComboIndex);
        beat=VoyageMotion::Rhythm(state.playerMeleeComboIndex,state.playerMeleeTimer,
            sink.MeleeHitMomentSeconds(step),state.playerMeleeDuration);
        // Keep the hand in frame. Both views share the acceleration, contact
        // and settling phases, without inheriting a third-person camera offset.
        const float arc=beat.side*(1.f-2.f*beat.swing);
        const float xOffset=beat.high?-.166f:.321f*arc-.157f;
        const float yOffset=beat.high?.45f-.59f*beat.swing:.17f-.21f*beat.swing;
        travel={xOffset*beat.weight,(yOffset+.036f*beat.settle)*beat.weight,
                (-.045f+.232f*beat.reach+.09f*beat.finish)*beat.weight};
        const float pitch=beat.high?-.58f+2.12f*beat.swing:.092f+.98f*beat.swing;
        const float yaw=beat.high?.045f:beat.side*(.88f-1.89f*beat.swing);
        const float roll=beat.high?-.075f:beat.side*(-.46f+.84f*beat.swing);
        relative=XMMatrixRotationRollPitchYaw(pitch*beat.weight,yaw*beat.weight,roll*beat.weight);
    } else {
        const size_t grip=static_cast<size_t>(CubeRigNodeId::WeaponGrip);
        auto current=EvaluateCubeRigModelPose(pose).nodes[grip];
        auto rest=EvaluateCubeRigModelPose(reference).nodes[grip];
        XMStoreFloat3(&travel,(current.r[3]-rest.r[3])*.42f);
        current.r[3]=rest.r[3]=XMVectorSet(0,0,0,1);
        relative=XMMatrixTranspose(rest)*current;
    }
    const float x = readyClip.ready.right + travel.x + sideSway;
    const float y = readyClip.ready.up + travel.y + upSway;
    const float z = readyClip.ready.forward - 0.075f + travel.z;
    XMFLOAT3 position = Add3D(sink.State().camera.position,
        Add3D(Scale3D(right, x), Add3D(Scale3D(up, y), Scale3D(forward, z))));
    typename Sink::ObjectType ready;
    ready.scale = {1.0f, 1.0f, 1.0f};
    SetFirstPersonMeleeWeaponFrame(sink,ready, readyClip, family, 0.0f,
        0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    const XMMATRIX cameraBasis(XMLoadFloat3(&right), XMLoadFloat3(&up),
        XMLoadFloat3(&forward), XMVectorSet(0, 0, 0, 1));
    // Row-vector convention: preserve +Y tip/-X edge installation at reference.
    XMMATRIX orientation = sink.World(ready)*relative*cameraBasis;
    if (guard > 0.0f)
    {
        // The procedural frame already carries the live block, impact and parry.
        // Crossfade the final grip in camera space while the authored cut recovers.
        XMVECTOR scale, rotation, translation;
        if (!XMMatrixDecompose(&scale, &rotation, &translation, sink.World(weapon))) return false;
        orientation = XMMatrixRotationQuaternion(XMQuaternionSlerp(
            XMQuaternionNormalize(XMQuaternionRotationMatrix(orientation)), rotation, guard));
        XMStoreFloat3(&position, XMVectorLerp(XMLoadFloat3(&position), translation, guard));
    }
    weapon.position = position;
    sink.SetWorld(weapon,
        XMMatrixScaling(weapon.scale.x, weapon.scale.y, weapon.scale.z) * orientation *
        XMMatrixTranslation(weapon.position.x, weapon.position.y, weapon.position.z));
    twoHanded = binding->twoHanded;
    return true;
}

template<class Sink>
bool ApplyPlayerRevisionFirstPersonLongGun(Sink& sink,typename Sink::ObjectType& weapon, int itemIndex,
    const XMFLOAT3& forward, const XMFLOAT3& right, const XMFLOAT3& up,
    float moveSide, float moveBob, float breathe)
{
    if (!IsValidItemIndex(itemIndex)) return false;
    const bool shooting = sink.State().playerRangedAnim > 0.0f;
    // Reload remains a separate unmapped action, not a reversed firing clip.
    if (!shooting && sink.State().playerReload > 0.0f) return false;
    const RangedWeaponFamily family = RangedFamily(Item(itemIndex));
    const float seconds = family == RangedWeaponFamily::DragonGun ? 0.46f :
        (family == RangedWeaponFamily::Musket ? 0.38f : 0.28f);
    const float progress = Clamp01(1.0f - sink.State().playerRangedAnim / seconds);
    CubeRigPose pose, reference;
    if (!sink.OriginalLongGunPose(family, shooting, progress, pose, reference)) return false;
    const size_t grip = static_cast<size_t>(CubeRigNodeId::WeaponGrip);
    XMMATRIX current = EvaluateCubeRigModelPose(pose).nodes[grip];
    XMMATRIX fixed = EvaluateCubeRigModelPose(reference).nodes[grip];
    XMFLOAT3 delta;
    XMStoreFloat3(&delta, current.r[3] - fixed.r[3]);
    const FirstPersonRangedPoseProfile ready = FirstPersonRangedPose(family);
    weapon.position = Add3D(sink.State().camera.position,
        Add3D(Scale3D(forward, ready.readyForward + delta.z * 0.42f),
            Add3D(Scale3D(right, ready.readyRight + delta.x * 0.42f + moveSide * 0.45f),
                Scale3D(up, ready.readyUp + delta.y * 0.42f + moveBob + breathe * 0.45f))));
    current.r[3] = fixed.r[3] = XMVectorSet(0, 0, 0, 1);
    const XMMATRIX gunAxes(XMVectorSet(0,0,1,0), XMVectorSet(0,1,0,0),
        XMVectorSet(-1,0,0,0), XMVectorSet(0,0,0,1));
    const XMMATRIX cameraBasis(XMLoadFloat3(&right), XMLoadFloat3(&up),
        XMLoadFloat3(&forward), XMVectorSet(0,0,0,1));
    // Same reference-delta convention as R3 melee, preserving firearm +X axis.
    const XMMATRIX rotation = XMMatrixRotationRollPitchYaw(0.045f,0,0) * gunAxes *
        XMMatrixTranspose(fixed) * current * cameraBasis;
    sink.SetWorld(weapon,
        XMMatrixScaling(weapon.scale.x,weapon.scale.y,weapon.scale.z) * rotation *
        XMMatrixTranslation(weapon.position.x,weapon.position.y,weapon.position.z));
    return true;
}

template<class Sink>
bool AddFirstPersonRevisionThrow(Sink& sink)
{
    if (!sink.State().playerThrowActive || !IsValidItemIndex(sink.State().playerThrowItem)) return false;
    CubeRigPose pose, reference;
    if (!sink.OriginalThrowPose(pose, reference)) return false;
    const size_t grip = static_cast<size_t>(CubeRigNodeId::WeaponGrip);
    XMMATRIX current = EvaluateCubeRigModelPose(pose).nodes[grip];
    XMMATRIX fixed = EvaluateCubeRigModelPose(reference).nodes[grip];
    XMFLOAT3 delta;
    XMStoreFloat3(&delta, current.r[3] - fixed.r[3]);
    const XMFLOAT3 forward = CameraForward(sink.State().camera.yaw, sink.State().camera.pitch);
    const XMFLOAT3 right = ShipRight(sink.State().camera.yaw);
    const XMFLOAT3 up = CameraUp(sink.State().camera.yaw, sink.State().camera.pitch);
    const float raise = SmoothStep01(Clamp01(sink.State().playerThrowTimer / 0.08f));
    const XMFLOAT3 hand = Add3D(sink.State().camera.position,
        Add3D(Scale3D(right, 0.24f + delta.x * 0.42f),
            Add3D(Scale3D(up, -0.25f + raise * 0.17f + delta.y * 0.42f),
                Scale3D(forward, 0.58f - raise * 0.14f + delta.z * 0.42f))));
    // The committed item survives last-charge slot cleanup, but its held mesh
    // disappears on the same event that creates the world projectile.
    if (!sink.State().playerThrowReleased)
    {
        const int item = sink.State().playerThrowItem;
        typename Sink::ObjectType explosive;
        explosive.mesh = sink.ThrowableMeshForItem(item);
        explosive.firstPersonViewmodel = true;
        const float scale = IsAuthoredThrowableModel(item) ? 0.80f :
            (item == kFirePotItemIndex ? 0.62f : 0.48f);
        current.r[3] = fixed.r[3] = XMVectorSet(0,0,0,1);
        const XMMATRIX basis(XMLoadFloat3(&right), XMLoadFloat3(&up),
            XMLoadFloat3(&forward), XMVectorSet(0,0,0,1));
        const XMMATRIX rotation = XMMatrixRotationRollPitchYaw(-0.20f,
            IsAuthoredThrowableModel(item) ? 0.0f : kPi, 0.18f) *
            XMMatrixTranspose(fixed) * current * basis;
        sink.SetWorld(explosive, XMMatrixScaling(scale,scale,scale) * rotation *
            XMMatrixTranslation(hand.x,hand.y,hand.z));
        sink.Push(explosive);
    }
    AddFirstPersonArmToHandTarget(sink,hand, {0.34f,-0.47f,0.32f},
        0.10f,0.50f,forward,right,up);
    return true;
}

template<class Sink>
void AddFirstPersonWeapon(Sink& sink)
{
    if (PlayerWaterBlocksWeapons()) return;
    if (!sink.State().firstPerson || !(sink.State().scene == SceneKind::ShipDeck || sink.IsWalkMode()))
    {
        return;
    }
    if (AddFirstPersonRevisionThrow(sink)) return;

    if (sink.State().playerItemUseActive && IsValidItemIndex(sink.State().playerItemUseItemIndex))
    {
        AddFirstPersonUsableItem(sink,sink.State().playerItemUseItemIndex, true);
        return;
    }

    if (sink.IsPlayerHoldingGrapple() || sink.State().playerGrappleActive ||
        sink.State().playerGrappleFiring || sink.State().playerGrappleRetracting)
    {
        AddFirstPersonGrapple(sink);
        return;
    }

    const int heldItemIndex = sink.HeldItemIndexCurrent();
    const bool showUsable = IsValidItemIndex(heldItemIndex) &&
        (Item(heldItemIndex).kind == ItemKind::Consumable || Item(heldItemIndex).kind == ItemKind::Book);
    if (showUsable)
    {
        AddFirstPersonUsableItem(sink,heldItemIndex, false);
        return;
    }
    const bool showThrowable = IsValidItemIndex(heldItemIndex) && Item(heldItemIndex).kind == ItemKind::Throwable;
    if (showThrowable)
    {
        const XMFLOAT3 forward = CameraForward(sink.State().camera.yaw, sink.State().camera.pitch);
        const XMFLOAT3 right = ShipRight(sink.State().camera.yaw);
        const XMFLOAT3 up = CameraUp(sink.State().camera.yaw, sink.State().camera.pitch);
        typename Sink::ObjectType explosive;
        explosive.mesh = sink.ThrowableMeshForItem(heldItemIndex);
        explosive.position = {
            sink.State().camera.position.x + forward.x * 0.58f + right.x * 0.24f + up.x * -0.25f,
            sink.State().camera.position.y + forward.y * 0.58f + right.y * 0.24f + up.y * -0.25f,
            sink.State().camera.position.z + forward.z * 0.58f + right.z * 0.24f + up.z * -0.25f};
        explosive.rotation = {sink.State().camera.pitch - 0.20f, CharacterRenderYaw(sink.State().camera.yaw), 0.18f};
        // Authored throwable emblems face local -Z, toward the camera in this grip.
        if (IsAuthoredThrowableModel(heldItemIndex)) explosive.rotation.y = sink.State().camera.yaw;
        const float scale = IsAuthoredThrowableModel(heldItemIndex) ? 0.80f :
            (heldItemIndex == kFirePotItemIndex ? 0.62f : 0.48f);
        explosive.scale = {scale, scale, scale};
        explosive.firstPersonViewmodel = true;
        sink.Push(explosive);

        XMFLOAT3 grip;
        XMStoreFloat3(&grip,XMLoadFloat3(&explosive.position) - XMLoadFloat3(&up)*.035f);
        AddFirstPersonArmToHandTarget(sink,grip,{.38f,-.46f,.17f},.1f,.65f,forward,right,up);
        return;
    }

    const bool activeArmedMelee = sink.State().playerMeleeActive && sink.State().playerMeleeArmed &&
        IsValidItemIndex(sink.State().playerMeleeItemIndex) &&
        Item(sink.State().playerMeleeItemIndex).kind == ItemKind::Melee;
    const bool showMelee = sink.IsPlayerHoldingMeleeWeapon() || activeArmedMelee ||
        (sink.HasPlayerMelee() && sink.State().meleeAnim > 0.0f);
    const bool showRanged = !showMelee && sink.IsPlayerHoldingRangedWeapon();
    if (!showMelee && !showRanged)
    {
        const XMFLOAT3 forward = CameraForward(sink.State().camera.yaw, sink.State().camera.pitch);
        const XMFLOAT3 right = ShipRight(sink.State().camera.yaw);
        const XMFLOAT3 up = CameraUp(sink.State().camera.yaw, sink.State().camera.pitch);
        AddFirstPersonUnarmedArms(sink,forward, right, up);
        return;
    }

    const XMFLOAT3 forward = CameraForward(sink.State().camera.yaw, sink.State().camera.pitch);
    const XMFLOAT3 right = ShipRight(sink.State().camera.yaw);
    const XMFLOAT3 up = CameraUp(sink.State().camera.yaw, sink.State().camera.pitch);
    float meleeT = showMelee ? sink.PlayerRenderMeleeProgress() : 0.0f;
    const float rangedKick = showRanged ? std::max(Clamp01(sink.State().playerRangedAnim / 0.28f), sink.State().playerRangedRecoil) : 0.0f;
    const float reloadCycle = showRanged && sink.State().playerReload > 0.0f ? std::sin(sink.PlayerRangedReloadProgress() * kPi) : 0.0f;
    const int combo = sink.State().playerMeleeActive ? std::clamp(sink.State().playerMeleeComboIndex, 0, 3) : 0;
    const WeaponFamily meleeFamily = sink.PlayerRenderMeleeFamily();
    const bool heavyAttack = meleeFamily == WeaponFamily::Heavy;
    // LightSpecialThrust is the dagger's former third normal beat. Special
    // actions reset comboIndex to zero, so select the promoted beat explicitly
    // or first person would incorrectly fall back to the first horizontal cut.
    const bool promotedLightBladeDownwardThrust =
        activeArmedMelee &&
        meleeFamily == WeaponFamily::LightBlade &&
        sink.State().playerWeaponAction == PlayerWeaponAction::LightSpecialThrust;
    const int firstPersonMeleeVariant = promotedLightBladeDownwardThrust
        ? 2
        : combo;
    const FirstPersonBlockClip meleeClip = FirstPersonMeleeBlockClip(
        meleeFamily,
        firstPersonMeleeVariant);
    if (activeArmedMelee &&
        (sink.State().playerWeaponAction == PlayerWeaponAction::Normal ||
            promotedLightBladeDownwardThrust))
    {
        const ItemDef& committedMelee = Item(sink.State().playerMeleeItemIndex);
        const WeaponActionStep& step = PlayerWeaponActionStep(
            sink.State().playerWeaponAction,
            committedMelee,
            true,
            sink.State().playerMeleeComboIndex);
        const HumanoidMeleeActionDefinition& definition =
            HumanoidMeleeActionDefinitionFor(
                meleeFamily,
                firstPersonMeleeVariant);
        const float actionProgress = HumanoidMeleeProgressFromGameplayTime(
            definition,
            sink.State().playerMeleeTimer,
            sink.State().playerMeleeDuration,
            sink.MeleeHitMomentSeconds(step));
        meleeT = FirstPersonMeleeProgressFromHumanoidAction(
            definition,
            meleeClip,
            actionProgress);
    }
    const FirstPersonBlockPose meleePose = SampleFirstPersonBlockClip(meleeClip, meleeT);
    const FirstPersonBlockPose guardPose = FirstPersonMeleeGuardPose(meleeFamily);
    const bool execution = sink.State().playerExecutionActive;
    const float guard = showMelee ? Clamp01(sink.State().playerGuardBlend) : 0.0f;
    const float guardImpact = std::sin(Clamp01(sink.State().playerGuardImpactTimer / 0.20f) * kPi);
    const float parryRecoil = std::sin(Clamp01(sink.State().playerParryRecoilTimer / 0.24f) * kPi);
    const float moveAmount = Clamp01(sink.State().playerMoving ? 1.0f : 0.0f);
    const float moveBob = std::sin(sink.State().playerMoveAnim * 0.50f) * 0.018f * moveAmount;
    const float moveSide = std::sin(sink.State().playerMoveAnim) * 0.022f * moveAmount;
    const float breathe = std::sin(sink.State().timeSeconds * 1.85f) * 0.009f;

    typename Sink::ObjectType weapon;
    const int meleeItemIndex = sink.PlayerRenderMeleeItemIndex();
    const int rangedItemIndex = sink.PlayerRenderRangedItemIndex();
    const bool firstPersonBow = showRanged && IsValidItemIndex(rangedItemIndex) &&
        RangedFamily(Item(rangedItemIndex)) == RangedWeaponFamily::Bow;
    weapon.mesh = showMelee
        ? sink.MeleeDisplayMeshForItem(meleeItemIndex)
        : (firstPersonBow ? sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::Bow) : sink.RangedDisplayMeshForItem(rangedItemIndex));
    // First-person attacks use a four-beat chain instead of rotating around the
    // camera with one sine curve: readable preparation, a very quick cut,
    // visible follow-through, then a quiet return to the ready pose.
    const float windupEnd = meleeClip.windupEnd;
    const float contactEnd = meleeClip.contactEnd;
    const float followEnd = meleeClip.followEnd;
    const float prepare = SmoothMeleeProgress(Clamp01(meleeT / std::max(windupEnd, 0.001f)));
    const float cut = SmoothMeleeProgress(Clamp01((meleeT - windupEnd) / std::max(contactEnd - windupEnd, 0.001f)));
    const float follow = SmoothMeleeProgress(Clamp01((meleeT - contactEnd) / std::max(followEnd - contactEnd, 0.001f)));
    const float recover = SmoothMeleeProgress(Clamp01((meleeT - followEnd) / std::max(1.0f - followEnd, 0.001f)));
    const float comboSide = MeleeComboSide(combo);
    const float sprintAttack = sink.State().playerSprintAttack ? 1.0f : 0.0f;
    const float sprintBlocked = sink.State().playerSprintAttackBlocked ? 1.0f : 0.0f;
    const float sprintMiss = sprintAttack * (sink.State().playerMeleeHitApplied ? 0.0f : 1.0f) * (1.0f - sprintBlocked);
    const float lookSwayYaw = sink.State().firstPersonLookSwayYaw * (guard > 0.01f ? 0.35f : 1.0f);
    const float lookSwayPitch = sink.State().firstPersonLookSwayPitch * (guard > 0.01f ? 0.35f : 1.0f);
    const PlayerWeaponAction technique = sink.State().playerWeaponAction;
    // Viewmodel attacks should travel through the target plane in front of the
    // camera. Rotation sells the blade arc, but forward translation supplies
    // the impact; excessive vertical rotation reads as waving the weapon up.
    const float contactDrive = std::sin(Clamp01((meleeT - windupEnd * 0.72f) / std::max(contactEnd - windupEnd * 0.72f, 0.001f)) * kPi);
    const float meleeMotionScale = sink.State().playerMeleeActive ? (heavyAttack ? 1.48f : 1.36f) : 1.0f;
    const float attackForward = meleeClip.ready.forward +
        (meleePose.forward - meleeClip.ready.forward) * meleeMotionScale +
        contactDrive * (heavyAttack ? 0.11f : 0.075f);
    const float sprintForwardPose = sprintAttack *
        (0.10f + prepare * 0.08f + cut * 0.08f + sprintMiss * follow * 0.10f - recover * 0.18f - sprintBlocked * follow * 0.28f);
    const float forwardOffset = showMelee
        ? ((attackForward + sprintForwardPose) * (1.0f - guard) + (guardPose.forward - guardImpact * 0.08f + parryRecoil * 0.14f) * guard - 0.075f)
        : (0.74f - rangedKick * 0.16f - reloadCycle * 0.18f);
    const bool thrustMotion =
        meleeClip.motion == FirstPersonBlockMotion::Thrust ||
        meleeClip.motion == FirstPersonBlockMotion::DownwardThrust ||
        meleeClip.motion == FirstPersonBlockMotion::ReverseThrust;
    // During the release, converge thrusting grips on the camera centreline.
    // The weapon's real local +Y tip axis is aligned separately below; moving
    // the grip to the reticle axis makes the tip, trail and damage cue agree.
    const float thrustAimWeight = thrustMotion
        ? SmoothMeleeProgress(cut) * (1.0f - recover)
        : 0.0f;
    const float thrustTargetRight = meleeFamily == WeaponFamily::Long ? 0.015f : 0.025f;
    const float expandedAttackRight = meleeClip.ready.right +
        (meleePose.right - meleeClip.ready.right) * meleeMotionScale;
    const float attackRight = expandedAttackRight +
        (thrustTargetRight - expandedAttackRight) * thrustAimWeight;
    const float rightOffset = showMelee
        ? ((attackRight - lookSwayYaw * 0.55f + sprintBlocked * follow * comboSide * 0.12f) * (1.0f - guard) + (guardPose.right - parryRecoil * 0.16f) * guard + moveSide)
        : (0.27f + reloadCycle * 0.20f);
    const float thrustTargetUp = meleeFamily == WeaponFamily::Long ? -0.015f : -0.025f;
    const float expandedAttackUp = meleeClip.ready.up +
        (meleePose.up - meleeClip.ready.up) * meleeMotionScale;
    const float attackUp = expandedAttackUp +
        (thrustTargetUp - expandedAttackUp) * thrustAimWeight;
    const float upOffset = showMelee
        ? ((attackUp + lookSwayPitch * 0.42f - sprintAttack * 0.08f * (1.0f - recover) - sprintMiss * follow * 0.07f + sprintBlocked * follow * 0.16f) * (1.0f - guard) + (guardPose.up + guardImpact * 0.07f - parryRecoil * 0.05f) * guard + moveBob + breathe)
        : -0.20f - reloadCycle * 0.18f;
    weapon.position = {
        sink.State().camera.position.x + forward.x * forwardOffset + right.x * rightOffset + up.x * upOffset,
        sink.State().camera.position.y + forward.y * forwardOffset + right.y * rightOffset + up.y * upOffset,
        sink.State().camera.position.z + forward.z * forwardOffset + right.z * rightOffset + up.z * upOffset};

    if (execution && showMelee)
    {
        const float executionForward = meleeFamily == WeaponFamily::Long
            ? 0.545f + prepare * 0.10f + cut * 0.34f - recover * 0.14f
            : 0.425f + prepare * 0.10f + cut * 0.24f - recover * 0.10f;
        const float executionRight = meleeFamily == WeaponFamily::Heavy ? 0.10f : (meleeFamily == WeaponFamily::Long ? 0.13f : 0.20f);
        const float executionUp = meleeFamily == WeaponFamily::Heavy
            ? -0.24f + prepare * 0.48f - cut * 0.46f
            : (meleeFamily == WeaponFamily::Long ? -0.23f + cut * 0.03f : -0.26f + prepare * 0.22f - cut * 0.18f);
        weapon.position = {
            sink.State().camera.position.x + forward.x * executionForward + right.x * executionRight + up.x * executionUp,
            sink.State().camera.position.y + forward.y * executionForward + right.y * executionRight + up.y * executionUp,
            sink.State().camera.position.z + forward.z * executionForward + right.z * executionRight + up.z * executionUp};
    }
    else if (technique == PlayerWeaponAction::CutlassCharge && showMelee)
    {
        // Keep the charged blade outside the camera's face volume: the hand
        // sits lower and farther right while the blade points past the right
        // side of the reticle instead of back toward the eye.
        constexpr float chargeForward = 0.605f;
        constexpr float chargeRight = 0.39f;
        constexpr float chargeUp = -0.38f;
        weapon.position = {
            sink.State().camera.position.x + forward.x * chargeForward + right.x * chargeRight + up.x * chargeUp,
            sink.State().camera.position.y + forward.y * chargeForward + right.y * chargeRight + up.y * chargeUp,
            sink.State().camera.position.z + forward.z * chargeForward + right.z * chargeRight + up.z * chargeUp};
    }

    if (showMelee)
    {
        const float scale = FirstPersonMeleeModelScale(meleeFamily, meleeItemIndex);
        weapon.scale = sink.ApplyEditorScale({scale, scale, scale}, EditorTarget::MeleeWeapon);
        SetFirstPersonMeleeWeaponFrame(sink,
            weapon,
            meleeClip,
            meleeFamily,
            meleeT,
            guard,
            guardImpact,
            parryRecoil,
            forward,
            right,
            up);
    }
    else
    {
        const RangedWeaponFamily rangedFamily = IsValidItemIndex(rangedItemIndex)
            ? RangedFamily(Item(rangedItemIndex))
            : RangedWeaponFamily::Pistol;
        const bool bow = rangedFamily == RangedWeaponFamily::Bow;
        const bool longGun = rangedFamily != RangedWeaponFamily::Pistol && !bow;
        const FirstPersonRangedPoseProfile pose = FirstPersonRangedPose(rangedFamily);
        const float familyKick = pose.recoilStrength;
        const float rangedAim = Clamp01(sink.State().playerRangedAimBlend);
        const float bowMotionWeight = bow
            ? moveAmount * (1.0f - rangedAim * 0.82f) *
                (sink.State().playerBowCharging ? 0.32f : 1.0f)
            : 0.0f;
        const float bowStride = std::sin(sink.State().playerMoveAnim) * bowMotionWeight;
        const float bowStep = std::sin(sink.State().playerMoveAnim * 2.0f - XM_PIDIV2) * bowMotionWeight;
        const float bowWalkForward = std::cos(sink.State().playerMoveAnim) * 0.018f * bowMotionWeight;
        const float bowWalkRight = bowStride * 0.026f;
        const float bowWalkUp = bowStep * 0.014f;
        const float bowWalkYaw = bowStride * 0.018f;
        const float bowWalkPitch = bowStep * 0.012f;
        const float bowWalkRoll = -bowStride * 0.028f;
        // The grip sits just right of centre, so the bow's forward axis must
        // toe slightly left to converge on the centre-screen aim ray. A large
        // positive showcase yaw made it visibly point away from the reticle.
        const float bowDisplayYaw = -0.025f + bowWalkYaw;
        const float bowReleaseT = bow ? Clamp01(1.0f - sink.State().playerBowReleaseTimer / 0.24f) : 1.0f;
        const float bowSnap = bow && sink.State().playerBowReleaseTimer > 0.0f
            ? std::sin(bowReleaseT * kPi * 4.0f) * (1.0f - bowReleaseT) * sink.State().playerBowReleaseStrength
            : 0.0f;
        const float rangedScale = pose.modelScale;
        weapon.scale = sink.ApplyEditorScale({rangedScale, rangedScale, rangedScale}, EditorTarget::RangedWeapon);

        // Every ranged viewmodel is authored with its firing/draw axis on
        // local +X.  Feeding camera pitch into rotation.x therefore rolled
        // the weapon around its barrel instead of pitching the muzzle.  Build
        // the object basis from the camera vectors so local +X follows the
        // exact aim direction at every vertical angle, local +Y stays upright,
        // and the firearm grip (local -Y) remains below the barrel.
        const XMMATRIX aimOrientation(
            XMVectorSet(forward.x, forward.y, forward.z, 0.0f),
            XMVectorSet(up.x, up.y, up.z, 0.0f),
            XMVectorSet(-right.x, -right.y, -right.z, 0.0f),
            XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f));
        const XMMATRIX localPose = bow
            ? XMMatrixRotationY(bowDisplayYaw) *
                XMMatrixRotationRollPitchYaw(
                    bowWalkPitch + bowSnap * 0.055f,
                    0.0f,
                    -0.020f + bowWalkRoll + bowSnap * 0.055f)
            : XMMatrixRotationRollPitchYaw(
                (longGun ? 0.045f : 0.16f) + reloadCycle * (longGun ? 0.32f : 0.52f),
                reloadCycle * 0.16f,
                rangedKick * (longGun ? 0.11f : 0.10f) * familyKick +
                    reloadCycle * (longGun ? 0.48f : 0.76f));
        const XMMATRIX modelBasis =
            XMMatrixScaling(weapon.scale.x, weapon.scale.y, weapon.scale.z) *
            localPose *
            aimOrientation;
        if (bow)
        {
            // Place the actual authored riser into the support hand. The old
            // code positioned a stale string anchor and then flipped the bow
            // 180 degrees, putting the string in front of the wooden grip.
            const XMFLOAT3 desiredGrip{
                sink.State().camera.position.x + forward.x * (pose.readyForward + bowWalkForward) + right.x * (pose.readyRight + bowWalkRight) + up.x * (pose.readyUp + bowWalkUp + breathe * 0.25f),
                sink.State().camera.position.y + forward.y * (pose.readyForward + bowWalkForward) + right.y * (pose.readyRight + bowWalkRight) + up.y * (pose.readyUp + bowWalkUp + breathe * 0.25f),
                sink.State().camera.position.z + forward.z * (pose.readyForward + bowWalkForward) + right.z * (pose.readyRight + bowWalkRight) + up.z * (pose.readyUp + bowWalkUp + breathe * 0.25f)};
            XMFLOAT3 gripOffset{};
            const XMFLOAT3 localGrip{0.0f, 0.40f, 0.0f};
            XMStoreFloat3(
                &gripOffset,
                XMVector3TransformCoord(XMLoadFloat3(&localGrip), modelBasis));
            weapon.position = {
                desiredGrip.x - gripOffset.x,
                desiredGrip.y - gripOffset.y,
                desiredGrip.z - gripOffset.z};
        }
        else
        {
            weapon.position = {
                sink.State().camera.position.x + forward.x * (pose.readyForward - rangedKick * 0.14f * familyKick - reloadCycle * pose.reloadBack) + right.x * (pose.readyRight + reloadCycle * pose.reloadRight + moveSide * 0.45f) + up.x * (pose.readyUp - reloadCycle * pose.reloadDown + moveBob + breathe * 0.45f),
                sink.State().camera.position.y + forward.y * (pose.readyForward - rangedKick * 0.14f * familyKick - reloadCycle * pose.reloadBack) + right.y * (pose.readyRight + reloadCycle * pose.reloadRight + moveSide * 0.45f) + up.y * (pose.readyUp - reloadCycle * pose.reloadDown + moveBob + breathe * 0.45f),
                sink.State().camera.position.z + forward.z * (pose.readyForward - rangedKick * 0.14f * familyKick - reloadCycle * pose.reloadBack) + right.z * (pose.readyRight + reloadCycle * pose.reloadRight + moveSide * 0.45f) + up.z * (pose.readyUp - reloadCycle * pose.reloadDown + moveBob + breathe * 0.45f)};
        }
        sink.SetWorld(
            weapon,
            modelBasis *
                XMMatrixTranslation(weapon.position.x, weapon.position.y, weapon.position.z));
    }
    bool revisionTwoHanded = false;
    const bool revisionMelee = showMelee && ApplyPlayerRevisionFirstPersonMelee(sink,
        weapon, meleeClip, meleeFamily, forward, right, up,
        moveSide - lookSwayYaw * 0.55f,
        moveBob + breathe + lookSwayPitch * 0.42f, revisionTwoHanded);
    const bool revisionLongGun = showRanged && ApplyPlayerRevisionFirstPersonLongGun(sink,
        weapon, rangedItemIndex, forward, right, up, moveSide, moveBob, breathe);
    weapon.firstPersonViewmodel = true;
    sink.Push(weapon);

    if (showRanged && IsValidItemIndex(rangedItemIndex) &&
        RangedFamily(Item(rangedItemIndex)) == RangedWeaponFamily::Bow)
    {
        // Derive every string point from the bow's final object transform.
        // This keeps the cord welded to both tip caps through camera pitch,
        // release roll, editor scale, and any later viewmodel placement edits.
        const XMMATRIX bowWorld = sink.World(weapon);
        const auto transformBowPoint = [&bowWorld](const XMFLOAT3& localPoint)
        {
            XMFLOAT3 worldPoint{};
            XMStoreFloat3(
                &worldPoint,
                XMVector3TransformCoord(XMLoadFloat3(&localPoint), bowWorld));
            return worldPoint;
        };
        // Actual anchors from MakeRangedWeaponMesh. The procedural first-
        // person mesh omits its neutral string, so these are the only cord
        // segments and remain welded to the authored tip caps.
        const XMFLOAT3 top = transformBowPoint({-0.170f, 1.120f, 0.0f});
        const XMFLOAT3 bottom = transformBowPoint({-0.170f, -0.320f, 0.0f});
        // The string knot, right hand, and arrow nock must be the same point.
        // Pull toward the right cheek as well as backward; a straight camera-
        // backward draw reads like a left-handed or chest-centred bow in FPS.
        const FirstPersonBowDrawPose drawPose =
            FirstPersonBowDrawPoseForObject(sink,weapon, forward, right, up);
        const XMFLOAT3 nock = drawPose.nock;

        const auto addStringSegment = [&](const XMFLOAT3& start, const XMFLOAT3& end)
        {
            const float dx = end.x - start.x;
            const float dy = end.y - start.y;
            const float dz = end.z - start.z;
            const float flat = std::sqrt(dx * dx + dz * dz);
            const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (length < 0.005f) return;
            typename Sink::ObjectType stringPart;
            stringPart.mesh = sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::BowString);
            stringPart.position = {(start.x + end.x) * 0.5f, (start.y + end.y) * 0.5f, (start.z + end.z) * 0.5f};
            stringPart.rotation = {-std::atan2(dy, std::max(0.001f, flat)), std::atan2(dx, dz), 0.0f};
            stringPart.scale = {1.0f, 1.0f, length};
            stringPart.firstPersonViewmodel = true;
            sink.Push(stringPart);
        };
        addStringSegment(top, nock);
        addStringSegment(nock, bottom);

        if (sink.State().playerBowCharging)
        {
            // Aim the shaft from the right-cheek nock toward the reticle. This
            // produces the familiar right-foreground-to-centre FPS silhouette
            // without changing the actual projectile/aim simulation.
            const XMFLOAT3 arrowTarget{
                sink.State().camera.position.x + forward.x * 4.0f,
                sink.State().camera.position.y + forward.y * 4.0f,
                sink.State().camera.position.z + forward.z * 4.0f};
            const float arrowDx = arrowTarget.x - nock.x;
            const float arrowDy = arrowTarget.y - nock.y;
            const float arrowDz = arrowTarget.z - nock.z;
            const float arrowFlat = std::sqrt(arrowDx * arrowDx + arrowDz * arrowDz);
            const float arrowLength = std::max(
                0.001f,
                std::sqrt(arrowDx * arrowDx + arrowDy * arrowDy + arrowDz * arrowDz));
            const XMFLOAT3 arrowDirection{
                arrowDx / arrowLength,
                arrowDy / arrowLength,
                arrowDz / arrowLength};
            typename Sink::ObjectType arrow;
            arrow.mesh = sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::Arrow);
            arrow.position = nock;
            arrow.rotation = {
                -std::atan2(arrowDy, std::max(0.001f, arrowFlat)),
                std::atan2(arrowDx, arrowDz),
                0.0f};
            arrow.scale = {1.0f, 1.0f, 1.0f};
            arrow.firstPersonViewmodel = true;
            sink.Push(arrow);
            if (sink.State().playerBowExplosiveCharging)
            {
                typename Sink::ObjectType charge;
                charge.mesh = sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::HitSpark);
                charge.position = {
                    arrow.position.x + arrowDirection.x * 0.96f,
                    arrow.position.y + arrowDirection.y * 0.96f,
                    arrow.position.z + arrowDirection.z * 0.96f};
                charge.rotation = {0.0f, sink.State().timeSeconds * 7.0f, 0.0f};
                const float pulse = 0.10f + std::sin(sink.State().timeSeconds * 20.0f) * 0.018f;
                charge.scale = {pulse, pulse, pulse};
                charge.firstPersonViewmodel = true;
                sink.Push(charge);
            }
        }
    }

    if (showMelee)
    {
        // Sample the actual final viewmodel transform. The trail therefore
        // follows the blade sockets through every authored combo instead of
        // drawing a camera-facing slash card in front of the player.
        sink.CaptureBlade(
            g_game.playerWeaponTrail,
            weapon,
            meleeFamily,
            meleeItemIndex,
            guard <= 0.01f && sink.PlayerMeleeTrailWindowActive(),
            sink.State().meleeCrit,
            sink.State().playerMeleeAttackSerial);
        if (guard > 0.01f)
        {
            sink.PublishGuard(weapon, meleeFamily, meleeItemIndex);
        }
    }

    if (showMelee)
    {
        // The saber's short, guarded hilt accommodates one hand. Its source
        // clip still drives the blade and the full-body pose during a block.
        const bool twoHandedMelee = meleeItemIndex != kSaberItemIndex &&
            ((revisionMelee ? revisionTwoHanded : meleeClip.twoHanded) || meleeItemIndex == 13);
        AddFirstPersonMeleeGripArms(sink,weapon, twoHandedMelee, forward, right, up);

        if (guard > 0.01f && (guardImpact > 0.08f || parryRecoil > 0.08f))
        {
            typename Sink::ObjectType flash;
            flash.mesh = parryRecoil > guardImpact ? sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::ParryFlash) : sink.StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu::GuardFlash);
            flash.position = {
                sink.State().camera.position.x + forward.x * 0.58f + up.x * -0.04f,
                sink.State().camera.position.y + forward.y * 0.58f + up.y * -0.04f,
                sink.State().camera.position.z + forward.z * 0.58f + up.z * -0.04f};
            flash.rotation = {sink.State().camera.pitch, CharacterRenderYaw(sink.State().camera.yaw), parryRecoil * 0.28f};
            const float flashScale = 0.20f + std::max(guardImpact, parryRecoil) * 0.38f;
            flash.scale = {flashScale, flashScale, flashScale};
            flash.firstPersonViewmodel = true;
            sink.Push(flash);
        }
    }
    else if (showRanged)
    {
        const RangedWeaponFamily rangedFamily = IsValidItemIndex(rangedItemIndex)
            ? RangedFamily(Item(rangedItemIndex))
            : RangedWeaponFamily::Pistol;
        const bool bow = rangedFamily == RangedWeaponFamily::Bow;
        const bool longGun = rangedFamily != RangedWeaponFamily::Pistol && !bow;
        const float aim = Clamp01(sink.State().playerRangedAimBlend);
        const float kick = rangedKick * (rangedFamily == RangedWeaponFamily::DragonGun ? 1.20f : 1.0f);
        if (bow)
        {
            AddFirstPersonBowArms(sink,weapon, forward, right, up);
            return;
        }
        if (revisionLongGun)
        {
            // Grip points lie on the existing firearm mesh's stock/fore-end.
            // Both hands follow the final source-driven object, not old recoil.
            const XMMATRIX world = sink.World(weapon);
            for (int hand = 0; hand < 2; ++hand)
            {
                const bool primary = hand == 1;
                const XMFLOAT3 local = primary ? XMFLOAT3{-0.08f,0.28f,0.0f} : XMFLOAT3{0.30f,0.32f,0.0f};
                XMFLOAT3 target;
                XMStoreFloat3(&target, XMVector3TransformCoord(XMLoadFloat3(&local), world));
                AddFirstPersonArmToHandTarget(sink,target,
                    {primary ? 0.34f : -0.34f, -0.47f, 0.32f},
                    primary ? 0.10f : -0.10f, 0.50f, forward, right, up);
            }
            return;
        }
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            const bool primary = sideIndex == 1;
            if (!longGun && !primary && aim < 0.18f && reloadCycle < 0.05f)
            {
                continue;
            }
            const float side = primary ? 1.0f : -1.0f;
            const float armForward = longGun
                ? (primary ? 0.55f : 0.70f) - kick * (primary ? 0.10f : 0.04f)
                : (primary ? 0.50f : 0.58f) - kick * 0.07f;
            const float armRight = longGun
                ? (primary ? 0.16f : -0.02f)
                : (primary ? 0.23f : 0.08f);
            const float armUp = longGun
                ? (primary ? -0.24f : -0.20f)
                : (primary ? -0.27f : -0.22f);
            const XMFLOAT3 grip = {
                sink.State().camera.position.x + forward.x * (armForward - reloadCycle * 0.12f) + right.x * (armRight + side * reloadCycle * 0.08f) + up.x * (armUp - reloadCycle * 0.10f),
                sink.State().camera.position.y + forward.y * (armForward - reloadCycle * 0.12f) + right.y * (armRight + side * reloadCycle * 0.08f) + up.y * (armUp - reloadCycle * 0.10f),
                sink.State().camera.position.z + forward.z * (armForward - reloadCycle * 0.12f) + right.z * (armRight + side * reloadCycle * 0.08f) + up.z * (armUp - reloadCycle * 0.10f)};
            AddFirstPersonArmToHandTarget(sink,grip,{side*.38f,-.46f,.16f},
                side*.12f,.65f,forward,right,up);
        }
    }
}
