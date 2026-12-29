#pragma once

// Player display bindings only. Never queried by AI, damage, collision or root
// movement. Source/crop rationale is recorded in the R3 production manifest.
struct PlayerRevisionOriginalSourcesCpu
{
    const GameState& State() const {return g_game;}
    const CubeRigClip* ReadClip(const char* path) { return GetCubeRigClip(path); }
    bool Sample(const CubeRigClip& clip, float time, CubeRigPose& pose)
    { return SampleCubeRigClip(clip,time,pose); }
    const char* ArenaPath(const char* name, const char* fallback)
    { return ArenaCharacterClipPath(name,fallback); }
    bool VisualActionsActive() const { return PlayerCharacterVisualActionsActive(); }
};

template<class OriginalSources>
const CubeRigClip* PlayerRevisionClipOriginalCpu(OriginalSources& sources, const char* path)
{
    if (!CharacterRevisionEnabled() || !sources.VisualActionsActive()) return nullptr;
    return sources.ReadClip(path);
}

const CubeRigClip* PlayerRevisionClip(const char* path)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return PlayerRevisionClipOriginalCpu(sources,path);
}

template<class OriginalSources>
const char* PlayerRevisionClipPathOriginalCpu(OriginalSources& sources, const char* path, const char* fallback)
{
    return PlayerRevisionClipOriginalCpu(sources,path) ? path : fallback;
}

const char* PlayerRevisionClipPath(const char* path, const char* fallback)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return PlayerRevisionClipPathOriginalCpu(sources,path,fallback);
}

struct PlayerRevisionMeleeBinding
{
    WeaponFamily family;
    int combo;
    const char* path;
    float start;
    float visualSync;
    float end;
    bool twoHanded;
    PlayerWeaponAction action = PlayerWeaponAction::Normal;
};

const PlayerRevisionMeleeBinding* PlayerRevisionMeleeBindingFor(
    WeaponFamily family, PlayerWeaponAction action, int combo)
{
    if (!CharacterRevisionEnabled())
        return nullptr;
    // No sword-slash substitution for pole thrusts or dagger special thrusts.
    static const PlayerRevisionMeleeBinding bindings[] = {
        {WeaponFamily::Cutlass, 0, "assets/animations/piratedx/clips/player/sword_light_1.cuberigclip", 0.0f, 0.775f, 1.15f, false},
        {WeaponFamily::Cutlass, 1, "assets/animations/piratedx/clips/player/sword_light_2.cuberigclip", 0.0f, 0.775f, 1.15f, false},
        {WeaponFamily::Cutlass, 2, "assets/animations/piratedx/clips/player/sword_light_4.cuberigclip", 0.0f, 0.775f, 1.15f, false},
        {WeaponFamily::LightBlade, 0, "assets/animations/piratedx/clips/player/sword_light_1.cuberigclip", 0.0f, 0.775f, 1.15f, false},
        {WeaponFamily::LightBlade, 1, "assets/animations/piratedx/clips/player/sword_light_2.cuberigclip", 0.0f, 0.775f, 1.15f, false},
        {WeaponFamily::Heavy, 0, "assets/animations/piratedx/clips/player/sword_heavy_1.cuberigclip", 0.20f, 1.30f, 2.05f, true},
        {WeaponFamily::Heavy, 2, "assets/animations/piratedx/clips/player/sword_heavy_2.cuberigclip", 0.20f, 1.30f, 2.05f, true},
        {WeaponFamily::Long, 1, "assets/animations/piratedx/clips/player/sword_heavy_1.cuberigclip", 0.20f, 1.30f, 2.05f, true},
        // Confirmed overhead chops only. Omit the second source's spinning
        // setup; thrusts, sweeps and spinning skills need their own sources.
        {WeaponFamily::Heavy, 0, "assets/animations/piratedx/clips/player/sword_heavy_1.cuberigclip", 0.45f, 1.30f, 1.65f, true,
            PlayerWeaponAction::AxeHeavyChop},
        {WeaponFamily::Heavy, 0, "assets/animations/piratedx/clips/player/sword_heavy_2.cuberigclip", 0.85f, 1.30f, 1.65f, true,
            PlayerWeaponAction::AxeExecutionChop},
    };
    for (const auto& binding : bindings)
        if (binding.family == family && binding.action == action &&
            (action != PlayerWeaponAction::Normal || binding.combo == combo)) return &binding;
    return nullptr;
}

void RemovePlayerRevisionRootTravel(CubeRigPose& pose)
{
    for (const auto node : {CubeRigNodeId::Root, CubeRigNodeId::Hips})
    {
        const size_t index = static_cast<size_t>(node);
        pose.positions[index] = kCubeRigNodeSpecs[index].restPosition;
    }
}

template<class OriginalSources>
bool SamplePlayerRevisionThrowPoseOriginalCpu(OriginalSources& sources, CubeRigPose& pose, CubeRigPose& reference)
{
    if (!sources.State().playerThrowActive) return false;
    const CubeRigClip* clip = PlayerRevisionClipOriginalCpu(sources,"assets/animations/piratedx/clips/player/throw_overhand.cuberigclip");
    if (!clip || !sources.Sample(*clip, 0.0f, reference) ||
        !sources.Sample(*clip, std::clamp(sources.State().playerThrowTimer, 0.0f, kPlayerThrowDuration) *
            kPlayerThrowPlaybackRate, pose))
        return false;
    // Uniform playback rate; gameplay release and both displays share this clock.
    RemovePlayerRevisionRootTravel(pose);
    RemovePlayerRevisionRootTravel(reference);
    return true;
}

bool SamplePlayerRevisionThrowPose(CubeRigPose& pose, CubeRigPose& reference)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return SamplePlayerRevisionThrowPoseOriginalCpu(sources,pose,reference);
}

template<class OriginalSources>
bool SamplePlayerRevisionThirdPersonThrowPoseOriginalCpu(OriginalSources& sources, CubeRigPose& pose)
{
    CubeRigPose reference;
    if (!SamplePlayerRevisionThrowPoseOriginalCpu(sources,pose,reference)) return false;
    if (!pose.nativeFrames) return true;
    const CubeRigClip* idle=sources.ReadClip(sources.ArenaPath("idle",
        "assets/animations/piratedx/clips/common/idle.cuberigclip"));
    CubeRigPose neutral;
    if (!idle || !sources.Sample(*idle,sources.State().timeSeconds,neutral)) return true;
    RemovePlayerRevisionRootTravel(neutral);
    // The selected source starts already wound up and ends before standing
    // square again. Restore only the display entry/recovery, not its clock.
    // Release at .70/1.30 seconds remains entirely inside the full-source span.
    const float enter=SmoothStep01(Clamp01(sources.State().playerThrowTimer/.16f));
    const float recover=SmoothStep01(Clamp01((kPlayerThrowDuration-sources.State().playerThrowTimer)/.14f));
    pose=BlendCubeRigPose(neutral,pose,std::min(enter,recover));
    return true;
}

bool SamplePlayerRevisionThirdPersonThrowPose(CubeRigPose& pose)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return SamplePlayerRevisionThirdPersonThrowPoseOriginalCpu(sources,pose);
}

template<class OriginalSources>
bool SamplePlayerRevisionLongGunPoseOriginalCpu(OriginalSources& sources, RangedWeaponFamily family, bool shooting,
    float progress, CubeRigPose& pose, CubeRigPose& reference)
{
    if (family != RangedWeaponFamily::Musket && family != RangedWeaponFamily::Carbine &&
        family != RangedWeaponFamily::DragonGun) return false;
    const CubeRigClip* ready = PlayerRevisionClipOriginalCpu(sources,"assets/animations/piratedx/clips/player/longgun_ready.cuberigclip");
    const CubeRigClip* shot = PlayerRevisionClipOriginalCpu(sources,"assets/animations/piratedx/clips/player/longgun_shoot.cuberigclip");
    if (!ready || !shot || !sources.Sample(*ready, 0.0f, reference)) return false;
    pose = reference;
    if (!shooting) return true;
    CubeRigPose recoil;
    if (!sources.Sample(*shot, Clamp01(progress) * shot->duration, recoil)) return false;
    const float blend = std::min(SmoothStep01(Clamp01(progress / 0.08f)),
        SmoothStep01(Clamp01((1.0f - progress) / 0.20f)));
    pose = BlendCubeRigPose(reference, recoil, blend);
    return true;
}

bool SamplePlayerRevisionLongGunPose(RangedWeaponFamily family, bool shooting,
    float progress, CubeRigPose& pose, CubeRigPose& reference)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return SamplePlayerRevisionLongGunPoseOriginalCpu(sources,family,shooting,progress,pose,reference);
}

template<class OriginalSources>
bool SamplePlayerRevisionMeleePoseOriginalCpu(OriginalSources& sources, CubeRigPose& pose, CubeRigPose& reference,
    const PlayerRevisionMeleeBinding*& binding)
{
    binding = nullptr;
    if (!sources.VisualActionsActive() || !sources.State().playerMeleeActive || !sources.State().playerMeleeArmed ||
        sources.State().playerExecutionActive || !IsValidItemIndex(sources.State().playerMeleeItemIndex))
        return false;
    const ItemDef& item = Item(sources.State().playerMeleeItemIndex);
    binding = PlayerRevisionMeleeBindingFor(MeleeWeaponFamily(item, true),
        sources.State().playerWeaponAction, sources.State().playerMeleeComboIndex);
    if (!binding) return false;
    const char* idlePath = sources.ArenaPath("armed_idle", nullptr);
    if (!idlePath) return false;
    const CubeRigClip* clip = sources.ReadClip(binding->path);
    const CubeRigClip* idle = sources.ReadClip(idlePath);
    if (!clip || !idle || binding->end > clip->duration ||
        !sources.Sample(*idle, 0.0f, reference)) return false;
    RemovePlayerRevisionRootTravel(reference);
    const WeaponActionStep& step = PlayerWeaponActionStep(
        sources.State().playerWeaponAction, item, true, sources.State().playerMeleeComboIndex);
    const float duration = std::max(0.002f, sources.State().playerMeleeDuration);
    const float sync = std::clamp(MeleeHitMomentSecondsOriginalCpu(sources.State(),step), 0.001f, duration - 0.001f);
    const float timer = std::clamp(sources.State().playerMeleeTimer, 0.0f, duration);
    const float sourceTime = timer <= sync
        ? binding->start + (binding->visualSync - binding->start) * timer / sync
        : binding->visualSync + (binding->end - binding->visualSync) *
            (timer - sync) / (duration - sync);
    CubeRigPose attack;
    if (!sources.Sample(*clip, sourceTime, attack)) return false;
    RemovePlayerRevisionRootTravel(attack);
    const float blend = std::min(SmoothStep01(Clamp01(timer / 0.055f)),
        SmoothStep01(Clamp01((duration - timer) / 0.10f)));
    pose = BlendCubeRigPose(reference, attack, blend);
    return true;
}

bool SamplePlayerRevisionMeleePose(CubeRigPose& pose, CubeRigPose& reference,
    const PlayerRevisionMeleeBinding*& binding)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return SamplePlayerRevisionMeleePoseOriginalCpu(sources,pose,reference,binding);
}

template<class OriginalSources>
bool SamplePlayerRevisionItemPoseOriginalCpu(OriginalSources& sources, int itemIndex, float progress,
    CubeRigPose& pose, CubeRigPose& reference)
{
    if (!CharacterRevisionEnabled() || !sources.VisualActionsActive() ||
        !IsValidItemIndex(itemIndex)) return false;
    const ItemDef& item = Item(itemIndex);
    if (item.kind != ItemKind::Consumable) return false;
    const bool food = std::strcmp(item.name, "BREAD") == 0 ||
        std::strcmp(item.name, "COCONUT") == 0 || std::strcmp(item.name, "WATERMELON") == 0;
    const bool drink = std::strcmp(item.name, "RUM") == 0 ||
        std::strstr(item.name, "WATERSKIN") || std::strstr(item.name, "POTION");
    // Bandaging, reading and scroll casting are not eating/drinking motions.
    if (!food && !drink) return false;
    const CubeRigClip* clip = sources.ReadClip(food
        ? "assets/animations/piratedx/clips/player/eat_loop.cuberigclip"
        : "assets/animations/piratedx/clips/player/drink.cuberigclip");
    const char* idlePath = sources.ArenaPath("idle", nullptr);
    if (!idlePath) return false;
    const CubeRigClip* idle = sources.ReadClip(idlePath);
    if (!clip || !idle || !sources.Sample(*idle, 0.0f, reference)) return false;
    RemovePlayerRevisionRootTravel(reference);
    // One authored bite, or one raise/drink/lower sequence; omit prop pickup.
    const float start = food ? 0.60f : 3.0f;
    const float end = food ? 3.80f : 9.60f;
    if (end > clip->duration ||
        !sources.Sample(*clip, start + (end - start) * Clamp01(progress), pose)) return false;
    RemovePlayerRevisionRootTravel(pose);
    const float blend = std::min(SmoothStep01(Clamp01(progress / 0.12f)),
        SmoothStep01(Clamp01((1.0f - progress) / 0.12f)));
    pose = BlendCubeRigPose(reference, pose, blend);
    return true;
}

bool SamplePlayerRevisionItemPose(int itemIndex, float progress,
    CubeRigPose& pose, CubeRigPose& reference)
{
    PlayerRevisionOriginalSourcesCpu sources;
    return SamplePlayerRevisionItemPoseOriginalCpu(sources,itemIndex,progress,pose,reference);
}
