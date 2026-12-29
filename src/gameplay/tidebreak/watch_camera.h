#pragma once
// Included in the Tidebreak runtime. Integrate orientation once per game tick,
// including while a lock changes, independent of reflection and other passes.
inline void FitFleet(float aspect,float pitch,float dt,bool cut);
inline void FollowDeck(float dt){
    auto& d=duel;auto& m=d.frame;
    const float heading=g_game.shipYaw;
    const float bearing=Yaw(Mine(),Theirs());
    const float across=std::clamp(2.55f*std::sin(bearing-heading),-1.f,1.f);
    const float angle=FollowYaw(across);
    const float dock=d.orbit && d.view!=1?1.f:0.f;
    const bool cut=!m.ready||d.prime;
    const float delta=WrapAngle(angle-d.cameraYaw);
    const float angularLimit=(d.view==3?5.2f:4.65f)*dt;
    d.cameraYaw=cut?angle:WrapAngle(d.cameraYaw+std::clamp(delta*Blend(8.5f,dt),-angularLimit,angularLimit));
    if(d.view==1){
        FitFleet(std::max(.5f,m.aspect),1.13f,dt,cut);
    }
    m.shoulder+=(across-m.shoulder)*(cut?1.f:Blend(6.7f,dt));
    m.aim+=(dock-m.aim)*Blend(7.4f,dt);
    m.zoom+=(d.zoom-m.zoom)*Blend(9.f,dt);
    m.lean+=(-d.turn*.078f*Clamp01(std::abs(g_game.shipSpeed)/5.8f)-m.lean)*Blend(2.85f,dt);
    const float level=ShipPhysicsWaveHeightAt(Mine().x,Mine().z,g_game.timeSeconds);
    m.sea+=(level-m.sea)*(cut?1.f:Blend(2.1f,dt));
    // Look across the intervening water, not just the wave at the eye.
    // Smooth the extra clearance separately so the horizon rides long
    // swells without bobbing at the frequency of foam and short ripples.
    if(d.view==0){
        const auto ray=Sub3D(Theirs(),Mine());
        float obstruction=0;
        const float end=ShipPhysicsWaveHeightAt(Theirs().x,Theirs().z,g_game.timeSeconds);
        for(int n=1;n<5;++n){
            const float u=.17f*n;
            const Vec sample=Plus(Mine(),ray,u);
            const float wave=ShipPhysicsWaveHeightAt(sample.x,sample.z,g_game.timeSeconds);
            obstruction=std::max(obstruction,wave-(m.sea+(end-m.sea)*u));
        }
        const float want=std::clamp(.96f*obstruction-.61f,0.f,3.25f);
        m.crest+=(want-m.crest)*(cut?1.f:Blend(want>m.crest?3.7f:1.32f,dt));
    }
    m.ready=true;d.prime=false;
    // Horizontal focus assist while actively looking around. Honour the
    // previous presented eye, including the shoulder offset. Hysteresis
    // avoids alternating lock at the edge of the acquisition cone.
    int next=-1;
    if(Exchange() && d.observed && d.orbit && d.view!=1 && std::abs(d.look)>.50f && std::abs(m.lift)<.215f){
        const int other=1-d.target;
        if(Coast::Alive(other+1)){
            const float optical=WrapAngle(d.cameraYaw+d.look);
            const float error=std::abs(WrapAngle(Yaw(d.eye,g_game.enemyShips[other].worldPosition)-optical));
            const float locked=std::abs(WrapAngle(Yaw(d.eye,Theirs())-optical));
            if(error<(d.sighted==other?.31f:.22f) && error+.115f<locked)next=other;
        }
    }
    if(d.sighted!=next && next>=0)Log("look_offer");
    d.sighted=next;
}
inline void FitFleet(float aspect,float pitch,float dt,bool cut){
    // Center on the spread of the whole fleet instead of the selected ship.
    // The slow pan survives a sinking. The fit includes decks and rigging at
    // different heights, using perspective depth at each extremity.
    auto& m=duel.frame;
    const auto f=ShipForward(duel.cameraYaw),r=ShipRight(duel.cameraYaw);
    float loX=0,hiX=0,loZ=0,hiZ=0;
    for(int id=1;id<=Vessels();++id){
        if(!Coast::Alive(id))continue;
        Vec v=Sub3D(Coast::Pos(id),Mine());
        const float x=Dot2D(r,v),z=Dot2D(f,v);
        loX=std::min(x,loX);hiX=std::max(x,hiX);
        loZ=std::min(z,loZ);hiZ=std::max(z,hiZ);
    }
    const float pan=cut?1.f:Blend(3.25f,dt);
    m.chartX+=((hiX+loX)*.415f-m.chartX)*pan;
    m.chartZ+=((hiZ+loZ)*.465f+Coast::Shape(0).length*.13f-m.chartZ)*pan;
    const float sn=std::sin(pitch),cs=std::cos(pitch);
    float need=30.f;
    for(int id=0;id<=Vessels();++id){
        if(!Coast::Alive(id))continue;
        const auto& hull=Coast::Shape(id);
        const Vec v=Sub3D(Coast::Pos(id),Mine());
        const float x=Dot2D(r,v)-m.chartX,z=Dot2D(f,v)-m.chartZ;
        const float delta=Coast::Heading(id)-duel.cameraYaw;
        const float across=std::abs(std::sin(delta)),along=std::abs(std::cos(delta));
        const auto fit=[&](float y,float length,float width){
            const float side=std::abs(x)+across*length+along*width;
            const float ext=along*length+across*width;
            for(float depth:{z-ext,z+ext}){
                const float up=sn*depth+cs*y;
                // FOV 62 degrees. Keep 6% clear on the sides, 7% above
                // and reserve the lower strip for the helm.
                const float distance=std::max(side/(.525f*aspect),up>0?up/.512f:-up/.365f);
                need=std::max(need,(distance-depth*cs+sn*y)*sn);
            }
        };
        fit(-1.15f,hull.length*1.09f,hull.width*1.16f);
        fit(hull.length*1.72f,hull.length*.82f,hull.width*1.40f);
    }
    // Widen quickly as a new ship comes abreast, ease in slowly after a loss.
    m.span+=(need-m.span)*(cut?1.f:Blend(need>m.span?9.f:1.48f,dt));
}
void DeckCamera(XMMATRIX& view,XMMATRIX& projection,Vec& eye,float aspect){
    auto& d=duel;d.frame.aspect=aspect;const auto& m=d.frame;
    if(d.result && d.wreck.autoShot && d.resultTime>.63f){
        EndingCamera(view,projection,eye,aspect);
        return;
    }
    const bool sloop=InStory();
    const float yaw=d.cameraYaw+d.look;
    Vec f=ShipForward(yaw),r=ShipRight(yaw),focus=Mine();
    float height=sloop?8.63f:11.4f,back=(sloop?15.35f:25.6f)*m.zoom;
    float shift=back*.359f*m.shoulder,pitch=sloop?.267f:.166f,fov=54;
    float bank=0;
    if(d.view==1){
        pitch=1.13f;fov=62;
        height=std::max(30.f,m.span)*m.zoom;
        back=height/std::tan(pitch);shift=0;
        focus=Plus(Plus(Mine(),r,m.chartX),f,m.chartZ);
    }else if(d.view==2){
        height=sloop?2.44f:3.42f;back=(sloop?16.4f:26.f)*m.zoom;
        shift=back*.39f*m.shoulder;pitch=sloop?.014f:-.035f;fov=58;
    }else if(d.view==3){
        auto pos=ShipHullHelmLocalPosition(g_ownShipHullKind);
        pos.y+=1.67f;pos.x=m.shoulder*(sloop?.54f:.86f);
        focus=ShipVisualLocalToWorld(pos,Mine(),g_game.shipYaw);
        height=0;shift=back=0;pitch=.071f;fov=68;
    }
    if(d.view!=1){
        const float motion=Clamp01(std::abs(g_game.shipSpeed)*.105f);
        fov+=std::max(0.f,1.6f-aspect)*17+motion*2.2f+d.trim*.8f;
        fov-=m.aim*(d.view==3?13.f:5.3f);
        shift*=std::min(1.f,aspect/1.62f);
        pitch+=m.lift;
        bank=m.lean*.27f+.012f*d.lastSide*std::sin(d.kick*13.f)*d.kick+d.rollImpulse*.043f;
        if(d.view!=3)focus.y=m.sea*.56f;
        if(d.view==0){
            const float press=Clamp01(d.guard.cover*4.f)*Clamp01((Shelter::span-d.guard.cover)*6.f);
            height*=m.zoom*(1-.083f*press);
            const float clearance=m.crest*(1.f-.54f*std::abs(std::sin(d.look)));
            height+=clearance;
            pitch+=clearance/(back+(sloop?9.f:14.f))-.022f*press;
        }
    }
    eye=Plus(Plus(focus,f,-back),r,shift);eye.y+=height;
    if(d.view!=1){
        eye.y=std::max(eye.y,ShipPhysicsWaveHeightAt(eye.x,eye.z,g_game.timeSeconds)+1.06f);
        const float impulse=Clamp01(d.kick/.38f);
        eye=Plus(eye,f,-.27f*impulse*impulse);
        pitch+=.012f*impulse*std::sin(10.f*impulse)+d.shock*.027f*std::sin(d.shock*44.f);
    }
    d.eye=eye;d.viewPitch=pitch;d.observed=true;
    Vec at=Plus(eye,f,1);at.y-=std::tan(pitch);
    auto camera=PirateRender::ResolveGameplayMainCameraMatricesFrame(eye,at,Plus({0,1,0},r,bank),fov,aspect);
    view=camera.view;projection=camera.projection;
}
