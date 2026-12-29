#pragma once
inline constexpr const char* kCloudVolumeTemporalShader = R"CVOLUME(
cbuffer CloudSamplingConstants : register(b10)
{
    float4 cloudSubpixelJitter; // current.xy, previous.zw; offsets in cloud-target texels
};
Texture2D<float4> volumeHistoryOptics : register(t12);
Texture2D<float4> volumeHistoryMetadata : register(t13);
Texture2D<float> towerSurfaceSunMap : register(t5);

// Project from a shared world plane so moving the camera cannot drag the
// shadow pattern across the receiver. HLSL computes the same origin on both
// the producing and consuming passes; the texture contains Beer transmission.
float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p);
float2 TowerSunMapCenter(float3 toSun,float base)
{
    const float texel=32.0f;
    float2 center=cameraPositionTime.xz+toSun.xz*(base/max(toSun.y,.045f));
    return floor(center/texel+.5f)*texel;
}
float TowerSunMapTrace(float2 uv)
{
    float3 toSun=normalize(cloudLightDirection.xyz);
    float2 bounds=CloudLayerBounds();
    float2 worldXZ=TowerSunMapCenter(toSun,bounds.x)+(uv-.5f)*3072.0f;
    float3 root=float3(worldXZ.x,bounds.x,worldXZ.y);
    float span=min((CloudVolumeBounds().y-bounds.x)/max(toSun.y,.045f),CloudVolumeMaxDistance());
    if(span<=0.0f)return 1.0f;
    int steps=clamp((int)ceil(span/38.0f),16,80);
    float ds=span/float(steps);
    float footprint=max(8.0f,.24f*ds);
    float tau=0.0f;
    [loop] for(int i=0;i<steps;++i) {
        float3 p=root+toSun*((i+.5f)*ds);
        float h,offset,fine;
        float4 structure,relief;
        float density=SampleVolumeDensity(p,footprint,float2(-1,-1),-1.0f,false,h,structure,relief,offset,fine);
        if(density>0.0f && atmosphereCutMeta.x>.5f)
            density*=AtmosphereCutDensityMasked(CloudCurvatureEffectPoint(p),0xffffffffu);
        tau+=density*VolumeExtinction()*ds;
        if(tau*cloudMaterialLighting.x>=12.0f)break;
    }
    return exp(-min(12.0f,tau*cloudMaterialLighting.x));
}
// The projected field contains point estimates of Beer transmission every 32
// world units. Integrate transmission, never density or the receiver's RGB.
// The nine bilinear taps span the pixel footprint, sunlight's angular radius
// and the unresolved shadow caster cells seen through the sea mist.
float TowerSeaFogTransmission(float2 uv,float radius)
{
    float2 x=float2(radius/96.0f,0.0f), y=x.yx;
    float center=towerSurfaceSunMap.SampleLevel(sceneSampler,uv,0);
    float axes=towerSurfaceSunMap.SampleLevel(sceneSampler,uv+x,0)
              +towerSurfaceSunMap.SampleLevel(sceneSampler,uv-x,0)
              +towerSurfaceSunMap.SampleLevel(sceneSampler,uv+y,0)
              +towerSurfaceSunMap.SampleLevel(sceneSampler,uv-y,0);
    float corners=towerSurfaceSunMap.SampleLevel(sceneSampler,uv+x+y,0)
                 +towerSurfaceSunMap.SampleLevel(sceneSampler,uv+x-y,0)
                 +towerSurfaceSunMap.SampleLevel(sceneSampler,uv-x+y,0)
                 +towerSurfaceSunMap.SampleLevel(sceneSampler,uv-x-y,0);
    // Separable weights (.35,.30,.35) place the outer bilinear pairs between
    // taps one and two, giving a monotone five-texel reconstruction kernel.
    return center*.09f+axes*.105f+corners*.1225f;
}
float3 ApplyTowerSurfaceSun(float3 radiance,float2 uv,float depth)
{
    bool showMap=cloudRegimeDebugParams.y==12.0f;
    if(cloudRegimeDebugParams.y!=11.0f && !showMap)return radiance;
    if(depth>=1.0f)return radiance;
    float3 viewPosition=ViewPositionFromHardwareDepth(depth,uv);
    float3 p=WorldCurvaturePhysicalPoint(mul(float4(viewPosition,1.0f),inverseView).xyz);
    return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p);
}
float3 ApplyMetricTowerSurfaceSun(float3 radiance,float2 uv,float depth,float3 ray,
    float seaRange,float seaBlend,float opticalSeaDistance)
{
    if(depth>=1.f && seaBlend<=0.f)return radiance;
    float3 viewPosition=ViewPositionFromHardwareDepth(depth,uv);
    float3 p=WorldCurvaturePhysicalPoint(mul(float4(viewPosition,1.f),inverseView).xyz);
    [branch] if(seaBlend>0.f){
        // The light field uses the unbent sea plane and its world XZ. Evaluate
        // the same receiver through the overlap and beyond the former mesh.
        float3 ocean=cameraPositionTime.xyz+ray*seaRange;
        ocean.y=0.f;
        p=lerp(p,ocean,depth<1.f ? seaBlend : 1.f);
        viewPosition.z=opticalSeaDistance*dot(ray,curvatureForwardCoverage.xyz);
    }
    return ApplyTowerSurfaceSunReceiver(radiance,uv,viewPosition,p);
}
float3 ApplyTowerSurfaceSunReceiver(float3 radiance,float2 uv,float3 viewPosition,float3 p)
{
    bool showMap=cloudRegimeDebugParams.y==12.f;
    if(cloudRegimeDebugParams.y!=11.f && !showMap)return radiance;
    float3 toSun=normalize(cloudLightDirection.xyz);
    float base=CloudLayerBounds().x;
    float2 projected=p.xz+toSun.xz*((base-p.y)/max(toSun.y,.045f));
    float2 mapUv=(projected-TowerSunMapCenter(toSun,base))/3072.0f+.5f;
    float edge=min(min(mapUv.x,mapUv.y),min(1.0f-mapUv.x,1.0f-mapUv.y));
    float receiverGate=(1.f-smoothstep(base-8.f,base,p.y))*smoothstep(.045f,.095f,toSun.y);
    float seaMist=saturate(atmosphereSkyParams3.x);
    float fogTravel=saturate((viewPosition.z-fogParams.x)/max(fogParams.y-fogParams.x,.001f));
    float nearWater=1.0f-smoothstep(4.0f,20.0f,abs(p.y));
    float mistPath=seaMist*fogTravel*nearWater*saturate(fogParams.w);
    float marine=smoothstep(.27f,.72f,mistPath)*smoothstep(65.f,175.f,cameraPositionTime.y-p.y);
    float coverage=smoothstep(.01f,.065f,edge);
    [branch] if(marine>0.f && edge<.065f){
        // A measured edge texel is still a valid Beer transmission. Beyond it,
        // retain its tangential variation with a clamp sampler. The uncertainty
        // grows with actual world distance beyond the measured cloud column.
        // Each squared axis has zero derivative at its boundary, including
        // the corner where both axes contribute. There is no min-axis ridge.
        float halfTexel=.5f/96.f;
        float2 outside=(mapUv-clamp(mapUv,halfTexel,1.f-halfTexel))*3072.f;
        float thickness=max(CloudLayerBounds().y-base,32.f);
        float2 correlation=.55f*thickness*(1.f+abs(toSun.xz)/max(toSun.y,.18f));
        float2 scaled=outside/max(correlation,96.f);
        float q=dot(scaled,scaled);
        float continuation=exp(-.5f*q)*(1.f-smoothstep(6.25f,12.25f,q));
        coverage=lerp(coverage,continuation,marine);
    }
    float valid=receiverGate*coverage;
    if(valid<=0.f)return radiance;
    float2 shadowX=ddx(mapUv)*96.0f,shadowY=ddy(mapUv)*96.0f;
    float pixelRadius=.5f*max(length(shadowX),length(shadowY));
    float solarRadius=(base-p.y)*.00465f/(32.0f*max(toSun.y,.045f));
    float radius=min(1.46f,sqrt(1.36f*1.36f+solarRadius*solarRadius+pixelRadius*pixelRadius));
    float transmission;
    [branch] if(mistPath>.001f)
        transmission=TowerSeaFogTransmission(clamp(mapUv,.5f/96.f,1.f-.5f/96.f),radius*smoothstep(0.0f,.50f,mistPath));
    else
        transmission=towerSurfaceSunMap.SampleLevel(sceneSampler,mapUv,0);
    if(showMap)return lerp(1.0f,transmission,valid).xxx;

    // Opaque HDR has already combined its direct and indirect sources. The
    // underlying mesh normal and bright water highlights bound the estimated
    // direct share; skylight and underwater colour can survive full shade.
    float4 packedNormal=normalMaskTexture.SampleLevel(depthSampler,uv,0);
    // 3/4 marks illustrated subjects, 5/8 is the sail material. Both
    // supply their own compressed sky fill. A second estimate of the
    // beam share from the raw normal would relight a face like terrain.
    // Preserve direct transmission on all original (0 and 1) classes.
    if(abs(packedNormal.a-.75f)<.012f)return radiance;
    if(abs(packedNormal.a-.625f)<.012f)valid*=.38f;
    float3 n=float3(0,1,0);
    if(packedNormal.a>.5f) {
        float3 nv=packedNormal.rgb*2.0f-1.0f;
        n=mul(float4(nv,0.0f),inverseView).xyz;
        n*=rsqrt(max(dot(n,n),0.001f));
    }
    float3 incident=max(cloudLightColorIntensity.rgb*cloudLightColorIntensity.a,0.0f);
    float3 fill=max(cloudAmbientTop.rgb,float3(.025f,.025f,.025f));
    float diffuseCos=saturate(dot(n,toSun));
    float3 direct=incident*diffuseCos;
    float brightness=dot(max(radiance,0.0f),float3(.2126f,.7152f,.0722f));
    float brightWater=(1.0f-saturate(packedNormal.a))*smoothstep(.42f,1.12f,brightness);
    direct+=incident*brightWater*1.6f;
    float3 directShare=min(direct/(direct+fill),.90f);
    // The surface and the mist see different portions of the same directional
    // transmission field. Keep isotropic sky fill out of both shadow terms.
    float surfaceShadow=valid*(1.0f-transmission);
    [branch] if(mistPath>.001f) {
        float fogMix=mistPath*saturate(fogParams.z);
        [branch] if(atmosphereCutMeta.x>.5f) {
            float z=max(viewPosition.z,.001f);
            fogMix=AtmosphereCutOpacity(fogMix,AtmosphereCutSegmentDensity(
                lerp(cameraPositionTime.xyz,p,saturate(fogParams.x/z)),
                lerp(cameraPositionTime.xyz,p,saturate(fogParams.y/z))));
        }
        float3 deposited=min(max(radiance,0.f),saturate(fogColor.rgb)*fogMix);
        float3 toEye=cameraPositionTime.xyz-p;
        float scaleHeight=max(fogPhysicalParams.y,.1f);
        // First moment of exponentially stratified mist. For a shallow
        // segment the medium is approximately uniform; its centre is halfway.
        float sourceFraction=min(.5f,scaleHeight/max(toEye.y,.01f));
        float3 sourceOffset=sourceFraction*toEye;
        float2 mistUv=mapUv+(sourceOffset.xz-toSun.xz*(sourceOffset.y/max(toSun.y,.045f)))/3072.f;
        float edgeDistance=min(min(mistUv.x,mistUv.y),min(1.f-mistUv.x,1.f-mistUv.y));
        float mistValid=smoothstep(.01f,.065f,edgeDistance)*
            (1.f-smoothstep(base-8.f,base,p.y+sourceOffset.y))*smoothstep(.045f,.095f,toSun.y);
        // The field's finite extent is shared by the mist and underlying sea.
        mistValid=lerp(mistValid,valid,marine);
        mistUv=clamp(mistUv,.5f/96.f,1.f-.5f/96.f);
        // Four positive area samples are sufficient for this broader, elevated
        // source. Preserve exterior clear transmission near the field boundary.
        float2 o=float2(.78f/96.f,.78f/96.f)*smoothstep(0.f,.5f,mistPath);
        float mistT=.25f*(towerSurfaceSunMap.SampleLevel(sceneSampler,mistUv+o,0)
            +towerSurfaceSunMap.SampleLevel(sceneSampler,mistUv-o,0)
            +towerSurfaceSunMap.SampleLevel(sceneSampler,mistUv+float2(o.x,-o.y),0)
            +towerSurfaceSunMap.SampleLevel(sceneSampler,mistUv+float2(-o.x,o.y),0));
        float3 viewRay=-toEye*rsqrt(max(dot(toEye,toEye),.001f));
        float g=clamp(fogPhysicalParams.w,-.35f,.80f);
        float q=max(.08f,1.f+g*g-2.f*g*dot(viewRay,toSun));
        float phase=(1.f-g*g)*rsqrt(q*q*q);
        // b9 supplies incoming sunlight before cloud shadowing. The post fog
        // light has already folded in camera whiteout; applying it here would
        // extinguish the same eye path twice. Attenuate the incident beam
        // only on its way down to the scattering height in the shallow layer.
        float column=max(fogPhysicalParams.x,0.f)*scaleHeight*
            exp(-max(p.y+sourceOffset.y-fogPhysicalParams.z,0.f)/scaleHeight);
        float solarT=exp(-column/max(toSun.y,.045f));
        float3 beam=.5f*phase*solarT*incident;
        float3 skyFill=max(max(fogAmbientColor.rgb*fogAmbientColor.a,fill),.025f);
        float3 beamShare=beam/(beam+skyFill);
        return radiance-(radiance-deposited)*directShare*surfaceShadow
            -deposited*beamShare*mistValid*(1.f-mistT);
    }
    return radiance-radiance*directShare*surfaceShadow;
}
)CVOLUME"
R"CVOLUME(

float CloudWispHistoryResponse(float currentOpacity,float previousOpacity)
{
    // Evolving thin strands cannot be reprojected by bulk wind alone. Prefer
    // current density where opacity changes, without discarding stable history.
    if(LegacyCloudMode())return 1.0f;
    float evolution=saturate(cloudMaterialShape0.z);
    return 1.0f-.65f*evolution*smoothstep(.015f,.12f,abs(currentOpacity-previousOpacity));
}

float2 CloudCurrentSubpixelJitter()
{
    return (((int)(cloudDiagnosticParams.w+.5f)&32768)!=0 && temporalParams0.x>.5f) ?
        cloudSubpixelJitter.xy : float2(0,0);
}

// A symmetric four-neighbour exchange on current-frame scattering,
// transmittance and their premultiplied distance moment. Constant optical
// fields and total energy of a connected neighbourhood are preserved.
void FilterCurrentTowerOptics(int2 pixel,inout CloudOpticsOutput current)
{
    float wet=smoothstep(.12f,.78f,atmosphereSkyParams3.y);
    [branch] if(cloudDistanceLodControls.z<=.5f || cloudHighDistanceControls.w<=0.f ||
        cloudVariant.x>=-.5f || cloudVolumeReconstructionParams.x<1.5f || wet>=1.f ||
        current.metadata.w<.999f || current.metadata.z<.999f || current.metadata.x<=.035f ||
        (cloudBrushDomain.w>.5f && cloudBrushBounds.z>.5f) || cloudDiagnosticParams.x>.5f ||
        max(atmosphereCutMeta.x,atmosphereCutMeta.y)>.5f ||
        max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)>0.f) return;
    float4 base=current.optics;
    float2 guide=current.metadata.xy;
    float distance=guide.y/max(guide.x,.00001f);
    int2 dims=(int2)cloudVolumeReconstructionParams.yz;
    [unroll] for(int i=0;i<4;++i) {
        int2 shift=i<2 ? int2(i*2-1,0) : int2(0,(i-2)*2-1);
        int2 at=clamp(pixel+shift,int2(0,0),dims-1);
        float4 m=cloudVolumeMetadataTexture.Load(int3(at,0));
        if(m.w<.999f || m.z<.999f || m.x<=.035f) continue;
        float otherDistance=m.y/max(m.x,.00001f);
        float span=max(distance,otherDistance);
        float limit=max(16.f+8.f*span/max(float(dims.y),1.f),span*.13f);
        float w=.18f*(1.f-wet)*smoothstep(.035f,.14f,min(guide.x,m.x))*
            (1.f-smoothstep(.16f,.55f,abs(guide.x-m.x)))*
            (1.f-smoothstep(limit,3.f*limit,abs(distance-otherDistance)));
        current.optics+=w*(cloudVolumeOpticsTexture.Load(int3(at,0))-base);
        current.metadata.xy+=w*(m.xy-guide);
    }
}
CloudOpticsOutput ResolveLegacyCloudHistory(VSOut input)
{
    int2 pixel = int2(input.position.xy);
    CloudOpticsOutput result = (CloudOpticsOutput)0;
    result.optics = cloudVolumeOpticsTexture.Load(int3(pixel,0));
    result.metadata = cloudVolumeMetadataTexture.Load(int3(pixel,0));
    FilterCurrentTowerOptics(pixel,result);
    if (temporalParams0.y < .5f || result.metadata.w < 0 || result.metadata.x < .001f)
        return result;
    uint width,height; cloudVolumeOpticsTexture.GetDimensions(width,height);
    uint nativeWidth,nativeHeight; depthTexture.GetDimensions(nativeWidth,nativeHeight);
    float2 uv = ((float2(pixel)+.5f)*cloudVolumeReconstructionParams.x)/float2(nativeWidth,nativeHeight);
    float3 ray = WorldRayFromUv(uv);
    // Straight-ray history bounds cannot prove a curved view misses a live
    // or recently closed channel/light. Use the current integral in that case.
    [branch] if (WorldCurvatureEnabled() &&
        (max(atmosphereCutMeta.x,atmosphereCutMeta.y)>.5f ||
         max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)>0.0f)) return result;
    // A cleared interval may be in front of the surviving cloud centroid.
    // Reject only rays touching current/previous channel support, never the
    // entire High cloud history. The limit matches the cloud view integral.
    [branch] if (AtmosphereCutHistoryRay(cameraPositionTime.xyz,ray,CloudVolumeMaxDistance())) return result;
    [branch] if (CloudBeamHistoryRay(cameraPositionTime.xyz,ray,CloudVolumeMaxDistance())) return result;
    float distance = result.metadata.y/max(result.metadata.x,.00001f);
    float3 world = CloudCurvaturePhysicalPoint(cameraPositionTime.xyz + ray*distance);
    world=CloudBrushPreviousPoint(world,(lowCloudWindParams.xy-previousCloudAdvectionParams.xy)*56.0f);
    // Camera motion changes the old sampling ray even when the current ray
    // misses every channel. Test the actual previous eye after advection.
    [branch] if (max(atmosphereCutMeta.x,atmosphereCutMeta.y) > .5f)
    {
        float3 oldRay = world-atmosphereCutPreviousEye.xyz;
        float oldRayLength2 = dot(oldRay,oldRay);
        if (oldRayLength2 <= .000001f) return result;
        if (AtmosphereCutHistoryRay(atmosphereCutPreviousEye.xyz,
            oldRay*rsqrt(oldRayLength2),CloudVolumeMaxDistance())) return result;
    }
    // Light history is independent of long-lived density scars. This uses
    // the actual previous rendered eye and the advected reprojection point.
    [branch] if(max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)>0.0f)
    {
        float3 oldLightRay=world-beamCloudPreviousEyeCone.xyz;
        float square=dot(oldLightRay,oldLightRay);
        if(square<=.000001f) return result;
        if(CloudBeamHistoryRay(beamCloudPreviousEyeCone.xyz,
            oldLightRay*rsqrt(square),CloudVolumeMaxDistance())) return result;
    }
    float4 previous = CloudCurvaturePreviousClip(world);
    if (previous.w <= .0001f) return result;
    float2 previousUv = previous.xy/previous.w*float2(.5f,-.5f)+.5f;
    float2 coordinate = previousUv*float2(nativeWidth,nativeHeight)/cloudVolumeReconstructionParams.x-.5f;
    int2 base = int2(floor(coordinate));
    if (any(base<0) || any(base+1>=int2(width,height))) return result;
    float4 oldColor = 0, oldMeta = 0;
    bool historyValid = true;
    float2 fraction = frac(coordinate);
    // Do not bilinearly admit invalid sky blocks at an old foreground edge.
    [unroll] for (int y=0;y<2;++y) [unroll] for (int x=0;x<2;++x)
    {
        int3 at = int3(base+int2(x,y),0);
        float4 meta = volumeHistoryMetadata.Load(at);
        historyValid = historyValid && meta.w >= 0;
        float w = (x ? fraction.x : 1-fraction.x)*(y ? fraction.y : 1-fraction.y);
        oldMeta += meta*w;
        oldColor += volumeHistoryOptics.Load(at)*w;
    }
    if (!historyValid) return result;
    float expectedPreviousDistance = length(CloudCurvaturePreviousRenderPoint(world)-curvaturePreviousEyeEnabled.xyz);
    float oldDistance = oldMeta.y/max(oldMeta.x,.00001f);
    if (abs(oldDistance-expectedPreviousDistance)>max(16.0f,expectedPreviousDistance*.12f) ||
        abs(oldMeta.x-result.metadata.x)>.25f) return result;
    float4 lo = result.optics, hi = result.optics;
    [unroll] for (int dy=-1;dy<=1;++dy) [unroll] for (int dx=-1;dx<=1;++dx)
    {
        int2 at = clamp(pixel+int2(dx,dy),int2(0,0),int2(width,height)-1);
        if (cloudVolumeMetadataTexture.Load(int3(at,0)).w < 0) continue;
        float4 c = cloudVolumeOpticsTexture.Load(int3(at,0));
        lo = min(lo,c); hi = max(hi,c);
    }
    oldColor = clamp(oldColor,lo,hi);
    result.optics = lerp(result.optics,oldColor,temporalParams0.z*
        CloudWispHistoryResponse(result.metadata.x,oldMeta.x));
    // Keep opacity and its distance moment consistent with accumulated T.
    result.metadata.xy = float2(1-result.optics.a,(1-result.optics.a)*distance);
    return result;
}

CloudOpticsOutput ResolveCloudEdgeHistory(VSOut input)
{
    int2 pixel = int2(input.position.xy);
    CloudOpticsOutput result = (CloudOpticsOutput)0;
    result.optics = cloudVolumeOpticsTexture.Load(int3(pixel,0));
    result.metadata = cloudVolumeMetadataTexture.Load(int3(pixel,0));
    FilterCurrentTowerOptics(pixel,result);
    if (temporalParams0.y<.5f || result.metadata.w<0) return result;
    uint width,height; cloudVolumeOpticsTexture.GetDimensions(width,height);
    uint nativeWidth,nativeHeight; depthTexture.GetDimensions(nativeWidth,nativeHeight);
    float2 uv=((float2(pixel)+.5f+cloudSubpixelJitter.xy)*cloudVolumeReconstructionParams.x)/
        float2(nativeWidth,nativeHeight);
    float3 ray=WorldRayFromUv(uv);
    [branch] if (WorldCurvatureEnabled() &&
        (max(atmosphereCutMeta.x,atmosphereCutMeta.y)>.5f ||
         max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)>0.0f)) return result;
    // Do this before borrowing a neighboring cloud guide: an empty channel
    // must not recover the old cloud through that neighbor's history.
    [branch] if (AtmosphereCutHistoryRay(cameraPositionTime.xyz,ray,CloudVolumeMaxDistance())) return result;
    [branch] if (CloudBeamHistoryRay(cameraPositionTime.xyz,ray,CloudVolumeMaxDistance())) return result;
    float4 lo=result.optics,hi=result.optics;
    float distance=result.metadata.y/max(result.metadata.x,.00001f);
    float guideScore=result.metadata.x>=.001f ? 100.0f : 0.0f;
    // A newly uncovered subpixel needs a nearby cloud depth to reproject the
    // footprint. Invalid foreground blocks never contribute a guide or bounds.
    [unroll] for(int dy=-1;dy<=1;++dy) [unroll] for(int dx=-1;dx<=1;++dx)
    {
        int2 at=clamp(pixel+int2(dx,dy),int2(0,0),int2(width,height)-1);
        float4 meta=cloudVolumeMetadataTexture.Load(int3(at,0));
        if(meta.w<0) continue;
        float4 value=cloudVolumeOpticsTexture.Load(int3(at,0));
        lo=min(lo,value);hi=max(hi,value);
        float score=meta.x/(1.0f+float(dx*dx+dy*dy));
        if(score>guideScore && meta.x>=.001f)
        {guideScore=score;distance=meta.y/meta.x;}
    }
    if(guideScore<=0 || distance<=0) return result;
    float3 world=CloudCurvaturePhysicalPoint(cameraPositionTime.xyz+ray*distance);
    world=CloudBrushPreviousPoint(world,(lowCloudWindParams.xy-previousCloudAdvectionParams.xy)*56.0f);
    // The borrowed guide is reprojected from the previous camera, so its old
    // ray must also be clear before admitting any neighboring history taps.
    [branch] if(max(atmosphereCutMeta.x,atmosphereCutMeta.y)>.5f)
    {
        float3 oldRay=world-atmosphereCutPreviousEye.xyz;
        float oldRayLength2=dot(oldRay,oldRay);
        if(oldRayLength2<=.000001f) return result;
        if(AtmosphereCutHistoryRay(atmosphereCutPreviousEye.xyz,
            oldRay*rsqrt(oldRayLength2),CloudVolumeMaxDistance())) return result;
    }
    [branch] if(max(beamCloudEndIntensity.w,beamCloudPreviousEndIntensity.w)>0.0f)
    {
        float3 oldLightRay=world-beamCloudPreviousEyeCone.xyz;
        float square=dot(oldLightRay,oldLightRay);
        if(square<=.000001f) return result;
        if(CloudBeamHistoryRay(beamCloudPreviousEyeCone.xyz,
            oldLightRay*rsqrt(square),CloudVolumeMaxDistance())) return result;
    }
    float4 previous=CloudCurvaturePreviousClip(world);
    if(previous.w<=.0001f) return result;
    float2 previousUv=previous.xy/previous.w*float2(.5f,-.5f)+.5f;
    float2 coordinate=previousUv*float2(nativeWidth,nativeHeight)/cloudVolumeReconstructionParams.x-
        .5f-cloudSubpixelJitter.zw;
    int2 base=int2(floor(coordinate));
    if(any(base<0)||any(base+1>=int2(width,height))) return result;
    float4 oldColor=0,oldMeta=0;
    float2 fraction=frac(coordinate);
    [unroll] for(int y=0;y<2;++y) [unroll] for(int x=0;x<2;++x)
    {
        int3 at=int3(base+int2(x,y),0);
        float4 meta=volumeHistoryMetadata.Load(at);
        if(meta.w<0) return result;
        float w=(x?fraction.x:1-fraction.x)*(y?fraction.y:1-fraction.y);
        oldMeta+=meta*w;oldColor+=volumeHistoryOptics.Load(at)*w;
    }
    float expectedPreviousDistance=length(CloudCurvaturePreviousRenderPoint(world)-curvaturePreviousEyeEnabled.xyz);
    float oldDistance=oldMeta.y/max(oldMeta.x,.00001f);
    if(oldMeta.x>.015f && abs(oldDistance-expectedPreviousDistance)>max(16.0f,expectedPreviousDistance*.12f)) return result;
    oldColor=clamp(oldColor,lo,hi);
    float alphaChange=abs(oldMeta.x-result.metadata.x);
    float historyWeight=min(temporalParams0.z,.80f)*(1.0f-.65f*smoothstep(.12f,.65f,alphaChange))*
        CloudWispHistoryResponse(result.metadata.x,oldMeta.x);
    result.optics=lerp(result.optics,oldColor,historyWeight);
    float opacity=saturate(1.0f-result.optics.a);
    result.metadata.xy=float2(opacity,opacity*distance);
    if(opacity>.00001f) result.metadata.zw=float2(1,1);
    return result;
}

CloudOpticsOutput PSCloudVolumeTemporal(VSOut input)
{
    if(((int)(cloudDiagnosticParams.w+.5f)&32768)!=0 && temporalParams0.x>.5f)
        return ResolveCloudEdgeHistory(input);
    return ResolveLegacyCloudHistory(input);
}
)CVOLUME";
