#pragma once
#include "pirate_render_main_menu_original_cpu.h"
#include "pirate_ui_style.h"
#include <cmath>

namespace PirateRender
{
enum class OriginalCharacterBookImageCpu : std::uint8_t
{
    ChoiceOrigin, ChoiceAspiration, ChoiceSeaValue, ChoicePriority, ChoiceKeepsake,
    TurnOld
};
enum class OriginalCharacterBookIconCpu : int
{
    Backpack=0, Strength=7, Agility=8, Cunning=9, Money=10, Luck=11,
    Charisma=12, Grapple=13, Vitality=14, Attack=15
};
enum class CreationSurface { Background, Footer, Field, Hover, Active, Accent, Primary, PrimaryHover, Line, Shadow };

template<class Game,class Draw>
inline OriginalCharacterBookIconCpu OriginalBookChoiceFallbackIcon82x(const Game&, Draw&, typename Game::Flow flow, int choice)
{
    using GameFlow=typename Game::Flow;
    choice = std::clamp(choice, 0, 3);
    switch (flow)
    {
    case GameFlow::OriginSelect:
    {
        constexpr OriginalCharacterBookIconCpu icons[4]{
            OriginalCharacterBookIconCpu::Strength, OriginalCharacterBookIconCpu::Agility,
            OriginalCharacterBookIconCpu::Cunning, OriginalCharacterBookIconCpu::Money};
        return icons[choice];
    }
    case GameFlow::AspirationSelect:
    {
        constexpr OriginalCharacterBookIconCpu icons[4]{
            OriginalCharacterBookIconCpu::Luck, OriginalCharacterBookIconCpu::Money,
            OriginalCharacterBookIconCpu::Charisma, OriginalCharacterBookIconCpu::Grapple};
        return icons[choice];
    }
    case GameFlow::SeaValueSelect:
    {
        constexpr OriginalCharacterBookIconCpu icons[4]{
            OriginalCharacterBookIconCpu::Vitality, OriginalCharacterBookIconCpu::Cunning,
            OriginalCharacterBookIconCpu::Strength, OriginalCharacterBookIconCpu::Luck};
        return icons[choice];
    }
    case GameFlow::AdventurePrioritySelect:
    {
        constexpr OriginalCharacterBookIconCpu icons[4]{
            OriginalCharacterBookIconCpu::Charisma, OriginalCharacterBookIconCpu::Attack,
            OriginalCharacterBookIconCpu::Money, OriginalCharacterBookIconCpu::Cunning};
        return icons[choice];
    }
    case GameFlow::KeepsakeSelect:
    {
        constexpr OriginalCharacterBookIconCpu icons[4]{
            OriginalCharacterBookIconCpu::Attack, OriginalCharacterBookIconCpu::Backpack,
            OriginalCharacterBookIconCpu::Strength, OriginalCharacterBookIconCpu::Luck};
        return icons[choice];
    }
    default:
        return OriginalCharacterBookIconCpu::Luck;
    }
}

template<class Game,class Draw>
inline int OriginalBookChoicePageIndex82x(const Game&, Draw&, typename Game::Flow flow)
{
    using GameFlow=typename Game::Flow;
    switch (flow)
    {
    case GameFlow::OriginSelect: return 0;
    case GameFlow::AspirationSelect: return 1;
    case GameFlow::SeaValueSelect: return 2;
    case GameFlow::AdventurePrioritySelect: return 3;
    case GameFlow::KeepsakeSelect: return 4;
    default: return -1;
    }
}

template<class Game,class Draw>
inline void ProduceOriginalBookChoiceIcon82x(const Game& game,Draw& draw, typename Game::Flow flow, int choice, float centerX, float centerY, float sizeY)
{
    using GameFlow=typename Game::Flow;
    choice = std::clamp(choice, 0, 3);
    int page = OriginalBookChoicePageIndex82x(game, draw, flow);
    int atlasChoice = choice;
    if (flow == GameFlow::KeepsakeSelect)
    {
        // The consolidated final page reuses the pistol drawing from the old
        // voyage-priority atlas and reorders the three retained keepsakes.
        // This keeps every picture semantically matched without duplicating
        // raster assets solely for a different menu order.
        if (choice == 0)
        {
            page = OriginalBookChoicePageIndex82x(game, draw, GameFlow::AdventurePrioritySelect);
            atlasChoice = 1;
        }
        else
        {
            constexpr int keepsakeAtlasChoices[4]{0, 3, 1, 2};
            atlasChoice = keepsakeAtlasChoices[choice];
        }
    }
    if (page >= 0 && page < static_cast<int>(game.ChoiceAtlasCount()))
    {
        const auto texture = draw.BookChoiceImage(page);
        if (draw.HasBookImage(texture))
        {
            constexpr float columns = 2.0f;
            constexpr float rows = 2.0f;
            constexpr float inset = 1.0f / 1254.0f;
            const int column = atlasChoice % 2;
            const int row = atlasChoice / 2;
            draw.BookImageUv(
                texture,
                centerX,
                centerY,
                draw.HudXFromY(sizeY),
                sizeY,
                0.0f,
                true,
                static_cast<float>(column) / columns + inset,
                static_cast<float>(row) / rows + inset,
                static_cast<float>(column + 1) / columns - inset,
                static_cast<float>(row + 1) / rows - inset);
            return;
        }
    }

    draw.DrawUnifiedUiIcon(OriginalBookChoiceFallbackIcon82x(game, draw, flow, choice), centerX, centerY, sizeY);
}

template<class Draw>
inline void DrawCreationButton(Draw& draw,PirateUi::Rect box,const char* label,bool forward,bool enabled=true)
{
    using S=CreationSurface;
    using I=SaltwakeInk;
    const bool hover = enabled && draw.HudPointerOver(box.x,box.y,box.w,box.h);
    const auto tint = !enabled ? S::Field : forward ? (hover ? S::PrimaryHover : S::Primary) :
        (hover ? S::Hover : S::Field);
    draw.CreationPlate(box,.012f,tint);
    const float mid = box.y+box.h*.5f;
    draw.CreationLine({box.x+.023f,mid,box.w-.046f,0},label,.024f,enabled?I::Cream:I::Mist,true,true);
    draw.CreationLine({box.x+(forward?box.w-.026f:.008f),mid,.018f,0},
        forward?"›":"‹",.027f,enabled?I::Cream:I::Mist,true,true);
}

template<class Draw>
inline void DrawCreationChapterStrip(Draw& draw,int step)
{
    using S=CreationSurface;
    using I=SaltwakeInk;
    constexpr const char* chapters[] = {
        "APPEARANCE", "ORIGIN", "AMBITION",
        "BELIEF", "KEEPSAKE"};
    constexpr float left = .047f, stride = .186f, width = .162f;
    for (int i=0;i<5;++i)
    {
        const float x = left+i*stride;
        draw.CreationLine({x,.056f,width,0},chapters[i],.023f,
            i==step?I::Cream:i<step?I::Gold:I::Mist,i==step);
        draw.CreationPlate({x,.095f,width,.0028f},0,i<=step?S::Accent:S::Line);
    }
}

template<class Game,class Draw>
inline void DrawCreationAppearance(const Game& game,Draw& draw)
{
    using S=CreationSurface;
    using I=SaltwakeInk;
    const auto& state = game.State();
    const float figureHeight = std::min(.668f,.444f/draw.HudAspectX());
    draw.CreationGround(.677f,.820f,figureHeight);
    draw.DrawCaptainPreview(.677f,.824f,figureHeight);
    draw.CreationLine({.046f,.156f,.310f,0},"MAKE YOUR CAPTAIN",.052f,I::Cream,true);

    constexpr auto input = PirateUi::CreationNameInput;
    draw.CreationLine({.058f,.213f,.279f,0},"CAPTAIN'S NAME",.021f,I::Gold);
    draw.CreationPlate({input.x-.010f,input.y-.008f,input.w+.021f,input.h+.014f},.010f,S::Field);
    draw.CreationPlate({input.x-.010f,input.y+input.h+.006f,input.w+.021f,.0023f},0,S::Accent);
    float nameEnd = input.x;
    if (draw.CaptainNameAvailable(false))
    {
        const float width = draw.CaptainNameWidth(false);
        draw.DrawCaptainName(false,nameEnd,input.y,width,input.h);
        nameEnd += width;
    }
    else if (!draw.CaptainNameAvailable(true))
        draw.CreationLine({input.x,input.y+input.h*.5f,input.w,0},"TYPE A NAME",.024f,I::Mist);
    if (draw.CaptainNameAvailable(true))
    {
        const float width = draw.CaptainNameWidth(true);
        draw.DrawCaptainName(true,nameEnd,input.y,width,input.h);
        nameEnd += width;
    }
    if ((game.TickCount()/500ull)%2==0)
        draw.CreationPlate({std::min(nameEnd,input.x+input.w),input.y+.009f,.0017f,input.h-.013f},0,S::Accent);

    constexpr const char* labels[]{"HAT","BEARD","SHIRT","PANTS"};
    constexpr const char* hats[]{"TRICORN","BANDANA","SUN HAT","CROWN"};
    constexpr const char* beards[]{"CLEAN","STUBBLE","BEARD","BRAID"};
    constexpr const char* colors[]{"NAVY","CRIMSON","SAND","GREEN","BLACK"};
    const int values[]{std::clamp(state.appearance.hat,0,3),std::clamp(state.appearance.beard,0,3),
        std::clamp(state.appearance.shirt,0,4),std::clamp(state.appearance.pants,0,4)};
    for (int field=0;field<4;++field)
    {
        const auto row = PirateUi::CreationAppearanceRow(field);
        const float y = row.y+.027f;
        const bool focused = field==state.characterCreatorField;
        if (focused)
        {
            draw.CreationPlate(row,.014f,S::Active);
            draw.CreationPlate({row.x+.002f,row.y+.012f,.0025f,.031f},.0012f,S::Accent);
        }
        else draw.CreationPlate({row.x,row.y+row.h-.001f,row.w,.0015f},0,S::Line);
        const char* value = field==0 ? hats[values[field]] : field==1 ? beards[values[field]] : colors[values[field]];
        draw.CreationLine({.058f,y,.112f,0},labels[field],.021f,focused?I::Gold:I::Mist);
        draw.CreationLine({.202f,y,.133f,0},value,.025f,I::Cream,true,true);
        if (field<2)
        {
            for (int choice=0;choice<4;++choice)
            {
                const auto box = PirateUi::CreationHeadChoice(field,choice);
                const int hat = field==0 ? choice : values[0];
                const int beard = field==1 ? choice : values[1];
                const bool selected = values[field]==choice;
                draw.CreationHead(box,hat,beard,selected,field==0?hats[choice]:beards[choice]);
            }
        }
        else
            for (int color=0;color<5;++color)
                draw.CreationSwatch(PirateUi::CreationSwatch(field,color),color,values[field]==color);
    }
}

template<class Game,class Draw>
inline void DrawCreationStory(const Game& game,Draw& draw,int step)
{
    using S=CreationSurface;
    using I=SaltwakeInk;
    const auto& state = game.State();
    const auto names = step==1 ? Game::OriginName : step==2 ? Game::AspirationName :
        step==3 ? Game::SeaValueName : Game::KeepsakeName;
    const auto summaries = step==1 ? Game::OriginSummary : step==2 ? Game::AspirationSummary :
        step==3 ? Game::SeaValueSummary : Game::KeepsakeSummary;
    const int selection = std::clamp(step==1 ? state.selectedOrigin : step==2 ? state.selectedAspiration :
        step==3 ? state.selectedSeaValue : state.selectedKeepsake,0,3);
    constexpr const char* titles[]{"MY FATHER WAS","I WENT TO SEA FOR","TO ME THE SEA IS","WHEN I LEFT HOME I TOOK"};
    const bool picked = game.ChoiceCommitted();
    draw.CreationLine({.046f,.164f,.304f,0},titles[step-1],.041f,I::Cream,true);
    if (!picked)
        draw.CreationLine({.047f,.233f,.301f,0},"CHOOSE ONE TO CONTINUE",.021f,I::Mist);
    for (int i=0;i<4;++i)
    {
        const auto row = PirateUi::CrewStoryCard(i);
        const bool active = picked && selection==i;
        const bool hover = draw.HudPointerOver(row.x,row.y,row.w,row.h);
        draw.CreationPlate(row,.012f,active?S::Active:hover?S::Hover:S::Field);
        if (active)
            draw.CreationPlate({row.x+.002f,row.y+.020f,.0026f,.063f},.0013f,S::Accent);
        const float imageWidth = .122f*draw.HudAspectX();
        if (!draw.StoryArt(step-1,i,row.x+.011f,row.y+.009f,imageWidth,.085f))
            ProduceOriginalBookChoiceIcon82x(game,draw,state.flow,i,row.x+.011f+imageWidth*.5f,row.y+.051f,.060f);
        const float textX = row.x+.023f+imageWidth;
        draw.CreationLine({textX,row.y+row.h*.5f,row.x+row.w-textX-.045f,0},names(i),.029f,active?I::Gold:I::Cream,true);
        constexpr const char* keys[]{"1","2","3","4"};
        draw.CreationLine({row.x+row.w-.035f,row.y+row.h*.5f,.022f,0},keys[i],.019f,I::Mist,false,true);
    }

    const float artWidth = std::min(.576f,1.79f*.501f*draw.HudAspectX());
    const float artLeft = .668f-artWidth*.5f;
    if (!draw.StoryArt(step-1,selection,artLeft,.132f,artWidth,.501f))
        ProduceOriginalBookChoiceIcon82x(game,draw,state.flow,selection,.668f,.367f,.350f);
    draw.CreationPlate({.381f,.663f,.575f,.0022f},0,S::Line);
    draw.CreationLine({.381f,.709f,.575f,0},names(selection),.045f,I::Cream,true);
    draw.CreationParagraph(.382f,.755f,.307f,game.CharacterCreationStoryLine(state.flow,selection),3);
    draw.CreationPlate({.710f,.741f,.001f,.102f},0,S::Line);
    draw.CreationLine({.731f,.754f,.225f,0},"WHAT THIS LEFT IN ME",.020f,I::Gold,true);
    draw.CreationParagraph(.731f,.787f,.223f,summaries(selection),3);
}

template<class Game,class Draw>
inline void ProduceOriginalCharacterBookPage82x(const Game& game,Draw& draw)
{
    using Flow=typename Game::Flow;
    const auto flow = game.State().flow;
    const int step = flow==Flow::CaptainName ? 0 : flow==Flow::OriginSelect ? 1 :
        flow==Flow::AspirationSelect ? 2 : flow==Flow::SeaValueSelect ? 3 : 4;
    draw.CreationPlate({0,0,1,1},0,CreationSurface::Background);
    if (!draw.CreationBackdrop(!step) && !step)
    {
        constexpr PirateUi::Rect stage{.380f,.132f,.576f,.728f};
        draw.FrontMount(SaltwakeMount::Portrait,stage.x,stage.y,stage.w,stage.h);
    }
    DrawCreationChapterStrip(draw,step);
    if (!step) DrawCreationAppearance(game,draw);
    else DrawCreationStory(game,draw,step);
    draw.CreationPlate({0,.884f,1,.116f},0,CreationSurface::Footer);
    draw.CreationPlate({.046f,.884f,.910f,.0016f},0,CreationSurface::Line);
    DrawCreationButton(draw,PirateUi::CreationBack,"BACK",false);
    const bool canContinue = step ? game.ChoiceCommitted() : game.State().captainName[0]!=L'\0';
    DrawCreationButton(draw,PirateUi::CreationNext,step==4?"SET SAIL":"NEXT",true,canContinue);
    draw.FinishCharacterBookPageDraw();
}

template<class Game,class Draw>
inline void ProduceOriginalBookPageTurnOverlay82x(const Game& game,Draw& draw)
{
    if (!game.TurnAnimating() || !game.TurnStartTick() || !draw.HasBookImage(OriginalCharacterBookImageCpu::TurnOld))
        return;
    const float elapsed = static_cast<float>(game.TickCount()-game.TurnStartTick())*.001f;
    const float t = std::clamp(elapsed/game.TurnDurationSeconds(),0.f,1.f);
    draw.CreationDissolve(1.f-t*t*(3.f-2.f*t));
}
}
