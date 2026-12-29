#pragma once
#include <cstdint>
#include <string>

// Transient F1 experiment. Voyage saves and graphics presets keep their existing schema.
namespace OceanInteractionV2Controls
{
inline bool enabled = false;
inline bool distantSampling = false;
inline bool activeWakeMaterial = false;
inline bool autoShadeLocalWaves = true;
inline bool waterlineRefraction = false;
inline int hz = 60;
inline std::string error;
inline bool pulseRequested = false;
inline bool shipSources = false;
inline bool followTurningWake = false;
inline bool contactSources = false;
inline bool contactFoamSpray = false;
inline std::uint64_t contactFoam = 0, contactPlumeDraws = 0, dropletImpulses = 0;
inline std::uint64_t bowImpulses = 0, sternImpulses = 0;
}
