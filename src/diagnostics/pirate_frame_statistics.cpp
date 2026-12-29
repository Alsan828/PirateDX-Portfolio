#include "pirate_frame_statistics.h"

#include <algorithm>

namespace PirateFrameStatistics
{
void Advance(CounterView counters, float elapsedSeconds, float frameMilliseconds)
{
    counters.sampleSeconds += elapsedSeconds;
    ++counters.sampleFrames;
    counters.sampleMaximumMs = std::max(counters.sampleMaximumMs, frameMilliseconds);
    counters.averageMs += (frameMilliseconds - counters.averageMs) * 0.08f;
    if (counters.sampleSeconds >= 0.25f)
    {
        counters.fps = static_cast<float>(counters.sampleFrames) /
            std::max(counters.sampleSeconds, 0.0001f);
        counters.maximumMs = counters.sampleMaximumMs;
        counters.sampleSeconds = 0.0f;
        counters.sampleFrames = 0;
        counters.sampleMaximumMs = 0.0f;
    }
}
} // namespace PirateFrameStatistics
