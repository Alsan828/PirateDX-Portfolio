#pragma once

// Shared optical water-film detail. This never changes ocean displacement,
// collision or buoyancy, and requires no imported texture or runtime bake.
inline constexpr const char* kRainSurfaceShader = R"RAIN(
float3 RainSurfaceHash(float2 cell)
{
    float3 p = frac(float3(cell.x, cell.y, cell.x) * float3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return frac((p.xxy + p.yzz) * p.zyx);
}

float2 RainSurfaceSlope(float2 position, float time, float rain, float footprint,
    float height, float radiusScale, float lifetimeScale)
{
    radiusScale = clamp(radiusScale, 0.5, 1.1);
    lifetimeScale = max(lifetimeScale, 0.5);
    float resolved = 1.0 - smoothstep(0.018, 0.070, footprint / radiusScale);
    [branch] if (rain <= 0.0001 || resolved <= 0.0001 || height <= 0.0) return float2(0, 0);
    const float cellSize = 0.52;
    float2 grid = position / cellSize;
    float2 baseCell = floor(grid - 0.5);
    float2 slope = 0;
    // Two-by-two neighbours cover the finite support, including jitter.
    // Missing centres are >= 0.88 cells away. At the allowed 1.1x radius,
    // compact support is < 0.49 cells; the same 2x2 search remains complete.
    [unroll] for (int y = 0; y < 2; ++y)
    [unroll] for (int x = 0; x < 2; ++x)
    {
        float2 cell = baseCell + float2(x, y);
        float3 seed = RainSurfaceHash(cell);
        float clock = time / lifetimeScale * (1.15 + seed.z * 0.45) + seed.x;
        float age = frac(clock);
        float3 eventSeed = RainSurfaceHash(cell + floor(clock) * float2(17.13, 9.71));
        float2 centre = cell + 0.5 + (eventSeed.xy - 0.5) * 0.24;
        float2 delta = (grid - centre) * cellSize / radiusScale;
        float radius = length(delta);
        float travel = 0.022 + age * (0.13 + seed.y * 0.05);
        float width = 0.023 + seed.z * 0.004;
        float u = (radius - travel) / width;
        float envelope = saturate(1.0 - u * u);
        float phase = u * 4.712389;
        // Analytic derivative of a compact cosine wave packet. Both height
        // and slope reach zero at its edge; there are no painted white rings.
        float derivative = (-4.712389 * sin(phase) * envelope -
            6.0 * u * cos(phase)) * envelope * envelope / width;
        float life = sin(age * 3.141593);
        life = life * life * (1.0 - age * 0.65);
        float active = smoothstep(eventSeed.z - 0.08, eventSeed.z + 0.08, rain);
        slope += delta / max(radius, 0.0001) * derivative *
            (height * life * active / radiusScale);
    }
    return slope * resolved * saturate(rain * 2.0);
}

float RainSurfaceRunoff(float3 position, float time)
{
    // Different channels and speeds prevent opposed scrolling copies from
    // repeatedly synchronising. Positive time carries the pulses downwards.
    float2 column = floor(position.xz * 7.0);
    float3 seed = RainSurfaceHash(column);
    float channel = sin((position.x + position.z * 0.37) * 39.0 + seed.x * 6.283185);
    float bead = sin(position.y * (6.0 + seed.y * 3.0) + time * (1.7 + seed.z) + seed.x * 19.0);
    return smoothstep(0.70, 0.98, channel) * smoothstep(-0.35, 0.75, bead);
}
)RAIN";
