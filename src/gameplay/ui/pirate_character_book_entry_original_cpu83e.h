#pragma once

// The complete original ordinary NEW -> name-page transaction. Resource
// preparation and actual input admission belong to the calling backend.
namespace PirateCharacterBookEntryOriginalCpu
{
template<class Host>
void Begin(Host& game)
{
    using Flow=typename Host::Flow;
    wcsncpy_s(game.State().captainName, game.DefaultName(), _TRUNCATE);
    game.State().captainNameComposition[0] = L'\0';
    game.State().flow = Flow::CaptainName;
    game.BeginAtPage(Flow::CaptainName);
    game.RebuildAppearance();
    game.RebuildName();
    game.EnableIme();
}
}
