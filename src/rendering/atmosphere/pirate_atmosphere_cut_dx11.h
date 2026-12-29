#pragma once
#include "pirate_atmosphere_cut_state.h"
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace PirateAtmosphereCutDx11
{
struct alignas(16) Constants
{
    DirectX::XMFLOAT4 meta{};
    std::array<DirectX::XMFLOAT4,PirateAtmosphereCut::Capacity> startRadius{},endStrength{};
    std::array<DirectX::XMFLOAT4,PirateAtmosphereCut::Capacity> previousStartRadius{},previousEndStrength{};
    DirectX::XMFLOAT4 previousEye{};
};
static_assert(sizeof(Constants)==800,"Atmosphere b3 CPU/HLSL layout must agree");
static_assert(offsetof(Constants,previousEye)==784,"Atmosphere previous eye must follow all four arrays");
inline Microsoft::WRL::ComPtr<ID3D11Device> owner;
inline Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
inline PirateAtmosphereCut::Snapshot previous{};
inline DirectX::XMFLOAT3 previousEye{};
inline DirectX::XMFLOAT2 previousWind{};
inline std::uint64_t previousEpoch=0;
inline Constants uploaded{};
inline bool uploadedValid=false;
inline void Bind(ID3D11Device* device,ID3D11DeviceContext* context,bool enabled,
                 const DirectX::XMFLOAT3& eye,const DirectX::XMFLOAT2& wind,float rayConeSlope)
{
    if(owner.Get()!=device)
    {
        buffer.Reset();owner=device;previous={};previousEye=eye;previousWind=wind;uploadedValid=false;
    }
    if(!buffer)
    {
        D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(Constants);
        desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        if(FAILED(device->CreateBuffer(&desc,nullptr,&buffer)))
            throw std::runtime_error("Atmosphere cut buffer creation failed");
    }
    if(!enabled||previousEpoch!=PirateAtmosphereCut::epoch)
    {previous={};previousEye=eye;previousWind=wind;}
    const auto current=enabled?PirateAtmosphereCut::Read():PirateAtmosphereCut::Snapshot{};
    Constants constants{};
    constants.meta={static_cast<float>(current.count),static_cast<float>(previous.count),0,0};
    if(current.count||previous.count)
    {
        const float wx=wind.x-previousWind.x,wz=wind.y-previousWind.y;
        // Reprojection views old cuts from the previous camera and advected
        // world point. A conservative dirty envelope covers both ray families.
        constants.meta.z=std::sqrt(PirateAtmosphereCut::DistanceSquared(eye,previousEye))+
            56.0f*std::sqrt(wx*wx+wz*wz);
        constants.meta.w=std::max(0.0f,rayConeSlope);
    }
    constants.startRadius=current.startRadius;constants.endStrength=current.endStrength;
    constants.previousStartRadius=previous.startRadius;constants.previousEndStrength=previous.endStrength;
    if(current.count||previous.count)
        constants.previousEye={previousEye.x,previousEye.y,previousEye.z,0};
    if(!uploadedValid||std::memcmp(&uploaded,&constants,sizeof(constants))!=0)
    {
        context->UpdateSubresource(buffer.Get(),0,nullptr,&constants,0,0);
        uploaded=constants;uploadedValid=true;
    }
    ID3D11Buffer* binding=buffer.Get();context->PSSetConstantBuffers(3,1,&binding);
    previous=current;previousEpoch=PirateAtmosphereCut::epoch;previousEye=eye;previousWind=wind;
}
}
