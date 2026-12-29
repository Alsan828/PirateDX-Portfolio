#pragma once
#include <limits>
#include <algorithm>
#include "rendering/scene/pirate_render_ship_lamp_cpu.h"

// Balanced-only quality experiment. Padding is an engineering guard, not a
// formal bound on every possible rasterizer interpolation error.
namespace TownShipLampFilter
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_BALANCED_SHIP_LAMP_FILTER", false);
inline constexpr double kPadding = 0.5;
inline constexpr double kDomain = 4096.0;
inline constexpr size_t kMaxMainPasses = 4;
struct Snapshot
{
    XMFLOAT4 lamps[PirateRender::kShipLampCount]{};
    uint64_t frame = 0, serial = 0;
    bool valid = false;
};
struct PassRecord
{
    Snapshot snapshot;
    bool balanced = false;
    uint64_t candidates = 0, gated = 0, disabled = 0, ineligible = 0;
    uint64_t invalid = 0, projectionFallback = 0, nearLamp = 0;
};
inline Snapshot mirror;
inline std::array<PassRecord, kMaxMainPasses> records{};
inline uint64_t frame = 0, serial = 0, overflow = 0;
inline size_t recordCount = 0;
inline int currentRecord = -1;
inline bool frameActive = false;

inline bool Finite(double value) { return std::isfinite(value) && std::abs(value) <= kDomain; }
inline void Invalidate() { mirror = {}; }
inline void Publish(const XMFLOAT4 (&lamps)[PirateRender::kShipLampCount])
{
    // Called only after the exact source bytes have been submitted to b6.
    Invalidate();
    if (!frameActive) return;
    std::copy_n(lamps, PirateRender::kShipLampCount, mirror.lamps);
    mirror.frame = frame;
    mirror.serial = ++serial;
    mirror.valid = true;
}

class MainScope
{
public:
    MainScope(bool mainTownTest, bool balanced) : previous_(currentRecord)
    {
        currentRecord = -1;
        if (!frameActive || !mainTownTest) return;
        if (recordCount == records.size()) { ++overflow; return; }
        currentRecord = static_cast<int>(recordCount++);
        auto& record = records[static_cast<size_t>(currentRecord)];
        record.snapshot = mirror;
        record.balanced = balanced;
    }
    ~MainScope() { currentRecord = previous_; }
    MainScope(const MainScope&) = delete;
    MainScope& operator=(const MainScope&) = delete;
private:
    int previous_;
};

struct Bounds { double lo[3]{}, hi[3]{}; };
inline bool Affine(const XMFLOAT4X4& matrix)
{
    for (size_t row = 0; row < 4; ++row)
        for (size_t column = 0; column < 4; ++column)
            if (!Finite(matrix.m[row][column])) return false;
    return matrix._14 == 0.0f && matrix._24 == 0.0f &&
        matrix._34 == 0.0f && matrix._44 == 1.0f;
}

inline bool WorldBounds(const XMFLOAT3& low, const XMFLOAT3& high,
    const XMMATRIX& world, Bounds& out)
{
    const double lo[] = {low.x, low.y, low.z}, hi[] = {high.x, high.y, high.z};
    for (size_t i = 0; i < 3; ++i)
        if (!Finite(lo[i]) || !Finite(hi[i]) || lo[i] > hi[i]) return false;
    XMFLOAT4X4 matrix;
    XMStoreFloat4x4(&matrix, world);
    if (!Affine(matrix)) return false;
    for (size_t axis = 0; axis < 3; ++axis)
    {
        double minimum = matrix.m[3][axis], maximum = minimum;
        double magnitude = std::abs(minimum);
        for (size_t i = 0; i < 3; ++i)
        {
            const double a = lo[i] * matrix.m[i][axis], b = hi[i] * matrix.m[i][axis];
            minimum += std::min(a, b); maximum += std::max(a, b);
            magnitude += std::max(std::abs(a), std::abs(b));
        }
        // Bound intermediate magnitudes too, not just a possibly cancelled sum.
        if (!Finite(magnitude) || !Finite(minimum) || !Finite(maximum)) return false;
        out.lo[axis] = std::nextafter(minimum - kPadding, -std::numeric_limits<double>::infinity());
        out.hi[axis] = std::nextafter(maximum + kPadding, std::numeric_limits<double>::infinity());
    }
    return true;
}

inline void AxisInterval(const Bounds& bounds, const XMFLOAT4X4& matrix,
    size_t axis, double& minimum, double& maximum)
{
    minimum = maximum = matrix.m[3][axis];
    for (size_t i = 0; i < 3; ++i)
    {
        const double a = bounds.lo[i] * matrix.m[i][axis], b = bounds.hi[i] * matrix.m[i][axis];
        minimum += std::min(a, b); maximum += std::max(a, b);
    }
}

inline bool ProjectionComfortable(Bounds bounds, const XMMATRIX& view,
    const XMMATRIX& projection, const XMFLOAT3& eye, bool curved)
{
    XMFLOAT4X4 v, p;
    XMStoreFloat4x4(&v, view); XMStoreFloat4x4(&p, projection);
    if (!Affine(v) || !Finite(eye.x) || !Finite(eye.y) || !Finite(eye.z)) return false;
    for (size_t i = 0; i < 4; ++i)
        for (size_t j = 0; j < 4; ++j)
            if (!Finite(p.m[i][j])) return false;
    // Only the existing LH perspective projection, whose clip w is view z.
    if (p._14 != 0 || p._24 != 0 || p._34 != 1 || p._44 != 0 ||
        p._13 != 0 || p._23 != 0 || p._33 <= 0 || p._43 >= 0) return false;
    const double nearPlane = -static_cast<double>(p._43) / p._33;
    if (!Finite(nearPlane)) return false;
    if (curved)
    {
        // VSMain bends only renderWorldPosition. Enclose its two downward
        // world-y displacements for the clip guard; lamp bounds stay physical.
        const double dx = std::max(std::abs(bounds.lo[0] - eye.x), std::abs(bounds.hi[0] - eye.x));
        const double dz = std::max(std::abs(bounds.lo[2] - eye.z), std::abs(bounds.hi[2] - eye.z));
        const double distance = std::sqrt(dx * dx + dz * dz);
        if (!Finite(distance)) return false;
        const double beyondFlat = std::max(distance - 70.0, 0.0);
        bounds.lo[1] -= beyondFlat * beyondFlat / 32000.0 + kPadding;
        double minX, maxX;
        AxisInterval(bounds, v, 0, minX, maxX);
        const double horizontal = std::max(std::abs(minX), std::abs(maxX));
        if (!Finite(horizontal)) return false;
        bounds.lo[1] -= horizontal * horizontal / 14000.0 + kPadding;
        // The final screen-space arc changes clip y only, never clip w/z.
    }
    double minDepth, maxDepth;
    AxisInterval(bounds, v, 2, minDepth, maxDepth);
    return Finite(minDepth) && Finite(maxDepth) &&
        minDepth > std::max(1.0, nearPlane + kPadding) && maxDepth / minDepth <= 64.0;
}

inline float Select(bool eligible, const XMFLOAT3& low, const XMFLOAT3& high,
    const XMMATRIX& world, const XMMATRIX& view, const XMMATRIX& projection,
    const XMFLOAT3& eye, bool curved)
{
    if (!frameActive || currentRecord < 0) return 0.0f;
    auto& record = records[static_cast<size_t>(currentRecord)];
    ++record.candidates;
    if (!requested || !record.balanced) { ++record.disabled; return 0.0f; }
    if (!eligible) { ++record.ineligible; return 0.0f; }
    if (!mirror.valid || mirror.frame != frame || !record.snapshot.valid ||
        record.snapshot.frame != frame || record.snapshot.serial != mirror.serial)
    { ++record.invalid; return 0.0f; }
    Bounds bounds;
    if (!WorldBounds(low, high, world, bounds)) { ++record.invalid; return 0.0f; }
    for (const auto& lamp : mirror.lamps)
    {
        if (!Finite(lamp.x) || !Finite(lamp.y) || !Finite(lamp.z) || !Finite(lamp.w))
        { ++record.invalid; return 0.0f; }
        const double radius = std::max(static_cast<double>(lamp.w), static_cast<double>(0.001f));
        if (radius > 64.0) { ++record.invalid; return 0.0f; }
        const double center[] = {lamp.x, lamp.y, lamp.z};
        bool separated = false;
        for (size_t axis = 0; axis < 3; ++axis)
        {
            const double minLight = std::nextafter(center[axis] - radius - kPadding,
                -std::numeric_limits<double>::infinity());
            const double maxLight = std::nextafter(center[axis] + radius + kPadding,
                std::numeric_limits<double>::infinity());
            separated |= bounds.lo[axis] > maxLight || bounds.hi[axis] < minLight;
        }
        if (!separated) { ++record.nearLamp; return 0.0f; }
    }
    if (!ProjectionComfortable(bounds, view, projection, eye, curved))
    { ++record.projectionFallback; return 0.0f; }
    ++record.gated;
    return 1.0f;
}

inline PassRecord Totals()
{
    PassRecord total;
    for (size_t i = 0; i < recordCount; ++i)
    {
        const auto& r = records[i];
        total.candidates += r.candidates; total.gated += r.gated; total.disabled += r.disabled;
        total.ineligible += r.ineligible; total.invalid += r.invalid;
        total.projectionFallback += r.projectionFallback; total.nearLamp += r.nearLamp;
    }
    return total;
}

inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_balanced_ship_lamp_requested,town_balanced_ship_lamp_effective_latest,ship_lamp_frame_latest,ship_lamp_main_passes_latest,ship_lamp_pass_overflow_latest,ship_lamp_candidates_latest,ship_lamp_gated_latest,ship_lamp_disabled_latest,ship_lamp_ineligible_latest,ship_lamp_invalid_latest,ship_lamp_projection_fallback_latest,ship_lamp_near_latest";
}
inline void WriteCsv(std::ostream& out)
{
    const auto total = Totals();
    out << ',' << requested << ',' << (total.gated > 0) << ',' << frame << ',' << recordCount << ',' << overflow
        << ',' << total.candidates << ',' << total.gated << ',' << total.disabled << ',' << total.ineligible
        << ',' << total.invalid << ',' << total.projectionFallback << ',' << total.nearLamp;
}

class FrameScope
{
public:
    FrameScope()
    {
        Invalidate(); ++frame; records = {}; recordCount = 0; overflow = 0;
        currentRecord = -1; frameActive = true;
    }
    ~FrameScope()
    {
        Invalidate(); frameActive = false; currentRecord = -1;
        if (!g_townPerfEnabled || recordCount == 0) return;
        // One row per main pass of every measured frame, not just the last
        // lamp CB (which could belong to glass/reflection). No per-draw I/O.
        static std::ofstream out(TownPerformanceDirectory() / "balanced_ship_lamps.csv");
        static bool header = false;
        if (!header)
        {
            out << "frame,pass,requested,balanced,effective,cb_valid,cb_frame,cb_serial,candidates,gated,disabled,ineligible,invalid,projection_fallback,near_lamp,pass_overflow";
            for (size_t i = 0; i < PirateRender::kShipLampCount; ++i)
                out << ",lamp" << i << "_x,lamp" << i << "_y,lamp" << i << "_z,lamp" << i << "_radius";
            out << '\n'; header = true;
        }
        out << std::setprecision(std::numeric_limits<float>::max_digits10);
        for (size_t i = 0; i < recordCount; ++i)
        {
            const auto& r = records[i];
            out << frame << ',' << i << ',' << requested << ',' << r.balanced << ',' << (r.gated > 0)
                << ',' << r.snapshot.valid << ',' << r.snapshot.frame << ',' << r.snapshot.serial
                << ',' << r.candidates << ',' << r.gated << ',' << r.disabled << ',' << r.ineligible
                << ',' << r.invalid << ',' << r.projectionFallback << ',' << r.nearLamp << ',' << overflow;
            for (const auto& lamp : r.snapshot.lamps)
                out << ',' << lamp.x << ',' << lamp.y << ',' << lamp.z << ',' << lamp.w;
            out << '\n';
        }
        if (frame % 30 == 0) out.flush();
    }
    FrameScope(const FrameScope&) = delete;
    FrameScope& operator=(const FrameScope&) = delete;
};
}
