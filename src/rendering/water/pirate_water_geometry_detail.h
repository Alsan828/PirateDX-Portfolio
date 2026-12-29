#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Independent visual budget. No wave height, phase, buoyancy or saved scene
// is modified. Upper bits stay exactly representable in the existing float CB.
namespace WaterGeometryDetail
{
struct Settings {bool geometry=true,pixelNormals=false;int cap=6,range=2;bool opticalBandReuse=true,cameraBudget=false;}; // 2026-11-19: exact band reuse default ON
inline Settings settings{};
inline Settings Legacy(){return {false,false,6,2};}
inline bool Same(const Settings& a,const Settings& b)
{return a.geometry==b.geometry&&a.pixelNormals==b.pixelNormals&&a.cap==b.cap&&a.range==b.range&&a.opticalBandReuse==b.opticalBandReuse&&a.cameraBudget==b.cameraBudget;}
inline bool Valid(const Settings& s){return s.cap>=1&&s.cap<=8&&s.range>=0&&s.range<=3;}
inline bool IsDefault(){return Same(settings,Settings{});}
inline void Reset(){settings={};}
inline unsigned Packed()
{
    const unsigned cap=settings.geometry?unsigned(std::clamp(settings.cap,1,8)):0u;
    return (cap<<16u)|(settings.pixelNormals?(1u<<21u):0u)|(unsigned(std::clamp(settings.range,0,3))<<22u);
}
inline constexpr const char* keys[]={"waterGeometry.enabled","waterGeometry.pixelNormals","waterGeometry.cap","waterGeometry.range","waterGeometry.opticalBandReuse","waterGeometry.cameraBudget"};
inline constexpr const char* labels[]={"Near-wave geometric detail","Per-pixel wave-field normals","Near-wave tessellation cap","Near-wave radius index","Reuse optical wave bands (trial)","Full camera water budget (trial)"};
inline std::array<double,6> Values(const Settings& s){return {s.geometry?1.0:0.0,s.pixelNormals?1.0:0.0,double(s.cap),double(s.range),s.opticalBandReuse?1.0:0.0,s.cameraBudget?1.0:0.0};}
inline bool ValidValues(const std::array<double,6>& v)
{
    for(double x:v)if(!std::isfinite(x)||x!=std::floor(x))return false;
    return (v[0]==0||v[0]==1)&&(v[1]==0||v[1]==1)&&v[2]>=1&&v[2]<=8&&v[3]>=0&&v[3]<=3&&(v[4]==0||v[4]==1)&&(v[5]==0||v[5]==1);
}
inline Settings FromValues(const std::array<double,6>& v){return {v[0]!=0,v[1]!=0,int(v[2]),int(v[3]),v[4]!=0,v[5]!=0};}
}

// 2026-11-19 near-water optimization switches (runtime, no CB layout change).
namespace NearWaterOpt
{
inline constexpr float kDefaultScreenEdgePx = 2.0f; // 2026-11-19 default (user-tested candidate set)
inline float screenEdgePx = kDefaultScreenEdgePx; // 0 = original local tessellation
inline constexpr bool kDefaultWakeCoverageOnly = true; // 2026-11-19 default (user-tested)
inline bool wakeCoverageOnly = kDefaultWakeCoverageOnly;
inline int abState = -1;              // audit A/B alternation tag only
inline constexpr bool kDefaultExactVertexGuards = true; // 2026-11-19 default (exact)
inline bool exactVertexGuards = kDefaultExactVertexGuards; // exact per-vertex early-outs
inline bool visualFreeze = false;     // audit frozen-frame visual comparison only
inline constexpr bool kDefaultCompactShipEdge = true; // 2026-11-19 default (user-tested)
inline bool compactShipEdge = kDefaultCompactShipEdge;
inline bool IsDefault(){return screenEdgePx==kDefaultScreenEdgePx&&wakeCoverageOnly==kDefaultWakeCoverageOnly&&compactShipEdge==kDefaultCompactShipEdge&&exactVertexGuards==kDefaultExactVertexGuards;}
inline void Reset(){screenEdgePx=kDefaultScreenEdgePx;wakeCoverageOnly=kDefaultWakeCoverageOnly;compactShipEdge=kDefaultCompactShipEdge;exactVertexGuards=kDefaultExactVertexGuards;}
}
