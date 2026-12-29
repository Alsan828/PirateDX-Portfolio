#pragma once
// Independent native-resolution middle clouds. Low-cloud sunlight, support
// and colour history never consume this field.
inline constexpr const char* kCloudVolumeMiddleShader = R"CVMIDDLE(
float2 MiddleCloudBounds()
{
    float selected=cloudHighDistanceControls.w>0.0f
        ? 3000.0f*cloudHighDistanceControls.w+(cloudMiddleLayer.y-240.0f) : cloudMiddleLayer.y;
    float bottom=max(selected,CloudVolumeBounds().y+24.0f);
    return float2(bottom,bottom+cloudMiddleLayer.z);
}
bool MiddleCloudSlotEnabled()
{
    // Density/amount fade clouds without moving the reserved height slot.
    return LegacyCloudMode() && cloudMiddleLayer.x>.5f && volumetricCloudParams0.x>.0001f;
}
float MiddleCloudHighAltitude(float originalAltitude)
{
    if(!MiddleCloudSlotEnabled()) return originalAltitude;
    float2 bounds=MiddleCloudBounds();
    float lift=bounds.x-cloudMiddleLayer.y;
    // Preserve the original high/middle spacing as both rise. A high manual
    // middle base may need additional clearance; never compress either layer.
    return max(originalAltitude+lift,bounds.y+40.0f);
}
bool MiddleCloudEnabled()
{
    // Existing diagnostic views continue to describe the accepted low layer.
    return MiddleCloudSlotEnabled() && cloudMiddleLayer.w>0.0f &&
        cloudMiddleShape.y>0.0f &&
        cloudDiagnosticParams.x<.5f && cloudRegimeDebugParams.x<.5f;
}
void CloudCurvedLayerIntervals(float2 uv,float hardwareDepth,out float2 low,out float2 middle)
{
    float3 origin=cameraPositionTime.xyz,ray=WorldRayFromUv(uv);
    float limit=CloudVolumeMaxDistance();
    if(hardwareDepth<1.0f) limit=min(limit,length(ViewPositionFromHardwareDepth(hardwareDepth,uv)));
    low=WorldCurvatureCloudViewInterval(origin,ray,CloudVolumeBounds(),limit);
    middle=WorldCurvatureCloudViewInterval(origin,ray,MiddleCloudBounds(),limit);
}
bool CloudCurvedLayersNeedOrderedTrace(float2 uv,float hardwareDepth)
{
    if(!WorldCurvatureEnabled() || !MiddleCloudEnabled()) return false;
    float2 low,middle;CloudCurvedLayerIntervals(uv,hardwareDepth,low,middle);
    return low.y>low.x && middle.y>middle.x && low.x<middle.y && middle.x<low.y;
}
bool MiddleCloudBehindLow(float2 uv,float hardwareDepth)
{
    if(!WorldCurvatureEnabled()) return WorldRayFromUv(uv).y>=0.0f;
    float2 low,middle;CloudCurvedLayerIntervals(uv,hardwareDepth,low,middle);
    return middle.x>=low.x;
}
uint MiddleCloudHash(uint value)
{
    value^=value>>16; value*=0x7feb352du;
    value^=value>>15; value*=0x846ca68bu;
    return value^(value>>16);
}
float MiddleCloudShapeEnhancementStrength()
{
    return cloudMiddleDetail0.x>.5f ? saturate(cloudMiddleDetail0.y) : 0.0f;
}
struct MiddleCloudGroup
{
    uint seed;
    float2 center;
    float2 radius;
    float rank;
    float height;
    float halfDepth;
};
MiddleCloudGroup MiddleCloudGroupAt(int2 cell,float cellWidth)
{
    uint seed=(uint)cell.x*0x8da6b343u ^ (uint)cell.y*0xd8163841u ^ 0xcb1ab31fu;
    uint a=MiddleCloudHash(seed), b=MiddleCloudHash(seed^0x9e3779b9u);
    uint c=MiddleCloudHash(seed^0x85ebca6bu);
    float4 layout=float4(a&65535u,a>>16,b&65535u,b>>16)/65535.0f;
    MiddleCloudGroup group;
    group.seed=seed;
    group.center=(float2(cell)+.40f+.20f*layout.xy)*cellWidth;
    group.radius=(.22f+.10f*layout.zw)*cellWidth;
    group.rank=.04f+.92f*float(c&65535u)/65535.0f;
    // A per-group enclosing vertical range, not the surface of a flat disc.
    group.halfDepth=.20f+.12f*float(c>>24)/255.0f;
    float margin=group.halfDepth+.04f;
    group.height=margin+(1.0f-2.0f*margin)*float((c>>16)&255u)/255.0f;
    return group;
}
float MiddleCloudPuffInterior(MiddleCloudGroup group,float2 radial,float h,float stratus)
{
    // Both cloud types keep true 3D shoulders. Wet weather widens these
    // shoulders instead of replacing them with a smooth elliptical sheet.
    // Two smaller peripheral lobes break up the outer silhouette at a scale
    // that remains visible after distant texture mip filtering.
    float interior=-1000000.0f;
    float enhancement=MiddleCloudShapeEnhancementStrength();
    [unroll] for(int lobe=0;lobe<5;++lobe)
    {
        uint bits=MiddleCloudHash(group.seed^((uint(lobe)+1u)*0x9e3779b9u));
        uint verticalBits=MiddleCloudHash(bits^0x68bc21ebu);
        float4 variation=float4(bits&255u,(bits>>8)&255u,(bits>>16)&255u,bits>>24)/255.0f;
        float2 center;
        float2 radius;
        float height,halfDepth;
        if(lobe<3)
        {
            center=lobe==0?float2(-.27f,-.13f):
                (lobe==1?float2(.25f,-.18f):float2(.03f,.29f));
            center+=(variation.xy-.5f)*.08f;
            radius=(.23f+.10f*variation.zw)*lerp(1.0f,1.55f,stratus);
            height=group.height+(float(verticalBits&65535u)/65535.0f-.5f)*.28f*group.halfDepth;
            halfDepth=(.60f+.10f*float(verticalBits>>16)/65535.0f)*
                lerp(1.0f,.68f,stratus)*group.halfDepth;
        }
        else
        {
            center=(lobe==3?float2(.53f,.36f):float2(-.51f,.28f))+(variation.xy-.5f)*.10f;
            radius=(.10f+.05f*variation.zw)*lerp(1.0f,1.25f,stratus);
            height=group.height+(float(verticalBits&65535u)/65535.0f-.5f)*.70f*group.halfDepth;
            halfDepth=(.22f+.08f*float(verticalBits>>16)/65535.0f)*group.halfDepth;
        }
        [branch] if(enhancement>0.0f)
        {
            if(lobe<3) radius*=lerp(1.0f,cloudMiddleDetail0.z,enhancement);
            float offset=(height-group.height)/group.halfDepth;
            offset*=lerp(1.0f,cloudMiddleDetail0.w,enhancement);
            height=group.height+offset*group.halfDepth;
            // Broad positive displacement <= .30 and fine <= .10. Keep
            // every modified lobe inside .98 of the original vertical box,
            // including its sqrt(1.40) displaced surface. Original lobes
            // already fit in .969, so this cap is continuous at zero blend.
            float maxHalfDepth=(.98f-abs(offset))*group.halfDepth/1.1832159566f;
            halfDepth=min(halfDepth,maxHalfDepth);
        }
        float3 local=float3((radial-center)/radius,(h-height)/halfDepth);
        interior=max(interior,1.0f-dot(local,local));
    }
    return interior;
}
bool MiddleCloudRayHitsBox(float3 origin,float3 ray,float2 interval,float3 lo,float3 hi)
{
    [unroll] for(int axis=0;axis<3;++axis)
    {
        if(ray[axis]==0.0f)
        {
            if(origin[axis]<lo[axis] || origin[axis]>hi[axis]) return false;
        }
        else
        {
            float a=(lo[axis]-origin[axis])/ray[axis];
            float b=(hi[axis]-origin[axis])/ray[axis];
            interval.x=max(interval.x,min(a,b));
            interval.y=min(interval.y,max(a,b));
        }
    }
    return interval.x<=interval.y;
}
bool MiddleCloudRayMayHit(float3 origin,float3 ray,float2 interval,float2 bounds)
{
    // Only reject support that the density field below makes exactly zero.
    // Weather is never approximated by one sample for an entire group.
    float cellWidth=1200.0f*cloudMiddleShape.z;
    float2 windOffset=lowCloudWindParams.xy*56.0f;
    float2 advected=origin.xz-windOffset;
    float2 start=advected+ray.xz*interval.x, end=advected+ray.xz*interval.y;
    if(cellWidth<600.0f || cellWidth>2400.0f ||
        !all(abs(origin)<=65536.0f) || !all(abs(windOffset)<=65536.0f) ||
        !all(abs(advected)<=65536.0f) || !all(abs(start)<=65536.0f) ||
        !all(abs(end)<=65536.0f)) return true;
    int2 cell=(int2)floor(start/cellWidth);
    int2 direction=int2(ray.x<0.0f?-1:1,ray.z<0.0f?-1:1);
    float2 boundary=(float2(cell)+float2(ray.x<0.0f?0:1,ray.z<0.0f?0:1))*cellWidth;
    float2 next=float2(ray.x==0.0f?1e20f:(boundary.x-advected.x)/ray.x,
        ray.z==0.0f?1e20f:(boundary.y-advected.y)/ray.z);
    float2 stride=float2(ray.x==0.0f?1e20f:cellWidth/abs(ray.x),
        ray.z==0.0f?1e20f:cellWidth/abs(ray.z));
    [loop] for(int visit=0;visit<16;++visit)
    {
        MiddleCloudGroup group=MiddleCloudGroupAt(cell,cellWidth);
        // The one-unit expansion is conservative against float slab rounding.
        // Ellipses stay at least .08 cell widths inside their own cell.
        float span=bounds.y-bounds.x;
        float3 lo=float3(group.center.x-group.radius.x,
            bounds.x+span*(group.height-group.halfDepth),group.center.y-group.radius.y);
        float3 hi=float3(group.center.x+group.radius.x,
            bounds.x+span*(group.height+group.halfDepth),group.center.y+group.radius.y);
        if(MiddleCloudRayHitsBox(float3(advected.x,origin.y,advected.y),ray,interval,
            lo-1.0f,hi+1.0f)) return true;
        float crossing=min(next.x,next.y);
        if(crossing>interval.y) return false;
        if(next.x<=crossing) {cell.x+=direction.x;next.x+=stride.x;}
        if(next.y<=crossing) {cell.y+=direction.y;next.y+=stride.y;}
    }
    // Uncertain/extended rays keep the complete original quadrature.
    return true;
}
float SampleMiddleCloudDensity(float3 p, float footprint, float2 bounds)
{
    float span=bounds.y-bounds.x;
    if(span<=0.0f || p.y<=bounds.x || p.y>=bounds.y) return 0.0f;
    float cameraDistance=length(p-cameraPositionTime.xyz);
    float2 distanceLod=CloudDistanceLodBlend(cameraDistance);
    float distanceBias=.75f*distanceLod.x+1.25f*distanceLod.y;
    float distanceFine=(1.0f-.5f*distanceLod.x)*(1.0f-distanceLod.y);
    float2 advected=p.xz-lowCloudWindParams.xy*56.0f;
    float size=cloudMiddleShape.z;
    float cellWidth=1200.0f*size;
    MiddleCloudGroup group=MiddleCloudGroupAt((int2)floor(advected/cellWidth),cellWidth);
    float2 radial=(advected-group.center)/group.radius;
    float radiusSquared=dot(radial,radial);
    // Large, true-blue gaps: no weather/noise/light work outside a group.
    if(radiusSquared>=1.0f) return 0.0f;
    float h=(p.y-bounds.x)/span;
    // Positive base/detail displacement remains at most .40. Original
    // lobes fit within .969 of the enclosing half-depth; enhanced lobes
    // are capped within .98. The original DDA box stays conservative.
    if(abs(h-group.height)>group.halfDepth+.01f) return 0.0f;
    ResolvedCloudField weather=ResolveAuthoritativeCloudField(p.xz);
    float presence=smoothstep(.02f,.16f,weather.coverage)*
        smoothstep(.16f,.34f,weather.moisture);
    if(presence<=0.0f) return 0.0f;
    // The material value allocates a sparse share of the common weather
    // coverage. It is not a second complete layer with a positive amount floor.
    float amount=saturate(cloudMiddleLayer.w*saturate(weather.coverage)*1.8f);
    float admission=smoothstep(group.rank-.04f,group.rank+.04f,amount);
    if(admission<=0.0f) return 0.0f;
    float stratus=.65f*smoothstep(.46f,.84f,weather.moisture)*
        smoothstep(.34f,.82f,weather.coverage);
    int type=(int)(cloudMiddleShape.x+.5f);
    if(type==1) stratus=0.0f;
    if(type==2) stratus=1.0f;
    float puff=MiddleCloudPuffInterior(group,radial,h,stratus);
    // No morphology bypasses the 3D body or its surface detail. A bounded
    // positive perturbation cannot revive support below this threshold.
    if(puff<-.401f) return 0.0f;
    // About 53 world units per vertical broad-noise cell. The old .65 scale
    // crossed less than one cell through a cloud and reinforced flat slices.
    // Move the texture with the cloud volume, rather than sampling new slices
    // of fixed world noise as the entire height slot rises above low clouds.
    float textureY=p.y-(bounds.x-cloudMiddleLayer.y);
    float3 q=float3(advected.x/(1.3f*size),textureY*1.5f,advected.y/(1.3f*size));
    float lod=max(0.0f,log2(max(footprint*(64.0f/320.0f)*max(1.5f,1.0f/(1.3f*size)),1.0f)));
    lod=CloudNoiseLod(lod+distanceBias);
    float4 shape=cloudBaseNoise.SampleLevel(cloudNoiseSampler,q/320.0f+float3(.41f,.13f,.79f),lod);
    float enhancement=MiddleCloudShapeEnhancementStrength();
    float interior;
    [branch] if(enhancement>0.0f)
        interior=puff+((shape.g-.5f)*.36f+(shape.b-.5f)*.24f)*
            lerp(1.0f,cloudMiddleDetail1.x,enhancement);
    else
        interior=puff+(shape.g-.5f)*.36f+(shape.b-.5f)*.24f;
    // A 128-unit tile carries resolvable 32/16-unit boundary features. Use
    // the mip filter once; the old extra fade removed nearly all detail on
    // grazing rays even while the cloud silhouette remained clearly visible.
    float detailSize=1.0f;
    [branch] if(enhancement>0.0f) detailSize=lerp(1.0f,cloudMiddleDetail1.z,enhancement);
    float detailLod;
    [branch] if(enhancement>0.0f)
        detailLod=max(0.0f,log2(max(footprint*(32.0f/128.0f)/detailSize,1.0f)));
    else
        detailLod=max(0.0f,log2(max(footprint*(32.0f/128.0f),1.0f)));
    detailLod=CloudNoiseLod(detailLod+distanceBias);
    float fineWeight=(1.0f-smoothstep(2.0f,4.0f,detailLod))*distanceFine;
    // Enhanced erosion can remove up to .39. Evaluate it until .74,
    // where even the CPU proxy's .018 inset leaves the body ramp saturated.
    // Keep the original .60 cutoff when the enhancement is disabled.
    float detailUpper=enhancement>0.0f ? .74f : .60f;
    [branch] if(fineWeight>0.0f && interior>-.101f && interior<detailUpper)
    {
        float3 detailCoordinate;
        [branch] if(enhancement>0.0f)
            detailCoordinate=float3(advected.x,textureY,advected.y)/(128.0f*detailSize)+float3(.31f,.61f,.17f);
        else
            detailCoordinate=float3(advected.x,textureY,advected.y)/128.0f+float3(.31f,.61f,.17f);
        float4 detail=cloudDetailNoise.SampleLevel(cloudNoiseSampler,detailCoordinate,detailLod);
        float cellular=dot(detail.rgb,float3(.60f,.30f,.10f));
        [branch] if(enhancement>0.0f)
        {
            float original=(detail.a-.5f)*.20f-(1.0f-cellular)*.12f;
            float enhanced=min((detail.a-.5f)*.20f*cloudMiddleDetail1.y-
                (1.0f-cellular)*.12f*cloudMiddleDetail1.w,.10f);
            interior+=lerp(original,enhanced,enhancement)*fineWeight;
        }
        else
            interior+=((detail.a-.5f)*.20f-(1.0f-cellular)*.12f)*fineWeight;
    }
    float body=smoothstep(0.0f,.32f,interior)*lerp(1.0f,.65f,stratus);
    float support=smoothstep(0.0f,.22f,1.0f-radiusSquared)*admission;
    float distanceFade=1.0f-smoothstep(CloudVolumeFadeStart(),CloudVolumeMaxDistance(),cameraDistance);
    return body*presence*support*smoothstep(0.0f,.15f,cloudMiddleLayer.w)*
        cloudMiddleShape.y*distanceFade;
}
)CVMIDDLE"
R"CVMIDDLE(
float MiddleCloudLightOpticalDepth(float3 p,float3 light,float footprint,float2 bounds,int count,
    float enhancement,out float2 nearSample)
{
    float2 interval=CloudSlabInterval(p,light,bounds,1200.0f);
    float distance=max(interval.y,0.0f);
    float stepSize=distance/float(count);
    float tau=0.0f;
    nearSample=0.0f;
    // The light budget always supplies at least two nodes. Eight world units
    // is the existing low-cloud near-node cap, reused as a quadrature scale.
    float nearSpan=min(8.0f,distance/float(count*count));
    float focus=enhancement*cloudMiddleLighting1.w;
    uint candidates=0xffffffffu;
    [branch] if(atmosphereCutMeta.x>.5f && !WorldCurvatureEnabled())
        candidates=CloudCutRayCandidates(p,light,1200.0f);
    [branch] if(focus<=0.0f)
    {
        // Preserve the accepted node positions, footprints and tau arithmetic.
        [loop] for(int i=0;i<count;++i)
        {
            float3 samplePosition=p+light*((float(i)+.5f)*stepSize);
            float density=SampleMiddleCloudDensity(samplePosition,max(footprint,stepSize*.25f),bounds);
            [branch] if(density>0.0f && atmosphereCutMeta.x>.5f && candidates!=0u)
                density*=AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(samplePosition),candidates);
            if(i==0) nearSample=float2(density,saturate(nearSpan/max(stepSize,.00001f)));
            tau+=density*.028f*stepSize;
        }
        return tau;
    }
    [loop] for(int i=0;i<count;++i)
    {
        float u=max(float(i-1),0.0f)/float(count-1);
        float v=float(i)/float(count-1);
        float focusedStart=i==0 ? 0.0f : nearSpan+(distance-nearSpan)*u*u;
        float focusedEnd=i==0 ? nearSpan : nearSpan+(distance-nearSpan)*v*v;
        float start=lerp(float(i)*stepSize,focusedStart,focus);
        float end=lerp(float(i+1)*stepSize,focusedEnd,focus);
        float intervalSize=max(end-start,0.0f);
        float sampleDistance=(start+end)*.5f;
        float3 samplePosition=p+light*sampleDistance;
        float density=SampleMiddleCloudDensity(samplePosition,max(footprint,intervalSize*.25f),bounds);
        [branch] if(density>0.0f && atmosphereCutMeta.x>.5f && candidates!=0u)
            density*=AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(samplePosition),candidates);
        if(i==0)
            nearSample=float2(density,saturate(nearSpan/max(2.0f*sampleDistance,.00001f)));
        // Adjacent blended intervals still cover the complete original ray.
        tau+=density*.028f*intervalSize;
    }
    return tau;
}
)CVMIDDLE"
R"CVMIDDLE(
CloudOptics IntegrateMiddleCloudOptics(float2 uv,float hardwareDepth)
{
    CloudOptics result;
    result.scatteringTransmittance=float4(0,0,0,1);
    result.metadata=0;
    if(!MiddleCloudEnabled()) return result;
    float2 bounds=MiddleCloudBounds();
    if(bounds.y<=bounds.x) return result;
    float3 origin=cameraPositionTime.xyz,ray=WorldRayFromUv(uv);
    float limit=CloudVolumeMaxDistance();
    if(hardwareDepth<1.0f) limit=min(limit,length(ViewPositionFromHardwareDepth(hardwareDepth,uv)));
    bool curvedView=WorldCurvatureEnabled();
    float2 interval=curvedView ? WorldCurvatureCloudViewInterval(origin,ray,bounds,limit) :
        CloudSlabInterval(origin,ray,bounds,limit);
    float distance=interval.y-interval.x;
    if(distance<=0.0f) return result;
    // The DDA proves empty space only along a straight physical ray. Curved
    // views still reject each empty group inside SampleMiddleCloudDensity.
    if(!curvedView && !MiddleCloudRayMayHit(origin,ray,interval,bounds)) return result;
    int quality=clamp(((int)(cloudDiagnosticParams.w+.5f)>>5)&3,0,2);
    float2 splits=CloudDistanceLodSplits();
    float3 starts=max(interval.x,float3(0,splits));
    float3 lengths=max(min(interval.y,float3(splits,limit))-starts,0.0f);
    int3 counts=CloudTierViewBudgets(lengths,quality,false,true);
    int count=counts.x+counts.y+counts.z;
    int3 sunCounts=CloudTierLightBudgets(quality,false);
    float3 steps=lengths/max(float3(counts),1.0f);
    uint width,height;depthTexture.GetDimensions(width,height);
    float3 light=normalize(cloudLightDirection.xyz+float3(.00001f,0,0));
    float cosine=dot(ray,light);
    float enhancement=MiddleCloudEnhancementStrength();
    float4 phases=MiddleCloudPhases(cosine,enhancement);
    float3 direct=max(cloudLightColorIntensity.rgb*cloudLightColorIntensity.a,0.0f);
    float3 color=0;float transmittance=1,moment=0;
    uint candidates=0xffffffffu;
    [branch] if(atmosphereCutMeta.x>.5f && !curvedView)
        candidates=CloudCutRayCandidates(origin,ray,CloudVolumeMaxDistance());
    // Stable midpoint quadrature at native resolution. No middle-cloud sample
    // or representative distance enters the accepted low-cloud colour history.
    [loop] for(int i=0;i<count;++i)
    {
        int tier=i<counts.x ? 0 : (i<counts.x+counts.y ? 1 : 2);
        int previousCount=tier==0 ? 0 : (tier==1 ? counts.x : counts.x+counts.y);
        float stepSize=steps[tier];
        float t=starts[tier]+(float(i-previousCount)+.5f)*stepSize;
        float3 p=CloudCurvaturePhysicalPoint(origin+ray*t);
        float footprint=max(CloudTierFilterStep(t,steps,quality)*.35f,t*2.0f/max(float(height),1.0f));
        float density=SampleMiddleCloudDensity(p,footprint,bounds);
        [branch] if(density>0.0f && atmosphereCutMeta.x>.5f && candidates!=0u)
            density*=AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(p),candidates);
        if(density<=.0001f) continue;
        float tau=0.0f;
        float2 nearSample=float2(density,0);
        if(any(direct>0.0f))
            tau=MiddleCloudLightOpticalDepth(p,light,footprint,bounds,sunCounts[tier],enhancement,nearSample);
        float h=saturate((p.y-bounds.x)/(bounds.y-bounds.x));
        float3 lighting=MiddleCloudLighting(density,nearSample,h,tau,stepSize,phases,direct,enhancement);
        [branch] if(beamCloudEndIntensity.w>0.0f) lighting+=CloudBeamLocalRadiance(CloudCurvatureEffectPoint(p));
        float segmentT=exp(-density*.028f*stepSize);
        float weight=transmittance*(1.0f-segmentT);
        color+=lighting*weight;moment+=t*weight;transmittance*=segmentT;
        if(transmittance<.01f) break;
    }
    result.scatteringTransmittance=float4(color,transmittance);
    result.metadata=float4(1.0f-transmittance,moment,1,1);
    return result;
}
)CVMIDDLE";
