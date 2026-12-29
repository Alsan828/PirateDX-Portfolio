#pragma once
#include <filesystem>

// Transient state for the current voyage; no voyage is persisted.
namespace PirateVoyage
{
struct Runtime
{
    bool shipLossPending = false;
    bool gameOver = false;
    bool showGameOver = false;
    bool personalDeathPending = false;
    float personalDeathElapsed = 0.0f;
    std::filesystem::path lastValidSave; // Always empty; retained in historical native observation ABI.
};
inline Runtime runtime;
// Named graphics and cloud documents keep the renderer they were authored with.
inline bool authoredAtmosphere = false;
inline void ResetForNewGame() { runtime = {}; authoredAtmosphere = false; }
inline void QueueShipLoss() { runtime.shipLossPending = true; }
}

void FinishVoyageProgressionStep(float dt = 0.0f);
bool CollectDeathDropBag(int index);
DirectX::XMFLOAT3 ProgressionPlayerWorldPosition();
DirectX::XMFLOAT3 DeathDropVisualPosition(int index);
