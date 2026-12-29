#include "diagnostics/graphics/pirate_workbench_language.h"
#pragma once
#include "pirate_graphics_workbench.h"
#include "../../../third_party/imgui/imgui.h"
#include "../../../third_party/imgui/backends/imgui_impl_win32.h"
#include <windows.h>
#include <string>
#include <stdexcept>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
namespace PirateGraphics
{
inline float fontDpi = 1.0f, currentDpi = 1.0f;
inline bool cloudWispLabelCjk = false;
inline constexpr const char* towerCumulusLabel = "塔状大积云";
inline constexpr const char* cirrocumulusLabel = "高层卷积云";
inline constexpr const char* cloudAltitudeLabel = "真实云层高度";
inline constexpr const char* originalCloudsLabel = "原版云效 (R4)";
inline constexpr const char* marineFogLabel = "分层海雾";
inline constexpr const char* featherWeatherLabel = "羽毛天空测试";
inline constexpr const char* restoreFeatherWeatherLabel = "恢复原天气";
inline constexpr const char* sunbreakWeatherLabel = "云隙日光测试";
inline constexpr const char* sunbreakVolumeLabel = "云隙日光（可穿行体积云）";
inline constexpr const char* sunbreakFlightLabel = "自由相机试飞";
inline constexpr const char* sunbreakLandLabel = "返回船上视角";
inline constexpr const char* sunbreakFlightGuide = "向前方偏右的厚云爬升。关闭 F1 后按住鼠标右键转向，W 前进，E 上升，Shift 加速。";
inline constexpr const char* sunbreakCreatureGuide = "向前方偏右的厚云爬升。关闭 F1 后用 W 朝视线方向飞行，空格爬升。";
inline constexpr const char* featherWeatherError = "未能加载所选天空资源。";
inline constexpr const char* optimizedCloudsLabel = "优化云效";
struct UnifiedCloudUiText {const char* label;const char* english;const char* hint;};
inline constexpr std::array<UnifiedCloudUiText,17> unifiedCloudUiText{{
    {"云层总高度范围","Cloud height range","Full low/middle cloud height range. High cirrus stays above this range."},
    {"云团水平尺度","Cloud horizontal scale","World-space noise tile size; larger values make larger cloud groups."},
    {"云团高度变化","Altitude variation","Different clouds sit at different heights. Wet clouds retain gentler height relief."},
    {"普通云团厚度","Dry cloud thickness","Relative cloud thickness before the humidity transition."},
    {"厚云过渡起始湿度","Humidity transition start","Below this local humidity, separated cloud groups retain their dry shape."},
    {"厚云过渡完成湿度","Humidity transition end","At this local humidity, wet thickness and filling reach their full values."},
    {"高湿度云层厚度","Wet cloud thickness","Fraction of the total height range occupied by a fully wet cloud deck."},
    {"高湿度云层连片程度","Wet cloud filling","Fills horizontal gaps as humidity rises. Weather cloud coverage still gates all clouds."},
    {"上部云团强度","Upper cloud amount","Strength of the upper cloud groups inside the shared density field."},
    {"普通云团上下间距","Dry height separation","Separates dry cloud groups vertically; the gap closes continuously in wet weather."},
    {"云边柔和程度","Cloud edge softness","Softens the boundary of the rounded cloud body."},
    {"云边起伏强度","Cloud edge relief","Shapes medium lobes using height-varying projections of the same planar map. Erosion strength controls finer shell pockets."},
    {"云边细节大小","Cloud edge detail size","0.25x: finer wisps; 4x: larger erosion features. Changes detail scale without resizing cloud groups. Unresolved details are filtered at distance."},
    {"云丝变化速度","Cloud wisp evolution speed","Controls gradual formation and dissolution of wind-aligned edge wisps. 0 stops relative evolution; the cloud still follows wind. Freeze world pauses both."},
    {"高度侵蚀","Height-dependent erosion","0: uniform erosion. Higher values erode each cloud crown more and preserve its lower connections. Overall erosion strength still applies."},
    {"薄云丝保留","Thin wisp retention","Keeps low-density strands inside the eroded boundary. 0 restores the previous soft threshold; higher values reveal thinner wisps without filling empty space."},
    {"云底遮蔽","Cloud bottom occlusion","Reduces sky ambient fill near the cloud base, fading toward the top. 0 removes this height occlusion; direct sunlight shadows remain active."},
}};
inline const char* UnifiedCloudLabel(std::size_t i) {return false?unifiedCloudUiText[i].label:unifiedCloudUiText[i].english;}
inline std::vector<ImWchar> presetNameGlyphs;
inline std::vector<ImWchar> workbenchGlyphRanges;
inline bool presetNameGlyphsDirty = false;
inline void RequestPresetNameGlyphs(const std::string& text)
{
    if (text.empty() || text.size() > 4096)
        return;
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    if (count <= 0)
        return;
    std::wstring wide(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), wide.data(), count);
    for (wchar_t c : wide)
    {
        if (c < 256 || (c >= 0xd800 && c <= 0xdfff))
            continue;
        const auto glyph = static_cast<ImWchar>(c);
        if (std::find(presetNameGlyphs.begin(), presetNameGlyphs.end(), glyph) == presetNameGlyphs.end() &&
            presetNameGlyphs.size() < 4096)
        {
            presetNameGlyphs.push_back(glyph);
            presetNameGlyphsDirty = true;
        }
    }
}
inline void LoadWorkbenchFonts()
{
    RequestPresetNameGlyphs(WorkbenchLanguage::glyphs);
    if(Tidebreak::enabled)RequestPresetNameGlyphs(Tidebreak::Glyphs());
    for(const auto& text:unifiedCloudUiText)RequestPresetNameGlyphs(text.label);
    RequestPresetNameGlyphs(towerCumulusLabel);
    RequestPresetNameGlyphs(cirrocumulusLabel);
    RequestPresetNameGlyphs(cloudAltitudeLabel);
    RequestPresetNameGlyphs(originalCloudsLabel);
    RequestPresetNameGlyphs(marineFogLabel);
    RequestPresetNameGlyphs(featherWeatherLabel);
    RequestPresetNameGlyphs(sunbreakWeatherLabel);
    RequestPresetNameGlyphs(sunbreakVolumeLabel);
    RequestPresetNameGlyphs(sunbreakFlightLabel);
    RequestPresetNameGlyphs(sunbreakLandLabel);
    RequestPresetNameGlyphs(sunbreakFlightGuide);
    RequestPresetNameGlyphs(sunbreakCreatureGuide);
    RequestPresetNameGlyphs(restoreFeatherWeatherLabel);
    RequestPresetNameGlyphs(featherWeatherError);
    RequestPresetNameGlyphs(optimizedCloudsLabel);
    RequestPresetNameGlyphs("新版：湿度连续云层一键回退旧版");
    auto& io = ImGui::GetIO();
    io.FontDefault = nullptr;
    io.Fonts->Clear();
    wchar_t directory[MAX_PATH]{};
    GetWindowsDirectoryW(directory, MAX_PATH);
    std::wstring path = std::wstring(directory) + L"\\Fonts\\segoeui.ttf";
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, utf8.data(), bytes, nullptr, nullptr);
    // Windows system font, loaded in place; never copied into the distribution.
    if (!io.Fonts->AddFontFromFileTTF(utf8.c_str(), 18.0f * fontDpi))
        io.Fonts->AddFontDefault();
    // Merge only the fixed label and characters actually used by preset names.
    // Rebuild outside a frame; do not allocate the entire Chinese glyph set.
    cloudWispLabelCjk = false;
    const std::wstring cjkPath = std::wstring(directory) + L"\\Fonts\\msyh.ttc";
    if (GetFileAttributesW(cjkPath.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        const int cjkBytes = WideCharToMultiByte(CP_UTF8, 0, cjkPath.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string cjkUtf8(static_cast<std::size_t>(cjkBytes), '\0');
        WideCharToMultiByte(CP_UTF8, 0, cjkPath.c_str(), -1, cjkUtf8.data(), cjkBytes, nullptr, nullptr);
        auto glyphs = presetNameGlyphs;
        for (ImWchar glyph : {ImWchar(0x4e91), ImWchar(0x5ea6), ImWchar(0x6d53), ImWchar(0x7d6e)})
            glyphs.push_back(glyph);
        std::sort(glyphs.begin(), glyphs.end());
        glyphs.erase(std::unique(glyphs.begin(), glyphs.end()), glyphs.end());
        workbenchGlyphRanges.clear();
        for (ImWchar glyph : glyphs)
        {
            workbenchGlyphRanges.push_back(glyph);
            workbenchGlyphRanges.push_back(glyph);
        }
        workbenchGlyphRanges.push_back(0);
        ImFontConfig merge;
        merge.MergeMode = true;
        cloudWispLabelCjk = io.Fonts->AddFontFromFileTTF(cjkUtf8.c_str(), 18.0f * fontDpi, &merge,
                                                         workbenchGlyphRanges.data()) != nullptr;
    }
    presetNameGlyphsDirty = false;
}
inline void CreateUi(HWND hwnd)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    auto& style=ImGui::GetStyle();
    style.WindowRounding=12.f; style.ChildRounding=8.f; style.PopupRounding=9.f;
    style.FrameRounding=5.f; style.TabRounding=6.f; style.GrabRounding=5.f; style.ScrollbarRounding=6.f;
    style.FramePadding=ImVec2(8,5); style.ItemSpacing=ImVec2(9,7);
    const ImVec4 midnight(.094f,.141f,.169f,.98f), panel(.133f,.192f,.220f,1), raised(.188f,.255f,.278f,1);
    const ImVec4 hover(.255f,.333f,.345f,1), active(.208f,.333f,.314f,1), brass(.855f,.763f,.578f,1);
    const ImVec4 rule(.250f,.310f,.326f,1), seaGlass(.61f,.76f,.70f,1);
    auto& ink=style.Colors;
    ink[ImGuiCol_Text]=ImVec4(.95f,.93f,.86f,1);
    ink[ImGuiCol_TextDisabled]=ImVec4(.69f,.72f,.66f,1);
    ink[ImGuiCol_WindowBg]=ink[ImGuiCol_PopupBg]=midnight;
    ink[ImGuiCol_TitleBg]=ink[ImGuiCol_TitleBgCollapsed]=ink[ImGuiCol_ScrollbarBg]=midnight;
    ink[ImGuiCol_TitleBgActive]=ink[ImGuiCol_MenuBarBg]=ink[ImGuiCol_TableHeaderBg]=panel;
    ink[ImGuiCol_FrameBg]=ink[ImGuiCol_Button]=ink[ImGuiCol_Tab]=ink[ImGuiCol_TabDimmed]=panel;
    ink[ImGuiCol_Header]=ink[ImGuiCol_TabDimmedSelected]=ink[ImGuiCol_ScrollbarGrab]=raised;
    ink[ImGuiCol_TabSelected]=ink[ImGuiCol_TabHovered]=ink[ImGuiCol_ButtonHovered]=hover;
    ink[ImGuiCol_FrameBgHovered]=ink[ImGuiCol_HeaderHovered]=ink[ImGuiCol_ScrollbarGrabHovered]=hover;
    ink[ImGuiCol_FrameBgActive]=ink[ImGuiCol_HeaderActive]=ink[ImGuiCol_ButtonActive]=active;
    ink[ImGuiCol_Separator]=ink[ImGuiCol_Border]=ink[ImGuiCol_TableBorderStrong]=rule;
    ink[ImGuiCol_TableBorderLight]=raised;
    ink[ImGuiCol_TextSelectedBg]=hover;
    ink[ImGuiCol_CheckMark]=ink[ImGuiCol_NavCursor]=ink[ImGuiCol_TabSelectedOverline]=brass;
    ink[ImGuiCol_SliderGrab]=ink[ImGuiCol_PlotLines]=ink[ImGuiCol_TextLink]=seaGlass;
    ink[ImGuiCol_SliderGrabActive]=ink[ImGuiCol_PlotLinesHovered]=ink[ImGuiCol_ScrollbarGrabActive]=brass;
    ink[ImGuiCol_SeparatorHovered]=ink[ImGuiCol_SeparatorActive]=brass;
    ink[ImGuiCol_TabDimmedSelectedOverline]=ink[ImGuiCol_ResizeGrip]=rule;
    ink[ImGuiCol_ResizeGripHovered]=seaGlass; ink[ImGuiCol_ResizeGripActive]=brass;
    currentDpi = fontDpi = ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
    LoadWorkbenchFonts();
    ImGui::GetStyle().ScaleAllSizes(currentDpi);
    if (!ImGui_ImplWin32_Init(hwnd))
    {
        ImGui::DestroyContext();
        throw std::runtime_error("ImGui Win32 initialization failed.");
    }
}
inline void UpdateDpi(HWND hwnd)
{
    const float scale = ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
    if (scale != currentDpi)
    {
        ImGui::GetStyle().ScaleAllSizes(scale / currentDpi);
        ImGui::GetIO().FontGlobalScale = scale / fontDpi;
        currentDpi = scale;
    }
}
inline bool WindowMessage(HWND hwnd, UINT message, WPARAM w, LPARAM l, bool open)
{
    if (!ImGui::GetCurrentContext())
        return false;
    ImGui_ImplWin32_WndProcHandler(hwnd, message, w, l);
    if ((!open && !parameterComparisonHeld) || workbench.picking)
        return false;
    // Resize, focus, DPI and close always continue to the application's owner.
    return message == WM_MOUSEMOVE || message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL ||
           message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK ||
           message == WM_RBUTTONDOWN || message == WM_RBUTTONUP || message == WM_MBUTTONDOWN ||
           message == WM_MBUTTONUP || message == WM_CHAR;
}
inline void FramePlot()
{
    const auto& h = workbench.history;
    ImGui::Text("Frame interval: mean %.2f ms | P95 %.2f | P99 %.2f | %zu samples", h.Average(), h.Percentile(.95f),
                h.Percentile(.99f), h.count);
    ImGui::PlotLines(
        "##frames",
        [](void* data, int index) { return static_cast<FrameHistory*>(data)->At(static_cast<std::size_t>(index)); },
        &workbench.history, static_cast<int>(h.count), 0, "Last 240 frame intervals (includes Present)", 0.0f,
        std::max(40.0f, h.Percentile(.99f) * 1.2f), ImVec2(-1, 105 * currentDpi));
    if (ImGui::Button("Clear frame history"))
        workbench.history = {};
}
inline bool BeginWorkbench(bool& open, int& page, const char* backend)
{
    const auto display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(18, 18), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(
        ImVec2(std::min(1060 * currentDpi, display.x - 36), std::min(700 * currentDpi, display.y - 36)),
        ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(520.0f, display.x), std::min(300.0f, display.y)), display);
    if (!ImGui::Begin("PirateDX Graphics Workbench", &open))
    {
        ImGui::End();
        return false;
    }
    const auto& io = ImGui::GetIO();
    const bool shortcut = !io.WantTextInput && !io.KeyCtrl && !io.KeyAlt && !io.KeySuper &&
        ImGui::IsKeyPressed(ImGuiKey_C, false);
    if (ImGui::Button("Language: English [C]") || shortcut)
        WorkbenchLanguage::chinese = !WorkbenchLanguage::chinese;
    ImGui::SameLine();
    ImGui::Text("%s   |   F1 close   |   F2 compact telemetry", backend);
    ImGui::Checkbox("Compact telemetry", &workbench.compact);
    ImGui::SameLine();
    ImGui::TextDisabled("Live scene continues; inspection adds rendering work.");
    ImGui::Separator();
    if (ImGui::BeginTabBar("GraphicsPages", ImGuiTabBarFlags_FittingPolicyScroll))
    {
        const int requested = ClampPage(page);
        const bool selectRequested = workbench.lastUiPage != requested;
        int selected = requested;
        for (int i = 0; i < PageCount; ++i)
        {
            // Selection is read from ImGui; external arena navigation gets a one-shot request.
            const auto flag = selectRequested && requested == i ? ImGuiTabItemFlags_SetSelected : 0;
            if (ImGui::BeginTabItem(PageNames[static_cast<std::size_t>(i)], nullptr, flag))
            {
                selected = i;
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
        page = selected;
    }
    workbench.page = page;
    workbench.lastUiPage = page;
    ImGui::BeginChild("GraphicsPageContent", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);
    return true;
}
inline void EndWorkbench()
{
    ImGui::EndChild();
    ImGui::End();
}
} // namespace PirateGraphics
