#pragma once
// Shared captain action yaw, evaluated from the current gameplay inputs.
template<class OriginalSources>
float PlayerRenderActionYawOriginalCpu(const OriginalSources& sources)
{
    if (!sources.State().playerMeleeActive)
    {
        return sources.State().captainYaw;
    }
    const float t = PlayerRenderMeleeProgressOriginalCpu(sources);
    if (sources.State().playerWeaponAction != PlayerWeaponAction::Normal)
    {
        const float strike = SmoothMeleeProgress(Clamp01((t - 0.18f) / 0.62f));
        const float recover = Clamp01((t - 0.78f) / 0.22f);
        float start = 0.0f;
        float end = 0.0f;
        switch (sources.State().playerWeaponAction)
        {
        case PlayerWeaponAction::ExecutionStrike:
            start = PlayerRenderMeleeFamilyOriginalCpu(sources) == WeaponFamily::Long ? 0.04f : 0.42f;
            end = PlayerRenderMeleeFamilyOriginalCpu(sources) == WeaponFamily::Long ? -0.04f : -0.48f;
            break;
        case PlayerWeaponAction::CutlassCounterSlash: start = 0.72f; end = -0.62f; break;
        case PlayerWeaponAction::CutlassTurningGuard: start = -0.92f; end = 0.82f; break;
        case PlayerWeaponAction::CutlassSpinFinisher: start = -1.20f; end = 1.85f; break;
        case PlayerWeaponAction::CutlassWaveFinisher: start = 0.22f; end = -0.18f; break;
        case PlayerWeaponAction::AxeHeavyFollowup: start = -1.02f; end = 0.92f; break;
        case PlayerWeaponAction::AxeWhirlwind: start = -1.32f; end = 1.95f; break;
        case PlayerWeaponAction::LightTurningCut: start = -0.86f; end = 0.76f; break;
        case PlayerWeaponAction::LightSideCut: start = 0.94f; end = -0.82f; break;
        case PlayerWeaponAction::LightDodgeFlurry: start = -1.08f; end = 1.42f; break;
        case PlayerWeaponAction::UnarmedElbow: start = 0.62f; end = -0.54f; break;
        case PlayerWeaponAction::UnarmedThrow: start = -0.78f; end = 0.92f; break;
        case PlayerWeaponAction::UnarmedFinisher: start = -0.96f; end = 1.18f; break;
        default: start = 0.20f; end = -0.20f; break;
        }
        const float enter = CharacterPoseFade(t / .20f);
        return sources.State().captainYaw + (start + (end - start) * strike) * enter * (1.0f - CharacterPoseFade(recover));
    }
    if (PlayerRenderMeleeFamilyOriginalCpu(sources) != WeaponFamily::Cutlass) return sources.State().captainYaw;
    // The rigid rig now turns above its planted feet. Do not also spin
    // the actor at the first sample. Native rigs keep their authored yaw.
    if (!sources.State().actionTestArena &&
        (sources.State().mode==PlayerMode::IslandWalk || sources.State().mode==PlayerMode::DeckWalk))
        return sources.State().captainYaw;
    const float strike = SmoothMeleeProgress(Clamp01((t - 0.20f) / 0.55f));
    const float recover = Clamp01((t - 0.74f) / 0.26f);
    const int combo = std::clamp(sources.State().playerMeleeComboIndex, 0, 2);
    const float side = combo == 1 ? -1.0f : 1.0f;
    const float windupTwist = side * (combo == 2 ? 0.34f : 0.27f);
    const float followThrough = -side * (combo == 2 ? 0.30f : 0.22f);
    const float offset = windupTwist + (followThrough - windupTwist) * strike;
    return sources.State().captainYaw + offset * (1.0f - recover);
}
