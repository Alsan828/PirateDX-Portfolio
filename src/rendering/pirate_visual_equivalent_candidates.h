#pragma once

// Process-local experiments for the same-frame A/A/B/B comparison. Never
// persist these in personal settings or adopt them before measured review.
namespace PirateVisualEquivalentCandidates
{
inline bool reusePreparedMainSea=false;
inline bool omitOverwrittenCloudConstants=false;
inline bool omitOverwrittenCrestNoise=false;

// Keep the existing water b0 layout. Bits 0..9 belong to hull/foam/crest
// options; this bit only selects a dead-result computation shortcut.
inline constexpr unsigned CrestDeadNoiseFlag=1024u;

inline unsigned EnabledMask()
{
    return (reusePreparedMainSea?1u:0u) |
        (omitOverwrittenCloudConstants?2u:0u) |
        (omitOverwrittenCrestNoise?4u:0u);
}

inline void SetEnabled(bool enabled)
{
    reusePreparedMainSea=enabled;
    omitOverwrittenCloudConstants=enabled;
    omitOverwrittenCrestNoise=enabled;
}
}
