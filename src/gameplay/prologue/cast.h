#pragma once
// R12 performance, R11 cooked models. Keep simulation, pose sampling, actors, sockets and saves owned by the existing game.
namespace PiratePrologue { inline float InvestigationAge(); }
namespace GullhookArt {
enum Id { Bell, Joe, Lola, Rex, Raider, Guardian, Ring, Compass, Count };
constexpr const char* names[]={"BELL","JOE","LOLA","REX","GRUNT","GH01","GH02","GH03"};
#include "surface.h"
#include "ponytail.h"
struct Frame {
    RenderMesh mesh;
    std::shared_ptr<AuthoredMeshSurface> surface,contour;
};
struct Model {
    bool tried=false;
    uint64_t stamp=0;
    RenderMesh mesh;
    std::vector<Record> bind;
    Surface topology;
    std::vector<XMFLOAT3> contourNormals;
    Ponytail ponytail;
    std::shared_ptr<AuthoredMeshSurface> surface;
    std::vector<Frame> pool;
    size_t offset=0;
};
inline Model models[Count];
inline ID3D11Device* device=nullptr;
#include "studio_asset.h"
#include "studio_groundlight.h"
namespace Studio {
struct CaptureCost {
    double ms=0.;
    unsigned actors=0, lens[3]{}, triangles=0;
};
inline CaptureCost cost;
struct ActingScope {
    using Clock=std::chrono::steady_clock;
    static bool Enabled(){
        static const bool allow=PiratePrologue::Review() && GetEnvironmentVariableW(L"PIRATEDX_STUDIO_TIMINGS",nullptr,0);
        return allow;
    }
    Clock::time_point start;
    ActingScope(){ if(Enabled()){start=Clock::now();++cost.actors;} }
    ~ActingScope(){ if(Enabled())cost.ms+=std::chrono::duration<double,std::milli>(Clock::now()-start).count(); }
};
}

inline void ResetDevice() {
    if(device==g_renderer.device.Get())return;
    for(auto& m:models)m=Model{};
    Studio::groundLight.buffer.Reset();
    Studio::Drop();
    device=g_renderer.device.Get();
}
inline void Begin() {
    ResetDevice();
    for(auto& m:models)m.offset=0;
    Studio::StartFrame();
    Studio::groundLight.Clear();
    Studio::cost=Studio::CaptureCost{};
}
inline ComPtr<ID3D11Buffer> Stream(UINT bytes,bool dynamic,const void* data=nullptr) {
    D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    d.Usage=dynamic?D3D11_USAGE_DYNAMIC:D3D11_USAGE_IMMUTABLE;
    d.CPUAccessFlags=dynamic?D3D11_CPU_ACCESS_WRITE:0;
    D3D11_SUBRESOURCE_DATA init{};init.pSysMem=data;
    ComPtr<ID3D11Buffer> buf;
    ThrowIfFailed(device->CreateBuffer(&d,data?&init:nullptr,&buf),"Gullhook stream");
    return buf;
}
inline ComPtr<ID3D11ShaderResourceView> MapTexture(std::ifstream& in,UINT side,UINT height) {
    std::vector<D3D11_SUBRESOURCE_DATA> levels;
    std::vector<unsigned char> rgba(side*height*6);
    size_t off=0;
    for(UINT w=side,h=height;;w=std::max(1u,w/2),h=std::max(1u,h/2)){
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=rgba.data()+off;data.SysMemPitch=w*4;
        levels.push_back(data);off+=w*h*4;
        if(w==1 && h==1)break;
    }
    in.read(reinterpret_cast<char*>(rgba.data()),off);
    if(!in)throw std::runtime_error("Incomplete model texture");
    D3D11_TEXTURE2D_DESC td{};td.Width=side;td.Height=height;td.MipLevels=UINT(levels.size());
    td.ArraySize=td.SampleDesc.Count=1;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    td.Usage=D3D11_USAGE_IMMUTABLE;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> tex;ComPtr<ID3D11ShaderResourceView> view;
    ThrowIfFailed(device->CreateTexture2D(&td,levels.data(),&tex),"Gullhook map");
    ThrowIfFailed(device->CreateShaderResourceView(tex.Get(),nullptr,&view),"Gullhook map view");
    return view;
}
inline ComPtr<ID3D11ShaderResourceView> CastBC7(std::ifstream& in) {
    uint32_t size[2]{};
    Studio::Block(in,size,2);
    const UINT w=size[0],h=size[1];
    if(w<512 || w>8192 || h!=w+w/8 || w%32 || h%4)throw std::runtime_error("Bad PD12 map size");
    std::vector<D3D11_SUBRESOURCE_DATA> levels;
    // Allocate once because each D3D11_SUBRESOURCE_DATA holds a direct pointer.
    std::vector<unsigned char> bytes(size_t(w)*h*3/2+512);
    size_t used=0;
    for(UINT x=w,y=h;;x=std::max(1u,x/2),y=std::max(1u,y/2)){
        const UINT pitch=16*((x+3)/4),length=pitch*((y+3)/4);
        if(length>bytes.size()-used)throw std::runtime_error("PD12 mip extent");
        D3D11_SUBRESOURCE_DATA sub{};sub.pSysMem=bytes.data()+used;sub.SysMemPitch=pitch;sub.SysMemSlicePitch=length;
        levels.push_back(sub);used+=length;
        if(x==1&&y==1)break;
    }
    Studio::Block(in,bytes.data(),used);
    D3D11_TEXTURE2D_DESC td{};td.Width=w;td.Height=h;td.MipLevels=UINT(levels.size());
    td.ArraySize=td.SampleDesc.Count=1;td.Format=DXGI_FORMAT_BC7_UNORM;
    td.Usage=D3D11_USAGE_IMMUTABLE;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> texture;ComPtr<ID3D11ShaderResourceView> view;
    ThrowIfFailed(device->CreateTexture2D(&td,levels.data(),&texture),"Gullhook BC7");
    ThrowIfFailed(device->CreateShaderResourceView(texture.Get(),nullptr,&view),"Gullhook BC7 view");
    return view;
}
inline Model& Get(Id id) {
    ResetDevice();auto& model=models[id];
    if(model.tried||!device)return model;
    model.tried=true;
    try {
        std::ifstream in(std::string("Gullhook/")+names[id]+".pdx",std::ios::binary);
        uint32_t header[4]{};
        in.read(reinterpret_cast<char*>(header),sizeof header);
        const bool compressed=header[0]==0x32314450u;
        const bool atlas=header[0]==0x31314450u;
        const auto nv=header[1],ni=header[2],side=atlas?(header[3]&0xffffu):header[3];
        const auto height=atlas?(header[3]>>16):side;
        if(!in||nv<3||nv>65535||!ni||ni%3||ni>300000)throw std::runtime_error("Bad model header");
        if(compressed){
            if(header[3]!=3 || id>Raider)throw std::runtime_error("Bad PD12 subject");
            Studio::Block(in,&model.stamp,1);
        }else if((!atlas&&header[0]!=0x30314450u)||(side!=1024&&side!=2048)||height<side||height>side*2)
            throw std::runtime_error("Bad PD10 or PD11 map");
        CpuMesh cpu;cpu.indices.resize(ni);std::vector<Record> bind(nv);
        in.read(reinterpret_cast<char*>(bind.data()),nv*sizeof(Record));
        in.read(reinterpret_cast<char*>(cpu.indices.data()),ni*2);
        if(!in||*std::max_element(cpu.indices.begin(),cpu.indices.end())>=nv)throw std::runtime_error("Invalid model indices");
        std::vector<AuthoredNormalTangent> basis;basis.reserve(nv);cpu.vertices.reserve(nv);
        for(const auto& v:bind) {
            if(!(v.joint>=0&&v.joint<24&&v.adjacent>=0&&v.adjacent<24&&v.blend>=0&&v.blend<=1))
                throw std::runtime_error("Invalid rig");
            cpu.vertices.push_back({v.xyz,{1,1,1,1},v.uv,{0,0}});
            basis.push_back({v.normal,v.tangent});
        }
        auto surface=std::make_shared<AuthoredMeshSurface>();
        for(auto& view:surface->textures)view=compressed?CastBC7(in):MapTexture(in,side,height);
        if(compressed && in.peek()!=std::ifstream::traits_type::eof())throw std::runtime_error("PD12 trailing bytes");
        surface->baseAlpha=1;surface->physicalLighting=true;
        surface->illustratedSubject=id<=Raider && !GetEnvironmentVariableW(L"PIRATEDX_CLASSIC_CAST",nullptr,0);
        surface->surface={1,1,id<=Raider?.59f:.74f,0};
        surface->portraitDetail=id==Compass;
        surface->modelIndirectGain=id==Compass?4.2f:id==Guardian?2.f:2.65f;
        if(id==Compass)surface->emission={.052f,.03f,.007f,0};
        surface->normalTangentBuffer=Stream(UINT(nv*sizeof(AuthoredNormalTangent)),false,basis.data());
        if(id<=Raider){
            model.topology.Init(bind,cpu.indices,id==Lola);
            // Split UVs and material edges must use one extrusion direction.
            auto& smooth=model.contourNormals;
            smooth.resize(model.topology.records.size());
            for(unsigned j=0;j<nv;++j){
                auto& dir=smooth[model.topology.groups[j]];
                XMStoreFloat3(&dir,XMLoadFloat3(&dir)+XMLoadFloat3(&bind[j].normal));
            }
            for(size_t j=0;j<smooth.size();++j){
                const auto sum=XMLoadFloat3(&smooth[j]);
                if(XMVectorGetX(XMVector3LengthSq(sum))>.0001f)XMStoreFloat3(&smooth[j],XMVector3Normalize(sum));
                else smooth[j]=bind[model.topology.records[j]].normal;
            }
        }
        auto mesh=CreateRenderMesh(std::move(cpu));
        mesh.authoredSurface=surface;
        model.bind=std::move(bind);model.mesh=std::move(mesh);model.surface=std::move(surface);
        WriteRuntimeDiagnostic("gullhook_asset",names[id]);
    }catch(const std::exception& e){
        WriteRuntimeDiagnostic("gullhook_fallback",(std::string(names[id])+" "+e.what()).c_str());
    }
    return model;
}
inline bool Has(Id i){return Get(i).mesh.indexCount!=0;}
inline void Prop(WorldIslandInstance& instance,Id id,XMFLOAT3 origin,float height,float z,float scale){
    if(!Has(id))return;
    Object o;o.mesh=Get(id).mesh;o.position={origin.x,origin.y+height,origin.z+z};
    o.rotation.y=XM_PI;o.scale={scale,scale,scale};instance.objects.push_back(std::move(o));
}
inline Id Role(const HumanVisualMeshes& parts){
    if(&parts==&g_captainCubeRigMeshes)return Bell;
    if(&parts==&g_enemyCubeRigMeshes)return Raider;
    for(size_t i=0;i<2;i++)
        if(&parts==&g_crewCubeRigMeshes[i]||&parts==&g_crewCubeRigMeshes[g_crewCubeRigMeshes.size()-2+i])
            return i==0?Joe:Lola;
    return Count;
}
// Same landmark pairs as tools/tripo/r11/weights.py. Keep clip translations
// on the root, hips and sockets. Remap the bone lengths BEFORE IK and FK.
struct Landmarks { float shoulder, hip; };
constexpr Landmarks figures[]={{.238f,.119f},{.218f,.113f},{.190f,.105f},{.243f,.124f},{.225f,.115f}};
inline float CrewSize(int i){return kCaptainVisualScale*(i==0?.967f:.915f);}
inline void Fit(CubeRigPose& p, Id role, bool bind=false) {
    if(role>Raider)return;
    auto& pos=p.positions;
    pos[2]={0,.18f,0};pos[3]={0,.20f,0};
    pos[4]={0,.185f,0};pos[5]={0,.125f,0};
    const auto f=figures[role];
    // Preserve the Tripo bind landmarks. Move the animation hip pivot up
    // through the belt and share that length across the two leg segments.
    // The neutral ankle and hand sockets stay at their original heights.
    const float rise=bind?0.f:(role==Bell?.025f:role==Joe?.019f:role==Lola?.021f:.011f);
    const float width=f.shoulder*(bind?1.f:role==Bell?.974f:role==Joe?1.035f:role==Lola?.969f:1.f);
    for(int side=0;side<2;++side){
        const int c=6+5*side,h=16+4*side;
        const float sign=side?1.f:-1.f;
        pos[c]={sign*.62f*width,.158f,.02f};
        pos[c+1]={sign*.38f*width,-.030f,0};
        pos[c+2]={0,-.311f,0};pos[c+3]={0,-.292f,.03f};
        pos[h]={sign*f.hip,-.08f+rise,0};
        // Keep the canonical shin axis for the analytic knee solver.
        const float shin=1.f+.44f*rise/.38470768f;
        pos[h+1]={0,-.41f-.56f*rise,0};pos[h+2]={0,-.38f*shin,.06f*shin};
    }
}
inline void Retarget(CubeRigPose& p,Id role){
    if(role>Raider)return;
    Fit(p,role);
    // The broad legacy shoulders compensated for inward pointing idle arms.
    // Ease that compensation out towards a raised arm or a reach across the body.
    for(int j:{7,12}){
        XMVECTOR q=XMLoadFloat4(&p.rotations[j]);
        const float sign=j==7?-1.f:1.f;
        const auto down=XMVector3Rotate(XMVectorSet(0,-1,0,0),q);
        const float free=SmoothStep01(Clamp01((-XMVectorGetY(down)-.48f)/.42f));
        const float correction=std::clamp(.080f-sign*XMVectorGetX(down),0.f,.20f);
        const auto relax=XMQuaternionRotationRollPitchYaw(0,0,sign*free*correction);
        XMStoreFloat4(&p.rotations[j],XMQuaternionNormalize(XMQuaternionMultiply(q,relax)));
    }
}
inline void Adapt(CubeRigPose& p,Id role){
    if(PiratePrologue::Active() && role<=Raider && Has(role))Retarget(p,role);
}
// Hold the arms forward at the helm. Small, opposing elbow movements
// absorb the motion instead of swinging the arms in the walking idle.
inline void CaptainPose(CubeRigPose& p,float clock,const XMMATRIX& actor){
    if(!PiratePrologue::Active() || !Has(Bell))return;
    const auto stage=PiratePrologue::Stage();
    auto turn=[&](int i,float pitch,float yaw=0,float roll=0){
        const auto delta=XMQuaternionRotationRollPitchYaw(pitch,yaw,roll);
        auto& q=p.rotations[i];
        XMStoreFloat4(&q,XMQuaternionNormalize(XMQuaternionMultiply(XMLoadFloat4(&q),delta)));
    };
    if(stage==3 && g_game.mode==PlayerMode::IslandWalk){
        const float look=PiratePrologue::story.inspectTrail;
        turn(2,.135f*look);turn(3,.105f*look,-.09f*look);
        turn(4,.15f*look);turn(5,.32f*look,-.13f*look);
        return;
    }
    if(stage==5 && PiratePrologue::Auto()){
        const float now=PiratePrologue::Elapsed();
        const auto rise=[&](float a,float b){return SmoothStep01(Clamp01((now-a)/(b-a)));};
        const float look=rise(4.7f,5.37f)*(1-rise(6.2f,6.95f));
        const float quake=rise(6.22f,6.53f)*(1-rise(8.05f,9.28f));
        turn(2,.111f*quake,-.14f*look);turn(3,0,-.31f*look,-.05f*quake);
        turn(4,-.092f*quake,-.18f*look);turn(5,-.16f*quake,-.59f*look+.32f*quake);
        return;
    }
    if(g_game.mode!=PlayerMode::ShipSteering || stage>6)return;
    const auto line=PiratePrologue::DeckClock();
    const float t=line.seconds;
    const float cue=line.chapter==3?t:-20.f;
    const float reply=line.chapter==3?SmoothStep01(Clamp01(cue-6.4f))*SmoothStep01(Clamp01(13.75f-cue)):0.f;
    const auto beat=[](float x,float duration){
        const float phase=Clamp01(x/duration);
        return std::sin(phase*XM_PI)*std::sin(phase*XM_2PI);
    };
    const float nod=line.chapter==3?beat(cue-8.39f,1.17f):line.chapter==1?beat(t-9.86f,.92f):0.f;
    // Look across the deck first. Let the chest follow the glance, then
    // return attention to the horizon while the hand IK stays on the rim.
    const auto listen=[&](float at){
        auto hold=[&](float a,float b){
            return SmoothStep01(Clamp01((at-a)*2.1f))*SmoothStep01(Clamp01((b-at)*1.65f));
        };
        if(line.chapter==1)return -.17f*hold(5.90f,8.81f)+.18f*hold(9.05f,12.95f)
            -.21f*hold(16.15f,19.73f)-.28f*hold(42.16f,45.60f)-.22f*hold(48.95f,52.86f)
            -.16f*hold(54.05f,56.68f)+.25f*hold(57.87f,60.39f);
        if(line.chapter==2 || line.chapter==3){
            if(line.chapter==2)at-=27.f;
            return .26f*hold(-.16f,3.36f)-.24f*hold(3.44f,6.95f)+.12f*hold(9.68f,12.45f);
        }
        return 0.f;
    };
    const float gaze=listen(t),follow=listen(t-.18f);
    const float breath=.011f*std::sin(clock*2.13f);
    const float wry=line.chapter==1?beat(t-46.21f,1.12f):line.chapter==3?beat(cue-9.11f,.83f):0.f;
    const float shift=.036f*std::sin(clock*1.82f);
    turn(2,.07f,0,shift*.6f);
    turn(3,.055f+breath,-.052f*reply+.24f*follow,-shift*.35f);
    turn(4,-.05f,-.073f*reply+.21f*listen(t-.06f));
    turn(5,-.055f+.021f*std::sin(2.31f*clock)+.116f*nod-.060f*wry,
        -.172f*reply+.55f*gaze,.046f*reply-.09f*wry);
    if(stage==6){
        const float after=PiratePrologue::story.broadside==false?-30.f:t-PiratePrologue::story.victoryAt;
        const float alarm=SmoothStep01(Clamp01((after-4.52f)*.84f));
        const float duck=std::max(Tidebreak::DeckBrace(0.f),SmoothStep01(Clamp01((after-9.14f)*1.22f)));
        if(Tidebreak::Exchange() && !PiratePrologue::Auto()){
            const auto& ship=Tidebreak::duel;
            const float lean=ship.frame.lean-ship.rollImpulse*.1f;
            turn(2,0,0,lean);
            turn(3,0,.06f*ship.turn,-.31f*lean);
            turn(5,0,.19f*ship.turn*(1-duck),-.61f*lean);
        }
        turn(2,.098f+.25f*duck,.155f*alarm);
        turn(3,.189f*duck,.145f*alarm);
        turn(4,-.14f*alarm+.18f*duck,.178f*alarm);
        turn(5,-.11f*alarm+.241f*duck,.11f*alarm,-.07f*alarm);
    }
    if(OwnShipIsWarship())return;
    // Ship-local origin and rim from generate_ship_p0.py, using the same
    // visual transform as the deck. Preserve the actual gameplay position.
    const auto toRig=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw)*XMMatrixInverse(nullptr,actor);
    const auto hub=XMVector3TransformCoord(
        XMVectorSet(0,4.24f*kFixedShipAssetScale,-4.48f*kFixedShipAssetScale,1),toRig);
    if(!XMVector4InBounds(hub,XMVectorSet(1,2,2,2)))return;
    p.positions[0].z=XMVectorGetZ(hub)-.64f;
    p.positions[0].x=XMVectorGetX(hub);
    const auto pose=EvaluateCubeRigModelPose(p);
    for(int j:{7,12}){
        const float side=j==7?-1.f:1.f;
        const float angle=.64f+side*(.075f*std::sin(g_game.timeSeconds*1.82f)+g_game.shipRudder*.41f);
        const auto rim=hub+XMVector3TransformNormal(
            XMVectorSet(side*std::cos(angle),std::sin(angle),0,0)*(.36f*kFixedShipAssetScale),toRig);
        const auto palm=XMMatrixRotationX(-1.44f)*XMMatrixRotationY(-side*.17f);
        const auto goal=rim-XMVector3TransformNormal(XMVectorSet(-side*.044f,-.070f,.043f,0),palm);
        const auto reach=goal-pose.nodes[j].r[3];
        const auto axis=XMVector3Normalize(reach);
        const auto pole=XMVectorSet(side*(.42f+breath*2.f)+.16f*follow,-1,0,0);
        const auto outward=XMVector3Normalize(pole-axis*XMVector3Dot(axis,pole));
        const float a=.311f,b=std::sqrt(.292f*.292f+.03f*.03f);
        const float d=std::clamp(XMVectorGetX(XMVector3Length(reach)),.06f,a+b-.001f);
        const float along=.5f*(d+(a*a-b*b)/d);
        const auto elbow=axis*along+outward*std::sqrt(std::max(0.f,a*a-along*along));
        const auto aim=[&](int child,XMVECTOR target){
            const auto from=XMVector3Normalize(XMLoadFloat3(&p.positions[child]));
            const auto to=XMVector3Normalize(target);
            auto q=XMVectorSetW(XMVector3Cross(from,to),1.f+XMVectorGetX(XMVector3Dot(from,to)));
            return XMMatrixRotationQuaternion(XMQuaternionNormalize(q));
        };
        const auto upper=aim(j+1,elbow),lower=aim(j+2,axis*d-elbow);
        auto set=[&](int i,const XMMATRIX& world,XMMATRIX parent){
            parent.r[3]=XMVectorSet(0,0,0,1);
            const auto q=XMQuaternionRotationMatrix(world*XMMatrixTranspose(parent));
            XMStoreFloat4(&p.rotations[i],XMQuaternionNormalize(q));
        };
        set(j,upper,pose.nodes[j-1]);set(j+1,lower,upper);set(j+2,palm,lower);
    }
}
inline CubeRigModelPose Rest(Id role){
    CubeRigPose p{};
    for(auto& q:p.rotations)q={0,0,0,1};
    p.positions[1]={0,1,0};
    Fit(p,role,true);
    return EvaluateCubeRigModelPose(p);
}
#include "hand_anchor.h"
#include "studio_draw.h"
#include "studio_pose.h"
// The loading screen owns the disk reads. This is called only from a prologue
// launch, after the device and save have been prepared and before the first cut.
inline void PrepareEnsemble(){
    ResetDevice();
    if(!device || !Studio::Enabled() || GetEnvironmentVariableW(L"PIRATEDX_STUDIO_STREAM",nullptr,0))return;
    const auto begin=std::chrono::steady_clock::now();
    auto* captain=Studio::Load(Bell);
    if(!captain || captain->levels<3)return;
    unsigned actors=0,sets=0;
    for(const auto id:{Bell,Joe,Lola,Rex,Raider}){
        auto& actor=Get(id);
        auto* perf=Studio::Load(id);
        if(!perf || !actor.surface || actor.stamp!=perf->stamp)continue;
        auto& gpu=Studio::atlases[id];
        Studio::PrepareAtlas(*perf,gpu);
        for(size_t k=0;k<perf->ranges.size();++k){
            const auto level=perf->ranges[k].level;
            if(id==Raider && level==0)continue;
            Studio::Slot(gpu,*perf,actor,k,id==Raider && level==2?7:0);
        }
        ++actors;
    }
    Get(Compass);
    if(Nightwatch::Enabled()){
        using Nightwatch::Asset;
        for(auto id:{Asset::Bell,Asset::Interceptor,Asset::Rex,Asset::Leviathan,Asset::Sky}){
            auto& collection=Nightwatch::Load(id);
            if(collection.batches.empty())continue;
            for(auto& b:collection.batches)if(!b.links.empty()){
                b.used=0;
                Nightwatch::Acquire(b);
                if(id==Asset::Interceptor)Nightwatch::Acquire(b);
                b.used=0;
            }
            ++sets;
        }
    }
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    char line[128]{};
    std::snprintf(line,sizeof line,"actors=%u models=%u ms=%.3f",actors,sets,ms);
    WriteRuntimeDiagnostic("studio_warm",line);
}

inline bool Body(Id id,const CubeRigModelPose& pose,const XMMATRIX& actor,std::vector<Object>& output,int prop=-1,Studio::Cue cue={}){
    if(id==Count||!Has(id))return false;
    Studio::ActingScope timed;
    if(Studio::Body(id,pose,actor,output,prop,cue))return true;
    auto& m=Get(id);const auto nv=UINT(m.bind.size());
    if(m.offset==m.pool.size()){
        Frame frame;frame.surface=std::make_shared<AuthoredMeshSurface>(*m.surface);
        frame.mesh=m.mesh;frame.mesh.originalBufferPair.reset();frame.mesh.renderMeshLease.reset();
        frame.mesh.vertexBuffer=Stream(nv*sizeof(Vertex),true);
        frame.surface->normalTangentBuffer=Stream(nv*sizeof(AuthoredNormalTangent),true);
        if(frame.surface->illustratedSubject && !GetEnvironmentVariableW(L"PIRATEDX_NO_INK",nullptr,0)){
            frame.contour=std::make_shared<AuthoredMeshSurface>(*frame.surface);
            frame.contour->normalTangentBuffer=Stream(nv*sizeof(AuthoredNormalTangent),true);
            frame.contour->illustratedContour=true;
        }
        frame.mesh.authoredSurface=frame.surface;frame.mesh.localBoundsRadius=2.25f;
        frame.mesh.localBoundsMinY=-1.f;frame.mesh.localBoundsMaxY=3.f;
        m.pool.push_back(std::move(frame));
    }
    auto& frame=m.pool[m.offset++];
    // Stage lights follow the riders as the camera crosses the waterline.
    // The skinned slot may be reused on the next voyage. Reset it every frame.
    const bool cast=PiratePrologue::Active() && id<=Lola;
    const int scene=cast?PiratePrologue::Stage():-1;
    const float sun=scene>=8?Clamp01((PiratePrologue::Elapsed()-6.f)/5.f):0.f;
    const float fill=scene==7?1.f:scene==8?1.f-sun:0.f;
    frame.surface->modelIndirectGain=m.surface->modelIndirectGain+fill*3.1f;
    frame.surface->emission={.054f*fill,.063f*fill,.074f*fill,0};
    static const CubeRigModelPose rest[]={Rest(Bell),Rest(Joe),Rest(Lola),Rest(Rex),Rest(Raider)};
    Rigid skin[24];
    for(int j=0;j<24;j++){
        const auto inv=XMMatrixTranslationFromVector(XMVectorNegate(rest[id].nodes[j].r[3]));
        skin[j]=Rigid::From(inv*pose.nodes[j]);
    }
    const bool steering=id==Bell && g_game.mode==PlayerMode::ShipSteering &&
        PiratePrologue::Stage()<=6 && !OwnShipIsWarship();
    const auto line=PiratePrologue::DeckClock();
    auto hands=Grip::Pose(unsigned(id),line.chapter,line.seconds,PiratePrologue::Auto(),steering);
    if((id==Joe || id==Lola) && scene>=7){
        const auto& story=PiratePrologue::story;
        float attached=scene>7?1.f:SmoothStep01(Clamp01((PiratePrologue::Crest()-.08f)/1.56f));
        const float t=PiratePrologue::Elapsed()-story.surfAt;
        const float loose=scene>=8?SmoothStep01(Clamp01((PiratePrologue::Elapsed()-22.f)/6.f)):
            (story.returnBegan?SmoothStep01(Clamp01(t/2.6f))*(1.f-SmoothStep01(Clamp01((t-9.8f)/2.3f))):0.f);
        hands.left=.055f+attached*(.77f-(id==Joe?.64f:0.f)*loose);
        hands.right=.055f+attached*(.77f-(id==Lola?.64f:0.f)*loose);
    }
    if(CarriesProp(id,prop))hands=CarryFingers(id,hands,prop);
    const auto e=PiratePrologue::ExpressionAt(int(id));
    const FacePose poseFace{FaceChart::For(unsigned(id)),e.speech,e.smile,e.brow,e.blink};
    const float faceCode=poseFace.Code(unsigned(id));
    m.topology.Skin(m.bind,skin,hands,poseFace);
    if(id==Lola)m.ponytail.Follow(m.topology,m.bind,skin[5],PiratePrologue::Stage(),PiratePrologue::Elapsed());
    auto* ctx=g_renderer.context.Get();
    D3D11_MAPPED_SUBRESOURCE vb{},nb{};
    auto* vbuf=frame.mesh.vertexBuffer.Get();auto* nbuf=frame.surface->normalTangentBuffer.Get();
    if(FAILED(ctx->Map(vbuf,0,D3D11_MAP_WRITE_DISCARD,0,&vb)))return false;
    if(FAILED(ctx->Map(nbuf,0,D3D11_MAP_WRITE_DISCARD,0,&nb))){ctx->Unmap(vbuf,0);return false;}
    auto* dest=static_cast<Vertex*>(vb.pData);auto* normal=static_cast<AuthoredNormalTangent*>(nb.pData);
    unsigned record=0;
    for(const auto& v:m.bind){
        const auto index=m.topology.groups[record++];
        const auto rotation=m.topology.rotations[index];
        // Negative flag range reserved for this cast. Weight only head,
        // neck and hand regions, in bind space, not by world height.
        const float region=v.xyz.y>1.54f?Clamp01((v.xyz.y-1.54f)*12.5f):
            (v.joint==9 || v.joint==14 || v.joint==8 || v.joint==13)?Clamp01((1.105f-v.xyz.y)*6.f):0.f;
        const auto tint=poseFace.chart.Encode(v.xyz,faceCode);
        const float mask=poseFace.chart.Portrait(v.xyz,v.uv);
        Vertex vert{{},tint,v.uv,{-mask,-20.f-region}};
        vert.position=m.topology.points[index];
        AuthoredNormalTangent basis;
        XMStoreFloat3(&basis.normal,XMVector3Rotate(XMLoadFloat3(&v.normal),rotation));
        XMStoreFloat4(&basis.tangent,XMVector3Rotate(XMLoadFloat4(&v.tangent),rotation));
        basis.tangent.w=v.tangent.w;
        *dest++=vert;*normal++=basis;
    }
    ctx->Unmap(nbuf,0);ctx->Unmap(vbuf,0);
    Object obj;obj.mesh=frame.mesh;SetObjectWorldOverride(obj,actor);
    output.push_back(obj);
    if(frame.contour){
        D3D11_MAPPED_SUBRESOURCE map{};
        auto* directions=frame.contour->normalTangentBuffer.Get();
        if(SUCCEEDED(ctx->Map(directions,0,D3D11_MAP_WRITE_DISCARD,0,&map))){
            auto* out=static_cast<AuthoredNormalTangent*>(map.pData);
            for(size_t i=0;i<m.bind.size();++i){
                const auto j=m.topology.groups[i];
                const auto dir=XMVector3Rotate(XMLoadFloat3(&m.contourNormals[j]),m.topology.rotations[j]);
                XMStoreFloat3(&out[i].normal,dir);
                out[i].tangent={1,0,0,1};
            }
            ctx->Unmap(directions,0);
            obj.mesh.authoredSurface=frame.contour;
            obj.excludeFromWaterReflection=true;
            obj.directionalShadowDisabled=true;
            output.push_back(std::move(obj));
        }
    }
    return true;
}
}
