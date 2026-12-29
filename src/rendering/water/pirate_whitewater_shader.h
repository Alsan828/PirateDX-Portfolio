#pragma once
// Appended to the canonical water + crest source, shared by the offline bake.
inline constexpr const char* kWhitewaterShader=R"WHITEWATER(
RWTexture2D<float4> wwOut : register(u2);
Texture2D<float4> wwLastSurface : register(t42);
// Wave-domain landing field is cleared per step, not advected as a source.
RWTexture2D<uint> wwStamp : register(u2);
struct WhiteSegment { float4 a; float4 b; float4 fallA; float4 fallB; };
AppendStructuredBuffer<WhiteSegment> wwSegments : register(u3);
StructuredBuffer<WhiteSegment> wwLips : register(t43);

// q is the material domain, BEFORE Gerstner displacement. One evaluation
// per cell; keep the signed horizontal displacement for the moving lip mesh.
[numthreads(8,8,1)]
void CSWhiteSurface(uint3 tid:SV_DispatchThreadID)
{
    float2 q=wwGrid.xy+(float2(tid.xy)+.5)*wwGrid.z;
    // Leave four full cells for the trace and all derivative taps.
    // Corners outside the circular domain cannot feed any downstream path.
    float2 delta=q-cameraPositionTime.xz;
    if(dot(delta,delta)>101*101){wwOut[tid.xy]=0;return;}
    // A derivative in time drives both the white edge and the launched
    // water. Keep reassociation from crossing a half-float rounding boundary
    // between different hardware specialisations of the same shader.
    precise float4 carrier=CrestCompositeNaturalGeometry(q,cameraPositionTime.w);
    precise float3 waves=WindSeaDisplacement(q,carrier.w)*showcaseWater.y;
    precise float4 surface=float4(carrier.xyz+waves,carrier.w);
    wwOut[tid.xy]=all(isfinite(surface))?surface:float4(0,0,0,0);
}

float4 WhiteProbe(int2 ij) { return wwSurface.Load(int3(ij,0)); }
float WhiteHeight(int2 ij) { return WhiteProbe(ij).y; }

// A signed, low-pass, directional derivative and a convexity test. The latter
// keeps troughs and zero crossings on near-flat faces out of the mesh.
float2 WhiteSection(int2 ij,float2 dir)
{
    float2 lo=float2(WhiteHeight(ij-int2(2,0)),WhiteHeight(ij-int2(0,2)));
    float2 hi=float2(WhiteHeight(ij+int2(2,0)),WhiteHeight(ij+int2(0,2)));
    float convex=(WhiteHeight(ij)-dot(hi+lo,float2(.25,.25)))*(.625/wwGrid.z);
    return float2(dot(hi-lo,dir)/4.0,convex)/wwGrid.z;
}

// Crest patches respond to pressure and the same short waves as the
// optical surface. Only frequencies supported on the half-metre grid
// participate in breaking; the higher band stays a material detail.
float WhitePatch(float2 q,float2 dir) {
    float2 side=float2(-dir.y,dir.x);
    float2 p=q-wwCurrent.xy;
    float2 belt=float2(dot(p,dir)*.121,dot(p,side)*.202);
    float bandNoise=FoamNoise2D(belt+float2(-cameraPositionTime.w*.037,0));
    float local=FoamNoise2D(.352*p+bandNoise*.48);
    float small=.5;
    [branch] if(wwMaterial.x>.0001) {
        float4 band=shortGravity.SampleLevel(seaFilmWrap,float3(q/57+.5/256,0),1.14);
        float4 m=shortGravity.SampleLevel(seaFilmWrap,float3(q/181.25+.5/256,2),.28)*wwDevelop.x;
        small=saturate(.48+band.z*2.35+band.w*5.08-.45*dot(dir,band.xy)+.46*m.z+2.62*m.w);
    }
    return saturate(.53*bandNoise+.28*local+.19*small+.115*(small-.5));
}

// One breaking criterion for the mesh, air parcels and the foam source.
// Elevation alone would put a roll on every rounded swell.
float WhiteOnset(float height,float grade,float convex,float crossSlope,float comp,float up,float group,
                 float2 q,float2 dir)
{
    float steep=smoothstep(.09,.315,grade+.72*max(convex,0)+comp*.75);
    float fold=smoothstep(.014,.132,convex+.18*comp-.092*abs(crossSlope));
    float face=smoothstep(-.14,.156,-crossSlope+.053*up);
    float crest=smoothstep(.085,.63,height+.36*max(convex,0));
    // A shorter train can spill halfway down the parent swell. Subtract
    // a symmetric local support plane, so a tilted face alone cannot make
    // white water. Prefer relief across the lip to relief along its span.
    [branch] if(wwMaterial.x>.0001) {
        float2 uv=WhiteUv(q);
        float2 a=dir*(3.70*wwGrid.w);
        float2 b=float2(-dir.y,dir.x)*(2.55*wwGrid.w);
        float4 bow=wwSurface.SampleLevel(sceneSampler,uv+a,0);
        float4 aft=wwSurface.SampleLevel(sceneSampler,uv-a,0);
        float4 port=wwSurface.SampleLevel(sceneSampler,uv+b,0);
        float4 starboard=wwSurface.SampleLevel(sceneSampler,uv-b,0);
        float relief=height-.37*(bow.y+aft.y)-.13*(port.y+starboard.y);
        float tip=smoothstep(.065,.475,relief+.19*convex+.28*comp);
        float pinch=smoothstep(.06,.35,comp+.55*convex-.13*abs(crossSlope));
        float spilling=tip*(.16+.55*pinch)*(.63+.37*smoothstep(-1.50,.45,height));
        // Short fronts pinch intermittently where two trains meet. Compare
        // their along-crest curvature against the downwind relief, then
        // follow a packet through the crest and onto its lee slope.
        float sideRise=height-.5*(port.y+starboard.y);
        float across=dot(port.xz-starboard.xz,float2(-dir.y,dir.x))/5.1;
        float shoulder=sideRise+.23*across;
        float packetGain=smoothstep(.315,.778,group+.34*shoulder+.057*up+
                            .132*comp+.12*convex-.048*abs(crossSlope));
        float drain=smoothstep(-.22,.086,shoulder+.41*convex);
        float response=lerp(.33,1.19,packetGain)*(.54+.50*drain);
        float roll=lerp(1,response,wwBreakup.x);
        float support=min(min(bow.w,aft.w),min(port.w,starboard.w));
        crest=lerp(crest,max(crest*(.22+.65*tip+.12*pinch),spilling)*roll,support*wwOptions.z*wwMaterial.x);
    }
    float variation=smoothstep(.295,.73,group+.19*comp+.082*face);
    float instability=smoothstep(.10,.27,convex+.27*comp);
    return saturate(crest*steep*fold*(.42+.58*face)*(.115+.98*variation)*
                    wwStrength.z*(1.21+.77*comp+.23*instability));
}

)WHITEWATER"
R"WHITEWATER(
// At a new crossing the equilibrium throw can change by a metre in
// one tick. Follow the roots of the directional slope across the
// material lattice. Store each outgoing edge once, with its local
// parameter and developed strength. Independent of mesh append order.
Texture2D<float4> wwLastRim : register(t59);
RWTexture2D<float4> wwNextRim : register(u1);

// A developing lip pitches forward as it gains height, so equal
// increments of pressure can nearly double the speed of the toe.
// Bound the growth in units of the longest rolled profile. For a
// given scallop and age, partial rolls grow no faster than this one.
float WhiteThrow(float p)
{
    return p*(1.+.50*smoothstep(.12,.78,p));
}
float WhiteUnroll(float d)
{
    // Monotone inverse on the full range 0..1.5. The initial estimate
    // is within .019 of the root and the derivative is at least one.
    float v=d/(1.+.5*smoothstep(.12,.78,d*.772));
    [unroll] for(uint k=0;k<2;k++) {
        float u=saturate((v-.12)/.66);
        float a=1.+.5*u*u*(3.-2.*u);
        v=saturate(v+(d-v*a)/(a+v*u*(1.-u)*(3./.66)));
    }
    return v;
}
float WhiteReach(int2 a,int2 b,float f,float target)
{
    if(wwMaterial.x<.001 || wwAdvance.w<.5)return target;
    int2 anchor=a+int2(wwAdvance.xy);
    int width=int(.5+rcp(wwGrid.z*wwGrid.w));
    if(any(anchor<1) || any(anchor>=width-1))return target;
    float dt=wwAdvance.z;
    if(dt<=0) {
        // No growth on extra draws. Recentring moves only integer cells.
        float4 old=wwLastRim.Load(int3(anchor,0));
        return a.x==b.x?old.w:old.z;
    }
    float limit=(5.06+.73*target)*dt;
    if(target<=.50*limit)return target;
    float2 pos=float2(b-a)*f;
    // Carry deformation along the ridge. Give the crest one short-wave
    // phase step to travel, then taper as a different crest takes over.
    float r=min(.68,.086+10.35*dt);
    float side=r+.51;
    float prior=0;
    [unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++) {
        int2 ij=int2(x,y);
        float4 v=wwLastRim.Load(int3(anchor+ij,0));
        float2 d=float2(ij)-pos;
        float2 h=d+float2(v.x,0);
        float2 u=d+float2(0,v.y);
        float2 ds=float2(dot(h,h),dot(u,u));
        float2 supported=v.zw*(1.-smoothstep(r*r,side*side,ds));
        prior=max(prior,max(supported.x,supported.y));
    }
    // Exact for gentle growth and any collapse. Spend a single step's
    // rate budget on both extension and roll. Ease into the bound to
    // avoid a visible corner where the threshold crosses a long crest.
    float full=WhiteThrow(target);
    float excess=full-WhiteThrow(prior)-.75*limit;
    if(excess<=0.)return target;
    float guard=.25*limit;
    float throwLimit=full-excess+guard*excess*rsqrt(max(1.e-12,guard*guard+excess*excess));
    float eased=min(target,WhiteUnroll(throwLimit));
    return lerp(target,eased,smoothstep(.05,.79,wwMaterial.x));
}

// Store how much foam the passing crest already left in its wake.
// Both endpoints sample the same lattice on adjacent cells.
float4 WhiteCross(int2 a,int2 b,float2 sa,float2 sb,float2 dir,float f,out float4 fall,out float3 touch)
{
    float4 surf=lerp(WhiteProbe(a),WhiteProbe(b),f);
    float2 q=wwGrid.xy+(lerp(float2(a),float2(b),f)+.5)*wwGrid.z;
    float convex=lerp(sa.y,sb.y,f);
    float2 duv=dir*(wwGrid.w*1.375);
    float4 back=wwSurface.SampleLevel(sceneSampler,WhiteUv(q)-duv,0);
    float4 front=wwSurface.SampleLevel(sceneSampler,WhiteUv(q)+duv,0);
    float aRise=(surf.y-back.y)/1.375;
    float aDrop=(surf.y-front.y)/1.375;
    float comp=saturate(dot(back.xz-front.xz,dir)/2.75);
    float2 side=float2(-dir.y,dir.x);
    float group=WhitePatch(q,dir);
    float signal=WhiteOnset(surf.y,max(aRise,aDrop),convex,0,comp,0,group,q,dir);
    float peak=smoothstep(-.033,.074,min(aRise,aDrop));
    float activity=smoothstep(.071,.79,signal)*min(surf.w,min(back.w,front.w))*wwStrength.y*peak;
    // Measure saturation of the water just behind the front, independent of
    // view direction. An advancing front grows vertically first, then folds.
    float2 oldUV=WhiteUv(q)+wwAdvance.xy*(wwGrid.z*wwGrid.w)-duv*.86;
    float age=0;
    if(wwAdvance.w>.5 && all(abs(oldUV-.5)<.48)) {
        float4 residue=wwWater.SampleLevel(sceneSampler,oldUV,0);
        age=smoothstep(.03,.48,max(residue.z, .63*residue.w)+residue.y*.18);
    }
    float3 pos=float3(q.x+surf.x,mul(float4(0,-.08,0,1),world).y+surf.y,q.y+surf.z);
    activity*=smoothstep(.04,.88,WaterInteriorClipDistance(pos));
    if(waterObjectParams.y>.5 && shipWakeParams2.w>.5 &&
       shipWakeParams2.z>0 && shipWakeParams2.y>shipWakeParams2.x) {
        float2 local=ShipLocalXZ(pos.xz);
        float aft=saturate(shipWakeParams0.w)*smoothstep(0,4,shipWakeParams2.x-local.y+2);
        float2 outside=max(0,float2(abs(local.x)-shipWakeParams2.z,
            max(shipWakeParams2.x-local.y,local.y-shipWakeParams2.y)));
        float hull=length(outside);
        // The trailing depression is largest just aft of a moving vessel.
        activity*=smoothstep(.86+aft*1.2,3.25+aft*4.7,hull);
    }
    activity*=1-smoothstep(39,78,length(q-cameraPositionTime.xz));
    // The local downhill normal turns oblique crests without rotating
    // the whole sheet into the wind. Shared endpoints use identical probes.
    float2 faceUv=WhiteUv(q)+duv*.71;
    float2 across=side*(wwGrid.w*.7625);
    float bank=wwSurface.SampleLevel(sceneSampler,faceUv-across,0).y-
               wwSurface.SampleLevel(sceneSampler,faceUv+across,0).y;
    float2 axis=normalize(dir+side*clamp(bank/(.38+abs(aDrop)*2.7),-.58,.58));
    float2 grain=q-wwCurrent.xy;
    float scallop=FoamNoise2D(float2(dot(grain,dir)*.79,dot(grain,side)*1.39));
    float power=saturate(activity*(.76+.59*scallop));
    // Sample the shoulder on both sides, in material space. A very
    // short spike has height locally but no continuous supporting ridge.
    // It may make foam; it cannot support a vertical wall of water.
    float2 ridgeStep=across*1.55;
    float2 pivot=WhiteUv(q);
    float leftY=wwSurface.SampleLevel(sceneSampler,pivot-ridgeStep,0).y;
    float rightY=wwSurface.SampleLevel(sceneSampler,pivot+ridgeStep,0).y;
    float continuity=1-smoothstep(.045,.40,surf.y-.5*(leftY+rightY));
    float flank=smoothstep(-.20,.46,min(leftY,rightY));
    float coherent=continuity*(.38+.62*flank);
    float broad=FoamNoise2D(float2(dot(grain,dir)*.34,dot(grain,side)*.44));
    power=lerp(power,saturate(activity*(.84+.32*broad+.14*scallop))*(.73+.27*coherent),wwOptions.z);
    power=WhiteReach(a,b,f,power);
    float mature=saturate(.08+.65*age+.38*scallop);
    float reach=power*(.63+.47*scallop)*(.61+.48*mature);
    // Age follows local aeration. Young crests lean up first; a
    // compressed, mature face pitches out and loses height on collapse.
    float heavy=wwOptions.z;
    float steepWall=smoothstep(.025,.27,aDrop+.29*comp);
    float load=heavy*smoothstep(.12,.78,power)*(.39+.61*steepWall);
    float arc=smoothstep(.19,.94,mature);
    reach*=1+load*(.08+.42*arc)*(.52+.48*coherent);
    float2 throwXZ=axis*reach;
    // Invert horizontal displacement once to find the material point at
    // the end of the fold. Its sampled elevation is the receiving surface.
    float2 destination=pos.xz+throwXZ;
    float2 landingQ=q+throwXZ;
    landingQ=destination-wwSurface.SampleLevel(sceneSampler,WhiteUv(landingQ),0).xz;
    float4 hit=wwSurface.SampleLevel(sceneSampler,WhiteUv(landingQ),0);
    // Correct the landing again on highly compressed faces. Use the
    // final material point for both the footprint and the receiving height.
    [branch] if(load>.03) {
        float2 error=destination-(landingQ+hit.xz);
        landingQ+=error*min(1,.59/max(.001,length(error)))*smoothstep(.03,.45,load);
        hit=wwSurface.SampleLevel(sceneSampler,WhiteUv(landingQ),0);
    }
    float drop=surf.y-hit.y;
    float lift=power*(.46+.28*scallop-.11*mature);
    float dive=power*(.13+.84*mature);
    float rollHeight=power*(.17+.28*coherent+.16*broad-.11*arc);
    lift=lerp(lift,rollHeight,heavy);
    lift+=load*coherent*(.08+.10*scallop)*(1-.51*arc);
    dive+=load*(.15+.63*arc);
    float wet=hit.w*smoothstep(.05,.74,WaterInteriorClipDistance(
        float3(destination.x,pos.y-drop,destination.y)));
    float immersion=smoothstep(-.11,.09,dive-drop);
    float strike=wet*immersion*smoothstep(.23,.82,power)*smoothstep(.27,.86,mature);
    // The quantity of entrained air increases with the fall and
    // stays bounded; old bubbles cannot create another impact.
    strike=saturate(strike*(1+load*(.19+.45*saturate(drop))));
    touch=float3((landingQ-wwGrid.xy)/wwGrid.z-.5,strike);
    fall=float4(throwXZ.x,clamp(-drop-.08,-dive,.02),throwXZ.y,lift);
    return float4(pos.x,surf.y,pos.z,power);
}

// Resolve strikes by maximum coverage, independent of append ordering.
// A short capsule avoids pinholes where the contour crosses grid corners.
void WhiteTouch(float3 a,float3 b)
{
    float2 edge=b.xy-a.xy;
    float inv=rcp(max(.0001,dot(edge,edge)));
    int2 center=int2(floor(.5*(a.xy+b.xy)+.5));
    [loop] for(int y=-2;y<=2;++y) [loop] for(int x=-2;x<=2;++x) {
        int2 k=center+int2(x,y);
        float t=saturate(dot(float2(k)-a.xy,edge)*inv);
        float2 d=float2(k)-lerp(a.xy,b.xy,t);
        float pressure=lerp(a.z,b.z,t);
        // Keep the support entirely inside the five by five gather.
        float width=wwOptions.z*pressure;
        // A single bit of change around a coverage threshold seeds a
        // long-lived streak. Keep the physical deposit invariant across
        // driver specialisation, independently of append and draw order.
        precise float value=pressure*(1-smoothstep(.04+.20*width,2.55+1.42*width,dot(d,d)));
        if(value>.001) InterlockedMax(wwStamp[k],(uint)round(saturate(value)*65535));
    }
}

float4 WhiteTrace(int2 ij,float2 dir,float2 self)
{
    int2 p[4]={ij,ij+int2(1,0),ij+int2(1,1),ij+int2(0,1)};
    float2 cut[4]={self,WhiteSection(p[1],dir),WhiteSection(p[2],dir),WhiteSection(p[3],dir)};
    float4 rim=0;
    WhiteSegment seg=(WhiteSegment)0;
    int count=0;float3 hitA=0,hitB=0;
    [unroll] for(int j=0;j<4;j++) {
        int k=(j+1)%4;
        if((cut[j].x>0)!=(cut[k].x>0)) {
            float4 fall;float3 touch;
            // Orient shared edges identically in neighbouring cells.
            int s=j<2?j:k;
            int e=j<2?k:j;
            float f=saturate(cut[s].x/(cut[s].x-cut[e].x));
            float4 edge=WhiteCross(p[s],p[e],cut[s],cut[e],dir,f,fall,touch);
            if(j==0)rim.xz=float2(f,edge.w);
            if(j==3)rim.yw=float2(f,edge.w);
            if(count==0){seg.a=edge;seg.fallA=fall;hitA=touch;}
            else {seg.b=edge;seg.fallB=fall;hitB=touch;}
            count++;
        }
    }
    // One segment at most per cell, so the append count is strictly bounded.
    // A saddle, an edge-on crossing or a very weak lip submerges in the base.
    if(count==2 && max(seg.a.w,seg.b.w)>.035 &&
       dot(seg.a.xyz-seg.b.xyz,seg.a.xyz-seg.b.xyz)<4.0)
    {
        if(wwOptions.x>0) wwSegments.Append(seg);
        if(wwOptions.y>0 && max(hitA.z,hitB.z)>.004)
            WhiteTouch(hitA,hitB);
    }
    return rim;
}

[numthreads(8,8,1)]
void CSWhiteTrace(uint3 tid:SV_DispatchThreadID)
{
    int2 ij=int2(tid.xy);
    float2 q=wwGrid.xy+(float2(ij)+.5)*wwGrid.z;
    float2 delta=q-cameraPositionTime.xz;
    float4 c=WhiteProbe(ij);
    float4 rim=0;
    if(dot(delta,delta)<=79*79 && c.w>0 && (wwMaterial.x>.0001 || c.y>=-.48)){
        float2 dir=WhiteForward();
        rim=WhiteTrace(ij,dir,WhiteSection(ij,dir));
    }
    wwNextRim[ij]=rim;
}
)WHITEWATER"
R"WHITEWATER(
RWTexture2D<float4> wwShearOut : register(u7);
// Entrained air cannot open up the whole receiving patch at once.
// A stamp is a peak contact pressure, including neighbouring samples
// of the same sheet. Track its decaying envelope and the aerated part.
// Both follow the same drift as the receiving water, never the camera.
Texture2D<float2> wwInjection : register(t60);
RWTexture2D<float2> wwInjectOut : register(u1);
float2 AcceptWater(int2 ij,float2 old,float2 drift,float inside,float incoming,float group)
{
    if(wwAdvance.z<=0) {
        if(inside>0)return wwInjection.Load(int3(ij+int2(wwAdvance.xy),0));
        return incoming.xx;
    }
    float2 past=0;
    [branch] if(inside>0)past=wwInjection.SampleLevel(sceneSampler,old-drift*wwGrid.w,0)*inside;
    float dt=wwAdvance.z;
    float2 paid=past*exp2(-dt/(.267+.061*group));
    float peak=max(incoming,paid.x);
    // Mix over a finite turnover interval. Bound explicitly by the
    // incoming pressure so overlapping footprints cannot add energy.
    float transit=.109-.028*saturate(group);
    float opened=min(peak,paid.y+peak*dt/transit);
    return float2(peak,opened);
}

[numthreads(8,8,1)]
void CSWhiteBreak(uint3 tid:SV_DispatchThreadID)
{
    int2 ij=int2(tid.xy);
    float4 c=WhiteProbe(ij);
    float2 uv=(float2(ij)+.5)*(wwGrid.z*wwGrid.w);
    if(c.w<=0 || max(abs(uv.x-.5),abs(uv.y-.5))>.489) {
        wwOut[ij]=0;wwShearOut[ij]=0;wwInjectOut[ij]=0;return;
    }
    float2 q=wwGrid.xy+(float2(ij)+.5)*wwGrid.z;
    float2 forward=WhiteForward();
    float2 side=float2(-forward.y,forward.x);
    float4 l=WhiteProbe(ij-int2(1,0)),r=WhiteProbe(ij+int2(1,0));
    float4 b=WhiteProbe(ij-int2(0,1)),t=WhiteProbe(ij+int2(0,1));
    float inv=.5/wwGrid.z;
    float2 sx=float2(1,0)+(r.xz-l.xz)*inv;
    float2 sz=float2(0,1)+(t.xz-b.xz)*inv;
    float det=sx.x*sz.y-sx.y*sz.x;
    float2 slope=float2(r.y-l.y,t.y-b.y)*inv;
    slope=float2(slope.x*sz.y-slope.y*sx.y,slope.y*sx.x-slope.x*sz.x)/max(.38,det);
    float2 section=WhiteSection(ij,forward);
    float compression=saturate(1-det);
    float dt=wwAdvance.z;
    float2 old=uv+wwAdvance.xy*(wwGrid.z*wwGrid.w);
    float inside=wwAdvance.w*(1-smoothstep(.47,.487,max(abs(old.x-.5),abs(old.y-.5))));
    float4 prior=0;
    float rate=0;
    float2 drift=wwCurrent.zw;
    float4 memory=0;
    [branch] if(inside>0) {
        float4 last=wwLastSurface.Load(int3(ij+int2(wwAdvance.xy),0));
        rate=clamp((c.y-last.y)/max(.002,dt),-4,4)*last.w;
        // Residue follows the current plus a bounded gradient-driven drift,
        // never the much faster phase velocity. Newly aerated water spreads
        // across the face; old filaments break up in cross-current shear.
        float swirl=FoamNoise2D((q-wwCurrent.xy)*.34)-.5;
        drift+=dt*(clamp(-slope,-.7,.7)*.68+side*swirl*.95);
        float4 local=wwWater.Load(int3(ij+int2(wwAdvance.xy),0));
        float churn=wwOptions.z*saturate(local.y+.34*local.w);
        // A wash accelerates downhill while full of air. Old filaments
        // detach and slow to the current instead of racing with the crest.
        drift+=dt*churn*(clamp(-slope,-.7,.7)*1.95+side*swirl*1.22);
        float4 advected=wwWater.SampleLevel(sceneSampler,old-drift*wwGrid.w,0);
        memory=wwShear.SampleLevel(sceneSampler,old-drift*wwGrid.w,0)*inside;
        // A bounded second-order correction reduces the dissolving of thin
        // filaments by repeated bilinear resampling. Limit it to donor
        // values. Skip large timesteps that exceed the local stencil.
        float2 delta=drift/wwGrid.z;
        [branch] if(dt>0 && max(abs(delta.x),abs(delta.y))<.90 && dot(local.yzw,1.0.xxx)>.009) {
            float4 opposite=wwWater.SampleLevel(sceneSampler,old+drift*wwGrid.w,0);
            int2 origin=ij+int2(wwAdvance.xy);
            int2 stepDir=-int2(sign(delta));
            float4 bx=wwWater.Load(int3(origin+int2(stepDir.x,0),0));
            float4 bz=wwWater.Load(int3(origin+int2(0,stepDir.y),0));
            float4 diag=wwWater.Load(int3(origin+stepDir,0));
            float4 lo=min(min(local,diag),min(bx,bz));
            float4 hi=max(max(local,diag),max(bx,bz));
            float4 corrected=advected+.33*(2*local-advected-opposite);
            advected=clamp(corrected,lo,hi);
        }
        prior=advected*inside;
    }
    float group=WhitePatch(q,forward);
    float fresh=WhiteOnset(c.y,length(slope),section.y,section.x,compression,rate,group,q,forward);
    fresh*=1-smoothstep(68,97,length(q-cameraPositionTime.xz));
    fresh*=min(c.w,min(min(l.w,r.w),min(b.w,t.w)));
    float shred=smoothstep(.15,.77,group+.15*compression);
    // Time-based reservoir transfer, independent of frame number. The first
    // channel represents live breaking only; no feedback from old foam.
    float contact=ImpactAt(ij)*min(c.w,min(min(l.w,r.w),min(b.w,t.w)));
    float2 injection=AcceptWater(ij,old,drift,inside,contact,group);
    float2 mixed=lerp(contact.xx,injection,smoothstep(.05,.79,wwMaterial.x));
    wwInjectOut[ij]=saturate(mixed);
    float impact=mixed.y;
    // A direct contact aerates the receiving face. Keep the source
    // channel isolated so the residual wash cannot trigger a new jet.
    float pulse=wwOptions.z*smoothstep(.07,.78,prior.y);
    float dense=max(prior.y*exp2(-dt/(.28+.18*pulse)),max(fresh*.84,impact));
    float film=max(prior.z*exp2(-dt/(1.64+wwOptions.z*(.37-.74*shred))),prior.y*(.56-.19*shred+.10*pulse));
    float air=max(prior.w*exp2(-dt/(.95+.28*wwOptions.z)),max(impact,max(fresh,prior.y)*.60));
    // Dilate the wake of a crest while it drains down the face. Only the
    // deposited channels mix across neighbouring cells. The live source
    // and impact tests never read foam spread from the previous frame.
    [branch] if(inside>0 && dt>0 && wwBreakup.w*wwMaterial.x>0) {
        float2 adv=old-drift*wwGrid.w;
        float2 across=(forward+.43*side*(2*group-1))*(wwGrid.z*wwGrid.w);
        float4 a=wwWater.SampleLevel(sceneSampler,adv-across,0);
        float4 f=wwWater.SampleLevel(sceneSampler,adv+across,0);
        float downhill=clamp(dot(slope,forward),-.46,.46);
        float4 spread=lerp(a,f,.5+downhill);
        float washed=smoothstep(.025,.68,spread.y+.27*spread.z+.29*spread.w);
        float rolling=saturate(.11+.78*compression+.53*max(0,section.y));
        float degree=saturate((1-exp2(-dt*(1.73+4.23*washed)))*wwBreakup.w*wwMaterial.x*inside);
        float pushed=(.30+.70*rolling)*spread.y;
        film=max(film,lerp(film,max(spread.z*.93,pushed*.66),degree));
        air=max(air,lerp(air,max(spread.w*.91,pushed*.65),degree));
    }
    float damping=exp2(-dt*5*(1-smoothstep(.04,.87,c.w)));
    precise float4 state=float4(fresh,dense,film,air)*damping;
    // Repeated render calls with no simulation step must not advance the
    // reservoirs. Integer loads also preserve exact values when recentering.
    if(dt==0 && inside>0)
        state=wwWater.Load(int3(ij+int2(wwAdvance.xy),0));
    wwOut[ij]=state;
    // Integrate the departure from mean drift in material coordinates.
    // Relaxation limits stretch continuously. No periodic reset, UV scroll
    // or camera history. A translating grid uses the exact same old texels.
    float churn=saturate(.81*state.y+.39*state.w);
    float rateLoss=1.02+.97*churn+.67*compression;
    float decay=exp2(-dt*rateLoss);
    float2 excursion=memory.xy*decay+(drift-wwCurrent.zw)*(.5+.5*decay);
    excursion=clamp(excursion,-1.65,1.65);
    // Concentrate a short-lived line along convergent fronts. Once
    // released, the dense part of the wave runs past the aerated film.
    float rimming=smoothstep(.019,.175,section.y+.27*compression-.052*abs(section.x));
    float birthLine=lerp(max(fresh,impact*.82),fresh*rimming,1-impact);
    float head=max(birthLine,memory.z*exp2(-dt*4.37));
    float release=saturate(memory.z*1.31-head*.66)*(.48+.52*shred);
    float coalesced=max(memory.w*exp2(-dt*(.67+.56*shred)),release);
    precise float4 recent=float4(excursion,head,coalesced)*damping;
    if(dt==0 && inside>0)recent=wwShear.Load(int3(ij+int2(wwAdvance.xy),0));
    wwShearOut[ij]=all(isfinite(recent))?recent:0;
}

)WHITEWATER"
R"WHITEWATER(
// Microbreakers ride the same material lattice as CSWhiteBreak. Their
// surface fragments travel with the short current, not with crest phase.
// x live crowns, y remnant film, z suspended air, w last compression.
[numthreads(8,8,1)]
void CSWhiteFroth(uint3 tid:SV_DispatchThreadID) {
    int2 cell=int2(tid.xy);
    float dt=wwAdvance.z;
    float inv=1./wwMicroGrid.x;
    float2 offset=(float2(cell)+.5-.5*wwMicroGrid.x)*wwMicroGrid.y;
    float2 q=wwGrid.xy+.5/wwGrid.w+offset;
    float2 base=.5+offset*wwGrid.w;
    float4 shape=wwSurface.SampleLevel(sceneSampler,base,0);
    if(shape.w<=.001) {wwOut[cell]=0;return;}
    int2 index=cell+int2(wwAdvance.xy)*4;
    bool reuse=wwMicroGrid.w>.5 && all(index>=0) && all(index<int(wwMicroGrid.x));
    [branch] if(reuse && dt==0) {
        wwOut[cell]=wwFroth.Load(int3(index,0));
        return;
    }
    float2 w=WhiteForward();
    float2 crossDir=float2(-w.y,w.x);
    float4 pressure=wwWater.SampleLevel(sceneSampler,base,0);
    // Centred derivative in the coarse material domain. A broad rolling
    // face accelerates the foam. Short gravity waves steer the filaments.
    float2 e=float2(wwGrid.z*wwGrid.w,0);
    float2 grad=float2(wwSurface.SampleLevel(sceneSampler,base+e,0).y-
                       wwSurface.SampleLevel(sceneSampler,base-e,0).y,
                       wwSurface.SampleLevel(sceneSampler,base+e.yx,0).y-
                       wwSurface.SampleLevel(sceneSampler,base-e.yx,0).y)*(.5/wwGrid.z);
    float4 wave=shortGravity.SampleLevel(seaFilmWrap,float3(q/57.+.5/256.,0),.08);
    float4 swell=shortGravity.SampleLevel(seaFilmWrap,float3(q/181.25+.5/256.,2),.16);
    float2 riding=q-w*.54*wave.z;
    float4 shortWave=shortGravity.SampleLevel(seaFilmWrap,float3(riding/8.625+.5/256.,1),2.06);
    float2 tensor=shortGravity.SampleLevel(seaFilmWrap,float3(q/57.+.5/256.,3),.08).zw;
    float trace=wave.w/.741;
    float gap=length(float2(tensor.x*2-trace,2*tensor.y));
    float crest=.50*(trace+gap);
    float saddle=.50*(trace-gap);
    float comp=clamp(.87*crest+.29*saddle+.69*swell.w+.68*shortWave.w,-.42,.7);
    float2 strain=float2(tensor.x*w.x+tensor.y*w.y,tensor.y*w.x+(trace-tensor.x)*w.y);
    float2 chop=wave.xy+.46*shortWave.xy;
    float face=-dot(chop+.18*grad,w);
    float2 longSlope=grad+.15*swell.xy;
    float vigour=saturate(.23+pressure.y+.31*pressure.w);
    float2 v=-clamp(longSlope,-.64,.64)*(.38+1.31*vigour)
            +w*(.19+wave.z*2.61+.39*swell.z+face*.31)
            -(.58+.61*vigour)*chop+crossDir*(dot(strain,crossDir)*1.86);
    float2 stepUV=(wwCurrent.zw+dt*v)*wwMicroGrid.z;
    float2 uv=(float2(index)+.5)*inv;
    float2 depart=uv-stepUV;
    float3 previous=0;
    float compressionRate=0;
    // Never read uninitialised storage after re-enabling, a time jump,
    // or a move which exposes a new edge of the square.
    [branch] if(reuse && all(abs(depart-.5)<.5-inv)) {
        float4 stationary=wwFroth.Load(int3(index,0));
        float4 transported=wwFroth.SampleLevel(sceneSampler,depart,0);
        previous=transported.xyz;
        // Limited error compensation for repeated fractional resampling.
        // Bound every component by its own four actual donor texels.
        [branch] if(all(abs(stepUV)<inv) && all(abs(uv-.5)<.5-2*inv) &&
                    dot(previous,float3(1,1,1))>.012) {
            int2 towards=-int2(sign(stepUV));
            float3 a=wwFroth.Load(int3(index+int2(towards.x,0),0)).xyz;
            float3 b=wwFroth.Load(int3(index+int2(0,towards.y),0)).xyz;
            float3 d=wwFroth.Load(int3(index+towards,0)).xyz;
            float3 undo=wwFroth.SampleLevel(sceneSampler,uv+stepUV,0).xyz;
            float3 lo=min(min(a,b),min(stationary.xyz,d)),hi=max(max(a,b),max(stationary.xyz,d));
            previous=clamp(previous+.37*(2*stationary.xyz-previous-undo),lo,hi);
        }
        compressionRate=clamp(comp-transported.w,-3*dt,3*dt);
    }
    // Overturn on the advancing half of a short, steep wave. A loaded
    // parent crest lowers the threshold but cannot turn a flat face white.
    float parent=saturate(.56*pressure.x+.39*pressure.y+.17*pressure.w);
    // Small spilling fronts can break well below the crest of the
    // long swell. Look for rapidly steepening fronts turned partly
    // across the prevailing wind by the second principal direction.
    float crossSlope=abs(dot(chop,crossDir));
    float crowd=dot(strain,w);
    float compact=smoothstep(.032,.204,comp+.71*abs(crowd-crest)+.12*pressure.y);
    float steep=smoothstep(.016,.214,face+.37*length(chop)+comp*.32);
    float pinch=smoothstep(.117,.327,comp+.068*parent+.28*wave.z+.109*max(0,face)+.19*compressionRate);
    float collide=smoothstep(-.11,.112,saddle+.34*swell.w+.033*pressure.z);
    float throat=smoothstep(.039,.233,crossSlope+.49*abs(dot(strain,crossDir))+.46*face);
    float oblique=compact*throat*smoothstep(.091,.23,comp+.085*parent+.24*compressionRate);
    float full=pinch*steep*(.37+.74*collide)*(.66+.58*parent);
    float source=max(full,.61*oblique*(.64+.36*collide));
    float force=wwFrothOptics.x*wwStrength.z*shape.w;
    float live=max(previous.x*exp2(-dt*5.42),saturate(source*force));
    // Separate the short-lived bright tongue from the stretching film.
    // Compression changes concentration but cannot generate white water
    // after emission stops. More air persists below a drained ribbon.
    float dilution=exp2(clamp(.89*compressionRate,-.22,.17));
    float shed=max(0,previous.x-live*.67);
    // Stretched outwash drains quickly. An island compressed for
    // several consecutive frames retains a denser rim in its wake.
    float opening=saturate(-saddle*5.7-.49*trace+.29*max(0,-face));
    float erosion=(1.10+.83*opening+.61*saturate(-trace*4)) / max(.05,wwFrothOptics.y);
    float net=previous.y*exp2(-dt*erosion)*dilution;
    float tail=max(net,max(.69*previous.x,.96*shed));
    float air=max(previous.z*exp2(-dt*1.11),max(live*.63,tail*.58));
    // Touchdown of a falling sheet and of detached drops is recorded once
    // per step in the material domain. Reconstruct a sub-cell impulse.
    // The overlapping coarse stamps measure the same wet front, so the
    // interpolation is convex and the envelope replaces rather than sums.
    // No contact can create a new live crest or feed its launch velocity.
    [branch] if(dt>0 && wwOptions.y>0 && wwFrothOptics.x>0) {
        // Four coarse centres surround a fine cell. The fine patch is
        // strictly inside the domain with more than a full cell to spare.
        float2 coarse=(offset+.5/wwGrid.w)/wwGrid.z-.5;
        int2 k=int2(floor(coarse));
        float2 f=frac(coarse);
        float m00=wwInjection.Load(int3(k,0)).y;
        float m01=wwInjection.Load(int3(k+int2(0,1),0)).y;
        float m10=wwInjection.Load(int3(k+int2(1,0),0)).y;
        float m11=wwInjection.Load(int3(k+int2(1,1),0)).y;
        float2 edgeMass=float2(lerp(m00,m10,f.x),lerp(m01,m11,f.x));
        float pressureHit=lerp(edgeMass.x,edgeMass.y,f.y)*wwFrothOptics.x;
        [branch] if(pressureHit>.002) {
            // Impact rims pile up on the receiving slope. Bias to the
            // advancing edge and expose the water in the draining grooves.
            float2 acrossHit=float2(lerp(m10-m00,m11-m01,f.y),edgeMass.y-edgeMass.x);
            float thrust=-dot(acrossHit,w);
            float incoming=dot(acrossHit,grad+chop);
            float rise=saturate(.27+1.42*thrust+.67*length(acrossHit)+1.53*incoming);
            float fold=smoothstep(-.097,.169,comp-.59*dot(shortWave.xy,w)
                                  +.34*dot(crossDir,strain)+.121*rise);
            float rim=saturate(.18+.47*rise+.69*fold-.21*opening);
            float wet=saturate(pressureHit*(.39+.82*rim));
            // Keep the surface deposit separate from air carried below.
            // Old streaks drain and advect normally on the following step.
            tail=max(tail,.89*wet);
            air=max(air,pressureHit*(.63+.25*rim));
        }
    }
    precise float4 next=float4(saturate(float3(live,tail,air))*shape.w,comp);
    wwOut[cell]=all(isfinite(next))?next:0;
}
)WHITEWATER"
R"WHITEWATER(
cbuffer TurningSheet : register(b6) { float4 turning; };
struct WhiteVertex {
    float4 pos:SV_POSITION;
    float3 worldPos:TEXCOORD0;
    float4 surface:TEXCOORD1;
    float4 fold:TEXCOORD2; // heavy sea, inside, spray veil, view tangent
)WHITEWATER"
R"WHITEWATER(
};
// A strip spans nine outer and six inner sections. The returning
// portion doubles back underneath the projecting lip; no height map can
// represent both the underside and the upper surface at the same XZ.
WhiteVertex VSWhiteCurl(uint id:SV_VertexID,uint instance:SV_InstanceID)
{
    WhiteSegment seg=wwLips[instance];
    // Reconstruct the rolling profile at intermediate stations instead of
    // stretching one diagonal from a standing lip to a collapsed neighbour.
    // Repeated vertices isolate the three sections in a single GPU strip.
    uint span=id/44u;
    id-=span*44u;
    if(id==43u){span++;id=0u;}
    else id=min(id,41u);
    // Repeat vertex 29 and vertex 32 to disconnect the two strips.
    bool veil=id>=31;
    id=veil?max(32u,id):min(29u,id);
    uint station=span+(id&1u);
    float f=station*(1./3.);
    float4 end=station==3u?seg.b:lerp(seg.a,seg.b,f);
    uint section=id>>1;
    float innerStep=section>8 ? (section-8)/6.0 : 0;
    float heavy=wwOptions.z;
    float t=section<=8 ? section/8.0 : 1-innerStep*smoothstep(0,.12,heavy);
    float u=veil?float(section-16u)*.25:0;
    if(veil){t=.39;innerStep=0;}
    float4 fall=station==3u?seg.fallB:lerp(seg.fallA,seg.fallB,f);
    float2 dir=WhiteForward();
    float2 side=float2(-dir.y,dir.x);
    float2 metres=float2(dot(end.xz,dir),dot(end.xz,side));
    float burst=end.w;
    // Cubic roll, from a submerged root to the same world-space
    // touchdown as the contact splat. The final tangent points back.
    float v=1-t;
    float3 weights=float3(3*v*v*t,3*v*t*t,t*t*t);
    float advance=dot(weights,float3(.14,1.54,1.0))-.23*v*v*v;
    float rise=dot(weights,float3(fall.w*1.52,fall.w*1.03,fall.y))-.18*v*v*v;
    // The inner return follows a tighter curve. Its join is continuous
    // at the submerged root and at the edge. No extra segment storage.
    float belly=4*t*(1-t);
    float inside=innerStep>0 ? heavy : 0;
    float pressure=heavy*smoothstep(.13,.76,burst);
    // High, detached parts are carried by the volume. Keep the folded
    // sheet close to the surface and preserve its original impact.
    rise-=wwMaterial.x*belly*(.056+.23*fall.w);
    // Only the upper part of the advancing wall gains freeboard.
    // The footprint and the return still join at both ends.
    float crestWeight=wwMaterial.x*wwBreakup.y*smoothstep(.24,.84,burst);
    rise+=crestWeight*belly*(.057+.25*fall.w)*(.72+.28*pressure);
    advance+=pressure*belly*(.14*t-.08)-inside*belly*(.12+.21*t);
    rise+=fall.w*belly*(pressure*(.17-.12*t)-inside*(.35+.32*t));
    // A smooth directional tangent gives partial coverage at a
    // grazing silhouette, even on a sub-metre triangulated crest.
    float dS=.37*v*v+2*1.40*v*t-.54*t*t;
    float dY=(fall.w*1.52+.18)*v*v-.98*fall.w*v*t+(fall.y-fall.w*1.03)*t*t;
    float3 wp=end.xyz;
    wp.xz+=fall.xz*advance;
    wp.y+=mul(float4(0,-.08,0,1),world).y+rise-.19*(1-smoothstep(.07,.43,burst));
    wp.y-=heavy*(.060+.060*(1-smoothstep(.22,.84,burst)));
    // Geometry along a shared crossing uses the same material-space
    // distortion on both segments. Zero at the root and the contact.
    // Avoid a straight bright extrusion when seen from the side.
    float2 parcel=end.xz-wwCurrent.xy;
    float2 crestUV=float2(dot(parcel,dir),dot(parcel,side));
    float tuft=FoamNoise2D(crestUV*float2(.81,1.28));
    float shred=FoamNoise2D(crestUV*float2(2.1,2.46)+tuft*.66);
    float rimDrift=wwMaterial.x*(.51*tuft+.49*shred-.50);
    float irregular=belly*rimDrift*smoothstep(.10,.63,burst);
    wp.y+=irregular*(.135+.30*fall.w);
    wp.xz+=fall.xz*(irregular*.41);
    // Keep the crown attached at the outer root and at the return.
    // Let coherent sections stand up between collapsed troughs.
    float shoulder=wwMaterial.x*belly*smoothstep(.13,.55,burst);
    float collapse=1-smoothstep(.22,.70,tuft+.26*(shred-.5));
    wp.y-=shoulder*collapse*(.11+.31*fall.w);
    // The advancing face turns over before the return. Advect a small
    // secondary lobe in material space and fix both ends to the parent arc.
    float tear=FoamNoise2D(crestUV*float2(3.2,4.3)+float2(.6*tuft,.36*t-shred));
    float fold=shoulder*(tear-.5)*(.48+.52*smoothstep(.08,.64,t));
    wp.y+=fold*(.17+.14*fall.w);
    wp.xz+=(side*.078+dir*.13)*fold;
    float3 incident=cameraPositionTime.xyz-wp;
    float3 n=float3(-fall.x*dY,dot(fall.xz,fall.xz)*dS,-fall.z*dY);
    float face=abs(dot(incident,n))*rsqrt(max(1e-7,dot(n,n)*dot(incident,incident)));
    [branch] if(veil){
        // A continuous skirt of air entrained at the crown bridges
        // separate, ballistically released puffs. Advect only the skirt.
        float shear=FoamNoise2D(metres*float2(.32,.84)+float2(-.37,.16)*cameraPositionTime.w);
        float lift=(.34+.53*shear)*burst*(.45+.55*pressure);
        lift*=1+rimDrift*.76;
        wp.xz+=fall.xz*(u*(.35+.66*u)-.13)+side*(shear-.5)*(.34*u);
        wp.y+=lift*(u*(1.55-.5*u)-.36);
        burst*=heavy*wwOptions.w;
    }
    WhiteVertex o;
    o.pos=mul(mul(float4(WorldCurvatureRenderPoint(wp),1),view),projection);
    o.worldPos=wp;
    o.surface=float4(metres,veil?u:t,burst);
    o.fold=float4(heavy,inside*smoothstep(.0,.12,innerStep),veil?1:0,face);
    return o;
}
)WHITEWATER"
R"WHITEWATER(float4 PSWhiteCurl(WhiteVertex input):SV_TARGET0
{
    clip(WaterInteriorClipDistance(input.worldPos));
    float2 p=input.surface.xy;
    float t=input.surface.z;
    float energy=input.surface.w;
    clip(energy-.08);
    float2 uv=float2(p.y,t*1.17)+p.x*float2(.16,.25);
    float veil=input.fold.z;
    uv.y-=cameraPositionTime.w*.55*veil;
    float2 curl=float2(FoamNoise2D(uv*float2(1.6,2.54)),
                       FoamNoise2D(uv.yx*2.94+11.13))-.5;
    uv+=curl*.26;
    float body=FoamNoise2D(uv*float2(3.24,4.52));
    float detail=FoamNoise2D(uv*float2(11.1,9.7)+body);
    float filter=1-smoothstep(.018,.114,max(length(ddx(uv)),length(ddy(uv))));
    float air=body*.51+lerp(.5,detail,filter)*.49+.43*curl.y;
    float foam=smoothstep(.34,.75,air+.21*t);
    float lace=1-smoothstep(.02,.105,abs(air-.45));
    // Centimetre air pockets tear through the thin edge as it rolls down.
    // Switch to the average profile once a pixel covers multiple pockets.
    float perforation=FoamNoise2D(uv*float2(21.3,17.4)+detail*.83);
    float resolve=1-smoothstep(.009,.044,max(length(ddx(uv)),length(ddy(uv))));
    float holes=lerp(1,smoothstep(.08,.56,perforation+.23*foam),resolve);
    float cover=holes*smoothstep(.13,.82,energy)*(.29+.60*foam+.21*lace*filter)
               *smoothstep(.02,.34,t)*(1-smoothstep(.74,1.07,t+.13*curl.x));
    float heavy=input.fold.x;
    float inside=input.fold.y;
    float chop=smoothstep(.16,.75,energy);
    // Tear the top by metres of crest length, not screen pixels. Air
    // pockets separate above the roll, the underside stays transmissive.
    float cap=smoothstep(.14,.53,t+.19*curl.y)*(1-smoothstep(.65,1.10,t+.39*curl.x));
    float foamCover=smoothstep(.24,.81,air+.21*cap+.09*chop);
    float tip=smoothstep(.03,.35,t+.22*curl.x)*(1-smoothstep(.76,1.07,t+.19*curl.y));
    float skin=chop*tip*(.47+.49*foamCover+.16*lace*filter)*lerp(1,holes,.78);
    cover=lerp(cover,saturate(skin)*(.96-.29*inside),heavy);
    // Break the straight silhouette in world metres. Retain a denser
    // foot where the edge rolls back, never an opaque polygonal top.
    float rimLight=smoothstep(.04,.73,input.fold.w);
    float breakup=smoothstep(.16,.80,air+.29*curl.x+.20*filter*(detail-.5));
    cover*=lerp(1,(.24+.79*rimLight)*(.35+.73*breakup),heavy);
    float windCloud=smoothstep(.00,.30,t)*(1-smoothstep(.26,.97,t+.37*curl.y));
    float veilDensity=windCloud*chop*(.066+.33*breakup)*(.75+.45*filter*(detail-.5));
    cover=lerp(cover,veilDensity,veil);
    clip(cover-.016);
    float light=saturate(.33+.61*sin(3.73*t)+.27*(detail-.5)*filter+.24*curl.x);
    float3 white=NaturalCrestWhitewaterColor();
    float3 wet=white*float3(.22,.49,.54);
    float3 color=lerp(wet,white,foam*(.45+.55*light));
    color*=(.68+.34*light)*(1+resolve*(perforation-.5)*.39);
    float sun;
    float shadow=WaterSceneShadow(input.worldPos,float3(0,1,0),sun);
    [branch] if(heavy>.001) {
        float3 V=normalize(cameraPositionTime.xyz-input.worldPos);
        float3 S=normalize(sunDirection.xyz);
        float beam=saturate(dot(-V,S))*saturate(sunColorIntensity.a)*sun;
        float daylight=smoothstep(-.08,.28,S.y);
        float crown=saturate(.28+.68*cap+.22*(detail-.5)*filter+.20*curl.y);
        float scatter=cap*(.26+.74*beam*beam)*daylight;
        float3 ice=white*float3(.105,.375,.365)+scatter*white*float3(.095,.36,.24);
        float3 bodyTint=lerp(ice,white,foamCover*(.39+.55*crown));
        float3 shell=bodyTint*(.72+.46*crown)*(1-.29*inside)*(1+resolve*(perforation-.5)*.44);
        color=lerp(color,shell,heavy);
    }
    color=lerp(color,white*(.84+.26*detail),veil);
    // Give airborne fragments a finer scale than the water under them.
    // Apply the perforation on the returning side too, without changing
    // any landing point or the contact that drives the next simulation.
    float2 filmCoord=float2(.24*p.y+.058*p.x,.33*p.x-.09*p.y+.57*t);
    filmCoord+=.041*curl;
    float2 fx=ddx(filmCoord),fy=ddy(filmCoord);
    float filmGain=wwMaterial.x;
    [branch] if(filmGain>.001) {
        float4 film=seaFilm.SampleGrad(seaFilmWrap,filmCoord,fx,fy);
        float cellPack=saturate(.79*film.r+.55*film.g+.26*(detail-.5)*filter);
        float fill=smoothstep(.22,.73,cellPack);
        float hairline=smoothstep(.42,.85,film.g+.28*film.r);
        float glaze=lerp(.23,.99,fill)+.19*hairline;
        // A receding sheet occupies only part of the pixel at grazing
        // incidence. Break it into irregular tufts, respecting the liquid
        // interior and the loose veil as different layers.
        float range=length(input.worldPos-cameraPositionTime.xyz);
        float footprint=max(length(ddx(input.worldPos)),length(ddy(input.worldPos)));
        float subpixel=1-smoothstep(.044,.29,footprint);
        float bodyMask=smoothstep(.19,.71,.57*cellPack+.43*breakup);
        float support=smoothstep(.10,.76,energy);
        float curtain=lerp(.14,.87,bodyMask)*lerp(.48,1,subpixel);
        float arcBlend=(.23+.85*bodyMask)*(.38+.62*support);
        arcBlend*=lerp(.30,1,subpixel)*(.63+.37*rimLight);
        float softness=lerp(arcBlend,curtain,veil);
        float scatter=1-smoothstep(23,76,range)*(.34+.27*veil);
        // The old UV chart runs along the crest and through its turn.
        // It degenerates into straight lines when viewed end-on. Erode in
        // an independent oblique world plane, shared by adjoining strips.
        float3 worldParcel=input.worldPos-float3(wwCurrent.x,0,wwCurrent.y);
        float2 membrane=float2(.74*worldParcel.x-.41*worldParcel.z+.27*worldParcel.y,
                              .19*worldParcel.x+.57*worldParcel.z-.86*worldParcel.y);
        float4 airFilm=seaFilm.SampleGrad(seaFilmWrap,membrane,ddx(membrane),ddy(membrane));
        float tears=smoothstep(.30,.74,.62*airFilm.r+.31*airFilm.g+.27*cellPack);
        float fringe=smoothstep(.03,.62,input.fold.w+.39*(tears-.5));
        float dissolve=lerp(.10,1.05,tears)*lerp(.32,.97,fringe);
        float laceFilm=lerp(dissolve,.21+.61*tears,veil);
        // Conserve coverage as a small sheet stretches across a long edge.
        // Compare differential surface areas in world and material space.
        float2 dr=ddx(p),ds=ddy(p);
        float2 dt=float2(ddx(t),ddy(t));
        float2 stripArea=dr*dt.y-ds*dt.x;
        float3 sheetArea=cross(ddx(input.worldPos),ddy(input.worldPos));
        float compression=length(stripArea)*rsqrt(max(1e-13,dot(sheetArea,sheetArea)));
        float sheet=lerp(.19,1,smoothstep(.075,.57,compression));
        float visible=smoothstep(.07,.34,t)*(1-smoothstep(.55,1.02,t+.43*(airFilm.g-.5)));
        laceFilm*=lerp(.41+.59*sheet,sheet*visible,veil);
        float tension=smoothstep(.01,.58,compression)*smoothstep(.10,.70,energy);
        float liquid=lerp(.18,.72,tension)*(.32+.76*visible);
        float transition=lerp(liquid,.056,veil);
        // A film loses cohesion as soon as it clears the local crest.
        // Invert the short horizontal orbit before comparing heights.
        // Air above that height is represented by particles and mist.
        float2 xz=input.worldPos.xz;
        float4 nearWave=wwSurface.SampleLevel(sceneSampler,WhiteUv(xz),0);
        nearWave=wwSurface.SampleLevel(sceneSampler,WhiteUv(xz-nearWave.xz),0);
        nearWave=wwSurface.SampleLevel(sceneSampler,WhiteUv(xz-nearWave.xz),0);
        float freeboard=input.worldPos.y-(nearWave.y+wwMaterial.w);
        float ragged=freeboard+.129*(.48-tears)+.115*(.5-breakup);
        float broken=smoothstep(.047,.37,ragged);
        transition*=1-wwTransport.z*nearWave.w*(.982*broken+.017*veil);
        float old=cover*glaze*softness*scatter*laceFilm*transition;
        // The area ratio already measures thinning. Integrate extinction
        // once. Multiplying independent holes as if each were a uniform
        // filter erases the return side of the fold, especially in rain.
        float clump=.39*cellPack+.24*breakup+.37*tears;
        float tongue=smoothstep(.24,.73,clump+.10*(sheet-.55));
        float attach=1-smoothstep(.079,.46+.36*tongue,
                     freeboard+.15*(.48-tears)+.14*(.50-breakup));
        float spray=1-smoothstep(.22,.75+.46*tongue,freeboard);
        float bank=smoothstep(.00,.23,t)*(1-smoothstep(.68,.98,t+.11*curl.x));
        float thickness=lerp(.077,1.07,tongue)*lerp(.29,1,sheet)*(.45+.55*rimLight);
        float density=thickness*attach*bank*(.73+.52*cap)*(.53+.47*chop);
        float fibres=smoothstep(.26,.79,clump+.13*curl.x);
        float fog=windCloud*spray*(.015+.136*fibres)*(.58+.42*sheet);
        float depth=lerp(density,fog,veil)*scatter*support*(.42+.58*subpixel);
        float optical=1-exp2(-max(0,depth)*(.84+.33*resolve));
        float joint=max(old,optical*wwBreakup.y);
        // Leave the upper, detached shell to the volume. Retain the wet
        // membrane close to the instantaneous surface and at touchdown.
        float gap=freeboard+.098*(.47-tears)+.134*(.52-breakup);
        float root=1.-smoothstep(.035,.31+.083*tongue,gap);
        float handoff=heavy*saturate(turning.x)*wwOptions.w;
        joint*=lerp(1.,lerp(.29,1.,root)*lerp(1.,.63,veil),handoff);
        // The returning side becomes opalescent as the plunging sheet
        // opens an air pocket. Its thin liquid edge remains transmissive
        // while it cuts across the water surface. Read the same material
        // point as the foam, so a turn cannot change the time of contact.
        float2 mass=wwInjection.SampleLevel(sceneSampler,WhiteUv(xz-nearWave.xz),0);
        float unbroken=saturate((mass.x-mass.y)/max(.03,mass.x));
        float filling=unbroken*smoothstep(.027,.38,mass.x);
        float edgeHeight=freeboard+.036*(clump-.46)+.014*(curl.y-.23);
        float exposed=smoothstep(-.042,.129-.053*chop,edgeHeight);
        float waterLine=lerp(.43,1.,exposed);
        float aeration=1.-filling*(.84-.35*exposed);
        float wetWeight=lerp(.83,1.,inside)*(1.-.84*veil);
        float fraction=lerp(1.,waterLine*aeration,wetWeight*heavy);
        // Preserve a dense interior. In the transparent limit the
        // extinction of the exposed wall scales with the open fraction.
        float opt=saturate(joint*wwDevelop.y);
        float emerged=opt*fraction/max(.37,1.-.41*opt*(1.-fraction));
        // Drain the liquid sheet along the local plunge. Express the
        // modulation as optical path so subdivision and overlap preserve
        // transmission. The airborne veil has its own volume integral.
        float2 ahead=WhiteForward();
        float2 tangent=float2(-ahead.y,ahead.x);
        float2 travel=float2(dot(worldParcel.xz,tangent),dot(worldParcel.xz,ahead));
        float2 course=float2(.89*travel.x+.24*travel.y-.19*worldParcel.y,
                               .32*travel.y-.41*worldParcel.y+.172*t);
        float2 fx0=ddx(course),fy0=ddy(course);
        // Filter the pore field before nonlinear shading. Keep the
        // footprint of a compressed fold from shrinking below its rest area.
        float2 feed=course+.051*curl+.022*float2(.73,-1.)*(body-.5);
        float2 dfx=ddx(feed),dfy=ddy(feed);
        float area=max(dot(fx0,fx0),dot(fy0,fy0));
        float strain=max(dot(dfx,dfx),dot(dfy,dfy));
        float lodPad=1.12*sqrt(max(1.,(.27*area+1.4e-6)/max(1.e-9,strain)));
        float4 cells=seaFilm.SampleGrad(seaFilmWrap,feed,dfx*lodPad,dfy*lodPad);
        float span=sqrt(max(strain,.27*area));
        float resolved=(1.-smoothstep(.008,.047,max(footprint,span)))*
             (1.-smoothstep(15.,36.,range))*heavy*(1.-veil);
        float maturity=smoothstep(.24,.93,energy+.11*mass.y-.23*filling);
        // Measured channel means over the four closest mip levels.
        // The joint term offsets selection of already foamy pixels by
        // the oblique world-space membrane earlier in this pass.
        float cell=.70*(cells.r-.519)+.31*(cells.g-.354);
        float strand=cell+.15*(airFilm.r-.56)+.12*(airFilm.g-.45);
        float channel=smoothstep(-.185,.231,strand);
        float patch=2.*channel-1.;
        float fractionOpen=resolved*(.54+.46*maturity);
        float pathGain=1.+fractionOpen*(.45*patch-.098*patch*patch);
        float coverage=saturate(emerged);
        float drained=1.-exp2(log2(max(.000061,1.-coverage))*pathGain);
        emerged=lerp(emerged,drained,saturate(16.*fractionOpen));
        // Keep a cool transmitted colour in the thin lanes.
        float shoulder=clamp(1.32*(cells.b-.5)-.75*(cells.a-.5),-.55,.55);
        float3 shade=1.+float3(.089,.067,.056)*patch+.102*shoulder;
        color*=lerp(1.,shade,fractionOpen);
        cover=lerp(cover,emerged,filmGain);
        float direct=smoothstep(-.11,.22,sunDirection.y);
        color*=lerp(1,(.61+.57*cellPack+.12*hairline)*(.77+.25*direct),filmGain);
        color+=filmGain*hairline*direct*white*.12;
    }
    color*=lerp(.46,1.0,shadow);
    // D3D perspective interpolates SV_Position.w as 1 / view depth.
    return float4(ApplyDepthFog(color,rcp(max(.00001,input.pos.w)),input.worldPos),cover);
}
)WHITEWATER"
R"WHITEWATER(
// Roll the upper liquid sheet over a pocket of air. The near shoulder
// and downwind fragments share the transport velocity of the contour.
// Bound each interval by the hardware depth of the water and hull.
Texture3D<float4> wwCrownNoise : register(t58);
struct CrownRay {
    float4 pos : SV_POSITION;
    float3 localEye : TEXCOORD0;
    float3 chord : TEXCOORD1;
    float3 ray : TEXCOORD2;
    float3 up : TEXCOORD3;
    float4 state : TEXCOORD4;
    float3 face : TEXCOORD5;
    float2 forward : TEXCOORD6;
    float3 reciprocalAxis : TEXCOORD7;
};
CrownRay VSWhiteCrown(uint vertex:SV_VertexID,uint instance:SV_InstanceID) {
    WhiteSegment seg=wwLips[instance];
    CrownRay o=(CrownRay)0;
    o.pos=float4(-2,-2,0,1);
    uint site=vertex/36u;
    float f=(site&1u)?.75:.25;
    float air=(site>>1u);
    float4 end=lerp(seg.a,seg.b,f);
    float4 fall=lerp(seg.fallA,seg.fallB,f);
    float power=smoothstep(.32,.94,end.w);
    float span=length(seg.b.xz-seg.a.xz);
    float3 middle=end.xyz+float3(0,wwMaterial.w,0);
    float distanceToEye=length(middle-cameraPositionTime.xyz);
    float locality=1-smoothstep(33,69,distanceToEye);
    float activation=power*wwOptions.z*wwMaterial.x*locality*wwDevelop.y;
    activation*=saturate(turning.x)*wwBreakup.y*lerp(1,wwOptions.w,air);
    if(activation<.026 || span<.013)return o;
    float2 wind=WhiteForward();
    float2 across=float2(-wind.y,wind.x);
    float2 parcel=end.xz-wwCurrent.xy;
    float2 road=float2(dot(parcel,wind),dot(parcel,across));
    float loaded=FoamNoise2D(road*float2(.76,1.05)+float2(.079,-.17));
    float tear=FoamNoise2D(road*float2(1.87,2.18)+.89*loaded);
    float packed=smoothstep(.21,.79,.61*loaded+.39*tear);
    float gust=FoamNoise2D(road*float2(.41,.82)+float2(-.41,.11)*cameraPositionTime.w);
    float plume=smoothstep(.33,.81,.42*gust+.39*loaded+.19*tear+.19*(power-.5));
    float reach=length(fall.xz);
    float2 outAxis=normalize(fall.xz+.099*wind);
    float2 lateral=float2(-outAxis.y,outAxis.x);
    // Give each side of the crest a wet shoulder and a much thinner,
    // detached tongue. The shoulder travels up the first third of the
    // same cubic as the liquid front. The crest drops under its own tip.
    float pitch=smoothstep(.23,.92,reach-.73*fall.w);
    float jet=smoothstep(.28,.71,fall.w+.17*(packed-.5)+.09*(power-.5));
    float peak=power*turning.x*jet*(.24+.76*packed);
    float sky=plume*jet;
    float scour=saturate(.45*plume+.32*tear+.32*packed);
    float t=.264+.065*pitch+.059*scour+air*(.038+.064*sky);
    float v=1.-t;
    float3 weight=float3(3*v*v*t,3*v*t*t,t*t*t);
    float reachK=dot(weight,float3(.14,1.54,1.))-.23*v*v*v;
    float liftK=dot(weight,float3(1.52,1.03,0));
    float climb=fall.w*liftK+fall.y*weight.z-.18*v*v*v;
    middle.xz+=fall.xz*(reachK+.023+.046*(tear-.5))+wind*(air*(.052+.193*sky));
    middle.xz+=lateral*((tear-.5)*(.087+.092*air));
    middle.y+=climb*(.61+.34*scour)-.073;
    middle.y+=.052*peak+.072*(tear-.5)+air*(.059+.178*peak*plume);
    float lean=clamp(.27-.45*pitch+.33*air+.31*(tear-.5),-.52,.68);
    float3 along=float3(lateral.x,0,lateral.y);
    float3 through=normalize(float3(outAxis.x,lean,outAxis.y));
    float3 vertical=cross(along,through);
    // A finite volume even on a very short segment. Scale optical mass
    // by the actual covered length so short crossings never make beads.
    float scale=lerp(.86,1.12,packed)*(.84+.16*power);
    float3 radius=float3(.072+span*.417,.069+.267*reach,.072+.267*fall.w);
    radius*=scale*lerp(float3(1,1,1),float3(1.08,.88,.74),air);
    radius.y+=air*sky*.104;
    radius.z*=.72+.24*turning.y;
    float mass=activation*min(1.,span/max(.04,3.36*radius.x));
    mass*=lerp(turning.z*(.63+.96*scour)*(.37+.63*jet),
               turning.w*sky*(.27+.38*packed)*smoothstep(.31,.76,scour),air);
    // The breaking contour is stored in parameter space. Follow the
    // final displaced surface under this particular section of the lip,
    // including the short wave that arrives after the parent broke.
    float2 foot=middle.xz;
    float4 surface=wwSurface.SampleLevel(sceneSampler,WhiteUv(foot),0);
    surface=wwSurface.SampleLevel(sceneSampler,WhiteUv(foot-surface.xz),0);
    surface=wwSurface.SampleLevel(sceneSampler,WhiteUv(foot-surface.xz),0);
    float gap=max(0.,middle.y-(surface.y+wwMaterial.w));
    float verticalSpan=length(float2(through.y*radius.y,vertical.y*radius.z));
    // The dense sheet cannot detach from its foot. A soft limiter keeps
    // its centre below half of the support height above the local wave.
    // Wider, dilute sections can separate briefly, then give way to flight.
    float cap=verticalSpan*(.22+.21*scour+air*(.44+.22*sky));
    float rise=gap*cap/max(.001,gap+cap);
    float join=1.-smoothstep(.28*verticalSpan,.143+1.81*verticalSpan,gap);
    middle.y+=rise-gap;
    mass*=lerp(.29,1.,join)*lerp(.97,.52,air);
    mass*=smoothstep(.008,.058,mass);
    if(mass<.002)return o;
    uint side=(vertex%36u)/6u;
    uint axis=side/2u;
    const uint cornerCode[6]={0,1,2,2,1,3};
    uint n=cornerCode[vertex%6u];
    float3 corners=2.*float3(side&1u,n&1u,n>>1u)-1.;
    float3 unit=axis==0?corners:axis==1?corners.zxy:corners.yzx;
    o.face=float3(axis==0,axis==1,axis==2)*((side&1u)?1.:-1.);
    float3 start=cameraPositionTime.xyz-middle;
    o.localEye=float3(dot(start,along),dot(start,through),dot(start,vertical))/radius;
    o.chord=unit-o.localEye;
    if(dot(o.chord,o.face)<=.000001){o.pos=float4(-2,-2,0,1);return o;}
    float3 offset=radius*unit;
    float3 position=middle+along*offset.x+through*offset.y+vertical*offset.z;
    float3 viewP=mul(float4(WorldCurvatureRenderPoint(position),1),view).xyz;
    o.pos=mul(float4(viewP,1),projection);
    float z=mul(float4(middle,1),view).z-length(radius)-.026;
    float4 guard=mul(float4(0,0,max(.01,z),1),projection);
    o.pos.z=o.pos.w*saturate(guard.z/max(.001,guard.w));
    o.up=float3(0,through.y,vertical.y);
    o.ray=position-cameraPositionTime.xyz;
    o.state=float4(mass,air,scour,1./max(.062,radius.z));
    o.forward=wind;
    o.reciprocalAxis=rcp(radius);
    return o;
}
float4 PSWhiteCrown(CrownRay i):SV_TARGET0 {
    // Intersect an ellipsoid inside the exit face. Retain only the
    // interval in front of the water, terrain or vessel on this ray.
    clip(dot(i.chord,i.face)-.000001);
    float inv=rsqrt(max(1.e-8,dot(i.chord,i.chord)));
    float3 dir=i.chord*inv;
    float mid=-dot(i.localEye,dir);
    float3 closest=i.localEye+dir*mid;
    float span2=1.-dot(closest,closest);
    clip(span2);
    float halfSpan=sqrt(max(0,span2));
    float scale=length(i.ray)*inv;
    float z=mul(float4(i.ray,0),view).z*inv;
    uint w,h;
    depthTexture.GetDimensions(w,h);
    float raw=depthTexture.Load(int3(i.pos.xy,0)).r;
    float solid=ViewDepthFromHardwareDepth(raw,i.pos.xy/float2(w,h));
    float begin=max(0.,mid-halfSpan);
    float finish=min(mid+halfSpan,solid/max(.0001,z));
    clip(finish-begin-.002);
    float aperture=smoothstep(.64,3.39,finish*scale);
    float air=i.state.y;
    float3 direction=i.ray*inv;
    float3 centre=cameraPositionTime.xyz+direction*(.5*(finish+begin));
    clip(WaterInteriorClipDistance(centre));
    // Coherent world noise runs through adjoining cross-sections. The
    // fragment phase does not depend on the contour or append order.
    float3 wind=float3(i.forward.x,0,i.forward.y);
    float3 across=float3(-i.forward.y,0,i.forward.x);
    float3 up=float3(0,1,0);
    float3 drift=float3(wwCurrent.x,0,wwCurrent.y)+
          (wind*(.24+1.09*air)+up*(.21+.49*air))*cameraPositionTime.w;
    float3x3 basis=float3x3(.64*wind-.52*up,1.27*across+.23*wind,1.52*up-.51*across);
    float3 offset=mul(basis,cameraPositionTime.xyz-drift);
    float3 advance=mul(basis,direction);
    float lod=clamp(log2(max(.25,.092*mid*scale)),0.,2.64);
    float spacing=(finish-begin)*.20;
    // Optical distance through one ray interval in units of log(2).
    // Include density and near-camera fade in the lighting integral too.
    float opticalStep=1.44269504*spacing*scale*i.state.w*i.state.x*aperture;
    float opacity=0,shine=0;
    [loop] for(int j=0;j<5;++j) {
        float t=begin+(j+.5)*spacing;
        float3 p=i.localEye+t*dir;
        float3 tc=offset+advance*t;
        float4 broad=wwCrownNoise.SampleLevel(seaFilmWrap,tc,lod);
        float3 bend=float3(broad.g-broad.a,broad.r-broad.b,broad.b-broad.g);
        float4 fleck=wwCrownNoise.SampleLevel(seaFilmWrap,tc.yzx*2.17+.39*bend,lod+.75);
        float eddy=.42*(broad.r-broad.b)+.68*(broad.g-broad.a);
        float spray=.68*fleck.a+.36*fleck.g+.17*fleck.r-.15*fleck.b;
        // Open cylindrical cross-section. The lip curls underneath on
        // the forward side only. The shared material perturbs its radius,
        // leaving coherent open spaces between foam strands.
        float2 radial=float2(p.y+.065+.12*bend.y+.058*p.x,
                             p.z+.21+.17*eddy-.048*p.x);
        radial*=float2(1.04,1.21);
        float rr=sqrt(max(.001,dot(radial,radial)));
        float2 axis=radial/rr;
        float3 shellN=float3(.066*p.x+.058*axis.x,1.04*axis.x,1.21*axis.y);
        float crestRadius=.705+.119*eddy+.134*(spray-.51)-.092*p.x*p.x;
        float shellDistance=rr-crestRadius;
        float fibre=saturate(.57*broad.r+.33*fleck.g+.39*fleck.a-.18*broad.b);
        float bead=smoothstep(.32,.73,spray+.41*eddy+.18*(fibre-.46));
        float torn=smoothstep(.34,.72,.41*spray+.53*fibre+.48*eddy+.13*i.state.z-.116*air);
        float turn=smoothstep(-.31,.63,axis.x);
        float base=smoothstep(-.24-.56*turn,.09-.39*turn,axis.y+.17*eddy);
        float skin=.081+.094*torn+.061*bead-.037*air;
        float halfStep=max(.034,.5*spacing*abs(dot(shellN,dir)));
        // Integrate the finite thickness across this ray interval. This
        // avoids losing a wet edge between two steps at grazing angles.
        float lower=max(-skin,shellDistance-halfStep);
        float upper=min( skin,shellDistance+halfStep);
        float weight=saturate((upper-lower)/max(.001,2.*halfStep));
        float endFade=smoothstep(.014,.31,1.-dot(p,p));
        float roof=saturate(.12+.71*torn+.63*bead);
        float opening=smoothstep(.21,.66,fibre+.18*(spray-.49)+.34*eddy);
        float layer=base*weight*endFade;
        float rho=layer*(.27+2.03*roof)*(.114+1.14*opening);
        float3 normalD=shellN*i.reciprocalAxis;
        float3 unitN=normalD*rsqrt(max(.001,dot(normalD,normalD)));
        float NoV=-dot(shellN,dir)*rsqrt(max(.000001,dot(normalD,normalD)*scale*scale));
        float outer=smoothstep(-.31,.28,NoV);
        float exposed=saturate(.41+.61*dot(unitN,i.up));
        float silver=smoothstep(.56,.92,1.-saturate(abs(NoV)));
        float underside=saturate(.091+.21*opening+.15*bead-.12*turn);
        float skinLight=.11+.47*exposed+.21*bead+.173*silver+.33*(fibre-.42)+.33*eddy;
        float localLight=saturate(lerp(underside,skinLight,outer)+.094*air);
        // Exact extinction per interval. The arriving light is the
        // fraction absorbed here times transmission up to this point.
        float visible=(1.-opacity)*(1.-exp2(-rho*opticalStep));
        opacity+=visible;
        shine+=visible*localLight;
    }
    clip(opacity-.00399201);
    float3 white=NaturalCrestWhitewaterColor();
    float light=shine/max(.0001,opacity);
    float day=smoothstep(-.14,.26,sunDirection.y);
    float3 wet=lerp(float3(.036,.109,.159),float3(.44,.62,.71),smoothstep(.16,.59,light));
    float3 froth=white*lerp(wet,float3(1.53,1.57,1.65),smoothstep(.39,.88,light));
    froth*=lerp(.36,1.04,day)*(.85+.21*i.state.z+.072*air);
    return float4(froth,opacity);
}
)WHITEWATER";
