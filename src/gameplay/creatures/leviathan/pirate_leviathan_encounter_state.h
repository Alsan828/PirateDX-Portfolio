#pragma once

// Transient lab controls. Requests wait for a safe action boundary and never
// become ship keys or persistent save data.
namespace PirateColossusTest::Encounter
{
inline bool wander=true,repeatJump=false,repeatRoar=false;
inline bool jumpQueued=false,roarQueued=false;
inline float drive=0,turn=0;
// The scoped NPC controller remembers the external player owner, because
// Sea::OwnsPlayer deliberately returns false while the NPC context is active.
inline bool playerControlled=false;
inline DirectX::XMFLOAT3 audiencePosition{};
inline bool Active(){return PirateColossusTest::active && PirateColossusTest::encounterNpcActive;}
bool SpawnNear(const DirectX::XMFLOAT3& position,float heading);
bool Spawn();
void Remove();
void Suspend();
void Advance(float dt);
void AppendObjects(const DirectX::XMFLOAT3& eye);
}
