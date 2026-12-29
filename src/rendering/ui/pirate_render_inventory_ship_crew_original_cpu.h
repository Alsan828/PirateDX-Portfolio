#pragma once
#include "pirate_render_inventory_pages_original_cpu.h"
namespace PirateRender
{
template<class Game>
auto InventoryShipClassLabel(const Game& game,int) -> decltype(game.InventoryShipClassLabel())
{ return game.InventoryShipClassLabel(); }
template<class Game>
const char* InventoryShipClassLabel(const Game&,long){return "ADVENTURER";}
// Literal full Ship/Crew original branches. This is not a reduced roster or
// drawing-derived readiness; native input separately admits real parent owners.
template<class DrawSink>
inline void ProduceOriginalInventoryMenuButtonCpu(DrawSink& draw,float left,float top,float width,float height,const char* label,bool active=false,int iconIndex=-1)
{
    const bool hovered = draw.HudPointerOver(left, top, width, height);
    const bool pressed = hovered && draw.LeftHeld();
    PirateUi::FolioButtonFace(draw,left,top,width,height,active,hovered,pressed,OriginalInventoryPaletteCpu::Panel);
    const bool hasIcon = iconIndex >= 0 && draw.HasMenuArtwork();
    const float iconSize = hasIcon ? std::min(height * 0.48f, 0.032f) : 0.0f;
    const float iconSpace = hasIcon ? draw.HudXFromY(iconSize + 0.014f) : 0.0f;
    const float textSize = draw.FitHudTextPixelSize(label, width - draw.HudXFromY(0.030f) - iconSpace, height - 0.018f, 0.0023f, 0.00115f);
    const float textWidth = draw.HudTextWidth(label, textSize);
    const float groupWidth = iconSpace + textWidth;
    const float groupLeft = left + (width>.12f?draw.HudXFromY(.020f):std::max(draw.HudXFromY(.012f),(width-groupWidth)*.5f));
    if (hasIcon)
    {
        draw.DrawMenuAtlasIcon(iconIndex, groupLeft + draw.HudXFromY(iconSize * 0.5f), top + height * 0.5f, iconSize);
    }
    draw.DrawHudText(groupLeft+iconSpace,top+(height-textSize*11.8f)*.5f,label,textSize,
        active||hovered?OriginalInventoryPaletteCpu::Gold:OriginalInventoryPaletteCpu::Reload);

}
template<class DrawSink>
inline void ProduceOriginalInventoryStatLineCpu(DrawSink& draw,float left,float top,const char* label,int value,const char* effect)
{
    char text[96]{};
    std::snprintf(text, sizeof(text), "%s %d %s", label, value, effect);
    draw.DrawHudText(left, top, text, 0.0020f, OriginalInventoryPaletteCpu::Reload);

}
template<class Draw,class Bounds>
auto DrawInventoryDeckProfile(Draw& draw,const Bounds& deck,const PirateUi::Rect& plan,int)
    -> decltype(draw.InventoryDeckSilhouette(deck,plan),void())
{ draw.InventoryDeckSilhouette(deck,plan); }
template<class Draw,class Bounds>
void DrawInventoryDeckProfile(Draw& draw,const Bounds&,const PirateUi::Rect& plan,long)
{ draw.DrawHudQuad(OriginalInventoryPaletteCpu::Raised,plan.x,plan.y,plan.w,plan.h); }

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalInventoryShipCrewPagesCpu(const GameFunctions& game,DrawSink& draw,bool showVoyageGuidance=true)
{
    using namespace DirectX;
    using ShipPhysicsCache=typename GameFunctions::ShipPhysicsCacheType;
    using FirstContractPhase=typename GameFunctions::FirstContractPhaseType;
    using CrewMember=typename GameFunctions::CrewMemberType;
    using SkillKind=typename GameFunctions::SkillKindType;
    using ShipLayout=typename GameFunctions::ShipLayoutType;
    using ShipAreaBounds=typename GameFunctions::ShipAreaBoundsType;
    using ShipStation=typename GameFunctions::ShipStationType;
    using ShipArea=typename GameFunctions::ShipAreaType;
    using ShipStationKind=typename GameFunctions::ShipStationKindType;
    using Equipment=typename GameFunctions::EquipmentType;
    using FootUnit=typename GameFunctions::FootUnitType;
    using UnitTeam=typename GameFunctions::UnitTeamType;
    using CrewCombatLifeState=typename GameFunctions::CrewCombatLifeStateType;
    using ItemDef=typename GameFunctions::ItemDefType;
    using ItemKind=typename GameFunctions::ItemKindType;
    using GameLanguage=typename GameFunctions::GameLanguageType;
    const auto& state=game.CurrentState();
    if(!state.inventoryOpen)return;
    if(state.inventoryTab!=GameFunctions::kInventoryTabShip&&state.inventoryTab!=GameFunctions::kInventoryTabCrew&&state.inventoryTab!=GameFunctions::kInventoryTabChart) {
        ProduceOriginalInventorySupportedPagesCpu(game,draw);return;
    }
    if(state.storageChestOpen)throw std::runtime_error("Storage cannot masquerade as a Ship/Crew page.");
    if (!state.inventoryOpen)
    {
        return;
    }

    // Inventory is a reading-heavy screen. Keep its typography larger without
    // inflating the combat HUD or editor diagnostics.

    DrawInventoryRegister(game,draw);
    char line[128]{};
    wchar_t localizedLine[384]{};
    const bool emptyRoster=state.inventoryTab==GameFunctions::kInventoryTabCrew && game.ActiveCrewCount()==0;

    if(state.inventoryTab==GameFunctions::kInventoryTabChart)
    {
        if (showVoyageGuidance)
        {
            const char* trackedTaskTitle = state.firstContract.phase == FirstContractPhase::Offered
                ? "NEW ARRIVAL"
                : "FIRST CONTRACT";
            draw.DrawHudText(0.118f, 0.218f, trackedTaskTitle, 0.00108f, OriginalInventoryPaletteCpu::Gold);
            draw.DrawHudText(0.286f, 0.220f, "TASK DESTINATION", 0.00086f, OriginalInventoryPaletteCpu::Reload);
            draw.DrawSmallMenuButton(
                GameFunctions::kTaskDestinationToggleLeft,
                GameFunctions::kTaskDestinationToggleTop,
                GameFunctions::kTaskDestinationToggleWidth,
                GameFunctions::kTaskDestinationToggleHeight,
                state.firstContract.destinationHintEnabled ? "DESTINATION ON" : "DESTINATION OFF",
                state.firstContract.destinationHintEnabled);
        }
        draw.DrawWorldMapOverlayInLayout(game.ChartLayout(), false);
        }
    else if (state.inventoryTab == GameFunctions::kInventoryTabShip)
    {
        const ShipPhysicsCache& shipPhysics = game.EnsureShipPhysicsCache();
        const float hullRatio = Clamp01(static_cast<float>(state.ship.hull) / static_cast<float>(std::max(1, game.MaxHull())));
        const float riggingRatio = Clamp01(state.playerRigging / std::max(1.0f, state.playerMaxRigging));
        const int bestSailorIndex = game.BestAboardSailorIndex();
        const int bestSailorSkill = bestSailorIndex >= 0
            ? game.CrewSkillLevel(state.crewMembers[static_cast<size_t>(bestSailorIndex)], SkillKind::Sailor)
            : 0;
        const int travelBonusPercent = static_cast<int>((game.SailorTravelMultiplier() - 1.0f) * 100.0f + 0.5f);

        using P=OriginalInventoryPaletteCpu;
        const char* hullClass=InventoryShipClassLabel(game,0);
        const bool warship=std::strcmp(hullClass,"WARSHIP (38 GUNS)")==0;
        const float artHeight=std::min(.280f,.260f/draw.HudXFromY(1.5f));
        const float artWidth=draw.HudXFromY(artHeight*1.5f);
        if(!PirateUi::HandbookPainting(draw,warship?3:0,.048f+(.260f-artWidth)*.5f,.207f,artWidth,artHeight,0))
            DrawInventoryToken(draw,2,.178f,.347f,.158f,0);

        const float x=.323f,right=.530f;
        const auto word=[&](const char* key){return game.ThemedHudWideText(key);};
        const auto write=[&](float y,float size,P color){
            DrawInventoryWideWithin(draw,x,y,right-x,localizedLine,size,color);
        };
        const std::wstring className=word(hullClass);
        DrawInventoryWideWithin(draw,x,.226f,right-x,className.c_str(),.00248f,P::Gold);
        std::swprintf(localizedLine,std::size(localizedLine),L"%ls %d/%d",word("HULL").c_str(),state.ship.hull,game.MaxHull());
        DrawInventoryWideWithin(draw,x,.273f,.095f,localizedLine,.00165f,hullRatio<.35f?P::Enemy:P::Reload);
        std::swprintf(localizedLine,std::size(localizedLine),L"%ls %d%%",word("RIGGING").c_str(),int(riggingRatio*100.f+.5f));
        DrawInventoryWideWithin(draw,.433f,.273f,.097f,localizedLine,.00165f,riggingRatio<.35f?P::Enemy:P::Reload);
        draw.DrawHudProgressBar(P::GridDisabled,hullRatio<.35f?P::Enemy:P::Hull,x,.301f,.095f,.0065f,hullRatio);
        draw.DrawHudProgressBar(P::GridDisabled,riggingRatio<.35f?P::Enemy:P::Crew,.433f,.301f,.097f,.0065f,riggingRatio);

        std::swprintf(localizedLine,std::size(localizedLine),L"%ls %.1f   %ls +%d%%",word("SPEED").c_str(),game.ShipVelocityMagnitude(),word("SAILOR").c_str(),travelBonusPercent);
        write(.319f,.00162f,travelBonusPercent>0?P::Crew:P::Reload);
        if(bestSailorIndex>=0){
            const CrewMember& sailor=state.crewMembers[static_cast<size_t>(bestSailorIndex)];
            const std::wstring name=word(sailor.name[0]?sailor.name:"MATE");
            std::swprintf(localizedLine,std::size(localizedLine),L"%ls  %ls  %ls %d",word("BEST SAILOR").c_str(),name.c_str(),word("SKILL").c_str(),bestSailorSkill);
        }else{
            std::swprintf(localizedLine,std::size(localizedLine),L"%ls  %ls  %ls",word("BEST SAILOR").c_str(),word("NONE").c_str(),word("STANDARD SPEED").c_str());
        }
        write(.349f,.00162f,bestSailorIndex>=0?P::Gold:P::Reload);
        std::swprintf(localizedLine,std::size(localizedLine),L"%ls %d/%.0f   %ls %d",word("CARGO").c_str(),game.InventoryTradeGoodCount(),game.ShipCargoCapacity(),word("GUNS").c_str(),game.MountedCannonCount());
        write(.379f,.00160f,P::Reload);
        std::swprintf(localizedLine,std::size(localizedLine),L"%ls %d   %ls %d",word("FOOD").c_str(),state.ship.food,word("FUEL").c_str(),state.ship.fuel);
        write(.409f,.00160f,P::Reload);
        std::swprintf(localizedLine,std::size(localizedLine),L"%ls %.0f%%   %ls %.0f%%   %ls",word("FLOAT").c_str(),shipPhysics.floatRatio*100.f,word("STABILITY").c_str(),shipPhysics.stability*100.f,word(game.ShipPhysicsWarningText()).c_str());
        write(.439f,.00157f,std::strcmp(game.ShipPhysicsWarningText(),"BALANCED")==0?P::Crew:P::Enemy);

        draw.DrawHudText(.070f,.491f,"DECK OVERVIEW",.00230f,P::Reload);
        const ShipLayout shipLayout = game.CurrentShipLayout();
        const ShipAreaBounds deck = shipLayout.deck;
        const auto plan=PirateUi::DeckPlanRect(deck,draw.HudXFromY(1.f));
        const bool overPlan=PirateUi::LedgerControlOver(draw,plan.x,plan.y,plan.w,plan.h);
        DrawInventoryDeckProfile(draw,deck,plan,0);
        const float deckSpanX=std::max(.01f,deck.maxX-deck.minX);
        const float deckSpanZ=std::max(.01f,deck.maxZ-deck.minZ);
        const auto deckMarkerPoint=[&](const XMFLOAT3& p){
            return XMFLOAT2{plan.x+(p.z-deck.minZ)/deckSpanZ*plan.w,plan.y+(p.x-deck.minX)/deckSpanX*plan.h};
        };
        const auto dot=[&](const XMFLOAT2& p,float r,P color){
            const float rx=draw.HudXFromY(r);
            draw.DrawHudQuad(P::Dark,p.x-rx,p.y-r,rx*2.f,r*2.f);
            draw.DrawHudQuad(color,p.x-rx*.60f,p.y-r*.60f,rx*1.2f,r*1.2f);
        };
        for (const ShipStation& station : state.shipStations)
        {
            if (station.area != ShipArea::Deck || !game.IsShipStationAvailableForCurrentHull(station))
            {
                continue;
            }
            const XMFLOAT2 marker = deckMarkerPoint(station.position);
            const auto markerMesh = station.kind == ShipStationKind::Cannon
                ? OriginalInventoryPaletteCpu::Gold
                : (station.kind == ShipStationKind::RepairCrate ? OriginalInventoryPaletteCpu::Hull : OriginalInventoryPaletteCpu::Reload);
            dot(marker,.006f,markerMesh);
        }
        const int shipCrewCount = game.ActiveCrewCount();
        for (int i = 0; i < shipCrewCount; ++i)
        {
            const CrewMember& member = state.crewMembers[static_cast<size_t>(i)];
            if (!member.aboardShip || member.returningToShip)
            {
                continue;
            }
            const XMFLOAT2 marker = deckMarkerPoint(state.deckCrewPositions[static_cast<size_t>(i)]);
            if(plan.Contains(marker.x,marker.y))
                dot(marker,i==state.crewSelection?.006f:.0038f,i==state.crewSelection?P::Gold:P::Crew);
        }
        for(int i=0;i<GameFunctions::kHullDamageSpotCount;++i){
            const auto local=game.HullDamageSpotLocal(i);
            const auto marker=deckMarkerPoint(local);
            const float tag=.031f, tagW=draw.HudXFromY(tag);
            const bool breach=state.shipBreaches[i];
            PirateUi::FolioRound(draw,breach?P::Enemy:P::Dark,marker.x-tagW*.5f,marker.y-tag*.5f,tagW,tag,tag*.48f);
            std::snprintf(line,sizeof(line),"%d",i+1);
            draw.DrawHudText(marker.x-draw.HudTextWidth(line,.00185f)*.5f,marker.y-.010f,line,.00185f,breach?P::Reload:P::Gold);
        }
        if (state.shipBuildSelected)
        {
            const XMFLOAT2 marker=deckMarkerPoint(state.shipBuildPosition);
            const float width=0.58f/deckSpanZ*plan.w;
            const float height=0.76f/deckSpanX*plan.h;
            draw.DrawHudFrame(OriginalInventoryPaletteCpu::Dark,game.ShipBuildSelectionValid()?OriginalInventoryPaletteCpu::Crew:OriginalInventoryPaletteCpu::Enemy,
                marker.x-width*0.5f,marker.y-height*0.5f,width,height,0.002f);
        }
        const bool valid=state.shipBuildSelected && game.ShipBuildSelectionValid();
        draw.DrawHudText(.124f,.741f,state.shipBuildSelected?(valid?"CHEST POSITION READY":"POSITION UNAVAILABLE"):
            "CLICK DECK MAP TO SELECT A LOCATION",.00203f,state.shipBuildSelected&&!valid?P::Enemy:(overPlan||valid?P::Gold:P::Crew));
        draw.DrawHudText(.124f,.768f,"NUMBERS: REPAIR ACCESS   WHITE: CHEST",.00162f,P::Reload);
        const char* diagnostic=game.ShipPhysicsDiagnosticText();
        const float diagnosticSize=draw.FitHudTextPixelSize(diagnostic,.375f,.023f,.00165f,.00088f);
        draw.DrawHudText(.124f,.795f,diagnostic,diagnosticSize,P::BrassDim);
        draw.DrawHudQuad(P::BrassDim,.542f,.227f,draw.HudXFromY(.0023f),.558f,.58f);

        draw.DrawHudText(0.568f,0.239f,"SHIP MAINTENANCE",0.00248f,OriginalInventoryPaletteCpu::Gold);
        draw.DrawUnicodeHudLineCached(0.568f,0.280f,game.FormatThemedHudWideText("SUPPLIES %d   CHESTS %d / %d",
            state.shipMaterials,game.CountShipStations(ShipStationKind::StorageChest),GameFunctions::kShipBuildingLimit).c_str(),.00154f,OriginalInventoryPaletteCpu::Reload);
        draw.DrawUnicodeHudLineCached(0.568f,0.314f,game.FormatThemedHudWideText("BREACHES %d   SPEED -%d%%",
            game.ActiveHullDamageSpotCount(),static_cast<int>((1.0f-game.ShipBreachSpeedScale())*100.0f+0.5f)).c_str(),
            .00154f,game.ActiveHullDamageSpotCount()?OriginalInventoryPaletteCpu::Enemy:OriginalInventoryPaletteCpu::Crew);
        draw.DrawUnicodeHudLineCached(0.568f,0.344f,game.FormatThemedHudWideText("LEAK %.1f HULL / MIN",
            game.ShipBreachLeakRate()*60.0f).c_str(),.00154f,OriginalInventoryPaletteCpu::Reload);
        for (int i=0;i<GameFunctions::kHullDamageSpotCount;++i)
        {
            const float y=.388f+i*.036f;
            draw.DrawUnicodeHudLineCached(.568f,y,game.FormatThemedHudWideText("%d %ls  %ls",i+1,
                game.ThemedHudWideText(i>=2?"BOTTOM":"DECK").c_str(),
                game.ThemedHudWideText(state.shipBreaches[i]?"BREACHED":"SEALED").c_str()).c_str(),
                .00169f,state.shipBreaches[i]?P::Enemy:P::Reload);
        }
        draw.DrawHudQuad(P::BrassDim,.568f,.533f,.288f,.0020f,.57f);
        draw.DrawHudText(.568f,.544f,"DECK CONSTRUCTION",.00212f,P::Gold);
        const bool workAllowed=game.ShipBuildingWorkAllowed();
        const bool canBuild=game.ShipBuildSelectionValid();
        const int chestIndex=game.SelectedShipChestIndex();
        const bool hasChest=chestIndex>=0;
        const bool emptyChest=hasChest&&!game.StorageChestHasItems(state.shipStations[chestIndex].stableId);
        const char* buildingHint="BUILD WHILE ANCHORED AND ON DECK";
        if(workAllowed){
            if(hasChest && !emptyChest)buildingHint="Empty this chest before dismantling it.";
            else if(!hasChest && state.shipMaterials<8)buildingHint="Building a chest requires 8 universal supplies.";
            else if(!hasChest && !canBuild)buildingHint="CLICK DECK MAP TO SELECT A LOCATION";
        }
        if(!hasChest || !emptyChest || !workAllowed)
            draw.DrawHudText(.568f,.581f,buildingHint,draw.FitHudTextPixelSize(buildingHint,.317f,.023f,.00164f,.00110f),P::Reload);
        DrawLedgerAction(draw,.568f,.620f,.272f,.042f,"BUILD CHEST -8 SUPPLIES",canBuild);
        DrawLedgerAction(draw,.568f,.674f,.272f,.042f,"DISMANTLE EMPTY CHEST +4",workAllowed&&emptyChest);
        draw.DrawHudText(0.568f,0.740f,"WALK TO DAMAGE + E TO REPAIR",.00154f,OriginalInventoryPaletteCpu::Reload);
        draw.DrawHudText(0.568f,0.766f,"BOTTOM REPAIR: USE DECK ACCESS",.00154f,OriginalInventoryPaletteCpu::Reload);

    }
    else if (state.inventoryTab == GameFunctions::kInventoryTabCrew)
    {
        using P=OriginalInventoryPaletteCpu;
        const int crewCount=game.ActiveCrewCount();
        if(emptyRoster){
            const float artHeight=std::min(.486f,.429f/draw.HudXFromY(1.5f));
            const float artWidth=draw.HudXFromY(artHeight*1.5f);
            if(!PirateUi::HandbookPainting(draw,2,.084f,.235f,artWidth,artHeight,0))
                DrawInventoryToken(draw,3,.287f,.461f,.169f,0);
            draw.DrawHudText(.544f,.389f,"NO CREW YET",.00310f,P::Gold);
            draw.DrawHudText(.544f,.457f,"HIRE CREW AT THE PORT TAVERN",
                draw.FitHudTextPixelSize("HIRE CREW AT THE PORT TAVERN",.378f,.035f,.00212f,.00135f),P::Reload);
            draw.DrawControlKeyIcon("TAB",.116f,.838f,.025f);
            draw.DrawHudText(.140f,.826f,"SWITCH PAGE",.00160f,P::Reload);
            return;
        }
        const std::wstring crewHeading=game.ThemedHudWideText("CREW")+L"  "+std::to_wstring(crewCount);
        DrawInventoryWideWithin(draw,.308f,.230f,.130f,crewHeading.c_str(),.00240f,P::Gold);
        draw.DrawHudText(.451f,.234f,"LV",.00172f,P::BrassDim);
        draw.DrawHudQuad(P::BrassDim,.493f,.231f,draw.HudXFromY(.0023f),.552f,.58f);
        for(int i=0;i<std::min(crewCount,static_cast<int>(state.crewMembers.size()));++i){
            const CrewMember& member=state.crewMembers[size_t(i)];
            const auto r=PirateUi::CrewRowRect(i);
            const bool selected=i==state.crewSelection;
            const bool hover=PirateUi::LedgerControlOver(draw,r.x,r.y,r.w,r.h);
            DrawLedgerChoice(draw,r.x,r.y+.002f,r.w-.041f,r.h-.005f,
                member.name[0]?member.name:"MATE",.00184f,selected,hover);
            std::snprintf(line,sizeof(line),"%d",member.level);
            draw.DrawHudText(r.x+r.w-.024f,r.y+.012f,line,.0018f,P::Crew);
        }
        {
            const int selectedCrew=std::clamp(state.crewSelection,0,crewCount-1);
            const CrewMember& member=state.crewMembers[static_cast<size_t>(selectedCrew)];
            const Equipment& eq=state.crewEquipment[static_cast<size_t>(selectedCrew)];
            // A single sea-colour ground carries the full painted likeness and its actual outfit.
            PirateUi::HandbookPainting(draw,4,.048f,.204f,.243f,.551f,0);
            draw.DrawCrewPreview(selectedCrew,.1695f,.748f,.538f);
            const std::wstring name=game.ThemedHudWideText(member.name[0]?member.name:"MATE");
            DrawInventoryWideWithin(draw,.058f,.763f,.222f,name.c_str(),.00240f,P::Reload);

            draw.DrawHudText(0.512f, 0.245f, "CREW DETAILS", 0.00256f, OriginalInventoryPaletteCpu::Gold);
            const std::wstring rank=game.ThemedHudWideText("LV")+L" "+std::to_wstring(member.level)+
                L"    "+game.ThemedHudWideText("PTS")+L" "+std::to_wstring(member.statPoints);
            DrawInventoryWideWithin(draw,.512f,.292f,.340f,rank.c_str(),.00210f,P::Reload);
            const char* bio=member.bio[0]?member.bio:"SIGNED TO YOUR SHIP";
            draw.DrawHudText(.512f,.333f,bio,draw.FitHudTextPixelSize(bio,.340f,.023f,.00145f,.00085f),P::BrassDim);
            const auto orderButton=[&](float left,const char* label,const char* value,bool active){
                const float top=.372f,width=.164f,height=.042f;
                const bool hover=PirateUi::LedgerControlOver(draw,left,top,width,height);
                PirateUi::LedgerButtonFace(draw,left,top,width,height,active,hover,hover&&draw.LeftHeld(),P::Panel);
                const std::wstring caption=game.ThemedHudWideText(label)+L"  "+game.ThemedHudWideText(value);
                DrawInventoryWideWithin(draw,left+.008f,top+.009f,width-.015f,caption.c_str(),.00180f,active?P::Gold:P::Reload);
            };
            orderButton(.512f,"WORK",game.WorkPriorityName(member.workPriority),true);
            orderButton(.688f,"CREW",game.CrewBehaviorStateName(state.crewBehaviorState),game.IsCrewFollowing());

            const char* hungerState = game.CrewIsStarving(member) ? "STARVING" : (game.CrewIsHungry(member) ? "HUNGRY" : "FED");
            const char* lifeState = member.needsTownRecovery ? "TOWN RECOVERY" : nullptr;
            for (const FootUnit& unit : state.footUnits)
            {
                if (member.needsTownRecovery || unit.team != UnitTeam::Ally || unit.crewIndex != selectedCrew) continue;
                if (unit.crewLifeState == CrewCombatLifeState::Dead) lifeState = "DEAD";
                break;
            }
            std::snprintf(line,sizeof(line),"%d / %d",member.health,member.maxHealth);
            draw.DrawHudText(.512f,.430f,"HP",.00157f,P::Reload);
            draw.DrawHudText(.541f,.430f,line,.00171f,member.health<=0?P::Enemy:P::Hull);
            draw.DrawHudText(.683f,.430f,lifeState?lifeState:"ACTIVE",.00156f,lifeState?P::Enemy:P::BrassDim);
            draw.DrawHudProgressBar(P::GridDisabled,P::Hull,.512f,.461f,.340f,.003f,
                std::clamp(float(member.health)/std::max(1,member.maxHealth),0.f,1.f));
            const char* labels[]{"HUN","MOR","FAT"};
            const int values[]{int(member.hunger*100.f),int(member.morale*100.f),int(member.fatigue*100.f)};
            for(int i=0;i<3;++i){
                const float x=.512f+float(i)*.113f;
                draw.DrawHudText(x,.775f,labels[i],.00142f,P::BrassDim);
                std::snprintf(line,sizeof(line),"%d",values[i]);
                draw.DrawHudText(x+.053f,.773f,line,.00158f,i==0&&game.CrewIsHungry(member)?P::Hunger:P::Reload);
            }
            if(game.CrewIsHungry(member))draw.DrawHudText(.058f,.800f,hungerState,.00151f,P::Hunger);
            const char* statLabels[]{"STR","VIT","AGI","CUN","LUCK"};
            const char* effects[]{"+MELEE +WORK","+HP","+SPD","+RANGE","+MORALE"};
            const int stats[]{member.strength,member.vitality,member.agility,member.cunning,member.luck};
            for(int i=0;i<5;++i){
                const auto r=PirateUi::CrewStatRect(i);
                const bool hover=member.statPoints>0&&PirateUi::LedgerControlOver(draw,r.x,r.y,r.w,r.h);
                if(hover)PirateUi::FolioRound(draw,P::Raised,r.x,r.y,r.w,r.h,.009f,.95f);
                draw.DrawHudText(r.x+.006f,r.y+.003f,statLabels[i],.00164f,P::Reload);
                std::snprintf(line,sizeof(line),"%d",stats[i]);
                draw.DrawHudText(r.x+.077f,r.y+.001f,line,.00165f,P::Reload);
                draw.DrawHudText(r.x+.112f,r.y+.003f,effects[i],.00138f,P::BrassDim);
                if(member.statPoints>0){
                    const float buttonX=r.x+r.w-.033f;
                    PirateUi::LedgerButtonFace(draw,buttonX,r.y,.033f,r.h,false,hover,hover&&draw.LeftHeld(),P::Panel);
                    PirateUi::FolioButtonLabel(draw,buttonX+(.033f-draw.HudTextWidth("+",.00185f))*.5f,
                        r.y+r.h*.5f,"+",.00185f,P::Reload,0);
                }
            }

            draw.DrawHudText(0.512f, 0.670f, "PROFESSION WEAPONS", 0.0020f, OriginalInventoryPaletteCpu::Gold);
            std::snprintf(line, sizeof(line), "MELEE %s", eq.melee >= 0 ? game.Item(eq.melee).name : "NONE");
            if (game.Language() == GameLanguage::English)
            {
                draw.DrawHudText(0.512f, 0.704f, line, 0.0018f, OriginalInventoryPaletteCpu::Reload);
            }
            else
            {
                const std::wstring slotLabel = game.ThemedHudWideText("MELEE");
                const std::wstring itemName = game.ThemedHudWideText(eq.melee >= 0 ? game.Item(eq.melee).name : "NONE");
                std::swprintf(localizedLine, std::size(localizedLine), L"%ls　%ls", slotLabel.c_str(), itemName.c_str());
                draw.DrawUnicodeHudLineCached(0.512f, 0.704f, localizedLine, 0.00158f, OriginalInventoryPaletteCpu::Reload);
            }
            std::snprintf(line, sizeof(line), "RANGE %s", eq.ranged >= 0 ? game.Item(eq.ranged).name : "NONE");
            if (game.Language() == GameLanguage::English)
            {
                draw.DrawHudText(0.512f, 0.738f, line, 0.0018f, OriginalInventoryPaletteCpu::Reload);
            }
            else
            {
                const std::wstring slotLabel = game.ThemedHudWideText("RANGE");
                const std::wstring itemName = game.ThemedHudWideText(eq.ranged >= 0 ? game.Item(eq.ranged).name : "NONE");
                std::swprintf(localizedLine, std::size(localizedLine), L"%ls　%ls", slotLabel.c_str(), itemName.c_str());
                draw.DrawUnicodeHudLineCached(0.512f, 0.738f, localizedLine, 0.00158f, OriginalInventoryPaletteCpu::Reload);
            }

        }
    }

    const char* footer=state.inventoryTab==GameFunctions::kInventoryTabChart?
        (state.mapWeatherOpen?"W WEATHER / CHART  DRAG MAP  WHEEL ZOOM  R SHIP":"DRAG MAP  WHEEL ZOOM  R RESET"):"SWITCH PAGE";
    const float footerY=state.inventoryTab==GameFunctions::kInventoryTabChart?.839f:.826f;
    draw.DrawControlKeyIcon("TAB",.116f,footerY+.012f,.025f);
    draw.DrawHudText(.140f,footerY,"SWITCH PAGE",.00160f,OriginalInventoryPaletteCpu::Reload);
    if(state.inventoryTab==GameFunctions::kInventoryTabChart)draw.DrawHudText(.402f,footerY,footer,.00161f,OriginalInventoryPaletteCpu::Crew);

}
}
