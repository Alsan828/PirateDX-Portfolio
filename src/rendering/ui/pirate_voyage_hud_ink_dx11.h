#pragma once

namespace VoyageHudInk
{
inline float Fit(const std::wstring& text,float height,float width,bool display=false)
{
    const float measured=PirateUiText::Measure(text,height,display);
    return measured>width && measured>0 ? height*width/measured : height;
}

inline void Center(float cx,float top,const std::wstring& text,float height,float width,
    const XMFLOAT4& color,bool display=false)
{
    height=Fit(text,height,width,display);
    PirateUiText::Line(cx-PirateUiText::Measure(text,height,display)*.5f,top,text,height,color,true,display);
}

inline void OrderDial()
{
    constexpr float diameter=.72f;
    const bool targetValid=NavalTargetValid(g_navalWheel.target);
    const SaltwakeHud::Mark orders[]{SaltwakeHud::Mark::Helm,SaltwakeHud::Mark::Boarding,
        SaltwakeHud::Mark::Distance,SaltwakeHud::Mark::Withdraw,SaltwakeHud::Mark::Cannon};
    for(int i=0;i<5;++i)
    {
        const bool enabled=targetValid||(i!=1&&i!=4);
        const int style=enabled?(g_navalWheel.hovered==i?2:1):0;
        SaltwakeHud::PaintDial(style,.5f,.5f,diameter,float(i)*XM_2PI/5.f);
    }
    SaltwakeHud::PaintDial(6,.5f,.5f,.135f,0);
    SaltwakeHud::Emblem(SaltwakeHud::Mark::Captain,.5f,.5f,.070f);
    for(int i=0;i<5;++i)
    {
        const float angle=float(i)*XM_2PI/5.f;
        const float cx=.5f+HudXFromY(std::sin(angle)*.220f),cy=.5f-std::cos(angle)*.220f;
        const bool enabled=targetValid||(i!=1&&i!=4);
        const auto mark=enabled?orders[i]:(i==1?SaltwakeHud::Mark::DisabledBoarding:SaltwakeHud::Mark::DisabledCannon);
        SaltwakeHud::Emblem(mark,cx,cy-.051f,enabled&&g_navalWheel.hovered==i?.090f:.078f);
    }
}
}
