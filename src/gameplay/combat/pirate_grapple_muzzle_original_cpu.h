#pragma once
#include <stdexcept>
// Include at the original muzzle helper, after original camera/captain placement.
// Only the actual FP camera branch is privately complete. Naval/water fallback
// has no owned current source; it remains explicit public signature validation.
struct PlayerGrappleMuzzleDefaultSourcesCpu
{
    const GameState& State() const {return g_game;}
    bool LocalCombat() const {return IsLocalCombatScene();}
    bool WorldDeckWalk() const {return IsWorldDeckWalk();}
    float CaptainYaw() const {return g_game.captainYaw;}
    XMFLOAT3 CaptainBase() const {return CaptainVisualBasePosition();}
};
template<class InputValues>
struct FirstPersonGrappleMuzzleOwnedSourcesCpu
{
    const InputValues& inputs;
    explicit FirstPersonGrappleMuzzleOwnedSourcesCpu(const InputValues& original) : inputs(original) {}
    const InputValues& State() const {return inputs;}
    bool LocalCombat() const {return IsLocalCombatSceneOriginalCpu(inputs);}
    bool WorldDeckWalk() const {return IsWorldDeckWalkOriginalCpu(inputs);}
    float CaptainYaw() const
    {throw std::runtime_error("Private grapple muzzle Missing original Captain fallback inputs.");}
    XMFLOAT3 CaptainBase() const
    {throw std::runtime_error("Private grapple muzzle Missing naval/ship/ladder/water fallback source.");}
};
template<class InputValues>
struct FirstPersonGrappleMuzzleSignatureSourcesCpu : FirstPersonGrappleMuzzleOwnedSourcesCpu<InputValues>
{
    explicit FirstPersonGrappleMuzzleSignatureSourcesCpu(const InputValues& original)
        : FirstPersonGrappleMuzzleOwnedSourcesCpu<InputValues>(original) {}
    // Signature also runs when FP is disabled. Preserve that ORIGINAL public
    // fallback at its one original call site; do not label this branch private.
    float CaptainYaw() const {return g_game.captainYaw;}
    XMFLOAT3 CaptainBase() const {return CaptainVisualBasePosition();}
};
template<class Sources>
XMFLOAT3 PlayerGrappleMuzzlePositionOriginalCpu(const Sources& sources)
{
    const auto& state=sources.State();
    if (state.firstPerson &&
        (sources.LocalCombat() ||
            sources.WorldDeckWalk() ||
            state.mode == PlayerMode::IslandWalk ||
            state.mode == PlayerMode::DeckWalk ||
            state.mode == PlayerMode::Swimming))
    {
        const XMFLOAT3 forward = CameraForward(state.camera.yaw, state.camera.pitch);
        const XMFLOAT3 right = ShipRight(state.camera.yaw);
        const XMFLOAT3 up = CameraUp(state.camera.yaw, state.camera.pitch);
        return {
            state.camera.position.x + forward.x * 0.54f + right.x * 0.22f + up.x * -0.22f,
            state.camera.position.y + forward.y * 0.54f + right.y * 0.22f + up.y * -0.22f,
            state.camera.position.z + forward.z * 0.54f + right.z * 0.22f + up.z * -0.22f};
    }

    const XMFLOAT3 forward = ShipForward(sources.CaptainYaw());
    const XMFLOAT3 right = ShipRight(sources.CaptainYaw());
    XMFLOAT3 position = sources.CaptainBase();
    position.x += forward.x * 0.20f + right.x * 0.24f;
    position.y += 0.58f;
    position.z += forward.z * 0.20f + right.z * 0.24f;
    return position;
}
