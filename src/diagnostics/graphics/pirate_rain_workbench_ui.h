#pragma once

#include "pirate_graphics_presets_ui.h"

void SetDebugWeatherPreset(int);

namespace PirateGraphics
{
inline void RequestRainWorkbenchGlyphs()
{
    static bool requested = false;
    if (requested) return;
    requested = true;
    RequestPresetNameGlyphs("、雨天测试预设小雨大雨暴风雨平静海面弱风风暴强度为零只调整测试海况保留波浪调参风力海能");
    RequestPresetNameGlyphs("倾盆雨增强第二阶段起点稀疏对照雨量驱动密度空间候选实际可见数量提交请求达到安全上限降低总或分层像素米水平范围越大越稀垂直覆盖越高越稀远处雨幕有深度遮挡保留当前水花和水面设置");
    RequestPresetNameGlyphs("画面确认仍待水平垂直覆盖高机位俯视增加");
    RequestPresetNameGlyphs("。，；：雨天第一阶段试用默认空中雨落点水花水面雨纹水膜流痕恢复雨天默认重置短暂效果天气设置预设保存与比较当前雨量近中远层生效倍率实际密度各层上限候选水花锚点世界暂停效果也会暂停解除后观察动态设置会影响所有场景基准为本轮源码原型关闭新增层不等于恢复历史版本毫米每项恢复错误高度只影响之后出生的水花解除暂停后观察默认");
    for (const auto& field : PirateGraphicsPresets::Fields())
        if (field.key.rfind("rain.", 0) == 0) RequestPresetNameGlyphs(field.label);
}

inline void DrawRainWorkbenchUi()
{
    namespace Presets = PirateGraphicsPresets;
    static std::string error;
    ImGui::SeparatorText("雨天测试预设 / Calm-sea rain tests");
    ImGui::BeginDisabled(Presets::Busy());
    if (ImGui::Button("小雨 / Light rain")) SetDebugWeatherPreset(10);
    ImGui::SameLine();
    if (ImGui::Button("大雨 / Heavy rain")) SetDebugWeatherPreset(11);
    ImGui::SameLine();
    if (ImGui::Button("暴风雨 / Rainstorm")) SetDebugWeatherPreset(12);
    ImGui::EndDisabled();
    ImGui::TextWrapped("平静海面、弱风，风暴强度为零；保留波浪调参。");
    ImGui::TextUnformatted("雨天第二阶段 / Downpour layers");
    ImGui::TextWrapped("雨量驱动倾盆密度；远处雨幕有深度遮挡。试用默认仍待画面确认。");
    ImGui::BeginDisabled(Presets::Busy());
    if (ImGui::Button("倾盆起点 / Downpour start"))
    {
        auto next = Presets::Capture();
        for (std::size_t i = 0; i < next.size(); ++i)
        {
            const auto& field = Presets::Fields()[i];
            if (field.group == "Rain / Downpour" || field.group == "Rain / Veil" || field.group == "Rain / Airborne")
                next[i] = field.defaultValue;
        }
        Presets::Apply(next, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("P0 稀疏对照 / Sparse reference"))
    {
        auto next = Presets::Capture();
        next[Presets::IndexOf("rain.downpourEnabled")] = 0;
        Presets::Apply(next, error);
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("倾盆起点保留当前水花和水面设置；水平范围越大越稀，垂直覆盖越高越稀。");
    if (ImGui::Button("天气设置 / Weather")) g_game.debugPanelPage = 4;
    ImGui::SameLine();
    if (ImGui::Button("预设保存与比较 / A-B")) g_game.debugPanelPage = 9;
    const auto rainFocus = WeatherSampleFocusPosition();
    const auto rainField = SampleWeatherFieldCpu({rainFocus.x, rainFocus.z});
    const float precipitation = ResolveRainState(rainField, ResolveCloudState(rainField)).precipitation;
    ImGui::Text("当前雨量: %.0f%%", precipitation * 100.0f);
    ImGui::Text("近/中/远层生效倍率: %.0f%% / %.0f%% / %.0f%%",
        100.0f * PirateRainVisual::EffectiveLayerDensity(0, precipitation),
        100.0f * PirateRainVisual::EffectiveLayerDensity(1, precipitation),
        100.0f * PirateRainVisual::EffectiveLayerDensity(2, precipitation));
    const auto& statistics = PirateRainVisual::statistics;
    ImGui::Text("空间候选 / Candidates: %zu / %zu / %zu", statistics.candidates[0], statistics.candidates[1], statistics.candidates[2]);
    ImGui::Text("实际可见 / Visible: %zu / %zu / %zu | 提交 / Draws: %zu", statistics.visible[0], statistics.visible[1], statistics.visible[2], statistics.drawCalls);
    ImGui::TextWrapped("增强各层上限 1600%%，空间候选上限 34560；P0 上限 200%%。水花锚点上限 384。");
    if (PirateRainVisual::RequestedLayerDensity(0, precipitation) > PirateRainVisual::EffectiveLayerDensity(0, precipitation) + .001f ||
        PirateRainVisual::RequestedLayerDensity(1, precipitation) > PirateRainVisual::EffectiveLayerDensity(1, precipitation) + .001f ||
        PirateRainVisual::RequestedLayerDensity(2, precipitation) > PirateRainVisual::EffectiveLayerDensity(2, precipitation) + .001f)
        ImGui::TextWrapped("密度请求达到安全上限，可降低总密度或分层密度。");
    if (Presets::comparisonHeld)
        ImGui::TextWrapped("世界暂停，效果也会暂停。解除后观察动态。");

    ImGui::BeginDisabled(Presets::Busy());
    if (ImGui::Button("恢复雨天默认 / Reset rain"))
    {
        auto next = Presets::Capture();
        for (std::size_t i = 0; i < next.size(); ++i)
            if (Presets::Fields()[i].key.rfind("rain.", 0) == 0)
                next[i] = Presets::Fields()[i].defaultValue;
        Presets::Apply(next, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("重置短暂效果 / Clear rain particles"))
        PirateRainVisual::ResetTransient();

    std::string group;
    const auto& fields = Presets::Fields();
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        const auto& field = fields[i];
        if (field.key.rfind("rain.", 0) != 0) continue;
        if (field.group != group)
        {
            group = field.group;
            ImGui::SeparatorText(group == "Rain / Downpour" ? "倾盆雨增强 / Downpour" :
                group == "Rain / Veil" ? "远处雨幕 / Distant veil" :
                group == "Rain / Airborne" ? "空中雨 / Airborne" :
                group == "Rain / Impacts" ? "落点水花 / Impacts" :
                group == "Rain / Surface" ? "水面雨纹 / Ripples" : "水膜流痕 / Runoff");
        }
        ImGui::PushID(static_cast<int>(i));
        double nextValue = field.read();
        bool edited = false;
        if (field.kind == Presets::Kind::Boolean)
        {
            bool enabled = nextValue != 0;
            edited = ImGui::Checkbox(field.label.c_str(), &enabled);
            nextValue = enabled ? 1 : 0;
        }
        else
        {
            const bool millimetres = field.key == "rain.rippleHeight";
            const bool metres = field.key == "rain.volumeHeight";
            const bool pixels = field.key == "rain.minimumPixelWidth";
            const double unit = millimetres ? 1000.0 : metres || pixels ? 1.0 : 100.0;
            float displayed = static_cast<float>(nextValue * unit);
            edited = ImGui::SliderFloat(field.label.c_str(), &displayed,
                static_cast<float>(field.minimum * unit), static_cast<float>(field.maximum * unit),
                millimetres ? "%.3f mm" : metres ? "%.1f m" : pixels ? "%.2f px" : "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
            nextValue = std::clamp(static_cast<double>(displayed) / unit, field.minimum, field.maximum);
            if (ImGui::IsItemHovered() && field.key == "rain.impactHeight")
                ImGui::SetTooltip("高度只影响之后出生的水花；解除暂停后观察。默认：100%%");
            else if (ImGui::IsItemHovered())
                ImGui::SetTooltip(millimetres ? "Default: %.3f mm. Optical height only." : metres ? "Default: %.1f m." :
                    pixels ? "Default: %.2f px. Zero disables the minimum-width correction." :
                    "Default: %.0f%%. Relative to this build's rain prototype.", field.defaultValue * unit);
        }
        if (edited)
        {
            auto next = Presets::Capture();
            next[i] = nextValue;
            // Live edits retain droplets already in flight. Whole preset and
            // default restoration use Apply's normal transient reset policy.
            Presets::Apply(next, error, false);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("恢复 / Reset")) Presets::ResetField(i, error);
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
}
}
