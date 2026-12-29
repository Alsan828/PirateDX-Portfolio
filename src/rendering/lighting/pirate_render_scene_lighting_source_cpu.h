#pragma once

#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include <array>
#include <cmath>
#include <cstdint>

struct NativeSceneLightingFrameCpuOptions
{
    bool editorView;
    bool sceneLightingEnabled;
    bool sceneShadowsEnabled;
    bool pbrMaterialsEnabled;
    bool materialWearEnabled;
    bool heavyFogProfile;
    float nightDarkness;
    float surfaceWetness;
};

namespace PirateRender
{
// Four original scene-light b0 vectors, not the fog/cloud/light-map stages.
// Serial zero is a read capture only. Only the actual Render owner may publish
// a nonzero serial and bind this source to its completed frame receipt.
struct WorldSceneLightingFrameCpu
{
    std::array<float,4> lightDirection{},lightColorIntensity{},lightingParams{},materialParams{};
    bool captured=false,playerFirstPerson=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,originalFrameSignature=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    std::int32_t focusMode=-1;
    std::array<float,3> focusPosition{};
    NativeSceneLightingFrameCpuOptions options{};
};

inline std::uint64_t WorldSceneLightingFrameSignatureCpu(
    const WorldSceneLightingFrameCpu& source) noexcept
{
    const auto finite=[](const auto& values) {
        for(float value:values)if(!std::isfinite(value))return false;
        return true;
    };
    if(!source.captured || !std::isfinite(source.simulationTimeSeconds) ||
        !std::isfinite(source.gameClockSeconds) || !std::isfinite(source.options.nightDarkness) ||
        !std::isfinite(source.options.surfaceWetness) || !finite(source.focusPosition) ||
        !finite(source.lightDirection) || !finite(source.lightColorIntensity) ||
        !finite(source.lightingParams) || !finite(source.materialParams))return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    add(source.worldSeed);add(source.characterSceneEpoch);add(source.renderOwnerSerial);
    add(source.simulationTimeSeconds);add(source.gameClockSeconds);add(source.focusMode);
    add(source.playerFirstPerson);
    for(float value:source.focusPosition)add(value);
    const auto& options=source.options;
    add(options.editorView);add(options.sceneLightingEnabled);add(options.sceneShadowsEnabled);
    add(options.pbrMaterialsEnabled);add(options.materialWearEnabled);add(options.heavyFogProfile);
    add(options.nightDarkness);add(options.surfaceWetness);
    for(const auto* values:{&source.lightDirection,&source.lightColorIntensity,
        &source.lightingParams,&source.materialParams})for(float value:*values)add(value);
    return hash ? hash : 1;
}
} // namespace PirateRender
