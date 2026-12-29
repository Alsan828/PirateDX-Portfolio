#pragma once

// Shared CPU-only first-person hit-feedback camera adjustment. The view and
// projection still belong to their active render pass; this only resolves the
// exact up vector and FOV used by both DX11 and the native world snapshot.
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

namespace PirateRender
{
struct GameplayCameraFeedbackInputs
{
    DirectX::XMFLOAT3 up{};
    float yaw = 0.0f;
    float fovDegrees = 0.0f;
    bool firstPerson = false;
    float timer = 0.0f;
    float duration = 0.0f;
    float strength = 0.0f;
    float side = 0.0f;
    bool ranged = false;
};

struct GameplayCameraFeedbackFrame
{
    DirectX::XMFLOAT3 up{};
    float fovDegrees = 0.0f;
};

struct GameplayMainCameraMatricesFrame
{
    DirectX::XMMATRIX view{},projection{};
};

inline GameplayMainCameraMatricesFrame ResolveGameplayMainCameraMatricesFrame(
    const DirectX::XMFLOAT3& eye,const DirectX::XMFLOAT3& lookAt,
    const DirectX::XMFLOAT3& up,float fovDegrees,float aspect) noexcept
{
    // Original ordinary DX11 camera: keep the hard clip behind the island
    // dissolve edge. Labs, editor and reflections retain their own providers.
    return {DirectX::XMMatrixLookAtLH(DirectX::XMLoadFloat3(&eye),DirectX::XMLoadFloat3(&lookAt),DirectX::XMLoadFloat3(&up)),
        DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(fovDegrees),aspect,0.18f,760.0f)};
}

inline GameplayCameraFeedbackFrame ResolveGameplayCameraFeedbackFrame(
    const GameplayCameraFeedbackInputs& input) noexcept
{
    GameplayCameraFeedbackFrame frame{input.up, input.fovDegrees};
    if (input.firstPerson && input.timer > 0.0f && input.duration > 0.001f)
    {
        const float life = std::clamp(input.timer / input.duration, 0.0f, 1.0f);
        const float strength = std::clamp(input.strength, 0.0f, 1.0f);
        const float envelope = life * life;
        const float roll = -input.side *
            (0.012f + strength * 0.035f) * envelope;
        const float cosine = std::cos(roll);
        const float sine = std::sin(roll);
        const DirectX::XMFLOAT3 cameraRight{
            std::cos(input.yaw), 0.0f, -std::sin(input.yaw)};
        frame.up = {
            frame.up.x * cosine + cameraRight.x * sine,
            frame.up.y * cosine + cameraRight.y * sine,
            frame.up.z * cosine + cameraRight.z * sine};
        frame.fovDegrees += envelope *
            (input.ranged ? 0.9f + strength * 1.2f
                          : 1.2f + strength * 1.7f);
    }
    return frame;
}
} // namespace PirateRender
