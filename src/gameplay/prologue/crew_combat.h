#pragma once
// Presentation only. All clocks come from the existing combat state. In
// particular, evaluating a second camera must not advance a crew member.
namespace GullhookArt {
// Dialogue cues are local to the current voyage. A seek, a replay or
// a delayed engagement always reads the current beat, without timers.
inline void Command(CubeRigPose& p){
    using namespace PiratePrologue;
    using B=CubeRigNodeId;
    using VoyageMotion::Add;
    if(p.nativeFrames || !Active() || Stage()<6 || Stage()>7)return;
    const bool counter=Stage()==7;
    const float at=counter?Crest()-10.84f:Elapsed()-story.victoryAt-6.39f;
    const auto rise=[&](float a,float b){return SmoothStep01(Clamp01((at-a)/(b-a)));};
    const float arm=rise(-.35f,.21f)*(1-rise(counter?.76f:1.58f,counter?1.56f:2.39f));
    const float beat=rise(.16f,.49f)*(1-rise(.58f,1.09f));
    if(arm<=0)return;
    Add(p,B::Spine,.071f*arm, .132f*arm);
    Add(p,B::Chest,.104f*beat,-.18f*arm,-.061f*arm);
    Add(p,B::Neck, counter?-.31f*arm:-.064f*arm,.094f*arm);
    Add(p,B::Head,.074f*beat,-.095f*arm);
    Add(p,B::LeftClavicle,-.12f*arm, .14f*arm,-.094f*beat);
    Add(p,B::LeftShoulder,(-1.42f*arm-.31f*beat),.097f*arm,-.37f*arm);
    Add(p,B::LeftElbow,-.35f*arm+.22f*beat);
    Add(p,B::LeftWrist,.21f*beat,-.19f*arm);
}
inline Id CombatRole(const FootUnit& unit){
    if(!PiratePrologue::Active() || IsMonsterKind(unit.kind))return Count;
    Id who=Count;
    if(unit.team==UnitTeam::Enemy)who=unit.gullhookFlagCaptain?Rex:Raider;
    else if(unit.team==UnitTeam::Ally && unit.crewIndex>=0 &&
            size_t(unit.crewIndex)<g_crewCubeRigMeshes.size() &&
            Role(g_crewCubeRigMeshes[size_t(unit.crewIndex)])==Joe)who=Joe;
    return who!=Count && Has(who)?who:Count;
}

// Solve from the actual stance, including its current supporting leg. The
// captain's solver handles the grip and both ankles. Only alter the tail of
// the clock: Joe recovers early and Rex holds his weight forward longer.
inline void CrewCut(CubeRigPose& p,Id who,int variant,float t,float contact,float end){
    if(p.nativeFrames || t<=0 || t>=end)return;
    Fit(p,who);
    const float u=Clamp01((t-contact)/std::max(.001f,end-contact));
    const float shift=who==Rex?-.078f:who==Joe?.058f:0.f;
    const float arc=4.f*u*(1.f-u);
    const auto beat=VoyageMotion::Rhythm(variant,t+shift*arc*arc*(end-contact),contact,end);
    VoyageMotion::Cut(p,beat);
    // The gaze reacquires the target before the trailing arm comes to rest.
    // Leave the striking arm and its parent chain on the solved trajectory.
    const float follow=beat.weight*beat.settle;
    VoyageMotion::Add(p,CubeRigNodeId::Head,-.037f*follow,.075f*beat.side*follow);
    VoyageMotion::Add(p,CubeRigNodeId::LeftElbow,-.13f*follow);
}

// Retain authored two-handed, thrust and unarmed silhouettes. Carry the
// transfer through the spine, then let the neck catch up after the apex.
inline void CrewAccent(CubeRigPose& p,Id who,float progress,float contact){
    const auto b=VoyageMotion::Rhythm(0,progress,contact,1.f);
    const float move=(who==Rex?1.18f:1.f)*b.weight*(b.turn-.42f-.28f*b.settle);
    VoyageMotion::Add(p,CubeRigNodeId::Spine,.105f*move);
    VoyageMotion::Add(p,CubeRigNodeId::Chest,.062f*move);
    VoyageMotion::Add(p,CubeRigNodeId::Neck,-.094f*move);
}

inline void CrewHit(CubeRigPose& p,Id who,float progress,float offset){
    const float power=who==Rex?.68f:who==Joe?.86f:1.f;
    VoyageMotion::Flinch(p,progress,power);
    const auto pulse=[&](float start,float peak,float end){
        return VoyageMotion::Ease((progress-start)/(peak-start))*
              (1.f-VoyageMotion::Ease((progress-peak)/(end-peak)));
    };
    const float side=power*std::clamp(offset*1.65f,-1.f,1.f);
    const float torso=side*(pulse(0,.20f,.70f)-.28f*pulse(.42f,.71f,1));
    const float lag=side*pulse(.068f,.33f,.85f);
    VoyageMotion::Add(p,CubeRigNodeId::Spine,0,.095f*torso,-.069f*torso);
    VoyageMotion::Add(p,CubeRigNodeId::Chest,0,.118f*torso,-.082f*torso);
    VoyageMotion::Add(p,CubeRigNodeId::Neck,0,-.11f*torso,.085f*torso);
    VoyageMotion::Add(p,CubeRigNodeId::Head,0,.088f*lag,-.072f*lag);
}
}
