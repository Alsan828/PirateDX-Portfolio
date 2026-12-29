#pragma once

#include "rendering/mesh/pirate_render_mesh_upload.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
struct UiTextMeshCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    float aspect = 0.0f;
};

// Call only for published immutable ink (the renderer creates shared<const>
// objects). Lock the original live owner on lookup so address reuse cannot
// borrow another mesh's seal. Weak entries do not retain evicted font meshes.
inline std::uint64_t ImmutableUiTextSignatureCpu(const std::shared_ptr<const UiTextMeshCpu>& ink)
{
    if (!ink || ink->vertices.empty() || ink->indices.empty() ||
        !std::isfinite(ink->aspect) || ink->aspect <= 0)
        throw std::runtime_error("Immutable Unicode ink is incomplete.");
    struct Entry
    {
        std::weak_ptr<const UiTextMeshCpu> source;
        const MeshVertex* vertices = nullptr;
        const std::uint16_t* indices = nullptr;
        std::size_t vertexCount = 0, indexCount = 0;
        float aspect = 0;
        std::uint64_t signature = 0;
    };
    static thread_local std::array<Entry, 128> entries{};
    static thread_local std::size_t next = 0;
    const auto digest = [&]()
    {
        for (const auto& v : ink->vertices)
            for (float f : {v.position.x, v.position.y, v.position.z,
                v.color.x, v.color.y, v.color.z, v.color.w,
                v.uv.x, v.uv.y, v.flags.x, v.flags.y})
                if (!std::isfinite(f))
                    throw std::runtime_error("Immutable Unicode ink contains nonfinite geometry.");
        for (auto index : ink->indices)
            if (index >= ink->vertices.size())
                throw std::runtime_error("Immutable Unicode ink index is invalid.");
        std::uint64_t hash = 14695981039346656037ull;
        const auto bytes = [&](const void* data, std::size_t size)
        {
            const auto* first = static_cast<const unsigned char*>(data);
            for (std::size_t i = 0; i < size; ++i) { hash ^= first[i]; hash *= 1099511628211ull; }
        };
        const auto vertexCount = ink->vertices.size(), indexCount = ink->indices.size();
        bytes(&ink->aspect, sizeof(ink->aspect));
        bytes(&vertexCount, sizeof(vertexCount)); bytes(&indexCount, sizeof(indexCount));
        bytes(ink->vertices.data(), vertexCount * sizeof(MeshVertex));
        bytes(ink->indices.data(), indexCount * sizeof(std::uint16_t));
        return hash ? hash : 1;
    };
    for (const auto& entry : entries)
        if (entry.source.lock() == ink)
        {
            if (entry.vertices != ink->vertices.data() || entry.indices != ink->indices.data() ||
                entry.vertexCount != ink->vertices.size() || entry.indexCount != ink->indices.size() ||
                entry.aspect != ink->aspect || !entry.signature)
                throw std::runtime_error("Published immutable Unicode ink storage changed.");
#if !defined(NDEBUG)
            if (digest() != entry.signature)
                throw std::runtime_error("Debug immutable Unicode ink content changed.");
#endif
            return entry.signature;
        }
    const auto signature = digest();
    entries[next] = {ink, ink->vertices.data(), ink->indices.data(),
        ink->vertices.size(), ink->indices.size(), ink->aspect, signature};
    next = (next + 1) % entries.size();
    return signature;
}

struct UiTextFontCpu
{
    const wchar_t* face = L"Microsoft YaHei UI";
    int height = -38;
    int weight = FW_SEMIBOLD;
    int characterExtra = 0;
};

// Device-free part of MakeUnicodeHudTextMesh. The original ink thresholds,
// 1536x64 canvas, two-pixel blocks and R16 exhaustion behavior are retained.
// Font/language selection stays with the existing gameplay UI owner.
inline UiTextMeshCpu PrepareUiUnicodeTextMeshCpu(const wchar_t* text,
    const DirectX::XMFLOAT4& color, const UiTextFontCpu& style)
{
    UiTextMeshCpu cpu;
    if (!text || !text[0]) return cpu;
    constexpr int canvasWidth = 1536, canvasHeight = 64;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = canvasWidth;
    info.bmiHeader.biHeight = -canvasHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* raw = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &raw, nullptr, 0) : nullptr;
    if (!dc || !bitmap || !raw)
    {
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
        return cpu;
    }
    const HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    HFONT font = CreateFontW(style.height, 0, 0, 0, style.weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, style.face);
    const HGDIOBJ oldFont = SelectObject(dc, font ? static_cast<HGDIOBJ>(font) : GetStockObject(DEFAULT_GUI_FONT));
    std::memset(raw, 0, static_cast<std::size_t>(canvasWidth) * canvasHeight * 4u);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    SetTextCharacterExtra(dc, style.characterExtra);
    RECT textRect{2, 1, canvasWidth - 2, canvasHeight - 1};
    DrawTextW(dc, text, -1, &textRect, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
    GdiFlush(); // Finish GDI writes before reading the DIB on this thread.
    const auto* pixels = static_cast<const std::uint8_t*>(raw);
    int minX = canvasWidth, minY = canvasHeight, maxX = -1, maxY = -1;
    for (int y = 0; y < canvasHeight; ++y) for (int x = 0; x < canvasWidth; ++x)
    {
        const auto offset = (static_cast<std::size_t>(y) * canvasWidth + x) * 4u;
        const auto intensity = std::max(pixels[offset], std::max(pixels[offset + 1], pixels[offset + 2]));
        if (intensity < 48) continue;
        minX = std::min(minX, x); minY = std::min(minY, y);
        maxX = std::max(maxX, x); maxY = std::max(maxY, y);
    }
    // Restore/delete GDI objects even if vector growth below throws.
    struct Cleanup
    {
        HDC dc; HBITMAP bitmap; HFONT font; HGDIOBJ oldBitmap, oldFont;
        ~Cleanup()
        {
            SelectObject(dc, oldFont); SelectObject(dc, oldBitmap);
            if (font) DeleteObject(font);
            DeleteObject(bitmap); DeleteDC(dc);
        }
    } cleanup{dc, bitmap, font, oldBitmap, oldFont};
    if (maxX < minX || maxY < minY) return cpu;
    constexpr int block = 2;
    const int pixelWidth = std::max(1, maxX - minX + 1), pixelHeight = std::max(1, maxY - minY + 1);
    cpu.aspect = static_cast<float>(pixelWidth) / static_cast<float>(pixelHeight);
    for (int y = minY; y <= maxY; y += block) for (int x = minX; x <= maxX; x += block)
    {
        std::uint8_t intensity = 0;
        for (int by = 0; by < block && y + by <= maxY; ++by)
            for (int bx = 0; bx < block && x + bx <= maxX; ++bx)
            {
                const auto offset = (static_cast<std::size_t>(y + by) * canvasWidth + x + bx) * 4u;
                intensity = std::max(intensity, std::max(pixels[offset], std::max(pixels[offset + 1], pixels[offset + 2])));
            }
        if (intensity < 64 || cpu.vertices.size() + 4u > 65535u) continue;
        const float x0 = static_cast<float>(x - minX) / pixelWidth - 0.5f;
        const float x1 = static_cast<float>(std::min(x + block, maxX + 1) - minX) / pixelWidth - 0.5f;
        const float y1 = 0.5f - static_cast<float>(y - minY) / pixelHeight;
        const float y0 = 0.5f - static_cast<float>(std::min(y + block, maxY + 1) - minY) / pixelHeight;
        const auto base = static_cast<std::uint16_t>(cpu.vertices.size());
        cpu.vertices.push_back({{x0, y0, 0}, color}); cpu.vertices.push_back({{x1, y0, 0}, color});
        cpu.vertices.push_back({{x1, y1, 0}, color}); cpu.vertices.push_back({{x0, y1, 0}, color});
        cpu.indices.insert(cpu.indices.end(), {base, static_cast<std::uint16_t>(base + 1),
            static_cast<std::uint16_t>(base + 2), base, static_cast<std::uint16_t>(base + 2),
            static_cast<std::uint16_t>(base + 3)});
    }
    return cpu;
}
}
