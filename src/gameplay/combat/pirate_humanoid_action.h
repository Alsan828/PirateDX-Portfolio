#pragma once

// Shared authored-action semantics.  Rendering, simulation, AI commitment and
// melee contact all query this table instead of maintaining independent clip,
// timing and reach assumptions.

enum class HumanoidActionPhase : uint8_t
{
    Anticipation,
    Commit,
    Contact,
    FollowThrough,
    Recovery
};

enum class HumanoidAttackDirection : uint8_t
{
    RightToLeft,
    LeftToRight,
    Overhead,
    Thrust
};

struct HumanoidMeleeActionDefinition
{
    const char* clipPath = nullptr;
    HumanoidAttackDirection direction = HumanoidAttackDirection::RightToLeft;
    float contactOpen = 0.30f;
    float gameplayImpact = 0.34f;
    float contactClose = 0.66f;
    float followThroughEnd = 0.78f;
    float turnLockProgress = 0.30f;
    float maximumYawCorrection = 0.24f;
    float rootDriveDistance = 0.16f;
    float preferredRange = 1.08f;
    float startRange = 1.24f;
    float authoredImpactOffset = 0.0f;
    float blendInProgress = 0.07f;
    float blendOutProgress = 0.10f;
};

struct HumanoidMeleePoseSample
{
    const HumanoidMeleeActionDefinition* definition = nullptr;
    const CubeRigClip* clip = nullptr;
    CubeRigPose localPose{};
    CubeRigModelPose modelPose{};
    HumanoidActionPhase phase = HumanoidActionPhase::Recovery;
    float progress = 0.0f;
    float clipTime = 0.0f;
    float blendWeight = 0.0f;
    bool contactWindowOpen = false;
    bool valid = false;
};

const HumanoidMeleeActionDefinition& HumanoidMeleeActionDefinitionFor(
    WeaponFamily family,
    int comboIndex)
{
    constexpr float degreesToRadians = kPi / 180.0f;
    // Cutlass is the reference slice.  A is a committed right-to-left slash,
    // B is the return cut, and C is an overhead action from the imported
    // library.  Per-action marker offsets align the actual blade crossing,
    // rather than trusting the source artist's generic Impact annotation.
    static const std::array<HumanoidMeleeActionDefinition, 3> cutlass{{
        {"assets/animations/piratedx/clips/melee/attack_regular_a.cuberigclip",
            HumanoidAttackDirection::RightToLeft,
            0.29f, 0.34f, 0.61f, 0.76f, 0.29f,
            16.0f * degreesToRadians, 0.15f, 1.06f, 1.24f, 0.020f, 0.065f, 0.11f},
        {"assets/animations/piratedx/clips/melee/attack_fast_a.cuberigclip",
            HumanoidAttackDirection::LeftToRight,
            0.30f, 0.36f, 0.64f, 0.78f, 0.30f,
            18.0f * degreesToRadians, 0.18f, 1.08f, 1.26f, 0.055f, 0.060f, 0.11f},
        {"assets/animations/piratedx/clips/sword_shield/sword_and_shield_attack_4.cuberigclip",
            HumanoidAttackDirection::Overhead,
            0.31f, 0.38f, 0.67f, 0.80f, 0.27f,
            13.0f * degreesToRadians, 0.23f, 1.10f, 1.29f, 0.105f, 0.075f, 0.13f}
    }};
    static const std::array<HumanoidMeleeActionDefinition, 3> light{{
        {"assets/animations/piratedx/clips/melee/attack_fast_a.cuberigclip",
            HumanoidAttackDirection::RightToLeft,
            0.27f, 0.33f, 0.56f, 0.72f, 0.30f,
            20.0f * degreesToRadians, 0.20f, 1.02f, 1.22f, 0.040f, 0.050f, 0.09f},
        {"assets/animations/piratedx/clips/melee/attack_fast_b.cuberigclip",
            HumanoidAttackDirection::LeftToRight,
            0.28f, 0.34f, 0.58f, 0.73f, 0.29f,
            21.0f * degreesToRadians, 0.22f, 1.03f, 1.24f, 0.035f, 0.050f, 0.09f},
        {"assets/animations/piratedx/clips/melee/attack_dash.cuberigclip",
            HumanoidAttackDirection::Thrust,
            0.30f, 0.36f, 0.62f, 0.77f, 0.25f,
            12.0f * degreesToRadians, 0.28f, 1.14f, 1.34f, 0.0f, 0.060f, 0.11f}
    }};
    static const std::array<HumanoidMeleeActionDefinition, 3> heavy{{
        {"assets/animations/piratedx/clips/melee/attack_regular_c.cuberigclip",
            HumanoidAttackDirection::Overhead,
            0.32f, 0.38f, 0.69f, 0.82f, 0.25f,
            11.0f * degreesToRadians, 0.20f, 1.10f, 1.30f, 0.040f, 0.080f, 0.14f},
        {"assets/animations/piratedx/clips/melee/attack_regular_a.cuberigclip",
            HumanoidAttackDirection::RightToLeft,
            0.32f, 0.39f, 0.70f, 0.83f, 0.25f,
            12.0f * degreesToRadians, 0.22f, 1.12f, 1.31f, 0.030f, 0.080f, 0.14f},
        {"assets/animations/piratedx/clips/melee/attack_heavy_combo.cuberigclip",
            HumanoidAttackDirection::Overhead,
            0.34f, 0.41f, 0.72f, 0.84f, 0.23f,
            10.0f * degreesToRadians, 0.27f, 1.15f, 1.35f, 0.030f, 0.090f, 0.15f}
    }};
    static const std::array<HumanoidMeleeActionDefinition, 3> longWeapon{{
        {"assets/animations/piratedx/clips/melee/attack_dash.cuberigclip",
            HumanoidAttackDirection::Thrust,
            0.29f, 0.35f, 0.63f, 0.78f, 0.24f,
            10.0f * degreesToRadians, 0.24f, 1.18f, 1.38f, 0.0f, 0.065f, 0.12f},
        {"assets/animations/piratedx/clips/melee/attack_regular_c.cuberigclip",
            HumanoidAttackDirection::Overhead,
            0.31f, 0.38f, 0.68f, 0.81f, 0.24f,
            10.0f * degreesToRadians, 0.21f, 1.16f, 1.36f, 0.035f, 0.075f, 0.13f},
        {"assets/animations/piratedx/clips/melee/attack_regular_combo.cuberigclip",
            HumanoidAttackDirection::RightToLeft,
            0.33f, 0.40f, 0.71f, 0.83f, 0.22f,
            9.0f * degreesToRadians, 0.25f, 1.18f, 1.40f, 0.025f, 0.080f, 0.14f}
    }};

    const size_t index = static_cast<size_t>(std::clamp(comboIndex, 0, 2));
    switch (family)
    {
    case WeaponFamily::LightBlade: return light[index];
    case WeaponFamily::Heavy: return heavy[index];
    case WeaponFamily::Long: return longWeapon[index];
    case WeaponFamily::Cutlass:
    default: return cutlass[index];
    }
}

HumanoidActionPhase HumanoidMeleePhaseAt(
    const HumanoidMeleeActionDefinition& definition,
    float progress)
{
    progress = Clamp01(progress);
    if (progress < definition.contactOpen * 0.62f)
        return HumanoidActionPhase::Anticipation;
    if (progress < definition.contactOpen)
        return HumanoidActionPhase::Commit;
    if (progress <= definition.contactClose)
        return HumanoidActionPhase::Contact;
    if (progress < definition.followThroughEnd)
        return HumanoidActionPhase::FollowThrough;
    return HumanoidActionPhase::Recovery;
}

float HumanoidMeleeClipTime(
    const HumanoidMeleeActionDefinition& definition,
    const CubeRigClip& clip,
    float progress)
{
    progress = Clamp01(progress);
    const float clipImpact = std::clamp(
        CubeRigMarkerTime(clip, "Impact", clip.duration * 0.35f) +
            definition.authoredImpactOffset,
        0.001f,
        clip.duration - 0.001f);
    const float gameplayImpact = std::clamp(
        definition.gameplayImpact, 0.05f, 0.90f);
    return progress <= gameplayImpact
        ? progress / gameplayImpact * clipImpact
        : clipImpact + (progress - gameplayImpact) /
            (1.0f - gameplayImpact) * (clip.duration - clipImpact);
}

float HumanoidMeleeBlendWeight(
    const HumanoidMeleeActionDefinition& definition,
    float progress)
{
    const float blendIn = SmoothStep01(Clamp01(
        progress / std::max(0.001f, definition.blendInProgress)));
    const float blendOut = SmoothStep01(Clamp01(
        (1.0f - progress) /
            std::max(0.001f, definition.blendOutProgress)));
    return std::min(blendIn, blendOut);
}

float HumanoidMeleeProgressFromGameplayTime(
    const HumanoidMeleeActionDefinition& definition,
    float timer,
    float duration,
    float impactTime)
{
    duration = std::max(0.001f, duration);
    timer = std::clamp(timer, 0.0f, duration);
    impactTime = std::clamp(impactTime, 0.001f, duration - 0.001f);
    if (timer <= impactTime)
    {
        return timer / impactTime * definition.gameplayImpact;
    }
    return definition.gameplayImpact +
        (timer - impactTime) / std::max(0.001f, duration - impactTime) *
        (1.0f - definition.gameplayImpact);
}

float HumanoidMeleeRootDriveAt(
    const HumanoidMeleeActionDefinition& definition,
    float progress)
{
    const float driveStart = definition.contactOpen * 0.48f;
    const float driveEnd = std::min(
        definition.contactClose,
        definition.gameplayImpact + 0.11f);
    const float drive = SmoothStep01(Clamp01(
        (progress - driveStart) /
        std::max(0.001f, driveEnd - driveStart)));
    return definition.rootDriveDistance * drive;
}



float FootUnitBasicAttackProgress(const FootUnit& unit)
{
    if (unit.specialState == 10)
    {
        const float duration = FootUnitAttackStartupDuration(unit);
        return Clamp01(1.0f - unit.actionStateTimer / duration) * 0.34f;
    }
    if (unit.specialState == 11)
    {
        return 0.34f +
            Clamp01(1.0f - unit.actionStateTimer /
                FootUnitAttackActiveDuration(unit)) * 0.42f;
    }
    if (unit.specialState == 12)
    {
        const float duration = FootUnitAttackRecoveryDuration(unit);
        return 0.76f +
            Clamp01(1.0f - unit.actionStateTimer / duration) * 0.24f;
    }
    return -1.0f;
}

float FootUnitBasicAttackElapsedSeconds(const FootUnit& unit)
{
    const float startup = FootUnitAttackStartupDuration(unit);
    const float active = FootUnitAttackActiveDuration(unit);
    if (unit.specialState == 10)
        return std::max(0.0f, startup - unit.actionStateTimer);
    if (unit.specialState == 11)
        return startup + std::max(0.0f, active - unit.actionStateTimer);
    if (unit.specialState == 12)
    {
        const float recovery = FootUnitAttackRecoveryDuration(unit);
        return startup + active +
            std::max(0.0f, recovery - unit.actionStateTimer);
    }
    return 0.0f;
}

float FootUnitBasicAttackSecondsAtProgress(
    const FootUnit& unit,
    float progress)
{
    progress = Clamp01(progress);
    const float startup = FootUnitAttackStartupDuration(unit);
    const float active = FootUnitAttackActiveDuration(unit);
    const float recovery = FootUnitAttackRecoveryDuration(unit);
    if (progress <= 0.34f)
        return startup * progress / 0.34f;
    if (progress <= 0.76f)
    {
        return startup + active * (progress - 0.34f) / 0.42f;
    }
    return startup + active + recovery * (progress - 0.76f) / 0.24f;
}

struct HumanoidAttackTelegraphState
{
    bool visible = false;
    float progress = 0.0f;
    float timeToContact = 0.0f;
    float leadTime = 0.0f;
    float side = 0.0f;
    HumanoidAttackDirection direction = HumanoidAttackDirection::RightToLeft;
};

float HumanoidAttackWarningLeadTime(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::LightBlade: return 0.28f;
    case WeaponFamily::Heavy: return 0.42f;
    case WeaponFamily::Long: return 0.36f;
    case WeaponFamily::Unarmed: return 0.30f;
    case WeaponFamily::Cutlass:
    default: return 0.34f;
    }
}

HumanoidAttackTelegraphState FootUnitBasicAttackTelegraph(
    const FootUnit& unit)
{
    HumanoidAttackTelegraphState cue;
    if (unit.team != UnitTeam::Enemy ||
        (unit.specialState != 10 && unit.specialState != 11))
    {
        return cue;
    }

    const HumanoidMeleeActionDefinition& definition =
        HumanoidMeleeActionDefinitionFor(
            unit.meleeActionFamily,
            unit.attackVariant);
    cue.direction = definition.direction;
    cue.side = definition.direction == HumanoidAttackDirection::RightToLeft
        ? 1.0f
        : (definition.direction == HumanoidAttackDirection::LeftToRight
            ? -1.0f
            : 0.0f);
    cue.leadTime = HumanoidAttackWarningLeadTime(unit.meleeActionFamily);
    cue.timeToContact = std::max(
        0.0f,
        FootUnitBasicAttackSecondsAtProgress(unit, definition.contactOpen) -
            FootUnitBasicAttackElapsedSeconds(unit));
    const float attackProgress = FootUnitBasicAttackProgress(unit);
    cue.visible = attackProgress >= 0.0f &&
        attackProgress < definition.contactOpen &&
        cue.timeToContact <= cue.leadTime;
    cue.progress = cue.visible
        ? Clamp01(1.0f - cue.timeToContact / std::max(0.001f, cue.leadTime))
        : 0.0f;
    return cue;
}
