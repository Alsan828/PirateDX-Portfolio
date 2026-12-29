#pragma once

namespace VoyageInstruments
{
inline void DrawHeadingReadout(float plateLeft,float textLeft,float centerY,
    const std::wstring& destination=L"",const std::wstring& range=L"")
{
    const bool hasTarget=!destination.empty();
    wchar_t heading[24]{};
    swprintf_s(heading,L"%03d° %hs",ShipChartHeadingDegrees(),ShipChartHeadingName());
    const wchar_t* caption=g_gameLanguage==GameLanguage::SimplifiedChinese?L"航向":
        (g_gameLanguage==GameLanguage::Japanese?L"船首方位":L"HEADING");
    const float pad=HudXFromY(.013f),headingHeight=.033f,destinationHeight=.0175f;
    const float headingWidth=PirateUiText::Measure(heading,headingHeight,false);
    const float captionWidth=PirateUiText::Measure(caption,.015f,false);
    const float flag=HudXFromY(.025f),rangeWidth=PirateUiText::Measure(range,destinationHeight,false);
    const float labelX=textLeft+flag+pad*.32f;
    const float labelHeight=VoyageHudInk::Fit(destination,destinationHeight,std::max(.055f,.43f-labelX-rangeWidth-pad*3.f));
    const float labelWidth=PirateUiText::Measure(destination,labelHeight,false);
    const float rangeX=labelX+labelWidth+pad;
    const float end=std::max(textLeft+std::max(headingWidth,captionWidth),hasTarget?rangeX+rangeWidth:textLeft)+pad*1.4f;
    const float height=hasTarget?.116f:.078f,top=centerY-height*.5f;
    SaltwakeHud::Plate(plateLeft,top,end-plateLeft,height,SaltwakeHud::Tone::Sea,.034f);
    PirateUiText::Line(textLeft,top+.010f,caption,.015f,SaltwakeHud::textSea,true);
    PirateUiText::Line(textLeft,top+.031f,heading,headingHeight,SaltwakeHud::textBone,true);
    if(hasTarget)
    {
        SaltwakeHud::Emblem(SaltwakeHud::Mark::Objective,textLeft+flag*.5f,top+.087f,.025f);
        PirateUiText::Line(labelX,top+.076f,destination,labelHeight,SaltwakeHud::textBone,true);
        PirateUiText::Line(rangeX,top+.076f,range,destinationHeight,SaltwakeHud::textSea,true);
    }
}

inline bool DrawHelmCompass()
{
    if(!g_voyageCompassLayers[0] || !g_voyageCompassLayers[1])return false;
    constexpr float diameter=.164f,centerY=.857f;
    const float centerX=.023f+HudXFromY(diameter*.5f);
    const auto target=ResolveCurrentQuestDestination();
    std::wstring label;
    wchar_t range[24]{};
    float distance=0,relativeBearing=0;
    if(target.valid)
    {
        const auto origin=CaptainWorldPosition();
        distance=Length2D(origin,target.position);
        relativeBearing=std::atan2(target.position.x-origin.x,target.position.z-origin.z)-g_game.shipYaw;
        label=ThemedHudWideText(target.label);
        swprintf_s(range,L"%d m",int(std::max(0.f,distance)+.5f));
    }
    DrawHeadingReadout(centerX,centerX+HudXFromY(.086f),centerY,label,range);
    DrawMenuBackgroundLayerPhysicalRotated(g_voyageCompassLayers[0].Get(),centerX,centerY,diameter,-g_game.shipYaw,true);
    DrawMenuBackgroundLayerPhysicalRotated(g_voyageCompassLayers[1].Get(),centerX,centerY,diameter,0,true);
    if(target.valid && distance>.01f)
    {
        const float radius=diameter*.391f;
        const float x=centerX+HudXFromY(std::sin(relativeBearing)*radius),y=centerY-std::cos(relativeBearing)*radius;
        const auto& color=target.kind==QuestDestinationKind::MainQuest?g_hudGoldMesh:g_hudCrewMesh;
        DrawHudSquarePhysicalRotated(g_hudDarkMesh,x,y,.0115f,XM_PIDIV4);
        DrawHudSquarePhysicalRotated(color,x,y,.0074f,XM_PIDIV4);
    }
    return true;
}
}
