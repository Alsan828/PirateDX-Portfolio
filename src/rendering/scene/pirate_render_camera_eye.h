#pragma once

// Resolve the gameplay eye used for rendering without changing camera state.
// Keep this arithmetic in the same order as the original DX11 Render path so
// both backends sample weather and select nearby islands from the same eye.
inline XMFLOAT3 ResolveGameplayRenderEyePosition()
{
    if (PirateControlledCreature::OwnsPlayer())
        return PirateControlledCreature::ViewPosition();
    XMFLOAT3 eyePosition = g_game.camera.position;
    if (g_game.cameraImpulse.remaining > 0.0f &&
        g_game.cameraImpulse.duration > 0.001f)
    {
        const float life = Clamp01(
            g_game.cameraImpulse.remaining /
            g_game.cameraImpulse.duration);
        const float envelope = life * life;
        float readabilityScale =
            1.0f - Clamp01(g_game.playerRangedAimBlend) * 0.75f;
        if (g_game.firstPerson)
        {
            readabilityScale *= 0.65f;
        }
        if (g_game.inventoryOpen ||
            g_game.narrative.open ||
            g_game.shopOpen ||
            g_game.lootContainerOpen ||
            g_game.saveMenuOpen ||
            g_game.pauseMenuOpen)
        {
            readabilityScale *= 0.08f;
        }
        if (g_game.cameraImpulse.kind == CameraImpulseKind::ShipWaterImpact &&
            (g_game.scene != SceneKind::WorldMap || g_game.shipBattleActive ||
                (g_game.mode != PlayerMode::ShipSteering && g_game.mode != PlayerMode::DeckWalk) ||
                g_game.flow != GameFlow::Playing || g_game.inventoryOpen || g_game.narrative.open ||
                g_game.shopOpen || g_game.lootContainerOpen || g_game.saveMenuOpen ||
                g_game.pauseMenuOpen || g_game.questBoard.open))
            readabilityScale = 0.0f;
        const float frequency =
            g_game.combatFeedbackClock * g_game.cameraImpulse.frequency +
            static_cast<float>(g_game.cameraImpulse.serial % 17u) * 0.37f;
        const float amplitude =
            g_game.cameraImpulse.amplitude * readabilityScale;
        const XMFLOAT3 cameraRight = ShipRight(g_game.camera.yaw);
        const float elapsed01 = 1.0f - life;
        const float kick = std::exp(-elapsed01 * 22.0f);
        const float lateralNoise =
            std::sin(frequency) * 0.62f +
            std::sin(frequency * 1.71f + 2.4f) * 0.26f +
            std::sin(frequency * 0.43f + 0.7f) * 0.12f;
        const float verticalNoise =
            std::sin(frequency * 0.73f + 1.1f) * 0.68f +
            std::sin(frequency * 1.37f + 4.2f) * 0.32f;
        const bool shipWaterImpact = g_game.cameraImpulse.kind == CameraImpulseKind::ShipWaterImpact;
        // One smooth downward jolt and a smaller recovery, tied to elapsed
        // impulse time rather than random high-frequency combat oscillation.
        const float waterJolt = std::sin(elapsed01*kPi*2.0f)*std::exp(-elapsed01*3.0f)*(1.0f-elapsed01);
        const float lateral = shipWaterImpact ? waterJolt*amplitude*0.10f :
            (lateralNoise * envelope - g_game.cameraImpulse.lateralBias * kick * 0.82f) * amplitude;
        const float vertical = shipWaterImpact ? -waterJolt*amplitude :
            (verticalNoise * envelope * 0.46f + kick * 0.72f) * amplitude;
        eyePosition.x +=
            cameraRight.x * lateral;
        eyePosition.z +=
            cameraRight.z * lateral;
        eyePosition.y += vertical;
    }
    return eyePosition;
}
