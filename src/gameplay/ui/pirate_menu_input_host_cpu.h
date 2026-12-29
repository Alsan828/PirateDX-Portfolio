#pragma once
float HudXFromY(float);
namespace PirateMenuInputOriginalCpu
{
inline HWND HostWindow() { return g_renderer.hwnd; }
inline float InputHudXFromY(float y)
{
    if (!g_renderer.hwnd)
        throw std::runtime_error("Original menu geometry has no active DX11 viewport.");
    return ::HudXFromY(y);
}
}
