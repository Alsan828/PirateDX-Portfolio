#pragma once

// Independent shader candidate: same four texels and nested lerp order.
namespace TownShadowTexelLoop
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_TEXEL_LOOP",false);
inline constexpr const char* original=R"(    float a=TownWorldShadowTexel(face,base,receiverDistance,planeDistance,planeNormal,index);
    float b=TownWorldShadowTexel(face,base+int2(1,0),receiverDistance,planeDistance,planeNormal,index);
    float c=TownWorldShadowTexel(face,base+int2(0,1),receiverDistance,planeDistance,planeNormal,index);
    float d=TownWorldShadowTexel(face,base+int2(1,1),receiverDistance,planeDistance,planeNormal,index);
    return lerp(lerp(a,b,weight.x),lerp(c,d,weight.x),weight.y);)";
inline constexpr const char* replacement=R"(    float a=0,b=0,c=0,d=0;
    [loop] for(uint corner=0;corner<4;++corner)
    {
        int2 offset=int2(corner&1u,corner>>1u);
        float value=TownWorldShadowTexel(face,base+offset,receiverDistance,planeDistance,planeNormal,index);
        if(corner==0)a=value;
        else if(corner==1)b=value;
        else if(corner==2)c=value;
        else d=value;
    }
    return lerp(lerp(a,b,weight.x),lerp(c,d,weight.x),weight.y);)";
inline std::string Source(std::string shader)
{
    const size_t begin=shader.find(original);
    if(begin==std::string::npos||shader.find(original,begin+1)!=std::string::npos)
        throw std::runtime_error("Town shadow texel loop source contract changed");
    shader.replace(begin,std::strlen(original),replacement);return shader;
}
}
