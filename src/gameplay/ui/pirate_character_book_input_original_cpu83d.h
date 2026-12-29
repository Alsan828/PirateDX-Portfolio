#pragma once
#include "rendering/ui/pirate_ui_style.h"
// Full original five-page input bodies. Backend hooks own only resource/window
// effects; choices, hit order, name limits, surrogate deletion and turns remain shared.
namespace PirateCharacterBookInputOriginalCpu
{
template<class Host> void ClearComposition(Host& game)
{
    game.State().captainNameComposition[0] = L'\0';
    game.RebuildName();
}
template<class Host> void AppendName(Host& game,const wchar_t* text,size_t count)
{
    if (!text || count == 0) return;
    size_t length = std::wcslen(game.State().captainName);
    // Keep the full name visible inside the framed field. UTF-16 surrogate
    // pairs still count as two storage units, while ordinary CJK kana/kanji
    // and Latin characters fit comfortably within this limit.
    const size_t capacity = std::min<size_t>(std::size(game.State().captainName) - 1, 20);
    for (size_t index = 0; index < count && length < capacity; ++index)
    {
        const wchar_t value = text[index];
        if (value < L' ' || value == 0x7f) continue;
        game.State().captainName[length++] = value;
    }
    game.State().captainName[length] = L'\0';
    game.RebuildName();
}
template<class Host> void BackspaceName(Host& game)
{
    size_t length = std::wcslen(game.State().captainName);
    if (length == 0) return;
    --length;
    if (length > 0 && game.State().captainName[length] >= 0xDC00 && game.State().captainName[length] <= 0xDFFF &&
        game.State().captainName[length - 1] >= 0xD800 && game.State().captainName[length - 1] <= 0xDBFF)
    {
        --length;
    }
    game.State().captainName[length] = L'\0';
    game.RebuildName();
}
template<class Host> void ChangeAppearance(Host& game,int field,int choice,bool relative)
{
    auto& appearance = game.State().appearance;
    int* const fields[]{&appearance.hat,&appearance.beard,&appearance.shirt,&appearance.pants};
    if (field < 0 || field >= 4) return;
    const int count = field < 2 ? 4 : 5;
    int& value = *fields[field];
    const int selection = relative ? (value + choice + count) % count : std::clamp(choice,0,count-1);
    game.State().characterCreatorField = field;
    if (selection != value)
    {
        value = selection;
        game.RebuildAppearance();
    }
}

template<class Host> void CycleAppearance(Host& game,int field,int direction)
{
    ChangeAppearance(game,field,direction,true);
}

template<class Host> void ChooseStory(Host& game,int choice)
{
    using Flow=typename Host::Flow;
    auto& state = game.State();
    switch (state.flow)
    {
    case Flow::OriginSelect: state.selectedOrigin = choice; break;
    case Flow::AspirationSelect: state.selectedAspiration = choice; break;
    case Flow::SeaValueSelect: state.selectedSeaValue = choice; break;
    case Flow::KeepsakeSelect: state.selectedKeepsake = choice; break;
    default: return;
    }
    game.CommitChoice();
}

template<class Host> void Advance(Host& game)
{
    using Flow=typename Host::Flow;
    if (game.State().flow == Flow::CaptainName)
    {
        if (game.State().captainName[0] == L'\0') return;
        game.ClearComposition();
        game.CloseIme();
        game.RequestTurn(Flow::OriginSelect);
        return;
    }
    if (!game.ChoiceCommitted()) return;
    switch (game.State().flow)
    {
    case Flow::OriginSelect: game.RequestTurn(Flow::AspirationSelect); break;
    case Flow::AspirationSelect: game.RequestTurn(Flow::SeaValueSelect); break;
    case Flow::SeaValueSelect: game.RequestTurn(Flow::KeepsakeSelect); break;
    case Flow::KeepsakeSelect: game.NewGame(); break;
    default: break;
    }
}

template<class Host> void Back(Host& game)
{
    using Flow=typename Host::Flow;
    switch (game.State().flow)
    {
    case Flow::CaptainName:
        game.ClearComposition();
        game.State().flow = Flow::MainMenu;
        game.CloseIme();
        game.ResetKeys();
        game.ReleasePointer();
        break;
    case Flow::OriginSelect: game.RequestTurn(Flow::CaptainName, game.NameCompletion()); break;
    case Flow::AspirationSelect: game.RequestTurn(Flow::OriginSelect); break;
    case Flow::SeaValueSelect: game.RequestTurn(Flow::AspirationSelect); break;
    case Flow::KeepsakeSelect: game.RequestTurn(Flow::SeaValueSelect); break;
    default: break;
    }
}

template<class Host,class Point> void Click(Host& game,const Point& point)
{
    using Flow=typename Host::Flow;
    if (game.TurnActive()) return;
    const auto hit = [&](PirateUi::Rect rect) { return game.HitRect(point,rect.x,rect.y,rect.w,rect.h); };
    if (hit(PirateUi::CreationBack)) { Back(game); return; }
    if (hit(PirateUi::CreationNext)) { Advance(game); return; }
    if (game.State().flow == Flow::CaptainName)
    {
        for (int field = 0; field < 4; ++field)
        {
            const int count = field < 2 ? 4 : 5;
            for (int choice = 0; choice < count; ++choice)
            {
                const auto rect = field<2 ? PirateUi::CreationHeadChoice(field,choice) : PirateUi::CreationSwatch(field,choice);
                if (hit(rect)) { ChangeAppearance(game,field,choice,false); return; }
            }
        }
    }
    else
    {
        for (int choice = 0; choice < 4; ++choice)
            if (hit(PirateUi::CrewStoryCard(choice))) { ChooseStory(game,choice); return; }
    }
}

template<class Host> void Key(Host& game,unsigned wParam)
{
    if (game.TurnActive()) return;
    if (wParam == VK_ESCAPE) { Back(game); return; }
    using Flow=typename Host::Flow;
    if (wParam == VK_RETURN || (wParam == VK_SPACE && game.State().flow != Flow::CaptainName))
        Advance(game);
    else if (wParam >= '1' && wParam <= '4')
        ChooseStory(game,static_cast<int>(wParam-'1'));
}
}
