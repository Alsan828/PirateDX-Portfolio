#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <tuple>

// User-authored wave controls and the two coherent phase endpoints shared by
// rendering and CPU surface queries. Runtime clocks are never preset fields.
namespace OceanWaveTuning
{
struct Settings
{
    bool enabled = false, alignedNormals = true;
    // Independent, opt-in geometry candidate; also applies to the original waves.
    bool smoothCrestJoins = false;
    bool roundLongCrests = false;
    bool seascapeLongSwell = true;
    bool roundSeascapeTips = true;
    float longCrestStrength = 1;
    float longAmplitude = 1, midAmplitude = 1, detailAmplitude = 1;
    float longScale = 1, midScale = 1, detailScale = 1;
    float groupContrast = 1, groupScale = 1, directionDegrees = 0;
    float directionality = 1, crossing = 1;
    float crestTightness = 1, crestSharpness = 1, troughWidth = 1;
    float detailDecay = .24f, speed = 1, transitionSeconds = 1, macroNormalWeight = .52f;
    int seed = 0, diagnostic = 0;
};
inline Settings settings{};
struct Endpoint
{
    Settings values{};
    float phaseAnchor = 0, clockAnchor = 0;
};
struct Frame
{
    Endpoint from{}, to{};
    float fromTime = 0, toTime = 0, blend = 1;
    float transitionStart = 0, transitionDuration = 0;
    std::uint64_t revision = 0, geometryRevision = 0;
};
inline Endpoint previous{}, applied{};
inline Settings queued{};
inline std::uint64_t revision = 0, geometryRevision = 0;
inline float transitionStart = 0, transitionDuration = 0, lastClock = 0;
inline bool initialized = false, hasQueued = false;

inline bool Same(const Settings& a, const Settings& b)
{
    return std::tie(a.enabled, a.alignedNormals, a.longAmplitude, a.midAmplitude, a.detailAmplitude,
        a.longScale, a.midScale, a.detailScale, a.groupContrast, a.groupScale, a.directionDegrees,
        a.directionality, a.crossing, a.crestTightness, a.crestSharpness, a.troughWidth,
        a.detailDecay, a.speed, a.transitionSeconds, a.macroNormalWeight, a.seed, a.diagnostic, a.roundSeascapeTips, a.seascapeLongSwell, a.smoothCrestJoins, a.roundLongCrests, a.longCrestStrength) ==
        std::tie(b.enabled, b.alignedNormals, b.longAmplitude, b.midAmplitude, b.detailAmplitude,
        b.longScale, b.midScale, b.detailScale, b.groupContrast, b.groupScale, b.directionDegrees,
        b.directionality, b.crossing, b.crestTightness, b.crestSharpness, b.troughWidth,
        b.detailDecay, b.speed, b.transitionSeconds, b.macroNormalWeight, b.seed, b.diagnostic, b.roundSeascapeTips, b.seascapeLongSwell, b.smoothCrestJoins, b.roundLongCrests, b.longCrestStrength);
}
inline float Bounded(float value, float minimum, float maximum, float fallback)
{
    return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
}
inline Settings Sanitize(Settings value)
{
    value.longCrestStrength = Bounded(value.longCrestStrength, 0, 2, 1);
    value.longAmplitude = Bounded(value.longAmplitude, 0, 1.5f, 1);
    value.midAmplitude = Bounded(value.midAmplitude, 0, 1.5f, 1);
    value.detailAmplitude = Bounded(value.detailAmplitude, 0, 1.5f, 1);
    value.longScale = Bounded(value.longScale, .5f, 1.5f, 1);
    value.midScale = Bounded(value.midScale, .5f, 1.5f, 1);
    value.detailScale = Bounded(value.detailScale, .75f, 1.5f, 1);
    value.groupContrast = Bounded(value.groupContrast, 0, 1.5f, 1);
    value.groupScale = Bounded(value.groupScale, .5f, 1.5f, 1);
    value.directionDegrees = Bounded(value.directionDegrees, -90, 90, 0);
    value.directionality = Bounded(value.directionality, 0, 1.5f, 1);
    value.crossing = Bounded(value.crossing, 0, 1.5f, 1);
    value.crestTightness = Bounded(value.crestTightness, 0, 1.5f, 1);
    value.crestSharpness = Bounded(value.crestSharpness, 0, 1.5f, 1);
    value.troughWidth = Bounded(value.troughWidth, 0, 1.5f, 1);
    value.detailDecay = Bounded(value.detailDecay, .15f, .35f, .24f);
    value.speed = Bounded(value.speed, .5f, 1.5f, 1);
    value.transitionSeconds = Bounded(value.transitionSeconds, .25f, 3, 1);
    value.macroNormalWeight = Bounded(value.macroNormalWeight, 0, 1, .52f);
    value.seed = std::clamp(value.seed, 0, 65535);
    value.diagnostic = std::clamp(value.diagnostic, 0, 5);
    return value;
}
inline bool SameGeometry(Settings a, Settings b)
{
    a.alignedNormals = b.alignedNormals;
    a.macroNormalWeight = b.macroNormalWeight;
    a.diagnostic = b.diagnostic;
    a.transitionSeconds = b.transitionSeconds;
    return Same(a, b);
}
inline float PhaseTime(const Endpoint& endpoint, float gameTime)
{
    // The original path must always reproduce its original simulation clock.
    return endpoint.values.enabled
        ? endpoint.phaseAnchor + (gameTime - endpoint.clockAnchor) * endpoint.values.speed
        : gameTime;
}
inline float BlendAt(float gameTime)
{
    if (transitionDuration <= 0) return 1;
    const float t = std::clamp((gameTime - transitionStart) / transitionDuration, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline bool IsTransitioning(float gameTime)
{
    return initialized && transitionDuration > 0 && gameTime < transitionStart + transitionDuration;
}
inline bool HasQueued() { return hasQueued; }
inline void ResetRuntime(float gameTime)
{
    gameTime = std::isfinite(gameTime) ? gameTime : 0;
    settings = Sanitize(settings);
    previous = applied = Endpoint{settings, gameTime, gameTime};
    transitionStart = lastClock = gameTime;
    transitionDuration = 0;
    hasQueued = false;
    initialized = true;
    ++revision;
    ++geometryRevision;
}
inline void StartTarget(const Settings& target, float gameTime, bool immediate)
{
    const float phase = PhaseTime(applied, gameTime);
    const bool geometryUnchanged = SameGeometry(applied.values, target) ||
        (!applied.values.enabled && !target.enabled &&
            applied.values.smoothCrestJoins == target.smoothCrestJoins &&
            applied.values.roundSeascapeTips == target.roundSeascapeTips &&
            applied.values.seascapeLongSwell == target.seascapeLongSwell &&
        applied.values.roundLongCrests == target.roundLongCrests &&
            (!target.roundLongCrests || applied.values.longCrestStrength == target.longCrestStrength));
    previous = applied;
    applied = Endpoint{target, phase, gameTime};
    transitionStart = gameTime;
    transitionDuration = immediate || geometryUnchanged ? 0 : target.transitionSeconds;
    if (transitionDuration == 0) previous = applied;
    ++revision;
    if (!geometryUnchanged) ++geometryRevision;
}
inline void Advance(float gameTime)
{
    if (!initialized || gameTime < lastClock) { ResetRuntime(gameTime); return; }
    lastClock = gameTime;
    // Keep the completed pair and interval for t-dt queries across its end.
    // BlendAt clamps to one; the next target starts from the applied endpoint.
    if (!IsTransitioning(gameTime) && hasQueued)
    {
        const Settings target = queued;
        hasQueued = false;
        if (!Same(target, applied.values)) StartTarget(target, gameTime, false);
    }
}
inline Frame Resolve(float gameTime, bool held = false)
{
    // Holding alone preserves the current blend. Explicit UI/slot applications
    // call Commit(..., true) to preview the target without advancing world time.
    (void)held;
    gameTime = std::isfinite(gameTime) ? gameTime : 0;
    Advance(gameTime);
    return {previous, applied, PhaseTime(previous, gameTime), PhaseTime(applied, gameTime),
        BlendAt(gameTime), transitionStart, transitionDuration, revision, geometryRevision};
}
inline void Commit(float gameTime, bool immediate = false)
{
    settings = Sanitize(settings);
    Advance(gameTime);
    if (Same(settings, applied.values)) { hasQueued = false; return; }
    if (SameGeometry(settings, applied.values))
    {
        // Optical edits remain independent even if comparison is held midway
        // through a geometry transition. Preserve both surfaces and clocks.
        const auto appearance = [](Settings& target, const Settings& source) {
            target.alignedNormals = source.alignedNormals;
            target.macroNormalWeight = source.macroNormalWeight;
            target.diagnostic = source.diagnostic;
            target.transitionSeconds = source.transitionSeconds;
        };
        appearance(previous.values, settings);
        appearance(applied.values, settings);
        hasQueued = false;
        ++revision;
        return;
    }
    if (!settings.enabled && !applied.values.enabled &&
        settings.smoothCrestJoins == applied.values.smoothCrestJoins &&
        settings.roundSeascapeTips == applied.values.roundSeascapeTips &&
            settings.seascapeLongSwell == applied.values.seascapeLongSwell &&
        settings.roundLongCrests == applied.values.roundLongCrests &&
        (!settings.roundLongCrests || settings.longCrestStrength == applied.values.longCrestStrength))
    {
        applied.values = settings;
        if (transitionDuration <= 0) previous = applied;
        hasQueued = false;
        ++revision;
        return;
    }
    if (!immediate && IsTransitioning(gameTime))
    {
        // Endpoints remain immutable. Further edits coalesce instead of
        // snapping an in-flight mixture to one of its constituent surfaces.
        queued = settings;
        hasQueued = true;
        return;
    }
    hasQueued = false;
    StartTarget(settings, gameTime, immediate);
}
struct RuntimeSnapshot
{
    Endpoint from{}, to{};
    Settings requested{}, pending{};
    float capturedTime = 0, start = 0, duration = 0;
    bool queued = false, valid = false;
};
inline RuntimeSnapshot CaptureRuntime(float gameTime)
{
    Resolve(gameTime);
    return {previous, applied, settings, queued, gameTime, transitionStart,
        transitionDuration, hasQueued, true};
}
inline void RestoreRuntime(const RuntimeSnapshot& snapshot, float gameTime)
{
    if (!snapshot.valid) { Commit(gameTime, true); return; }
    previous = snapshot.from;
    applied = snapshot.to;
    previous.phaseAnchor = PhaseTime(snapshot.from, snapshot.capturedTime);
    applied.phaseAnchor = PhaseTime(snapshot.to, snapshot.capturedTime);
    previous.clockAnchor = applied.clockAnchor = gameTime;
    settings = snapshot.requested;
    queued = snapshot.pending;
    transitionStart = gameTime - (snapshot.capturedTime - snapshot.start);
    transitionDuration = snapshot.duration;
    hasQueued = snapshot.queued;
    initialized = true;
    lastClock = gameTime;
    ++revision;
    ++geometryRevision;
}
} // namespace OceanWaveTuning
