#pragma once
#include "pirate_leviathan_beam_light_state.h"
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace PirateBeamLightDx11
{
struct alignas(16) Constants
{
    DirectX::XMFLOAT4 startRadius{},endIntensity{},colorCone{};
    DirectX::XMFLOAT4 previousStartRadius{},previousEndIntensity{},previousEyeCone{};
};
static_assert(sizeof(Constants)==96,"Beam cloud light b1 must be 96 bytes");
static_assert(offsetof(Constants,startRadius)==0);
static_assert(offsetof(Constants,endIntensity)==16);
static_assert(offsetof(Constants,colorCone)==32);
static_assert(offsetof(Constants,previousStartRadius)==48);
static_assert(offsetof(Constants,previousEndIntensity)==64);
static_assert(offsetof(Constants,previousEyeCone)==80);
inline Microsoft::WRL::ComPtr<ID3D11Device> owner;
inline Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
inline PirateBeamLight::Snapshot previous{},pending{};
inline DirectX::XMFLOAT3 previousEye{},pendingEye{};
inline float previousCone=0,pendingCone=0;
inline Constants uploaded{};
inline bool uploadedValid=false,pendingValid=false;
inline void Release()
{
    buffer.Reset();owner.Reset();previous={};pending={};previousEye={};pendingEye={};
    previousCone=pendingCone=0;uploaded={};uploadedValid=pendingValid=false;
}
inline void Bind(ID3D11Device* device,ID3D11DeviceContext* context,bool enabled,
    const DirectX::XMFLOAT3& eye,float rayConeSlope)
{
    if(owner.Get()!=device){Release();owner=device;}
    if(!buffer)
    {
        D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(Constants);
        desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if(FAILED(device->CreateBuffer(&desc,nullptr,&buffer)))
            throw std::runtime_error("Beam cloud light buffer creation failed");
    }
    const bool validEye=PirateBeamLight::Finite(eye);
    pending=enabled&&validEye?PirateBeamLight::Read():PirateBeamLight::Snapshot{};
    pendingEye=validEye?eye:DirectX::XMFLOAT3{};
    pendingCone=std::isfinite(rayConeSlope)?std::max(0.0f,rayConeSlope):0;
    pending.colorCone.w=pendingCone;pendingValid=true;
    Constants constants{};
    constants.startRadius=pending.startRadius;constants.endIntensity=pending.endIntensity;
    constants.colorCone=pending.colorCone;
    // Clearing simulation state must not erase the preceding drawn volume:
    // one clean frame needs that support to reject old illuminated history.
    constants.previousStartRadius=previous.startRadius;
    constants.previousEndIntensity=previous.endIntensity;
    constants.previousEyeCone={previousEye.x,previousEye.y,previousEye.z,previousCone};
    // Both shader history-eye reads require positive current/previous light.
    // Canonicalize only the upload copy while both are exactly zero; retain
    // real CPU eye/cone history for the first active frame and trailing frame.
    if(constants.endIntensity.w==0.0f&&constants.previousEndIntensity.w==0.0f)
    {
        constants.colorCone.w=0.0f;
        constants.previousEyeCone={};
    }
    if(!uploadedValid||std::memcmp(&uploaded,&constants,sizeof(constants))!=0)
    {
        context->UpdateSubresource(buffer.Get(),0,nullptr,&constants,0,0);
        uploaded=constants;uploadedValid=true;
    }
    ID3D11Buffer* cb=buffer.Get();context->PSSetConstantBuffers(1,1,&cb);
}
inline void CommitRenderedFrame()
{
    if(!pendingValid)return;
    previous=pending;previousEye=pendingEye;previousCone=pendingCone;pendingValid=false;
}
inline void Unbind(ID3D11DeviceContext* context)
{
    ID3D11Buffer* empty=nullptr;context->PSSetConstantBuffers(1,1,&empty);
    // No draw means no promotion of pending to the previous rendered light.
    pendingValid=false;
}
}
