#pragma once
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
// Runtime stream for the assembled fleet and the two Tripo forms. Immutable
// indices and maps are shared. Moving surfaces have per-instance buffers.
namespace Nightwatch {
enum class Asset : unsigned { Bell, Interceptor, Rex, Leviathan, Sky, Count };
constexpr const char* files[]={"Bell","Interceptor","Rex","Leviathan","Sky"};
enum class Material : unsigned { Plain,Hull,Wood,Rope,Wheel,Sail,Flag,Lantern,Sea,Sky,Hem };
inline constexpr unsigned SkyMotorCount=96;
inline bool Skin(Material m){return m==Material::Sea||m==Material::Sky;}
inline bool Canvas(Material m){return m==Material::Sail||m==Material::Flag||m==Material::Hem;}
struct Sample {XMFLOAT3 p,n;XMFLOAT4 t;XMFLOAT2 uv;};
struct Link { std::uint8_t id[4],weight[4]; };
struct Frame {
    RenderMesh mesh;
    std::shared_ptr<AuthoredMeshSurface> surface;
    ComPtr<ID3D11UnorderedAccessView> moving[2];
};
struct Batch {
    Material kind{};
    RenderMesh base;
    std::vector<Sample> points;
    std::vector<Link> links;
    std::vector<Frame> frames;
    ComPtr<ID3D11ShaderResourceView> chart;
    bool chartAttempt=false;
    unsigned checks=0;
    size_t used=0;
};
// Match only immutable views with an identical format, extent and complete
// mip chain. No CPU payload is kept. Maps have the same device lifetime as
// their source collection, including reset and failed asset loads.
using View=ComPtr<ID3D11ShaderResourceView>;
struct MapEntry {
    unsigned extent,format,mips;
    std::array<unsigned char,32> hash;
    View view;
};
struct Collection {
    std::vector<Batch> batches;
    std::vector<MapEntry> maps;
    unsigned shared=0;
    std::uint64_t sharedBytes=0;
    bool attempted=false;
};
inline Collection assets[unsigned(Asset::Count)];
inline ID3D11Device* owner=nullptr;
inline bool Enabled(){
    static const bool disabled=GetEnvironmentVariableW(L"PIRATEDX_REVIEW_ORIGINAL_MESH",nullptr,0)>1;
    return !disabled && (PiratePrologue::Active() || Tidebreak::Active());
}
inline void ResetStreams();
inline void Reset(){
    ResetStreams();
    for(auto& a:assets)a=Collection{};
    owner=g_renderer.device.Get();
}
inline void Begin(){
    if(owner!=g_renderer.device.Get())Reset();
    for(auto& a:assets)for(auto& b:a.batches)b.used=0;
}
template<class T> inline void Read(std::ifstream& f,T* p,size_t count=1){
    if(!f.read(reinterpret_cast<char*>(p),std::streamsize(sizeof(T)*count)))throw std::runtime_error("Short fleet stream");
}
inline View Texture(std::ifstream& input,Collection& model){
    unsigned info[3];Read(input,info,3);
    const auto s=info[0],fmt=info[1],mips=info[2];
    if(!s||s>4096||(s&(s-1))||mips>13||mips<1||s!=(1u<<(mips-1))||
       (fmt!=DXGI_FORMAT_R8G8B8A8_UNORM&&fmt!=DXGI_FORMAT_BC1_UNORM))
        throw std::runtime_error("Bad texture description");
    D3D11_TEXTURE2D_DESC d{};d.Width=d.Height=s;d.MipLevels=mips;
    d.ArraySize=d.SampleDesc.Count=1;d.Format=DXGI_FORMAT(fmt);
    d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    std::array<D3D11_SUBRESOURCE_DATA,13> levels{};
    std::array<unsigned,13> offsets{};
    unsigned bytes=0;
    for(unsigned i=0;i<mips;++i){
        const bool bc=fmt==DXGI_FORMAT_BC1_UNORM;
        const unsigned dim=bc?std::max(1u,(s>>i)/4):s>>i;
        offsets[i]=bytes;levels[i].SysMemPitch=dim*(bc?8u:4u);
        bytes+=dim*levels[i].SysMemPitch;
    }
    std::vector<unsigned char> buffer(bytes);
    Read(input,buffer.data(),buffer.size());
    MapEntry map{s,fmt,mips,{},{}};
    const bool known=BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,buffer.data(),bytes,
                                map.hash.data(),ULONG(map.hash.size()))>=0;
    if(known){
        for(const auto& group:assets)for(const auto& item:group.maps){
            if(item.extent!=s || item.format!=fmt || item.mips!=mips || item.hash!=map.hash)continue;
            ++model.shared;
            model.sharedBytes+=bytes;
            return item.view;
        }
    }
    for(unsigned i=0;i<mips;++i)levels[i].pSysMem=buffer.data()+offsets[i];
    ComPtr<ID3D11Texture2D> tex;View view;
    ThrowIfFailed(owner->CreateTexture2D(&d,levels.data(),&tex),"Nightwatch mip chain");
    ThrowIfFailed(owner->CreateShaderResourceView(tex.Get(),nullptr,&view),"Nightwatch material");
    if(known){map.view=view;model.maps.push_back(std::move(map));}
    return view;
}
inline ComPtr<ID3D11Buffer> Buffer(UINT bytes,const void* data=nullptr){
    D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    d.Usage=data?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DYNAMIC;
    d.CPUAccessFlags=data?0:D3D11_CPU_ACCESS_WRITE;
    D3D11_SUBRESOURCE_DATA init{};init.pSysMem=data;
    ComPtr<ID3D11Buffer> buf;
    ThrowIfFailed(owner->CreateBuffer(&d,data?&init:nullptr,&buf),"Nightwatch vertex buffer");
    return buf;
}
// One optional byte of sky occlusion per rigid vertex. A missing or
// incompatible light file must never hide a vessel. Sun and cloud shadows,
// canvas, helm rotation and battle damage remain entirely dynamic.
struct Skylight {
    std::ifstream input;
    unsigned remaining=0;
    bool valid=false;
    void Open(const std::string& name,unsigned groups,unsigned faces){
        input.open("Nightwatch/"+name+".shade",std::ios::binary);
        unsigned header[4]{};
        valid=input.read(reinterpret_cast<char*>(header),sizeof(header)) &&
              header[0]==0x3148534eu && header[1]==groups && header[2]==faces && header[3]<=groups*65535u;
        if(valid)remaining=header[3];
    }
    std::vector<unsigned char> Access(const Batch& b,unsigned indices){
        if(!valid || Canvas(b.kind) || Skin(b.kind) || b.kind==Material::Wheel)return {};
        unsigned group[4]{},first=0;
        std::memcpy(&first,&b.points.front().p.x,sizeof(first));
        valid=input.read(reinterpret_cast<char*>(group),sizeof(group)) &&
              group[0]==unsigned(b.kind) && group[1]==b.points.size() &&
              group[2]==indices && group[3]==first && group[1]<=remaining;
        if(!valid)return {};
        std::vector<unsigned char> bytes(group[1]);
        valid=bool(input.read(reinterpret_cast<char*>(bytes.data()),group[1]));
        if(!valid)return {};
        remaining-=group[1];
        return bytes;
    }
};
inline Batch Decode(std::ifstream& input,const std::vector<View>& views,Asset id,Skylight& sky){
    static_assert(sizeof(Sample)==48 && sizeof(Link)==8);
    unsigned h[6];Read(input,h,6);
    float gain=0;Read(input,&gain);
    if(h[0]<3||h[0]>65535||h[1]%3||!h[1]||h[1]>1200000||
       h[5]>10||!(gain>=0 && gain<5))throw std::runtime_error("Bad fleet geometry");
    Batch b;b.kind=Material(h[5]);
    auto surface=std::make_shared<AuthoredMeshSurface>();
    auto& s=*surface;
    s.illustratedSubject=(Skin(b.kind)||Canvas(b.kind)) && !GetEnvironmentVariableW(L"PIRATEDX_CLASSIC_CAST",nullptr,0);
    for(unsigned i=0;i<3;++i)s.textures[i]=views.at(h[i+2]);
    s.baseAlpha=1;s.physicalLighting=true;
    s.sourceName=std::string("night_")+files[unsigned(id)]+"_"+std::to_string(h[5]);
    s.shipTimberWeathering=b.kind==Material::Wood;
    s.hullWaterLightReceiver=b.kind==Material::Hull;
    s.shipRopeWeathering=b.kind==Material::Rope;
    s.surface={1,1,gain,Canvas(b.kind)?.46f:0.f};s.modelIndirectGain=Skin(b.kind)?2.15f:1.62f;
    if(b.kind==Material::Lantern)s.emission={.24f,.125f,.037f,0};
    b.points.resize(h[0]);Read(input,b.points.data(),h[0]);
    if(Canvas(b.kind)||Skin(b.kind)){
        b.links.resize(h[0]);Read(input,b.links.data(),h[0]);
        if(Skin(b.kind))for(auto& link:b.links){
            unsigned sum=0;
            for(int i=0;i<4;++i){
                if(link.id[i]>=SkyMotorCount-4)throw std::runtime_error("Unknown joint");
                sum+=link.weight[i];
            }
            if(sum!=255)throw std::runtime_error("Bad skin weight");
        }
    }
    CpuMesh cpu;cpu.indices.resize(h[1]);Read(input,cpu.indices.data(),h[1]);
    if(*std::max_element(cpu.indices.begin(),cpu.indices.end())>=h[0])throw std::runtime_error("Index out of range");
    std::vector<AuthoredNormalTangent> basis;cpu.vertices.reserve(h[0]);basis.reserve(h[0]);
    const auto shelter=sky.Access(b,h[1]);
    const bool rigid=!Canvas(b.kind)&&!Skin(b.kind);
    for(auto& point:b.points){
        // Existing spare flags carry indirect visibility without a new
        // vertex layout. Their negative values cannot open a procedural sail.
        const float shade=shelter.empty()?0.f:shelter[cpu.vertices.size()]*(1.f/255.f);
        cpu.vertices.push_back({point.p,{1,1,1,1},point.uv,{-shade,rigid?-35.f:0.f}});
        basis.push_back({point.n,point.t});
    }
    s.normalTangentBuffer=Buffer(UINT(basis.size()*sizeof(AuthoredNormalTangent)),basis.data());
    b.base=CreateRenderMesh(std::move(cpu));b.base.authoredSurface=surface;
    if(b.links.empty())std::vector<Sample>().swap(b.points);
    return b;
}
inline Collection& Load(Asset id){
    if(owner!=g_renderer.device.Get())Reset();
    auto& model=assets[unsigned(id)];
    if(!owner||model.attempted)return model;
    model.attempted=true;
    const std::string name=files[unsigned(id)];
    try{
        std::ifstream input("Nightwatch/"+name+".fleet",std::ios::binary);
        unsigned h[4];Read(input,h,4);
        if(h[0]!=0x3931574eu||!h[1]||h[1]>128||!h[2]||h[2]>128||h[3]>550000)
            throw std::runtime_error("Bad fleet signature");
        std::vector<View> textures;
        for(unsigned i=0;i<h[1];++i)textures.push_back(Texture(input,model));
        Skylight sky;
        const bool ship=id==Asset::Bell || id==Asset::Interceptor || id==Asset::Rex;
        if(ship)sky.Open(name,h[2],h[3]);
        unsigned faces=0;
        for(unsigned i=0;i<h[2];++i){
            auto b=Decode(input,textures,id,sky);
            faces+=b.base.indexCount/3;
            model.batches.push_back(std::move(b));
        }
        if(ship){
            const bool ready=sky.valid && !sky.remaining && sky.input.peek()==std::char_traits<char>::eof();
            WriteRuntimeDiagnostic(ready?"ship_skylight":"ship_skylight_missing",name.c_str());
        }
        if(faces!=h[3]||input.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Bad fleet length");
        WriteRuntimeDiagnostic("nightwatch_asset",(name+" triangles="+std::to_string(faces)).c_str());
        WriteRuntimeDiagnostic("nightwatch_maps",(name+" new="+std::to_string(model.maps.size())+
            " reused="+std::to_string(model.shared)+" bytes="+std::to_string(model.sharedBytes)).c_str());
    }catch(const std::exception& ex){
        model.batches.clear();model.maps.clear();
        WriteRuntimeDiagnostic("nightwatch_fallback",(name+" "+ex.what()).c_str());
    }
    return model;
}
#include "nightwatch_stream.h"
inline Frame& Acquire(Batch& b){
    if(b.used==b.frames.size()){
        Frame m;m.mesh=b.base;m.mesh.originalBufferPair.reset();m.mesh.renderMeshLease.reset();
        m.surface=std::make_shared<AuthoredMeshSurface>(*m.mesh.authoredSurface);
        m.mesh.authoredSurface=m.surface;
        if(!MovingFrame(b,m)){
            m.mesh.vertexBuffer=Buffer(UINT(b.points.size()*sizeof(Vertex)));
            if(Skin(b.kind))m.surface->normalTangentBuffer=Buffer(UINT(b.points.size()*sizeof(AuthoredNormalTangent)));
        }
        if(Skin(b.kind)){
            m.mesh.localBoundsRadius=1.15f;m.mesh.localBoundsMinY=-1.2f;m.mesh.localBoundsMaxY=1.2f;
        }
        b.frames.push_back(std::move(m));
    }
    return b.frames[b.used++];
}
template<class T> struct Discard {
    ID3D11Buffer* buffer;
    T* dest;
    explicit Discard(ID3D11Buffer* p):buffer(p){
        D3D11_MAPPED_SUBRESOURCE map{};
        ThrowIfFailed(g_renderer.context->Map(p,0,D3D11_MAP_WRITE_DISCARD,0,&map),"Nightwatch stream");
        dest=static_cast<T*>(map.pData);
    }
    ~Discard(){g_renderer.context->Unmap(buffer,0);}
    Discard(const Discard&)=delete;
};
}