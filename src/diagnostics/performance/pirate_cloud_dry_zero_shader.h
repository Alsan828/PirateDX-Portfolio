#pragma once
#include <string>
#include <stdexcept>
namespace CloudDryZero {
inline constexpr const char* original=R"DRYORIGINAL(    float4 detailA=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
        detailUv*float2(1.25f,4.5f)+vertical*float2(1.7f,-2.1f)+float2(.17f,.43f)+
        phase*float2(.0035f,-.0021f),detailLod);
    float4 detailB=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
        detailUv*float2(2.0f,3.5f)+vertical*float2(-2.3f,1.3f)+float2(.61f,.11f)+
        phase*float2(-.0027f,.0039f),detailLod);
    float4 detail=saturate((detailA+detailB-1.0f)*.8f+.5f);
    float4 geometry=cloudUnifiedGeometry;geometry.x=bounds.y-bounds.x;
    float body=CloudInkShape(height,coverage,weather.moisture,plane,elevation,detail,
        geometry,cloudUnifiedHumidity,cloudUnifiedShape,cloudMaterialShape0,cloudMaterialShape1,cloudVariant,ink);
)DRYORIGINAL";
inline constexpr const char* replacement=R"DRYREPLACE(    // Conservative exact-dry support gate. UNORM maps and sanitized material
    // constants are unchanged. Keep the original tail and every out parameter.
    float4 geometry=cloudUnifiedGeometry;geometry.x=bounds.y-bounds.x;
    float zeroThreshold=lerp(.72f-.38f*coverage,
        .12f+.35f*(1.0f-cloudUnifiedHumidity.w),wet)+cloudMaterialShape0.x;
    float body=0.0f;
    [branch] if(ink.x+ink.y+ink.z+ink.w>0.0f || !(wet==0.0f && max(plane.x,plane.y)<zeroThreshold-.0001f))
    {
        float4 detailA=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
            detailUv*float2(1.25f,4.5f)+vertical*float2(1.7f,-2.1f)+float2(.17f,.43f)+
            phase*float2(.0035f,-.0021f),detailLod);
        float4 detailB=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,
            detailUv*float2(2.0f,3.5f)+vertical*float2(-2.3f,1.3f)+float2(.61f,.11f)+
            phase*float2(-.0027f,.0039f),detailLod);
        float4 detail=saturate((detailA+detailB-1.0f)*.8f+.5f);
        body=CloudInkShape(height,coverage,weather.moisture,plane,elevation,detail,
            geometry,cloudUnifiedHumidity,cloudUnifiedShape,cloudMaterialShape0,cloudMaterialShape1,cloudVariant,ink);
    }
)DRYREPLACE";
inline std::string Source(std::string normal){
    const std::string anchor=original;
    const auto offset=normal.find(anchor);
    if(offset==std::string::npos||normal.find(anchor,offset+anchor.size())!=std::string::npos)
        throw std::runtime_error("Dry cloud support source contract changed");
    normal.replace(offset,anchor.size(),replacement);return normal;
}
}
