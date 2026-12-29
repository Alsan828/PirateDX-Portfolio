#pragma once

#include "gameplay/creatures/sky_ravager/pirate_sky_ravager_cloud_contact.h"

namespace PirateViewRain
{
struct Column
{
    bool active=false,upperBoundOnly=false;
    unsigned seed=0;
    XMFLOAT3 eye{};
    RainState surface{};
    float top=0,feather=0,weight=1;
};
inline Column column;

inline float WeightAt(float height)
{
    if(column.feather<=0.f)return 1.f;
    return SmoothStep01((column.top-height)/column.feather);
}

inline float Amount(float surfaceFallback)
{
    if(!column.active || g_game.scene!=SceneKind::WorldMap || column.seed!=g_game.worldSeed)
        return surfaceFallback;
    return column.surface.precipitation*column.weight;
}

inline void Update(const XMFLOAT3& eye)
{
    column={};
    if(g_game.scene!=SceneKind::WorldMap || g_game.flow!=GameFlow::Playing)return;
    column.active=true;
    column.seed=g_game.worldSeed;
    column.eye=eye;
    const auto field=SampleWeatherFieldCpu({eye.x,eye.z});
    column.surface=ResolveRainState(field,ResolveCloudState(field));
    if(column.surface.precipitation<=.001f || eye.y<=8.f)return;

    // Near the sea, all rain sources are overhead. Avoid cloud map reads or
    // per-column searches on the ordinary deck/rain-front route.
    OriginalVolumetricGameFunctionsCpu source;
    const auto params=PirateRender::BuildOriginalVolumetricCloudsCpu(g_game,WeatherStateAtTime(GameClockSeconds()),source);
    const float base=params.clouds1.x;
    if(eye.y<=base*.70f)return;
    const auto material=CloudMaterial::Effective(CloudMaterial::Resolve());
    const bool legacy=material.variant.x>=.5f;
    const float span=legacy ? std::max(2.f,params.clouds1.y)*2.4f : material.unifiedGeometry.x;
    const float extent=material.variant.x<-.5f ? (material.middleShape.w>.5f ? 3.05f : 2.04f) : 1.f;
    column.top=base+span*extent;
    column.feather=std::clamp(span*.045f,3.f,std::max(3.f,base*.25f));

    namespace Contact=PirateSkyRavager::CloudContact;
    // R8 and unified clouds already have a CPU mirror of the rendered bodies.
    // The highest condensate in this particular column supplies its rain.
    // An empty column can still receive windblown rain below cloud base.
    if(!legacy && g_game.debugVolumetricCloudsEnabled && !FeatherWeather::Active()) {
        // Natural condensate and every painted layer have finite support.
        // A cut subtracts density and cannot lift the highest rain source.
        const auto& brush=CloudBrush::layout;
        const float upper=CloudBrush::enabled && brush && brush->hasPaint ?
            std::max(column.top,brush->maximumY) : column.top;
        if(eye.y>=upper) {
            column.top=upper;
            column.weight=0.f;
            column.upperBoundOnly=true;
            return;
        }
        if(!Contact::Initialize()) {
            column.weight=WeightAt(eye.y);
            return;
        }
        const auto frame=Contact::ReadFrame();
        if(frame.valid && frame.enabled) {
            const float step=std::max(2.f,(upper-base)/64.f);
            column.top=base;
            for(int i=1;i<=64;++i) {
                const float y=upper-i*step;
                if(y<base)break;
                if(Contact::Sample(frame,{eye.x,y,eye.z})<=.004f)continue;
                float lo=y,hi=y+step;
                for(int j=0;j<4;++j) {
                    const float middle=(lo+hi)*.5f;
                    if(Contact::Sample(frame,{eye.x,middle,eye.z})>.004f)lo=middle;
                    else hi=middle;
                }
                column.top=hi;
                break;
            }
        }
    }
    column.weight=WeightAt(eye.y);
}
}
