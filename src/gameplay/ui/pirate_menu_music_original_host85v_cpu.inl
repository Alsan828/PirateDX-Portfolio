// Proposed Game-TU adapter. Not installed and never grants native input permission.
// Include after the original audio/state/HudPoint and pointer globals are complete.
struct OriginalMenuMusicInputHost85vCpu
{
    GameState& State() { return g_game; }
    const GameState& State() const { return g_game; }
    AudioState& Audio() { return g_audio; }
    const AudioState& Audio() const { return g_audio; }
    bool Visible() const { return MenuMusicPlayerVisible(); }
    MenuMusicPlayerLayout Layout() const { return CurrentMenuMusicPlayerLayout(HudXFromY(1.f)); }
    bool HitRect(const HudPoint& p,float x,float y,float w,float h) const
    { return ::HitRect(p,x,y,w,h); }
    void Click() const { PlayUiSfx(UiSfxCue::Click); }
    void ClampPosition() const { ClampMenuMusicPlayerPosition(HudXFromY(1.f)); }
    void Cycle(int delta) const { CycleMenuMusic(delta); }
    void SetPaused(bool paused) const { SetMenuMusicPaused(paused); }
    void UpdateAudio(float elapsed) const { ::UpdateAudio(elapsed); }
    bool& PointerDown() const { return g_menuMusicPointerDown; }
    bool& Dragging() const { return g_menuMusicDragging; }
    HudPoint& DragOffset() const { return g_menuMusicDragOffset; }
    void SetCapture(HWND window) const { ::SetCapture(window); }
    void Invalidate(HWND window) const { ::InvalidateRect(window,nullptr,FALSE); }
    void ReleaseCapture() const { ::ReleaseCapture(); }
};

// Proposed literal replacements of the existing seven original helpers.
// Both backend calls use this one real host AFTER their respective input owner.
bool MenuMusicPlayerHit(const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    return PirateRender::OriginalMenuMusicPlayerHit85vCpu(host,point);
}
bool MenuMusicMinimizeButtonHit(const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    return PirateRender::OriginalMenuMusicMinimizeButtonHit85vCpu(host,point);
}
bool MenuMusicDragHandleHit(const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    return PirateRender::OriginalMenuMusicDragHandleHit85vCpu(host,point);
}
bool HandleMenuMusicControlClick(const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    return PirateRender::ProduceOriginalMenuMusicControlClick85vCpu(host,point);
}
void BeginMenuMusicPointer(HWND window,const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    PirateRender::ProduceOriginalMenuMusicBeginPointer85vCpu(host,window,point);
}
void UpdateMenuMusicPointer(HWND window,const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    PirateRender::ProduceOriginalMenuMusicUpdatePointer85vCpu(host,window,point);
}
bool EndMenuMusicPointer(const HudPoint& point)
{
    OriginalMenuMusicInputHost85vCpu host;
    return PirateRender::ProduceOriginalMenuMusicEndPointer85vCpu(host,point);
}
