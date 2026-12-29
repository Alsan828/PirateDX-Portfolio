#pragma once

namespace PresentationResize
{
inline ID3D11Device* completedDevice = nullptr;
inline IDXGISwapChain* completedSwapChain = nullptr;
inline UINT completedDpi = 0;

inline UINT WindowDpi()
{
    using GetDpiFn = UINT(WINAPI*)(HWND);
    static const auto getDpi = reinterpret_cast<GetDpiFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    // Older systems retain the rebuild path rather than assuming a DPI value.
    return getDpi ? getDpi(g_renderer.hwnd) : 0;
}

inline void MarkComplete()
{
    completedDevice = g_renderer.device.Get();
    completedSwapChain = g_renderer.swapChain.Get();
    completedDpi = WindowDpi();
}

inline const char* MissingResource()
{
#define PIRATE_REQUIRE_PRESENTATION_RESOURCE(member) if (!TownSceneResolution::Present(g_renderer.member)) return #member;
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(backBufferRtv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(characterBookTurnOldSrv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(characterBookTurnOldTexture)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(weatherFieldSrv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(weatherFieldTexture)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(shadowDepthSrv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(shadowDepthView)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(shadowDepthTexture)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(waterReflectionDepthView)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(waterReflectionDepthSrv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(waterReflectionDepthTexture)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(waterReflectionSrv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(waterReflectionRtv)
    PIRATE_REQUIRE_PRESENTATION_RESOURCE(waterReflectionTexture)
#undef PIRATE_REQUIRE_PRESENTATION_RESOURCE
    return TownSceneResolution::MissingRendererResource();
}

struct Observation
{
    UINT clientWidth = 0, clientHeight = 0, bufferWidth = 0, bufferHeight = 0, dpi = 0;
    UINT resourceDpi = completedDpi;
    uint64_t generation = TownSceneResolution::generation;
    HRESULT bufferResult = E_FAIL, deviceResult = E_FAIL;
    const char* reason = "no_swap_chain";
    const char* missingResource = "";
};

// Return scalars only: every temporary back-buffer reference must be released
// before the caller reaches ResizeBuffers, including the RTV's GetResource.
inline Observation Inspect()
{
    Observation result;
    result.dpi = WindowDpi();
    RECT client{};
    const bool clientValid = GetClientRect(g_renderer.hwnd, &client) != FALSE;
    result.clientWidth = static_cast<UINT>(std::max<LONG>(client.right - client.left, 0));
    result.clientHeight = static_cast<UINT>(std::max<LONG>(client.bottom - client.top, 0));
    if (!g_renderer.swapChain) return result;
    ComPtr<ID3D11Texture2D> buffer;
    result.bufferResult = g_renderer.swapChain->GetBuffer(0, IID_PPV_ARGS(&buffer));
    if (SUCCEEDED(result.bufferResult))
    {
        D3D11_TEXTURE2D_DESC desc{};
        buffer->GetDesc(&desc);
        result.bufferWidth = desc.Width; result.bufferHeight = desc.Height;
    }
    const auto reject = [&](const char* reason) { result.reason = reason; return result; };
    if (!g_renderer.device || !g_renderer.context) return reject("renderer_not_ready");
    result.deviceResult = g_renderer.device->GetDeviceRemovedReason();
    if (FAILED(result.deviceResult)) return reject("device_removed");
    if (FAILED(result.bufferResult)) return reject("back_buffer_unavailable");
    ComPtr<ID3D11Device> bufferDevice;
    buffer->GetDevice(&bufferDevice);
    if (completedDevice != g_renderer.device.Get() || bufferDevice.Get() != g_renderer.device.Get() ||
        TownSceneResolution::device != g_renderer.device.Get()) return reject("device_changed_or_not_initialized");
    if (completedSwapChain != g_renderer.swapChain.Get()) return reject("swap_chain_changed");
    if (!clientValid) return reject("client_rect_unavailable");
    if (!result.clientWidth || !result.clientHeight) return reject("empty_client_extent");
    if (result.bufferWidth != result.clientWidth || result.bufferHeight != result.clientHeight)
        return reject("client_buffer_extent_changed");
    if (g_renderer.width != result.clientWidth || g_renderer.height != result.clientHeight)
        return reject("renderer_extent_stale");
    if (!result.dpi || !completedDpi) return reject("dpi_unavailable");
    if (result.dpi != completedDpi) return reject("dpi_changed");
    if (const char* missing = MissingResource())
    {
        result.missingResource = missing;
        return reject("missing_resource");
    }
    ComPtr<ID3D11Resource> viewResource;
    g_renderer.backBufferRtv->GetResource(&viewResource);
    ComPtr<ID3D11Texture2D> viewTexture;
    if (FAILED(viewResource.As(&viewTexture)) || viewTexture.Get() != buffer.Get())
        return reject("back_buffer_view_mismatch");
    result.reason = "unchanged_complete";
    return result;
}

inline void Audit(const char* source, const char* action, const Observation& before,
    const Observation& after, HRESULT resizeResult, bool resizeAttempted)
{
    if (!g_townPerfEnabled && !g_townGameplayTestActive) return;
    std::ofstream out(TownPerformanceDirectory() / "resize_events.jsonl", std::ios::app);
    out.imbue(std::locale::classic());
    out << "{\"tick_ms\":" << GetTickCount64() << ",\"source\":" << std::quoted(source)
        << ",\"action\":" << std::quoted(action) << ",\"reason\":" << std::quoted(before.reason)
        << ",\"missing_resource\":" << std::quoted(before.missingResource)
        << ",\"requested_width\":" << before.clientWidth << ",\"requested_height\":" << before.clientHeight
        << ",\"buffer_width_before\":" << before.bufferWidth << ",\"buffer_height_before\":" << before.bufferHeight
        << ",\"buffer_width_after\":" << after.bufferWidth << ",\"buffer_height_after\":" << after.bufferHeight
        << ",\"window_dpi_before\":" << before.dpi << ",\"window_dpi_after\":" << after.dpi
        << ",\"resource_dpi_before\":" << before.resourceDpi << ",\"resource_dpi_after\":" << after.resourceDpi
        << ",\"generation_before\":" << before.generation << ",\"generation_after\":" << after.generation
        << ",\"scene_width\":" << SceneRenderWidth() << ",\"scene_height\":" << SceneRenderHeight()
        << ",\"buffer_hresult_before\":" << before.bufferResult << ",\"buffer_hresult_after\":" << after.bufferResult
        << ",\"device_hresult\":" << before.deviceResult
        << ",\"resize_attempted\":" << (resizeAttempted ? "true" : "false")
        << ",\"resize_hresult\":" << resizeResult << ",\"after_reason\":" << std::quoted(after.reason) << "}\n";
}
}
