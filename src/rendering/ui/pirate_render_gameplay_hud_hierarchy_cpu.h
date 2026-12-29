#pragma once
#include <cmath>
#include <cstddef>
#include <vector>
#include <cstdint>
#include <stdexcept>
namespace PirateRender
{
// Only the original DrawHud early-return owner and its already migrated
// branches. Gameplay does NOT mean that every HUD/menu/pass is migrated.
enum class OriginalHudEarlyOwnerCpu : std::uint8_t
{
    Gameplay,Cabin,TownWorldLightLab,GoldenwakeWalkLab,TownVisualLab,
    GameFlow,Narrative,QuestBoard,Shop,Loot,Save,Inventory,Pause,NavalHidden
};
enum class OriginalHudWorldModeCpu : std::uint8_t { ShipSteering,DeckWalk,IslandWalk,Swimming };
template<class GameFunctions>
inline OriginalHudEarlyOwnerCpu ProduceOriginalHudEarlyOwnerCpu(const GameFunctions& game)
{
    using GameFlow=typename GameFunctions::FlowType;
    const auto& state=game.CurrentState();
    if(game.CabinOpen())return OriginalHudEarlyOwnerCpu::Cabin;
    if(game.TownWorldLightLabEnabled())return OriginalHudEarlyOwnerCpu::TownWorldLightLab;
    if(game.GoldenwakeWalkLabEnabled())return OriginalHudEarlyOwnerCpu::GoldenwakeWalkLab;
    if(game.TownVisualLabEnabled())return OriginalHudEarlyOwnerCpu::TownVisualLab;
    if(state.flow!=GameFlow::Playing)return OriginalHudEarlyOwnerCpu::GameFlow;
    if(state.narrative.open)return OriginalHudEarlyOwnerCpu::Narrative;
    if(state.questBoard.open)return OriginalHudEarlyOwnerCpu::QuestBoard;
    if(state.shopOpen)return OriginalHudEarlyOwnerCpu::Shop;
    if(state.lootContainerOpen)return OriginalHudEarlyOwnerCpu::Loot;
    if(state.saveMenuOpen)return OriginalHudEarlyOwnerCpu::Save;
    if(state.inventoryOpen)return OriginalHudEarlyOwnerCpu::Inventory;
    if(state.pauseMenuOpen)return OriginalHudEarlyOwnerCpu::Pause;
    if(game.IsNavalHudHidden())return OriginalHudEarlyOwnerCpu::NavalHidden;
    return OriginalHudEarlyOwnerCpu::Gameplay;
}
struct OriginalHudHierarchyFrameCpu
{
    bool captured=false,originalWalkMode=false,originalIslandFootprint=false;
    OriginalHudEarlyOwnerCpu earlyOwner=OriginalHudEarlyOwnerCpu::Gameplay;
    OriginalHudWorldModeCpu mode=OriginalHudWorldModeCpu::ShipSteering;
    std::uint32_t worldSeed=0,width=0,height=0;
    std::uint64_t characterSceneEpoch=0,collisionVersion=0;
    std::uint64_t islandAppliedSceneGeneration=0,islandAppliedTicket=0,islandAppliedSignature=0,islandAppliedAuthoredTicket=0;
    int activeIslandIndex=-1,landedIslandIndex=-1,loadedIslandIndex=-1,collisionIslandIndex=-1;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1,debugPanelScroll=0;
    int language=0,typography=0;
    bool debugHudScrollActive=false,debugHudLargeUi=false;
    bool PassiveReached() const { return earlyOwner==OriginalHudEarlyOwnerCpu::Gameplay; }
    bool WalkReached() const { return PassiveReached()&&originalWalkMode; }
    bool SailingWarningsReached() const { return PassiveReached()&&mode==OriginalHudWorldModeCpu::ShipSteering; }
};
inline std::uint64_t OriginalHudHierarchySignatureCpu(const OriginalHudHierarchyFrameCpu& source)
{
    if(!source.captured||!source.worldSeed||!source.width||!source.height||!source.collisionVersion||
        static_cast<unsigned>(source.mode)>3||static_cast<unsigned>(source.earlyOwner)>13||
        !std::isfinite(source.simulationTime)||!std::isfinite(source.daylightTime)||
        !std::isfinite(source.textScale)||source.textScale<=0||
        !std::isfinite(source.typographyScale)||source.typographyScale<=0||!std::isfinite(source.debugPanelScroll)||
        source.language<0||source.language>2||source.typography<0||source.typography>3||
        source.originalWalkMode!=(source.mode!=OriginalHudWorldModeCpu::ShipSteering)||
        source.originalIslandFootprint!=(source.mode==OriginalHudWorldModeCpu::IslandWalk))
        throw std::runtime_error("Original HUD hierarchy lost its actual supported world mode/source.");
    std::uint64_t hash=14695981039346656037ull;
    const auto value=[&](const auto& item) {
        const auto* bytes=reinterpret_cast<const unsigned char*>(&item);
        for(std::size_t i=0;i<sizeof(item);++i){hash^=bytes[i];hash*=1099511628211ull;}
    };
    value(source.captured);value(source.originalWalkMode);value(source.originalIslandFootprint);
    value(source.earlyOwner);value(source.mode);value(source.worldSeed);value(source.width);value(source.height);
    value(source.characterSceneEpoch);value(source.collisionVersion);
    value(source.islandAppliedSceneGeneration);value(source.islandAppliedTicket);value(source.islandAppliedSignature);
    value(source.islandAppliedAuthoredTicket);value(source.activeIslandIndex);value(source.landedIslandIndex);
    value(source.loadedIslandIndex);value(source.collisionIslandIndex);
    value(source.simulationTime);value(source.daylightTime);value(source.textScale);value(source.typographyScale);
    value(source.language);value(source.typography);value(source.debugHudScrollActive);
    value(source.debugHudLargeUi);value(source.debugPanelScroll);
    return hash?hash:1;
}
}
