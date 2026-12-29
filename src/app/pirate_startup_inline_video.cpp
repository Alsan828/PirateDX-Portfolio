#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "pirate_startup_inline_video.h"

#include <mfapi.h>
#include <mfplay.h>
#include <evr.h>
#include <objbase.h>
#include <process.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <system_error>

#pragma comment(lib, "mfplay.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// Primary API references and old-module source hashes are in SOURCE_PROVENANCE.json.
// Both actual game parent and its disabled child surface belong to the main UI
// thread. The media worker has NO visible/parented window, so it does not attach
// its input queue to the main thread or ask the main thread to service callbacks.
namespace PirateStartupInlineVideo
{
namespace
{
using Microsoft::WRL::ComPtr;
constexpr wchar_t kSurfaceClass[] = L"PirateDXInlineStartupVideoSurface";
constexpr UINT_PTR kMaintenanceTimer = 0x50535631u;
constexpr UINT kMaintenanceMessage = WM_APP + 0x375u; // Optional main-thread maintenance, never posted by worker.
constexpr DWORD kOpenDeadlineMs = 10000;
constexpr DWORD kPlaybackDeadlineMs = 60000;
constexpr DWORD kFinishDeadlineMs = kOpenDeadlineMs + kPlaybackDeadlineMs + 5000;
constexpr DWORD kDoubleSpaceMs = 450;

struct State
{
    HINSTANCE instance = nullptr;
    std::wstring path;
    DWORD ownerThread = 0;
    HWND gameWindow = nullptr; // Main-thread-only ownership fields.
    HWND surface = nullptr;
    bool surfaceClassOwned = false;
    bool addedClipChildren = false;
    bool startupPhase = false;
    bool mediaAvailable = false;
    bool uiDestroying = false;
    bool uiCreating = false;
    bool uiCleanupBusy = false;
    bool surfaceRetired = false;
    bool firstSpaceValid = false;
    bool spaceDown = false;
    bool spaceMustRelease = false;
    DWORD firstSpaceTime = 0;
    unsigned protectedKeysHeld = 0;

    // Immutable target handles are published before the worker starts. Normal
    // destruction happens only AFTER worker completion. Unexpected HWND death
    // flips the alive bits and signals stop; the worker never posts to a HWND.
    HWND mediaParent = nullptr;
    HWND mediaTarget = nullptr;
    HANDLE wake = nullptr;
    HANDLE completed = nullptr;
    HANDLE worker = nullptr;
    std::atomic<bool> parentAlive{false};
    std::atomic<bool> surfaceAlive{false};
    std::atomic<bool> stop{false};
    std::atomic<bool> updateVideo{false};
    std::atomic<bool> active{false};
    std::atomic<bool> presenting{false};
    std::atomic<bool> finished{false};
    std::atomic<bool> observedActive{true};
    std::atomic<bool> observedMinimized{false};

    ~State()
    {
        // Worker retains State independently if a bounded stop cannot join.
        // This destructor never owns a window or touches a COM interface.
        if (worker) CloseHandle(worker);
        if (wake) CloseHandle(wake);
        if (completed) CloseHandle(completed);
    }
};

std::mutex g_mutex;
std::shared_ptr<State> g_state;
std::atomic<bool> g_cancelled{false};
std::atomic<bool> g_teardownExit{false};

// A timed-out player's existing target remains valid until process exit.
// Neither procedure reads State, game stack storage, or module globals, so
// process static destruction cannot leave a dangling window callback.
LRESULT CALLBACK ClosingProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_CLOSE) return 0;
    if (message == WM_ERASEBKGND) return 1;
    if (message == WM_PAINT)
    {
        PAINTSTRUCT paint{};
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void RetainWindowUntilProcessExit(HWND window) noexcept
{
    if (!window || !IsWindow(window)) return;
    // Losing this same-thread replacement would leave an application stack
    // callback alive. Do not unwind that stack after an invariant failure.
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR oldProc = SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(ClosingProc));
    if (!oldProc && GetLastError() != ERROR_SUCCESS) std::abort();
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR oldData = SetWindowLongPtrW(window, GWLP_USERDATA, 0);
    if (!oldData && GetLastError() != ERROR_SUCCESS) std::abort();
}

std::shared_ptr<State> Snapshot() noexcept
{
    try { const std::lock_guard<std::mutex> lock(g_mutex); return g_state; }
    catch (...) { return {}; }
}

void RequestStop(const std::shared_ptr<State>& state) noexcept
{
    if (!state) return;
    state->stop.store(true, std::memory_order_release);
    if (state->wake) SetEvent(state->wake);
}

void RequestCancel(const std::shared_ptr<State>& state) noexcept
{
    g_cancelled.store(true, std::memory_order_release);
    RequestStop(state);
}

bool OwnedByThisThread(HWND window) noexcept
{
    DWORD process = 0;
    const DWORD thread = window ? GetWindowThreadProcessId(window, &process) : 0;
    return thread == GetCurrentThreadId() && process == GetCurrentProcessId() && IsWindow(window);
}

unsigned ProtectedKey(WPARAM key) noexcept
{
    return key == VK_SPACE ? 1u : key == VK_ESCAPE ? 2u : key == VK_RETURN ? 4u : 0u;
}

void ResetDoubleSpace(State& state) noexcept
{
    state.firstSpaceValid = false;
    state.firstSpaceTime = 0;
    state.spaceDown = false;
    // A key held across attach/focus restoration is not a new first press.
    // Its key-up (or an observed released key on focus restoration) must occur
    // before the next distinct down can start a two-press sequence.
    state.spaceMustRelease = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
}

bool OrdinaryInput(UINT message) noexcept
{
    switch (message)
    {
    case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR: case WM_DEADCHAR: case WM_UNICHAR:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
    case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK:
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        return true;
    default:
        return false;
    }
}

void EnsureClipChildren(State& state) noexcept
{
    if (!state.surface || !OwnedByThisThread(state.gameWindow)) return;
    const LONG_PTR style = GetWindowLongPtrW(state.gameWindow, GWL_STYLE);
    if (!(style & WS_CLIPCHILDREN)) SetWindowLongPtrW(state.gameWindow, GWL_STYLE, style | WS_CLIPCHILDREN);
}

void FitSurface(State& state) noexcept
{
    if (!state.surface || !OwnedByThisThread(state.gameWindow)) return;
    RECT client{};
    if (!GetClientRect(state.gameWindow, &client)) return;
    EnsureClipChildren(state);
    SetWindowPos(state.surface, HWND_TOP, 0, 0,
        std::max(1L, client.right - client.left), std::max(1L, client.bottom - client.top),
        SWP_NOACTIVATE);
    state.updateVideo.store(true, std::memory_order_release);
    if (state.wake) SetEvent(state.wake);
}

void DestroySurfaceOnUiThread(State& state) noexcept
{
    if (state.ownerThread != GetCurrentThreadId() || state.uiCleanupBusy || state.surfaceRetired) return;
    // Never destroy a live player's video target; IsActive spans all media cleanup.
    if (state.active.load(std::memory_order_acquire)) return;
    state.uiCleanupBusy = true;
    state.uiDestroying = true;
    if (state.surface && IsWindow(state.surface)) DestroyWindow(state.surface);
    state.surface = nullptr;
    state.surfaceAlive.store(false, std::memory_order_release);
    state.presenting.store(false, std::memory_order_release);
    if (OwnedByThisThread(state.gameWindow))
    {
        KillTimer(state.gameWindow, kMaintenanceTimer);
        if (state.addedClipChildren)
        {
            const LONG_PTR style = GetWindowLongPtrW(state.gameWindow, GWL_STYLE);
            SetWindowLongPtrW(state.gameWindow, GWL_STYLE, style & ~static_cast<LONG_PTR>(WS_CLIPCHILDREN));
        }
        InvalidateRect(state.gameWindow, nullptr, FALSE);
    }
    state.addedClipChildren = false;
    if (state.surfaceClassOwned)
    {
        UnregisterClassW(kSurfaceClass, state.instance);
        state.surfaceClassOwned = false;
    }
    state.uiDestroying = false;
    state.uiCleanupBusy = false;
    state.surfaceRetired = true;
}

void MaintainOnUiThread(const std::shared_ptr<State>& state) noexcept
{
    if (!state || state->ownerThread != GetCurrentThreadId()) return;
    if (state->finished.load(std::memory_order_acquire) &&
        (!state->worker || WaitForSingleObject(state->worker, 0) == WAIT_OBJECT_0))
        DestroySurfaceOnUiThread(*state);
}

LRESULT CALLBACK SurfaceProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* state = reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE)
    {
        state = static_cast<State*>(reinterpret_cast<const CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    }
    if (!state) return DefWindowProcW(window, message, wParam, lParam);
    switch (message)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window, &paint);
        // MFPlay continuously presents on its pipeline thread. Avoid painting
        // over valid frames; black is only for decoder startup/failure fallback.
        if (!state->active.load(std::memory_order_acquire) && dc)
            FillRect(dc, &paint.rcPaint, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        state->updateVideo.store(true, std::memory_order_release);
        if (state->wake) SetEvent(state->wake);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATEANDEAT;
    case WM_NCDESTROY:
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        state->surfaceAlive.store(false, std::memory_order_release);
        if (state->surface == window) state->surface = nullptr;
        if (!state->uiDestroying && !state->uiCreating)
        {
            g_cancelled.store(true, std::memory_order_release);
            state->stop.store(true, std::memory_order_release);
            if (state->wake) SetEvent(state->wake);
        }
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

struct MediaView
{
    const std::shared_ptr<State> state;
    ComPtr<IMFPMediaPlayer> player;
    bool ending = false;
    bool videoReady = false;
    bool muted = true;
    ULONGLONG deadline = 0;
    explicit MediaView(std::shared_ptr<State> value) : state(std::move(value)) {}

    void End() noexcept
    {
        ending = true;
        if (player) player->SetMute(TRUE);
        muted = true;
        SetEvent(state->wake);
    }
    void RefreshAudio() noexcept
    {
        if (!player || ending) return;
        // Read-only HWND observations do not couple input queues or invoke an
        // activation/focus operation on the main thread while loading is busy.
        const bool audible = state->parentAlive.load(std::memory_order_acquire) &&
            state->observedActive.load(std::memory_order_acquire) &&
            !state->observedMinimized.load(std::memory_order_acquire) &&
            GetForegroundWindow() == state->mediaParent && !IsIconic(state->mediaParent);
        if (muted == audible)
        {
            if (FAILED(player->SetMute(audible ? FALSE : TRUE))) { End(); return; }
            muted = !audible;
        }
    }
};

class PlayerCallback final : public IMFPMediaPlayerCallback
{
    std::atomic<ULONG> references_{1};
    MediaView* view_;
public:
    explicit PlayerCallback(MediaView& view) noexcept : view_(&view) {}
    void Detach() noexcept { view_ = nullptr; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID identity, void** result) override
    {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (identity == __uuidof(IUnknown) || identity == __uuidof(IMFPMediaPlayerCallback))
        {
            *result = static_cast<IMFPMediaPlayerCallback*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG remaining = --references_;
        if (!remaining) delete this;
        return remaining;
    }
    void STDMETHODCALLTYPE OnMediaPlayerEvent(MFP_EVENT_HEADER* event) override
    {
        auto* view = view_;
        if (!view || !event || view->ending || !view->player) return;
        if (FAILED(event->hrEvent) || event->eEventType == MFP_EVENT_TYPE_ERROR ||
            event->eEventType == MFP_EVENT_TYPE_ACQUIRE_USER_CREDENTIAL)
        {
            view->End();
            return;
        }
        switch (event->eEventType)
        {
        case MFP_EVENT_TYPE_MEDIAITEM_CREATED:
        {
            const auto* created = MFP_GET_MEDIAITEM_CREATED_EVENT(event);
            BOOL hasVideo = FALSE, selected = FALSE;
            if (!created->pMediaItem || FAILED(created->pMediaItem->HasVideo(&hasVideo, &selected)) ||
                !hasVideo || !selected || FAILED(view->player->SetMediaItem(created->pMediaItem)))
            {
                view->End();
                return;
            }
            break;
        }
        case MFP_EVENT_TYPE_MEDIAITEM_SET:
            if (FAILED(view->player->SetAspectRatioMode(MFVideoARMode_PreservePicture)) ||
                FAILED(view->player->SetBorderColor(RGB(0, 0, 0))))
            {
                view->End();
                return;
            }
            view->RefreshAudio();
            if (!view->ending && FAILED(view->player->Play())) view->End();
            break;
        case MFP_EVENT_TYPE_PLAY:
            view->videoReady = true;
            view->deadline = GetTickCount64() + kPlaybackDeadlineMs;
            break;
        case MFP_EVENT_TYPE_PLAYBACK_ENDED:
            view->End();
            break;
        default:
            break;
        }
    }
};

unsigned __stdcall MediaThread(void* parameter) noexcept
{
    const std::unique_ptr<std::shared_ptr<State>> owner(static_cast<std::shared_ptr<State>*>(parameter));
    const auto state = *owner;
    MediaView view(state);
    ComPtr<PlayerCallback> callback;
    bool comOwned = false, mfOwned = false;
    try
    {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(com)) throw com;
        comOwned = true;
        const HRESULT foundation = MFStartup(MF_VERSION, MFSTARTUP_FULL);
        if (FAILED(foundation)) throw foundation;
        mfOwned = true;
        if (state->stop.load(std::memory_order_acquire) ||
            !state->surfaceAlive.load(std::memory_order_acquire)) throw E_ABORT;
        callback.Attach(new (std::nothrow) PlayerCallback(view));
        if (!callback) throw E_OUTOFMEMORY;
        // The target HWND belongs to the game's UI thread. MFPlay's default
        // callback belongs to THIS media thread and its own internal message
        // loop; no application window is created or parented on this thread.
        const HRESULT created = MFPCreateMediaPlayer(nullptr, FALSE, 0,
            callback.Get(), state->mediaTarget, view.player.GetAddressOf());
        if (FAILED(created)) throw created;
        if (FAILED(view.player->SetMute(TRUE))) throw E_FAIL;
        view.deadline = GetTickCount64() + kOpenDeadlineMs;
        if (FAILED(view.player->CreateMediaItemFromURL(state->path.c_str(), FALSE, 0, nullptr))) throw E_FAIL;
        while (!view.ending && !state->stop.load(std::memory_order_acquire))
        {
            if (!state->surfaceAlive.load(std::memory_order_acquire) ||
                !state->parentAlive.load(std::memory_order_acquire)) { view.End(); break; }
            const ULONGLONG now = GetTickCount64();
            if (now >= view.deadline) { view.End(); break; }
            view.RefreshAudio();
            if (view.videoReady && state->updateVideo.exchange(false, std::memory_order_acq_rel) &&
                FAILED(view.player->UpdateVideo())) { view.End(); break; }
            const DWORD remaining = static_cast<DWORD>(std::min<ULONGLONG>(view.deadline - now, 250));
            const DWORD wait = MsgWaitForMultipleObjectsEx(1, &state->wake, remaining,
                QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (wait == WAIT_FAILED) { view.End(); break; }
            MSG message{};
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                if (message.message == WM_QUIT) { view.End(); break; }
                TranslateMessage(&message);
                DispatchMessageW(&message);
                if (view.ending || state->stop.load(std::memory_order_acquire)) break;
            }
        }
    }
    catch (...) { view.ending = true; }
    if (callback) callback->Detach();
    if (view.player)
    {
        view.player->SetMute(TRUE);
        view.player->Stop();
        view.player->Shutdown();
        view.player.Reset();
    }
    callback.Reset();
    if (mfOwned) MFShutdown();
    if (comOwned) CoUninitialize();
    state->active.store(false, std::memory_order_release);
    state->finished.store(true, std::memory_order_release);
    SetEvent(state->completed);
    return 0;
}

void PumpLoading(const std::shared_ptr<State>& state, bool& sawQuit, int& quitCode) noexcept
{
    if (g_teardownExit.load(std::memory_order_acquire)) return;
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        if (message.message == WM_QUIT)
        {
            sawQuit = true;
            quitCode = static_cast<int>(message.wParam);
            RequestCancel(state);
            break;
        }
        if (message.hwnd == state->gameWindow && OrdinaryInput(message.message) &&
            HandleLoadingInput(state->gameWindow, message.message, message.wParam, message.lParam)) continue;
        if (message.hwnd && IsChild(state->gameWindow, message.hwnd) && OrdinaryInput(message.message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
        MaintainOnUiThread(state);
        if (!OwnedByThisThread(state->gameWindow)) RequestCancel(state);
        if (g_cancelled.load(std::memory_order_acquire)) break;
    }
}
}

bool Start(HINSTANCE instance, const std::filesystem::path& moviePath) noexcept
{
    if (g_teardownExit.load(std::memory_order_acquire)) return false;
    try
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (g_state && (g_state->active.load(std::memory_order_acquire) || g_state->surface)) return false;
        g_state.reset();
        g_cancelled.store(false, std::memory_order_release);
        std::error_code error;
        if (!instance)
            return false;
        const auto state = std::make_shared<State>();
        state->instance = instance;
        state->path = moviePath.wstring();
        state->mediaAvailable = std::filesystem::is_regular_file(moviePath, error) && !error;
        g_state = state;
        return true;
    }
    catch (...) { return false; }
}

bool AttachLoadingWindow(HWND actualGameWindow, int showCommand) noexcept
{
    const auto state = Snapshot();
    if (!state || !OwnedByThisThread(actualGameWindow) || state->ownerThread) return false;
    try
    {
        state->ownerThread = GetCurrentThreadId();
        state->gameWindow = actualGameWindow;
        state->mediaParent = actualGameWindow;
        state->parentAlive.store(true, std::memory_order_release);
        state->startupPhase = true;
        if (!state->mediaAvailable)
        {
            // A missing optional movie still exposes the actual loading HWND;
            // DX11 retains its existing loading painter.
            state->finished.store(true, std::memory_order_release);
            ShowWindow(actualGameWindow, showCommand);
            UpdateWindow(actualGameWindow);
            return false;
        }
        ResetDoubleSpace(*state);
        state->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        state->completed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!state->wake || !state->completed) throw E_OUTOFMEMORY;
        WNDCLASSEXW klass{};
        klass.cbSize = sizeof(klass);
        klass.lpfnWndProc = SurfaceProc;
        klass.hInstance = state->instance;
        klass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        klass.lpszClassName = kSurfaceClass;
        if (!RegisterClassExW(&klass)) throw HRESULT_FROM_WIN32(GetLastError());
        state->surfaceClassOwned = true;
        const LONG_PTR originalStyle = GetWindowLongPtrW(actualGameWindow, GWL_STYLE);
        state->addedClipChildren = !(originalStyle & WS_CLIPCHILDREN);
        SetWindowLongPtrW(actualGameWindow, GWL_STYLE, originalStyle | WS_CLIPCHILDREN);
        RECT client{};
        if (!GetClientRect(actualGameWindow, &client)) throw HRESULT_FROM_WIN32(GetLastError());
        // No WS_POPUP/OVERLAPPED/APPWINDOW/title bar/SetParent or focus call.
        state->uiCreating = true;
        state->surface = CreateWindowExW(WS_EX_NOPARENTNOTIFY, kSurfaceClass, L"",
            WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_CLIPSIBLINGS,
            0, 0, std::max(1L, client.right - client.left), std::max(1L, client.bottom - client.top),
            actualGameWindow, nullptr, state->instance, state.get());
        state->uiCreating = false;
        if (!state->surface) throw HRESULT_FROM_WIN32(GetLastError());
        state->mediaTarget = state->surface;
        state->surfaceAlive.store(true, std::memory_order_release);
        state->presenting.store(true, std::memory_order_release);
        if (!SetTimer(actualGameWindow, kMaintenanceTimer, 100, nullptr)) throw HRESULT_FROM_WIN32(GetLastError());
        ShowWindow(actualGameWindow, showCommand);
        UpdateWindow(actualGameWindow);
        UpdateWindow(state->surface); // Establish black pixels before the decoder starts.
        FitSurface(*state);
        auto workerOwner = std::make_unique<std::shared_ptr<State>>(state);
        state->active.store(true, std::memory_order_release);
        const uintptr_t worker = _beginthreadex(nullptr, 0, MediaThread, workerOwner.get(), 0, nullptr);
        if (!worker) { state->active.store(false, std::memory_order_release); throw E_FAIL; }
        workerOwner.release();
        state->worker = reinterpret_cast<HANDLE>(worker);
        return true;
    }
    catch (...)
    {
        state->uiCreating = false;
        state->active.store(false, std::memory_order_release);
        state->finished.store(true, std::memory_order_release);
        DestroySurfaceOnUiThread(*state);
        // Media setup failed, but genuine loading and its fallback painter
        // still own this window until the real FinishLoading boundary.
        state->startupPhase = true;
        if (OwnedByThisThread(actualGameWindow))
        {
            ShowWindow(actualGameWindow, showCommand);
            UpdateWindow(actualGameWindow);
        }
        return false;
    }
}

bool IsPresenting() noexcept
{
    if (g_teardownExit.load(std::memory_order_acquire)) return true;
    const auto state = Snapshot();
    MaintainOnUiThread(state);
    return state && state->presenting.load(std::memory_order_acquire);
}

bool IsActive() noexcept { return IsPresenting(); }

bool CancelRequested() noexcept { return g_cancelled.load(std::memory_order_acquire); }

bool FatalTeardownRequested() noexcept { return g_teardownExit.load(std::memory_order_acquire); }

void PumpLoadingWindow(HWND actualGameWindow) noexcept
{
    if (FatalTeardownRequested()) return;
    const auto state = Snapshot();
    if (!state || !state->startupPhase || state->ownerThread != GetCurrentThreadId() ||
        state->gameWindow != actualGameWindow) return;
    bool sawQuit = false;
    int quitCode = 0;
    PumpLoading(state, sawQuit, quitCode);
    MaintainOnUiThread(state);
    if (sawQuit) PostQuitMessage(quitCode);
}

bool HandleLoadingInput(HWND window, UINT message, WPARAM wParam, LPARAM lParam) noexcept
{
    if (FatalTeardownRequested()) return false;
    const auto state = Snapshot();
    if (!state || state->ownerThread != GetCurrentThreadId() || window != state->gameWindow) return false;
    MaintainOnUiThread(state);
    const unsigned key = ProtectedKey(wParam);
    if (!state->startupPhase)
    {
        if (key && (state->protectedKeysHeld & key) &&
            (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_CHAR))
        {
            if (message == WM_KEYUP || !(GetAsyncKeyState(static_cast<int>(wParam)) & 0x8000))
                state->protectedKeysHeld &= ~key;
            return true;
        }
        return false;
    }
    switch (message)
    {
    case WM_PAINT:
        if (state->surface)
        {
            PAINTSTRUCT paint{};
            BeginPaint(window, &paint);
            EndPaint(window, &paint);
            state->updateVideo.store(true, std::memory_order_release);
            if (state->wake) SetEvent(state->wake);
            return true;
        }
        return false;
    case WM_ERASEBKGND:
        return state->surface != nullptr;
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED || state->observedMinimized.load(std::memory_order_acquire))
            ResetDoubleSpace(*state);
        state->observedMinimized.store(wParam == SIZE_MINIMIZED, std::memory_order_release);
        FitSurface(*state);
        return false;
    case WM_DPICHANGED: case WM_DISPLAYCHANGE:
        // Existing handlers apply physical suggested/fullscreen rectangles;
        // their resulting WM_SIZE updates our same-thread child coordinates.
        if (state->wake) SetEvent(state->wake);
        return false;
    case WM_ACTIVATEAPP:
        ResetDoubleSpace(*state);
        state->observedActive.store(wParam != 0, std::memory_order_release);
        EnsureClipChildren(*state);
        if (state->wake) SetEvent(state->wake);
        return false;
    case WM_KILLFOCUS: case WM_SETFOCUS:
        // Disabled video surface never receives focus. Any real focus change
        // breaks the pending keyboard gesture without consuming the original
        // game's focus/IME/window housekeeping message.
        ResetDoubleSpace(*state);
        return false;
    case WM_CLOSE:
        RequestCancel(state);
        return true; // Actual load-complete boundary owns safe application exit.
    case WM_DESTROY: case WM_NCDESTROY:
        state->parentAlive.store(false, std::memory_order_release);
        RequestCancel(state);
        return false;
    case WM_TIMER:
        if (wParam == kMaintenanceTimer) { MaintainOnUiThread(state); return true; }
        return false;
    case kMaintenanceMessage:
        MaintainOnUiThread(state);
        return true;
    }
    if (!OrdinaryInput(message)) return false; // Preserve Alt-F4/system/window housekeeping.
    if (message == WM_KEYDOWN)
    {
        state->protectedKeysHeld |= key;
        if (wParam == VK_SPACE)
        {
            const bool repeated = (static_cast<std::uintptr_t>(lParam) & (std::uintptr_t{1} << 30u)) != 0;
            if (!state->spaceMustRelease && !repeated && !state->spaceDown &&
                state->presenting.load(std::memory_order_acquire))
            {
                const DWORD now = static_cast<DWORD>(GetMessageTime());
                if (state->firstSpaceValid && static_cast<DWORD>(now - state->firstSpaceTime) <= kDoubleSpaceMs)
                {
                    RequestStop(state); // Only second distinct down after the intervening key-up.
                    state->firstSpaceValid = false;
                }
                else { state->firstSpaceTime = now; state->firstSpaceValid = true; }
            }
            state->spaceDown = true; // Even an ignored held/repeated down requires a later key-up.
        }
    }
    else if (message == WM_KEYUP)
    {
        state->protectedKeysHeld &= ~key;
        if (wParam == VK_SPACE)
        {
            state->spaceDown = false;
            state->spaceMustRelease = false;
        }
    }
    return true;
}

bool Stop(DWORD timeoutMs) noexcept
{
    // The fatal path must not pump any old HWND or resurrect a retired binding.
    if (FatalTeardownRequested()) return false;
    const auto state = Snapshot();
    if (!state) return true;
    RequestStop(state);
    if (!state->worker)
    {
        state->active.store(false, std::memory_order_release);
        state->finished.store(true, std::memory_order_release);
        MaintainOnUiThread(state);
        return !state->presenting.load(std::memory_order_acquire);
    }
    const ULONGLONG deadline = GetTickCount64() + std::min<DWORD>(timeoutMs, 5000);
    bool sawQuit = false;
    int quitCode = 0;
    DWORD joined = WaitForSingleObject(state->worker, 0);
    while (joined == WAIT_TIMEOUT && GetTickCount64() < deadline)
    {
        const ULONGLONG now = GetTickCount64();
        if (now >= deadline) break;
        const DWORD remaining = static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 100));
        if (state->ownerThread == GetCurrentThreadId())
        {
            MsgWaitForMultipleObjectsEx(1, &state->worker, remaining, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (!sawQuit) PumpLoading(state, sawQuit, quitCode);
        }
        else WaitForSingleObject(state->worker, remaining);
        joined = WaitForSingleObject(state->worker, 0);
    }
    if (sawQuit) PostQuitMessage(quitCode);
    if (joined != WAIT_OBJECT_0) return false;
    MaintainOnUiThread(state);
    return !state->presenting.load(std::memory_order_acquire);
}

bool ReleaseLoadingWindow(HWND actualGameWindow) noexcept
{
    if (FatalTeardownRequested()) return false;
    const auto state = Snapshot();
    if (!state || !state->ownerThread) return true;
    if (state->ownerThread != GetCurrentThreadId() || state->gameWindow != actualGameWindow)
        std::abort(); // Actual same-thread window owner is required for retirement.
    if (Stop())
    {
        state->parentAlive.store(false, std::memory_order_release);
        state->startupPhase = false;
        state->gameWindow = nullptr;
        state->ownerThread = 0;
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (g_state == state) g_state.reset();
        return true; // A subsequent backend fallback loads normally, without replay.
    }
    g_cancelled.store(true, std::memory_order_release);
    g_teardownExit.store(true, std::memory_order_release);
    if (OwnedByThisThread(actualGameWindow)) KillTimer(actualGameWindow, kMaintenanceTimer);
    RetainWindowUntilProcessExit(state->surface);
    RetainWindowUntilProcessExit(actualGameWindow);
    // Keep these exact HWNDs alive, never destroy/unregister or enter fallback.
    // Normal wWinMain return ends this process. This is a fatal timeout exit,
    // not a claim of successful COM/media cleanup or guaranteed exit latency.
    return false;
}

bool FinalizeStartup() noexcept
{
    if (FatalTeardownRequested()) return false;
    const auto state = Snapshot();
    return !state || !state->ownerThread ? Stop() : ReleaseLoadingWindow(state->gameWindow);
}

bool FinishLoading(HWND actualGameWindow) noexcept
{
    const auto state = Snapshot();
    if (!state || !state->ownerThread) return !CancelRequested();
    if (state->ownerThread != GetCurrentThreadId() || state->gameWindow != actualGameWindow ||
        !OwnedByThisThread(actualGameWindow)) { RequestCancel(state); Stop(); return false; }
    const ULONGLONG deadline = GetTickCount64() + kFinishDeadlineMs;
    bool sawQuit = false;
    int quitCode = 0;
    PumpLoading(state, sawQuit, quitCode); // Consume startup input even after early movie completion.
    while (state->active.load(std::memory_order_acquire) && !CancelRequested())
    {
        if (GetTickCount64() >= deadline) { RequestStop(state); break; }
        const DWORD wait = MsgWaitForMultipleObjectsEx(1, &state->completed, 250, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait == WAIT_FAILED) { RequestStop(state); break; }
        PumpLoading(state, sawQuit, quitCode);
        MaintainOnUiThread(state);
    }
    const bool stopped = Stop();
    const ULONGLONG releaseDeadline = GetTickCount64() + 1500;
    while (state->protectedKeysHeld && !CancelRequested())
    {
        for (const int key : {VK_SPACE, VK_ESCAPE, VK_RETURN})
            if (!(GetAsyncKeyState(key) & 0x8000)) state->protectedKeysHeld &= ~ProtectedKey(static_cast<WPARAM>(key));
        if (!state->protectedKeysHeld || GetTickCount64() >= releaseDeadline) break;
        MsgWaitForMultipleObjectsEx(0, nullptr, 50, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        PumpLoading(state, sawQuit, quitCode);
    }
    if (!sawQuit && !CancelRequested()) PumpLoading(state, sawQuit, quitCode);
    MaintainOnUiThread(state);
    if (sawQuit) PostQuitMessage(quitCode);
    if (!stopped)
    {
        // Do not restore menu audio or enter gameplay with an unretired player.
        // Independent state remains alive; root can report/leave safely.
        RequestCancel(state);
        return false;
    }
    state->startupPhase = false;
    if (CancelRequested() || !OwnedByThisThread(actualGameWindow))
    {
        RequestCancel(state);
        return false;
    }
    InvalidateRect(actualGameWindow, nullptr, FALSE);
    return true;
}
}
