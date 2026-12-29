#pragma once

#include "platform/windows/pirate_window_mode.h"

namespace PirateCaptainNameInput
{
enum class FontLanguage
{
    Latin,
    Japanese,
    SimplifiedChinese
};

struct Callbacks
{
    // Create requires all three callbacks. They run synchronously on the UI
    // thread; the Control object must outlive every callback and its HWND.
    // A null composition requests a redraw without changing the current text.
    // A non-null empty string clears the composition.
    void (*OnCompositionChanged)(const wchar_t* text) = nullptr;
    void (*OnTextChanged)(const wchar_t* text) = nullptr;
    PirateWindowMode::FullscreenHandler ApplyFullscreen = nullptr;
};

// UI-thread owner of the native EDIT used as the captain-name IME host.
// The application retains name validation, scene policy and HIMC ownership.
class Control
{
  public:
    Control() = default;
    ~Control() = default;
    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;
    Control(Control&&) = delete;
    Control& operator=(Control&&) = delete;

    bool Create(HINSTANCE instance, HWND parent, FontLanguage language, const Callbacks& callbacks);
    // Explicit UI-thread cleanup: restore the application's IME associations
    // before this call, and call it before the Control object's lifetime ends.
    void Destroy() noexcept;

    HWND Window() const noexcept;
    bool HasOriginalProcedure() const noexcept;
    void Layout(FontLanguage language);
    void SetText(const wchar_t* text, const wchar_t* cue);
    bool HandleParentMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result);

  private:
    static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleChildMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void ReadText();
    void NotifyComposition(const wchar_t* text);

    HWND parent_ = nullptr;
    HWND window_ = nullptr;
    WNDPROC originalProcedure_ = nullptr;
    HFONT font_ = nullptr;
    HBRUSH backgroundBrush_ = nullptr;
    bool synchronizingText_ = false;
    int fontPixelHeight_ = 0;
    FontLanguage fontLanguage_ = FontLanguage::Latin;
    Callbacks callbacks_{};
};
} // namespace PirateCaptainNameInput
