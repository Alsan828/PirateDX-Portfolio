#pragma once
namespace Studio {
// Act only on the flow director's live, playable exchange. Every pass
// reads the same sampled chapter state and leaves the clocks untouched.
inline bool AtSea(){
    return Tidebreak::Exchange() && !PiratePrologue::Auto();
}
inline Balance::Pressure ReadPressure(Id id){
    if(!AtSea())return {};
    const auto& ship=Tidebreak::duel;
    return Balance::Resolve(id==Bell?0.f:id==Joe?.052f:.012f,Tidebreak::Shelter::span,
        ship.guard.cover,ship.shock,ship.turn,ship.frame.lean,ship.rollImpulse,ship.kick,ship.lastSide);
}
inline void Relay(const Library& m,Pose& p,Id id,const Balance::Pressure& r){
    if(!AtSea())return;
    // Roll the shoulders into the swell. Do not tilt the horizon with the torso.
    const float load=id==Bell?.62f:.32f;
    Gaze(m,p,XMQuaternionRotationRollPitchYaw(load*(.165f*r.shelter-.019f*r.impact),
        (id==Bell?.14f:.041f)*r.turn*(1.f-.75f*r.shelter),-.21f*r.lean));
    if(!PiratePrologue::Review())return;
    static const bool log=TownEnvironmentFlag(L"PIRATEDX_STUDIO_DECK_TRACE",false);
    if(!log)return;
    static float last[3]={-10.f,-10.f,-10.f};
    const auto now=Total();
    if(now==last[id])return;
    last[id]=now;
    const auto hx=p.bone[m.Joint("head")].p;
    const auto cx=p.bone[m.Joint("pelvis")].p;
    char line[259]{};
    std::snprintf(line,sizeof line,"%s %.6f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.5f %.5f %.5f %.5f",
        names[id],now,r.turn,r.lean,r.shelter,r.elbows,r.impact,r.side,g_game.shipRudder,
        XMVectorGetX(hx),XMVectorGetY(hx),XMVectorGetZ(hx),XMVectorGetY(cx));
    WriteRuntimeDiagnostic("studio_deck",line);
}
inline float SoleLift(const XMMATRIX& world){return ScaleOf(world)*(.03f/.66f);}
inline XMMATRIX SetFeet(XMMATRIX world){
    world.r[3]=XMVectorSetY(world.r[3],XMVectorGetY(world.r[3])+SoleLift(world));
    return world;
}
inline bool DeckFrame(XMMATRIX& world,Id id){
    const auto hull=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    const auto local=world*XMMatrixInverse(nullptr,hull);
    auto mark=local.r[3];
    const float x=XMVectorGetX(mark)/kFixedShipAssetScale;
    const float z=XMVectorGetZ(mark)/kFixedShipAssetScale;
    const bool port=std::abs(x+.74f)<.12f && std::abs(z-1.36f)<.12f;
    const bool starboard=std::abs(x-.76f)<.12f && std::abs(z+1.45f)<.12f;
    if(!port && !starboard)return false;
    if(id==Lola && starboard)
        mark+=XMVectorSet(-.128f,-.000514f,.089f,0)*kFixedShipAssetScale;
    const float yaw=std::atan2(XMVectorGetX(local.r[2]),XMVectorGetZ(local.r[2]));
    const float unit=ScaleOf(world);
    world=XMMatrixScaling(unit,unit,unit)*XMMatrixRotationY(yaw)*XMMatrixTranslationFromVector(mark)*hull;
    return true;
}
// The authored helmsman's plate is parametrized by radians rather than elapsed time.
// Ship and captain read the same value from the same update. Sway and gaze have their own clocks.
inline bool Steer(Library& m,Pose& p,const CubeRigModelPose& cube,XMMATRIX& world){
    const auto* arc=m.Find("WheelArc");
    if(!arc)return false;
    const auto hull=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
    const auto local=XMVector3TransformCoord(XMVectorSet(0,4.24f*kFixedShipAssetScale,-4.48f*kFixedShipAssetScale,1),
        hull*XMMatrixInverse(nullptr,world));
    if(!XMVector4InBounds(local,XMVectorSet(1,2,2,2)))return false;
    const float turn=.075f*std::sin(g_game.timeSeconds*1.82f)+g_game.shipRudder*.41f;
    const float u=Clamp01(.5f+turn/1.05f),clock=Total();
    Sample(m,p,arc,u*arc->Span());
    constexpr float unit=.66f*kCaptainVisualScale;
    world=XMMatrixScaling(unit,unit,unit)*XMMatrixTranslation(0,3.56f*kFixedShipAssetScale,
        -4.48f*kFixedShipAssetScale-unit*.621f)*hull;
    const int head=m.Joint("head");
    Pose breath;
    auto chest=XMVectorZero();
    const float scan=.851f*clock+.41f*std::sin(clock*.47f)+.17f*std::sin(.81f*clock);
    float attention=0.f;
    if(Sample(m,breath,m.Find("AtTheWheel"),scan)){
        const auto line=DeckClock();
        const char* greeting=line.chapter==1?"Answer":line.chapter==3?"Signal":nullptr;
        if(greeting){
            const float age=line.seconds-(line.chapter==1?45.19f:3.51f);
            const float last=line.chapter==1?4.2f:3.2f;
            attention=Window(age,0,.44f,last-.499f,last);
            if(attention>0.f){
                Pose cue;
                if(Sample(m,cue,m.Find(greeting),age)){
                    // Keep the captain's load on the rim while his attention
                    // passes from the water to a crew member and back.
                    ChainMix(m,breath,cue,attention,StoryParents(m));
                    for(const char* label:{"MouthRound","MouthWide","JawOpen","LowerLipIn","TongueLift","LipPress"}){
                        const int k=m.Index(label);
                        if(k>=0)breath.value[k]*=1.f-attention;
                    }
                }
            }
        }
        for(size_t k=0;k<m.keys.size();++k){
            if(std::string_view(m.keys[k].label).find("Grip.")==0)continue;
            if(std::string_view(m.keys[k].label).find("Wheel.")==0)continue;
            if(std::string_view(m.keys[k].label).find("Palm.")==0)continue;
            p.value[k]=breath.value[k];
        }
        const int neck=m.Joint("neck_01");
        const float freedom=std::clamp(.812f-.268f*std::abs(g_game.shipRudder)+.12f*attention,.45f,1.f);
        if(neck>=0 && head>=0){
            const auto delta=XMQuaternionMultiply(XMQuaternionConjugate(p.bone[neck].q),breath.bone[neck].q);
            Gaze(m,p,delta,freedom);
            const auto k=XMQuaternionMultiply(XMQuaternionConjugate(p.bone[head].q),breath.bone[head].q);
            const auto shift=BlendRotation(XMQuaternionIdentity(),k,freedom);
            const auto pivot=p.bone[head].p;
            for(size_t j=0;j<m.joints.size();++j)if(m.joints[j].source==5)
                Balance::Rebase(p.bone[j],pivot,pivot,shift);
        }
        // Move the plume in the current skull frame, independent of the rim angle.
        const auto warp=XMQuaternionMultiply(XMQuaternionConjugate(breath.bone[head].q),p.bone[head].q);
        for(size_t k=0;k<m.joints.size();++k){
            if(m.joints[k].source==5 && int(k)!=head){
                auto& j=p.bone[k];const auto& b=breath.bone[k];
                j.p=p.bone[head].p+XMVector3Rotate(b.p-breath.bone[head].p,warp);
                j.q=XMQuaternionMultiply(b.q,warp);
            }
        }
        const float air=std::sin(clock*2.13f);
        chest=XMVectorSet(.003f*std::sin(clock*1.25f),.006f*air,.004f*air,0);
    }
    const auto press=ReadPressure(Bell);
    Balance::Helm(m,p,press,chest);
    Attend(m,p,cube,.37f+.145f*attention+.142f*press.shelter);
    Relay(m,p,Bell,press);
    Gaze(m,p,XMQuaternionRotationRollPitchYaw(.015f*std::sin(1.37f*clock),.032f*std::sin(2.03f*clock),-.063f*turn));
    return true;
}
struct GemFrame { XMFLOAT3 at;XMFLOAT4 rotation;float size; };
static_assert(sizeof(GemFrame)==32);
inline const GemFrame* CompassTrack(){
    static const std::vector<GemFrame> stream=[](){
        std::ifstream input("Gullhook/Sunstone.ghc",std::ios::binary);
        uint32_t tag[2]{};
        if(!input.read(reinterpret_cast<char*>(tag),8) || tag[0]!=0x31434847u || tag[1]!=217)return std::vector<GemFrame>{};
        std::vector<GemFrame> v(tag[1]);
        if(!input.read(reinterpret_cast<char*>(v.data()),std::streamsize(v.size()*sizeof(GemFrame))))v.clear();
        return v;
    }();
    return stream.empty()?nullptr:stream.data();
}
inline bool HasRelic(){
    return Enabled() && Get(Compass).mesh.indexCount && Load(Bell) && Load(Bell)->Find("ReadDial") && CompassTrack()!=nullptr;
}
inline void PlaceRelic(float age,const XMMATRIX& actor,XMFLOAT3& position,XMMATRIX& angle,float& radius){
    if(!HasRelic())return;
    const float t=std::min(216.f,90.f*std::max(0.f,age));
    const unsigned k=std::min(unsigned(t),215u);
    const float f=t-k;
    const auto& a=CompassTrack()[k];const auto& b=CompassTrack()[k+1];
    const float move=Rise(age,.035f,.525f);
    const auto world=SetFeet(actor);
    const auto local=XMVectorLerp(XMLoadFloat3(&a.at),XMLoadFloat3(&b.at),f);
    XMStoreFloat3(&position,XMVectorLerp(XMLoadFloat3(&position),XMVector3TransformCoord(local,world),move));
    const auto rotation=BlendRotation(XMLoadFloat4(&a.rotation),XMLoadFloat4(&b.rotation),f);
    const auto end=XMQuaternionMultiply(rotation,XMQuaternionRotationRollPitchYaw(0,g_game.captainYaw,0));
    angle=XMMatrixRotationQuaternion(BlendRotation(XMQuaternionRotationMatrix(angle),end,move));
    radius+=((a.size+f*(b.size-a.size))*ScaleOf(world)/2.38f-radius)*move;
    if(move>.83f)groundLight.RestOnPalm(position,angle,radius*2.38f);
}
} // Studio
