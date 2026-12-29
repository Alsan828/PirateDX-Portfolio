#pragma once

#include "pirate_render_hud_pass_dx11.h"

inline void BeginLegacyHudPass(const PirateRender::HudPassDescription& pass)
{
    // Capture the current backbuffer immediately before binding; never retain
    // these borrowed pointers over resize, resource rebuild or another frame.
    const HudBindingsDX11 bindings{g_renderer.context.Get(), g_renderer.backBufferRtv.Get(),
        g_renderer.rasterState.Get(), g_renderer.inputLayout.Get(), g_renderer.meshVs.Get(),
        g_renderer.meshPs.Get(), g_renderer.constants.Get(), g_renderer.hudDepthState.Get()};
    BeginHudPassDX11(pass, bindings);
}
