#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace PirateVoyageStationery
{
using Texture = PirateRenderDX11::UiTextureAsset;
struct Plates
{
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Texture paper, ship;
    std::array<Texture,2> surveyWash;
};
inline Plates& Current()
{
    static Plates plates;
    if (plates.device.Get() != g_renderer.device.Get())
    {
        plates = {};
        plates.device = g_renderer.device;
    }
    return plates;
}

inline Texture MakePaper(ID3D11Device* device)
{
    constexpr unsigned width = 512, height = 320;
    std::vector<std::uint8_t> pixels(width * height * 4);
    std::uint32_t seed = 10639;
    for (unsigned y = 0; y < height; ++y)
    {
        for (unsigned x = 0; x < width; ++x)
        {
            seed = seed * 1664525u + 1013904223u;
            const float tooth=float(seed>>24)/84.f-1.5f;
            const float edge=std::min({float(x),float(width-1-x),float(y),float(height-1-y)});
            const float lift=y<3 ? 5.f : (y+6>height ? -10.f : 0.f);
            const float ink=tooth+lift+(edge<1.f?-9.f:0.f);
            auto* p=pixels.data()+(size_t(y)*width+x)*4;
            p[0]=static_cast<std::uint8_t>(187.f+ink);
            p[1]=static_cast<std::uint8_t>(219.f+ink);
            p[2]=static_cast<std::uint8_t>(244.f+ink);
            const bool corner=(x+y<7)||(width-1-x+y<4)||(width-1-x+height-1-y<9);
            p[3]=corner?0:255;
        }
    }
    return PirateRenderDX11::UploadUiTexture(device, {pixels.data(),pixels.size(),width,height});
}

inline Texture MakeSurveyWash(ID3D11Device* device,bool localSight)
{
    constexpr unsigned side=192;
    std::vector<std::uint8_t> pixels(size_t(side)*side*4);
    for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x)
    {
        const float dx=(x+.5f)*2.f/side-1.f,dy=(y+.5f)*2.f/side-1.f;
        const float r=std::sqrt(dx*dx+dy*dy);
        const float t=std::clamp((1.f-r)/(localSight?.24f:.45f),0.f,1.f);
        const float coverage=t*t*(3.f-2.f*t);
        auto* p=pixels.data()+(size_t(y)*side+x)*4;
        // The deep blue survey ink remains distinct from the paler chart ground.
        p[0]=localSight?125:148;p[1]=localSight?122:140;p[2]=localSight?82:108;
        p[3]=static_cast<std::uint8_t>(coverage*(localSight?150.f:92.f));
    }
    return PirateRenderDX11::UploadUiTexture(device,{pixels.data(),pixels.size(),side,side});
}

inline Texture MakeShip(ID3D11Device* device)
{
    constexpr unsigned width = 240, height = 140;
    static constexpr std::uint8_t runs[] = {
#include "pirate_voyage_ship_mask.inl"
    };
    static_assert(sizeof(runs)%2 == 0);
    std::vector<std::uint8_t> pixels(width * height * 4);
    size_t pos = 0;
    for (size_t i = 0; i < sizeof(runs); i += 2)
    {
        for (unsigned n = 0; n < runs[i]; ++n)
        {
            if (pos >= pixels.size()) throw std::runtime_error("Ship engraving exceeds its plate");
            pixels[pos++] = 58; pixels[pos++] = 55; pixels[pos++] = 34;
            pixels[pos++] = runs[i+1];
        }
    }
    if (pos != pixels.size()) throw std::runtime_error("Ship engraving is incomplete");
    return PirateRenderDX11::UploadUiTexture(device, {pixels.data(),pixels.size(),width,height});
}
}

inline void DrawVoyagePaper(float left,float top,float width,float height)
{
    if (width<=0 || height<=0 || !g_renderer.device) return;
    const float radius=.0012f;
    if(DrawMarinerSurface(0,left,top,width,height,radius))return;
    auto& plates = PirateVoyageStationery::Current();
    if (!plates.paper) plates.paper = PirateVoyageStationery::MakePaper(plates.device.Get());
    DrawRoundedImageUv(plates.paper.Get(),left,top,width,height,radius,0,0,1,1);
}

inline void DrawVoyageShipPrint(float left,float top,float width,float height)
{
    if (width<=0 || height<=0 || !g_renderer.device) return;
    auto& plates = PirateVoyageStationery::Current();
    if (!plates.ship) plates.ship = PirateVoyageStationery::MakeShip(plates.device.Get());
    const float correctedWidth = std::min(width, height*HudXFromY(240.f/140.f));
    const float correctedHeight = correctedWidth/std::max(.0001f,HudXFromY(240.f/140.f));
    DrawMenuBackgroundLayerUv(plates.ship.Get(),left+width*.5f,top+height*.5f,correctedWidth,correctedHeight,0,true,0,0,1,1);
}
