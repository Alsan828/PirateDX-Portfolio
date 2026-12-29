#pragma once
#include "pirate_sky_ravager_bite_collision.h"

namespace PirateSkyRavager::FlightCollision
{
struct Probe
{
    XMFLOAT3 center;
    float radius;
};
inline constexpr std::size_t ProbeCount=10;
using Probes=std::array<Probe,ProbeCount>;

inline Probes Capture()
{
    using Part=Model::Part;
    const auto part=[](Part id,XMFLOAT3 local,float radius) {
        return Probe{Model::Transform(local,Model::world[static_cast<std::size_t>(id)]),radius*Model::length};
    };
    return {{
        {Model::biteTip,Model::BiteRadius},
        part(Part::Head,{0,0,0},.065f),
        part(Part::Body,{0,0,.08f},.068f),
        part(Part::SpineA,{0,0,-.10f},.045f),
        part(Part::SpineB,{0,0,-.10f},.040f),
        part(Part::SpineC,{0,0,-.10f},.035f),
        part(Part::SpineD,{0,0,-.10f},.030f),
        part(Part::TailTip,{0,0,-.09f},.032f),
        part(Part::LeftFin,{-.065f,-.06f,-.09f},.033f),
        part(Part::RightFin,{.065f,-.06f,-.09f},.033f)
    }};
}

inline bool IslandLift(const Probes& from,const Probes& to,float& lift)
{
    namespace Geometry=BiteCollision::Detail;
    namespace Shared=Geometry::Shared;
    lift=0;
    if(!Shared::ready)return false;
    Probes columns;
    auto lo=to.front().center,hi=lo;
    for(std::size_t i=0;i<columns.size();++i) {
        const auto& a=from[i].center;
        const auto& b=to[i].center;
        // Cover the probe's horizontal travel in this substep, so a narrow
        // bank between its start and end can still lift the flight path.
        const float radius=to[i].radius+.5f*std::hypot(b.x-a.x,b.z-a.z);
        const XMFLOAT3 center{(a.x+b.x)*.5f,b.y,(a.z+b.z)*.5f};
        columns[i]={center,radius};
        lo=Shared::Minimum(lo,Model::Sub(center,{radius,radius,radius}));
        hi=Shared::Maximum(hi,Model::Add(center,{radius,radius,radius}));
    }
    const auto test=[&](const Shared::Mesh& terrain) {
        if(terrain.nodes.empty())return;
        const float top=terrain.nodes.front().hi.y;
        for(const auto& column:columns) {
            const float minimumY=column.center.y+lift;
            if(minimumY-column.radius>top)continue;
            const XMFLOAT3 start{column.center.x,top+column.radius+.05f,column.center.z};
            const float descent=minimumY-start.y;
            Geometry::GeometryHit hit;
            Geometry::Mesh(terrain,start,{0,descent,0},column.radius,hit);
            if(hit.found) {
                const float clearY=start.y+descent*float(hit.fraction)+.02f;
                lift=std::max(lift,clearY-column.center.y);
            }
        }
    };
    if(PirateColossusTest::navalForms) {
        return PirateColossusTest::BeamCollision::VisitNavalLand(lo,hi,test);
    }
    test(Shared::island);
    return true;
}
}
