#pragma once

// Included inside TownWaterOcclusion, after Runtime. This controls the cost of
// trying Stage B, never visibility and never ownership of pending GPU queries.
namespace CostGate
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_COST_GATE", false);
using Clock = std::chrono::steady_clock;
enum class State { Disabled, ProbeOnce, AwaitResult, ActiveZero, Cooldown };
struct Record
{
    State state = State::Disabled;
    const char* reason = "off";
    bool allowed = false;
    uint64_t epoch = 0, minResultFrame = 0, decisionFrame = 0, samples = 0, issuedFrame = 0;
    uint64_t attempts = 0, bypasses = 0, zeroActivations = 0, positiveCooldowns = 0, timeouts = 0;
    Clock::time_point deadline{};
};
inline Record record;
inline void Release() { record = {}; }
inline void LeaveScope()
{
    record.state = State::Disabled; record.allowed = false;
    record.minResultFrame = record.decisionFrame = record.samples = record.issuedFrame = 0;
    record.deadline = {}; record.reason = requested ? "outside_stage_b" : "off";
}
inline void BeginFrame() { record.allowed = false; }
inline void StartProbe()
{
    ++record.epoch; record.minResultFrame = runtime.frame;
    record.decisionFrame = record.samples = record.issuedFrame = 0;
    record.state = State::ProbeOnce; record.reason = "probe_once"; record.deadline = {};
}
inline void Cooldown(const char* reason)
{
    record.state = State::Cooldown; record.reason = reason;
    record.deadline = Clock::now() + std::chrono::seconds(2);
}
inline void Observe(const Slot& slot, uint64_t samples)
{
    if (!requested || !reflectionPredicationRequested || !slot.externalTiming || !slot.draws ||
        (record.state != State::AwaitResult && record.state != State::ActiveZero) ||
        slot.frame < record.minResultFrame || slot.frame < record.issuedFrame ||
        slot.frame <= record.decisionFrame) return;
    // Poll calls this only after EVENT completion and a successful sample read.
    record.decisionFrame = slot.frame; record.samples = samples;
}
inline bool Apply(bool candidate)
{
    if (!requested || !reflectionPredicationRequested) { LeaveScope(); return candidate; }
    if (!candidate) { LeaveScope(); return false; }
    if (runtime.failed)
    {
        LeaveScope(); record.reason = "query_failed";
    }
    else
    {
        const auto now = Clock::now();
        if (record.state == State::Disabled) StartProbe();
        if ((record.state == State::AwaitResult || record.state == State::ActiveZero) && record.decisionFrame)
        {
            if (record.samples > 0)
            {
                ++record.positiveCooldowns; Cooldown("visible_cooldown");
            }
            else if (record.state == State::AwaitResult)
            {
                ++record.zeroActivations; record.state = State::ActiveZero;
                record.reason = "active_zero"; record.deadline = {};
            }
        }
        if (record.state == State::AwaitResult && now >= record.deadline)
        {
            ++record.timeouts; Cooldown("result_timeout");
        }
        if (record.state == State::Cooldown && now >= record.deadline) StartProbe();
        if (record.state == State::ProbeOnce || record.state == State::ActiveZero)
        {
            // A busy ring is not permission to wait or reuse an in-flight slot.
            bool available = false;
            for (const auto& slot : runtime.slots) available |= !slot.pending;
            if (!available) Cooldown("slots_busy");
            else { record.allowed = true; return true; }
        }
    }
    ++record.bypasses;
    TownReflectionDefer::deferred = false;
    TownReflectionDefer::reason = record.state == State::AwaitResult ? "cost_wait_result" :
        (runtime.failed ? "cost_query_failed" : "cost_cooldown");
    return false;
}
inline void AttemptFinished()
{
    if (!requested || !reflectionPredicationRequested || !record.allowed) return;
    ++record.attempts;
    if (runtime.failed || !runtime.issued || !runtime.probeDraws)
    {
        Cooldown(runtime.failed ? "query_failed" : "probe_not_issued");
        return;
    }
    if (record.state == State::ProbeOnce)
    {
        record.issuedFrame = runtime.frame;
        record.state = State::AwaitResult; record.reason = "await_result";
        record.deadline = Clock::now() + std::chrono::milliseconds(500);
    }
}
inline const char* Name()
{
    switch (record.state)
    {
    case State::ProbeOnce: return "probe_once";
    case State::AwaitResult: return "await_result";
    case State::ActiveZero: return "active_zero";
    case State::Cooldown: return "cooldown";
    default: return "disabled";
    }
}
inline void WriteCsvHeader(std::ostream& stream)
{
    stream << ",town_reflection_cost_gate_requested,town_reflection_cost_gate_state,town_reflection_cost_gate_reason"
        ",town_reflection_cost_gate_allowed_latest,town_reflection_cost_gate_epoch,town_reflection_cost_gate_min_result_frame"
        ",town_reflection_cost_gate_decision_sample_frame,town_reflection_cost_gate_decision_samples,town_reflection_cost_gate_decision_age_frames"
        ",town_reflection_cost_gate_probe_once_issued_frame,town_reflection_cost_gate_cooldown_remaining_ms"
        ",town_reflection_cost_gate_probe_attempts_total,town_reflection_cost_gate_early_bypass_total"
        ",town_reflection_cost_gate_zero_to_active_total,town_reflection_cost_gate_positive_to_cooldown_total,town_reflection_cost_gate_timeouts_total";
}
inline void WriteCsv(std::ostream& stream)
{
    const double remaining = record.state == State::Cooldown ?
        (std::max)(0.0, std::chrono::duration<double, std::milli>(record.deadline - Clock::now()).count()) : 0.0;
    stream << ',' << requested << ',' << Name() << ',' << record.reason << ',' << record.allowed
        << ',' << record.epoch << ',' << record.minResultFrame << ',' << record.decisionFrame;
    if (record.decisionFrame) stream << ',' << record.samples << ',' << (runtime.frame - record.decisionFrame);
    else stream << ",-1,-1";
    stream << ',' << record.issuedFrame << ',' << remaining << ',' << record.attempts << ',' << record.bypasses
        << ',' << record.zeroActivations << ',' << record.positiveCooldowns << ',' << record.timeouts;
}
}
