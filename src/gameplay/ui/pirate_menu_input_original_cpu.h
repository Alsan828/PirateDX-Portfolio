#pragma once
#include "gameplay/naval/pirate_naval_exit_original85eh_cpu.h"
#include "pirate_menu_input_host_cpu.h"
void ToggleDebugFpsOverlay(); // Existing original declaration; shared handlers are included before its later DX11 declaration.
namespace PirateMenuInputOriginalCpu
{
inline void Close(HWND hwnd)
{
    if (g_navalTestFinished) return;
    g_game.pauseMenuOpen = false;
    CaptureMouse(hwnd, ShouldCaptureMouseForGameplay());
}
inline void Open(HWND hwnd)
{
    if (g_game.flow != GameFlow::Playing || g_game.narrative.open || g_game.questBoard.open)
    {
        return;
    }

    CancelCabinMenuForTransition();
    g_game.pauseMenuOpen = true;
    ClearPlayerThrowAction();
    g_game.pauseMenuTab = std::clamp(g_game.pauseMenuTab, 0, 2);
    CaptureMouse(hwnd, false);
}
inline bool PauseClick(HWND hwnd, const HudPoint& point,bool* applicationClosePosted=nullptr)
{
    struct Backend
    {
        void BeginNavalRestart()const{::BeginDeferredLaunch(DeferredLaunchKind::NavalTest);}
        void LeaveNavalTest(bool setup)const{::LeaveNavalTest(setup);}
    } backend;
    return PirateNavalPauseOriginal85ehCpu::PauseClick(backend,hwnd,point,applicationClosePosted);
}

inline void PauseKey(HWND hwnd,unsigned key)
{
    if (key == VK_ESCAPE)
    {
        if (!g_navalTestFinished) Close(hwnd);
    }
    else if (key == VK_TAB)
    {
        g_game.pauseMenuTab = (std::clamp(g_game.pauseMenuTab, 0, 2) + 1) % 3;
    }
    else if (key == 'I' && !g_navalTestFinished)
    {
        g_game.pauseMenuOpen = false;
        g_game.inventoryOpen = true;
        g_game.inventorySelectionReady = false;
        if (g_game.actionTestArena)
        {
            g_game.inventoryTab = kInventoryTabItems;
            g_game.storageChestOpen = false;
        }
        CaptureMouse(hwnd, false);
    }
    SetWindowTitle();
}

}
