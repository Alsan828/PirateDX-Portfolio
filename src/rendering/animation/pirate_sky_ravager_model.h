#pragma once
#include "resources/characters/generated/pirate_sky_ravager_base_model.generated.h"
#include "gameplay/creatures/sky_ravager/pirate_sky_ravager_bite_motion.h"
#include "gameplay/creatures/sky_ravager/pirate_sky_ravager_tail_motion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>
#include <stdexcept>

// Vertex positions are local to each absolute bind pivot. Pose composes
// parent-relative pivot differences; adding the absolute pivots recursively
// would dislocate every link behind SpineA.
namespace PirateSkyRavager::Model
{
using Part=PirateSkyRavagerBaseModel::Part;
inline constexpr std::size_t PartCount=static_cast<std::size_t>(Part::Count);
inline std::array<RenderMesh,PartCount> meshes;
inline RenderMesh jawMesh;
inline std::array<XMFLOAT4X4,PartCount> world{};
inline XMFLOAT4X4 jawWorld{};
inline std::array<XMFLOAT3,2> eyes{};
inline std::array<XMFLOAT3,5> tailPoints{};
inline XMFLOAT3 root{},cameraTarget{},biteBase{},biteTip{};
// User-requested generous contact volume for catching small actors with the
// 50 m creature. Target acquisition keeps its separate narrow LOS radius.
inline constexpr float BiteRadius=3.5f;
inline constexpr float JawOpenAngle=.42f;
inline float length=50.0f;
inline bool ready=false;
struct Articulation {float yaw=0,pitch=0,roll=0;};
inline std::array<Articulation,PartCount> follow{},followVelocity{};
inline float glideDrive=0;
inline Nightwatch::FlightPulse flightPulse{};
// Temporary NPC/render selections must never publish player collision poses.
inline unsigned contactPoseSelectionDepth=0;

// Mesh handles stay shared. Each actor owns all mutable articulation and pose
// values; a temporary selection must not touch player input, camera or FX.
struct PoseState
{
    std::array<XMFLOAT4X4,PartCount> world{};
    XMFLOAT4X4 jawWorld{};
    std::array<XMFLOAT3,2> eyes{};
    std::array<XMFLOAT3,5> tailPoints{};
    XMFLOAT3 root{},cameraTarget{},biteBase{},biteTip{};
    std::array<Articulation,PartCount> follow{},followVelocity{};
    float glideDrive=0,length=50;
    Nightwatch::FlightPulse flightPulse{};
};
inline PoseState CapturePose()
{
    return {world,jawWorld,eyes,tailPoints,root,cameraTarget,biteBase,biteTip,
        follow,followVelocity,glideDrive,length,flightPulse};
}
inline void ApplyPose(const PoseState& pose)
{
    world=pose.world;jawWorld=pose.jawWorld;eyes=pose.eyes;tailPoints=pose.tailPoints;
    root=pose.root;cameraTarget=pose.cameraTarget;biteBase=pose.biteBase;biteTip=pose.biteTip;
    follow=pose.follow;followVelocity=pose.followVelocity;
    glideDrive=pose.glideDrive;length=pose.length;
    flightPulse=pose.flightPulse;
}
class ScopedPose
{
    PoseState& selected;
    PoseState saved;
public:
    explicit ScopedPose(PoseState& instance):selected(instance),saved(CapturePose())
    {++contactPoseSelectionDepth;ApplyPose(instance);}
    ~ScopedPose() {selected=CapturePose();ApplyPose(saved);--contactPoseSelectionDepth;}
    ScopedPose(const ScopedPose&)=delete;
    ScopedPose& operator=(const ScopedPose&)=delete;
};
inline XMFLOAT3 Add(const XMFLOAT3& a,const XMFLOAT3& b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline XMFLOAT3 Sub(const XMFLOAT3& a,const XMFLOAT3& b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline XMFLOAT3 Mul(const XMFLOAT3& v,float s){return {v.x*s,v.y*s,v.z*s};}
inline float Dot(const XMFLOAT3& a,const XMFLOAT3& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline XMFLOAT3 Cross(const XMFLOAT3& a,const XMFLOAT3& b)
{return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline XMFLOAT3 Unit(const XMFLOAT3& v)
{return Mul(v,1.0f/std::sqrt(std::max(Dot(v,v),1.e-12f)));}
inline bool Finite(const XMFLOAT3& v)
{return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline XMFLOAT3 Transform(const XMFLOAT3& p,const XMFLOAT4X4& matrix)
{
    XMFLOAT3 out;
    XMStoreFloat3(&out,XMVector3TransformCoord(XMLoadFloat3(&p),XMLoadFloat4x4(&matrix)));
    return out;
}
inline XMFLOAT3 HeadPoint(float x,float y,float z)
{
    // Convert the original author's coordinates exactly as the model builder:
    // subtract the head pivot and apply the shared length normalization.
    const float normalize=PirateSkyRavagerBaseModel::kPartBindOrigins[1].z/.240f;
    return {x*normalize,(y-.046f)*normalize,(z-.240f)*normalize};
}
inline constexpr std::size_t JawLeft=13,JawRight=20;
inline XMFLOAT3 JawHinge()
{
    const auto& left=PirateSkyRavagerBaseModel::kHeadVertices[9*22+JawLeft];
    const auto& right=PirateSkyRavagerBaseModel::kHeadVertices[9*22+JawRight];
    return {(left.x+right.x)*.5f,(left.y+right.y)*.5f,(left.z+right.z)*.5f};
}
inline bool JawVertex(std::uint16_t index)
{
    // The wedge has 25 elliptical rings of 22 vertices and two end caps.
    // Cut below the upper tooth roots, starting at ring 9 (author z=.276).
    // Endpoints 13/20 share sin(theta)=-.541, below the teeth's -.497.
    // Seam vertices are copied; the forward end cap is rebuilt at this cut.
    if(index<550)return index/22>=9 && index%22>=JawLeft && index%22<=JawRight;
    // Exact independent components from sky_ravager_head.py, revision 1:
    // left/right maw recess + inner glow, jaw floor and backward jaw barb.
    return (index>=1074 && index<1190) || (index>=1442 && index<1558) ||
        (index>=2370 && index<2486) || (index>=2738 && index<2854);
}
inline void MouthTriangle(CpuMesh& mesh,const XMFLOAT3& a,const XMFLOAT3& b,
    const XMFLOAT3& c,const XMFLOAT3& outward)
{
    const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
    const XMFLOAT4 colour{.078f,.071f,.086f,1};
    mesh.vertices.push_back({a,colour});mesh.vertices.push_back({b,colour});mesh.vertices.push_back({c,colour});
    const bool reverse=Dot(Cross(Sub(b,a),Sub(c,a)),outward)<0;
    mesh.indices.push_back(base);mesh.indices.push_back(static_cast<std::uint16_t>(base+(reverse?2:1)));
    mesh.indices.push_back(static_cast<std::uint16_t>(base+(reverse?1:2)));
}
inline void SplitHead(const PirateSkyRavagerBaseModel::MeshSource& source,CpuMesh& head,CpuMesh& jaw)
{
    static_assert(PirateSkyRavagerBaseModel::kModelRevision==1 &&
        std::size(PirateSkyRavagerBaseModel::kHeadVertices)==3492 &&
        std::size(PirateSkyRavagerBaseModel::kHeadIndices)==6764*3,
        "Recheck authored head rings and jaw component ranges after a model revision");
    std::array<int,3492> headRemap,jawRemap;headRemap.fill(-1);jawRemap.fill(-1);
    for(std::size_t triangle=0;triangle<source.indices.size();triangle+=3)
    {
        if(source.indices[triangle]==551 || source.indices[triangle+1]==551 ||
            source.indices[triangle+2]==551)continue;
        const bool moving=JawVertex(source.indices[triangle]) && JawVertex(source.indices[triangle+1]) &&
            JawVertex(source.indices[triangle+2]);
        auto& mesh=moving?jaw:head;auto& remap=moving?jawRemap:headRemap;
        const auto leftTooth=[](std::uint16_t index){return index>=1190 && index<1442;};
        const bool mirrored=leftTooth(source.indices[triangle]) && leftTooth(source.indices[triangle+1]) &&
            leftTooth(source.indices[triangle+2]);
        for(std::size_t corner=0;corner<3;++corner) {
            const auto index=source.indices[triangle+(mirrored && corner>0?3-corner:corner)];
            if(remap[index]<0) {
                auto vertex=source.vertices[index];
                // The author applied side=-1 twice to tooth_l. Restore that
                // exact left row, including winding, rather than leaving both
                // tooth rows superimposed on the right side of the new mouth.
                if(leftTooth(index))vertex.position.x=-vertex.position.x;
                remap[index]=static_cast<int>(mesh.vertices.size());mesh.vertices.push_back(vertex);
            }
            mesh.indices.push_back(static_cast<std::uint16_t>(remap[index]));
        }
    }
    // Matching dark palate/floor close the cut instead of revealing a hollow
    // skull. Opposite winding faces into the mouth on each half. At rest these
    // touch; opening reveals the real upper teeth and recessed inner surface.
    for(std::size_t ring=9;ring<24;++ring) {
        const auto& right=source.vertices[ring*22+JawRight].position;
        const auto& left=source.vertices[ring*22+JawLeft].position;
        const auto& nextRight=source.vertices[(ring+1)*22+JawRight].position;
        const auto& nextLeft=source.vertices[(ring+1)*22+JawLeft].position;
        MouthTriangle(head,left,right,nextRight,{0,-1,0});
        MouthTriangle(head,left,nextRight,nextLeft,{0,-1,0});
        MouthTriangle(jaw,left,right,nextRight,{0,1,0});
        MouthTriangle(jaw,left,nextRight,nextLeft,{0,1,0});
    }
    const auto centre=JawHinge();
    for(std::size_t sector=JawLeft;sector<JawRight;++sector) {
        const auto& a=source.vertices[9*22+sector].position;
        const auto& b=source.vertices[9*22+(sector+1)%22].position;
        MouthTriangle(head,centre,a,b,{0,0,1});
        MouthTriangle(jaw,centre,a,b,{0,0,-1});
    }
    const auto& tipLeft=source.vertices[24*22+JawLeft].position;
    const auto& tipRight=source.vertices[24*22+JawRight].position;
    const auto tipCentre=Mul(Add(tipLeft,tipRight),.5f);
    for(std::size_t sector=0;sector<22;++sector) {
        const auto& a=source.vertices[24*22+sector].position;
        const auto& b=source.vertices[24*22+(sector+1)%22].position;
        if(sector>=JawLeft && sector<JawRight)MouthTriangle(jaw,tipCentre,a,b,{0,0,1});
        else MouthTriangle(head,source.vertices[551].position,a,b,{0,0,1});
    }
    MouthTriangle(head,source.vertices[551].position,tipLeft,tipRight,{0,0,1});
}
inline void ResetMotion(float drive=0,float yaw=0,float pitch=0,float roll=0)
{
    follow.fill({yaw,pitch,roll});followVelocity={};
    flightPulse={};
    glideDrive=std::clamp(drive,0.0f,1.0f);
}
inline void FollowAngle(float target,float rate,float dt,float& angle,float& velocity)
{
    // Shortest-arc critical damping preserves angular velocity through a
    // reversal and through the controller's -pi/+pi heading wrap.
    const float offset=std::remainder(angle-target,DirectX::XM_2PI);
    const float impulse=velocity+rate*offset,decay=std::exp(-rate*dt);
    angle=std::remainder(target+(offset+impulse*dt)*decay,DirectX::XM_2PI);
    velocity=(velocity-rate*impulse*dt)*decay;
}

// Follow actual world attitude, not just the held turn command. A sustained
// turn therefore stays curved, and a reversal travels rearward as an S bend.
// Only simulation advances this chain; posing never advances the followers.
inline void AdvanceMotion(float dt,float drive,float yaw,float turn,float pitch,float roll)
{
    if(!std::isfinite(dt)||dt<=0||!std::isfinite(drive)||!std::isfinite(yaw)||!std::isfinite(turn)||
        !std::isfinite(pitch)||!std::isfinite(roll))return;
    dt=std::min(dt,.1f);
    glideDrive+=(std::clamp(drive,0.0f,1.0f)-glideDrive)*(1-std::exp(-2.6f*dt));
    flightPulse.Advance(dt,glideDrive,turn,pitch,roll);
    const auto& ripple=flightPulse.twist;
    follow[0]={yaw-.091f*(ripple.shoulder.at-ripple.hips.at),pitch,roll};
    const auto& pivots=PirateSkyRavagerBaseModel::kPartBindOrigins;
    for(std::size_t part=1;part<PartCount;++part)
    {
        const auto parent=static_cast<std::size_t>(PirateSkyRavagerBaseModel::kPartParents[part]);
        auto target=follow[parent];
        auto& state=follow[part];
        auto& velocity=followVelocity[part];
        const bool spine=part>=static_cast<std::size_t>(Part::SpineA)&&part<=static_cast<std::size_t>(Part::TailTip);
        float rate=6.0f;
        if(spine) {
            const float link=float(part-static_cast<std::size_t>(Part::SpineA));
            const auto span=Sub(pivots[part],pivots[parent]);
            // The first rear pivot sits almost at the torso origin; reserve
            // a neck-length delay there too. Faster flight draws the chain
            // straighter; each distal link keeps a little more compliance.
            const float metres=std::max(.09f,std::sqrt(Dot(span,span)))*length;
            const float lag=std::clamp(metres*(1+.12f*link)/std::max(12.0f,glideDrive*165.0f),.10f,.28f);
            rate=2.0f/lag;
        } else if(part==static_cast<std::size_t>(Part::Head)) {
            target.yaw=yaw+ripple.eye.at*(.246f-.055f*glideDrive);
            target.pitch*=.92f;rate=28.413f;
        }
        FollowAngle(target.yaw,rate,dt,state.yaw,velocity.yaw);
        FollowAngle(target.pitch,rate*.90f,dt,state.pitch,velocity.pitch);
        FollowAngle(target.roll,rate*1.15f,dt,state.roll,velocity.roll);
    }
}
inline XMMATRIX LimitJointRotation(const XMMATRIX& desired,const XMMATRIX& parent,float limit)
{
    // Bound the final three-dimensional bend, including the travelling wave
    // and banking. The overlapping solid segments must not fold open.
    const auto relative=XMQuaternionNormalize(XMQuaternionRotationMatrix(desired*XMMatrixTranspose(parent)));
    const float angle=2*std::acos(std::clamp(std::abs(XMVectorGetW(relative)),0.0f,1.0f));
    if(angle<=limit)return desired;
    return XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionIdentity(),relative,limit/angle))*parent;
}
inline void Pose(const XMFLOAT3& position,float yaw,float pitch,float roll,
    float phase,float drive,float turn,const BiteMotion::Pose& bite={},const TailMotion::Pose& tail={})
{
    if(!Finite(position)||!std::isfinite(yaw)||!std::isfinite(pitch)||
        !std::isfinite(roll)||!std::isfinite(phase)||!std::isfinite(drive)||
        !std::isfinite(turn)||!std::isfinite(length)||length<=0)return;
    drive=std::clamp(drive,0.0f,1.0f);turn=std::clamp(turn,-1.0f,1.0f);
    const auto bounded=[](float value){return std::isfinite(value)?std::clamp(value,0.0f,1.0f):0.0f;};
    const float jaw=bounded(bite.jaw),reach=bounded(bite.reach),coil=bounded(bite.coil);
    const float tailWeight=bounded(tail.weight);
    const bool flowing=Nightwatch::Enabled();
    flightPulse.phase=phase;flightPulse.drive=glideDrive;
    flightPulse.bank=roll;flightPulse.release=tailWeight;
    const auto blendAngle=[tailWeight](float from,float to) {
        return from+std::remainder(to-from,DirectX::XM_2PI)*tailWeight;
    };
    const auto blendYaw=[&](float from) {
        if(tailWeight<=0)return from;
        float behind=std::remainder(from-yaw,DirectX::XM_2PI);
        const float side=std::isfinite(tail.side)&&tail.side<0?-1.0f:1.0f;
        // A 220-degree release can leave the passive distal follower more
        // than pi behind. Keep that SAME lag direction while fading back;
        // switching to the shortest arc mid-fade would flip the tail once.
        // During preparation weight is already one before turn passes zero.
        if(tail.turn>0 && behind*side>0)behind-=side*DirectX::XM_2PI;
        return yaw+behind*(1-tailWeight);
    };
    root=position;
    std::array<XMMATRIX,PartCount> rotations;
    const auto& ripple=flightPulse.twist;
    const float weight=flowing?(1.f-tailWeight):0.f;
    const float lift=.023f*std::sin(flightPulse.cycle-.767f)*flightPulse.work*weight;
    const auto impact=(flowing && !contactPoseSelectionDepth && PirateSkyRavager::OwnsPlayer())?
        Nightwatch::Reaction::Whole(true):XMFLOAT3{};
    rotations[0]=XMMatrixRotationRollPitchYaw(.046f*impact.z+.035f*coil-.025f*reach+lift,
        impact.x*.061f+weight*(.057f*ripple.ribs.at-.171f*(ripple.eye.at-ripple.ribs.at)),
        -.092f*impact.x+weight*(.23f*flightPulse.lean+.038f*ripple.shoulder.at))*
        XMMatrixRotationRollPitchYaw(pitch,yaw,roll);
    const auto scale=XMMatrixScaling(length,length,length);
    const auto body=scale*rotations[0]*XMMatrixTranslation(position.x,position.y,position.z);
    XMStoreFloat4x4(&world[0],body);
    const auto& pivots=PirateSkyRavagerBaseModel::kPartBindOrigins;
    for(std::size_t part=1;part<PartCount;++part)
    {
        const int parent=PirateSkyRavagerBaseModel::kPartParents[part];
        auto offset=Sub(pivots[part],pivots[static_cast<std::size_t>(parent)]);
        auto state=follow[part];
        // Control already applies the true body turn and damped bank. During
        // the sweep, blend the passive lag toward that frame so the authored
        // whip is not cancelled by a follower still facing the old heading.
        // Pose never mutates the followers, which keep advancing underneath.
        state.yaw=blendYaw(state.yaw);
        state.pitch=blendAngle(state.pitch,pitch);
        state.roll=blendAngle(state.roll,roll);
        float x=0,y=0,z=0;
        float bendLimit=.24f;
        auto attitude=XMMatrixRotationRollPitchYaw(state.pitch,state.yaw,state.roll);
        if(part==static_cast<std::size_t>(Part::Head))
        {
            x=std::sin(phase+.3f)*(flowing?.039f:.008f)*(1-tailWeight)+.095f*coil-.080f*reach;
            y=std::sin(phase+.5f)*(flowing?.061f:.010f)*(1-tailWeight);
            // The skull is buried in the neck by over 2 m. A 0.5 m tuck and
            // 0.4 m extension at this scale remain within that solid overlap.
            offset.z+=-.010f*coil+.008f*reach;
            if(flowing){
                z+=.046f*(ripple.eye.at-ripple.shoulder.at)*(1.f-tailWeight)+.062f*impact.x;
                x-=.051f*impact.y;
            }
            bendLimit=flowing?.306f:.20f;
        }
        else if(part>=static_cast<std::size_t>(Part::SpineA)&&part<=static_cast<std::size_t>(Part::TailTip))
        {
            const float first=pivots[static_cast<std::size_t>(Part::SpineA)].z;
            const float last=pivots[static_cast<std::size_t>(Part::TailTip)].z;
            const float rear=std::clamp((first-pivots[part].z)/(first-last),0.0f,1.0f);
            // These are absolute wave angles, not an angle repeatedly added
            // at every joint. Phase follows bind distance, not part number.
            const float amplitude=(flowing?(.113f+.364f*rear)*(1-.26f*glideDrive):
                (.045f+.145f*rear)*(1-.42f*glideDrive))*(1-tailWeight);
            const float wave=phase+pivots[part].z*(flowing?9.61f:8.5f);
            y=(std::sin(wave)+(flowing?.116f*std::sin(2.f*wave+.62f):0.f))*amplitude;
            x=std::sin(wave+1.1f)*amplitude*(flowing?.64f:.38f);
            x+=(.065f*coil-.030f*reach)*(1-rear);
            z=std::sin(wave+.4f)*amplitude*(flowing?.29f:.10f);
            if(flowing && PiratePrologue::Active() && PiratePrologue::Stage()>=8){
                const float drift=phase*.52f+pivots[part].z*6.9f;
                const float lag=rear*(1.f-tailWeight);
                // The neck leads a climb. Leave the tail below the
                // turning arc, then let it follow as the bank unwinds.
                x+=lag*(.113f*std::sin(drift+.52f)-.20f*std::clamp(pitch,-.67f,.67f));
                y+=lag*(.093f*std::sin(drift)-.126f*std::clamp(turn,-1.f,1.f));
                z+=lag*(.062f*std::sin(drift+1.3f)-.20f*std::clamp(roll,-.61f,.61f));
            }
            const auto joint=part-static_cast<std::size_t>(Part::SpineA);
            const float sweepYaw=std::isfinite(tail.spineYaw[joint])?
                std::clamp(tail.spineYaw[joint],-1.5f,1.5f)*tailWeight:0.0f;
            const float sweepPitch=std::isfinite(tail.spinePitch[joint])?
                std::clamp(tail.spinePitch[joint],-1.5f,1.5f)*tailWeight:0.0f;
            const float sweepRoll=std::isfinite(tail.spineRoll[joint])?
                std::clamp(tail.spineRoll[joint],-1.5f,1.5f)*tailWeight:0.0f;
            // All three authored channels are cumulative body-relative
            // attitudes. Apply once, then retain the actual 3D joint cap.
            attitude=XMMatrixRotationRollPitchYaw(state.pitch+sweepPitch,
                state.yaw+sweepYaw,state.roll+sweepRoll);
            bendLimit=flowing?.34f+.125f*rear*(1-tailWeight):.30f;
        }
        else
        {
            const float side=part==static_cast<std::size_t>(Part::LeftFin)?-1.0f:1.0f;
            // Broad fins trim lift and bank gradually; the low-amplitude
            // shared breathing wave keeps them from flapping independently.
            z=side*(.018f*std::sin(phase+.45f)+glideDrive*.035f)+turn*.075f+
                (state.roll-roll)*.20f;
            x=std::sin(phase)*.009f+(state.pitch-pitch)*.25f;
            z+=side*(.045f*coil-.025f*reach);
            attitude=rotations[0];
        }
        const auto desired=XMMatrixRotationRollPitchYaw(x,y,z)*attitude;
        rotations[part]=LimitJointRotation(desired,rotations[static_cast<std::size_t>(parent)],bendLimit);
        // Attach at the exact parent-relative bind pivot, but orient in the
        // delayed world frame. Multiplying that frame by the parent again
        // would reintroduce the immediate rigid-body turn and double yaw.
        const auto joint=Transform(offset,world[static_cast<std::size_t>(parent)]);
        XMStoreFloat4x4(&world[part],scale*rotations[part]*XMMatrixTranslation(joint.x,joint.y,joint.z));
    }
    const auto& head=world[static_cast<std::size_t>(Part::Head)];
    // Exact socket anchors from the authored manifest, Head-pivot local.
    const XMFLOAT3 socket=flowing?XMFLOAT3{.0206f,.0228f,.0712f}:XMFLOAT3{.020412f,-.002897f,.058422f};
    eyes[0]=Transform({-socket.x,socket.y,socket.z},head);
    eyes[1]=Transform(socket,head);
    const auto hinge=flowing?XMFLOAT3{0,.018f,.035f}:JawHinge();
    const auto jawLocal=XMMatrixTranslation(-hinge.x,-hinge.y,-hinge.z)*
        XMMatrixRotationX(jaw*JawOpenAngle)*XMMatrixTranslation(hinge.x,hinge.y,hinge.z);
    XMStoreFloat4x4(&jawWorld,jawLocal*XMLoadFloat4x4(&head));
    // The swept bite follows the centre between the actual two jaw poses;
    // these are tooth-row anchors, independent of the camera and eye sockets.
    biteBase=Mul(Add(Transform(HeadPoint(0,.037f,.290f),head),
        Transform(HeadPoint(0,.027f,.290f),jawWorld)),.5f);
    biteTip=Mul(Add(Transform(HeadPoint(0,.030f,.334f),head),
        Transform(HeadPoint(0,.022f,.334f),jawWorld)),.5f);
    // Real rear centreline samples from sky_ravager_anatomy.py's authored
    // section centres: SpineC -.380, SpineD -.460, TailTip -.560 / -.640.
    // Author coordinates are normalized once, then made bind-pivot local.
    constexpr std::array<Part,4> tailParts{{Part::SpineC,Part::SpineD,Part::TailTip,Part::TailTip}};
    constexpr std::array<XMFLOAT3,4> tailCentres{{
        {0,-.0116f,-.380f},{0,.0076f,-.460f},
        {0,.039454545f,-.560f},{0,.068f,-.640f}}};
    const float normalize=pivots[static_cast<std::size_t>(Part::Head)].z/.240f;
    for(std::size_t sample=0;sample<tailCentres.size();++sample) {
        const auto part=static_cast<std::size_t>(tailParts[sample]);
        tailPoints[sample]=Transform(Sub(Mul(tailCentres[sample],normalize),pivots[part]),world[part]);
    }
    // The actual central streamer's final cap is vertex 265: 184 core
    // vertices followed by the 82-vertex centre streamer. No root proxy or
    // synthetic fan contributes to tail collision or the visible sweep.
    static_assert(PirateSkyRavagerBaseModel::kModelRevision==1 &&
        std::size(PirateSkyRavagerBaseModel::kTailTipVertices)==512,
        "Recheck tail section centres and central-streamer tip after a model revision");
    const auto& tailTip=PirateSkyRavagerBaseModel::kTailTipVertices[265];
    tailPoints[4]=Transform({tailTip.x,tailTip.y,tailTip.z},world[static_cast<std::size_t>(Part::TailTip)]);
    cameraTarget=Transform(PirateSkyRavagerBaseModel::kCameraTargetOffset,world[0]);
    if(PirateSkyRavager::OwnsPlayer() && contactPoseSelectionDepth==0) {
        std::array<XMFLOAT4X4,PartCount+1> matrices;
        std::copy(world.begin(),world.end(),matrices.begin());matrices[PartCount]=jawWorld;
        PiratePlayerColossusContact::Publish(PiratePlayerColossusContact::Form::SkyRavager,
            matrices.data(),matrices.size());
    }
}
inline void Initialize()
{
    ready=false;length=50.0f;ResetMotion();
    if(!PiratePlayerColossusContact::Begin(PiratePlayerColossusContact::Form::SkyRavager,PartCount+1))
        throw std::runtime_error("Player sky contact could not be prepared.");
    for(std::size_t part=0;part<PartCount;++part)
    {
        auto source=PirateSkyRavagerBaseModel::BuildPart(static_cast<Part>(part));
        CpuMesh cpu;
        if(part==static_cast<std::size_t>(Part::Head)) {
            CpuMesh jaw;SplitHead(source,cpu,jaw);
            if(!PiratePlayerColossusContact::InitializeMeshPart(PiratePlayerColossusContact::Form::SkyRavager,PartCount,jaw))
                throw std::runtime_error("Player sky jaw contact triangles could not be indexed.");
            jawMesh=CreateRenderMesh(std::move(jaw));
        } else {cpu.vertices=std::move(source.vertices);cpu.indices=std::move(source.indices);}
        if(!PiratePlayerColossusContact::InitializeMeshPart(PiratePlayerColossusContact::Form::SkyRavager,part,cpu))
            throw std::runtime_error("Player sky contact triangles could not be indexed.");
        meshes[part]=CreateRenderMesh(std::move(cpu));
    }
    Pose({0,180,0},0,0,0,0,0,0);ready=true;
}
inline void Clear()
{
    PiratePlayerColossusContact::Clear(PiratePlayerColossusContact::Form::SkyRavager);
    ready=false;for(auto& mesh:meshes)mesh={};jawMesh={};world={};jawWorld={};eyes={};tailPoints={};
    root=cameraTarget=biteBase=biteTip={};length=50.0f;ResetMotion();
}
inline void AppendObjects()
{
    if(!ready)return;
    if(Nightwatch::Form(Nightwatch::Asset::Sky,world.data(),PirateSkyRavagerBaseModel::kPartBindOrigins.data(),unsigned(PartCount),length,&jawWorld,&flightPulse,
        !contactPoseSelectionDepth && PirateSkyRavager::OwnsPlayer(),&flightPulse.twist))return;
    for(std::size_t part=0;part<PartCount;++part)
    {
        Object object;object.mesh=meshes[part];object.worldOverride=world[part];object.useWorldOverride=true;
        object.scale={length,length,length};
        object.position={world[part]._41,world[part]._42,world[part]._43};
        object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        g_dynamicObjects.push_back(std::move(object));
    }
    Object jaw; jaw.mesh=jawMesh;jaw.worldOverride=jawWorld;jaw.useWorldOverride=true;
    jaw.scale={length,length,length};jaw.position={jawWorld._41,jawWorld._42,jawWorld._43};
    jaw.graphicsGroup=PirateGraphics::RenderGroup::Actors;jaw.excludeFromWaterReflection=true;
    g_dynamicObjects.push_back(std::move(jaw));
}
}
