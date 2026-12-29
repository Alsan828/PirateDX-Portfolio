#pragma once

// User-selected Release optimizations, updated 2026-09-16. Initialize before the renderer's
// process-once feature flags so their existing conflict checks see exactly the
// same configuration as the measured launcher. These are process-local values;
// no user settings or saved Windows environment variables are changed.
namespace TownReleaseDefaults
{
inline bool Apply()
{
#if defined(_DEBUG)
    return false;
#else
    wchar_t selection[8]{};
    if (GetEnvironmentVariableW(L"PIRATEDX_TOWN_RELEASE_OPTIMIZATIONS", selection, 8) == 1 &&
        selection[0] == L'0') return false;
    struct Setting { const wchar_t* name; const wchar_t* value; };
    constexpr Setting settings[] = {
        {L"PIRATEDX_REFLECTION_BUDGET", L"1"},
        {L"PIRATEDX_REFLECTION_INTERVAL", L"1"},
        {L"PIRATEDX_TOWN_HLOD", L"1"},
        {L"PIRATEDX_TOWN_HLOD_FAR", L"1"},
        {L"PIRATEDX_TOWN_HLOD_WORLD_BATCH", L"1"},
        {L"PIRATEDX_TOWN_BATCH_PROFILE", L"5"},
        {L"PIRATEDX_TOWN_PREPASS_CAPTURE_ONLY", L"1"},
        {L"PIRATEDX_TOWN_PREPASS_SCENE_REUSE", L"1"},
        {L"PIRATEDX_TOWN_FLIP_PRESENT", L"1"},
        {L"PIRATEDX_TOWN_REFLECTION_EARLY_DEPTH", L"1"},
        {L"PIRATEDX_TOWN_REFLECTION_PACKETS", L"1"},
        {L"PIRATEDX_TOWN_DEPTH_COLOR_CULL", L"1"},
        {L"PIRATEDX_TOWN_DIRECT_CPU_VISUALS", L"1"},
        {L"PIRATEDX_TOWN_GROUND_TRIANGLE_CACHE", L"1"},
        {L"PIRATEDX_TOWN_LADDER_DEFER_UPDATE", L"0"},
        {L"PIRATEDX_TOWN_DIRECT_WATER_PREDICATION", L"1"},
        {L"PIRATEDX_TOWN_REFLECTION_PREDICATION", L"1"},
        {L"PIRATEDX_TOWN_REFLECTION_COST_GATE", L"1"},
        // Adopt the measured silhouette/HLOD/shadow/ladder paths in normal play.
        // No test entry, camera, time, weather, save, or water-quality override.
        {L"PIRATEDX_REFLECTION_BUDGET", L"1"},
        {L"PIRATEDX_REFLECTION_INTERVAL", L"1"},
        {L"PIRATEDX_TOWN_HLOD", L"1"},
        {L"PIRATEDX_TOWN_HLOD_FAR", L"1"},
        {L"PIRATEDX_TOWN_HLOD_WORLD_BATCH", L"1"},
        {L"PIRATEDX_TOWN_SHADOW_GROUP_CLIP", L"1"},
        {L"PIRATEDX_TOWN_SHADOW_HLOD", L"0"},
        {L"PIRATEDX_SHIP_LADDER_GPU", L"1"},
        {L"PIRATEDX_TOWN_PREPASS_RESERVE_PACKETS", L"1"},
        {L"PIRATEDX_TOWN_PACKET_STORAGE_REUSE", L"1"},
        {L"PIRATEDX_TOWN_PREPASS_COMPACT_VERTEX", L"1"},
        {L"PIRATEDX_TOWN_ABOARD_PACKETS", L"1"},
        {L"PIRATEDX_TOWN_SHARED_SURFACE", L"1"},
    };
    for (const auto& setting : settings)
    {
        SetLastError(ERROR_SUCCESS);
        const DWORD length = GetEnvironmentVariableW(setting.name, nullptr, 0);
        // Preserve every explicit override, including malformed/empty values:
        // the original feature parser continues to own their interpretation.
        if (!length && GetLastError() == ERROR_ENVVAR_NOT_FOUND &&
            !SetEnvironmentVariableW(setting.name, setting.value))
            throw std::runtime_error("Unable to initialize town Release options.");
    }
    return true;
#endif
}
// Non-inline, ordered initialization in pirate_game.cpp, before feature headers.
static const bool applied = Apply();
}
