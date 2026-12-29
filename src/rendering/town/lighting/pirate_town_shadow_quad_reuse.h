#pragma once

// Same receiver, light, cube face and four texels: reuse their comparisons
// across the High soft-shadow offsets. Different footprints use the original.
namespace TownShadowQuadReuse
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_QUAD_REUSE",false);
inline constexpr const char* helpers=R"(
struct TownShadowQuad { uint face; int2 base; float4 values; };
float TownShadowCenter(float3 ray,float distance,float plane,float3 normal,uint index,out TownShadowQuad quad)
{
    float2 uv;TownWorldCubeAddress(ray,quad.face,uv);
    float2 texel=uv*twAtlasDimensions.w-.5;quad.base=(int2)floor(texel);float2 weight=frac(texel);
    quad.values.x=TownWorldShadowTexel(quad.face,quad.base,distance,plane,normal,index);
    quad.values.y=TownWorldShadowTexel(quad.face,quad.base+int2(1,0),distance,plane,normal,index);
    quad.values.z=TownWorldShadowTexel(quad.face,quad.base+int2(0,1),distance,plane,normal,index);
    quad.values.w=TownWorldShadowTexel(quad.face,quad.base+int2(1,1),distance,plane,normal,index);
    return lerp(lerp(quad.values.x,quad.values.y,weight.x),lerp(quad.values.z,quad.values.w,weight.x),weight.y);
}
float TownShadowWithCenter(float3 ray,float distance,float plane,float3 normal,uint index,TownShadowQuad quad)
{
    uint face;float2 uv;TownWorldCubeAddress(ray,face,uv);
    float2 texel=uv*twAtlasDimensions.w-.5;int2 base=(int2)floor(texel);float2 weight=frac(texel);
    [branch] if(face==quad.face && all(base==quad.base))
        return lerp(lerp(quad.values.x,quad.values.y,weight.x),lerp(quad.values.z,quad.values.w,weight.x),weight.y);
    return TownWorldShadowCompare(ray,distance,plane,normal,index);
}
)";
inline constexpr const char* centerOriginal=R"(    float visibility=TownWorldShadowCompare(ray,distanceToLight,receiverPlaneDistance,geometricNormal,index);)";
inline constexpr const char* centerReplacement=R"(    TownShadowQuad centerQuad;
    float visibility=TownShadowCenter(ray,distanceToLight,receiverPlaneDistance,geometricNormal,index,centerQuad);)";
inline constexpr const char* offsetOriginal=R"(        visibility+=TownWorldShadowCompare(sampleRay,distanceToLight,receiverPlaneDistance,geometricNormal,index);)";
inline constexpr const char* offsetReplacement=R"(        visibility+=TownShadowWithCenter(sampleRay,distanceToLight,receiverPlaneDistance,geometricNormal,index,centerQuad);)";
inline std::string Source(std::string shader)
{
    const auto replace=[&](const char* before,const char* after){
        const size_t at=shader.find(before);
        if(at==std::string::npos || shader.find(before,at+1)!=std::string::npos)
            throw std::runtime_error("Town shadow quad source contract changed");
        shader.replace(at,std::strlen(before),after);
    };
    replace(centerOriginal,centerReplacement);replace(offsetOriginal,offsetReplacement);
    const auto at=shader.find("float TownWorldLightVisibility(");
    if(at==std::string::npos)throw std::runtime_error("Town shadow visibility source missing");
    shader.insert(at,helpers);return shader;
}
}
