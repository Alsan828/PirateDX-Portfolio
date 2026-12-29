#pragma once
#include "pirate_render_shop_hud_original_cpu.h"
namespace PirateRender
{
// Original DrawQuestBoardOverlay and wrapping decisions, shared by both backends.
// No contract mutations or substitute model enter this drawing producer.
template<class DrawSink>
inline void ProduceOriginalQuestBoardWrappedTextCpu(DrawSink& draw,float left,float top,const char* text,
    int maxCharacters,int maxLines,float lineHeight,float pixelSize,OriginalShopPaletteCpu mesh)
{
    if (!text || !text[0] || maxCharacters <= 0 || maxLines <= 0)
    {
        return;
    }

    if (const wchar_t* localized = draw.LocalizedText(text))
    {
        const float maxEms = std::min(32.0f,
            std::max(8.0f, static_cast<float>(maxCharacters) * 0.62f));
        const wchar_t* cursor = localized;
        for (int lineIndex = 0; lineIndex < maxLines && *cursor; ++lineIndex)
        {
            while (*cursor == L' ') ++cursor;
            const wchar_t* lineStart = cursor;
            const wchar_t* lastSpace = nullptr;
            float ems = 0.0f;
            while (*cursor)
            {
                const float advance = *cursor <= 0x7fu ? (*cursor == L' ' ? 0.42f : 0.62f) : 1.0f;
                if (ems + advance > maxEms) break;
                ems += advance;
                if (*cursor == L' ') lastSpace = cursor;
                ++cursor;
            }
            const wchar_t* lineEnd = cursor;
            if (*cursor && lastSpace && lastSpace > lineStart)
            {
                lineEnd = lastSpace;
                cursor = lastSpace + 1;
            }
            std::wstring line(lineStart, lineEnd);
            draw.DrawUnicodeHudLineCached(left, top + static_cast<float>(lineIndex) * lineHeight, line, pixelSize, mesh);
        }
        return;
    }

    const char* cursor = text;
    for (int lineIndex = 0; lineIndex < maxLines && *cursor; ++lineIndex)
    {
        while (*cursor == ' ')
        {
            ++cursor;
        }
        char line[96]{};
        int count = 0;
        int lastSpace = -1;
        while (cursor[count] && count < maxCharacters && count < static_cast<int>(sizeof(line)) - 1)
        {
            line[count] = cursor[count];
            if (line[count] == ' ')
            {
                lastSpace = count;
            }
            ++count;
        }

        if (cursor[count] && lastSpace > 0)
        {
            count = lastSpace;
        }
        line[count] = '\0';
        draw.DrawHudText(left, top + static_cast<float>(lineIndex) * lineHeight, line, pixelSize, mesh);
        cursor += count;
        while (*cursor == ' ')
        {
            ++cursor;
        }
    }
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalQuestBoardOverlayCpu(const GameFunctions& game,DrawSink& draw)
{
    const auto& state=game.CurrentState();
    using FirstContractPhase=typename GameFunctions::FirstContractPhaseType;
    using SideQuestRuntime=typename GameFunctions::SideQuestRuntimeType;
    using SideQuestId=typename GameFunctions::SideQuestIdType;
    using SideQuestStatus=typename GameFunctions::SideQuestStatusType;
    using SideQuestDefinition=typename GameFunctions::SideQuestDefinitionType;
    constexpr int sideQuestCount = GameFunctions::SideQuestCount;
    if (!state.questBoard.open)
    {
        return;
    }

    draw.DrawHudQuad(OriginalShopPaletteCpu::Fade, 0.0f, 0.0f, 1.0f, 1.0f, 0.74f);
    draw.DrawHudQuad(OriginalShopPaletteCpu::BrassDim,.082f,.153f,.809f,.001f,.56f);
    draw.DrawHudText(0.082f, 0.090f, "GOLDENWAKE QUEST BOARD", 0.00365f, OriginalShopPaletteCpu::Reload);
    draw.DrawHudText(0.902f, 0.080f, "X", 0.00165f, OriginalShopPaletteCpu::Reload);

    constexpr int entryCount = 1 + sideQuestCount;
    for (int row = 0; row < entryCount; ++row)
    {
        const float top = game.QuestBoardListTop() + static_cast<float>(row) * game.QuestBoardRowStep();
        const bool selected = row == state.questBoard.selection;
        const bool hovered = draw.HudPointerOver(
            game.QuestBoardListLeft(),
            top,
            game.QuestBoardListWidth(),
            game.QuestBoardRowHeight());
        const char* title = "FIRST CONTRACT";
        const char* status = state.firstContract.phase == FirstContractPhase::Completed
            ? "COMPLETED"
            : (state.firstContract.phase == FirstContractPhase::Offered ? "QUEST AVAILABLE" : "QUEST ACTIVE");
        int stars = 1;
        if (row > 0)
        {
            const SideQuestRuntime& runtime =
                state.questBoard.sideQuests[static_cast<size_t>(row - 1)];
            title = game.SideQuestDef(static_cast<SideQuestId>(row - 1)).title;
            status = game.SideQuestStatusName(runtime.status);
            stars = runtime.stars;
        }

        if(selected || hovered)
            PirateUi::FolioButtonFace(draw,game.QuestBoardListLeft(),top,game.QuestBoardListWidth(),game.QuestBoardRowHeight(),selected,hovered,false,OriginalShopPaletteCpu::Panel);
        draw.DrawHudText(game.QuestBoardListLeft() + 0.018f, top + 0.012f, title, 0.00186f, selected ? OriginalShopPaletteCpu::Gold : OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(game.QuestBoardListLeft() + 0.018f, top + 0.046f, status, 0.00157f, OriginalShopPaletteCpu::BrassDim);
        char starsText[8]{};
        for (int i = 0; i < std::clamp(stars, 1, 5); ++i) starsText[i] = '*';
        draw.DrawHudText(game.QuestBoardListLeft() + 0.300f, top + 0.046f, starsText, 0.00108f, OriginalShopPaletteCpu::Gold);
    }

    constexpr float detailLeft = 0.500f;
    PirateUi::FolioSheet(draw,detailLeft,.178f,.394f,.552f,OriginalShopPaletteCpu::Reload,0);
    draw.DrawHudQuad(OriginalShopPaletteCpu::BrassDim,detailLeft+.028f,.282f,.337f,.0014f);
    draw.DrawHudQuad(OriginalShopPaletteCpu::BrassDim,detailLeft+.028f,.643f,.337f,.0014f);
    const int selection = std::clamp(state.questBoard.selection, 0, sideQuestCount);
    const bool mainSelected = selection == 0;
    const char* title = "FIRST CONTRACT";
    const char* summary = "CLEAR THE GULLHOOK BANDIT CAMP AND RETURN THEIR TOKEN TO THE NOTICE BOARD.";
    const char* objective = "ACCEPT AND SETTLE THE HARBOR CONTRACT AT THE NOTICE BOARD.";
    const char* target = "GULLHOOK ISLE";
    const char* status = state.firstContract.phase == FirstContractPhase::Completed
        ? "COMPLETED"
        : (state.firstContract.phase == FirstContractPhase::Offered ? "QUEST AVAILABLE" : "QUEST ACTIVE");
    int stars = 1;
    int rewardGold = 180;
    int rewardXp = 80;
    SideQuestRuntime sideRuntime{};
    SideQuestId sideId = SideQuestId::Count;
    if (!mainSelected)
    {
        sideId = static_cast<SideQuestId>(selection - 1);
        const SideQuestDefinition& definition = game.SideQuestDef(sideId);
        sideRuntime = state.questBoard.sideQuests[static_cast<size_t>(selection - 1)];
        title = definition.title;
        summary = definition.summary;
        objective = definition.objective;
        target = game.QuestBoardTargetName(sideRuntime);
        status = game.SideQuestStatusName(sideRuntime.status);
        stars = sideRuntime.stars;
        rewardGold = definition.rewardGold;
        rewardXp = definition.rewardExperience;
        if (game.IsCourierSideQuest(sideId))
        {
            const int distanceBonus = std::max(0, sideRuntime.stars - 1) * 45;
            rewardGold += distanceBonus;
            rewardXp += distanceBonus / 2;
        }
    }

    {
    [[maybe_unused]] auto ink=PirateUi::FolioInk(draw,0);
    const float titleSize=draw.FitHudTextPixelSize(title,.338f,.036f,.00275f,.00115f);
    PirateUi::FolioCaption(draw,detailLeft+.028f,.201f,title,titleSize*9.45f,true,OriginalShopPaletteCpu::Dark,0);
    draw.DrawHudText(detailLeft + 0.028f, 0.250f, status, 0.00160f, OriginalShopPaletteCpu::BrassDim);
    draw.DrawHudWrappedText(detailLeft + 0.028f, 0.298f, summary, 45, 4, 0.030f, 0.00176f, OriginalShopPaletteCpu::Dark);
    draw.DrawHudText(detailLeft + 0.028f, 0.438f, "OBJECTIVE", 0.00164f, OriginalShopPaletteCpu::BrassDim);
    draw.DrawHudWrappedText(detailLeft + 0.028f, 0.472f, objective, 46, 3, 0.029f, 0.00174f, OriginalShopPaletteCpu::Dark);
    draw.DrawHudText(detailLeft + 0.028f, 0.574f, "DESTINATION", 0.00164f, OriginalShopPaletteCpu::BrassDim);
    draw.DrawHudText(detailLeft + 0.028f, 0.608f, target, 0.00177f, OriginalShopPaletteCpu::Dark);
    char rewardLine[96]{};
    std::snprintf(rewardLine, sizeof(rewardLine), "DIFFICULTY %d / 5    REWARD %d GOLD  %d XP", stars, rewardGold, rewardXp);
    if (game.EnglishLanguage())
    {
        draw.DrawHudText(detailLeft + 0.028f, 0.660f, rewardLine, 0.00156f, OriginalShopPaletteCpu::Dark);
    }
    else
    {
        const std::wstring localizedReward = game.FormatThemedHudWideText(
            "DIFFICULTY %d / 5    REWARD %d GOLD  %d XP", stars, rewardGold, rewardXp);
        draw.DrawUnicodeHudLineCached(detailLeft + 0.028f, 0.660f, localizedReward, 0.00156f, OriginalShopPaletteCpu::Dark);
    }
    }

    bool trackable = false;
    bool tracked = false;
    const char* actionLabel = "IN PROGRESS";
    if (mainSelected)
    {
        trackable = state.firstContract.phase != FirstContractPhase::Completed;
        tracked = state.firstContract.destinationHintEnabled &&
            state.questBoard.trackedSideQuest < 0;
        if (state.firstContract.phase == FirstContractPhase::Offered) actionLabel = "ACCEPT CONTRACT";
        else if (!game.HomePortMaraEnabled() && (state.firstContract.phase == FirstContractPhase::ReturnToGuide ||
            state.firstContract.phase == FirstContractPhase::TrophyRecovered)) actionLabel = "CLAIM REWARD";
        else if (state.firstContract.phase == FirstContractPhase::Completed) actionLabel = "COMPLETED";
    }
    else
    {
        trackable = sideRuntime.status == SideQuestStatus::Active ||
            sideRuntime.status == SideQuestStatus::ReadyToTurnIn;
        tracked = state.questBoard.trackedSideQuest == selection - 1;
        if (sideRuntime.status == SideQuestStatus::Available)
            actionLabel = game.IsCourierSideQuest(sideId) ? "MEET HARBOR DISPATCHER" : "ACCEPT CONTRACT";
        else if (sideRuntime.status == SideQuestStatus::ReadyToTurnIn)
            actionLabel = game.IsCourierSideQuest(sideId)
                ? "DELIVER TO HARBOR CONTACT"
                : "TURN IN CONTRACT";
        else if (sideRuntime.status == SideQuestStatus::Completed) actionLabel = "COMPLETED";
    }

    draw.DrawHudFrame(
        OriginalShopPaletteCpu::Dark,
        trackable ? (tracked ? OriginalShopPaletteCpu::Gold : OriginalShopPaletteCpu::Crew) : OriginalShopPaletteCpu::GridDisabled,
        game.QuestBoardTrackLeft(),
        game.QuestBoardTrackTop(),
        game.QuestBoardButtonWidth(),
        game.QuestBoardButtonHeight(),
        0.0024f);
    draw.DrawHudText(game.QuestBoardTrackLeft() + 0.020f, game.QuestBoardTrackTop() + 0.015f, tracked ? "UNTRACK DESTINATION" : "TRACK DESTINATION", 0.00153f, trackable ? OriginalShopPaletteCpu::Reload : OriginalShopPaletteCpu::GridDisabled);
    draw.DrawHudFrame(OriginalShopPaletteCpu::Dark, OriginalShopPaletteCpu::Gold, game.QuestBoardActionLeft(), game.QuestBoardActionTop(), game.QuestBoardButtonWidth(), game.QuestBoardButtonHeight(), 0.0028f);
    draw.DrawHudText(game.QuestBoardActionLeft() + 0.020f, game.QuestBoardActionTop() + 0.015f, actionLabel, 0.00153f, OriginalShopPaletteCpu::Gold);
    draw.ControlHints(.082f,.922f,.77f,.022f,{{"W/S","CHOOSE"},{"E","CONFIRM"},{"T","TRACK DESTINATION"},{"ESC","CLOSE"}});
}
}
