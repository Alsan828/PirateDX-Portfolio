#pragma once

#include "pirate_render_passive_hud_original_cpu.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
// Original DrawPlayerDangerOverlay body. The adapter exposes the actual current
// GameState by const reference only for this synchronous call; no state is
// retained, copied, sanitized, or forced to a walk mode by either backend.
template<class GameFunctions, class DrawSink>
inline void ProduceOriginalPlayerDangerHudCpu(GameFunctions& game, DrawSink& draw)
{
    if (!game.IsWalkMode()) return;
    const auto& state = game.CurrentState();

    if (state.playerDamageFeedbackTimer > 0.0f &&
        state.playerDamageFeedbackDuration > 0.001f)
    {
        const float life = game.Clamp01(
            state.playerDamageFeedbackTimer /
            state.playerDamageFeedbackDuration);
        const float strength = game.Clamp01(state.playerDamageFeedbackStrength);
        const float afterglow = life * life;
        const float initialFlash = game.Clamp01((life - 0.72f) / 0.28f);
        const float redWashAlpha = (0.020f + strength * 0.042f) * afterglow;
        const float whiteFlashAlpha = (0.012f + strength * 0.040f) * initialFlash;
        draw.Quad(PassiveHudPaletteCpu::Enemy, 0.0f, 0.0f, 1.0f, 1.0f, redWashAlpha);
        draw.Quad(PassiveHudPaletteCpu::Reload, 0.0f, 0.0f, 1.0f, 1.0f, whiteFlashAlpha);

        float frontWeight = std::max(0.0f, state.playerDamageFeedbackFront);
        float backWeight = std::max(0.0f, -state.playerDamageFeedbackFront);
        float rightWeight = std::max(0.0f, state.playerDamageFeedbackSide);
        float leftWeight = std::max(0.0f, -state.playerDamageFeedbackSide);
        if (frontWeight + backWeight + rightWeight + leftWeight < 0.20f)
        {
            frontWeight = backWeight = rightWeight = leftWeight = 0.45f;
        }
        const float directionalAlpha = (0.10f + strength * 0.18f) * afterglow;
        const float thickness[3]{0.024f, 0.052f, 0.090f};
        const float layerAlpha[3]{0.68f, 0.30f, 0.10f};
        for (size_t layer = 0; layer < 3; ++layer)
        {
            const float size = thickness[layer];
            const float alpha = directionalAlpha * layerAlpha[layer];
            if (frontWeight > 0.01f)
            {
                draw.Quad(PassiveHudPaletteCpu::Enemy, 0.08f, 0.0f, 0.84f, size, alpha * frontWeight);
            }
            if (backWeight > 0.01f)
            {
                draw.Quad(PassiveHudPaletteCpu::Enemy, 0.08f, 1.0f - size, 0.84f, size, alpha * backWeight);
            }
            if (leftWeight > 0.01f)
            {
                draw.Quad(PassiveHudPaletteCpu::Enemy, 0.0f, 0.08f, size, 0.84f, alpha * leftWeight);
            }
            if (rightWeight > 0.01f)
            {
                draw.Quad(PassiveHudPaletteCpu::Enemy, 1.0f - size, 0.08f, size, 0.84f, alpha * rightWeight);
            }
        }
    }

    const float health = game.Clamp01(static_cast<float>(state.playerHealth) / std::max(1.0f, static_cast<float>(state.playerMaxHealth)));
    if (state.playerHealth > 0 && health < 0.34f)
    {
        const float danger = game.Clamp01((0.34f - health) / 0.34f);
        const float pulse = 0.72f + 0.28f * std::sin(state.timeSeconds * (5.0f + danger * 4.0f));
        const float edgeAlpha = (0.065f + danger * 0.16f) * pulse;
        draw.Quad(PassiveHudPaletteCpu::Enemy, 0.0f, 0.0f, 1.0f, 1.0f, (0.012f + danger * 0.032f) * pulse);
        draw.Quad(PassiveHudPaletteCpu::Enemy, 0.0f, 0.0f, 1.0f, 0.14f, edgeAlpha);
        draw.Quad(PassiveHudPaletteCpu::Enemy, 0.0f, 0.86f, 1.0f, 0.14f, edgeAlpha);
        draw.Quad(PassiveHudPaletteCpu::Enemy, 0.0f, 0.10f, 0.085f, 0.80f, edgeAlpha);
        draw.Quad(PassiveHudPaletteCpu::Enemy, 0.915f, 0.10f, 0.085f, 0.80f, edgeAlpha);
    }
}

struct OriginalPlayerDangerDrawCpu
{
    PassiveHudPaletteCpu palette = PassiveHudPaletteCpu::Enemy;
    float left = 0, top = 0, width = 0, height = 0, fade = 1;
};

// Ordered output of the complete original producer and its actual frame stamp.
// This layer has no text or artwork: only the two original solid palettes.
struct OriginalPlayerDangerHudFrameCpu
{
    bool visible = false;
    std::uint32_t worldSeed = 0, width = 0, height = 0;
    float simulationTime = 0, daylightTime = 0;
    std::vector<OriginalPlayerDangerDrawCpu> draws;
};

inline std::uint64_t OriginalPlayerDangerHudSignatureCpu(const OriginalPlayerDangerHudFrameCpu& frame)
{
    // 2 full-screen flashes + 4 directional edges * 3 layers + 5 low-health quads.
    if (!frame.worldSeed || !frame.width || !frame.height ||
        !std::isfinite(frame.simulationTime) || !std::isfinite(frame.daylightTime) ||
        frame.draws.size() > 19 || (!frame.visible && !frame.draws.empty()))
        throw std::runtime_error("Original player danger HUD source is invalid.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto bytes = [&](const void* data, std::size_t size) {
        const auto* first = static_cast<const unsigned char*>(data);
        for (std::size_t i=0; i<size; ++i) { hash ^= first[i]; hash *= 1099511628211ull; }
    };
    const auto value = [&](const auto& item) { bytes(&item, sizeof(item)); };
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.draws.size());
    for (const auto& draw : frame.draws)
    {
        if ((draw.palette != PassiveHudPaletteCpu::Enemy && draw.palette != PassiveHudPaletteCpu::Reload) ||
            !std::isfinite(draw.left) || !std::isfinite(draw.top) ||
            !std::isfinite(draw.width) || draw.width <= 0 ||
            !std::isfinite(draw.height) || draw.height <= 0 ||
            !std::isfinite(draw.fade) || draw.fade < 0 || draw.fade > 1)
            throw std::runtime_error("Original player danger HUD draw is invalid.");
        value(draw.palette);value(draw.left);value(draw.top);
        value(draw.width);value(draw.height);value(draw.fade);
    }
    return hash;
}
}
