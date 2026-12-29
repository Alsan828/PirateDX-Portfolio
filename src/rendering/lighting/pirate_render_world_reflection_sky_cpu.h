#pragma once
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace PirateRender
{
enum class WeatherSkyBlendCpu : std::uint8_t { Opaque, Alpha, Additive };
enum class WeatherSkyMeshCpu : std::uint8_t
{ Star, SunDisc, SunGlow, SunHalo, SunAtmosphereHalo, SunGlare,
  Moon0, Moon1, Moon2, Moon3, Moon4, Moon5, Moon6, Moon7, MoonGlow, MoonHalo,
  LightningCore0, LightningCore1, LightningCore2, LightningCore3,
  LightningGlow0, LightningGlow1, LightningGlow2, LightningGlow3,
  LightningLeader0, LightningLeader1, LightningLeader2, LightningLeader3,
  LightningImpactRing, LightningImpactCore, Count };
inline constexpr std::size_t kWeatherSkyMeshCountCpu=std::size_t(WeatherSkyMeshCpu::Count);
static_assert(std::size_t(WeatherSkyMeshCpu::LightningCore0)==16 &&
    std::size_t(WeatherSkyMeshCpu::LightningGlow0)==20 &&
    std::size_t(WeatherSkyMeshCpu::LightningLeader0)==24 &&
    std::size_t(WeatherSkyMeshCpu::LightningImpactRing)==28 && kWeatherSkyMeshCountCpu==30);

// Retained original CPU products used to build the DX11 sky meshes.
struct WeatherSkyGeometrySourcesCpu
{
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kWeatherSkyMeshCountCpu> meshes{};
};

} // namespace PirateRender
