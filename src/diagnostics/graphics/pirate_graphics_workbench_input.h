#pragma once
bool HandleDebugPanelKey(WPARAM key)
{
    if (!g_game.debugPanelOpen) return false;
    auto& work=PirateGraphics::workbench;
    if (key==VK_ESCAPE && CloudBrush::editing) {CloudBrush::editing=false;CloudBrush::EndStroke();}
    else if (key==VK_ESCAPE && work.picking) work.picking=false;
    else if (key==VK_F1 || key==VK_ESCAPE) { g_game.debugPanelOpen=false;work.picking=false;CloudBrush::EndStroke(); }
    else if (key==VK_F2) { work.compact=!work.compact;g_game.debugFpsVisible=work.compact; }
    return true; // Dear ImGui owns keyboard navigation; gameplay hotkeys stay inactive.
}
bool HandleDebugPanelClick(HudPoint point)
{
    if(!g_game.debugPanelOpen)return false;
    if(PirateGraphics::workbench.picking) {
        if(ImGui::GetCurrentContext()&&ImGui::GetIO().WantCaptureMouse)return true;
        PirateGraphicsDX11::Pick(point.x,point.y);
        PirateGraphics::workbench.picking=false;g_game.debugPanelPage=5;
    }
    return true;
}
