#pragma once

// Game-TU interface: one captain reserves one physical mount. State is separate
// from the implementation so early combat/session callers share the same owner.
struct PlayerCannonControl
{
    uint64_t stationId = 0;
    uint32_t worldSeed = 0;
    float yaw = 0.0f, pitch = 0.0f;
    bool previousFirstPerson = false;
    float previousYaw = 0.0f, previousPitch = 0.0f;
};
PlayerCannonControl g_playerCannon;
// One E press may arrive through both WM_KEYDOWN and the existing physical fallback.
bool g_playerCannonInteractHeld = false;
// Released keeps a tombstone for queued repeats; only a fresh key-down starts
// another Escape transaction. Physical release alone must not reopen the menu.
enum class PlayerCannonEscapeExit { None, Held, Released };
PlayerCannonEscapeExit g_playerCannonEscapeExit = PlayerCannonEscapeExit::None;

void ReleasePlayerCannonEscapeExit();
bool PlayerCannonActive();
bool PlayerCannonOwns(uint64_t stationId);
ShipStation* PlayerCannonStation();
float PlayerCannonInteractionDistance(size_t index);
void DiscardPlayerCannon();
void ExitPlayerCannon(bool notify);
bool EnterPlayerCannon(size_t index);
bool PlayerCannonValid();
void UpdatePlayerCannon(float dt);
void PlayerCannonLook(float dx, float dy);
bool PlayerCannonAim(uint64_t id, float& yaw, float& pitch);
bool PlayerCannonProtectedTarget();
bool FirePlayerCannon();
bool ApplyPlayerCannonCamera(XMMATRIX& view, XMFLOAT3& eye);
bool BeginNavalCannonShot(Projectile& shot);
void StopPlayerHullRepair();
void StopPlayerPlanarMovement();
