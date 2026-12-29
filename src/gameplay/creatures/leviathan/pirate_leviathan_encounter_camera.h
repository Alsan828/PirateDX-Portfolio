#pragma once
#include <algorithm>
#include <cmath>
#include <DirectXMath.h>

// Presentation only. The encounter simulation publishes radians; rendering
// rotates its temporary look/up vectors without feeding back into camera,
// ship support, aim, the ocean query or the fly-camera seed.
namespace PirateColossusTest::EncounterCamera
{
struct Motion { float pitch=0,yaw=0,roll=0; };
inline Motion motion;

inline void Apply(const XMFLOAT3& eye,XMFLOAT3& lookAt,XMFLOAT3& up)
{
    if(motion.pitch==0 && motion.yaw==0 && motion.roll==0)return;
    if(!active || !encounterNpcActive ||
        g_game.scene!=SceneKind::WorldMap || Control::UiModal() ||
        g_game.debugCloudDiagnosticFrozen || PirateControlledCreature::OwnsPlayer() ||
        PirateGraphics::flyCamera.enabled || !g_renderer.hwnd ||
        GetForegroundWindow()!=g_renderer.hwnd)return;
    const bool aboard=g_game.mode==PlayerMode::ShipSteering ||
        (g_game.mode==PlayerMode::DeckWalk && CaptainHasOwnShipDeckSupport());
    if(!aboard)return;
    const auto finite=[](const XMFLOAT3& v) {
        return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);
    };
    if(!finite(eye)||!finite(lookAt)||!finite(up)||!std::isfinite(motion.pitch)||
        !std::isfinite(motion.yaw)||!std::isfinite(motion.roll))return;

    using namespace DirectX;
    const auto eyeVector=XMLoadFloat3(&eye),upVector=XMLoadFloat3(&up);
    const auto delta=XMLoadFloat3(&lookAt)-eyeVector;
    const float distance=XMVectorGetX(XMVector3Length(delta));
    if(!std::isfinite(distance)||distance<.001f)return;
    const auto forward=delta/distance;
    const auto cross=XMVector3Cross(upVector,forward);
    const float rightLength=XMVectorGetX(XMVector3Length(cross));
    if(!std::isfinite(rightLength)||rightLength<.001f)return;
    const auto right=cross/rightLength;
    const auto localUp=XMVector3Normalize(XMVector3Cross(forward,right));
    const float aim=std::isfinite(g_game.playerRangedAimBlend)?
        std::clamp(g_game.playerRangedAimBlend,0.0f,1.0f):1.0f;
    const float gain=(g_game.firstPerson?.55f:1.0f)*(1-.70f*aim);
    // Last-resort bounds protect the presentation consumer from invalid
    // event accumulation. Positive pitch follows ordinary camera pitch (up).
    const float yaw=std::clamp(motion.yaw,-.12f,.12f)*gain;
    const float pitch=std::clamp(motion.pitch,-.12f,.12f)*gain;
    const float roll=std::clamp(motion.roll,-.12f,.12f)*gain;
    const auto yawRotation=XMMatrixRotationAxis(localUp,yaw);
    const auto yawRight=XMVector3TransformNormal(right,yawRotation);
    const auto yawPitch=yawRotation*XMMatrixRotationAxis(yawRight,-pitch);
    const auto pitchedForward=XMVector3TransformNormal(forward,yawPitch);
    const auto rotation=yawPitch*XMMatrixRotationAxis(pitchedForward,roll);
    XMFLOAT3 nextLookAt,nextUp;
    XMStoreFloat3(&nextLookAt,eyeVector+XMVector3TransformNormal(forward,rotation)*distance);
    XMStoreFloat3(&nextUp,XMVector3TransformNormal(upVector,rotation));
    if(!finite(nextLookAt)||!finite(nextUp))return;
    lookAt=nextLookAt;up=nextUp;
}
}
