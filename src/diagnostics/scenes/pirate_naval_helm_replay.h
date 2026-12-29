#pragma once

// Opt-in input fixture for an ordinary, isolated saved voyage. Never sends OS
// input or changes a pose, encounter, damage, reward, save, or test-mode flag.
namespace NavalHelmReplay
{
struct Clip
{
    uint64_t sequence = 0, voyage = 0;
    uint32_t encounter = 0;
    int phase = 0, milliseconds = 0, throttle = 0, rudder = 0;
};
std::filesystem::path inbox;
uint64_t profileVoyage = 0, seen = 0, expires = 0, pollAt = 0;
Clip active;
bool enabled = false;
const char* status = "disabled";

bool ReadClip(Clip& clip)
{
    // Read one bounded file snapshot while allowing the producer to atomically
    // replace its directory entry. A replacement never tears this open handle.
    const HANDLE file = CreateFileW(inbox.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    char bytes[256]{};
    DWORD read = 0;
    const bool valid = GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= 256 &&
        ReadFile(file, bytes, static_cast<DWORD>(size.QuadPart), &read, nullptr) &&
        read == static_cast<DWORD>(size.QuadPart);
    CloseHandle(file);
    if (!valid) return false;
    std::istringstream in(std::string(bytes, read));
    std::string extra;
    return static_cast<bool>(in >> clip.sequence >> clip.voyage >> clip.encounter >> clip.phase >>
        clip.milliseconds >> clip.throttle >> clip.rudder) && !(in >> extra);
}

void Cancel(const char* reason)
{
    if (!expires) return;
    expires = 0;
    status = reason;
}

void ManualTakeover()
{
    if (!enabled) return;
    // Drain an as-yet unpolled command as well: closing a menu or refocusing
    // must not turn an input submitted while blocked into a delayed action.
    Clip pending;
    if (ReadClip(pending)) seen = std::max(seen, pending.sequence);
    Cancel("manual_input_or_window_exit");
}

bool ContextMatches(const Clip& clip)
{
    return g_game.flow == GameFlow::Playing && g_game.mode == PlayerMode::ShipSteering &&
        g_game.scene == SceneKind::WorldMap && !PirateSave::IsTemporaryVoyage() &&
        g_game.progression.id == profileVoyage && clip.voyage == profileVoyage &&
        clip.encounter == g_formalNavalEncounterId && clip.phase == static_cast<int>(g_game.shipBattlePhase) &&
        g_game.shipBattlePhase != ShipBattlePhase::Sighting &&
        g_game.shipBattlePhase != ShipBattlePhase::Preparation &&
        g_game.shipBattlePhase != ShipBattlePhase::VictoryChoice &&
        g_game.playerHealth > 0 && g_game.ship.hull > 0 &&
        !g_game.pauseMenuOpen && !g_navalWheel.open && !g_game.inventoryOpen &&
        !g_game.shopOpen && !g_game.lootContainerOpen && !g_game.saveMenuOpen &&
        !g_game.narrative.open && !g_game.arrivalTransitionActive && !g_game.debugPanelOpen &&
        !g_game.mapWeatherOpen && !g_game.playerGrappleActive && !g_game.playerGrappleFiring &&
        !g_game.playerGrappleRetracting &&
        g_renderer.hwnd && GetForegroundWindow() == g_renderer.hwnd;
}

void Frame()
{
    static bool initialized = false;
    if (!initialized)
    {
        initialized = true;
        wchar_t option[2]{};
        if (GetEnvironmentVariableW(L"PIRATEDX_NAVAL_HELM_REPLAY", option, 2) != 1 || option[0] != L'1') return;
        // Relative/default save paths never qualify. Only the preparation tool
        // creates this marker inside a freshly allocated disposable profile.
        const auto marker = PirateSave::ProfilePath("naval_helm_fixture.txt");
        if (!marker.is_absolute()) return;
        std::ifstream in(marker);
        std::string magic, extra;
        if (!(in >> magic >> profileVoyage) || magic != "NAVAL_HELM_V1" || !profileVoyage || (in >> extra)) return;
        inbox = marker.parent_path() / "naval_helm_input.txt";
        Clip old;
        if (ReadClip(old)) seen = old.sequence; // Never replay an old command on process restart.
        enabled = true;
        status = "idle";
    }
    if (!enabled) return;
    const uint64_t now = GetTickCount64();
    if (expires && (!ContextMatches(active) || now >= expires))
        Cancel(now >= expires ? "expired" : "context_changed");
    if (now < pollAt) return;
    pollAt = now + 100;
    Clip next;
    if (!ReadClip(next)) { Cancel("missing_or_invalid_input"); return; }
    if (next.sequence <= seen) return;
    seen = next.sequence; // Rejected commands are consumed, never deferred until a menu closes.
    Cancel("replaced");
    if (next.milliseconds < 1 || next.milliseconds > 10000 ||
        next.throttle < -1 || next.throttle > 1 || next.rudder < -1 || next.rudder > 1 ||
        !ContextMatches(next)) { status = "rejected"; return; }
    for (int key : std::array<int, 8>{'W', 'A', 'S', 'D', VK_SPACE, VK_SHIFT, VK_CONTROL, VK_MENU})
        if (IsPhysicalKeyDown(key)) { status = "manual_input"; return; }
    active = next;
    expires = now + static_cast<uint64_t>(next.milliseconds);
    status = "active";
}
}

void DiscardPendingNavalHelmReplay()
{
    NavalHelmReplay::ManualTakeover();
}

void ApplyNavalHelmReplay(float& throttle, float& rudder)
{
    using namespace NavalHelmReplay;
    if (!expires) return;
    // Recheck at the actual input-consumption point, including physics substeps.
    if (GetTickCount64() >= expires || !ContextMatches(active)) { Cancel("context_changed"); return; }
    for (int key : std::array<int, 8>{'W', 'A', 'S', 'D', VK_SPACE, VK_SHIFT, VK_CONTROL, VK_MENU})
        if (IsPhysicalKeyDown(key)) { Cancel("manual_input"); return; }
    throttle = static_cast<float>(active.throttle);
    rudder = static_cast<float>(active.rudder);
}
