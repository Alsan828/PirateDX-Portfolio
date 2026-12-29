#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>

bool BeginOceanGpuSpan(OceanGpuPass pass);
void EndOceanGpuSpan(OceanGpuPass pass);

namespace RenderStageTiming
{
inline bool enabled = false;
inline std::uint64_t frame = 0;

class GpuScope
{
    OceanGpuPass pass;
    bool active;
public:
    explicit GpuScope(OceanGpuPass value, bool eligible = true)
        : pass(value), active(enabled && eligible && BeginOceanGpuSpan(pass)) {}
    ~GpuScope() { if (active) EndOceanGpuSpan(pass); }
    GpuScope(const GpuScope&) = delete;
    GpuScope& operator=(const GpuScope&) = delete;
};

enum class CpuStage { WeatherTexture, HullField, HullUpload, Count };
struct CpuSample { std::uint64_t frame = 0; float ms = 0; };
inline std::array<CpuSample, size_t(CpuStage::Count)> cpu{};
class CpuScope
{
    using Clock = std::chrono::steady_clock;
    CpuStage stage;
    std::uint64_t source;
    Clock::time_point begin;
public:
    explicit CpuScope(CpuStage value) : stage(value), source(enabled ? frame : 0),
        begin(source ? Clock::now() : Clock::time_point{}) {}
    ~CpuScope()
    {
        if (!source) return;
        const float ms = std::chrono::duration<float, std::milli>(Clock::now() - begin).count();
        auto& sample = cpu[size_t(stage)];
        sample = {source, sample.frame == source ? sample.ms + ms : ms};
    }
    CpuScope(const CpuScope&) = delete;
    CpuScope& operator=(const CpuScope&) = delete;
};

// Each quartet brackets two trace-off draws with two trace-on draws. Associate
// asynchronous timestamps by the original Render serial, never by arrival order.
namespace Ssr
{
enum class State { Idle, Sampling, Complete, Incomplete };
inline constexpr int groupsNeeded = 12, limit = 48;
struct Sample
{
    const void* shader = nullptr;
    unsigned width = 0, height = 0, world = 0;
    int quality = 0, steps = 0, draws = 0;
    float eyeX = 0, eyeY = 0, eyeZ = 0;
    float viewX = 0, viewY = 0, viewZ = 0, projectionX = 0, projectionY = 0;
    float gpuMs = -1;
};
inline std::array<Sample, limit*4> samples{};
inline std::array<float, groupsNeeded> differences{};
inline std::array<bool, limit> used{};
inline State state = State::Idle;
inline std::uint64_t first = 0;
inline int current = -1, groups = 0;
inline bool observingNear = false;
inline float estimate = 0;
inline void Start()
{
    samples = {}; used = {}; first = 0; current = -1; groups = 0;
    observingNear = false; state = State::Sampling;
}
inline void BeginFrame(std::uint64_t serial, bool allowed, bool hasSlot)
{
    current = -1; observingNear = false;
    if (state != State::Sampling) return;
    if (!first) first = serial;
    if (!allowed || serial < first || serial-first >= samples.size()+32) {
        state = State::Incomplete; return;
    }
    if (hasSlot && serial-first < samples.size()) current = int(serial-first);
}
inline bool TraceOff() { return current >= 0 && (current%4 == 1 || current%4 == 2); }
inline bool Compatible(const Sample& a, const Sample& b)
{
    return a.shader && a.shader == b.shader && a.width == b.width && a.height == b.height &&
        a.world == b.world && a.quality == b.quality && a.steps == b.steps && a.draws == b.draws &&
        a.projectionX == b.projectionX && a.projectionY == b.projectionY &&
        std::abs(a.viewX-b.viewX) < .025f && std::abs(a.viewY-b.viewY) < .025f &&
        std::abs(a.viewZ-b.viewZ) < .025f && std::abs(a.eyeX-b.eyeX) < 2 && std::abs(a.eyeY-b.eyeY) < 2 && std::abs(a.eyeZ-b.eyeZ) < 2;
}
inline void Resolve(std::uint64_t serial, float ms)
{
    if (state != State::Sampling || !first || serial < first || serial-first >= samples.size() || ms < 0) return;
    const size_t index = size_t(serial-first), group = index/4;
    samples[index].gpuMs = ms;
    const Sample* s = samples.data()+group*4;
    if (used[group]) return;
    for (int i=0;i<4;++i) if (s[i].gpuMs < 0 || !Compatible(s[0],s[i])) return;
    used[group] = true;
    differences[groups++] = (s[0].gpuMs + s[3].gpuMs - s[1].gpuMs - s[2].gpuMs)*.5f;
    if (groups == groupsNeeded) {
        std::sort(differences.begin(), differences.end());
        estimate = .5f*(differences[groups/2-1]+differences[groups/2]);
        state = State::Complete;
    }
}
} // namespace Ssr
} // namespace RenderStageTiming
