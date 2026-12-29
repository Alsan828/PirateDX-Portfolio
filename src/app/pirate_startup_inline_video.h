#pragma once
#include <windows.h>
#include <filesystem>

// Optional presentation inside the actual game loading HWND. No renderer,
// scene, gameplay, save, or GPU-ready ownership is transferred to this module.
namespace PirateStartupInlineVideo
{
// Configure only. Does not create a visible window or launch a media worker.
// Missing media and explicit native diagnostics fail open to ordinary loading.
bool Start(HINSTANCE instance, const std::filesystem::path& moviePath) noexcept;

// Call on the actual game HWND's UI thread before expensive initial loading.
// Creates a full-client WS_CHILD surface on that SAME thread and shows the
// existing game HWND. The media worker targets it without owning any HWND.
bool AttachLoadingWindow(HWND actualGameWindow, int showCommand) noexcept;

// Service only this loading phase at existing initialization boundaries.
// Large synchronous resource calls retain their original ownership and order.
void PumpLoadingWindow(HWND actualGameWindow) noexcept;

// Suppress every legacy loading draw/Present while this is true. On the owning
// UI thread this also retires a completed movie's child surface before fallback.
bool IsPresenting() noexcept;
bool IsActive() noexcept; // Menu/startup music suppression; same presentation scope.

// Call before normal input handling in each actual game WndProc. Handles movie
// paint/maintenance and consumes loading input. Size/focus/DPI messages are
// observed but remain available to the original handlers. Close is deferred to
// genuine loading's safe completion boundary. Two distinct Space presses with
// an intervening release within 450 ms skip; Esc/Enter never skip.
bool HandleLoadingInput(HWND window, UINT message, WPARAM wParam, LPARAM lParam) noexcept;

// Genuine backend load-complete hook; preserves the full movie unless skipped,
// ended or failed. Pumps main UI/teardown. False means leave startup safely.
bool FinishLoading(HWND actualGameWindow) noexcept;
bool CancelRequested() noexcept;

// Stop only this worker, wait at most timeoutMs (capped at 5 seconds), then
// destroy its child surface on its UI-owner thread. Never force-kills anything.
// A timeout retains independently owned media state; a later UI call can reap.
bool Stop(DWORD timeoutMs = 5000) noexcept;

// Call BEFORE an actual loading HWND is destroyed or its native owner unwinds.
// A joined player releases the binding; a stuck teardown preserves the same
// HWNDs under independent closing procedures until process exit. False is a
// fatal application-exit path: no DestroyWindow, class unregister or fallback.
bool ReleaseLoadingWindow(HWND actualGameWindow) noexcept;
bool FatalTeardownRequested() noexcept;
bool FinalizeStartup() noexcept; // Application scope cleanup, including a loading exception.
}
