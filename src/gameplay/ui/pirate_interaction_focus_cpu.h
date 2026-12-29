#pragma once
#include <cmath>

// Interaction focus lives in the same full-client normalized coordinates as
// the projected circles. Radius X/Y express a physical, circular hit area.
namespace PirateInteractionFocus
{
struct Pointer {float x=.5f,y=.5f,radiusX=.01f,radiusY=.018f;};
inline float HoverDistance(const Pointer& pointer,float x,float y)
{
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(pointer.x)||!std::isfinite(pointer.y)||
        pointer.radiusX<=0||pointer.radiusY<=0)return -1.f;
    const float dx=(x-pointer.x)/pointer.radiusX,dy=(y-pointer.y)/pointer.radiusY;
    const float distance=dx*dx+dy*dy;
    return std::isfinite(distance)&&distance<=1.f?distance:-1.f;
}
}
