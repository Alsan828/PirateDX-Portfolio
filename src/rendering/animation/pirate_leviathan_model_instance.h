#pragma once
#include "resources/characters/generated/pirate_leviathan_base_model.generated.h"
#include "pirate_leviathan_motion.h"
#include "pirate_leviathan_roar_motion.h"
#include "pirate_leviathan_dismiss_motion.h"
#include "pirate_leviathan_flight_motion.h"
#include "pirate_leviathan_beam_motion.h"
#include "gameplay/creatures/colossus/pirate_colossus_seabed.h"
#include "gameplay/creatures/colossus/pirate_colossus_foot_support.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

// The reference-driven sea leviathan is the active model. The former humanoid
// model and planted-foot controller remain archived in their original files;
// this header does not include or create either of them.
namespace PirateColossusTest::Model
{
using Part=PirateLeviathanBaseModel::Part;
inline constexpr std::size_t PartCount=static_cast<std::size_t>(Part::Count);
inline constexpr std::array<float,2> Lengths{{110.0f,150.0f}};
static_assert(PirateLeviathanBaseModel::kPartBindOrigins.size()==PartCount);
static_assert(PirateLeviathanBaseModel::kPartParents.size()==PartCount);
static_assert(PirateLeviathanMotion::kPartCount==PartCount);
static_assert(PirateLeviathanContact::PartCount==PartCount);

inline std::array<RenderMesh,PartCount> meshes;
inline std::array<std::vector<XMFLOAT3>,PartCount> positions;
inline std::array<std::vector<std::uint16_t>,PartCount> indices;
inline std::array<XMFLOAT4X4,PartCount> world;
inline PirateColossusSeabed::MeshSource floorSource;
inline XMFLOAT3 navalFloorOrigin{};
inline PirateColossusFootSupport::TriangleIndex floorIndex;
inline XMFLOAT3 root{},headPosition{},cameraTarget{},worldBoundsMin{},worldBoundsMax{};
inline XMFLOAT3 normalizedBoundsMin{},normalizedBoundsMax{};
inline float heading=0,length=Lengths[0],headAltitude=0,highestAltitude=0,lowestAltitude=0;
inline float boundsHalfWidth=0,foreReach=0,aftReach=0;
inline int lengthIndex=0,cameraIndex=0;
inline bool ready=false;

inline XMFLOAT3 Add(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline XMFLOAT3 Sub(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline XMFLOAT3 Mul(const XMFLOAT3& v,float s) { return {v.x*s,v.y*s,v.z*s}; }
inline float Dot(const XMFLOAT3& a,const XMFLOAT3& b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline XMFLOAT3 Cross(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline bool Finite(const XMFLOAT3& v)
{ return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
inline XMFLOAT3 Unit(const XMFLOAT3& v)
{ return Mul(v,1.0f/std::sqrt(std::max(Dot(v,v),1.e-12f))); }
inline XMFLOAT3 RotateYaw(const XMFLOAT3& v,float yaw)
{
    const float c=std::cos(yaw),s=std::sin(yaw);
    return {v.x*c+v.z*s,v.y,-v.x*s+v.z*c};
}
inline XMFLOAT3 Transform(const XMFLOAT3& v,const XMFLOAT4X4& matrix)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result,XMVector3TransformCoord(XMLoadFloat3(&v),XMLoadFloat4x4(&matrix)));
    return result;
}

inline PirateColossusFootSupport::MeshView FloorView()
{
    const auto translation=navalForms?navalFloorOrigin:
        g_game.islands.empty()?XMFLOAT3{}:g_game.islands.front().position;
    return {floorSource.vertices.data(),floorSource.vertices.size(),
        floorSource.indices.data(),floorSource.indices.size(),translation};
}

inline float FloatingRootY(float surfaceY,float scale)
{
    return surfaceY-PirateLeviathanBaseModel::kWaterlineOffset.y*scale;
}

struct PoseFrame
{
    bool valid=false;
    std::array<XMFLOAT4X4,PartCount> world{};
    XMFLOAT3 root{},headPosition{},cameraTarget{},boundsMin{},boundsMax{};
    float heading=0,length=0;
};

// Values come from accepted movement, not raw held keys. The caller smooths
// drive/turn and integrates one continuous phase so changing speed does not
// reset a fin or tail cycle. Flight action poses share the actual support mesh.
inline Nightwatch::Gesture::Spine acceptedTwist{};
struct MotionFrame
{
    Nightwatch::Gesture::Spine twist{};
    float roarSeconds=-1;   // Accepted entrance clock; negative is ordinary control.
    float dismissSeconds=-1; // Accepted exit clock; its final pose holds until transfer.
    float drive=0;           // Actual planar speed / maximum speed, 0..1.
    float turn=0;            // Actual yaw rate / maximum yaw rate, -1..1.
    float lookYaw=0,lookPitch=0; // Small accepted free-look angles, player form only.
    float flightWeight=0;    // Suppression of the underlying surface stroke.
    PirateLeviathanMotion::Pose flightPose{}; // Accepted, smoothed action angles.
    float forward=1,side=0;  // Smoothed accepted planar direction in body axes.
    float startProgress=1,stopProgress=1; // Neutral-ended gestures; 1 is inactive.
};

inline float MotionRange(float from,float to,float value)
{
    const float t=std::clamp((value-from)/(to-from),0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}

// Build once, inspect the actual animated bounds against the visible seabed,
// then commit. Planning never moves the rendered body or its public anchors.
inline bool BuildPose(const XMFLOAT3& position,float yaw,float scale,float phase,
    float flightBlend,PoseFrame& output,float pitch=0,float roll=0,
    const MotionFrame& motion=MotionFrame{})
{
    if(!Finite(position)||!std::isfinite(yaw)||!std::isfinite(scale)||scale<=0 ||
        !std::isfinite(phase)||!std::isfinite(flightBlend)||
        !std::isfinite(pitch)||!std::isfinite(roll)||
        !std::isfinite(motion.drive)||!std::isfinite(motion.turn)||
        !std::isfinite(motion.lookYaw)||!std::isfinite(motion.lookPitch)||
        !std::isfinite(motion.flightWeight)||!std::isfinite(motion.roarSeconds)||
        !std::isfinite(motion.dismissSeconds)||
        !std::isfinite(motion.forward)||!std::isfinite(motion.side)||
        !std::isfinite(motion.startProgress)||!std::isfinite(motion.stopProgress))return false;
    for(const auto& joint:motion.flightPose.parts)
        if(!std::isfinite(joint.pitch)||!std::isfinite(joint.yaw)||!std::isfinite(joint.roll))return false;
    PoseFrame candidate;
    candidate.root=position;candidate.length=scale;
    candidate.heading=std::remainder(yaw,DirectX::XM_2PI);
    phase=std::remainder(phase,DirectX::XM_2PI);
    const float airborne=std::clamp(flightBlend,0.0f,1.0f);
    const float drive=std::clamp(motion.drive,0.0f,1.0f);
    const float turn=std::clamp(motion.turn,-1.0f,1.0f);
    const float action=std::clamp(motion.flightWeight,0.0f,1.0f);
    const float surfaceMotion=1-action*.85f;
    const auto authored=PirateLeviathanMotion::Locomotion(phase,drive,
        std::clamp(motion.forward,-1.0f,1.0f),std::clamp(motion.side,-1.0f,1.0f),turn,
        std::clamp(motion.startProgress,0.0f,1.0f),std::clamp(motion.stopProgress,0.0f,1.0f));
    const BeamMotion::Pose neutralBeam{};
    const bool beamEnabled=!processingNpc;
    const auto& beamPose=beamEnabled?BeamMotion::Read():neutralBeam;
    // Dismissal owns the final pose even if a stale entrance clock is
    // present. Each pure action is sampled once, never added twice.
    const auto roar=RoarMotion::Sample(motion.dismissSeconds>=0?-1.0f:motion.roarSeconds);
    const auto dismiss=DismissMotion::Sample(motion.dismissSeconds);
    // Retain the flight/landing spread and movement clocks. The same action
    // angles still affect the real mesh, support bounds and water contacts.
    const float beamWeight=(1-airborne*.45f)*(1-action*.25f);
    const auto body=static_cast<std::size_t>(Part::Body);
    const auto& torso=authored.parts[body];
    const auto& beamTorso=beamPose.parts[body];
    float bodyPitch=std::clamp(pitch+torso.pitch*surfaceMotion+motion.flightPose.parts[body].pitch+
        beamTorso.pitch*beamWeight,-.35f,.35f);
    float bodyRoll=std::clamp(roll+torso.roll*surfaceMotion+motion.flightPose.parts[body].roll+beamTorso.roll*beamWeight,-.35f,.35f);
    float bodyYaw=candidate.heading+torso.yaw*surfaceMotion+motion.flightPose.parts[body].yaw+beamTorso.yaw*beamWeight;
    const auto& spine=motion.twist;
    const bool carried=beamEnabled && Nightwatch::Enabled() && PirateColossusTest::OwnsPlayer();
    const auto recoil=carried?Nightwatch::Reaction::Whole(false):XMFLOAT3{};
    const float attention=carried?(1.f-.94f*Beam::aimBlend)*(1.f-.47f*action):0.f;
    if(carried){
        const float trail=spine.eye.at-spine.ribs.at;
        bodyYaw+=(.076f*spine.ribs.at-.179f*trail)*attention+.046f*recoil.x;
        bodyPitch+=.043f*recoil.z-.037f*recoil.y;
        bodyRoll-=.077f*spine.ribs.at*attention+.069f*recoil.x;
    }
    if(roar.weight>0) {
        const auto roarAngles=PirateLeviathanMotion::Mix(
            PirateLeviathanMotion::Angles{bodyPitch,bodyYaw-candidate.heading,bodyRoll},
            roar.pose.parts[body],roar.weight);
        bodyPitch=roarAngles.pitch;bodyYaw=candidate.heading+roarAngles.yaw;bodyRoll=roarAngles.roll;
    }
    if(dismiss.weight>0) {
        const auto dismissAngles=PirateLeviathanMotion::Mix(
            PirateLeviathanMotion::Angles{bodyPitch,bodyYaw-candidate.heading,bodyRoll},
            dismiss.pose.parts[body],dismiss.weight);
        bodyPitch=dismissAngles.pitch;bodyYaw=candidate.heading+dismissAngles.yaw;bodyRoll=dismissAngles.roll;
    }
    const bool listening=PiratePrologue::Witness::part() && Nightwatch::Enabled();
    const float notice=listening?PiratePrologue::Crest():-1.f;
    const auto swivel=[](float t,float a,float b){
        return Nightwatch::Anatomy::S(t,a,b)-Nightwatch::Anatomy::S(t,4.96f+.24f*a,9.18f+.31f*a);
    };
    if(listening){
        // The neck locates the approaching deck before the keel rolls.
        const float bank=swivel(notice,1.394f,3.314f);
        const float breath=PiratePrologue::Witness::heave();
        bodyYaw+=.329f*bank;
        bodyPitch+=(.036f-.048f*breath-bodyPitch)*bank;
        bodyRoll+=(.062f-bodyRoll)*bank;
    }
    const auto bodyMatrix=XMMatrixScaling(scale,scale,scale)*
        XMMatrixRotationRollPitchYaw(bodyPitch,bodyYaw,bodyRoll)*
        XMMatrixTranslation(position.x,position.y,position.z);
    XMStoreFloat4x4(&candidate.world[body],bodyMatrix);

    // Original flight key poses replace the old small launch/landing pulses.
    // Their root path is resolved by the controller before terrain support.
    // Each local pivot uses its parent transform, including all inherited
    // tail rotations, so the last segments cannot detach during a turn.
    for(std::size_t part=0;part<PartCount;++part)
    {
        if(part==body)continue;
        const int parent=PirateLeviathanBaseModel::kPartParents[part];
        if(parent<0 || static_cast<std::size_t>(parent)>=part)return false;
        const auto parentPart=static_cast<std::size_t>(parent);
        const auto offset=Sub(PirateLeviathanBaseModel::kPartBindOrigins[part],
            PirateLeviathanBaseModel::kPartBindOrigins[parentPart]);
        const auto& joint=authored.parts[part];
        const auto& beamJoint=beamPose.parts[part];
        const auto& flightJoint=motion.flightPose.parts[part];
        float localPitch=joint.pitch*surfaceMotion+flightJoint.pitch;
        float localYaw=joint.yaw*surfaceMotion+flightJoint.yaw;
        float localRoll=joint.roll*surfaceMotion+flightJoint.roll;
        // Head compensation belongs after the existing aiming blend; adding
        // it before that blend would erase it precisely while firing.
        if(static_cast<Part>(part)!=Part::Head)
        {
            localPitch+=beamJoint.pitch*beamWeight;
            localYaw+=beamJoint.yaw*beamWeight;
            localRoll+=beamJoint.roll*beamWeight;
        }
        if(Nightwatch::Enabled()){
            const auto piece=static_cast<Part>(part);
            const float pressure=beamEnabled?Beam::aimBlend:0.f;
            const float stroke=surfaceMotion*(.052f+.082f*drive);
            if(piece==Part::LeftFin || piece==Part::RightFin){
                const float side=piece==Part::LeftFin?-1.f:1.f;
                localRoll+=side*(stroke*std::sin(phase-.62f)-.117f*pressure);
                localYaw+=side*(.85f*stroke*std::cos(phase-.26f)+.079f*pressure);
                localPitch+=.38f*stroke*std::cos(phase-.77f);
                localRoll+=side*.116f*spine.shoulder.at*attention;
                localYaw+=.128f*(spine.shoulder.at-spine.hips.at)*attention+.061f*recoil.x;
            }else if(piece==Part::TailRoot || piece==Part::TailTip || piece==Part::TailFluke){
                const float t=piece==Part::TailRoot?0.f:piece==Part::TailTip?.53f:1.f;
                localPitch+=stroke*(.38f+t*.39f)*std::sin(phase-.7f-1.9f*t);
                localRoll+=stroke*.46f*std::cos(phase-1.87f*t);
                const float arrive=piece==Part::TailRoot?spine.hips.at:
                    piece==Part::TailTip?.5f*(spine.hips.at+spine.tip.at):spine.tip.at;
                const auto sway=carried?Nightwatch::Reaction::Whole(false,.13f+t*.29f):XMFLOAT3{};
                localYaw-=(.129f*arrive+.148f*(spine.ribs.at-arrive))*attention+.052f*sway.x;
                localPitch+=.055f*sway.z;
                localRoll-=.037f*sway.y;
            }
        }
        switch(static_cast<Part>(part))
        {
        case Part::LeftFin:
            localRoll=std::clamp(localRoll,-.55f,.40f);
            localPitch=std::clamp(localPitch,-.20f,.20f);
            break;
        case Part::RightFin:
            localRoll=std::clamp(localRoll,-.40f,.55f);
            localPitch=std::clamp(localPitch,-.20f,.20f);
            break;
        case Part::TailRoot:
        case Part::TailTip:
        case Part::TailFluke:
            localPitch=std::clamp(localPitch,-.22f,.22f);
            break;
        case Part::Head:
            localPitch=std::clamp(localPitch,-.09f,.09f);
            localYaw=std::clamp(localYaw,-.16f,.16f);
            localRoll=std::clamp(localRoll,-.09f,.09f);
            // A modest neck turn follows ordinary free look. Flight keeps its
            // authored head posture; aim, roar, dismissal and firing lock still
            // blend/override afterwards. These are real mesh/support anchors.
            localPitch+=std::clamp(motion.lookPitch,-.10f,.12f)*(1-action*.55f);
            localYaw+=std::clamp(motion.lookYaw,-.22f,.22f)*(1-action*.55f);
            localYaw+=(.173f*spine.eye.at+.211f*(spine.eye.at-spine.ribs.at))*attention;
            localRoll+=.058f*spine.eye.at*attention+.051f*recoil.x;
            localPitch+=attention*(.067f*recoil.z-.041f*recoil.y);
            if(beamEnabled) {
                localPitch=localPitch*(1-Beam::aimBlend)+Beam::headPitch;
                localYaw=localYaw*(1-Beam::aimBlend)+Beam::headYaw;
                localRoll*=1-Beam::aimBlend;
            }
            localPitch+=beamJoint.pitch*beamWeight;
            localYaw+=beamJoint.yaw*beamWeight;
            localRoll+=beamJoint.roll*beamWeight;
            break;
        case Part::LowerJaw:
            localPitch=std::clamp(localPitch,0.0f,.06f)+(beamEnabled?Beam::jawOpen:0.0f);
            break;
        default:return false;
        }
        // Entrance ownership blends AFTER ordinary head limits/aim. The
        // closed mouth and neutral pose return continuously before control.
        if(roar.weight>0) {
            auto target=roar.pose.parts[part];
            if(static_cast<Part>(part)==Part::Head)
                target.pitch=std::clamp(target.pitch,RoarMotion::HeadPitchMinimum,.09f);
            if(static_cast<Part>(part)==Part::LowerJaw)
                target.pitch=std::clamp(roar.jaw,0.0f,RoarMotion::JawMaximum);
            const auto roarAngles=PirateLeviathanMotion::Mix(
                PirateLeviathanMotion::Angles{localPitch,localYaw,localRoll},target,roar.weight);
            localPitch=roarAngles.pitch;localYaw=roarAngles.yaw;localRoll=roarAngles.roll;
        }
        // Dismissal closes the jaw and collects fins/head after the existing
        // aim/flight layers. The same matrices feed bounds, water and support.
        if(dismiss.weight>0) {
            auto target=dismiss.pose.parts[part];
            if(static_cast<Part>(part)==Part::Head)
                target.pitch=std::clamp(target.pitch,-.09f,DismissMotion::HeadPitchMaximum);
            if(static_cast<Part>(part)==Part::LowerJaw)
                target.pitch=std::clamp(dismiss.jaw,0.0f,DismissMotion::JawMaximum);
            const auto dismissAngles=PirateLeviathanMotion::Mix(
                PirateLeviathanMotion::Angles{localPitch,localYaw,localRoll},target,dismiss.weight);
            localPitch=dismissAngles.pitch;localYaw=dismissAngles.yaw;localRoll=dismissAngles.roll;
        }
        if(listening){
            const float lock=swivel(notice,.974f,2.915f);
            const float breath=PiratePrologue::Witness::heave();
            const auto piece=static_cast<Part>(part);
            if(piece==Part::Head){
                const float lead=Nightwatch::Anatomy::S(notice,1.09f,2.3f)-Nightwatch::Anatomy::S(notice,2.38f,3.4f);
                localYaw+=(.295f+.14f*lead-localYaw)*lock;
                localPitch+=(.469f+.022f*breath-localPitch)*lock;
                localRoll+=(.427f+.024f*breath-localRoll)*lock;
            }else if(piece==Part::LowerJaw){
                localPitch+=(.058f+.086f*breath-localPitch)*lock;
            }else if(piece==Part::TailRoot || piece==Part::TailTip || piece==Part::TailFluke){
                const float lag=piece==Part::TailRoot?.5f:piece==Part::TailTip?.96f:1.394f;
                localYaw-=.237f*(swivel(notice,1.394f,3.314f)-swivel(notice-lag,1.394f,3.314f));
            }
        }
        const auto matrix=XMMatrixRotationRollPitchYaw(localPitch,localYaw,localRoll)*
            XMMatrixTranslation(offset.x,offset.y,offset.z)*XMLoadFloat4x4(&candidate.world[parentPart]);
        XMStoreFloat4x4(&candidate.world[part],matrix);
        if(static_cast<Part>(part)==Part::Head && roar.weight==0 && motion.dismissSeconds<0 &&
            beamEnabled && Beam::phase==Beam::Phase::Firing && Beam::headLocked)
        {
            // Keep the real neck pivot's new translation, but lock the head's
            // world rotation before the jaw, bounds and support are evaluated.
            // The snapshot is normalized, so every pose uses its own scale.
            for(int row=0;row<3;++row)
                for(int column=0;column<3;++column)
                    candidate.world[part].m[row][column]=Beam::firingHeadBasis.m[row][column]*scale;
        }
    }

    const float infinity=std::numeric_limits<float>::infinity();
    candidate.boundsMin={infinity,infinity,infinity};
    candidate.boundsMax={-infinity,-infinity,-infinity};
    for(std::size_t part=0;part<PartCount;++part)
    {
        if(positions[part].empty())return false;
        for(const auto& local:positions[part])
        {
            const auto point=Transform(local,candidate.world[part]);
            if(!Finite(point))return false;
            candidate.boundsMin.x=std::min(candidate.boundsMin.x,point.x);
            candidate.boundsMin.y=std::min(candidate.boundsMin.y,point.y);
            candidate.boundsMin.z=std::min(candidate.boundsMin.z,point.z);
            candidate.boundsMax.x=std::max(candidate.boundsMax.x,point.x);
            candidate.boundsMax.y=std::max(candidate.boundsMax.y,point.y);
            candidate.boundsMax.z=std::max(candidate.boundsMax.z,point.z);
        }
    }
    candidate.headPosition=Transform(PirateLeviathanBaseModel::kHeadReferenceOffset,
        candidate.world[static_cast<std::size_t>(PirateLeviathanBaseModel::kHeadReferencePart)]);
    candidate.cameraTarget=Transform(PirateLeviathanBaseModel::kCameraTargetOffset,candidate.world[body]);
    if(!Finite(candidate.headPosition)||!Finite(candidate.cameraTarget)||
        !Finite(candidate.boundsMin)||!Finite(candidate.boundsMax)||
        candidate.boundsMax.y<=candidate.boundsMin.y)return false;
    candidate.valid=true;
    output=candidate;
    return true;
}

inline bool CommitPose(const PoseFrame& candidate)
{
    if(!candidate.valid)return false;
    root=candidate.root;heading=candidate.heading;length=candidate.length;
    world=candidate.world;headPosition=candidate.headPosition;cameraTarget=candidate.cameraTarget;
    if(processingNpc)PirateLeviathanContact::Publish(world);
    else if(PirateColossusTest::OwnsPlayer())
        PiratePlayerColossusContact::Publish(PiratePlayerColossusContact::Form::Leviathan,world.data(),world.size());
    worldBoundsMin=candidate.boundsMin;worldBoundsMax=candidate.boundsMax;
    headAltitude=headPosition.y;highestAltitude=worldBoundsMax.y;lowestAltitude=worldBoundsMin.y;
    ready=true;
    return true;
}

inline bool Pose(const XMFLOAT3& position,float yaw,float scale,float phase,
    float flightBlend,float pitch=0,float roll=0,bool publish=true,
    const MotionFrame& motion=MotionFrame{})
{
    PoseFrame candidate;
    if(!BuildPose(position,yaw,scale,phase,flightBlend,candidate,pitch,roll,motion))return false;
    return !publish || CommitPose(candidate);
}

// The body's actual animated XZ AABB is a fixed world-space rectangle. It is
// not a foot, so never tilt or project that rectangle onto a local floor frame.
inline bool ClearSeabed(const PoseFrame& frame,float clearance=3.0f,float minDepth=100.0f)
{
    using namespace PirateColossusFootSupport::Detail;
    if(!frame.valid || !Finite(frame.boundsMin) || !Finite(frame.boundsMax) ||
        !std::isfinite(clearance) || clearance<0 || !std::isfinite(minDepth) || minDepth<0 ||
        g_game.islands.empty())return false;
    try
    {
        const double minX=frame.boundsMin.x,maxX=frame.boundsMax.x;
        const double minZ=frame.boundsMin.z,maxZ=frame.boundsMax.z;
        const double area=(maxX-minX)*(maxZ-minZ);
        if(!std::isfinite(area) || area<=0 || minX>=maxX || minZ>=maxZ)return false;
        const std::vector<V2> rectangle{{minX,minZ},{maxX,minZ},{maxX,maxZ},{minX,maxZ}};
        const auto& island=g_game.islands.front();
        for(const auto& p:rectangle)
            if(std::hypot(p.x-island.position.x,p.z-island.position.z)>=SeabedRadius-5.0)return false;
        double coveredArea=0,highestFloor=-std::numeric_limits<double>::infinity();
        std::size_t triangleCount=0;
        std::vector<V2> clipped,scratch;
        clipped.reserve(7);scratch.reserve(7);
        const bool complete=ForEachTriangle(FloorView(),&floorIndex,minX,maxX,minZ,maxZ,
            [&](const Triangle& triangle) {
                if(std::max({triangle.a.x,triangle.b.x,triangle.c.x})<minX ||
                    std::min({triangle.a.x,triangle.b.x,triangle.c.x})>maxX ||
                    std::max({triangle.a.z,triangle.b.z,triangle.c.z})<minZ ||
                    std::min({triangle.a.z,triangle.b.z,triangle.c.z})>maxZ)return true;
                V2 a=XZ(triangle.a),b=XZ(triangle.b),c=XZ(triangle.c);
                if(triangle.denominator<0)std::swap(b,c);
                clipped=rectangle;
                if(!Clip(clipped,a,b,scratch)||!Clip(clipped,b,c,scratch)||!Clip(clipped,c,a,scratch))return false;
                if(clipped.empty())return true;
                const double overlap=std::abs(SignedArea(clipped));
                if(!std::isfinite(overlap))return false;
                if(overlap>area*1.e-12) {coveredArea+=overlap;++triangleCount;}
                for(const auto& point:clipped) {
                    const double floorY=Height(triangle,point);
                    if(!std::isfinite(floorY))return false;
                    highestFloor=std::max(highestFloor,floorY);
                }
                return true;
            });
        const double tolerance=std::max(1.e-5,area*5.e-7);
        return complete && triangleCount>0 && std::isfinite(coveredArea) &&
            std::abs(coveredArea-area)<=tolerance && std::isfinite(highestFloor) &&
            highestFloor<=double(seabedConfig.seaLevel)-minDepth &&
            highestFloor<=double(frame.boundsMin.y)-clearance;
    }
    catch(...) {return false;}
}

inline bool InitialPlacement()
{
    if(g_game.islands.empty())return false;
    const auto& island=g_game.islands.front();
    // Ordinary sample bed, not land: keep the whole first reference model
    // outside the coastal ramp and inside the explicit laboratory boundary.
    for(const float radius:{800.0f,880.0f,960.0f})
    {
        const XMFLOAT3 position{island.position.x+radius*.35f,FloatingRootY(seabedConfig.seaLevel,length),
            island.position.z-radius*.93675f};
        PoseFrame candidate;
        if(!BuildPose(position,0,length,0,0,candidate))continue;
        if(!ClearSeabed(candidate))continue;
        return CommitPose(candidate);
    }
    return false;
}

inline void Initialize(bool laboratory=true)
{
    ready=false;PirateLeviathanContact::Clear();
    if(!PiratePlayerColossusContact::Begin(PiratePlayerColossusContact::Form::Leviathan,PartCount))
        throw std::runtime_error("Player leviathan contact could not be prepared.");
    const float infinity=std::numeric_limits<float>::infinity();
    normalizedBoundsMin={infinity,infinity,infinity};normalizedBoundsMax={-infinity,-infinity,-infinity};
    for(std::size_t part=0;part<PartCount;++part)
    {
        auto source=PirateLeviathanBaseModel::BuildPart(static_cast<Part>(part));
        indices[part]=source.indices; // One CPU topology copy for the animated water contact shell.
        positions[part].clear();
        positions[part].reserve(source.vertices.size());
        for(const auto& vertex:source.vertices)
        {
            positions[part].push_back(vertex.position);
            const auto bind=Add(vertex.position,PirateLeviathanBaseModel::kPartBindOrigins[part]);
            normalizedBoundsMin.x=std::min(normalizedBoundsMin.x,bind.x);
            normalizedBoundsMin.y=std::min(normalizedBoundsMin.y,bind.y);
            normalizedBoundsMin.z=std::min(normalizedBoundsMin.z,bind.z);
            normalizedBoundsMax.x=std::max(normalizedBoundsMax.x,bind.x);
            normalizedBoundsMax.y=std::max(normalizedBoundsMax.y,bind.y);
            normalizedBoundsMax.z=std::max(normalizedBoundsMax.z,bind.z);
        }
        if(!PirateLeviathanContact::InitializePart(part,positions[part],indices[part]) ||
            !PiratePlayerColossusContact::InitializePart(PiratePlayerColossusContact::Form::Leviathan,
                part,positions[part],indices[part]))
            throw std::runtime_error("Leviathan body contact triangles could not be indexed.");
        CpuMesh mesh;mesh.vertices=std::move(source.vertices);mesh.indices=std::move(source.indices);
        meshes[part]=CreateRenderMesh(std::move(mesh));
    }
    boundsHalfWidth=std::max(std::abs(normalizedBoundsMin.x),std::abs(normalizedBoundsMax.x));
    foreReach=normalizedBoundsMax.z;aftReach=-normalizedBoundsMin.z;
    lengthIndex=cameraIndex=0;length=Lengths[0];heading=0;
    if(!PirateColossusFootSupport::BuildTriangleIndex(FloorView(),floorIndex))
        throw std::runtime_error("Leviathan seabed triangle index could not be built.");
    if(laboratory) {
        if(!InitialPlacement())throw std::runtime_error("No clear sea-surface leviathan placement inside the laboratory bed.");
    } else {
        const float surface=SeaWaveHeightAt(g_game.shipPosition.x,g_game.shipPosition.z,g_game.timeSeconds);
        const XMFLOAT3 position{g_game.shipPosition.x,FloatingRootY(surface,length),g_game.shipPosition.z};
        if(!std::isfinite(surface) || !Pose(position,g_game.shipYaw,length,0,0))
            throw std::runtime_error("Naval leviathan neutral pose could not be prepared.");
    }
}

inline void Clear()
{
    ready=false;PirateLeviathanContact::Clear();
    PiratePlayerColossusContact::Clear(PiratePlayerColossusContact::Form::Leviathan);
    for(auto& mesh:meshes)mesh={};
    for(auto& source:positions)std::vector<XMFLOAT3>().swap(source);
    for(auto& source:indices)std::vector<std::uint16_t>().swap(source);
    floorIndex={};floorSource={};navalFloorOrigin={};world={};
    root=headPosition=cameraTarget=worldBoundsMin=worldBoundsMax={};
    heading=headAltitude=highestAltitude=lowestAltitude=0;
    length=Lengths[0];lengthIndex=cameraIndex=0;
}

inline void AppendObjects()
{
    if(!ready || !PirateColossusTest::transformed)return;
    if(Nightwatch::Form(Nightwatch::Asset::Leviathan,world.data(),PirateLeviathanBaseModel::kPartBindOrigins.data(),
        unsigned(PartCount),length,nullptr,nullptr,!processingNpc && PirateColossusTest::OwnsPlayer(),
        processingNpc?nullptr:&acceptedTwist))return;
    for(std::size_t part=0;part<PartCount;++part)
    {
        Object object;object.mesh=meshes[part];object.worldOverride=world[part];object.useWorldOverride=true;
        // Bounds radius and the override matrix have separate consumers.
        object.scale={length,length,length};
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
