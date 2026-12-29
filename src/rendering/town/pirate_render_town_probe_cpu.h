#pragma once

// Original PTLIT payload and b5 transform. No graphics device or gameplay
// mutation; both backends consume the same validated reader output.
#include <DirectXMath.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
struct TownProbeConstantsCpu
{
    DirectX::XMMATRIX worldToLocal;
    DirectX::XMFLOAT4 minimumEnabled{};
    DirectX::XMFLOAT4 inverseExtent{};
    DirectX::XMFLOAT4 lightPositionRadius[3]{};
    DirectX::XMFLOAT4 lightColorIntensity[3]{};
};
static_assert(sizeof(TownProbeConstantsCpu)==192);

struct TownProbeSourceCpu
{
    TownProbeConstantsCpu data{};
    std::uint64_t sourceSignature=0;
    std::uint32_t probeWidth=0,probeHeight=0,probeDepth=0;
    std::uint32_t shadowFaceSize=0,roofWidth=0,roofDepth=0;
    std::vector<std::uint8_t> probes;
    std::vector<float> distances,roofHeights;
};

inline TownProbeConstantsCpu ResolveTownProbeConstantsCpu(
    const TownProbeConstantsCpu& source,float scale,float yaw,
    const DirectX::XMFLOAT3& position,bool enabled,bool active,
    bool effectsEnabled,bool probesAvailable)
{
    using namespace DirectX;
    auto result=source;
    const XMMATRIX world=XMMatrixScaling(scale,scale,scale)*
        XMMatrixRotationY(yaw)*XMMatrixTranslation(position.x,position.y,position.z);
    result.worldToLocal=XMMatrixTranspose(XMMatrixInverse(nullptr,world));
    result.minimumEnabled.w=enabled && active && effectsEnabled && probesAvailable ? 1.0f : 0.0f;
    return result;
}

inline void RequireTownProbeSourceShapeCpu(const TownProbeSourceCpu& source)
{
    if(!source.sourceSignature || !source.probeWidth || source.probeWidth>128 ||
        !source.probeHeight || source.probeHeight>128 || !source.probeDepth || source.probeDepth>128 ||
        !source.shadowFaceSize || source.shadowFaceSize>1024 ||
        !source.roofWidth || source.roofWidth>512 || !source.roofDepth || source.roofDepth>512 ||
        source.probes.size()!=std::uint64_t(source.probeWidth)*source.probeHeight*source.probeDepth ||
        source.distances.size()!=std::uint64_t(source.shadowFaceSize)*source.shadowFaceSize*18 ||
        source.roofHeights.size()!=std::uint64_t(source.roofWidth)*source.roofDepth)
        throw std::runtime_error("Original PTLIT source lost its validated dimensions/payload.");
}

// Main scene intent from the actual render owner. This is NOT the late FP
// binding: DX11's TownLightingPass destructor unbinds b5/t20..22 before FP.
// Nor does CPU availability certify GPU residency, b7, CSM or a formal draw.
struct WorldTownProbeFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    int sourceIslandIndex=-1;
    bool mainPassEnabled=false,active=false,effectsEnabled=false;
    std::uint64_t originalFrameSignature=0;
    std::shared_ptr<const TownProbeSourceCpu> source;
    TownProbeConstantsCpu values{};
};

inline std::uint64_t WorldTownProbeFrameSignatureCpu(const WorldTownProbeFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial ||
        !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        (frame.active && !frame.source) ||
        frame.values.minimumEnabled.w!=(frame.mainPassEnabled && frame.active &&
            frame.effectsEnabled && bool(frame.source) ? 1.0f : 0.0f))
        throw std::runtime_error("Original town-probe frame lost its source/enable intent.");
    if(frame.source)RequireTownProbeSourceShapeCpu(*frame.source);
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i)hash=(hash^bytes[i])*1099511628211ull;
    };
    const auto scalar=[&](float value) {
        if(!std::isfinite(value))throw std::runtime_error("Original town-probe b5 is nonfinite.");
        add(value);
    };
    const auto vector=[&](const DirectX::XMFLOAT4& value) {
        scalar(value.x);scalar(value.y);scalar(value.z);scalar(value.w);
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);
    add(frame.sourceIslandIndex);add(frame.mainPassEnabled);add(frame.active);add(frame.effectsEnabled);
    add(bool(frame.source));
    if(frame.source) {
        add(frame.source->sourceSignature);
        // The frozen reader output owns its complete bytes. Include the owner
        // address so a different equal-clock payload cannot replace the lease.
        add(reinterpret_cast<std::uintptr_t>(frame.source.get()));
    }
    DirectX::XMFLOAT4X4 matrix{};
    DirectX::XMStoreFloat4x4(&matrix,frame.values.worldToLocal);
    for(const auto& row:matrix.m)for(float value:row)scalar(value);
    vector(frame.values.minimumEnabled);vector(frame.values.inverseExtent);
    for(const auto& value:frame.values.lightPositionRadius)vector(value);
    for(const auto& value:frame.values.lightColorIntensity)vector(value);
    return hash?hash:1;
}
} // namespace PirateRender
