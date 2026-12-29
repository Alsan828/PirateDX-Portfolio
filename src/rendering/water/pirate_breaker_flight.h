#pragma once

// Detached aerated water between the resolved fold and suspended mist.
// The liquid and spray grid are in the same unbent sea coordinate space.
// Only the render pass projects a packet into the current camera.
inline constexpr const char* kBreakerFlight=R"THROW(
cbuffer BreakerStep : register(b4) {
    float4 liftTune;     // extinction, launch scale, bow contribution, restitution
    float4 liftControl;  // reliable history, spray radius, activity, detail
    float4 shred;        // ribbon extinction, spread, beads, split rate
};
struct BreakerSlug {
    float4 centre;       // position.xyz, age since leaving the surface
    float4 motion;       // velocity.xyz, max lifetime, 0 for an empty slot
    float4 patch;        // launch orientation, clearance in a 4-unit band, hull fraction
    float4 optical;      // width, ID phase, entrained water, drag
};
RWStructuredBuffer<BreakerSlug> breakerState : register(u5);
AppendStructuredBuffer<uint> breakerList : register(u6);
StructuredBuffer<BreakerSlug> breakerRender : register(t54);
StructuredBuffer<uint> breakerIndices : register(t55);
Texture3D<float4> breakerCells : register(t52);

bool BreakerInHull(float3 p,uint row) {
    float4 body=wwBody[row];
    float2 rel=p.xz-body.xy;
    if(body.w<=0 || dot(rel,rel)>101) return false;
    float2 f=wwBody[row+1u].xy;
    float z=dot(rel,f),x=dot(rel,float2(f.y,-f.x));
    float h=p.y-WashHullLevel(row,x,z);
    return z> -6.70 && z<7.77 && h> -1.45 && h<2.39 && abs(x)<WashBeam(z,h)+.045;
}
bool BreakerSolid(float3 p) {
    if(wwMaterial.y>0 && (BreakerInHull(p,0u) || BreakerInHull(p,4u)))return true;
    return WaterInteriorClipDistance(p)<0;
}

// Bounded atomics on the receiving material, before the shared film step.
// A touchdown never goes into the active-crest channel.
void BreakerStrike(float2 q,float energy) {
    if(wwOptions.y<=0 || energy<=.002)return;
    float2 sub=(q-wwGrid.xy)/wwGrid.z-.5;
    int2 centre=int2(floor(sub+.5));
    [unroll] for(int y=-1;y<=1;++y) [unroll] for(int x=-1;x<=1;++x) {
        int2 ij=centre+int2(x,y);
        float2 d=float2(ij)-sub;
        precise float pulse=energy*saturate(1-dot(d,d)*.68);
        if(pulse>.001)InterlockedMax(wwStamp[ij],uint(65535*saturate(pulse)+.5));
    }
}

void BreakerMove(inout BreakerSlug a,float dt,float2 wind) {
    float3 before=a.centre.xyz;
    float drag=a.optical.w;
    // Analytic integration through horizontal drag. The heavy knots return
    // under the same gravity as both the carrier and short wave spectrum.
    float2 slip=wind*(3.6+2.1*waterLightingParams.x)-a.motion.xz;
    float response=1-exp(-drag*dt);
    a.centre.xyz+=dt*a.motion.xyz;
    a.centre.xz+=slip*(dt-response/drag);
    a.motion.xz+=slip*response;
    a.centre.y-=.5*SeaGravity*dt*dt;
    a.motion.y-=SeaGravity*dt;
    a.centre.w+=dt;
    if(distance(a.centre.xz,cameraPositionTime.xz)>65.) {
        a.centre.w=-3.;a.motion.w=0.;return;
    }
    if(BreakerSolid(a.centre.xyz)) {a.centre.w=-2.;a.motion.w=0.;return;}
    float2 q;
    float sea=WashSea(a.centre.xz,q);
    a.patch.z=saturate((a.centre.y-sea)*.25);
    [branch] if(a.centre.y<=sea) {
        // Interpolate the material crossing. A fast closing wall can catch
        // the water before the projectile reaches the top of its arc.
        float2 oldUv=WhiteUv(q+(before.xz-a.centre.xz))+wwAdvance.xy*(wwGrid.z*wwGrid.w);
        float4 prior=wwLastSurface.SampleLevel(sceneSampler,oldUv,0);
        float above=max(.002,before.y-wwMaterial.w-prior.y);
        float f=saturate(above/(above+sea-a.centre.y));
        float2 location=q+(before.xz-a.centre.xz)*(1-f);
        float entry=saturate((above+sea-a.centre.y)/max(.01,4.4*dt));
        float energy=a.optical.z*(.26+.64*entry)*smoothstep(.014,.16,a.centre.w)
                     *exp2(-max(0,a.centre.w-.28)*.93);
        BreakerStrike(location,energy*liftTune.w);
        a.centre.w=-1.;a.motion.w=0.;
    } else if(a.centre.w>=a.motion.w) { a.centre.w=-3.;a.motion.w=0.; }
}

// Two independent stochastic attempts per material cell and cycle. The
// toroidal mapping keeps live slots in place through camera translations.
void BreakerEmit(inout BreakerSlug a,uint id,float dt,float2 wind) {
    int2 base=int2(round(wwGrid.xy/wwGrid.z))+72;
    int2 bits=int2(id&255u,(id>>8u)&255u);
    int2 cell=base+((bits-base)&255);
    uint address=asuint(cell.x)*73856093u ^ asuint(cell.y)*19349663u ^ (id>>16u)*83492791u;
    float cycle=.483;
    precise float tick=cameraPositionTime.w/cycle+WashHash(address+1183u);
    float fraction=frac(tick)*cycle;
    if(fraction>=dt)return;
    uint code=address ^ uint(floor(tick))*0x9e3779b9u;
    float2 offset=float2(WashHash(code+84u),WashHash(code+307u))-.5;
    float2 q=(float2(cell)+.5+.91*offset)*wwGrid.z;
    float distanceFade=1-smoothstep(39.,57.,length(q-cameraPositionTime.xz));
    if(distanceFade<=0)return;
    float2 uv=WhiteUv(q);
    float4 wave=wwSurface.SampleLevel(sceneSampler,uv,0);
    if(wave.w<.08)return;
    float4 pressure=0;
    [branch] if(wwMaterial.z>.5 && liftTune.z>0) {
        float4 first=WashPressure(0u,q,wave),second=WashPressure(4u,q,wave);
        pressure=first.x>second.x?first:second;
    }
    if(wwMaterial.x<=.0001 && wave.y<.07 && pressure.x<.06)return;
    float2 backUv=uv+wwAdvance.xy*(wwGrid.z*wwGrid.w);
    float4 prior=wwLastSurface.SampleLevel(sceneSampler,backUv,0);
    if(prior.w<.1)return;
    float3 orbit=clamp((wave.xyz-prior.xyz)/max(dt,.004),-4.,4.);
    float2 dir=WhiteForward();
    float4 front=wwSurface.SampleLevel(sceneSampler,uv+dir*(.76*wwGrid.w),0);
    float4 rear=wwSurface.SampleLevel(sceneSampler,uv-dir*(.76*wwGrid.w),0);
    float2 section=float2((front.y-rear.y)/1.52,(wave.y-.5*(front.y+rear.y))*1.73);
    float comp=saturate(dot(rear.xz-front.xz,dir)/1.52);
    float slope=(wave.y-front.y)/.76;
    float strength=WhiteOnset(wave.y,max(abs(section.x),slope),section.y,section.x,comp,orbit.y,WhitePatch(q,dir),q,dir);
    float crest=smoothstep(.22,.86,strength)*smoothstep(.018,.239,slope+.34*comp);
    float up=smoothstep(-.64,1.94,orbit.y);
    float lift=crest*(.24+.76*up);
    float bow=smoothstep(.17,.87,pressure.x+.12*pressure.y)*liftTune.z;
    precise float activity=saturate(max(lift,bow))*distanceFade*wave.w*wwOptions.z;
    if(WashHash(code+517u)>activity*liftControl.z || activity<.024)return;
    float mix=saturate(bow/(lift+bow+.0001));
    float h=WashHash(code+669u);
    float g=WashHash(code+3715u);
    float2 right=float2(-dir.y,dir.x);
    float2 flow=dir*(1.47+1.63*activity+.48*g)+right*(h-.5)*1.16+orbit.xz*.53;
    flow=lerp(flow,pressure.zw*(.85+.74*g)+orbit.xz*.35,mix);
    float2 axis=flow+dir*.26;
    if(dot(axis,axis)<.0001)return;
    axis=normalize(axis);
    float2 xz=q+wave.xz+axis*(.055+.093*activity);
    float3 origin=float3(xz.x,wave.y+wwMaterial.w+.039+.04*g,xz.y);
    if(BreakerSolid(origin))return;
    // Launch roots remain densely connected, with only a minority of
    // high-inertia fragments reaching the top of the fan.
    float jet=lerp(.38+.54*h+.34*lift,1.19+1.35*bow+.78*h,mix)+.72*max(0,orbit.y);
    // A rising face redirects part of the horizontal convergence upward.
    // The launch fan draws only on breaking wave fronts. Hull impacts
    // have their own pressure and velocity distribution.
    float frontLoad=smoothstep(.09,.48,comp+.57*section.y-.25*section.x);
    float fan=wwBreakup.z*(1.-mix)*saturate(.76*lift+.42*crest)*frontLoad;
    jet+=fan*(.63+1.04*h+.41*max(0,orbit.y));
    flow+=fan*axis*(.24+.58*h);
    float vertical=clamp(jet*liftTune.y,.51,4.74);
    // Keep advecting the water until touchdown even after it atomises.
    float ttl=3.45;
    float radius=lerp(.112,.226,mix)*(.61+.73*g)*(.74+.39*activity);
    radius*=1.+.37*fan;
    a.centre=float4(origin,0.);
    a.motion=float4(flow.x,vertical,flow.y,ttl);
    a.patch=float4(axis,(.039+.04*g)*.25,mix);
    a.optical=float4(radius,WashHash(code+130u),activity*(.82+.18*h),.38+.47*g);
}

[numthreads(64,1,1)]
void CSBreakerFlight(uint3 tid:SV_DispatchThreadID) {
    uint id=tid.x;
    float dt=wwAdvance.z;
    float2 wind=normalize(oceanFlowParams.zw+float2(.001,0));
    // Contact location feeds the next simulation step. Constrain the
    // stored parcel, leaving its view mapping and shading unrestricted.
    precise BreakerSlug a=(BreakerSlug)0;
    [branch] if(liftControl.x>.5) {
        a=breakerState[id];
        [branch] if(dt>0) {
            if(a.motion.w>0) BreakerMove(a,dt,wind);
            else { a=(BreakerSlug)0; BreakerEmit(a,id,dt,wind); }
        }
    }
    breakerState[id]=a;
    // Keep the complete state behind the camera. Only reduce the draw
    // list. The margin encloses the prism, the longest child flight and
    // its shutter support, even for the wider hull launch distribution.
    [branch] if(a.motion.w>0 && a.centre.w<1.66) {
        float3 eye=mul(float4(WorldCurvatureRenderPoint(a.centre.xyz),1),view).xyz;
        float2 lens=abs(float2(projection[0][0],projection[1][1]));
        float2 edge=abs(eye.xy)*lens-eye.z;
        float2 margin=3.65*sqrt(1.+lens*lens);
        if(all(edge<=margin))breakerList.Append(id);
    }
}
struct SlugRay {
    float4 pos:SV_Position;
    float3 ray:TEXCOORD0;
    float3 localRay:TEXCOORD1;
    nointerpolation float3 eye:TEXCOORD2;
    nointerpolation float3 normal:TEXCOORD3;
    nointerpolation float4 mass:TEXCOORD4;
    nointerpolation float3 up:TEXCOORD5;
    nointerpolation float4 releaseParams:TEXCOORD6;
};
)THROW" R"THROW(
// A correlated launch along five short ligaments. The volume and its
// individual fragments share this material phase, including behind
// the observer. No screen-space sequence or primitive-order dependence.
float4 BreakerLane(float phase,float k) {
    return frac(phase*float4(49.73,7.39,11.13,73.28)+
                k*float4(.7921,.4142,.6742,.2781)+
                k*k*float4(.117,.0451,.026,.0367));
}
// Add a size-dependent horizontal slip relative to the liquid core.
// For frozen local wind the formulas are the integral and derivative
// of the same path. Vertical separation retains the parent's gravity.
SlugRay BreakerDrop(BreakerSlug a,uint vertex) {
    SlugRay o=(SlugRay)0;
    o.pos=float4(-2,-2,0,1);
    float age=a.centre.w;
    float mix=a.patch.w;
    float time=age/(1.22+.42*mix);
    if(time>=1. || liftControl.w<=.001)return o;
    uint k=(vertex/6u)*0xc2b2ae35u+uint(a.optical.y*16777216.f);
    float2 throwXY=float2(WashHash(k+4u),WashHash(k+20u))*2.-1.;
    float lift=WashHash(k+9u)*1.7-.77;
    float spread=.49+.61*WashHash(k+41u);
    float grain=WashHash(k+52u);
    float branchId=float((vertex/6u)%5u);
    float4 rootJet=BreakerLane(a.optical.y,branchId);
    float lane=.5*branchId-1.+.31*(rootJet.x-.5);
    float bundle=(.51+.19*grain)*(.57+.43*rootJet.w);
    float2 jet=float2(.86*(rootJet.y-.36)+.41*(rootJet.w-.5),clamp(lane,-1.,1.));
    throwXY=lerp(throwXY,jet,bundle);
    lift=lerp(lift,.84*rootJet.y-.18+.21*(rootJet.z-.5),bundle);
    float3 packet=float3(a.patch.x,0,a.patch.y),side=float3(-a.patch.y,0,a.patch.x);
    float3 delta=(packet*(.64*throwXY.x)+side*(.61*throwXY.y)+float3(0,.67*lift,0))
                 *spread*(.76+.61*mix);
    float drag=max(.01,a.optical.w);
    float2 wind0=oceanFlowParams.zw+float2(.001,0.);
    float2 wind=wind0*rsqrt(max(.0000001,dot(wind0,wind0)))*(3.6+2.1*waterLightingParams.x);
    // Recover the slip at release before computing the local shear.
    // The spray starts inside the shielding layer behind a sheet.
    // Keep the added speed bounded, even at a fast moving bow.
    float2 slip0=(wind-a.motion.xz)*exp(drag*age);
    float2 shelter=slip0*(.92*rsqrt(.8464+dot(slip0,slip0)));
    float dragExtra=.13+1.58*(1.-grain)*(1.-grain);
    float damping=drag+dragExtra;
    float2 drift=shelter*(dragExtra/damping);
    float slip=exp(-damping*age);
    float travelTime=(1.-slip)/damping;
    float3 p=a.centre.xyz;
    p.xz+=delta.xz*travelTime+drift*(age-travelTime)+
          a.optical.x*(.81*throwXY.y*side.xz+.45*throwXY.x*packet.xz);
    p.y+=delta.y*age+.39*a.optical.x*lift;
    float4 centre=mul(float4(WorldCurvatureRenderPoint(p),1),view);
    if(centre.z<.73 || centre.z>64.)return o;
    if(wwMaterial.y>.0 && (BreakerInHull(p,0u) || BreakerInHull(p,4u)))return o;
    float3 motion=a.motion.xyz+float3(0.,delta.y,0.);
    motion.xz+=lerp(drift,delta.xz,slip);
    float3 v=mul(float4(motion,0),view).xyz;
    float2 rate=v.xy-v.z*centre.xy/centre.z;
    float2 travel=dot(rate,rate)>.00001?normalize(rate):float2(1,0);
    const uint cornerCode[6]={0,1,2,2,1,3};
    uint c=cornerCode[vertex%6u];
    float2 corner=float2((c&1u)?1.:-1.,(c&2u)?1.:-1.);
    // Physical size and the finite camera shutter footprint are separate.
    // Enlarge the support of subpixel drops while conserving covered area.
    // Each trajectory represents a small cluster. Keep the heavier
    // knots in a thin tail of the size distribution. A fixed footprint
    // in shutter time is integrated in the pixel stage, independently
    // of the changing projected drop radius.
    float radius=(.00173+.00587*grain*grain*grain)*(.79+.23*mix+.44*sqrt(a.optical.z));
    radius*=1.-.58*smoothstep(.035,.81,time);
    float knot=smoothstep(.66,.995,grain)*(.37+.63*a.optical.z);
    radius*=1.+shred.z*knot*(.29-.18*smoothstep(.11,.63,time));
    float shutter=.0037*min(8.,length(rate));
    float filter=centre.z*.00067;
    float across=sqrt(radius*radius+filter*filter);
    float area=radius*radius/(across*across);
    float2 transverse=float2(-travel.y,travel.x);
    float2 box=1.94*across+float2(shutter,0.);
    centre.xy+=travel*(corner.x*box.x)+transverse*(corner.y*box.y);
    float gate=smoothstep(.87,4.8,centre.z)*(1.-smoothstep(38.,64.,centre.z));
    // Vary the tear-off time inside a single parcel so the burst does not
    // read as simultaneously illuminated points at the apex of the throw.
    float onset=.015+WashHash(k+613u)*.114;
    float mist=smoothstep(onset,onset+.112,age)*(1.-smoothstep(.27+.18*grain,.96,time));
    float alpha=gate*area*mist*(.46+.62*sqrt(a.optical.z))*liftControl.w;
    alpha*=1.+.31*shred.z*knot;
    o.pos=mul(centre,projection);
    // Leave room for the soft intersection test to continue through the
    // drop centre. Move only raster depth; mass.z is the physical depth.
    float4 depthGuard=mul(float4(0,0,max(0.,centre.z-across-.032),1),projection);
    o.pos.z=o.pos.w*saturate(depthGuard.z/max(.00001,depthGuard.w));
    o.ray=float3(corner*box/across,shutter/across);
    float2 skyUp=mul(float4(0,1,0,0),view).xy;
    o.up=float3(dot(travel,skyUp),dot(transverse,skyUp),area);
    o.mass=float4(alpha,grain,centre.z,across);
    o.normal.z=2.;
    return o;
}

SlugRay VSBreakerFlight(uint vertex:SV_VertexID,uint instance:SV_InstanceID) {
    BreakerSlug a=breakerRender[breakerIndices[instance]];
    [branch] if(vertex>=36u) return BreakerDrop(a,vertex-36u);
    float life=saturate(a.centre.w/(1.09+.45*a.patch.w));
    float split=smoothstep(.012,.081+.103*a.patch.w,a.patch.z);
    float loose=saturate(.7*split+.47*smoothstep(.04,.86,life));
    float3 front=float3(a.patch.x,0,a.patch.y);
    float3 lateral=float3(-a.patch.y,0,a.patch.x);
    float3 trajectory=normalize(front*(1.52+.55*length(a.motion.xz))+float3(0,a.motion.y,0));
    float3 inward=cross(lateral,trajectory);
    // A finite three-dimensional cross-section in the plane of the launch.
    // Spread along velocity and collapse across it as the spray thins.
    float3 radius=a.optical.x*liftControl.y*
        float3(1.31-.58*loose,1.34+.14*loose+.29*a.patch.w,.57-.23*loose);
    // Stretch with the release impulse and let the sheet open laterally.
    // The volume and its material coordinates rotate with the trajectory.
    // Its split time belongs to the parcel, never to the draw index.
    float torn=smoothstep(.024,.28+.093*a.patch.w,a.centre.w);
    float impulse=smoothstep(1.4,5.1,length(a.motion.xyz));
    float timeScale=(.64+.41*a.optical.y+.16*a.patch.w)/max(.38,shred.w);
    float wet=smoothstep(.01,.093,a.centre.w)*
        (1.-smoothstep(.083,.693*timeScale+.076,a.centre.w));
    float freeSheet=smoothstep(.016,.086,a.patch.z);
    float extension=shred.y*torn*(.28+.72*impulse)*(.42+.58*freeSheet);
    radius*=float3(1.+extension*.67,1.+extension*(.37+.46*a.optical.y),1.+.17*extension);
    uint side=vertex/6;
    uint axis=side/2;
    const uint cornerCode[6]={0,1,2,2,1,3};
    uint n=cornerCode[vertex%6];
    float3 base=2.*float3(side&1u,n&1u,n>>1u)-1.;
    float3 unit=axis==0?base:axis==1?base.zxy:base.yzx;
    float3 offset=unit*radius;
    float3 world=a.centre.xyz+lateral*offset.x+trajectory*offset.y+inward*offset.z;
    float3 start=cameraPositionTime.xyz-a.centre.xyz;
    SlugRay o;
    o.pos=mul(mul(float4(WorldCurvatureRenderPoint(world),1),view),projection);
    o.eye=float3(dot(start,lateral),dot(start,trajectory),dot(start,inward))/radius;
    o.localRay=unit-o.eye;
    o.normal=float3(axis==0,axis==1,axis==2)*((side&1u)?1.:-1.);
    if(dot(o.normal,o.localRay)<=.000001)o.pos=float4(-2,-2,0,1);
    float z=mul(float4(a.centre.xyz,1),view).z-max(radius.x,max(radius.y,radius.z))-.032;
    float4 depthGuard=mul(float4(0,0,max(z,0.),1),projection);
    o.pos.z=o.pos.w*saturate(depthGuard.z/max(.00001,depthGuard.w));
    o.up=float3(lateral.y,trajectory.y,inward.y);
    o.ray=world-cameraPositionTime.xyz;
    float lifetime=smoothstep(.0,.062,a.centre.w)*(1.-smoothstep(.23,1.,life));
    float collapse=lerp(1.,.03+.11*a.patch.w,loose)*(1.-split*(.93-.36*a.patch.w));
    // Differential drag and rupture thin the opaque core. Transfer a
    // fraction to an aerated sheet before the dilute drops take over.
    // Clearance affects its footprint and dilution, not a second cutoff.
    float supply=(.16+.76*smoothstep(.12,.81,a.optical.z))*(.59+.68*a.optical.y);
    float dilution=1.+extension*(.58+.63*torn)+1.76*a.patch.z;
    float remnant=shred.x*wet*supply*(.48+.52*freeSheet)/dilution;
    collapse=max(collapse,remnant);
    o.mass=float4(a.optical.z*lifetime*collapse*(1+.66*a.patch.w),
        a.optical.y,loose,1./max(.045,a.optical.x));
    float broken=smoothstep(.023,.184+.092*a.patch.w,a.centre.w);
    float spread=saturate(.27+.38*freeSheet+.28*broken+.16*impulse);
    float stretch=saturate(.21*impulse+.60*a.optical.y+.22*a.patch.w);
    o.releaseParams=float4(broken,spread,stretch,smoothstep(.09,.58*timeScale+.16,a.centre.w));
    return o;
}
// Integrated finite, anisotropic drop train in the parcel's moving
// tangent space. The caps have a Gaussian profile. Integrate along
// the view ray *inside* the visible interval, including partial
// intersections with a crest. Distances are relative to closest
// approach, so the narrow cores retain precision at oblique angles.
float BreakerThread(float3 centreRay,float3 ray,float2 bounds,float3 start0,
                    float3 finish0,float r,float pixel) {
    float3 span=finish0-start0;
    float len2=max(dot(span,span),.0001);
    float3 u=span*rsqrt(len2);
    float3 w=centreRay-.5*(start0+finish0);
    float wide=r*r+pixel*pixel;
    float axial=.319*len2+wide;
    float2 longitudinal=float2(dot(w,u),dot(ray,u));
    float3 radial=w-u*longitudinal.x;
    float3 travel=ray-u*longitudinal.y;
    float ratio=wide/axial;
    float dd=dot(travel,travel)+ratio*longitudinal.y*longitudinal.y;
    float wd=dot(radial,travel)+ratio*longitudinal.x*longitudinal.y;
    float inv=rcp(max(.000001,dd));
    float t=-wd*inv;
    float3 closest=radial+travel*t;
    float along=longitudinal.x+t*longitudinal.y;
    float exponent=dot(closest,closest)+ratio*along*along;
    float sigma2=wide*inv;
    // Fit erf(sqrt(ln(4))*d); accurate on short and clipped intervals
    // as well as across a full strand. The integral keeps the same
    // normalization even when almost parallel to the jet.
    float2 d=clamp((bounds-t)*rsqrt(sigma2),-4.,4.);
    float2 d2=d*d;
    float2 h=d*(1.328565+d2*(.569064+d2*(.142653+d2*.0747795)));
    float2 integ=h*rsqrt(1.+h*h);
    float support=.75269185*sqrt(sigma2)*max(0.,integ.y-integ.x);
    return support*exp2(-2.*exponent/wide)*(r*r/wide);
}
)THROW" R"THROW(
[earlydepthstencil]
float4 PSBreakerFlight(SlugRay i):SV_Target0 {
    [branch] if(i.normal.z>1.5) {
        // Gaussian drop integrated over its projected shutter path.
        // A longer path redistributes the same energy over more pixels.
        float u=i.ray.x;
        float v=i.ray.y;
        float window=i.ray.z;
        float approach=max(abs(u)-window,0.);
        clip(3.7636-approach*approach-v*v);
        uint x,y;
        depthTexture.GetDimensions(x,y);
        float depth=depthTexture.Load(int3(i.pos.xy,0)).r;
        float solid=ViewDepthFromHardwareDepth(depth,i.pos.xy/float2(x,y));
        float contact=smoothstep(-.72*i.mass.w,1.4*i.mass.w,solid-i.mass.z);
        float coverage;
        float focus;
        [branch] if(window<.125) {
            // Stable zero-motion limit of the same integral, to fourth order.
            float a2=window*window;
            float u2=u*u;
            float c=(8.*u2-2.)/3.;
            float d=((10.6666667*u2-16.)*u2+2.)*.2;
            coverage=exp(-2.*u2)*(1.+a2*(c+a2*d));
            focus=u*(1.-1.33333333*a2);
        } else {
            float2 p=u+float2(-window,window);
            float2 e=exp(-2.*p*p);
            float2 t=rcp(1.+.463283776*abs(p));
            float2 poly=t*(.254829592+t*(-.284496736+t*(1.421413741+
                        t*(-1.453152027+t*1.061405429))));
            float2 cdf=sign(p)*(1.-e*poly);
            coverage=max(0.,.313328534*(cdf.y-cdf.x)/window);
            focus=(e.x-e.y)/max(.00001,8.*window*coverage);
        }
        float opacity=saturate(i.mass.x*contact*coverage*exp(-2.*v*v))*wwOptions.z;
        clip(opacity-.002);
        // A resolved cluster receives the dome asymmetrically. Use the
        // first moment of the exposure so the bright edge stays upright.
        float top=clamp(dot(float2(focus,v),i.up.xy),-1.,1.)*i.up.z;
        float lit=lerp(.19,1.13,smoothstep(-.12,.16,sunDirection.y));
        float3 skyFill=lerp(float3(.69,.84,.95),float3(1.21,1.19,1.16),.5+.5*top);
        float3 spray=NaturalCrestWhitewaterColor()*skyFill*lit*lerp(.84,1.08,i.mass.y);
        return float4(spray,opacity);
    }
    // Only the exit face contributes. Integrate up to the first opaque
    // object, including when the eye is inside the enclosing prism.
    clip(dot(i.normal,i.localRay)-.000001);
    float inv=rsqrt(max(1.e-8,dot(i.localRay,i.localRay)));
    float3 dir=i.localRay*inv;
    float eyeToMiddle=-dot(i.eye,dir);
    float3 atMiddle=i.eye+dir*eyeToMiddle;
    float span=1.-dot(atMiddle,atMiddle);
    clip(span-.0001);
    float halfSpan=sqrt(span);
    float lengthInWorld=length(i.ray)*inv;
    float nearT=max(.32/max(.001,lengthInWorld),eyeToMiddle-halfSpan);
    uint w,h;
    depthTexture.GetDimensions(w,h);
    float raw=depthTexture.Load(int3(i.pos.xy,0)).r;
    float eyeZ=ViewDepthFromHardwareDepth(raw,i.pos.xy/float2(w,h));
    float sceneT=eyeZ/max(.00001,mul(float4(i.ray*inv,0),view).z);
    float farT=min(sceneT,eyeToMiddle+halfSpan);
    float range=eyeToMiddle*lengthInWorld;
    float aperture=smoothstep(1.88,7.5,range)*exp2(-max(range-9.,0.)*(.022+.016*waterLightingParams.z));
    clip(min(farT-nearT,i.mass.x*aperture)-.001);
    // Integrate through the interior in the moving parcel's material
    // coordinates. The noise travels and stretches with this mass of water.
    float lod=clamp(log2(.0062*max(.1,range)*i.mass.w),0.,2.);
    float3 birth=i.mass.y*float3(4.67,7.93,11.41);
    float3 start=birth+float3(.011,.062,.005)*i.mass.z;
    // The bounding ellipsoid is empty except for a curved, thinning fan.
    // Tangent Y follows the ballistic jet. Its cross section twists with
    // the launch angle and opens at the tip as the liquid breaks apart.
    float loose=saturate(i.mass.z);
    float lean=frac(i.mass.y*7.48)-.5;
    float bias=frac(i.mass.y*23.7)-.5;
    float extent=farT-nearT;
    float width=extent/6.;
    float blur=.012+.41*width*abs(dir.z);
    float tau=0;
    [unroll]for(int k=0;k<6;++k){
        float t=nearT+(float(k)+.5)*width;
        float3 v=atMiddle+(t-eyeToMiddle)*dir;
        float height=saturate(.5+.5*v.y);
        float widthX=.317+.46*height+.105*loose;
        float centre=.31*lean+.47*bias*v.y+.28*lean*v.y*v.y;
        float across=(v.x-centre)/widthX;
        float wing=across*across;
        float arc=(.24+.08*loose)*wing-.28*(1.-v.y*v.y)
                  +v.x*(.19*v.y+.41*bias)+.17*lean;
        float curtain=v.z-arc;
        float3 q=float3(.143*across,.071*v.y,.209*curtain)+start;
        float4 f=breakerCells.SampleLevel(seaFilmWrap,q,lod);
        float bend=.43*(f.g-f.b)+.18*(f.a-.53);
        float3 strand=float3(.58*across+.82*bend,.081*v.y,.39*(curtain-.5*bend));
        float4 f2=breakerCells.SampleLevel(seaFilmWrap,strand+birth.zxy,lod+.33);
        float root=saturate(.58-.49*v.y);
        float pull=max(0.,.43*f.r+.34*f.a+.29*f2.b-.41*f.g);
        float lamina=.076+.148*root+.069*pull;
        float rise=curtain-bend-.076*(f2.g-f2.a);
        float coherent=exp2(-2.47*rise*rise/(lamina*lamina+blur*blur));
        coherent*=lamina*rsqrt(lamina*lamina+blur*blur);
        float edge=saturate(1.-dot(v,v));
        float rim=smoothstep(.016,.28,edge)*(1.-smoothstep(.48,1.25,wing+.41*bend));
        float stretch=.38*f2.x+.43*f2.y+.29*f.w+.21*f.z;
        float fissure=smoothstep(.45,.842,stretch+.51*bend+.094*root-.087*loose);
        float branches=smoothstep(.047,.254,f2.z-f2.y+.45*(f.r-f.g)+.22*bend);
        float network=lerp(.028+.196*root,1.26+.43*pull,fissure);
        float secondary=exp2(-19.*(rise-.234)*(rise-.234))*branches;
        float water=coherent*network*(.92+.44*root)+secondary*(.35+.47*fissure);
        float vapour=smoothstep(.41,.81,stretch)*.046*exp2(-6.8*rise*rise);
        tau+=rim*(vapour+2.17*water);
    }
    // The sheet necks, then tears into faster tips and slower roots.
    // Five seed-stable strands open over the life of this ejection.
    // Each is integrated as two overlapping segments of different radii.
    // Distant strands lose contrast according to their projected area.
    float2 bounds=float2(nearT,farT)-eyeToMiddle;
    float pixel=min(.26,.00087*max(.2,range)*i.mass.w);
    float torn=i.releaseParams.x;
    float open=i.releaseParams.y;
    float twist=i.releaseParams.z;
    float tail=i.releaseParams.w;
    float fibre=0;
    [unroll]for(int strandId=0;strandId<5;++strandId) {
        float k=float(strandId);
        float4 r=BreakerLane(i.mass.y,k);
        float lane=.5*k-1.+.31*(r.x-.5);
        float drift=(.15+.17*torn)*lean+.066*bias;
        float bed=.193*(r.z-.5);
        float lift=lerp(.09,.86,r.y);
        float3 foot=float3(lane*.173+drift-.093*bias,-.69+.37*r.w,bed-.21);
        float stretch=.12+.53*open+.14*twist;
        float3 tip=float3(lane*stretch+drift+.217*bias,
                         lift+.119*tail*(r.x-.49),
                         .28*lane*lane+.27*(r.w-.46)+.14*twist);
        // Shorten outboard fingers so no tip runs along the edge of
        // the rasterisation support. Keep independent separation times.
        tip*=min(1.,.89*rsqrt(max(.004,dot(tip,tip))));
        float3 neck=lerp(foot,tip,.47+.27*(r.z-.5));
        neck.x+=.11*(r.y-.5)+(.113*bias+.067*lane)*open;
        neck.z+=-.16-.071*open+.124*(r.w-.5);
        float radius=(.052+.081*r.w)*(.97-.43*torn+.17*twist);
        // Surface tension retracts the broken neck at both ends.
        // As the exposed filaments separate, the heavier end retains
        // a small bulb. Stagger pinch-off in parcel time along the lip.
        float phase=.39*torn+.46*open+.24*tail;
        float parting=smoothstep(.27+.27*r.w,.77+.20*r.w,phase);
        float pinch=parting*(.41+.48*r.y);
        float3 stem=lerp(neck,foot,pinch*(.18+.36*r.x));
        float3 drop=lerp(neck,tip,pinch*(.23+.38*r.z));
        float aperture0=BreakerThread(atMiddle,dir,bounds,foot,stem,radius*(1.-.35*pinch),pixel);
        float aperture1=BreakerThread(atMiddle,dir,bounds,drop,tip,radius*(.38+.39*r.x),pixel);
        float tear=smoothstep(.29,.84,tail+.43*r.w-.14*twist);
        float supply=.62+.53*r.z+.21*(1.-abs(lane));
        float root=(1.-.86*tear)*supply;
        fibre+=aperture0*root+aperture1*(1.13-.65*tear)*(.76+.59*r.y);
    }
    float lower=lerp(.47,.063,smoothstep(.031,.73,.67*torn+.41*open));
    float optical=width*tau*lower+fibre*(3.47+1.35*torn);
    tau=optical*lengthInWorld*i.mass.w*i.mass.x*liftTune.x*aperture*wwOptions.z;
    // Thinning parcels leave the discrete drops visible in the gaps.
    tau/=1.+tau*(.27+.73*loose);
    clip(tau-.002);
    float transmission=exp(-tau);
    float sky=smoothstep(-.16,.29,sunDirection.y);
    float upper=saturate(.50+.56*dot(atMiddle-dir*halfSpan,i.up));
    float3 light=NaturalCrestWhitewaterColor()*lerp(.25,1.08,sky);
    float3 shade=lerp(float3(.68,.78,.83),float3(1.11,1.12,1.1),upper);
    light*=lerp(shade,float3(.99,1.,1.03),.27+.4*i.mass.z);
    return float4(light,1.-transmission);
}
)THROW";

// The index list contains each visible address exactly once. A fixed torus
// of 256 x 256 cells with two slots per cell bounds both buffers, even
// during a camera jump. Neither the append order nor a camera direction
// participates in the simulation or in an identity.
namespace BreakerFlight {
constexpr UINT Count=2u*256u*256u;
constexpr UINT FlightVertices=36u+64u*6u;
struct Step { XMFLOAT4 tune,control,shred; };
static_assert(sizeof(Step)==48);
inline XMFLOAT4 ribbons{1.26f,1.0f,.91f,1.f};
inline XMFLOAT4 tuning{1.95f,1.f,1.f,.75f};
inline XMFLOAT4 controls{0.f,1.f,1.f,1.f};
inline bool valid=false;
inline ComPtr<ID3D11ComputeShader> launch;
inline ComPtr<ID3D11VertexShader> shape;
inline ComPtr<ID3D11PixelShader> light;
inline ComPtr<ID3D11Buffer> particles,ids,arguments,step;
inline ComPtr<ID3D11UnorderedAccessView> write,visible;
inline ComPtr<ID3D11ShaderResourceView> read,order;
inline void Release() {
    valid=false; launch.Reset(); shape.Reset(); light.Reset();
    write.Reset(); visible.Reset(); read.Reset(); order.Reset();
    arguments.Reset(); step.Reset(); particles.Reset(); ids.Reset();
}
inline void Init(ID3D11Device* d,const std::string& source) {
    Release();
    const auto cs=CompileShader(source,"CSBreakerFlight","cs_5_0");
    const auto vs=CompileShader(source,"VSBreakerFlight","vs_5_0");
    const auto ps=CompileShader(source,"PSBreakerFlight","ps_5_0");
    ThrowIfFailed(d->CreateComputeShader(cs->GetBufferPointer(),cs->GetBufferSize(),nullptr,&launch),"Breaker water flight");
    ThrowIfFailed(d->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&shape),"Breaker water section");
    ThrowIfFailed(d->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&light),"Breaker water optics");
    D3D11_BUFFER_DESC b{};
    b.Usage=D3D11_USAGE_DEFAULT;
    b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;b.ByteWidth=sizeof(Step);
    ThrowIfFailed(d->CreateBuffer(&b,nullptr,&step),"Breaker emission frame");
    b.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    b.StructureByteStride=sizeof(XMFLOAT4)*4;b.ByteWidth=b.StructureByteStride*Count;
    ThrowIfFailed(d->CreateBuffer(&b,nullptr,&particles),"Detached water mass");
    b.StructureByteStride=sizeof(UINT);b.ByteWidth=b.StructureByteStride*Count;
    ThrowIfFailed(d->CreateBuffer(&b,nullptr,&ids),"Detached water addresses");
    D3D11_UNORDERED_ACCESS_VIEW_DESC u{};
    u.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;u.Buffer.NumElements=Count;
    ThrowIfFailed(d->CreateUnorderedAccessView(particles.Get(),&u,&write),"Detached water motion");
    ThrowIfFailed(d->CreateShaderResourceView(particles.Get(),nullptr,&read),"Detached water rendering");
    u.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_APPEND;
    ThrowIfFailed(d->CreateUnorderedAccessView(ids.Get(),&u,&visible),"Detached water append");
    ThrowIfFailed(d->CreateShaderResourceView(ids.Get(),nullptr,&order),"Detached water stream");
    const UINT vertices[4]={FlightVertices,0,0,0};
    D3D11_SUBRESOURCE_DATA init{};init.pSysMem=vertices;
    b={};b.ByteWidth=sizeof(vertices);b.MiscFlags=D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
    ThrowIfFailed(d->CreateBuffer(&b,&init,&arguments),"Detached water instance count");
}
// Called within the whitewater dispatch. u2 is the shared landing map,
// t40..42 are the previous mass and the two moving free surfaces.
inline void Advance(ID3D11DeviceContext* c,bool reuse) {
    if(tuning.x<=0){valid=false;return;}
    ComPtr<ID3D11Buffer> prior;
    ID3D11UnorderedAccessView* bindings[2]{};
    c->CSGetConstantBuffers(4,1,&prior);
    c->CSGetUnorderedAccessViews(5,2,bindings);
    Step next{tuning,controls,ribbons};
    next.control.x=valid&&reuse?1.f:0.f;
    c->UpdateSubresource(step.Get(),0,nullptr,&next,0,0);
    c->CSSetConstantBuffers(4,1,step.GetAddressOf());
    ID3D11UnorderedAccessView* outputs[]={write.Get(),visible.Get()};
    const UINT counts[]={UINT(-1),0};
    c->CSSetUnorderedAccessViews(5,2,outputs,counts);
    c->CSSetShader(launch.Get(),nullptr,0);c->Dispatch(Count/64,1,1);
    c->CSSetUnorderedAccessViews(5,2,bindings,nullptr);
    for(auto* binding:bindings)if(binding)binding->Release();
    c->CopyStructureCount(arguments.Get(),4,visible.Get());
    c->CSSetConstantBuffers(4,1,prior.GetAddressOf());
    valid=true;
}
// The outer spray pass owns the shader, blend, scene depth SRV, triangle
// topology, no-cull rasterizer and water frame. Restore every extra binding.
inline void Draw(ID3D11DeviceContext* c,ID3D11Buffer* field) {
    if(!valid)return;
    ComPtr<ID3D11Buffer> vs2,ps2,vs4,ps4;
    ComPtr<ID3D11ShaderResourceView> data,list,detail;
    ComPtr<ID3D11SamplerState> prior;
    c->VSGetConstantBuffers(2,1,&vs2);c->PSGetConstantBuffers(2,1,&ps2);
    c->VSGetConstantBuffers(4,1,&vs4);c->PSGetConstantBuffers(4,1,&ps4);
    c->VSGetShaderResources(54,1,&data);c->VSGetShaderResources(55,1,&list);
    c->PSGetShaderResources(52,1,&detail);c->PSGetSamplers(12,1,&prior);
    c->VSSetConstantBuffers(2,1,&field);c->PSSetConstantBuffers(2,1,&field);
    c->VSSetConstantBuffers(4,1,step.GetAddressOf());c->PSSetConstantBuffers(4,1,step.GetAddressOf());
    c->VSSetShaderResources(54,1,read.GetAddressOf());c->VSSetShaderResources(55,1,order.GetAddressOf());
    c->PSSetShaderResources(52,1,CloudVolume::baseNoise.GetAddressOf());
    c->PSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
    c->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);
    c->VSSetShader(shape.Get(),nullptr,0);c->PSSetShader(light.Get(),nullptr,0);
    c->DrawInstancedIndirect(arguments.Get(),0);
    c->VSSetShaderResources(54,1,data.GetAddressOf());c->VSSetShaderResources(55,1,list.GetAddressOf());
    c->PSSetShaderResources(52,1,detail.GetAddressOf());c->PSSetSamplers(12,1,prior.GetAddressOf());
    c->VSSetConstantBuffers(2,1,vs2.GetAddressOf());c->PSSetConstantBuffers(2,1,ps2.GetAddressOf());
    c->VSSetConstantBuffers(4,1,vs4.GetAddressOf());c->PSSetConstantBuffers(4,1,ps4.GetAddressOf());
}
}

