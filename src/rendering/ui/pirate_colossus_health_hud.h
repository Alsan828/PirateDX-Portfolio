#pragma once

inline void DrawColossusHealthHud()
{
    if(!PirateControlledCreature::OwnsPlayer() || g_game.flow!=GameFlow::Playing ||
        g_game.scene!=SceneKind::WorldMap)return;
    const int maximum=std::max(1,PirateColossusHealth::MaxHealth());
    const int health=std::clamp(PirateColossusHealth::Health(),0,maximum);
    const float ratio=float(health)/float(maximum);
    static int before=-1;
    static float changed=-10;
    if(before!=health){changed=Quiet::Now();before=health;}
    if(!Quiet::inspect && (health==maximum|| (ratio>.33f&&Quiet::Now()-changed>3.6f)))return;
    const float width=Quiet::X(.24f),left=.5f-width*.5f;
    Quiet::Halo(.5f,.923f,width*2.3f,.12f,Quiet::Dim(Quiet::Depth,.52f));
    Quiet::Rule(left,.92f,width,Quiet::Dim(Quiet::Mist,.49f));
    Quiet::Rule(left,.92f,width*ratio,ratio<.33f?Quiet::Rust:Quiet::Gold,.002f);
    if(Quiet::inspect)Quiet::Type(.5f,.892f,std::to_wstring(health)+L" / "+std::to_wstring(maximum),.019f,Quiet::Pearl,width,.5f,0,true);
}
