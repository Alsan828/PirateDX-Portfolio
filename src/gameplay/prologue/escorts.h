#pragma once
// Stage seven has released Tidebreak's helm session. Sample the same sea
// under the new hull here so deck occupants, aim and rendering agree.
inline void FloatFlagship(float dt){
    const auto& flagship=g_game.enemyShips[0];
    if(!flagship.active || NavalEnemyFullySubmerged(flagship))return;
    auto& motion=run.flagshipMotion;
    const auto f=ShipForward(flagship.yaw),r=ShipRight(flagship.yaw);
    const auto c=flagship.worldPosition;
    auto sample=[&](float x,float z){
        return ShipPhysicsWaveHeightAt(c.x+x*r.x+z*f.x,c.z+x*r.z+z*f.z,g_game.timeSeconds);
    };
    float port=0,star=0,fore=0,aft=0;
    for(int j=-1;j<=1;j++){
        const float a=sample(-2.62f,7.3f*j),b=sample(2.62f,7.3f*j);
        port+=a;star+=b;
        if(j<0)aft=(a+b)*.5f;
        if(j>0)fore=(a+b)*.5f;
    }
    const float sideWind=r.x*g_game.windDirection.x+r.z*g_game.windDirection.y;
    const float pitch=std::clamp(std::atan2(aft-fore,14.6f),-.21f,.21f);
    const float heel=std::clamp(std::atan2(star-port,15.72f)-.046f*sideWind,-.29f,.29f);
    const float gain=run.surfaceReady?1.f-std::exp(-2.4f*dt):1.f;
    motion.pitch+=(pitch-motion.pitch)*gain;
    motion.roll+=(heel-motion.roll)*gain;
    motion.bob+=((port+star)/6.f-motion.bob)*(run.surfaceReady?1.f-std::exp(-3.2f*dt):1.f);
    run.surfaceReady=true;
    if(Review() && Elapsed()>=run.reportMotionAt && !IsShipBattleEnemySinking(flagship)){
        run.reportMotionAt=Elapsed()+.5f;
        char msg[132]{};
        std::snprintf(msg,sizeof msg,"age=%.2f height=%.3f pitch=%.4f roll=%.4f crosswind=%.3f",
            Elapsed(),motion.bob,motion.pitch,motion.roll,sideWind);
        WriteRuntimeDiagnostic("whitecap_float",msg);
    }
}

// The flagship owns the objective. Its light screen shares the prologue
// clock but never takes a target slot from a regular boarding encounter.
inline void TickEscorts(float dt){
    namespace B=Sea::Beam;
    const float age=Crest();
    const auto centre=run.sinking;
    const float forward=std::atan2(centre.x-Sea::Model::root.x,centre.z-Sea::Model::root.z);
    const auto wind=g_game.windDirection;
    auto add=[](XMFLOAT3 a,XMFLOAT3 b,float d){return XMFLOAT3{a.x+b.x*d,a.y,a.z+b.z*d};};
    auto water=[](XMFLOAT3 a){return ShipPhysicsWaveHeightAt(a.x,a.z,g_game.timeSeconds);};
    for(int j=0;j<4;j++){
        auto& boat=run.cutters[j];
        auto& pos=boat.position;
        const float side=(j&1)?1.f:-1.f;
        const bool inner=j<2;
        const bool born=boat.scale==0;
        if(born){
            boat.scale=(inner?.87f:1.02f)*kFixedShipAssetScale;
            boat.angle=forward+side*(inner?1.76f:2.24f);
            boat.radius=inner?22.2f+j*.95f:46.f+(j-2)*4.f;
            boat.turn=side*(inner?.035f:.016f);
            pos=add(centre,ShipForward(boat.angle),boat.radius);
            boat.yaw=boat.angle+side*XM_PIDIV2;
        }
        if(boat.caught<0 && B::phase==B::Phase::Firing && B::pathValid && boat.seen!=B::releaseId){
            // Resolve the finite segment, not its infinite continuation.
            // A high miss over a mast cannot generate a surface disturbance.
            const auto a=B::muzzle,b=B::path.point;
            const float dx=b.x-a.x,dz=b.z-a.z;
            const float t=std::clamp(((pos.x-a.x)*dx+(pos.z-a.z)*dz)/std::max(.001f,dx*dx+dz*dz),0.f,1.f);
            const XMFLOAT3 contact={a.x+dx*t,a.y+(b.y-a.y)*t,a.z+dz*t};
            const float horizontal=Length2D(pos,contact);
            const float height=std::max(0.f,std::abs(contact.y-pos.y)-4.5f);
            const float distance=std::sqrt(horizontal*horizontal+height*height);
            const float reach=6.2f+B::shotCharge*(inner?15.8f:13.5f);
            if(distance<reach && height<reach*.72f){
                boat.seen=B::releaseId;
                boat.caught=age+.024f*distance;
                boat.strength=1.f-.56f*distance/reach;
                const float angle=horizontal>.01f?std::atan2(pos.x-contact.x,pos.z-contact.z):forward+side*XM_PIDIV2;
                boat.drift=ShipForward(angle);
                boat.fall=std::sin(angle-boat.yaw)>0?-1.f:1.f;
                boat.foam=pos;
                if(Review()){
                    char msg[140]{};
                    std::snprintf(msg,sizeof msg,"boat=%d release=%llu age=%.2f distance=%.2f impulse=%.2f",j,B::releaseId,age,distance,boat.strength);
                    WriteRuntimeDiagnostic("whitecap_capsize",msg);
                }
            }else if(distance<44.f && boat.scare<0)boat.scare=age;
        }
        if(boat.caught>=0 && age>=boat.caught){
            const float elapsed=age-boat.caught;
            if(elapsed>7.f)continue;
            pos=add(pos,boat.drift,dt*(1.3f+10.f*boat.strength*std::exp(-elapsed*1.7f)));
            boat.yaw+=boat.fall*dt*.92f*std::exp(-elapsed);
            continue;
        }
        boat.angle+=boat.turn*dt;
        const float r=boat.radius+1.4f*std::sin(age*.34f+j);
        const auto slot=add(centre,ShipForward(boat.angle),r);
        const float away=std::atan2(pos.x-centre.x,pos.z-centre.z);
        const bool flee=story.hullGoneAt>=0.f || boat.scare>=0.f;
        const float course=flee?away+side*.43f:std::atan2(slot.x-pos.x,slot.z-pos.z);
        const float steer=WrapAngle(course-boat.yaw);
        boat.yaw=WrapAngle(boat.yaw+std::clamp(steer,-.62f,.62f)*dt);
        const auto f=ShipForward(boat.yaw),right=ShipRight(boat.yaw);
        const float speed=flee?3.86f:std::clamp(Length2D(pos,slot)*.61f,.64f,3.25f);
        pos=add(pos,f,dt*speed);
        pos=add(pos,{wind.x,0,wind.y},dt*.16f);
        const float front=water(add(pos,f,3.1f)),back=water(add(pos,f,-3.1f));
        const float port=water(add(pos,right,-1.1f)),starboard=water(add(pos,right,1.1f));
        const float rate=born?1.f:1.f-std::exp(-5.f*dt);
        pos.y+=((port+starboard+front+back)*.18f+.28f*water(pos)+.17f-pos.y)*rate;
        boat.pitch+=(std::clamp(std::atan2(back-front,6.2f),-.36f,.36f)-boat.pitch)*rate;
        const float heel=(right.x*wind.x+right.z*wind.y)*.091f;
        const float surge=boat.scare<0.f?0.f:side*.42f*std::sin((age-boat.scare)*4.3f)*std::exp(boat.scare-age);
        boat.heel+=(std::clamp(std::atan2(starboard-port,2.2f)-heel+surge,-.64f,.64f)-boat.heel)*rate;
        if(Review() && (born || (flee && !boat.retreat))){
            char msg[128]{};
            std::snprintf(msg,sizeof msg,"boat=%d flee=%d pos=(%.1f,%.1f) scale=%.3f",j,int(flee),pos.x,pos.z,boat.scale);
            WriteRuntimeDiagnostic("whitecap_escort",msg);
        }
        boat.retreat=flee;
    }
}
