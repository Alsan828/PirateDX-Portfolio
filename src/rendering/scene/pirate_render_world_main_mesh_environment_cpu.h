#pragma once
#include "rendering/lighting/pirate_render_scene_lighting_source_cpu.h"
#include <DirectXMath.h>
#include <array>
#include <cmath>
#include <cstdint>

namespace PirateRender
{
// Actual Render-stage ordinary camera/fog/cloud/wind/weather values. This is
// not the shadow matrix, full main-pass ordering or a complete mesh b0 proof.
struct WorldMainMeshEnvironmentFrameCpu
{
    bool captured=false,playerFirstPerson=false,oceanScaleView=false;
    bool townShadowLoopRequested=false,stepSideFillRequested=false;
    std::uint32_t worldSeed=0,viewportWidth=0,viewportHeight=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,originalFrameSignature=0;
    std::uint64_t sceneLightingSignature=0,localLightSignature=0;
    float simulationTimeSeconds=0,gameClockSeconds=0,cameraFovDegrees=0;
    float genericGroundVisibility=0; // Actual PrepareMeshObjectDraw source, not a presumed normal-profile zero.
    std::int32_t townMaterialDiagnostic=0;
    float townNightIndirectGain=0; // Actual Render-time TownNightIndirectGain(), including the existing isolated override.
    std::int32_t playerMode=-1;
    std::array<float,3> cameraPosition{},cameraLookAt{},cameraUp{},weatherFocusPosition{};
    DirectX::XMFLOAT4X4 view{},projection{}; // Untransposed actual ordinary matrices.
    // Actual pre-native global read at the sole Render owner. Used ONLY to
    // seed native ShadowCSM::Prepare's retained legacy matrix once, not as a
    // current CSM fit or a shadow-map readiness claim.
    bool legacyShadowMatrixCaptured81u=false;
    DirectX::XMFLOAT4X4 legacyShadowMatrixBeforeNative81u{};
    std::array<float,4> cameraPositionTime{},sceneWindParams{},weatherResolveParams{},sceneCloudShadowParams{};
    std::array<float,4> fogColor{},fogParams{},fogSunDirection{},fogSunColorIntensity{};
    std::array<float,4> fogAmbientColor{},fogNoiseParams{},fogShadowParams{},fogPhysicalParams{};
};

inline std::uint64_t WorldMainMeshEnvironmentSignatureCpu(
    const WorldMainMeshEnvironmentFrameCpu& source) noexcept
{
    const auto finite=[](const auto& values){for(float value:values)if(!std::isfinite(value))return false;return true;};
    if(!source.captured || !source.legacyShadowMatrixCaptured81u || !source.renderOwnerSerial || !source.sceneLightingSignature || !source.localLightSignature ||
        !source.viewportWidth || !source.viewportHeight || !std::isfinite(source.simulationTimeSeconds) ||
        !std::isfinite(source.genericGroundVisibility) || source.genericGroundVisibility<0 || source.genericGroundVisibility>0.12f ||
        !std::isfinite(source.townNightIndirectGain) || source.townNightIndirectGain<=0 || source.townMaterialDiagnostic<0 ||
        !std::isfinite(source.gameClockSeconds) || !std::isfinite(source.cameraFovDegrees) ||
        source.cameraFovDegrees<=0 || source.cameraFovDegrees>=180 ||
        !finite(source.cameraPosition) || !finite(source.cameraLookAt) || !finite(source.cameraUp) ||
        !finite(source.weatherFocusPosition) || source.sceneWindParams[3]!=0 ||
        source.weatherResolveParams[2]!=0 || source.weatherResolveParams[3]!=0 ||
        source.cameraPositionTime!=std::array<float,4>{source.cameraPosition[0],source.cameraPosition[1],
            source.cameraPosition[2],source.fogNoiseParams[2]} || source.fogNoiseParams[2]!=source.simulationTimeSeconds)return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    add(source.worldSeed);add(source.characterSceneEpoch);add(source.renderOwnerSerial);
    add(source.viewportWidth);add(source.viewportHeight);add(source.simulationTimeSeconds);add(source.gameClockSeconds);
    add(source.cameraFovDegrees);add(source.playerMode);add(source.playerFirstPerson);add(source.oceanScaleView);
    add(source.genericGroundVisibility);
    add(source.townMaterialDiagnostic);add(source.townNightIndirectGain);
    add(source.townShadowLoopRequested);add(source.stepSideFillRequested);
    add(source.sceneLightingSignature);add(source.localLightSignature);
    add(source.legacyShadowMatrixCaptured81u);
    for(const auto* values:{&source.cameraPosition,&source.cameraLookAt,&source.cameraUp,&source.weatherFocusPosition})
        for(float value:*values)add(value);
    for(const auto* matrix:{&source.view,&source.projection,&source.legacyShadowMatrixBeforeNative81u})for(const auto& row:matrix->m)
        for(float value:row){if(!std::isfinite(value))return 0;add(value);}
    for(const auto* values:{&source.cameraPositionTime,&source.sceneWindParams,&source.weatherResolveParams,
        &source.sceneCloudShadowParams,&source.fogColor,&source.fogParams,&source.fogSunDirection,
        &source.fogSunColorIntensity,&source.fogAmbientColor,&source.fogNoiseParams,&source.fogShadowParams,&source.fogPhysicalParams}) {
        if(!finite(*values))return 0;
        for(float value:*values)add(value);
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
