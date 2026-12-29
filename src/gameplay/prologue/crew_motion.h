#pragma once
namespace GullhookArt {
inline float Ramp(float t,float a,float b){return SmoothStep01(Clamp01((t-a)/(b-a)));}
// Use the same phase for both pairs of foot contacts. Only the clock changes
// with travel, so a short stop or a burst of speed cannot restart the loop.
inline void FollowPose(CubeRigPose& p,float pace,float phase,float clock){
    if(pace<0.f)return;
    CubeRigPose layer;
    const auto sample=[&](const char* path,bool periodic){
        const auto* clip=GetCubeRigClip(path);
        return clip && SampleCubeRigClip(*clip,periodic?phase*clip->duration/XM_2PI:clock,layer);
    };
    const float run=Ramp(pace,1.65f,3.35f);
    if(run>0 && sample("assets/animations/piratedx/clips/common/jog.cuberigclip",true))
        p=BlendCubeRigPose(p,layer,run);
    const float move=Ramp(pace,.13f,1.08f);
    if(move<1 && sample("assets/animations/piratedx/clips/common/idle.cuberigclip",false))
        p=BlendCubeRigPose(layer,p,move);
}
inline void Gesture(CubeRigPose& p,float clock,float inspect,float hail,bool assist,float swing,float pace){
    using B=CubeRigNodeId;
    auto turn=[&](B b,float pitch,float yaw=0,float roll=0){AddCubeRigLocalRotation(p,b,pitch,yaw,roll);};
    // Notice the prints while approaching, then bend only over two
    // planted feet. Keep the leg weight in sync with StepPose.
    const float glance=inspect;
    inspect*=1.f-Ramp(pace,.13f,1.08f);
    // Stop the ambient head sweep while looking at the returning party.
    const float focus=Ramp(hail,0,.42f)*(1-Ramp(hail,4.81f,5.5f));
    const float rest=(1.f-Ramp(pace,.13f,1.1f))*(1.f-glance)*(1.f-focus);
    const float scan=std::sin(clock*1.31f+.4f)*.064f+std::sin(clock*.73f)*.10f;
    turn(B::Chest,.014f*rest*std::sin(clock*2.42f),.28f*rest*scan);
    turn(B::Head,.035f*rest*std::sin(clock*1.79f),rest*scan);
    if(glance>0.f){
        // Counter-rotate calves and feet under the pelvis. Sink the root
        // by the height actually lost as the leg bends.
        const float bend=.46f*inspect;
        p.positions[0].y-=.79f*(1.f-std::cos(bend))+.026f*inspect;
        p.positions[0].z-=.024f*inspect;
        for(auto hip:{B::LeftHip,B::RightHip}){
            turn(hip,-bend);
            turn(B(int(hip)+1),2*bend);
            turn(B(int(hip)+2),-bend);
        }
        turn(B::Spine,.25f*inspect,.09f*inspect);
        turn(B::Chest,.21f*inspect,-.19f*inspect);
        turn(B::Neck,.14f*glance);
        turn(B::Head,.24f*glance,.16f*glance);
        turn(B::LeftShoulder,-.45f*inspect,0,-.16f*inspect);
        turn(B::RightShoulder,-.26f*inspect,0,.18f*inspect);
        turn(B::LeftElbow,-.14f*inspect);
    }
    if(hail>=0 && hail<5.5f){
        // Lead with the clavicle, then the elbow. Wave twice, pause and
        // repeat. The hand trails the forearm on both the lift and return.
        const auto window=[&](float a,float b,float c,float d){return Ramp(hail,a,b)*(1-Ramp(hail,c,d));};
        const float lead=window(.04f,.55f,4.79f,5.50f);
        const float reach=window(.08f,.79f,4.71f,5.38f);
        const float flex=window(.19f,.84f,4.58f,5.30f);
        const float palm=window(.27f,.95f,4.54f,5.16f);
        const float first=window(.63f,.99f,2.18f,2.60f);
        const float again=window(2.74f,3.17f,4.25f,4.69f);
        const float beat=(hail-.82f)*7.45f;
        const auto arc=[&](float lag){
            return first*std::sin(beat-lag)+.91f*again*std::sin(beat-.71f-lag);
        };
        // Brace through the torso. The gaze stays level, even when the
        // elbow gives the second call a little more height.
        turn(B::Spine,.037f*focus,-.030f*focus,.035f*focus);
        turn(B::Chest,.014f*lead,-.053f*lead,.008f*lead);
        turn(B::Neck,-.032f*focus,.041f*focus,-.021f*focus);
        turn(B::Head,-.062f*focus+.018f*again,.042f*focus,-.017f*focus);
        turn(B::RightClavicle,0,-.047f*lead,.144f*lead+.017f*again);
        // Leave clearance between sleeve, ear and ponytail. Most of the
        // visible sweep comes from the elbow, with a soft wrist follow.
        turn(B::RightShoulder,-.21f*reach,-.105f*reach,1.23f*reach+.055f*again+.046f*arc(-.56f));
        turn(B::RightElbow,-.135f*flex,0,1.285f*flex+.308f*arc(0.f));
        turn(B::RightWrist,-.062f*palm,.245f*palm,.044f*palm+.154f*arc(.76f));
        turn(B::LeftShoulder,.112f*lead,0,-.091f*lead);
        turn(B::LeftElbow,-.069f*lead);
    }
    if(assist && swing>=0.f){
        if(PiratePrologue::Active() && Has(Joe) && !p.nativeFrames){
            // One continuous solve from Joe's current stance. Avoid layering
            // a second clip under the solve and blending away the weight shift.
            CrewCut(p,Joe,0,swing,.30f,.62f);
            return;
        }
        // The authored contact marker and Joe's event both occur at 0.30s.
        // Compress only the follow-through to leave a clear recovery.
        CubeRigPose action;
        const auto* clip=GetCubeRigClip("assets/animations/piratedx/clips/melee/attack_fast_a.cuberigclip");
        const float time=swing<=.30f?swing:.30f+(swing-.30f)*2.20f;
        if(clip && SampleCubeRigClip(*clip,time,action)){
            VoyageMotion::Cut(action,VoyageMotion::Rhythm(0,swing/.62f,.30f/.62f,1.f));
            const float w=Ramp(swing,0,.14f)*(1-Ramp(swing,.39f,.62f));
            CubeRigPose upper=p;
            CopyCubeRigUpperBody(action,upper);
            p=BlendCubeRigPose(p,upper,w);
            const float plant=1-Ramp(pace,.30f,1.6f);
            p=BlendCubeRigPose(p,action,w*.51f*plant);
        }
    }
}

// The two friends face each other during the crossing. The gesture clock
// lives on the same stage as Gullhook.txt, so a jump has no trailing pose.
inline void OnDeck(CubeRigPose& p, Id id, int stage, float t, bool /*automatic*/){
    using B=CubeRigNodeId;
    if((id!=Joe && id!=Lola) || (stage<1 || stage>3))return;
    auto turn=[&](B b,float x,float y=0,float z=0){AddCubeRigLocalRotation(p,b,x,y,z);};
    const auto window=[](float t,float start,float hold,float release,float end){
        return Ramp(t,start,hold)*(1.f-Ramp(t,release,end));
    };
    const auto accent=[](float t,float start,float span){
        const float x=Clamp01((t-start)/span);
        return std::sin(x*XM_PI)*std::sin(x*XM_2PI);
    };
    // Counterbalance a slow roll. Both boots stay on the deck.
    const float lean=.029f*std::sin(t*1.37f+(id==Joe?.21f:.86f));
    turn(B::Spine,.01f,0,lean);
    turn(B::Neck,0,0,-.62f*lean);
    // Attend to the other speaker just before the arm gesture. Settle
    // the shoulder line later to avoid pivoting the whole upper body.
    const auto attention=[&](float at){
        if(stage==1){
            if(id==Joe)return .14f*window(at,8.74f,9.15f,11.8f,12.59f)
                -.17f*window(at,13.42f,13.89f,15.03f,15.97f)
                +.15f*window(at,41.3f,41.78f,44.79f,45.48f);
            return -.17f*window(at,5.85f,6.33f,8.13f,8.93f)
                +.16f*window(at,15.86f,16.35f,18.94f,19.58f)
                -.20f*window(at,56.98f,57.58f,59.39f,60.f);
        }
        const float u=stage==3?at:at-28.8f;
        return id==Joe?-.18f*window(u,3.42f,3.92f,6.87f,7.57f)+.155f*window(u,9.71f,10.19f,11.86f,12.54f)
            :.19f*window(u,-.17f,.43f,3.22f,4.2f);
    };
    turn(B::Head,0,.58f*attention(t));
    turn(B::Neck,0,.22f*attention(t-.07f));
    turn(B::Chest,0,.20f*attention(t-.20f));
    if(stage==1 && id==Joe){
        const float weary=window(t,5.2f,6.2f,8.1f,9.2f);
        const float disbelief=window(t,13.62f,14.26f,15.26f,16.13f);
        const float shrug=window(t,15.30f,16.01f,18.01f,19.53f);
        const float left=window(t,15.7f,16.53f,18.12f,19.77f);
        const float emphasis=accent(t,16.48f,.76f)+.7f*accent(t,18.10f,.83f);
        const float retort=window(t,49.28f,49.89f,51.93f,53.41f);
        const float count=window(t,11.57f,12.08f,13.12f,14.05f);
        turn(B::RightShoulder,-.43f*count,0,.18f*count);
        turn(B::RightElbow,-.89f*count,.16f*count);
        turn(B::Head,.13f*accent(t,12.01f,.95f),-.18f*retort,.06f*retort);
        turn(B::Spine,.086f*weary-.065f*disbelief,.105f*left,-.054f*left);
        turn(B::Chest,.061f*weary+.026f*emphasis,-.17f*left,.047f*disbelief);
        turn(B::Neck,-.059f*disbelief,.066f*left);
        turn(B::Head,.135f*weary-.108f*disbelief+.077f*emphasis+.054f*retort,
             -.172f*disbelief+.125f*retort,.129f*disbelief+.075f*left);
        turn(B::RightClavicle,0,-.068f*shrug,.147f*shrug);
        turn(B::LeftClavicle,0,.091f*left,-.102f*left);
        turn(B::RightShoulder,-.19f*shrug-.24f*retort,.36f*shrug,.43f*shrug+.17f*retort);
        turn(B::RightElbow,-1.54f*shrug-.65f*retort+.10f*emphasis,.14f*shrug);
        turn(B::RightWrist,-.03f*shrug,.44f*shrug,.08f*shrug);
        turn(B::LeftShoulder,-.16f*left,-.33f*left,-.35f*left);
        turn(B::LeftElbow,-1.40f*left-.09f*emphasis,-.12f*left);
        turn(B::LeftWrist,-.04f*left,-.42f*left,-.05f*left);
        // Supinate along each forearm before the elbow bends. The palms
        // turn to the sky without folding the fingers towards the ground.
        const auto roll=[&](B bone,float angle){
            auto& q=p.rotations[size_t(bone)];
            const auto twist=XMQuaternionRotationRollPitchYaw(0,angle,0);
            XMStoreFloat4(&q,XMQuaternionNormalize(XMQuaternionMultiply(twist,XMLoadFloat4(&q))));
        };
        roll(B::RightElbow,.87f*shrug);
        roll(B::LeftElbow,-.84f*left);
    }
    if(stage==1 && id==Lola){
        const float answer=window(t,14.34f,14.97f,16.52f,17.28f);
        const float wave=window(t,14.60f,15.11f,15.63f,16.59f);
        const float unfold=window(t,14.69f,15.24f,15.76f,16.68f);
        const float open=window(t,14.79f,15.36f,15.93f,16.74f);
        const float lift=window(t,53.58f,54.56f,56.42f,57.84f);
        const float nod=accent(t,15.03f,.88f)+accent(t,54.45f,.9f)+accent(t,56.75f,.88f);
        turn(B::Spine,-.038f*lift,0,.021f*answer);
        turn(B::Chest,.036f*answer-.056f*lift,.063f*wave);
        turn(B::Neck,-.060f*window(t,5.f,7.f,25.f,27.f),-.019f*wave,-.012f*answer);
        turn(B::Head,.092f*nod-.093f*lift-.048f*answer,-.036f*wave-.038f*lift,-.035f*answer+.12f*lift);
        turn(B::LeftClavicle,0,.043f*wave,-.056f*wave);
        turn(B::LeftShoulder,-.28f*wave,.085f*wave,-.175f*wave);
        turn(B::LeftElbow,-1.09f*unfold,-.12f*unfold);
        turn(B::LeftWrist,-.104f*open,.12f*open,.16f*open);
        turn(B::RightShoulder,.16f*lift,0,.29f*lift);
        turn(B::RightElbow,-.46f*lift);
    }
    if(stage==2 || stage==3){
        const float orders=stage==3?t: -20.f;
        if(id==Joe){
            const float spot=stage==2?window(t,4.5f,5.7f,9.2f,10.63f):0.f;
            const float answer=accent(orders,6.22f,1.04f);
            const float repeat=window(orders,10.37f,10.93f,12.02f,12.86f);
            const float nod=accent(orders,10.88f,.81f);
            // Joe sights the island before pointing. The forearm follows
            // the gaze instead of the old low, palm-up asking gesture.
            const float look=stage==2?window(t,4.02f,4.88f,9.43f,10.87f):0.f;
            turn(B::RightClavicle,0,-.032f*spot,.071f*spot);
            turn(B::RightShoulder,-1.493f*spot,0,.117f*spot);
            turn(B::RightElbow,-.166f*spot);
            turn(B::RightWrist,-.013f*spot,-.128f*spot,.015f*spot);
            turn(B::Spine,.043f*spot-.035f*repeat);
            turn(B::Chest,.051f*answer,-.084f*repeat);
            turn(B::Head,.139f*answer+.146f*nod-.148f*look,.086f*repeat-.16f*look,.15f*repeat);
            turn(B::RightClavicle,0,0,.13f*repeat);
            const float raise=window(orders,10.44f,11.06f,12.15f,12.79f);
            const float flick=accent(orders,10.94f,.84f)+.54f*accent(orders,11.76f,.75f);
            turn(B::RightShoulder,-.78f*repeat,.09f*repeat,.485f*repeat);
            turn(B::RightElbow,-1.91f*raise-.095f*nod,-.05f*raise,.22f*raise);
            // Rotate around the forearm's own long axis so the palm reads
            // clearly in the second reply instead of pointing into the lens.
            auto& elbow=p.rotations[size_t(B::RightElbow)];
            const auto twist=XMQuaternionRotationRollPitchYaw(0,-.71f*raise,0);
            XMStoreFloat4(&elbow,XMQuaternionNormalize(XMQuaternionMultiply(twist,XMLoadFloat4(&elbow))));
            turn(B::RightWrist,-.09f*raise+.074f*flick,-.36f*raise-.15f*flick,.09f*raise+.18f*flick);
        }else{
            const float hurry=stage==3?window(t,12.59f,13.18f,14.52f,15.81f):0.f;
            const float point=stage==2?window(t,32.49f,33.34f,34.56f,35.72f):0.f;
            turn(B::Head,.141f*accent(orders,2.57f,1.04f)+.105f*accent(orders,13.25f,.84f),
                -.16f*window(t,14.6f,16.f,19.6f,21.f),.083f*point);
            turn(B::Chest,.058f*hurry,-.072f*point);
            turn(B::LeftShoulder,-.47f*hurry-.29f*point,.15f*hurry,-.34f*hurry-.14f*point);
            turn(B::LeftElbow,-.85f*hurry-1.01f*point);
            turn(B::LeftWrist,-.16f*point+.17f*accent(orders,13.45f,.95f));
        }
    }
}

inline void Gale(CubeRigPose& p,Id who){
    using namespace PiratePrologue;
    using B=CubeRigNodeId;
    using VoyageMotion::Add;
    const bool joe=who==Joe;
    if(!Active() || Stage()!=6 || (!joe && who!=Lola) || p.nativeFrames)return;
    const float t=Elapsed(), age=story.contactAt<0?-30.f:t-story.contactAt;
    const float after=story.broadside==false?-30.f:t-story.victoryAt;
    const float heave=std::sin(t*2.22f+(joe?.2f:.64f))+.33f*std::sin(t*4.13f);
    auto arc=[](float age,float a,float b,float c,float d){
        return Ramp(age,a,b)*(1.f-Ramp(age,c,d));
    };
    const float warn=arc(age,-.24f,.56f,1.83f,2.65f);
    const float answer=arc(age,4.63f,5.19f,5.94f,6.59f);
    const float boast=arc(after,-.24f,.25f,1.36f,2.06f);
    const float fright=arc(after,3.53f,4.8f,9.2f,10.8f);
    const float brace=Tidebreak::DeckBrace(joe?.052f:.012f);
    const float duck=std::max(brace,Ramp(after,9.47f+(joe?.12f:0.f),10.36f));
    if(Tidebreak::Exchange() && !PiratePrologue::Auto()){
        const auto& ship=Tidebreak::duel;
        const float recoil=std::sin(XM_PI*Clamp01(ship.kick/.38f))*(joe?.125f:.057f);
        const float lean=ship.frame.lean*(joe?.93f:1.24f)-ship.rollImpulse*.17f;
        // Keep feet planted, shoulders counter the turn, neck follows the deck.
        Add(p,B::Spine,-recoil*.54f,0,lean);
        Add(p,B::Chest,-recoil*.46f,0,ship.lastSide*recoil-.37f*lean);
        Add(p,B::Head,.64f*recoil,.14f*ship.turn*(1-brace),-.52f*lean);
    }
    const float rock=.063f*heave*(1-.72f*duck);
    Add(p,B::Spine,.118f+.53f*duck,0,rock);
    Add(p,B::Chest,.034f+.31f*duck,-.14f*fright,-.37f*rock);
    Add(p,B::Head,-.091f-.24f*fright+.36f*duck,.165f*fright,-.45f*rock);
    if(joe){
        Add(p,B::Head,.14f*std::sin(5.3f*age)*answer,-.27f*boast,.083f*boast);
        Add(p,B::RightShoulder,-.37f-.52f*boast-1.03f*duck,.08f,.28f+.16f*answer);
        Add(p,B::RightElbow,-.57f-.89f*answer-.72f*boast-.53f*duck);
        Add(p,B::LeftShoulder,-.47f-.44f*answer-.77f*duck,-.13f,-.25f-.21f*boast);
        Add(p,B::LeftElbow,-.34f-.73f*duck);
    }else{
        Add(p,B::Head,-.08f*warn,.19f*warn-.33f*fright,.071f*fright);
        Add(p,B::LeftShoulder,-.29f-.51f*warn-.74f*duck,.09f,-.36f-.22f*warn);
        Add(p,B::LeftElbow,-.37f-1.23f*warn-.92f*duck);
        Add(p,B::RightShoulder,-.43f-.83f*duck,.1f,.23f+.32f*fright);
        Add(p,B::RightElbow,-.27f-.85f*fright-.35f*duck);
    }
}

#include "steps.h"
}
