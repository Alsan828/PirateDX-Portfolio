#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <cstring>

// Conservative maxima of the ORIGINAL radial shadow depths. No shadow
// sample, resolution or soft offset is replaced; uncertain cases fall back.
namespace TownShadowBounds
{
struct Pyramid { uint32_t width=0,layers=0;std::array<std::vector<float>,4> levels; };
inline Pyramid Build(const std::vector<float>& packed,uint32_t cube,uint32_t layers)
{
    if(cube!=192 || !layers || packed.size()!=size_t(cube*8)*cube*8*layers)
        throw std::runtime_error("Invalid shadow-bound source dimensions");
    Pyramid out;out.width=cube;out.layers=layers;
    const uint32_t sourceWidth=cube*8;
    for(uint32_t mip=0;mip<4;++mip)
    {
        const uint32_t width=out.width>>mip;auto& data=out.levels[mip];
        data.resize(size_t(width)*width*layers);
        const uint32_t step=mip?2:8,previousWidth=mip?width*2:sourceWidth;
        const auto& input=mip?out.levels[mip-1]:packed;
        for(uint32_t layer=0;layer<layers;++layer)
            for(uint32_t y=0;y<width;++y)for(uint32_t x=0;x<width;++x)
            {
                float maximum=0;
                for(uint32_t j=0;j<step;++j)for(uint32_t i=0;i<step;++i)
                    maximum=(std::max)(maximum,input[(size_t(layer)*previousWidth+y*step+j)*previousWidth+x*step+i]);
                data[(size_t(layer)*width+y)*width+x]=maximum;
            }
    }
    return out;
}
inline constexpr const char* helpers=R"(
Texture2DArray<float> twShadowMaxima : register(t32);
bool TownShadowCertainlyHidden(float3 ray,float distance,float plane,float3 normal,uint index)
{
    if(twShadowQuality.w==0u || twShadowQuality.x!=0u)return false;
    float radius=twLights[index].parameters.z;
    if(radius<=0 || distance<.001f)return false;
    // Tangent/bitangent are unit vectors. Inflate the soft offset and every
    // boundary for floating-point evaluation of their normalization/address.
    float r=radius*1.0001f+.00001f;
    float3 a=abs(ray);float major=max(a.x,max(a.y,a.z));
    float minor=min(max(a.x,a.y),min(max(a.x,a.z),max(a.y,a.z)));
    if(major-minor<=2*r+.0001f || major<=r)return false;
    uint face;float2 uv;TownWorldCubeAddress(ray,face,uv);
    uint cube=twAtlasDimensions.w;
    // For every offset |d|<=r, |u'-u| <= r/(major-r). All five
    // bilinear footprints fit this rectangle and remain on the same face.
    float margin=float(cube)*r/(major-r)+.001f;
    float2 texel=uv*cube-.5f;
    int2 lo=(int2)floor(texel-margin),hi=(int2)floor(texel+margin)+1;
    if(any(lo<0) || any(hi>=int(cube)))return false;
    uint level=3;
    [loop] while(level<6 && any((lo>>level)!=(hi>>level)))++level;
    if(any((lo>>level)!=(hi>>level)))return false;
    uint tile=index*6+face;
    int2 pixel=(lo>>level)+int2(tile%8,(tile/8)%8)*(cube>>level);
    float maximum=twShadowMaxima.Load(int4(pixel,tile/64,level-3));
    float2 midpoint=(float2(lo)+float2(hi))*.5f+.5f;
    float3 direction=TownWorldCubeRay(face,midpoint/float(cube));
    // Normalization on a cube-face plane has Lipschitz bound 1 because
    // every raw ray has length >=1. Bound all receiver-plane denominators.
    float spread=length(float2(hi-lo))/float(cube)+.00001f;
    float denominator=abs(dot(direction,normal))+length(normal)*spread+.0001f;
    float lower=min(distance,abs(plane)/denominator);
    return lower>maximum+.018f+.0001f*(distance+1);
}
)";
inline constexpr const char* original=R"(    float receiverPlaneDistance=dot(ray,geometricNormal);)";
inline constexpr const char* replacement=R"(    float receiverPlaneDistance=dot(ray,geometricNormal);
    if(TownShadowCertainlyHidden(ray,distanceToLight,receiverPlaneDistance,geometricNormal,index))return 0;)";
inline std::string Source(std::string source)
{
    const auto at=source.find(original);
    if(at==std::string::npos || source.find(original,at+1)!=std::string::npos)
        throw std::runtime_error("Shadow bounds shader contract changed");
    source.replace(at,std::strlen(original),replacement);
    const auto entry=source.find("float TownWorldLightVisibility(");
    if(entry==std::string::npos)throw std::runtime_error("Shadow bounds visibility entry missing");
    source.insert(entry,helpers);return source;
}
}
