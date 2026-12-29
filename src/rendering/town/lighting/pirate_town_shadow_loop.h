#pragma once

// A separately selectable compiled candidate. Retains the four High offsets
// and their addition order, but gives FXC one comparison call site in a loop.
namespace TownShadowLoop
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_LOOP",true);
inline constexpr const char* original=R"(    visibility+=TownWorldShadowCompare(ray+tangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    visibility+=TownWorldShadowCompare(ray-tangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    visibility+=TownWorldShadowCompare(ray+bitangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    visibility+=TownWorldShadowCompare(ray-bitangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);)";
inline constexpr const char* replacement=R"(    [loop] for(uint tap=0;tap<4;++tap)
    {
        float3 axis=tap<2?tangent:bitangent;
        float3 offset=axis*softRadius;
        float3 sampleRay=(tap&1u)!=0?ray-offset:ray+offset;
        visibility+=TownWorldShadowCompare(sampleRay,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    })";
inline std::string Source(std::string shader)
{
    const size_t begin=shader.find(original);
    if(begin==std::string::npos || shader.find(original,begin+1)!=std::string::npos)
        throw std::runtime_error("Town shadow loop source contract changed");
    shader.replace(begin,std::strlen(original),replacement);
    return shader;
}
}
