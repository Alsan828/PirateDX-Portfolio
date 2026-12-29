#pragma once
#include <cstdint>
#include <windows.h>
#include <directxmath.h>

// Flying form in the shared temporary colossus scene; never serialized.
namespace PirateSkyRavager
{
inline bool active = false;
inline DirectX::XMFLOAT3 focusPosition{}, viewPosition{};
inline bool viewReady = false;
inline bool OwnsPlayer() { return active; }
}

namespace PirateSkyRavager::Encounter
{
bool Spawn();
void Despawn();
bool Active();
void Advance(float dt);
void AppendObjects();
}

void PrepareSkyRavagerForm();
void LeaveSkyRavagerForm();
void ShutdownSkyRavagerForm();
void AddSkyRavagerSceneObjects();
void UpdateSkyRavagerWorld(float dt);
void AdvanceSkyRavagerResidualWater(float dt);
void UpdateSkyRavagerCamera(float dt);
bool HandleSkyRavagerInput(HWND hwnd, UINT message, WPARAM key, LPARAM flags);
