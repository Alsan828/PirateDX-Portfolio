#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// Call only from the game UI thread. Resize, rendering, DPI, audio and
// startup-video ownership remain with the application.
namespace PirateWindowMode
{
// The non-null callback applies the host application's fullscreen policy.
using FullscreenHandler = void (*)(HWND window, bool active);

bool IsWindowed(HWND window) noexcept;
bool Handle(HWND window, UINT message, WPARAM key, LPARAM bits,
    FullscreenHandler applyFullscreen) noexcept;
bool HandleChild(HWND child, UINT message, WPARAM key, LPARAM bits,
    FullscreenHandler applyFullscreen) noexcept;
} // namespace PirateWindowMode
