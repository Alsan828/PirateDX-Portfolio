#pragma once
#include "pirate_voyage_motion.h"
// Included before the first shared Captain helper, after original rig/action globals.
// The default adapter preserves the existing DX11 source and scope exactly.
// Private runtimes provide the same operations without swapping any global runtime.
struct CaptainPoseOriginalSourcesCpu
{
    GameState& State() { return g_game; }
    const CubeRigClip* ReadClip(const char* path) { return GetCubeRigClip(path); }
    bool Sample(const CubeRigClip& clip, float time, CubeRigPose& pose)
    { return SampleCubeRigClip(clip,time,pose); }
    bool VisualActionsActive() const { return PlayerCharacterVisualActionsActive(); }
    const char* ArenaPath(const char* name, const char* fallback)
    { return ArenaCharacterClipPath(name,fallback); }
    const char* DodgeAction() const { return g_arenaDodgeAction; }
    const char* RunningPunch() const { return g_arenaRunningPunch; }
    CharacterPoseTransition& Transition() { return g_arenaCharacterPoseBlend; }
    void BlendTransition(CubeRigPose& pose, const char* action, float time)
    {
        if (!pose.nativeFrames && !g_game.actionTestArena &&
            (g_game.mode==PlayerMode::IslandWalk || g_game.mode==PlayerMode::DeckWalk))
        {
            VoyageMotion::Present(pose,action,time);
            if (VisualActionsActive())
                Transition().Apply(pose,action,time,true,g_game.playerMeleeAttackSerial);
        }
        else BlendArenaCharacterTransition(pose,action,time);
    }
    CubeRigNativeDisplayScope NativeDisplay(bool enabled)
    { return CubeRigNativeDisplayScope(enabled); }
};
