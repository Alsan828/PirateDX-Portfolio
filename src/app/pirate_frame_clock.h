#pragma once

#include <chrono>

namespace PirateFrameClock
{
struct Sample
{
    std::chrono::steady_clock::time_point timestamp;
    float elapsedSeconds;
};

// Measures raw frame time. The application owns loading boundaries and all
// pause, time-scale, clamping and frame-limiting policies.
class Clock
{
public:
    Clock();

    // Start a fresh interval after work that must not advance the next frame.
    void Reset();

    // Return the elapsed seconds and their shared sampling timestamp.
    Sample Tick();

private:
    std::chrono::steady_clock::time_point previous_;
};
} // namespace PirateFrameClock
