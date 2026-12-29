#pragma once
#include "pirate_place_registry.h"

namespace PirateSave { bool IsTemporaryVoyage(); }
namespace PirateHarvest
{
// Separate from the already accepted pure A/B/C shape generator version.
constexpr uint32_t kWorldLayoutVersion=1;
struct Anchor { int gridX,gridZ;uint64_t id; };
// Authored semantic identities of existing named skeleton islands. Grid cells
// locate those anchors; IDs are assigned constants, never hashes of coordinates.
constexpr std::array<Anchor,4> kAnchors{{
    {-3,1,0x4d41504600000011ull}, // WESTWIND KEY
    {-5,-1,0x4d41504600000012ull}, // LANTERN REEF
    {-1,-5,0x4d41504600000013ull}, // MOONWAKE ISLE
    {-5,4,0x4d41504600000014ull}, // WHISPERING SHOAL
}};
struct Selection { size_t index;uint64_t id;float baseRadius;PirateExploration::Island layout; };
struct Catalog
{
    PiratePlaces::Registry places;
    std::vector<Selection> selected;
    uint32_t worldSeed=0;
    bool ready=false;
};
inline Catalog catalog;
inline uint64_t epoch=0;
inline bool GuideEnabled()
{
    wchar_t value[8]{};
    return GetEnvironmentVariableW(L"PIRATEDX_FORMAL_MAP_GUIDE",value,8)==1 && value[0]==L'1';
}
inline uint32_t RequestedNewWorldSeed(uint32_t fallback)
{
    wchar_t value[32]{};
    const DWORD count=GetEnvironmentVariableW(L"PIRATEDX_FORMAL_MAP_SEED",value,32);
    if(!count)return fallback;
    wchar_t* end=nullptr;
    const unsigned long parsed=std::wcstoul(value,&end,0);
    if(count>=32 || end==value || *end!=L'\0' || !parsed)throw std::runtime_error("Invalid formal world seed");
    return static_cast<uint32_t>(parsed);
}
inline int HerbItem()
{
    static const int index=[] {
        for(size_t n=0;n<kItems.size();++n)
            if(kItems[n].kind==ItemKind::TradeGood && std::string(kItems[n].name)=="HERB BUNDLE")return static_cast<int>(n);
        return -1;
    }();
    return index;
}
inline bool SamePosition(XMFLOAT3 a,PiratePlaces::Position b)
{ return std::abs(a.x-b.x)<=.01f && std::abs(a.y-b.y)<=.01f && std::abs(a.z-b.z)<=.01f; }
inline bool Bound(const Island& island)
{ return island.stableIslandId!=0 || island.placeGenerationVersion!=0; }
inline PirateProgression::PlaceId Place(const GameState& world,const Island& island,const IslandResourceNode& node)
{ return {world.worldSeed,island.placeGenerationVersion,island.stableIslandId,node.siteId}; }
inline bool Eligible(const GameState& world,const Island& island)
{
    if(island.kind!=IslandKind::Wild || island.boss || island.banditCamp ||
        island.prefabKind!=IslandPrefabKind::WildlifeAtoll || island.flavor!=WildIslandFlavor::Wildlife)return false;
    for(const auto& q:kSideQuestDefinitions)
        if(q.targetGridX==island.gridX && q.targetGridZ==island.gridZ)return false;
    for(const auto& q:world.questBoard.sideQuests)
        if(q.targetGridX==island.gridX && q.targetGridZ==island.gridZ)return false;
    return true;
}
inline float LegacyArea(Island reference,float radius)
{
    reference.stableIslandId=0;reference.placeGenerationVersion=0;reference.radius=radius;
    double area=0;
    for(int n=0;n<8192;++n)
    {
        const float r=SampleIslandCoastAtAngle(reference,(n+.5f)*XM_2PI/8192).waterlineRadius;
        area+=static_cast<double>(r)*r*XM_PI/8192;
    }
    return static_cast<float>(area);
}
inline std::vector<Selection> Plan(const GameState& world)
{
    std::vector<Selection> candidates,selected;
    for(const auto& anchor:kAnchors)
        for(size_t n=0;n<world.islands.size();++n)
        {
            const auto& island=world.islands[n];
            if(island.gridX!=anchor.gridX || island.gridZ!=anchor.gridZ || !Eligible(world,island))continue;
            const float base=Bound(island)?island.explorationBaseRadius:island.radius;
            if(!std::isfinite(base) || base<28.f || base>118.f)continue;
            candidates.push_back({n,anchor.id,base,{}});
        }
    std::sort(candidates.begin(),candidates.end(),[&](const Selection& a,const Selection& b) {
        const auto ra=PirateExploration::Mix(world.worldSeed^static_cast<uint32_t>(a.id));
        const auto rb=PirateExploration::Mix(world.worldSeed^static_cast<uint32_t>(b.id));
        return ra==rb?a.id<b.id:ra<rb;
    });
    for(auto candidate:candidates)
    {
        if(selected.size()==3)break;
        const auto& island=world.islands[candidate.index];
        candidate.layout=PirateExploration::Generate(island.seed,LegacyArea(island,candidate.baseRadius),
            static_cast<PirateExploration::Template>(selected.size()));
        bool clear=true;
        for(size_t other=0;other<world.islands.size();++other)
        {
            if(other==candidate.index)continue;
            const auto& neighbor=world.islands[other];
            float extent=(Bound(neighbor)?neighbor.explorationBaseRadius:neighbor.radius)*1.65f;
            for(const auto& accepted:selected)if(accepted.index==other)
                extent=PirateExploration::BoundsRadius(accepted.layout)*1.32f;
            // Preserve a conservative 50m sea corridor, including submerged skirts.
            const float required=PirateExploration::BoundsRadius(candidate.layout)*1.32f+extent+50.f;
            if(!std::isfinite(required) || Length2D(island.position,neighbor.position)<=required){clear=false;break;}
        }
        if(clear)selected.push_back(candidate);
    }
    return selected;
}
inline PiratePlaces::GeneratedIsland Describe(const Island& island,const Selection& selection)
{
    PiratePlaces::GeneratedIsland result;
    result.id=selection.id;result.proceduralSeed=island.seed;
    result.role=PiratePlaces::Role::None; // Shape B/C are not Facility/Stronghold gameplay roles.
    result.anchor={island.position.x,PirateExploration::Height(selection.layout,{0,0}),island.position.z};
    for(const auto& site:selection.layout.slots)
        result.sites.push_back({site.localId,{island.position.x+site.position.x,
            PirateExploration::Height(selection.layout,site.position),island.position.z+site.position.z}});
    return result;
}
// Cold-load validation is entirely against the heap candidate, before menus,
// live world or the live catalog change. Never generate resources here.
inline bool BuildCatalog(const GameState& world,Catalog& output)
{
    Catalog next;next.worldSeed=world.worldSeed;
    next.places.Reset(world.worldSeed,kWorldLayoutVersion,false);
    for(size_t n=0;n<world.islands.size();++n)
    {
        const auto& island=world.islands[n];
        if(!Bound(island))
        {
            if(island.explorationTemplate!=-1 || island.explorationBaseRadius!=0)return false;
            for(const auto& node:island.resources)if(node.siteId)return false;
            continue;
        }
        // The saved selection is authoritative. Do not re-rank the world on
        // load: visits, resource depletion and encounter state cannot select anew.
        const auto anchor=std::find_if(kAnchors.begin(),kAnchors.end(),[&](const Anchor& a) {
            return a.id==island.stableIslandId && a.gridX==island.gridX && a.gridZ==island.gridZ;
        });
        if(anchor==kAnchors.end() || !Eligible(world,island) ||
            !PiratePlaces::Finite({island.position.x,island.position.y,island.position.z}) ||
            std::abs(island.position.y)>.000001f ||
            island.placeGenerationVersion!=kWorldLayoutVersion ||
            island.explorationTemplate<0 || island.explorationTemplate>2 ||
            !std::isfinite(island.explorationBaseRadius) || island.explorationBaseRadius<28.f ||
            island.explorationBaseRadius>118.f || !std::isfinite(island.radius) ||
            island.resourceCount!=1 || HerbItem()<0 || next.selected.size()>=3)return false;
        for(const auto& previous:next.selected)
            if(previous.id==island.stableIslandId || static_cast<int>(previous.layout.theme)==island.explorationTemplate)return false;
        Selection restored{n,island.stableIslandId,island.explorationBaseRadius,
            PirateExploration::Generate(island.seed,LegacyArea(island,island.explorationBaseRadius),
                static_cast<PirateExploration::Template>(island.explorationTemplate))};
        if(std::abs(island.radius-PirateExploration::BoundsRadius(restored.layout))>.01f)return false;
        next.selected.push_back(restored);
        const auto* selected=&next.selected.back();
        const auto generated=Describe(island,*selected);
        if(next.places.Register(generated)!=PiratePlaces::RegisterStatus::Registered)return false;
        const auto& node=island.resources[0];
        const auto site=next.places.Resolve({world.worldSeed,kWorldLayoutVersion,selected->id,8});
        if(node.siteId!=8 || node.itemIndex!=HerbItem() || node.charges!=DefaultItemCharges(HerbItem()) ||
            !site.target || !SamePosition(node.position,site.target->world))return false;
        for(size_t r=1;r<island.resources.size();++r)if(island.resources[r].siteId)return false;
    }
    next.ready=true;output=std::move(next);return true;
}
inline void RestoreLayouts(GameState& world,const Catalog& next)
{ for(const auto& s:next.selected)world.islands[s.index].explorationLayout=s.layout; }
inline void Publish(Catalog&& next)
{
    catalog=std::move(next);++epoch;
    WriteRuntimeDiagnostic("formal-islands", "worldSeed="+std::to_string(catalog.worldSeed)+
        " count="+std::to_string(catalog.selected.size())+" saveVersion=59");
    for(const auto& selection:catalog.selected)
    {
        const auto& island=g_game.islands[selection.index];
        const auto landing=catalog.places.Resolve({g_game.worldSeed,kWorldLayoutVersion,selection.id,1});
        std::ostringstream detail;
        detail<<IslandDisplayName(island)<<" id="<<selection.id<<" template="<<char('A'+island.explorationTemplate)
            <<" grid="<<island.gridX<<','<<island.gridZ<<" anchor="<<island.position.x<<','<<island.position.z;
        if(landing.target)detail<<" landing="<<landing.target->world.x<<','<<landing.target->world.y<<','<<landing.target->world.z;
        detail<<" herbSite=8 collected="<<island.resources[0].collected;
        WriteRuntimeDiagnostic("formal-island",detail.str());
    }
}
inline void Reset() { catalog={};++epoch; }
// Only called at the end of actual new-world generation, after quest targets.
inline void InitializeGeneratedWorld()
{
    const auto selected=Plan(g_game);
    for(const auto& selection:selected)
    {
        auto& island=g_game.islands[selection.index];
        island.stableIslandId=selection.id;island.placeGenerationVersion=kWorldLayoutVersion;
        island.explorationTemplate=static_cast<int>(selection.layout.theme);
        island.explorationBaseRadius=selection.baseRadius;island.explorationLayout=selection.layout;
        island.radius=PirateExploration::BoundsRadius(selection.layout);
        const auto generated=Describe(island,selection);
        const auto site=std::find_if(generated.sites.begin(),generated.sites.end(),
            [](const PiratePlaces::Site& s){return s.id==8;});
        if(site==generated.sites.end() || HerbItem()<0)throw std::runtime_error("Missing formal herb source");
        island.resources={};island.resourceCount=1;
        auto& node=island.resources[0];node.siteId=8;
        node.position={site->world.x,site->world.y,site->world.z};
        node.itemIndex=HerbItem();node.charges=DefaultItemCharges(node.itemIndex);node.collected=false;
    }
    Catalog next;
    if(!BuildCatalog(g_game,next))throw std::runtime_error("Invalid generated exploration world");
    Publish(std::move(next));
}

inline bool IsBoundPickup(const ScenePickup& pickup)
{
    if(pickup.resourcePlace.island || pickup.resourceEpoch)return true;
    return pickup.sourceIslandIndex>=0 && pickup.sourceIslandIndex<static_cast<int>(g_game.islands.size()) &&
        Bound(g_game.islands[static_cast<size_t>(pickup.sourceIslandIndex)]);
}
inline bool Project(const Island& island,const IslandResourceNode& node,ScenePickup& pickup)
{
    if(!Bound(island))return node.siteId==0;
    if(!catalog.ready || catalog.worldSeed!=g_game.worldSeed || !node.siteId || node.collected)return false;
    const auto resolved=catalog.places.Resolve(Place(g_game,island,node));
    if(!resolved.target || resolved.target->temporarySession || !resolved.target->exactSite ||
        resolved.target->proceduralSeed!=island.seed || !SamePosition(node.position,resolved.target->world) ||
        node.itemIndex!=HerbItem() || node.charges!=DefaultItemCharges(node.itemIndex))return false;
    pickup.resourcePlace=resolved.target->place;pickup.resourceEpoch=epoch;
    return true;
}
inline bool CanCollect(const ScenePickup& pickup)
{
    if(!IsBoundPickup(pickup))return true;
    if(PirateSave::IsTemporaryVoyage() || !IsWorldIslandWalk() || IsShipBattleActive() ||
        g_game.flow!=GameFlow::Playing || g_game.playerHealth<=0 || pickup.collected || pickup.pickupLockTimer>0 ||
        pickup.sourceIslandIndex!=g_game.activeWorldIslandIndex || pickup.sourceResourceIndex<0 ||
        pickup.kind!=PickupKind::Item || pickup.affixes || pickup.resourceEpoch!=epoch)return false;
    const Island& island=g_game.islands[static_cast<size_t>(pickup.sourceIslandIndex)];
    if(pickup.sourceResourceIndex>=island.resourceCount || pickup.sourceResourceIndex>=static_cast<int>(island.resources.size()))return false;
    const auto& node=island.resources[static_cast<size_t>(pickup.sourceResourceIndex)];
    ScenePickup projection;
    if(!Bound(island) || !Project(island,node,projection) || !(projection.resourcePlace==pickup.resourcePlace) ||
        pickup.itemIndex!=node.itemIndex || pickup.charges!=node.charges ||
        !SamePosition(pickup.position,{node.position.x,node.position.y,node.position.z}))return false;
    return Length2D(g_game.captainPosition,node.position)<=2.f && std::abs(g_game.captainPosition.y-node.position.y)<=2.f;
}
}
