#pragma once

// Original shoreline b0, separate from ordinary MeshConstants and water b0.
// The pass owns no CSM casters and samples no textures. A retained environment
// is not an island residency or a full High/ocean completion certificate.
#include "rendering/scene/pirate_render_world_main_mesh_environment_cpu.h"
#include <cstddef>
#include <memory>
#include <type_traits>

namespace PirateRender
{
struct ShorelinePassInputsCpu
{
    std::array<float,4> cameraPositionTime{},shorelineParams{},shorelineWetParams{},shorelineGeometry{};
    std::array<float,4> shorelineCoastParams{},skyColor{},sunDirection{},sunColorIntensity{},fogColor{},fogParams{};
};
struct ShorelineConstantsCpu
{
    DirectX::XMFLOAT4X4 world{},view{},projection{}; // Original transposed uploads.
    ShorelinePassInputsCpu inputs;
};
static_assert(std::is_standard_layout_v<ShorelinePassInputsCpu> && sizeof(ShorelinePassInputsCpu)==160);
static_assert(sizeof(ShorelineConstantsCpu)==352 && offsetof(ShorelineConstantsCpu,inputs)==192);
inline constexpr std::size_t kShorelineCbvBytesCpu=512;

struct WorldShorelinePassFrameCpu
{
    std::shared_ptr<const WorldMainMeshEnvironmentFrameCpu> mainEnvironment;
    std::array<float,3> shipPosition{};
    ShorelinePassInputsCpu inputs;
    std::uint64_t originalFrameSignature=0;
    bool captured=false;
};
inline std::uint64_t WorldShorelinePassSignatureCpu(const WorldShorelinePassFrameCpu& source) noexcept
{
    if(!source.captured || !source.mainEnvironment)return 0;
    const auto& main=*source.mainEnvironment;
    const auto mainSignature=WorldMainMeshEnvironmentSignatureCpu(main);
    const auto& input=source.inputs;
    if(!mainSignature || mainSignature!=main.originalFrameSignature ||
        input.cameraPositionTime!=std::array<float,4>{main.cameraPosition[0],main.cameraPosition[1],
            main.cameraPosition[2],main.simulationTimeSeconds} || input.fogColor!=main.fogColor || input.fogParams!=main.fogParams ||
        input.shorelineCoastParams!=std::array<float,4>{} ||
        (input.shorelineParams[0]!=0.0f && input.shorelineParams[0]!=1.0f) ||
        input.skyColor[3]!=1.0f || input.sunDirection[3]!=0.0f)return 0;
    std::uint64_t hash=14695981039346656037ull;
    SceneHumanHashBytesCpu(hash,&mainSignature,sizeof(mainSignature));
    for(float value:source.shipPosition){if(!std::isfinite(value))return 0;SceneHumanHashBytesCpu(hash,&value,sizeof(value));}
    for(const auto* values:{&input.cameraPositionTime,&input.shorelineParams,&input.shorelineWetParams,&input.shorelineGeometry,
        &input.shorelineCoastParams,&input.skyColor,&input.sunDirection,&input.sunColorIntensity,&input.fogColor,&input.fogParams})
        for(float value:*values){if(!std::isfinite(value))return 0;SceneHumanHashBytesCpu(hash,&value,sizeof(value));}
    return hash?hash:1;
}
} // namespace PirateRender
