#pragma once
// The actual normal WorldMap Islands water producer. This is separate from
// g_dynamicObjects water particles and from ShipDeck's outer/near sea pair.
#include "pirate_render_original_object_scalars_cpu.h"
#include <array>
#include <memory>
#include <vector>
#include <cstdint>
#include <cmath>
#include <stdexcept>

namespace PirateRender
{
struct WorldMapWaterObjectOriginal25t
{
    std::size_t sourceOrdinal=0;
    bool outer=false,worldSea=true;
    OriginalObjectMaterializationCpu41 object;
};
inline WorldMapWaterObjectOriginal25t EmitOriginalWorldMapSeaObject25t(const DirectX::XMFLOAT3& ship)
{
    // These are the shared real Object declarations/initializers, NOT guessed
    // water constants. RebuildDynamicScene assigns only this original position.
    OriginalObjectScalarsCpu42 scalar;
    scalar.position={ship.x,-0.05f,ship.z};
    WorldMapWaterObjectOriginal25t out;
    out.object=CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
    return out;
}
struct WorldMapWaterObjectsOriginalFrame25t
{
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    DirectX::XMFLOAT3 shipPosition{};
    // COMPLETE normal WorldMap water list. ShipDeck emits different objects
    // in its earlier branch and returns; it is deliberately not admitted here.
    std::vector<WorldMapWaterObjectOriginal25t> objects;
};
inline std::uint64_t WorldMapWaterObjectsOriginalSignature25t(const WorldMapWaterObjectsOriginalFrame25t& frame)
{
    if(!frame.worldSeed || !frame.renderSerial || !std::isfinite(frame.simulationTimeSeconds) ||
        !std::isfinite(frame.gameClockSeconds) || !std::isfinite(frame.shipPosition.x) ||
        !std::isfinite(frame.shipPosition.y) || !std::isfinite(frame.shipPosition.z) || frame.objects.size()!=1)
        throw std::runtime_error("Normal WorldMap water omitted its actual original Islands producer.");
    const auto& actual=frame.objects.front();
    const auto expected=EmitOriginalWorldMapSeaObject25t(frame.shipPosition);
    if(actual.sourceOrdinal!=expected.sourceOrdinal || actual.outer!=expected.outer ||
        actual.worldSea!=expected.worldSea || !SameOriginalObjectMaterializationCpu41(actual.object,expected.object))
        throw std::runtime_error("Normal WorldMap water changed its complete original Object product.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderSerial);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);
    add(frame.shipPosition.x);add(frame.shipPosition.y);add(frame.shipPosition.z);
    add(actual.sourceOrdinal);add(actual.outer);add(actual.worldSea);
    VisitOriginalObjectMaterializationCpu41(actual.object,[&](const auto& value){add(value);});
    return hash?hash:1;
}
inline std::shared_ptr<const WorldMapWaterObjectsOriginalFrame25t> CaptureOriginalWorldMapWaterObjects25t(
    std::uint32_t seed,std::uint64_t epoch,std::uint64_t serial,float simulation,float clock,
    const DirectX::XMFLOAT3& ship)
{
    auto frame=std::make_shared<WorldMapWaterObjectsOriginalFrame25t>();
    frame->worldSeed=seed;frame->characterSceneEpoch=epoch;frame->renderSerial=serial;
    frame->simulationTimeSeconds=simulation;frame->gameClockSeconds=clock;frame->shipPosition=ship;
    frame->objects.push_back(EmitOriginalWorldMapSeaObject25t(ship));
    WorldMapWaterObjectsOriginalSignature25t(*frame);return frame;
}
} // namespace PirateRender
