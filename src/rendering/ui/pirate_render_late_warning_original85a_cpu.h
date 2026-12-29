#pragma once
#include "pirate_render_shop_hud_original_cpu.h"
#include <DirectXMath.h>
namespace PirateRender
{
// Complete three original bodies, mechanically host-bound, no new visibility/AI/math.
template<class Game,class Draw>
inline void ProduceOriginalCameraOcclusionHint85aCpu(Game& game,Draw& draw)
{
    const auto& state=game.CurrentState();
    if (!state.cameraHintVisible)
    {
        return;
    }

    const float pulse = 0.5f + 0.5f * std::sin(state.timeSeconds * 7.0f);
    const float x = std::clamp(state.cameraHintX, 0.080f, 0.920f);
    const float y = std::clamp(state.cameraHintY - 0.070f - state.cameraOcclusionAmount * 0.030f, 0.110f, 0.840f);
    const float width = 0.096f;
    const float height = 0.036f;
    draw.DrawAdventureFrame(
        x - width * 0.5f,
        y - height * 0.5f,
        width,
        height,
        OriginalShopPaletteCpu::Dark,
        OriginalShopPaletteCpu::BrassDim,
        false);
    draw.DrawHudQuad(OriginalShopPaletteCpu::Gold, x - 0.006f, y + 0.020f, 0.012f, 0.012f);
    draw.DrawHudQuad(OriginalShopPaletteCpu::Crew, x - 0.004f, y + 0.022f, 0.008f, 0.008f);
    draw.DrawHudQuad(OriginalShopPaletteCpu::KeyActive, x - 0.002f, y + 0.034f, 0.004f, 0.015f + pulse * 0.006f);
    draw.DrawHudText(x - 0.033f, y - 0.009f, "CAPTAIN", 0.00128f, OriginalShopPaletteCpu::Gold);
}

template<class Game,class Draw>
inline void ProduceOriginalOffscreenAttackWarning85aCpu(Game& game,Draw& draw)
{
    const auto& state=game.CurrentState();
    if (!state.offscreenAttackWarningVisible || !game.IsWalkMode() || state.inventoryOpen || state.pauseMenuOpen || state.shopOpen)
    {
        return;
    }
    const float angle = state.offscreenAttackWarningAngle;
    const float sideX = std::sin(angle);
    const float forwardY = -std::cos(angle);
    const float extentX = 0.405f;
    const float extentY = 0.335f;
    const float scale = std::max(std::abs(sideX) / extentX, std::abs(forwardY) / extentY);
    const float x = 0.5f + sideX / std::max(scale, 0.001f);
    const float y = 0.5f + forwardY / std::max(scale, 0.001f);
    const float pulse = 0.5f + 0.5f * std::sin(state.combatFeedbackClock * (15.0f + state.offscreenAttackWarningUrgency * 12.0f));
    const float size = 0.026f + state.offscreenAttackWarningUrgency * 0.012f + pulse * 0.004f;
    draw.DrawHudQuadRotated(
        state.offscreenAttackWarningUnblockable ? OriginalShopPaletteCpu::Enemy : OriginalShopPaletteCpu::Gold,
        x,
        y,
        size,
        size * 1.55f,
        -angle);
    draw.DrawHudQuadRotated(OriginalShopPaletteCpu::Dark, x, y, size * 0.45f, size * 0.82f, -angle);
    if (state.offscreenAttackWarningUnblockable)
    {
        draw.DrawHudText(x - 0.006f, y - 0.014f, "!", 0.0030f, OriginalShopPaletteCpu::Reload);
    }
}

template<class Game>
inline void UpdateOriginalCameraOcclusionHint85aCpu(Game& game,const DirectX::XMMATRIX& view,const DirectX::XMMATRIX& projection,bool editorView,bool worldMapView)
{
    using namespace DirectX;
    auto& state=game.CurrentState();
    state.cameraHintVisible = false;
    if (editorView || worldMapView || !game.IsWalkMode() || state.firstPerson || !state.cameraOccluded)
    {
        return;
    }

    const typename Game::ViewportType presentationViewport = game.MakePresentationViewport();
    const float scaleX = presentationViewport.Width / static_cast<float>(game.RenderWidth());
    const float scaleY = presentationViewport.Height / static_cast<float>(game.RenderHeight());
    const float windowWidth = static_cast<float>(std::max<std::uint32_t>(game.WindowWidth(), 1));
    const float windowHeight = static_cast<float>(std::max<std::uint32_t>(game.WindowHeight(), 1));

    XMFLOAT3 target = game.CaptainVisualBasePosition();
    target.y += game.CaptainEyeHeight() + 0.34f;
    const XMVECTOR projected = XMVector3Project(
        XMLoadFloat3(&target),
        0.0f,
        0.0f,
        static_cast<float>(game.RenderWidth()),
        static_cast<float>(game.RenderHeight()),
        0.0f,
        1.0f,
        projection,
        view,
        XMMatrixIdentity());
    XMFLOAT3 screen{};
    XMStoreFloat3(&screen, projected);
    if (screen.z < 0.0f || screen.z > 1.0f)
    {
        return;
    }

    state.cameraHintX = std::clamp((presentationViewport.TopLeftX + screen.x * scaleX) / windowWidth, 0.06f, 0.94f);
    state.cameraHintY = std::clamp((presentationViewport.TopLeftY + screen.y * scaleY) / windowHeight, 0.08f, 0.92f);
    state.cameraHintVisible = true;
}
}
