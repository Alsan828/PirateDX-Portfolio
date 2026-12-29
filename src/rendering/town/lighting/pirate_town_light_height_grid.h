#pragma once

// Append height layers to the existing cell/index buffers. Base cells remain
// intact for sky/roof queries and receivers outside the finite layer range.
// Each derived list is a stable subsequence: accumulation order is unchanged.
namespace TownLightHeightGrid
{
inline constexpr int kMinimumY=-16, kStep=4, kLayers=24;
inline constexpr double kPad=1.0/16.0;
struct Audit { bool requested=false,applied=false;size_t references=0,rejected=0;const char* reason="off"; };
inline bool Reaches(double x,double y,double z,double radius,
    double left,double bottom,double back,double right,double top,double front)
{
    const double dx=std::max({left-kPad-x,x-right-kPad,0.0});
    const double dy=std::max({bottom-kPad-y,y-top-kPad,0.0});
    const double dz=std::max({back-kPad-z,z-front-kPad,0.0});
    return dx*dx+dy*dy+dz*dz <= (radius+kPad)*(radius+kPad);
}
inline Audit Derive(bool requested,TownWorldLightingConstants& data,
    std::vector<TownWorldCell>& cells,std::vector<uint32_t>& indices,
    const std::vector<TownWorldLight>& lights)
{
    Audit audit; audit.requested=requested;
    if(!requested)return audit;
    audit.reason="unsupported_grid";
    const size_t nx=data.gridDimensionsCounts.x,nz=data.gridDimensionsCounts.y,base=nx*nz;
    const double minimumX=data.gridMinimumCellEnabled.x,minimumZ=data.gridMinimumCellEnabled.y;
    if(!nx||!nz||nx>128||nz>128||cells.size()!=base||
        data.gridMinimumCellEnabled.z!=.25f||!std::isfinite(minimumX)||!std::isfinite(minimumZ)||
        std::abs(minimumX)>256||std::abs(minimumZ)>256)return audit;
    for(const auto& light:lights)
    {
        const auto p=light.positionRadius;
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||!std::isfinite(p.w)||
            std::abs(p.x)>256||std::abs(p.y)>256||std::abs(p.z)>256||p.w<1||p.w>32)return audit;
    }
    constexpr size_t budget=12000000;
    size_t references=0;
    for(const auto& cell:cells)
    {
        if(cell.lightOffset>indices.size()||cell.lightCount>indices.size()-cell.lightOffset||
            cell.lightCount>budget/kLayers-references)return audit;
        references+=cell.lightCount;
    }
    for(auto index:indices)if(index>=lights.size())return audit;
    if(indices.size()>budget-references*kLayers)return audit;
    try
    {
        auto derivedCells=cells;
        auto derivedIndices=indices;
        derivedCells.reserve(base*(kLayers+1));
        derivedIndices.reserve(indices.size()+references*kLayers);
        for(int layer=0;layer<kLayers;++layer)
            for(size_t z=0;z<nz;++z)for(size_t x=0;x<nx;++x)
            {
                const auto& parent=cells[z*nx+x];
                TownWorldCell child{static_cast<uint32_t>(derivedIndices.size()),0,parent.zoneOffset,parent.zoneCount};
                for(uint32_t n=0;n<parent.lightCount;++n)
                {
                    const auto index=indices[parent.lightOffset+n];const auto p=lights[index].positionRadius;
                    if(!Reaches(p.x,p.y,p.z,p.w,minimumX+x*4.0,kMinimumY+layer*kStep,minimumZ+z*4.0,
                        minimumX+(x+1)*4.0,kMinimumY+(layer+1)*kStep,minimumZ+(z+1)*4.0))
                    {++audit.rejected;continue;}
                    derivedIndices.push_back(index);++child.lightCount;
                }
                audit.references+=child.lightCount;derivedCells.push_back(child);
            }
        cells.swap(derivedCells);indices.swap(derivedIndices);
        data.shadowQuality.z=kLayers;
        audit.applied=true;audit.reason="applied";
    }
    catch(const std::bad_alloc&) {audit.reason="allocation_fallback";}
    return audit;
}
}
