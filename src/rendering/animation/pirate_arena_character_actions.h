#pragma once

// Include after the shared action-pack reader. Arena and explicit revision
// players opt into display clips; ordinary actors retain their existing routes.
CharacterActionPack g_arenaCharacterPack;
bool g_arenaCharacterPackReady = false;
std::string g_arenaCharacterPackError;
const char* g_arenaDodgeAction = "dodge";
bool g_arenaNextRunningPunchLeft = false;
const char* g_arenaRunningPunch = "punch_right";

// Approved character actions are now part of the main build.
bool CharacterRevisionEnabled()
{
    return true;
}

// Display opt-in only. ArenaCharacterActionsActive below still owns the
// original arena dodge duration, facing and simulation easing gates.
bool PlayerCharacterVisualActionsActive()
{
    return g_arenaCharacterPackReady && (g_game.actionTestArena ||
        (CharacterRevisionEnabled() && g_game.flow == GameFlow::Playing));
}

void SelectArenaRunningPunch()
{
    if (!PlayerCharacterVisualActionsActive()) return;
    g_arenaRunningPunch = g_arenaNextRunningPunchLeft ? "punch_left" : "punch_right";
    g_arenaNextRunningPunchLeft = !g_arenaNextRunningPunchLeft;
}

template<class ReadClip>
bool PreloadArenaCharacterActionsOriginalCpu(CharacterActionPack& pack, bool& ready,
    std::string& error, bool, ReadClip&& readClip)
{
    ready = false;
    CharacterActionPack candidate;
    if (!LoadCharacterActionPack(ResolveCubeRigAssetPath(
        "assets/animations/piratedx/character.actionpack"), candidate, error)) return false;
    for (const auto& action : candidate.clips) {
        if (!readClip(action.second.c_str())) {
            error = "Missing project-authored action: " + action.first;
            return false;
        }
    }
    pack = std::move(candidate);
    ready = true;
    error.clear();
    return true;
}

bool PreloadArenaCharacterActions()
{
    return PreloadArenaCharacterActionsOriginalCpu(g_arenaCharacterPack,
        g_arenaCharacterPackReady, g_arenaCharacterPackError, CharacterRevisionEnabled(),
        [](const char* path) { return GetCubeRigClip(path); });
}

bool ArenaCharacterActionsActive()
{
    return g_game.actionTestArena && g_arenaCharacterPackReady;
}

const char* ArenaCharacterClipPath(const char* name, const char* fallback)
{
    if (!PlayerCharacterVisualActionsActive()) return fallback;
    const auto found = g_arenaCharacterPack.clips.find(name);
    return found == g_arenaCharacterPack.clips.end() ? fallback : found->second.c_str();
}

// Capture one choice at dodge start. Direction is relative to the camera;
// animation selection must not change halfway through when keys are released.
float SelectArenaDodge(float forward, float right, bool roll)
{
    g_arenaDodgeAction = "dodge";
    if (!ArenaCharacterActionsActive()) return 0.32f;
    if (std::abs(right) > std::abs(forward))
        g_arenaDodgeAction = right > 0.0f
            ? (roll ? "roll_right" : "step_right")
            : (roll ? "roll_left" : "step_left");
    else if (forward < 0.0f) g_arenaDodgeAction = "roll_back";
    else if (roll) g_arenaDodgeAction = "roll_front";
    const CubeRigClip* clip = ResolveCharacterAction(g_arenaCharacterPack, g_arenaDodgeAction);
    return clip ? std::max(0.48f, clip->duration) : 0.48f;
}

// This mix state belongs to the arena player. Evaluate using simulation time,
// so multiple render passes and paused frames do not advance transitions.
using ArenaCharacterPoseBlend = CharacterPoseTransition;
ArenaCharacterPoseBlend g_arenaCharacterPoseBlend;

void BlendArenaCharacterTransition(CubeRigPose& pose, const char* action, float time)
{
    if (!PlayerCharacterVisualActionsActive()) return;
    g_arenaCharacterPoseBlend.Apply(pose,action,time);
}
