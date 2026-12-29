#pragma once

// World-space double jaws. Simulation owns the bite/contact clocks; drawing
// only samples them. Visual size never changes the physical bite radius.
namespace PirateSkyRavager::BiteRender
{
inline RenderMesh mesh;
inline bool ready=false;
inline constexpr std::size_t MaxQuads=512;
inline constexpr int GumSegments=24,ToothCount=9,ToothSegments=5,StarRays=8,SparkCount=10;
inline constexpr float HalfWidth=5.35f;
inline constexpr std::size_t JawQuads=GumSegments*5+ToothCount*ToothSegments*2;
static_assert(2*JawQuads+StarRays*2+1+SparkCount*2<=MaxQuads);
static_assert(MaxQuads*4<65536);
inline void Initialize()
{if(!ready){mesh=CreateDynamicRenderMesh(Effects::Empty(MaxQuads));ready=true;}}
inline void Clear() {mesh={};ready=false;}
inline float Ease(float x) {x=std::clamp(x,0.0f,1.0f);return x*x*(3-2*x);}
inline XMFLOAT4 Tint(float r,float g,float b,float alpha)
{return {r,g,b,std::clamp(alpha,0.0f,1.0f)};}
inline void Quad(CpuMesh& cpu,const XMFLOAT3& a,const XMFLOAT3& b,
    const XMFLOAT3& c,const XMFLOAT3& d,const XMFLOAT4& ca,const XMFLOAT4& cb,
    const XMFLOAT4& cc,const XMFLOAT4& cd)
{
    if(cpu.vertices.size()+4>MaxQuads*4 || !Model::Finite(a)||!Model::Finite(b)||
        !Model::Finite(c)||!Model::Finite(d))return;
    const XMFLOAT4 depths{Effects::GlowWaterDepth(a),Effects::GlowWaterDepth(b),
        Effects::GlowWaterDepth(c),Effects::GlowWaterDepth(d)};
    const auto la=Model::Sub(a,Model::root),lb=Model::Sub(b,Model::root);
    const auto lc=Model::Sub(c,Model::root),ld=Model::Sub(d,Model::root);
    if(!Model::Finite(la)||!Model::Finite(lb)||!Model::Finite(lc)||!Model::Finite(ld))return;
    Effects::Quad(cpu,la,lb,lc,ld,ca,cb,cc,cd,true,depths);
}
inline void Quad(CpuMesh& cpu,const XMFLOAT3& a,const XMFLOAT3& b,
    const XMFLOAT3& c,const XMFLOAT3& d,const XMFLOAT4& colour)
{Quad(cpu,a,b,c,d,colour,colour,colour,colour);}
struct Frame {XMFLOAT3 centre{},right{},up{},normal{};float facing=1;};
inline bool MakeFrame(Frame& frame,const XMFLOAT3& position,const XMFLOAT3& originalRight,
    const XMFLOAT3& originalForward,const XMFLOAT3& cameraEye,bool impact)
{
    if(!Model::Finite(position)||!Model::Finite(originalRight)||!Model::Finite(originalForward)||
        Model::Dot(originalForward,originalForward)<1.e-6f)return false;
    const auto forward=Model::Unit(originalForward);
    const auto nativeRight=Effects::Across(originalRight,forward);
    const auto nativeUp=Model::Unit(Model::Cross(forward,nativeRight));
    // A mouth impression sits just beyond the real tip; a collision impression
    // sits on its approach side, rather than being buried inside the surface.
    frame.centre=Model::Add(position,Model::Add(Model::Mul(forward,impact?-.65f:1.55f),Model::Mul(nativeUp,.60f)));
    auto toEye=Model::Sub(cameraEye,frame.centre);
    toEye=Model::Dot(toEye,toEye)>1.e-6f?Model::Unit(toEye):Model::Mul(forward,-1);
    const float alignment=Model::Dot(forward,toEye);
    const auto alignedEye=Model::Mul(toEye,alignment<0?-1.0f:1.0f);
    // Keep the head's basis and world position; only a small tilt improves the
    // third-person silhouette. Fade the tilt at the side-on hemisphere join.
    const float tilt=.32f*Ease(std::abs(alignment)/.30f);
    frame.normal=Model::Unit(Model::Add(Model::Mul(forward,1-tilt),Model::Mul(alignedEye,tilt)));
    frame.right=Effects::Across(nativeRight,frame.normal);
    frame.up=Model::Unit(Model::Cross(frame.normal,frame.right));
    frame.facing=std::clamp(alignment/.35f,-1.0f,1.0f);
    return Model::Finite(frame.centre)&&Model::Finite(frame.normal)&&Model::Finite(frame.right)&&Model::Finite(frame.up);
}
inline XMFLOAT3 Point(const Frame& frame,float x,float y,float z)
{return Model::Add(frame.centre,Model::Add(Model::Mul(frame.right,x),Model::Add(Model::Mul(frame.up,y),Model::Mul(frame.normal,z))));}
inline float Arch(float u) {return 1.22f*(1-u*u);}
inline float GumDepth(const Frame& frame,float u) {return frame.facing*(.24f+.55f*(1-u*u));}
inline void Gum(CpuMesh& cpu,const Frame& frame,float side,float opening,float opacity,float strength)
{
    const float gap=.78f+opening*2.45f;
    const auto red=Tint(1.55f,.025f,.012f,opacity*.48f);
    const auto inner=Tint(1.05f,.012f,.008f,opacity*.36f);
    const auto back=Tint(.95f,.018f,.010f,opacity*.17f);
    const auto edge=Tint(2.10f,.24f,.025f,opacity*.34f*strength);
    const auto lip=Tint(2.25f,.36f,.035f,opacity*.27f*strength);
    const auto transparent=Tint(2.25f,.36f,.035f,0);
    for(int segment=0;segment<GumSegments;++segment) {
        const float u0=-1+2*float(segment)/float(GumSegments),u1=-1+2*float(segment+1)/float(GumSegments);
        struct Edge {XMFLOAT3 inner,outer,rearInner,rearOuter,feather;};
        const auto sample=[&](float u) {
            const float y=gap+Arch(u),thickness=.28f+.48f*std::sqrt(std::max(0.0f,1-u*u));
            const float z=GumDepth(frame,u),rear=z-frame.facing*.62f;
            return Edge{Point(frame,HalfWidth*u,side*y,z),Point(frame,HalfWidth*u,side*(y+thickness),z),
                Point(frame,HalfWidth*u,side*y,rear),Point(frame,HalfWidth*u,side*(y+thickness),rear),
                Point(frame,HalfWidth*u,side*(y+thickness+.22f),z)};
        };
        const auto a=sample(u0),b=sample(u1);
        Quad(cpu,a.inner,a.outer,b.outer,b.inner,inner,red,red,inner);
        Quad(cpu,a.rearInner,a.rearOuter,b.rearOuter,b.rearInner,back);
        Quad(cpu,a.outer,a.rearOuter,b.rearOuter,b.outer,edge);
        Quad(cpu,a.inner,a.rearInner,b.rearInner,b.inner,inner);
        Quad(cpu,a.outer,a.feather,b.feather,b.outer,lip,transparent,transparent,lip);
    }
}
inline void Teeth(CpuMesh& cpu,const Frame& frame,float side,float opening,float opacity,float dissolve)
{
    const float gap=.78f+opening*2.45f;
    for(int tooth=0;tooth<ToothCount;++tooth) {
        const float u=std::clamp(-.84f+1.68f*float(tooth)/float(ToothCount-1)+(side<0?.022f:0.0f),-.88f,.88f);
        const float rootX=HalfWidth*u,rootY=gap+Arch(u)+.035f;
        const float canine=(tooth==1||tooth==7)?.50f:0.0f;
        const float length=(1.32f+.50f*(1-std::abs(u))+canine)*(side<0?.94f:1.0f);
        const float rootWidth=.30f+.13f*(1-std::abs(u)),inward=u<0?1.0f:-1.0f;
        const float seed=float((tooth*7+(side<0?3:0))%11)/10.0f;
        const float alpha=opacity*(1-Ease((dissolve-(.48f+seed*.20f))/.32f));
        // Two filled curved surfaces per fang give a broad ivory body and a
        // subdued back, with a pointed tip and a slight forward hook.
        for(int rear=0;rear<2;++rear) {
            struct Edge {XMFLOAT3 left,right;XMFLOAT4 colour;};
            const auto sample=[&](float t) {
                const float x=rootX+inward*(.18f*t+.34f*t*t);
                const float y=side*(rootY-length*(.58f*t+.42f*t*t));
                const float dx=inward*(.18f+.68f*t),dy=-side*length*(.58f+.84f*t);
                const float inverse=1/std::hypot(dx,dy),nx=-dy*inverse,ny=dx*inverse;
                const float half=rootWidth*std::pow(std::max(0.0f,1-t),.72f);
                const float z=GumDepth(frame,u)+frame.facing*(.065f+.34f*t-.22f*(1-t)*float(rear));
                const float white=Ease(t/.28f);
                const auto colour=Tint(1.65f+.85f*white,1.14f+1.28f*white,.86f+1.43f*white,alpha*(rear?.20f:.76f));
                return Edge{Point(frame,x-nx*half,y-ny*half,z),Point(frame,x+nx*half,y+ny*half,z),colour};
            };
            for(int segment=0;segment<ToothSegments;++segment) {
                const auto a=sample(float(segment)/float(ToothSegments));
                const auto b=sample(float(segment+1)/float(ToothSegments));
                Quad(cpu,a.left,a.right,b.right,b.left,a.colour,a.colour,b.colour,b.colour);
            }
        }
    }
}
inline void ClosedFlash(CpuMesh& cpu,const Frame& frame,float age,float opacity,float strength,bool impact)
{
    if(age<0||age>=.23f)return;
    const float pulse=std::exp(-age*19)*(1-Ease((age-.12f)/.11f));
    const float power=(impact?1.0f:.52f)*strength,growth=.62f+.38f*Ease(age/.035f);
    const float z=frame.facing*1.13f;
    for(int ray=0;ray<StarRays;++ray) {
        const float angle=DirectX::XM_2PI*float(ray)/float(StarRays),dx=std::cos(angle),dy=std::sin(angle);
        const float length=(ray%4==0?4.6f:(ray%2==0?2.9f:1.85f))*power*growth;
        const float width=.19f*pulse*(impact?1.0f:.75f);
        for(int core=0;core<2;++core) {
            const float half=width*(core?.36f:1.0f);
            const auto colour=core?Tint(3.1f,2.95f,2.60f,opacity*pulse*.90f):Tint(2.5f,.28f,.025f,opacity*pulse*.42f);
            Quad(cpu,Point(frame,0,0,z),Point(frame,dx*length*.22f-dy*half,dy*length*.22f+dx*half,z),
                Point(frame,dx*length,dy*length,z),Point(frame,dx*length*.22f+dy*half,dy*length*.22f-dx*half,z),colour);
        }
    }
    const float core=.32f*power*(.65f+.35f*pulse);
    Quad(cpu,Point(frame,-core,0,z),Point(frame,0,core,z),Point(frame,core,0,z),Point(frame,0,-core,z),
        Tint(3.2f,3.05f,2.8f,opacity*pulse*.82f));
}
inline void Sparks(CpuMesh& cpu,const Frame& frame,float age,float opacity,bool impact)
{
    if(age<.025f||age>=.50f)return;
    const float fade=Ease((age-.025f)/.04f)*(1-Ease((age-.12f)/.38f))*opacity*(impact?1.0f:.48f);
    for(int spark=0;spark<SparkCount;++spark) {
        const float angle=DirectX::XM_2PI*(float(spark)+.18f)/float(SparkCount),dx=std::cos(angle),dy=std::sin(angle);
        const float seed=float((spark*7)%11)/10.0f,radius=.65f+age*(5+seed*5.5f);
        const auto point=[&](float t,float across) {
            const float along=radius+(.45f+seed*.55f)*t,bend=.25f*t*t;
            return Point(frame,dx*along-dy*(bend+across),dy*along+dx*(bend+across),frame.facing*.95f);
        };
        for(int segment=0;segment<2;++segment) {
            const float a=float(segment)*.5f,b=float(segment+1)*.5f;
            const auto ca=Tint(2.25f,.16f+.28f*a,.025f,fade*(.62f-.46f*a));
            const auto cb=Tint(2.25f,.16f+.28f*b,.025f,fade*(.62f-.46f*b));
            Quad(cpu,point(a,-.095f*(1-a)),point(a,.095f*(1-a)),point(b,.095f*(1-b)),point(b,-.095f*(1-b)),ca,ca,cb,cb);
        }
    }
}
inline void AppendObjects(const XMFLOAT3& cameraEye)
{
    if(!ready||!Model::ready||!Model::Finite(Model::root)||!Model::Finite(cameraEye))return;
    Frame frame;float opening=0,opacity=0,strength=1,dissolve=0,snapAge=-1;
    bool contact=false,impact=false;
    if(Bite::contact.visible) {
        const auto& hit=Bite::contact;
        if(!std::isfinite(hit.age)||hit.age<0||hit.age>=Bite::ContactLife||
            !std::isfinite(Bite::elapsed)||!MakeFrame(frame,hit.position,hit.right,hit.forward,cameraEye,hit.impact))return;
        contact=true;impact=hit.impact;
        if(std::isfinite(hit.multiplier))strength=1+.16f*std::clamp(hit.multiplier-1,0.0f,1.4f);
        // Contact continues the jaw pose at its birth. In particular the .30 s
        // missed-bite snapshot is already almost shut and must never reopen.
        const float birth=std::clamp(Bite::elapsed-hit.age,0.0f,BiteMotion::ActiveEnd);
        const float initial=BiteMotion::Sample(birth,true).jaw;
        const float closeTime=impact?.095f*initial:.025f;
        opening=initial*(1-Ease(hit.age/std::max(closeTime,.001f)));
        snapAge=hit.age-closeTime;
        const float life=hit.age/Bite::ContactLife;
        dissolve=Ease((life-.28f)/.72f);
        opacity=(1-Ease((life-.31f)/.69f))*(impact?1.0f:.82f);
    } else if(Bite::running && std::isfinite(Bite::elapsed) && Bite::elapsed<BiteMotion::ActiveEnd+.04f) {
        const auto& head=Model::world[static_cast<std::size_t>(Model::Part::Head)];
        if(!MakeFrame(frame,Model::biteTip,{head._11,head._12,head._13},
            Model::Sub(Model::biteTip,Model::biteBase),cameraEye,false))return;
        opening=Bite::Motion().jaw;
        opacity=Ease(Bite::elapsed/.045f)*(1-Ease((Bite::elapsed-.34f)/.06f));
    } else return;
    if(opacity<=.001f)return;
    CpuMesh cpu;cpu.vertices.reserve(MaxQuads*4);cpu.indices.reserve(MaxQuads*12);
    for(float side:{-1.0f,1.0f}) {
        Gum(cpu,frame,side,opening,opacity,strength);
        Teeth(cpu,frame,side,opening,opacity,dissolve);
    }
    if(contact) {ClosedFlash(cpu,frame,snapAge,opacity,strength,impact);Sparks(cpu,frame,snapAge,opacity,impact);}
    Effects::Submit(std::move(cpu),mesh,true);
}
}
