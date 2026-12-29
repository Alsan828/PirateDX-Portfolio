#pragma once
#include "action_profile.h"
#include <set>

// Opt-in display override. A game launch consumes one immutable snapshot.
// Source layers are evaluated on a copy AFTER the shared pose cache, while
// live layers are evaluated AFTER R17's retargeting/IK and BEFORE final FK.
// Neither display pass changes clip data, actor position or the action clock.
namespace ActionPlayback {
using namespace ActionProfile;
struct Snapshot {
    Profile edits;
    // The 72 packaged clips have unique 'clips_<directory>_<base>' names.
    std::map<std::pair<int,std::string>,const Profile::Key*> source;
    bool enabled=false;
    Snapshot(){
        wchar_t file[32768]{};
        const auto n=GetEnvironmentVariableW(L"PIRATEDX_ACTION_PROFILE",file,DWORD(std::size(file)));
        if(!n || n>=std::size(file))return;
        if(!edits.Load(file)){
            if(PiratePrologue::Review())WriteRuntimeDiagnostic("actionlab","invalid profile, using original motion");
            return;
        }
        for(const auto& [key,track]:edits.tracks){
            if(track.Empty())continue;
            enabled=true;
            if(key.second.compare(0,5,"live/")==0)continue;
            auto name=key.second;
            const auto slash=name.find('/');
            if(slash==std::string::npos)continue;
            name[slash]='_';
            source.emplace(std::make_pair(key.first,"clips_"+name),&key);
        }
        if(PiratePrologue::Review())
            WriteRuntimeDiagnostic("actionlab",("loaded tracks="+std::to_string(edits.tracks.size())).c_str());
    }
};
inline const Snapshot& Data(){static const Snapshot data;return data;}
inline void Layer(CubeRigPose& p,const std::string& action,float phase){
    const int actor=g_actionLabSource.actor;
    if(actor<0 || p.nativeFrames)return;
    if(const auto* track=Data().edits.Find(actor,action)){
        ActionProfile::Apply(p,*track,phase);
        if(PiratePrologue::Review()){
            static thread_local std::set<Profile::Key> reported;
            if(reported.emplace(actor,action).second)
                WriteRuntimeDiagnostic("actionlab",("applied actor="+std::to_string(actor)+" action="+action).c_str());
        }
    }
}
inline float Cycle(float phase){ return phase-std::floor(phase); }
inline void Raw(const CubeRigClip& clip,float time,CubeRigPose& p){
    const auto& source=Data().source;
    auto row=source.find({g_actionLabSource.actor,clip.name});
    if(row==source.end() || clip.duration<=0.f)return;
    if(!p.nativeFrames)FitDisplaySocket(p,row->second->second);
    const float t=std::max(time,0.f);
    Layer(p,row->second->second,(clip.looping?std::fmod(t,clip.duration):t)/clip.duration);
}
struct Actor {
    const ActionLabSource previous=g_actionLabSource;
    explicit Actor(int id){
        g_actionLabSource={};
        if(id<0 || id>=5 || !PiratePrologue::Active() || !Data().enabled)return;
        g_actionLabSource.actor=id;
        if(!Data().source.empty())g_actionLabSource.edit=Raw;
    }
    ~Actor(){g_actionLabSource=previous;}
    Actor(const Actor&)=delete;
    Actor& operator=(const Actor&)=delete;
};
inline bool Enabled(){return g_actionLabSource.actor>=0;}
inline void Hit(CubeRigPose& p,float remaining,float duration){
    Layer(p,"live/hit",1.f-remaining/std::max(.001f,duration));
}
inline void Strike(CubeRigPose& p,int variant,float phase){
    static const std::string actions[]={"live/cut1","live/cut2","live/cut3"};
    Layer(p,actions[std::clamp(variant,0,2)],phase);
}
inline void Travel(CubeRigPose& p,bool moving,bool armed,float clock,float phase,float speed,float lateral,float forward){
    if(!moving){
        Layer(p,armed?"live/armed_idle":"live/idle",Cycle(clock*.5f));
        return;
    }
    // All edits are evaluated against the same solved pose. Keep the
    // unedited share for missing tracks, including partial user profiles.
    if(p.nativeFrames || g_actionLabSource.actor<0)return;
    const float move=SmoothStep01(Clamp01((speed-.13f)/.79f));
    const float run=SmoothStep01(Clamp01((speed-1.65f)/1.7f));
    const float norm=lateral*lateral+forward*forward;
    const float side=norm>.0001f?lateral*lateral/norm:0.f;
    const float along=move*(1.f-side);
    const float t=Cycle(phase);
    const CubeRigPose basis=p;
    float used=0.f;
    auto mix=[&](const char* name,float weight,float at,bool walking){
        if(weight<=0.f || !Data().edits.Find(g_actionLabSource.actor,name))return;
        CubeRigPose sample=basis;
        Layer(sample,name,at);
        // The carried version owns the right arm. Do not add the free
        // running arm's elbow flexion to that chain a second time.
        if(armed && walking)
            for(int j=11;j<=14;j++)sample.rotations[j]=basis.rotations[j];
        used+=weight;
        p=weight==used?sample:BlendCubeRigPose(p,sample,weight/used);
    };
    mix(armed?"live/armed_idle":"live/idle",1.f-move,Cycle(clock*.5f),false);
    mix(lateral<0.f?"live/strafe_l":"live/strafe_r",move*side,t,true);
    if(forward<0.f)mix("live/back",along,t,true);
    else{
        mix("live/walk",along*(1.f-run),t,true);
        mix("live/run",along*run,t,true);
    }
    if(used>0.f&&used<1.f)p=BlendCubeRigPose(basis,p,used);
}
inline void UnitTravel(CubeRigPose& p,const FootUnit& unit,bool armed,float clock){
    const auto& g=unit.gullhookGait;
    if(g.tracked)
        Travel(p,g.speed>.13f,armed,clock,g.phase,g.speed,g.lateral,g.forward);
    else
        Travel(p,unit.moving,armed,clock,unit.moveAnim/XM_2PI,1.43f,0.f,1.f);
}
}
