#pragma once
inline constexpr const char* kShadowCsmShader = R"CSM(
cbuffer DirectionalShadowFrame : register(b11)
{
    float4x4 csmMatrices[3];
    float4 csmCameraDepth;
    float4 csmSplits;
    float4 csmBlendStarts;
    float4 csmMetrics[3];
};
#ifdef CSM_WATER
Texture2DArray<float> csmTexture : register(t14);
#else
Texture2DArray<float> csmTexture : register(t0);
#endif
SamplerComparisonState csmComparison : register(s7);
struct CsmReceiver
{
    float3 dxWorld;
    float3 dyWorld;
    float enabled;
};
float3 CsmProjected(float3 worldPosition, uint layer)
{
    float4 q = mul(float4(worldPosition,1), csmMatrices[layer]);
    return float3(q.xy * float2(.5f,-.5f) + .5f, q.z);
}
CsmReceiver CsmBuildReceiver(float3 worldPosition)
{
    CsmReceiver result = (CsmReceiver)0;
    // All screen derivatives execute at PS entry, before clips or cascade selection.
    result.dxWorld=ddx(worldPosition);
    result.dyWorld=ddy(worldPosition);
    result.enabled=all(isfinite(result.dxWorld)) && all(isfinite(result.dyWorld)) ? 1 : 0;
    return result;
}
struct CsmPlane
{
    float2 gradient;
    float valid;
};
CsmPlane CsmValidateLayer(float3 q,uint layer,CsmReceiver receiver)
{
    CsmPlane result=(CsmPlane)0;
    // Affine light projection: transform the already captured world derivatives.
    float3 a=mul(float4(receiver.dxWorld,0),csmMatrices[layer]).xyz;
    float3 b=mul(float4(receiver.dyWorld,0),csmMatrices[layer]).xyz;
    a.xy*=float2(.5f,-.5f); b.xy*=float2(.5f,-.5f);
    float det=a.x*b.y-a.y*b.x;
    float scale=length(a.xy)*length(b.xy);
    bool valid=receiver.enabled>.5f && all(isfinite(a)) && all(isfinite(b)) && isfinite(det) &&
        scale>1e-18f && abs(det)>scale*1e-4f;
    float2 gradient=float2(a.z*b.y-b.z*a.y,a.x*b.z-b.x*a.z)/(valid ? det : 1);
    float maximumDelta=dot(abs(gradient),float2(3.35f,3.35f))*csmMetrics[layer].z;
    valid=valid && all(isfinite(gradient)) && maximumDelta<=.5f*csmMetrics[layer].y &&
        q.z-maximumDelta>0 && q.z+maximumDelta<1;
    result.gradient=valid ? gradient : float2(0,0);
    result.valid=valid ? 1 : 0;
    return result;
}
float CsmPlaneTap(float2 uv, float3 q, uint layer, float2 gradient)
{
    // A hardware comparison shares one reference across four neighbours.
    // Qualified sloping town planes need independent depths at those centres.
    uint width,height,layers;
    csmTexture.GetDimensions(width,height,layers);
    float2 pixel = uv*float2(width,height)-.5f;
    int2 base = (int2)floor(pixel);
    float2 fraction = frac(pixel);
    float visibility = 0;
    [unroll] for (int y=0;y<2;++y)
    [unroll] for (int x=0;x<2;++x)
    {
        int2 at = base+int2(x,y);
        float2 center = (float2(at)+.5f)/float2(width,height);
        float reference = q.z+dot(gradient,center-q.xy)-.002f*csmMetrics[layer].y;
        float stored = 1;
        if (all(at>=0) && at.x<(int)width && at.y<(int)height)
            stored = csmTexture.Load(int4(at,layer,0));
        float2 weight = lerp(1-fraction,fraction,float2(x,y));
        visibility += weight.x*weight.y*(reference<=stored ? 1 : 0);
    }
    return visibility;
}
float CsmLayer(float3 worldPosition, float3 normal, float3 lightDir, float softness,
    uint layer, CsmReceiver plane)
{
    float3 q = CsmProjected(worldPosition,layer);
    if (any(q.xy<=0) || any(q.xy>=1) || q.z<=0 || q.z>=1) return 1;
    float facing = saturate(dot(normal,lightDir));
    // Bias in world units, converted using this layer's actual depth span.
    float bias = (.003f + csmMetrics[layer].x*.45f*(1-facing))*csmMetrics[layer].y;
    float texel = csmMetrics[layer].z*lerp(.72f,2.35f,saturate(softness));
    float sum=0;
    CsmPlane validated=CsmValidateLayer(q,layer,plane);
    [branch] if (validated.valid>.5f)
    {
        [loop] for (int y=-1;y<=1;++y)
        [loop] for (int x=-1;x<=1;++x)
            sum+=CsmPlaneTap(q.xy+float2(x,y)*texel,q,layer,validated.gradient);
    }
    else
    {
        [unroll] for (int y=-1;y<=1;++y)
        [unroll] for (int x=-1;x<=1;++x)
            sum+=csmTexture.SampleCmpLevelZero(csmComparison,float3(q.xy+float2(x,y)*texel,layer),q.z-bias);
    }
    // The projection includes a kernel guard; this only fades reflected/offscreen receivers.
    float edge=min(min(q.x,q.y),min(1-q.x,1-q.y));
    return lerp(1,sum/9,saturate(edge/(4*csmMetrics[layer].z)));
}
float CsmVisibility(float3 worldPosition, float3 normal, float3 lightDir, float softness, CsmReceiver plane)
{
    if (csmSplits.w<.5f) return 1;
    float depth=dot(float4(worldPosition,1),csmCameraDepth);
    if (depth<0 || depth>=csmSplits.z) return 1;
    uint layer=depth>csmSplits.y ? 2 : (depth>csmSplits.x ? 1 : 0);
    float visibility=CsmLayer(worldPosition,normal,lightDir,softness,layer,plane);
    float transition=saturate((depth-csmBlendStarts[layer])/(csmSplits[layer]-csmBlendStarts[layer]));
    [branch] if (transition>0)
    {
        float next=1;
        if (layer<2) next=CsmLayer(worldPosition,normal,lightDir,softness,layer+1,plane);
        visibility=lerp(visibility,next,transition*transition*(3-2*transition));
    }
    return visibility;
}
)CSM";
