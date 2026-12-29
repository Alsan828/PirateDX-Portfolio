#pragma once
// Underwater pass. The scene depth is already bound at t1 after BindAbyss.
// Draw only the projected area of the particles. No extra full-screen ray marcher.
namespace Effervescence {
inline constexpr char WaterAir[]=R"FOAM(
struct Globule {
    float4 centerRadius;
    float4 surface;
};
cbuffer Plume : register(b1){
    row_major float4x4 vp;
    float4 focal;
    float4 pixel;
    float4 focus;
    Globule pool[1536];
};
struct Glint {
    float4 screen:SV_POSITION;
    float2 xy:TEXCOORD0;
    nointerpolation float4 style:TEXCOORD1;
    nointerpolation float4 scale:TEXCOORD2;
};
Glint VSEffervescence(uint n:SV_VertexID,uint k:SV_InstanceID){
    Globule p=pool[k];
    float4 c=mul(float4(p.centerRadius.xyz,1),vp);
    float2 q=float2(n==0||n==3||n==5?-1:1,n==0||n==1||n==3?1:-1);
    float r=p.centerRadius.w;
    // A negative radius encodes the two world-space ends of a strand.
    if(r<0.){
        float4 b=mul(float4(p.surface.xyz,1),vp);
        float2 delta=(c.xy/max(c.w,.04)-b.xy/max(b.w,.04))/focal.xy;
        float2 along=delta*rsqrt(max(dot(delta,delta),1.e-12));
        float2 right=float2(along.y,-along.x);
        float4 value=q.y>0.?c:b;
        float z=max(value.w,.04);
        float rad=-r*focal.y/(2.*pixel.y*z);
        float4 level=mul(float4(focus.xyz,1.),vp);
        float2 off=(value.xy/z*level.w-level.xy)/focal.xy;
        float guard=level.w<.1?1.:smoothstep(.68,1.94,length(off*float2(.84,1.25)));
        float extent=max(-r,.844*z*(2.*pixel.y/focal.y));
        value.xy+=focal.xy*extent*(q.x*right+.46*q.y*along);
        Glint spill;
        spill.screen=value;
        spill.xy=q;
        spill.style=float4(p.surface.w,0.,-9.,0.);
        spill.scale=float4(z,max(.81,rad),saturate(1.18*rad),guard);
        return spill;
    }
    float z=max(c.w,.015);
    float t=pixel.z;
    float seed=p.surface.y;
    float a=seed*78.9;
    float sea=p.surface.z;
    float oscillation=sin(a+t*(6.3+2.1*seed));
    float tilt=sea>.5?a+t*p.surface.w:sea<-.5?.917*oscillation:oscillation*.41;
    float con=cos(tilt),s=sin(tilt);
    // Droplets have individual birth times. Aim the elongated footprint
    // along the projected gravity vector, never along the previous sample.
    if(sea < -2.5){
        float4 up=mul(float4(0,1,0,0),vp);
        float2 rise=(up.xy-c.xy*(up.w/z))/focal.xy;
        float length2=dot(rise,rise);
        float ang=.14*oscillation;
        float2 along=length2<1.e-6?float2(0,1):rise*rsqrt(length2);
        float2 right=float2(along.y,-along.x);
        float2 axis=q.x*right+q.y*(along+ang*right)*p.surface.w;
        float radiusPx=max(.01,r*focal.y/(2.*pixel.y*z));
        float4 level=mul(float4(focus.xyz,1.),vp);
        float shield=1.;
        if(level.w>.1 && sea> -4.5){
            float2 offset=(c.xy/z*level.w-level.xy)/focal.xy;
            shield=.107+.893*smoothstep(.786,1.942,length(offset*float2(.88,1.23)));
        }
        c.xy+=focal.xy*axis*max(r,.859*z*(2.*pixel.y/focal.y));
        Glint spray;
        spray.screen=c;
        spray.xy=q;
        spray.style=p.surface;
        spray.scale=float4(z,max(.92,radiusPx),saturate(1.10*radiusPx),shield);
        return spray;
    }
    float2 basis=q;
    if(sea<.5){
        float weight=saturate(r*65.);
        basis.x*=1.+weight*(.135+.107*oscillation);
        basis.y*=1.-weight*(.104+.128*oscillation);
        basis.y*=p.surface.w;
    }
    float2 projected=float2(con*basis.x-s*basis.y,s*basis.x+con*basis.y);
    float radiusPx=max(.1,r*focal.y/(2.*pixel.y*z));
    float glow=saturate(1.28*radiusPx);
    c.xy+=focal.xy*projected*max(r,1.04*z*(2.*pixel.y/focal.y));
    float amber=max(0.,focus.w)*exp2(-1.46*dot(p.centerRadius.xyz-focus.xyz,p.centerRadius.xyz-focus.xyz));
    Glint x;
    x.screen=c;
    x.xy=q;
    x.style=p.surface;
    x.scale=float4(z,max(radiusPx,.95),glow,amber);
    return x;
}
Texture2D<float> sceneZ:register(t1);
Texture3D<float> mistShape:register(t4);
SamplerState pointSampler:register(s1);
SamplerState fogSampler:register(s2);
float4 PSEffervescence(Glint g):SV_TARGET {
    float2 p=g.xy;
    float r2=g.style.z< -8.5?p.x*p.x:dot(p,p);
    clip(1.-r2);
    float2 uv=g.screen.xy*pixel.xy;
    float raw=sceneZ.SampleLevel(pointSampler,uv,0);
    float d=abs(focal.w)/max(.000001,abs(raw-focal.z));
    float air=g.style.z;
    float z=air< -8.5?abs(focal.w)/max(.000001,abs(g.screen.z-focal.z)):g.scale.x;
    float px=g.scale.y;
    float fog=saturate((d-z+.025)/(air>.5?.166:.044));
    float a=g.style.x*g.scale.z*fog*pixel.w;
    clip(a-.001);
    if(air< -8.5){
        // A continuous highlight on the sunward edge, broken on the other
        // by the same high-frequency mist that follows the spray.
        float2 local=(uv-.5)*float2(pixel.y/pixel.x,1.);
        float3 tap=float3(local*float2(6.8,19.6)+float2(-.32,2.91)*pixel.z,.31*pixel.z);
        float foam=mistShape.SampleLevel(fogSampler,tap,0).r;
        float x=p.x+.23*(foam-.51);
        float gleam=1.-smoothstep(.012,.42,abs(x+.37));
        float core=saturate(.42+gleam*.62+1.24*(foam-.42));
        float3 water=lerp(float3(.26,.53,.655),float3(.946,.99,1.),core);
        float rim=1.-smoothstep(.12,.99,r2);
        float fall=lerp(.61,1.,smoothstep(2.16,4.35,z));
        return float4(water,saturate(a*rim*(.36+.33*gleam+.43*foam)*fall*g.scale.w));
    }
    float seed=g.style.y;
    float3 caustic=lerp(float3(.64,.927,.998),float3(1.,.841,.568),g.scale.w);
    if(air< -2.5){
        float gate=a*g.scale.w;
        float nearFall=air> -4.5?(.04+.96*smoothstep(2.83,5.91,z)):1.;
        if(air> -3.5 || air< -5.5){
            float body=saturate(1.-r2);
            float flash=saturate(1.-4.21*dot(p-float2(-.24,.22),p-float2(-.24,.22)));
            float3 spray=lerp(float3(.632,.793,.889),float3(1.,.997,.982),saturate(1.16*flash+.238*body));
            return float4(spray,gate*nearFall*body*(.68+.31*flash));
        }
        float3 wind=float3(seed*12.12,seed*31.51+.152*pixel.z,.095*pixel.z);
        float3 k=wind+float3(p.x*.092,p.y*.124,seed);
        float fine=mistShape.SampleLevel(fogSampler,k*8.47-float3(.018*pixel.z,.142*pixel.z,0),0).r;
        float coarse=mistShape.SampleLevel(fogSampler,k,0).r;
        float mid=mistShape.SampleLevel(fogSampler,k*2.94+.083*coarse,0).r;
        float blend=coarse*.44+mid*.37+fine*.19;
        float mask=saturate(1.-r2);
        float body=smoothstep(.23,.84,blend);
        float grain=saturate(2.3*(fine-.51));
        float white=.33*mid+.33*grain+.51*body;
        float3 foam=lerp(float3(.503,.701,.798),float3(.96,.98,.995),saturate(white));
        float fade=gate*nearFall*mask*(air> -4.5?.064+body*.79+grain*.098:.144+.766*body);
        if(air< -4.5){
            // Distant spray receives the same cool storm light as the sea.
            foam=lerp(float3(.282,.338,.422),float3(.886,.899,.934),saturate(1.24*white));
            fade*=.84+.541*grain;
        }
        return float4(foam,saturate(fade));
    }
    if(air<-.5){
        float center=1.-smoothstep(.03,1.,r2);
        float highlight=1.-smoothstep(.028,.361,dot(p-float2(-.26,.3),p-float2(-.26,.3)));
        float blend=air<-1.5?.35:smoothstep(1.323,1.608,pixel.z);
        float3 pearl=lerp(float3(.897,.92,.993),float3(.459,.908,.989),blend);
        return float4(lerp(pearl,float3(1.,1.,1.),highlight),saturate(a*(center*.911+highlight*.316)));
    }
    if(air>.5){
        float2 tx=p*.075+float2(seed*2.45,-seed*1.84);
        float n=mistShape.SampleLevel(fogSampler,float3(tx,seed+.042*pixel.z),0).r;
        float f=mistShape.SampleLevel(fogSampler,float3(tx*2.83+float2(.012,.018)*pixel.z,seed*1.92-.071*pixel.z),0).r;
        float clouds=smoothstep(.24,.86,.51*n+.49*f);
        float pad=saturate(1.-r2);
        float roll=saturate(.21+p.y+.8*n);
        return float4(lerp(float3(.15,.61,.76),caustic,roll*.74+clouds*.26),
            saturate(a*pad*(.029+clouds*.90)));
    }
    // A small lens has a dark internal reflection below its bright cap.
    // The curved edge carries two broken arcs and one real pin highlight.
    float radial=sqrt(r2);
    float nz=sqrt(saturate(1.-r2));
    float feather=clamp(.74/px,.029,.48);
    float edge=1.-smoothstep(1.-feather,1.,radial);
    float facing=dot(p,normalize(float2(-.47+seed*.23,.91)));
    float3 normal=float3(p,nz);
    float h=saturate(dot(normal,normalize(float3(-.46,.70,.53))));
    float upper=pow(h,31.)+pow(h,153.)*2.4;
    float bottom=pow(saturate(dot(normal,normalize(float3(.23,-.85,.45)))),17.)*.93;
    float band=smoothstep(.61-.19*feather,.938,radial);
    float rim=band*(.32+.68*facing*facing);
    float lens=smoothstep(.17,.84,p.y)*.17;
    float dark=smoothstep(.51,.78,radial)*(1.-smoothstep(.795,.962,radial));
    float tint=saturate(.122+lens+.92*rim+upper+bottom);
    float3 cold=float3(.065,.253,.394);
    float3 color=lerp(cold,caustic,tint);
    color+=float3(.38,.26,.19)*(upper*.83+bottom*.6);
    float opacity=.052+.18*lens+.293*dark+.90*rim+.89*(upper+bottom);
    float speck=1.-smoothstep(1.2,4.2,px);
    color=lerp(color,caustic*1.20,speck);
    opacity=lerp(saturate(opacity),saturate((1.-r2)*1.36),speck);
    return float4(saturate(color),saturate(a*edge*opacity));
}
)FOAM";

// The per-frame buffer holds at most 1536 droplets. Subtracting a full turn
// leaves the index unchanged, so random seeds don't swim from frame to frame.
struct Droplet {
    XMFLOAT4 centerRadius{},surface{};
};
struct alignas(16) Batch {
    XMFLOAT4X4 vp;
    XMFLOAT4 focal,pixel,focus;
    Droplet pool[1536];
};
static_assert(sizeof(Batch)==112+1536*32,"Plume constant block");
inline Batch packet{};
inline unsigned count=0,submitted=0;
inline ComPtr<ID3D11VertexShader> vs;
inline ComPtr<ID3D11PixelShader> ps;
inline ComPtr<ID3D11Buffer> cb;
inline void Prepare(ID3D11Device* gpu){
    vs.Reset();ps.Reset();cb.Reset();
    auto v=CompileShader(WaterAir,"VSEffervescence","vs_5_0");
    auto p=CompileShader(WaterAir,"PSEffervescence","ps_5_0");
    if(!v || !p)return;
    D3D11_BUFFER_DESC d{};
    d.ByteWidth=sizeof(Batch);d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;d.Usage=D3D11_USAGE_DYNAMIC;
    if(FAILED(gpu->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs))||
       FAILED(gpu->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps))||
       FAILED(gpu->CreateBuffer(&d,nullptr,&cb)))return;
    if(Review())WriteRuntimeDiagnostic("studio_plume","entrained air, cloth release and exhale");
}
inline void Push(){
    if(!count || !cb)return;
    auto* c=g_renderer.context.Get();
    D3D11_MAPPED_SUBRESOURCE map{};
    if(SUCCEEDED(c->Map(cb.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map))){
        std::memcpy(map.pData,&packet,112+count*sizeof(Droplet));
        c->Unmap(cb.Get(),0);
        ID3D11Buffer* params[]={cb.Get()};
        c->VSSetConstantBuffers(1,1,params);
        c->PSSetConstantBuffers(1,1,params);
        c->DrawInstanced(6,count,0,0);
        submitted+=count;
    }
    count=0;
}
inline float fade(float t,float a,float b){return SmoothStep01(Clamp01((t-a)/(b-a)));}
using P=XMFLOAT3;
inline void bubble(P pos,float r,float alpha,float seed,float kind,float stretch){
    if(alpha<.006f || r<.0004f || (kind>=0.f && pos.y>.15f))return;
    if(kind>=0.f)alpha*=1.f-fade(pos.y,-.19f,.09f);
    auto& b=packet.pool[count++];
    b.centerRadius={pos.x,pos.y,pos.z,r};
    b.surface={alpha,seed,kind,stretch};
    if(count==1536u)Push();
}
inline float bit(unsigned seed){return Random(seed*19773u+137907u);}
inline void release(P at,P velocity,float age,float extent,float seed,float angle,
    float lift,float pull,float scatter,float radius,float energy,float kind=0.f){
    const float inertia=.176f*(1.f-std::exp(-age/.176f));
    const float fall=(1.f-std::exp(-age*5.9f))*pull;
    const float phase=age*(4.23f+seed*4.55f)+angle;
    const float span=extent+age*scatter;
    const float wag= (.011f+.023f*seed)*std::min(1.f,age*2.8f);
    const float ca=std::cos(angle),sa=std::sin(angle);
    P center{at.x+ca*span+velocity.x*inertia+.053f*age+wag*std::sin(phase),
             at.y+velocity.y*inertia+lift*(age-inertia)-fall+wag*.46f*std::sin(phase*1.14f),
             at.z+sa*span+velocity.z*inertia-.074f*age+wag*std::cos(phase*.75f)};
    bubble(center,radius,energy,seed,kind,kind>.5f?.21f+.34f*seed:1.f+.24f*(1.f-fade(age,.092f,.34f)));
}
inline void Plunge(float t,int id,bool milk){
    using namespace GullhookArt::Studio::AirPocket;
    if(t>5.49f)return;
    // Torso and limbs close separate pockets. The first sheet of foam penetrates
    // briefly before thinning into strands; the larger globules rise first.
    const unsigned total=milk?109u:528u;
    for(unsigned j=0;j<total;++j){
        const unsigned k=27u*(j+id*534u+(milk?1706u:0u));
        const float u=bit(k+1),v=bit(k+2),a=bit(k+3)*XM_2PI;
        const int bone=j%11<2?Hip:j%11<4?Chest:j%11<6?Cap:(j%11-6)%4+PalmR;
        float spawn=1.117f+(id==1?.067f:id==2?-.052f:0.f)+.469f*u*u;
        P p;
        if(t<spawn || !track[id].get(spawn,bone,p))continue;
        float age=t-spawn;
        if(p.y>.08f){
            const float adjust=std::min(.18f,(p.y+.02f)*.134f);
            spawn+=adjust;age-=adjust;
            if(age<=0.f || !track[id].get(spawn,bone,p))continue;
        }
        p.y=std::min(-.007f,p.y);
        const float life=(milk?.734f:1.22f)+(milk?1.62f:2.52f)*v;
        const float alive=fade(age,0,.116f)*(1.f-fade(age,.33f*life,life));
        if(alive<.006f)continue;
        P trail{};P before;
        if(track[id].get(spawn-.065f,bone,before)){
            trail={(p.x-before.x)*5.45f,(p.y-before.y)*4.75f,(p.z-before.z)*5.45f};
        }
        const float size=bit(k+9);
        const float r=milk?(.082f+.204f*size)*(1.f+age*.45f):.0018f+.0042f*size+.0162f*std::pow(size,10.f);
        p.y+=.099f*(bit(k+7)-.5f);
        release(p,trail,age,.031f+.244f*bit(k+5),bit(k+13),a,
            .29f+.35f*size+.201f*bit(k+4),.17f+1.36f*bit(k+8),.089f+.226f*bit(k+10),r,
            (milk?.23f+.34f*bit(k+11):.62f+.65f*bit(k+11))*alive,milk?1.f:0.f);
    }
}
inline void Breathe(float t,int id,bool milk){
    using namespace GullhookArt::Studio::AirPocket;
    if(t<1.254f)return;
    const float hz=milk?39.f:193.f;
    const int tick=int(t*hz);
    const int first=std::max(int(1.25f*hz),tick-int(hz*(milk?1.37f:3.15f)));
    for(int j=first;j<=tick;++j){
        const unsigned k=(unsigned(j)+15361u*id+1773u*(milk?1u:0u))*21u;
        const float u=bit(k+5),v=bit(k+2);
        const float birth=(float(j)+v)/hz,age=t-birth;
        if(age<0.f)continue;
        const float wet=1.f-fade(birth,2.18f,5.38f);
        const float breath=.112f+(id==1?.144f:id==2?-.167f:0.f);
        const float st=std::fmod(birth+breath,2.36f);
        const float puff=std::max(fade(st,.21f,.294f)*(1.f-fade(st,.49f,.704f)),
            .59f*fade(st,.739f,.788f)*(1.f-fade(st,.86f,.921f)));
        const bool mouth=(j%7<=1 || birth>4.21f && bit(k+3)<.48f);
        if(mouth && birth<1.48f)continue;
        const float gas=mouth?(puff+.067f+.26f*wet):wet+.044f;
        if(u>gas || (milk && birth>4.26f))continue;
        const int source=mouth?Lips:j%9==0?Hip:j%9==1?Chest:(j%9-2)+PalmR;
        P pos,before;
        if(!track[id].get(birth,source,pos))continue;
        P velocity{};
        if(track[id].get(birth-.087f,source,before)){
            float coeff=mouth?1.067f:3.57f;
            velocity={(pos.x-before.x)*coeff,(pos.y-before.y)*coeff,(pos.z-before.z)*coeff};
        }
        if(mouth){
            P back;
            if(track[id].get(birth,Cap,back)){
                velocity.x+=3.36f*(pos.x-back.x);
                velocity.z+=3.36f*(pos.z-back.z);
            }
            // A sideways current takes exhaled bubbles out past the brim.
            // Preserve the old three plumes and the mouth emission anchors.
            if(id==GullhookArt::Bell){
                const float w=1.087f*fade(birth,6.192f,7.23f);
                const float yaw=Becoming::heading(birth);
                velocity.x-=std::cos(yaw)*w;
                velocity.z+=std::sin(yaw)*w;
            }
        }
        const float life=milk?.47f+.837f*v:1.24f+1.86f*v;
        const float alive=fade(age,.003f,.084f)*(1.f-fade(age,.36f*life,life));
        if(alive<.007f)continue;
        const float size=bit(k+7);
        const float r=milk?(.045f+.098f*size)*(1.f+age*.62f):
            (.00186f+.0041f*size+.0156f*std::pow(size,6.f))*(mouth?1.124f-.291f*fade(birth,6.31f,7.63f):.91f);
        pos.y+=.023f*(bit(k+12)-.5f);
        release(pos,velocity,age,(mouth?.011f:.095f)*bit(k+6),bit(k+9),bit(k+4)*XM_2PI,
            .33f+.32f*size+.16f*bit(k+1),.018f*wet,.046f+.141f*bit(k+8),r,
            (milk?.327f*wet:.78f+.29f*size)*alive,milk?1.f:0.f);
    }
}
inline void Crown(float seconds,int id){
    // Asynchronous impacts. The entry edge runs from each heel toward
    // the shoulders, tearing into sheets, cusps and strings of droplets.
    const float t=seconds-(id==0?1.109f:id==1?1.128f:1.232f);
    if(t<=0.f || t>1.032f)return;
    const auto mark=EntryMark(id);
    const float x=mark.x,z=mark.z;
    for(unsigned i=0;i<598;++i){
        const unsigned j=(i+id*601u)*29u;
        const unsigned l=(i/8+id*182u)*11u;
        const float u=bit(j+4),w=bit(j+12),phase=bit(l+1);
        const float b=bit(j+9),jet=bit(l+6);
        const float a=XM_2PI*phase+.168f*(u-.5f);
        const float age=t-(.016f+.043f*bit(l+5)+.091f*b*b);
        if(age<=0.f || age>.76f+.24f*w)continue;
        const float h=.093f+(1.357f+2.837f*jet+.825f*w-.463f*b-4.905f*age)*age;
        if(h<-.07f)continue;
        const float distance=.116f+.133f*u+(.46f+1.248f*bit(l+4)+.71f*w)*age;
        const float end=fade(h,.013f,.19f)*(1.f-fade(age,.31f,.744f))*fade(age,.011f,.062f);
        const float vx=std::cos(a),vz=std::sin(a);
        const float sx=id==0?.169f*(2*jet-1):id==1?.054f*(2*w-1):.15f*(2*u-1);
        const float sz=id==1?.179f*(2*jet-1):.068f*(2*w-1);
        const float size=.0019f+.0051f*u+.0093f*std::pow(w,3.f);
        const float radius=size*(1.f-.456f*fade(age,.031f,.52f));
        bubble({x+distance*vx+sx,h,z+distance*vz+sz},radius,.75f*end,bit(j+5),-1.f,
               1.12f+1.37f*fade(age,.014f,.116f)*(1.f-fade(age,.126f,.39f)));
    }
}
// Follow the crown only until release. Drops carry the momentum of
// the ascending plate. Once clear they travel ballistically under gravity.
// Mount the sources in the exact single-influence region on the crown.
// Bind coordinates in metres, measured from the 110 m form.
inline constexpr P spurs[]={
{-3.269562f,39.494111f,17.118049f},
{-2.597857f,40.080069f,18.183888f},
{-3.402018f,41.677052f,20.958681f},
{-4.066428f,43.478630f,22.411113f},
{-4.500664f,43.989110f,23.769608f},
{-4.372207f,43.999040f,24.622277f},
{-4.698368f,44.082465f,25.800121f},
{-5.398743f,42.970137f,26.757567f},
{-5.065833f,44.386373f,28.228064f},
{-4.737587f,44.382399f,29.684111f},
{-3.296056f,45.633765f,29.073510f},
{-2.799759f,45.929726f,27.165839f},
{-2.373382f,46.261436f,24.513886f},
{-2.799418f,46.092603f,22.635120f},
{-3.620832f,46.245550f,20.611831f},
{-4.611160f,42.844999f,33.636747f},
{-3.316607f,41.193509f,35.105225f},
{-3.477168f,41.564644f,36.225241f},
{-1.849070f,41.923681f,38.162155f},
{-2.753685f,44.718080f,35.782876f},
{-5.680754f,45.411299f,33.969145f},
{-3.886004f,47.292326f,32.682909f},
{-1.024710f,48.370889f,36.480187f},
{-2.807134f,47.592261f,29.723854f},
{1.612628f,39.660957f,16.539968f},
{2.338590f,39.939039f,18.696935f},
{3.343355f,40.741507f,20.911713f},
{2.627723f,44.875003f,22.613442f},
{4.330223f,43.295890f,23.625084f},
{4.201139f,43.236302f,24.672859f},
{4.611874f,42.660273f,25.915737f},
{4.481173f,43.035685f,26.750342f},
{4.488612f,42.630477f,28.340069f},
{4.055992f,43.375342f,29.857534f},
{2.724162f,44.461848f,28.632722f},
{2.152849f,45.075616f,27.180290f},
{2.446433f,45.836371f,24.535564f},
{1.977446f,46.299179f,22.515890f},
{1.322000f,45.498698f,20.998426f},
{3.382223f,41.433523f,32.993081f},
{3.262658f,41.450616f,35.215633f},
{3.193348f,42.225274f,36.021337f},
{2.858027f,42.302740f,38.272243f},
{2.615317f,45.421233f,35.678100f},
{4.528324f,44.660481f,33.676489f},
{2.912005f,46.346848f,32.285479f},
{0.731417f,46.658699f,38.073528f},
{2.859830f,48.418561f,30.244126f}
};
struct CrownTrack {
    struct Sample {
        float t=-1.f;
        XMFLOAT4X4 mat{};
    };
    static constexpr int cap=318;
    Sample stamps[cap],current;
    int begin=0,end=0;
    static XMMATRIX mix(const Sample& a,const Sample& b,float t){
        const float w=Clamp01((t-a.t)/std::max(b.t-a.t,.000001f));
        XMMATRIX m=XMLoadFloat4x4(&a.mat);
        XMMATRIX n=XMLoadFloat4x4(&b.mat);
        for(int i=0;i<4;++i)m.r[i]=XMVectorLerp(m.r[i],n.r[i],w);
        return m;
    }
    void record(float time,XMMATRIX m){
        if(time<0 || time>=5.20f)return;
        Sample s;s.t=time;XMStoreFloat4x4(&s.mat,m);
        const int last=std::min(cap-1,int(time*60.f));
        if(current.t<0 || time<current.t-.0001f || time>current.t+.44f){
            begin=last;stamps[last]=s;end=last+1;
        }else{
            for(;end<=last;++end){
                auto& at=stamps[end];at.t=end*(1.f/60.f);
                XMStoreFloat4x4(&at.mat,mix(current,s,at.t));
            }
        }
        current=s;
    }
    XMMATRIX at(float t)const{
        const int i=std::clamp(int(t*60.f),begin,end-1);
        return mix(stamps[i],i+1<end?stamps[i+1]:current,t);
    }
};
inline CrownTrack crown{};
#include "studio_water.h"
inline P seaFoot{};
inline void Runnels(float t){
    if(t<.035f || t>=5.08f || !crown.end || std::abs(crown.current.t-t)>.01f)return;
    const float earliest=crown.stamps[crown.begin].t;
    const float hold=fade(t,.033f,.273f)*(1.f-fade(t,4.28f,5.059f));
    if(hold<.0001f)return;
    // Each emission leaves the skin once. Inherit the material velocity
    // over a longer interval, then let air drag and gravity separate the
    // light mist from the heavy drops. Never connect two emission sites.
    for(int i=0;i<int(std::size(spurs));++i){
        const unsigned key=290897u+i*31907u;
        const float side=spurs[i].x>0.f?1.f:-1.f;
        const bool high=i%24>=10 && i%24<=14;
        const float seed=bit(key+5);
        const float width=(high?.064f:.106f)+.134f*bit(key+3);
        const float strength=(high?.369f:.513f)+.33f*bit(key+9);
        const float start=.017f+.163f*bit(key+1);
        const float stop=1.456f+(high?1.33f:1.78f)*bit(key+2);
        const float life=.947f+.838f*bit(key+8);
        if(t<start || t>=stop+life)continue;
        auto q=XMVectorSetW(XMLoadFloat3(spurs+i),1.f);
        const float rate=35.f+21.f*seed;
        const int first=std::max(0,int((t-start-life)*rate));
        const int last=int((std::min(stop,t)-start)*rate);
        for(int j=first;j<=last;++j){
            const unsigned id=key+1307u*j;
            const float born=start+(j+.91f*bit(id+23))/rate;
            const float a=t-born;
            if(born<earliest+.028f || a<0.f || a>life)continue;
            const auto source=crown.at(born);
            const auto tap=XMVector4Transform(q,source);
            const float wet=fade(XMVectorGetY(tap),-.239f,.576f);
            if(wet<.01f)continue;
            const float step=std::min(.116f,born-earliest);
            const auto prev=XMVector4Transform(q,crown.at(born-step));
            const float size=bit(id+1),splash=bit(id+2);
            const float thickness=.35f+.65f*fade(born,.0f,1.88f);
            const float r=width*thickness*(.44f+.85f*size);
            const float w=std::sin(29.3f*seed+born*(8.24f+seed*6.82f));
            const float damp=(1.f-std::exp(-2.71f*a))*(.09f+.087f*splash);
            const auto d=XMVectorClamp((tap-prev)*(1.f/step),XMVectorSet(-5,-7,-5,0),XMVectorSet(5,30,5,0));
            const float cross=side*(.677f+1.11f*seed+.33f*w+.961f*bit(id+7));
            const auto axis=XMVector3Normalize(source.r[0]);
            const auto fore=XMVector3Normalize(source.r[2]);
            const float tilt=(bit(id+6)-.61f)*(.18f+.974f*a);
            const float fall=a*(2.571f+.641f*w+1.63f*splash+4.905f*a);
            const auto x=tap+d*damp+axis*(cross*(.036f+a)*thickness)+fore*tilt
                +XMVectorSet(.426f*a*a,-fall,-a*(.614f+.773f*a+.19f*w),0.f);
            P at;XMStoreFloat3(&at,x);
            const float envelope=fade(born,start,start+.29f)*(1.f-fade(born,stop-.55f,stop));
            const float alive=fade(a,.0f,.061f)*(1.f-fade(a,life*.286f,life));
            const float opacity=wet*hold*envelope*strength*alive*fade(at.y,-.36f,.72f);
            if(opacity<.0091f)continue;
            const float tile=bit(id+8);
            bubble(at,r*(1.16f+.593f*a),opacity*(.49f+.52f*tile),tile,-4.f,1.72f+1.49f*splash);
            // Individual drops peel away from the outside edge of each sheet.
            P p=at;
            p.x+=(bit(id+9)-.5f)*(.14f+.58f*a);
            p.y-=a*bit(id+17)*1.74f;
            p.z+=(bit(id+11)-.5f)*(.281f+.743f*a);
            bubble(p,r*(.079f+.146f*tile),opacity*(.58f+.54f*splash),size,-3.f,1.56f+1.82f*seed);
        }
    }
}
inline void Displacement(float t){
    if(t<0.f || t>5.08f)return;
    const float hold=(.59f+.41f*fade(t,0.f,.314f))*(1.f-fade(t,3.385f,5.058f));
    const float front=fade(t,0.f,4.82f);
    const float elapsed=t+.254f;
    const auto along=Passage::Base();
    const float settle=fade(t,.35f,1.864f);
    // Foaming edge of the wave front below the breaching body.
    // The camera is close to sea level here. Separate the receding film
    // from the few high plumes and let the tops of the latter fall away.
    for(int i=0;i<1912;++i){
        const unsigned key=1838365u+i*3307u;
        const float theta=bit(key+1)*XM_2PI;
        const float u=bit(key+2),v=bit(key+3),seed=bit(key+4);
        const float ridges=.684f+.224f*std::sin(7.f*theta+.853f*elapsed)+.169f*std::cos(theta*13.f-.794f*elapsed);
        const float wave=.566f*std::sin(theta*23.f+elapsed*4.68f)+.73f*std::sin(theta*9.f-elapsed*2.376f);
        const float rim=.5f+.5f*std::sin(theta*18.f+wave+front*6.39f);
        const float face=1.f-u;
        const float foam=i%4<2?1.f:0.f;
        const float surge=.66f+.34f*std::cos(theta*3.f+.29f*elapsed);
        const float radius=10.49f+10.61f*u+2.372f*wave+front*(3.752f+foam*(9.8f+seed*8.41f))+.636f*elapsed;
        const float lift=ridges*surge*(.891f+4.775f*face)*(.402f+.598f*rim);
        const float height=.225f+v*(.197f+lift*(1.f-.841f*foam))+.582f*wave-.86f*front;
        const float width=(.673f+1.915f*seed)*(1.f+.41f*foam);
        const float swell=.773f+.14f*wave;
        const float x=std::cos(theta),z=std::sin(theta);
        const P center{along.x+(seaFoot.x-along.x)*settle+x*radius,height,
                       along.z+(seaFoot.z-along.z)*settle+z*radius*1.11f};
        const float power=hold*(.369f+.61f*ridges)*(.065f+.141f*seed)*swell*(1.f-.084f*foam);
        bubble(center,width,power,seed,-5.f,(.637f+1.13f*lift/3.83f)*(1.f-.476f*foam));
        // Heavy, rough crest at the inside of a breaking wave. Lofting air
        // separates into fine drops across the same arc on the next beat.
        for(unsigned j=0;j<2;++j){
            const float s=bit(key+31+j);
            const float a=std::fmod(elapsed*(.413f+.159f*u)+2.f*s,1.f)*1.83f;
            const float r=radius+.46f+(3.982f+2.64f*seed)*a;
            const float y=height+(3.16f+6.14f*ridges+1.942f*s-3.f*foam)*a-4.905f*a*a;
            const float mist=fade(a,0,.216f)*(1.f-fade(a,.644f,1.764f));
            if(y<0 || mist<.01f)continue;
            const P p{center.x+x*(r-radius),y,center.z+z*(r-radius)*1.11f};
            bubble(p,.043f+.146f*s*s,hold*mist*(.264f+.321f*seed),s,-6.f,1.38f+.31f*ridges);
            if(!j && foam<.5f && a<1.365f){
                const float tear=hold*mist*(1.f-fade(a,.46f,1.362f));
                bubble(p,.25f+.628f*s,tear*(.153f+.252f*v),v,-5.f,1.41f+.764f*seed);
            }
        }
    }
}
inline void Breach(float age){
    if(age<0.f || age>1.47f)return;
    const auto start=Passage::CrownAt(0.f),finish=Passage::CrownAt(1.96f);
    const float fadeOut=1.f-fade(age,1.114f,1.461f);
    for(int i=0;i<2386;++i){
        const unsigned k=1573u*i+910731u;
        const float strand=bit(k+3);
        const float t=.011f+.783f*bit(k+1);
        const float a=age-t;
        if(a<0.f || a>1.405f)continue;
        const float seed=bit(k+4),fine=bit(k+5);
        const float th=XM_2PI*bit(k+6)+.34f*t;
        const float ax=std::cos(th),az=std::sin(th);
        // Sample the rise at emission, then release the drop.
        const float u=t/1.96f;
        const float progress=u*(1.55f-.10f*u-.45f*u*u);
        const float x=start.x+(finish.x-start.x)*progress;
        const float z=start.z+(finish.z-start.z)*progress;
        const float y=start.y+(finish.y-start.y)*progress;
        const float radius=2.106f+3.334f*strand+1.876f*fine+1.155f*t+(.25f+5.676f*fine)*a;
        const float h=y+.836f+1.66f*fine+(6.42f+11.13f*seed+10.4f*(1.f-progress))*a-4.905f*a*a;
        const float lift=fade(h,-.13f,.36f);
        const float flow=fade(a,.003f,.085f)*(1.f-fade(a,.452f,1.14f))*fadeOut;
        const float size=.0066f+.0214f*std::pow(fine,1.78f)+.0169f*strand*strand;
        const P at{x+ax*radius+.18f*a*a,h,z+az*radius-1.01f*a*a};
        if(lift<.999f)
            bubble(at,size*1.391f,flow*(1.f-lift)*.83f,seed,0.f,1.f+.31f*strand);
        if(lift>.001f)
            bubble(at,size,flow*lift*.886f,seed,-2.f,1.094f+.95f*fade(a,0,.61f));
    }
}
inline void Draw(XMMATRIX view,XMMATRIX proj,const P& eye,float t){
    if(!cb || !ps || !vs || !g_renderer.alphaBlendState || !g_renderer.stylizedDepthSrv || t<1.074f)return;
    auto* c=g_renderer.context.Get();
    D3D11_VIEWPORT screen{};UINT one=1;c->RSGetViewports(&one,&screen);
    if(!one || screen.Width<1.f || screen.Height<1.f)return;
    XMStoreFloat4x4(&packet.vp,view*proj);
    XMFLOAT4X4 m{};XMStoreFloat4x4(&m,proj);
    packet.focal={m._11,m._22,m._33,m._43};
    packet.pixel={1.f/screen.Width,1.f/screen.Height,t,1.f};
    packet.focus=story.compassLight;
    c->VSSetShader(vs.Get(),nullptr,0);
    c->PSSetShader(ps.Get(),nullptr,0);
    c->PSSetShaderResources(4,1,mistShape.GetAddressOf());
    c->PSSetSamplers(2,1,mistRead.GetAddressOf());
    c->PSSetShaderResources(1,1,g_renderer.stylizedDepthSrv.GetAddressOf());
    c->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffffu);
    submitted=count=0;
    if(!Immersion()){
        const auto b=Passage::Base();
        packet.focus={b.x,b.y+.16f,b.z,-1.f};
        Displacement(Crest());
        Runnels(Crest());
        Drain(Crest());
        Breach(Crest());
    }
    if(t<1.863f)for(int i=0;i<3;++i)Crown(t,i);
    if(Immersion() && eye.y<-.036f)for(int pass=0;pass<2;pass++)for(int i=0;i<3;++i){
        Plunge(t,i,pass==0);
        Breathe(t,i,pass==0);
    }
    Push();
    c->OMSetBlendState(nullptr,nullptr,0xffffffffu);
    c->VSSetShader(g_renderer.blitVs.Get(),nullptr,0);
    ID3D11Buffer* none[]={nullptr};
    c->VSSetConstantBuffers(1,1,none);
    c->PSSetConstantBuffers(1,1,none);
    if(Review()){
        static float next=0;
        if(t>=next || t<next-.51f){
            char buf[128]{};
            std::snprintf(buf,sizeof buf,"time=%.3f air=%u view=%.2f target=%.0fx%.0f",t,submitted,eye.y,screen.Width,screen.Height);
            WriteRuntimeDiagnostic("studio_effervescence",buf);
            next=t+.374f;
        }
    }
}
} // namespace Effervescence
