#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Runtime diagnostics and observations remain transient. The explicit preset
// registry selects only user-editable visual controls for manual persistence.
namespace PirateGraphics
{
inline constexpr std::array<const char*, 11> PageNames{{
    "OVERVIEW", "PERFORMANCE", "FRAME", "LIGHTING", "OCEAN / SKY", "RESOURCES", "DEV TOOLS", "SHOWCASE", "CAMERA", "PRESETS / A-B", "RAIN"}};
inline constexpr int PageCount = static_cast<int>(PageNames.size());
struct FrameHistory
{
    static constexpr std::size_t Capacity = 240;
    std::array<float, Capacity> values{};
    std::size_t count = 0, next = 0;
    void Push(float ms)
    {
        if (!std::isfinite(ms) || ms <= 0.0f) return;
        values[next] = ms; next = (next + 1) % Capacity;
        count = std::min(count + 1, Capacity);
    }
    float At(std::size_t chronologicalIndex) const
    {
        return values[(next + Capacity - count + chronologicalIndex) % Capacity];
    }
    float Percentile(float fraction) const
    {
        if (!count) return 0;
        auto sorted = values;
        std::sort(sorted.begin(), sorted.begin() + count);
        const auto rank = static_cast<std::size_t>(std::ceil(fraction * count));
        return sorted[std::min(count - 1, rank ? rank - 1 : 0)];
    }
    float Average() const
    {
        if (!count) return 0;
        float sum = 0; for (std::size_t i = 0; i < count; ++i) sum += values[i];
        return sum / static_cast<float>(count);
    }
};
struct Workbench
{
    bool open = false, compact = false, picking = false, freezeDaylight = false;
    bool dx11VerticalSync = true;
    bool cloudSharedNativeTrace = true;
    int page = 0, scope = -1, lastUiPage = -1;
    int buffer = 0, channel = 0, cascade = 0;
    FrameHistory history;
    void SetScope(int next)
    {
        if (scope != next) { history = {}; scope = next; }
    }
};
inline Workbench workbench;
// A manual visual comparison pause; never written into a preset or save game.
inline bool parameterComparisonHeld = false;
// Latched before Render/log condition capture; UI changes apply next frame.
inline unsigned dx11PresentSyncInterval = 1;
inline int ClampPage(int page) { return std::clamp(page, 0, PageCount - 1); }
}
