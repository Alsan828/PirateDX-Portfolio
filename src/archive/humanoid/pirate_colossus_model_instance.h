#pragma once
#include "pirate_colossus_base_model.generated.h"
#include "gameplay/creatures/colossus/pirate_colossus_foot_support.h"

// Articulated geometry and transactional pose solving for the explicit lab.
// Player transformation, step timing and input belong to its controller.
namespace PirateColossusTest::Model
{
using Part = PirateColossusBaseModel::Part;
inline constexpr std::size_t PartCount = static_cast<std::size_t>(Part::Count);
inline constexpr std::array<float, 2> Heights{{720.0f, 960.0f}};
inline std::array<RenderMesh, PartCount> meshes;
inline std::array<std::vector<XMFLOAT3>, PartCount> positions;
inline std::array<XMFLOAT4X4, PartCount> world;
inline PirateColossusSeabed::MeshSource floorSource;
inline PirateColossusFootSupport::TriangleIndex floorIndex;
inline std::array<PirateColossusFootSupport::Frame, 2> feet;
inline XMFLOAT3 pelvis{};
inline float height = Heights[1], headAltitude = 0, shoulderAltitude = 0, lowestAltitude = 0;
inline float heading = 0;
inline int heightIndex = 1, cameraIndex = 0;
inline bool ready = false, cameraSettingsSaved = false;
inline float savedNear = .05f, savedFar = 1200.0f, savedSpeed = 12.0f;

inline XMFLOAT3 Add(const XMFLOAT3& a, const XMFLOAT3& b)
{ return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline XMFLOAT3 Sub(const XMFLOAT3& a, const XMFLOAT3& b)
{ return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline XMFLOAT3 Mul(const XMFLOAT3& v, float s) { return {v.x*s, v.y*s, v.z*s}; }
inline float Dot(const XMFLOAT3& a, const XMFLOAT3& b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline XMFLOAT3 Cross(const XMFLOAT3& a, const XMFLOAT3& b)
{ return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
inline XMFLOAT3 Unit(const XMFLOAT3& v)
{ return Mul(v, 1.0f/std::sqrt(std::max(Dot(v,v), 1.e-12f))); }

inline XMFLOAT3 RotateYaw(const XMFLOAT3& local, float yaw)
{
    const float c=std::cos(yaw),s=std::sin(yaw);
    return {local.x*c+local.z*s,local.y,-local.x*s+local.z*c};
}
inline XMFLOAT3 ForwardAcross(const XMFLOAT3& axis,float yaw)
{
    const XMFLOAT3 forward=RotateYaw({0,0,1},yaw);
    XMFLOAT3 projected=Sub(forward,Mul(axis,Dot(forward,axis)));
    if(Dot(projected,projected)<1.e-8f) {
        const XMFLOAT3 right=RotateYaw({1,0,0},yaw);
        projected=Sub(right,Mul(axis,Dot(right,axis)));
    }
    return Unit(projected);
}

inline XMFLOAT4X4 FrameMatrix(const XMFLOAT3& origin, const XMFLOAT3& right,
    const XMFLOAT3& up, const XMFLOAT3& forward, float scale)
{
    return {right.x*scale,right.y*scale,right.z*scale,0,
        up.x*scale,up.y*scale,up.z*scale,0,
        forward.x*scale,forward.y*scale,forward.z*scale,0,
        origin.x,origin.y,origin.z,1};
}

inline XMFLOAT3 Transform(const XMFLOAT3& point, const XMFLOAT4X4& matrix)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result, XMVector3TransformCoord(XMLoadFloat3(&point), XMLoadFloat4x4(&matrix)));
    return result;
}

inline XMFLOAT4X4 LegMatrix(const XMFLOAT3& start, const XMFLOAT3& end, float scale,float yaw=0)
{
    const XMFLOAT3 down = Unit(Sub(end,start));
    const XMFLOAT3 forward = ForwardAcross(down,yaw);
    const XMFLOAT3 right = Unit(Cross(down,forward));
    return FrameMatrix(start,right,down,Cross(right,down),scale);
}

inline bool KneeAt(const XMFLOAT3& hip, const XMFLOAT3& ankle, float thighLength,
    float shinLength, XMFLOAT3& knee,float yaw=0)
{
    const XMFLOAT3 delta = Sub(ankle,hip);
    const float distance = std::sqrt(Dot(delta,delta));
    if (!std::isfinite(distance) || distance <= std::abs(thighLength-shinLength)+.01f ||
        distance >= thighLength+shinLength-.01f) return false;
    const XMFLOAT3 axis = Mul(delta,1.0f/distance);
    const XMFLOAT3 bend = ForwardAcross(axis,yaw);
    const float along = (thighLength*thighLength-shinLength*shinLength+distance*distance)/(2*distance);
    const float offset = std::sqrt(std::max(0.0f,thighLength*thighLength-along*along));
    knee = Add(Add(hip,Mul(axis,along)),Mul(bend,offset));
    return true;
}

inline PirateColossusFootSupport::MeshView FloorView()
{
    const auto translation = g_game.islands.empty() ? XMFLOAT3{} : g_game.islands.front().position;
    return {floorSource.vertices.data(),floorSource.vertices.size(),
        floorSource.indices.data(),floorSource.indices.size(),translation};
}

inline bool ResolveFoot(XMFLOAT2 center,float scale,float yaw,
    PirateColossusFootSupport::Frame& result)
{
    if(g_game.islands.empty() || floorSource.vertices.empty() ||
        !std::isfinite(scale) || scale<=0 || !std::isfinite(yaw))return false;
    std::array<XMFLOAT2,8> outline{};
    for (std::size_t i=0;i<outline.size();++i)
        outline[i]={PirateColossusBaseModel::kSoleOutline[i].x,PirateColossusBaseModel::kSoleOutline[i].z};
    const auto candidate=PirateColossusFootSupport::Resolve(FloorView(),outline,center,scale,yaw,.02f,&floorIndex);
    if(!candidate.valid || candidate.up.y<=.98f || candidate.maxGap>=2.0f ||
        candidate.maxTerrainHeight>seabedConfig.seaLevel-100.0f)return false;
    const auto& island=g_game.islands.front();
    // Every tilted sole corner remains on the gentle deep bed and within
    // the visible mesh. Landing never reshapes terrain or snaps to land.
    for(const auto& local:outline)
    {
        const float x=candidate.origin.x+scale*(local.x*candidate.right.x+local.y*candidate.forward.x)-island.position.x;
        const float z=candidate.origin.z+scale*(local.x*candidate.right.z+local.y*candidate.forward.z)-island.position.z;
        const float distance=std::hypot(x,z);
        const float coast=SampleIslandCoastAtAngle(island,std::atan2(z,x)).seabedRadius;
        if(!std::isfinite(coast) || distance<=coast+seabedConfig.shelfWidth+seabedConfig.slopeWidth+5.0f ||
            distance>=SeabedRadius-5.0f)return false;
    }
    result=candidate;return true;
}

// Feet may include an airborne swing frame. Contact state and swing clearance
// are controller responsibilities; this solves fixed bones and commits all
// seven matrices together only after both legs and all bounds are valid.
inline bool SolvePose(const std::array<PirateColossusFootSupport::Frame,2>& candidateFeet,
    const XMFLOAT3& rootXZ,float candidateHeight,float yaw,bool publish=true)
{
    const auto finite=[](const XMFLOAT3& v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);};
    if(!std::isfinite(candidateHeight) || candidateHeight<=0 || !std::isfinite(yaw) ||
        !std::isfinite(rootXZ.x) || !std::isfinite(rootXZ.z))return false;
    std::array<XMFLOAT4X4,PartCount> candidateWorld;
    std::array<XMFLOAT3,2> ankles,hipOffsets;
    const float thighLength=PirateColossusBaseModel::kThighLength*candidateHeight;
    const float shinLength=PirateColossusBaseModel::kShinLength*candidateHeight;
    // Leave a numerical margin at both fully folded and fully extended limits.
    const float reachMargin=std::max(.025f,candidateHeight*.0001f);
    const float minReach=std::abs(thighLength-shinLength)+reachMargin;
    const float maxReach=thighLength+shinLength-reachMargin;
    if(maxReach<=minReach)return false;
    float lower=-std::numeric_limits<float>::infinity(),upper=std::numeric_limits<float>::infinity();
    for(std::size_t side=0;side<2;++side)
    {
        const auto& foot=candidateFeet[side];
        if(!foot.valid || !finite(foot.origin) || !finite(foot.right) || !finite(foot.up) || foot.up.y<=.5f ||
            !finite(foot.forward) || std::abs(Dot(foot.right,foot.right)-1)> .01f ||
            std::abs(Dot(foot.up,foot.up)-1)> .01f || std::abs(Dot(foot.forward,foot.forward)-1)> .01f ||
            std::abs(Dot(foot.right,foot.up))>.01f || std::abs(Dot(foot.right,foot.forward))>.01f ||
            std::abs(Dot(foot.up,foot.forward))>.01f || Dot(Cross(foot.right,foot.up),foot.forward)<.99f)return false;
        const auto part=side==0?Part::LeftFoot:Part::RightFoot;
        auto& matrix=candidateWorld[static_cast<std::size_t>(part)];
        matrix=FrameMatrix(foot.origin,foot.right,foot.up,foot.forward,candidateHeight);
        ankles[side]=Transform(PirateColossusBaseModel::kFootAnkleOffset,matrix);
        hipOffsets[side]=RotateYaw(Mul(PirateColossusBaseModel::kHipOffsets[side],candidateHeight),yaw);
        const float dx=rootXZ.x+hipOffsets[side].x-ankles[side].x;
        const float dz=rootXZ.z+hipOffsets[side].z-ankles[side].z;
        const float horizontal2=dx*dx+dz*dz;
        if(!std::isfinite(horizontal2) || horizontal2>=maxReach*maxReach)return false;
        const float verticalMin=std::sqrt(std::max(0.0f,minReach*minReach-horizontal2));
        const float verticalMax=std::sqrt(maxReach*maxReach-horizontal2);
        lower=std::max(lower,ankles[side].y-hipOffsets[side].y+verticalMin);
        upper=std::min(upper,ankles[side].y-hipOffsets[side].y+verticalMax);
    }
    if(!std::isfinite(lower) || !std::isfinite(upper) || lower>upper)return false;
    const float preferredY=std::min(ankles[0].y,ankles[1].y)+
        (PirateColossusBaseModel::kHipHeight-PirateColossusBaseModel::kAnkleHeight-.025f)*candidateHeight;
    const XMFLOAT3 candidatePelvis{rootXZ.x,std::clamp(preferredY,lower,upper),rootXZ.z};
    candidateWorld[static_cast<std::size_t>(Part::UpperBody)]=FrameMatrix(candidatePelvis,
        RotateYaw({1,0,0},yaw),{0,1,0},RotateYaw({0,0,1},yaw),candidateHeight);
    for(std::size_t side=0;side<2;++side)
    {
        const XMFLOAT3 hip=Add(candidatePelvis,hipOffsets[side]);
        XMFLOAT3 knee;
        if(!KneeAt(hip,ankles[side],thighLength,shinLength,knee,yaw))return false;
        candidateWorld[static_cast<std::size_t>(side==0?Part::LeftThigh:Part::RightThigh)]=LegMatrix(hip,knee,candidateHeight,yaw);
        candidateWorld[static_cast<std::size_t>(side==0?Part::LeftShin:Part::RightShin)]=LegMatrix(knee,ankles[side],candidateHeight,yaw);
    }
    // Runtime step planning validates reach without publishing temporary poses.
    if(!publish)return true;
    float highest=-std::numeric_limits<float>::infinity(),lowest=std::numeric_limits<float>::infinity();
    for(std::size_t part=0;part<PartCount;++part)
        for(const auto& vertex:positions[part])
        {
            const auto point=Transform(vertex,candidateWorld[part]);
            if(!finite(point))return false;
            highest=std::max(highest,point.y);lowest=std::min(lowest,point.y);
        }
    const auto& body=candidateWorld[static_cast<std::size_t>(Part::UpperBody)];
    const float shoulder=std::min(Transform(PirateColossusBaseModel::kShoulderOffsets[0],body).y,
        Transform(PirateColossusBaseModel::kShoulderOffsets[1],body).y);
    if(!std::isfinite(highest)||!std::isfinite(lowest)||!std::isfinite(shoulder)||highest<=lowest)return false;
    feet=candidateFeet;world=candidateWorld;pelvis=candidatePelvis;heading=yaw;
    height=candidateHeight;headAltitude=highest;lowestAltitude=lowest;shoulderAltitude=shoulder;
    ready=true;return true;
}

inline bool StandingAt(XMFLOAT2 center,float scale,float yaw)
{
    std::array<PirateColossusFootSupport::Frame,2> candidateFeet;
    for(std::size_t side=0;side<2;++side)
    {
        const auto offset=RotateYaw(Mul(PirateColossusBaseModel::kFootOffsets[side],scale),yaw);
        if(!ResolveFoot({center.x+offset.x,center.y+offset.z},scale,yaw,candidateFeet[side]))return false;
    }
    return SolvePose(candidateFeet,{center.x,0,center.y},scale,yaw);
}

inline bool Place(float candidateHeight)
{
    if(g_game.islands.empty() || floorSource.vertices.empty())return false;
    const auto& island=g_game.islands.front();
    for(const float radius:{760.0f,820.0f,880.0f})
        if(StandingAt({island.position.x+radius*.35f,island.position.z-radius*.93675f},candidateHeight,0))return true;
    return false;
}

inline void CaptureCameraSettings()
{
    if(cameraSettingsSaved)return;
    savedNear=PirateGraphics::flyCamera.nearClip;savedFar=PirateGraphics::flyCamera.farClip;
    savedSpeed=PirateGraphics::flyCamera.speed;cameraSettingsSaved=true;
}

inline void ApplyCamera()
{
    if(!ready || !PirateColossusTest::transformed)return;
    const XMFLOAT3 base{pelvis.x,(feet[0].origin.y+feet[1].origin.y)*.5f,pelvis.z};
    XMFLOAT3 eye,target;
    float fov=58.0f;
    if(cameraIndex==1) {
        eye=Add(base,RotateYaw({-height*.72f,std::min(430.0f-base.y,height*.52f),height*.72f},heading));
        target={pelvis.x,headAltitude-height*.14f,pelvis.z};
    }else if(cameraIndex==2) {
        eye=Add(base,RotateYaw({height*.26f,height*.23f,height*.40f},heading));
        target=Add(base,{0,height*.045f,0});
    }else if(cameraIndex==3) {
        eye=Add(g_game.shipPosition,{0,8.0f,-8.0f});
        target=Add(base,{0,height*.38f,0});fov=80.0f;
    }else {
        eye=Add(base,RotateYaw({height*.85f,height*.46f,height*1.20f},heading));
        target=Add(base,{0,height*.50f,0});
    }
    const auto direction=Unit(Sub(target,eye));
    auto& camera=PirateGraphics::flyCamera;
    camera.enabled=true;camera.initialized=true;camera.seedReady=true;camera.look=false;
    camera.rawX=camera.rawY=0;
    camera.pose.position={eye.x,eye.y,eye.z};camera.pose.yaw=std::atan2(direction.x,direction.z);
    camera.pose.pitch=std::asin(std::clamp(direction.y,-1.0f,1.0f));camera.pose.fov=fov;
    camera.seed=camera.pose;camera.nearClip=.75f;camera.farClip=2800.0f;camera.speed=80.0f;
    inspectSeabed=cameraIndex==2;
    g_renderer.cloudHistoryValid=false;
    ResetGameKeys();
}

inline void Initialize()
{
    CaptureCameraSettings();
    for(std::size_t part=0;part<PartCount;++part)
    {
        auto source=PirateColossusBaseModel::BuildPart(static_cast<Part>(part));
        positions[part].reserve(source.vertices.size());
        for(const auto& vertex:source.vertices)positions[part].push_back(vertex.position);
        CpuMesh mesh;mesh.vertices=std::move(source.vertices);mesh.indices=std::move(source.indices);
        meshes[part]=CreateRenderMesh(std::move(mesh));
    }
    heightIndex=1;cameraIndex=0;
    if(!PirateColossusFootSupport::BuildTriangleIndex(FloorView(),floorIndex))
        throw std::runtime_error("Colossus seabed triangle index could not be built.");
    if(!Place(Heights[heightIndex]))throw std::runtime_error("No fully supported colossus stance inside the visible seabed.");
    ApplyCamera();
}

inline void Clear()
{
    ready=false;heading=0;
    for(auto& mesh:meshes)mesh={};
    for(auto& source:positions)std::vector<XMFLOAT3>().swap(source);
    floorSource={};floorIndex={};feet={};
    if(cameraSettingsSaved) {
        PirateGraphics::flyCamera.nearClip=savedNear;PirateGraphics::flyCamera.farClip=savedFar;
        PirateGraphics::flyCamera.speed=savedSpeed;cameraSettingsSaved=false;
    }
}

inline void AppendObjects()
{
    if(!ready || !PirateColossusTest::transformed)return;
    for(std::size_t part=0;part<PartCount;++part)
    {
        Object object;object.mesh=meshes[part];object.worldOverride=world[part];object.useWorldOverride=true;
        // The common culling path reads radius scale separately from the override.
        object.scale={height,height,height};
        object.position={world[part]._41,world[part]._42,world[part]._43};
        object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        g_dynamicObjects.push_back(std::move(object));
    }
}

inline float CurrentCloudSupportTop()
{
    OriginalVolumetricGameFunctionsCpu source;
    const auto parameters=PirateRender::BuildOriginalVolumetricCloudsCpu(
        g_game,WeatherStateAtTime(GameClockSeconds()),source);
    const float span=std::max(parameters.clouds1.y,2.0f)*2.4f;
    float top=parameters.clouds1.x+span;
    const bool developed=(std::clamp(g_game.debugCloudDevelopment,0,3)&1)!=0;
    const int morphology=g_game.debugCloudMorphologyView;
    if(g_game.debugCloudStormRework&&developed&&(morphology==0||morphology==3)&&!g_game.debugCloudStormDepthLimit)
        top+=span*1.55f;
    if(g_game.debugCloudBankAltitude&&developed&&morphology!=4&&CloudVolume::heightVariation)
        top+=span*(g_game.debugCloudBankHeightSpread?.42f:.30f);
    return top;
}
}
