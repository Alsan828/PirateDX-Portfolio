#pragma once

// Instrument faces stay separate from type, live bearings and input geometry.
namespace SaltwakeHud
{
enum class Mark { Heart, Spark, Biscuit, Water, Morale, Hook, Helm, Boarding, Distance, Withdraw,
    Cannon, Ship, Hostile, Objective, Day, Night, Leviathan, Sky, Captain, Move, Attack, Aim, Thrust, Guard,
    Pack, Map, DisabledBoarding, DisabledCannon };
enum class Tone { Sea, Shadow, Copper, Alarm, Active };
inline const XMFLOAT4 textBone{.91f,.93f,.90f,1}, textGold{.88f,.78f,.60f,1},
    textSea{.73f,.81f,.80f,1},textMuted{.59f,.66f,.68f,1},textAlarm{.91f,.64f,.58f,1};

inline void Emblem(Mark mark,float cx,float cy,float height)
{
    if(!g_saltwakeHudEmblems || height<=0.f)return;
    const unsigned slot=static_cast<unsigned>(mark),col=slot%5,row=slot/5;
    constexpr float inset=.5f/192.f;
    DrawMenuBackgroundLayerUv(g_saltwakeHudEmblems.Get(),cx,cy,HudXFromY(height),height,0,true,
        (col+inset)/5.f,(row+inset)/6.f,(col+1.f-inset)/5.f,(row+1.f-inset)/6.f);
}

inline void Plate(float x,float y,float w,float h,Tone tone=Tone::Sea,float /*radiusY*/=.018f)
{
    if(w<=0||h<=0)return;
    const bool active=tone==Tone::Active;
    if(h>.14f || w<.095f){
        Quiet::Wash(x,y,w,h,Quiet::Dim(Quiet::Depth,active?.76f:.68f));
        if(active)Quiet::Rule(x,y+h,w,Quiet::Gold,.0018f);
    }else{
        Quiet::Halo(x+w*.5f,y+h*.5f,w*1.75f,h*2.33f,Quiet::Dim(Quiet::Depth,.88f));
        if(tone==Tone::Alarm)Quiet::Rule(x+w*.41f,y,w*.18f,Quiet::Rust);
    }
}

enum class Pigment : unsigned { Tide, Gold, Coral, Violet };

inline void Gauge(Pigment pigment,const RenderMesh&,const RenderMesh&,float x,float y,
    float width,float height,float ratio)
{
    if(width<=0||height<=0)return;
    const auto color=pigment==Pigment::Coral?Quiet::Rust:pigment==Pigment::Gold?Quiet::Gold:Quiet::Foam;
    const float mid=y+height*.5f;
    Quiet::Rule(x,mid,width,Quiet::Dim(Quiet::Mist,.37f),.002f);
    Quiet::Rule(x,mid,width*Quiet::Clamp(ratio),color,.0026f);
}

inline void PaintDial(unsigned slot,float cx,float cy,float diameter,float angle)
{
    if(!g_saltwakeHudDials)return;
    const unsigned col=slot%4,row=slot/4;
    constexpr float inset=.5f/384.f;
    DrawMenuBackgroundLayerUv(g_saltwakeHudDials.Get(),cx,cy,HudXFromY(diameter),diameter,angle,true,
        (col+inset)/4.f,(row+inset)/2.f,(col+1.f-inset)/4.f,(row+1.f-inset)/2.f,true);
}
}
