#pragma once

namespace LensFlare
{
inline constexpr const char* shaderSource = R"FLARE(
cbuffer LensConstants : register(b0)
{
    float4 sun;      // centre UV, projected solar-disc radii UV
    float4 controls; // aspect, radiance, colour strength, ghost size
    float4 optical;  // glare, rainbow ring, atmosphere alpha valid, reserved
};
Texture2D<float> sceneDepth : register(t0);
Texture2D<float4> atmosphere : register(t1);
Texture2D<float> visibility : register(t2);
SamplerState linearClamp : register(s0);

float4 VSVisibility(uint vertex : SV_VertexID) : SV_POSITION
{
    float2 p = float2((vertex << 1) & 2, vertex & 2);
    return float4(p * float2(2,-2) + float2(-1,1), 0, 1);
}
float PSVisibility(float4 position : SV_POSITION) : SV_TARGET
{
    uint width,height; sceneDepth.GetDimensions(width,height);
    float sum = 0;
    // Equal-area solar-disc sampling softens narrow mast/cloud boundaries.
    // This work runs once in a 1x1 GPU target, never once per ghost pixel.
    [unroll] for (uint i=0; i<17; ++i)
    {
        float angle = float(i) * 2.39996323;
        float2 offset = sqrt(float(i) / 17.0) * float2(cos(angle),sin(angle));
        float2 uv = sun.xy + offset * sun.zw;
        if (all(uv >= 0) && all(uv < 1))
        {
            int2 pixel = min(int2(uv * float2(width,height)),int2(width-1,height-1));
            float clear = sceneDepth.Load(int3(pixel,0)) >= 1.0 ? 1.0 : 0.0;
            float transmission = optical.z > 0.5 ? saturate(atmosphere.SampleLevel(linearClamp,uv,0).a) : 1.0;
            sum += clear * transmission;
        }
    }
    return sum / 17.0;
}

struct FlareVertex
{
    float4 position : SV_POSITION;
    float2 local : TEXCOORD0;
    float4 tint : TEXCOORD1;
    nointerpolation uint kind : TEXCOORD2;
};
FlareVertex VSFlare(uint vertex : SV_VertexID,uint instance : SV_InstanceID)
{
    static const float2 corners[6] = {
        float2(-1,-1),float2(-1,1),float2(1,1),
        float2(-1,-1),float2(1,1),float2(1,-1)};
    static const float positions[7] = {-0.65,-0.28,0.18,0.58,0.96,1.42,1.88};
    static const float sizes[7] = {0.035,0.075,0.025,0.11,0.045,0.085,0.028};
    static const float3 colours[7] = {
        float3(1.0,0.38,0.12),float3(0.14,0.75,0.46),float3(0.25,0.45,1.0),
        float3(0.42,0.16,0.85),float3(0.22,0.85,0.65),float3(0.78,0.28,0.12),float3(0.15,0.4,0.85)};
    FlareVertex output;
    float2 axis = float2(0.5,0.5)-sun.xy;
    float2 centre = sun.xy;
    float radius = instance == 0 ? 0.14 : 0.21;
    output.tint = float4(1,1,1,1);
    if (instance >= 2)
    {
        uint ghost=instance-2;
        centre=float2(0.5,0.5)+axis*positions[ghost];
        radius=sizes[ghost];
        float luminance=dot(colours[ghost],float3(0.2126,0.7152,0.0722));
        output.tint.rgb=max(lerp(luminance.xxx,colours[ghost],controls.z),0);
        // Aligned ghosts converge when the sun is centred; avoid a white pile.
        output.tint.a=0.28*smoothstep(0.015,0.20,length(axis*float2(controls.x,1)));
    }
    radius*=controls.w;
    output.local=corners[vertex];
    float2 uv=centre+output.local*radius/float2(controls.x,1);
    output.position=float4(uv*float2(2,-2)+float2(-1,1),0,1);
    output.kind=instance;
    return output;
}
float4 PSFlare(FlareVertex input) : SV_TARGET
{
    float source=visibility.Load(int3(0,0,0))*controls.y;
    float r=length(input.local);
    float boundary=1-smoothstep(0.83,1.0,r);
    float3 light;
    if(input.kind == 0)
    {
        float core=exp2(-r*r*42.0);
        float veil=exp2(-r*r*8.0)*0.08;
        light=float3(1.0,0.93,0.76)*(core*0.9+veil)*optical.x;
    }
    else if(input.kind == 1)
    {
        float3 delta=(r-float3(0.62,0.57,0.52))/0.035;
        float3 ring=exp2(-delta*delta);
        float luminance=dot(ring,float3(0.2126,0.7152,0.0722));
        light=max(lerp(luminance.xxx,ring,controls.z),0)*optical.y*0.27;
    }
    else
    {
        float fill=exp2(-r*r*3.2)*0.3;
        float delta=(r-0.76)/0.065;
        float rim=exp2(-delta*delta)*0.7;
        light=input.tint.rgb*input.tint.a*(fill+rim);
    }
    return float4(max(light*source*boundary,0),0);
}
)FLARE";
}
