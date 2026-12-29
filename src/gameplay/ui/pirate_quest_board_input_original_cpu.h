#pragma once
// Original board keyboard/release/wheel transactions shared by both HWND owners.
// Graphics/resource admission and whole-batch ownership belong to each caller.
namespace PirateQuestBoardInputOriginalCpu
{
inline void Key(unsigned key,bool repeated)
{
    if(!g_game.questBoard.open)return;
    if(key==VK_ESCAPE)CloseQuestBoard(true);
    else if(key==VK_UP||key=='W') {
        g_game.questBoard.selection=(g_game.questBoard.selection+kSideQuestCount)%(kSideQuestCount+1);
        PlayUiSfx(UiSfxCue::Click);
    } else if(key==VK_DOWN||key=='S') {
        g_game.questBoard.selection=(g_game.questBoard.selection+1)%(kSideQuestCount+1);
        PlayUiSfx(UiSfxCue::Click);
    } else if(!repeated&&g_game.questBoard.confirmationInputArmed&&
        (key==VK_RETURN||key==VK_SPACE||key=='E')) {
        g_game.questBoard.confirmationInputArmed=false;
        ActivateSelectedQuestBoardEntry();
    } else if(!repeated&&key=='T')ToggleSelectedQuestTracking();
    ResetGameKeys();
    SetWindowTitle();
}
inline void Release(unsigned key)
{
    if(g_game.questBoard.open&&(key=='E'||key==VK_SPACE||key==VK_RETURN))
        g_game.questBoard.confirmationInputArmed=true;
}
inline void Wheel(int delta)
{
    if(!g_game.questBoard.open)return;
    const int direction=delta>0?-1:1;
    g_game.questBoard.selection=(g_game.questBoard.selection+direction+kSideQuestCount+1)%(kSideQuestCount+1);
    PlayUiSfx(UiSfxCue::Click);
    SetWindowTitle();
}
}
