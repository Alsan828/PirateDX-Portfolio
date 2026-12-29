#pragma once

// Local orographic cloud. The open-sea bank lives at a different scale:
// this bank has to extend down to the 30 m ridges, with the landing in its lee.
// Runs with the scene's post constants and fullscreen VS, before rain and UI.
namespace CoveSquall {
inline ComPtr<ID3D11PixelShader> shader;
inline ComPtr<ID3D11BlendState> blend;
inline constexpr const char* source=R"BANK(
cbuffer View : register(b0) {
    matrix inverseProjection;
    matrix inverseView;
    matrix previousViewProjection;
    float4 cameraPositionTime;
};
Texture2D<float> worldDepth : register(t1);
Texture3D<float4> volume : register(t10);
SamplerState wrapNoise : register(s3);

float4 turbulence(float3 u) {
    return volume.SampleLevel(wrapNoise,u,0);
}
float4 PSCoveSquall(float4 pixel:SV_POSITION,float2 uv:TEXCOORD):SV_TARGET {
    float3 eye=cameraPositionTime.xyz-float3(0,0,420);
    float range=length(eye.xz);
    float showing=smoothstep(40,135,range)*(1-smoothstep(1070,1700,range));
    float depth=worldDepth.Load(int3(pixel.xy,0));
    float4 view=mul(float4(uv*float2(2,-2)+float2(-1,1),depth,1),inverseProjection);
    float3 ray=normalize(mul(float4(view.xyz,0),inverseView).xyz);
    float surface=depth>=1 ? 4000 : length(view.xyz)/max(view.w,1.e-6);
    // Only integrate the intersection in front of terrain, sails and the sea.
    float3 box=float3(236,76,212);
    float3 p=eye-float3(-12,71,8);
    float3 inv=(step(0,ray)*2-1)/max(abs(ray),1.e-6);
    float3 t0=(-box-p)*inv,t1=(box-p)*inv;
    float3 lo=min(t0,t1),hi=max(t0,t1);
    float nearT=max(max(lo.x,lo.y),max(lo.z,4));
    float farT=min(min(hi.x,hi.y),min(hi.z,surface));
    if(farT<=nearT || showing<.0001) return 0;
    float clock=cameraPositionTime.w;
    float2 wind=float2(1.26,-.39)*clock;
    float stride=max(3.5,(farT-nearT)/48);
    float jitter=frac(52.982f*frac(dot(pixel.xy,float2(.06711056,.00583715))));
    float transmission=1;
    float3 sum=0;
    [loop] for(float t=nearT;t<farT;t+=stride) {
        float ds=min(stride,farT-t);
        float3 pos=eye+ray*(t+ds*(.26+.48*jitter));
        float2 h=pos.xz;
        float extent=length((h-float2(-12,8))*float2(.00431,.00486));
        if(extent>=1) continue;
        float height=pos.y;
        float envelope=1-smoothstep(.44,1,extent);
        float3 a=float3(h.x+wind.x,height*1.42,h.y+wind.y);
        float4 outer=turbulence(a/289+float3(.28,.66,.03));
        float flow=(outer.r-.7)*2.65;
        float4 inner=turbulence(a/99+(outer.gba-.48)*.46);
        float4 fine=turbulence(float3(a.x*.79+.61*a.z,a.y,a.z*.79-.61*a.x)/49+outer.bga*.16);
        float hills=flow+.42*(inner.g-.5)+1.35*(inner.r-.7)+.71*(fine.r-.72);
        // Two uplift regions on either side of the saddle. An oblique
        // advection across the peaks keeps the lower edge from levelling.
        float2 ridge=(h-float2(0,12))/float2(53,77);
        float stream=exp2(-1.35*ridge.y*ridge.y-3.6*pow(abs(abs(ridge.x)-1.04),2));
        // The sea mist is a broken layer that shears under the cloud.
        // Open a shallow notch along the line of the jetty.
        float inlet=(1-smoothstep(6,42,abs(h.x)))*(1-smoothstep(-25,14,h.y));
        float fog=0;
        if(height<31) {
            float4 lace=turbulence(float3((h.x+wind.x*.51)/157,height/31,(h.y+wind.y*.51)/116)+outer.bga*.31);
            float band=abs(height-2.4-5.5*hills);
            float wisps=smoothstep(.57,.93,lace.r+.27*hills);
            fog=(.003+.011*wisps)*(1-smoothstep(1,8+5*wisps,band));
            fog+=.0031*smoothstep(.46,.89,outer.r)*(1-smoothstep(4,28,height));
            fog*=(1-smoothstep(.42,.88,extent))*(1-.50*inlet)*smoothstep(-5,-.7,height);
        }
        // Windward lobes descend into the peaks. The lower veil of rain
        // shares their shape and connects the shelf to the sea.
        float crown=1-smoothstep(.19,.96,extent);
        float base=42+12*extent-21*hills+4*inlet-21*stream+.056*h.x+.057*h.y;
        float roof=45+57*crown+31*hills+14*stream-.065*h.x;
        float mass=smoothstep(-10,12,height-base)*(1-smoothstep(roof-14,roof+12,height));
        float core=mass*smoothstep(-.29,.43,.42*crown+.74*hills+.10-.30*extent+.14*stream);
        float density=.062*core;
        float veil=0;
        if(height<70) {
            float3 shaft=float3((a.x+.18*height)/107,height/490,(a.z-.06*height)/152);
            float breakUp=turbulence(shaft+float3(.21,.32,.58)).r;
            float curtain=smoothstep(.52,.96,breakUp+.15*flow+.09*stream);
            veil=(.0019+.0048*curtain+.003*stream)*smoothstep(-3,14,height)*(1-smoothstep(34,70,height));
            veil*=.4+.6*crown;
        }
        float sigma=(density+fog+veil)*envelope*smoothstep(5,53,t);
        if(sigma<.00001) continue;
        // Sunlit vapour along the upper edge. Deep, cool multiple scatter
        // below the shelf; shallow, brighter sea fog along the shore.
        float top=smoothstep(37,107,height);
        float rim=saturate(.43-.64*hills+.28*(1-core));
        float light=saturate(.035+.57*top+.50*rim+.12*(1-crown)+.15*(fine.g-.5));
        float3 cloud=lerp(float3(.031,.043,.071),float3(.49,.54,.61),light*light);
        float3 mist=lerp(float3(.146,.21,.28),float3(.32,.39,.47),saturate(.32+flow));
        float3 rain=lerp(float3(.066,.092,.128),float3(.175,.22,.28),saturate(.7-.75*stream+.36*hills));
        float3 color=(cloud*density+mist*fog+rain*veil)/max(.00001,density+fog+veil);
        float opacity=1-exp2(-1.442695*sigma*ds);
        sum+=transmission*opacity*color;
        transmission*=1-opacity;
        if(transmission<.012) break;
    }
    return float4(sum,1-transmission)*showing;
}
)BANK";

inline void Initialize() {
    const auto ps=CompileShader(source,"PSCoveSquall","ps_5_0",ShaderCacheAccess::CompileOnMiss);
    ThrowIfFailed(g_renderer.device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,
        shader.ReleaseAndGetAddressOf()),"Cove bank PS");
    D3D11_BLEND_DESC desc{};
    auto& rt=desc.RenderTarget[0];
    rt.BlendEnable=TRUE;
    rt.SrcBlend=D3D11_BLEND_ONE;
    rt.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOp=rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha=D3D11_BLEND_ZERO;
    rt.DestBlendAlpha=D3D11_BLEND_ONE;
    rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    ThrowIfFailed(g_renderer.device->CreateBlendState(&desc,blend.ReleaseAndGetAddressOf()),"Cove bank blend");
}
inline void Draw(const XMFLOAT3& eye) {
    const float z=eye.z-420.f, rr=eye.x*eye.x+z*z;
    if(!PiratePrologue::Active() || rr<54.f*54.f || rr>1700.f*1700.f ||
       eye.y<0 || !CloudVolume::baseNoise || !CloudVolume::sampler || !shader) return;
    auto* ctx=g_renderer.context.Get();
    ctx->PSSetShaderResources(10,1,CloudVolume::baseNoise.GetAddressOf());
    ctx->PSSetSamplers(3,1,CloudVolume::sampler.GetAddressOf());
    ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
    ctx->PSSetShader(shader.Get(),nullptr,0);
    ctx->DrawIndexed(6,0,0);
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    ID3D11ShaderResourceView* empty=nullptr;
    ctx->PSSetShaderResources(10,1,&empty);
    ctx->PSSetShader(g_renderer.blitPs.Get(),nullptr,0);
}
}
