#pragma once

namespace LensFlare
{
struct Settings
{
    bool enabled = true;
    float intensity = 1.0f;
    float ghostSize = 1.0f;
    float colorStrength = 1.0f;
    float glareStrength = 0.6f;
    float ringStrength = 0.5f;
};
inline Settings settings;
}
