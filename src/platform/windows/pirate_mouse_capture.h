#pragma once

#include <windows.h>

namespace PirateMouseCapture
{
// UI-thread capture mechanics. The caller owns the capture flag and screen-space
// pointer position; scene, camera and diagnostic policies stay in the application.
class Controller
{
  public:
    // Publish active before focus/capture messages can re-enter the application.
    // lastPosition is updated after recentering, at the original dispatch boundary.
    void Apply(HWND window, bool capture, bool& active, POINT& lastPosition);

    // Windows transferred capture elsewhere: reveal the cursor without releasing
    // the new owner's capture. This is deliberately different from Apply(false).
    void ForgetLostCapture(bool& active);

    // Reset only the queued-move guard, without touching cursor/focus/capture.
    void ResetPendingMoves() noexcept;
    bool MovePredatesCapture();

    // Ordinary camera moves share the physical recenter operation, but must not
    // start a new capture epoch or discard subsequent queued movement.
    static void Recenter(HWND window, POINT& lastPosition);

  private:
    ULONGLONG messageCutoff_ = 0;
    bool messageCutoffPending_ = false;
};
} // namespace PirateMouseCapture
