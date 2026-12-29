#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Conservative broad phase for the existing projected segment test. Other
// bounds use the ORIGINAL float +/- .001 expressions; the query keeps its
// original bounds. Returned IDs are sorted, preserving the original j order.
namespace PirateContactPairs
{
class Index
{
    struct Bounds {float minX,maxX,minZ,maxZ;};
    struct Range {int x0,x1,z0,z1;};
    double originX=0,originZ=0,cellSize=1;
    int columns=0,rows=0;
    std::vector<Bounds> bounds;
    std::vector<Range> ranges;
    std::vector<std::uint32_t> counts,offsets,cursors,entries,seen,candidates;
    std::uint32_t epoch=0;
    int Cell(double value,double origin,int extent) const
    {
        const double scaled=(value-origin)/cellSize;
        if(scaled<=0)return 0;
        if(scaled>=extent-1)return extent-1;
        return static_cast<int>(std::floor(scaled));
    }
    Range Cells(const Bounds& b,bool pad) const
    {
        Range r{Cell(b.minX,originX,columns),Cell(b.maxX,originX,columns),
            Cell(b.minZ,originZ,rows),Cell(b.maxZ,originZ,rows)};
        // One extra cell makes boundary rounding conservative too.
        if(pad){r.x0=std::max(0,r.x0-1);r.x1=std::min(columns-1,r.x1+1);
            r.z0=std::max(0,r.z0-1);r.z1=std::min(rows-1,r.z1+1);}
        return r;
    }
public:
    template<class Segments> bool Build(const Segments& raw)
    {
        columns=rows=0;
        // Tiny/dense/invalid inputs retain the original complete enumeration.
        if(raw.size()<64||raw.size()>65536)return false;
        bounds.resize(raw.size());ranges.resize(raw.size());
        double loX=0,hiX=0,loZ=0,hiZ=0;
        for(std::size_t i=0;i<raw.size();++i){
            const auto& s=raw[i];
            if(!std::isfinite(s.a.x)||!std::isfinite(s.b.x)||
                !std::isfinite(s.a.z)||!std::isfinite(s.b.z))return false;
            const Bounds b{std::min(s.a.x,s.b.x),std::max(s.a.x,s.b.x),
                std::min(s.a.z,s.b.z),std::max(s.a.z,s.b.z)};
            bounds[i]=b;
            const Bounds expanded{b.minX-.001f,b.maxX+.001f,b.minZ-.001f,b.maxZ+.001f};
            if(!std::isfinite(expanded.minX)||!std::isfinite(expanded.maxX)||
                !std::isfinite(expanded.minZ)||!std::isfinite(expanded.maxZ))return false;
            if(!i){loX=expanded.minX;hiX=expanded.maxX;loZ=expanded.minZ;hiZ=expanded.maxZ;}
            else {loX=std::min(loX,double(expanded.minX));hiX=std::max(hiX,double(expanded.maxX));
                loZ=std::min(loZ,double(expanded.minZ));hiZ=std::max(hiZ,double(expanded.maxZ));}
        }
        const double width=hiX-loX,depth=hiZ-loZ;
        cellSize=std::max({std::sqrt(std::max(1.e-6,width*depth)/raw.size())*2,
            width/64,depth/64,.01});
        if(!std::isfinite(cellSize)||cellSize<=0)return false;
        originX=loX;originZ=loZ;
        columns=std::min(64,1+static_cast<int>(width/cellSize));
        rows=std::min(64,1+static_cast<int>(depth/cellSize));
        counts.assign(static_cast<std::size_t>(columns)*rows,0);
        std::size_t total=0;
        for(std::size_t i=0;i<bounds.size();++i){
            const auto& b=bounds[i];
            const auto r=Cells({b.minX-.001f,b.maxX+.001f,b.minZ-.001f,b.maxZ+.001f},false);
            ranges[i]=r;
            total+=static_cast<std::size_t>(r.x1-r.x0+1)*(r.z1-r.z0+1);
            if(total>262144||total>raw.size()*64)return false;
            for(int z=r.z0;z<=r.z1;++z)for(int x=r.x0;x<=r.x1;++x)++counts[z*columns+x];
        }
        if(*std::max_element(counts.begin(),counts.end())>raw.size()/2)return false;
        offsets.resize(counts.size()+1);offsets[0]=0;
        for(std::size_t i=0;i<counts.size();++i)offsets[i+1]=offsets[i]+counts[i];
        cursors=offsets;entries.resize(total);
        for(std::size_t i=0;i<ranges.size();++i){const auto r=ranges[i];
            for(int z=r.z0;z<=r.z1;++z)for(int x=r.x0;x<=r.x1;++x)
                entries[cursors[z*columns+x]++]=static_cast<std::uint32_t>(i);}
        seen.assign(raw.size(),0);epoch=0;candidates.reserve(raw.size());
        return true;
    }
    const std::vector<std::uint32_t>& Query(std::size_t i)
    {
        if(++epoch==0){std::fill(seen.begin(),seen.end(),0);epoch=1;}
        candidates.clear();const auto r=Cells(bounds[i],true);
        for(int z=r.z0;z<=r.z1;++z)for(int x=r.x0;x<=r.x1;++x){
            const auto cell=z*columns+x;
            for(auto k=offsets[cell];k<offsets[cell+1];++k){const auto id=entries[k];
                if(seen[id]!=epoch){seen[id]=epoch;candidates.push_back(id);}}
        }
        std::sort(candidates.begin(),candidates.end());
        return candidates;
    }
    std::size_t References() const {return entries.size();}
};
}
