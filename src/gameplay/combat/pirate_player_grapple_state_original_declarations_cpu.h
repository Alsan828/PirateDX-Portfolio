#pragma once
// Original live state, not a captured render snapshot or input/draw admission.
// Leaf dependencies retain the existing once-per-UpdateGame ordering.
struct PlayerGrappleStateDefaultSourcesCpu
{
    GameState& State() const;
    decltype(g_navalBoarding)& NavalBoarding() const;
    int& NavalGrappleShip() const;
    XMFLOAT3& NavalGrappleLocal() const;
    XMFLOAT3 MuzzlePosition() const;
    void RebuildCollision() const;
    bool UnitHitAlongSegment(const XMFLOAT3& from,const XMFLOAT3& to,XMFLOAT3& anchor,int& unitIndex) const;
    bool SceneHitAlongSegment(const XMFLOAT3& from,const XMFLOAT3& to,XMFLOAT3& anchor) const;
    XMFLOAT3 TerrainMotion(const XMFLOAT3& previous,const XMFLOAT3& desired,XMFLOAT3& velocity) const;
};

template<class Sources>
void CarryPlayerGrappleMomentumOriginalCpu(Sources& sources, bool applyReleaseBoost);

template<class Sources>
void StopPlayerGrappleOriginalCpu(Sources& sources, bool applyReleaseBoost);

template<class Sources>
void FinishPlayerGrappleCooldownOriginalCpu(Sources& sources);

template<class Sources>
bool ShouldPlayerGrapplePullUnitOriginalCpu(Sources& sources, const FootUnit& unit, const ItemDef& grapple);

template<class Sources>
bool RefreshPlayerGrappleUnitAnchorOriginalCpu(Sources& sources);

template<class Sources>
void FacePlayerGrappleDirectionOriginalCpu(Sources& sources, const XMFLOAT3& direction);

template<class Sources>
void ReleasePlayerGrappleOriginalCpu(Sources& sources);

template<class Sources>
void TryUsePlayerGrappleOriginalCpu(Sources& sources);

template<class Sources>
void UpdatePlayerGrappleFiringOriginalCpu(Sources& sources, float dt);

template<class Sources>
void UpdatePlayerGrappleRetractingOriginalCpu(Sources& sources, float dt);

template<class Sources>
void ApplyPlayerGrappleDamageIfNeededOriginalCpu(Sources& sources);

template<class Sources>
bool MovePlayerGrappleTargetTowardPlayerOriginalCpu(Sources& sources, float dt);

template<class Sources>
bool ApplyPlayerGrapplePositionOriginalCpu(Sources& sources,
    const XMFLOAT3& previous,
    const XMFLOAT3& desired,
    XMFLOAT3& velocity);

template<class Sources>
void UpdatePlayerGrappleMovementOriginalCpu(Sources& sources, float dt);
