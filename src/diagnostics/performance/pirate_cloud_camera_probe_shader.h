#pragma once
#include <string>
#include <stdexcept>
namespace CloudCameraProbe {
inline constexpr const char* suffix=R"CAMERAPROBE(
struct CameraDensityOutput {float4 density:SV_TARGET0;float4 support:SV_TARGET1;};
CameraDensityOutput PSCloudCameraDensity(VSOut input)
{
    CameraDensityOutput output;
    float height;float4 structure,relief;float altitudeOffset,fineWeight;
    float raw=SampleUnifiedCloudDensity(cameraPositionTime.xyz,0,float2(0,0),1,false,
        height,structure,relief,altitudeOffset,fineWeight);
    float residual=atmosphereCutMeta.x>.5f?AtmosphereCutDensity(CloudCurvatureEffectPoint(cameraPositionTime.xyz)):1.0f;
    float2 bounds=CloudVolumeBounds();
    output.density=float4(raw,raw*residual,height,residual);
    output.support=float4(bounds,LegacyCloudMode()?1.0f:0.0f,1.0f);
    return output;
}
)CAMERAPROBE";
inline std::string Source(const std::string& normal){
    if(normal.empty()||normal.find("PSCloudCameraDensity(")!=std::string::npos)
        throw std::runtime_error("Camera diagnostic source empty or entry already present");
    return normal+suffix;
}
}
