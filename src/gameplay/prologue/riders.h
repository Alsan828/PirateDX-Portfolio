#pragma once
// The same two actors are posed in body space, including the presentation
// offset during the breach. No world-space spring is applied to a seated hip.
namespace PiratePrologue {
namespace Passage {
namespace Sea=PirateColossusTest;
namespace Sky=PirateSkyRavager;
using namespace TideCompass;
using V=XMFLOAT3;
using M=XMFLOAT4X4;
struct Anchor {
    V point{},head{};
    float yaw=0,roll=0,pitch=0,lag=0,lift=0,twist=0;
    bool valid=false;
};
struct Company {
    Anchor rider[2];
    bool changing=false;
    std::array<M,Sea::Model::PartCount> from{};
    V oldSeat[2]{},oldCentre{};
    float next=0, lastYaw=0, lastRise=0, switchTime=-1;
    float lastHit=-20, lastShot=-20;
    int lastHp=0;
    unsigned notes=0;
    int lastMode=-1;
};
inline Company crew;
inline float Damp(float k,float dt){return 1-std::exp(-k*dt);}
inline V Shift(V a,V b,float f=1){return {a.x+b.x*f,a.y+b.y*f,a.z+b.z*f};}
inline V Local(V centre,V at,float yaw){return Shift(centre,Sea::Model::RotateYaw(at,yaw));}
inline float Side(int i){return i?1.f:-1.f;}
inline V Cast(int i,V bell,float t){
    const float k=Side(i),a=t*1.4f+1.7f*k;
    const float straining=Fade(t,1.3f,3.5f)*(1.f-Fade(t,4.4f,6.6f));
    const float scatter=1-Fade(t,.35f,2.25f);
    const float angle=Becoming::heading(t);
    return Local(bell,{k*(1.13f-.26f*straining+.16f*scatter+.048f*std::sin(a)),
        k*.121f+.10f*std::sin(a+.61f)+.23f*scatter,
        -.18f+.14f*std::cos(a)-.35f*scatter},angle);
}
// On these two creatures the plate which carries the passengers belongs
// to the head. Evaluate the exact single-influence bind used by Form rather
// than the root so attack recoil, bank and nods are inherited without lag.
inline V LocalSeat(bool sky,int i){
    if(Nightwatch::Enabled())
        return sky?V{(i?.035f:-.05f)/50.f,(i?5.975f:5.968f)/50.f,(6.7f+(i?-.71f:.57f))/50.f}:
                   V{(i?.84f:.68f)/110.f,(i?46.207f:46.176f)/110.f,(25.34f+(i?-.71f:.57f))/110.f};
    return sky?V{.016f*Side(i),.048945f,.094f}:V{.00735f*Side(i),.33698f,.028f};
}
inline const M& Plate(bool sky){
    const bool fitted=Nightwatch::Enabled();
    return sky?Sky::Model::world[fitted?1:0]:Sea::Model::world[fitted?6:0];
}
inline V Surface(bool sky,int i){
    auto seat=LocalSeat(sky,i);
    if(Nightwatch::Enabled()){
        const auto& origin=sky?PirateSkyRavagerBaseModel::kPartBindOrigins[1]:
                               PirateLeviathanBaseModel::kPartBindOrigins[6];
        seat=Shift(seat,origin,-1.f);
    }
    return Point(XMLoadFloat4x4(&Plate(sky)),seat);
}
inline V Centre(bool sky){return Mix(Surface(sky,0),Surface(sky,1),.5f);}
// Bell is already at full size on the first frame above the waves.
// Carry the crown up on its launch velocity and settle onto the live
// rig with zero residual lift velocity. Translate the passengers with it.
inline V CrownAt(float t){
    const V to=Centre(false);
    const float u=std::clamp(t/1.96f,0.f,1.f);
    const float f=u*(1.55f-.10f*u-.45f*u*u);
    const float yaw=Sea::Model::heading;
    return {to.x-6.14f*(1.f-f)*std::sin(yaw),.411f+(to.y-.411f)*f,
            to.z-6.14f*(1.f-f)*std::cos(yaw)};
}
inline V Base(){return Lifting()?CrownAt(Crest()):Centre(false);}
inline constexpr float Scale(){return 1.f;}
inline XMMATRIX At(V point){return XMMatrixTranslation(point.x,point.y,point.z);}
inline XMMATRIX Warp(V source,V dest,float scale){
    return At({-source.x,-source.y,-source.z})*XMMatrixScaling(scale,scale,scale)*At(dest);
}
inline bool Flying(){return Stage()>=8 && Sky::OwnsPlayer() && Sky::Model::ready;}
inline float ChangeAge(){return crew.switchTime<0?-1.f:Total()-crew.switchTime;}
inline V Mid(){return Mix(crew.rider[0].point,crew.rider[1].point,.5f);}
inline float Mount(){return Immersion()?0.f:1.f;}
#include "studio_mount.h"
inline bool Skin(int i){
    using VoyageMotion::Set;
    const auto role=i?GullhookArt::Lola:GullhookArt::Joe;
    const float sign=Side(i),time=Total()+i*.67f;
    const auto& a=crew.rider[i];
    const float m=Mount();
    const auto fall=std::max(0.f,Elapsed());
    const float pulse=std::sin(1.72f*time),wave=std::cos(2.61f*time);
    const float panic=1.f-Fade(fall,.25f,2.65f);
    const float relief=Stage()==7 && story.returnBegan?Fade(fall-story.surfAt,.4f,3.4f)*(1-Fade(fall-story.surfAt,9.75f,12.5f)):
        Flying() ? Fade(fall,22,28):0.f;
    const float rush=std::max(0.f,1.f-(Total()-crew.lastShot)/1.1f);
    const float impact=std::max(0.f,1.f-(Total()-crew.lastHit)/.88f);
    const float strain=std::clamp(.81f-.69f*relief+.14f*wave+.25f*rush+.52f*impact+.33f*std::abs(a.lift),0.f,1.f);
    const float attention=Stage()==7 && !story.returnBegan?Fade(Crest(),3.6f,5.5f)*(1-Fade(Crest(),9.1f,12.4f)):0.f;
    const float lean=.113f+.38f*strain+.037f*pulse+a.lift*.18f-.136f*attention;
    const float scan=sign*attention*(i?.33f:.60f)+.17f*std::sin(.76f*time)*relief;
    const float glance=sign*(.44f+.12f*wave)*relief+scan;
    const float unit=i?.617f:.652f;
    auto p=CubeRigRestPoseOriginalCpu(false);
    GullhookArt::Adapt(p,role);
    p.positions[0]={};p.positions[1]={0,1,0};
    auto blend=[&](float free,float held){return free+(held-free)*m;};
    Set(p,Bone::Hips,blend(-.14f*pulse,.08f),blend(.16f*wave,-.07f*sign),blend(.15f*wave,.017f*pulse));
    Set(p,Bone::Spine,blend(-.15f*wave,.32f*lean),a.twist*.14f,blend(.13f*pulse,a.lag*.13f));
    Set(p,Bone::Chest,blend(-.18f-.12f*panic,lean*.63f-.25f*rush),blend(-.18f*sign,-glance*.48f),a.lag*.21f);
    Set(p,Bone::Neck,blend(.12f*wave,-.21f*strain),blend(-.21f*sign,-glance*.32f));
    Set(p,Bone::Head,blend(.2f*std::sin(time*1.66f)-.25f*Fade(fall,4,7),-.81f*lean-.12f*relief+.042f*wave+.061f*impact+.085f*attention),
        blend(-.66f*sign+.11f*wave,-glance+.15f*std::sin(.89f*time)-.2f*a.twist),blend(.12f*pulse,-.12f*a.lag));
    for(int hand=0;hand<2;++hand){
        const float k=Side(hand);
        const bool inward=k!=sign;
        const float kick=k*wave,swing=std::sin(time*2.2f+2.1f*k);
        Set(p,hand?Bone::RightHip:Bone::LeftHip,blend(-.48f-.57f*kick,-1.55f-.16f*relief+.09f*k),
            blend(k*.09f,k*.14f),k*blend(.23f,.16f));
        Set(p,hand?Bone::RightKnee:Bone::LeftKnee,blend(.84f+.52f*kick,1.69f-.58f*relief+.08f*pulse));
        Set(p,hand?Bone::RightAnkle:Bone::LeftAnkle,blend(.22f*kick,-.54f));
        Set(p,hand?Bone::RightShoulder:Bone::LeftShoulder,-.64f+.48f*swing-.42f*panic,.09f*k,k*(1.22f+.42f*swing));
        Set(p,hand?Bone::RightElbow:Bone::LeftElbow,-.54f+.34f*swing,-k*.12f);
        Set(p,hand?Bone::RightWrist:Bone::LeftWrist,.19f*wave,0,k*.21f);
        if(inward)Reach(p,{k*.95f,1.46f-.16f*sign+.12f*pulse,.26f},Fade(fall,1.65f,3.0f)*(1-m),0,hand==1);
        const float talk=Stage()==7 && story.returnBegan?
            Fade(fall-story.surfAt,5.92f,6.95f)*(1.f-Fade(fall-story.surfAt,7.72f,8.75f)):0.f;
        const float release=hand==i?.71f*relief+.29f*attention:0.f;
        const float gesture=i==0?talk*(hand?.87f:.20f):0.f;
        // Both forms have the same recurved grips in metre space. The
        // wrist stops above the waist of the horn so the curled fingers
        // surround it. Let only the speaking hand break contact.
        const float base=unit;
        Reach(p,{k*(.195f/base+.16f*release+.36f*gesture),1.f+.105f/base+release*.32f+.48f*gesture,
                 .337f/base+.13f*release+.18f*gesture},m,.46f*gesture,hand==1);
    }
    const auto pose=EvaluateCubeRigModelPose(p);
    const auto matrix=XMMatrixTranslation(0,-1.f,0)*XMMatrixScaling(unit,unit,unit)*
        XMMatrixRotationRollPitchYaw(a.pitch,a.yaw,a.roll)*At(a.point);
    crew.rider[i].head=Point(pose.nodes[size_t(Bone::Head)]*matrix);
    const size_t start=g_dynamicObjects.size();
    if(!Mounted(i,pose,matrix,unit) && !GullhookArt::Body(role,pose,matrix,g_dynamicObjects))return false;
    if(Immersion() && GullhookArt::Studio::Below(role))crew.rider[i].head=GullhookArt::Studio::lost[role].head;
    for(auto j=start;j<g_dynamicObjects.size();++j){
        auto& obj=g_dynamicObjects[j];
        obj.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        obj.excludeFromWaterReflection=true;
        if(Immersion())obj.directionalShadowDisabled=true;
    }
    return g_dynamicObjects.size()>start;
}
inline void Trace(){
    if(!Review())return;
    const int mode=Immersion()?0:Flying()?2:1;
    const bool transfer=(Immersion() && story.activate) || (Stage()==8 && ChangeAge()<.42f) ||
        (story.returnBegan && Stage()==7 && Elapsed()-story.surfAt>12.6f);
    if(mode==crew.lastMode && !transfer && Total()<crew.next)return;
    crew.lastMode=mode;
    crew.next=Total()+.10f;
    const auto a=crew.rider[0].point,b=crew.rider[1].point;
    const auto d=Shift(a,b,-1);
    const float gap=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
    char line[320]{};
    std::snprintf(line,sizeof(line),"stage=%d t=%.3f total=%.3f mode=%d mount=%.3f joe=(%.3f,%.3f,%.3f) lora=(%.3f,%.3f,%.3f) gap=%.3f lean=%.3f lift=%.3f",Stage(),Elapsed(),Total(),mode,Mount(),a.x,a.y,a.z,b.x,b.y,b.z,gap,crew.rider[0].lag,crew.rider[0].lift);
    WriteRuntimeDiagnostic("gullhook_riders",line);
}
} // Passage
inline float UpperAir(){
        const float altitude=PirateSkyRavager::Model::root.y;
        const float high=SmoothStep01(Clamp01((altitude-840.f)/315.f));
        const float opening=PiratePrologue::Stage()==9?1.f:
            SmoothStep01(Clamp01((PiratePrologue::Elapsed()-20.3f)/6.64f));
        return high*(.20f+.80f*opening);
}
inline void RideStep(float dt){
    using namespace Passage;
    if(Stage()<7)return;
    if(Stage()>9)return;
    const bool sky=Flying();
    if(!Immersion() && !sky && !Sea::OwnsPlayer())return;
    const float t=Elapsed();
    if(sky && crew.switchTime<0)crew.switchTime=Total();
    const float mount=Mount();
    const auto& matrix=Plate(sky);
    float yaw=Immersion()?Becoming::heading(t):std::atan2(matrix._31,matrix._33);
    float bank=Immersion()?0.f:std::atan2(matrix._12,matrix._22);
    float pitch=Immersion()?0.f:std::asin(std::clamp(-matrix._32/(sky?Sky::Model::length:Sea::Model::length),-1.f,1.f));
    if(sky && crew.changing && ChangeAge()<.46f){
        const auto& sea=crew.from[Nightwatch::Enabled()?6:0];
        const float retain=1.f-Fade(ChangeAge(),0,.46f);
        yaw+=retain*WrapAngle(std::atan2(sea._31,sea._33)-yaw);
        bank+=retain*WrapAngle(std::atan2(sea._12,sea._22)-bank);
        pitch+=retain*(std::asin(std::clamp(-sea._32/Sea::Model::length,-1.f,1.f))-pitch);
    }
    const int hp=PirateColossusHealth::Health();
    if(!sky && hp<crew.lastHp)crew.lastHit=Total();
    crew.lastHp=hp;
    const float rise=sky?Sky::Control::verticalSpeed:0.f;
    const float turn=std::clamp(WrapAngle(yaw-crew.lastYaw)/std::max(.004f,dt),-1.f,1.f);
    const float accel=std::clamp((rise-crew.lastRise)/std::max(.004f,dt)/52.f,-1.f,1.f);
    crew.lastYaw=yaw;crew.lastRise=rise;
    if(!sky && Sea::Beam::phase==Sea::Beam::Phase::Firing && Sea::Beam::elapsed<.09f)crew.lastShot=Total();
    for(int i=0;i<2;++i){
        auto& a=crew.rider[i];
        const float side=Side(i);
        const float fall=Immersion()?t:story.rescuedAt;
        const float angle=Becoming::heading(fall);
        const auto free=Cast(i,Immersion()?Castaway():story.support,fall);
        auto hip=Shift(free,{0,i?.61f:.65f,0});
        V link=hip;
        if(!Immersion()){
            link=Surface(sky,i);
            if(!sky && Lifting()){
                link=Shift(Base(),Shift(link,Centre(false),-1.f));
            }
            if(sky && crew.changing && ChangeAge()<.5f){
                const V start=Shift(crew.oldSeat[i],crew.oldCentre,-1.f);
                const V current=Shift(link,Centre(true),-1.f);
                link=Shift(Centre(true),Mix(start,current,Fade(ChangeAge(),0,.5f)));
            }
            const float seated=Stage()==7&&story.returnBegan?Fade(t-story.surfAt,0,2.5f)*(1-Fade(t-story.surfAt,10,12.8f)):0.f;
            const float seatLift=Nightwatch::Enabled()?.135f:.255f-.049f*seated;
            V support{0,1,0};
            if(Nightwatch::Enabled())
                XMStoreFloat3(&support,XMVector3Normalize(XMLoadFloat4x4(&matrix).r[1]));
            if(sky && crew.changing && ChangeAge()<.5f){
                V previous;
                XMStoreFloat3(&previous,XMVector3Normalize(XMLoadFloat4x4(&crew.from[Nightwatch::Enabled()?6:0]).r[1]));
                support=Mix(previous,support,Fade(ChangeAge(),0,.5f));
            }
            link=Shift(link,support,seatLift);
        }
        a.point=Mix(hip,link,mount);
        a.lag+=(std::clamp(-turn*.87f+bank*.52f,-1.f,1.f)-a.lag)*Damp(i?3.1f:4.4f,dt);
        a.lift+=(accel-a.lift)*Damp(i?3.4f:4.f,dt);
        a.twist+=(turn-a.twist)*Damp(i?2.3f:3.8f,dt);
        const float spin=1-Fade(fall,.4f,2.81f);
        const float facing=angle-side*(.62f+.14f*std::sin(1.22f*fall));
        a.yaw=WrapAngle(facing+mount*WrapAngle(yaw-facing));
        a.roll=(1-mount)*side*(.97f*spin+.19f*std::sin(1.46f*fall+side))+mount*(.94f*bank+.047f*a.lag);
        a.pitch=(1-mount)*(-.42f*spin+.19f*std::sin(1.3f*fall))+mount*(pitch*.92f+.029f*a.lift);
        a.valid=true;
    }
    Trace();
}
inline void SetDeparture(){
    using namespace Passage;
    crew.changing=true;crew.from=Sea::Model::world;
    crew.oldCentre=Centre(false);
    for(int i=0;i<2;++i)crew.oldSeat[i]=Surface(false,i);
}
inline XMFLOAT3 DepartureOrigin(){
    using namespace Passage;
    // Preview EnterAt in a saved pose, including the initial nod. Solving
    // from the bind offset alone introduced a visible jump at the cut.
    const auto saved=Sky::Model::CapturePose();
    const float speed=Sky::Control::CruiseSpeed/Sky::Control::BoostSpeed;
    const float heading=Sea::Model::heading;
    Sky::Model::ResetMotion(speed,heading);
    Sky::Model::Pose({0,0,0},heading,0,0,0,speed,0);
    const V offset=Centre(true);
    Sky::Model::ApplyPose(saved);
    return Shift(Centre(false),offset,-1.f);
}
inline void AdjustBreach(size_t first){
    using namespace Passage;
    const auto lift=Warp(Centre(false),Base(),Scale());
    for(;first<g_dynamicObjects.size();++first){
        auto& actor=g_dynamicObjects[first];
        SetObjectWorldOverride(actor,XMLoadFloat4x4(&actor.worldOverride)*lift);
        actor.position={actor.worldOverride._41,actor.worldOverride._42,actor.worldOverride._43};
        actor.scale={110.f*Scale(),110.f*Scale(),110.f*Scale()};
    }
}

namespace Passage {
inline void Spray(V p,float t,float span,float radius,float speed){
    // Thrown droplets inherit the moving crest, then arc away and fall
    // with gravity. The stream thins as the last water drains off the ridge.
    if(t<0||t>span+1.25f||!DeepWater::shader)return;
    for(unsigned i=0;i<106;++i){
        float a=i*2.39996f;
        const float age=t-DeepWater::Random(i+712)*span;
        if(age<0||age>1.25f)continue;
        const float r=radius*(.18f+.87f*DeepWater::Random(i+95))+age*(speed+.61f*speed*std::sin(1.7f*i));
        const float y=age*(1.6f+2.9f*DeepWater::Random(i+480))-age*age*6.8f;
        V pt={p.x+std::sin(a)*r,p.y+y-.5f,p.z+std::cos(a)*r};
        Render(DeepWater::air,(.31f+.16f*radius)*(1-Fade(age,.72f,1.25f)),XMMatrixRotationRollPitchYaw(a,age*3.f,a*.33f),pt);
    }
}
// Record the same moving surface used for the hands, the feet, and
// the actual skinned 110 m form. Warp is active during the upward cut.
inline void Runoff(float time){
    if(time<0.f || time>=5.12f || !Sea::Model::ready || !DeepWater::shader || !Nightwatch::Enabled())return;
    const auto& o=PirateLeviathanBaseModel::kPartBindOrigins[6];
    auto m=XMMatrixScaling(1.f/110.f,1.f/110.f,1.f/110.f)
        *XMMatrixTranslation(-o.x,-o.y,-o.z)*XMLoadFloat4x4(&Plate(false));
    if(Lifting())m=m*Warp(Centre(false),Base(),Scale());
    DeepWater::Effervescence::seaFoot=Sea::Model::root;
    DeepWater::Effervescence::crown.record(time,m);
    const auto& b=PirateLeviathanBaseModel::kPartBindOrigins[7];
    auto j=XMMatrixScaling(1.f/110.f,1.f/110.f,1.f/110.f)
        *XMMatrixTranslation(-b.x,-b.y,-b.z)*XMMatrixRotationX(-.49f)
        *XMLoadFloat4x4(&Sea::Model::world[7]);
    if(Lifting())j=j*Warp(Centre(false),Base(),Scale());
    DeepWater::Effervescence::mandible.record(time,j);
}
inline void Drift(){
    if(story.hullGoneAt<0 || !DeepWater::shader || Stage()!=7)return;
    const float dt=Elapsed()-story.hullGoneAt;
    for(unsigned i=0;i<54;++i){
        const V centre=i%2==0?story.exitAim:story.drift;
        const float a=2.39996f*i;
        const float r=(4.f+11.f*DeepWater::Random(i+451))+.43f*dt;
        V at={centre.x+r*std::cos(a)+dt*.24f,0,centre.z+r*std::sin(a)};
        at.y=ShipPhysicsWaveHeightAt(at.x,at.z,g_game.timeSeconds)+.12f;
        Render(DeepWater::spar,.76f+1.95f*DeepWater::Random(i+61),
            XMMatrixRotationRollPitchYaw(.18f*std::sin((.41f*i)+dt),a+dt*.07f,.29f*std::cos(dt+a)),at);
    }
}
}
inline void DrawRiders(){
    using namespace Passage;
    if(!Active() || !story.started || Stage()<7 || !crew.rider[0].valid || !g_renderer.device)return;
    PirateGraphicsDX11::GroupScope group(g_dynamicObjects,PirateGraphics::RenderGroup::Actors);
    CubeRigNativeDisplayScope scope(false);
    const bool joe=Skin(0),lola=Skin(1);
    if(Review() && (!joe || !lola))WriteRuntimeDiagnostic("gullhook_riders","missing actor");
    if(Immersion())return;
    if(!Flying()){
        if(Stage()==7){
            Spray(Base(),Crest()-.5f,2.6f,4.f,2.7f);
            Runoff(Crest());
            Drift();
            for(const auto& boat:Blockade::run.cutters){
                if(boat.scale<=0)continue;
                const float t=boat.caught<0?-1.f:Crest()-boat.caught;
                if(t>=6.91f)continue;
                auto pos=boat.position;
                const float capsize=Fade(t,0.f,1.22f);
                const float kick=std::sin(XM_PI*Fade(t,0.f,1.68f))*boat.strength;
                const float pitch=boat.pitch-.48f*kick;
                const float roll=boat.heel+boat.fall*(2.87f*capsize+.43f*kick);
                if(t>=0.f){
                    pos.y=ShipPhysicsWaveHeightAt(pos.x,pos.z,g_game.timeSeconds)
                        +6.45f*kick-.36f*capsize-11.4f*Fade(t,1.92f,6.9f);
                    Spray(boat.foam,t,.40f,1.85f,2.6f);
                    Spray(pos,t-1.25f,.38f,2.38f,3.12f);
                }
                const float size=boat.scale;
                const auto world=XMMatrixScaling(size,size,size)*XMMatrixRotationRollPitchYaw(pitch,boat.yaw,roll)*At(pos);
                Nightwatch::Ship(Nightwatch::Asset::Interceptor,world,1,boat.radius*.41f);
            }
            Tidebreak::DrawWave(Blockade::run.response,g_renderCameraPosition);
        }
        return;
    }
    if(crew.changing && ChangeAge()>=0 && ChangeAge()<2.25f){
        const float t=ChangeAge(),u=Fade(t,0,2.25f);
        // Keep the last support for inertia, but only the current form
        // is visible. Water is shed from the same pair of passengers.
        Spray(Centre(true),t,1.1f,2.5f,2.0f);
        auto& fx=Models();
        for(int i=0;i<24;++i){
            const float a=2.4f*i+6*u,radius=1.7f+2*u;
            auto pt=Local(Centre(true),{std::cos(a)*radius,.40f+std::sin(a)*radius,-(i*.29f+t*10.f)},Sky::Control::heading);
            Light(fx,pt,.32f*(1-u),1.07f*(1-u));
        }
    }
}
inline void UpdateScore(){
    const float t=Elapsed();
    const auto ramp=TideCompass::Fade;
    auto& gain=story.musicGain;auto& wet=story.weatherGain;gain=wet=1;
    using Note=Tidebreak::Chime::Note;
    auto sound=[](Note note,const char* tag){
        const unsigned bit=1u<<int(note);
        if(Passage::crew.notes&bit)return;
        Passage::crew.notes|=bit;
        Tidebreak::Chime::Play(note);
        if(Review())WriteRuntimeDiagnostic("gullhook_sound",tag);
    };
    if(Stage()==5 && t>=.72f)sound(Note::Rattle,"compass");
    if(Stage()==6 && Blockade::run.cue==63)sound(Note::Horn,"horn");
    if(Stage()==7 && t>=1.f && Immersion())sound(Note::Depth,"depth");
    if(Stage()==7 && story.rescued && Crest()>.03f)sound(Note::Wake,"surfacing");
    if(Stage()==6 && story.victoryAt>=0.f && Blockade::run.cue>=62){
        gain=1.f-.76f*ramp(t-story.victoryAt,2.25f,3.55f);
    }else if(Stage()==7){
        // Keep the hit full until the camera breaks the surface. The band-
        // limited dive track outlasts the wind, then fades to complete silence.
        // Nothing reopens on a long manual hold until the captain responds.
        const float breach=story.rescued?ramp(Crest(),.085f,1.99f):0.f;
        const float light=story.rescued?1.f:ramp(Becoming::age(),.143f,.648f);
        wet=(1.f-ramp(t,1.073f,1.922f))+.96f*breach;
        gain=.24f*(1.f-ramp(t,1.027f,2.87f))+.31f*light+.69f*breach;
        if(Review()){
            static int bin=-1;const int now=int(t*5.f);
            if(bin!=now && (!story.rescued || Crest()<2.75f)){
                bin=now;
                char line[120]{};std::snprintf(line,sizeof(line),"t=%.3f cue=%.3f wind=%.4f music=%.4f",t,Becoming::age(),wet,gain);
                WriteRuntimeDiagnostic("submersion",line);
            }
        }
        if(story.returnBegan)wet*=1.f-.52f*ramp(t-story.surfAt,0,2.7f);
    }else if(Stage()==8 || Stage()==9){
        wet=Stage()==9?.11f:.48f+.91f*ramp(t,0,9)-1.28f*ramp(t,20,27);
    }
}
} // PiratePrologue
