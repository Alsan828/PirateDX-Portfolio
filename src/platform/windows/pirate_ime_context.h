#pragma once

#include <windows.h>
#include <imm.h>

namespace PirateIme
{
// A temporary ImmGetContext borrow. Releasing access never destroys the HIMC.
// Use Release before callbacks or association changes that must outlive the borrow.
class BorrowedContext
{
  public:
    explicit BorrowedContext(HWND window);
    ~BorrowedContext();
    BorrowedContext(const BorrowedContext&) = delete;
    BorrowedContext& operator=(const BorrowedContext&) = delete;
    BorrowedContext(BorrowedContext&&) = delete;
    BorrowedContext& operator=(BorrowedContext&&) = delete;

    HIMC Get() const noexcept;
    void Release();

  private:
    HWND window_ = nullptr;
    HIMC context_ = nullptr;
};

enum class NameInputHost
{
    NativeControl,
    MainWindow
};

// UI-thread ownership and associations only. The application chooses when text
// input is allowed and keeps policy re-entry suppressed throughout shutdown.
class WindowContexts
{
  public:
    WindowContexts() = default;
    // Explicit shutdown is required while the host HWND is still valid. A global
    // object's destructor must not reach back into the Windows message lifecycle.
    ~WindowContexts() = default;
    WindowContexts(const WindowContexts&) = delete;
    WindowContexts& operator=(const WindowContexts&) = delete;
    WindowContexts(WindowContexts&&) = delete;
    WindowContexts& operator=(WindowContexts&&) = delete;

    bool AttachOwned(HWND window);
    void DetachNativeControl(HWND window);
    void DetachMainWindow(HWND window);
    void RestoreMainWindow(HWND window);
    void OpenNameInput(HWND window);

    // Shutdown has two phases: restore the child association, destroy the native
    // control in the host, then restore the main association and destroy owned HIMC.
    void RestoreNativeControlBeforeDestroy(HWND window);
    // Capture the host kind before destroying the control. A child HWND may have
    // already died even though native subclassing originally succeeded.
    void FinishShutdown(HWND mainWindow, NameInputHost nameInputHost);

  private:
    void DetachWindow(HWND window, bool saveMainWindowContext);

    HIMC owned_ = nullptr;
    HIMC previous_ = nullptr;   // Borrowed association displaced by owned_.
    HIMC mainWindow_ = nullptr; // Borrowed; never passed to ImmDestroyContext.
    bool mainWindowSaved_ = false;
};
} // namespace PirateIme
