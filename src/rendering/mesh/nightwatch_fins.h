#pragma once
// Included inside Nightwatch. All dynamic state advances on the simulation
// clock. Lighting, reflections and secondary passes only sample it.
namespace Gesture {
struct Spring {
    float at=0,velocity=0;
    void Follow(float input,float omega,float dt,float damping=.78f){
        const float x=at-input;
        const float w=omega*std::sqrt(1.f-damping*damping);
        const float damp=damping*omega,fade=std::exp(-damp*dt);
        const float c=std::cos(w*dt),s=std::sin(w*dt)/w;
        at=input+fade*(x*c+(velocity+damp*x)*s);
        velocity=fade*(velocity*c-(velocity*damp+omega*omega*x)*s);
    }
};
// In a reversal the tip retains the old heading until the new impulse
// reaches it. No heading subtraction here; signed steering cannot wrap.
struct Spine {
    Spring eye,neck,shoulder,ribs,hips,tip;
    void Step(float target,float dt){
        for(float step=std::min(.12f,dt);step>0.f;){
            const float h=std::min(step,1.f/90.f);
            eye.Follow(std::clamp(target,-1.f,1.f),32.f,h,.83f);
            neck.Follow(eye.at,24.7f,h,.84f);
            shoulder.Follow(neck.at,18.84f,h);
            ribs.Follow(shoulder.at,14.91f,h,.739f);
            hips.Follow(ribs.at,11.85f,h,.733f);
            tip.Follow(hips.at,9.53f,h,.69f);
            step-=h;
        }
    }
};
}
struct FlightPulse {
    float phase=0,drive=0,bank=0,release=0;
    float cycle=1.113f,clock=0,work=1.f,load=0,lean=0,brake=0;
    Gesture::Spine twist;
    Gesture::Spring inertia,loaded;
    void Advance(float dt,float speed,float steering,float pitch,float roll){
        twist.Step(steering,dt);
        inertia.Follow(roll,8.82f,dt,.676f);
        loaded.Follow(roll,17.7f,dt,.861f);
        clock+=dt;
        const float launch=std::clamp((3.36f-clock)/2.21f,0.f,1.f);
        const float spread=std::min(1.f,std::abs(twist.eye.at-twist.ribs.at));
        const float effort=std::clamp(-pitch*1.33f+.72f*spread+std::abs(roll)*.53f,0.f,1.f);
        const float glide=.5f+.5f*std::sin(clock*1.186f+.247f);
        load+=(effort-load)*(1.f-std::exp(-4.52f*dt));
        const float fold=(1.f-launch)*speed*glide*(1.f-.83f*load);
        const float target=std::clamp(.812f+.257f*launch+.249f*load-.258f*fold,.554f,1.11f);
        work+=(target-work)*(1.f-std::exp(-3.7f*dt));
        lean=std::clamp(inertia.at-loaded.at,-.42f,.42f);
        brake=std::clamp(.5f*(twist.eye.at-twist.shoulder.at)+.131f*twist.eye.at,-.56f,.56f);
        const float rate=2.776f+.346f*speed+.694f*launch+.618f*load-.527f*fold;
        cycle=std::remainder(cycle+rate*dt,XM_2PI);
    }
};
inline void ArticulateFins(std::array<Motor,SkyMotorCount>& motors,
    const FlightPulse& pulse,const XMFLOAT4X4* world,const XMFLOAT3* bind,const XMMATRIX& local){
    const float phase=pulse.phase,drive=pulse.drive,free=1.f-pulse.release;
    const float bank=std::clamp(pulse.loaded.at,-.64f,.64f);
    auto around=[](XMVECTOR pivot,XMMATRIX r) {
        return XMMatrixTranslationFromVector(-pivot)*r*XMMatrixTranslationFromVector(pivot);
    };
    // Measured cap stations on the four expanded rest surfaces. Transport
    // each segment separately; rotation and translation share the same
    // joint. The wing never grows or shrinks during recovery.
    static constexpr XMFLOAT3 rest[4][5]={
        {{-0.029000f,0.038000f,0.026000f},{-0.167500f,0.084000f,0.115000f},{-0.306000f,0.091000f,0.126000f},{-0.444500f,0.101000f,0.028000f},{-0.583000f,0.093000f,-0.154000f}},
        {{0.029000f,0.038000f,0.026000f},{0.167500f,0.084000f,0.115000f},{0.306000f,0.091000f,0.126000f},{0.444500f,0.101000f,0.028000f},{0.583000f,0.093000f,-0.154000f}},
        {{-0.061000f,-0.093000f,0.018000f},{-0.146000f,-0.139000f,-0.025000f},{-0.231000f,-0.142000f,-0.056000f},{-0.316000f,-0.155000f,-0.113000f},{-0.401000f,-0.164000f,-0.251000f}},
        {{0.061000f,-0.093000f,0.018000f},{0.146000f,-0.139000f,-0.025000f},{0.231000f,-0.142000f,-0.056000f},{0.316000f,-0.155000f,-0.113000f},{0.401000f,-0.164000f,-0.251000f}}
    };
    for(unsigned fan=0;fan<4;fan++){
        const float sign=(fan&1)?1.f:-1.f;
        const bool high=fan<2;
        const float thrust=pulse.work*(.68f+.32f*free);
        const float steer=sign*(.318f*bank-.367f*pulse.lean+.361f*pulse.brake);
        const auto root=XMLoadFloat3(&rest[fan][0]);
        auto tip=root;
        auto base=root;
        for(unsigned section=0;section<5;section++){
            const float t=.25f*section;
            const float tw=t*t;
            const float wave=pulse.cycle-.566f*t-.685f*tw-(high?.01f:.609f)
                -sign*.132f*pulse.twist.shoulder.at;
            // Downstroke accelerates through the horizon; the return is
            // longer, with flex at the wrist and a feathered trailing edge.
            const float angle=wave-.231f*std::sin(wave);
            const float stroke=std::sin(angle);
            const float recover=std::max(0.f,std::cos(angle+.19f));
            const float close=recover*recover;
            const float bend=(high?.097f:-.063f)+(high?.727f:.457f)*thrust*
                ((.89f+.23f*t)*stroke-.269f*tw*recover)+steer*(.43f+.43f*t);
            const float sweep=(high?-.027f:.018f)+(.064f+.078f*drive)*t+
                (.168f+.349f*tw)*close*thrust+.19f*t*std::max(0.f,sign*pulse.twist.shoulder.at);
            const float lift=(high?.043f:-.042f)-(.122f+.167f*t)*std::cos(angle-.21f)*thrust;
            const float camber=(.176f+.187f*t)*(-std::cos(angle-.44f)+.29f*stroke)*thrust;
            const auto r=XMMatrixRotationX(lift)*XMMatrixRotationZ(sign*bend)*XMMatrixRotationY(sign*sweep);
            const auto spar=XMLoadFloat3(&rest[fan][section]);
            if(section)tip+=XMVector3TransformNormal(spar-base,r);
            base=spar;
            const float yaw=-.097f*pulse.twist.shoulder.at+.127f*pulse.twist.neck.at;
            const auto frame=XMMatrixTranslationFromVector(tip)*around(root,
                XMMatrixRotationRollPitchYaw(.019f*stroke,yaw,.23f*pulse.lean));
            const auto origin=XMMatrixTranslationFromVector(-base);
            motors[10+fan*5+section].Set(origin*r*frame);
            motors[60+fan*5+section].Set(origin*XMMatrixRotationX(camber)*r*frame);
        }
    }
    const auto bodyFrom=[&](int id){
        return XMMatrixTranslationFromVector(-XMLoadFloat3(bind+id))*XMLoadFloat4x4(world+id)*local;
    };
    // A soft joint extending beyond the last physical segment. Both lobes
    // share the hinge, but cut the air with opposite changes in their twist.
    const auto peduncle=XMVectorSet(0,.052f,-.545f,1);
    const float beat=phase-6.21f-.31f*drive;
    const auto tail=around(peduncle,XMMatrixRotationRollPitchYaw(
        .23f*std::cos(beat)*free,(.35f*std::sin(beat)-.17f*bank)*free,
        (.128f*std::sin(beat-.9f)-.21f*bank)*free))*bodyFrom(6);
    motors[30].Set(tail);
    for(unsigned i=0;i<2;i++){
        const float side=i==0?1.f:-1.f;
        const auto fork=XMMatrixRotationRollPitchYaw(.125f*std::cos(beat-.83f)*free,
            .165f*std::sin(beat-.88f)*free,side*(.11f+.13f*std::cos(beat-1.37f)*free));
        motors[31+i].Set(around(XMVectorSet(0,.056f,-.567f,1),fork)*tail);
    }
    // The base of the neck bends into the head pose. Pin both ends during
    // a bite, retaining the authored head transform and camera sockets.
    const auto head=bodyFrom(1);
    const auto throat=XMVectorSet(0,-.016f,.136f,1);
    const auto neck=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionIdentity(),
        XMQuaternionNormalize(XMQuaternionRotationMatrix(head)),.40f));
    auto flex=around(throat,XMMatrixRotationRollPitchYaw(.042f*std::cos(phase+.93f)*free,
        (.038f*std::sin(phase+1.06f)+.138f*pulse.twist.neck.at-.068f*pulse.twist.ribs.at)*free,.014f*std::sin(phase)*free)*neck);
    flex.r[3]+=(XMVector3TransformCoord(throat,head)-throat)*.43f;
    motors[33].Set(flex);
}
