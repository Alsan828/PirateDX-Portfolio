#pragma once
#include "pirate_cabin_menu_host84h_cpu.h"
#include "gameplay/navigation/pirate_inventory_chart_input_original_cpu.h"

// Shared original cabin-only WndProc body. The caller supplies physical HUD
// points and the exact Chart host, and owns admission plus both actual-window
// and CabinRoom layout scopes. This function never opens the cabin.
namespace PirateCabinMenuInputOriginalCpu84h
{
inline bool BeginChartDrag(const PirateInventoryChartInputOriginalCpu::HostCpu& chartHost,
    HWND hwnd,const HudPoint& point)
{
    auto host=chartHost;host.window=hwnd;
    return PirateInventoryChartInputOriginalCpu::BeginWorldMapDrag(host,point);
}
inline bool HandleMessage(HWND hwnd,UINT message,WPARAM wParam,LPARAM lParam,
    const HudPoint& clientPoint,const HudPoint& screenPoint,
    const PirateInventoryChartInputOriginalCpu::HostCpu& chartHost)
{
    if(!g_cabinMenu.open&&wParam<256&&g_cabinMenuReleaseKeys[wParam]&&
        (message==WM_KEYDOWN||message==WM_KEYUP))
    {
        // A new press is allowed after a missed release while unfocused.
        if(message==WM_KEYUP||(message==WM_KEYDOWN&&(lParam&(1LL<<30))==0))
            g_cabinMenuReleaseKeys[wParam]=false;
        else return true;
    }
    if(g_cabinMenuEscapeHeld&&wParam==VK_ESCAPE&&(message==WM_KEYDOWN||message==WM_KEYUP))
    {if(message==WM_KEYUP){g_cabinMenuEscapeHeld=false;SetGameKey(wParam,false);}return true;}
    if(g_cabinMenu.open)
    {
        if(message==WM_KEYDOWN)
        {
            if(wParam=='E')g_game.playerInteractPhysicalHeld=true;
            if(wParam==VK_SPACE)g_game.playerJumpPhysicalHeld=true;
            if(wParam==VK_ESCAPE){g_cabinMenuEscapeHeld=true;
                if(g_cabinMenu.view==CabinMenuView::Room)CloseCabinMenu();else ReturnToCabinRoom();}
            else if(wParam>='1'&&wParam<='4')SelectCabinMenuFunction(static_cast<int>(wParam-'1'));
            else if(wParam=='M')SelectCabinMenuFunction(3);
            return true;
        }
        if(message==WM_KEYUP){SetGameKey(wParam,false);
            if(wParam=='E')g_game.playerInteractPhysicalHeld=false;
            if(wParam==VK_SPACE)g_game.playerJumpPhysicalHeld=false;
            return true;}
        if(message==WM_LBUTTONDOWN)
        {const auto p=clientPoint;
            if(IsCabinChartOpen()&&!CabinRoom::Contains(CabinRoom::BackBounds(),p.x,p.y))
            {if(!BeginChartDrag(chartHost,hwnd,p))PirateInventoryChartInputOriginalCpu::HandleWorldMapClick(chartHost,p);}
            else HandleCabinMenuClick(p.x,p.y);return true;}
        if(message==WM_LBUTTONUP&&IsCabinChartOpen())
        {PirateInventoryChartInputOriginalCpu::EndWorldMapDrag(chartHost,clientPoint);return true;}
        if(message==WM_MOUSEMOVE){const auto p=clientPoint;
            g_cabinMenu.pointerX=p.x;g_cabinMenu.pointerY=p.y;
            if(IsCabinChartOpen())PirateInventoryChartInputOriginalCpu::UpdateWorldMapDrag(chartHost,p);return true;}
        if(message==WM_MOUSEWHEEL&&IsCabinChartOpen())
        {PirateInventoryChartInputOriginalCpu::ZoomWorldMapAtPoint(chartHost,screenPoint,GET_WHEEL_DELTA_WPARAM(wParam));return true;}
        if(message==WM_KILLFOCUS||message==WM_CANCELMODE||
            (message==WM_ACTIVATEAPP&&!wParam)||
            (message==WM_CAPTURECHANGED&&reinterpret_cast<HWND>(lParam)!=hwnd))ReleaseCabinChartPointer();
        if(message==WM_LBUTTONUP||message==WM_RBUTTONDOWN||message==WM_RBUTTONUP||
            message==WM_MOUSEMOVE||message==WM_MOUSEWHEEL||message==WM_MBUTTONDOWN||message==WM_MBUTTONUP)return true;
    }
    return false;
}
}
