#pragma once
#include <DirectXMath.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <stdexcept>
#include "pirate_render_curved_frustum_cpu.h"

namespace WorldCurvature
{
struct Camera
{
    DirectX::XMFLOAT4 eye{},right{},up{},forward{};
};
struct alignas(16) Constants
{
    Camera current{},previous{};
    DirectX::XMFLOAT4X4 previousViewProjection{};
};
static_assert(sizeof(Constants)==192);
inline Camera current{},previous{};
inline DirectX::XMFLOAT4X4 currentViewProjection{},previousViewProjection{};
inline Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
inline Microsoft::WRL::ComPtr<ID3D11Device> ownerDevice;
inline bool previousValid=false;

inline void BeginFrame(ID3D11Device* device,ID3D11DeviceContext* context,
    const DirectX::XMFLOAT3& eye,const DirectX::XMMATRIX& view,
    const DirectX::XMMATRIX& projection,bool enabled,float coverage)
{
    using namespace DirectX;
    if(ownerDevice.Get()!=device)
    {
        buffer.Reset();ownerDevice=device;previousValid=false;
    }
    XMFLOAT4X4 v{},p{};
    XMStoreFloat4x4(&v,view);XMStoreFloat4x4(&p,projection);
    current={{eye.x,eye.y,eye.z,enabled?1.0f:0.0f},
        {v._11,v._21,v._31,p._11},{v._12,v._22,v._32,p._22},
        {v._13,v._23,v._33,coverage}};
    XMStoreFloat4x4(&currentViewProjection,XMMatrixTranspose(view*projection));
    Constants constants{current,previousValid?previous:current,
        previousValid?previousViewProjection:currentViewProjection};
    if(!buffer)
    {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth=sizeof(Constants);desc.Usage=D3D11_USAGE_DEFAULT;
        desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if(FAILED(device->CreateBuffer(&desc,nullptr,&buffer)))
            throw std::runtime_error("World curvature frame allocation failed");
    }
    context->UpdateSubresource(buffer.Get(),0,nullptr,&constants,0,0);
    auto* binding=buffer.Get();
    context->VSSetConstantBuffers(8,1,&binding);
    context->HSSetConstantBuffers(8,1,&binding);
    context->DSSetConstantBuffers(8,1,&binding);
    context->PSSetConstantBuffers(8,1,&binding);
    PirateRender::curvedFrustumInputs={enabled,eye,
        {v._11,v._21,v._31},{v._12,v._22,v._32},{v._13,v._23,v._33},p._22,p._11};
}
inline void CommitFrame()
{
    previous=current;previousViewProjection=currentViewProjection;previousValid=true;
}
} // namespace WorldCurvature
