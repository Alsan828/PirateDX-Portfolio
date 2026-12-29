#pragma once

#include <chrono>

// Rain producers precede the recorder in the combined translation unit. Keep
// this bridge independent of recorder/game state; its adapter lives beside it.
// Only an active recording takes timestamps or submits additional GPU queries.
namespace PirateRainObservation
{
enum class CpuStage { Prepare, Sort, Submit };
enum class GpuStage { Airborne, Impacts };
inline bool countsObserved = false;
bool Active();
void RecordCpu(CpuStage stage, double milliseconds);
bool BeginGpu(GpuStage stage);
void EndGpu(GpuStage stage);

class CpuScope
{
    using Clock = std::chrono::steady_clock;
    CpuStage stage;
    bool active;
    Clock::time_point begin{};
public:
    explicit CpuScope(CpuStage value) : stage(value), active(Active())
    {
        if (active) begin = Clock::now();
    }
    CpuScope(const CpuScope&) = delete;
    CpuScope& operator=(const CpuScope&) = delete;
    void Finish()
    {
        if (!active) return;
        RecordCpu(stage, std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
        active = false;
    }
    ~CpuScope() { Finish(); }
};
}
