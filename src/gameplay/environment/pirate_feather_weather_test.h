#pragma once

// Temporary voyage weather selection. Only the backing sunset preset and its
// interpolation weights are borrowed; manual controls and clocks remain live.
namespace FeatherWeather
{
enum class Mode { Off, Feather, Sunbreak, SunbreakVolume };
inline Mode mode = Mode::Off;
inline bool resourceError = false;
inline int savedPreset = 0;
inline bool savedManual = false;
// World-space horizontal direction to the low sun adjacent to the ice plume.
inline float sunX = 0.0f, sunZ = 1.0f;
inline unsigned selectionRevision = 0;
inline bool ownsTrialCamera = false;
inline bool Sunlit() { return mode == Mode::Sunbreak || mode == Mode::SunbreakVolume; }
inline bool Volume() { return mode == Mode::SunbreakVolume; }
inline bool Active() { return mode != Mode::Off; }
}

namespace SunbreakVolumeDx11 { bool Prepare(); }
namespace FeatherWeatherSky { bool Prepare(FeatherWeather::Mode mode); }
void SetVoyagePhotoWeather(FeatherWeather::Mode mode);
bool CanEnableFeatherWeatherTest();
void SetFeatherWeatherTest(bool enabled);
