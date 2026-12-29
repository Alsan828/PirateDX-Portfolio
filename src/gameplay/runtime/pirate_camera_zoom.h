#pragma once
#include <algorithm>
#include <cmath>

namespace PirateCameraZoom
{
inline float WheelScale(float current, float steps, float minimum, float maximum)
{
    return std::clamp(current * std::exp(-0.14f * steps), minimum, maximum);
}

// Inside the nearest safe orbit, continue magnifying from the same eye position.
inline float OrbitFov(float degrees, float zoom, float nearestOrbit)
{
    if (zoom >= nearestOrbit) return degrees;
    constexpr float halfDegree = 0.00872664626f;
    return std::atan(std::tan(degrees * halfDegree) * (zoom / nearestOrbit)) / halfDegree;
}
}
