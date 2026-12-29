#pragma once
inline constexpr const char* kShowcaseMeshShader=R"(
cbuffer ShowcaseParams : register(b12) { float4 mode;float4 tint; };
struct PixelInput {float4 position:SV_POSITION;};
struct PixelOutput {float4 color:SV_TARGET0;float4 normal:SV_TARGET1;};
PixelOutput PSShowcase(PixelInput input,uint primitive:SV_PrimitiveID)
{
    PixelOutput output;
    float3 color=tint.rgb;
    if(mode.x>1.5&&mode.x<2.5)color=frac(sin((float(primitive)+1)*float3(12.9898,78.233,45.164))*43758.5453);
    if(mode.x>2.5) {
        float2 grid=floor(input.position.xy/max(mode.y,1));
        color=lerp(float3(.08,.1,.15),float3(.9,.9,.9),fmod(grid.x+grid.y,2));
    }
    output.color=float4(color,1);output.normal=float4(.5,.5,1,1);return output;
}
)";
inline constexpr const char* kShowcaseFixedHullShader=R"(
cbuffer ShowcaseHullParams:register(b12){float4 settings;};
struct ControlPoint{float3 position:POSITION;float4 color:COLOR;};
struct Factors{float edge[3]:SV_TessFactor;float inside:SV_InsideTessFactor;};
Factors FixedFactors(InputPatch<ControlPoint,3> patch,uint id:SV_PrimitiveID)
{
    Factors f;f.edge[0]=f.edge[1]=f.edge[2]=f.inside=clamp(settings.x,1,32);return f;
}
[domain("tri")][partitioning("fractional_odd")][outputtopology("triangle_cw")]
[outputcontrolpoints(3)][patchconstantfunc("FixedFactors")]
ControlPoint HSShowcase(InputPatch<ControlPoint,3> patch,uint pointId:SV_OutputControlPointID,uint id:SV_PrimitiveID){return patch[pointId];}
)";
inline constexpr const char* kShowcaseWaterNoTessEntry=R"(
cbuffer ShowcaseWaterSettings:register(b12){float4 showcaseWater;};
VSOut ShowcaseWaterVertex(float3 local)
{
    VSOut output=BuildWaterVertex(local);
    if(showcaseWater.y!=1) {
        float4 originalView=mul(float4(output.worldPosition,1),view);
        float4 clipCorrection=output.position-mul(originalView,projection);
        float3 base=mul(float4(local,1),world).xyz;
        output.worldPosition=lerp(base,output.worldPosition,showcaseWater.y);
        output.crestGeometry.xy*=showcaseWater.y;
        output.crestGeometry.z*=abs(showcaseWater.y);
        output.crestGeometry.w*=abs(showcaseWater.y);
        float4 viewPosition=mul(float4(output.worldPosition,1),view);
        output.viewPosition=viewPosition.xyz;
        output.position=mul(viewPosition,projection)+clipCorrection*showcaseWater.y;output.clipPosition=output.position;
    }
    return output;
}
VSOut VSNoTessMain(VSIn input){return ShowcaseWaterVertex(input.position);}
[domain("tri")]
VSOut DSShowcase(WaterTessFactors factors,const OutputPatch<WaterTessControlPoint,3> patch,float3 bary:SV_DomainLocation)
{
    return ShowcaseWaterVertex(patch[0].position*bary.x+patch[1].position*bary.y+patch[2].position*bary.z);
}
)";
inline constexpr const char* kShowcaseScreenShader=R"(
cbuffer ShowcaseScreenParams:register(b12){float4 settings;float4 projectionInfo;float4 splits;};
Texture2D sceneTexture:register(t3);Texture2D depthTexture:register(t4);Texture2D normalTexture:register(t5);
SamplerState samplerState:register(s1);
SamplerState nearestSampler:register(s2);
struct Input{float4 position:SV_POSITION;float2 uv:TEXCOORD0;};
float4 PSShowcaseScreen(Input input):SV_TARGET
{
    float3 color=sceneTexture.SampleLevel(samplerState,input.uv,0).rgb;
    float depth=depthTexture.SampleLevel(nearestSampler,input.uv,0).r;
    float distance=abs(projectionInfo.y/max(abs(depth-projectionInfo.x),.000001));
    int view=(int)(settings.x+.5);
    if(view==1)color=normalTexture.SampleLevel(samplerState,input.uv,0).rgb;
    else if(view==2)color=(1-saturate(log2(1+distance)/log2(1+projectionInfo.z))).xxx;
    else if(view==3)color=depth.xxx;
    else if(view==4) {
        float l=dot(color,float3(.2126,.7152,.0722));
        color=lerp(float3(.02,.1,.7),float3(.1,1,.1),saturate(l*2));
        color=lerp(color,float3(1,.05,.02),saturate((l-.5)*2));
    }
    else if(view==5) {
        float3 layer=distance<splits.x?float3(1,.2,.1):distance<splits.y?float3(.1,1,.2):float3(.2,.4,1);
        color=depth<.99999?lerp(color,layer,.65):color;
    }
    if(settings.y!=0 || settings.w!=1) {
        float3 linearColor=lerp(color/12.92,pow(max((color+.055)/1.055,0),2.4),step(.04045,color));
        linearColor*=exp2(settings.y);
        float luminance=dot(linearColor,float3(.2126,.7152,.0722));
        linearColor=max(lerp(luminance.xxx,linearColor,settings.w),0);
        color=lerp(linearColor*12.92,1.055*pow(linearColor,1/2.4)-.055,step(.0031308,linearColor));
    }
    color=pow(max(color,0),1/max(settings.z,.1));
    return float4(color,1);
}
)";
