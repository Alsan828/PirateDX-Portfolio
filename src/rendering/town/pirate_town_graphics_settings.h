#pragma once

// User preferences are separate from voyage saves. Tests use an isolated file.
namespace TownGraphicsSettings
{
struct Preferences { int quality = 0, clouds = -1, reflection = 0, water = -1; };
inline Preferences normalPreferences;
inline bool temporary = false;
inline const char* storageStatus = "not_loaded";
inline uint64_t generation = 0, frame = 0, changedFrame = 0;
inline TownPerfClock::time_point changedAt{};
inline bool transitionInitialized = false;
inline std::array<int64_t, 9> previous{};
inline Preferences Current() { return {g_game.townQuality, g_game.townCloudPrecision, g_game.townReflectionPrecision, g_game.townWaterQuality}; }
inline bool Valid(const Preferences& value)
{
    return value.quality >= 0 && value.quality <= 2 &&
        (value.clouds == -1 || value.clouds == 0 || value.clouds == 2 || value.clouds == 3) &&
        value.reflection >= 0 && value.reflection <= 2 && value.water >= -1 && value.water <= 2;
}
inline void Apply(const Preferences& value)
{
    g_game.townQuality = value.quality;
    g_game.townCloudPrecision = value.clouds;
    g_game.townReflectionPrecision = value.reflection;
    g_game.townWaterQuality = value.water;
}
inline int ReflectionEnvironment()
{
    static const int value = [] {
        wchar_t text[8]{};
        const DWORD length = GetEnvironmentVariableW(L"PIRATEDX_TOWN_REFLECTION_TARGET", text, 8);
        return length == 1 && text[0] >= L'0' && text[0] <= L'2' ? text[0] - L'0' : -1;
    }();
    return value;
}
inline bool ReflectionTestOverride()
{
    return g_townGameplayTestActive && !g_townFormalPerformanceValidation && ReflectionEnvironment() >= 0;
}
inline bool CaptureConflict()
{
    static const bool conflict = [] {
        for (const auto* flag : {   L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE",
            L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE", L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE"})
            if (TownEnvironmentFlag(flag, false)) return true;
        return false;
    }();
    return conflict;
}
inline bool CanEdit()
{
    return !CaptureConflict() && !g_townVisualLab.enabled && !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled;
}
inline std::filesystem::path Path(bool test)
{
    wchar_t uiDirectory[2048]{},uiProfile[2048]{};
    GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",uiDirectory,2048);
    GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",uiProfile,2048);
    if(uiDirectory[0]&&std::wstring(uiDirectory)==uiProfile&&std::wstring(uiDirectory).find(L"ui_validation")!=std::wstring::npos)
        return std::filesystem::path(uiDirectory)/L"graphics_settings.txt";

    if (test)
    {
        wchar_t value[32768]{};
        const DWORD size = GetEnvironmentVariableW(L"PIRATEDX_TOWN_GRAPHICS_SETTINGS_FILE", value, static_cast<DWORD>(std::size(value)));
        if (size && size < std::size(value))
        {
            // An explicit test path may persist across processes, but cannot
            // escape the workspace through '..', a junction or a symlink.
            std::error_code error;
            const auto workingDirectory = std::filesystem::current_path(error);
            if (error) return {};
            const auto base = std::filesystem::weakly_canonical(workingDirectory / "workspace", error);
            if (error) return {};
            const auto target = std::filesystem::weakly_canonical(std::filesystem::path(value), error);
            if (error || target.extension() != L".txt") return {};
            auto a = base.begin(), b = target.begin();
            for (; a != base.end(); ++a, ++b)
                if (b == target.end() || _wcsicmp(a->c_str(), b->c_str()) != 0) return {};
            return b != target.end() ? target : std::filesystem::path{};
        }
        if (size) return {};
        return TownPerformanceDirectory() / "graphics_settings.txt";
    }
    wchar_t module[32768]{};
    const DWORD size = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
    if (!size || size >= std::size(module)) return {};
    return std::filesystem::path(module).parent_path() / "PirateDX_graphics_settings.txt";
}
inline Preferences Read(bool test)
{
    Preferences value;
    const auto path = Path(test);
    if (path.empty()) { storageStatus = "invalid_path"; return value; }
    std::ifstream in(path);
    if (!in) { storageStatus = "defaults"; return value; }
    std::string magic, trailing;
    int version = 0;
    if (!(in >> magic >> version >> value.quality >> value.clouds >> value.reflection >> value.water) ||
        magic != "PIRATEDX_GRAPHICS" || version != 2 || !Valid(value) || (in >> trailing))
    { storageStatus = "invalid_file_defaults"; return {}; }
    storageStatus = "loaded";
    return value;
}
inline void Initialize()
{
    normalPreferences = Read(g_townFormalPerformanceValidation);
    Apply(normalPreferences);
}
inline void BeginTemporary()
{
    if (!temporary) normalPreferences = Current();
    temporary = true;
    Apply(Read(true));
}
inline void EndTemporary()
{
    if (!temporary) return;
    Apply(normalPreferences);
    temporary = false;
}
inline void Save()
{
    if (!CanEdit()) return;
    const bool test = g_townGameplayTestActive || g_townFormalPerformanceValidation || g_navalTestActive || g_directGameplaySession;
    const auto path = Path(test);
    if (path.empty() || !Valid(Current())) { storageStatus = "invalid_path_or_value"; return; }
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) { storageStatus = "write_failed"; return; }
    auto pending = path;
    pending += L"." + std::to_wstring(GetCurrentProcessId()) + L".writing";
    {
        std::ofstream out(pending, std::ios::trunc);
        out << "PIRATEDX_GRAPHICS 2\n" << g_game.townQuality << ' ' << g_game.townCloudPrecision << ' '
            << g_game.townReflectionPrecision << ' ' << g_game.townWaterQuality << '\n';
        out.close();
        if (!out) { storageStatus = "write_failed"; std::filesystem::remove(pending, error); return; }
    }
    if (!MoveFileExW(pending.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    { storageStatus = "write_failed"; std::filesystem::remove(pending, error); return; }
    storageStatus = test ? "saved_temporary" : "saved";
    if (!test) normalPreferences = Current();
}
inline bool BeginFrame(bool renderChoiceChanged)
{
    ++frame;
    const std::array<int64_t, 9> current = {g_game.townQuality, g_game.townCloudPrecision,
        g_game.townReflectionPrecision, TownShadowRequestedQuality(), CloudVolume::RequestedDivisor(),
        g_game.worldSeed, g_game.activeWorldIslandIndex, TownPerformanceFeatureScope(), g_game.townWaterQuality};
    const bool changed = transitionInitialized && (previous != current || renderChoiceChanged);
    previous = current; transitionInitialized = true;
    if (changed) { ++generation; changedFrame = frame; changedAt = TownPerfClock::now(); }
    return changed;
}
inline bool Settling()
{
    return changedAt != TownPerfClock::time_point{} && TownPerfClock::now() - changedAt < std::chrono::seconds(2);
}
}
