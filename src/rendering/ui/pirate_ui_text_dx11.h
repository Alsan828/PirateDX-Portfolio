#pragma once
#include <unordered_map>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <climits>

// Renderer-thread text tiles. Raster coverage is grayscale, never ClearType;
// the registered straight-alpha texture lease lives through synchronous submit.
namespace PirateUiText
{
struct Tile {
    PirateRenderDX11::UiTextureAsset texture;
    int width=0,height=0,advance=0;
    int inkTop=0,inkBottom=0; // Pixel rows relative to the line origin, bottom exclusive.
    std::uint64_t used=0;
    std::size_t bytes=0;
};
inline std::unordered_map<std::wstring,Tile> cache;
inline Microsoft::WRL::ComPtr<ID3D11Device> device;
inline std::uint64_t serial=0,hits=0,misses=0;
inline std::size_t bytes=0;
constexpr std::size_t MaximumBytes=32u*1024u*1024u,MaximumTiles=2048;

inline void Reset()
{ cache.clear();device.Reset();bytes=0;serial=hits=misses=0; }

inline const wchar_t* FontFace(bool display)
{
    if (g_gameLanguage==GameLanguage::Japanese) return display ? L"Yu Mincho" : L"Yu Gothic UI";
    if (g_gameLanguage==GameLanguage::SimplifiedChinese) return display ? L"SimSun" : L"Microsoft YaHei UI";
    return display ? L"Georgia" : L"Segoe UI";
}

inline Tile& Get(const std::wstring& text,int pixels,bool bold,const XMFLOAT4& color,bool display=false)
{
    if(device.Get()!=g_renderer.device.Get()){Reset();device=g_renderer.device;}
    pixels=std::clamp(pixels,12,220);
    const auto channel=[](float v){return static_cast<unsigned>(std::clamp(v,0.f,1.f)*255.f+.5f);};
    const unsigned rgb=channel(color.x)|(channel(color.y)<<8)|(channel(color.z)<<16);
    const wchar_t* face=FontFace(display);
    const std::wstring key=std::to_wstring(pixels)+L":"+std::to_wstring(bold)+L":"+
        face+L":"+std::to_wstring(rgb)+L":"+text;
    ++serial;
    if(auto found=cache.find(key);found!=cache.end()){++hits;found->second.used=serial;return found->second;}
    ++misses;
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc)throw std::runtime_error("UI text DC creation failed");
    HFONT font=CreateFontW(-pixels,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,face);
    const HGDIOBJ oldFont=SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
    SIZE extent{};GetTextExtentPoint32W(dc,text.data(),static_cast<int>(text.size()),&extent);
    TEXTMETRICW metrics{};GetTextMetricsW(dc,&metrics);
    Tile tile;
    tile.advance=std::max(1,static_cast<int>(extent.cx));
    const bool digit=text.size()==1&&text[0]>=L'0'&&text[0]<=L'9';
    if(digit){int advances[10]{};if(GetCharWidth32W(dc,L'0',L'9',advances))tile.advance=std::max(1,*std::max_element(advances,advances+10));}
    tile.width=std::clamp(tile.advance+4,1,4096);
    tile.height=std::max(1,static_cast<int>(metrics.tmHeight)+4);
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=tile.width;info.bmiHeader.biHeight=-tile.height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixelsData=nullptr;
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixelsData,nullptr,0);
    if(!bitmap||!pixelsData){SelectObject(dc,oldFont);if(font)DeleteObject(font);DeleteDC(dc);
        throw std::runtime_error("UI text raster creation failed");}
    const HGDIOBJ oldBitmap=SelectObject(dc,bitmap);
    tile.bytes=std::size_t(tile.width)*tile.height*4;
    std::memset(pixelsData,0,tile.bytes);
    SetTextColor(dc,RGB(255,255,255));SetBkMode(dc,TRANSPARENT);
    TextOutW(dc,2+(digit?(tile.advance-static_cast<int>(extent.cx))/2:0),2,text.data(),static_cast<int>(text.size()));GdiFlush();
    auto* raster=static_cast<unsigned char*>(pixelsData);
    std::size_t first=tile.bytes,last=0;
    for(std::size_t i=0;i<tile.bytes;i+=4){const auto coverage=std::max({raster[i],raster[i+1],raster[i+2]});
        if(coverage>=32){first=std::min(first,i);last=i;}
        raster[i]=static_cast<unsigned char>(channel(color.z));raster[i+1]=static_cast<unsigned char>(channel(color.y));
        raster[i+2]=static_cast<unsigned char>(channel(color.x));raster[i+3]=coverage;}
    if(first<tile.bytes){
        tile.inkTop=static_cast<int>(first/(tile.width*4))-2;
        tile.inkBottom=static_cast<int>(last/(tile.width*4))-1;
    }
    try{tile.texture=PirateRenderDX11::UploadUiTexture(device.Get(),
        {pixelsData,tile.bytes,static_cast<unsigned>(tile.width),static_cast<unsigned>(tile.height)});}
    catch(...){SelectObject(dc,oldBitmap);DeleteObject(bitmap);SelectObject(dc,oldFont);if(font)DeleteObject(font);DeleteDC(dc);throw;}
    SelectObject(dc,oldBitmap);DeleteObject(bitmap);SelectObject(dc,oldFont);if(font)DeleteObject(font);DeleteDC(dc);
    while(!cache.empty()&&(cache.size()>=MaximumTiles||bytes+tile.bytes>MaximumBytes)){
        auto oldest=std::min_element(cache.begin(),cache.end(),[](const auto& a,const auto& b){return a.second.used<b.second.used;});
        bytes-=oldest->second.bytes;cache.erase(oldest);
    }
    tile.used=serial;bytes+=tile.bytes;
    return cache.emplace(key,std::move(tile)).first->second;
}

inline std::unordered_map<std::wstring,int> measurements;
inline float Measure(const std::wstring& text,float height,bool bold)
{
    if(text.empty()||height<=0)return 0;
    const int pixels=std::clamp(static_cast<int>(std::lround(height*g_renderer.height)),12,220);
    const wchar_t* face=FontFace((bold||height>=.017f) && pixels>=15);
    const std::wstring key=std::to_wstring(pixels)+L":"+std::to_wstring(bold)+L":"+
        face+L":"+text;
    if(auto found=measurements.find(key);found!=measurements.end())return float(found->second)/std::max(1u,g_renderer.width);
    HDC dc=CreateCompatibleDC(nullptr);
    if(!dc)return 0;
    HFONT font=CreateFontW(-pixels,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,
        face);
    const auto old=SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
    int digitAdvances[10]{};GetCharWidth32W(dc,L'0',L'9',digitAdvances);
    const int digitAdvance=std::max(1,*std::max_element(digitAdvances,digitAdvances+10));
    int advance=0;std::size_t cursor=0;
    while(cursor<text.size()){
        if(text[cursor]>=L'0'&&text[cursor]<=L'9'){advance+=digitAdvance;++cursor;continue;}
        const auto start=cursor;
        while(cursor<text.size()&&!(text[cursor]>=L'0'&&text[cursor]<=L'9')&&cursor-start<32)++cursor;
        SIZE run{};GetTextExtentPoint32W(dc,text.data()+start,static_cast<int>(cursor-start),&run);advance+=run.cx;
    }
    SelectObject(dc,old);if(font)DeleteObject(font);DeleteDC(dc);
    if(measurements.size()>=2048)measurements.clear();
    measurements.emplace(key,advance);
    return float(advance)/std::max(1u,g_renderer.width);
}

// Keep digit runs finite: variable counters reuse individual digit tiles and
// stable label/unit runs, all aligned to the font's common top and advance.
template<class Emit> inline void Runs(const std::wstring& text,Emit&& emit)
{
    std::size_t start=0;
    for(std::size_t i=0;i<text.size();++i){
        if(text[i]>=L'0'&&text[i]<=L'9'){
            if(i>start)emit(text.substr(start,i-start));emit(text.substr(i,1));start=i+1;
        }else if(i-start>=32){emit(text.substr(start,i-start));start=i;}
    }
    if(start<text.size())emit(text.substr(start));
}
inline float CenteredLineTop(float centerY,const std::wstring& text,float height,const XMFLOAT4& color,bool bold)
{
    const float viewport=float(std::max(1u,g_renderer.height));
    const int px=std::clamp(static_cast<int>(std::lround(height*viewport)),12,220);
    int first=INT_MAX,last=INT_MIN;
    Runs(text,[&](const std::wstring& run){
        const auto& tile=Get(run,px,bold,color,(bold||height>=.017f) && px>=15);
        if(tile.inkBottom>tile.inkTop){first=std::min(first,tile.inkTop);last=std::max(last,tile.inkBottom);}
    });
    return first<last?std::round(centerY*viewport-(first+last)*.5f)/viewport:centerY;
}
inline float Line(float x,float y,const std::wstring& text,float height,const XMFLOAT4& color,bool draw,bool bold=false)
{
    if(text.empty()||height<=0||!g_renderer.device)return x;
    const int px=std::clamp(static_cast<int>(std::lround(height*g_renderer.height)),12,220);
    Runs(text,[&](const std::wstring& run){
        auto& tile=Get(run,px,bold,color,(bold||height>=.017f) && px>=15);
        const float w=float(tile.width)/std::max(1u,g_renderer.width),h=float(tile.height)/std::max(1u,g_renderer.height);
        if(draw)DrawMenuBackgroundLayerUv(tile.texture.Get(),x+w*.5f-2.f/g_renderer.width,y+h*.5f-2.f/g_renderer.height,
            w,h,0,true,0,0,1,1);
        x+=float(tile.advance)/std::max(1u,g_renderer.width);
    });
    return x;
}
}
