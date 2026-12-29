#pragma once

#include <cmath>
#include <windows.h>

namespace PirateColossusFormWheel
{
enum class Form { Captain, Leviathan, SkyRavager };
inline constexpr int FormCount=3;
inline constexpr float Pi=3.14159265358979323846f;
inline constexpr float SectorAngle=2.0f*Pi/FormCount;
inline constexpr float SectorGap=.018f;
inline constexpr float InnerRadius=.08f;
inline constexpr float OuterRadius=.24f;
inline constexpr float LabelRadius=.16f;
inline bool open=false;
inline int hovered=-1;

struct Layout
{
    float centerX=0,centerY=0,innerRadius=0,outerRadius=0,labelRadius=0;
};

inline Layout LayoutFor(float width,float height)
{
    return {width*.5f,height*.5f,height*InnerRadius,height*OuterRadius,height*LabelRadius};
}

// Angles advance clockwise from twelve o'clock: captain, sea, then sky.
inline constexpr float SectorCenter(int index) { return float(index)*SectorAngle; }
inline constexpr float SectorBegin(int index) { return SectorCenter(index)-SectorAngle*.5f+SectorGap; }
inline constexpr float SectorEnd(int index) { return SectorCenter(index)+SectorAngle*.5f-SectorGap; }

// Client-pixel coordinates share the HUD's height-based, aspect-correct circle.
// The empty hub, outside rim and narrow visual dividers never select a form.
inline int Pick(float x,float y,float width,float height)
{
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(width)||!std::isfinite(height)||
        width<=0||height<=0)return -1;
    const auto layout=LayoutFor(width,height);
    const float dx=x-layout.centerX,dy=y-layout.centerY;
    const float radius=std::hypot(dx,dy);
    if(radius<layout.innerRadius||radius>layout.outerRadius)return -1;
    float angle=std::atan2(dx,-dy);
    if(angle<0)angle+=2.0f*Pi;
    const int index=int((angle+SectorAngle*.5f)/SectorAngle)%FormCount;
    const float offset=std::remainder(angle-SectorCenter(index),2.0f*Pi);
    return std::abs(offset)>SectorAngle*.5f-SectorGap ? -1 : index;
}
}

bool HandleColossusFormWheelInput(HWND hwnd,UINT message,WPARAM key,LPARAM flags);
void DrawColossusFormWheel();
void CloseColossusFormWheel(bool recapture=true);
bool SwitchColossusForm(PirateColossusFormWheel::Form form);
