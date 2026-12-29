#pragma once

inline constexpr const char* kVoyageOctahedralCloudShader=R"VOCTA(
Texture2DArray<float4> voyageCloudAtlasOptics : register(t94);
Texture2DArray<float4> voyageCloudAtlasLight : register(t95);

// The baker uses Y up. Voyage's original lobe coordinates use Z up.
float2 VoyageOctSigns(float2 value)
{
    return float2(value.x<0.f?-1.f:1.f,value.y<0.f?-1.f:1.f);
}
float2 VoyageOctGrid(float3 dir)
{
    float2 uv=dir.xz/dot(abs(dir),float3(1,1,1));
    if(dir.y<0.f)uv=(1.f-abs(uv.yx))*VoyageOctSigns(uv);
    return saturate(uv*.5f+.5f)*7.f;
}
float3 VoyageOctDirection(float2 node)
{
    float2 uv=node*(2.f/7.f)-1.f;
    float3 d=float3(uv.x,1.f-abs(uv.x)-abs(uv.y),uv.y);
    if(d.y<0.f)d.xz=(1.f-abs(d.zx))*VoyageOctSigns(d.xz);
    return normalize(d);
}

// Compare the complete baker bounds to this DDA segment before using a
// whole-ray integral. Cropping an atlas integral at an island/sea/near-plane
// would also lose the moment needed by the cloud history.
float2 VoyageOctFullChord(float3 p,float3 delta)
{
    float3 low=float3(-.54f,0,-.33f),high=float3(.50f,.94f,.31f);
    float3 safeDelta=max(abs(delta),1.e-9f)*float3(delta.x<0?-1:1,delta.y<0?-1:1,delta.z<0?-1:1);
    float3 a=(low-p)/safeDelta,b=(high-p)/safeDelta;
    float3 entry=min(a,b),leave=max(a,b);
    float begin=max(entry.x,max(entry.y,entry.z)),end=min(leave.x,min(leave.y,leave.z));
    // A ray missing the baked support has a known zero integral. Admit this
    // replacement too, otherwise the wider analytic foot emerges from behind
    // the atlas along a straight line at its bounding box.
    if(end<=begin || begin>=1.f || end<=0.f)return float2(1,0);
    return float2(smoothstep(0.f,.045f,min(begin,1.f-end)*length(delta)),1);
}

// Accumulate the density integral and its lighting / distance moments. A
// transparent view contributes neither radiance nor a distance at the card.
float4 VoyageOctView(float2 node,float weight,float3 start,float3 ray,float span,
                     float3 localSun,float mip,float inset,uint firstSlice,bool transmissionOnly)
{
    if(weight<=0.f)return 0.f;
    float3 d=VoyageOctDirection(node);
    float3 right=normalize(cross(abs(d.y)>.99f?float3(0,0,1):float3(0,1,0),d));
    float3 up=cross(d,right);
    float rayDot=dot(d,ray);
    if(rayDot>=-.01f)return 0.f;
    float slice=firstSlice+node.y*8.f+node.x;
    // start is relative to the cloud centre. Move along the actual ray to
    // each neighbouring capture's own plane, then refine with its mean depth.
    float along=-dot(start,d)/rayDot;
    float3 relativePosition=start+ray*along;
    float2 baseUv=.5f+float2(dot(relativePosition,right),-dot(relativePosition,up))/1.64f;
    float2 uv=clamp(baseUv,inset,1.f-inset);
    float4 optics=voyageCloudAtlasOptics.SampleLevel(sceneSampler,float3(uv,slice),mip);
    // The mean lies inside a translucent volume. A full surface-style
    // correction over-shifts its silhouette. Empty guides have zero parallax;
    // the final mip has only one texel, so neither case needs a second read.
    [branch] if(optics.r>.002f && inset<.5f) {
        float planeDepth=.82f*(1.f-2.f*optics.b);
        float2 offset=float2(dot(ray,right),-dot(ray,up))*(.55f*planeDepth/(1.64f*rayDot));
        float2 refined=clamp(baseUv+offset,inset,1.f-inset);
        // Reuse the guide when the correction is below 0.20 mip texels.
        [branch] if(max(abs(refined.x-uv.x),abs(refined.y-uv.y))>.40f*inset) {
            uv=refined;
            optics=voyageCloudAtlasOptics.SampleLevel(sceneSampler,float3(uv,slice),mip);
        }
    }
    if(optics.r<=.001f)return 0.f;
    float integral=weight*(-.5f)*log(max(1.f-optics.r,1.f/510.f));
    float fraction=saturate((along+.82f*(1.f-2.f*optics.b)/rayDot)/span);
    float sunlight=0.f;
    [branch] if(!transmissionOnly) {
        float4 light=voyageCloudAtlasLight.SampleLevel(sceneSampler,float3(uv,slice),mip);
        sunlight=saturate(optics.g+dot(light.rgb-.5f,localSun));
    }
    return integral*float4(1,sunlight,fraction,optics.a);
}

float4 VoyageOctSample(float3 p,float3 delta,float3 sun,float mip,uint family,bool transmissionOnly)
{
    float span=length(delta);
    if(span<1.e-5f)return 0.f;
    float3 ray=delta/span;
    float2 grid=VoyageOctGrid(-ray),corner=min(floor(grid),6.f),f=grid-corner;
    float2 a=corner,b=corner+(f.x>=f.y ? float2(1,0) : float2(0,1)),c=corner+1.f;
    float3 weights=float3(1.f-max(f.x,f.y),abs(f.x-f.y),min(f.x,f.y));
    // Shortest spherical diagonal on the full octahedron's fixed 7x7 cells.
    if((corner.x<3.f && corner.y<3.f) || (corner.x>3.f && corner.y>3.f)) {
        float sum=f.x+f.y;
        a=corner+(sum<=1.f ? 0.f : 1.f);
        b=corner+float2(1,0);
        c=corner+float2(0,1);
        weights=float3(abs(1.f-sum),sum<=1.f?f.x:1.f-f.y,sum<=1.f?f.y:1.f-f.x);
    }
    float3 start=p-float3(0,.48f,0);
    float inset=min(.5f,exp2(mip)*(.5f/128.f));
    uint firstSlice=family*64u;
    float4 accum=VoyageOctView(a,weights.x,start,ray,span,sun,mip,inset,firstSlice,transmissionOnly);
    accum+=VoyageOctView(b,weights.y,start,ray,span,sun,mip,inset,firstSlice,transmissionOnly);
    accum+=VoyageOctView(c,weights.z,start,ray,span,sun,mip,inset,firstSlice,transmissionOnly);
    return float4(accum.x/span,accum.yzw/max(accum.x,1.e-8f));
}

// Compact/isolated R8 towers are the baked family's domain. Make the choice
// once per *world cloud*, including weather at its advected centre, so that
// the main view, the sun and sea probe all choose the same representation.
// Nearest of the three baked variations (48,128,232)/255.  Cell identity is
// stable when wind, camera or local humidity changes.
uint VoyageOctFamily(float seed)
{
    return seed<88.f/255.f ? 0u : (seed<180.f/255.f ? 1u : 2u);
}
float VoyageOctEligibility(uint family,float2 cell,float4 place,float4 size,float2 wind,
                          float2 gridOrigin,float cellSize,float2 originXZ)
{
    float2 gridAxis=abs(VoyageGroupCoordinates(1.f,0.f,place.z,wind.x,wind.y,float4(1,1,0,1)).xy);
    float2 extent=size.xy*float2(.54f,.33f);
    float2 clearance=.5f-abs(place.xy)-float2(dot(extent,gridAxis),dot(extent,gridAxis.yx));
    float ownership=smoothstep(.002f,.035f,min(clearance.x,clearance.y));
    if(ownership<=0.f)return 0.f;
    float2 local=(cell+place.xy-gridOrigin)*cellSize;
    float2 centre=originXZ+float2(.8f*local.x-.6f*local.y,.6f*local.x+.8f*local.y);
    ResolvedCloudField field=ResolveAuthoritativeCloudField(centre);
    float growth=TowerCumulusDevelopment(field.moisture,field.convection,field.instability,place.z);
    float humidity=smoothstep(cloudUnifiedHumidity.x,cloudUnifiedHumidity.y,field.moisture);
    float referenceGrowth=family==0u ? .25f : (family==1u ? .50f : .84f);
    return ownership*smoothstep(.26f,.43f,field.coverage)
        *(1.f-smoothstep(.25f,.83f,humidity))*(1.f-smoothstep(.65f,.93f,field.convection))
        *(1.f-smoothstep(.25f,.60f,abs(growth-referenceGrowth)));
}
)VOCTA";
