#pragma once
namespace Studio {
using PiratePrologue::Stage;
using PiratePrologue::Elapsed;
using PiratePrologue::Total;
using PiratePrologue::DeckClock;
enum class Beat { Script, Rest, Stride, Impact };
struct Cue { Beat beat=Beat::Script;float time=0.f; };
inline float Rise(float x,float a,float b){return SmoothStep01(Clamp01((x-a)/(b-a)));}
inline float Window(float x,float a,float b,float c,float d){return Rise(x,a,b)*(1.f-Rise(x,c,d));}
inline float ScaleOf(const XMMATRIX& world){return XMVectorGetX(XMVector3Length(world.r[0]));}
inline void Face(const Library& m,Pose& p,Id id,std::string_view take,PiratePrologue::Expression* delivered=nullptr){
    auto e=PiratePrologue::ExpressionAt(int(id));
    if(id==Raider && m.cursor){
        // One voice per line. The other hands hear it after a short delay.
        const float delay=.143f*float(m.cursor)+.073f;
        const float age=Stage()==7?PiratePrologue::Crest()-delay:-10.f;
        const float surprise=Window(age,1.43f,2.08f,4.09f,5.7f);
        const float blink=std::fmod(Total()+3.517f*delay,3.66f+.167f*float(m.cursor));
        e={};
        e.blink=Window(blink,0.f,.059f,.098f,.197f);
        e.alert=.32f*surprise;e.brow=.51f*surprise;e.smile=-.32f*surprise;
        e.listen=.62f*surprise;e.inflectX=-.116f*surprise;
        e.inflectY=.137f*Window(age,1.41f,1.87f,2.61f,3.19f);
        e.glance=.14f*surprise;
    }
    if(delivered)*delivered=e;
    const float t=Total();
    auto set=[&](std::string_view name,float x,float gain=1.f){
        int i=m.Index(name);
        if(i>=0)p.value[i]=Clamp01(std::max(Clamp01(x),p.value[i]*gain));
    };
    // Articulation in a projected voice. The pressure consonants keep
    // their original closures. Open vowels carry the extra breath.
    const float syllable=Clamp01(e.speech);
    const bool command=id==Rex && take=="Signal";
    const float strain=command?1.f:id==Raider?.416f:0.f;
    const float released=1.f-Rise(e.press,.037f,.483f);
    const float emphasis=strain*released*Rise(syllable,.021f,.223f);
    const float speech=Clamp01(syllable+1.093f*emphasis*syllable*(1.f-syllable));
    if(command && e.articulation>.0001f){
        // The brow settles into a held effort while the vowels articulate.
        // Release it over the tail of the line, after the last stress.
        const float effort=e.lineWeight;
        set("BrowKnit",.866f*effort);
        set("LidTight",.257f*effort);
        set("Frown",.647f*effort);
        set("Arch.R",.287f*effort);
        set("EyeWide",.211f*effort);
    }
    // Dialogue clips supply the gesture. Use only the live line for lip sync. Keep gasps,
    // breaths and impact expressions in the absence of a dialogue cue.
    const bool gesture=take=="Answer" || take=="Signal" || take=="CountDays" || take=="Bluffing"
        || take=="Overcast" || take=="Countdown" || take=="CallMeCaptain" || take=="Laugh" || take=="Colours";
    const float rest=gesture?0.f:1.f-e.articulation;
    set("JawOpen",speech,.62f*rest);
    set("MouthRound",e.round,.69f*rest);
    set("MouthWide",e.wide+.216f*emphasis*(1.f-e.round),.65f*rest);
    set("TongueLift",e.tongue,rest);
    set("LowerLipIn",e.tuck,rest);
    set("LipPress",e.press,rest);
    set("LidTight",e.accent*(e.brow<0.f?.182f:.085f));
    set(id==Joe?"Corner.R":"Corner.L",.116f*e.accent*(1.f-e.round));
    set("Smile",e.smile,.76f);set("Frown",-e.smile,.65f);
    set("Corner.L",.33f*e.smile);
    set("BrowLift",e.brow*.84f);
    set("BrowKnit",-e.brow*.91f);
    set("Blink.L",e.blink);set("Blink.R",e.blink);
    set("EyeWide",.17f*e.brow);
    const float s=.11f*std::sin(t*1.711f+id*1.41f)+.078f*std::sin(t*.83f+.43f*id);
    set("LookLeft",s);set("LookRight",-s);
    // The iris lives inside a real lid opening. When the eyes close, reduce the gaze travel
    // before blending in the eyelid fields so it cannot cut through a lash on a full blink.
    auto weight=[&](std::string_view tag){
        const int i=m.Index(tag);return i<0?0.f:p.value[i];
    };
    if(e.listen>0.f){
        set("EyeWide",e.alert);set("LidTight",e.softLid);
        set("Arch.L",e.arch);set("Arch.R",-e.arch);
        set("Corner.L",e.liftCorner);set("Corner.R",-e.liftCorner);
        const auto pair=[&](std::string_view a,std::string_view b,float value){
            const int u=m.Index(a),v=m.Index(b);
            if(u<0 || v<0)return;
            const float x=(p.value[u]-p.value[v])*(1.f-.67f*e.listen)+value;
            p.value[u]=Clamp01(x);p.value[v]=Clamp01(-x);
        };
        pair("LookLeft","LookRight",e.glance);
        pair("LookUp","LookDown",e.heave);
    }
    if(take=="Drift" && id==Bell && PiratePrologue::Immersion()){
        // The eye catches the first glint before the chin moves. The flinch,
        // set of the jaw and look back up follow the press, even on a late cue.
        const float sec=Elapsed(),a=PiratePrologue::Becoming::age();
        const float interest=Window(sec,7.246f,7.398f,7.60f,7.934f);
        const float brace=Window(a,.043f,.236f,.311f,.502f);
        const float decide=Window(a,.258f,.407f,.538f,.712f);
        const float directed=Rise(sec,7.227f,7.437f)*(1.f-Rise(a,.564f,.713f));
        const auto to=[&](std::string_view name,float target,float influence){
            const int key=m.Index(name);
            if(key>=0) p.value[key]=Clamp01(p.value[key]+(target-p.value[key])*influence);
        };
        const float glance=interest*(1.f-Rise(a,.0f,.229f));
        to("BrowLift",.35f+.208f*glance-.26f*brace-.218f*decide,directed);
        to("BrowKnit",.384f+.231f*brace+.328f*decide,directed);
        set("Arch.L",.365f*glance+.167f*decide);
        to("EyeWide",.251f*glance+.492f*decide,std::max(interest,std::max(decide,brace)));
        set("LidTight",.428f*brace);
        to("Frown",.29f+.228f*brace-.236f*decide,directed);
        to("MouthRound",.062f*decide,directed);
        to("JawOpen",.057f*(1.f-brace)+.227f*decide,directed);
        set("Corner.R",.142f*decide);
    }
    if(id<=Lola && PiratePrologue::Immersion() && (take=="Scatter" || take=="Drift")){
        // A held closure replaces both procedural and baked blinks. No new
        // eye cycle during a long wait. Bell alone wakes to the player's cue.
        const auto force=[&](const char* key,float w){
            const int k=m.Index(key);if(k>=0)p.value[k]=Clamp01(w);
        };
        const float age=PiratePrologue::Becoming::age();
        const float shut=Rise(Elapsed(),.014f+.021f*id,.178f+.016f*id);
        const float awaken=id==Bell?Rise(age,.022f,.191f):0.f;
        const float iris=awaken*(1.f-Rise(age,.227f,.39f));
        const float resolve=id==Bell?Window(age,.241f,.353f,.466f,.654f):0.f;
        force("Blink.L",shut*(1.f-awaken));
        force("Blink.R",shut*(1.f-(id==Bell?Rise(age,.031f,.2f):0.f)));
        force("EyeWide",.137f*iris+.397f*resolve);
        force("LidTight",.049f*shut*(1.f-awaken));
        force("LookLeft",.054f*iris);force("LookRight",.096f*resolve);
        force("LookDown",.935f*iris);force("LookUp",.174f*resolve);
        force("BrowKnit",.224f+.271f*Rise(Elapsed(),4.6f,7.16f)+.262f*resolve);
        force("BrowLift",.137f*awaken+.08f*resolve);
        if(PiratePrologue::Review()){
            static float next[3]={};
            if(Elapsed()>=next[id] || Elapsed()+.19f<next[id]){
                next[id]=Elapsed()+((id==Bell && age>=0.f)?.027f:.181f);
                char report[210]{};
                std::snprintf(report,sizeof(report),"id=%d t=%.3f age=%.3f left=%.3f right=%.3f down=%.3f up=%.3f",
                    int(id),Elapsed(),age,weight("Blink.L"),weight("Blink.R"),weight("LookDown"),weight("LookUp"));
                WriteRuntimeDiagnostic("castaway_lids",report);
            }
        }
    }
    const float closed=std::max(weight("Blink.L"),weight("Blink.R"));
    const float eye=1.f-Rise(closed,.16f,.9f);
    for(auto tag:{"LookLeft","LookRight","LookUp","LookDown"}){
        const int i=m.Index(tag);if(i>=0)p.value[i]*=eye;
    }
}
inline void Gaze(const Library& m,Pose& p,XMVECTOR delta,float weight=1.f){
    // Revolve the complete head, hat, strands and tails around the neck.
    const auto q=BlendRotation(XMQuaternionIdentity(),delta,weight);
    const auto axis=p.bone[m.Joint("neck_01")].p;
    for(size_t i=0;i<m.joints.size();++i){
        const int j=int(m.joints[i].source);
        if(j!=4 && j!=5)continue;
        auto& joint=p.bone[i];
        joint.p=axis+XMVector3Rotate(joint.p-axis,q);
        joint.q=XMQuaternionMultiply(joint.q,q);
    }
}
inline void Attend(const Library& m,Pose& p,const CubeRigModelPose& cube,float strength){
    auto dest=XMQuaternionNormalize(XMQuaternionRotationMatrix(cube.nodes[5]));
    const auto current=p.bone[m.Joint("head")].q;
    Gaze(m,p,XMQuaternionMultiply(XMQuaternionConjugate(current),dest),strength);
}
inline XMMATRIX BlendWorld(const XMMATRIX& a,const XMMATRIX& b,float u){
    if(u<=0.f)return a;
    if(u>=1.f)return b;
    XMVECTOR sa,qa,ta,sb,qb,tb;
    if(!XMMatrixDecompose(&sa,&qa,&ta,a)||!XMMatrixDecompose(&sb,&qb,&tb,b))return u<.5f?a:b;
    return XMMatrixScalingFromVector(XMVectorLerp(sa,sb,u))*XMMatrixRotationQuaternion(BlendRotation(qa,qb,u))
         *XMMatrixTranslationFromVector(XMVectorLerp(ta,tb,u));
}
// A separate pivot lets the upper body resist the wave while both feet stay on deck.
inline void Incline(const Library& m,Pose& p,float pitch,float yaw,float roll){
    const auto q=XMQuaternionRotationRollPitchYaw(pitch,yaw,roll);
    const auto pivot=p.bone[m.Joint("pelvis")].p;
    for(size_t i=0;i<m.joints.size();++i){
        const auto group=m.joints[i].source;
        if(group<2 || group>15)continue;
        auto& k=p.bone[i];
        k.p=pivot+XMVector3Rotate(k.p-pivot,q);
        k.q=XMQuaternionMultiply(k.q,q);
    }
}
#include "studio_stride.h"
} // Studio
#include "studio_deck.h"
#include "studio_props.h"
#include "studio_patch.h"
#include "studio_anatomy.h"
namespace Studio {
// The small performance gesture is additive in the actor's own head frame.
// The neck carries the turn and the cranium finishes it. No hand or boot is moved.
inline void Reading(const Library& m,Pose& p,Id id,std::string_view take){
    PiratePrologue::Expression e{};
    Face(m,p,id,take,&e);
    if(e.listen<=0.f)return;
    const int head=m.Joint("head");
    if(head<0)return;
    const auto basis=p.bone[head].q;
    const auto local=XMQuaternionRotationRollPitchYaw(e.inflectX,e.inflectY,e.inflectZ);
    const auto turn=XMQuaternionMultiply(XMQuaternionMultiply(XMQuaternionConjugate(basis),local),basis);
    Gaze(m,p,turn,.674f);
    const auto delta=BlendRotation(XMQuaternionIdentity(),turn,.326f);
    const auto pivot=p.bone[head].p;
    for(size_t j=0;j<m.joints.size();++j)if(m.joints[j].source==5){
        auto& a=p.bone[j];
        a.p=pivot+XMVector3Rotate(a.p-pivot,delta);
        a.q=XMQuaternionMultiply(a.q,delta);
    }
}
inline void TraceStride(Id id,const XMMATRIX& initial,bool moving){
    if(!PiratePrologue::Review())return;
    static const bool record=GetEnvironmentVariableW(L"PIRATEDX_STUDIO_TEST",nullptr,0)>0;
    if(!record)return;
    static float last[3]={-1.f,-1.f,-1.f};
    const auto& g=pace[id];
    if(g.time==last[id])return;
    last[id]=g.time;
    const float unit=ScaleOf(initial);
    char row[428]{};
    std::snprintf(row,sizeof row,"%d %d %.8f %.8f %.8f %.8f %.8f %.8f %d %.6f %.6f %.6f %.6f %.6f %d",
        int(id),g.room,g.time,g.at.x,g.at.y,g.at.z,g.yaw,unit,int(moving),g.speed,g.mix,g.phase,
        g.sole[0].priorHeight,g.sole[1].priorHeight,int(g.turning));
    WriteRuntimeDiagnostic("studio_step",row);
}
inline void PlantOnDeck(Library& m,Pose& p,Id id,const XMMATRIX& world,const char* take){
    // A mark is stationary in the ship frame. During dialogue the director
    // may turn it through more than a right angle. Let the feet follow in steps.
    const auto frame=world*XMMatrixInverse(nullptr,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw));
    auto& g=pace[id];
    Pose turn=p;
    g.Advance(m,turn,frame,false,6,id);
    if(std::string_view(take)=="Brace"){
        // Keep the landing in deck space through the blend into the low
        // stance. Reconstruct the bend with the actor's own segment lengths.
        float sink=0.f;
        if(!g.parent)return;
        for(auto& leg:g.sole){
            if(leg.tread.empty())return;
            BindPosition(m,p,leg.upper,g.parent[leg.upper]);
            const auto line=p.bone[leg.upper].p-p.bone[leg.shoe].p;
            const float reach=leg.femur+leg.shin-.0009f;
            const auto run=GroundVector(line);
            sink=std::max(sink,XMVectorGetY(line)-std::sqrt(std::max(.0001f,reach*reach-Dot3(run,run))));
        }
        if(sink>0.f){
            for(size_t j=1;j<m.joints.size();++j){
                const auto k=m.joints[j].source;
                if(k!=17 && k!=18 && k!=21 && k!=22)p.bone[j].p-=XMVectorSet(0,sink,0,0);
            }
        }
        for(auto& leg:g.sole){
            const auto contact=leg.goal;
            leg.goal=p.bone[leg.shoe].p;leg.Plant(m,p,false);leg.goal=contact;
        }
        return;
    }
    const int hips=m.Joint("pelvis");
    const auto pause=p.bone[hips].p;
    const auto seat=turn.bone[hips].p;
    // Continue the very same conversation underneath the step. Breathing
    // and weight shifts are phase matched as the pivot reaches its endpoint.
    const float delay=std::remainder(g.rest-g.yaw,XM_2PI);
    const auto follow=AroundY(.57f*delay);
    for(size_t j=0;j<m.joints.size();++j){
        const unsigned group=m.joints[j].source;
        auto& out=p.bone[j];
        if(group>1 && group<16){
            out.p=seat+XMVector3Rotate(out.p-pause,follow);
            out.q=XMQuaternionMultiply(out.q,follow);
        }else out=turn.bone[j];
    }
    Gaze(m,p,AroundY(-.389f*delay));
}
inline void TravelWithProp(Library& m,Pose& p,Id id,const XMMATRIX& world,bool moving){
    // Keep the directed eyeline and wrist goals. The hips and spine take
    // their timing from the footfalls. Anatomy::Fit resolves the reach.
    Pose locomotion;
    Layer(m,locomotion,"Breathe",Total()+float(id)*.937f);
    Step(m,locomotion,id,world,moving);
    TraceStride(id,world,moving);
    for(size_t j=0;j<m.joints.size();++j){
        const auto src=m.joints[j].source;
        if(src>=4 && src<16)continue;
        const float factor=src==2?.913f:src==3?(id==Joe?.107f:.683f):1.f;
        auto& limb=p.bone[j];
        auto target=locomotion.bone[j];
        target.p+=XMVectorSet(0,.03f/.66f,0,0);
        if(src!=3)limb.p=XMVectorLerp(limb.p,target.p,factor);
        limb.q=BlendRotation(limb.q,target.q,factor);
    }
}
inline const char* OnDeck(Library& m,Pose& p,Id id,const CubeRigModelPose& cube){
    const auto line=DeckClock();
    const float t=line.seconds;
    Layer(m,p,"Breathe",Total()+float(id)*.937f);
    const char* act="Breathe";
    // Track the director's clocks, including a banter carry across areas. The
    // actor listening gets the same continuous time base as the actor speaking.
    const signed char* parent=StoryParents(m);
    float intent=0.f;
    const auto play=[&](const char* key,float zero,float enter=.38f,float leave=.43f){
        const float age=t-zero;
        if(age<0.f)return;
        const auto* clip=m.Find(key);
        if(!clip || age>=clip->Span())return;
        const float strength=Window(age,0.f,enter,clip->Span()-leave,clip->Span());
        if(strength<=.00001f)return;
        ChainLayer(m,p,key,age,strength,parent);
        intent=strength;
        act=key;
    };
    switch(line.chapter){
    case 1:play("CountDays",4.5f);play("Bluffing",40.7f);break;
    case 2:play("Overcast",4.3f);play("Countdown",26.f);break;
    case 3:play("CallMeCaptain",0.f,.23f);break;
    }
    if(line.chapter==6){
        const auto& state=PiratePrologue::story;
        const bool joe=id==Joe;
        const float first=state.contactAt<0.f?-50.f:t-state.contactAt;
        const float last=state.broadside?t-state.victoryAt:-50.f;
        const float delay=joe?.17f:0.f;
        // The call, the answer and the final duck read the director's contact and
        // victory clocks. Pausing or prolonging the crossing never advances a cue.
        if(first>-.48f && last<0.f){
            if(joe)play("Signal",state.contactAt+4.15f,.287f,.331f);
            else play("Signal",state.contactAt-.23f,.46f,.374f);
            const float gust=first-delay;
            if(gust>7.82f && !AtSea()){
                const float age=std::fmod(gust-7.82f,joe?11.77f:13.35f);
                if(age<3.64f && m.Find("Brace")){
                    ChainLayer(m,p,"Brace",age*.77f,.88f*Window(age,0,.43f,3.19f,3.64f),parent);
                    act="Brace";
                }
            }
        }
        // The shouts stop on passage clear. The cut to the shares conversation
        // reuses victoryAt even when the camera holds on the fleet for longer.
        constexpr int victory=int(PiratePrologue::Call::Victory);
        const auto& calls=state.calls;
        if(joe && (calls.seen&(1<<victory)) && calls.waiting[victory]<0.f && (calls.now==victory || calls.now<0)){
            const float laugh=Total()-calls.started;
            if(laugh>=0.f && laugh<3.21f)play("Laugh",t-laugh-.06f,.335f,.51f);
        }
        if(last>=0.f){
            if(!joe)play("Colours",state.victoryAt+3.31f,.34f,.391f);
            const float age=last-9.36f-delay;
            const float hold=.839f*Rise(age,0.f,1.21f)+.409f*Rise(age,1.21f,3.1f);
            if(age>0.f && m.Find("Brace")){
                ChainLayer(m,p,"Brace",hold,Rise(age,0,.36f),parent);
                act="Brace";
            }
        }
        const float wave=std::sin(2.22f*t+delay)+.31f*std::sin(t*4.13f+2.1f*delay);
        const float crouch=Rise(last-delay,9.39f,10.73f);
        Incline(m,p,.064f+.193f*crouch+.028f*wave,.025f*std::sin(t*1.918f+delay),-.043f*wave);
        Attend(m,p,cube,.78f-.36f*crouch-.36f*intent);
    }else Attend(m,p,cube,.68f-.37f*intent);
    return act;
}
inline bool InspectTrail(Library& m,Pose& p,Id id){
    // The auto route pauses Bell for 3.5 seconds and Joe joins him partway
    // through. Spend the shorter interval at the bottom of the crouch. The
    // boot clears the ground before the director starts moving the root again.
    const bool joe=id==Joe;
    const bool demo=PiratePrologue::Auto();
    const float first=joe?.304f:0.f,last=demo?(joe?3.537f:3.495f):first+4.6f;
    const float age=PiratePrologue::InvestigationAge();
    if(age<=first || age>=last)return false;
    const auto* clip=m.Find("Footprints");if(!clip)return false;
    const float u=(age-first)/(last-first);
    const float trim=clip->Span()-(last-first);
    const float local=age-first+trim*(.434f*u+.566f*Rise(u,.2f,.806f));
    const float weight=Window(local,0.f,joe?.366f:.219f,joe?4.32f:4.404f,clip->Span());
    if(weight<=0.f)return false;
    const auto& g=pace[id];
    Pose cue;
    if(!Sample(m,cue,clip,local,true))return false;
    const auto& start=g.seen;
    if(!demo){
        // The player may interrupt the inspection at any moment. Keep both
        // contact patches in the locomotion solve. Read the trail in a
        // half-crouch when stopped, or with a passing look while moving.
        struct Study {float stamp=-1.f,amount=0.f;};
        static Study study[3];
        auto& arc=study[id];
        const float delta=age-arc.stamp;
        if(delta<0.f || delta>.26f)arc.amount=0.f;
        const bool quiet=!g.rise && !g.turning && !g.braking && g.mix<.061f && std::abs(g.angular)<.47f;
        const float dt=std::clamp(delta,0.f,.051f);
        if(age<first+.055f)arc.amount=0.f;
        arc.amount=Clamp01(arc.amount+dt*(quiet?2.34f:-3.38f));
        arc.stamp=age;
        const float listen=SmoothStep01(arc.amount);
        const float lower=Window(local,.338f,1.743f,2.846f,4.283f);
        const float studyWeight=listen*weight;
        if(studyWeight>0.f){
            const auto yaw=AroundY(std::remainder(g.rendered-g.yaw,XM_2PI));
            for(size_t j=0;j<m.joints.size();++j)Swivel(cue.bone[j],yaw);
            ChainMix(m,p,cue,studyWeight*(joe?.51f:.397f),g.parent);
            const auto target=start.bone[1].p+XMVector3Rotate(XMVectorSet(joe?.012f:-.014f,joe?-.123f:-.189f,joe?-.041f:-.078f,0),yaw)*(lower*studyWeight);
            const auto correction=target-p.bone[1].p;
            for(int j=1;j<int(m.joints.size());++j)p.bone[j].p+=correction;
        }
        const float spot=Window(local,.0f,.384f,.8f,1.571f);
        const float path=Window(local,1.814f,2.68f,3.42f,4.25f);
        const float tip=weight*(.196f*spot+.274f*lower-.059f*path)*(1.f-.6f*listen);
        const auto basis=p.bone[m.Joint("head")].q;
        const auto glance=XMQuaternionRotationRollPitchYaw(tip,(joe?-.071f:.083f)*path,.048f*lower);
        Gaze(m,p,XMQuaternionMultiply(XMQuaternionMultiply(XMQuaternionConjugate(basis),glance),basis));
        if(studyWeight<=0.f)return true;
    }else ChainMix(m,p,cue,weight,g.parent);
    float settle=0.f;
    // Transfer one ankle at a time while it is in its swing arc. Joe keeps
    // the planted back foot from his turn. Bell can arrive on either lead.
    for(int i=0;i<2;++i){
        const auto& leg=g.sole[i];
        if(leg.tread.empty() || leg.shoe<0 || !leg.known)return true;
        const float w=!demo?0.f:joe?(i?Window(local,.476f,.848f,3.836f,4.104f):0.f):
           (i?Window(local,.334f,.614f,4.068f,4.273f):Window(local,.413f,.628f,3.668f,3.893f));
        auto& ankle=p.bone[leg.shoe];auto& toe=p.bone[leg.tip];
        const auto& from=start.bone[leg.shoe];
        auto base=from.p;
        if(demo && !joe && i && g.braking && g.stance==1)base+=GroundVector(leg.brakeShoe.p-base);
        ankle.p=XMVectorLerp(base,cue.bone[leg.shoe].p,w);
        ankle.q=BlendRotation(from.q,cue.bone[leg.shoe].q,w);
        toe.q=BlendRotation(start.bone[leg.tip].q,cue.bone[leg.tip].q,w);
        toe.p=ankle.p+XMVector3Rotate(CentreOf(m,leg.tip)-CentreOf(m,leg.shoe),ankle.q);
        float y=1.f,ref=1.f;
        for(const auto& v:leg.tread){
            y=std::min(y,XMVectorGetY(leg.Point(p,v)));
            ref=std::min(ref,XMVectorGetY(leg.Point(cue,v)));
        }
        // Plant on the same toe or heel through the edge of the new arc.
        // The rear knee can touch down while the boot is still rolled up.
        const float f=local*60.f;
        const float open=joe?24.f:(i?14.f:52.f),land=joe?58.f:(i?42.f:76.f);
        const float depart=joe?219.f:(i?239.f:212.f),finish=joe?255.f:(i?263.f:237.f);
        if(w>.01f && ref<.042f && ((f>=open-2 && f<=land+2)||(f>=depart-2 && f<=finish+2))){
            const auto a0=f<.5f*(land+depart)?open:depart,b0=f<.5f*(land+depart)?land:finish;
            const auto edge=std::abs(f-a0)<std::abs(f-b0)?a0:b0;
            Pose footfall;Sample(m,footfall,clip,edge/60.f,true);
            XMVECTOR difference=XMVectorZero();float den=0.f;
            for(const auto& stud:leg.tread){
                const auto current=leg.Point(cue,stud);
                const float load=1.f-Rise(XMVectorGetY(current)-ref,.00014f,.00146f);
                if(load<=.001f)continue;
                difference+=(leg.Point(footfall,stud)-current)*load;
                den+=load;
            }
            const float secure=w*Window(f,a0-2.f,a0,b0,b0+2.f)*(1.f-Rise(ref,.0101f,.042f));
            ankle.p+=GroundVector(difference)*(secure/std::max(.01f,den));
        }
        const float reach=leg.femur+leg.shin-.0012f;
        const auto hip=p.bone[leg.upper].p;
        const float level=demo?std::max((1.f-w)*leg.priorHeight,ref):leg.priorHeight;
        ankle.p=XMVectorSetY(ankle.p,XMVectorGetY(ankle.p)+level-y);
        const auto span=GroundVector(ankle.p-hip);
        const float drop=XMVectorGetY(hip-ankle.p)-std::sqrt(std::max(.00001f,reach*reach-Dot3(span,span)));
        settle=std::max(settle,drop);
    }
    if(settle>0.f){
        const auto down=XMVectorSet(0.f,std::min(.11f,settle),0.f,0.f);
        for(size_t j=0;j<m.joints.size();++j){
            const auto k=m.joints[j].source;
            if(k!=17 && k!=18 && k!=21 && k!=22)p.bone[j].p-=down;
        }
    }
    for(auto& leg:pace[id].sole){
        const auto saved=leg.goal;
        leg.goal=p.bone[leg.shoe].p;
        leg.Plant(m,p,false);
        leg.goal=saved;
    }
    return true;
}
// Transfer spoken gestures to an actor already on a moving deck. The two
// forearms follow the changing ribcage. Keep the director's feet and eyeline.
inline void SpokenGesture(const Library& m,Pose& p,const Pose& cue,float left,float right,float face){
    const auto* parents=StoryParents(m);
    const auto apply=[&](int side,float weight){
        if(weight<=0.f)return;
        const unsigned code=side?12:7;
        if(!parents){Balance::OfferArm(m,p,cue,code,weight);return;}
        const int shoulder=m.Joint(side?"upperarm_r":"upperarm_l");
        if(shoulder<0)return;
        const auto& a=p.bone[shoulder];
        const auto aim=BlendRotation(a.q,cue.bone[shoulder].q,weight);
        // Work from the upper arm out through the twist bones and all three
        // phalanges. The body's world heading already supplies the facing.
        for(int j=int(m.joints.size())-1;j>shoulder;--j){
            const auto g=m.joints[j].source;
            if(g<code || g>code+2)continue;
            p.bone[j].q=BlendRotation(RelativeRotor(p,j,parents),RelativeRotor(cue,j,parents),weight);
        }
        p.bone[shoulder].q=aim;
        for(int j=shoulder+1;j<int(m.joints.size());++j){
            const auto g=m.joints[j].source;
            if(g<code || g>code+2)continue;
            auto& pose=p.bone[j];
            pose.q=XMQuaternionNormalize(XMQuaternionMultiply(pose.q,p.bone[parents[j]].q));
            BindPosition(m,p,j,parents[j]);
        }
    };
    apply(0,left);apply(1,right);
    for(size_t j=0;j<m.keys.size();++j){
        const auto name=std::string_view(m.keys[j].label);
        if(name=="Frown" || name=="BrowKnit" || name=="LidTight" || name=="BrowLift" || name=="EyeWide"
            || name=="Smile" || name=="Reach.L" || name=="Reach.R")
            p.value[j]+=(cue.value[j]-p.value[j])*face;
    }
}
// Between the two cuts Joe clears Bell's line and turns to take the lead.
// In this interval the navigation point itself circles the captain. Draw
// the two steps on a shallow arc and meet the live escort on the far side.
// Do not write to either actor's navigation, yaw, input or pickup clock.
inline XMMATRIX DeparturePose(Id id,const XMMATRIX& initial,bool& moving){
    const float t=Elapsed();
    if(Stage()!=5 || !PiratePrologue::Auto() || (id!=Bell && id!=Joe)
       || t<4.719f || t>10.576f)return initial;
    const auto& at=g_game.captainPosition;
    const float start=std::atan2(XMVectorGetX(initial.r[2]),XMVectorGetZ(initial.r[2]));
    const float rail=std::atan2(-16.f-at.x,441.f-at.z);
    const float release=1.f-Rise(t,10.047f,10.575f);
    if(id==Bell){
        const float enter=Rise(t,8.925f,9.92f)*release;
        return XMMatrixRotationY(enter*std::remainder(rail-start,XM_2PI))*initial;
    }
    // Keep the body still under the speaking hand. Set the lead foot
    // before starting the crossing, then recover the travel heading.
    const float u=Rise(t,8.013f,9.773f);
    const float v=1.f-u;
    const float a=Rise(t,7.407f,8.285f),b=Rise(t,8.18f,9.134f),c=Rise(t,9.135f,10.01f);
    const float heading=.892f+.985f*a+.394f*b+1.571f*c;
    auto world=XMMatrixRotationY(std::remainder(heading-start,XM_2PI)*release)*initial;
    const float x=at.x-1.039f*v*v-1.493f*v*u+.085f*u*u;
    const float z=at.z+.04f*v*v-2.14f*v*u-1.409f*u*u;
    const auto target=XMVectorSet(x,XMVectorGetY(world.r[3]),z,1.f);
    world.r[3]=XMVectorLerp(world.r[3],target,1.f-Rise(t,9.929f,10.248f));
    if(t<10.077f)moving=t>=8.013f && t<9.773f;
    return world;
}
// The encounter goes quiet after the compass closes. Keep the last
// hand pose through the cut, then transfer the listening gesture to Joe.
inline void Thunder(const Library& m,Pose& p,Id id){
    const float t=Elapsed();
    const bool demo=PiratePrologue::Auto();
    if(id==Bell){
        const float age=t-(demo?4.8f:2.4f);
        if(age<0.f)return;
        if(age<.617f && HasRelic()){
            Pose close;
            if(Sample(m,close,m.Find("ReadDial"),3.6f,true)){
                const float tail=1.f-Rise(age,0.f,demo?.616f:.398f);
                // An immediate player step may take the feet at any time.
                const auto& walk=pace[id];
                const float yield=1.f-Rise(walk.speed,.011f,.563f);
                if(!demo && yield<.999f){
                    SpokenGesture(m,p,close,tail,tail,tail);
                }else{
                    ChainMix(m,p,close,tail,StoryParents(m));
                    for(auto& leg:pace[id].sole)if(!leg.tread.empty()){
                        const auto old=leg.goal;
                        leg.goal=p.bone[leg.shoe].p;
                        leg.Plant(m,p,false);
                        leg.goal=old;
                    }
                }
            }
        }
        if(!demo || t>=9.99f)return;
        const float hear=Window(t,5.119f,5.747f,7.31f,8.292f);
        const float head=Window(t,4.971f,5.52f,7.197f,8.165f);
        const float check=Window(t,6.01f,6.31f,6.49f,6.847f);
        const float call=Window(t,7.29f,8.147f,8.981f,9.932f);
        Incline(m,p,.046f*hear-.054f*call,-.451f*hear-.523f*call,.037f*check-.029f*call);
        Gaze(m,p,XMQuaternionRotationRollPitchYaw(.079f*check-.029f*head-.162f*call,
            -.749f*head-.617f*call,.074f*hear-.092f*check-.021f*call));
    }else if(demo && id==Joe && t>4.782f && t<7.953f){
        const float hand=Window(t,4.816f,5.767f,6.962f,7.608f);
        const float turn=Window(t,4.892f,5.367f,6.739f,7.357f);
        const float head=Window(t,4.79f,5.144f,6.603f,7.239f);
        const float sound=Window(t,6.388f,6.896f,7.352f,7.943f);
        const float tip=Window(t,5.467f,5.856f,6.046f,6.32f);
        Pose cue;
        if(hand>0.f && Sample(m,cue,m.Find("Doubt"),.582f+1.1f*(t-4.816f)))
            SpokenGesture(m,p,cue,.57f*hand,.834f*hand,.52f*hand);
        Incline(m,p,.062f*turn-.058f*sound,.144f*turn+.284f*sound,-.061f*tip-.089f*sound);
        Gaze(m,p,XMQuaternionRotationRollPitchYaw(-.159f*head+.128f*tip-.152f*sound,
             .423f*head+.416f*sound,.149f*tip+.062f*turn-.102f*sound));
    }
}
inline const char* Emphasis(Library& m,Pose& p,Id id,bool free){
    const auto& state=PiratePrologue::story;
    const bool late=Stage()==7;
    if(!late && !state.broadside)return nullptr;
    const float crest=late?PiratePrologue::Crest():-1.f;
    if(id==Raider){
        const float mark=late?crest-10.074f:Elapsed()-state.victoryAt-5.78f;
        if(mark>0.f && mark<3.2f && (late || PiratePrologue::Auto())){
            // One man reads the signal as the other follows the water.
            // The change runs across the deck after a short reaction time.
            const bool first=m.cursor==0;
            const float t=mark-(first?.143f:.366f);
            const float hold=Window(mark,0.f,.437f,2.691f,3.2f);
            const float see=Window(t,.38f,.879f,1.276f,1.817f);
            const float brace=Window(t,1.146f,1.859f,2.241f,2.937f)*hold;
            const float sign=first?1.f:-1.f;
            Pose cue;
            if(Sample(m,cue,m.Find("Breathe"),first?1.33f+t:2.261f+t))
                SpokenGesture(m,p,cue,hold,hold,.18f*hold);
            Incline(m,p,.016f*see+.082f*brace,.102f*sign*see-.105f*brace,sign*.033f*brace);
            Gaze(m,p,XMQuaternionRotationRollPitchYaw((late?-.181f:.036f)*brace-.051f*see,
                .264f*sign*see-.14f*brace,.037f*sign*see));
            return "Breathe";
        }
        if(m.cursor || !late || crest<1.12f || crest>6.09f)return nullptr;
        // On deck the lookout is straining to see through the spray.
        // The gaze rises first. Shoulders finish the lift, then resist
        // the flash while his weight remains over the planted feet.
        const float watch=Window(crest,1.12f,2.11f,5.36f,6.09f);
        const float head=Rise(crest,2.514f,3.205f);
        const float arch=Rise(crest,2.765f,3.429f);
        const float recoil=Window(crest,3.33f,3.456f,3.493f,3.852f);
        const float palm=Window(crest,2.984f,3.487f,4.219f,5.163f);
        Pose cue;
        if(free && Sample(m,cue,m.Find("Answer"),crest-1.698f))
            SpokenGesture(m,p,cue,.82f*watch,palm,.38f*watch);
        Incline(m,p,watch*(.093f-.208f*arch+.082f*recoil),.075f*arch*watch,.045f*recoil);
        Gaze(m,p,XMQuaternionRotationRollPitchYaw(watch*(.18f-.679f*head+.144f*recoil),
             watch*(.326f-.315f*arch),-.055f*recoil-.046f*head*watch));
        const int up=m.Index("LookUp"),down=m.Index("LookDown");
        if(up>=0)p.value[up]=std::max(p.value[up],.68f*head*watch);
        if(down>=0)p.value[down]*=1.f-head*watch;
        return "Answer";
    }
    if(id!=Rex)return nullptr;
    const auto& response=state.response;
    const bool retreat=late && response.active==5 && !state.returnBegan;
    if(retreat && free){
        const float u=Elapsed()-response.began;
        const float w=Window(u,0.f,.319f,1.19f,1.76f);
        Pose a;
        if(w>0.f && Sample(m,a,m.Find("Answer"),u+1.13f)){
            SpokenGesture(m,p,a,w,.68f*w,w);
            return "Answer";
        }
    }
    // The portrait ends at 12.46. Anticipate the cue so the index clears
    // the cuff by the first stressed word and the hand holds until the cut.
    const float t=late?crest-10.074f:Elapsed()-state.victoryAt-5.78f;
    const float live=Window(t,0.f,.52f,2.722f,3.2f);
    if(live<=0.f)return nullptr;
    Pose a;
    if(!late){
        // First sighting. A quiet, held palm against the horizon. Save
        // the fast pointing action for the second appearance.
        const float judge=Window(t,.36f,.944f,1.451f,2.103f);
        const float signal=Window(t,.934f,1.892f,2.33f,3.075f);
        const float glance=Window(t,.399f,.782f,1.146f,1.653f);
        const float u=.251f+.826f*t+.262f*Rise(t,.913f,1.561f);
        if(!Sample(m,a,m.Find("Answer"),u))return nullptr;
        const auto shoulder=a.bone[m.Joint("upperarm_l")].p;
        const auto out=XMQuaternionRotationRollPitchYaw(-.107f*signal,-.333f*signal,-.074f*signal);
        for(size_t j=0;j<m.joints.size();++j){
            const auto k=m.joints[j].source;
            if(k>=7 && k<=9)Balance::Rebase(a.bone[j],shoulder,shoulder,out);
        }
        Pose rest;
        if(Sample(m,rest,m.Find("Breathe"),1.404f+t))SpokenGesture(m,p,rest,0.f,live,0.f);
        SpokenGesture(m,p,a,live,.208f*judge,.825f*live);
        Incline(m,p,-.033f*judge+.039f*signal,.111f*judge-.092f*signal,-.036f*judge+.031f*signal);
        Gaze(m,p,XMQuaternionRotationRollPitchYaw(-.084f*judge+.086f*signal,
             .276f*glance-.195f*signal,-.069f*judge+.032f*signal));
        return "Answer";
    }
    if(!Sample(m,a,m.Find("Signal"),t))return nullptr;
    const float open=Window(t,.757f,1.453f,2.244f,2.708f);
    const auto ripple=XMQuaternionRotationRollPitchYaw(-.104f*open,-.424f*live-.296f*open,-.052f*open);
    const auto pivot=a.bone[m.Joint("upperarm_l")].p;
    for(size_t j=0;j<m.joints.size();++j){
        const auto group=m.joints[j].source;
        if(group>=7 && group<=9)Balance::Rebase(a.bone[j],pivot,pivot,ripple);
    }
    SpokenGesture(m,p,a,live,live,live);
    const float breathe=Window(t,.15f,.814f,1.084f,1.482f);
    const float lunge=Window(t,.993f,1.611f,1.829f,2.694f);
    Incline(m,p,-.064f*breathe+.139f*lunge,.061f*breathe-.144f*lunge,.015f*breathe-.053f*lunge);
    Gaze(m,p,XMQuaternionRotationRollPitchYaw(.027f*open-.046f*live-.082f*lunge,-.201f*open-.166f*breathe,.041f*open));
    return "Signal";
}
// In the fall the actors have independent positions, angular momentum and sight lines.
struct SubmergedPose { float t=-1.f; XMFLOAT3 head{}; XMFLOAT4X4 hips{},drift{}; };
inline SubmergedPose lost[3];
#include "studio_water_trace.h"
inline bool Below(Id id){return id<=Lola && std::abs(lost[id].t-Elapsed())<.004f;}
inline float RescueWeight(float){return 1.f;}
inline XMMATRIX InWater(Id id,float t){
    const auto centre=PiratePrologue::Castaway();
    const float angle=PiratePrologue::Becoming::heading(t);
    const float unit=id==Bell?.627f:id==Joe?.652f:.617f;
    // Carry the momentum of the broken deck. The three spin axes start
    // farther apart, then meet the common drifting rig well before pickup.
    const float aside=(id==Joe?-.195f:id==Lola?.195f:0.f)*(1.f-Rise(t,.38f,3.33f));
    const float wait=Rise(t,6.112f,7.406f);
    const float away=(id==Joe?-.616f:id==Lola?.487f:0.f)*wait;
    // Joe and Lola stay on their separate drift paths right up to the cut.
    // Their reaction to the light is animated in local space.
    return XMMatrixScaling(unit,unit,unit)*XMMatrixTranslation(aside+away,.64f-unit,0.f)
        *XMMatrixRotationY(angle)*XMMatrixTranslation(centre.x,centre.y,centre.z);
}
// The light at Bell's waist is the cue. Carry the recoil across the
// drift cycle, even when the player has waited before triggering it.
// Reach on the current arcs so there is no fixed pause or IK stretch.
inline void AgainstTheCurrent(const Library& m,Pose& p,Id id,float t){
    if((id!=Joe && id!=Lola) || t<.124f || t>=2.293f || m.joints.size()<58 ||
        m.Joint("upperarm_l")!=34 || m.Joint("thigh_l")!=54)return;
    auto& b=p.bone;
    const bool joe=id==Joe;
    auto V=[](float x,float y,float z){return XMVectorSet(x,y,z,0.f);};
    auto rotate=[&](int j,XMVECTOR from,XMVECTOR to,XMVECTOR arc){
        auto& joint=b[j];
        joint.p=to+XMVector3Rotate(joint.p-from,arc);
        joint.q=XMQuaternionNormalize(XMQuaternionMultiply(joint.q,arc));
    };
    const float push=joe?Window(t,.202f,.978f,1.066f,2.144f):Window(t,.442f,1.336f,1.506f,2.274f);
    const float twist=joe?Window(t,.218f,.872f,1.101f,1.96f):Window(t,.326f,1.143f,1.352f,2.192f);
    const auto hip=b[1].p;
    // Current turns the entire floating figure. The legs lag behind.
    const auto body=joe?XMQuaternionRotationRollPitchYaw(-.152f*push,.143f*twist,.361f*push)
        :XMQuaternionRotationRollPitchYaw(-.162f*push,-.037f*twist,-.332f*push);
    for(unsigned k=0;k<m.joints.size();++k)rotate(k,hip,hip,body);
    const auto correction=joe?XMQuaternionRotationRollPitchYaw(.104f*push,-.18f*twist,-.171f*push)
        :XMQuaternionRotationRollPitchYaw(.098f*push,.212f*twist,.236f*push);
    Gaze(m,p,correction);
    auto arc=[&](XMVECTOR source,XMVECTOR end,float weight){
        const auto a=XMVector3Normalize(source);
        const auto r=XMVector3Normalize(end);
        const float dot=XMVectorGetX(XMVector3Dot(a,r));
        const auto q=XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(a,r),1.f+dot));
        return BlendRotation(XMQuaternionIdentity(),q,weight);
    };
    auto bend=[&](int j,XMVECTOR u,XMVECTOR v,float weight,float hinge,float release){
        if(weight<=0.f && hinge<=0.f && release==0.f)return;
        const auto a=b[j].p,k=b[j+1].p,h=b[j+2].p;
        const auto upper=arc(k-a,u,weight);
        const auto lower=arc(h-k,v,hinge);
        const auto next=a+XMVector3Rotate(k-a,upper);
        const auto grip=next+XMVector3Rotate(h-k,lower);
        rotate(j,a,a,upper);
        rotate(j+1,k,next,lower);
        const auto q=XMQuaternionMultiply(lower,XMQuaternionRotationRollPitchYaw(release,0,0));
        if(j==8 || j==34){
            rotate(j+3,a,a,upper);
            rotate(j+4,k,next,lower);
            rotate(j+2,h,grip,q);
            for(int d=j+5;d<j+20;++d)rotate(d,h,grip,q);
        }else{
            rotate(j+2,h,grip,q);
            rotate(j+3,h,grip,q);
        }
    };
    if(joe){
        // Right forearm catches the flash, then the palm opens toward Bell.
        // Open the other arm behind him and draw one knee up under the ribs.
        const float reach=Rise(t,.93f,1.72f);
        const float flick=Window(t,.417f,.823f,.994f,1.538f);
        bend(8,V(.819f,-.104f-.328f*reach,.274f-.516f*reach),V(-.344f+1.274f*reach,.806f-.612f*reach,.957f-.66f*reach),
            .89f*Window(t,.276f,.784f,.993f,1.82f),.941f*Window(t,.292f,.816f,1.161f,1.995f),-.21f*flick);
        bend(34,V(-.721f,-.686f,.07f),V(-.477f,-.736f,.384f),.81f*Window(t,.324f,.983f,1.21f,2.065f),
            .834f*Window(t,.372f,1.126f,1.352f,2.078f),.146f*push);
        bend(28,V(.838f,.094f,.361f),V(-.321f,-.936f,-.404f),.924f*Window(t,.313f,.985f,1.259f,2.166f),
            .817f*Window(t,.414f,1.116f,1.299f,2.256f),.27f*push);
        bend(54,V(.362f,-.793f,.247f),V(.16f,-1.f,.084f),.617f*push,.416f*push,.089f*push);
    }else{
        // Lola turns on the opposite diagonal. Her near hand reaches across the
        // current. The far elbow opens behind her before the next leg stroke.
        const float curl=Window(t,.4f,1.268f,1.386f,2.13f);
        const float kick=Window(t,.693f,1.512f,1.633f,2.284f);
        bend(8,V(.377f,-.45f,.823f),V(-.754f,.42f,.371f),.829f*curl,
            .905f*Window(t,.614f,1.269f,1.526f,2.206f),.128f*curl);
        bend(34,V(-.302f,-.494f,-.873f),V(-.773f,-.571f,-.123f),.756f*push,.88f*curl,.099f*push);
        bend(28,V(-.204f,-.56f,.831f),V(.783f,-.688f,-.363f),.758f*curl,.839f*kick,.208f*kick);
        bend(54,V(.463f,-.891f,-.187f),V(.725f,-.507f,-.552f),.826f*push,.729f*curl,.266f*push);
    }
}
inline void OpenArms(Library& m,Pose& p,float a){
    if(a<0.f || m.joints.size()!=71 || m.Joint("upperarm_r")!=8 ||
        m.Joint("upperarm_l")!=38 || m.Joint("head")!=6)return;
    // Draw a breath at the hip light, lead with the sternum, and open
    // the near hand a few frames before the far one. The very last pose
    // is also the exact input to the volume bake (vvolume.py).
    const float gather=Window(a,0.f,.238f,.252f,.639f);
    const float turn=Rise(a,.073f,.721f);
    Pose end;
    if(Sample(m,end,m.Find("Drift"),1.60f)){
        // Preserve parent-relative lengths when a manual trigger arrives
        // midway through another part of the drifting loop.
        const auto* joints=StoryParents(m);
        ChainMix(m,p,end,turn,joints);
        if(joints && turn>0.f && turn<1.f){
            // On deck the leg solver projects these targets onto a floor.
            // In water carry both boots all the way down their parent chains.
            for(int i:{28,29,30,31,58,59,60,61})BindPosition(m,p,i,joints[i]);
        }
    }
    const float farArm=Rise(a,.276f,.754f);
    const float nearArm=Rise(a,.212f,.702f);
    const float head=Rise(a,.306f,.754f);
    auto rebase=[&](int j,int lo,int hi,XMVECTOR rot){
        const auto pivot=p.bone[j].p;
        for(int k=lo;k<=hi;++k)Balance::Rebase(p.bone[k],pivot,pivot,rot);
    };
    rebase(8,8,27,XMQuaternionRotationRollPitchYaw(-.19f*nearArm+.093f*gather,
        .765f*nearArm-.178f*gather,.143f*nearArm-.081f*gather));
    rebase(38,38,57,XMQuaternionRotationRollPitchYaw(-.095f*farArm+.042f*gather,
        .18f*farArm+.061f*gather,-.277f*farArm-.012f*gather));
    const auto lift=XMQuaternionRotationRollPitchYaw(-.199f*head+.299f*gather,
        .141f*head-.231f*gather,-.074f*head+.058f*gather);
    for(int k:{5,6,36,66,68,69,70})rebase(5,k,k,lift);
}
// The captain chooses to change. Keep his eyes visible under the near
// brim and let the little finger close first and the index lead the release.
// Keep the hand moving until the golden light covers the cut.
inline void AnswerTheLight(const Library& model,Pose& p,float sec,float a){
    if(sec<7.22f || a>=.733f || model.joints.size()!=71 ||
       model.Joint("neck_01")!=5 || model.Joint("hand_r")!=10 || model.Joint("hand_l")!=40)return;
    const float notice=Rise(sec,7.237f,7.814f)*(1.f-Rise(a,.281f,.724f));
    const float effort=Window(a,.064f,.238f,.302f,.641f);
    const float focus=Window(a,.209f,.374f,.412f,.682f);
    const auto swivel=XMQuaternionRotationRollPitchYaw(
        -.039f*notice-.053f*effort,.222f*notice+.095f*effort,-.036f*notice+.064f*focus);
    const auto pivot=p.bone[5].p;
    for(int j:{5,6,36,66,68,69,70})Balance::Rebase(p.bone[j],pivot,pivot,swivel);
    // The forearms rise in the current. Give each elbow less flex when
    // its hand is already high, so a late press retains Bell's eyeline.
    const float catchWater=Rise(sec,7.211f,7.803f)*(1.f-Rise(a,.164f,.589f));
    if(catchWater>0.f){
        for(int arm:{8,38}){
            const bool right=arm==8;
            const float y=XMVectorGetY(p.bone[arm+13].p);
            const float low=1.f-Rise(y,.694f,1.124f);
            const float arc=right?.173f+.748f*low:.057f+.958f*low;
            const auto elbow=p.bone[arm+1].p;
            const auto axis=XMVector3Cross(elbow-p.bone[arm].p,p.bone[arm+2].p-elbow);
            if(XMVectorGetX(XMVector3LengthSq(axis))>1.e-8f){
                const auto raiseHand=XMQuaternionRotationAxis(axis,arc*catchWater);
                for(int j=1;j<20;++j)if(j!=3)
                    Balance::Rebase(p.bone[arm+j],elbow,elbow,raiseHand);
            }
        }
    }
    if(a<.006f)return;
    // Both axes run across the animated knuckles, perpendicular to the
    // wrist-to-finger direction. Curl in opposite senses for the two palms.
    for(int wrist:{10,40}){
        const bool right=wrist==10;
        const auto base=p.bone[wrist].p;
        const auto index=p.bone[wrist+6].p;
        const auto little=p.bone[wrist+15].p;
        const auto mean=.25f*(index+p.bone[wrist+9].p+p.bone[wrist+12].p+little);
        const auto ray=XMVector3Normalize(mean-base);
        const auto across=right?little-index:index-little;
        const auto axis=XMVector3Normalize(across-ray*XMVector3Dot(across,ray));
        const float u=a-(right?.0f:.042f);
        const float flex=.094f*Window(u,.062f,.277f,.312f,.587f)
                         -.058f*Window(u,.332f,.482f,.504f,.667f);
        const auto fold=XMQuaternionRotationAxis(axis,flex);
        Balance::Rebase(p.bone[wrist],base,base,fold);
        for(int j=wrist+3;j<=wrist+17;++j)Balance::Rebase(p.bone[j],base,base,fold);
        for(int digit=0;digit<4;++digit){
            const float stagger=.019f*float(3-digit);
            const float close=Window(u,.018f+stagger,.207f+stagger,
                                      .248f+.024f*digit,.481f+.038f*digit);
            const int first=wrist+6+digit*3;
            const float strength=close*(right?1.f:.773f)*(.862f+.046f*digit);
            const float bend[3]={.297f,.402f,.157f};
            for(int joint=0;joint<3;++joint){
                const auto knuckle=p.bone[first+joint].p;
                const auto curl=XMQuaternionRotationAxis(axis,strength*bend[joint]);
                for(int k=joint;k<3;++k)
                    Balance::Rebase(p.bone[first+k],knuckle,knuckle,curl);
            }
        }
    }
}
// Retarget the palm and the Sunstone as a single contact pair. Both use
// frame 90 of Bell's altar action. The shoulder stays in the swimming rig.
struct Contact {
    float time=-100.f,carry=0.f,radius=0.f;
    XMFLOAT3 center{};XMFLOAT4 turn{};
};
inline Contact pendant;
inline void RaiseDial(Library& m,Pose& p,float t,float a,XMMATRIX world){
    using namespace PiratePrologue;
    pendant.time=-100.f;
    if(t<3.612f || m.joints.size()!=71 || m.Joint("hand_l")!=40 || !CompassTrack())return;
    const auto parents=StoryParents(m);if(!parents)return;
    Pose dial;
    if(!Sample(m,dial,m.Find("ReadDial"),1.5f,true))return;
    const auto& key=CompassTrack()[90];
    const float take=Rise(t,3.643f,4.873f);
    const float lift=Rise(t,4.728f,6.879f);
    const float answer=Rise(a,.055f,.458f);
    const float grip=take*(1.f-Rise(a,.17f,.594f));
    const float tremor=std::sin(t*1.514f-.98f);
    const auto angle=XMQuaternionRotationRollPitchYaw(
        .441f*(1.f-lift)-.184f*lift-.064f*answer+.025f*tremor,
        -.139f+.12f*lift-.052f*std::sin(t*1.4f),-.137f*(1.f-lift)+.049f*lift);
    const auto pivot=dial.bone[40].p,anchor=p.bone[38].p;
    const auto seat=XMVector3Rotate(XMVectorSet(-.189f,.081f,.281f,0),p.bone[1].q)+p.bone[1].p;
    const auto offer=p.bone[5].p+XMVectorSet(-.125f+.082f*answer+.021f*std::sin(.917f*t),
        -.151f+.019f*tremor+.039f*answer,.427f+.008f*tremor-.078f*answer,0);
    const auto center=XMVectorLerp(seat,offer,lift);
    const auto contact=XMVector3Rotate(XMLoadFloat3(&key.at)-pivot,angle);
    // A shoulder rotation is relative to the animated clavicle. Carry the
    // swimming parent into the template before blending down this arm.
    dial.bone[37]=p.bone[37];
    dial.bone[38].p=anchor;
    Anatomy::Fold(m,dial,38,center-contact,XMVectorSet(-.43f,-1.f,.06f,0),true);
    const auto wrist=dial.bone[40].p;
    dial.bone[40].q=XMQuaternionMultiply(dial.bone[40].q,angle);
    for(int i=41;i<=42;++i)BindPosition(m,dial,i,parents[i]);
    for(int i=43;i<=57;++i)Balance::Rebase(dial.bone[i],pivot,wrist,angle);
    for(int i=57;i>=38;--i){
        p.bone[i].q=BlendRotation(RelativeRotor(p,i,parents),RelativeRotor(dial,i,parents),grip);
    }
    for(int i=38;i<=57;++i){
        auto& b=p.bone[i];
        b.q=XMQuaternionNormalize(XMQuaternionMultiply(b.q,p.bone[parents[i]].q));
        if(i!=38)BindPosition(m,p,i,parents[i]);
    }
    for(auto control:{"Palm.L","Grip.L","Reach.L"}){
        const int k=m.Index(control);
        if(k>=0)p.value[k]+=(dial.value[k]-p.value[k])*grip;
    }
    // Use the actual wrist after the constrained fold. Do not drive the
    // wrist toward an interpolated light when the light leaves the hand.
    const auto relative=XMQuaternionNormalize(XMQuaternionMultiply(XMQuaternionConjugate(dial.bone[40].q),p.bone[40].q));
    const auto here=p.bone[40].p+XMVector3Rotate(contact,relative);
    pendant.time=t;
    pendant.carry=Rise(t,4.096f,4.86f);
    pendant.radius=key.size*ScaleOf(world)/2.38f*1.102f;
    XMStoreFloat3(&pendant.center,XMVector3TransformCoord(here,world));
    const auto rotation=XMQuaternionMultiply(XMQuaternionMultiply(XMLoadFloat4(&key.rotation),XMQuaternionMultiply(angle,relative)),
        XMQuaternionRotationRollPitchYaw(0,Becoming::heading(t),0));
    XMStoreFloat4(&pendant.turn,rotation);
    if(PiratePrologue::Review()){
        static float nextTest=-1;
        if(t>=nextTest || nextTest>t+.129f){
            nextTest=t+.123f;
            char text[153]{};
            std::snprintf(text,sizeof(text),"t=%.3f grip=%.4f wrist=%.6f servo=%.6f dial_y=%.4f",
                t,grip,Magnitude(wrist-p.bone[40].p),Magnitude(here-center),XMVectorGetY(here-p.bone[6].p));
            WriteRuntimeDiagnostic("palm_contact",text);
        }
    }
    // Follow the dial with a slight delay. The last few degrees belong
    // to the eyes. The hat, hair and two ties pivot at the same neck joint.
    const float weight=Rise(t,4.966f,6.984f)*(1.f-Rise(a,.214f,.583f));
    const auto neck=p.bone[5].p;
    const auto v=here-p.bone[6].p;
    const float x=XMVectorGetX(v),y=XMVectorGetY(v),z=std::max(.137f,XMVectorGetZ(v));
    const float yaw=std::clamp(std::atan2(x,z),-.49f,.32f);
    const float pitch=std::clamp(std::atan2(-y,std::sqrt(z*z+x*x))-.108f,.236f,.659f);
    const auto look=XMQuaternionRotationRollPitchYaw(pitch,yaw,.036f*std::sin(.94f*t));
    const auto delta=BlendRotation(XMQuaternionIdentity(),
        XMQuaternionMultiply(XMQuaternionConjugate(p.bone[6].q),look),weight);
    for(int i:{5,6,36,66,68,69,70})Balance::Rebase(p.bone[i],neck,neck,delta);
}
inline const char* Sea(Library& m,Pose& p,Id id,XMMATRIX& world){
    const float t=Elapsed(),u=RescueWeight(t);
    const bool free=t>=7.2f;
    const char* action=free?"Drift":"Scatter";
    if(!Layer(m,p,action,free?t-7.2f:t,u))return "Script";
    const float change=PiratePrologue::Becoming::age();
    if(id==Bell){
        OpenArms(m,p,change);
        AnswerTheLight(m,p,t,change);
    }
    else if(change>.0f){
        const bool sailor=id==Joe;
        const float shield=Window(change,sailor?.296f:.36f,sailor?.816f:.95f,1.044f,1.924f);
        const float sight=Window(change,.183f,.77f,1.983f,2.917f);
        const float look=Window(change,.931f,1.957f,2.094f,2.938f);
        Incline(m,p,-.169f*shield,(sailor?.16f:-.19f)*look,(sailor?.122f:-.108f)*shield);
        Gaze(m,p,XMQuaternionRotationRollPitchYaw((sailor?.064f:.253f)*sight,
              (sailor?.17f:-.193f)*sight+.27f*look,(sailor?-.078f:.116f)*shield));
        AgainstTheCurrent(m,p,id,change);
    }
    world=BlendWorld(world,InWater(id,t),u);
    if(id==Bell)RaiseDial(m,p,t,change,world);
    auto& state=lost[id];state.t=t;
    XMStoreFloat4x4(&state.drift,world);
    XMStoreFloat3(&state.head,XMVector3TransformCoord(p.bone[m.Joint("head")].p,world));
    const auto& hip=p.bone[m.Joint("pelvis")];
    auto seat=XMMatrixRotationQuaternion(hip.q);seat.r[3]=XMVectorSetW(hip.p,1.f);
    XMStoreFloat4x4(&state.hips,seat*world);
    AirPocket::Remember(id,t,p,m,world);
    return action;
}
#include "studio_review.h"
inline void Mark(Id id,const XMMATRIX& initial,const XMMATRIX& world,const Pose& p,const Library& m,const char* key,int prop){
    if(!PiratePrologue::Review())return;
    // Two deckhands can answer on different beats while sharing one rig.
    // Record a change per drawing slot, so one voice cannot reset the other.
    struct Beat {int stage=-1; float next=0.f; std::string take;};
    static std::vector<Beat> notes[5];
    auto& cast=notes[id];
    if(cast.size()<=m.cursor)cast.resize(m.cursor+1);
    auto& cue=cast[m.cursor];
    if(Stage()==cue.stage && cue.take==key && Total()<cue.next && Total()>cue.next-1.6f)return;
    cue.stage=Stage();cue.take=key;cue.next=Total()+1.f;
    const auto head=XMVector3TransformCoord(p.bone[m.Joint("head")].p,world);
    const auto hull=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    const auto hub=XMVector3TransformCoord(XMVectorSet(0,4.24f*kFixedShipAssetScale,-4.48f*kFixedShipAssetScale,1),
        hull*XMMatrixInverse(nullptr,initial));
    char note[480]{};
    std::snprintf(note,sizeof note,"%s stage=%d t=%.3f total=%.3f take=%s scale=%.4f=>%.4f prop=%d head=(%.4f,%.4f,%.4f) hub=(%.4f,%.4f,%.4f) base=(%.4f,%.4f,%.4f)",
        names[id],Stage(),Elapsed(),Total(),key,ScaleOf(initial),ScaleOf(world),prop,XMVectorGetX(head),XMVectorGetY(head),XMVectorGetZ(head),
        XMVectorGetX(hub),XMVectorGetY(hub),XMVectorGetZ(hub),XMVectorGetX(initial.r[3]),XMVectorGetY(initial.r[3]),XMVectorGetZ(initial.r[3]));
    WriteRuntimeDiagnostic("studio_pose",note);
}
inline bool Body(Id id,const CubeRigModelPose& cube,const XMMATRIX& initial,std::vector<Object>& output,int prop,Cue cue){
    if(id>Raider || !Enabled())return false;
    auto* lib=Load(id);if(!lib)return false;
    // On taking the helm the simulation assigns Joe and Lola working
    // stations too. Their deck performance already owns the visible body.
    // Only skip a second small unladen drawing inside the same hull.
    if(Stage()==6 && (id==Joe || id==Lola) && lib->cursor && prop<0 && ScaleOf(initial)<.35f){
        const auto local=initial*XMMatrixInverse(nullptr,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw));
        if(std::abs(XMVectorGetX(local.r[3]))<1.8f && std::abs(XMVectorGetZ(local.r[3]))<2.8f)return true;
    }
    if(id==Raider){
        // The shared compute atlas also serves the background crew. Each
        // performer still owns his matrices, output buffer and pose clock.
        PrepareAtlas(*lib,atlases[id]);
        if(!atlases[id].data || lib->levels<3){
            const auto d=XMVectorGetX(XMVector3Length(initial.r[3]-XMLoadFloat3(&g_game.captainPosition)));
            if(d>22.f || lib->cursor>=3)return false;
        }
    }
    auto& m=*lib;
    Pose p;
    FromRig(m,p,cube);
    XMMATRIX world=initial;
    const char* take="Script";
    // The same empty-hand close-up plays in both manual and automatic
    // routes. Do not leave the lookout gripping an invisible prop.
    if(id==Raider && !m.cursor && PiratePrologue::Witness::part() &&
       PiratePrologue::Crest()>1.14f && PiratePrologue::Crest()<PiratePrologue::Witness::homeEnd())prop=-1;
    const bool free=!CarriesProp(id,prop);
    const bool island=g_game.mode==PlayerMode::IslandWalk;
    if(id<=Lola && PiratePrologue::Immersion()){
        take=Sea(m,p,id,world);
    }else if(id==Bell && g_game.mode==PlayerMode::ShipSteering && Stage()<=6 && !OwnShipIsWarship()){
        take=Steer(m,p,cube,world)?"WheelArc":"Steer";
    }else if(id==Bell && Stage()==5 && PiratePrologue::PickupAge()<2.4f){
        if(HasRelic() && Layer(m,p,"ReadDial",1.5f*PiratePrologue::PickupAge())){
            take="ReadDial";world=SetFeet(world);
        }
    }else if((id==Bell || id==Joe) && !free && island && Stage()>=3 && Stage()<=5
          && (cue.beat==Beat::Stride || cue.beat==Beat::Rest)){
        TravelWithProp(m,p,id,initial,cue.beat==Beat::Stride);
        take=cue.beat==Beat::Stride?"TravelWithProp":"RestWithProp";
    }else if(id<=Lola && Stage()<7 && free && cue.beat!=Beat::Script){
        world=SetFeet(world);
        if((id==Lola || id==Joe) && DeckFrame(world,id)){
            if(Stage()<=3 || Stage()==6){
                take=OnDeck(m,p,id,cube);
                PlantOnDeck(m,p,id,world,take);
                if(AtSea()){
                    const auto press=ReadPressure(id);
                    Balance::Crew(m,p,id,press,Total());
                    Relay(m,p,id,press);
                }
            }else{
                Layer(m,p,"Breathe",Total()+float(id)*.937f);
                take="KeepingWatch";
                PlantOnDeck(m,p,id,world,take);
                Attend(m,p,cube,.632f);
            }
        }
        else{
            Layer(m,p,"Breathe",Total()+id*.937f);
            bool moving=cue.beat==Beat::Stride;
            const auto footing=island?DeparturePose(id,initial,moving):initial;
            if(island)world=SetFeet(footing);
            Step(m,p,id,footing,moving);
            TraceStride(id,footing,moving);
            take=moving?"Travel":"Breathe";
            if(cue.beat==Beat::Impact){
                take="Hit";Layer(m,p,"Hit",cue.time*2.2f);
            }
            if(island && (id==Bell || id==Joe) && InspectTrail(m,p,id))take="Footprints";
        }
    }
    if((id==Rex || id==Raider) && (Stage()==6 || Stage()==7)){
        if(const auto* cueName=Emphasis(m,p,id,free))take=cueName;
    }
    if(Stage()==5 && island && free && (id==Joe || id==Bell) && std::string_view(take)!="ReadDial" &&
       (cue.beat==Beat::Rest || cue.beat==Beat::Stride))Thunder(m,p,id);
    Reading(m,p,id,take);
    TakeGround(m,p,id,world,take);
    if(PiratePrologue::Auto() && std::string_view(take)=="Footprints"){
        // Joe follows the mark one stride further inland. Bell tips his
        // chin to keep the lead print in view as his knee meets the grade.
        const float age=PiratePrologue::InvestigationAge();
        if(id==Joe){
            const float study=Window(age,.87f,1.51f,1.852f,2.24f);
            const float route=Window(age,1.891f,2.368f,3.072f,3.512f);
            Gaze(m,p,XMQuaternionRotationRollPitchYaw(-.154f*study+.138f*route,
                .283f*study-.247f*route,.052f*study));
        }else if(id==Bell){
            const float study=Window(age,.925f,1.51f,1.89f,2.29f);
            Gaze(m,p,XMQuaternionRotationRollPitchYaw(.207f*study,.131f*study,.046f*study));
        }
    }
    Anatomy::Fit(m,p,id,take);
    ReviewPose(m,p,id,world,take,prop);
    Mark(id,initial,world,p,m,take,prop);
    groundLight.Add(id,m,p,world);
    return Submit(id,m,p,world,output);
}
} // Studio
