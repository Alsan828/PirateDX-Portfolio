#pragma once

// Land supplies support for the floating/climbing form. Keep a CPU copy
// independent of island streaming; the parked boat and the finite seabed
// demonstration mesh are not navigation boundaries.
namespace PirateColossusTest::Navigation
{
inline PirateColossusSeabed::MeshSource terrain;
inline PirateColossusFootSupport::TriangleIndex index;
struct NavalIsland
{
    PirateColossusSeabed::MeshSource terrain;
    PirateColossusFootSupport::TriangleIndex index;
    float reach=0;
    bool attempted=false;
};
inline std::vector<NavalIsland> navalIslands;
inline PirateColossusFootSupport::MeshView NavalView(std::size_t slot)
{
    const auto& row=navalIslands[slot];
    return {row.terrain.vertices.data(),row.terrain.vertices.size(),
        row.terrain.indices.data(),row.terrain.indices.size(),g_game.islands[slot].position};
}
inline bool PrepareNavalIsland(std::size_t slot)
{
    auto& row=navalIslands[slot];
    if(row.attempted)return row.index.valid;
    row.attempted=true;
    auto source=MakeIslandMesh(g_game.islands[slot]);
    row.terrain.vertices=std::move(source.vertices);
    if(source.indices.size()%3)return false;
    const PirateColossusFootSupport::MeshView full{row.terrain.vertices.data(),row.terrain.vertices.size(),
        source.indices.data(),source.indices.size(),g_game.islands[slot].position};
    PirateColossusFootSupport::Detail::Triangle triangle;
    for(std::size_t n=0;n<source.indices.size();n+=3)
        if(PirateColossusFootSupport::Detail::ReadTriangle(full,n,triangle))
            row.terrain.indices.insert(row.terrain.indices.end(),source.indices.begin()+n,source.indices.begin()+n+3);
    return PirateColossusFootSupport::BuildTriangleIndex(NavalView(slot),row.index);
}
template<class Consumer>
inline bool ForNavalIslands(const Model::PoseFrame& frame,const Consumer& consume)
{
    try {
        if(navalIslands.size()!=g_game.islands.size())return false;
        for(std::size_t slot=0;slot<navalIslands.size();++slot) {
            const auto& island=g_game.islands[slot];const float reach=navalIslands[slot].reach;
            if(reach<=0 || frame.boundsMax.x<island.position.x-reach || frame.boundsMin.x>island.position.x+reach ||
                frame.boundsMax.z<island.position.z-reach || frame.boundsMin.z>island.position.z+reach)continue;
            if(!PrepareNavalIsland(slot) || !consume(NavalView(slot),navalIslands[slot].index))return false;
        }
        return true;
    } catch(...) {return false;}
}
inline PirateColossusFootSupport::MeshView View()
{
    return {terrain.vertices.data(),terrain.vertices.size(),terrain.indices.data(),terrain.indices.size(),
        g_game.islands.empty()?XMFLOAT3{}:g_game.islands.front().position};
}
inline void Clear() {index={};terrain={};navalIslands={};}
inline void Initialize()
{
    Clear();
    if(navalForms) {
        navalIslands.resize(g_game.islands.size());
        for(std::size_t slot=0;slot<navalIslands.size();++slot) {
            const auto& island=g_game.islands[slot];
            if(IslandOmittedForOceanInspection(island))continue;
            // The exact outer-ring angles of MakeIslandMesh bound every
            // source vertex. Only nearby actual terrain builds a CPU index.
            const int segments=IsFormalExplorationIsland(island)?192:96;
            for(int n=0;n<segments;++n) {
                const float reach=SampleIslandCoastAtAngle(island,float(n)*DirectX::XM_2PI/segments).seabedRadius;
                if(!std::isfinite(reach))throw std::runtime_error("Invalid naval island coast bounds.");
                navalIslands[slot].reach=std::max(navalIslands[slot].reach,reach+.01f);
            }
        }
        return;
    }
    if(g_game.islands.empty())throw std::runtime_error("Leviathan sample island is missing.");
    auto source=MakeIslandMesh(g_game.islands.front());
    terrain.vertices=std::move(source.vertices);
    if(source.indices.size()%3)throw std::runtime_error("Invalid leviathan island triangle count.");
    for(const auto& vertex:terrain.vertices)
        if(!Model::Finite(vertex.position))throw std::runtime_error("Invalid leviathan island vertex.");
    for(const auto vertex:source.indices)
        if(vertex>=terrain.vertices.size())throw std::runtime_error("Invalid leviathan island index.");
    const PirateColossusFootSupport::MeshView original{terrain.vertices.data(),terrain.vertices.size(),
        source.indices.data(),source.indices.size(),g_game.islands.front().position};
    // Vertical walls have no height-field projection. Their top faces and
    // adjoining slopes remain, including the authored island protrusions.
    PirateColossusFootSupport::Detail::Triangle triangle;
    for(std::size_t n=0;n<source.indices.size();n+=3)
        if(PirateColossusFootSupport::Detail::ReadTriangle(original,n,triangle))
            terrain.indices.insert(terrain.indices.end(),source.indices.begin()+n,source.indices.begin()+n+3);
    if(!PirateColossusFootSupport::BuildTriangleIndex(View(),index))
        throw std::runtime_error("Leviathan island obstacle index could not be built.");
}

inline bool ValidSupportPose(const Model::PoseFrame& frame)
{
    if(!frame.valid || !Model::Finite(frame.root) || !Model::Finite(frame.headPosition) ||
        !Model::Finite(frame.cameraTarget) || !Model::Finite(frame.boundsMin) ||
        !Model::Finite(frame.boundsMax) || frame.boundsMin.x>=frame.boundsMax.x ||
        frame.boundsMin.y>frame.boundsMax.y || frame.boundsMin.z>=frame.boundsMax.z)return false;
    for(const auto& matrix:frame.world)
        for(const auto& row:matrix.m)
            for(const float value:row)if(!std::isfinite(value))return false;
    return true;
}

// Translate only a prospective pose. Every consumer sees the same accepted
// world transform later; support planning never publishes Model globals.
inline bool RaisePose(Model::PoseFrame& frame,float lift)
{
    if(!std::isfinite(lift) || lift<0 || !ValidSupportPose(frame))return false;
    if(lift==0)return true;
    auto raised=frame;
    for(auto& matrix:raised.world)matrix._42+=lift;
    raised.root.y+=lift;raised.headPosition.y+=lift;raised.cameraTarget.y+=lift;
    raised.boundsMin.y+=lift;raised.boundsMax.y+=lift;
    if(!ValidSupportPose(raised))return false;
    frame=raised;return true;
}

inline bool HighestGroundUnder(const Model::PoseFrame& frame,
    const PirateColossusFootSupport::MeshView& mesh,
    const PirateColossusFootSupport::TriangleIndex& lookup,double& highest)
{
    using namespace PirateColossusFootSupport::Detail;
    const double minX=frame.boundsMin.x,maxX=frame.boundsMax.x,minZ=frame.boundsMin.z,maxZ=frame.boundsMax.z;
    const std::vector<V2> rectangle{{minX,minZ},{maxX,minZ},{maxX,maxZ},{minX,maxZ}};
    std::vector<V2> clipped,scratch;clipped.reserve(7);scratch.reserve(7);
    return ForEachTriangle(mesh,&lookup,minX,maxX,minZ,maxZ,[&](const Triangle& tri) {
        if(std::max({tri.a.x,tri.b.x,tri.c.x})<minX || std::min({tri.a.x,tri.b.x,tri.c.x})>maxX ||
            std::max({tri.a.z,tri.b.z,tri.c.z})<minZ || std::min({tri.a.z,tri.b.z,tri.c.z})>maxZ)return true;
        V2 a=XZ(tri.a),b=XZ(tri.b),c=XZ(tri.c);if(tri.denominator<0)std::swap(b,c);
        clipped=rectangle;
        if(!Clip(clipped,a,b,scratch)||!Clip(clipped,b,c,scratch)||!Clip(clipped,c,a,scratch))return false;
        // Terrain height is affine over each clipped triangle, so its maximum
        // lies at one of these intersection vertices, including narrow peaks.
        for(const auto& point:clipped) {
            const double height=Height(tri,point);if(!std::isfinite(height))return false;
            highest=std::max(highest,height);
        }
        return true;
    });
}

inline bool SupportGround(Model::PoseFrame& frame,float& groundLift,float clearance=1.0f)
{
    groundLift=0;
    if(!ValidSupportPose(frame) || !std::isfinite(clearance) || clearance<0 ||
        (!navalForms && !index.valid) || !Model::floorIndex.valid)return false;
    try {
        // Use only the current candidate's actual XZ AABB, never a forward
        // reserve. This conservative whole-body support may lift before the
        // detailed skin reaches shore; it is not a foot/triangle contact solver.
        double highest=-std::numeric_limits<double>::infinity();
        if(navalForms) {
            if(!ForNavalIslands(frame,[&](const auto& mesh,const auto& lookup) {
                return HighestGroundUnder(frame,mesh,lookup,highest);
            }))return false;
        } else if(!HighestGroundUnder(frame,View(),index,highest))return false;
        if(!HighestGroundUnder(frame,Model::FloorView(),Model::floorIndex,highest))return false;
        if(highest==-std::numeric_limits<double>::infinity())return true;
        const double needed=highest+double(clearance)-double(frame.boundsMin.y);
        if(!std::isfinite(needed) || needed>std::numeric_limits<float>::max())return false;
        if(needed<=0)return true;
        const float lift=static_cast<float>(needed);
        if(!RaisePose(frame,lift))return false;
        groundLift=lift;return true;
    } catch(...) {return false;}
}

// Historical blocking queries remain available for archived placement code;
// the active climbing controller uses SupportGround instead.
inline bool ClearMesh(const Model::PoseFrame& frame,const PirateColossusFootSupport::MeshView& mesh,
    const PirateColossusFootSupport::TriangleIndex& lookup,float clearance)
{
    using namespace PirateColossusFootSupport::Detail;
    const double minX=frame.boundsMin.x,maxX=frame.boundsMax.x,minZ=frame.boundsMin.z,maxZ=frame.boundsMax.z;
    const double limit=double(frame.boundsMin.y)-clearance;
    const std::vector<V2> rectangle{{minX,minZ},{maxX,minZ},{maxX,maxZ},{minX,maxZ}};
    std::vector<V2> clipped,scratch;clipped.reserve(7);scratch.reserve(7);
    return ForEachTriangle(mesh,&lookup,minX,maxX,minZ,maxZ,[&](const Triangle& tri) {
        if(std::max({tri.a.y,tri.b.y,tri.c.y})<=limit ||
            std::max({tri.a.x,tri.b.x,tri.c.x})<minX || std::min({tri.a.x,tri.b.x,tri.c.x})>maxX ||
            std::max({tri.a.z,tri.b.z,tri.c.z})<minZ || std::min({tri.a.z,tri.b.z,tri.c.z})>maxZ)return true;
        V2 a=XZ(tri.a),b=XZ(tri.b),c=XZ(tri.c);if(tri.denominator<0)std::swap(b,c);
        clipped=rectangle;
        if(!Clip(clipped,a,b,scratch)||!Clip(clipped,b,c,scratch)||!Clip(clipped,c,a,scratch))return false;
        for(const auto& point:clipped) {const double y=Height(tri,point);if(!std::isfinite(y)||y>limit)return false;}
        return true;
    });
}
inline bool ClearObstacles(const Model::PoseFrame& frame,float clearance=2.0f)
{
    if(!frame.valid || !Model::Finite(frame.root) || !Model::Finite(frame.boundsMin) ||
        !Model::Finite(frame.boundsMax) || (!navalForms && !index.valid) || !Model::floorIndex.valid)return false;
    // No overlap is open water. No coverage-area or minimum-depth test is
    // performed, and there is deliberately no distance from the original ship.
    if(navalForms)return ForNavalIslands(frame,[&](const auto& mesh,const auto& lookup) {
        return ClearMesh(frame,mesh,lookup,clearance);
    }) && ClearMesh(frame,Model::FloorView(),Model::floorIndex,clearance);
    return ClearMesh(frame,View(),index,clearance) &&
        ClearMesh(frame,Model::FloorView(),Model::floorIndex,clearance);
}
inline bool ClearLanding(const XMFLOAT3& position,float length,float surface)
{
    if(!Model::Finite(position)||!std::isfinite(length)||length<=0||!std::isfinite(surface))return false;
    // A stable full-cycle envelope keeps a turn or the next fin stroke from
    // invalidating an airborne landing already accepted at this location.
    // This only reserves room around actual terrain, never around the boat
    // or the outer edge of the demonstration seabed.
    Model::PoseFrame envelope;envelope.valid=true;envelope.root=position;
    envelope.boundsMin={position.x-.85f*length,
        Model::FloatingRootY(surface,length)+(PirateLeviathanBaseModel::kBoundsMin.y-.10f)*length,
        position.z-.85f*length};
    envelope.boundsMax={position.x+.85f*length,surface+length,position.z+.85f*length};
    return ClearObstacles(envelope);
}
}
