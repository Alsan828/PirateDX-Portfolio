#pragma once

// Appended after the particle simulation declarations. Only ambient geometric
// waves drive this source; visible birth placement remains in the particle stage.
inline constexpr const char* kCrestCompositeBreakerShader=R"CRESTCOMPOSITE(
// xz: natural horizontal displacement; y: signed natural wave elevation.
// w: wet/patch eligibility. All phase changes remain inside the canonical wave
// wrappers; coast, geometry LOD and patch coverage use physical parameter q.
float4 CrestCompositeNaturalGeometry(float2 q,float realTime)
{
    IslandWaterSample coast=SampleNearestIslandWater(q);
    float3 factors=IslandWaveFrequencyFactors(coast);
    float3 local=CrestLocalForDomain(q);
    float patchMask=WaterPatchInteriorMask(local.xz);
    float wet=coast.active>0.5?smoothstep(0.45,3.5,coast.waterDepth):1.0;
    wet*=smoothstep(0.90,1.0,patchMask);
    if(wet<=0.0)return 0;
    float4 ocean=OceanSpectrumShader(q,realTime,factors);
    float4 gerstner=OceanGerstnerShader(q,realTime,factors);
    float4 storm=StormWaveShader(q,realTime,factors.x);
    float distance=length(q-cameraPositionTime.xz);
    float detail=OceanSeascapeShapedHeight(q,realTime,4,
        1.0-smoothstep(185.0,430.0,distance))*lerp(factors.y,factors.z,0.42);
    float ownership=saturate(1.0-waterLightingParams.z*0.88-waterParams.y*0.46);
    float legacy=lerp(0.96,0.58,ownership);
    float heightScale=lerp(0.36,waterObjectParams.x,patchMask);
    float height=((ocean.x+gerstner.y)*legacy+storm.x+detail)*heightScale;
    float2 displacement=gerstner.xz*heightScale*legacy;
    float3 verticalAxis=mul(float4(0,1,0,0),world).xyz;
    displacement+=verticalAxis.xz*height;
    height*=verticalAxis.y;
    // No shoreline settling, mesh-edge drop, ship displacement, hull lift,
    // wake textures or external event waves enter a breaking signal.
    return float4(displacement.x,height,displacement.y,wet)*
        float4(showcaseWater.y,showcaseWater.y,showcaseWater.y,1.0);
}

float4 CrestCompositeBreakerSource(float2 q,float realTime)
{
    // This is a finite physical footprint, not the optical six-octave field.
    // Five signed composite positions are shared by each four-member packet.
    const float step=0.32;
    // Keep one wave-evaluation graph in the rolled SM5 loop. Every point
    // retains its original expression and order; no wave layer is omitted.
    float4 compositeSamples[5];
    bool centerRejected=false;
    [loop] for(int pointIndex=0;pointIndex<5&&!centerRejected;++pointIndex)
    {
        float2 sampleQ=q;
        if(pointIndex==1)sampleQ=q+float2(step,0);
        else if(pointIndex==2)sampleQ=q-float2(step,0);
        else if(pointIndex==3)sampleQ=q+float2(0,step);
        else if(pointIndex==4)sampleQ=q-float2(0,step);
        float4 pointValue=CrestCompositeNaturalGeometry(sampleQ,realTime);
        compositeSamples[pointIndex]=pointValue;
        if(pointIndex==0)centerRejected=pointValue.w<=0.0||!all(isfinite(pointValue));
    }
    // Exit before reading untouched neighbours when the original centre rejects.
    if(centerRejected)return 0;
    float4 center=compositeSamples[0];
    float4 xp=compositeSamples[1],xm=compositeSamples[2];
    float4 zp=compositeSamples[3],zm=compositeSamples[4];
    if(min(min(xp.w,xm.w),min(zp.w,zm.w))<=0.0||
       !all(isfinite(xp))||!all(isfinite(xm))||!all(isfinite(zp))||!all(isfinite(zm)))return 0;
    float2 axisX=float2(1,0)+(xp.xz-xm.xz)/(2.0*step);
    float2 axisZ=float2(0,1)+(zp.xz-zm.xz)/(2.0*step);
    float determinant=axisX.x*axisZ.y-axisZ.x*axisX.y;
    // Folded or singular samples are not evidence for explosive spray.
    if(!isfinite(determinant)||determinant<=0.15)return 0;
    float2 parameterSlope=float2(xp.y-xm.y,zp.y-zm.y)/(2.0*step);
    float2 slope=float2(parameterSlope.x*axisZ.y-parameterSlope.y*axisX.y,
        axisX.x*parameterSlope.y-axisZ.x*parameterSlope.x)/determinant;
    float spanX=max(length(axisX)*step,0.02),spanZ=max(length(axisZ)*step,0.02);
    float faceX=max(abs(xp.y-center.y),abs(center.y-xm.y))/spanX;
    float faceZ=max(abs(zp.y-center.y),abs(center.y-zm.y))/spanZ;
    float physicalSlope=max(length(slope),max(faceX,faceZ));
    float relief=max(center.y-(xp.y+xm.y+zp.y+zm.y)*0.25,0.0);
    float convexSlope=relief/max((spanX+spanZ)*0.5,0.02);
    float threshold=clamp(crestBreaker.y,0.02,0.60);
    // Absolute signed elevation and a convex neighbourhood must both survive
    // composition. Compression can amplify this peak, never create one from
    // cancelled component crests or from a steep straight wave face.
    float raisedPeak=smoothstep(threshold*0.08,threshold*0.40,center.y);
    float convexPeak=smoothstep(threshold*0.0125,threshold*0.15,convexSlope);
    float steepPeak=smoothstep(threshold,threshold*2.20,physicalSlope);
    float peak=raisedPeak*convexPeak*steepPeak;
    if(peak<=0.0)return 0;
    float compression=saturate(1.0-determinant);
    float compressionGain=1.0+compression*2.0*saturate(crestBreaker.z);
    float wind01=saturate(waterLightingParams.x),storm01=saturate(waterLightingParams.z);
    // Calm weather does not erase an explicitly sculpted, genuinely steep
    // geometric crest. Weak rain still has to pass the absolute slope/height
    // gates, and the CPU retains the approved rain density/opacity attenuation.
    float weather=lerp(0.65,1.0,saturate(max(wind01,saturate(waterParams.x))*0.80+storm01*0.24));
    float2 wind=normalize(oceanFlowParams.zw+float2(0.001,0));
    float2 across=float2(-wind.y,wind.x);
    float breakup=FoamNoise2D(float2(dot(q,wind)*0.13-realTime*0.025,dot(q,across)*0.055));
    breakup=lerp(0.22,1.0,smoothstep(0.25,0.72,breakup));
    float strength=saturate(peak*compressionGain*weather*center.w*breakup);
    if(strength<=0.0)return 0;

    // The sixth sample follows actual phase speed, seed and endpoint blending
    // at a fixed real-time interval. It estimates local contour transport; it
    // is not an exact dispersive phase velocity for a crossing wave field.
    const float timeStep=1.0/60.0;
    float4 prior=CrestCompositeNaturalGeometry(q,realTime-timeStep);
    float2 transport=0;
    if(prior.w>0.0&&all(isfinite(prior))) {
        float heightRate=(center.y-prior.y)/timeStep;
        float2 displacementRate=(center.xz-prior.xz)/timeStep;
        float regularization=max(threshold*0.25,0.01);
        float2 parameterVelocity=-heightRate*parameterSlope/
            (dot(parameterSlope,parameterSlope)+regularization*regularization);
        transport=displacementRate+axisX*parameterVelocity.x+axisZ*parameterVelocity.y;
    }
    float speedSquared=dot(transport,transport);
    float2 direction=wind;
    float jet=0;
    if(isfinite(speedSquared)&&speedSquared>0.000625) {
        float speed=sqrt(speedSquared);
        direction=transport/speed;
        jet=min(speed*0.20,3.2);
    }
    // At an unresolved stationary tip the fallback direction has no forward
    // impulse. Existing wind drift and low-wind vertical launch remain valid.
    return float4(strength,direction,jet);
}
)CRESTCOMPOSITE";
