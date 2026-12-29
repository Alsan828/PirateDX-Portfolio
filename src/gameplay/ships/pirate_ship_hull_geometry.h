#pragma once
#include "pirate_ship_kind.h"
#include "resources/ships/generated/pirate_warship_geometry.generated.h"
#include <vector>

// Both authoring sources use X right, Y up, Z bow and the same person reference.
// Copy scalar records rather than aliasing the generated namespaces' types.
inline const std::vector<pirate::fixed_ship::SupportTriangle>& ShipHullSupportTriangles(ShipHullKind kind)
{
    static const std::vector<pirate::fixed_ship::SupportTriangle> original(
        std::begin(pirate::fixed_ship::kSupportTriangles),std::end(pirate::fixed_ship::kSupportTriangles));
    static const auto large=[] {
        std::vector<pirate::fixed_ship::SupportTriangle> result;
        for(const auto& t:pirate::warship::kSupportTriangles)
            result.push_back({{t.a.x,t.a.y,t.a.z},{t.b.x,t.b.y,t.b.z},{t.c.x,t.c.y,t.c.z}});
        return result;
    }();
    return kind==ShipHullKind::Warship ? large : original;
}
inline const std::vector<pirate::fixed_ship::Obstacle>& ShipHullObstacles(ShipHullKind kind)
{
    static const std::vector<pirate::fixed_ship::Obstacle> original(
        std::begin(pirate::fixed_ship::kObstacles),std::end(pirate::fixed_ship::kObstacles));
    static const auto large=[] {
        std::vector<pirate::fixed_ship::Obstacle> result;
        for(const auto& b:pirate::warship::kObstacles)
            result.push_back({{b.center.x,b.center.y,b.center.z},{b.half.x,b.half.y,b.half.z},b.yaw});
        return result;
    }();
    return kind==ShipHullKind::Warship ? large : original;
}
inline const std::vector<pirate::fixed_ship::HullSection>& ShipHullSections(ShipHullKind kind)
{
    static const std::vector<pirate::fixed_ship::HullSection> original(
        std::begin(pirate::fixed_ship::kHullSections),std::end(pirate::fixed_ship::kHullSections));
    static const auto large=[] {
        std::vector<pirate::fixed_ship::HullSection> result;
        for(const auto& r:pirate::warship::kHullSections)result.push_back({r.forward,r.halfWidth,r.bottom,r.top});
        return result;
    }();
    return kind==ShipHullKind::Warship ? large : original;
}
inline const std::vector<pirate::fixed_ship::WaterlineRow>& ShipHullWaterline(ShipHullKind kind)
{
    static const std::vector<pirate::fixed_ship::WaterlineRow> original(
        std::begin(pirate::fixed_ship::kWaterline),std::end(pirate::fixed_ship::kWaterline));
    static const auto large=[] {
        std::vector<pirate::fixed_ship::WaterlineRow> result;
        for(const auto& r:pirate::warship::kWaterline)result.push_back({r.forward,r.halfWidth});
        return result;
    }();
    return kind==ShipHullKind::Warship ? large : original;
}
inline XMFLOAT3 ShipHullPoint(ShipHullKind, pirate::fixed_ship::Point p)
{ return {p.x*kFixedShipAssetScale,p.y*kFixedShipAssetScale,p.z*kFixedShipAssetScale}; }
inline float ShipHullBow(ShipHullKind kind)
{ return (kind==ShipHullKind::Warship ? pirate::warship::kHullBow : pirate::fixed_ship::kHullBow)*kFixedShipAssetScale; }
inline float ShipHullStern(ShipHullKind kind)
{ return (kind==ShipHullKind::Warship ? pirate::warship::kHullStern : pirate::fixed_ship::kHullStern)*kFixedShipAssetScale; }
inline float ShipHullWaterlineHalfWidth(ShipHullKind kind)
{ return (kind==ShipHullKind::Warship ? pirate::warship::kWaterlineHalfWidth : pirate::fixed_ship::kWaterlineHalfWidth)*kFixedShipAssetScale; }
inline XMFLOAT3 ShipHullHelmLocalPosition(ShipHullKind kind)
{
    if(kind==ShipHullKind::Warship) {
        const auto p=pirate::warship::kHelmStandingPosition;
        return ShipHullPoint(kind,{p.x,p.y,p.z});
    }
    return FixedShipPoint(pirate::fixed_ship::kHelmStandingPosition);
}
inline float ShipHullHalfWidthAtZ(ShipHullKind kind,float localZ)
{
    const auto& rows=ShipHullWaterline(kind);
    const float z=localZ/kFixedShipAssetScale;
    for(size_t i=1;i<rows.size();++i)if(z>=rows[i-1].forward&&z<=rows[i].forward) {
        const float t=(z-rows[i-1].forward)/std::max(0.000001f,rows[i].forward-rows[i-1].forward);
        return (rows[i-1].halfWidth*(1-t)+rows[i].halfWidth*t)*kFixedShipAssetScale;
    }
    return 0;
}
inline pirate::fixed_ship::HullSection ShipHullSectionAtZ(ShipHullKind kind,float localZ)
{
    const auto& rows=ShipHullSections(kind);
    const size_t last=rows.size()-1;
    const float row=std::clamp((localZ/kFixedShipAssetScale-rows.front().forward)/
        (rows.back().forward-rows.front().forward)*static_cast<float>(last),0.0f,static_cast<float>(last));
    const size_t i=std::min(last-1,static_cast<size_t>(row));
    const float t=row-static_cast<float>(i);
    return {localZ,(rows[i].halfWidth+(rows[i+1].halfWidth-rows[i].halfWidth)*t)*kFixedShipAssetScale,
        (rows[i].bottom+(rows[i+1].bottom-rows[i].bottom)*t)*kFixedShipAssetScale,
        (rows[i].top+(rows[i+1].top-rows[i].top)*t)*kFixedShipAssetScale};
}
inline pirate::fixed_ship::HullSection WarshipAuthoringProfileAtZ(float sourceZ)
{
    // Original station widths precede tumblehome; generated section widths are
    // the widest mesh vertex and cannot reconstruct the upper hull by scaling.
    static constexpr pirate::fixed_ship::HullSection rows[]={
        {-12.8f,2.10f,1.62f,5.62f},{-11.9f,2.80f,.38f,5.18f},
        {-10.6f,3.35f,-.72f,4.76f},{-8.6f,3.85f,-1.88f,4.28f},
        {-6,4.15f,-2.68f,3.86f},{-3,4.32f,-3.04f,3.48f},
        {0,4.30f,-3.14f,3.32f},{3,4.10f,-3.08f,3.30f},
        {6,3.65f,-2.74f,3.46f},{8.6f,3.05f,-2.10f,3.76f},
        {10.8f,2.35f,-1.10f,4.16f},{12.4f,1.55f,.18f,4.62f},
        {13.4f,.78f,1.32f,5.06f},{14.1f,.14f,2.62f,5.40f}};
    if(sourceZ<=rows[0].forward)return rows[0];
    for(size_t i=1;i<std::size(rows);++i)if(sourceZ<=rows[i].forward) {
        const float t=(sourceZ-rows[i-1].forward)/(rows[i].forward-rows[i-1].forward);
        return {sourceZ,rows[i-1].halfWidth+(rows[i].halfWidth-rows[i-1].halfWidth)*t,
            rows[i-1].bottom+(rows[i].bottom-rows[i-1].bottom)*t,
            rows[i-1].top+(rows[i].top-rows[i-1].top)*t};
    }
    return rows[std::size(rows)-1];
}
inline float WarshipProfileHalfWidthAtHeight(float sourceZ,float sourceY)
{
    const auto profile=WarshipAuthoringProfileAtZ(sourceZ);
    const float fraction=std::clamp((sourceY-profile.bottom)/(profile.top-profile.bottom),0.0f,1.0f);
    // CROSS=37 in the source: preserve its planar cross-section segments.
    constexpr float step=3.14159265358979323846f/36.0f;
    const int segment=std::min(17,static_cast<int>(std::acos(1.0f-fraction)/step));
    const float a=segment*step,b=(segment+1)*step;
    const auto width=[&](float angle) {
        const float h=1-std::cos(angle);
        const float t=std::clamp((h-.70f)/.30f,0.0f,1.0f);
        return profile.halfWidth*std::sin(angle)*(1-.13f*t*t*(3-2*t));
    };
    const float t=std::clamp((fraction-(1-std::cos(a)))/(std::cos(a)-std::cos(b)),0.0f,1.0f);
    return width(a)+(width(b)-width(a))*t;
}
inline float ShipHullDeckHalfWidthAtZ(ShipHullKind kind,float localZ)
{
    if(kind==ShipHullKind::Warship) {
        const auto profile=WarshipAuthoringProfileAtZ(localZ/kFixedShipAssetScale);
        return profile.halfWidth*.87f*kFixedShipAssetScale;
    }
    return ShipHullSectionAtZ(kind,localZ).halfWidth;
}
inline pirate::fixed_ship::Point ShipHullBoardingDeck(ShipHullKind kind,int side)
{
    if(kind==ShipHullKind::Warship) {const auto p=side<0?pirate::warship::kBoardingDeck_port:pirate::warship::kBoardingDeck_starboard;return {p.x,p.y,p.z};}
    const auto p=pirate::fixed_ship::kBoardingDeck;return {p.x*side,p.y,p.z};
}
inline pirate::fixed_ship::Point ShipHullBoardingTop(ShipHullKind kind,int side)
{
    if(kind==ShipHullKind::Warship) {const auto p=side<0?pirate::warship::kBoardingTop_port:pirate::warship::kBoardingTop_starboard;return {p.x,p.y,p.z};}
    const auto p=pirate::fixed_ship::kBoardingLadder;return {p.x*side,p.y,p.z};
}
inline pirate::fixed_ship::Point ShipHullBoardingLower(ShipHullKind kind,int side)
{
    if(kind==ShipHullKind::Warship) {const auto p=side<0?pirate::warship::kBoardingLower_port:pirate::warship::kBoardingLower_starboard;return {p.x,p.y,p.z};}
    const auto p=pirate::fixed_ship::kBoardingLower;return {p.x*side,p.y,p.z};
}
inline float ShipHullBoardingRungSpacing(ShipHullKind kind)
{return kind==ShipHullKind::Warship?pirate::warship::kBoardingRungSpacing:pirate::fixed_ship::kBoardingRungSpacing;}
inline float ShipHullBoardingClearWidth(ShipHullKind kind)
{return kind==ShipHullKind::Warship?pirate::warship::kBoardingClearWidth:pirate::fixed_ship::kBoardingClearWidth;}
inline pirate::fixed_ship::Obstacle ShipHullBoardingGateObstacle(ShipHullKind kind,int side,bool open)
{
    if(kind!=ShipHullKind::Warship)return FixedShipBoardingGateObstacle(side,open);
    // The authored gate is a vertical section across the boarding opening.
    // Open rotates it around its aft edge, matching the render transform.
    const auto deck=ShipHullBoardingDeck(kind,side);
    const float x=(std::abs(deck.x)+.70f)*.96f;
    const float halfZ=.59f,halfY=.58f,centerY=deck.y+.68f;
    const float angle=open?pirate::ship_boarding::kGateOpenYawStarboard*side:0;
    const float hingeZ=deck.z-halfZ;
    return {{x*side+halfZ*std::sin(angle),centerY,hingeZ+halfZ*std::cos(angle)},
        {.045f,halfY,halfZ},angle};
}
