
Texture2D<float> voyageStormOutflow : register(t93);

float VoyageStormFootprint(float2 xz)
{
    float extent=weatherFieldWorldParams.x+3800.f;
    float2 fieldUv=clamp(.5f+.5f*xz/extent,.5f/48.f,1.f-.5f/48.f);
    return voyageStormOutflow.SampleLevel(weatherFieldSampler,fieldUv,0);
}
float4 VoyageStormColumn(float2 uv,float level,float strength)
{
    float2 wind=LowCloudWindDirection();
    float4 map=BankMapCoordinates(uv.x,uv.y,wind.x,wind.y);
    float4 region=cloudHeightNoise.SampleLevel(cloudNoiseSampler,map.xy,level);
    float4 rolls=cloudHeightNoise.SampleLevel(cloudNoiseSampler,map.zw,level);
    return VoyageStormEnvelope(strength,region,rolls);
}

// From well below condensation, rain obscures a tenuous outflow seen
// edge-on. Nearby original heads keep their own opacity and illumination.
float VoyageStormLowViewWeight(float3 eye,float elevation)
{
    float2 bounds=CloudLayerBounds();
    float below=smoothstep(.03f,.28f,(bounds.x-eye.y)/max(bounds.y-bounds.x,1.f));
    float rain=smoothstep(.17f,.52f,atmosphereSkyParams3.y);
    float grazing=1.f-smoothstep(.24f,.43f,elevation);
    return 1.f-below*rain*grazing;
}

void VoyageStormDensity(float bridgeWeight,float3 p,float footprint,float2 lodOverride,float2 bounds,
    float distanceWeight,inout float density,inout float height,inout float4 structure,inout float4 relief)
{
    float depth=bounds.y-bounds.x,h=(p.y-bounds.x)/depth;
    [branch] if(h<.40f || h>2.03f)return;
    float forcing=VoyageStormFootprint(p.xz);
    [branch] if(forcing<.035f)return;
    float scale=cloudUnifiedGeometry.y;
    float2 uv=(p.xz-lowCloudWindParams.xy*56.f)/scale;
    float level=lodOverride.x>=0.f ? lodOverride.x : CloudNoiseLod(log2(max(1.f,footprint*192.f/scale)));
    float4 envelope=VoyageStormColumn(uv,level,forcing);
    float v=(h-envelope.x)/envelope.y;
    [branch] if(envelope.z<=0.f || v<-.14f || v>1.20f)return;
    float detail=lodOverride.y>=0.f ? lodOverride.y : CloudNoiseLod(log2(max(1.f,footprint*550.f/scale)));
    float y=h*depth/scale;
    float2 detailUv=float2(1.83f*uv.x+.31f*uv.y+.87f*y,2.04f*uv.y-.23f*uv.x-1.31f*y);
    float4 folds=cloudPlaneNoise.SampleLevel(cloudNoiseSampler,detailUv,detail);
    float body=VoyageStormBody(uv.x,uv.y,y,v,envelope,folds);
    float candidate=body*.83f*volumetricCloudParams0.z*cloudMaterialShape1.z*distanceWeight;
    if(bridgeWeight<1.f)candidate*=bridgeWeight;
    if(candidate>density){
        density=candidate;height=saturate(v);
        structure=float4(envelope.w,folds.x,height,1.f)*body;
        relief=float4(body*depth*.13f,level,detail,v>.57f ? -1.f : -2.f);
    }
}

// Deposit the low-frequency chord in the same optical integration as remote
// cumuli. Evaluate at the part of the chord near the outflow, not at the
// middle of the complete tile, which may be kilometres away from the storm.
float3 VoyageStormChord(float3 origin,float3 ray,float t,float next,float h0,float h1,float scale)
{
    float low=min(h0,h1),high=max(h0,h1);
    if(low>2.03f || high<.40f)return 0.f;
    float slope=h1-h0;
    float fraction=abs(slope)>.001f ? saturate((.91f-h0)/slope) : .5f;
    float2 xz=origin.xz+ray.xz*lerp(t,next,fraction);
    float forcing=VoyageStormFootprint(xz);
    if(forcing<.035f)return 0.f;
    float2 uv=(xz-lowCloudWindParams.xy*56.f)/scale;
    float4 envelope=VoyageStormColumn(uv,2.f,forcing);
    float lo=envelope.x+.045f*envelope.y,hi=envelope.x+.93f*envelope.y;
    float left=max(low,lo),right=min(high,hi);
    if(left>=right && abs(slope)>.001f)return 0.f;
    float v=(h0-envelope.x)/envelope.y;
    float inside=abs(slope)>.001f ? saturate((right-left)/abs(slope)) :
        smoothstep(-.04f,.16f,v)*(1.f-smoothstep(.78f,1.04f,v));
    float chordCenter=abs(slope)>.001f ? saturate(((left+right)*.5f-h0)/slope) : .5f;
    return float3(.68f*envelope.z*inside,.44f+.39f*envelope.w,chordCenter);
}
