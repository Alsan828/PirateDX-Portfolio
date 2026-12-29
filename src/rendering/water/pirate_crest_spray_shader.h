#pragma once
#include "pirate_crest_breaker_shader.h"

// Compute-only compiler policy: retain bounded loops instead of expanding
// every repeated surface probe. Counts, order, conditions and math are unchanged.
inline constexpr const char* kCrestComputeLoopOriginal=R"CRESTLOOP([unroll])CRESTLOOP";
inline constexpr const char* kCrestComputeLoopReplacement=R"CRESTLOOP([loop])CRESTLOOP";

// Dedicated crest-particle stages appended after the canonical water geometry.
// No surface foam resources or water material outputs are introduced.
inline constexpr const char* kCrestSprayGpuSimulation=R"CREST(
// Same physical clock as the swell, resolved wind waves and the vessel.
static const float SeaGravity=4.53319119f;
cbuffer CrestSprayFrame:register(b13)
{
    float4 crestDomain; // centre xz, emission radius, stable world seed
    float4 crestStep; // wave time, dt, density, reset
    float4 crestOptions; // spray, spindrift, birth size, birth lifetime
    float4 crestTuning; // birth wind drift, internal threshold, live whitewater weight, opacity
    float4 crestAir; // horizontal weather wind, gust speed, storm weight
    float4 crestBreaker; // composite source, physical slope threshold, compression response, forward share
    float4 crestSea; // heavy sea envelope, reserved
};
struct CrestSprayParticle
{
    float4 birth; // world xyz, wave-time birth
    float4 velocityLife; // birth velocity xyz, lifetime; 0 lifetime = invalid
    float2 airSlip; // horizontal terminal velocity minus launch velocity at birth
    float4 appearance; // width, kind (0 droplet / 1 jet / 2 mist), intensity, seed
};
StructuredBuffer<CrestSprayParticle> crestParticleInput:register(t25);
RWStructuredBuffer<CrestSprayParticle> crestParticleOutput:register(u1);
RWStructuredBuffer<uint> crestCounters:register(u0);
#define CREST_PARTICLE_COUNT 16384
#define CREST_VERTICES_PER_PARTICLE 48
// live, born, mist live, candidate queries, crest packets, hull rejects, disabled, jet live
void CrestCount(uint slot){InterlockedAdd(crestCounters[slot],1);}
groupshared float4 crestPacket[16]; // parameter xz, source, wave jet speed
groupshared float2 crestDirection[16];
groupshared float crestImpact[16];
// Only this frame's projected lip contacts may launch secondary spray.
Texture2D<uint> wwLanding : register(t44);
float ImpactAt(int2 ij) {return float(wwLanding.Load(int3(ij,0)))/65535.0;}
groupshared uint crestSource[16];
uint CrestBits(uint x) {
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return x;
}
float CrestChance(uint x){return float(CrestBits(x)>>8u)*(1./16777216.);}

float4 CrestCompositeBreakerSource(float2 q,float time);
float4 CrestBreakerSource(float2 q,float time)
{
    [branch] if(crestBreaker.x>0.5)return CrestCompositeBreakerSource(q,time);
    float energy=smoothstep(0.44,0.78,
        max(saturate(waterParams.x)*0.80,saturate(waterLightingParams.x)*0.72)+
        saturate(waterLightingParams.z)*0.24)*saturate(abs(showcaseWater.y));
    if(energy<=0.0)return 0;
    IslandWaterSample coast=SampleNearestIslandWater(q);
    if(coast.active>0.5&&coast.waterDepth<0.45)return 0;
    float3 factors=IslandWaveFrequencyFactors(coast);
    float wet=coast.active>0.5?smoothstep(0.45,3.5,coast.waterDepth):1;
    float waveSet=OceanWaveSetShader(q,time);
    float2 wind=normalize(oceanFlowParams.zw+float2(0.001,0));
    float2 across=float2(-wind.y,wind.x);
    float2 direction=wind;
    float peak=0,jet=1;
    float2 swellDir=normalize(stormSwellData0.xy+float2(0.001,0));
    float4 swell=StormWaveShader(q,time,factors.x);
    peak=swell.w*lerp(.50,1.0,smoothstep(-.04,.14,-dot(swell.yz,swellDir)));
    float2 travelAxis=swellDir*(stormSwellData1.x<0?-1:1);
    float2 face=swell.yz*sign(dot(swell.yz,travelAxis));
    direction=normalize(travelAxis+face*1.6);
    jet=clamp(abs(stormSwellData1.x)*0.22,0.8,3.2);
    float compressionXX=0,compressionZZ=0,compressionXZ=0;
    float legacy=lerp(0.96,0.58,saturate(1-waterLightingParams.z*0.88-waterParams.y*0.46));
    [unroll]for(int i=0;i<4;++i)
    {
        float2 dir=normalize(gerstnerWaveData0[i].xy);
        float wavelength=max(gerstnerWaveData0[i].z,0.1);
        float band=wavelength>18?factors.x:(wavelength>7?factors.y:factors.z);
        float a=gerstnerWaveData0[i].w*(0.72+waveSet*0.68)*band*legacy;
        float chop=min(gerstnerWaveData1[i].y*(0.84+waveSet*0.40),0.92);
        // Keep the original approximate emitter's tightening signal in step
        // with the optional long-crest candidate. Composite mode already
        // samples the actual changed surface, including its transition.
        float longCrestGain=lerp(LongWaveCrestShapeGain(wavelength,0),
            LongWaveCrestShapeGain(wavelength,1),WaveTuneBlend(time));
        if(longCrestGain!=1.0)chop*=longCrestGain;
        float waveK=6.28318531/wavelength;
        float p=dot(q,dir)*waveK+time*sqrt(SeaGravity*waveK)*gerstnerWaveData1[i].x+gerstnerWaveData1[i].z;
        float sn=sin(p),cs=cos(p);
        float shaped=sn-cos(p*2)*chop*(0.17+waveSet*0.10);
        float pinched=a*chop*waveK*sn;
        compressionXX+=dir.x*dir.x*pinched;
        compressionZZ+=dir.y*dir.y*pinched;
        compressionXZ+=dir.x*dir.y*pinched;
        float strength=smoothstep(0.66,1.04,shaped)*smoothstep(0.045,0.20,a*waveK*chop)*
            lerp(0.45,1.0,smoothstep(-0.08,0.18,cs*sign(gerstnerWaveData1[i].x)));
        if(strength>peak)
        {
            peak=strength;direction=dir*(gerstnerWaveData1[i].x>=0?-1:1);
            jet=clamp(sqrt(SeaGravity/waveK)*0.20,0.8,3.2);
        }
    }
    float jacobian=(1-compressionXX)*(1-compressionZZ)-compressionXZ*compressionXZ;
    float compression=smoothstep(0.06,0.38,1-jacobian);
    float breakup=FoamNoise2D(float2(dot(q,wind)*0.13-time*0.025,dot(q,across)*0.055));
    breakup=lerp(0.22,1.0,smoothstep(0.25,0.72,breakup));
    // The visible near sea also contains Seascape crests. Macro-wave phase
    // alone missed those sharp tips even while the rendered sea was rough.
    float4 patch=OceanPatchDetailShader(q,time,factors,4);
    float detailBreak=smoothstep(0.025,0.12,patch.x)*
        lerp(0.42,1.0,smoothstep(0.025,0.14,length(patch.yz)))*
        lerp(0.72,1.0,saturate(patch.w));
    if(detailBreak>peak){peak=detailBreak;direction=wind;jet=max(jet,1.8);}
    float strength=saturate(peak*lerp(0.82,1.12,compression)*energy*wet*breakup);
    return float4(strength,direction,jet);
}

float3 CrestLocalForDomain(float2 q)
{
    float3 origin=mul(float4(0,-0.08,0,1),world).xyz;
    float3 axisX=mul(float4(1,0,0,0),world).xyz;
    float3 axisZ=mul(float4(0,0,1,0),world).xyz;
    float2 delta=q-origin.xz;
    float determinant=axisX.x*axisZ.z-axisX.z*axisZ.x;
    float safeDet=abs(determinant)>0.00001?determinant:1;
    return float3((delta.x*axisZ.z-delta.y*axisZ.x)/safeDet,-0.08,
        (axisX.x*delta.y-axisX.z*delta.x)/safeDet);
}

)CREST" R"CREST(
// Four members share one breaking query: jet, droplets, and two mist puffs.
// All lanes reach the barrier, including disabled/already-live particle lanes.
[numthreads(64,1,1)]
void CSCrestSpray(uint3 id:SV_DispatchThreadID,uint3 lane:SV_GroupThreadID)
{
    uint index=id.x,packetIndex=index/4,localPacket=lane.x/4,member=index%4;
    if(member==0)
    {
        crestPacket[localPacket]=0;crestImpact[localPacket]=0;crestDirection[localPacket]=float2(1,0);
        crestSource[localPacket]=0;
        if(index<CREST_PARTICLE_COUNT&&crestStep.y>0&&crestStep.z>0)
        {
            // Keep a material cell in the same slot when the camera crosses
            // a grid line. Never shift or reseed existing airborne particles.
            int2 origin=int2(floor(crestDomain.xy*.5))-32;
            int2 slot=int2(packetIndex&63u,packetIndex>>6u);
            int2 cell=origin+((slot-origin)&63);
            uint id=CrestBits(asuint(cell.x)*0xb5297a4du^asuint(cell.y)*0x68e31da4u^uint(crestDomain.w));
            // Independent arrival trials per 1/64 wave-second, with a
            // per-cell offset. A zero-duration draw cannot affect a later
            // burst. The minimum of n uniforms retains the survival law
            // exp(-rate*n/64) under a locally constant breaking pressure.
            float phase=CrestChance(id+9145u);
            int start=int(floor((crestStep.x-crestStep.y)*64.+phase));
            int stop=int(floor(crestStep.x*64.+phase));
            float random=1;
            uint source=0;
            [loop] for(int k=1;k<=min(16,stop-start);k++){
                uint key=id+asuint(start+k)*0x9e3779b9u;
                float u=CrestChance(key+1417u);
                if(u<random){random=u;source=key;}
            }
            crestSource[localPacket]=source;
            float2 jitter=float2(CrestChance(source+17u),CrestChance(source+883u));
            float2 q=(float2(cell)+jitter)*2;
            float maxChance=1-exp(-.125*crestStep.z);
            if(length(q-cameraPositionTime.xz)<=crestDomain.z&&random<maxChance)
            {
                CrestCount(3);
                float4 breaking=CrestBreakerSource(q,crestStep.x);
                // New spray is seeded by the active front only. No re-emission
                // from the older white streaks, even after a camera cut.
                [branch] if(wwStrength.w>.5) {
                    float2 uv=WhiteUv(q);
                    float exposed=wwWater.SampleLevel(sceneSampler,uv,0).x;
                    float impact=0;
                    [branch] if(wwOptions.y>0) {
                        int2 ij=int2(floor((q-wwGrid.xy)/wwGrid.z));
                        impact=ImpactAt(ij);
                        crestImpact[localPacket]=impact;
                    }
                    float recruited=smoothstep(.08,.72,exposed);
                    float weight=WhiteExtent(uv);
                    breaking.x=lerp(breaking.x,max(breaking.x*.40,recruited*.96),weight);
                    float2 drift=lerp(breaking.yz,WhiteForward(),weight*recruited*.85);
                    breaking.yz=dot(drift,drift)>.0001 ? normalize(drift) : WhiteForward();
                    breaking.w=max(breaking.w,weight*recruited*2.4);
                    breaking.x=max(breaking.x,smoothstep(.05,.76,impact)*weight);
                }
                if(breaking.x>.01) {
                    IslandWaterSample shore=SampleNearestIslandWater(q);
                    float surf=shore.active*smoothstep(.45,1.3,shore.waterDepth)*(1-smoothstep(2.0,6.0,shore.waterDepth));
                    breaking.x=saturate(breaking.x*(1+surf*.85));
                    breaking.w*=1+surf*.55;
                }
                float active=saturate((breaking.x-crestTuning.y)/max(1-crestTuning.y,0.01));
                float chance=1-exp(-.125*crestStep.z*active);
                // Reuse the same random value: the first gate is only a cheap
                // upper bound, not a second probability that squares the rate.
                if(active>0&&random<chance)
                {
                    crestPacket[localPacket]=float4(q,breaking.x,breaking.w);
                    crestDirection[localPacket]=breaking.yz;CrestCount(4);
                }
            }
        }
    }
    GroupMemoryBarrierWithGroupSync();
    if(index>=CREST_PARTICLE_COUNT)return;
    CrestSprayParticle p=crestParticleInput[index];
    bool mist=p.appearance.y>1.5;
    bool enabled=mist?crestOptions.y>0.5:crestOptions.x>0.5;
    if(crestStep.w<0.5&&enabled&&p.velocityLife.w>0&&
        crestStep.x>=p.birth.w&&crestStep.x-p.birth.w<p.velocityLife.w)
    {crestParticleOutput[index]=p;CrestCount(0);if(mist)CrestCount(2);else if(p.appearance.y>0.5)CrestCount(7);return;}
    p=(CrestSprayParticle)0;
    mist=member>=2;
    enabled=mist?crestOptions.y>0.5:crestOptions.x>0.5;
    float4 emitter=crestPacket[localPacket];
    if(!enabled||emitter.z<=0){crestParticleOutput[index]=p;if(!enabled)CrestCount(6);return;}
    uint salt=crestSource[localPacket]+member*0x85ebca6bu;
    float seed=CrestChance(salt+1021u);
    if(mist && crestAir.w>0) {
        // A weak lip can throw drops without producing a plume of fine spray.
        // Thin the two mist members independently, keeping the parent jet intact.
        float entrained=smoothstep(.16,.79,emitter.z)*(member==2?.91:.53);
        float roll=CrestChance(salt+3209u);
        if(roll>lerp(1.0,entrained,crestAir.w)){crestParticleOutput[index]=p;return;}
    }
    float2 direction=crestDirection[localPacket];
    float2 tangent=float2(-direction.y,direction.x);
    float contact=smoothstep(.075,.73,crestImpact[localPacket]);
    float2 q=emitter.xy+tangent*(seed-0.5)*lerp(1.1,.47,contact);
    IslandWaterSample wet=SampleNearestIslandWater(q);
    if(wet.active>0.5&&wet.waterDepth<0.45){crestParticleOutput[index]=p;return;}
    VSOut surface=ShowcaseWaterVertex(CrestLocalForDomain(q));
    float3 birth=surface.worldPosition+float3(0,0.065,0);
    if(WaterInteriorClipDistance(birth)<0)
    {crestParticleOutput[index]=p;CrestCount(5);return;}
    float2 wind=normalize(oceanFlowParams.zw+float2(0.001,0));
    float wind01=saturate(waterLightingParams.x);
    float windSpeed=(mist?lerp(1.0,8.5,wind01):8.5*wind01)*crestTuning.x;
    float2 velocity=direction*emitter.w*(mist?0.55:1.35)+wind*windSpeed*(mist?0.85:0.26)+
        tangent*(seed-0.5)*(mist?1.2:2.0);
    // Only newly born particles consume the composite-source forward control.
    // Wind drift and the accepted low-wind ballistic arc keep their own rules.
    [branch] if(crestBreaker.x>0.5)
        velocity=direction*emitter.w*(mist?0.55:1.35)*saturate(crestBreaker.w)+
            wind*windSpeed*(mist?0.85:0.26)+tangent*(seed-0.5)*(mist?1.2:2.0);
    float up=mist?2.0+seed*1.3:(member==0?4.2+seed*2.2:5.0+seed*3.5);
    float lifetime=(mist?1.7+seed*1.1:0.85+seed*0.5)*crestOptions.w;
    if(!mist)
    {
        // Weak wind does not launch the old tall vertical fountain. Keep real
        // breaker outflow, and match the short ballistic arc at birth. Strong
        // wind retains the original launch/lifetime endpoint; live wind never
        // reshapes a particle already in flight.
        float windLift=smoothstep(0.32,0.78,wind01);
        float lowUp=(member==0?0.90+seed*0.80:1.25+seed*1.00)*lerp(0.65,1.0,sqrt(emitter.z));
        up=lerp(lowUp,up,windLift);
        float shortLife=clamp(2.0*up*.68/SeaGravity+0.10,0.28,0.85+seed*0.5);
        lifetime=lerp(shortLife,0.85+seed*0.5,windLift)*crestOptions.w;
    }
    float width=mist?0.65+seed*0.6:(member==0?0.25+seed*0.2:0.085+seed*0.10);
    if(crestAir.w>0) {
        // The lip inherits the moving breaker. Wind entrains the torn spray
        // after release; fine mist takes up the wind sooner than heavy drops.
        float release=sqrt(saturate(emitter.z));
        float2 lip=direction*emitter.w*(mist?.55:1.35)*
            (crestBreaker.x>.5?saturate(crestBreaker.w):1.0)+tangent*(seed-.5)*1.25;
        velocity=lerp(velocity,lip,crestAir.w);
        p.airSlip=(crestAir.xy*crestAir.z*crestTuning.x-velocity)*crestAir.w;
        up*=lerp(1.0,(mist?.30:.64)+.24*release,crestAir.w);
        if(mist) lifetime*=lerp(1.0,.64+.16*release,crestAir.w);
        if(!mist) lifetime=lerp(lifetime,min(lifetime,(2.0*up*.68/SeaGravity+.12)*crestOptions.w),crestAir.w);
    }
    // Coherent packet-scale eddies and size-dependent acceleration.
    // Store the wind response once, so turning the camera cannot steer
    // a clump that has already torn free of the crest.
    [branch] if(crestSea.x>0) {
        float plume=crestSea.x;
        float eddy=FoamNoise2D(q*.27+float2(.09,-.042)*crestStep.x)-.5;
        float kick=eddy*2.5+(seed-.5);
        float sprayMix=member==2 ? .77 : 1;
        float2 change=plume*(tangent*kick*(mist?1.45:1.23)-velocity*(mist?.28:.10));
        velocity+=change;
        p.airSlip-=change;
        if(mist) {
            p.airSlip*=lerp(1.0,(.52+.33*seed)*sprayMix,plume);
            p.airSlip+=tangent*(eddy*2.8+.56-seed)*plume;
            up*=lerp(1.0,.58+.73*seed+.35*eddy,plume);
            lifetime*=lerp(1.0,.54+.33*seed+.11*eddy,plume);
            width*=lerp(1.0,.80+.39*seed,plume);
        } else {
            up*=lerp(1.0,.66+.34*seed+.12*eddy,plume);
            lifetime=min(lifetime,(2*up*.68/SeaGravity+.14)*crestOptions.w);
        }
    }
    // A falling sheet ejects a low fan in both directions along the
    // impact line. It is shorter and heavier than blown-off spindrift.
    if(contact>0) {
        float2 fan=direction*(.90+seed)+tangent*((seed-.5)*(mist?3.5:6.0));
        float2 change=contact*(fan-velocity);
        velocity+=change;
        p.airSlip-=change*crestAir.w;
        up=lerp(up,mist?.74+seed*.81:1.52+seed*2.03,contact);
        lifetime=lerp(lifetime,(mist?.73+seed*.63:2*up*.68/SeaGravity+.06)*crestOptions.w,contact);
        width*=lerp(1.0,mist?.74:.83,contact);
    }
    // Match the authored apex while making descent obey the world clock.
    // Fine mist has its own drag-limited settling profile.
    if(!mist) {
        up*=.68;
        lifetime=min(1.32*lifetime,(2*up/SeaGravity+.08)*crestOptions.w);
    }
    p.birth=float4(birth,crestStep.x);
    p.velocityLife=float4(velocity.x,up,velocity.y,lifetime);
    p.appearance=float4(width*crestOptions.z,mist?2:(member==0?1:0),sqrt(emitter.z),seed);
    crestParticleOutput[index]=p;CrestCount(0);CrestCount(1);if(mist)CrestCount(2);else if(member==0)CrestCount(7);
}

)CREST";

// Keep each embedded literal below MSVC's per-literal length limit. Runtime
// and offline cooking concatenate these exact two parts in the same order.
inline constexpr const char* kCrestSprayGpuShader=R"CREST(
struct CrestSprayOut
{
    float4 position:SV_POSITION;
    float2 uv:TEXCOORD0;
    float4 attributes:TEXCOORD1; // alpha, particle kind, seed, eye distance
    float viewDepth:TEXCOORD2;
    float2 sea:TEXCOORD4;
    float4 shapeInfo:TEXCOORD3; // life, segment-local V, tear phase, profile
};

CrestSprayOut VSCrestSpray(uint vertex:SV_VertexID,uint instance:SV_InstanceID)
{
    CrestSprayOut output=(CrestSprayOut)0;
    CrestSprayParticle p=crestParticleInput[instance];
    float age=crestStep.x-p.birth.w;
    bool mist=p.appearance.y>1.5;
    bool enabled=mist?crestOptions.y>0.5:crestOptions.x>0.5;
    uint bead=vertex/6;
    if(!enabled||p.velocityLife.w<=0||age<0||age>=p.velocityLife.w||(mist&&bead>=5&&(bead>=7||crestAir.w<=0))) {
        output.position=float4(2,2,2,1);return output;
    }
    // Two soft fragments follow the fine spray at different heights.
    // The pool already allocates eight quads; only use these in rough water.
    bool veil=mist&&bead>=5;
    float life=age/p.velocityLife.w;
    uint key=asuint(p.appearance.w) ^ (instance*0x9e3779b9u+bead*0x85ebca6bu);
    key^=key>>16;key*=0x7feb352du;key^=key>>15;key*=0x846ca68bu;key^=key>>16;
    float3 r=float3(key&1023u,(key>>10)&1023u,(key>>20)&1023u)/1023.0;
    // Every bead has its own departure velocity and fixed world-space birth.
    float3 velocity=p.velocityLife.xyz+(r-.5)*(mist?1.0:1.65)*sqrt(p.appearance.z);
    float3 position=p.birth.xyz+velocity*age;
    if(any(p.airSlip!=0)) {
        float drag=(mist?2.0:(p.appearance.y>.5?.24:.70))*lerp(1.25,.75,r.z);
        float windShare=1-exp(-drag*age);
        position.xz+=p.airSlip*(age-windShare/drag);
        velocity.xz+=p.airSlip*windShare;
    }
    // Keep the mist close to its parent as the lip bursts, then let
    // individual wisps fan out. All random offsets belong to the birth.
    float billow=smoothstep(.04,.74,life);
    position+=float3(r.x-.5,0,r.z-.5)*p.appearance.x*(mist?(.46+.47*billow):.76);
    if(mist) {
        // Keep a dense leading curl and separate the sheared, slower haze.
        float lift=velocity.y*(veil?.72:1.0+.28*crestAir.w);
        float veilSlope=0;
        if(veil) {
            float rise=p.appearance.x*(.22+.46*r.z);
            float t=saturate(life*1.55);
            position.y+=rise*t*t*(3-2*t);
            veilSlope=rise*6*t*(1-t)*1.55/p.velocityLife.w;
        }
        float dragY=1.45+.85*r.z;
        float response=exp(-dragY*age);
        position.y+=(lift+.85/dragY)*((1-response)/dragY)-(.85/dragY+velocity.y)*age+.425*age*age;
        velocity.y=(lift+.85/dragY)*response-.85/dragY+.85*age+veilSlope;
    }
    position.y-=.5*(mist?.85:SeaGravity)*age*age;
    float width=p.appearance.x*(mist?(.23+.25*r.z)*(1+billow*.91):
        (.042+.138*r.z*r.z)*(p.appearance.y>.5?1:1.65));
    if(veil)width=p.appearance.x*(.31+.18*r.x)*(.56+1.62*billow);
    float4 camera=mul(float4(WorldCurvatureRenderPoint(position),1),view);
    // A parcel carries a finite mass of liquid. At distance the small,
    // bright fragments disappear first and only diffuse mist resolves.
    // Follow the moving camera with a continuous optical range, never
    // a world-space particle kill or a change to the emission schedule.
    float pathLength=length(position-cameraPositionTime.xyz);
    float hazeRange=smoothstep(7,32,pathLength);
    float rainWash=saturate(.28+.72*waterLightingParams.z);
    float thin=crestSea.y*hazeRange*rainWash;
    float spread=mist ? 1+thin*(.38+.27*billow) : 1;
    width*=spread;
    // At water level, a single clump can otherwise occupy most of the
    // screen. Resolve the clump as a thinner, short streak when very near.
    // Fade it before it intersects the near plane. Distant spray is unchanged.
    float nearAir=crestTuning.z*(1-smoothstep(4,14,camera.z));
    float nearLimit=max(camera.z,.01)*(mist?lerp(.040,.064,r.z):lerp(.0021,.0058,r.y));
    width=lerp(width,min(width,nearLimit),nearAir);
    // Resolve a near liquid parcel as a small group of drops, not one
    // opaque ellipse the size of the parcel. The footprint stays angular
    // through changes in focal length. Misfocused drops lose contrast.
    float wetFan=saturate(crestSea.y+.35*crestAir.w);
    if(!mist) {
        float angular=lerp(.00063,.00215,r.y*r.y*r.y);
        float radius=max(.001,camera.z*angular/max(.66,abs(projection[1][1])));
        width=lerp(width,min(width*.71,radius),wetFan);
    }
    // Keep distant subpixel spray stable as coverage changes.
    float footprint=max(width,max(camera.z,0)*.00055);
    float coverage=saturate(width*width/(footprint*footprint));
    float2 corners[6]={float2(-1,-1),float2(-1,1),float2(1,1),float2(-1,-1),float2(1,1),float2(1,-1)};
    float2 corner=corners[vertex%6];
    float2 tangent=mul(float4(velocity-float3(0,(mist?.85:SeaGravity)*age,0),0),view).xy;
    float projectedSpeed=length(tangent);
    tangent=projectedSpeed>.0001?tangent/projectedSpeed:float2(0,1);
    // Shape in projected velocity space. End-on plumes must not turn
    // into upright streaks; distant particles integrate to a soft footprint.
    float advect=smoothstep(.2,3.8,projectedSpeed)*(.4+.6*crestAir.w);
    float airborneMist=mist?advect*(.38+.62*billow):0;
    float shutter=min(projectedSpeed*.004/max(footprint,.0005),1.15);
    // A wisp billows as it slows. Let individual plumes fan out around
    // the wind direction, with a fixed angle per birth and no frame noise.
    // Resolved spray separates across the wind. Curl each fragment with
    // its own birth seed and age, keeping the centre on its analytic path.
    float resolved=mist?1-smoothstep(16,54,camera.z):0;
    float tumble=(r.x-.5)*(.33+.68*billow)+(r.z-.5)*(.48-.57*life);
    float shear=airborneMist*(r.y-.5)*.58+resolved*tumble;
    tangent=(tangent+float2(-tangent.y,tangent.x)*shear)*rsqrt(1+shear*shear);
    float along=mist?1.08+airborneMist*(.72+.53*r.z):1+.18*r.x+shutter;
    if(!mist)along+=nearAir*smoothstep(.35,2.5,projectedSpeed)*(.29+.62*r.y);
    float across=mist?lerp(.83,.59+.11*r.x,airborneMist):rsqrt(along);
    // A close plume should read as a rolling clump with a soft edge,
    // even when several consecutive births share a high projected speed.
    along=lerp(along,1.01+airborneMist*(.16+.37*r.x),resolved);
    across=lerp(across,.80+.14*r.z,resolved);
    // Far billows integrate to an irregular broad mass. Keep just a
    // few wisps elongated. Avoid a row of parallel streaks on the horizon.
    float gale=mist?crestSea.x:0;
    float yaw=gale*((r.z-.5)*1.16+(.66-life)*(r.x-.5)*1.12);
    tangent=(tangent+float2(-tangent.y,tangent.x)*yaw)*rsqrt(1+yaw*yaw);
    along=lerp(along,1.01+airborneMist*(.08+.42*r.x),gale);
    across=lerp(across,.89+.24*r.y,gale);
    // Velocity projected into the view plane tends to zero when we
    // look along the wind. In that case keep a loose, short spray fan.
    // Never stretch an end-on plume into an upright white dash.
    float2 crossWind=mul(float4(crestAir.x,0,crestAir.y,0),view).xy;
    float reach=saturate(length(crossWind));
    float2 windT=crossWind/max(reach,.001);
    float windMix=crestSea.y*(mist?1:0);
    // Even the young aerosol starts in the lee of the wave, whereas
    // the liquid jet retains its inertia. Give every clump a common
    // entrainment factor from material space, not screen-space noise.
    float loose=smoothstep(.015,.48,life);
    float flow=windMix*loose*smoothstep(.13,.76,reach);
    float trail=smoothstep(.08,.96,life);
    // Use a wind-aligned fan beyond the resolving distance of drops.
    // The parent direction is preserved for the dense launch plume.
    // Stretch along the projected wind with a positive determinant.
    // Adding wind directly to the tangent could flip it by 180 degrees
    // on a crest moving towards the wind.
    float2 projectedT=tangent+windT*dot(tangent,windT)*flow*(.9+.78*r.z+.61*hazeRange);
    float2 acrossWind=float2(-windT.y,windT.x);
    camera.xy+=width*flow*billow*(windT*(r.y-.5)*1.65+acrossWind*(r.x-.5)*.71);
    tangent=projectedT*rsqrt(max(.0001,dot(projectedT,projectedT)));
    float aspect=1+flow*(.46+.59*r.y);
    along*=aspect;
    across*=lerp(1,.82+.32*r.x,windMix)*rsqrt(aspect);
    camera.xy+=mul(float4(crestAir.y,0,-crestAir.x,0),view).xy*((r.z-.5)*windMix*width*.8*trail);
    output.sea=float2(gale,windMix);
    camera.xy+=(float2(tangent.y,-tangent.x)*corner.x*across+tangent*corner.y*along)*footprint;
    output.position=mul(camera,projection);output.viewDepth=camera.z;output.uv=corner*.5+.5;
    float fade=smoothstep(0,.035,life)*(1-smoothstep(.45,1,life));
    fade*=mist?(1-.55*billow)*(1-.36*airborneMist):rsqrt(along);
    fade*=lerp(1,mist?(.98-.34*trail):(.91*smoothstep(.45,3.35,camera.z)),wetFan);
    fade*=lerp(1,smoothstep(.52,2.24,camera.z),nearAir);
    fade*=lerp(1.0,lerp(.94,.61,billow)*(.70+.42*r.x),gale);
    float distant=smoothstep(20,85,camera.z);
    fade*=lerp(1,(.83+.27*r.y)*(1-.36*distant)*rsqrt(aspect),windMix);
    float transport=exp2(-max(0,pathLength-7)*(.021+.033*rainWash));
    [branch] if(windMix>.001) {
        float2 uv=p.birth.xz*.37-crestAir.xy*(p.birth.w*.58);
        float gap=FoamNoise2D(uv);
        float mass=smoothstep(.22,.75,gap+.15*p.appearance.z);
        float sheared=lerp(.15,1.14,mass)*(.67+.57*loose);
        fade*=lerp(1,sheared,windMix);
    }
    fade*=lerp(1,transport*(mist?1/(spread*spread):1-.59*hazeRange),thin);
    // Airborne liquid now includes a depth-integrated cloud of fine spray.
    // The standalone wisps account only for turbulence below the grid size.
    if(mist)fade*=1-.59*crestSea.z;
    if(veil)fade*=crestAir.w*smoothstep(.02,.36,life)*(.24+.24*billow);
    output.attributes=float4(fade*coverage*p.appearance.z*(mist?.46:.78)*crestTuning.w,
        veil?3:p.appearance.y,r.y,length(position-cameraPositionTime.xyz));
    output.shapeInfo=float4(life,r.x,r.z,width);
    // Reject only fragments guaranteed to hit the existing .002 clip.
    // Bounds include the strongest breakup (1.45 * 1.49), tail (.23),
    // veil (.64 + .55 * .5) and the common distance falloff.
    float upper=mist?(veil?.94:2.71):1.02;
    float fog=1-exp(-pathLength*(.002+max(volumeFogParams.x,0)*.012));
    if(output.attributes.x*upper*(1-.78*fog)<.00196)
        output.position=float4(2,2,2,1);
    return output;
}
[earlydepthstencil]
float4 PSCrestSpray(CrestSprayOut input):SV_TARGET0
{
    float2 p=input.uv*2-1;
    float shape=saturate(1-dot(p,p));
    bool mist=input.attributes.y>1.5;
    float rim=clamp(fwidth(shape),.10,.76);
    float envelope=smoothstep(0,rim,shape)*(.62+.38*shape);
    float breakup=.88+.12*input.shapeInfo.z;
    float2 footprintUV=fwidth(input.uv);
    [branch] if(shape<=0){discard;return 0;}
    [branch] if(mist) {
        float life=input.shapeInfo.x;
        float2 local=input.uv+float2(17.1,39.4)*input.attributes.z;
        float warp=FoamNoise2D(local*float2(2.6,3.7)+life*.36)-.5;
        float t=saturate(input.uv.y);
        float x=p.x+warp*.83*(1-p.x*p.x);
        float resolve=1-smoothstep(.038,.19,max(footprintUV.x,footprintUV.y));
        [branch] if(input.attributes.y>2.5) {
            envelope=shape*shape*exp2(-2.4*x*x-1.7*p.y*p.y);
            breakup=.64+.55*warp*resolve;
        } else {
        float skirt=lerp(1.05,.53,t);
        // A tapered core feeds a ragged, wider trailing edge. Restrict
        // erosion to resolved wisps to keep subpixel coverage stable.
        float profile=exp2(-3.6*x*x/(skirt*skirt)-2.45*p.y*p.y);
        float strand=FoamNoise2D(local*float2(10.2,4.6)+float2(warp*1.3,life*.75));
        envelope=profile*smoothstep(.0,.33,shape);
        breakup=lerp(.76,.17+1.28*smoothstep(.19,.81,strand+.44*warp),resolve);
        [branch] if(resolve>.01 && (input.sea.y!=1 || input.sea.x<=.001)) {
            float2 eddy=local.yx*float2(13.3,18.1)+float2(life,-life*.53)+strand*1.24;
            float pockets=FoamNoise2D(eddy);
            float erode=smoothstep(.18,.76,pockets+.28*(strand-.5));
            float strength=resolve*(1-smoothstep(16,54,input.attributes.w));
            float roll=exp2(-1.86*x*x-2.7*p.y*p.y)*smoothstep(.0,.53,shape);
            envelope=lerp(envelope,roll,strength);
            breakup*=lerp(1,.32+1.17*erode,strength);
        }
        [branch] if(input.sea.x>.001 && input.attributes.y<2.5) {
            float radius=dot(p,p);
            float roll=exp2(-2.45*radius)*smoothstep(0,.51,shape);
            float fray=smoothstep(.18,.82,strand+.41*warp+.15*(1-life));
            envelope=lerp(envelope,roll,input.sea.x*.86);
            breakup=lerp(breakup,lerp(.73,.17+fray*1.20,resolve),input.sea.x*.51);
            // A wedge of aerated water relaxes into wind-sheared filaments.
            // Use the parcel seed and its own age so noise never sticks to the view.
            float tail=saturate(.5+.5*p.y);
            float flank=x+(strand-.5)*.29*(1-p.x*p.x);
            float jet=.87-.38*tail+.31*life;
            float tapered=exp2(-3.72*flank*flank/(jet*jet)-2.3*p.y*p.y);
            float shred=FoamNoise2D(local*float2(19.1,7.4)+float2(warp*1.3,life+strand*.57));
            float density=.52*strand+.49*shred+.31*warp;
            float wisp=lerp(.67,.06+1.45*smoothstep(.22,.78,density),resolve);
            float tailHaze=smoothstep(.17,.83,life)*.23*shape*shape;
            float lightMist=(tapered*smoothstep(.0,.31,shape)+tailHaze);
            envelope=lerp(envelope,lightMist,input.sea.y);
            breakup=lerp(breakup,wisp,input.sea.y);
        }
        }
    }
    if(!mist) {
        // The cross-section is optically thin at its boundary. A short
        // integrated shutter core has no high-contrast hard perimeter.
        float response=exp2(-3.55*p.x*p.x-1.90*p.y*p.y);
        float resolved=1-smoothstep(.11,.58,max(footprintUV.x,footprintUV.y));
        envelope=lerp(envelope,shape*response,.82*resolved);
    }
    float alpha=saturate(input.attributes.x*envelope*breakup);
    uint width,height;depthTexture.GetDimensions(width,height);
    float2 uv=input.position.xy/float2(width,height);
    float sceneDepth=ViewDepthFromHardwareDepth(depthTexture.Load(int3(input.position.xy,0)).r,uv);
    alpha*=saturate((sceneDepth-input.viewDepth)/max(.012,input.shapeInfo.w*(mist?.75:.55)));
    float fog=1-exp(-input.attributes.w*(0.002+max(volumeFogParams.x,0)*0.012));
    float3 color=saturate(float3(0.36,0.42,0.46)+skyColor.rgb*0.42+
        sunColorIntensity.rgb*sunColorIntensity.a*0.28);
    if((NaturalCrestOptions()&64u)==0)color=NaturalCrestWhitewaterColor();
    if(!mist)
    {
        float roundness=sqrt(shape);
        float sparkle=exp(-dot(p-float2(-.28,.34),p-float2(-.28,.34))*16);
        color=color*lerp(float3(.51,.66,.72),float3(1,1,1),1-roundness*.62)
            +sunColorIntensity.rgb*sunColorIntensity.a*sparkle*.24;
    }
    [branch] if(waterProfileParams.x==7.0f && waterLookAccents.z>0)
    {
        float inkLight=dot(color,float3(.2126f,.7152f,.0722f));
        float3 pigment=lerp(waterStylePalette[1].rgb,waterStylePalette[3].rgb,.12f);
        color=lerp(color,inkLight*(.15f+pigment),saturate(waterLookAccents.z));
    }
    if(mist && input.sea.y>.001) {
        float light=saturate(.55+.38*p.y+.29*(breakup-.6));
        float day=smoothstep(-.15,.33,sunDirection.y);
        color*=lerp(1,(.64+.47*light)*(.80+.24*day),input.sea.y);
    }
    color=lerp(color,fogColor.rgb,fog);
    alpha*=1-fog*0.78;
    clip(alpha-0.002);
    return float4(color,alpha);
}
)CREST";
