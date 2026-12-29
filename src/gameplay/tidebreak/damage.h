#pragma once
namespace Tidebreak {
namespace Damage {
constexpr float scale=kFixedShipAssetScale;
constexpr float zoneStep=2.86f;
inline float SideOf(int k){return k<5?-1.f:1.f;}
inline float CenterZ(int k){return ((k%5)-2.f)*zoneStep;}
inline XMMATRIX Pose(int ship){
    return ship?NavalEnemyWorldMatrix(Rival()):ShipVisualWorldMatrix(Mine(),g_game.shipYaw);
}
inline Vec Skin(float side,float z,float y,float pad=.03f){
    float half=WarshipProfileHalfWidthAtHeight(z/scale,y/scale)*scale;
    return {side*(half+pad),y,z};
}
inline Vec Rail(int ship,int k,float bias=0){
    const auto& h=Coast::Shape(ship?Opponent():0);
    if(h.length<5){
        const float z=h.centre+((k%5)-2.f)*h.length*.36f+bias*.43f;
        return {SideOf(k)*(Coast::Width(h,z)+.02f),h.rail-.21f,z};
    }
    float z=CenterZ(k)+bias;
    float y=WarshipAuthoringProfileAtZ(z/scale).top*scale;
    return Skin(SideOf(k),z,y-.23f,.06f);
}
inline float Random(unsigned n){
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;n^=n>>16;
    return float(n&0xffff)/65535.f;
}
inline float Grade(int ship){
    return 1-Clamp01(ship?float(Rival().hull)/std::max(1,Rival().maxHull):float(g_game.ship.hull)/std::max(1,MaxHull()));
}
inline bool IsWreck(int ship){return duel.result && int(duel.result>0)==ship;}
inline Vec WindVector(){
    return {g_game.windDirection.x,0,g_game.windDirection.y};
}
void Release(Vec pos,Vec drift,float size,float life,float density,bool ash){
    auto& d=duel;
    auto& v=d.vapour[d.cursor++%d.vapour.size()];
    v={pos,drift,0,life,size,density,Random(d.cursor*97u+211u)*74.f,ash};
}
void Flake(Vec pos,Vec forward,Vec v,unsigned j){
    ExplosionParticle flake;
    flake.kind=ExplosionParticleKind::Debris;
    flake.surface=ExplosionSurfaceKind::Wood;
    flake.style=ExplosionStyle::BlackPowder;
    flake.position=flake.previousPosition=pos;
    const float angle=Random(j)*XM_2PI;
    flake.velocity=Plus(v,forward,.95f+Random(j+35)*3.2f);
    flake.velocity.x+=std::cos(angle)*2.1f;
    flake.velocity.z+=std::sin(angle)*2.1f;
    flake.velocity.y=1.9f+Random(j+20)*5.45f;
    flake.size=.64f+Random(j+88)*.68f;
    flake.shape={.92f+Random(j+31),1.18f+Random(j+4)*1.46f,.73f};
    flake.age=0;flake.lifetime=1.7f+Random(j+13)*.85f;
    flake.rotation=angle;flake.angularVelocity=(Random(j+19)-.5f)*17;
    flake.gravity=10.1f;flake.drag=.32f;flake.seed=angle;
    if(NavalSecondaryParticleRoom())g_game.explosionParticles.push_back(flake);
}
void SmokeFrom(int ship,const XMMATRIX& pose,int k,Scar& scar,float dt,float grade){
    if(scar.heat<=.015f)return;
    scar.plume-=dt;
    if(scar.plume>0)return;
    const auto n=duel.cursor*109+7;
    auto pos=NavalTransformPoint(Rail(ship,k,Random(n)*.62f-.31f),pose);
    scar.plume=.22f+Random(n+3)*.15f+(1-grade)*.13f;
    if(pos.y<ShipPhysicsWaveHeightAt(pos.x,pos.z,g_game.timeSeconds)+.10f)return;
    Vec drift=Scale3D(ship?Rival().worldVelocity:Sailing(),.55f);
    drift.y=1.2f+Random(n+7)*.91f;
    drift=Plus(drift,ShipRight(ship?Rival().yaw:g_game.shipYaw),SideOf(k)*.9f);
    const float heat=scar.heat;
    Release(pos,drift,(.42f+Random(n+8)*.28f)*(.7f+.55f*heat),
        2.1f+1.9f*heat,(.38f+.4f*grade)*std::sqrt(heat),true);
}
void Clouds(float dt){
    const Vec wind=Scale3D(WindVector(),storm?4.2f:1.84f);
    for(auto& v:duel.vapour){
        if(v.age>=v.life)continue;
        v.age+=dt;
        float a=v.age+v.phase;
        Vec goal=wind;
        goal.x+=.8f*std::cos(a*2.1f);
        goal.z+=.63f*std::sin(a*1.9f);
        goal.y=v.ash?1.57f+.6f*std::sin(a*2.13f):.72f;
        v.drift=Plus(v.drift,Sub3D(goal,v.drift),Blend(v.ash?1.2f:1.8f,dt));
        v.origin=Plus(v.origin,v.drift,dt);
    }
}
}
void AlignEye(){
    // Audio perspective, smoke orientation and visibility selection use the
    // last presented camera. This also covers the tactical and deck views.
    if(duel.observed)g_game.camera.position=duel.eye;
}
Vec Strike(const Spark& s,bool rival){
    using namespace Damage;
    const int ship=rival?1:0;
    const auto pose=Pose(ship);
    const auto inv=XMMatrixInverse(nullptr,pose);
    auto p=NavalTransformPoint(s.at,inv);
    const float side=NavalTransformPoint(s.from,inv).x>0?1.f:-1.f;
    const int zone=std::clamp(int(std::floor(2.5f+p.z/(Coast::Shape(rival?Opponent():0).length*.36f))),0,4)+(side>0?5:0);
    auto& hull=duel.wear[rival?Opponent():0];
    auto& scar=hull.scars[zone];
    int total=++hull.impacts;
    if(!scar.blows)scar.start=duel.time;
    scar.blows++;scar.touched=duel.time;scar.heat=1;scar.plume=.05f;
    hull.rim=std::clamp(hull.rim+side*.18f,-1.f,1.f);
    hull.rate=std::clamp(hull.rate-side*.079f,-.46f,.46f);
    const auto n=unsigned(83*total+ship*4001+775);
    const auto spot=s.at;
    auto normal=Scale3D(ShipRight(rival?Rival().yaw:g_game.shipYaw),side);
    const auto moving=rival?Rival().worldVelocity:Sailing();
    for(unsigned i=0;i<5;++i)Flake(spot,normal,Scale3D(moving,.73f),n+i*67);
    Vec flow=Plus(Scale3D(moving,.54f),normal,1.9f);flow.y=1.34f;
    Release(spot,flow,.72f,.97f,.89f,false);
    return spot;
}
void UpdateDamage(float dt){
    using namespace Damage;
    Clouds(dt);
    for(int j=0;j<=Vessels();++j){
        Focus current(j?j-1:duel.target);
        auto& hull=duel.wear[j];
        auto pose=Pose(j);
        float grade=Grade(j);
        hull.list+=(-hull.rim*grade*.086f-hull.list)*Blend(2.7f,dt);
        hull.rate+=(-hull.pulse*16.f-hull.rate*3.72f)*dt;
        hull.pulse+=hull.rate*dt;
        for(int k=0;k<10;k++){
            auto& scar=hull.scars[k];
            if(!scar.blows)continue;
            const float persistent=.5f*SmoothStep01(Clamp01((grade-.31f)*1.58f))
                *Clamp01((scar.blows-.8f)*.72f);
            float target=std::max(persistent,Clamp01(1.05f-(duel.time-scar.touched)*.3f));
            if(IsWreck(j))target=Clamp01(1-(duel.resultTime-1.4f)*.49f);
            if(duel.result && duel.resultTime>5)target=0;
            if(j && InStory() && Rival().hull<=0)target*=Clamp01(1.f-Rival().sinkingTimer*.32f);
            scar.heat+=(target-scar.heat)*Blend(3.5f,dt);
            SmokeFrom(j,pose,k,scar,dt,grade);
        }
    }
}
void Burning(std::vector<FireVolume>& volumes){
    using namespace Damage;
    for(int j=0;j<=Vessels();++j){
        Focus current(j?j-1:duel.target);
        auto pose=Pose(j);
        const float grade=Grade(j);
        for(int k=0;k<10;k++){
            const auto& scar=duel.wear[j].scars[k];
            if(scar.heat<.105f)continue;
            float age=duel.time-scar.touched;
            const float seed=k*7.341f+18.4f*j;
            const float pulse=.88f+.09f*std::cos(duel.time*10.1f+seed)+.065f*std::sin(duel.time*16.5f+seed*2.3f);
            float power=scar.heat*pulse*(.73f+.56f*grade);
            float tempo=duel.time+seed;
            float bias=Random(734+87*k+3281*j);
            power*=(.48f+.66f*bias)*(.9f+.19f*std::sin(tempo*4.56f));
            if(IsWreck(j))power*=1.13f;
            for(int k2=0;k2<(power>.42f?2:1);k2++){
                FireVolume fire;
                float biasZ=(bias-.5f)*1.4f+(k2?.35f:-.14f);
                Vec rail=Rail(j,k,biasZ);
                rail.y-=.21f*Random(k+51);
                fire.position=NavalTransformPoint(rail,pose);
                if(fire.position.y<ShipPhysicsWaveHeightAt(fire.position.x,fire.position.z,g_game.timeSeconds))continue;
                fire.radius=(.16f+power*.35f)*(k2?.53f:1.f);
                fire.height=(.25f+power*1.62f)*(k2?.71f:1.f)*(.94f+.21f*std::sin(tempo*8.f+k2*3.f));
                fire.extinction=2.21f;
                fire.intensity=SmoothStep01(Clamp01(age*5.6f))*(.29f+.27f*power)*Clamp01(scar.heat*3.85f);
                fire.smokeIntensity=.18f;
                fire.maxSteps=32;fire.desiredStepLength=.066f;
                const auto motion=j?Rival().worldVelocity:Sailing();
                fire.wind={g_game.windDirection.x*.30f-motion.x*.032f,g_game.windDirection.y*.30f-motion.z*.032f};
                fire.seed=seed+3.5f*k2;fire.explosionBurst=true;
                volumes.push_back(fire);
            }
        }
    }
}
// Depth-tested signal trails stay behind rigging, hulls and water. The
// glowing part is short so simultaneous volleys remain distinguishable.
void DrawWave(const Wave& wave,const Vec& eye){
    if(!wave.live)return;
    for(const auto& s:wave.shots){
        if(!s.launched || s.done)continue;
        const float dist=Length3D(Sub3D(eye,s.at));
        if(dist<.65f)continue;
        if(Playable() && s.age<.19f){
            // A short pulse stays at the launch position, separate from
            // the moving silhouette, even when the target changes.
            const float life=Clamp01(s.age/.19f);
            const float pulse=1-SmoothStep01(life);
            Object glow;
            glow.mesh=g_explosionFlashMesh;
            glow.position=s.from;
            const float radius=(.49f+.82f*life)*(.62f+.38f*pulse);
            glow.scale={radius,radius,radius};
            glow.effectOpacity=pulse*.88f;glow.additiveBlended=glow.renderAfterWeather=true;
            FaceExplosionObjectToCameraCpu(glow,eye,s.age*3.2f);
            g_dynamicObjects.push_back(std::move(glow));
        }
        Object stone;
        stone.mesh=g_navalRoundShotMesh;
        stone.position=s.at;
        float size=std::clamp(.93f+.015f*dist,1.f,2.f);
        stone.scale={size,size,size};
        g_dynamicObjects.push_back(std::move(stone));
        float t=s.age/s.duration;
        Vec v=Sub3D(s.mark,s.from);
        v.y+=(1-2*t)*(wave.friendly?16.f:24.f);
        Vec heading=Normalize3D(v,{0,1,0});
        XMVECTOR dir=XMLoadFloat3(&heading);
        Vec look=Sub3D(eye,s.at);
        XMVECTOR side=XMVector3Cross(dir,XMLoadFloat3(&look));
        if(XMVectorGetX(XMVector3LengthSq(side))<.0001f)continue;
        side=XMVector3Normalize(side);
        XMMATRIX basis(dir,side,XMVector3Cross(dir,side),XMVectorSet(0,0,0,1));
        const float len=std::min(t*Length3D(v),std::clamp(.072f*Length3D(v)/s.duration,1.15f,4.2f));
        if(len<.03f)continue;
        Object trail;
        trail.mesh=g_explosionSparkTrailMesh;
        trail.position=s.at;
        trail.effectOpacity=wave.friendly?.84f:.97f;
        trail.additiveBlended=true;
        if(Playable()){
            // Use the same depth-tested, after-weather pass as embers.
            // Keep a dark leading silhouette and a faint short streak.
            trail.renderAfterWeather=true;
            trail.effectOpacity*=storm?.76f:.53f;
        }
        trail.effectSeed=wave.friendly?1.f:2.f;
        trail.effectAge=s.age;
        SetObjectWorldOverride(trail,XMMatrixScaling(len,size*(Playable()?(.14f+.065f*Clamp01(dist/43.f)):(wave.friendly?.54f:.68f)),1)*basis*
           XMMatrixTranslation(s.at.x,s.at.y,s.at.z));
        g_dynamicObjects.push_back(std::move(trail));
    }
}
void DrawDamage(){
    if(duel.result)WreckObjects();
    auto eye=duel.observed?duel.eye:g_game.camera.position;
    for(const auto& wave:duel.waves)DrawWave(wave,eye);
    for(const auto& v:duel.vapour){
        if(v.age>=v.life)continue;
        const float t=v.age/v.life;
        const float fade=SmoothStep01(Clamp01(t*5))*SmoothStep01(Clamp01((1-t)*1.5f));
        if(fade<.01f)continue;
        Object puff;
        puff.mesh=v.ash?g_explosionSmokeCoreMesh:g_explosionSmokeOuterMesh;
        puff.position=v.origin;
        float size=v.radius*(.62f+2.45f*std::sqrt(t))*(storm?1.28f:1.f);
        puff.scale={size,size*(1.12f+.16f*std::sin(v.phase)),size};
        const float distance=Length3D(Sub3D(v.origin,eye));
        // Fade soot into the same mist as the hull at range. No opaque
        // dotted trail over distant masts or a black wall in the deck view.
        float wet=storm?.64f-.36f*SmoothStep01(Clamp01((distance-17.f)/54.f)):1.f;
        puff.effectOpacity=fade*v.density*wet*SmoothStep01(Clamp01((distance-1.25f)/4.5f));
        puff.effectAge=v.age;puff.effectSeed=v.phase;
        puff.stylizedEffectKind=2.f;
        puff.explosionTransparent=puff.alphaBlended=true;
        FaceExplosionObjectToCameraCpu(puff,eye,v.phase+v.age*.32f);
        g_dynamicObjects.push_back(std::move(puff));
    }
}
}

