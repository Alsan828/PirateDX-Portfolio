#pragma once
#include "gameplay/progression/pirate_progression_contract.h"

namespace PirateSave
{
// Explicit test/save profile. An invalid configured directory fails closed;
// it must never silently fall back to the user's normal save files.
std::filesystem::path ProfilePath(const char* filename)
{
    const DWORD required = GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY", nullptr, 0);
    if (required == 0)
    {
        if (GetLastError() == ERROR_ENVVAR_NOT_FOUND)
        {
            std::error_code error;
            const auto root = std::filesystem::path("workspace/main_v59_profile");
            std::filesystem::create_directories(root, error);
            return error ? std::filesystem::path{} : root / filename;
        }
        return {};
    }
    std::wstring directory(required, L'\0');
    const DWORD copied = GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY", directory.data(), required);
    if (copied == 0 || copied >= required) return {};
    directory.resize(copied);
    const std::filesystem::path root(directory);
    if (!root.is_absolute()) return {};
    std::error_code error;
    if (!std::filesystem::is_directory(root, error) || error) return {};
    return root / filename;
}

std::wstring CaptainNameWide(const std::string& value)
{
    if (value.empty()) return {};
    const int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, nullptr, 0);
    if (required <= 1) return {};
    std::wstring result(static_cast<size_t>(required), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(), -1, result.data(), required);
    result.pop_back();
    return result;
}

bool IsTemporaryVoyage()
{
    return PiratePrologue::Active() || PirateControlledCreature::Active() || g_directGameplaySession || g_townGameplayTestActive ||
        g_navalTestActive || g_townVisualLab.enabled || g_game.scene == SceneKind::ActionArena;
}

PirateProgression::SaveSafety CurrentSaveSafety()
{
    PirateProgression::SaveSafety safety;
    safety.temporarySession = IsTemporaryVoyage();
    safety.playing = g_game.flow == GameFlow::Playing;
    safety.playerAlive = g_game.playerHealth > 0;
    safety.shipAfloat = g_game.ship.hull > 0;
    safety.gameOver = PirateVoyage::runtime.gameOver || PirateVoyage::runtime.shipLossPending;
    safety.naval = CaptureNavalSaveSafety();
    safety.unresolvedCasualties = HasUnresolvedCrewCasualties();
    safety.transition = TownCellarLadderActive() || g_game.arrivalTransitionActive ||
        g_game.playerGrappleActive || g_game.playerClimbingShipLadder || PirateVoyage::runtime.personalDeathPending;
    safety.interactionTransaction = HasActiveCabinMenuTransaction() || IsNarrativeOpen() || g_game.playerItemUseActive ||
        g_game.playerRepairing || g_game.inventoryDragging || g_game.shopDragging;
    // Match the existing foot-combat acquisition radius. Hostile projectiles
    // and recent damage still block saving after their shooter is defeated.
    safety.landThreat = g_game.playerDamageFeedbackTimer > 0.0f ||
        !g_game.footShots.empty() || !g_game.playerThrowables.empty() || !g_game.burningAreas.empty() ||
        !g_game.trollRocks.empty() || !g_game.monsterSpells.empty() || !g_game.monsterTidePools.empty();
    safety.naval.threat = safety.naval.threat || !g_game.projectiles.empty() || !g_game.deckHazards.empty();
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (!unit.alive || unit.team != UnitTeam::Enemy || !unit.hostile) continue;
        if (Length2D(unit.position, g_game.captainPosition) <= 36.0f)
        {
            safety.landThreat = true;
            break;
        }
        for (const FootUnit& ally : g_game.footUnits)
        {
            if (ally.alive && ally.team == UnitTeam::Ally && Length2D(unit.position, ally.position) <= 36.0f)
            {
                safety.landThreat = true;
                break;
            }
        }
        if (safety.landThreat) break;
    }
    return safety;
}
}
