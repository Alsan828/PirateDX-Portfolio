#pragma once

#include <array>
#include <cstring>
#include <string>

// Express the existing ten-sample rain curtain as scattered light and
// transmittance. A fog integration can then compose it once per atmospheric
// sample. The full-resolution path calls exactly the same integrator.
namespace VoyageRainShaftBudget
{
struct Edit { const char* before; const char* after; };
inline constexpr std::array<Edit,3> edits{{
{R"RAINOLD(float3 ApplyRegionalRainShafts(float3 color, float3 ray, float solidDistance, float2 cloudGuide)
{)RAINOLD",R"RAINNEW(float4 VoyageRainOnlyTransfer(float3 ray, float solidDistance, float2 cloudGuide)
{
    const float4 color=float4(0.f,0.f,0.f,1.f);)RAINNEW"},
{R"RAINOLD(        float extinction=excess*(.0015f+.0019f*weather.moisture)*lerp(.55f,1.42f,pattern);)RAINOLD",R"RAINNEW(        // The same drifting sample breaks the leading curtain into denser
        // streaks and clearer gaps. Strong rain keeps its continuous veil.
        float edge=1.f-smoothstep(.38f,.78f,rain.precipitation);
        float fringe=lerp(.24f,1.70f,smoothstep(.20f,.80f,pattern));
        float extinction=excess*(.0015f+.0019f*weather.moisture)*
            lerp(lerp(.55f,1.42f,pattern),fringe,edge);)RAINNEW"},
{R"RAINOLD(    return lerp(veilColor,color,exp(-opticalDepth));
})RAINOLD",R"RAINNEW(    float transmission=exp(-opticalDepth);
    return float4(veilColor*(1.f-transmission),transmission);
}

float4 VoyageRainShaftTransfer(float3 ray,float distance,float2 guide)
{
    float4 rain=VoyageRainOnlyTransfer(ray,distance,guide);
    float3 sun=cloudLightDirection.xyz;
    float forward=smoothstep(.55f,.96f,dot(ray,sun));
    float window=forward*smoothstep(.045f,.105f,sun.y)*(1.f-smoothstep(.30f,.54f,sun.y));
    if(volumetricLightParams.x<.5f || cloudRegimeDebugParams.y!=11.f || window<=.001f)return rain;
    float base=CloudLayerBounds().x;
    float reach=min(distance,2800.f);
    float opacity=saturate(guide.x);
    reach=lerp(reach,min(reach,guide.y/max(opacity,.0001f)),opacity);
    float enter=0.f;
    if(ray.y>.0001f)reach=min(reach,(base-cameraPositionTime.y)/ray.y);
    else if(ray.y<-.0001f)enter=max(0.f,(base-cameraPositionTime.y)/ray.y);
    if(reach<=enter || (cameraPositionTime.y>=base && ray.y>=-.0001f))return rain;
    float2 center=TowerSunMapCenter(sun,base);
    float lit=0.f;
    [unroll] for(int i=0;i<4;++i) {
        float3 p=cameraPositionTime.xyz+ray*lerp(enter,reach,(i+.5f)*.25f);
        float2 uv=(p.xz+sun.xz*((base-p.y)/sun.y)-center)/3072.f+.5f;
        float edge=.5f-max(abs(uv.x-.5f),abs(uv.y-.5f));
        float T=towerSurfaceSunMap.SampleLevel(sceneSampler,saturate(uv),0);
        lit+=smoothstep(0.f,.14f,edge)*smoothstep(.16f,.94f,T);
    }
    float scatter=(1.f-exp(-.00012f*(reach-enter)))*lit*.25f*window;
    float broken=smoothstep(.10f,.55f,volumetricLightParams.z);
    rain.rgb+=rain.a*scatter*broken*.78f*cloudLightColorIntensity.rgb*cloudLightColorIntensity.w;
    return rain;
}

float3 ApplyRegionalRainShafts(float3 color,float3 ray,float solidDistance,float2 cloudGuide)
{
    float4 rain=VoyageRainShaftTransfer(ray,solidDistance,cloudGuide);
    return rain.rgb+rain.a*color;
})RAINNEW"}
}};

inline bool Apply(std::string& source)
{
    for(const auto& edit:edits) {
        const auto offset=source.find(edit.before);
        if(offset==std::string::npos || source.find(edit.before,offset+1)!=std::string::npos)return false;
        source.replace(offset,std::strlen(edit.before),edit.after);
    }
    return true;
}
}
