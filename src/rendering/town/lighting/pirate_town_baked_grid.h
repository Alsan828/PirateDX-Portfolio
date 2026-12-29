#pragma once

// Refine each source cell into eight children. Each child keeps a stable
// subsequence of its parent so overlapping charts retain first-match priority.
namespace TownBakedGrid
{
struct Audit { bool applied=false; size_t references=0,rejected=0; };
struct Bounds { double lo[3],hi[3]; };
template<class Chart> Bounds ChartBounds(const Chart& c)
{
    const double u[]={c.uExtent.x,c.uExtent.y,c.uExtent.z};
    const double v[]={c.vExtent.x,c.vExtent.y,c.vExtent.z};
    const double n[]={c.normalLayer.x,c.normalLayer.y,c.normalLayer.z};
    const double o[]={c.originTolerance.x,c.originTolerance.y,c.originTolerance.z};
    double vxN[3],nxU[3],uxV[3];
    for(int a=0;a<3;++a){int b=(a+1)%3,d=(a+2)%3;
        vxN[a]=v[b]*n[d]-v[d]*n[b];nxU[a]=n[b]*u[d]-n[d]*u[b];uxV[a]=u[b]*v[d]-u[d]*v[b];}
    const double det=u[0]*vxN[0]+u[1]*vxN[1]+u[2]*vxN[2];
    if(!std::isfinite(det)||std::abs(det)<.99)throw std::runtime_error("Invalid chart basis");
    Bounds box;
    for(int a=0;a<3;++a){box.lo[a]=1e30;box.hi[a]=-1e30;}
    // Invert the actual (nearly orthonormal) basis, not an idealized rotation.
    for(int corner=0;corner<8;++corner)for(int a=0;a<3;++a)
    {
        const double x=o[a]+(vxN[a]*((corner&1)?c.uExtent.w:0)+
            nxU[a]*((corner&2)?c.vExtent.w:0)+
            uxV[a]*((corner&4)?c.originTolerance.w:-c.originTolerance.w))/det;
        box.lo[a]=std::min(box.lo[a],x-.03125);box.hi[a]=std::max(box.hi[a],x+.03125);
    }
    return box;
}
template<class Chart,class Cell,class Grid> Audit Refine(bool requested,
    uint32_t& nx,uint32_t& ny,uint32_t& nz,Grid& grid,
    const std::vector<Chart>& charts,std::vector<Cell>& cells,std::vector<uint32_t>& indices)
{
    Audit audit;
    if(!requested||grid.w!=2.f||!nx||!ny||!nz||uint64_t(nx)*ny*nz*48>8000000)return audit;
    const double minimum[]={grid.x,grid.y,grid.z};
    for(double value:minimum)if(!std::isfinite(value)||std::abs(value)>512||value!=std::floor(value))return audit;
    for(const auto& c:charts){const auto o=c.originTolerance;
        if(std::abs(o.x)>1024||std::abs(o.y)>1024||std::abs(o.z)>1024||c.uExtent.w>2048||c.vExtent.w>2048)return audit;}
    if(cells.size()!=uint64_t(nx)*ny*nz*6)return audit;
    for(const auto& c:cells)if(c.offset>indices.size()||c.count>indices.size()-c.offset)return audit;
    for(auto index:indices)if(index>=charts.size())return audit;
    try
    {
        std::vector<Bounds> bounds;bounds.reserve(charts.size());
        for(const auto& c:charts)bounds.push_back(ChartBounds(c));
        const uint32_t dx=nx*2,dy=ny*2,dz=nz*2;
        std::vector<Cell> refined(uint64_t(dx)*dy*dz*6);
        std::vector<uint32_t> refs;refs.reserve(indices.size()*4);
        for(uint32_t z=0;z<dz;++z)for(uint32_t y=0;y<dy;++y)for(uint32_t x=0;x<dx;++x)
            for(uint32_t direction=0;direction<6;++direction)
            {
                const auto& parent=cells[((z/2*ny+y/2)*nx+x/2)*6+direction];
                auto& child=refined[((z*dy+y)*dx+x)*6+direction];child.offset=uint32_t(refs.size());
                const double low[]={minimum[0]+x,minimum[1]+y,minimum[2]+z};
                for(uint32_t i=0;i<parent.count;++i)
                {
                    const auto index=indices[parent.offset+i];const auto& box=bounds[index];bool hit=true;
                    for(int a=0;a<3;++a)if(box.hi[a]<low[a]||box.lo[a]>low[a]+1)hit=false;
                    if(!hit){++audit.rejected;continue;}
                    if(refs.size()>=8000000)return Audit{};
                    refs.push_back(index);++child.count;
                }
            }
        audit.references=refs.size();cells.swap(refined);indices.swap(refs);
        nx=dx;ny=dy;nz=dz;grid.w=1; audit.applied=true;
    }
    catch(const std::exception&) { return Audit{}; }
    return audit;
}
}
