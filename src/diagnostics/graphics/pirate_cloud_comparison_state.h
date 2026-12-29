#pragma once
// Debug-only state; never serialize into a gameplay save.
namespace CloudComparison
{
inline int resolutionOverride=0; // 0 production, 1 full scene extent, 2 ceil(width/2),ceil(height/2).
inline bool running=false;
}
