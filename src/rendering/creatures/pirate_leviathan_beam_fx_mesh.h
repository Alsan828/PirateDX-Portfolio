#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Immutable, self-authored emission meshes. Local Y is always a path fraction
// in [0,1]; X/Z are radial coordinates. The focus mesh lies exactly at Y=0.
// No shader animation, textures, particles, or per-frame vertex upload.
namespace PirateColossusTest::BeamFxMesh
{
inline constexpr float Pi=3.14159265359f,Tau=Pi*2;
inline constexpr std::array<float,9> Rows{{0,.004f,.018f,.10f,.36f,.67f,.94f,.992f,1}};
inline constexpr std::array<float,9> EndFade{{0,.55f,1,1,1,1,1,.55f,0}};
inline constexpr std::array<float,5> Across{{-1,-.40f,0,.40f,1}};
inline constexpr std::array<float,5> SideFade{{0,.30f,1,.30f,0}};

inline void VertexAt(CpuMesh& mesh,float x,float y,float z,const XMFLOAT3& color,float alpha)
{
    mesh.vertices.push_back({{x,y,z},{color.x,color.y,color.z,alpha},{y,.5f},{8,0}});
}
inline void Quad(CpuMesh& mesh,std::uint16_t a,std::uint16_t b,
    std::uint16_t c,std::uint16_t d)
{
    mesh.indices.insert(mesh.indices.end(),{a,c,d,a,d,b});
}
inline void CrossRibbon(CpuMesh& mesh,float angle,float width,const XMFLOAT3& color,float alpha)
{
    const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
    const float cosine=std::cos(angle),sine=std::sin(angle);
    for(std::size_t row=0;row<Rows.size();++row)
        for(std::size_t column=0;column<Across.size();++column)
        {
            // The modest longitudinal variation is vertex coverage, not a
            // chain of disconnected flashes. Every layer remains continuous.
            const float body=.92f+.08f*std::sin(Rows[row]*Tau*3+angle);
            const float radial=Across[column]*width;
            VertexAt(mesh,radial*cosine,Rows[row],radial*sine,color,
                EndFade[row]*SideFade[column]*alpha*body);
        }
    for(std::uint16_t row=0;row+1<Rows.size();++row)
        for(std::uint16_t column=0;column+1<Across.size();++column)
        {
            const auto a=static_cast<std::uint16_t>(base+row*5+column);
            Quad(mesh,a,a+1,a+5,a+6);
        }
}
inline void Disc(CpuMesh& mesh,float y,float radius,const XMFLOAT3& color,float alpha)
{
    constexpr std::uint16_t sectors=32;
    constexpr std::array<float,4> radii{{.18f,.45f,.73f,1}};
    constexpr std::array<float,4> coverage{{.80f,.40f,.10f,0}};
    const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
    VertexAt(mesh,0,y,0,color,alpha);
    for(std::size_t ring=0;ring<radii.size();++ring)
        for(std::uint16_t sector=0;sector<sectors;++sector)
        {
            const float angle=Tau*float(sector)/float(sectors);
            VertexAt(mesh,std::cos(angle)*radii[ring]*radius,y,
                std::sin(angle)*radii[ring]*radius,color,coverage[ring]*alpha);
        }
    for(std::uint16_t sector=0;sector<sectors;++sector)
    {
        const auto next=static_cast<std::uint16_t>((sector+1)%sectors);
        mesh.indices.insert(mesh.indices.end(),{base,
            static_cast<std::uint16_t>(base+1+sector),static_cast<std::uint16_t>(base+1+next)});
        for(std::uint16_t ring=0;ring+1<radii.size();++ring)
        {
            const auto a=static_cast<std::uint16_t>(base+1+ring*sectors+sector);
            const auto b=static_cast<std::uint16_t>(base+1+ring*sectors+next);
            Quad(mesh,a,b,a+sectors,b+sectors);
        }
    }
}
inline CpuMesh Core()
{
    CpuMesh mesh;
    const XMFLOAT3 white{1,.97f,.85f};
    for(int plane=0;plane<3;++plane)
        CrossRibbon(mesh,float(plane)*Pi/3,.68f,white,.58f);
    // A faint cylindrical skin and two soft transverse sections keep the
    // core readable when all longitudinal sheets are viewed almost edge-on.
    constexpr std::uint16_t sectors=16;
    const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
    for(std::size_t row=0;row<Rows.size();++row)
        for(std::uint16_t sector=0;sector<=sectors;++sector)
        {
            const float angle=Tau*float(sector)/float(sectors);
            const float radius=.23f*(.94f+.06f*std::sin(Rows[row]*Tau*4));
            VertexAt(mesh,std::cos(angle)*radius,Rows[row],std::sin(angle)*radius,
                white,EndFade[row]*.12f);
        }
    for(std::uint16_t row=0;row+1<Rows.size();++row)
        for(std::uint16_t sector=0;sector<sectors;++sector)
        {
            const auto a=static_cast<std::uint16_t>(base+row*(sectors+1)+sector);
            Quad(mesh,a,a+1,a+sectors+1,a+sectors+2);
        }
    Disc(mesh,.018f,.50f,white,.24f);
    Disc(mesh,.982f,.50f,white,.24f);
    // 546 vertices / 896 triangles, safely below the uint16 index limit.
    return mesh;
}
inline CpuMesh Halo()
{
    CpuMesh mesh;
    const XMFLOAT3 gold{1,.68f,.25f};
    for(int plane=0;plane<3;++plane)
        CrossRibbon(mesh,float(plane)*Pi/3,1,gold,.28f);
    // Two thin, tapered helical streams are part of this one immutable mesh.
    // Rotating only its radial basis makes the pattern flow while Y stays put.
    constexpr std::uint16_t steps=96;
    for(int stream=0;stream<2;++stream)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        for(std::uint16_t step=0;step<=steps;++step)
        {
            const float y=float(step)/float(steps);
            const float angle=Tau*(y*5)+float(stream)*Pi;
            const float radius=.34f+.055f*std::sin(y*Tau*7+float(stream));
            const float end=std::min(1.0f,std::min(y,1-y)*24);
            for(int column=0;column<3;++column)
            {
                const float side=float(column-1)*.045f;
                VertexAt(mesh,std::cos(angle)*radius-std::sin(angle)*side,y,
                    std::sin(angle)*radius+std::cos(angle)*side,
                    {1,.86f,.54f},column==1 ? end*.60f : 0);
            }
        }
        for(std::uint16_t step=0;step<steps;++step)
            for(std::uint16_t column=0;column<2;++column)
            {
                const auto a=static_cast<std::uint16_t>(base+step*3+column);
                Quad(mesh,a,a+1,a+3,a+4);
            }
    }
    // 717 vertices / 960 triangles; no spawned particles or extra draw calls.
    return mesh;
}
inline CpuMesh Focus()
{
    CpuMesh mesh;
    Disc(mesh,0,.25f,{1,.97f,.84f},1);
    // Three offset broken rings retain a readable silhouette at low charge;
    // the object transform contracts all of them towards the mouth together.
    constexpr std::uint16_t steps=48;
    for(int ring=0;ring<3;++ring)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const float radius=.48f+float(ring)*.25f;
        for(std::uint16_t step=0;step<=steps;++step)
        {
            const float fraction=float(step)/float(steps);
            const float angle=float(ring)*2.1f+fraction*Tau*.84f;
            const float end=std::min(1.0f,std::min(fraction,1-fraction)*10);
            for(int column=0;column<3;++column)
            {
                const float radial=radius+float(column-1)*.018f;
                VertexAt(mesh,std::cos(angle)*radial,0,std::sin(angle)*radial,
                    {1,.77f+.06f*float(ring),.38f+.12f*float(ring)},
                    column==1 ? end*(.70f-float(ring)*.13f) : 0);
            }
        }
        for(std::uint16_t step=0;step<steps;++step)
            for(std::uint16_t column=0;column<2;++column)
            {
                const auto a=static_cast<std::uint16_t>(base+step*3+column);
                Quad(mesh,a,a+1,a+3,a+4);
            }
    }
    for(int ray=0;ray<12;++ray)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const float angle=Tau*float(ray)/12;
        const float cosine=std::cos(angle),sine=std::sin(angle);
        VertexAt(mesh,cosine*.30f-sine*.006f,0,sine*.30f+cosine*.006f,{1,.92f,.66f},.62f);
        VertexAt(mesh,cosine*.30f+sine*.006f,0,sine*.30f-cosine*.006f,{1,.92f,.66f},.62f);
        VertexAt(mesh,cosine*.78f-sine*.010f,0,sine*.78f+cosine*.010f,{1,.72f,.35f},0);
        VertexAt(mesh,cosine*.78f+sine*.010f,0,sine*.78f-cosine*.010f,{1,.72f,.35f},0);
        Quad(mesh,base,base+1,base+2,base+3);
    }
    // 618 vertices / 824 triangles. Every vertex has Y=0, including the glow.
    return mesh;
}
inline CpuMesh PulseLance()
{
    CpuMesh mesh;
    mesh.vertices.reserve(654);mesh.indices.reserve(1064*3);
    constexpr std::array<float,12> rows{{0,.004f,.012f,.04f,.09f,.14f,
        .23f,.38f,.60f,.80f,.94f,1}};
    constexpr std::array<float,12> widths{{.40f,.76f,1,.70f,.84f,.53f,
        .64f,.44f,.36f,.24f,.13f,0}};
    constexpr std::array<float,12> coverage{{0,.75f,1,1,1,1,1,1,1,1,.82f,0}};
    constexpr std::array<float,5> crossFade{{0,.42f,1,.42f,0}};
    const XMFLOAT3 white{1,.98f,.90f};
    // Four continuous sheets form a broad heel and a needle tip. The abrupt
    // width shoulders carve sharp streaks without splitting the beam into beads.
    for(int plane=0;plane<4;++plane)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const float angle=float(plane)*Pi/4;
        const float cosine=std::cos(angle),sine=std::sin(angle);
        for(std::size_t row=0;row<rows.size();++row)
            for(std::size_t column=0;column<Across.size();++column)
            {
                const float radial=Across[column]*widths[row];
                VertexAt(mesh,radial*cosine,rows[row],radial*sine,white,
                    coverage[row]*crossFade[column]*.72f);
            }
        for(std::uint16_t row=0;row+1<rows.size();++row)
            for(std::uint16_t column=0;column+1<Across.size();++column)
            {
                const auto a=static_cast<std::uint16_t>(base+row*5+column);
                Quad(mesh,a,a+1,a+5,a+6);
            }
    }
    // The small faceted spine and transverse glow keep the flash readable
    // along its axis, where the crossed sheets alone would disappear.
    constexpr std::uint16_t sectors=12;
    const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
    for(std::size_t row=0;row<rows.size();++row)
        for(std::uint16_t sector=0;sector<=sectors;++sector)
        {
            const float angle=Tau*float(sector)/float(sectors);
            const float radius=widths[row]*.18f;
            VertexAt(mesh,std::cos(angle)*radius,rows[row],std::sin(angle)*radius,
                white,coverage[row]*.24f);
        }
    for(std::uint16_t row=0;row+1<rows.size();++row)
        for(std::uint16_t sector=0;sector<sectors;++sector)
        {
            const auto a=static_cast<std::uint16_t>(base+row*(sectors+1)+sector);
            Quad(mesh,a,a+1,a+sectors+1,a+sectors+2);
        }
    Disc(mesh,.016f,.48f,white,.42f);
    Disc(mesh,.90f,.10f,white,.24f);
    // 4*(12*5) + 12*13 + 2*129 = 654 vertices.
    // 4*(11*4*2) + 11*12*2 + 2*224 = 1064 triangles.
    // All Y values are in [0,1]; every radial coordinate has length <= 1.
    return mesh;
}
inline CpuMesh PulseShear()
{
    CpuMesh mesh;
    mesh.vertices.reserve(120);mesh.indices.reserve(128*3);
    constexpr std::array<float,8> starts{{0,.12f,.06f,.24f,.04f,.18f,.10f,.30f}};
    constexpr std::array<float,8> ends{{.76f,.98f,.67f,.90f,.82f,1,.72f,.94f}};
    constexpr std::array<float,5> rows{{0,.12f,.35f,.72f,1}};
    constexpr std::array<float,5> widths{{0,.055f,.035f,.018f,0}};
    constexpr std::array<float,5> coverage{{0,1,.78f,.38f,0}};
    // Separate pointed blades leave open space between them. Stable unequal
    // lengths are geometry, not fresh random particles from the render pass.
    for(std::uint16_t streak=0;streak<starts.size();++streak)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const float angle=Tau*float(streak)/float(starts.size())+.07f*float(streak%3);
        const float cosine=std::cos(angle),sine=std::sin(angle);
        for(std::size_t row=0;row<rows.size();++row)
        {
            const float along=starts[streak]+(ends[streak]-starts[streak])*rows[row];
            const float radial=.60f+.12f*float(streak%3)+.12f*rows[row];
            for(int column=0;column<3;++column)
            {
                const float tangent=float(column-1)*widths[row];
                VertexAt(mesh,cosine*radial-sine*tangent,along,
                    sine*radial+cosine*tangent,
                    column==1 ? XMFLOAT3{1,.96f,.79f} : XMFLOAT3{1,.72f,.32f},
                    column==1 ? coverage[row] : 0);
            }
        }
        for(std::uint16_t row=0;row+1<rows.size();++row)
            for(std::uint16_t column=0;column<2;++column)
            {
                const auto a=static_cast<std::uint16_t>(base+row*3+column);
                Quad(mesh,a,a+1,a+3,a+4);
            }
    }
    // 8 * 5 * 3 = 120 vertices; 8 * 4 * 2 * 2 = 128 triangles.
    // Every Y is in [0,1], all radial coordinates remain below unit radius.
    return mesh;
}
inline CpuMesh PulseShockRing()
{
    CpuMesh mesh;
    mesh.vertices.reserve(325);mesh.indices.reserve(512*3);
    constexpr std::uint16_t steps=64;
    constexpr std::array<float,5> radii{{.88f,.925f,.944f,.96f,.995f}};
    constexpr std::array<float,5> coverage{{0,.42f,1,.60f,0}};
    for(std::uint16_t step=0;step<=steps;++step)
    {
        const float angle=Tau*float(step)/float(steps);
        for(std::size_t column=0;column<radii.size();++column)
        {
            const XMFLOAT3 color=column==2 ? XMFLOAT3{1,.98f,.88f} : XMFLOAT3{1,.79f,.40f};
            VertexAt(mesh,std::cos(angle)*radii[column],0,
                std::sin(angle)*radii[column],color,coverage[column]);
        }
    }
    for(std::uint16_t step=0;step<steps;++step)
        for(std::uint16_t column=0;column+1<radii.size();++column)
        {
            const auto a=static_cast<std::uint16_t>(step*5+column);
            Quad(mesh,a,a+1,a+5,a+6);
        }
    // 65*5 = 325 vertices; 64*4*2 = 512 triangles. The hollow ring is
    // exactly planar at Y=0; both radial edges fade to zero within radius .995.
    return mesh;
}
inline CpuMesh PulseBurst()
{
    CpuMesh mesh;
    mesh.vertices.reserve(257);mesh.indices.reserve(352*3);
    Disc(mesh,0,.28f,{1,.99f,.92f},1);
    constexpr std::array<float,16> lengths{{.98f,.56f,.74f,.48f,.88f,.60f,.79f,.52f,
        .94f,.58f,.70f,.46f,.85f,.63f,.76f,.50f}};
    for(std::size_t ray=0;ray<lengths.size();++ray)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const float angle=Tau*float(ray)/float(lengths.size())+
            (ray%2==0 ? -.018f : .026f);
        const float cosine=std::cos(angle),sine=std::sin(angle),length=lengths[ray];
        // Each spear has a bright center ridge, transparent side edges and a
        // transparent sharp tip. Unequal lengths avoid a circular sunburst rim.
        const auto vertex=[&](float radial,float side,const XMFLOAT3& color,float alpha)
        {
            VertexAt(mesh,cosine*radial-sine*side,0,
                sine*radial+cosine*side,color,alpha);
        };
        vertex(.05f,0,{1,.99f,.92f},.90f);
        vertex(.22f,-.025f,{1,.92f,.68f},0);
        vertex(.27f,0,{1,.97f,.84f},.88f);
        vertex(.22f,.025f,{1,.92f,.68f},0);
        vertex(length*.65f,-.014f,{1,.78f,.36f},0);
        vertex(length*.70f,0,{1,.88f,.57f},.34f);
        vertex(length*.65f,.014f,{1,.78f,.36f},0);
        vertex(length,0,{1,.73f,.28f},0);
        mesh.indices.insert(mesh.indices.end(),{base,
            static_cast<std::uint16_t>(base+1),static_cast<std::uint16_t>(base+2),
            base,static_cast<std::uint16_t>(base+2),static_cast<std::uint16_t>(base+3)});
        Quad(mesh,base+1,base+2,base+4,base+5);
        Quad(mesh,base+2,base+3,base+5,base+6);
        mesh.indices.insert(mesh.indices.end(),{
            static_cast<std::uint16_t>(base+4),static_cast<std::uint16_t>(base+7),
            static_cast<std::uint16_t>(base+5),static_cast<std::uint16_t>(base+5),
            static_cast<std::uint16_t>(base+7),static_cast<std::uint16_t>(base+6)});
    }
    // 129 + 16*8 = 257 vertices; 224 + 16*8 = 352 triangles.
    // Every Y is exactly zero. Tips stop at .98, side edges within .638,
    // and the core glow within .28, so no radial coordinate exceeds 1.
    return mesh;
}
} // namespace PirateColossusTest::BeamFxMesh
