bool MenuMusicPlayerVisible()
{
    return false; // Music is now a page under Settings, including input.
}

struct OriginalMenuMusicDrawHost85vCpu
{
    const AudioState& Audio() const { return g_audio; }
    bool Visible() const { return MenuMusicPlayerVisible(); }
    MenuMusicPlayerLayout Layout() const { return CurrentMenuMusicPlayerLayout(HudXFromY(1.f)); }
    const char* TrackName() const { return MusicTrackDisplayName(g_audio.currentMusicTrack); }
    const char* StatusName() const
    {
        if(g_audio.menuMusicPaused)return "MUSIC PAUSED";
        return g_audio.currentMusicTrack==MusicTrack::None?"MUSIC":"NOW PLAYING";
    }
    float Volume() const { return g_game.musicVolume; }
};
struct OriginalMenuMusicDrawDx11Adapter85vCpu : OriginalMenuDrawDx11Cpu
{
    using P=PirateRender::OriginalShopPaletteCpu;

    void DrawHudQuadRotated(P palette,float x,float y,float w,float h,float angle) const
    {
        const float aspect=HudXFromY(1.f);
        Object mark;
        mark.mesh=Mesh(palette);
        PirateRenderDX11::RetainMesh(mark.mesh);
        mark.useWorldOverride=true;
        XMStoreFloat4x4(&mark.worldOverride,
            XMMatrixScaling(2.f*w/aspect,2.f*h,1.f)*XMMatrixRotationZ(angle)*
            XMMatrixScaling(aspect,1.f,1.f)*XMMatrixTranslation(2.f*x-1.f,1.f-2.f*y,0.f));
        DrawUnlitObject(mark,XMMatrixIdentity(),XMMatrixIdentity());
    }

    void DrawMenuMusicDisc(float x,float y,float size,float angle) const
    {
        const float w=HudXFromY(size);
        if(g_menuMusicDiscMesh.vertexBuffer)
            ::DrawHudSquarePhysicalRotated(g_menuMusicDiscMesh,x,y,size*.5f,angle);
        else
            ::DrawHudRoundedRect(g_hudPanelRaisedMesh,x-w*.5f,y-size*.5f,w,size,size*.5f);
        const float spindle=size*.23f;
        const float pin=HudXFromY(spindle);
        ::DrawHudRoundedRect(g_hudGoldMesh,x-pin*.5f,y-spindle*.5f,pin,spindle,spindle*.5f,.88f);
    }

    void PlayerSurface(float x,float y,float w,float h,bool compact,bool hover)
    {
        using namespace SaltwakeCard;
        if(compact)
            Draw(x,y,w,h,hover?Stock::Hovered:Stock::Midnight,hover?g_hudGoldMesh:g_hudBrassDimMesh,true);
        else
            Draw(x,y,w,h,Stock::Midnight,g_hudBrassDimMesh);
    }

    void PlayerLabel(float x,float top,float width,const char* label,float height,P ink,bool centered=false) const
    {
        if(width<=0)return;
        const auto text=ThemedHudWideText(label);
        const float natural=PirateUiText::Measure(text,height,false);
        if(natural>width)height*=width/natural;
        if(centered)x+=std::max(0.f,width-PirateUiText::Measure(text,height,false))*.5f;
        PirateUiText::Line(x,top,text,height,ink==P::Gold?SaltwakeHud::textGold:SaltwakeHud::textBone,true);
    }
};

void DrawMenuMusicPlayer()
{
    OriginalMenuMusicDrawHost85vCpu host;
    OriginalMenuMusicDrawDx11Adapter85vCpu draw;
    PirateRender::ProduceOriginalMenuMusicPlayer85vCpu(host,draw);
}
