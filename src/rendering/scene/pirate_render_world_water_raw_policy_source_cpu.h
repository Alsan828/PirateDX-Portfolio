#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include "pirate_render_world_main_mesh_environment_cpu.h"

namespace PirateRender
{
// A once-per-ordinary-Render measurement of the ORIGINAL raw camera provider.
// This is not evidence that an original pixel-policy branch was evaluated:
// native town/streamed scope, conflicts and pixel/GPU admission remain separate.
struct WorldWaterRawPolicySourceCpu56
{
    const void* actualFrameOwner=nullptr;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,sceneGeneration=0,renderSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    std::array<float,3> rawCameraPosition{};
    bool rawCameraFinite=false;
    // Nonfinite eye short-circuits the original point query. Unknown is not 0.
    std::optional<float> playerWaterSurfaceY;
    std::optional<bool> rawCameraAboveWater;
};

inline void RequireWorldWaterRawPolicySource56(
    const std::shared_ptr<const WorldWaterRawPolicySourceCpu56>& source,
    const WorldMainMeshEnvironmentFrameCpu& environment,const void* actualFrameOwner,
    std::uint64_t sceneGeneration,std::uint64_t renderSerial)
{
    if(!source || !actualFrameOwner || source->actualFrameOwner!=actualFrameOwner ||
        !sceneGeneration || source->sceneGeneration!=sceneGeneration ||
        !renderSerial || source->renderSerial!=renderSerial || !environment.captured ||
        environment.renderOwnerSerial!=renderSerial || source->worldSeed!=environment.worldSeed ||
        source->characterSceneEpoch!=environment.characterSceneEpoch ||
        source->simulationTimeSeconds!=environment.simulationTimeSeconds ||
        source->gameClockSeconds!=environment.gameClockSeconds ||
        bool(source->playerWaterSurfaceY)!=source->rawCameraFinite ||
        bool(source->rawCameraAboveWater)!=source->rawCameraFinite)
        throw std::runtime_error("Water raw policy input lost its actual pre-rebuild Frame/clock source.");
    // Deliberately do not compare rawCameraPosition with environment.cameraPosition:
    // the latter is the final render eye with original gameplay camera feedback.
}
} // namespace PirateRender
