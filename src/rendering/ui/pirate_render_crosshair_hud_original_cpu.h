#pragma once

#include "pirate_render_passive_hud_original_cpu.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
enum class OriginalCrosshairPaletteCpu : std::uint8_t { Dark, Gold, Crew, Reload, Enemy };
inline DirectX::XMFLOAT4 OriginalCrosshairColorCpu(OriginalCrosshairPaletteCpu palette,bool unicode)
{
    switch(palette)
    {
    case OriginalCrosshairPaletteCpu::Dark:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Dark,unicode);
    case OriginalCrosshairPaletteCpu::Gold:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Gold,unicode);
    case OriginalCrosshairPaletteCpu::Crew:return unicode?DirectX::XMFLOAT4{.26f,.76f,.94f,1}:DirectX::XMFLOAT4{.24f,.60f,.78f,1};
    case OriginalCrosshairPaletteCpu::Reload:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Reload,unicode);
    case OriginalCrosshairPaletteCpu::Enemy:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Enemy,unicode);
    }
    throw std::runtime_error("Original crosshair palette is invalid.");
}

// Literal original full producer, including real ranged/melee query functions.
// The type aliases are the game's actual types, not a reticle gameplay mirror.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalCrosshairHudCpu(GameFunctions& game,DrawSink& draw,bool cannonActive=false)
{
    using PlayerMeleeReachCue=typename GameFunctions::MeleeReachCue;
    using RangedWeaponFamily=typename GameFunctions::RangedFamilyType;
    const auto& state=game.CurrentState();
    if (cannonActive || (!game.IsWalkMode()) || (state.inventoryOpen) || (state.pauseMenuOpen) || (state.shopOpen) || (state.saveMenuOpen))
    {
        return;
    }

    const float cx = 0.500f;
    const float cy = 0.500f;
    const bool rangedHeld = game.HasPlayerRanged();
    const bool bowHeld = rangedHeld &&
        game.RangedFamily(game.Item(state.playerEquipment.ranged)) == RangedWeaponFamily::Bow;
    const bool grappleReady = game.HasPlayerGrapple() && state.playerGrappleCooldown <= 0.05f;
    const bool showMeleeReach = state.firstPerson && !rangedHeld && !grappleReady;
    const PlayerMeleeReachCue meleeReach = showMeleeReach
        ? game.QueryFirstPersonMeleeReachCue()
        : PlayerMeleeReachCue{};
    const bool meleeTargeted = meleeReach.targetIndex >= 0;
    const OriginalCrosshairPaletteCpu& color = rangedHeld
        ? OriginalCrosshairPaletteCpu::Gold
        : (grappleReady
            ? OriginalCrosshairPaletteCpu::Crew
            : (meleeReach.inReach
                ? OriginalCrosshairPaletteCpu::Enemy
                : (meleeTargeted ? OriginalCrosshairPaletteCpu::Gold : OriginalCrosshairPaletteCpu::Reload)));
    const float shotPulse = game.Clamp01(state.playerRangedAnim / 0.28f);
    const float meleeReachPulse = meleeReach.inReach
        ? (0.5f + std::sin(state.timeSeconds * 8.0f) * 0.5f)
        : 0.0f;
    const float radiusY = (rangedHeld
        ? game.PlayerRangedCrosshairRadius()
        : (grappleReady
            ? 0.020f
            : (meleeReach.inReach ? 0.0125f - meleeReachPulse * 0.0010f : 0.016f))) +
        shotPulse * 0.010f;
    const float radiusX = draw.HudXFromY(radiusY);
    const float thicknessY = rangedHeld ? (0.0022f - state.playerRangedAimBlend * 0.0005f) : 0.0020f;
    const float thicknessX = draw.HudXFromY(thicknessY);
    const float gapY = std::max(0.007f, radiusY * 0.34f);
    const float gapX = draw.HudXFromY(gapY);
    const float armY = std::max(0.010f, radiusY * 0.54f);
    const float armX = draw.HudXFromY(armY);

    const auto drawLine = [&](const OriginalCrosshairPaletteCpu& mesh, float left, float top, float width, float height)
    {
        draw.Quad(mesh, left, top, width, height);
    };
    const auto drawOutlinedLine = [&](float left, float top, float width, float height)
    {
        const float outlineY = 0.0016f;
        const float outlineX = draw.HudXFromY(outlineY);
        draw.Quad(OriginalCrosshairPaletteCpu::Dark, left - outlineX, top - outlineY, width + outlineX * 2.0f, height + outlineY * 2.0f);
        draw.Quad(color, left, top, width, height);
    };

    if (bowHeld)
    {
        // Hanzo-style bow reticle: the upper wings contract as the draw reaches
        // full power, while the two lower rows remain as arrow-drop references.
        const float charge = state.playerBowCharging ? game.Clamp01(state.playerBowCharge) : 0.0f;
        const float chargeGapY = 0.026f + (0.0065f - 0.026f) * charge;
        const float chargeGapX = draw.HudXFromY(chargeGapY);
        const float upperArmY = 0.022f;
        const float upperArmX = draw.HudXFromY(upperArmY);
        const float bowThicknessY = 0.0022f;
        const float bowDotY = 0.0032f;
        const float bowDotX = draw.HudXFromY(bowDotY);

        drawLine(OriginalCrosshairPaletteCpu::Dark, cx - draw.HudXFromY(0.0032f), cy - 0.0032f, draw.HudXFromY(0.0064f), 0.0064f);
        drawLine(color, cx - bowDotX * 0.5f, cy - bowDotY * 0.5f, bowDotX, bowDotY);
        drawOutlinedLine(cx - chargeGapX - upperArmX, cy - bowThicknessY * 0.5f, upperArmX, bowThicknessY);
        drawOutlinedLine(cx + chargeGapX, cy - bowThicknessY * 0.5f, upperArmX, bowThicknessY);

        const float middleWidthX = draw.HudXFromY(0.033f);
        const float lowerWidthX = draw.HudXFromY(0.021f);
        drawOutlinedLine(cx - middleWidthX * 0.5f, cy + 0.018f, middleWidthX, bowThicknessY);
        drawOutlinedLine(cx - lowerWidthX * 0.5f, cy + 0.034f, lowerWidthX, bowThicknessY);
    }
    else
    {
        const float dotY = 0.0034f;
        const float dotX = draw.HudXFromY(dotY);
        drawLine(OriginalCrosshairPaletteCpu::Dark, cx - draw.HudXFromY(0.0032f), cy - 0.0032f, draw.HudXFromY(0.0064f), 0.0064f);
        drawLine(color, cx - dotX * 0.5f, cy - dotY * 0.5f, dotX, dotY);
        drawOutlinedLine(cx - gapX - armX, cy - thicknessY * 0.5f, armX, thicknessY);
        drawOutlinedLine(cx + gapX, cy - thicknessY * 0.5f, armX, thicknessY);
        drawOutlinedLine(cx - thicknessX * 0.5f, cy - gapY - armY, thicknessX, armY);
        drawOutlinedLine(cx - thicknessX * 0.5f, cy + gapY, thicknessX, armY);
    }

    if (meleeTargeted)
    {
        const char* reachText = meleeReach.inReach ? "IN REACH" : "CLOSE IN";
        const float textLeft = meleeReach.inReach ? cx - 0.035f : cx - 0.034f;
        draw.Text(textLeft, cy + 0.041f, reachText, 0.00094f, color);

        if (meleeReach.inReach)
        {
            const float cornerY = 0.024f + meleeReachPulse * 0.0015f;
            const float cornerX = draw.HudXFromY(cornerY);
            const float tickY = 0.0045f;
            const float tickX = draw.HudXFromY(tickY);
            drawOutlinedLine(cx - cornerX, cy - cornerY, tickX, thicknessY);
            drawOutlinedLine(cx + cornerX - tickX, cy - cornerY, tickX, thicknessY);
            drawOutlinedLine(cx - cornerX, cy + cornerY, tickX, thicknessY);
            drawOutlinedLine(cx + cornerX - tickX, cy + cornerY, tickX, thicknessY);
        }
    }

    if (state.playerParryCounterWindowTimer > 0.0f)
    {
        const float pulse = 0.78f + std::sin(state.timeSeconds * 22.0f) * 0.22f;
        const float promptWidth = 0.154f;
        draw.Frame(OriginalCrosshairPaletteCpu::Dark, OriginalCrosshairPaletteCpu::Gold, cx - promptWidth * 0.5f, cy + 0.060f, promptWidth, 0.038f, 0.0020f);
        draw.Quad(OriginalCrosshairPaletteCpu::Gold, cx - promptWidth * 0.5f, cy + 0.094f, promptWidth * game.Clamp01(state.playerParryCounterWindowTimer / 0.55f), 0.004f, pulse);
        draw.Text(cx - 0.060f, cy + 0.071f, "LMB RIPOSTE", 0.00155f, OriginalCrosshairPaletteCpu::Gold);
    }

    if (rangedHeld)
    {
        const float tickY = 0.0020f;
        const float tickX = draw.HudXFromY(tickY);
        const float longY = 0.0080f;
        const float longX = draw.HudXFromY(longY);
        const auto drawTick = [&](float left, float top, float width, float height)
        {
            const float outlineY = 0.0012f;
            const float outlineX = draw.HudXFromY(outlineY);
            draw.Quad(OriginalCrosshairPaletteCpu::Dark, left - outlineX, top - outlineY, width + outlineX * 2.0f, height + outlineY * 2.0f);
            draw.Quad(OriginalCrosshairPaletteCpu::Reload, left, top, width, height);
        };
        if (!bowHeld)
        {
            drawTick(cx - longX * 0.5f, cy - radiusY, longX, tickY);
            drawTick(cx - longX * 0.5f, cy + radiusY - tickY, longX, tickY);
            drawTick(cx - radiusX, cy - longY * 0.5f, tickX, longY);
            drawTick(cx + radiusX - tickX, cy - longY * 0.5f, tickX, longY);
        }

        if (state.playerReload > 0.0f)
        {
            const float progress = game.PlayerRangedReloadProgress();
            const float barWidth = draw.HudXFromY(0.070f);
            const float barHeight = 0.0050f;
            const float barLeft = cx - barWidth * 0.5f;
            const float barTop = cy + radiusY + 0.026f;
            draw.Quad(OriginalCrosshairPaletteCpu::Dark, barLeft - draw.HudXFromY(0.0020f), barTop - 0.0020f, barWidth + draw.HudXFromY(0.0040f), barHeight + 0.0040f);
            draw.Quad(OriginalCrosshairPaletteCpu::Reload, barLeft, barTop, barWidth, barHeight);
            draw.Quad(OriginalCrosshairPaletteCpu::Gold, barLeft, barTop, barWidth * progress, barHeight);
            draw.Text(cx - draw.HudXFromY(0.026f), barTop + 0.010f, "RELOAD", 0.00115f, OriginalCrosshairPaletteCpu::Reload);
        }
        else if (state.playerRangedAiming)
        {
            const bool bow = game.RangedFamily(game.Item(state.playerEquipment.ranged)) == RangedWeaponFamily::Bow;
            const bool hasAmmo = bow ? game.PlayerArrowCount() > 0 : game.PlayerAmmoCount() > 0;
            draw.Text(cx - draw.HudXFromY(0.020f), cy + radiusY + 0.023f, bow && state.playerBowCharging ? (state.playerBowExplosiveCharging ? "EXPLOSIVE" : "DRAW") : (hasAmmo ? "READY" : "EMPTY"), 0.00112f, state.playerBowExplosiveCharging ? OriginalCrosshairPaletteCpu::Enemy : (hasAmmo ? OriginalCrosshairPaletteCpu::Gold : OriginalCrosshairPaletteCpu::Enemy));
        }
    }
}

struct OriginalCrosshairHudFrameCpu
{
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    std::vector<OriginalPassiveHudDrawCpu> draws;
};
inline std::uint64_t OriginalCrosshairHudSignatureCpu(const OriginalCrosshairHudFrameCpu& frame)
{
    // Covers the complete original mutually exclusive bow/gun/melee paths and
    // additional riposte/reload/aim ink. Zero-width original progress quads are
    // retained as actual degenerate draws rather than removing a producer edge.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.draws.size()>64||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original crosshair HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.textScale);value(frame.typographyScale);
    value(frame.language);value(frame.typography);value(frame.draws.size());
    for(const auto& draw:frame.draws)
    {
        const bool quad=draw.kind==OriginalPassiveHudDrawCpu::Kind::Quad;
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<0||
            !std::isfinite(draw.height)||draw.height<0||(!quad&&(draw.width<=0||draw.height<=0))||
            !std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||!std::isfinite(draw.color.x)||
            !std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w))
            throw std::runtime_error("Original crosshair HUD draw is invalid.");
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original crosshair HUD lost its actual GDI ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original crosshair HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if(draw.ink||!draw.localized.empty()||(!quad&&draw.kind!=OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original crosshair HUD graphics kind is invalid.");
    }
    return hash;
}
}
