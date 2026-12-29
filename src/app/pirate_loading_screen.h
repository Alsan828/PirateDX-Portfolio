#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>

namespace PirateLoadingScreen
{
// Shared by initial loading and deferred scene loading on the UI thread.
// Stage text is borrowed and must remain valid until the next stage is set.
struct State
{
    bool active = false;
    float progress = 0.0f;
    const wchar_t* stage = L"Starting...";
};

// Non-owning view of the host's BGRA raster. The provider keeps its pixels valid
// for the synchronous paint call; this module does not load or retain resources.
struct BackgroundView
{
    bool available = false;
    UINT width = 0;
    UINT height = 0;
    const void* bgra = nullptr;
};

using BackgroundProvider = BackgroundView (*)();

struct PaintingCrop
{
    float left, top, width, height;
};

inline PaintingCrop CoverCrop(float imageToWindowAspect)
{
    const float width = std::min(1.f, 1.f / imageToWindowAspect);
    const float height = std::min(1.f, imageToWindowAspect);
    // Keep the subject on the illustration side when the window crops the canvas.
    return {(1.f - width) * .23f, (1.f - height) * .5f, width, height};
}

struct Layout
{
    float x,y,w,h,inset,icon,title,statusSize,radius,rail;
};

inline Layout Compose(float width,float height)
{
    const float margin=std::min(.048f*height,.08f*width);
    const float panelWidth=std::min(.485f*height,width-2.f*margin);
    const float panelHeight=.151f*height;
    return {width-margin-panelWidth,height-margin-panelHeight,panelWidth,panelHeight,
        .021f*height,.053f*height,.034f*height,.021f*height,.019f*height,.004f*height};
}

inline const wchar_t* Title(int language)
{
    return language==1?L"海盗DX":language==2?L"パイレーツDX":L"PIRATE DX";
}

inline const wchar_t* Status(int language,float progress)
{
    if(progress>=1.f)
        return language==1?L"启航就绪":language==2?L"出航準備完了":L"Ready to sail";
    return language==1?L"正在准备航程":language==2?L"航海を準備中":L"Preparing the voyage";
}

inline const wchar_t* Font(int language,bool display)
{
    if(language==1)return display?L"SimSun":L"Microsoft YaHei UI";
    if(language==2)return display?L"Yu Mincho":L"Yu Gothic UI";
    return display?L"Georgia":L"Segoe UI";
}

constexpr COLORREF Ink=RGB(20,29,39), Ivory=RGB(249,232,200), Mist=RGB(192,206,202),
    Brass=RGB(232,181,109), Rail=RGB(87,103,105);
constexpr BYTE InkOpacity=225;

// The required provider is called after BeginPaint/GetClientRect, matching the
// original lazy-loading boundary. Keep state by reference for re-entrant updates.
void Paint(HWND window, const State& state, BackgroundProvider backgroundProvider, int language);
} // namespace PirateLoadingScreen
