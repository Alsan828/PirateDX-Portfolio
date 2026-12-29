#pragma once

// Live inputs of RebuildDynamicScene's Islands prefix, BEFORE
// PrepareInteractions. Geometry/build/streaming remain native-owner inputs;
// a polling snapshot cannot certify this actual Render phase.
#include "pirate_render_island_preview_visibility_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace PirateRender
{
struct WorldIslandPreviewLiveCpu
{
    int islandIndex=-1;
    std::uint32_t islandSeed=0;
    std::uint64_t stableIslandId=0;
    std::array<float,3> position{};
    bool goldenwake=false,formal=false;
    // The original test uses resources.size(), NOT resourceCount.
    std::array<std::uint8_t,12> collected{};
};
struct WorldIslandPreviewFrameCpu
{
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    int loadedInteractionIslandIndex=-1;
    bool captured=false;
    // Whole actual catalog, including non-streamed and Goldenwake omissions.
    std::vector<WorldIslandPreviewLiveCpu> islands;
};
inline std::uint64_t WorldIslandPreviewFrameSignatureCpu(const WorldIslandPreviewFrameCpu& frame) noexcept
{
    if(!frame.captured || !frame.worldSeed || !frame.renderOwnerSerial || frame.islands.size()>4096 ||
        !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        frame.loadedInteractionIslandIndex < -1 ||
        (frame.loadedInteractionIslandIndex>=0 && std::size_t(frame.loadedInteractionIslandIndex)>=frame.islands.size()))return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto value) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);add(frame.loadedInteractionIslandIndex);
    add(std::uint64_t(frame.islands.size()));
    for(std::size_t ordinal=0;ordinal<frame.islands.size();++ordinal) {
        const auto& island=frame.islands[ordinal];
        if(island.islandIndex!=int(ordinal) || (island.formal && (!island.stableIslandId || island.goldenwake)) ||
            !std::all_of(island.position.begin(),island.position.end(),[](float value){return std::isfinite(value);}) ||
            std::any_of(island.collected.begin(),island.collected.end(),[](std::uint8_t bit){return bit>1;}))return 0;
        add(island.islandIndex);add(island.islandSeed);add(island.stableIslandId);
        for(float value:island.position)add(value);
        add(island.goldenwake);add(island.formal);for(auto bit:island.collected)add(bit);
    }
    return hash?hash:1;
}
} // namespace PirateRender
