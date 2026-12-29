#include "pirate_window_mode.h"

#include <map>
#include <memory>

namespace PirateWindowMode
{
namespace
{
struct Mode
{
    bool windowed = false;
    bool enterHeld = false;
    bool suppressReturnChars = false;
    bool placementSaved = false;
    WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
};
std::map<HWND, std::shared_ptr<Mode>> modes;

bool SetStyle(HWND window, LONG_PTR style) noexcept
{
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR previous = SetWindowLongPtrW(window, GWL_STYLE, style);
    return previous != 0 || GetLastError() == ERROR_SUCCESS;
}

bool Toggle(HWND window, Mode& mode, FullscreenHandler applyFullscreen) noexcept
{
    if (!IsWindow(window) || IsIconic(window) || GetForegroundWindow() != window)
        return false;
    MONITORINFO monitor{sizeof(MONITORINFO)};
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
        return false;
    WINDOWPLACEMENT oldPlacement{sizeof(WINDOWPLACEMENT)};
    if (!GetWindowPlacement(window, &oldPlacement))
        return false;
    const LONG_PTR oldStyle = GetWindowLongPtrW(window, GWL_STYLE);
    const Mode previous = mode;

    // Publish the desired mode before synchronous style/size/activation
    // messages. Existing fullscreen maintenance must not undo windowing.
    if (!mode.windowed)
    {
        mode.windowed = true;
        const LONG_PTR style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | (oldStyle & WS_VISIBLE);
        if (SetStyle(window, style))
        {
            if (mode.placementSaved)
            {
                if (SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOOWNERZORDER) &&
                    SetWindowPlacement(window, &mode.placement))
                    return true;
            }
            else
            {
                // A physical outer rectangle on the current monitor's work
                // area gives the first window a title bar and resizing room.
                const RECT& work = monitor.rcWork;
                const int width = (work.right - work.left) * 4 / 5;
                const int height = (work.bottom - work.top) * 4 / 5;
                if (width > 0 && height > 0 &&
                    SetWindowPos(window, HWND_NOTOPMOST, work.left + ((work.right - work.left) - width) / 2,
                                 work.top + ((work.bottom - work.top) - height) / 2, width, height,
                                 SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW))
                    return true;
            }
        }
    }
    else
    {
        mode.placement = oldPlacement;
        mode.placementSaved = true;
        mode.windowed = false;
        // Remove a maximized window's show state before the original popup
        // policy applies the actual monitor rectangle. Remember it for return.
        if (IsZoomed(window))
            ShowWindow(window, SW_RESTORE);
        applyFullscreen(window, GetForegroundWindow() == window);
        if (GetWindowLongPtrW(window, GWL_STYLE) & WS_POPUP)
            return true;
    }

    // Failed Win32 transitions leave the previous authority and placement.
    mode = previous;
    SetStyle(window, oldStyle);
    SetWindowPos(window, previous.windowed ? HWND_NOTOPMOST : HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    SetWindowPlacement(window, &oldPlacement);
    return false;
}

} // namespace

bool IsWindowed(HWND window) noexcept
{
    const auto found = modes.find(window);
    return found != modes.end() && found->second->windowed;
}

bool Handle(HWND window, UINT message, WPARAM key, LPARAM bits, FullscreenHandler applyFullscreen) noexcept
{
    if (message == WM_NCDESTROY)
    {
        modes.erase(window);
        return false;
    }
    const auto found = modes.find(window);
    // A synchronous style/resize callback may retire the HWND. The local
    // owner keeps its mode alive until this shortcut has returned.
    auto owner = found == modes.end() ? std::shared_ptr<Mode>{} : found->second;
    if (owner && (message == WM_SETFOCUS || (message == WM_ACTIVATEAPP && key)))
    {
        if (!(GetAsyncKeyState(VK_RETURN) & 0x8000))
            owner->enterHeld = false;
    }
    if (key != VK_RETURN)
        return false;
    const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    const bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
    const bool character = message == WM_CHAR || message == WM_SYSCHAR;
    if (!down && !up && !character)
        return false;
    const bool alt = (static_cast<ULONG_PTR>(bits) & (ULONG_PTR{1} << 29u)) != 0;
    const bool repeated = (static_cast<ULONG_PTR>(bits) & (ULONG_PTR{1} << 30u)) != 0;

    if (down && message == WM_SYSKEYDOWN && alt)
    {
        try
        {
            if (!owner)
            {
                owner = std::make_shared<Mode>();
                modes.emplace(window, owner);
            }
            auto& mode = *owner;
            // The existing video pump can consume a normal Return key-up.
            // Win32 bit 30 still authenticates a subsequent independent down.
            const bool fresh = !repeated;
            mode.enterHeld = true;
            mode.suppressReturnChars = true;
            if (fresh)
                Toggle(window, mode, applyFullscreen);
        }
        catch (...)
        {
        } // Never turn a window shortcut into a game transaction.
        return true;
    }
    if (!owner)
        return false;
    auto& mode = *owner;
    if (down && !repeated)
    {
        mode.enterHeld = false;
        mode.suppressReturnChars = false;
        return false;
    }
    if (down && mode.enterHeld)
        return true;
    if (up && mode.enterHeld)
    {
        mode.enterHeld = false;
        return true;
    }
    // TranslateMessage can queue a Return character behind its key-up. Keep
    // suppressing that orphan until the next genuine ordinary Return press.
    if (character && (mode.suppressReturnChars || alt))
        return true;
    return false;
}

bool HandleChild(HWND child, UINT message, WPARAM key, LPARAM bits, FullscreenHandler applyFullscreen) noexcept
{
    switch (message)
    {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_CHAR:
    case WM_SYSCHAR:
        return Handle(GetParent(child), message, key, bits, applyFullscreen);
    default:
        return false; // A child destroy never retires its actual game parent.
    }
}
} // namespace PirateWindowMode
