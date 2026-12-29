#pragma once
#include "pirate_cloud_brush.h"
#include "gameplay/environment/pirate_feather_weather_test.h"

namespace CloudBrushGpu
{
struct Constants
{
    XMFLOAT4 domain{};
    XMFLOAT4 layers[CloudBrush::LayerCount]{};
    XMFLOAT4 bounds{};
    XMFLOAT4 motion{1,0,1,0}; // current cos/sin, frame-delta cos/sin
};
static_assert(CloudBrush::LayerCount==8&&sizeof(Constants)==176);
inline ComPtr<ID3D11Texture2D> texture,inkTexture;
inline ComPtr<ID3D11ShaderResourceView> srv,inkSrv;
inline ComPtr<ID3D11Buffer> constants;
inline ComPtr<ID3D11SamplerState> sampler;
inline std::uint64_t uploaded=0;
inline CloudBrush::Snapshot uploadedLayout;
inline Constants previous{};
inline float previousSpeed=0;
inline std::uint64_t previousMotionEpoch=0;

inline void Initialize()
{
    texture.Reset();srv.Reset();inkTexture.Reset();inkSrv.Reset();constants.Reset();sampler.Reset();
    uploaded=0;uploadedLayout.reset();previous={};previousMotionEpoch=0;previousSpeed=0;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=desc.Height=CloudBrush::Size;desc.MipLevels=1;desc.ArraySize=CloudBrush::LayerCount;
    desc.Format=DXGI_FORMAT_R32_FLOAT;desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_BUFFER_DESC cb{};cb.ByteWidth=sizeof(Constants);cb.Usage=D3D11_USAGE_DEFAULT;
    cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SAMPLER_DESC sample{};
    sample.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sample.AddressU=sample.AddressV=sample.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    sample.MaxLOD=0;sample.MaxAnisotropy=1;sample.ComparisonFunc=D3D11_COMPARISON_NEVER;
    auto* device=g_renderer.device.Get();
    if(FAILED(device->CreateTexture2D(&desc,nullptr,&texture))||
        FAILED(device->CreateShaderResourceView(texture.Get(),nullptr,&srv))||
        FAILED(device->CreateBuffer(&cb,nullptr,&constants))||
        FAILED(device->CreateSamplerState(&sample,&sampler)))
        throw std::runtime_error("Cloud brush resources could not be created");
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    if(FAILED(device->CreateTexture2D(&desc,nullptr,&inkTexture))||
        FAILED(device->CreateShaderResourceView(inkTexture.Get(),nullptr,&inkSrv)))
        throw std::runtime_error("Cloud brush ink resources could not be created");
}
inline bool Prepare()
{
    const auto& layout=*CloudBrush::layout;
    Constants value{};
    value.domain={layout.minimumX,layout.minimumZ,1.0f/CloudBrush::Span,
        CloudBrush::enabled&&layout.hasEdits&&!FeatherWeather::Active()&&!CloudMaterial::Legacy()&&g_game.debugVolumetricCloudsEnabled?1.0f:0.0f};
    for(int i=0;i<CloudBrush::LayerCount;++i)
    {
        const auto& layer=layout.layers[i];
        value.layers[i]={layer.base,layer.depth,layer.hasPaint?(layer.hasInk?2.0f:1.0f):0.0f,layer.hasEdits?1.0f:0.0f};
    }
    value.bounds={layout.minimumY,layout.maximumY,layout.hasPaint?1.0f:0.0f,CloudMaterial::Effective(CloudMaterial::Resolve()).unifiedGeometry.x*.5f+48.0f};
    const float phase=CloudBrush::Phase(g_game.timeSeconds),delta=phase-CloudBrush::rotationPhase;
    CloudBrush::rotationPhase=std::fmod(phase,6.28318530718f);CloudBrush::phaseTime=g_game.timeSeconds;
    CloudBrush::renderActive=value.domain.w>.5f;
    value.motion={std::cos(phase),std::sin(phase),std::cos(delta),std::sin(delta)};
    const bool historyChanged=uploaded!=CloudBrush::revision||previousMotionEpoch!=CloudBrush::motionEpoch||
        previousSpeed!=CloudBrush::rotationSpeed||std::memcmp(&value,&previous,offsetof(Constants,motion))!=0;
    const bool changed=std::memcmp(&value,&previous,sizeof(value))!=0;
    if(!changed&&!historyChanged)return false;
    auto* context=g_renderer.context.Get();
    if(uploaded!=CloudBrush::revision)
        for(int i=0;i<CloudBrush::LayerCount;++i)
        {
            if(!uploadedLayout||layout.layers[i].pixels!=uploadedLayout->layers[i].pixels)
                context->UpdateSubresource(texture.Get(),i,nullptr,layout.layers[i].pixels.data(),CloudBrush::Size*sizeof(float),0);
            if(!uploadedLayout||layout.layers[i].ink!=uploadedLayout->layers[i].ink)
                context->UpdateSubresource(inkTexture.Get(),i,nullptr,layout.layers[i].ink.data(),CloudBrush::Size*sizeof(std::uint32_t),0);
        }
    context->UpdateSubresource(constants.Get(),0,nullptr,&value,0,0);
    uploaded=CloudBrush::revision;uploadedLayout=CloudBrush::layout;previous=value;
    previousSpeed=CloudBrush::rotationSpeed;previousMotionEpoch=CloudBrush::motionEpoch;return historyChanged;
}
// b7 is town lighting in mesh passes. Save and restore the cloud-only binding.
struct Binding
{
    ComPtr<ID3D11Buffer> oldBuffer;
    ComPtr<ID3D11ShaderResourceView> oldTexture,oldInk;
    ComPtr<ID3D11SamplerState> oldSampler;
    Binding()
    {
        auto* context=g_renderer.context.Get();
        context->PSGetConstantBuffers(7,1,oldBuffer.GetAddressOf());
        context->PSGetShaderResources(32,1,oldTexture.GetAddressOf());
        context->PSGetShaderResources(33,1,oldInk.GetAddressOf());
        context->PSGetSamplers(15,1,oldSampler.GetAddressOf());
        auto* buffer=constants.Get();auto* resource=srv.Get();auto* state=sampler.Get();
        context->PSSetConstantBuffers(7,1,&buffer);
        context->PSSetShaderResources(32,1,&resource);auto* ink=inkSrv.Get();context->PSSetShaderResources(33,1,&ink);context->PSSetSamplers(15,1,&state);
    }
    ~Binding()
    {
        auto* context=g_renderer.context.Get();
        auto* buffer=oldBuffer.Get();auto* resource=oldTexture.Get();auto* state=oldSampler.Get();
        context->PSSetConstantBuffers(7,1,&buffer);
        context->PSSetShaderResources(32,1,&resource);auto* ink=oldInk.Get();context->PSSetShaderResources(33,1,&ink);context->PSSetSamplers(15,1,&state);
    }
};
}
