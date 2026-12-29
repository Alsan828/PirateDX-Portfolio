#pragma once

#include "pirate_render_passive_hud_original_cpu.h"
#include "pirate_render_player_timed_repair_hud_original_cpu.h"
#include "pirate_render_gameplay_hud_hierarchy_cpu.h"

namespace PirateRender
{
// Independent complete objective domain. Never loosens the old passive <=5 contract.
enum class OriginalObjectivePaletteCpu84g : std::uint8_t { Dark,Gold,Reload,Crew,Hull };
inline DirectX::XMFLOAT4 OriginalPassiveHudColorCpu(OriginalObjectivePaletteCpu84g palette,bool unicode)
{
    using P=OriginalObjectivePaletteCpu84g;
    switch(palette)
    {
    case P::Dark:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Dark,unicode);
    case P::Gold:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Gold,unicode);
    case P::Reload:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Reload,unicode);
    case P::Crew:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Crew,unicode);
    case P::Hull:return OriginalTimedRepairColorCpu(OriginalTimedRepairPaletteCpu::Hull,unicode);
    }
    throw std::runtime_error("Original objective HUD84g palette is invalid.");
}
struct OriginalContractObjectiveFrameCpu84g : OriginalPassiveHudFrameCpu
{
    OriginalHudHierarchyFrameCpu hierarchy84g;
    bool shipBattleActive84g=false;
};

inline std::uint64_t OriginalContractObjectiveSignatureCpu84g(const OriginalContractObjectiveFrameCpu84g& frame)
{
    if (!frame.worldSeed || !frame.width || !frame.height || !std::isfinite(frame.simulationTime) ||
        !std::isfinite(frame.daylightTime) || !std::isfinite(frame.textScale) || frame.textScale <= 0 ||
        !std::isfinite(frame.typographyScale) || frame.typographyScale <= 0 || frame.language < 0 || frame.language > 2 ||
        frame.typography < 0 || frame.typography > 3 || frame.draws.size() > 13 || (!frame.visible && !frame.draws.empty()))
        throw std::runtime_error("Original contract objective HUD84g source is invalid.");
    if(frame.section!=OriginalPassiveHudSectionCpu::Complete&&frame.section!=OriginalPassiveHudSectionCpu::ClockOnly&&
        frame.section!=OriginalPassiveHudSectionCpu::SailingOnly)
        throw std::runtime_error("Original contract objective HUD84g section is invalid.");
    const auto hierarchySignature=OriginalHudHierarchySignatureCpu(frame.hierarchy84g);
    const auto& hierarchy=frame.hierarchy84g;
    if(frame.worldSeed!=hierarchy.worldSeed || frame.width!=hierarchy.width || frame.height!=hierarchy.height ||
        frame.simulationTime!=hierarchy.simulationTime || frame.daylightTime!=hierarchy.daylightTime ||
        frame.textScale!=hierarchy.textScale || frame.typographyScale!=hierarchy.typographyScale ||
        frame.language!=hierarchy.language || frame.typography!=hierarchy.typography ||
        frame.section!=OriginalPassiveHudSectionCpu::Complete ||
        frame.visible!=(hierarchy.PassiveReached() && !frame.shipBattleActive84g))
        throw std::runtime_error("Original objective HUD84g lost its exact normal hierarchy/non-battle gate.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto bytes = [&](const void* data, std::size_t size) {
        const auto* first = static_cast<const unsigned char*>(data);
        for (std::size_t i=0; i<size; ++i) { hash ^= first[i]; hash *= 1099511628211ull; }
    };
    const auto value = [&](const auto& item) { bytes(&item, sizeof(item)); };
    value(hierarchySignature); value(frame.shipBattleActive84g);
    value(frame.section); value(frame.visible); value(frame.worldSeed); value(frame.width); value(frame.height);
    value(frame.simulationTime); value(frame.daylightTime); value(frame.textScale); value(frame.typographyScale);
    value(frame.language); value(frame.typography); value(frame.draws.size());
    for (const auto& draw : frame.draws)
    {
        if (!std::isfinite(draw.left) || !std::isfinite(draw.top) || !std::isfinite(draw.width) || draw.width <= 0 ||
            !std::isfinite(draw.height) || draw.height <= 0 || !std::isfinite(draw.fade) || draw.fade < 0 || draw.fade > 1 ||
            !std::isfinite(draw.color.x) || !std::isfinite(draw.color.y) || !std::isfinite(draw.color.z) || !std::isfinite(draw.color.w))
            throw std::runtime_error("Original contract objective HUD84g draw is invalid.");
        value(draw.kind); value(draw.left); value(draw.top); value(draw.width); value(draw.height); value(draw.fade); value(draw.color);
        value(draw.english.size()); bytes(draw.english.data(), draw.english.size());
        value(draw.localized.size()); bytes(draw.localized.data(), draw.localized.size()*sizeof(wchar_t));
        if (draw.kind == OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if (!draw.ink || draw.ink->vertices.empty() || draw.ink->indices.empty() ||
                !std::isfinite(draw.ink->aspect) || draw.ink->aspect <= 0)
                throw std::runtime_error("Original contract objective HUD84g lost its actual GDI ink.");
            for (const auto index : draw.ink->indices) if (index >= draw.ink->vertices.size())
                throw std::runtime_error("Original contract objective HUD84g ink index is invalid.");
            value(draw.ink->aspect); value(draw.ink->vertices.size()); value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(), draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(), draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if (draw.ink || !draw.localized.empty() ||
            (draw.kind != OriginalPassiveHudDrawCpu::Kind::Quad && draw.kind != OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original contract objective HUD84g graphics kind is invalid.");
    }
    return hash;
}

// Complete original DrawFirstContractObjective and DrawTrackedSideQuestObjective.
// CurrentState is an actual synchronous const borrow; no gameplay/quest mirror.
// The authoring inverse proves every old line, branch, formula and label survives.
template<class DrawSink>
inline void DrawVoyageTracker(DrawSink& draw, const std::wstring& title,
    const std::wstring& objective, const std::wstring& detail, OriginalObjectivePaletteCpu84g accent)
{
    using P = OriginalObjectivePaletteCpu84g;
    constexpr float left=.025f,top=.041f,inset=.012f,maxTextWidth=.342f;
    const auto fit=[&](const std::wstring& line,float preferred,P ink) {
        const float measured=draw.UnicodeHudLineWidthCached(line,preferred,ink);
        return measured>maxTextWidth?preferred*maxTextWidth/measured:preferred;
    };
    const float titleSize=fit(title,.00178f,accent);
    const float actionSize=fit(objective,.00294f,P::Reload);
    const float detailSize=fit(detail,.00173f,P::Reload);
    const float titleWidth=draw.UnicodeHudLineWidthCached(title,titleSize,accent);
    const float contentWidth=std::max({titleWidth+.025f,
        draw.UnicodeHudLineWidthCached(objective,actionSize,P::Reload),
        draw.UnicodeHudLineWidthCached(detail,detailSize,P::Reload)});
    const float height=detail.empty()?.083f:.118f;
    draw.QuestPlate(left,top,contentWidth+2.f*inset,height);
    draw.DrawUnicodeHudLineCached(left+inset+.025f,top+.010f,title,titleSize,accent);
    draw.DrawUnicodeHudLineCached(left+inset,top+.039f,objective,actionSize,P::Reload);
    if(!detail.empty())
        draw.DrawUnicodeHudLineCached(left+inset,top+.082f,detail,detailSize,P::Reload);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalFirstContractObjectiveCpu84g(GameFunctions& game,DrawSink& draw)
{
    const auto& state = game.CurrentState();
    using FirstContractPhase=typename GameFunctions::FirstContractPhaseType;
    using OnboardingPhase=typename GameFunctions::OnboardingPhaseType;
    using PlayerMode=typename GameFunctions::PlayerModeType;
    using PickupKind=typename GameFunctions::PickupKindType;
    using UnitTeam=typename GameFunctions::UnitTeamType;
    using FootUnitKind=typename GameFunctions::FootUnitKindType;
    if (state.questBoard.trackedSideQuest >= 0)
    {
        return;
    }
    const auto& contract = state.firstContract;
    if (contract.phase == FirstContractPhase::Completed &&
        contract.completionDisplayTimer <= 0.0f)
    {
        return;
    }
    const char* title = "FIRST CONTRACT";
    const char* objective = "SPEAK WITH HARBOR WARDEN MARA";
    const char* detail = "GOLDENWAKE HARBOR PLAZA";
    char dynamicObjective[64]{};
    char dynamicDetail[96]{};
    std::wstring dynamicObjectiveLocalized;
    std::wstring dynamicDetailLocalized;
    if (contract.phase == FirstContractPhase::Offered &&
        state.onboarding.phase != OnboardingPhase::ContractReady)
    {
        title = "NEW ARRIVAL";
        if (state.onboarding.phase == OnboardingPhase::SeaApproach)
        {
            objective = "SAIL STRAIGHT TO GOLDENWAKE HARBOR";
            detail = "THE TOWN IS AHEAD; GO ASHORE TO FIND SUPPLIES";
        }
        else if (state.onboarding.phase == OnboardingPhase::NoticeBoard)
        {
            title = "PORT WORK";
            objective = "CHECK THE TAVERN NOTICE BOARD";
            detail = "PAID CONTRACTS ARE POSTED IN THE PORT";
        }
        else
        {
            objective = "SPEAK WITH HARBOR WARDEN MARA";
            detail = "CHOOSE COMBAT TRAINING OR HEAR THE CONTRACT";
        }
    }
    else switch (contract.phase)
    {
    case FirstContractPhase::Accepted:
        if ((contract.objectiveFlags & game.FirstContractRaftBoarded) == 0)
        {
            const int raftDistance = static_cast<int>(
                game.Length2D(game.CaptainWorldPosition(), state.shipPosition) + 0.5f);
            objective = "RETURN TO YOUR SHIP";
            std::snprintf(
                dynamicDetail,
                sizeof(dynamicDetail),
                "SOUTH SHORE  %dM  CLIMB SIDE LADDER [E]",
                std::max(0, raftDistance));
            detail = dynamicDetail;
            dynamicDetailLocalized = game.FormatThemedHudWideText(
                "SOUTH SHORE  %dM  CLIMB SIDE LADDER [E]",
                std::max(0, raftDistance));
        }
        else if ((contract.objectiveFlags & game.FirstContractHelmTaken) == 0)
        {
            objective = "TAKE THE SHIP HELM";
            detail = "CLIMB TO THE QUARTERDECK WHEEL AND PRESS [E]";
        }
        else if ((contract.objectiveFlags & game.FirstContractChartOpened) == 0)
        {
            objective = "OPEN THE SEA CHART [M]";
            detail = "CONFIRM THE MARKED GULLHOOK BANDIT CAMP";
        }
        else
        {
            const int contractIslandIndex = game.IslandIndexAtGrid(game.kFirstContractIslandGridX, game.kFirstContractIslandGridZ);
            const bool b2CoastNearby = contractIslandIndex >= 0 &&
                state.autoLoadedWorldIslandIndex == contractIslandIndex;
            if (!b2CoastNearby)
            {
                objective = "SAIL NORTH TO GULLHOOK ISLE";
                if (contractIslandIndex >= 0)
                {
                    const auto& targetIsland = state.islands[static_cast<size_t>(contractIslandIndex)];
                    const int coastDistance = static_cast<int>(std::max(
                        0.0f,
                        game.Length2D(state.shipPosition, targetIsland.position) - targetIsland.radius) + 0.5f);
                    std::snprintf(dynamicDetail, sizeof(dynamicDetail), "FOLLOW THE CHART MARK  COAST %dM", coastDistance);
                    detail = dynamicDetail;
                    dynamicDetailLocalized = game.FormatThemedHudWideText(
                        "FOLLOW THE CHART MARK  COAST %dM",
                        coastDistance);
                }
                else
                {
                    detail = "CLOSE THE CHART AND STEER TOWARD THE TARGET";
                }
            }
            else if (game.ShipVelocityMagnitude() > game.kDockingMaxSpeed)
            {
                objective = state.mode == PlayerMode::ShipSteering
                    ? "SLOW THE SHIP FOR LANDING"
                    : "RETURN TO THE HELM AND SLOW DOWN";
                std::snprintf(
                    dynamicDetail,
                    sizeof(dynamicDetail),
                    "RELEASE [W], HOLD [S]  SPEED %.1F / %.1F",
                    game.ShipVelocityMagnitude(),
                    game.kDockingMaxSpeed);
                detail = dynamicDetail;
                dynamicDetailLocalized = game.FormatThemedHudWideText(
                    "RELEASE [W], HOLD [S]  SPEED %.1F / %.1F",
                    game.ShipVelocityMagnitude(),
                    game.kDockingMaxSpeed);
            }
            else if (state.mode == PlayerMode::ShipSteering)
            {
                objective = "LEAVE THE HELM [TAB]";
                detail = "THE SHIP IS SLOW ENOUGH TO GO ASHORE";
            }
            else if (game.IsWorldSwimmingInWater())
            {
                objective = "SWIM TO GULLHOOK SHALLOWS";
                detail = "REACH THE BEACH TO STAND AND GO ASHORE";
            }
            else
            {
                objective = "WALK ASHORE ON GULLHOOK ISLE";
                detail = "GO OVERBOARD BY THE SIDE LADDER; SWIM ASHORE";
            }
        }
        break;
    case FirstContractPhase::AtBanditIsland:
    {
        if ((contract.objectiveFlags & game.FirstContractBanditsDefeated) != 0 &&
            (contract.objectiveFlags & game.FirstContractTrophySecured) == 0)
        {
            objective = "COLLECT THE GANG TOKEN";
            detail = "FIND THE GANG TOKEN AND PRESS E TO PICK IT UP";
            for (const auto& pickup : state.scenePickups)
            {
                if (pickup.collected || pickup.kind != PickupKind::QuestItem)
                {
                    continue;
                }
                const int proofDistance = static_cast<int>(
                    game.Length2D(game.CaptainWorldPosition(), pickup.position) + 0.5f);
                std::snprintf(dynamicDetail, sizeof(dynamicDetail), "GANG TOKEN %dM", std::max(0, proofDistance));
                detail = dynamicDetail;
                dynamicDetailLocalized = game.FormatThemedHudWideText(
                    "GANG TOKEN %dM",
                    std::max(0, proofDistance));
                break;
            }
            break;
        }
        int banditsRemaining = 0;
        int nearestBanditDistance = 0;
        for (const auto& unit : state.footUnits)
        {
            if (!unit.alive ||
                unit.team != UnitTeam::Enemy ||
                (unit.kind != FootUnitKind::Pirate && unit.kind != FootUnitKind::PirateGunner))
            {
                continue;
            }
            const int banditDistance = static_cast<int>(
                game.Length2D(game.CaptainWorldPosition(), unit.position) + 0.5f);
            if (banditsRemaining == 0 || banditDistance < nearestBanditDistance)
            {
                nearestBanditDistance = banditDistance;
            }
            ++banditsRemaining;
        }
        std::snprintf(
            dynamicObjective,
            sizeof(dynamicObjective),
            "ELIMINATE THE BANDIT CREW  %d LEFT",
            banditsRemaining);
        objective = dynamicObjective;
        dynamicObjectiveLocalized = game.FormatThemedHudWideText(
            "ELIMINATE THE BANDIT CREW  %d LEFT",
            banditsRemaining);
        if (banditsRemaining > 0)
        {
            std::snprintf(
                dynamicDetail,
                sizeof(dynamicDetail),
                "STAY ALERT FOR THE GUNNER  NEAREST %dM",
                std::max(0, nearestBanditDistance));
            detail = dynamicDetail;
            dynamicDetailLocalized = game.FormatThemedHudWideText(
                "STAY ALERT FOR THE GUNNER  NEAREST %dM",
                std::max(0, nearestBanditDistance));
        }
        else
        {
            detail = "SEARCH THE CAMP FOR THEIR GANG TOKEN";
        }
        break;
    }
    case FirstContractPhase::TrophyRecovered:
        if ((contract.objectiveFlags & game.FirstContractReturnRaftBoarded) == 0)
        {
            const int raftDistance = static_cast<int>(
                game.Length2D(game.CaptainWorldPosition(), state.shipPosition) + 0.5f);
            objective = "RETURN TO YOUR SHIP";
            std::snprintf(
                dynamicDetail,
                sizeof(dynamicDetail),
                "GANG TOKEN SECURED  SHIP %dM",
                std::max(0, raftDistance));
            detail = dynamicDetail;
            dynamicDetailLocalized = game.FormatThemedHudWideText(
                "GANG TOKEN SECURED  SHIP %dM",
                std::max(0, raftDistance));
        }
        else if ((contract.objectiveFlags & game.FirstContractReturnHelmTaken) == 0)
        {
            objective = "TAKE THE SHIP HELM";
            detail = "RETURN THE GANG TOKEN TO GOLDENWAKE";
        }
        else if ((contract.objectiveFlags & game.FirstContractReturnChartOpened) == 0)
        {
            objective = "OPEN THE SEA CHART [M]";
            detail = "CONFIRM THE MARKED GOLDENWAKE TURN-IN TARGET";
        }
        else
        {
            const int homeIslandIndex = game.IslandIndexAtGrid(
                game.kGoldenSliceHomePortGridX,
                game.kGoldenSliceHomePortGridZ);
            const bool b1CoastNearby = homeIslandIndex >= 0 &&
                state.autoLoadedWorldIslandIndex == homeIslandIndex;
            if (!b1CoastNearby)
            {
                objective = "SAIL SOUTH TO GOLDENWAKE HARBOR";
                if (homeIslandIndex >= 0)
                {
                    const auto& homeIsland = state.islands[static_cast<size_t>(homeIslandIndex)];
                    const int coastDistance = static_cast<int>(std::max(
                        0.0f,
                        game.Length2D(state.shipPosition, homeIsland.position) - homeIsland.radius) + 0.5f);
                    std::snprintf(dynamicDetail, sizeof(dynamicDetail), "FOLLOW THE TURN-IN MARK  COAST %dM", coastDistance);
                    detail = dynamicDetail;
                    dynamicDetailLocalized = game.FormatThemedHudWideText(
                        "FOLLOW THE TURN-IN MARK  COAST %dM",
                        coastDistance);
                }
                else
                {
                    detail = "DELIVER THE GANG TOKEN AT THE NOTICE BOARD";
                }
            }
            else if (game.ShipVelocityMagnitude() > game.kDockingMaxSpeed)
            {
                objective = state.mode == PlayerMode::ShipSteering
                    ? "SLOW THE SHIP FOR GOLDENWAKE HARBOR"
                    : "RETURN TO THE HELM AND SLOW DOWN";
                std::snprintf(
                    dynamicDetail,
                    sizeof(dynamicDetail),
                    "RELEASE [W], HOLD [S]  SPEED %.1F / %.1F",
                    game.ShipVelocityMagnitude(),
                    game.kDockingMaxSpeed);
                detail = dynamicDetail;
                dynamicDetailLocalized = game.FormatThemedHudWideText(
                    "RELEASE [W], HOLD [S]  SPEED %.1F / %.1F",
                    game.ShipVelocityMagnitude(),
                    game.kDockingMaxSpeed);
            }
            else if (state.mode == PlayerMode::ShipSteering)
            {
                objective = "LEAVE THE HELM [TAB]";
                detail = "GOLDENWAKE HARBOR IS SAFE TO LAND";
            }
            else if (game.IsWorldSwimmingInWater())
            {
                objective = "SWIM TO GOLDENWAKE SHALLOWS";
                detail = "GO ASHORE AND FIND THE NOTICE BOARD";
            }
            else
            {
                objective = "WALK ASHORE AT GOLDENWAKE";
                detail = "GO OVERBOARD BY THE SIDE LADDER; SWIM ASHORE";
            }
        }
        break;
    case FirstContractPhase::ReturnToGuide:
        objective = "DELIVER THE GANG TOKEN AT THE NOTICE BOARD";
        if (game.HomePortNoticeBoardIsAvailable())
        {
            const int maraDistance = static_cast<int>(
                game.Length2D(state.captainPosition, game.HomePortNoticeBoardWorldPosition()) + 0.5f);
            std::snprintf(
                dynamicDetail,
                sizeof(dynamicDetail),
                maraDistance <= 3
                    ? "NOTICE BOARD %dM  PRESS [E] TO OPEN"
                    : "ENTER THE TAVERN  NOTICE BOARD %dM",
                std::max(0, maraDistance));
            detail = dynamicDetail;
            dynamicDetailLocalized = game.FormatThemedHudWideText(
                maraDistance <= 3
                    ? "NOTICE BOARD %dM  PRESS [E] TO OPEN"
                    : "ENTER THE TAVERN  NOTICE BOARD %dM",
                std::max(0, maraDistance));
        }
        else
        {
            detail = "FIND THE HARBOR WARDEN IN THE PLAZA";
        }
        break;
    case FirstContractPhase::Completed:
        title = "CONTRACT COMPLETE";
        objective = "+180 GOLD  +10 INFAMY  +80 XP";
        detail = "GULLHOOK BANDIT CLEANUP SETTLED  GANG TOKEN DELIVERED";
        break;
    case FirstContractPhase::Offered:
    default:
        break;
    }

    auto trackerTypography = draw.TrackerTypography84g();
    const std::wstring titleText = game.ThemedHudWideText(title);
    const std::wstring objectiveText = dynamicObjectiveLocalized.empty()
        ? game.ThemedHudWideText(objective)
        : dynamicObjectiveLocalized;
    const std::wstring detailText = dynamicDetailLocalized.empty()
        ? game.ThemedHudWideText(detail)
        : dynamicDetailLocalized;

    DrawVoyageTracker(draw, titleText, objectiveText, detailText,
        contract.phase == FirstContractPhase::Completed ? OriginalObjectivePaletteCpu84g::Hull : OriginalObjectivePaletteCpu84g::Crew);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalTrackedSideQuestObjectiveCpu84g(GameFunctions& game,DrawSink& draw)
{
    const auto& state = game.CurrentState();
    using SideQuestId=typename GameFunctions::SideQuestIdType;
    using SideQuestStatus=typename GameFunctions::SideQuestStatusType;
    const int tracked = state.questBoard.trackedSideQuest;
    if (tracked < 0 || tracked >= game.kSideQuestCount)
    {
        return;
    }
    const SideQuestId id = static_cast<SideQuestId>(tracked);
    const auto& definition = game.SideQuestDef(id);
    const auto& runtime =
        state.questBoard.sideQuests[static_cast<size_t>(tracked)];
    if (runtime.status != SideQuestStatus::Active &&
        runtime.status != SideQuestStatus::ReadyToTurnIn)
    {
        return;
    }

    const char* objective = definition.objective;
    if (runtime.status == SideQuestStatus::ReadyToTurnIn)
    {
        objective = game.IsCourierSideQuest(id)
            ? "DELIVER THE CARGO TO THE HARBOR CONTACT"
            : "RETURN TO THE QUEST BOARD";
    }
    else if (game.IsCourierSideQuest(id))
    {
        objective = id == SideQuestId::PriorityCourier
            ? "DELIVER THE LOCKED PRIORITY CHEST"
            : "DELIVER THE SEALED PARCEL";
    }
    auto typography = draw.TrackerTypography84g();
    const auto status = game.ThemedHudWideText(game.SideQuestStatusName(runtime.status));
    const auto progress = game.FormatThemedHudWideText("%d / %d  %ls",
        std::min(runtime.progress, definition.requiredProgress), definition.requiredProgress, status.c_str());
    DrawVoyageTracker(draw, game.ThemedHudWideText(definition.title), game.ThemedHudWideText(objective),
        progress, OriginalObjectivePaletteCpu84g::Gold);
}

}
