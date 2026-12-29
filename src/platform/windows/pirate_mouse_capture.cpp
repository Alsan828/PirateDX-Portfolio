#include "pirate_mouse_capture.h"

namespace PirateMouseCapture
{
void Controller::ResetPendingMoves() noexcept
{
    messageCutoffPending_ = false;
}

bool Controller::MovePredatesCapture()
{
    if (!messageCutoffPending_)
        return false;

    // Message timestamps and tick counts share the boot-time clock. Unsigned
    // subtraction handles DWORD wrap for intervals shorter than 2^31 ms.
    // A long suspension retires the guard so a new move cannot remain blocked.
    if (GetTickCount64() - messageCutoff_ < 0x80000000ULL)
    {
        const DWORD delta = static_cast<DWORD>(GetMessageTime()) - static_cast<DWORD>(messageCutoff_);
        if (delta == 0 || delta >= 0x80000000UL)
            return true;
    }
    messageCutoffPending_ = false;
    return false;
}

void Controller::ForgetLostCapture(bool& active)
{
    messageCutoffPending_ = false;
    active = false;
    while (ShowCursor(TRUE) < 0)
    {
    }
}

void Controller::Recenter(HWND window, POINT& lastPosition)
{
    RECT rect{};
    GetClientRect(window, &rect);
    POINT center{(rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2};
    ClientToScreen(window, &center);
    SetCursorPos(center.x, center.y);
    lastPosition = center;
}

void Controller::Apply(HWND window, bool capture, bool& active, POINT& lastPosition)
{
    messageCutoffPending_ = capture;
    if (capture)
        messageCutoff_ = GetTickCount64();
    active = capture;
    while (capture && ShowCursor(FALSE) >= 0)
    {
    }
    while (!capture && ShowCursor(TRUE) < 0)
    {
    }
    if (capture)
    {
        // Mouse capture does not restore keyboard focus. Only refocus a window
        // already in the foreground; another application's focus stays its own.
        if (GetForegroundWindow() == window)
            SetFocus(window);
        SetCapture(window);
        Recenter(window, lastPosition);
        // Include menu moves queued before the recenter. WM_MOUSEMOVE may be
        // coalesced, so do not wait for a particular center-coordinate message.
        messageCutoff_ = GetTickCount64();
    }
    else
    {
        ReleaseCapture();
    }
}
} // namespace PirateMouseCapture
