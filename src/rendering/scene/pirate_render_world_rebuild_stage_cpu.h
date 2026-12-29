#pragma once

// Actual native Render's Islands -> PrepareInteractions -> TownNotices CPU
// boundary. Residency is supplied by the native asset owners, never inferred
// here. This receipt does not certify shoreline draws or the full CSM stage.
#include "pirate_render_world_island_preview_cpu.h"
#include "pirate_render_world_island_interaction_original_cpu.h"
#include "rendering/town/lighting/pirate_town_shadow_selection_policy_cpu.h"
#include <memory>

namespace PirateRender
{
inline int WorldMapRebuildInteractionRequestCpu(int automaticIsland,int loadedIsland,
    std::size_t islandCount,bool islandWalk) noexcept
{
    if(automaticIsland>=0 && std::size_t(automaticIsland)<islandCount && loadedIsland!=automaticIsland)
        return automaticIsland;
    if(automaticIsland<0 && !islandWalk && loadedIsland>=0)return -1;
    return -2; // Original NO CALL, distinct from Prepare(-1).
}
struct WorldIslandRebuildDecisionCpu
{
    int islandIndex=-1;
    std::uint32_t islandSeed=0;
    std::uint64_t stableIslandId=0,assetLifecycleEpoch=0,sourceTicket=0,authoredSourceTicket=0;
    std::array<float,3> position{};
    bool goldenwake=false,currentDecisionCaptured=false,assetsBuilt=false,streamed=false;
};
struct WorldIslandRebuildStageFrameCpu
{
    std::uint32_t worldSeed=0;
    std::uint64_t sceneGeneration=0,renderOwnerSerial=0,characterSceneEpoch=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    std::vector<WorldIslandRebuildDecisionCpu> islands;
    std::shared_ptr<const WorldIslandPreviewFrameCpu> preInteractionPreviews;
    std::shared_ptr<const WorldIslandInteractionOriginalFrameCpu> postInteractionOriginals;
    int automaticIslandIndex=-1,loadedIslandIndexBefore=-1,loadedIslandIndexAfter=-1;
    int prepareRequest=-2;
    bool islandWalk=false,navalActorsOwned=false,temporaryPreviewEnded=false,captured=false;
    // Captured at the actual Render boundary from gameplay, not inferred from
    // renderer/diagnostic settings or a count of visible objects.
    bool csmPolicyCaptured=false,playingWorldMap=false,townVisualLabEnabled=false,firstPerson=false;
    TownShadowSelectionPolicyCpu::FrameInputs csmLayerPolicy;
};
inline std::uint64_t WorldIslandRebuildStageSignatureCpu(const WorldIslandRebuildStageFrameCpu& frame) noexcept
{
    const auto pre=frame.preInteractionPreviews ? WorldIslandPreviewFrameSignatureCpu(*frame.preInteractionPreviews) : 0;
    const auto post=frame.postInteractionOriginals ? WorldIslandInteractionOriginalFrameSignatureCpu(*frame.postInteractionOriginals) : 0;
    const auto selection=TownShadowSelectionPolicyCpu::Signature(frame.csmLayerPolicy,frame.islands.size());
    if(!frame.captured || !frame.csmPolicyCaptured || !frame.playingWorldMap ||
        !pre || !post || !selection || !frame.sceneGeneration || !frame.worldSeed || !frame.renderOwnerSerial ||
        !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        frame.islands.empty() || frame.islands.size()>4096 || frame.islands.size()!=frame.preInteractionPreviews->islands.size() ||
        frame.preInteractionPreviews->worldSeed!=frame.worldSeed ||
        frame.preInteractionPreviews->characterSceneEpoch!=frame.characterSceneEpoch ||
        frame.preInteractionPreviews->renderOwnerSerial!=frame.renderOwnerSerial ||
        frame.preInteractionPreviews->simulationTimeSeconds!=frame.simulationTimeSeconds ||
        frame.preInteractionPreviews->gameClockSeconds!=frame.gameClockSeconds ||
        frame.preInteractionPreviews->loadedInteractionIslandIndex!=frame.loadedIslandIndexBefore ||
        frame.postInteractionOriginals->worldSeed!=frame.worldSeed ||
        frame.postInteractionOriginals->sceneGeneration!=frame.sceneGeneration ||
        frame.postInteractionOriginals->renderOwnerSerial!=frame.renderOwnerSerial ||
        frame.postInteractionOriginals->characterSceneEpoch!=frame.characterSceneEpoch ||
        frame.postInteractionOriginals->simulationTimeSeconds!=frame.simulationTimeSeconds ||
        frame.postInteractionOriginals->gameClockSeconds!=frame.gameClockSeconds ||
        frame.postInteractionOriginals->loadedIslandIndex!=frame.loadedIslandIndexAfter ||
        frame.postInteractionOriginals->islands.size()!=frame.islands.size() ||
        frame.loadedIslandIndexAfter < -1 ||
        (frame.loadedIslandIndexAfter>=0 && std::size_t(frame.loadedIslandIndexAfter)>=frame.islands.size()) ||
        frame.prepareRequest!=WorldMapRebuildInteractionRequestCpu(frame.automaticIslandIndex,
            frame.loadedIslandIndexBefore,frame.islands.size(),frame.islandWalk))return 0;
    if(frame.prepareRequest==-2 || frame.navalActorsOwned) {
        if(frame.loadedIslandIndexAfter!=frame.loadedIslandIndexBefore)return 0;
    } else if(frame.loadedIslandIndexAfter!=frame.prepareRequest)return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto value) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
        for(std::size_t i=0;i<sizeof(value);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    add(frame.worldSeed);add(frame.sceneGeneration);add(frame.renderOwnerSerial);add(frame.characterSceneEpoch);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);add(pre);add(post);
    add(frame.automaticIslandIndex);add(frame.loadedIslandIndexBefore);add(frame.loadedIslandIndexAfter);
    add(frame.prepareRequest);add(frame.islandWalk);add(frame.navalActorsOwned);add(frame.temporaryPreviewEnded);
    add(frame.csmPolicyCaptured);add(frame.playingWorldMap);add(frame.townVisualLabEnabled);add(frame.firstPerson);
    add(selection);
    add(std::uint64_t(frame.islands.size()));
    for(std::size_t ordinal=0;ordinal<frame.islands.size();++ordinal) {
        const auto& row=frame.islands[ordinal];const auto& live=frame.preInteractionPreviews->islands[ordinal];
        const auto& after=frame.postInteractionOriginals->islands[ordinal].identity;
        if(row.islandIndex!=int(ordinal) || row.islandSeed!=live.islandSeed || row.stableIslandId!=live.stableIslandId ||
            after.islandIndex!=row.islandIndex || after.islandSeed!=row.islandSeed ||
            after.stableIslandId!=row.stableIslandId || after.position!=row.position ||
            row.position!=live.position || row.goldenwake!=live.goldenwake ||
            (row.currentDecisionCaptured!=bool(row.sourceTicket)) ||
            (row.assetsBuilt && (!row.currentDecisionCaptured || !row.assetLifecycleEpoch)) ||
            (row.streamed && !row.assetsBuilt))return 0;
        add(row.islandIndex);add(row.islandSeed);add(row.stableIslandId);add(row.assetLifecycleEpoch);
        add(row.sourceTicket);add(row.authoredSourceTicket);for(float value:row.position)add(value);
        add(row.goldenwake);add(row.currentDecisionCaptured);add(row.assetsBuilt);add(row.streamed);
    }
    return hash?hash:1;
}
} // namespace PirateRender
