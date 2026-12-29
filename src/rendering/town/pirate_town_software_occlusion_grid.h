#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Conservative inner coverage: a cell is an occluder only if all its corners
// (plus a raster rounding margin) lie inside an actual rendered triangle.
// The stored depth is the farthest triangle vertex, never an interpolated or
// historical estimate. Incomplete cells remain visible.
namespace TownOcclusionGrid
{
struct Point { double x, y, z; };
struct Triangle { std::array<Point, 3> p; double area = 0; };
class Grid
{
public:
    static constexpr int width = 128, height = 72;
    std::array<double, width * height> depth;
    Grid() { depth.fill(1.0); }
    static double Edge(const Point& a, const Point& b, double x, double y)
    { return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x); }
    void Rasterize(Triangle t, double marginX, double marginY)
    {
        double area=Edge(t.p[0],t.p[1],t.p[2].x,t.p[2].y);
        if (!std::isfinite(area) || std::abs(area)<1e-12) return;
        if (area<0) std::swap(t.p[1],t.p[2]);
        double left=1,right=-1,bottom=1,top=-1,z=0;
        for (const auto& p:t.p)
        {
            if (!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||p.z<0||p.z>=1) return;
            left=std::min(left,p.x);right=std::max(right,p.x);
            bottom=std::min(bottom,p.y);top=std::max(top,p.y);z=std::max(z,p.z);
        }
        if (right<=-1||left>=1||top<=-1||bottom>=1) return;
        const int x0=std::clamp(int(std::floor((std::max(-1.0,left)+1)*width*.5)),0,width-1);
        const int x1=std::clamp(int(std::floor((std::min(1.0,right)+1)*width*.5)),0,width-1);
        const int y0=std::clamp(int(std::floor((std::max(-1.0,bottom)+1)*height*.5)),0,height-1);
        const int y1=std::clamp(int(std::floor((std::min(1.0,top)+1)*height*.5)),0,height-1);
        for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x)
        {
            const double loX=2.0*x/width-1-marginX,hiX=2.0*(x+1)/width-1+marginX;
            const double loY=2.0*y/height-1-marginY,hiY=2.0*(y+1)/height-1+marginY;
            bool covered=true;
            for(int edge=0;edge<3&&covered;++edge)
                for(int corner=0;corner<4;++corner)
                    if(Edge(t.p[edge],t.p[(edge+1)%3],corner&1?hiX:loX,corner&2?hiY:loY)<=1e-10)
                    {covered=false;break;}
            if(covered) depth[y*width+x]=std::min(depth[y*width+x],z+0.0001);
        }
    }
    bool Occluded(double left,double bottom,double right,double top,double nearDepth) const
    {
        if(!std::isfinite(left)||!std::isfinite(bottom)||!std::isfinite(right)||!std::isfinite(top)||
            !std::isfinite(nearDepth)||left>right||bottom>top||nearDepth<=0||nearDepth>=1||
            right<=-1||left>=1||top<=-1||bottom>=1) return false;
        const int x0=std::clamp(int(std::floor((std::max(-1.0,left)+1)*width*.5)),0,width-1);
        const int x1=std::clamp(int(std::floor((std::min(1.0,right)+1)*width*.5)),0,width-1);
        const int y0=std::clamp(int(std::floor((std::max(-1.0,bottom)+1)*height*.5)),0,height-1);
        const int y1=std::clamp(int(std::floor((std::min(1.0,top)+1)*height*.5)),0,height-1);
        for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x)
            if(!(nearDepth>depth[y*width+x])) return false;
        return true;
    }
};
}
