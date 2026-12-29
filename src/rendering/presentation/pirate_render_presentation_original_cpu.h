#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace PirateRender
{
// Use the existing display transform on the frozen December build. A
// later voyage colour pass can still select its own display parameters.
inline bool prologueDisplay=false;
struct OriginalPresentationViewportCpu
{
    float x=0,y=0,width=0,height=0,minDepth=0,maxDepth=1;
};
inline OriginalPresentationViewportCpu ResolveOriginalPresentationViewportCpu(
    std::uint32_t width,std::uint32_t height,std::uint32_t renderWidth,std::uint32_t renderHeight)
{
    const float windowWidth=float(std::max(width,1u)),windowHeight=float(std::max(height,1u));
    const float aspect=float(renderWidth)/float(renderHeight);
    float viewportWidth=windowWidth,viewportHeight=windowWidth/aspect;
    if(viewportHeight>windowHeight) {viewportHeight=windowHeight;viewportWidth=windowHeight*aspect;}
    return {std::floor((windowWidth-viewportWidth)*.5f),std::floor((windowHeight-viewportHeight)*.5f),
        std::floor(viewportWidth),std::floor(viewportHeight),0,1};
}

// Client pixels map through the same letterbox used to present the scene.
// Full-client HUD input is intentionally separate from world picking.
inline bool OriginalPresentationClientToUvCpu(float x,float y,
    const OriginalPresentationViewportCpu& viewport,float& u,float& v)
{
    if(!std::isfinite(x)||!std::isfinite(y)||viewport.width<=0||viewport.height<=0||
        x<viewport.x||y<viewport.y||x>=viewport.x+viewport.width||y>=viewport.y+viewport.height)
        return false;
    u=(x-viewport.x)/viewport.width;v=(y-viewport.y)/viewport.height;
    return true;
}

// The original final pass changes only these fields of the already complete
// atmosphere b0. Rain/weather are the real original post capture, not a new
// gameplay state or a quality fallback. Ordinary tag 2 has no extra sRGB step.
template<class Constants,class Game,class Rain>
inline Constants BuildOriginalPresentationConstantsCpu(Constants constants,const Game& game,
    const Rain& rain,float localWind,bool diagnosticDisplay)
{
    const auto clamp=[](float value) {return std::clamp(value,0.0f,1.0f);};
    constants.volumeFogParams={0,0,0,(diagnosticDisplay || prologueDisplay)?2.25f:2.f};
    constants.fogShadowParams.x=0;
    constants.volumetricLightParams={0,0,0,0};
    constants.volumetricCloudParams0={0,0,0,0};
    constants.volumetricCloudParams1={0,0,0,0};
    constants.sunsetQualityParams.w=float(game.debugStylizedBufferView);
    constants.screenWaterParams={clamp(game.screenWaterSplash),clamp(game.screenWaterWetness),
        std::clamp(game.screenWaterSide,-1.0f,1.0f),game.screenWaterSeed};
    constants.screenRainParams={clamp(rain.precipitation*game.rainExposure),
        clamp(rain.lightningEligibility*game.rainExposure),clamp(localWind),constants.screenRainParams.w};
    return constants;
}
} // namespace PirateRender
