#include "pirate_ime_context.h"

namespace PirateIme
{
BorrowedContext::BorrowedContext(HWND window) : window_(window), context_(ImmGetContext(window)) {}

BorrowedContext::~BorrowedContext()
{
    Release();
}

HIMC BorrowedContext::Get() const noexcept
{
    return context_;
}

void BorrowedContext::Release()
{
    if (context_)
    {
        ImmReleaseContext(window_, context_);
        context_ = nullptr;
    }
}

bool WindowContexts::AttachOwned(HWND window)
{
    if (!window)
        return false;
    if (!owned_)
        owned_ = ImmCreateContext();
    if (!owned_)
        return false;
    {
        const BorrowedContext current(window);
        if (current.Get() == owned_)
            return true;
    }
    const HIMC previous = ImmAssociateContext(window, owned_);
    if (!previous_ && previous != owned_)
        previous_ = previous;
    const BorrowedContext attached(window);
    return attached.Get() != nullptr;
}

void WindowContexts::DetachWindow(HWND window, bool saveMainWindowContext)
{
    if (!window)
        return;
    {
        const BorrowedContext context(window);
        if (!context.Get())
            return;
        ImmNotifyIME(context.Get(), NI_COMPOSITIONSTR, CPS_CANCEL, 0);
    }
    // Detach key processing without changing the user's selected IME mode.
    const HIMC previous = ImmAssociateContext(window, nullptr);
    if (saveMainWindowContext && !mainWindowSaved_)
    {
        mainWindow_ = previous;
        mainWindowSaved_ = true;
    }
}

void WindowContexts::DetachNativeControl(HWND window)
{
    DetachWindow(window, false);
}

void WindowContexts::DetachMainWindow(HWND window)
{
    DetachWindow(window, true);
}

void WindowContexts::RestoreMainWindow(HWND window)
{
    {
        const BorrowedContext current(window);
        if (current.Get())
            return;
    }
    if (mainWindowSaved_ && mainWindow_)
        ImmAssociateContext(window, mainWindow_);
    else
        ImmAssociateContextEx(window, nullptr, IACE_DEFAULT);
}

void WindowContexts::OpenNameInput(HWND window)
{
    AttachOwned(window);
    const BorrowedContext context(window);
    if (context.Get())
    {
        ImmSetOpenStatus(context.Get(), TRUE);
        return;
    }
    // A shell, overlay or focus transition may leave the target unassociated.
    // Re-query after the default association even if AttachOwned reported failure.
    ImmAssociateContextEx(window, nullptr, IACE_DEFAULT);
    const BorrowedContext fallback(window);
    if (fallback.Get())
        ImmSetOpenStatus(fallback.Get(), TRUE);
}

void WindowContexts::RestoreNativeControlBeforeDestroy(HWND window)
{
    if (window && IsWindow(window) && owned_)
        ImmAssociateContext(window, previous_);
}

void WindowContexts::FinishShutdown(HWND mainWindow, NameInputHost nameInputHost)
{
    // If native EDIT creation failed, owned_ was attached to the main window.
    // This branch takes priority: mainWindow_ can then refer to owned_ itself.
    if (owned_ && nameInputHost == NameInputHost::MainWindow)
        ImmAssociateContext(mainWindow, previous_);
    else if (mainWindowSaved_)
        ImmAssociateContext(mainWindow, mainWindow_);
    mainWindow_ = nullptr;
    mainWindowSaved_ = false;
    if (owned_)
    {
        ImmDestroyContext(owned_);
        owned_ = nullptr;
        previous_ = nullptr;
    }
}
} // namespace PirateIme
