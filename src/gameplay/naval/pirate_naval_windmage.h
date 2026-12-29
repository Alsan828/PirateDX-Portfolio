#pragma once

// NB-5 first spell: one real deck guard channels a local headwind.
// The effect changes only the player's sailing input, never global weather.
constexpr float kNavalWindMageRadius = 60.0f;
constexpr float kNavalWindMageChargeTime = 2.5f;
constexpr float kNavalWindMageChannelTime = 8.0f;

bool NavalWindMageAvailable(const FootUnit& unit)
{
    if (!NavalRuntimeActive() || NavalRuntimeFinished() || !NavalRuntimeBattlePhase() ||
        g_game.scene != SceneKind::WorldMap || !IsShipBattleActive() || !unit.navalWindMage ||
        !unit.alive || unit.health <= 0 || !unit.hostile || unit.navalHomeShip <= 0 ||
        unit.navalHomeShip > kMaxShipBattleEnemyShips || unit.navalFrameShip != unit.navalHomeShip ||
        unit.navalGangwayCrossing || NavalActorRecovering(unit)) return false;
    const ShipBattleEnemyShip& ship = g_game.enemyShips[static_cast<size_t>(unit.navalHomeShip-1)];
    return NavalEnemyDeckEnabled(ship) && !ship.surrendered &&
        Length2D(unit.position,g_game.shipPosition) < kNavalWindMageRadius;
}

bool NavalWindMageChannelOwnsMovement(const FootUnit& unit)
{
    return NavalWindMageAvailable(unit) && (unit.navalWindCharge > 0.0f || unit.navalWindRemaining > 0.0f) &&
        unit.health >= unit.navalWindObservedHealth && unit.hitReactionTimer <= 0.0f &&
        unit.staggerTimer <= 0.0f && unit.statusTimer <= 0.0f &&
        std::hypot(unit.knockbackVelocity.x,unit.knockbackVelocity.z) < 0.10f && !NavalRaiderHasLocalOpponent(unit);
}

void UpdateNavalWindMages(float dt)
{
    if (dt <= 0.0f) return;
    for (FootUnit& unit : g_game.footUnits)
    {
        if (!unit.navalWindMage) continue;
        const bool damaged = unit.health < unit.navalWindObservedHealth;
        unit.navalWindObservedHealth = unit.health;
        const bool disrupted = damaged || unit.hitReactionTimer > 0.0f || unit.staggerTimer > 0.0f ||
            unit.statusTimer > 0.0f || std::hypot(unit.knockbackVelocity.x,unit.knockbackVelocity.z) >= 0.10f;
        if (!NavalWindMageAvailable(unit) || disrupted || NavalRaiderHasLocalOpponent(unit) ||
            unit.specialState != 0 || unit.meleeAnim > 0.0f)
        {
            if (damaged && (unit.navalWindCharge > 0.0f || unit.navalWindRemaining > 0.0f))
                LogMessage(L"Wind mage interrupted. The hostile wind fades.");
            unit.navalWindCharge = unit.navalWindRemaining = 0.0f;
            unit.navalWindCooldown = std::max(unit.navalWindCooldown, disrupted ? 8.0f : 2.0f);
            continue;
        }
        if (unit.navalWindCooldown > 0.0f)
        { unit.navalWindCooldown = std::max(0.0f,unit.navalWindCooldown-dt); continue; }
        if (unit.navalWindRemaining > 0.0f)
        {
            unit.navalWindRemaining = std::max(0.0f,unit.navalWindRemaining-dt);
            if (unit.navalWindRemaining <= 0.0f) unit.navalWindCooldown = 5.0f;
            continue;
        }
        if (unit.navalWindCharge <= 0.0f) LogMessage(L"Enemy wind mage is preparing a spell. Shoot the caster or board to interrupt.");
        unit.navalWindCharge += dt;
        unit.moving = false;
        if (unit.navalWindCharge >= kNavalWindMageChargeTime)
        {
            unit.navalWindCharge = 0.0f;
            unit.navalWindRemaining = kNavalWindMageChannelTime;
            LogMessage(L"Hostile wind! Sailing away is harder within 60 m of the caster.");
        }
    }
}

float NavalWindMageInfluence(const FootUnit& unit)
{
    if (unit.navalWindRemaining <= 0.0f || !NavalWindMageChannelOwnsMovement(unit)) return 0.0f;
    const float distance = Length2D(unit.position,g_game.shipPosition);
    const float edge = Clamp01((kNavalWindMageRadius-distance)/15.0f);
    const float elapsed = kNavalWindMageChannelTime-unit.navalWindRemaining;
    return 0.85f * edge * Clamp01(elapsed/0.75f) * Clamp01(unit.navalWindRemaining/0.75f);
}

const FootUnit* StrongestNavalWindMage(float& strength)
{
    strength = 0.0f;
    const FootUnit* best = nullptr;
    if (!NavalRuntimeActive() || NavalRuntimeFinished()) return nullptr;
    for (const FootUnit& unit : g_game.footUnits)
    {
        const float influence = NavalWindMageInfluence(unit);
        if (influence > strength) { strength=influence; best=&unit; }
    }
    return best; // Multiple ships never multiply the wind force.
}

XMFLOAT3 NavalMageSailWindDirection(const XMFLOAT3& natural)
{
    float strength = 0.0f;
    const FootUnit* caster = StrongestNavalWindMage(strength);
    if (!caster) return natural;
    const float naturalYaw = std::atan2(natural.x,natural.z);
    const float towardCaster = std::atan2(caster->position.x-g_game.shipPosition.x,caster->position.z-g_game.shipPosition.z);
    return ShipForward(naturalYaw + WrapAngle(towardCaster-naturalYaw)*strength);
}

const char* NavalWindMageStatus(int ship)
{
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (!unit.navalWindMage || unit.navalHomeShip != ship+1) continue;
        if (!unit.alive || unit.health <= 0) return "WIND MAGE DEFEATED";
        if (NavalActorRecovering(unit)) return "WIND MAGE OVERBOARD";
        if (unit.navalWindRemaining > 0.0f && NavalWindMageChannelOwnsMovement(unit)) return "WIND MAGE / CHANNELING";
        if (unit.navalWindCharge > 0.0f && NavalWindMageChannelOwnsMovement(unit)) return "WIND MAGE / PREPARING";
        if (!NavalWindMageAvailable(unit)) return "WIND MAGE / OUT OF RANGE";
        return "WIND MAGE / RECOVERING";
    }
    return nullptr;
}
