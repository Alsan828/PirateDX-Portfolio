#pragma once
// Keep a single set of joints, sparse expression deltas and physical points for every lens.
// A 32-bit chart reference expands to small indexed draws without changing the scene renderer.
namespace Studio {
constexpr unsigned MaxJoints=96, MaxKeys=48;
struct Split {
    XMFLOAT3 normal;
    XMFLOAT4 tangent;
    XMFLOAT2 uv;
    float line;
    uint32_t group;
    uint8_t portrait,region;
    uint16_t obscurance;
};
struct OldSplit {
    XMFLOAT3 normal;
    XMFLOAT4 tangent;
    XMFLOAT2 uv;
    float line;
    uint16_t group;
    uint8_t portrait,region;
};
struct SkinPoint {
    XMFLOAT3 xyz;
    XMFLOAT4 weights;
    XMFLOAT3 outward;
    uint8_t joints[4];
};
struct Driver {
    char label[24];
    uint32_t source;
    XMFLOAT3 centre;
    XMFLOAT4 axis;
    XMFLOAT3 offset;
};
struct Shift { uint32_t index;XMFLOAT3 d; };
struct ExpressionKey {
    char label[24]{};
    std::vector<Shift> deltas;
};
struct Playback {
    char label[24];
    uint32_t frames,loop;
    XMFLOAT3 advance;
};
struct Take {
    Playback tag{};
    std::vector<float> samples;
    float Span()const{return float(tag.frames-1)/60.f;}
    float Metres()const{return std::sqrt(tag.advance.x*tag.advance.x+tag.advance.z*tag.advance.z);}
};
static_assert(sizeof(Split)==48 && sizeof(OldSplit)==44 && sizeof(SkinPoint)==44 && sizeof(Driver)==68 && sizeof(Playback)==44 && sizeof(Shift)==16);
struct Range {
    uint32_t level=0,start=0,count=0,indices=0;
    RenderMesh mesh;
};
struct Library {
    bool tried=false,valid=false;
    uint64_t stamp=0;
    unsigned levels=0;
    std::vector<Range> ranges;
    std::vector<uint32_t> order;
    std::vector<Split> splits;
    std::vector<SkinPoint> points;
    std::vector<Driver> joints;
    std::vector<ExpressionKey> keys;
    std::vector<Take> takes;
    std::vector<XMMATRIX> blended;
    std::vector<XMFLOAT3> rest,world;
    size_t cursor=0;
    unsigned pitch=0;
    int Index(std::string_view key)const{
        for(size_t k=0;k<keys.size();++k)if(key==keys[k].label)return int(k);
        return -1;
    }
    int Joint(std::string_view key)const{
        for(size_t k=0;k<joints.size();++k)if(key==joints[k].label)return int(k);
        return -1;
    }
    const Take* Find(std::string_view name)const{
        for(auto& t:takes)if(name==t.tag.label)return &t;
        return nullptr;
    }
};
inline Library works[5];
inline bool Enabled(){
    static const bool on=!GetEnvironmentVariableW(L"PIRATEDX_STUDIO_LEGACY",nullptr,0);
    return on;
}
template<class T> inline void Block(std::ifstream& f,T* out,size_t n){
    if(n && !f.read(reinterpret_cast<char*>(out),std::streamsize(n*sizeof(T))))throw std::runtime_error("truncated GHS");
}
inline void Read(Id id,Library& m){
    m.tried=true;
    std::ifstream file(std::string("Gullhook/")+names[id]+".ghs",std::ios::binary);
    if(!file)return;
    try{
        uint32_t h[8];Block(file,h,8);
        const bool shaded=h[0]==0x34534847u;
        const bool dense=shaded||h[0]==0x33534847u;
        auto nv=h[2],np=h[3],ni=h[4],nj=h[5],nk=h[6],nc=h[7];
        if((!dense&&h[0]!=0x32534847u) || h[1]!=uint32_t(id) || nv<3 || nv>(dense?600000u:65535u) || np>nv || np<3 ||
            ni<3 || ni>(dense?4200000u:300000u) || ni%3 || nj<7 || nj>MaxJoints || nk>MaxKeys || !nc || nc>64)
            throw std::runtime_error("GHS header");
        uint32_t draws=1;
        if(dense){
            Block(file,&draws,1);Block(file,&m.stamp,1);
            if(draws<3 || draws>24 || !m.stamp)throw std::runtime_error("GHS range count");
        }
        m.pitch=nj*7+nk;
        m.splits.resize(nv);m.points.resize(np);m.joints.resize(nj);m.keys.resize(nk);m.takes.resize(nc);
        if(dense)Block(file,m.splits.data(),nv);
        else{
            std::vector<OldSplit> chart(nv);Block(file,chart.data(),nv);
            for(size_t i=0;i<nv;++i){
                auto& v=chart[i];
                m.splits[i]={v.normal,v.tangent,v.uv,v.line,v.group,v.portrait,v.region,0};
            }
        }
        Block(file,m.points.data(),np);
        for(const auto& s:m.splits)
            if(s.group>=np || (!shaded && s.obscurance) || !std::isfinite(s.line+s.uv.x+s.uv.y))throw std::runtime_error("GHS chart");
        for(const auto& p:m.points){
            const auto& a=p.weights;
            if(!(std::abs(a.x+a.y+a.z+a.w-1.f)<.0002f) || std::min({a.x,a.y,a.z,a.w})<0.f ||
                !std::isfinite(p.xyz.x+p.xyz.y+p.xyz.z))throw std::runtime_error("GHS weights");
            for(auto k:p.joints)if(k>=nj)throw std::runtime_error("GHS joint");
        }
        m.ranges.resize(draws);
        uint32_t totals[3]{},done=0;
        m.order.reserve(nv+nv/2);
        for(auto& range:m.ranges){
            if(dense){
                uint32_t batch[3];Block(file,batch,3);
                range.level=batch[0];range.count=batch[1];range.indices=batch[2];
            }else{
                range.level=0;range.count=nv;range.indices=ni;
            }
            const auto n=range.count,idx=range.indices;
            if(range.level>2 || n<3 || n>65535 || idx<3 || idx%3 || idx>ni-done)
                throw std::runtime_error("GHS range");
            range.start=uint32_t(m.order.size());m.order.resize(range.start+n);
            uint32_t* which=m.order.data()+range.start;
            if(dense)Block(file,which,n);else for(uint32_t i=0;i<n;++i)which[i]=i;
            CpuMesh cpu;cpu.indices.resize(idx);cpu.vertices.reserve(n);
            Block(file,cpu.indices.data(),idx);
            if(*std::max_element(cpu.indices.begin(),cpu.indices.end())>=n)throw std::runtime_error("GHS local index");
            for(uint32_t i=0;i<n;++i){
                if(which[i]>=nv)throw std::runtime_error("GHS order");
                const auto& v=m.splits[which[i]];
                cpu.vertices.push_back({m.points[v.group].xyz,{1,1,1,1},v.uv,{0,0}});
            }
            totals[range.level]+=idx;done+=idx;
            range.mesh=CreateRenderMesh(std::move(cpu));
        }
        m.levels=dense?3:1;
        if(done!=ni || !totals[0] || (dense&&(!(totals[0]>totals[1] && totals[1]>totals[2]) || !totals[2])))
            throw std::runtime_error("GHS detail levels");
        Block(file,m.joints.data(),nj);
        for(const auto& d:m.joints)if(d.source>=24 || d.label[23])throw std::runtime_error("GHS driver");
        for(auto& k:m.keys){
            uint32_t n=0;Block(file,k.label,24);Block(file,&n,1);
            if(n>np || k.label[23])throw std::runtime_error("GHS key");
            k.deltas.resize(n);Block(file,k.deltas.data(),n);
            for(auto& v:k.deltas)if(v.index>=np || !std::isfinite(v.d.x+v.d.y+v.d.z))throw std::runtime_error("GHS morph index");
        }
        size_t count=0;
        for(auto& t:m.takes){
            Block(file,&t.tag,1);
            if(t.tag.frames<2 || t.tag.frames>1921 || t.tag.label[23] || (count+=t.tag.frames)>20000)
                throw std::runtime_error("GHS motion");
            t.samples.resize(t.tag.frames*m.pitch);
            Block(file,t.samples.data(),t.samples.size());
            for(float value:t.samples)if(!std::isfinite(value))throw std::runtime_error("GHS invalid sample");
        }
        if(file.peek()!=std::ifstream::traits_type::eof())throw std::runtime_error("GHS trailing data");
        if(m.Joint("head")<0 || m.Joint("neck_01")<0 || !m.Find("Breathe") || !m.Find("Walk"))throw std::runtime_error("GHS performer");
        m.valid=true;
        char msg[224]{};
        std::snprintf(msg,sizeof msg,"%s vertices=%u groups=%u triangles=%u joints=%u keys=%u takes=%u frames=%zu levels=%u/%u/%u",
            names[id],nv,np,totals[0]/3,nj,nk,nc,count,totals[0]/3,totals[1]/3,totals[2]/3);
        WriteRuntimeDiagnostic("studio_actor",msg);
    }catch(const std::exception& e){
        m=Library{};m.tried=true;
        WriteRuntimeDiagnostic("studio_fallback",(std::string(names[id])+" "+e.what()).c_str());
    }
}
inline Library* Load(Id id){
    if(id>Raider || !Enabled())return nullptr;
    auto& m=works[id];
    if(!m.tried)Read(id,m);
    return m.valid?&m:nullptr;
}
inline void StartFrame(){
    for(auto& work:works)work.cursor=0;
}
#ifndef GULLHOOK_OFFLINE
inline void DropGraphics();
#endif
inline void Drop(){
#ifndef GULLHOOK_OFFLINE
    DropGraphics();
#endif
    for(auto& work:works)work=Library{};
}
struct JointPose { XMVECTOR p,q; };
struct Pose {
    JointPose bone[MaxJoints];
    float value[MaxKeys]{};
};
inline XMVECTOR BlendRotation(XMVECTOR a,XMVECTOR b,float u){
    const float w=XMVectorGetX(XMVector4Dot(a,b))<0.f?-u:u;
    return XMQuaternionNormalize(a*(1.f-u)+b*w);
}
inline void Mix(const Library& m,Pose& dest,const Pose& layer,float f){
    if(f<=0.f)return;
    const float k=std::min(1.f,f);
    for(size_t i=0;i<m.joints.size();++i){
        auto& a=dest.bone[i];const auto& b=layer.bone[i];
        a.p=XMVectorLerp(a.p,b.p,k);
        a.q=BlendRotation(a.q,b.q,k);
    }
    for(size_t i=0;i<m.keys.size();++i)dest.value[i]+=(layer.value[i]-dest.value[i])*k;
}
inline void FromRig(const Library& m,Pose& dest,const CubeRigModelPose& cube){
    XMVECTOR rot[24];
    for(unsigned j=0;j<24;++j)rot[j]=XMQuaternionNormalize(XMQuaternionRotationMatrix(cube.nodes[j]));
    for(size_t i=0;i<m.joints.size();++i){
        const auto& d=m.joints[i];auto& k=dest.bone[i];
        k.p=XMVectorSetW(XMVector3TransformCoord(XMLoadFloat3(&d.offset),cube.nodes[d.source]),0);
        k.q=XMQuaternionMultiply(XMLoadFloat4(&d.axis),rot[d.source]);
    }
}
inline bool Sample(const Library& m,Pose& dest,const Take* t,float time,bool travel=false){
    if(!t)return false;
    float frame=time*60.f;
    if(t->tag.loop){
        frame=std::fmod(frame,float(t->tag.frames-1));
        if(frame<0.f)frame+=float(t->tag.frames-1);
    }
    frame=std::clamp(frame,0.f,float(t->tag.frames-1));
    const auto left=std::min(unsigned(frame),t->tag.frames-2);
    const float f=frame-float(left);
    const float* a=t->samples.data()+left*m.pitch;
    const float* b=a+m.pitch;
    XMVECTOR root=XMVectorZero();
    for(size_t i=0;i<m.joints.size();++i,a+=7,b+=7){
        auto& k=dest.bone[i];
        const auto p=XMVectorLerp(XMVectorSet(a[0],a[1],a[2],0),XMVectorSet(b[0],b[1],b[2],0),f);
        if(i==0 && travel)root=XMVectorSetY(p,0);
        k.p=p-root;
        k.q=BlendRotation(XMVectorSet(a[3],a[4],a[5],a[6]),XMVectorSet(b[3],b[4],b[5],b[6]),f);
    }
    for(size_t i=0;i<m.keys.size();++i)dest.value[i]=a[i]+f*(b[i]-a[i]);
    return true;
}
inline bool Layer(const Library& m,Pose& p,std::string_view name,float time,float weight=1.f,bool travel=false){
    if(weight<=0.f)return false;
    const auto* clip=m.Find(name);
    if(weight>=1.f)return Sample(m,p,clip,time,travel);
    Pose extra;
    if(!Sample(m,extra,clip,time,travel))return false;
    Mix(m,p,extra,weight);return true;
}
} // Studio
