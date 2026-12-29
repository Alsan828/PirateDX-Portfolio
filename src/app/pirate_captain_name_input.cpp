#include "pirate_captain_name_input.h"

#include "platform/windows/pirate_ime_context.h"
#include "platform/windows/pirate_ui_validation_input.h"
#include "rendering/ui/pirate_ui_style.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

namespace PirateCaptainNameInput
{
namespace
{
constexpr UINT_PTR kControlId = 0x5044;
constexpr UINT kSetCueBannerMessage = 0x1501; // EM_SETCUEBANNER
constexpr wchar_t kOwnerProperty[] = L"PirateDX.CaptainNameInput.Control";

const wchar_t* FontFace(FontLanguage language) noexcept
{
    switch (language)
    {
    case FontLanguage::Japanese:
        return L"Yu Gothic UI";
    case FontLanguage::SimplifiedChinese:
        return L"Microsoft YaHei UI";
    default:
        return L"Segoe UI";
    }
}
} // namespace

bool Control::Create(HINSTANCE instance, HWND parent, FontLanguage language, const Callbacks& callbacks)
{
    if (window_ || !callbacks.OnCompositionChanged || !callbacks.OnTextChanged || !callbacks.ApplyFullscreen)
        return false;
    parent_ = parent;
    callbacks_ = callbacks;
    backgroundBrush_ = nullptr;
    window_ = CreateWindowExW(WS_EX_LAYERED, L"EDIT", L"", WS_CHILD | ES_CENTER | ES_AUTOHSCROLL, 0, 0, 1, 1, parent,
                              reinterpret_cast<HMENU>(kControlId), instance, nullptr);
    if (!window_)
        return false;

    // PirateDX draws the signature. The transparent native child supplies
    // the real caret and focus target needed by Windows and TSF input methods.
    SetLayeredWindowAttributes(window_, 0, 0, LWA_ALPHA);
    SendMessageW(window_, EM_SETLIMITTEXT, 20, 0);
    SendMessageW(window_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));

    // A private property avoids taking over EDIT's or the host's user-data slot.
    // Creation messages run with the original EDIT procedure; ownership is bound
    // before installing our procedure so later synchronous messages can find it.
    if (!SetPropW(window_, kOwnerProperty, this))
    {
        DestroyWindow(window_);
        window_ = nullptr;
        return false;
    }
    originalProcedure_ = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(window_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProcedure)));
    if (!originalProcedure_)
    {
        RemovePropW(window_, kOwnerProperty);
        DestroyWindow(window_);
        window_ = nullptr;
        return false;
    }
    Layout(language);
    return true;
}

void Control::Destroy() noexcept
{
    if (window_ && IsWindow(window_))
    {
        // The host has already restored its HIMC association. Restore EDIT's
        // procedure before destruction so teardown cannot call back into game UI.
        const HWND window = window_;
        SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(originalProcedure_));
        DestroyWindow(window);
        RemovePropW(window, kOwnerProperty);
    }
    window_ = nullptr;
    originalProcedure_ = nullptr;
    parent_ = nullptr;
    if (font_)
    {
        DeleteObject(font_);
        font_ = nullptr;
        fontPixelHeight_ = 0;
    }
    if (backgroundBrush_)
    {
        DeleteObject(backgroundBrush_);
        backgroundBrush_ = nullptr;
    }
}

HWND Control::Window() const noexcept
{
    return window_;
}

bool Control::HasOriginalProcedure() const noexcept
{
    return originalProcedure_ != nullptr;
}

void Control::Layout(FontLanguage language)
{
    if (!parent_ || !window_)
        return;
    RECT client{};
    GetClientRect(parent_, &client);
    const int width = std::max(client.right - client.left, 1L);
    const int height = std::max(client.bottom - client.top, 1L);
    // Match the logbook signature field while retaining a native caret for IME.
    constexpr auto rect = PirateUi::CreationNameInput;
    const int left = static_cast<int>(rect.x * width);
    const int top = static_cast<int>(rect.y * height);
    const int editWidth = static_cast<int>(rect.w * width);
    const int editHeight = std::max(32, static_cast<int>(rect.h * height));
    SetWindowPos(window_, HWND_TOP, left, top, editWidth, editHeight, SWP_NOACTIVATE | SWP_NOOWNERZORDER);

    const int fontPixelHeight = std::max(24, static_cast<int>(editHeight * 0.68f));
    if (font_ && fontPixelHeight_ == fontPixelHeight && fontLanguage_ == language)
        return;
    HFONT replacement =
        CreateFontW(-fontPixelHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                    CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, FontFace(language));
    if (replacement)
    {
        SendMessageW(window_, WM_SETFONT, reinterpret_cast<WPARAM>(replacement), TRUE);
        if (font_)
            DeleteObject(font_);
        font_ = replacement;
        fontPixelHeight_ = fontPixelHeight;
        fontLanguage_ = language;
    }
}

void Control::SetText(const wchar_t* text, const wchar_t* cue)
{
    if (!window_)
        return;
    synchronizingText_ = true;
    SetWindowTextW(window_, text);
    SendMessageW(window_, EM_SETSEL, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1));
    SendMessageW(window_, kSetCueBannerMessage, TRUE, reinterpret_cast<LPARAM>(cue ? cue : L"TYPE A NAME"));
    synchronizingText_ = false;
}

void Control::ReadText()
{
    if (!window_ || synchronizingText_)
        return;
    wchar_t text[32]{};
    GetWindowTextW(window_, text, static_cast<int>(std::size(text)));
    if (callbacks_.OnTextChanged)
        callbacks_.OnTextChanged(text);
}

bool Control::HandleParentMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result)
{
    if (reinterpret_cast<HWND>(lParam) != window_)
        return false;
    if (message == WM_COMMAND && HIWORD(wParam) == EN_CHANGE)
    {
        ReadText();
        result = 0;
        return true;
    }
    if (message == WM_CTLCOLOREDIT)
    {
        const HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, RGB(235, 221, 189));
        SetBkMode(dc, TRANSPARENT);
        result = reinterpret_cast<LRESULT>(GetStockObject(HOLLOW_BRUSH));
        return true;
    }
    return false;
}

void Control::NotifyComposition(const wchar_t* text)
{
    if (callbacks_.OnCompositionChanged)
        callbacks_.OnCompositionChanged(text);
}

LRESULT CALLBACK Control::WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if(PirateUiValidationInput::Block(message))
        return message==WM_INPUT?DefWindowProcW(window,message,wParam,lParam):0;
    auto* owner = static_cast<Control*>(GetPropW(window, kOwnerProperty));
    if (!owner)
        return DefWindowProcW(window, message, wParam, lParam);
    const LRESULT result = owner->HandleChildMessage(window, message, wParam, lParam);
    if (message == WM_NCDESTROY)
    {
        RemovePropW(window, kOwnerProperty);
        owner->window_ = nullptr;
    }
    return result;
}

LRESULT Control::HandleChildMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    // Host callbacks can synchronously dispatch more window messages. Keep the
    // procedure for this dispatch even if nested teardown retires the control.
    const WNDPROC originalProcedure = originalProcedure_;
    if (PirateWindowMode::HandleChild(window, message, wParam, lParam, callbacks_.ApplyFullscreen))
        return 0;
    if (message == WM_IME_STARTCOMPOSITION)
        NotifyComposition(L"");
    if (message == WM_IME_COMPOSITION)
    {
        // EDIT/IME processes the message first; the game then mirrors the
        // resulting composition into its own transparent text rendering.
        const LRESULT result = CallWindowProcW(originalProcedure, window, message, wParam, lParam);
        PirateIme::BorrowedContext contextAccess(window);
        const HIMC context = contextAccess.Get();
        if (context)
        {
            const LONG byteCount = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
            const std::size_t characterCount =
                byteCount > 0 ? static_cast<std::size_t>(byteCount) / sizeof(wchar_t) : 0u;
            std::vector<wchar_t> composition(characterCount + 1u, L'\0');
            if (byteCount > 0)
                ImmGetCompositionStringW(context, GCS_COMPSTR, composition.data(), static_cast<DWORD>(byteCount));
            contextAccess.Release();
            NotifyComposition(composition.data());
        }
        else
            NotifyComposition(nullptr);
        return result;
    }
    if (message == WM_IME_ENDCOMPOSITION)
        NotifyComposition(L"");
    if (message == WM_KEYDOWN && (wParam == VK_RETURN || wParam == VK_ESCAPE))
    {
        PirateIme::BorrowedContext contextAccess(window);
        const HIMC context = contextAccess.Get();
        const LONG compositionBytes = context ? ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0) : 0;
        if (context)
            contextAccess.Release();
        if (compositionBytes > 0)
            return CallWindowProcW(originalProcedure, window, message, wParam, lParam);
        if (HWND parent = GetParent(window))
            SendMessageW(parent, WM_KEYDOWN, wParam, lParam);
        return 0;
    }
    if (message == WM_CHAR && (wParam == L'\r' || wParam == 27u))
        return 0;
    return CallWindowProcW(originalProcedure, window, message, wParam, lParam);
}
} // namespace PirateCaptainNameInput
