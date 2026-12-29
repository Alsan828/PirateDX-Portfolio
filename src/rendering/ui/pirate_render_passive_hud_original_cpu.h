#pragma once

#include "pirate_render_ui_text_cpu.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

namespace PirateRender
{
// Logical original palette identities, not a read of empty native DX11 meshes.
enum class PassiveHudPaletteCpu : std::uint8_t { Dark, BrassDim, Gold, Reload, Enemy, Crew };

inline DirectX::XMFLOAT4 OriginalPassiveHudColorCpu(PassiveHudPaletteCpu palette, bool unicode)
{
    switch (palette)
    {
    case PassiveHudPaletteCpu::Dark: return unicode ? DirectX::XMFLOAT4{.17f,.095f,.035f,1} : DirectX::XMFLOAT4{.012f,.020f,.026f,1};
    case PassiveHudPaletteCpu::BrassDim: return unicode ? DirectX::XMFLOAT4{.52f,.38f,.17f,1} : DirectX::XMFLOAT4{.48f,.32f,.12f,1};
    case PassiveHudPaletteCpu::Gold: return {.96f,.68f,.20f,1};
    case PassiveHudPaletteCpu::Reload: return unicode ? DirectX::XMFLOAT4{.88f,.86f,.76f,1} : DirectX::XMFLOAT4{.86f,.84f,.74f,1};
    case PassiveHudPaletteCpu::Enemy: return unicode ? DirectX::XMFLOAT4{.94f,.24f,.18f,1} : DirectX::XMFLOAT4{.90f,.20f,.12f,1};
    case PassiveHudPaletteCpu::Crew: return unicode ? DirectX::XMFLOAT4{.26f,.76f,.94f,1} : DirectX::XMFLOAT4{.24f,.60f,.78f,1};
    }
    throw std::runtime_error("Original passive HUD palette is invalid.");
}

// Exact font selection formerly inside MakeUnicodeHudTextMesh. Language and
// typography values are checked against the original enums by the host adapter.
inline UiTextFontCpu OriginalHudTextFontCpu(int language, int typography)
{
    const bool themedTypography = typography != 0;
    const bool handwrittenTypography = typography == 3;
    const wchar_t* fontFace = nullptr;
    if (handwrittenTypography && language == 0) fontFace = L"Segoe Print";
    else if (handwrittenTypography && language == 2) fontFace = L"UD Digi Kyokasho N";
    else if (handwrittenTypography) fontFace = L"楷体";
    else if (themedTypography && language == 0) fontFace = typography == 2 ? L"Pirata One" : L"Palatino Linotype";
    else if (themedTypography && language == 2) fontFace = L"Yu Mincho";
    else if (themedTypography) fontFace = L"SimSun";
    else fontFace = language == 2 ? L"Yu Gothic UI" : L"Microsoft YaHei UI";
    return {fontFace, themedTypography ? -44 : -38,
        handwrittenTypography || typography == 2 ? FW_NORMAL : FW_SEMIBOLD,
        themedTypography ? 1 : (language == 0 ? 0 : 2)};
}

// Exact FitHudTextPixelSize math. The themed width is produced by that caller's
// actual original GDI ink; default localized width deliberately uses original
// em estimates instead of substituting GDI measurement.
inline float FitOriginalHudTextPixelSizeCpu(const char* text, const wchar_t* localized,
    bool themed, float themedDesiredWidth, float aspect, float textScale,
    float typographyScale, float themeSizeScale, float maxWidth, float maxHeight,
    float desiredPixelSize, float minPixelSize)
{
    if (themed)
    {
        const float desiredWidth = std::max(themedDesiredWidth, 0.0001f);
        const float desiredHeight = desiredPixelSize * textScale * 7.0f * typographyScale * themeSizeScale;
        const float fit = std::min(1.0f, std::min(maxWidth / desiredWidth, maxHeight / std::max(desiredHeight, 0.0001f)));
        return std::max(minPixelSize, desiredPixelSize * fit);
    }
    if (localized)
    {
        float ems = 0.0f;
        for (const wchar_t* ch = localized; *ch; ++ch)
            ems += *ch <= 0x7fu ? (*ch == L' ' ? 0.42f : 0.62f) : 1.0f;
        const float byWidth = maxWidth / std::max(aspect * ems * 7.0f * typographyScale, 0.0001f);
        const float byHeight = maxHeight / (7.0f * typographyScale);
        const float desiredEffectiveSize = desiredPixelSize * textScale;
        const float minimumEffectiveSize = minPixelSize * textScale;
        return std::clamp(std::min(desiredEffectiveSize, std::min(byWidth, byHeight)),
            minimumEffectiveSize, desiredEffectiveSize) / textScale;
    }
    const int labelLength = std::max(1, static_cast<int>(std::strlen(text)));
    const float glyphColumns = std::max(1.0f, static_cast<float>(labelLength) * 6.0f - 1.0f);
    const float byWidth = maxWidth / std::max(aspect * glyphColumns, 0.0001f);
    const float byHeight = maxHeight / 7.0f;
    const float desiredEffectiveSize = desiredPixelSize * textScale;
    const float minimumEffectiveSize = minPixelSize * textScale;
    const float effectiveSize = std::clamp(std::min(desiredEffectiveSize, std::min(byWidth, byHeight)),
        minimumEffectiveSize, desiredEffectiveSize);
    return effectiveSize / textScale;
}

struct OriginalAdventureFrameBaseLayoutCpu { float borderY, borderX; };
template<class Mesh, class QuadSink>
inline OriginalAdventureFrameBaseLayoutCpu ProduceOriginalAdventureFrameBaseCpu(
    float left, float top, float width, float height, bool emphasized,
    float aspect, float normalBorderY, float focusBorderY,
    const Mesh& fill, const Mesh& edge, const Mesh& dark, QuadSink&& quad)
{
    const float borderY = emphasized ? focusBorderY : normalBorderY;
    const float borderX = borderY * aspect;
    quad(dark, left, top, width, height, 0.96f);
    quad(edge, left + borderX, top + borderY,
        std::max(0.0f, width - borderX * 2.0f), std::max(0.0f, height - borderY * 2.0f), 1.0f);
    quad(fill, left + borderX * 2.0f, top + borderY * 2.0f,
        std::max(0.0f, width - borderX * 4.0f), std::max(0.0f, height - borderY * 4.0f), 1.0f);
    return {borderY, borderX};
}

// These are the original DrawGameClockOverlay and sailing-warning bodies.
// The synchronous game adapter reads original functions/fields at the call;
// no retained GameState, copied HUD state or alternate formatting is involved.
template<class GameFunctions, class DrawSink>
inline void ProduceOriginalGameClockHudCpu(GameFunctions& game, DrawSink& draw)
{
    char line[48]{};
    game.FormatGameClock(line, sizeof(line));
    constexpr float clockLeft = .845f, clockTop = .023f, clockWidth = .130f, clockHeight = .035f;
    draw.DrawAdventureFrame(clockLeft, clockTop, clockWidth, clockHeight,
        PassiveHudPaletteCpu::Dark, PassiveHudPaletteCpu::BrassDim, false);
    const float clockTextSize = draw.FitHudTextPixelSize(line,
        clockWidth - .014f, clockHeight - .008f, .00134f, .00084f);
    draw.DrawHudText(clockLeft + .008f, clockTop + .005f, line, clockTextSize,
        game.IsGameNight() ? PassiveHudPaletteCpu::Reload : PassiveHudPaletteCpu::Gold);
}

// Called only in the original ShipSteering branch. Keep the short-circuit
// operation order, threshold, message keys, positions and sizes unchanged.
template<class GameFunctions, class DrawSink>
inline void ProduceOriginalSailingWarningHudCpu(GameFunctions& game, DrawSink& draw)
{
    if (!game.IsShipBattleActive() && game.ShipGrounded())
        draw.DrawHudText(0.350f, 0.112f, "GROUNDED - REVERSE TOWARD DEEP WATER", 0.00185f, PassiveHudPaletteCpu::Enemy);
    else if (!game.IsShipBattleActive() && game.ShipGroundingAmount() > 0.16f)
        draw.DrawHudText(0.420f, 0.112f, "SHALLOW WATER", 0.00175f, PassiveHudPaletteCpu::Gold);
}

struct OriginalPassiveHudDrawCpu
{
    enum class Kind : std::uint8_t { Quad, BitmapText, UnicodeText };
    Kind kind = Kind::Quad;
    float left = 0, top = 0, width = 0, height = 0, fade = 1;
    DirectX::XMFLOAT4 color{1,1,1,1};
    std::string english;
    std::wstring localized;
    std::shared_ptr<const UiTextMeshCpu> ink;
};

// A complete ordered graphics payload and frame stamp, NOT a gameplay mirror.
// Ink is renderer-owned CPU production retained by this actual frame.
enum class OriginalPassiveHudSectionCpu : std::uint8_t { Complete, ClockOnly, SailingOnly };
struct OriginalPassiveHudFrameCpu
{
    OriginalPassiveHudSectionCpu section=OriginalPassiveHudSectionCpu::Complete;
    bool visible = false;
    std::uint32_t worldSeed = 0, width = 0, height = 0;
    float simulationTime = 0, daylightTime = 0, textScale = 1, typographyScale = 1;
    int language = 0, typography = 0;
    std::vector<OriginalPassiveHudDrawCpu> draws;
};

inline std::uint64_t OriginalPassiveHudSignatureCpu(const OriginalPassiveHudFrameCpu& frame)
{
    if (!frame.worldSeed || !frame.width || !frame.height || !std::isfinite(frame.simulationTime) ||
        !std::isfinite(frame.daylightTime) || !std::isfinite(frame.textScale) || frame.textScale <= 0 ||
        !std::isfinite(frame.typographyScale) || frame.typographyScale <= 0 || frame.language < 0 || frame.language > 2 ||
        frame.typography < 0 || frame.typography > 3 || frame.draws.size() > 5 || (!frame.visible && !frame.draws.empty()))
        throw std::runtime_error("Original passive HUD source is invalid.");
    if(frame.section!=OriginalPassiveHudSectionCpu::Complete&&frame.section!=OriginalPassiveHudSectionCpu::ClockOnly&&
        frame.section!=OriginalPassiveHudSectionCpu::SailingOnly)
        throw std::runtime_error("Original passive HUD section is invalid.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto bytes = [&](const void* data, std::size_t size) {
        const auto* first = static_cast<const unsigned char*>(data);
        for (std::size_t i=0; i<size; ++i) { hash ^= first[i]; hash *= 1099511628211ull; }
    };
    const auto value = [&](const auto& item) { bytes(&item, sizeof(item)); };
    value(frame.section); value(frame.visible); value(frame.worldSeed); value(frame.width); value(frame.height);
    value(frame.simulationTime); value(frame.daylightTime); value(frame.textScale); value(frame.typographyScale);
    value(frame.language); value(frame.typography); value(frame.draws.size());
    for (const auto& draw : frame.draws)
    {
        if (!std::isfinite(draw.left) || !std::isfinite(draw.top) || !std::isfinite(draw.width) || draw.width <= 0 ||
            !std::isfinite(draw.height) || draw.height <= 0 || !std::isfinite(draw.fade) || draw.fade < 0 || draw.fade > 1 ||
            !std::isfinite(draw.color.x) || !std::isfinite(draw.color.y) || !std::isfinite(draw.color.z) || !std::isfinite(draw.color.w))
            throw std::runtime_error("Original passive HUD draw is invalid.");
        value(draw.kind); value(draw.left); value(draw.top); value(draw.width); value(draw.height); value(draw.fade); value(draw.color);
        value(draw.english.size()); bytes(draw.english.data(), draw.english.size());
        value(draw.localized.size()); bytes(draw.localized.data(), draw.localized.size()*sizeof(wchar_t));
        if (draw.kind == OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if (!draw.ink || draw.ink->vertices.empty() || draw.ink->indices.empty() ||
                !std::isfinite(draw.ink->aspect) || draw.ink->aspect <= 0)
                throw std::runtime_error("Original passive HUD lost its actual GDI ink.");
            for (const auto index : draw.ink->indices) if (index >= draw.ink->vertices.size())
                throw std::runtime_error("Original passive HUD ink index is invalid.");
            value(draw.ink->aspect); value(draw.ink->vertices.size()); value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(), draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(), draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if (draw.ink || !draw.localized.empty() ||
            (draw.kind != OriginalPassiveHudDrawCpu::Kind::Quad && draw.kind != OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original passive HUD graphics kind is invalid.");
    }
    return hash;
}
}
