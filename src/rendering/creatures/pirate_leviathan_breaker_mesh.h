#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Small immutable, self-authored water sheets. Include after CpuMesh.
// Local X spans [-.5,.5], Y is up, Z is the direction of the breaking wave.
// The two broad faces share every perimeter vertex with their closing strips;
// there are no alpha-cut holes, overlapping caps or rounded water columns.
namespace PirateColossusTest::BreakerMesh
{
inline XMFLOAT3 LipTip() { return {0,.32f,.38f}; }

namespace Detail
{
inline constexpr float Tau=6.28318530718f;
enum class Shape { Root, Lip, Fragment };

inline XMFLOAT3 Subtract(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline XMFLOAT3 Cross(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }

inline void Quad(CpuMesh& mesh,std::uint16_t a,std::uint16_t b,
    std::uint16_t c,std::uint16_t d)
{ mesh.indices.insert(mesh.indices.end(),{a,b,c,a,c,d}); }

inline XMFLOAT3 Point(Shape shape,float x,float v,float side,int variant)
{
    // Exact matching seam coordinates avoid reciprocal-sqrt rounding from
    // the two different endpoint tangents creating a thin visible crack.
    if(shape==Shape::Root&&v==1.0f)return {x,.62f,.10f+side*.030f};
    if(shape==Shape::Lip&&v==0.0f)return {x,0,side*.030f};
    const float phase=float(static_cast<unsigned>(variant)%3u)*1.91f;
    // A gentle uneven band, never a Gaussian dome or a row of round peaks.
    // The squared envelope has zero value AND derivative at both seam rows.
    const float wave=std::sin(x*Tau+phase)-std::sin(phase);
    const float envelope=v*v*(1-v)*(1-v);
    const float derivative=2*v*(1-v)*(1-2*v);
    float y,z,dy,dz,thickness;
    if(shape==Shape::Root)
    {
        y=.62f*v+.32f*wave*envelope;
        z=.10f*(2*v-v*v)+.12f*wave*envelope;
        dy=.62f+.32f*wave*derivative;
        dz=.20f*(1-v)+.12f*wave*derivative;
        thickness=.030f+.130f*(1-v)*(1-v);
    }
    else
    {
        // Rise first, then reach forward. The thin lip is animated about X
        // by the renderer; this source does not already fold into a tube.
        y=.32f*(2*v-v*v)+.12f*wave*envelope;
        z=.38f*v*v+.08f*wave*envelope;
        dy=.64f*(1-v)+.12f*wave*derivative;
        dz=.76f*v+.08f*wave*derivative;
        thickness=.006f+.024f*(1-v)*std::sqrt(1-v);
        if(shape==Shape::Fragment)
        {
            // A detached torn sheet, with a mildly uneven leading edge.
            // Keep the mid-X tip on the same centreline as LipTip().
            y+=.018f*wave*v*v;
            z+=.024f*wave*v*v;
            dy+=.036f*wave*v;
            dz+=.048f*wave*v;
            thickness*=.48f;
        }
    }
    const float inverse=1.0f/std::sqrt(dy*dy+dz*dz);
    y-=side*thickness*dz*inverse;
    z+=side*thickness*dy*inverse;
    if(shape==Shape::Fragment)
    {
        // Fragment placement denotes its centre, unlike the hinged Lip.
        y-=.16f;z-=.19f;
    }
    return {x,y,z};
}

inline void EncodeNormals(CpuMesh& mesh)
{
    // Closed, consistently wound strips. The signed-volume guard keeps
    // outward normals if an authored profile changes its orientation later.
    double volume=0;
    for(std::size_t triangle=0;triangle<mesh.indices.size();triangle+=3)
    {
        const auto& a=mesh.vertices[mesh.indices[triangle]].position;
        const auto& b=mesh.vertices[mesh.indices[triangle+1]].position;
        const auto& c=mesh.vertices[mesh.indices[triangle+2]].position;
        const auto cross=Cross(b,c);
        volume+=double(a.x)*cross.x+double(a.y)*cross.y+double(a.z)*cross.z;
    }
    if(volume<0)
        for(std::size_t triangle=0;triangle<mesh.indices.size();triangle+=3)
            std::swap(mesh.indices[triangle+1],mesh.indices[triangle+2]);

    std::vector<XMFLOAT3> normals(mesh.vertices.size(),XMFLOAT3{0,0,0});
    for(std::size_t triangle=0;triangle<mesh.indices.size();triangle+=3)
    {
        const auto a=mesh.indices[triangle],b=mesh.indices[triangle+1],c=mesh.indices[triangle+2];
        const auto normal=Cross(Subtract(mesh.vertices[b].position,mesh.vertices[a].position),
            Subtract(mesh.vertices[c].position,mesh.vertices[a].position));
        for(const auto index:{a,b,c})
        {
            normals[index].x+=normal.x;
            normals[index].y+=normal.y;
            normals[index].z+=normal.z;
        }
    }
    for(std::size_t i=0;i<mesh.vertices.size();++i)
    {
        const auto& n=normals[i];
        const float length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
        if(length<=1e-8f)
        {
            mesh.vertices[i].color={.5f,1,.5f,1};
            continue;
        }
        const float inverse=1.0f/length;
        // Closed softWaterParticle surfaces decode local normals from RGB.
        mesh.vertices[i].color={.5f+.5f*n.x*inverse,.5f+.5f*n.y*inverse,
            .5f+.5f*n.z*inverse,1};
    }
}

inline CpuMesh Make(Shape shape,int variant)
{
    const int across=shape==Shape::Fragment ? 8 : 12;
    const int rows=shape==Shape::Fragment ? 6 : 8;
    const int faceVertices=(across+1)*(rows+1);
    CpuMesh mesh;
    mesh.vertices.reserve(2*faceVertices);
    mesh.indices.reserve((4*across*rows+4*across+4*rows)*3);
    const auto index=[=](int face,int x,int row)
    {return static_cast<std::uint16_t>(face*faceVertices+x*(rows+1)+row);};
    for(int face=0;face<2;++face)
        for(int x=0;x<=across;++x)
            for(int row=0;row<=rows;++row)
            {
                const float u=float(x)/float(across),v=float(row)/float(rows);
                mesh.vertices.push_back({Point(shape,u-.5f,v,face==0 ? 1.0f : -1.0f,variant),
                    {.5f,.5f,.5f,1},{u,v},{0,2}});
            }
    for(int x=0;x<across;++x)
        for(int row=0;row<rows;++row)
        {
            Quad(mesh,index(0,x,row),index(0,x+1,row),index(0,x+1,row+1),index(0,x,row+1));
            Quad(mesh,index(1,x,row),index(1,x,row+1),index(1,x+1,row+1),index(1,x+1,row));
        }
    // Bottom/top and both end caps use the exact face boundary indices.
    // Strip caps remain valid for the curved thin section; no centre fan
    // crosses the hollow side of a bent lip.
    for(int x=0;x<across;++x)
    {
        Quad(mesh,index(0,x,0),index(1,x,0),index(1,x+1,0),index(0,x+1,0));
        Quad(mesh,index(0,x,rows),index(0,x+1,rows),index(1,x+1,rows),index(1,x,rows));
    }
    for(int row=0;row<rows;++row)
    {
        Quad(mesh,index(0,0,row),index(0,0,row+1),index(1,0,row+1),index(1,0,row));
        Quad(mesh,index(0,across,row),index(1,across,row),index(1,across,row+1),index(0,across,row+1));
    }
    EncodeNormals(mesh);
    return mesh;
}
}

// 234 vertices / 464 triangles each. Root's last centre row is (.62,.10),
// constant across X; half thickness there is .030 along Z. Lip's first row
// is identical around (0,0), so translation by (0,.62,.10) joins them.
inline CpuMesh Root(int variant) { return Detail::Make(Detail::Shape::Root,variant); }
inline CpuMesh Lip(int variant) { return Detail::Make(Detail::Shape::Lip,variant); }
// 126 vertices / 248 triangles; already translated by (0,-.16,-.19).
inline CpuMesh Fragment(int variant) { return Detail::Make(Detail::Shape::Fragment,variant); }
}
