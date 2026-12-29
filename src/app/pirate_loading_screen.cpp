#include "pirate_loading_screen.h"

#include <cmath>
#include <cwchar>

namespace PirateLoadingScreen
{
void Paint(HWND hwnd, const State& state, BackgroundProvider backgroundProvider, int language)
{
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd, &paint);
    RECT client{};
    GetClientRect(hwnd, &client);
    const BackgroundView raster = backgroundProvider();
    const bool hasBackground = raster.available;
    if (hasBackground)
    {
        BITMAPINFO bitmapInfo{};
        bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bitmapInfo.bmiHeader.biWidth = static_cast<LONG>(raster.width);
        bitmapInfo.bmiHeader.biHeight = -static_cast<LONG>(raster.height);
        bitmapInfo.bmiHeader.biPlanes = 1;
        bitmapInfo.bmiHeader.biBitCount = 32;
        bitmapInfo.bmiHeader.biCompression = BI_RGB;
        const int clientWidth = std::max(1L, client.right - client.left);
        const int clientHeight = std::max(1L, client.bottom - client.top);
        const float clientAspect = static_cast<float>(clientWidth) / static_cast<float>(clientHeight);
        const float imageAspect =
            static_cast<float>(raster.width) / static_cast<float>(std::max<UINT>(raster.height, 1));
        const auto crop = CoverCrop(imageAspect / clientAspect);
        const int sourceX = static_cast<int>(crop.left * raster.width);
        const int sourceY = static_cast<int>(crop.top * raster.height);
        const int sourceWidth = std::max(1, static_cast<int>(crop.width * raster.width));
        const int sourceHeight = std::max(1, static_cast<int>(crop.height * raster.height));
        SetStretchBltMode(dc,HALFTONE);
        StretchDIBits(dc, client.left, client.top, clientWidth, clientHeight, sourceX, sourceY, sourceWidth,
                      sourceHeight, raster.bgra, &bitmapInfo, DIB_RGB_COLORS, SRCCOPY);
    }
    const int width = std::max(1L, client.right-client.left);
    const int height = std::max(1L, client.bottom-client.top);
    auto rectangle = [&](RECT bounds, COLORREF color) {
        HBRUSH brush = CreateSolidBrush(color);
        FillRect(dc,&bounds,brush);
        DeleteObject(brush);
    };
    if (!hasBackground) rectangle(client,Ink);
    const float progress=std::clamp(state.progress,0.f,1.f);
    const float axis=width*(.79f-std::clamp((float(height)/width-.61f)*.19f,0.f,.07f));
    const float span=std::min(.236f*width,.31f*height);
    const int rail=int(.608f*height);
    const int left=int(axis-.5f*span),right=int(axis+.5f*span);
    const int stop=left+int(span*progress);
    SetBkMode(dc,TRANSPARENT);
    HFONT font=CreateFontW(-std::max(12,int(.022f*height)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
        DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,Font(language,true));
    const auto old=SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
    RECT bounds{left,int(.529f*height),right,int(.589f*height)};
    SetTextColor(dc,Ink);
    DrawTextW(dc,Status(language,progress),-1,&bounds,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    OffsetRect(&bounds,0,-1);
    SetTextColor(dc,Ivory);
    DrawTextW(dc,Status(language,progress),-1,&bounds,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    SelectObject(dc,old);if(font)DeleteObject(font);
    rectangle({left,rail,right,rail+1},Rail);
    if(stop>left)rectangle({left,rail,stop,rail+std::max(1,height/700)},RGB(221,190,139));
    rectangle({stop,rail-height/180,stop+1,rail+height/180},Ivory);
    EndPaint(hwnd, &paint);
}

} // namespace PirateLoadingScreen
