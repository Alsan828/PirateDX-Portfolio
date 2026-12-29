#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

// One closed, irregular volume per simulated water fragment. No circular
// skirts, curled sheets or fixed groups of petals remain in these meshes.
// X/Z stay approximately inside [-.5,.5], Y is [0,1], mass near Y=.45.
// Include after CpuMesh; generation belongs only to scene preparation.
namespace PirateSkyRavager::BreachMesh
{
inline constexpr unsigned VariantCount=3;
inline constexpr std::size_t MaximumVertices=2048,MaximumTriangles=4096;
inline constexpr unsigned FragmentRings=11,FragmentSides=12;
inline constexpr std::size_t FragmentVertices=FragmentRings*(FragmentSides+1)+2;
inline constexpr std::size_t FragmentTriangles=2*FragmentRings*FragmentSides;
inline constexpr std::size_t CoreVertices=FragmentVertices,CoreTriangles=FragmentTriangles;
inline constexpr std::size_t EntryVertices=FragmentVertices,EntryTriangles=FragmentTriangles;
static_assert(CoreVertices<MaximumVertices&&EntryVertices<MaximumVertices&&
    CoreTriangles<MaximumTriangles&&EntryTriangles<MaximumTriangles&&MaximumVertices<65536);
inline constexpr float Tau=6.28318530718f;
using Point=XMFLOAT3;
inline Point Add(Point a,Point b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Point Sub(Point a,Point b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Point Mul(Point a,float b){return {a.x*b,a.y*b,a.z*b};}
inline float Dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Point Cross(Point a,Point b)
{return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Point Unit(Point p,Point fallback={0,1,0})
{const float q=Dot(p,p);return std::isfinite(q)&&q>1.e-12f?Mul(p,1/std::sqrt(q)):fallback;}
struct Curve
{
    Point a{},b{},c{},d{};
    Point Position(float t)const {
        const float u=1-t;
        return Add(Add(Mul(a,u*u*u),Mul(b,3*u*u*t)),Add(Mul(c,3*u*t*t),Mul(d,t*t*t)));
    }
};
struct Builder
{
    CpuMesh mesh;
    std::vector<std::array<std::uint16_t,2>> seams;
    Builder(){mesh.vertices.reserve(FragmentVertices);mesh.indices.reserve(FragmentTriangles*3);}
    std::uint16_t Vertex(Point p,float u,float v) {
        if(mesh.vertices.size()>=MaximumVertices)throw std::runtime_error("Sky breach mesh vertex budget exceeded");
        const auto index=static_cast<std::uint16_t>(mesh.vertices.size());
        mesh.vertices.push_back({p,{.5f,1,.5f,1},{u,v},{0,3}});
        return index;
    }
    void Triangle(std::uint16_t a,std::uint16_t b,std::uint16_t c) {
        if(mesh.indices.size()+3>MaximumTriangles*3)throw std::runtime_error("Sky breach mesh triangle budget exceeded");
        mesh.indices.insert(mesh.indices.end(),{a,b,c});
    }
    void Quad(std::uint16_t a,std::uint16_t b,std::uint16_t c,std::uint16_t d)
    {Triangle(a,b,c);Triangle(a,c,d);}
    void Fragment(const Curve& centreline,float width,float depth,float phase,float shoulder) {
        // A single connected skin with two unequal bulges, a thick middle
        // and tapering tips. The bulges deform the same surface rather than
        // intersecting added beads, tubes or thin leaf-shaped branches.
        const auto first=static_cast<std::uint16_t>(mesh.vertices.size());
        for(unsigned ring=0;ring<FragmentRings;++ring) {
            const float t=float(ring+1)/float(FragmentRings+1);
            const auto centre=centreline.Position(t);
            const float envelope=std::pow(std::sin(Tau*.5f*t),.68f);
            const float profile=envelope*(1-.30f*t);
            const float lower=(t-(.31f+.025f*std::sin(phase)))/.13f;
            const float upper=(t-(.61f+.035f*std::cos(phase)))/.11f;
            const float lowerBulge=.075f*shoulder*std::exp(-lower*lower);
            const float upperBulge=.055f*shoulder*std::exp(-upper*upper);
            const auto begin=static_cast<std::uint16_t>(mesh.vertices.size());
            for(unsigned side=0;side<=FragmentSides;++side) {
                const float angle=side==FragmentSides?0.0f:Tau*float(side)/float(FragmentSides);
                const float twist=phase+t*1.35f;
                const float rough=1+.14f*std::sin(angle*3+twist)+
                    .09f*std::cos(angle*5-phase-t*4)+.05f*std::sin(angle*2+phase-t*7);
                const float lowerLobe=std::pow(std::max(0.0f,std::cos(angle-phase-.25f)),6.0f);
                const float upperLobe=std::pow(std::max(0.0f,std::cos(angle-phase-2.45f)),8.0f);
                const float bulge=lowerBulge*lowerLobe+upperBulge*upperLobe;
                // Ring heights vary slightly across the surface, but their
                // spacing remains strictly positive; no folded/inverted lip.
                const float y=centre.y+.014f*envelope*std::sin(angle*3+phase+t*3);
                Vertex({centre.x+(width*profile*rough+bulge)*std::cos(angle),y,
                    centre.z-(depth*profile*rough+bulge*.83f)*std::sin(angle)},
                    float(side)/float(FragmentSides),t);
            }
            seams.push_back({begin,static_cast<std::uint16_t>(begin+FragmentSides)});
            if(ring)for(unsigned side=0;side<FragmentSides;++side) {
                const auto a=static_cast<std::uint16_t>(first+(ring-1)*(FragmentSides+1)+side);
                const auto b=static_cast<std::uint16_t>(a+1),d=static_cast<std::uint16_t>(a+FragmentSides+1);
                Quad(a,b,static_cast<std::uint16_t>(d+1),d);
            }
        }
        // Point caps continue the taper; there is no flat sawn pipe end.
        const auto bottom=Vertex(centreline.a,.5f,0),top=Vertex(centreline.d,.5f,1);
        const auto last=static_cast<std::uint16_t>(first+(FragmentRings-1)*(FragmentSides+1));
        for(unsigned side=0;side<FragmentSides;++side) {
            Triangle(bottom,static_cast<std::uint16_t>(first+side+1),static_cast<std::uint16_t>(first+side));
            Triangle(top,static_cast<std::uint16_t>(last+side),static_cast<std::uint16_t>(last+side+1));
        }
    }
    CpuMesh Finish() {
        // Area-weighted normals preserve real volume under the existing
        // ImpactWater cofactor transform. Weld the duplicated UV seam only.
        std::vector<Point> normals(mesh.vertices.size(),Point{});
        for(std::size_t i=0;i<mesh.indices.size();i+=3) {
            const auto a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
            const auto n=Cross(Sub(mesh.vertices[b].position,mesh.vertices[a].position),
                Sub(mesh.vertices[c].position,mesh.vertices[a].position));
            normals[a]=Add(normals[a],n);normals[b]=Add(normals[b],n);normals[c]=Add(normals[c],n);
        }
        for(const auto& seam:seams) {
            const auto n=Add(normals[seam[0]],normals[seam[1]]);
            normals[seam[0]]=normals[seam[1]]=n;
        }
        for(std::size_t i=0;i<normals.size();++i) {
            const auto n=Unit(normals[i]);
            mesh.vertices[i].color={.5f+.5f*n.x,.5f+.5f*n.y,.5f+.5f*n.z,1};
        }
        return std::move(mesh);
    }
};
inline CpuMesh Entry(unsigned variant)
{
    Builder b;
    const auto shape=variant%VariantCount;
    const float phase=float(shape)*1.93f;
    // Concentrated, uneven chunks displaced near the impact. Their own
    // simulation supplies rise and fall, not a blooming radial scale curve.
    constexpr std::array<Curve,VariantCount> paths{{
        {{-.025f,0,-.035f},{-.065f,.32f,-.045f},{.035f,.67f,.065f},{.055f,1,.12f}},
        {{.015f,0,-.045f},{.070f,.32f,-.025f},{-.045f,.67f,.095f},{-.065f,1,.16f}},
        {{-.020f,0,-.025f},{-.015f,.32f,-.065f},{.085f,.67f,.045f},{.100f,1,.10f}}
    }};
    b.Fragment(paths[shape],.31f+.015f*std::sin(phase),.27f+.015f*std::cos(phase),phase,.90f);
    return b.Finish();
}
inline CpuMesh Core(unsigned variant)
{
    Builder b;
    const auto shape=variant%VariantCount;
    const float phase=float(shape)*1.93f+.72f;
    // Slightly more pulled out water at breach, still a solid irregular
    // cross-section all the way round and no complete fan or hollow crown.
    constexpr std::array<Curve,VariantCount> paths{{
        {{-.035f,0,-.060f},{-.075f,.32f,-.015f},{.035f,.67f,.095f},{.115f,1,.22f}},
        {{.030f,0,-.055f},{.075f,.32f,-.055f},{-.025f,.67f,.120f},{-.085f,1,.19f}},
        {{-.025f,0,-.065f},{.025f,.32f,-.045f},{.070f,.67f,.045f},{.025f,1,.25f}}
    }};
    b.Fragment(paths[shape],.30f+.016f*std::sin(phase),.265f+.018f*std::cos(phase),phase,1.10f);
    return b.Finish();
}
}
