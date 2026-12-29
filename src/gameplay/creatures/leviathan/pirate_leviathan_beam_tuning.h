#pragma once
#include <algorithm>

// CPU-only charge scaling shared by the ability, light and original audio.
// A wider visual beam must not make their normalized charge reach full early.
namespace PirateLeviathanBeamTuning
{
inline constexpr float BaseRadius=1.3f,MaxRadius=32.5f;
inline constexpr float MinPulseSeconds=.18f,MaxPulseSeconds=.50f;
inline float RadiusPower(float radius)
{return std::clamp((radius-BaseRadius)/(MaxRadius-BaseRadius),0.0f,1.0f);}
inline float WidthPower(float width)
{return std::clamp((width-1)/(MaxRadius/BaseRadius-1),0.0f,1.0f);}
inline float CloudCutRadius(float radius)
{
    // Existing shader: full radial removal reaches at least .65*.88 of
    // its submitted radius. 3*.65*.88=1.716 covers the 1.6x peak bright core;
    // the remaining rim keeps its original irregular, feathered boundary.
    return 3.0f*std::clamp(radius,BaseRadius,MaxRadius);
}
}
