#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

// Device-free shadow HLOD policy. The caller supplies the same world-space
// bounds sphere and light matrix used by its renderer; resource and frustum
// eligibility remain with the caller.
namespace TownHlodShadowPolicy
{
inline constexpr int kOriginalErrorMapSize=4096;
// The original SelectLevel uses kShadowMapSize, not ShadowCSM::kSize.
// Keep this error formula distinct from the 2048 group-clip/cascade target.
struct Point3 { float x, y, z; };
struct Matrix4x4 { float m[4][4]; };

inline bool IsOrthographic(const Matrix4x4& light)
{
    return light.m[0][3]==0 && light.m[1][3]==0 && light.m[2][3]==0 && light.m[3][3]==1;
}

inline bool OutsideShadowXY(Point3 center,float radius,const Matrix4x4& light,unsigned shadowMapSize)
{
    if(!std::isfinite(radius)||radius<0||!IsOrthographic(light))return false;
    for(unsigned col=0;col<2;++col){
        const float a=light.m[0][col],b=light.m[1][col],c=light.m[2][col],d=light.m[3][col];
        const float projected=a*center.x+b*center.y+c*center.z+d;
        const float extent=radius*std::sqrt(a*a+b*b+c*c);
        const float magnitude=std::abs(a*center.x)+std::abs(b*center.y)+std::abs(c*center.z)+std::abs(d)+extent+1;
        const float guard=4.f/shadowMapSize+64*std::numeric_limits<float>::epsilon()*magnitude;
        if(std::isfinite(projected)&&std::isfinite(extent)&&std::isfinite(guard)&&std::abs(projected)>1+extent+guard)return true;
    }
    return false;
}

inline float DistanceToSurface(float cameraDistanceFromCenter,float boundsRadius)
{
    return cameraDistanceFromCenter-boundsRadius;
}

inline float ProjectedErrorTexels(float sourceError,float boundsScale,const Matrix4x4& light,int shadowMapSize)
{
    const float x=std::sqrt(light.m[0][0]*light.m[0][0]+light.m[1][0]*light.m[1][0]+light.m[2][0]*light.m[2][0]);
    const float y=std::sqrt(light.m[0][1]*light.m[0][1]+light.m[1][1]*light.m[1][1]+light.m[2][1]*light.m[2][1]);
    return sourceError*boundsScale*std::max(x,y)*shadowMapSize*.5f;
}

inline int SelectLevel(float distance,float sourceError,float boundsScale,
    const Matrix4x4& light,int shadowMapSize,bool shadowRequested)
{
    const float errorTexels=ProjectedErrorTexels(sourceError,boundsScale,light,shadowMapSize);
    // Shadow meshes have no far/pruned roof level. The source mesh remains
    // selected near the camera or whenever the projection is uncertain.
    if(shadowRequested&&distance>12.f&&IsOrthographic(light)&&std::isfinite(errorTexels)&&errorTexels<=1.f)return 1;
    return 0;
}
}
