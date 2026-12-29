#pragma once

// Experimental directional-shadow placement only. No bias or shader changes.
namespace TownShadowSnap
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_TEXEL_SNAP", false);
struct FrameRecord
{
    bool effective = false;
    float texelWorld = 0, shiftX = 0, shiftY = 0;
};
inline FrameRecord record;
inline bool previousEffective = false;

inline void Observe(bool effective)
{
    if (previousEffective == effective) return;
    previousEffective = effective;
    g_renderer.cloudHistoryValid = false;
}
inline bool Eligible()
{
    if (!requested || g_game.flow != GameFlow::Playing || g_game.pauseMenuOpen ||
        !g_game.debugSceneLightingEnabled || !g_game.debugSceneShadowsEnabled) return false;
    const bool town = g_townGameplayTestActive && TownQualityAppliesToCurrentGoldenwake();
    const bool modelLab = g_townVisualLab.enabled;
    // TownTest water receivers use the same matrix/map as town geometry.
    // Normal sailing and naval combat never qualify through this gate.
    return town || modelLab;
}
inline XMMATRIX StabilizeView(FXMVECTOR eye, FXMVECTOR lightDirection, FXMVECTOR up, float span)
{
    // Build rotation from the light direction itself. Subtracting focus-eye
    // would add camera-position cancellation noise to the orientation.
    XMMATRIX view = XMMatrixLookToLH(eye, XMVectorNegate(lightDirection), up);
    const float texel = span / static_cast<float>(kShadowMapSize);
    const float x = XMVectorGetX(view.r[3]), y = XMVectorGetY(view.r[3]);
    const float snappedX = std::round(x / texel) * texel;
    const float snappedY = std::round(y / texel) * texel;
    view.r[3] = XMVectorSetX(view.r[3], snappedX);
    view.r[3] = XMVectorSetY(view.r[3], snappedY);
    record.texelWorld = texel;
    record.shiftX = snappedX - x; record.shiftY = snappedY - y;
    return view;
}
}
