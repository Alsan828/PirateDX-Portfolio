#pragma once
// Include after original ShipVisualPose. Preserve original default evaluations.
ShipVisualPose CurrentShipVisualPose();
XMMATRIX ShipVisualRotationMatrix(float yaw);
XMFLOAT3 ShipVisualLocalToWorld(const XMFLOAT3&,const XMFLOAT3&,float);
struct ShipVisualPlacementDefaultSourcesCpu
{
    ShipVisualPose Pose() const {return CurrentShipVisualPose();}
    XMMATRIX Rotation(float yaw) const {return ShipVisualRotationMatrix(yaw);}
    float Freeboard() const {return ShipVisualFreeboardOffset();}
    bool BattleActive() const {return IsShipBattleActive();}
    XMFLOAT3 Helm() const {return ShipHelmLocalPosition();}
    XMFLOAT3 LocalToWorld(const XMFLOAT3& p,const XMFLOAT3& o,float yaw) const
    {return ShipVisualLocalToWorld(p,o,yaw);}
};
template<class OriginalState>
ShipVisualPose CurrentShipVisualPoseOriginalCpu(const OriginalState& state)
{
    const float massDamping = 1.0f;
    return {
        state.shipBuoyancyBob,
        state.shipBuoyancyPitch * massDamping,
        state.shipBuoyancyRoll * massDamping};
}

template<class Sources>
XMMATRIX ShipVisualRotationMatrixOriginalCpu(const Sources& sources, float yaw)
{
    const ShipVisualPose pose = sources.Pose();
    return XMMatrixRotationRollPitchYaw(pose.pitch, yaw, -pose.roll);
}

template<class Sources>
XMMATRIX ShipVisualWorldMatrixOriginalCpu(const Sources& sources, const XMFLOAT3& origin, float yaw)
{
    const ShipVisualPose pose = sources.Pose();
    const XMMATRIX rotation = sources.Rotation(yaw);
    const XMMATRIX translation = XMMatrixTranslation(
        origin.x,
        origin.y + pose.bob + sources.Freeboard(),
        origin.z);
    return rotation * translation;
}

// Only meshes and water clipping follow the wreck. Keep the gameplay frame
// stable while the camera and the relic transfer control to the next form.
inline XMMATRIX WreckRenderWorld(XMMATRIX deck)
{
    const float age=PiratePrologue::WreckAge();
    if(age<0.f)return deck;
    const float t=std::clamp(age*.25f,0.f,1.f);
    const float heel=std::clamp(age*.34f,0.f,1.f);
    const float recoil=.16f*std::sin(10.f*age)*std::exp(-3.2f*age);
    const float list=1.32f*heel*heel*(3.f-2.f*heel)+recoil;
    const float drop=1.25f*t+14.f*t*t*t;
    return XMMatrixRotationRollPitchYaw(.35f*t,0.f,list)*deck*XMMatrixTranslation(0,-drop,0);
}

template<class Sources>
XMFLOAT3 ShipVisualLocalToWorldOriginalCpu(const Sources& sources, const XMFLOAT3& local, const XMFLOAT3& origin, float yaw)
{
    const ShipVisualPose pose = sources.Pose();
    const XMMATRIX rotation = sources.Rotation(yaw);
    const XMVECTOR transformed = XMVector3TransformCoord(XMLoadFloat3(&local), rotation);
    XMFLOAT3 offset{};
    XMStoreFloat3(&offset, transformed);
    return {
        origin.x + offset.x,
        origin.y + pose.bob + sources.Freeboard() + offset.y,
        origin.z + offset.z};
}

template<class Sources>
XMFLOAT3 ShipVisualWorldToLocalOriginalCpu(const Sources& sources, const XMFLOAT3& world, const XMFLOAT3& origin, float yaw)
{
    const ShipVisualPose pose = sources.Pose();
    const XMFLOAT3 offset{
        world.x - origin.x,
        world.y - origin.y - pose.bob - sources.Freeboard(),
        world.z - origin.z};
    const XMMATRIX inverse = XMMatrixInverse(
        nullptr,
        XMMatrixRotationRollPitchYaw(pose.pitch, yaw, -pose.roll));
    const XMVECTOR localVector = XMVector3TransformCoord(XMLoadFloat3(&offset), inverse);
    XMFLOAT3 local{};
    XMStoreFloat3(&local, localVector);
    return local;
}

template<class Sources,class OriginalState>
XMFLOAT3 CaptainWorldPositionFromShipLocalOriginalCpu(const Sources& sources,const OriginalState& state)
{
    const XMFLOAT3 local = state.mode == PlayerMode::ShipSteering && !sources.BattleActive()
        ? sources.Helm() : state.captainLocal;
    return sources.LocalToWorld(local,state.shipPosition,state.shipYaw);
}
