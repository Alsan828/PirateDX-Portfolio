#pragma once
// The same inspection shader is precompiled into the normal runtime cache.
inline constexpr const char* kGraphicsInspectShader = R"(
cbuffer InspectParameters : register(b12) { float4 inspect; };
Texture2D<float4> inspectTexture : register(t3);
Texture2DArray<float> inspectArray : register(t4);
SamplerState inspectSampler : register(s1);
struct InspectIn { float2 position : POSITION; float2 uv : TEXCOORD0; };
struct InspectOut { float4 position : SV_POSITION; float2 uv : TEXCOORD0; };
InspectOut VSInspect(InspectIn v) {
    InspectOut o; o.position=float4(v.position,0,1); o.uv=v.uv; return o;
}
float4 PSInspect(InspectOut v) : SV_TARGET {
    float4 c;
    if(inspect.y>0.5) c=inspectArray.SampleLevel(inspectSampler,float3(v.uv,inspect.z),0).xxxx;
    else c=inspectTexture.SampleLevel(inspectSampler,v.uv,0);
    if(inspect.x>0.5 && inspect.x<1.5) c.rgb=c.rrr;
    else if(inspect.x<2.5 && inspect.x>1.5) c.rgb=c.ggg;
    else if(inspect.x<3.5 && inspect.x>2.5) c.rgb=c.bbb;
    else if(inspect.x>3.5) c.rgb=c.aaa;
    return float4(c.rgb,1);
}
)";
