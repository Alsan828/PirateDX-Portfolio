#pragma once

// The existing tileable cloud field supplies a sub-cell 3-D turbulence band.
// This forward declaration avoids a dependency on the atmosphere render pass.
namespace CloudVolume { extern ComPtr<ID3D11ShaderResourceView> baseNoise; }
// A finite layer of airborne water above the active breaker grid. Coordinates
// are physical metres; the camera only selects a window of whole cells.
// Channel X is extinction per metre, Y is extinction times vertical speed.
// The liquid sheet, ballistic fragments and suspended spray share a surface.
inline constexpr const char* kSpraySuspension=R"AIRSEA(
Texture3D<float2> mistHistory : register(t49);
Texture2D<uint> mistColumns : register(t50);
StructuredBuffer<uint4> mistTiles : register(t51);
Texture3D<float4> mistWisps : register(t52);
cbuffer DriftSettings : register(b5) {
    float4 spindrift; // crest source, flight height, optical breakup, wind stretch
    float4 sprayWind; // integrated fetch, integrated subcell drift, current speed, reserved
};
RWTexture3D<float2> mistOutput : register(u5);
RWTexture2D<uint> mistBits : register(u6);
AppendStructuredBuffer<uint4> mistActive : register(u7);
static const float mistFloor=-5.6;
static const float mistStep=.46;
static const float mistWidth=144.;
static const float mistInvHeight=1./(32.*.46);

float2 MistOrigin(){return wwGrid.xy+28.;}
float3 MistUv(float3 p){
    return float3((p.xz-MistOrigin())/mistWidth,(p.y-mistFloor)*mistInvHeight);
}
[numthreads(8,8,1)]
void CSSpraySuspension(uint3 id:SV_DispatchThreadID) {
    float2 xz=MistOrigin()+.5*(float2(id.xy)+.5);
    float2 uv=WhiteUv(xz);
    float4 wave=wwSurface.SampleLevel(sceneSampler,uv,0);
    // Trace the horizontally displaced water beneath this column. The
    // previous-surface lookup is in material coordinates as well.
    uv=WhiteUv(xz-wave.xz);
    wave=wwSurface.SampleLevel(sceneSampler,uv,0);
    uv=WhiteUv(xz-wave.xz);
    wave=wwSurface.SampleLevel(sceneSampler,uv,0);
    float sea=wave.y+wwMaterial.w;
    float dt=wwAdvance.z;
    float2 shift=wwAdvance.xy*(wwGrid.z*wwGrid.w);
    float4 previous=wwLastSurface.SampleLevel(sceneSampler,uv+shift,0);
    float upward=clamp((wave.y-previous.y)/max(.004,dt),-4,4)*previous.w*wwAdvance.w;
    float4 foam=wwWater.SampleLevel(sceneSampler,uv,0);
    int2 cell=int2(floor(uv*(1./(wwGrid.z*wwGrid.w))));
    float strike=ImpactAt(cell);
    float4 wash=0;
    [branch] if(wwMaterial.y>.001)wash=hullStream.SampleLevel(sceneSampler,uv,0);
    float2 wind=normalize(oceanFlowParams.zw+float2(.001,0));
    float2 side=float2(-wind.y,wind.x);
    float windMps=sprayWind.z;
    float2 fetch=xz-wind*sprayWind.x;
    float gust=FoamNoise2D(fetch*.287);
    float eddy=FoamNoise2D(fetch.yx*.608+.73*gust);
    float rising=smoothstep(-.87,2.92,upward);
    float breaker=smoothstep(.33,.98,foam.x)*(.21+.79*rising);
    float impact=smoothstep(.27,.93,strike);
    // The residual wash is already settling. A hull must displace water
    // again before it can drive another high jet from the same location.
    float burst=smoothstep(.14,.81,wash.x+.052*wash.y);
    float launch=1.10+1.56*gust+1.35*impact+1.80*burst+.36*max(upward,0);
    float sheet=(1.64*breaker+1.72*impact);
    float injected=(sheet+4.82*burst)*(.15+1.21*smoothstep(.21,.82,.67*gust+.33*eddy));
    float2 driftXZ=wind*(windMps*(.69+.42*gust))+side*((eddy-.5)*3.7)+.29*wash.zw;
    // Wind peels water off a moving spill, with the strongest gusts
    // concentrating it at a small fraction of the active front. Let
    // clearance and upward flux drive later motion, never the screen.
    float waveWeight=saturate(wwStrength.z)*saturate(1.-1.55*burst);
    float active=saturate(spindrift.x)*waveWeight;
    float2 small=.5+(uv-.5)*(wwMicroGrid.z/wwGrid.w);
    float broken=0;
    float formation=0;
    float local=1.-smoothstep(.32,.45,length(small-.5));
    [branch] if(active*local>0 && wwFrothOptics.x>0) {
        float4 a=wwFroth.SampleLevel(sceneSampler,small,0);
        float2 d=side*(.21*wwMicroGrid.z);
        float4 b=wwFroth.SampleLevel(sceneSampler,small+d,0);
        float4 c=wwFroth.SampleLevel(sceneSampler,small-d,0);
        float instant=max(a.x,.86*max(b.x,c.x));
        float ridge=smoothstep(.085,.49,instant+.19*max(0,a.w));
        broken=ridge*local;
        formation=local*smoothstep(.018,.32,a.x+.25*(b.x+c.x)-a.y);
    }
    float2 q=(uv/wwGrid.w+wwGrid.xy)-wwCurrent.xy;
    float2 span=float2(dot(q,wind),dot(q,side));
    float train=FoamNoise2D(span*float2(.49,.195)+float2(-.61,.13)*cameraPositionTime.w);
    float2 gustFrame=float2(dot(fetch,wind),dot(fetch,side));
    float chop=FoamNoise2D(gustFrame*float2(.29,.538)+.79*train);
    float streak=smoothstep(.345,.75,.42*gust+.31*train+.27*chop);
    float fresh=smoothstep(.23,.88,foam.x+.23*foam.w+.17*impact);
    float loaded=fresh*(.37+.69*rising)*(.12+.53*streak+.41*broken+.27*formation);
    float flurry=formation*broken*smoothstep(.13,.52,foam.x+.41*foam.y);
    float release=loaded*(.74+.41*gust)+.47*flurry+.23*impact;
    float slot=smoothstep(.22,.78,release+.27*streak-.17);
    float throwRate=(1.54+5.37*slot*slot)*max(0,release-.075);
    // Detachment favours a rising ridge, not a raft of old bubbles.
    float impulsive=smoothstep(.01,.84,formation*.59+impact*.5+broken*.41+streak*.42);
    float plumeGain=.23+.48*impulsive+.27*rising;
    float crestJet=waveWeight*spindrift.x*throwRate*(.11+.72*streak+.47*formation)*plumeGain;
    // The dense part of a breaking lip stays in the water and the crown.
    // Only its torn edge is available for entrainment. Saturate that
    // supply under sustained forcing, preserving individual short pulses.
    float margin=smoothstep(.064,.71,formation*.54+broken*.56+impact*.31);
    float caught=smoothstep(.27,.82,.58*chop+.24*train+.18*gust);
    float exposed=.23+.49*margin+.28*caught;
    crestJet=crestJet*exposed/(1.+.372*crestJet);
    injected*=1.-active*.71;
    injected+=crestJet;
    float roll=lerp(1.83,3.42,slot)+.39*upward+.83*(chop-.5)+.51*caught;
    float sourceStrength=saturate(crestJet/max(.001,injected));
    launch=lerp(launch,clamp(roll*spindrift.y,.69,6.43),sourceStrength);
    // A gust can pull the edge off a lifting crest. Keep the mass of
    // the emitted cloud fixed. Give only its faster, finer fraction a
    // higher vertical velocity. Wake bursts retain their own impulses.
    float gale=active*smoothstep(4.23,6.64,windMps)*saturate(wwMaterial.x);
    float torn=smoothstep(.22,.77,.52*streak+.32*caught+.24*broken+.23*impact);
    float flick=sourceStrength*torn*smoothstep(-.37,2.16,upward+1.36*impact);
    float throwSpeed=min(6.49,launch*(1.21+.29*chop)+.385*max(0,upward));
    launch=lerp(launch,throwSpeed,gale*flick);
    // Young, heavy fragments leave the ridge slowly and separate as
    // they disperse. Motion remains tied to the wind between injections.
    float2 slip=wind*(windMps*(.74+.27*gust+.16*streak)*spindrift.w)
               +side*((eddy-.5)*2.26+(train-.5)*.85);
    driftXZ=lerp(driftXZ,slip,active*.86);
    float2 back=(float2(id.xy)+.5+wwAdvance.xy-2*dt*driftXZ)/288.;
    float radius=length(xz-cameraPositionTime.xz);
    float boundary=(1-smoothstep(65.,71.,radius))*wave.w;
    bool valid=wwAdvance.w>.5 && all(back>0)&&all(back<1);
    float lift=(gust-.5)*2.83+(eddy-.5)*2.08;
    float loss=exp2(-dt*(2.24+.61*gust));
    lift+=active*((chop-.5)*1.63+(streak-.5)*1.49);
    loss*=exp2(-dt*active*(1.12+.82*(1.-streak)));
    // Once the suspended water has left the face, use loft and
    // momentum at the transported sample. The wind path has already
    // carried it away from the source. It must not inherit the current
    // launch velocity of a new crest rising underneath it.
    float windLift=clamp(.64+1.62*(chop-.32)+1.11*(eddy-.53)+.92*(streak-.38),-.34,2.08);
    float decay=exp(-1.77*dt);
    float retained=exp2(-dt*(1.41+.45*gust+.72*(1.-streak)));
    // Treat vertical transport as a flux. A low density layer above a jet
    // must never get the full launch speed of the sea beneath it. With the
    // old inverse lookup that duplicated water all the way to the ceiling.
    // Consecutive slices reuse their shared face, including signed momentum.
    float2 current=valid?mistHistory.SampleLevel(sceneSampler,float3(back,.5/32.),0):0;
    float2 fromBelow=0;
    float courant=dt/mistStep;
    float outgoing=clamp(courant*current.y/max(current.x,.00001),-1.,1.);
    uint mask=0;
    [loop] for(uint h=0;h<32;++h) {
        float altitude=mistFloor+(float(h)+.5)*mistStep;
        float above=altitude-sea;
        float2 upper=0;
        [branch] if(valid && h<31u && boundary>0)
            upper=mistHistory.SampleLevel(sceneSampler,float3(back,(h+1.5)/32.),0);
        float upperFlux=clamp(courant*upper.y/max(upper.x,.00001),-1.,1.);
        float2 flux=current*(1.-abs(outgoing))+fromBelow+upper*max(-upperFlux,0.);
        fromBelow=current*max(outgoing,0.);
        current=upper;
        outgoing=upperFlux;
        precise float2 next=0;
        if(above>-.21 && boundary>0) {
            float airborne=flux.y/max(.00001,flux.x);
            float velocity=airborne;
            velocity+=dt*(lift-1.78-2.15*velocity);
            velocity-=active*dt*(1.74+.49*max(0,velocity));
            float plume=gale*smoothstep(.18,1.17,above+.14*max(airborne,0));
            float carry=plume*smoothstep(-.62,1.9,airborne);
            // Closed form over the frame for a suspended droplet in
            // moving air. Fade buoyancy well below the volume ceiling.
            float flow=(windLift+.40*lift-1.53)*(1.-smoothstep(4.6,7.7,altitude))-.42;
            velocity=lerp(velocity,airborne*decay+flow*((1.-decay)/1.77),carry);
            float disperse=1.-smoothstep(.001,.046,flux.x);
            float persistence=lerp(loss,retained,plume*(.53+.47*torn));
            float2 column=float2(1,clamp(velocity,-2.9,6.55))*flux.x*persistence*
                 exp2(-dt*(2.8-1.32*carry)*disperse);
            float z=(above-.28-.16*burst-.08*impact)/(.27+.16*gust+.16*burst);
            z=lerp(z,(above-.18-.116*slot-.043*impact)/(.191+.105*streak),sourceStrength);
            float source=injected*dt*exp2(-z*z*1.49);
            column+=float2(1,launch)*source;
            // Re-entrained liquid is removed by the actual passing face.
            next=column*boundary*smoothstep(-.20,.16,above);
            next*=min(1.,2.7/max(.001,next.x));
        }
        if(dt==0 && valid)
            next=mistHistory.Load(int4(int2(id.xy)+int2(wwAdvance.xy),h,0));
        if(next.x>.00265)mask|=(1u<<h);
        mistOutput[uint3(id.xy,h)]=next;
    }
    mistBits[id.xy]=mask;
}
// One draw instance per occupied two-metre column. Include neighbouring
// texels so that support is continuous across trilinear cell boundaries.
)AIRSEA" R"AIRSEA([numthreads(8,8,1)]
void CSSprayTiles(uint3 id:SV_DispatchThreadID){
    int2 p=int2(id.xy*4);
    uint mask=0;
    [unroll] for(int z=-1;z<=4;++z) [unroll] for(int x=-1;x<=4;++x)
        mask|=mistColumns.Load(int3(p+int2(x,z),0));
    if(mask!=0)mistActive.Append(uint4(id.xy,max(0,(int)firstbitlow(mask)-1),min(32u,firstbithigh(mask)+2u)));
}
struct SprayTile {
    float4 pos:SV_POSITION;
    float3 ray:TEXCOORD0;
    nointerpolation float3 low:TEXCOORD1;
    nointerpolation float3 high:TEXCOORD2;
    nointerpolation float3 face:TEXCOORD3;
};
SprayTile VSSprayVolume(uint vertex:SV_VertexID,uint instance:SV_InstanceID) {
    uint4 bounds=mistTiles[instance];
    float2 xz=MistOrigin()+float2(bounds.xy)*2.;
    SprayTile o;
    o.low=float3(xz.x,mistFloor+mistStep*bounds.z,xz.y);
    o.high=float3(xz.x+2.,mistFloor+mistStep*bounds.w,xz.y+2.);
    uint side=vertex/6;
    uint axis=side/2;
    const uint corners[6]={0,1,2,2,1,3};
    uint n=corners[vertex%6];
    float3 base=float3(side&1,n&1,n>>1);
    float3 corner=axis==0?base:axis==1?base.zxy:base.yzx;
    o.face=float3(axis==0,axis==1,axis==2)*((side&1)?1.:-1.);
    float3 p=lerp(o.low,o.high,corner);
    o.ray=p-cameraPositionTime.xyz;
    o.pos=mul(mul(float4(WorldCurvatureRenderPoint(p),1),view),projection);
    // The exit half of a prism supplies its coverage. Reject the entry
    // face as a unit. This sign is constant for its six vertices.
    if(dot(o.ray,o.face)<=.00001)o.pos=float4(-2,-2,0,1);
    // Test a lower bound on the entire column, never the exit depth.
    // The pixel shader still clips both ends against native scene depth,
    // even when the near plane or the eye cuts the volume.
    float3 middle=(o.high+o.low)*.5;
    float z=mul(float4(middle,1),view).z-.5*length(o.high-o.low)-.036;
    float4 nearest=mul(float4(0,0,max(0.,z),1),projection);
    o.pos.z=o.pos.w*saturate(nearest.z/max(nearest.w,.00001));
    return o;
}
[earlydepthstencil]
float4 PSSprayVolume(SprayTile i):SV_TARGET0 {
    // Integrate on the exit face, including when the eye is inside. The
    // hardware depth of the scene clips the *interval*, not the exit face.
    clip(dot(i.ray,i.face)-.00001);
    float3 d=normalize(i.ray);
    float3 inv=rcp(lerp(min(d,-.000001),max(d,.000001),step(0,d)));
    float3 a=(i.low-cameraPositionTime.xyz)*inv;
    float3 b=(i.high-cameraPositionTime.xyz)*inv;
    float3 nearT=min(a,b),farT=max(a,b);
    float lo=max(.23,max(max(nearT.x,nearT.y),nearT.z));
    float hi=min(farT.x,min(farT.y,farT.z));
    uint width,height;
    depthTexture.GetDimensions(width,height);
    float raw=depthTexture.Load(int3(i.pos.xy,0)).r;
    float depth=ViewDepthFromHardwareDepth(raw,i.pos.xy/float2(width,height));
    hi=min(hi,depth/max(.05,mul(float4(d,0),view).z));
    clip(hi-lo-.0001);
    // Subcell detail is a field in the air, independent of the orientation
    // and extent of a draw tile. Integrate the density along the whole ray.
    // The same ray can cross many adjacent draw tiles. Intersect each
    // with a common stack of intervals. Only the two boundary samples
    // may move when a tile edge crosses the ray or a wave cuts it off.
    const float pitch=0.125f;
    float first=floor(lo/pitch);
    int count=clamp(int(ceil(hi/pitch)-first),1,122);
    float3 start=cameraPositionTime.xyz;
    float2 wind=normalize(oceanFlowParams.zw+float2(.001,0));
    float3 sweep=float3(wind.x,.119,wind.y)*sprayWind.y;
    // Rotate to keep the sampling lattice independent of the fluid grid.
    float3x3 frame=float3x3(.36,.48,-.8, -.8,.60,0., .48,.64,.60);
    float3 coordinates=mul(frame,(start-sweep)*float3(.242,.287,.237));
    float3 advance=mul(frame,d*float3(.242,.287,.237));
    float3 fromWind=float3(wind.x,0,wind.y);
    float3 crossWind=float3(-wind.y,0,wind.x);
    // Wind-aligned air motion and smaller ascending tongues. Advect a
    // different phase through each height rather than painting a flat fog.
    float3x3 gustBasis=float3x3(.123*fromWind-.065*float3(0,1,0),
                        .83*crossWind+.098*fromWind,1.28*float3(0,1,0)-.183*fromWind);
    float3 downwind=mul(gustBasis,start-sweep*float3(1.04,.96,1.04));
    float3 increment=mul(gustBasis,d);
    // Suspend fine droplets in coherent ropes of moving air. The strand
    // follows the integrated wind path and rises at the downwind end.
    // The longer wave can be integrated without another march.
    float3x3 ropeFrame=float3x3(.051*fromWind+.033*crossWind,
         .32*crossWind-.022*fromWind,.514*float3(0,1,0)-.136*fromWind);
    float3 ribbon=mul(ropeFrame,start-sweep*float3(1.10,1.49,1.10));
    float3 along=mul(ropeFrame,d);
    // Band limit along the integration segment as well as across the
    // pixel cone. The two differently stretched fields need separate mips.
    float2 spans=float2(dot(advance,advance),dot(increment,increment));
    float strandSpan=dot(along,along);
    float tau=0;
    [loop] for(int j=0;j<count;++j){
        float edge=(first+float(j))*pitch;
        float enter=max(lo,edge);
        float exitT=min(hi,edge+pitch);
        float t=.5*(enter+exitT);
        float stepLength=max(0.,exitT-enter);
        float3 p=start+d*t;
        float2 fog=mistHistory.SampleLevel(sceneSampler,MistUv(p),0);
        float cone=clamp(.048*t,1.,4.);
        float sweepPixels=(64.*0.15f)*stepLength;
        float2 mips=.5*log2(cone*cone*float2(1.,1.24833)+sweepPixels*sweepPixels*spans);
        float detail=saturate(spindrift.z*wwStrength.z)*(1.-smoothstep(56.,102.,t));
        float4 turbulent=mistWisps.SampleLevel(seaFilmWrap,coordinates+advance*t,mips.x);
        float opacityNoise=dot(turbulent,float4(.26,.33,.33,.34))-.165;
        float filament=smoothstep(.255,.697,opacityNoise);
        float sigma=(fog.x+.060*max(0,fog.y))*(.145+1.57*filament);
        [branch] if(detail>.001 && fog.x>.00032){
            // Advect a shorter wind-aligned band through the larger
            // cell. Evaporating veils leave holes between dense strands.
            float3 tc=downwind+increment*t+.148*(turbulent.zyx-.5);
            float4 w=mistWisps.SampleLevel(seaFilmWrap,tc,mips.y);
            float curls=.46*w.x+.24*w.y+.34*w.z+.27*w.w;
            float body=smoothstep(.014,.142,fog.x);
            float rise=saturate(.19*max(0,fog.y)/max(.003,fog.x));
            float thread=smoothstep(.471,.893,curls+.21*(opacityNoise-.39)+.11*body);
            float billow=smoothstep(.27,.64,opacityNoise+.12*(curls-.5));
            // Limit extinction inside a packed jet. At a distance the
            // integral is smooth, with gaps in the wind-torn leading edge.
            float feather=smoothstep(.395,.697,.39*w.w+.23*w.g+.38*turbulent.x+.21*thread);
            // The thinnest airborne filaments occupy a small fraction
            // of the marching interval. Avoid a solid halo around the
            // dense core, letting high momentum strands catch the light.
            float limb=smoothstep(.31,.84,feather*.49+.32*thread+.26*rise);
            float veil=smoothstep(.347,.752,.51*w.x+.36*w.z+.19*billow-.12*w.y);
            float shred=.047+thread*(.36+.69*billow)*(.42+.97*veil)+.18*feather;
            float dense=fog.x+.068*max(0,fog.y);
            float column=dense/(1.+1.56*dense);
            float spray=column*shred*(.39+.21*body+.45*rise+.27*limb);
            float root=smoothstep(.002,.054,fog.x);
            spray*=lerp(.55,1,root);
            // Fast aerosol is visible as a torn stream above the lip.
            // Avoid lifting the extinction of the dense root or the
            // windless haze at the far edge of the volume.
            float jet=smoothstep(.12,.70,rise)*(1.-smoothstep(.057,.225,fog.x));
            float sweepGain=smoothstep(4.23,6.64,sprayWind.z)*saturate(wwMaterial.x);
            spray*=1.+sweepGain*jet*(.63+1.11*feather);
            float pluck=sweepGain*smoothstep(.02,.41,rise+.26*body)
                *smoothstep(.0021,.023,fog.x)*(1.-smoothstep(.083,.22,fog.x));
            [branch] if(pluck>.0002){
                float mip=.5*log2(cone*cone+sweepPixels*sweepPixels*strandSpan);
                float3 keel=ribbon+along*t+.048*(turbulent.wxz-.48);
                float4 r=mistWisps.SampleLevel(seaFilmWrap,keel,mip);
                float fibre=.44*r.w+.43*r.x+.36*r.z-.19*r.y+.09*(thread-.5);
                float gust=smoothstep(.47,.736,fibre+.14*(feather-.49));
                // A filament catches light from the overcast sky along
                // its length. Leave pockets of clear air between gusts.
                float drape=gust*gust*(1.-smoothstep(.027,.119,fog.x));
                float streak=smoothstep(.103,.424,.92*abs(r.x-r.w)+.44*abs(r.y-r.z)
                             +.39*abs(w.x-w.z)+.14*abs(veil-.5));
                float caught=drape*(.27+2.33*streak);
                float scatter=column*caught*(.56+1.21*rise)*(.50+.56*veil);
                spray+=pluck*(spray*(1.86*caught-.36)+scatter);
            }
            sigma=lerp(sigma,spray*spindrift.z,detail);
        }
        // Integrate the lens clearance at the sample, not at the exit
        // of its arbitrary tile. Splitting a column must preserve tau.
        tau+=sigma*stepLength*smoothstep(.42,2.08,t);
    }
    tau*=wwMaterial.x*wwDevelop.z;
    clip(tau-.001);
    float opacity=1-exp(-tau);
    // A diffuse sky source per ray makes extinction compositing independent
    // of the order of the GPU append list.
    float daylight=smoothstep(-.17,.26,sunDirection.y);
    float sheen=pow(saturate(dot(d,sunDirection.xyz)),6)*saturate(sunColorIntensity.w);
    float3 tint=NaturalCrestWhitewaterColor()*float3(.92,.97,1.0);
    tint*=lerp(.25,.99,daylight)*(.94+.24*sheen);
    return float4(tint,opacity);
}
)AIRSEA";

namespace SprayVolume {
constexpr UINT Width=288;
constexpr UINT Layers=32;
constexpr UINT Tile=4;
constexpr UINT Across=Width/Tile;
static_assert(Width%8==0 && Across%8==0);

struct Field {
    ComPtr<ID3D11Texture3D> texture;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11UnorderedAccessView> uav;
    void Init(ID3D11Device* d) {
        D3D11_TEXTURE3D_DESC desc{};
        desc.Width=desc.Height=Width;desc.Depth=Layers;desc.MipLevels=1;
        desc.Format=DXGI_FORMAT_R16G16_FLOAT;
        desc.Usage=D3D11_USAGE_DEFAULT;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        ThrowIfFailed(d->CreateTexture3D(&desc,nullptr,&texture),"Spray volume");
        ThrowIfFailed(d->CreateShaderResourceView(texture.Get(),nullptr,&srv),"Spray read");
        ThrowIfFailed(d->CreateUnorderedAccessView(texture.Get(),nullptr,&uav),"Spray write");
    }
};
inline std::array<Field,2> volumes;
inline ComPtr<ID3D11ComputeShader> integrate,compact;
inline ComPtr<ID3D11VertexShader> vs;
inline ComPtr<ID3D11PixelShader> ps;
inline ComPtr<ID3D11ShaderResourceView> tileRead,maskRead;
inline ComPtr<ID3D11UnorderedAccessView> tileWrite,maskWrite;
inline ComPtr<ID3D11Buffer> arguments;
inline ComPtr<ID3D11Buffer> settings;
inline XMFLOAT4 drift{1.f,1.10f,1.08f,1.06f};
// Keep the suspended field and the subcell noise in the same moving air.
// Advection depends on the integral of speed. Multiplying a new wind by
// the age of the world would displace a whole plume in one update.
struct WindPath {
    double distance=0.;
    float last=0.f,velocity=0.f;
    bool active=false;
    void Track(float now,float strength) {
        if(!std::isfinite(now)||!std::isfinite(strength)) { active=false;return; }
        const float speed=2.3f+4.8f*std::clamp(strength,0.f,1.f);
        if(!active || now<last) distance=double(now)*speed;
        else distance+=.5*double(now-last)*(double(velocity)+speed);
        active=true;
        last=now;
        velocity=speed;
    }
};
inline WindPath path;
struct DriftCoefficients {
    XMFLOAT4 response;
    XMFLOAT4 travel;
};
static_assert(sizeof(DriftCoefficients)==32);
inline bool valid=false;
inline UINT current=0;


// Accumulate *optical thickness* before compositing, so the tile append
// order and the orientation of the boat cannot change transmission.
// The original simulation, visibility list and all time samples are shared.
struct Film {
    ComPtr<ID3D11PixelShader> field,resolve;
    ComPtr<ID3D11VertexShader> screen;
    ComPtr<ID3D11BlendState> add;
    Frame45::Target rays;
    UINT width=0,height=0;
    void Initialize(ID3D11Device* d){
        if(!Frame45::plan.on ||
           !Frame45::LoadPS(d,"MistFieldPS.cso",field) ||
           !Frame45::LoadPS(d,"MistResolvePS.cso",resolve) ||
           !Frame45::LoadVS(d,"ScreenVS.cso",screen))return;
        D3D11_BLEND_DESC b{};
        auto& a=b.RenderTarget[0];a.BlendEnable=TRUE;
        a.SrcBlend=a.DestBlend=a.SrcBlendAlpha=a.DestBlendAlpha=D3D11_BLEND_ONE;
        a.BlendOp=a.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        a.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        if(FAILED(d->CreateBlendState(&b,&add)))add.Reset();
    }
    bool Render(ID3D11DeviceContext* c){
        if(!add)return false;
        D3D11_VIEWPORT saved{};
        UINT n=1;c->RSGetViewports(&n,&saved);
        if(n!=1 || saved.TopLeftX!=0 || saved.TopLeftY!=0 ||
           saved.Width!=float(SceneRenderWidth()) || saved.Height!=float(SceneRenderHeight()))return false;
        // The sparse 3D suspension still updates at its full rate. Only
        // the ray field is coarser under pressure, with exact integer extents
        // shared between MistFieldPS and this viewport, including odd widths.
        const UINT stride=saved.Height<=648.f?3u:2u;
        const UINT w=(UINT(saved.Width)+stride-1u)/stride,h=(UINT(saved.Height)+stride-1u)/stride;
        if(!rays.rtv || width!=w || height!=h){
            if(!rays.Create(g_renderer.device.Get(),w,h))return false;
            width=w;height=h;
        }
        ComPtr<ID3D11RenderTargetView> output;
        ComPtr<ID3D11DepthStencilView> depth;
        c->OMGetRenderTargets(1,&output,&depth);
        if(!output)return false;
        D3D11_VIEWPORT vp{0.f,0.f,float(w),float(h),0.f,1.f};
        Frame45::Seen(1,w,h);
        const float zero[4]{};
        c->OMSetRenderTargets(1,rays.rtv.GetAddressOf(),nullptr);
        c->ClearRenderTargetView(rays.rtv.Get(),zero);
        c->RSSetViewports(1,&vp);
        c->OMSetBlendState(add.Get(),nullptr,0xffffffff);
        c->PSSetShader(field.Get(),nullptr,0);
        c->DrawInstancedIndirect(arguments.Get(),0);
        // Restore the read-only depth view. Composite against the exact
        // receiver depth from t1, rejecting occluded background contributions.
        c->OMSetRenderTargets(1,output.GetAddressOf(),depth.Get());
        c->RSSetViewports(1,&saved);
        c->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffff);
        c->PSSetShaderResources(49,1,rays.srv.GetAddressOf());
        c->VSSetShader(screen.Get(),nullptr,0);
        c->PSSetShader(resolve.Get(),nullptr,0);
        c->Draw(3,0);
        return true;
    }
};
inline Film film;

inline void Release(){
    film={};
    volumes={};integrate.Reset();compact.Reset();vs.Reset();ps.Reset();
    tileRead.Reset();tileWrite.Reset();maskRead.Reset();maskWrite.Reset();
    arguments.Reset();settings.Reset();valid=false;current=0;path={};
}
inline void Init(ID3D11Device* d,const std::string& source){
    D3D11_BUFFER_DESC db{};
    db.ByteWidth=sizeof(DriftCoefficients);db.Usage=D3D11_USAGE_DEFAULT;
    db.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(d->CreateBuffer(&db,nullptr,&settings),"Suspended spray constants");
    const auto advance=CompileShader(source,"CSSpraySuspension","cs_5_0");
    const auto group=CompileShader(source,"CSSprayTiles","cs_5_0");
    const auto vert=CompileShader(source,"VSSprayVolume","vs_5_0");
    const auto pixel=CompileShader(source,"PSSprayVolume","ps_5_0");
    ThrowIfFailed(d->CreateComputeShader(advance->GetBufferPointer(),advance->GetBufferSize(),nullptr,&integrate),"Spray advection");
    ThrowIfFailed(d->CreateComputeShader(group->GetBufferPointer(),group->GetBufferSize(),nullptr,&compact),"Spray compaction");
    ThrowIfFailed(d->CreateVertexShader(vert->GetBufferPointer(),vert->GetBufferSize(),nullptr,&vs),"Spray volume VS");
    ThrowIfFailed(d->CreatePixelShader(pixel->GetBufferPointer(),pixel->GetBufferSize(),nullptr,&ps),"Spray volume PS");
    film.Initialize(d);
    for(auto& f:volumes)f.Init(d);
    ComPtr<ID3D11Texture2D> mask;
    D3D11_TEXTURE2D_DESC md{};md.Width=md.Height=Width;md.ArraySize=md.MipLevels=md.SampleDesc.Count=1;
    md.Format=DXGI_FORMAT_R32_UINT;md.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    ThrowIfFailed(d->CreateTexture2D(&md,nullptr,&mask),"Spray active bits");
    ThrowIfFailed(d->CreateShaderResourceView(mask.Get(),nullptr,&maskRead),"Spray column read");
    ThrowIfFailed(d->CreateUnorderedAccessView(mask.Get(),nullptr,&maskWrite),"Spray column write");
    ComPtr<ID3D11Buffer> tiles;
    D3D11_BUFFER_DESC bd{};
    bd.StructureByteStride=sizeof(UINT)*4;bd.ByteWidth=bd.StructureByteStride*Across*Across;
    bd.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    bd.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&tiles),"Spray tile storage");
    D3D11_UNORDERED_ACCESS_VIEW_DESC ad{};
    ad.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;ad.Buffer.NumElements=Across*Across;
    ad.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_APPEND;
    ThrowIfFailed(d->CreateUnorderedAccessView(tiles.Get(),&ad,&tileWrite),"Spray tile allocation");
    ThrowIfFailed(d->CreateShaderResourceView(tiles.Get(),nullptr,&tileRead),"Spray tiles");
    bd={};bd.ByteWidth=16;bd.MiscFlags=D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
    const UINT initial[4]={36,0,0,0};
    D3D11_SUBRESOURCE_DATA init{};init.pSysMem=initial;
    ThrowIfFailed(d->CreateBuffer(&bd,&init,&arguments),"Spray volume draw");
}
// Inside the whitewater dispatch scope. b0/b2, s0, t41/t42 and t44
// describe the current and previous moving surfaces and current impacts.
// The enclosing scope restores CS, t40 and t47 after this last dispatch.
inline void Step(ID3D11DeviceContext* c,ID3D11ShaderResourceView* pressure,
                 ID3D11ShaderResourceView* hulls,bool reuse,ID3D11ShaderResourceView* froth){
    ComPtr<ID3D11Buffer> priorSettings;
    ComPtr<ID3D11ShaderResourceView> priorFroth;
    c->CSGetConstantBuffers(5,1,&priorSettings);
    c->CSGetShaderResources(56,1,&priorFroth);
    const DriftCoefficients coefficients={drift,{
        float(path.distance*.69),float(path.distance*.86),path.velocity,0.f}};
    c->UpdateSubresource(settings.Get(),0,nullptr,&coefficients,0,0);
    c->CSSetConstantBuffers(5,1,settings.GetAddressOf());
    c->CSSetShaderResources(56,1,&froth);
    ID3D11ShaderResourceView* before[2]{};
    ID3D11UnorderedAccessView* old[3]{};
    c->CSGetShaderResources(49,2,before);c->CSGetUnorderedAccessViews(5,3,old);
    c->CSSetShaderResources(40,1,&pressure);c->CSSetShaderResources(47,1,&hulls);
    const UINT next=1-current;
    auto* previous=valid&&reuse?volumes[current].srv.Get():nullptr;
    c->CSSetShaderResources(49,1,&previous);
    ID3D11UnorderedAccessView* outputs[]={volumes[next].uav.Get(),maskWrite.Get(),nullptr};
    c->CSSetUnorderedAccessViews(5,3,outputs,nullptr);
    c->CSSetShader(integrate.Get(),nullptr,0);c->Dispatch(Width/8,Width/8,1);
    c->CSSetShaderResources(56,1,priorFroth.GetAddressOf());
    c->CSSetConstantBuffers(5,1,priorSettings.GetAddressOf());
    ID3D11UnorderedAccessView* write[]={nullptr,nullptr,tileWrite.Get()};
    const UINT counts[]={UINT(-1),UINT(-1),0};
    c->CSSetUnorderedAccessViews(5,3,write,counts);
    c->CSSetShaderResources(50,1,maskRead.GetAddressOf());
    c->CSSetShader(compact.Get(),nullptr,0);c->Dispatch(Across/8,Across/8,1);
    c->CSSetUnorderedAccessViews(5,3,old,nullptr);
    c->CSSetShaderResources(49,2,before);
    c->CopyStructureCount(arguments.Get(),4,tileWrite.Get());
    for(auto* resource:before)if(resource)resource->Release();
    for(auto* resource:old)if(resource)resource->Release();
    current=next;valid=true;
}

// Called by the airborne pass. Water matrices, scene depth at PS t1,
// particle blend, no culling and triangle-list topology are already bound.
inline void Draw(ID3D11DeviceContext* c,ID3D11Buffer* field){
    if(!valid)return;
    ComPtr<ID3D11ShaderResourceView> oldVS,oldPS,oldDetail;
    ComPtr<ID3D11SamplerState> oldLinear,oldWrap;
    ComPtr<ID3D11Buffer> priorSettings;
    c->PSGetConstantBuffers(5,1,&priorSettings);
    c->PSSetConstantBuffers(5,1,settings.GetAddressOf());
    ComPtr<ID3D11Buffer> priorVS,priorPS;
    c->VSGetShaderResources(51,1,&oldVS);c->PSGetShaderResources(49,1,&oldPS);
    c->PSGetShaderResources(52,1,&oldDetail);
    c->PSGetSamplers(0,1,&oldLinear);c->PSGetSamplers(12,1,&oldWrap);
    c->VSGetConstantBuffers(2,1,&priorVS);c->PSGetConstantBuffers(2,1,&priorPS);
    c->VSSetConstantBuffers(2,1,&field);c->PSSetConstantBuffers(2,1,&field);
    c->VSSetShaderResources(51,1,tileRead.GetAddressOf());
    c->PSSetShaderResources(49,1,volumes[current].srv.GetAddressOf());
    c->PSSetShaderResources(52,1,CloudVolume::baseNoise.GetAddressOf());
    c->PSSetSamplers(0,1,g_renderer.linearSampler.GetAddressOf());
    c->PSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
    c->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);
    c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
    if(!film.Render(c))c->DrawInstancedIndirect(arguments.Get(),0);
    c->VSSetShaderResources(51,1,oldVS.GetAddressOf());c->PSSetShaderResources(49,1,oldPS.GetAddressOf());
    c->PSSetShaderResources(52,1,oldDetail.GetAddressOf());
    c->PSSetSamplers(0,1,oldLinear.GetAddressOf());c->PSSetSamplers(12,1,oldWrap.GetAddressOf());
    c->VSSetConstantBuffers(2,1,priorVS.GetAddressOf());c->PSSetConstantBuffers(2,1,priorPS.GetAddressOf());
    c->PSSetConstantBuffers(5,1,priorSettings.GetAddressOf());
}
}
