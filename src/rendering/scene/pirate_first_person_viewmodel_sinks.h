#pragma once

// The original combat helper is defined after the viewmodel include in the game TU.
template<class OriginalState>
float PlayerRangedReloadProgressOriginalCpu(const OriginalState& state);

// Included at the original viewmodel producer site, after its CPU dependencies.
// Retains the actual DX11 Object and mutation semantics.
struct FirstPersonViewmodelDx11Sink
{
    using ObjectType=Object;
    const GameState& State() const {return g_game;}
    XMFLOAT3 PlayerGrappleMuzzlePosition() const {return ::PlayerGrappleMuzzlePosition();}
    bool IsWalkMode() const {return ::IsWalkMode();}
    XMFLOAT3 ApplyEditorScale(const XMFLOAT3& baseScale,EditorTarget target) const
    {return ::ApplyEditorScale(baseScale,target);}
    auto PlayerRenderMeleeItemIndex() const {return ::PlayerRenderMeleeItemIndex();}
    auto PlayerRenderRangedItemIndex() const {return ::PlayerRenderRangedItemIndex();}
    auto PlayerRenderMeleeFamily() const {return ::PlayerRenderMeleeFamily();}
    auto PlayerRenderGrappleItemIndex() const {return ::PlayerRenderGrappleItemIndex();}
    auto PlayerRenderMeleeProgress() const {return ::PlayerRenderMeleeProgress();}
    auto PlayerMeleeTrailWindowActive() const {return ::PlayerMeleeTrailWindowActive();}
    bool HasPlayerMelee() const {return ::HasPlayerMelee();}
    bool IsPlayerHoldingMeleeWeapon() const {return ::IsPlayerHoldingMeleeWeapon();}
    bool IsPlayerHoldingRangedWeapon() const {return ::IsPlayerHoldingRangedWeapon();}
    bool IsPlayerHoldingGrapple() const {return ::IsPlayerHoldingGrapple();}
    int HeldItemIndexCurrent() const {return ::HeldItemIndex(::CurrentHeldItemSlotConst());}
    float PlayerRangedReloadProgress() const {return ::PlayerRangedReloadProgress();}
    float MeleeHitMomentSeconds(const WeaponActionStep& step) const {return ::MeleeHitMomentSeconds(step);}
    const char* RunningPunch() const {return g_arenaRunningPunch;}
    bool OriginalVisualActionsActive() const {return PlayerCharacterVisualActionsActive();}
    const CubeRigClip* OriginalIdleClip() const {return GetCubeRigClip(ArenaCharacterClipPath("idle",nullptr));}
    bool CopyOriginalClipPose(const CubeRigClip& clip,float time,CubeRigPose& pose) const
    {return SampleCubeRigClip(clip,time,pose);}
    bool OriginalUnarmedPose(float time,CubeRigPose& pose) const {return SamplePlayerUnarmedVisualPose(time,pose);}
    bool OriginalItemPose(int item,float progress,CubeRigPose& pose,CubeRigPose& reference) const
    {return SamplePlayerRevisionItemPose(item,progress,pose,reference);}
    bool OriginalMeleePose(CubeRigPose& pose,CubeRigPose& reference,const PlayerRevisionMeleeBinding*& binding) const
    {return SamplePlayerRevisionMeleePose(pose,reference,binding);}
    bool OriginalLongGunPose(RangedWeaponFamily family,bool shooting,float progress,CubeRigPose& pose,CubeRigPose& reference) const
    {return SamplePlayerRevisionLongGunPose(family,shooting,progress,pose,reference);}
    bool OriginalThrowPose(CubeRigPose& pose,CubeRigPose& reference) const {return SamplePlayerRevisionThrowPose(pose,reference);}
    RenderMesh StaticMesh(PirateRender::FirstPersonViewmodelMeshKindCpu kind) const
    {
        using Kind=PirateRender::FirstPersonViewmodelMeshKindCpu;
        if (kind>=Kind::Sleeve && kind<Kind::Count) return CaptainViewPieceDx11(kind);
        switch(kind) {
        case Kind::CaptainArm:return g_captainArmMesh;
        case Kind::Bow:return g_firstPersonBowMesh;
        case Kind::BowString:return g_bowStringMesh;
        case Kind::Arrow:return g_firstPersonArrowMesh;
        case Kind::ThrustTrail:return g_firstPersonThrustTrailMesh;
        case Kind::GuardFlash:return g_firstPersonGuardFlashMesh;
        case Kind::ParryFlash:return g_parryFlashMesh;
        case Kind::HitSpark:return g_hitEffectMesh;
        default:throw std::runtime_error("Invalid DX11 original viewmodel mesh kind.");
        }
    }
    const RenderMesh& IconMesh(size_t itemIndex) const {return g_itemIconMeshes.at(itemIndex);}
    RenderMesh MeleeDisplayMeshForItem(int itemIndex) const {return ::MeleeDisplayMeshForItem(itemIndex);}
    RenderMesh RangedDisplayMeshForItem(int itemIndex) const {return ::RangedDisplayMeshForItem(itemIndex);}
    RenderMesh ThrowableMeshForItem(int itemIndex) const {return ::ThrowableMeshForItem(itemIndex);}
    RenderMesh ItemUseDisplayMesh(int itemIndex) const {return ::ItemUseDisplayMesh(itemIndex);}
    XMMATRIX World(const ObjectType& object) const {return ObjectWorld(object);}
    void SetWorld(ObjectType& object,const XMMATRIX& world) const {SetObjectWorldOverride(object,world);}
    void Billboard(ObjectType& object,const XMFLOAT3& position,float size,float roll) const
    {SetItemIconBillboardWorld(object,position,size,roll);}
    void Push(const ObjectType& object) const {g_dynamicObjects.push_back(object);}
    void CaptureBlade(WeaponTrail& trail,const ObjectType& weapon,WeaponFamily family,int itemIndex,
        bool active,bool critical,int serial) const
    {CaptureBladeTrailFromWeapon(trail,weapon,family,itemIndex,active,critical,serial);}
    void PublishGuard(const ObjectType& weapon,WeaponFamily meleeFamily,int meleeItemIndex) const
    {
        PublishFirstPersonGuardBladeFromWorldCpu(ObjectWorld(weapon),weapon.mesh.localBoundsMaxY,
            meleeFamily,meleeItemIndex);
    }
};
