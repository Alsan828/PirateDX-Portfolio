#pragma once

#include <algorithm>

namespace PirateCloudAltitude
{
// Captain model in the standing pose, from the boot sole to the bare scalp.
inline constexpr float WorldUnitsPerMetre=.8317782f/1.8f;
inline constexpr float VolumeRangeMetresPerSetting=6.0f;
inline constexpr float IceRangeMetresPerSetting=22.0f;

inline float LowBaseWorld(float weatherBase)
{
    return std::clamp(400.0f+(weatherBase-16.0f)*8.0f,400.0f,800.0f)*WorldUnitsPerMetre;
}
inline float MiddleBaseWorld(float authoredBase,float metric)
{
    return metric>0.0f ? 3000.0f*metric+(authoredBase-240.0f) : authoredBase;
}
}
