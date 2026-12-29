#include "pirate_frame_clock.h"

namespace PirateFrameClock
{
Clock::Clock()
    : previous_(std::chrono::steady_clock::now())
{
}

void Clock::Reset()
{
    previous_ = std::chrono::steady_clock::now();
}

Sample Clock::Tick()
{
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - previous_).count();
    previous_ = now;
    return {now, dt};
}
} // namespace PirateFrameClock
