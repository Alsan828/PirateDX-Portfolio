#pragma once

#include "rendering/animation/pirate_leviathan_dismiss_motion.h"
#include <algorithm>
#include <cmath>

// Pure presentation envelopes. The caller supplies only accepted action time;
// no world clock, state mutation, opacity, mesh transform or input is owned here.
namespace PirateColossusTest::TransitionFx
{
inline constexpr float EntryCoverDuration=.40f;
inline constexpr float DismissCoverDuration=.32f;
inline constexpr float ReturnCoverDuration=.30f;
inline constexpr float EntryOrbitDuration=.65f;
static_assert(DismissMotion::Duration>DismissCoverDuration);

inline float Ease(float fraction)
{
    const float t=std::clamp(fraction,0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}

inline float EntryCover(float roarTime)
{
    if(!std::isfinite(roarTime) || roarTime<0 || roarTime>=EntryCoverDuration)return 0;
    return 1-Ease(roarTime/EntryCoverDuration);
}

inline float DismissCover(float dismissTime)
{
    if(!std::isfinite(dismissTime) || dismissTime<0)return 0;
    // Hold complete cover until the controller has successfully handed the
    // player back. The return envelope begins at one on that exact handoff.
    if(dismissTime>=DismissMotion::Duration)return 1;
    const float begin=DismissMotion::Duration-DismissCoverDuration;
    return Ease((dismissTime-begin)/DismissCoverDuration);
}

inline float ReturnCover(float returnTime)
{
    if(!std::isfinite(returnTime) || returnTime<0 || returnTime>=ReturnCoverDuration)return 0;
    return 1-Ease(returnTime/ReturnCoverDuration);
}

inline float EntryOrbitScale(float roarTime)
{
    if(!std::isfinite(roarTime) || roarTime<0 || roarTime>=EntryOrbitDuration)return 1;
    // A brief approach from just outside the selected distance. Never changes
    // the user's orbit zoom or preset minimum and never moves inside it.
    return 1+.08f*(1-Ease(roarTime/EntryOrbitDuration));
}
} // namespace PirateColossusTest::TransitionFx
