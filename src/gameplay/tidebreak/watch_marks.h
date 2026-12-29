#pragma once
// One small heading-up rose for bearings outside the camera. A short stroke
// beside the rail represents an actual mount, never a simulated fleet reload.
inline bool Inspecting(){return duel.keys[InStory()?'U':VK_TAB];}
inline float AlarmAge(const Wave& wave){
    float left=warning+1.f;
    if(wave.live)for(int j=0;j<wave.size;++j){
        const auto& s=wave.shots[j];
        if(!s.done && s.age<s.duration)left=std::min(left,s.duration-s.age);
    }
    return left<=warning?1.f-Clamp(left/warning):-1.f;
}
inline void Bearings(ImDrawList& pen){
    const auto& d=duel;
    const float sc=std::clamp(H()/915.f,.83f,1.9f);
    const auto line=[&](Point a,Point b,Ink color,float alpha,float weight){
        pen.AddLine(a,b,Rgba(Depth,alpha*.72f),(weight+2.3f)*sc);
        pen.AddLine(a,b,Rgba(color,alpha),weight*sc);
    };
    const Point center{W()*.50f,H()*.852f};
    const float rad=25.f*sc;
    const float hand=d.guard.cover>0?d.guard.cover/Shelter::span:1-Clamp(d.guard.wait/Shelter::cycle);
    const float show=Warning()||d.guard.cover>0?1.f:.81f;
    const auto rose=[&](float a,float h){return Point{center.x+std::sin(a)*rad*h,center.y-std::cos(a)*rad*h};};
    for(int i=0;i<48;++i){
        const float u=float(i)/48;
        if(i%12==0)continue;
        const auto stroke=d.guard.cover>0?Foam:Gold;
        line(rose(u*XM_2PI,1),rose((u+1.f/48.f)*XM_2PI,1),u<hand?stroke:Mist,
            show*(u<hand?.70f:.29f),d.guard.cover>0?2.65f:1.f);
    }
    const float steer=d.turn*.42f;
    const auto bow=rose(steer,.58f);
    for(float side:{-1.f,1.f}){
        auto tail=rose(steer+side*2.58f,.53f);
        line(bow,tail,Pearl,.94f,1.55f);line(tail,center,Gold,.86f,1.15f);
    }
    for(int b=0;b<2;++b){
        const float sign=b?1.f:-1.f;
        const auto& bank=d.mounts[0][b];
        const int n=bank.used;
        const float step=std::min(23.f,105.f/std::max(1,n));
        for(int i=0;i<n;++i){
            const float x=sign*(42.f+i*step);
            const float ready=1.f-Clamp(bank.port[i].wait/Coast::Shape(0).interval);
            const Point a{center.x+x*sc,center.y+std::abs(x)*.053f*sc};
            const Point end{sign*(step-2.2f)*sc,(step-2.2f)*.053f*sc};
            line(a,{a.x+end.x,a.y+end.y},Mist,.32f,1.55f);
            if(ready>.01f)line(a,{a.x+end.x*ready,a.y+end.y*ready},
               ready>=1.f?Gold:Pearl,b==Bank()&&Bearing()?.97f:.51f,ready>=1.f?2.5f:1.5f);
        }
    }
    const Ink flare{1.f,.38f,.16f,1};
    for(int i=0;i<Vessels();++i){
        const auto& e=g_game.enemyShips[i];
        if(!Coast::Alive(i+1))continue;
        const bool locked=d.target==i;
        const bool contact=d.crossingShip==i+1;
        const float danger=std::max(AlarmAge(d.waves[playerSlots+i]),contact?1.f-Clamp(d.collisionIn/2.15f):-1.f);
        const float yaw=WrapAngle(Yaw(Mine(),e.worldPosition)-g_game.shipYaw);
        const Ink color=danger>=0?Mix(Rust,flare,.61f+.37f*danger):locked?Gold:Pearl;
        const auto p=rose(yaw,1.02f);
        const float alpha=locked || danger>=0?1.f:.70f;
        for(float sign:{-1.f,1.f}){
            auto wing=rose(yaw+.20f*sign,1.33f);
            line(p,wing,color,alpha,2.f);
            if(locked)line(wing,rose(yaw,1.58f),color,alpha,1.5f);
        }
        if(danger>=0){
            if(contact){
                const auto a=rose(yaw,2.f);
                line(a,rose(yaw,2.28f),flare,1.f,2.8f);
            }
            float span=.76f*(1-danger)+.035f;
            for(int j=-9;j<9;++j)
                line(rose(yaw+j*span/9.f,1.78f),rose(yaw+(j+1)*span/9.f,1.78f),color,.96f,2.3f);
        }
        // A warning is tied to its own attacker. A turn of the camera cannot
        // move the danger onto the other patrol or steal the player's lock.
        const float h=Coast::Shape(i+1).length;
        Vec world=NavalTransformPoint({0,h*1.63f,0},NavalEnemyWorldMatrix(e));
        Point at;
        const bool visible=OnScreen(world,at)&&at.x>W()*.059f&&at.x<W()*.941f&&at.y>H()*.075f&&at.y<H()*.77f;
        const float life=std::max(locked?d.focusCue:0.f,d.wake[i+1]);
        if(visible && i==d.sighted){
            for(float side:{-1.f,1.f}){
                Point tip{at.x+side*31*sc,at.y};
                for(float tilt:{-1.f,1.f})line(tip,{tip.x+side*7*sc,at.y+tilt*7*sc},Gold,1.f,2.1f);
            }
        }
        if(visible && (life>0||danger>=0||d.view==1||d.orbit||d.aimPulse>0)){
            float opacity=danger>=0||d.view==1||d.orbit?1.f:Ease(std::max(life,d.aimPulse)/.34f);
            const float width=(h>5?69.f:51.f)*sc;
            const float fraction=Clamp(float(e.hull)/std::max(1,e.maxHull));
            const float old=std::max(fraction,Clamp(d.lost[i+1]/std::max(1,e.maxHull)));
            const auto cap=[&](float x){return Point{at.x+(x-.5f)*width,at.y};};
            line(cap(0),cap(1),Depth,opacity*.79f,3.1f);
            if(old>fraction)line(cap(fraction),cap(old),Rust,opacity,2.f);
            line(cap(0),cap(fraction),color,opacity,2.26f);
            if(locked||danger>=0){
                for(float sign:{-1.f,1.f})line({at.x+sign*sc*5,at.y+5*sc},{at.x,at.y+9*sc},color,opacity,1.44f);
            }
        }else if(!visible && (danger>=0 || (locked&&d.focusCue>.15f))){
            const float offset=WrapAngle(Yaw(d.eye,e.worldPosition)-d.cameraYaw-d.look);
            const float sign=offset>0?1.f:-1.f;
            const float x=W()*.5f+sign*W()*.447f,y=H()*(.47f-.14f*std::cos(offset));
            for(float edge:{-1.f,1.f}){
                line({x-sign*9*sc,y+edge*11*sc},{x,y},color,alpha,2.55f);
                if(danger>=0)line({x-sign*16*sc,y+edge*8*sc},{x-sign*10*sc,y},color,alpha,1.5f);
            }
        }
    }
}
