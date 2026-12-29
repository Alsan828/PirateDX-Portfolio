#pragma once
// Inside PiratePrologue. Sample after collision, deck carriage and combat
// updates. Draw calls (including reflections) must not spend the step twice.
inline void MeasureUnitTravel(FootUnit::GullhookGait& g,const XMFLOAT3& at,
                              float yaw,int frame,bool walking,float dt) {
    if(dt<=0.f)return;
    const float dx=at.x-g.at.x,dz=at.z-g.at.z;
    const float d=std::sqrt(dx*dx+dz*dz);
    if(!g.tracked || frame!=g.frame || dt>.30f || d>8.f*dt+.075f){
        g={};g.at=at;g.yaw=yaw;g.frame=frame;g.tracked=true;
        return;
    }
    const float angle=std::remainder(yaw-g.yaw,XM_2PI);
    const float follow=1.f-std::exp(-20.f*dt);
    g.turn+=(std::clamp(angle/dt,-5.f,5.f)-g.turn)*follow;
    const bool step=walking && d>.01f*dt;
    const float speed=step?std::min(6.8f,d/dt):0.f;
    g.speed+=(speed-g.speed)*follow;
    if(step){
        g.phase=VoyageMotion::Cycle(g.phase+d/VoyageMotion::Stride(g.speed));
        const float c=std::cos(yaw),s=std::sin(yaw);
        const float a=std::cos(angle),b=std::sin(angle);
        const float side=g.lateral*a-g.forward*b,front=g.lateral*b+g.forward*a;
        const float mix=g.moving?follow:1.f;
        g.lateral=side+mix*((dx*c-dz*s)/d-side);
        g.forward=front+mix*((dx*s+dz*c)/d-front);
        g.grade+=mix*(std::clamp((at.y-g.at.y)/d,-.26f,.26f)-g.grade);
    }else{
        g.grade*=1.f-follow;
        if(g.speed<.012f)g.speed=0.f;
    }
    g.moving=step;
    g.at=at;g.yaw=yaw;
}
inline void CaptureUnitTravel(float dt){
    for(auto& u:g_game.footUnits){
        if(u.team!=UnitTeam::Enemy)continue;
        auto& g=u.gullhookGait;
        if(!u.alive){g={};continue;}
        const bool deck=u.navalFrameShip>=0;
        const auto& at=deck?u.navalDeckLocal:u.position;
        const bool walking=u.moving && u.staggerTimer<=0.f &&
            !(u.specialState>=10 && u.specialState<=12);
        if(!walking)g.approach=0.f;
        MeasureUnitTravel(g,at,deck?u.navalDeckYaw:u.yaw,u.navalFrameShip,walking,dt);
    }
}
