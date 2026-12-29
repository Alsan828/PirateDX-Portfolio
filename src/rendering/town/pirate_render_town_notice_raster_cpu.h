#pragma once

// GDI MEMORY font canvas only: never captures a window or controls the desktop.
// The font, fitting loop, rectangles, antialiasing, pen and RGBA bytes are the
// original three-language notice producer. No GPU texture/mips are made here.
#include "pirate_render_town_notice_cpu.h"
#include <windows.h>
#include <cstring>

namespace PirateRender
{
inline TownNoticeRgbaCpu RasterizeTownNoticeInkCpu(const TownNoticeCopyCpu& copy,const wchar_t* face)
{
    constexpr int size = 512;
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), size, -size, 1, 32, BI_RGB};
    HDC dc = CreateCompatibleDC(nullptr);
    void* pixels = nullptr;
    HBITMAP bitmap = dc ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0) : nullptr;
    if (!dc || !bitmap || !pixels)
    {
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
        throw std::runtime_error("Cannot allocate town notice font canvas");
    }
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    struct CanvasOwner {
        HDC dc;HBITMAP bitmap;HGDIOBJ oldBitmap;
        ~CanvasOwner(){SelectObject(dc,oldBitmap);DeleteObject(bitmap);DeleteDC(dc);}
    } owner{dc,bitmap,oldBitmap};
    std::memset(pixels, 0, size * size * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255,255,255));
    const auto draw = [&](const std::wstring& text, RECT bounds, int maxSize, bool bold)
    {
        for (int height = maxSize; height >= 18; height -= 2)
        {
            HFONT font = CreateFontW(-height, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,
                ANTIALIASED_QUALITY,DEFAULT_PITCH,face);
            HGDIOBJ oldFont = SelectObject(dc, font ? static_cast<HGDIOBJ>(font) : GetStockObject(DEFAULT_GUI_FONT));
            RECT measured = bounds;
            DrawTextW(dc, text.c_str(), -1, &measured, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
            const bool fits = measured.bottom <= bounds.bottom && measured.right <= bounds.right;
            if (fits || height == 18)
                DrawTextW(dc, text.c_str(), -1, &bounds, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
            SelectObject(dc, oldFont);
            if (font) DeleteObject(font);
            if (fits) break;
        }
    };
    draw(copy.title, {16,12,496,144}, 58, true);
    draw(copy.objective, {20,171,492,328}, 38, false);
    draw(copy.destination, {20,345,492,396}, 32, true);
    draw(copy.reward, {16,409,496,453}, 36, true);
    draw(copy.status, {16,468,496,510}, 30, false);
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(230,230,230));
    HGDIOBJ oldPen = SelectObject(dc, pen);
    MoveToEx(dc, 64, 154, nullptr); LineTo(dc, 448, 154);
    SelectObject(dc, oldPen); DeleteObject(pen);
    GdiFlush();
    std::vector<uint8_t> rgba(size * size * 4);
    const auto* source = static_cast<const uint8_t*>(pixels);
    for (size_t p = 0; p < rgba.size(); p += 4)
    {
        rgba[p] = 47; rgba[p+1] = 27; rgba[p+2] = 13;
        rgba[p+3] = std::max(source[p], std::max(source[p+1], source[p+2]));
    }
    TownNoticeRgbaCpu result;result.pixels=std::move(rgba);return result;
}
} // namespace PirateRender

