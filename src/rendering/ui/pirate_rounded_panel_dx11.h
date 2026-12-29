#pragma once

ComPtr<ID3DBlob> CompileShader(const char*, const char*, const char*);

namespace PirateRoundedPanel
{
// Local UV spans a complete panel even when the painting occupies one atlas tile.
// The distance is measured in viewport pixels to keep turns circular at any aspect.
constexpr char source[]=R"HLSL(
cbuffer Panel : register(b0) { float4 shape; float4 crop; float4 ink; };
Texture2D painting : register(t3);
SamplerState linearSampler : register(s1);
float4 PSRoundedPanel(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float2 q = abs(uv - 0.5) * shape.xy - (0.5 * shape.xy - shape.z);
    float distance = length(max(q, 0)) + min(max(q.x, q.y), 0) - shape.z;
    float coverage = saturate(0.5 - distance / max(fwidth(distance), 0.001));
    float4 color = ink;
    if (shape.w > 0.5) color *= painting.Sample(linearSampler, lerp(crop.xy, crop.zw, uv));
    return float4(color.rgb, color.a * coverage);
}
)HLSL";

struct Constants { XMFLOAT4 shape, crop, ink; };

inline void Draw(ID3D11ShaderResourceView* painting,float x,float y,float w,float h,
    float radiusY,const XMFLOAT4& crop,const XMFLOAT4& ink)
{
    if(w<=0 || h<=0 || ink.w<=0 || !g_renderer.device || !g_renderer.menuBackgroundVs)return;
    static ComPtr<ID3D11Device> device;
    static ComPtr<ID3D11PixelShader> shader;
    static ComPtr<ID3D11Buffer> buffer;
    if(device.Get()!=g_renderer.device.Get()){
        shader.Reset();
        buffer.Reset();
        const auto blob=CompileShader(source,"PSRoundedPanel","ps_5_0");
        ThrowIfFailed(g_renderer.device->CreatePixelShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&shader),
            "Failed to create the rounded UI shader.");
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth=sizeof(Constants);
        desc.Usage=D3D11_USAGE_DYNAMIC;
        desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&buffer),"Failed to create rounded UI constants.");
        device=g_renderer.device;
    }
    const float widthPx=w*g_renderer.width,heightPx=h*g_renderer.height;
    const float radius=std::clamp(radiusY*g_renderer.height,0.f,.5f*std::min(widthPx,heightPx));
    const Constants constants{{widthPx,heightPx,radius,painting?1.f:0.f},crop,ink};
    D3D11_MAPPED_SUBRESOURCE mapped{};
    auto* context=g_renderer.context.Get();
    if(FAILED(context->Map(buffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return;
    std::memcpy(mapped.pData,&constants,sizeof(constants));
    context->Unmap(buffer.Get(),0);
    context->PSSetConstantBuffers(0,1,buffer.GetAddressOf());
    DrawMenuBackgroundLayerUv(painting,x+w*.5f,y+h*.5f,w,h,0,true,0,0,1,1,false,shader.Get());
}
}

inline void DrawRoundedImageUv(ID3D11ShaderResourceView* texture,float x,float y,float w,float h,
    float radiusY,float u0,float v0,float u1,float v1)
{
    if(texture)PirateRoundedPanel::Draw(texture,x,y,w,h,radiusY,{u0,v0,u1,v1},{1,1,1,1});
}
