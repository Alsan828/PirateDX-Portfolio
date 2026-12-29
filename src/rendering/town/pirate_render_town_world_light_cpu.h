#pragma once

// Original GWLIT records and full validated/derived upload payload. No device,
// gameplay write. The captured placed data is NOT itself a b7 binding: the
// original pass formula is resolved only after the native GPU resources exist.
#include <DirectXMath.h>
#include "pirate_render_town_baked_cpu85dk.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
struct TownWorldLightCpu { DirectX::XMFLOAT4 positionRadius,colorIntensity,parameters; };
struct TownWorldZoneCpu { DirectX::XMFLOAT4 minimumStep;DirectX::XMUINT4 dimensionsBase,roofDimensions; };
struct TownWorldCellCpu { std::uint32_t lightOffset,lightCount,zoneOffset,zoneCount; };
struct TownWorldLightingConstantsCpu
{
    DirectX::XMFLOAT4 originInverseScale{},gridMinimumCellEnabled{};
    DirectX::XMUINT4 gridDimensionsCounts{},atlasDimensions{},shadowRoofDimensions{},shadowQuality{};
};
static_assert(sizeof(TownWorldLightCpu)==48 && sizeof(TownWorldZoneCpu)==48 && sizeof(TownWorldCellCpu)==16);
static_assert(sizeof(TownWorldLightingConstantsCpu)==96 && offsetof(TownWorldLightingConstantsCpu,shadowQuality)==80);

struct TownWorldLightSourceCpu
{
    // Original reader-validated GWALK/GBUILD/GREF dependencies, in that order.
    // These name the immutable payload's provenance, not current disk files.
    std::array<std::filesystem::path,3> geometrySourcePaths{};
    std::array<std::uint64_t,3> geometrySourceSignatures{};
    TownWorldLightingConstantsCpu data{};
    std::vector<TownWorldLightCpu> lights;
    std::vector<TownWorldZoneCpu> zones;
    std::vector<TownWorldCellCpu> cells;
    std::vector<std::uint32_t> lightIndices,zoneIndices;
    std::vector<std::uint8_t> sky;
    std::vector<float> packedShadows,roof;
    std::uint32_t cube=0,skyWidth=0,skyDepth=0,skyLayers=0;
    std::uint32_t roofWidth=0,roofDepth=0,shadowWidth=0,shadowLayers=0;
};

inline void RequireTownWorldLightSourceShapeCpu(const TownWorldLightSourceCpu& source)
{
    const auto grid=source.data.gridDimensionsCounts;
    const std::uint64_t base=std::uint64_t(grid.x)*grid.y;
    const auto layers=source.data.shadowQuality.z;
    if(!grid.x || grid.x>4096 || !grid.y || grid.y>4096 || base>4000000 ||
        !grid.z || grid.z>4096 || !grid.w || grid.w>40 ||
        (layers!=0 && layers!=24) || source.cells.size()!=base*(1+layers) ||
        source.lights.size()!=grid.z || source.zones.size()!=grid.w ||
        source.lightIndices.size()>16000000 || source.zoneIndices.size()>16000000 ||
        source.cube!=192 || source.shadowWidth!=source.cube*8 ||
        source.shadowLayers!=(grid.z*6+63)/64 ||
        !source.skyWidth || source.skyWidth>2048 || !source.skyDepth || source.skyDepth>2048 ||
        !source.skyLayers || source.skyLayers>2048 ||
        !source.roofWidth || source.roofWidth>2048 || !source.roofDepth || source.roofDepth>2048 ||
        source.sky.size()!=std::uint64_t(source.skyWidth)*source.skyDepth*source.skyLayers ||
        source.sky.size()>256000000 ||
        source.packedShadows.size()!=std::uint64_t(source.shadowWidth)*source.shadowWidth*source.shadowLayers ||
        source.packedShadows.size()>270000000 ||
        source.roof.size()!=std::uint64_t(source.roofWidth)*source.roofDepth*grid.w || source.roof.size()>64000000 ||
        source.data.atlasDimensions.x!=source.skyWidth || source.data.atlasDimensions.y!=source.skyDepth ||
        source.data.atlasDimensions.z!=source.skyLayers || source.data.atlasDimensions.w!=source.cube ||
        source.data.shadowRoofDimensions.x!=source.shadowWidth || source.data.shadowRoofDimensions.y!=8 ||
        source.data.shadowRoofDimensions.z!=source.roofWidth || source.data.shadowRoofDimensions.w!=source.roofDepth)
        throw std::runtime_error("Original GWLIT source lost its complete validated/derived payload.");
}

struct WorldTownLightingSourceFrameCpu
{
    bool captured=false,active=false,mainPassEnabled=false,effectsEnabled=false;
    bool gatherRequested=false,shadowBoundsRequested=false,qualityApplies=false;
    int requestedShadowQuality=0,sourceIslandIndex=-1;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,cpuGeometryGeneration=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    std::uint64_t originalFrameSignature=0;
    std::shared_ptr<const TownWorldLightSourceCpu> source;
    TownWorldLightingConstantsCpu placedData{};
    TownBakedMainFrameCpu85dl baked85dl;
};

inline std::uint64_t WorldTownLightingSourceFrameSignatureCpu(const WorldTownLightingSourceFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial || (frame.active && !frame.source) ||
        frame.requestedShadowQuality<0 || frame.requestedShadowQuality>2 ||
        (frame.qualityApplies && (!frame.source || !frame.active || frame.sourceIslandIndex<0)) ||
        !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        (frame.source && !frame.cpuGeometryGeneration))
        throw std::runtime_error("Original GWLIT frame has no actual world/source/options.");
    if(frame.source) {
        RequireTownWorldLightSourceShapeCpu(*frame.source);
        // Only originInverseScale is changed by the existing island activation.
        // Do not mistake these raw fields for BindTownWorldLighting's b7 result.
        if(std::memcmp(&frame.placedData.gridMinimumCellEnabled,&frame.source->data.gridMinimumCellEnabled,
            sizeof(TownWorldLightingConstantsCpu)-sizeof(DirectX::XMFLOAT4)))
            throw std::runtime_error("Original GWLIT placed data changed its validated source grid.");
    }
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i)hash=(hash^bytes[i])*1099511628211ull;
    };
    const auto scalar=[&](float value) {
        if(!std::isfinite(value))throw std::runtime_error("Original GWLIT placed data is nonfinite.");
        add(value);
    };
    const auto vector=[&](const DirectX::XMFLOAT4& value) {scalar(value.x);scalar(value.y);scalar(value.z);scalar(value.w);};
    const auto integers=[&](const DirectX::XMUINT4& value) {add(value.x);add(value.y);add(value.z);add(value.w);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);add(frame.cpuGeometryGeneration);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);
    add(frame.active);add(frame.mainPassEnabled);add(frame.effectsEnabled);add(frame.sourceIslandIndex);
    add(frame.gatherRequested);add(frame.shadowBoundsRequested);add(frame.qualityApplies);add(frame.requestedShadowQuality);
    add(reinterpret_cast<std::uintptr_t>(frame.source.get()));
    add(TownBakedMainFrameSignatureCpu85dl(frame.baked85dl));
    vector(frame.placedData.originInverseScale);vector(frame.placedData.gridMinimumCellEnabled);
    integers(frame.placedData.gridDimensionsCounts);integers(frame.placedData.atlasDimensions);
    integers(frame.placedData.shadowRoofDimensions);integers(frame.placedData.shadowQuality);
    return hash?hash:1;
}

// Matches BindTownWorldLighting's MAIN formula. qualityApplies captures the
// original scene/landed/Goldenwake predicate, not a substitute for GPU readiness.
// An actually absent optional package has the original unbound/zero b7 value.
inline TownWorldLightingConstantsCpu ResolveTownWorldLightingConstantsCpu(
    const WorldTownLightingSourceFrameCpu& frame,bool resourcesReady,bool shadowBoundsReady)
{
    if(!WorldTownLightingSourceFrameSignatureCpu(frame) || resourcesReady!=bool(frame.source) ||
        (shadowBoundsReady && (!resourcesReady || !frame.shadowBoundsRequested)))
        throw std::runtime_error("Original GWLIT binding has no actual native resources/options.");
    if(!resourcesReady)return {};
    auto data=frame.placedData;
    data.gridMinimumCellEnabled.w=frame.mainPassEnabled && frame.active && frame.effectsEnabled ? 1.f:0.f;
    data.shadowQuality={static_cast<std::uint32_t>(frame.qualityApplies?frame.requestedShadowQuality:0),
        frame.gatherRequested?1u:0u,frame.placedData.shadowQuality.z,shadowBoundsReady?1u:0u};
    return data;
}
} // namespace PirateRender
