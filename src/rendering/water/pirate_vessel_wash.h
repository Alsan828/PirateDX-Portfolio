#pragma once
// A compact coupled surface/air simulation for the two independent storm vessels.
// The surface travels with our swell lattice. The released spray travels in world
// space, so neither rotating the camera nor moving the ship drags old foam along.
inline constexpr const char* kVesselWash=R"WASH(
struct WashDrop {
    float4 position; // world xyz and seconds left
    float4 motion;   // world velocity and initial lifetime
    float4 tint;     // radius, cloud fraction, variation, launch intensity
};
RWStructuredBuffer<WashDrop> washUpdate:register(u4);
StructuredBuffer<WashDrop> washDraw:register(t48);

float WashHash(uint n) {
    n ^= n >> 16u;n*=0x7feb352du;n^=n>>15u;n*=0x846ca68bu;n^=n>>16u;
    return (n>>8u)*(1.0/16777216.0);
}
// Measured waterplane of the existing flagship, in world-space hull axes.
float WashBeam(float station,float immersion) {
    float bow=smoothstep(1.2,8.26,station);
    float stern=1-smoothstep(-7.7,-4.55,station);
    float shoulder=2.56-.69*bow-1.55*bow*bow*bow-.64*stern;
    return max(.14,shoulder+min(immersion,0)*(.32+.12*bow)+.1*saturate(immersion));
}
float WashHullLevel(uint row,float x,float z) {
    return wwBody[row].z+dot(wwBody[row+1u].zw,float2(z,x));
}
float WashSea(float2 p,out float2 q) {
    q=p-wwSurface.SampleLevel(sceneSampler,WhiteUv(p),0).xz;
    q=p-wwSurface.SampleLevel(sceneSampler,WhiteUv(q),0).xz;
    return wwSurface.SampleLevel(sceneSampler,WhiteUv(q),0).y+wwMaterial.w;
}
// Relative vertical speed through the hull plane. The surface rate includes
// the encounter frequency, so a falling bow throws more water than a rising one.
float WashEntry(uint row,float x,float z,float2 q,float2 orbit,float level) {
    float dt=wwAdvance.z;
    if(dt<=0 || wwMaterial.z==0)return 0;
    float2 heading=wwBody[row+1u].xy;
    float2 lateral=float2(heading.y,-heading.x);
    float4 v=wwBody[row+2u],turn=wwBody[row+3u];
    float2 speed=v.xy+turn.z*(z*lateral-x*heading);
    float2 du=WhiteUv(q)+wwAdvance.xy*(wwGrid.z*wwGrid.w)-speed*dt*wwGrid.w;
    float4 before=wwLastSurface.SampleLevel(sceneSampler,du,0);
    // Evaluate the previous wet contact at the moving hull, including
    // horizontal orbital motion, before taking the height difference.
    before=wwLastSurface.SampleLevel(sceneSampler,du+(orbit-before.xz)*wwGrid.w,0);
    float rise=(level-wwMaterial.w-before.y)/max(dt,.005);
    float entry=rise-(v.z+z*turn.x+x*turn.y);
    return clamp(entry,-5,6)*before.w;
}
float4 WashPressure(uint row,float2 q,float4 wave) {
    float4 hull=wwBody[row];
    float2 delta=q+wave.xz-hull.xy;
    if(hull.w<=0 || dot(delta,delta)>118)return 0;
    float2 f=wwBody[row+1u].xy;
    float2 r=float2(f.y,-f.x);
    float z=dot(delta,f),x=dot(delta,r);
    float level=wave.y+wwMaterial.w;
    float sink=level-WashHullLevel(row,x,z);
    float wet=hull.w*smoothstep(-1.62,-.36,sink)*(1-smoothstep(3.95,5.6,sink));
    if(wet<.002)return 0;
    float side=abs(x)-WashBeam(z,sink);
    float ax=max(z-7.45,-6.73-z);
    float h=max(side,ax);
    if(h< -1.28 || h>2.74)return 0;
    float bow=smoothstep(1.27,6.78,z);
    float aft=1-smoothstep(-6.68,-4.3,z);
    float contact=WashEntry(row,x,z,q,wave.xz,level);
    float slam=smoothstep(.18,3.46,contact);
    float drive=smoothstep(.26,6.45,abs(wwBody[row+2u].w));
    float wall=1-smoothstep(.18,1.08+.57*slam+.32*bow,abs(h-.20));
    float collar=wall*(.12+.39*drive+.39*bow*drive+.66*slam);
    float curl=aft*smoothstep(-9.6,-6.85,z)*(1-smoothstep(1.64,3.23,abs(x)));
    float churn=drive*curl*(.62+.27*slam);
    float flecks=FoamNoise2D((q-wwCurrent.xy)*.78);
    float source=saturate((collar+churn)*wet*(.68+.58*flecks));
    float2 dir=r*(x<0?-1:1);
    float2 surge=dir*(1.17+1.42*slam+1.10*bow)*wall+f*(.55*bow-.24-.68*aft);
    // Two short pressure ridges peel off the shoulders before they
    // separate into wind-combed filaments. Do not paint a complete ring.
    float wing=h-.24-(7.41-z)*(.235+.054*drive);
    float entering=wet*drive*smoothstep(-1.54,4.53,z);
    float slip=1-smoothstep(.12,.61+.27*slam,abs(wing));
    float crest=slip*smoothstep(.06,.59,flecks+.29*slam);
    source=max(source,entering*crest*(.45+.54*slam)*wwJets.w);
    surge+=wwJets.w*slip*bow*(dir*(1.08+.63*drive)-.25*f);
    return float4(source,wet*max(churn,wall*slam),surge*drive*wet);
}
// x is water still under pressure, y is the detached aerated wake, zw is
// horizontal outflow. A wake survives steering and has no camera-space offset.
[numthreads(8,8,1)]
void CSVesselWake(uint3 tid:SV_DispatchThreadID) {
    int2 ij=int2(tid.xy);
    float2 uv=(float2(ij)+.5)*(wwGrid.z*wwGrid.w);
    float2 q=wwGrid.xy+(float2(ij)+.5)*wwGrid.z;
    float4 wave=WhiteProbe(ij);
    if(wave.w<=0 || length(q-cameraPositionTime.xz)>97) {wwOut[ij]=0;return;}
    float2 old=uv+wwAdvance.xy*(wwGrid.z*wwGrid.w);
    float dt=wwAdvance.z;
    float4 residue=0;
    float valid=wwMaterial.z*(1-smoothstep(.47,.489,max(abs(old.x-.5),abs(old.y-.5))));
    [branch] if(valid>.001) {
        float4 at=hullStream.Load(int3(ij+int2(wwAdvance.xy),0));
        if(dt==0){wwOut[ij]=at;return;}
        float2 delta=wwCurrent.zw+at.zw*dt;
        residue=hullStream.SampleLevel(sceneSampler,old-delta*wwGrid.w,0)*valid;
    }
    float4 a=WashPressure(0u,q,wave),b=WashPressure(4u,q,wave);
    float4 now=a.x>b.x?a:b;
    float fresh=max(now.x,.38*now.y);
    float milk=max(fresh,residue.y*exp2(-dt/(1.19+.41*wwJets.w)));
    float2 flow=lerp(residue.zw*exp2(-dt/.74),now.zw,smoothstep(.06,.61,fresh));
    wwOut[ij]=float4(fresh,milk,flow)*wave.w;
}

)WASH" R"WASH(
// Each wet station releases a thin line of water. Consecutive releases
// form the two sides of a cell in a short Lagrangian sheet. Both hulls
// have independent bands, with 64 stations and 24 release times per side.
static const uint WashPointCount=32768u;
static const uint WashStations=64u;
static const uint WashTimes=24u;
static const float WashPeriod=1.2;

float WashZ(uint station) {
    float u=1-float(station)/float(WashStations-1);
    return 7.41-13.61*u*(.46+.54*u);
}
bool WashSolid(uint row,float3 p) {
    float2 f=wwBody[row+1u].xy;
    float2 rel=p.xz-wwBody[row].xy;
    float z=dot(rel,f),x=dot(rel,float2(f.y,-f.x));
    float h=p.y-WashHullLevel(row,x,z);
    return wwBody[row].w>.001 && z> -6.7 && z<7.77 && h> -1.46 && h<2.41 &&
           abs(x)<WashBeam(z,h)+.047;
}
WashDrop WashSheetStep(uint id) {
    uint parcel=id-WashPointCount;
    uint band=parcel/WashStations;
    uint wing=band/WashTimes;
    uint row=(wing/2u)*4u;
    uint station=parcel%WashStations;
    float signX=(wing&1u)?1.:-1.;
    WashDrop node=(WashDrop)0;
    float dt=wwAdvance.z;
    float4 ship=wwBody[row];
    if(ship.w<=0 || wwJets.x<.001)return node;
    if(wwMaterial.z>.5)node=washUpdate[id];
    if(dt<=0)return node;
    float clock=cameraPositionTime.w/WashPeriod;
    float age=frac(frac(clock)-float(band%WashTimes)/float(WashTimes))*WashPeriod;
    float advance=dt;
    [branch] if(age<dt){
        node=(WashDrop)0;
        float z=WashZ(station);
        float2 f=wwBody[row+1u].xy;
        float2 lateral=float2(f.y,-f.x);
        float x=signX*WashBeam(z,0);
        float2 q,p=ship.xy+f*z+x*lateral;
        if(length(p-cameraPositionTime.xz)>89)return node;
        float bulk=WashSea(p,q)-WashHullLevel(row,x,z);
        x=signX*(WashBeam(z,bulk)+.138);
        p=ship.xy+f*z+x*lateral;
        float level=WashSea(p,q);
        float offset=level-WashHullLevel(row,x,z);
        float entry=WashEntry(row,x,z,q,p-q,level);
        // A breaking bow front spans several stations. Average a short
        // section of the moving waterline before redirecting its momentum.
        // Local offset still gates dry stations and immersed sections.
        float adjacent=0;
        [unroll] for(int k=0;k<2;++k) {
            float axial=clamp(z+(k==0?-.392:.392),-6.2,7.41);
            float radial=x+signX*(WashBeam(axial,offset)-WashBeam(z,offset));
            float2 reach=ship.xy+f*axial+lateral*radial;
            float2 uv;
            float nearLevel=WashSea(reach,uv);
            adjacent+=clamp(WashEntry(row,radial,axial,uv,reach-uv,nearLevel),-4.4,5.5);
        }
        entry=.51*entry+.245*adjacent;
        float bow=smoothstep(.94,6.3,z);
        float drive=smoothstep(.32,6.34,wwBody[row+2u].w);
        float contact=smoothstep(-1.66,-.25,offset)*(1-smoothstep(2.57,4.78,offset));
        float approach=drive*(.17+.83*bow);
        float ram=smoothstep(.11,3.26,entry+.56*approach);
        float wedge=smoothstep(-1.73,.29,entry)*approach;
        float press=saturate(.91*ram+.54*wedge);
        float birth=cameraPositionTime.w-age;
        float2 local=float2(z*.438+birth*.91,signX*2.7-birth*.62);
        float pulse=FoamNoise2D(local)+.23*(FoamNoise2D(local*2.67)-.5);
        float force=saturate(press*(.69+.61*pulse))*ship.w*contact;
        if(force<.021)return node;
        // The incoming normal velocity is turned up and out. The parcel
        // keeps part of the heaving, translating and yawing hull velocity.
        float4 vel=wwBody[row+2u],turn=wwBody[row+3u];
        float2 boat=vel.xy+turn.z*(z*lateral-x*f);
        float heave=clamp(vel.z+z*turn.x+x*turn.y,-1.92,1.92);
        // Turn a loaded front outward. Carry the bow momentum to the
        // leading edge. On the sides a passing crest fans out, then drains.
        float2 wingDir=normalize(signX*lateral+f*(.625*bow-.084));
        float outflow=.71+force*(1.67+1.22*bow+.55*pulse+.52*wedge);
        float rise=clamp(.74+.39*heave+force*(2.73+1.34*ram+.38*pulse+.29*wedge),.13,5.31);
        float2 kick=boat*(.36+.29*bow)+wingDir*outflow;
        node.position=float4(p.x,level+.016,p.y,WashPeriod);
        node.motion=float4(kick.x,rise,kick.y,WashPeriod);
        node.tint=float4(z,signX,pulse,force);
        advance=age;
    }
    if(node.position.w<=0)return (WashDrop)0;
    // Integrate constant gravity and linear drag analytically between
    // releases. Heavier sheets move more slowly with the wind than mist.
    float drag=1.04-.39*node.tint.w;
    float2 breeze=normalize(oceanFlowParams.zw+float2(.001,0))*3.04;
    float3 target=float3(breeze.x,-SeaGravity/drag,breeze.y);
    float3 dv=node.motion.xyz-target;
    float kept=exp(-drag*advance);
    node.position.xyz+=target*advance+dv*((1.-kept)/drag);
    node.motion.xyz=target+dv*kept;
    node.position.w-=advance;
    float3 pos=node.position.xyz;
    if(node.position.w<=0 || length(pos.xz-cameraPositionTime.xz)>95 || WashSolid(row,pos) ||
        WashSolid(4u-row,pos))return (WashDrop)0;
    float2 landed;
    float height=WashSea(pos.xz,landed);
    if(pos.y<height-.02) {
        float2 cell=(landed-wwGrid.xy)/wwGrid.z;
        if(node.motion.y<-.28 && all(cell>1) && all(cell<rcp(wwGrid.z*wwGrid.w)-1))
            InterlockedMax(wwStamp[uint2(cell)],(uint)(65535*saturate(.69*node.tint.w)));
        return (WashDrop)0;
    }
    return node;
}
)WASH" R"WASH(
[numthreads(64,1,1)]
void CSVesselAir(uint3 tid:SV_DispatchThreadID) {
    uint id=tid.x;
    [branch] if(id>=WashPointCount) {
        WashDrop sheet=WashSheetStep(id);
        if(!all(isfinite(sheet.position)) || !all(isfinite(sheet.motion)) ||
           !all(isfinite(sheet.tint)))sheet=(WashDrop)0;
        washUpdate[id]=sheet;
        return;
    }
    uint row=(id>>14u)*4u;
    float dt=wwAdvance.z;
    WashDrop drop=(WashDrop)0;
    if(wwMaterial.z>.5)drop=washUpdate[id];
    if(dt<=0){washUpdate[id]=drop;return;}
    float2 wind=normalize(oceanFlowParams.zw+float2(.001,0));
    if(drop.position.w>0) {
        // Integrate drag toward the local moving air. Finer spray slows
        // faster. Re-entering droplets add a small local aeration impulse.
        float fall=drop.tint.y;
        float drag=lerp(.43,2.31,fall);
        float3 oldV=drop.motion.xyz;
        float3 equilibrium=float3(wind.x*6.4,-SeaGravity/drag,wind.y*6.4);
        float m=exp(-drag*dt);
        drop.motion.xyz=equilibrium+(oldV-equilibrium)*m;
        drop.position.xyz+=equilibrium*dt+(oldV-equilibrium)*((1-m)/drag);
        drop.position.w-=dt;
        // Water intercepted by either moving hull cannot touch down
        // through it. Test before writing the aeration stamp.
        bool absorbed=WashSolid(row,drop.position.xyz)||WashSolid(4u-row,drop.position.xyz);
        if(absorbed)drop.position.w=0;
        float2 q;
        float hit=WashSea(drop.position.xz,q);
        float gap=drop.position.y-hit;
        if(gap<-.025 || length(drop.position.xz-cameraPositionTime.xz)>97) {
            float2 grid=(q-wwGrid.xy)/wwGrid.z;
            if(!absorbed && gap<-.025 && drop.motion.y<-.5 && all(grid>1) && all(grid<rcp(wwGrid.z*wwGrid.w)-1)) {
                uint mass=(uint)(65535*saturate(drop.tint.w*.35*(1-.72*fall)));
                InterlockedMax(wwStamp[uint2(grid)],mass);
            }
            drop.position.w=0;
        }
    }
    float period=1.61;
    float clock=cameraPositionTime.w/period+WashHash(id*83u+398u);
    float age=frac(clock)*period;
    if(age<dt && wwBody[row].w>0 && drop.position.w<=0) {
        uint key=id*77u+(uint)floor(clock)*7231u;
        float u=WashHash(key+1u),v=WashHash(key+2u),w=WashHash(key+3u);
        float signX=(id&1u)?1:-1;
        float2 f=wwBody[row+1u].xy,r=float2(f.y,-f.x);
        // Resolve the wet contact then update the local beam at that draft.
        float z=lerp(-6.68,7.33,1-u*u);
        float x=signX*WashBeam(z,0);
        float2 p=wwBody[row].xy+f*z+x*r,q;
        if(length(p-cameraPositionTime.xz)<93) {
            float water=WashSea(p,q);
            float depth=water-WashHullLevel(row,x,z);
            x=signX*(WashBeam(z,depth)+.07+.48*v);
            p=wwBody[row].xy+f*z+x*r;
            water=WashSea(p,q);
            depth=water-WashHullLevel(row,x,z);
            float enter=WashEntry(row,x,z,q,p-q,water);
            float wet=smoothstep(-1.56,-.40,depth)*(1-smoothstep(3.86,5.68,depth));
            float drive=smoothstep(.28,6.41,abs(wwBody[row+2u].w));
            float immersion=smoothstep(.07,3.65,enter);
            float bow=smoothstep(1.1,6.29,z);
            // Neighbouring points on a bow wave share a short-lived fan.
            // Fast impact sends a thin lip outward, then the rising hull
            // exposes its wake and the release naturally subsides.
            float lobe=FoamNoise2D(float2(z*.72+cameraPositionTime.w*1.44,
                        signX*7.56+cameraPositionTime.w*1.39));
            float surge=saturate(.56*immersion+.29*drive*bow+.47*lobe);
            float enterGate=smoothstep(-2.56,-.10,enter);
            float power=wet*wwBody[row].w*saturate(
                (.21*drive+.51*drive*bow)*(.45+.55*enterGate)+.81*immersion);
            power*=lerp(1,.79+.26*surge,wwJets.x);
            float pulse=smoothstep(.09,.95,power);
            if(w<pulse) {
                float cloud=smoothstep(.72,.953,WashHash(key+4u));
                float size=WashHash(key+5u);
                float spray=WashHash(key+7u);
                float spread=(.44+3.19*power)*(.51+.59*v);
                float rise=.59+power*(1.31+1.86*immersion+.45*bow);
                float fan=wwJets.x*bow*surge;
                float slicing=lerp(1,.61+.73*v+.66*lobe,fan);
                float2 lateral=signX*r*spread*slicing+wwBody[row+2u].xy*(.12+.42*size)
                    +f*((WashHash(key+6u)-.5)*1.6+(.10+.58*bow)*power);
                float up=rise*(.66+.67*spray)*lerp(1,1.13-.36*v+.20*(lobe-.5),fan);
                float life=clamp(.27+1.73*up/SeaGravity+.24*size-.29*cloud,.43,1.97);
                float radius=lerp(.008+.027*size*size,.087+.246*size,cloud)*(.71+.52*power);
                radius*=lerp(1.12,1,wwJets.y);
                drop.position=float4(p.x,water+.031,p.y,life);
                drop.motion=float4(lateral.x,up,lateral.y,life);
                drop.tint=float4(radius,cloud,WashHash(key+8u),power);
                // Integrate the fractional release interval with the same
                // wind and gravity as an already airborne droplet.
                float drag=lerp(.43,2.31,cloud);
                float3 terminal=float3(wind.x*6.4,-SeaGravity/drag,wind.y*6.4);
                float3 impulse=drop.motion.xyz-terminal;
                float keep=exp(-drag*age);
                drop.motion.xyz=terminal+impulse*keep;
                drop.position.xyz+=terminal*age+impulse*((1.-keep)/drag);
                drop.position.w-=age;
                if(WashSolid(row,drop.position.xyz) || WashSolid(4u-row,drop.position.xyz))
                    drop.position.w=0;
            }
        }
    }
    washUpdate[id]=drop;
}
)WASH" R"WASH(
struct WashVertex {
    float4 position:SV_POSITION;
    float4 tone:TEXCOORD0;
    float4 surface:TEXCOORD1;
    float4 local:TEXCOORD2;
};
WashVertex VesselSheet(uint vertex,uint id) {
    WashVertex o=(WashVertex)0;
    o.position=float4(-2,-2,0,1);
    uint n=id-WashPointCount,base=n/WashStations;
    uint col=n%WashStations;
    if(col+1u==WashStations)return o;
    uint prior=base%WashTimes==0u?base+WashTimes-1u:base-1u;
    uint other=WashPointCount+prior*WashStations+col;
    WashDrop a=washDraw[id],b=washDraw[id+1u],c=washDraw[other],d=washDraw[other+1u];
    float4 time=float4(a.position.w,b.position.w,c.position.w,d.position.w);
    // Reject the seam between newest and oldest, dry stations, any
    // re-immersed corner and parcels whose neighbours have separated.
    if(any(time<=0) || abs(time.x-time.z-.05)>.024)return o;
    float along=max(length(a.position.xyz-b.position.xyz),length(c.position.xyz-d.position.xyz));
    float flight=max(length(a.position.xyz-c.position.xyz),length(b.position.xyz-d.position.xyz));
    float unionMask=(1-smoothstep(.32,.82,along))*(1-smoothstep(.34,.80,flight));
    if(unionMask<.003)return o;
    uint index=((vertex&2u)?other:id)+(vertex&1u);
    WashDrop node=washDraw[index];
    float3 p=node.position.xyz;
    float age=WashPeriod-node.position.w;
    float z=node.tint.x;
    float4 camera=mul(float4(WorldCurvatureRenderPoint(p),1),view);
    float fade=smoothstep(.35,1.72,camera.z)*(1-smoothstep(65,93,camera.z));
    float edge=smoothstep(-6.20,-5.46,z)*(1-smoothstep(7.12,7.41,z));
    float hold=1-smoothstep(.21+.11*node.tint.w,1.08,age);
    o.position=mul(camera,projection);
    o.surface=float4(p,node.tint.z);
    o.local=float4(z,age,cameraPositionTime.w-age,node.tint.y);
    o.tone=float4(wwMaterial.y*wwJets.x*hold*edge*fade*unionMask,-1,node.tint.w,camera.z);
    return o;
}
WashVertex VSVesselAir(uint vertex:SV_VertexID,uint instance:SV_InstanceID) {
    [branch] if(instance>=WashPointCount)return VesselSheet(vertex,instance);
    WashVertex o=(WashVertex)0;
    WashDrop drop=washDraw[instance];
    if(drop.position.w<=0){o.position=float4(-2,-2,0,1);return o;}
    float age=1-saturate(drop.position.w/max(drop.motion.w,.001));
    float cloud=drop.tint.y;
    float2 corner=float2((vertex&1u)?1:-1,(vertex&2u)?1:-1);
    float4 camera=mul(float4(WorldCurvatureRenderPoint(drop.position.xyz),1),view);
    float2 speed=mul(float4(drop.motion.xyz,0),view).xy+float2(.0001,.0001);
    float2 axis=normalize(speed);
    float radius=drop.tint.x*lerp(1,.65+1.16*age,cloud);
    float stretch=radius*(1.03+.32*cloud)+min(.044,length(speed)*.006)*(1-cloud);
    float focus=smoothstep(.32,4.2,camera.z);
    radius=lerp(radius*.56,radius,focus+.31*cloud*(1-focus));
    float2 across=float2(-axis.y,axis.x);
    camera.xy+=axis*(corner.x*stretch)+across*(corner.y*radius);
    o.position=mul(camera,projection);
    o.local=float4(corner,age,drop.tint.z);
    float fade=smoothstep(.38,1.9,camera.z)*(1-smoothstep(63,94,camera.z))*
        (1-smoothstep(.58,1,age))*smoothstep(-.03,.15,age)*wwMaterial.y;
    o.tone=float4(fade,cloud,drop.tint.w,camera.z);
    o.surface=float4(drop.position.xyz,drop.tint.x);
    return o;
}
float4 PSWaterSheet(WashVertex i) {
    float3 p=i.surface.xyz;
    clip(WaterInteriorClipDistance(p));
    float age=i.local.y,force=i.tone.z;
    float z=i.local.x;
    float head=i.local.z;
    float2 parcel=float2(z*.204+.51*head,.083*z-.37*head);
    parcel+=float2(-.31,.51)*i.surface.w;
    float4 holes=seaFilm.SampleGrad(seaFilmWrap,parcel,ddx(parcel),ddy(parcel));
    float2 spatter=float2(.41*z-.97*head,.19*z+1.18*head)+.072*holes.rg;
    float4 spray=seaFilm.SampleGrad(seaFilmWrap,spatter,ddx(spatter),ddy(spatter));
    float fill=smoothstep(.23,.74,.49*holes.r+.28*holes.g+.30*spray.r+.16*spray.g);
    float edge=smoothstep(.32,.72,.41*spray.g+.38*holes.g+.31*spray.r);
    float lobe=saturate(.62*fill+.37*edge+.19*i.surface.w);
    float envelope=smoothstep(.12,.88,force);
    float ageMask=1-smoothstep(.11+.095*lobe,.34+.39*lobe+.47*force,age);
    float rim=smoothstep(.05,.48,age)*smoothstep(.13,.71,edge+.18*lobe);
    float thickness=(.18+1.71*lobe+.74*rim)*(.28+1.43*force+.41*envelope);
    float opacity=1-exp2(-thickness*i.tone.x*ageMask);
    clip(opacity-.007);
    float overhead=saturate(.46*force+.67*fill+.26*edge);
    float3 white=NaturalCrestWhitewaterColor();
    float3 color=white*lerp(float3(.27,.46,.52),float3(1.18,1.20,1.22),overhead);
    float lift=smoothstep(.02,.33,age);
    float wet=lerp(.71,1.04+.19*rim,lift);
    float sun;
    float shadow=WaterSceneShadow(p,float3(0,1,0),sun);
    color*=wet*(.64+.36*shadow)*(.83+.31*spray.r+.18*spray.g);
    return float4(ApplyDepthFog(color,i.tone.w,p),opacity);
}
float4 PSVesselAir(WashVertex i):SV_TARGET {
    [branch] if(i.tone.y<-.5)return PSWaterSheet(i);
    float2 p=i.local.xy;
    float cloud=i.tone.y;
    float seed=i.local.w;
    float r=dot(p,p);
    clip(1-r);
    float lit=.62+.31*seed;
    float body=(1-r)*(1-r);
    [branch] if(cloud>.08) {
        float2 phase=p*float2(1.34,1.69)+float2(seed*37.3,seed*59.13)+i.local.z*float2(.52,-.27);
        float broad=FoamNoise2D(phase);
        float lobe=FoamNoise2D(phase*2.57-broad);
        float veil=smoothstep(.066,.81,broad*.81+lobe*.55-.49*r);
        lit+=.18*(lobe-.32);
        body=lerp(body,veil*(1-r)*(.49+.59*seed),cloud);
    }
    float opacity=i.tone.x*body*(.51+.49*i.tone.z)*lerp(.93,.28,cloud);
    clip(opacity-.008);
    float3 col=NaturalCrestWhitewaterColor()*lit*(.97+.34*i.tone.z);
    float scatter=wwJets.z*smoothstep(.08,.54,i.local.z);
    col*=lerp(float3(.84,.938,.95),float3(1.23,1.21,1.15),scatter);
    return float4(ApplyDepthFog(col,i.tone.w,i.surface.xyz),opacity);
}
)WASH";
