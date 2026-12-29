#pragma once

namespace PirateFrameStatistics
{
// Borrow the current game state's counters for one synchronous update. Keeping
// ownership with the caller preserves its initialization and reset boundaries.
struct CounterView
{
    float& fps;
    float& averageMs;
    float& maximumMs;
    float& sampleSeconds;
    float& sampleMaximumMs;
    int& sampleFrames;
};

// Use the nonnegative raw frame interval, before simulation clamping or scaling.
// The caller computes frameMilliseconds and publishes instantaneous statistics.
void Advance(CounterView counters, float elapsedSeconds, float frameMilliseconds);
} // namespace PirateFrameStatistics
