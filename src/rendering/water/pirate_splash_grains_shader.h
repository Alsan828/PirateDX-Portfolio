#pragma once

namespace SplashGrains
{
inline constexpr int CannonPlume = 576, BodyPlume = 577;
inline constexpr int LocalCannonPlume = 578, LocalBodyPlume = 579;
}

// Each instance is one simulated contact or airborne parcel. A vertex group
// of six draws one independently placed grain inside that parcel.
inline constexpr const char* kSplashGrainShader = R"SPRAY(
struct Parcel {
    float4 centre;     // xyz world centre, w life
    float4 axisX;      // world half-axis, w seed
    float4 axisY;      // world half-axis, w family (fan, jet, drop, mist)
    float4 axisZ;      // world half-axis, w opacity
    float4 motion;     // time since emission, strength, stationary source, size
    float4 sampling;   // continuous screen-space population and area correction
};
cbuffer SplashSources : register(b11) { Parcel parcels[64]; };
cbuffer SplashView : register(b12) {
    matrix view, projection;
    float4 lightDir, directLight, ambientLight, fogColour, fogRange, windAndPixel;
};
Texture2D<float> seaAndSolidDepth : register(t2);
uint MixBits(uint x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16);
}
float Rand(uint seed) { return (MixBits(seed) >> 8) * (1.0 / 16777216.0); }
float3 Jitter(uint s) { return float3(Rand(s), Rand(s+41), Rand(s+73))*2-1; }
struct Grain {
    float4 pos : SV_POSITION;
    float2 uv : TEXCOORD0;
    nointerpolation float4 optical : TEXCOORD1; // opacity, mist, seed, contact width
    nointerpolation float3 light : TEXCOORD2;
    nointerpolation float depth : TEXCOORD3;
};
Grain VSSplashGrains(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
    Parcel p=parcels[instance];
    uint i=vertex/6u, seed=asuint(p.axisX.w), grain=MixBits(i+seed);
    if(float(i)>=p.sampling.x) {
        Grain clipped=(Grain)0;clipped.pos=float4(2,2,2,1);return clipped;
    }
    // Shared launch directions couple nearby drops into breaking fingers.
    uint family=(uint)p.axisY.w, group=MixBits(seed + i%13u);
    float3 cluster=Jitter(group), scatter=Jitter(grain);
    float size=p.motion.w, life=saturate(p.centre.w);
    float age=min(p.motion.x,1.7), phase=life;
    float presence=saturate(p.sampling.x-i);
    if(p.motion.z>0.5) {
        float clock=p.motion.x*(1.7+Rand(grain+9)*1.8)+Rand(grain+19);
        phase=frac(clock); age=phase*.39;
        scatter=Jitter(grain+MixBits((uint)floor(clock)));
        presence*=smoothstep(0,.11,phase)*(1-smoothstep(.68,1,phase));
    }
    bool impact=family==4u;
    bool mist=family==3u || (family!=2u && i%19u==0u);
    bool froth=!mist && (family==2u ? i%7u==1u : i%6u==1u);
    bool fringe=!mist && !froth && i%5u==0u;
    float rim=Rand(grain+37);
    float3 q=cluster*.60+scatter*.40;
    float3 offset;
    float aeratedEdge=.32+.48*phase;
    if(family==0u) {
        // Stratify along the whole lip. Neighbours share a crest height but
        // break away at different stages, leaving narrow openings in the spray.
        float lane=frac(float(i)*.61803399+Rand(seed));
        float across=lane*2-1;
        float cell=lane*8;
        uint left=seed+uint(cell);
        float blend=frac(cell);
        float crest=lerp(Rand(left),Rand(left+1u),blend*blend*(3-2*blend));
        float rise=(.15+.85*Rand(grain+83))*(.37+.75*crest);
        float edgeTaper=1-.27*across*across;
        rise=saturate(rise*edgeTaper);
        aeratedEdge=saturate(.24+1.15*rise+.18*phase);
        // At a continuously fed bow the root stays wet while the lip rolls
        // outwards and falls. Detached parcels already follow their CPU arc.
        float roll=p.motion.z*smoothstep(.08,.85,phase);
        float curl=rise*roll;
        offset=p.axisX.xyz*across*(.71+.55*rise)+p.axisY.xyz*(rise*2-1)
            +p.axisZ.xyz*((rise-.44)*1.4+scatter.z*(.21+.22*rise)+.85*curl)
            -p.axisY.xyz*(.74*curl*roll);
    } else {
        offset=p.axisX.xyz*q.x+p.axisY.xyz*q.y+p.axisZ.xyz*q.z;
    }
    // Relative motion adds small-scale dispersion to the parent trajectory.
    // Wind entrains suspended spray much faster than heavy drops.
    float spread=(family==2u ? .24 : 1)*size;
    float3 drift=(cluster*.36+scatter*.64)*spread*(.13+phase*.75);
    drift.y+=spread*(scatter.y*phase*.30-phase*phase*.34);
    float drag=mist ? .80 : .055;
    drift.xz+=windAndPixel.xy*drag*age*age*min(size,1.5);
    float3 pos=p.centre.xyz+offset+drift;
    float3 tangent=p.axisY.xyz+drift;
    float exposure=0;
    if(impact) {
        // Neighbouring droplets share a launch direction and time, then
        // separate under gravity. Each finger crests at its own height.
        uint cone=MixBits(seed+i%29u);
        float a=(i%29u+Rand(cone)*.85)*.2166616;
        float angle=p.sampling.z>.5 ? (Rand(cone)-.5)*2.3 : a;
        float apex=sqrt(2*max(p.axisY.y,.01)/9.81);
        float t=p.motion.x/apex-(.015+.33*Rand(cone)+.21*Rand(grain+7));
        float lift=.40+.58*Rand(cone+36)+.17*scatter.y;
        float reach=.40+.66*Rand(cone+71);
        if(fringe) { lift*=1.12+.19*rim; reach*=1.16+.36*rim; }
        float travel=max(t,0)*reach;
        float2 direction=float2(sin(angle),cos(angle));
        float2 lateral=(.12+travel)*direction+float2(scatter.x,scatter.z)*(.03+.19*travel);
        if(p.sampling.z>.5)lateral.x+=cluster.x*(.38+.79*travel);
        else lateral.y+=.21*travel;
        float h=t*(2*lift-t);
        aeratedEdge=saturate(.22+1.1*h+.13*t);
        if(mist) {
            lateral+=float2(scatter.x,scatter.z)*.15*t;
            h=t*(1.25*lift-.58*t);
        }
        pos=p.centre.xyz+p.axisX.xyz*lateral.x+p.axisZ.xyz*lateral.y+p.axisY.xyz*h;
        if(mist)pos.xz+=windAndPixel.xy*(.14*age*age);
        // Derivative of the same trajectory that locates the grain. A drop
        // seen end-on, or near the top of its arc, leaves a shorter streak.
        float2 lateralRate=(direction+float2(scatter.x,scatter.z)*.19)*reach;
        if(p.sampling.z>.5)lateralRate.x+=cluster.x*.79*reach;
        else lateralRate.y+=.21*reach;
        if(mist)lateralRate+=float2(scatter.x,scatter.z)*.15;
        tangent=(p.axisX.xyz*lateralRate.x+p.axisZ.xyz*lateralRate.y+
                 p.axisY.xyz*(mist ? 1.25*lift-1.16*t : 2*lift-2*t))/apex;
        if(mist && p.motion.x<1.7)tangent.xz+=windAndPixel.xy*(.28*age);
        exposure=(!mist && !froth) ? 1.0/180.0 : 0;
        presence*=smoothstep(0,.075,t)*smoothstep(-.02,.09,h)*(1-smoothstep(.72,1,life));
        if(froth)presence*=lerp(.90,.32,saturate(h))*(.40+.60*Rand(cone+93));
        phase=saturate(t*.5);
    }
    if(windAndPixel.w>0 && family!=4u) {
        // Keep the attached root on the hull. Wind strips the high rim and
        // resolves different flight paths inside a single simulated parcel.
        float loose=family==0u?smoothstep(.34,.95,aeratedEdge):1.0;
        float entrainment=windAndPixel.w*loose*(mist?1.0:(fringe?.43:.08));
        float flight=min(age,.85);
        float2 driftVelocity=windAndPixel.xy*entrainment*(1.5+1.7*rim);
        pos.xz+=driftVelocity*flight*flight;
        tangent.xz+=driftVelocity*2*flight;
    }
    float4 camera=mul(float4(pos,1),view);
    float radius=family==2u ? min(size*.055,.012)*lerp(.36,1.65,rim*rim) :
        min(size*.020,.026)*lerp(.25,1.45,rim*rim);
    if(froth)radius=min(size*(impact?.041:.071),impact?.118:.064)*lerp(.40,1.24,rim);
    if(family==0u && froth)radius*=.76+.17*rim;
    if(mist)radius=min(size*(impact?.095:.12),impact?.34:.17)*lerp(.48,1.20,rim);
    radius=max(radius,.0006)*p.sampling.y;
    float drawRadius=max(radius,max(camera.z,.001)*windAndPixel.z*.85);
    float coverage=saturate(radius*radius/(drawRadius*drawRadius));
    float2 corner=float2((vertex%6u==1u || vertex%6u==2u || vertex%6u==4u)?1:-1,
        (vertex%6u==2u || vertex%6u==4u || vertex%6u==5u)?1:-1);
    float2 projectedVelocity=mul(float4(tangent,0),view).xy;
    float projectedSpeed=length(projectedVelocity);
    float2 axis=projectedSpeed>.001 ? projectedVelocity/projectedSpeed : float2(0,1);
    float stretch=mist ? 1.30 : lerp(1.02,froth?1.60:2.55,(1-phase)*rim);
    if(exposure>0)stretch=1+min(2.25,projectedSpeed*exposure/(2*drawRadius));
    float2 side=float2(axis.y,-axis.x);
    camera.xy+=(side*corner.x+axis*corner.y*stretch)*drawRadius;
    Grain o;
    o.pos=mul(camera,projection); o.depth=camera.z; o.uv=corner;
    // The pixel normal is in the rotating grain's frame; keep highlights
    // facing the same world-space light as a droplet turns through its arc.
    float3 cameraLight=mul(float4(lightDir.xyz,0),view).xyz;
    o.light=float3(dot(cameraLight.xy,side),dot(cameraLight.xy,axis),cameraLight.z);
    o.optical=float4(p.axisZ.w*presence*coverage*saturate(.38+p.motion.y*.58),
        mist ? 2 : (froth ? 1+.45*aeratedEdge : 0), Rand(grain+54),max(.004,radius*.8));
    return o;
}
float GrainNoise(float2 p) {
    int2 cell=int2(floor(p));float2 w=frac(p);w=w*w*(3-2*w);
    uint h=asuint(cell.x)*0x9e3779b9u+asuint(cell.y)*0x85ebca6bu;
    return lerp(lerp(Rand(h),Rand(h+0x9e3779b9u),w.x),
                lerp(Rand(h+0x85ebca6bu),Rand(h+0x24234424u),w.x),w.y);
}
// Choose the nearest bead in radius-normalised coordinates so each separated
// droplet gets its own curved surface and highlight. Offsets are stable for
// the whole flight and elongate in the projected direction of travel.
float2 BreakupNormal(float2 uv,float seed) {
    float3 jitter=frac(seed*float3(13.71,23.93,39.37));
    uv.x*=seed>.5 ? -1 : 1;
    float2 head=(uv-float2(.10*(jitter.x-.5),.35)) /
                float2(.28+.20*jitter.y,.31+.16*jitter.z);
    float2 mid=(uv-float2(-.27-.16*jitter.x,-.15)) /
               float2(.14+.11*jitter.z,.19+.10*jitter.y);
    float2 spray=(uv-float2(.29+.14*jitter.y,-.46-.12*jitter.x)) /
                 (.10+.10*jitter.x);
    float2 tail=(uv-float2(-.07+.15*jitter.z,-.76)) / (.065+.05*jitter.y);
    float2 bead=dot(head,head)<dot(mid,mid) ? head : mid;
    bead=dot(bead,bead)<dot(spray,spray) ? bead : spray;
    bead=dot(bead,bead)<dot(tail,tail) ? bead : tail;
    bead.x*=seed>.5 ? -1 : 1;
    return bead;
}
// Scatter resolved whitewater into separate flecks. Each centre and radius
// fit inside its cell; the row offsets break up straight lines of droplets.
float FoamFlecks(float2 uv,float seed,float coarse,float pixelFootprint) {
    float frequency=3.45+1.85*seed;
    float2 grid=uv*frequency+float2(31,57)*seed;
    grid+=float2(.62,-.38)*(coarse-.5);
    grid.x+=frac(floor(grid.y)*.618034);
    int2 cell=int2(floor(grid));
    uint hash=MixBits(asuint(cell.x)*0x9e3779b9u+asuint(cell.y)*0x85ebca6bu);
    float3 random=float3(hash&1023u,(hash>>10)&1023u,hash>>20)/float3(1023,1023,4095);
    float2 centre=.32+.36*random.xy;
    float distanceToCentre=length(frac(grid)-centre);
    float radius=.115+.20*random.z;
    float aa=clamp(.55*frequency*pixelFootprint,.018,.18);
    return 1-smoothstep(radius-aa,radius+aa,distanceToCentre);
}
float4 PSSplashGrains(Grain g) : SV_TARGET {
    float2 uv=g.uv;
    float pixelFootprint=max(length(ddx(uv)),length(ddy(uv)));
    float r2=dot(uv,uv), aa=clamp(fwidth(r2),.015,.6);
    float cover=1-smoothstep(1-aa,1+aa,r2);
    clip(cover-.001);
    float z=seaAndSolidDepth.Load(int3(g.pos.xy,0));
    float depth=projection._43/(z-projection._33);
    float contact=z>=1 ? 1 : saturate((depth-g.depth)/g.optical.w);
    float round=sqrt(saturate(1-r2));
    float3 n=float3(uv.x,uv.y,-round);
    float3 l=normalize(g.light+float3(.00001,0,0));
    float3 sun=directLight.rgb*directLight.a;
    float3 ambient=ambientLight.rgb*max(ambientLight.a,.22);
    float scatter=.38+.62*saturate(dot(n,l));
    float3 colour;
    float alpha;
    if(g.optical.y>.5) {
        bool vapour=g.optical.y>1.5;
        float2 domain=uv*2.35+float2(31.7,72.9)*g.optical.z;
        float coarse=GrainNoise(domain);
        float2 fineDomain=domain*3.15+coarse;
        float fine=lerp(GrainNoise(fineDomain),.5,saturate(length(fwidth(fineDomain))*.65));
        float density=(1-r2)*(.55+.6*coarse)+coarse*.49+fine*.30-.59;
        // Coarse foam opens into wet holes at the edges of a resolved parcel.
        // Integrate them back into its average density below pixel size.
        if(!vapour)density+=(fine-.52)*(.62+.55*r2)*(1-smoothstep(.09,.32,pixelFootprint));
        alpha=cover*saturate(density*(vapour?1.5:3.3))*(vapour?.17:.53);
        float shade=.57+.42*coarse+.19*fine;
        float resolved=1-smoothstep(.095,.26,pixelFootprint);
        if(!vapour && resolved>0) {
            float torn=saturate((g.optical.y-1)/.45);
            float flecks=FoamFlecks(uv,g.optical.z,coarse,pixelFootprint);
            float wetCore=smoothstep(.12,.68,density)*lerp(.43,.11,torn);
            float droplets=flecks*saturate(.44+.90*density)*(.55+.30*torn);
            alpha=lerp(alpha,cover*saturate(wetCore+droplets),resolved);
            shade+=resolved*(flecks-.16)*.23;
        }
        colour=(ambient*1.10+sun*(vapour?.60:.72)*(.70+.30*scatter))*shade;
    } else {
        float breakup=(1-smoothstep(.11,.38,pixelFootprint))*smoothstep(.08,.38,g.optical.z);
        // Blend radiance/coverage across the transition; blending the bead
        // coordinates themselves would slide the outer drops as the eye moves.
        float3 halfLight=normalize(l+float3(.002,0,-1));
        float rim=pow(1-round,2);
        float highlight=pow(saturate(dot(n,halfLight)),24);
        float3 sky=ambient*float3(.70,.88,1.04);
        colour=lerp(sky,ambient+sun*.48,.28+.48*rim)+sun*.88*highlight;
        alpha=.25+.25*rim+.50*highlight;
        [branch] if(breakup>0) {
            float2 bead=BreakupNormal(uv,g.optical.z);
            float beadR2=dot(bead,bead);
            float beadAA=clamp(fwidth(beadR2),.035,.85);
            float beadCover=1-smoothstep(1-beadAA,1+beadAA,beadR2);
            float beadRound=sqrt(saturate(1-beadR2));
            float beadRim=pow(1-beadRound,2);
            float glint=pow(saturate(dot(float3(bead,-beadRound),halfLight)),18);
            float beadAlpha=beadCover*(.51+.26*beadRim+.43*glint)*breakup;
            float3 beadColour=lerp(sky,ambient+sun*.68,.35+.48*beadRim)+sun*1.25*glint;
            float baseAlpha=alpha*(1-breakup);
            alpha=baseAlpha+beadAlpha;
            colour=(colour*baseAlpha+beadColour*beadAlpha)/max(alpha,.0001);
        }
        alpha*=cover;
    }
    float haze=saturate((g.depth-fogRange.x)/max(fogRange.y-fogRange.x,1))*saturate(fogRange.z);
    return float4(lerp(colour,fogColour.rgb,haze),saturate(alpha*contact*g.optical.x));
}
)SPRAY";
