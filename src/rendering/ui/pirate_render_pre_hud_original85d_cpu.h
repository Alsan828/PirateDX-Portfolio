#pragma once
#include "pirate_render_shop_hud_original_cpu.h"
#include "rendering/scene/pirate_render_curved_frustum_cpu.h"
#include <DirectXMath.h>
#include <algorithm>
namespace PirateRender
{
// Original pre-HUD selection, layout and gameplay rules. World anchors
// follow the same-frame visual curvature before their existing projection.
template<class Game,class Draw>
inline void ProduceOriginalDamageNumbers85dCpu(Game& game,Draw& draw,const DirectX::XMMATRIX& view,const DirectX::XMMATRIX& projection,
    const CurvedFrustumInputsCpu& curvature)
{
    using namespace DirectX;
    const auto& state=game.CurrentState();
    using DamageNumber=typename Game::DamageNumberType;
    if (game.IsNavalHudHidden()) return;
    if (state.damageNumbers.empty())
    {
        return;
    }

    const typename Game::ViewportType presentationViewport = game.MakePresentationViewport();
    const float scaleX = presentationViewport.Width / static_cast<float>(game.RenderWidth());
    const float scaleY = presentationViewport.Height / static_cast<float>(game.RenderHeight());
    const float windowWidth = static_cast<float>(std::max<std::uint32_t>(game.WindowWidth(), 1));
    const float windowHeight = static_cast<float>(std::max<std::uint32_t>(game.WindowHeight(), 1));

    for (const DamageNumber& number : state.damageNumbers)
    {
        const XMFLOAT3 renderPosition = CurvedWorldRenderPointCpu(curvature, number.shipLocal
            ? game.ShipVisualLocalToWorld(number.position, state.shipPosition, state.shipYaw)
            : number.position);
        const XMVECTOR projected = XMVector3Project(
            XMLoadFloat3(&renderPosition),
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
        if (screen.z < 0.0f || screen.z > 1.0f || screen.x < -40.0f || screen.x > static_cast<float>(game.RenderWidth()) + 40.0f || screen.y < -40.0f || screen.y > static_cast<float>(game.RenderHeight()) + 40.0f)
        {
            continue;
        }

        char text[16]{};
        std::snprintf(text, sizeof(text), "%d", number.amount);
        const float t = Clamp01(number.age / std::max(number.duration, 0.001f));
        const float wobble = std::sin((number.age + static_cast<float>(number.amount) * 0.13f) * 18.0f) * (1.0f - t) * 5.0f;
        const float textScale = number.critical ? 0.0056f : 0.0040f;
        const float shadowX = number.critical ? 0.0020f : 0.0016f;
        const float shadowY = number.critical ? 0.0030f : 0.0024f;
        const float finalX = presentationViewport.TopLeftX + (screen.x + wobble) * scaleX;
        const float finalY = presentationViewport.TopLeftY + (screen.y - 10.0f - t * 34.0f) * scaleY;
        const float hudX = finalX / windowWidth;
        const float hudY = finalY / windowHeight;
        draw.DrawHudText(hudX + shadowX, hudY + shadowY, text, textScale, OriginalShopPaletteCpu::Dark);
        draw.DrawHudText(hudX, hudY, text, textScale, number.hostile ? OriginalShopPaletteCpu::Gold : OriginalShopPaletteCpu::Enemy);
    }
}

template<class Game,class Draw>
inline void ProduceOriginalEnemyCombatBars85dCpu(Game& game,Draw& draw,const DirectX::XMMATRIX& view,const DirectX::XMMATRIX& projection,
    const CurvedFrustumInputsCpu& curvature)
{
    using namespace DirectX;
    const auto& state=game.CurrentState();
    using FootUnit=typename Game::FootUnitType;
    using FootUnitKind=typename Game::FootUnitKindType;
    using SideQuestStatus=typename Game::SideQuestStatusType;
    if (game.IsNavalHudHidden()) return;
    if (!game.IsWalkMode() || state.inventoryOpen || state.pauseMenuOpen || state.shopOpen ||
        state.lootContainerOpen || state.saveMenuOpen || state.narrative.open)
    {
        return;
    }

    const typename Game::ViewportType viewport = game.MakePresentationViewport();
    const float scaleX = viewport.Width / static_cast<float>(game.RenderWidth());
    const float scaleY = viewport.Height / static_cast<float>(game.RenderHeight());
    const float windowWidth = static_cast<float>(std::max<std::uint32_t>(game.WindowWidth(), 1));
    const float windowHeight = static_cast<float>(std::max<std::uint32_t>(game.WindowHeight(), 1));

    constexpr float kMaximumDisplayDistance = 14.0f;
    constexpr float kAutomaticEngagementDistance = 6.5f;
    constexpr float kBarWidth = 0.064f;
    constexpr float kHealthHeight = 0.0075f;
    constexpr float kPostureHeight = 0.0045f;

    const auto standingVisualHeight = [&game](const FootUnit& unit)
    {
        if (unit.kind == FootUnitKind::Crab) return 0.58f;
        if (unit.kind == FootUnitKind::Seabird) return 1.02f;
        if (game.IsMonsterKind(unit.kind))
            return std::max(1.05f, game.MonsterProfile(unit.kind).renderScale * 2.35f);
        if (unit.kind == FootUnitKind::PirateBrute) return 1.48f;
        if (unit.kind == FootUnitKind::PirateRaider) return 1.20f;
        if (unit.kind == FootUnitKind::PirateSaboteur) return 1.38f;
        return 1.30f;
    };

    for (const FootUnit& unit : state.footUnits)
    {
        if (!game.IsHostileToCrew(unit) || game.IsLargeMonsterKind(unit.kind) ||
            unit.kind == FootUnitKind::TrainingDummy)
        {
            continue;
        }

        const float distance = game.Length2D(state.captainPosition, unit.position);
        const bool hasTakenDamage = unit.health < unit.maxHealth;
        const bool hasCombatTarget = unit.specialTarget != -1;
        const bool isActing = unit.windupTimer > 0.0f || unit.specialState != 0 || unit.meleeAnim > 0.0f;
        if (distance > kMaximumDisplayDistance ||
            (!hasTakenDamage && !hasCombatTarget && !isActing && distance > kAutomaticEngagementDistance))
        {
            continue;
        }

        // Keep the bar above the silhouette at every distance. Close enemies
        // are handled by the screen-edge clamp below only after their head
        // anchor has actually left the viewport; lowering the world anchor
        // early makes the bar cover the enemy's upper body.
        const float meleeProximity = SmoothStep01(Clamp01((3.40f - distance) / 2.50f));
        const float unitHeight = standingVisualHeight(unit);
        const float anchorHeight = unitHeight * 1.04f;
        XMFLOAT3 labelPosition = unit.position;
        labelPosition.y += anchorHeight + game.FootUnitPostureBreakGroundOffset(
            unit,
            unit.kind == FootUnitKind::PirateBrute ? 0.57f : 0.48f);

        labelPosition = CurvedWorldRenderPointCpu(curvature, labelPosition);
        XMVECTOR projected = XMVector3Project(
            XMLoadFloat3(&labelPosition),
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
        const auto validProjection = [](const XMFLOAT3& point)
        {
            return std::isfinite(point.x) && std::isfinite(point.y) &&
                std::isfinite(point.z) && point.z >= 0.0f && point.z <= 1.0f;
        };
        if (meleeProximity > 0.0f && !validProjection(screen))
        {
            // At point-blank range the head can cross the camera near plane
            // while the enemy's torso is still plainly visible.  Project an
            // upper-torso fallback so the HUD does not disappear exactly when
            // melee information matters most.
            XMFLOAT3 closeFallback = unit.position;
            closeFallback.y += unitHeight * 0.66f +
                game.FootUnitPostureBreakGroundOffset(
                    unit,
                    unit.kind == FootUnitKind::PirateBrute ? 0.57f : 0.48f);
            closeFallback = CurvedWorldRenderPointCpu(curvature, closeFallback);
            projected = XMVector3Project(
                XMLoadFloat3(&closeFallback),
                0.0f,
                0.0f,
                static_cast<float>(game.RenderWidth()),
                static_cast<float>(game.RenderHeight()),
                0.0f,
                1.0f,
                projection,
                view,
                XMMatrixIdentity());
            XMStoreFloat3(&screen, projected);
        }
        if (!validProjection(screen) ||
            (meleeProximity <= 0.0f &&
                (screen.x < 0.0f || screen.x > game.RenderWidth() ||
                    screen.y < 0.0f || screen.y > game.RenderHeight())))
        {
            continue;
        }

        float centerX = (viewport.TopLeftX + screen.x * scaleX) / windowWidth;
        float top = (viewport.TopLeftY + screen.y * scaleY) / windowHeight;
        if (meleeProximity > 0.0f)
        {
            // Combat bars render before the main HUD.  A plain viewport clamp
            // therefore places a close enemy's bar underneath the arena banner
            // or objective panel, making it look as if the bar disappeared.
            // Reserve those occupied screen regions before clamping.
            float safeTopRatio = 0.060f;
            if (state.actionTestArena && centerX >= 0.305f && centerX <= 0.695f)
            {
                safeTopRatio = 0.132f;
            }
            const int trackedQuest = state.questBoard.trackedSideQuest;
            const bool trackedQuestVisible =
                trackedQuest >= 0 && trackedQuest < Game::kSideQuestCount &&
                (state.questBoard.sideQuests[static_cast<size_t>(trackedQuest)].status ==
                    SideQuestStatus::Active ||
                    state.questBoard.sideQuests[static_cast<size_t>(trackedQuest)].status ==
                    SideQuestStatus::ReadyToTurnIn);
            if (trackedQuestVisible && centerX >= 0.685f)
            {
                safeTopRatio = std::max(safeTopRatio, 0.184f);
            }
            const float safeTop =
                (viewport.TopLeftY + viewport.Height * safeTopRatio) /
                windowHeight;
            const float safeBottom = (viewport.TopLeftY + viewport.Height * 0.82f) / windowHeight;
            top = std::clamp(top, safeTop, safeBottom);
            const float safeLeft =
                (viewport.TopLeftX + viewport.Width * 0.042f) / windowWidth;
            const float safeRight =
                (viewport.TopLeftX + viewport.Width * 0.958f) / windowWidth;
            centerX = std::clamp(centerX, safeLeft, safeRight);
        }
        const float barWidth = kBarWidth * (1.0f + meleeProximity * 0.18f);
        const float healthHeight = kHealthHeight * (1.0f + meleeProximity * 0.16f);
        const float postureHeight = kPostureHeight * (1.0f + meleeProximity * 0.12f);
        const float left = centerX - barWidth * 0.5f;
        const float healthRatio = static_cast<float>(std::max(unit.health, 0)) /
            static_cast<float>(std::max(unit.maxHealth, 1));
        const float maxPosture = unit.maxPosture > 0.0f ? unit.maxPosture : game.FootUnitPostureCapacity(unit);
        const float posture = unit.posture >= 0.0f ? unit.posture : maxPosture;

        draw.DrawHudBar(OriginalShopPaletteCpu::Enemy, left, top, barWidth, healthHeight, healthRatio);
        if (maxPosture > 0.0f)
        {
            draw.DrawHudBar(
                OriginalShopPaletteCpu::Gold,
                left,
                top + healthHeight + 0.0020f,
                barWidth,
                postureHeight,
                posture / maxPosture);
        }
        if (unit.staggerTimer > 0.0f && unit.executionAvailable)
        {
            draw.DrawHudText(
                centerX - 0.026f,
                top - 0.017f,
                "EXECUTE",
                0.00082f * (1.0f + meleeProximity * 0.10f),
                OriginalShopPaletteCpu::Gold);
        }
    }
}

// Full original DrawHudBar body; inherited DebugHud filtering remains in
// the real Draw host, not a selected/quadratic replacement.
template<class Draw>
inline void ProduceOriginalPreHudBar85dCpu(Draw& draw,OriginalShopPaletteCpu fillMesh,float left,float top,float width,float height,float value)
{
    draw.DrawHudQuad(OriginalShopPaletteCpu::Dark, left, top, width, height);
    const float fill = std::clamp(value, 0.0f, 1.0f);
    if (fill > 0.001f)
    {
        draw.DrawHudQuad(fillMesh, left, top, width * fill, height);
    }
}
}
