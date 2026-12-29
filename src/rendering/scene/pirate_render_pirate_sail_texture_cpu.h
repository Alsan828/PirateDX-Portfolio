#pragma once

// Original pirate sail top-level pixels, shared with the unchanged DX11
// GenerateMips upload. Native retains a full sRGB mip chain; its mip filtering
// is not a claim of device-specific DX11 GenerateMips visual acceptance.
#include "resources/town/pirate_town_texture_data.h"
#include "pirate_render_scene_human_original_cpu.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace PirateRender
{
inline constexpr std::uint32_t kPirateSailTextureSizeCpu=512;
inline std::vector<std::uint32_t> MakePirateSailTopPixelsCpu()
{
    constexpr auto size=kPirateSailTextureSizeCpu;
    std::vector<std::uint32_t> pixels(size*size);
    for(std::uint32_t y=0;y<size;++y)for(std::uint32_t x=0;x<size;++x) {
        const float u=(static_cast<float>(x)+0.5f)/size*2.0f-1.0f;
        const float v=(static_cast<float>(y)+0.5f)/size*2.0f-1.0f;
        const auto ellipse=[](float a,float b,float rx,float ry)
        {return a*a/(rx*rx)+b*b/(ry*ry)<=1.0f;};
        const bool bones=(std::abs(v+0.14f-u*0.70f)<0.047f ||
            std::abs(v+0.14f+u*0.70f)<0.047f) && std::abs(u)<0.58f;
        bool boneEnds=false;
        for(float side:{-1.0f,1.0f})for(float slope:{-1.0f,1.0f})
            boneEnds|=ellipse(u-side*0.57f,v+0.14f-side*slope*0.40f,0.075f,0.065f);
        const bool head=ellipse(u,v-0.22f,0.31f,0.36f) ||
            (std::abs(u)<0.22f && v>-0.23f && v<0.20f);
        const bool eyes=ellipse(std::abs(u)-0.135f,v-0.24f,0.09f,0.115f);
        const bool nose=v>-0.04f && v<0.12f && std::abs(u)<(0.12f-v)*0.40f;
        const bool teeth=v>-0.24f && v<-0.105f && std::abs(u)<0.23f &&
            std::abs(std::sin(u*58.0f))<0.20f;
        const bool ivory=(head||bones||boneEnds) && !(head&&(eyes||nose||teeth));
        const float grain=static_cast<float>((x*13u+y*7u)%11u)/255.0f;
        const bool stripe=std::abs(u)>0.88f;
        const float r=ivory ? 0.95f-grain : (stripe ? 0.34f : 0.055f)+grain;
        const float g=ivory ? 0.90f-grain : (stripe ? 0.065f : 0.060f)+grain;
        const float b=ivory ? 0.76f-grain : 0.065f+grain;
        pixels[y*size+x]=0xff000000u | (static_cast<std::uint32_t>(b*255)<<16) |
            (static_cast<std::uint32_t>(g*255)<<8) | static_cast<std::uint32_t>(r*255);
    }
    return pixels;
}
struct PirateSailTextureSourceCpu
{
    pirate::town::TextureImage image;
    std::uint64_t signature=0;
};
inline const PirateSailTextureSourceCpu& OriginalPirateSailTextureSourceCpu()
{
    static const PirateSailTextureSourceCpu source=[] {
        PirateSailTextureSourceCpu result;
        auto& image=result.image;
        image.width=image.height=kPirateSailTextureSizeCpu;image.kind=0;
        const auto pixels=MakePirateSailTopPixelsCpu();
        pirate::town::TextureMip top;
        top.width=image.width;top.height=image.height;top.pixels.resize(pixels.size()*4);
        std::memcpy(top.pixels.data(),pixels.data(),top.pixels.size());
        image.mips.push_back(std::move(top));
        const auto linear=[](std::uint8_t b) {
            const float s=static_cast<float>(b)/255.0f;
            return s<=0.04045f ? s/12.92f : std::pow((s+0.055f)/1.055f,2.4f);
        };
        const auto srgb=[](float l) {
            const float s=l<=0.0031308f ? l*12.92f : 1.055f*std::pow(l,1.0f/2.4f)-0.055f;
            return static_cast<std::uint8_t>(std::clamp(std::round(s*255.0f),0.0f,255.0f));
        };
        while(image.mips.back().width>1) {
            const auto& prior=image.mips.back();pirate::town::TextureMip mip;
            mip.width=prior.width/2;mip.height=prior.height/2;mip.pixels.resize(mip.width*mip.height*4);
            for(std::uint32_t y=0;y<mip.height;++y)for(std::uint32_t x=0;x<mip.width;++x) {
                const auto output=(std::size_t(y)*mip.width+x)*4;
                for(std::size_t c=0;c<3;++c) {
                    float sum=0;
                    for(std::uint32_t dy=0;dy<2;++dy)for(std::uint32_t dx=0;dx<2;++dx)
                        sum+=linear(prior.pixels[((std::size_t(y*2+dy)*prior.width+x*2+dx)*4)+c]);
                    mip.pixels[output+c]=srgb(sum*0.25f);
                }
                mip.pixels[output+3]=255;
            }
            image.mips.push_back(std::move(mip));
        }
        std::uint64_t hash=14695981039346656037ull;
        for(const auto& mip:image.mips) {
            SceneHumanHashBytesCpu(hash,&mip.width,sizeof(mip.width));
            SceneHumanHashBytesCpu(hash,&mip.height,sizeof(mip.height));
            SceneHumanHashBytesCpu(hash,mip.pixels.data(),mip.pixels.size());
        }
        result.signature=hash ? hash : 1;return result;
    }();
    return source;
}
} // namespace PirateRender
