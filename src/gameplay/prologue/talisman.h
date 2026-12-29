#pragma once
// The compass has the same silhouette at the altar, in the captain's palm,
// and in the mouth of his satchel. All motion uses the story's paused clock.
namespace PiratePrologue {
namespace TideCompass {
using Bone=CubeRigNodeId;

inline float Fade(float t,float a,float b) {
    return SmoothStep01(Clamp01((t-a)/(b-a)));
}
inline XMFLOAT3 Mix(XMFLOAT3 a,XMFLOAT3 b,float t) {
    return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}
inline XMFLOAT3 Point(const XMMATRIX& matrix,XMFLOAT3 at={}) {
    XMFLOAT3 out;
    XMStoreFloat3(&out,XMVector3TransformCoord(XMLoadFloat3(&at),matrix));
    return out;
}
inline XMFLOAT3 Polar(float r,float angle,float z) {
    return {r*std::sin(angle),r*std::cos(angle),z};
}
inline CpuMesh Compass() {
    CpuMesh m;
    const XMFLOAT3 gold{1.35f,.64f,.085f},glint{2.25f,1.55f,.52f},bronze{.46f,.14f,.034f};
    const XMFLOAT3 dial{.008f,.091f,.133f},jade{.019f,1.52f,1.68f},sea{.03f,4.7f,3.8f};
    auto panel=[&](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 d,XMFLOAT3 color){
        AddTriangle(m,a,b,c,color);AddTriangle(m,a,c,d,color);
    };
    constexpr int n=40;
    for(int i=0;i<n;++i){
        const float a=XM_2PI*i/n,b=XM_2PI*(i+1)/n;
        panel(Polar(1,a,-.105f),Polar(1,a,.105f),Polar(1,b,.105f),Polar(1,b,-.105f),i%2?bronze:gold);
        for(float side:{1.f,-1.f}){
            const float u=side*a,v=side*b;
            auto rim=[&](float r0,float z0,float r1,float z1,XMFLOAT3 c) {
                panel(Polar(r0,u,z0*side),Polar(r0,v,z0*side),Polar(r1,v,z1*side),Polar(r1,u,z1*side),c);
            };
            rim(1,.105f,.94f,.16f,i%5?gold:glint);
            rim(.94f,.16f,.79f,.16f,bronze);
            rim(.79f,.16f,.74f,.105f,glint);
            rim(.74f,.105f,.31f,.105f,dial);
            rim(.31f,.105f,.26f,.19f,gold);
            rim(.26f,.19f,.17f,.276f,i%4?jade:sea);
            AddTriangle(m,Polar(.17f,u,.276f*side),Polar(.17f,v,.276f*side),{0,0,.32f*side},sea);
            const float w=i%5?.024f:.052f;
            panel(Polar(.922f,u-w,.164f*side),Polar(.922f,u+w,.164f*side),
                  Polar(.81f,u+w,.164f*side),Polar(.81f,u-w,.164f*side),i%5?gold:sea);
            if(i%5==0){
                auto tip=Polar(i%10?.57f:.735f,u,.132f*side);
                auto ridge=Polar(.33f,u,.186f*side);
                AddTriangle(m,Polar(.29f,u-.39f,.122f*side),tip,ridge,glint);
                AddTriangle(m,ridge,tip,Polar(.29f,u+.39f,.122f*side),gold);
            }
        }
    }
    return m;
}
inline CpuMesh Halo() {
    CpuMesh m;
    // Radial falloff is carried by the vertex colour. The disk faces the
    // eye, is depth-tested, and never casts a shadow on the captain.
    for(int i=0;i<36;++i)for(int j=0;j<8;++j){
        const float a=XM_2PI*i/36,b=XM_2PI*(i+1)/36;
        auto vertex=[&](int ring,float angle) {
            const float r=float(ring)/8.f;
            const float g=std::exp(-5.f*r)*(1.f-r);
            m.vertices.push_back({Polar(r,angle,0),{.16f*g,2.f*g,1.7f*g,1.f}});
        };
        const auto k=static_cast<uint16_t>(m.vertices.size());
        vertex(j,a);vertex(j+1,a);vertex(j+1,b);vertex(j,b);
        for(int n:{0,1,2,0,2,3,0,2,1,0,3,2})m.indices.push_back(static_cast<uint16_t>(k+n));
    }
    return m;
}
inline CpuMesh Needle(){
    CpuMesh m;
    for(float side:{-1.f,1.f}){
        const XMFLOAT3 tip{0,.404f*side,0},l{-.052f,0,0},r{.052f,0,0};
        const XMFLOAT3 tint=side>0?XMFLOAT3{3.9f,1.89f,.32f}:XMFLOAT3{.35f,1.8f,2.2f};
        AddTriangle(m,l,r,tip,tint);AddTriangle(m,r,l,tip,tint);
    }
    return m;
}
inline CpuMesh StoneDust(){
    CpuMesh m;
    for(int i=0;i<13;++i){
        const float a=i*2.39996f,r=.027f*(1+i%5);
        const float size=.0016f+.00113f*(i%4);
        AddBox(m,{r*std::cos(a),.018f*i,r*std::sin(a)},{size,.71f*size,size},
               {.81f,.62f,.41f},1.f,false,false,false);
    }
    return m;
}
inline CpuMesh InlaidNeedle(){
    CpuMesh m;
    const XMFLOAT3 black{.029f,.048f,.062f},gold{1.71f,.69f,.095f},edge{3.2f,2.46f,.9f};
    auto panel=[&](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 tint){
        AddTriangle(m,a,b,c,tint);AddTriangle(m,c,b,a,tint);
    };
    for(float side:{-1.f,1.f}){
        const XMFLOAT3 tip{0,side*.318f,.011f},l{-.044f,0,.006f},r{.044f,0,.006f},c{0.f,0.f,.038f};
        panel({-.064f,0,0},{.064f,0,0},{0,.355f*side,0},black);
        panel(l,c,tip,side>0?XMFLOAT3{2.63f,.214f,.05f}:XMFLOAT3{.19f,1.36f,1.63f});
        panel(c,r,tip,side>0?XMFLOAT3{1.4f,.046f,.008f}:XMFLOAT3{.031f,.673f,.835f});
    }
    for(int k=0;k<16;++k){
        const float a=XM_2PI*k/16.f,b=XM_2PI*(k+1)/16.f;
        panel(Polar(.062f,a,.042f),Polar(.062f,b,.042f),{0,0,.061f},k<5?edge:gold);
        panel(Polar(.034f,a,.057f),Polar(.034f,b,.057f),{0,0,.079f},{.076f,1.24f,1.53f});
    }
    return m;
}
struct Props { ID3D11Device* owner=nullptr; RenderMesh compass,halo,needle,dust,inlay; };
inline Props& Models() {
    static Props data;
    if(data.owner!=g_renderer.device.Get()){
        data.compass=GullhookArt::Has(GullhookArt::Compass)?GullhookArt::Get(GullhookArt::Compass).mesh:CreateRenderMesh(Compass());
        data.halo=CreateRenderMesh(Halo());
        data.inlay=CreateRenderMesh(InlaidNeedle());
        data.needle=CreateRenderMesh(Needle());data.dust=CreateRenderMesh(StoneDust());
        data.owner=g_renderer.device.Get();
    }
    return data;
}
inline void Render(const RenderMesh& mesh,float r,const XMMATRIX& rot,const XMFLOAT3& loc,float glow=0) {
    if(r<.0002f || !mesh.indexCount)return;
    Object o;
    o.mesh=mesh;
    if(mesh.authoredSurface)r*=2.38f;
    o.scale={r,r,r};
    o.graphicsGroup=PirateGraphics::RenderGroup::Actors;
    SetObjectWorldOverride(o,XMMatrixScaling(r,r,r)*rot*XMMatrixTranslation(loc.x,loc.y,loc.z));
    if(glow>0){
        o.alphaBlended=o.additiveBlended=o.renderAfterWeather=true;
        o.excludeFromWaterReflection=o.directionalShadowDisabled=true;
        o.effectOpacity=glow;
    }
    g_dynamicObjects.push_back(std::move(o));
}
inline void Light(Props& assets,XMFLOAT3 p,float r,float power) {
    if(power<.003f)return;
    const auto axis=XMVector3Normalize(XMLoadFloat3(&g_renderCameraPosition)-XMLoadFloat3(&p));
    auto right=XMVector3Cross(XMVectorSet(0,1,0,0),axis);
    if(XMVectorGetX(XMVector3LengthSq(right))<1e-6f)return;
    right=XMVector3Normalize(right);
    const XMMATRIX face(right,XMVector3Cross(axis,right),axis,XMVectorSet(0,0,0,1));
    XMStoreFloat3(&p,XMLoadFloat3(&p)+axis*(r*.095f));
    Render(assets.halo,r,face,p,power);
}
// Solve a two-link arm, so the hand follows the pouch even while the
// torso twists. The elbow pole remains outboard of the captain's coat.
inline void Reach(CubeRigPose& p,XMFLOAT3 target,float weight,float present=0.f,bool right=false) {
    if(weight<=0.f)return;
    const auto model=EvaluateCubeRigModelPose(p);
    const size_t joint=size_t(right?Bone::RightShoulder:Bone::LeftShoulder);
    const auto arm=model.nodes[joint].r[3];
    const auto delta=XMLoadFloat3(&target)-arm;
    const auto axis=XMVector3Normalize(delta);
    const float a=XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.positions[joint+1])));
    const float b=XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.positions[joint+2])));
    const float d=std::clamp(XMVectorGetX(XMVector3Length(delta)),.10f,a+b-.001f);
    const float along=.5f*(d+(a*a-b*b)/d);
    const auto bend=XMVectorSet(right?.64f:-.64f,-.68f,-.39f,0);
    const auto pole=XMVector3Normalize(bend-axis*XMVector3Dot(axis,bend));
    const auto elbow=axis*along+pole*std::sqrt(std::max(0.f,a*a-along*along));
    const auto hinge=XMVector3Cross(axis,pole);
    auto frame=[&](size_t child,XMVECTOR aim){
        return XMMatrixTranspose(CubeRigCanonicalFrame(child))*CubeRigAnatomicalFrame(aim,XMVector3Cross(hinge,aim));
    };
    const auto upper=frame(joint+1,elbow),lower=frame(joint+2,axis*d-elbow);
    auto base=model.nodes[size_t(right?Bone::RightClavicle:Bone::LeftClavicle)];
    base.r[3]=XMVectorSet(0,0,0,1);
    auto rotate=[&](size_t node,const XMMATRIX& rot) {
        const auto goal=XMQuaternionNormalize(XMQuaternionRotationMatrix(rot));
        XMStoreFloat4(&p.rotations[node],XMQuaternionSlerp(XMLoadFloat4(&p.rotations[node]),goal,weight));
    };
    rotate(joint,upper*XMMatrixTranspose(base));
    rotate(joint+1,lower*XMMatrixTranspose(upper));
    const auto palm=XMMatrixRotationX(-.30f-1.29f*present)*XMMatrixRotationZ(1.21f*present);
    rotate(joint+2,palm*XMMatrixTranspose(lower));
}
inline CubeRigPose Bind(float t){
    auto p=CubeRigRestPoseOriginalCpu(false);
    if(const auto* clip=GetCubeRigClip("assets/animations/piratedx/clips/character/idle.cuberigclip"))
        SampleCubeRigClip(*clip,t,p);
    GullhookArt::Adapt(p,GullhookArt::Bell);
    return p;
}
inline XMFLOAT3 AboveAltar(){
    auto at=Cove::Shrine();
    at.y+=1.85f+.072f*std::sin(2.1f*g_game.timeSeconds);
    return at;
}
inline CubeRigPose StowPose(CubeRigPose local,float t){
    using VoyageMotion::Add;
    const float inspect=Fade(t,.10f,.62f)*(1.f-Fade(t,1.28f,1.85f));
    const float tuck=Fade(t,1.15f,1.93f);
    const float finish=1.f-Fade(t,2.04f,2.40f);
    const float glance=Fade(t,0,.31f)*(1.f-Fade(t,1.07f,1.52f));
    const float down=Fade(t,1.03f,1.66f)*finish;
    const float lean=Fade(t,.19f,.68f)*(1.f-Fade(t,1.36f,1.98f));
    Add(local,Bone::Chest,.052f*lean+.085f*down,-.095f*lean-.092f*down);
    Add(local,Bone::Neck,.053f*glance+.086f*down,-.073f*glance);
    Add(local,Bone::Head,.243f*glance+.249f*down,-.173f*glance-.304f*down,.058f*inspect);
    Add(local,Bone::RightShoulder,.12f*lean,0,.09f*lean);
    // The wrist rises to the palm-up presentation, checks the dial,
    // then follows an arc into the bag on the left hip.
    const auto hips=EvaluateCubeRigModelPose(local).nodes[size_t(Bone::Hips)];
    auto goal=Mix({-.324f,1.20f,.45f},{-.187f,1.400f,.371f},inspect);
    goal.y+=.014f*std::sin((t-.52f)*6.8f)*inspect;
    goal=Mix(goal,Point(hips,{-.21f,.171f,.125f}),tuck);
    const float present=1.f-Fade(t,1.3f,1.94f);
    Reach(local,goal,Fade(t,0,.34f)*finish,present);
    return local;
}
inline void Stow(Props& assets,float t){
    const auto local=StowPose(Bind(t),t);
    const float inspect=Fade(t,.10f,.62f)*(1.f-Fade(t,1.28f,1.85f));
    const float present=1.f-Fade(t,1.3f,1.94f);
    const auto pose=EvaluateCubeRigModelPose(local);
    const auto feet=g_game.captainPosition;
    const float unit=.66f*kCaptainVisualScale;
    const auto world=XMMatrixScaling(unit,unit,unit)*XMMatrixRotationY(g_game.captainYaw)*
        XMMatrixTranslation(feet.x,feet.y-.03f*kCaptainVisualScale,feet.z);
    AddCubeRigRigidBodyObjects(g_captainCubeRigMeshes,pose,world);
    if(t>=2.10f)return;
    const auto hand=pose.nodes[size_t(Bone::LeftHandSocket)]*world;
    const auto pouch=pose.nodes[size_t(Bone::Hips)]*world;
    const float release=Fade(t,1.77f,2.10f);
    auto palm=Point(hand,{.064f*present,.036f-.044f*present,.017f});
    auto position=Mix(AboveAltar(),palm,Fade(t,.025f,.56f));
    position=Mix(position,Point(pouch,{-.195f,.031f,.123f}),release);
    float radius=(.046f+.108f*(1.f-Fade(t,0,.50f)))*(1.f-release);
    auto rotation=XMMatrixRotationRollPitchYaw(-.18f-.64f*inspect,
        g_game.captainYaw-.37f+.16f*inspect,.11f*std::sin(t*4.f));
    GullhookArt::Studio::PlaceRelic(t,world,position,rotation,radius);
    Render(assets.compass,radius,rotation,position);
    const float turning=Fade(t,.32f,.6f)*(1-Fade(t,1.59f,1.84f));
    const float u=Fade(t,.38f,1.56f);
    const float spin=u*XM_2PI*2.6f+.18f*std::sin(t*23.f);
    const auto arbor=Point(rotation*XMMatrixTranslation(position.x,position.y,position.z),{0,0,.286f*radius});
    const bool cradled=GullhookArt::Studio::HasRelic();
    const float signal=cradled?turning*Fade(t,.40f,.61f):0.f;
    const float flash=signal*(.77f+.23f*std::cos((t-.83f)*7.45f));
    if(cradled)Render(assets.inlay,radius*turning,XMMatrixRotationZ(spin)*rotation,arbor);
    else Render(assets.needle,radius*turning,XMMatrixRotationZ(spin)*rotation,arbor,1.05f*turning);
    // The centre of the crystal is behind the decorated face. Keep the bloom above
    // the glass and keep depth testing so that the captain's fingers occlude it.
    Light(assets,Mix(position,arbor,signal),radius*(2.2f+.95f*flash),.34f+.59f*flash);
    if(flash>.001f)Light(assets,arbor,radius*.88f,1.03f*flash);
    for(int i=0;i<18;++i){
        const float age=t-.67f-.041f*i;
        if(age<0.f || age>.78f)continue;
        const float a=2.39996f*i;
        const auto dust=ShipLocalToWorld({.34f*std::cos(a),.98f-1.25f*age*age+.09f*std::sin(a),
            -.04f+.26f*std::sin(a)+age*.11f},story.pickup,story.pickupYaw);
        Render(assets.dust,.41f*std::sin(XM_PI*age/.78f),XMMatrixRotationY(a+.61f*age),dust);
    }
}

inline void Adrift(Props& assets,float t){
    using VoyageMotion::Set;
    auto p=Bind(t);
    const float drag=Fade(t,1.1f,1.95f);
    const float weary=Fade(t,1.58f,3.97f);
    const float notice=Fade(t,4.13f,5.18f);
    const float beat=t*1.73f+6.2f*(1.f-std::exp(-t*1.37f));
    const float wave=std::sin(beat),breath=std::sin(1.32f*t+.4f);
    p.positions[0]={0,0,0};
    Set(p,Bone::Hips,.09f*wave,.13f*breath,.06f*wave);
    Set(p,Bone::Spine,.097f*drag,.075f*wave);
    Set(p,Bone::Chest,-.26f+.14f*weary+.08f*breath,-.115f*notice,-.07f*wave);
    Set(p,Bone::Neck,-.14f+.24f*notice);
    Set(p,Bone::Head,-.13f+.38f*notice+.08f*breath,-.29f*notice,.08f*wave);
    for(int sign:{-1,1}){
        const bool left=sign<0;
        const float side=float(sign),kick=side*wave*(1.f-.66f*weary);
        const float sweep=std::sin(beat+.9f+side*1.34f);
        Set(p,left?Bone::LeftShoulder:Bone::RightShoulder,
            -.25f+.42f*sweep-.45f*(1.f-drag),side*.10f,
            side*(1.53f-.80f*weary+.36f*sweep));
        Set(p,left?Bone::LeftElbow:Bone::RightElbow,-.54f+.28f*wave,-.19f*side,.10f*side);
        Set(p,left?Bone::LeftWrist:Bone::RightWrist,.27f*sweep,.05f,.16f*side);
        Set(p,left?Bone::LeftHip:Bone::RightHip,-.49f-.42f*kick,.05f*side,side*(.15f+.04f*sweep));
        Set(p,left?Bone::LeftKnee:Bone::RightKnee,.65f+.32f*kick+.14f*breath);
        Set(p,left?Bone::LeftAnkle:Bone::RightAnkle,.19f+.105f*kick);
    }
    // Reach beyond the falling planks first. The compass answers on its own.
    const float pull=Fade(t,1.45f,2.95f);
    const float curl=Fade(t,4.65f,7.61f);
    const float glance=Fade(t,1.1f,2.3f)-2.f*Fade(t,2.7f,4.2f)+Fade(t,5.f,6.8f);
    Set(p,Bone::Head,.06f+.35f*notice-.23f*Fade(t,6.3f,7.6f),.55f*glance,.06f*wave);
    Reach(p,{-.98f+.10f*curl,1.48f+.13f*wave-.31f*curl,.15f+.33f*curl},pull,.20f);
    Reach(p,{1.04f-.23f*curl,1.61f-.12f*wave+.31f*curl,.21f+.33f*curl},Fade(t,2.1f,3.65f),.15f,true);
    const auto pose=EvaluateCubeRigModelPose(p);
    const auto feet=Castaway();
    const float unit=.64f;
    const float tumble=1.f-Fade(t,.38f,2.16f);
    const auto world=XMMatrixTranslation(0,-1,0)*XMMatrixScaling(unit,unit,unit)*
        XMMatrixRotationRollPitchYaw(-.67f*tumble-.074f*breath,.15f*wave-.07f+Becoming::heading(t),-.60f*tumble+.078f*wave)*
        XMMatrixTranslation(feet.x,feet.y+unit,feet.z);
    const float a=Becoming::age();
    story.compassLight={};
    AddCubeRigRigidBodyObjects(g_captainCubeRigMeshes,pose,world);
    const float wake=Fade(t,4.13f,5.61f)*(1.f-Fade(a,.378f,.752f));
    if(wake<=0.f)return;
    const auto pocket=GullhookArt::Studio::Below(GullhookArt::Bell)
        ?XMLoadFloat4x4(&GullhookArt::Studio::lost[GullhookArt::Bell].hips)
        :pose.nodes[size_t(Bone::Hips)]*world;
    // The pendant pulls free at the belt before Bell folds his far arm.
    // Keep it between his forearms even after an arbitrary wait for G.
    const float draw=Fade(t,4.523f,5.619f);
    const float answer=Fade(a,.051f,.606f);
    const auto seat=Mix({-0.218f,0.047f,0.249f},{-0.030f,0.178f,0.250f},draw);
    auto at=Point(pocket,{seat.x,seat.y,seat.z+0.244f*answer});
    const auto& carry=GullhookArt::Studio::pendant;
    const bool held=std::abs(carry.time-t)<.003f;
    if(held)at=Mix(at,carry.center,carry.carry);
    const auto& trace=GullhookArt::Studio::AirPocket::track[GullhookArt::Bell].recent;
    if(a>=0.f && std::abs(trace.t-t)<.01f){
        auto heart=trace.v[GullhookArt::Studio::AirPocket::Chest];
        at=Mix(at,heart,held?Fade(a,.157f,.536f):answer);
    }
    const float pulse=.83f+.17f*std::sin((t-3.8f)*5.f)+Fade(a,.012f,.484f)*1.2f;
    // Keep the engraved face readable until the gold answers his gaze.
    const float flare=Fade(a,.175f,.446f);
    story.compassLight={at.x,at.y,at.z,wake*pulse*(.494f+.548f*flare)};
    // The solid rim has already dissolved when the light reaches his coat.
    const float rim=Fade(t,4.13f,5.61f)*(1.f-Fade(a,0.226f,0.398f));
    const auto spin=held?XMMatrixRotationQuaternion(XMLoadFloat4(&carry.turn)):
        XMMatrixRotationY(-.49f)*XMMatrixRotationZ(.063f*wave);
    Render(assets.compass,(held?carry.radius:.055f)*rim,spin,at);
    Light(assets,at,(.254f+.204f*answer)*wake*pulse,(.194f+.247f*answer+.565f*flare)*wake);
    Light(assets,at,.145f*wake,(.23f+1.11f*flare)*wake*pulse);
    for(int i=0;i<12;++i){
        const float radial=i*2.4f;
        const float age=std::fmod((t-3.8f)*.72f+i*.127f,1.f);
        const auto scatter=XMVector3TransformNormal(XMVectorSet(.23f*std::cos(radial+age)*age,
            .45f*age,.18f*age*std::sin(radial),0.f),pocket);
        XMFLOAT3 spark;
        XMStoreFloat3(&spark,XMLoadFloat3(&at)+scatter);
        Light(assets,spark,.021f*wake,std::sin(age*XM_PI)*wake);
    }
}
} // namespace TideCompass

inline void AddTalisman(){
    if(!Active() || !g_renderer.device)return;
    CubeRigNativeDisplayScope scope(false);
    if(Immersion()){
        TideCompass::Adrift(TideCompass::Models(),FallSeconds());
    }else if(Stage()==5 && PickupAge()>=0.f && PickupAge()<2.4f){
        TideCompass::Stow(TideCompass::Models(),PickupAge());
    }else if(Stage()==4 && Cove::route.shrineOpen && Cove::Valid()){
        auto& assets=TideCompass::Models();
        const auto position=TideCompass::AboveAltar();
        TideCompass::Render(assets.compass,.172f,
            XMMatrixRotationRollPitchYaw(-.10f,XM_PI+.51f*std::sin(g_game.timeSeconds*1.2f),.14f),
            position);
        TideCompass::Light(assets,position,.55f,.58f+.13f*std::sin(3.8f*g_game.timeSeconds));
    }
}
} // namespace PiratePrologue
