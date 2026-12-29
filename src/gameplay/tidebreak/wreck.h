#pragma once
namespace Tidebreak {
namespace Finish {
inline float Phase(float a,float b){
    return SmoothStep01(Clamp01((duel.resultTime-a)/(b-a)));
}
inline float Settle(){
    // First let the loaded side enter the water. Then the deck goes under
    // and the remaining visible mass is the much taller, lighter rig.
    return .44f*Phase(.08f,2.66f)+2.28f*Phase(1.7f,6.3f)
        +6.6f*Phase(4.6f,9.7f)+12.4f*Phase(7.4f,12.f);
}
inline float List(){
    return duel.wreck.roll*(.22f*Phase(.18f,2.6f)+.66f*Phase(2,8.5f)+.29f*Phase(6,10.4f));
}
inline float Tilt(){
    return -.09f*Phase(.3f,2.7f)+.34f*Phase(2.6f,9.6f);
}
inline Vec Anchor(){return duel.result>0?Theirs():Mine();}
inline float Heading(){return duel.result>0?Rival().yaw:g_game.shipYaw;}
inline float Surface(Vec p){return ShipPhysicsWaveHeightAt(p.x,p.z,g_game.timeSeconds);}
}
void PlayerPose(ShipVisualPose& pose){
    if(!Running())return;
    const auto& h=duel.wear[0];
    pose.roll-=h.list+h.pulse;
    if(Playable())pose.roll-=duel.frame.lean;
    if(duel.result<0){
        pose.roll-=Finish::List();pose.pitch+=Finish::Tilt();
        pose.bob-=Finish::Settle();
    }
}
void OtherVesselPosition(Vec& pos){
    pos.y=Theirs().y+duel.seakeeping.bob-(duel.result>0?Finish::Settle():0.f);
}
void OtherVesselRotation(Vec& r){
    const auto& h=duel.wear[1];
    float attenuation=duel.result>0?1-.9f*Finish::Phase(1.f,8.f):1;
    r.x=duel.seakeeping.pitch*attenuation;
    r.z=duel.seakeeping.roll*attenuation+h.list+h.pulse;
    if(duel.result>0){r.z+=Finish::List();r.x+=Finish::Tilt();}
}
void SailMotion(float dt){
    // Sample the actual sea in six places. Filter translation separately
    // from the fitted plane so short crests don't toss a full sail plan.
    float front=0,aft=0,port=0,starboard=0;
    const auto c=Theirs(),f=ShipForward(Rival().yaw),r=ShipRight(Rival().yaw);
    const float size=Coast::Shape(Opponent()).length/8.2f;
    for(int i=-1;i<=1;i++){
        const Vec row=Plus(c,f,5.9f*size*i);
        const float left=Finish::Surface(Plus(row,r,-1.86f*size));
        const float right=Finish::Surface(Plus(row,r,1.86f*size));
        port+=left;starboard+=right;
        if(i<0)aft=(left+right)*.5f;
        if(i>0)front=(left+right)*.5f;
    }
    auto& h=InStory()?crossing.heave[duel.target]:duel.seakeeping;
    const float response=Playable()?std::clamp(1.f/size,1.18f,1.96f):1.f;
    const float heel=Playable()?Dot2D(r,{g_game.windDirection.x,0,g_game.windDirection.y})*(storm?.082f:.038f):0.f;
    float w=duel.waveReady?Blend(2.5f*response,dt):1.f,y=duel.waveReady?Blend(3.1f*response,dt):1.f;
    h.bob+=((starboard+port)/6.f-h.bob)*y;
    h.pitch+=(std::clamp(std::atan2(aft-front,11.8f*size),-.23f,.23f)-h.pitch)*w;
    h.roll+=(std::clamp(std::atan2(starboard-port,11.16f*size),-.34f,.34f)-heel-Rival().angularVelocity*.074f-h.roll)*w;
    duel.waveReady=true;
}
void StartWreck(){
    auto& w=duel.wreck;
    const int ship=int(duel.result>0);
    const auto& hull=duel.wear[ship];
    float aspect=std::sin(Yaw(Finish::Anchor(),duel.eye)-Finish::Heading());
    w.side=aspect>=0?1.f:-1.f;
    w.roll=std::abs(hull.rim)>.12f?-std::copysign(1.f,hull.rim):-w.side;
    // Keep the winner out of the lens path. A slight oblique view also
    // separates the silhouettes when the two ships were nearly parallel.
    auto survivor=ship?Mine():Theirs();
    float opposing=Yaw(Finish::Anchor(),survivor)+XM_PI;
    if(Range()<49.f && std::cos(Finish::Heading()+w.side*XM_PIDIV2-opposing)<-.10f)
        w.side=-w.side;
    w.bearing=Finish::Heading()+w.side*XM_PIDIV2;
    float gap=WrapAngle(w.bearing-opposing);
    if(std::abs(gap)<.53f)w.bearing+=std::copysign(.53f,gap)-gap;
    w.nextWash=.5f;
    duel.boost=0;
    duel.kick=.18f;
}
namespace Finish {
void Wash(Vec p,float size,float yaw,bool tall){
    p.y=Surface(p);
    AddWaterWake(WaterWakeKind::ImpactSplash,p,yaw,.91f,size*.93f,1.5f*size,3.5f*size,ShipWake::kIndependentImpactSource);
    AddWaterWake(WaterWakeKind::Ripple,p,yaw,2.7f,.53f*size,3.1f*size,4.4f*size,ShipWake::kIndependentImpactSource);
    if(tall){
        // Use the game's existing water-impact producer, without adding
        // a separate flash, shock shell, or sound for every falling board.
        ExplosionEffect foam;
        foam.position=p;foam.position.y+=.014f;foam.surface=ExplosionSurfaceKind::Water;
        foam.style=ExplosionStyle::BlackPowder;foam.radius=size*1.12f;
        foam.duration=2.8f;foam.burstDuration=1.22f;
        foam.pressure=.64f;foam.intensity=.88f;foam.yaw=yaw;foam.soundPlayed=true;
        foam.seed=g_game.nextExplosionSeed++*0x9e3779b9u;
        foam.surfaceNormal={0,1,0};foam.waterContact.sourcePosition=p;
        foam.waterContact.kind=WaterImpactKind::CannonEntry;
        foam.waterContact.incidentVelocity=Plus({0,-12,0},ShipForward(yaw),4);
        g_game.explosions.push_back(foam);
        SpawnExplosionParticles(foam);
    }
}
void Break(int index){
    using namespace Damage;
    auto& w=duel.wreck;
    const int j=duel.result>0?1:0;
    const auto pose=Pose(j);
    const unsigned seed=6625+index*431;
    const int k=(index==0?2:index==1?1:index==2?4:0)+(w.side>0?5:0);
    auto point=NavalTransformPoint(Rail(j,k),pose);
    if(index<3){
        auto& scar=duel.wear[j].scars[k];
        scar.blows+=2;scar.start=scar.touched=duel.time;scar.heat=1;scar.plume=0;
        if(index!=0 && point.y>Surface(point)+.2f)
            SpawnMaterialExplosion(point,1.2f,index==1?1.9f:1.45f,Heading(),ExplosionStyle::BlackPowder,
                {0,1,0},0.f,static_cast<int>(ExplosionSurfaceKind::Wood));
        for(int p=0;p<4;p++){
            Vec flow=ShipForward(Heading()+p*XM_PIDIV2);
            flow.y=1.72f+Random(seed+p)*2.1f;
            Release(point,flow,.79f+.36f*Random(seed+300+p),3.9f,.73f,true);
        }
    }
    const int n=index==0?15:index==1?12:index==2?10:9;
    for(int i=0;i<n && w.pieces<int(w.planks.size());i++){
        const unsigned pick=seed+i*41;
        auto& piece=w.planks[w.pieces++];
        const float sign=Random(pick)>.5f?1.f:-1.f;
        const float bearing=Heading()+sign*(.86f+1.46f*Random(pick+1));
        piece.p=NavalTransformPoint({sign*1.86f,2.2f+Random(pick+2)*1.63f,(Random(pick+3)-.5f)*12.f},pose);
        piece.p.y=std::max(Surface(piece.p)+.16f,piece.p.y);
        piece.velocity=Scale3D(ShipForward(bearing),1.7f+Random(pick+4)*4.25f);
        piece.velocity.y=.8f+4.45f*Random(pick+6);
        piece.size=.42f+1.53f*std::pow(Random(pick+8),1.61f);
        piece.spin=7*Random(pick+9)-3.5f;
        piece.yaw=bearing;
    }
}
}
void WreckFrame(float dt){
    using namespace Finish;
    auto& w=duel.wreck;
    constexpr float timings[]={.06f,.91f,1.89f,3.85f};
    while(w.burst<4 && duel.resultTime>=timings[w.burst])Break(w.burst++);
    float t=duel.resultTime;
    if(t>w.nextWash && t<10.6f){
        unsigned j=unsigned(w.nextWash*851.f);
        float sign=(j%2==0?-1.f:1.f);
        float radius=1.46f+1.31f*Phase(3,7);
        Vec p=ShipLocalToWorld({sign*radius,0,11.6f*(Damage::Random(j)-.5f)},Anchor(),Heading());
        Wash(p,.62f+.72f*Damage::Random(j+14),Heading()+sign*XM_PIDIV2,t>2.7f && j%3!=1);
        w.nextWash=t+.28f+.34f*Damage::Random(j+713);
    }
    for(int i=0;i<w.pieces;i++){
        auto& o=w.planks[i];
        o.age+=dt;
        if(o.age>20)continue;
        if(!o.wet){
            o.velocity.y-=dt*9.8f;
            o.p=Plus(o.p,o.velocity,dt);o.yaw+=dt*o.spin;o.tilt+=dt*o.spin;
            if(o.p.y<Surface(o.p) && o.velocity.y<0){
                o.wet=true;
                if(i%5==1)Wash(o.p,.28f,o.yaw,false);
                o.velocity=Scale3D(o.velocity,.23f);o.velocity.y=0;
            }
        }
        if(o.wet){
            o.velocity=Plus(o.velocity,Sub3D(Scale3D(Damage::WindVector(),.29f),o.velocity),Blend(.6f,dt));
            o.p=Plus(o.p,o.velocity,dt);o.yaw+=o.spin*dt*.052f;
            Vec axis=ShipForward(o.yaw);
            float end=Surface(Plus(o.p,axis,o.size*.37f));
            float start=Surface(Plus(o.p,axis,-o.size*.37f));
            o.p.y=.5f*(end+start)+.008f+.027f*std::sin(o.age*3.f+o.spin);
            float pitch=std::atan2(start-end,o.size*.74f);
            o.tilt=std::clamp(pitch,-.46f,.46f)+.043f*std::sin(o.age*2.f+o.spin);
        }
    }
    if(t>=12 && t-dt<12)Log("settled");
}
// Five small meshes of waterlogged, split oak. Uneven end-grain and
// dark painted strips help distinguish a torn rail from a loose plank.
namespace Finish {
inline const RenderMesh& Timber(unsigned index){
    static ID3D11Device* device=nullptr;
    static std::array<RenderMesh,5> types;
    if(device!=g_renderer.device.Get()){
        for(unsigned k=0;k<types.size();++k){
            CpuMesh mesh;
            const unsigned seed=4781+581*k;
            const float width=.048f+.061f*Damage::Random(seed);
            const float thick=.022f+.033f*Damage::Random(seed+2);
            const Vec oak[]={ {.235f,.12f,.054f},{.156f,.069f,.03f},{.29f,.153f,.07f},
                {.107f,.065f,.048f},{.225f,.187f,.139f} };
            Vec tone=oak[k];
            for(unsigned j=0;j<6;++j){
                float x0=width*(j/3.f-1.f),x1=x0+width/3;
                float a=-.26f-Damage::Random(seed+j+54)*.22f;
                float b=-.26f-Damage::Random(seed+j+55)*.22f;
                float c=.32f+Damage::Random(seed+j+34)*.144f;
                float d=.32f+Damage::Random(seed+j+35)*.144f;
                Vec wt=Scale3D(tone,.73f+.46f*Damage::Random(seed+7*j));
                AddQuad(mesh,{x0,thick,a},{x1,thick,b},{x1,thick,d},{x0,thick,c},wt);
                AddQuad(mesh,{x0,-thick,c},{x1,-thick,d},{x1,-thick,b},{x0,-thick,a},Scale3D(wt,.67f));
                AddQuad(mesh,{x0,-thick,a},{x1,-thick,b},{x1,thick,b},{x0,thick,a},Scale3D(tone,1.48f));
                AddQuad(mesh,{x1,-thick,d},{x0,-thick,c},{x0,thick,c},{x1,thick,d},Scale3D(tone,.48f));
                if(j==0)AddQuad(mesh,{x0,-thick,c},{x0,-thick,a},{x0,thick,a},{x0,thick,c},Scale3D(tone,.76f));
                if(j==5)AddQuad(mesh,{x1,-thick,b},{x1,-thick,d},{x1,thick,d},{x1,thick,b},Scale3D(tone,.62f));
            }
            types[k]=CreateRenderMesh(std::move(mesh));
        }
        device=g_renderer.device.Get();
    }
    return types[index%types.size()];
}
}
void WreckObjects(){
    const auto& w=duel.wreck;
    for(int i=0;i<w.pieces;i++){
        const auto& o=w.planks[i];if(o.age>=20)continue;
        Object plank;
        plank.mesh=Finish::Timber(i);
        plank.position=o.p;
        const float life=1-SmoothStep01(Clamp01((o.age-13.f)/7.f));
        float wood=o.size*life;
        plank.scale={wood,wood,wood*(.82f+.19f*float(i%4))};
        plank.rotation={o.tilt,o.yaw,o.wet?.17f*std::sin(o.age*2+o.spin):o.tilt*.52f};
        g_dynamicObjects.push_back(std::move(plank));
    }
}
void EndingCamera(XMMATRIX& view,XMMATRIX& projection,Vec& eye,float aspect){
    using namespace Finish;
    auto& w=duel.wreck;
    float approach=Phase(.6f,6.8f),rise=Phase(4.5f,12.5f);
    Vec survivor=duel.result>0?Mine():Theirs();
    const float finish=Phase(6.4f,14.1f);
    const float opposite=Yaw(Anchor(),survivor)+XM_PI;
    float angle=w.bearing+w.side*(.38f-.55f*approach);
    angle+=WrapAngle(opposite-angle)*finish+duel.look;
    float radius=(28.f-3.7f*approach+3.4f*rise-11.4f*finish)*duel.zoom;
    auto center=Anchor();center.y=0;
    eye=Plus(center,ShipForward(angle),radius);eye.y=6.4f-2.45f*approach+7.f*rise-7.1f*finish;
    Vec at=center;at.y=6.22f-4.53f*approach-1.72f*rise;
    at=Plus(at,ShipRight(Heading()),-List()*3.5f*(1-rise));
    at=Plus(at,Sub3D(survivor,at),finish*.40f);
    at.y+=finish*2.61f;
    const float fov=50.7f+std::max(0.f,1.55f-aspect)*14.f;
    auto matrix=PirateRender::ResolveGameplayMainCameraMatricesFrame(eye,at,{0,1,0},fov,aspect);
    view=matrix.view;projection=matrix.projection;
    duel.eye=eye;duel.observed=true;
}
}

