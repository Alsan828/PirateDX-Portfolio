#pragma once
// Input and timing for the playable encounters, measured in simulation seconds.
// No timers run in the renderer, while paused or during a chapter change.
namespace Tidebreak {
struct Shelter {
    static constexpr float span=1.22f, quick=.46f, cycle=3.65f;
    float cover=0, wait=0, response=0;
    int saved=0;
    bool clean=false;
    bool Start(){
        if(wait>0)return false;
        cover=span;wait=cycle;saved=0;response=0;clean=false;
        return true;
    }
    void Step(float dt){
        for(float* f:{&cover,&wait,&response})*f=std::max(0.f,*f-dt);
    }
    int Absorb(int amount){
        if(cover<=0 || amount<=1)return amount;
        const bool instant=cover>=span-quick;
        const int loss=std::max(1,int(amount*(instant?.20f:.48f)+.5f));
        saved+=amount-loss;clean|=instant;response=.98f;
        return loss;
    }
};
struct SailingOrder {
    float pressed=-1,origin=0,show=0;
    int key=0;
    void Start(int k,float sail){
        key=k;pressed=0;origin=sail;
    }
    void Step(float dt){
        if(key)pressed+=dt;
        show=std::max(0.f,show-dt);
    }
    void Release(int k,float& sail){
        if(k!=key)return;
        if(pressed<.17f){
            sail=k=='W'?(origin<.45f?.50f:1.f):(origin>.55f?.50f:0.f);
        }
        show=1.45f;key=0;
    }
};
struct Framing {
    float shoulder=0,lift=0,aim=0,lean=0,sea=0,crest=0,zoom=1,span=0,aspect=1.78f;
    float chartX=0,chartZ=0;
    bool ready=false;
};
struct Flinch {
    float last=-50,delay=0,cooldown=0;
    bool Touch(float now){
        const bool open=now-last<=2.15f && cooldown<=0;
        last=now;
        if(open){delay=1.68f;cooldown=5.6f;}
        return open;
    }
    void Step(float dt){
        cooldown=std::max(0.f,cooldown-dt);
        delay=std::max(0.f,delay-dt);
    }
};
// Half sail carries enough way for the rudder while unloading the turn.
// With no way there is no yaw until the boat starts moving again.
inline float RudderRate(float speed,float rudder,float cloth){
    const float v=std::abs(speed);
    const float way=std::clamp(v/3.35f,0.f,1.f);
    const float load=std::clamp((cloth-.5f)*2.f,0.f,1.f);
    return rudder*way*(.63f-.177f*load)/(1.f+.041f*std::max(0.f,v-5.f));
}
} // namespace Tidebreak
