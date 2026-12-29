#pragma once
#include "gameplay/environment/pirate_feather_weather_test.h"

// Included by the voyage renderer after its image upload and reflection paths
// are available. Only the optional weather button allocates these resources.
namespace FeatherWeatherSky
{
struct Resources
{
    FeatherWeather::Mode mode = FeatherWeather::Mode::Off;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> sky,restore;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11DepthStencilState> skyDepth;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11BlendState> mix;
    PirateRenderDX11::UiTextureAsset front,background;
};
struct CameraConstants { XMFLOAT4 eyeTime,rightAspect,upTanHalfFov,forward; };
inline Resources resources;
inline bool drawing=false,anchored=false;
inline XMFLOAT2 origin{},heading{0,1};
inline float startTime=0.f;

inline bool Prepare(FeatherWeather::Mode mode)
{
    if(!g_renderer.device) return false;
    if(resources.device.Get()==g_renderer.device.Get() && resources.mode==mode) return true;
    wchar_t exe[32768]{};
    const DWORD length=GetModuleFileNameW(nullptr,exe,DWORD(std::size(exe)));
    if(!length || length>=std::size(exe)) return false;
    const auto dir=std::filesystem::path(exe).parent_path()/L"scene";
    auto* device=g_renderer.device.Get();
    Resources next;
    ComPtr<ID3DBlob> code;
    const auto read=[&](const wchar_t* name) {
        code.Reset();
        return SUCCEEDED(D3DReadFileToBlob((dir/name).c_str(),&code));
    };
    if(!read(L"VoyageSkyVS.cso") ||
       FAILED(device->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&next.vs))) return false;
    const auto shader=[&](const wchar_t* name,ComPtr<ID3D11PixelShader>& ps) {
        return read(name) && SUCCEEDED(device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&ps));
    };
    const bool sunbreak=mode==FeatherWeather::Mode::Sunbreak;
    if(!shader(sunbreak?L"SunbreakSkyPS.cso":L"VoyageSkyPS.cso",next.sky) || !shader(L"VoyageSkyRestorePS.cso",next.restore)) return false;
    const auto map=[&](const wchar_t* name,PirateRenderDX11::UiTextureAsset& asset) {
        MenuBackgroundRaster image;
        if(!LoadBgraRasterFile((dir/name).wstring(),image)) return false;
        asset=CreateMenuBackgroundTexture(image);
        return asset.Get()!=nullptr;
    };
    if(!map(sunbreak?L"sunbreak_front.png":L"feather_ice.png",next.front) ||
       !map(sunbreak?L"sunbreak_sky.png":L"feather_sky.png",next.background)) return false;
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth=sizeof(CameraConstants);
    buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if(FAILED(device->CreateBuffer(&buffer,nullptr,&next.constants))) return false;
    D3D11_DEPTH_STENCIL_DESC ds{};
    ds.DepthEnable=TRUE;
    ds.DepthFunc=D3D11_COMPARISON_EQUAL;
    ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
    if(FAILED(device->CreateDepthStencilState(&ds,&next.skyDepth))) return false;
    D3D11_RASTERIZER_DESC rs{};
    rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
    if(FAILED(device->CreateRasterizerState(&rs,&next.raster))) return false;
    D3D11_BLEND_DESC blend{};
    auto& rt=blend.RenderTarget[0];
    rt.BlendEnable=TRUE;
    rt.SrcBlend=D3D11_BLEND_SRC_ALPHA;rt.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOp=D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha=D3D11_BLEND_ZERO;rt.DestBlendAlpha=D3D11_BLEND_ONE;rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    if(FAILED(device->CreateBlendState(&blend,&next.mix))) return false;
    next.mode=mode;
    next.device=g_renderer.device;
    resources=std::move(next);
    return true;
}

inline void BeginFrame(bool worldView,const XMFLOAT3& eye,const XMMATRIX& view,float time)
{
    static FeatherWeather::Mode lastMode=FeatherWeather::Mode::Off;
    static unsigned lastSelection=0;
    const bool volume=FeatherWeather::Volume();
    const bool enabled=worldView && FeatherWeather::Active() &&
        (volume ? SunbreakVolumeDx11::Prepare() : Prepare(FeatherWeather::mode));
    const auto currentMode=enabled ? FeatherWeather::mode : FeatherWeather::Mode::Off;
    const bool selectionChanged=lastSelection!=FeatherWeather::selectionRevision;
    if(currentMode!=lastMode || selectionChanged) {
        lastMode=currentMode;
        lastSelection=FeatherWeather::selectionRevision;
        ReflectionBudget::historyValid=false;
        g_renderer.cloudHistoryValid=false;
        CloudVolume::valid=false;
        CloudVolume::seaCloudProbeValid=false;
        CloudVolume::surfaceSunValid=false;
        // Moving around or briefly opening the map must not move a weather system.
        if(selectionChanged || !volume)anchored=false;
    }
    drawing=enabled && !volume;
    SunbreakVolumeDx11::rendering=enabled && volume;
    if(!enabled)return;
    if(anchored) {
        if(volume && !SunbreakVolumeDx11::resources.anchored)SunbreakVolumeDx11::SetAnchor(origin,heading);
        return;
    }
    const XMMATRIX camera=XMMatrixTranspose(view);
    XMFLOAT3 forward{},right{};
    XMStoreFloat3(&forward,camera.r[2]);
    XMStoreFloat3(&right,camera.r[0]);
    const float horizontal=std::hypot(forward.x,forward.z);
    heading=horizontal>.015f ? XMFLOAT2{forward.x/horizontal,forward.z/horizontal}:XMFLOAT2{-right.z,right.x};
    // Rotate the photographic sun's horizontal direction into the world.
    // Water glitter, cast shadows and sails then follow the same disc as the sky.
    const bool sunbreak=FeatherWeather::Sunlit();
    const float ahead=sunbreak ? .92288111f : .976f;
    const float left=sunbreak ? .38508499f : .218f;
    FeatherWeather::sunX=ahead*heading.x-left*heading.y;
    FeatherWeather::sunZ=ahead*heading.y+left*heading.x;
    ++g_game.weatherRevision;
    origin={eye.x,eye.z}; startTime=time; anchored=true;
    if(volume)SunbreakVolumeDx11::SetAnchor(origin,heading);
}

inline void Draw(const XMFLOAT3& eye,const XMMATRIX& view,const XMMATRIX& projection,float time,
                 bool restore=false,bool opticalSea=false)
{
    // Rotate rays and positions into the cloud's fixed reference azimuth.
    // Scene camera matrices, the ship, and the rest of the world stay live.
    const auto local=[](float x,float y,float z,float w) {
        return XMFLOAT4{x*heading.y-z*heading.x,y,x*heading.x+z*heading.y,w};
    };
    const XMMATRIX basis=XMMatrixTranspose(view);
    const auto axis=[&](size_t i,float w) {
        XMFLOAT3 v{};XMStoreFloat3(&v,basis.r[i]);
        return local(v.x,v.y,v.z,w);
    };
    const float px=XMVectorGetX(projection.r[0]),py=XMVectorGetY(projection.r[1]);
    const CameraConstants cb{
        local(eye.x-origin.x,eye.y,eye.z-origin.y,time-startTime),
        axis(0,py/px),axis(1,1.f/py),axis(2,opticalSea?1.f:0.f)};
    auto* c=g_renderer.context.Get();
    c->UpdateSubresource(resources.constants.Get(),0,nullptr,&cb,0,0);
    c->PSSetConstantBuffers(0,1,resources.constants.GetAddressOf());
    ID3D11ShaderResourceView* maps[]={restore?nullptr:resources.front.Get(),restore?nullptr:resources.background.Get(),
                                    restore?g_renderer.lowResSrv.Get():nullptr};
    c->PSSetShaderResources(0,3,maps);
    c->PSSetSamplers(0,1,g_renderer.linearSampler.GetAddressOf());
    c->OMSetDepthStencilState(resources.skyDepth.Get(),0);
    c->RSSetState(resources.raster.Get());
    c->OMSetBlendState(restore?resources.mix.Get():nullptr,nullptr,0xffffffff);
    c->IASetInputLayout(nullptr);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(resources.vs.Get(),nullptr,0);
    c->PSSetShader(restore?resources.restore.Get():resources.sky.Get(),nullptr,0);
    c->Draw(3,0);
    ID3D11ShaderResourceView* empty[3]{};
    c->PSSetShaderResources(0,3,empty);
    c->OMSetDepthStencilState(g_renderer.depthState.Get(),0);
    c->RSSetState(g_renderer.rasterState.Get());
    c->OMSetBlendState(nullptr,nullptr,0xffffffff);
    c->IASetInputLayout(g_renderer.inputLayout.Get());
    c->VSSetShader(g_renderer.meshVs.Get(),nullptr,0);
    c->PSSetShader(g_renderer.meshPs.Get(),nullptr,0);
    c->VSSetConstantBuffers(0,1,g_renderer.constants.GetAddressOf());
    c->PSSetConstantBuffers(0,1,g_renderer.constants.GetAddressOf());
}
}
