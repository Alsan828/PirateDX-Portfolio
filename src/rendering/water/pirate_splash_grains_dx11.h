#pragma once
#include "pirate_splash_grains_shader.h"
#include "pirate_ocean_interaction_v2_controls.h"

namespace SplashGrains
{
struct Parcel { XMFLOAT4 centre, axisX, axisY, axisZ, motion, sampling; };
struct Frame { XMMATRIX view, projection; XMFLOAT4 lightDir, sun, ambient, fog, range, windAndPixel; };
constexpr UINT Capacity=64;
constexpr UINT MaxGrains=3072;
static_assert(6*MaxGrains<=65536);
static_assert(sizeof(Parcel)==96 && sizeof(Frame)==224);
inline ComPtr<ID3D11VertexShader> vs;
inline ComPtr<ID3D11PixelShader> ps;
inline ComPtr<ID3D11Buffer> sources, camera, indices;
inline ComPtr<ID3D11RasterizerState> raster;

inline void Initialize()
{
    auto* d=g_renderer.device.Get();
    const auto v=CompileShader(kSplashGrainShader,"VSSplashGrains","vs_5_0");
    const auto p=CompileShader(kSplashGrainShader,"PSSplashGrains","ps_5_0");
    ThrowIfFailed(d->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,vs.ReleaseAndGetAddressOf()),"Spray grains VS");
    ThrowIfFailed(d->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,ps.ReleaseAndGetAddressOf()),"Spray grains PS");
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(Parcel)*Capacity;
    desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    desc.Usage=D3D11_USAGE_DYNAMIC;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
    ThrowIfFailed(d->CreateBuffer(&desc,nullptr,sources.ReleaseAndGetAddressOf()),"Spray parcels");
    desc.ByteWidth=sizeof(Frame);
    desc.Usage=D3D11_USAGE_DEFAULT;
    desc.CPUAccessFlags=0;
    ThrowIfFailed(d->CreateBuffer(&desc,nullptr,camera.ReleaseAndGetAddressOf()),"Spray camera");
    // Keep the shader's vertex/6 grain ID and reuse the two equal quad corners.
    std::array<uint16_t,6*MaxGrains> corners{};
    constexpr uint16_t quad[]={0,1,2,0,2,5};
    for(UINT i=0;i<corners.size();++i)
        corners[i]=static_cast<uint16_t>((i/6)*6+quad[i%6]);
    D3D11_BUFFER_DESC indexDesc{};
    indexDesc.ByteWidth=sizeof(corners);
    indexDesc.BindFlags=D3D11_BIND_INDEX_BUFFER;
    indexDesc.Usage=D3D11_USAGE_IMMUTABLE;
    D3D11_SUBRESOURCE_DATA initialIndices{};
    initialIndices.pSysMem=corners.data();
    ThrowIfFailed(d->CreateBuffer(&indexDesc,&initialIndices,indices.ReleaseAndGetAddressOf()),"Spray quad indices");
    D3D11_RASTERIZER_DESC rs{};
    rs.CullMode=D3D11_CULL_NONE;rs.FillMode=D3D11_FILL_SOLID;rs.DepthClipEnable=TRUE;
    ThrowIfFailed(d->CreateRasterizerState(&rs,raster.ReleaseAndGetAddressOf()),"Spray rasterizer");
}

inline int Family(const Object& o)
{
    if(!o.softWaterParticle || o.effectAge == kHullWaterContactEffectAge || o.mesh.authoredSurface || o.alphaBlended || o.additiveBlended ||
        o.explosionTransparent || o.stylizedEffectKind>.5f || IsPostAtmosphereTransparent(o) ||
        !std::isfinite(o.softParticleKind) || !PirateGraphicsDX11::AllowObject(o))return -1;
    const int tag=static_cast<int>(o.softParticleKind);
    if(tag>=CannonPlume && tag<=LocalBodyPlume)return 4;
    if(tag>=512 && tag<544) {
        constexpr int airFamilies[]={2,1,2,3};
        return airFamilies[(tag-512)/8];
    }
    // Keep the below-water bubble, surface ripple and atmospheric cloud-wisp
    // consumers on their respective depth/material paths.
    if(tag<0 || tag>=256 || o.effectSeed==-1.0f)return -1;
    if(tag<64 && !IsRenderMesh(o.mesh,g_shipImpactStreamMesh) &&
        !IsRenderMesh(o.mesh,g_shipSpraySheetMesh) && !IsRenderMesh(o.mesh,g_shipSprayStreamMesh) &&
        !IsRenderMesh(o.mesh,g_shipSprayDropletMesh) && !IsRenderMesh(o.mesh,g_shipSprayMistMesh) &&
        std::none_of(g_shipImpactWaterMeshes.begin(),g_shipImpactWaterMeshes.end(),
            [&](const RenderMesh& mesh){return IsRenderMesh(o.mesh,mesh);}))return -1;
    if(IsRenderMesh(o.mesh,g_shipImpactStreamMesh) && (tag&3)==0)return 1;
    return tag&3;
}

inline UINT ParticleCount(int family,int tag)
{
    if(tag==LocalCannonPlume)return 768;
    if(tag==LocalBodyPlume)return 2048;
    constexpr UINT counts[]={896,192,36,60,MaxGrains};
    return counts[family];
}

inline Parcel Describe(const Object& o,int family)
{
    const XMMATRIX world=ObjectWorld(o);
    const auto& mesh=o.mesh;
    const float halfY=std::max((mesh.localBoundsMaxY-mesh.localBoundsMinY)*.5f,.005f);
    const bool card=IsRenderMesh(mesh,g_shipSpraySheetMesh) || IsRenderMesh(mesh,g_shipSprayStreamMesh) ||
        IsRenderMesh(mesh,g_shipSprayDropletMesh) || IsRenderMesh(mesh,g_shipSprayMistMesh) || o.softParticleKind>=512;
    const float halfX=card && o.softParticleKind>=512 ? 1.f :
        (IsRenderMesh(mesh,g_shipImpactStreamMesh) ? .42f : std::clamp(mesh.localBoundsRadius*.75f,.05f,1.25f));
    Parcel p{};
    if(family==4) {
        p.centre={o.position.x,o.position.y,o.position.z,o.softParticleAge};
        const float c=std::cos(o.rotation.y),s=std::sin(o.rotation.y);
        p.axisX={c*o.scale.x,0,-s*o.scale.x,o.effectSeed};
        p.axisY={0,o.scale.y,0,4};
        p.axisZ={s*o.scale.z,0,c*o.scale.z,o.softParticleLodFade};
        p.motion={o.effectAge,o.softParticleStrength,0,std::max({o.scale.x,o.scale.y,o.scale.z})};
        p.sampling.z=(o.softParticleKind==BodyPlume || o.softParticleKind==LocalBodyPlume) ? 1.f : 0.f;
        return p;
    }
    XMStoreFloat4(&p.centre,XMVector3TransformCoord(XMLoadFloat3(&mesh.localBoundsCenter),world));
    XMStoreFloat4(&p.axisX,world.r[0]*halfX);
    XMStoreFloat4(&p.axisY,world.r[1]*halfY);
    XMStoreFloat4(&p.axisZ,world.r[2]*(card ? 0.f : halfX*.78f));
    const float x=XMVectorGetX(XMVector3Length(XMLoadFloat4(&p.axisX)));
    const float y=XMVectorGetX(XMVector3Length(XMLoadFloat4(&p.axisY)));
    const float z=XMVectorGetX(XMVector3Length(XMLoadFloat4(&p.axisZ)));
    const float size=std::max({x,y,z,.002f});
    if(card) {
        // Face-on source cards often have unit Z scale even for a 1 cm drop.
        XMStoreFloat4(&p.axisZ,XMVector3Normalize(world.r[2])*(std::min(x,y)*.56f));
    }
    p.centre.w=std::clamp(o.softParticleAge,0.f,1.f);
    p.axisX.w=o.effectSeed+o.softParticleKind*.193f;
    p.axisY.w=static_cast<float>(family);
    p.axisZ.w=std::clamp(o.softParticleLodFade,0.f,1.f);
    p.motion={o.effectAge>0 ? o.effectAge : p.centre.w*.60f,o.softParticleStrength,0.f,size};
    if(o.effectAge<0) {p.motion.x=g_game.timeSeconds;p.motion.z=1;}
    return p;
}

class Pass
{
    bool active=false, frameReady=false;
    float pixelFocalLength=1.f;
    ComPtr<ID3D11VertexShader> oldVS;
    ComPtr<ID3D11PixelShader> oldPS;
    ComPtr<ID3D11InputLayout> oldLayout;
    ComPtr<ID3D11RasterizerState> oldRaster;
    ComPtr<ID3D11Buffer> oldSources,oldCameraVS,oldCameraPS;
    ComPtr<ID3D11Buffer> oldIndices;
    DXGI_FORMAT indexFormat{};
    UINT indexOffset=0;
    D3D11_PRIMITIVE_TOPOLOGY oldTopology{};
public:
    void Restore()
    {
        if(!active)return;
        auto* c=g_renderer.context.Get();
        c->VSSetShader(oldVS.Get(),nullptr,0);c->PSSetShader(oldPS.Get(),nullptr,0);
        ID3D11Buffer* saved[]={oldSources.Get(),oldCameraVS.Get()};
        c->VSSetConstantBuffers(11,2,saved);
        auto* originalPS=oldCameraPS.Get();c->PSSetConstantBuffers(12,1,&originalPS);
        c->IASetInputLayout(oldLayout.Get());c->IASetPrimitiveTopology(oldTopology);c->RSSetState(oldRaster.Get());
        c->IASetIndexBuffer(oldIndices.Get(),indexFormat,indexOffset);
        active=false;
    }
    ~Pass(){Restore();}
    void Draw(const std::vector<std::pair<float,const Object*>>& order,size_t start,UINT count,int family,
        const XMMATRIX& view,const XMMATRIX& projection)
    {
        auto* c=g_renderer.context.Get();
        if(!frameReady) {
            D3D11_VIEWPORT vp{};UINT n=1;c->RSGetViewports(&n,&vp);
            XMFLOAT4X4 proj;XMStoreFloat4x4(&proj,projection);
            pixelFocalLength=std::max(1.f,.5f*vp.Height*proj._22);
            Frame f{XMMatrixTranspose(view),XMMatrixTranspose(projection),g_renderSceneLightDirection,
                g_renderSceneLightColorIntensity,g_renderFogAmbientColor,g_renderFogColor,g_renderFogParams,
                {g_game.windDirection.x*g_game.windStrength,g_game.windDirection.y*g_game.windStrength,
                1.f/pixelFocalLength,SmoothStep01(g_game.stormOcean.stormIntensity/.16f)}};
            c->UpdateSubresource(camera.Get(),0,nullptr,&f,0,0);frameReady=true;
        }
        if(!active) {
            c->VSGetShader(oldVS.ReleaseAndGetAddressOf(),nullptr,nullptr);
            c->PSGetShader(oldPS.ReleaseAndGetAddressOf(),nullptr,nullptr);
            c->VSGetConstantBuffers(11,1,oldSources.ReleaseAndGetAddressOf());
            c->VSGetConstantBuffers(12,1,oldCameraVS.ReleaseAndGetAddressOf());
            c->PSGetConstantBuffers(12,1,oldCameraPS.ReleaseAndGetAddressOf());
            c->IAGetInputLayout(oldLayout.ReleaseAndGetAddressOf());c->IAGetPrimitiveTopology(&oldTopology);
            c->IAGetIndexBuffer(oldIndices.ReleaseAndGetAddressOf(),&indexFormat,&indexOffset);
            c->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R16_UINT,0);
            c->RSGetState(oldRaster.ReleaseAndGetAddressOf());c->RSSetState(raster.Get());
            c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ID3D11Buffer* buffers[]={sources.Get(),camera.Get()};c->VSSetConstantBuffers(11,2,buffers);
            c->PSSetConstantBuffers(12,1,&buffers[1]);
            c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);active=true;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        ThrowIfFailed(c->Map(sources.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Upload spray parcels");
        auto* rows=static_cast<Parcel*>(mapped.pData);
        UINT maxGrains=1;
        UINT localPlumes=0;
        for(UINT i=0;i<count;++i) {
            const auto& source=order[start+i];
            const int tag=static_cast<int>(source.second->softParticleKind);
            Parcel row=Describe(*source.second,family);
            const float pixels=row.motion.w*pixelFocalLength/std::max(source.first,.05f);
            const float detail=std::clamp(pixels/(family==0 ? 110.f : 40.f),0.f,1.f);
            const float fraction=.10f+.90f*detail;
            const float population=ParticleCount(family,tag)*fraction;
            row.sampling.x=population;
            row.sampling.y=std::min(2.0f,1.f/std::sqrt(fraction));
            if(tag==LocalCannonPlume || tag==LocalBodyPlume) {
                row.sampling.y*=tag==LocalCannonPlume ? .8f : .9f;
                ++localPlumes;
            }
            maxGrains=std::max(maxGrains,static_cast<UINT>(std::ceil(population)));
            rows[i]=row;
        }
        c->Unmap(sources.Get(),0);
        c->DrawIndexedInstanced(6*maxGrains,count,0,0,0);
        OceanInteractionV2Controls::contactPlumeDraws+=localPlumes;
    }
};
}
