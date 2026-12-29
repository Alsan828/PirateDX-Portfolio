#pragma once
#include "pirate_graphics_showcase.h"
#include "pirate_graphics_showcase_camera.h"
#include "pirate_graphics_showcase_shader.h"

ComPtr<ID3DBlob> CompileShader(const char*,const char*,const char*);
ComPtr<ID3DBlob> CompileShader(const std::string&,const char*,const char*);

namespace PirateGraphicsDX11
{
inline ComPtr<ID3D11VertexShader> waterNoTessVs;
inline ComPtr<ID3D11DomainShader> waterDisplacementDs;
inline ComPtr<ID3D11HullShader> fixedHull;
inline ComPtr<ID3D11PixelShader> showcasePs,showcaseScreenPs;
inline ComPtr<ID3D11Buffer> showcaseConstants,showcaseScreenConstants;
inline ComPtr<ID3D11Buffer> showcaseWaterConstants;
inline ComPtr<ID3D11Texture2D> screenCopy;
inline ComPtr<ID3D11ShaderResourceView> screenCopySrv;
inline XMFLOAT4 showcaseProjection{},showcaseSplits{};
inline bool drawSceneScope=false;
struct RenderOverrides
{
    struct Entry {bool* value=nullptr;bool previous=false,forced=false;};
    std::array<Entry,6> entries{};
    void Force(std::size_t i,bool& value,bool forced)
    {
        entries[i]={&value,value,forced};value=forced;
    }
    RenderOverrides()
    {
        const auto& s=PirateGraphics::showcase;
        if(!s.clouds||!s.atmosphere)Force(0,g_game.debugVolumetricCloudsEnabled,false);
        if(!s.atmosphere)Force(1,g_game.debugVolumetricLightEnabled,false);
        if(!s.wind)Force(2,g_game.debugWindVisualsEnabled,false);
        if(!s.shoreline)Force(3,g_game.debugShorelineEnabled,false);
        if(!s.shadows)Force(4,g_game.debugSceneShadowsEnabled,false);
        if(!s.fire)Force(5,g_game.debugFireBloomEnabled,false);
    }
    ~RenderOverrides()
    {
        for(auto& entry:entries)if(entry.value&&*entry.value==entry.forced)*entry.value=entry.previous;
    }
};
inline bool AllowObject(const Object& object)
{
    const auto& s=PirateGraphics::showcase;
    using Group=PirateGraphics::RenderGroup;
    if(object.graphicsGroup==Group::OwnShip&&!s.ownShip)return false;
    if(object.graphicsGroup==Group::OtherShip&&!s.otherShips)return false;
    if(object.graphicsGroup==Group::Actors&&!s.actors)return false;
    if(object.foliageSurface&&!s.foliage)return false;
    if(object.mesh.authoredSurface&&object.mesh.authoredSurface->townBuilding&&!s.authoredBuildings)return false;
    if(object.mesh.authoredSurface&&object.mesh.authoredSurface->thinGlass&&!s.glass)return false;
    if((object.waterSpray||object.softWaterParticle||object.explosionTransparent||object.stylizedEffectKind>.5f)&&!s.particles)return false;
    return true;
}
struct GroupScope
{
    std::vector<Object>& objects;
    std::size_t first;
    PirateGraphics::RenderGroup group;
    GroupScope(std::vector<Object>& list,PirateGraphics::RenderGroup value):objects(list),first(list.size()),group(value){}
    ~GroupScope(){for(std::size_t i=first;i<objects.size();++i)objects[i].graphicsGroup=group;}
};
inline void TagRange(std::vector<Object>& objects,std::size_t first,PirateGraphics::RenderGroup group)
{
    for(std::size_t i=first;i<objects.size();++i)objects[i].graphicsGroup=group;
}
inline void EnsureShowcaseShaders()
{
    if(showcasePs)return;
    auto ps=CompileShader(kShowcaseMeshShader,"PSShowcase","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&showcasePs),"Showcase mesh PS");
    auto hs=CompileShader(kShowcaseFixedHullShader,"HSShowcase","hs_5_0");
    ThrowIfFailed(g_renderer.device->CreateHullShader(hs->GetBufferPointer(),hs->GetBufferSize(),nullptr,&fixedHull),"Showcase fixed HS");
    auto screen=CompileShader(kShowcaseScreenShader,"PSShowcaseScreen","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(screen->GetBufferPointer(),screen->GetBufferSize(),nullptr,&showcaseScreenPs),"Showcase screen PS");
    D3D11_BUFFER_DESC desc{};desc.ByteWidth=32;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&showcaseConstants),"Showcase constants");
    desc.ByteWidth=48;ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&showcaseScreenConstants),"Showcase screen constants");
    desc.ByteWidth=16;ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&showcaseWaterConstants),"Showcase water stage constants");
}
inline std::array<ComPtr<ID3D11RasterizerState>,4> showcaseRasters;
inline ID3D11RasterizerState* Raster(bool water)
{
    const auto& s=PirateGraphics::showcase;
    const bool wire=s.wireframe||(water&&s.waterWireframe);
    if(!wire&&s.cullBackFaces)return g_renderer.rasterState.Get();
    const unsigned key=(wire?1u:0u)+(s.cullBackFaces?0u:2u);
    if(!showcaseRasters[key]) {
        D3D11_RASTERIZER_DESC desc{};g_renderer.rasterState->GetDesc(&desc);
        desc.FillMode=wire?D3D11_FILL_WIREFRAME:D3D11_FILL_SOLID;
        if(!s.cullBackFaces)desc.CullMode=D3D11_CULL_NONE;
        ThrowIfFailed(g_renderer.device->CreateRasterizerState(&desc,&showcaseRasters[key]),"Showcase raster state");
    }
    return showcaseRasters[key].Get();
}
struct DrawScope
{
    ComPtr<ID3D11RasterizerState> oldRaster;
    ComPtr<ID3D11PixelShader> oldPs;
    bool raster=false,pixel=false;
    explicit DrawScope(const Object& object)
    {
        const auto& settings=PirateGraphics::showcase;
        if(!drawSceneScope)return;
        ++PirateGraphics::submittedObjects;PirateGraphics::submittedIndices+=object.mesh.indexCount;
        if(settings.wireframe||!settings.cullBackFaces) {
            g_renderer.context->RSGetState(&oldRaster);g_renderer.context->RSSetState(Raster(false));raster=true;
        }
        if(settings.meshView) {
            EnsureShowcaseShaders();g_renderer.context->PSGetShader(&oldPs,nullptr,nullptr);
            XMFLOAT4 tint{.74f,.78f,.84f,1};
            switch(object.graphicsGroup) {
            case PirateGraphics::RenderGroup::OwnShip:tint={1,.55f,.1f,1};break;
            case PirateGraphics::RenderGroup::OtherShip:tint={1,.15f,.2f,1};break;
            case PirateGraphics::RenderGroup::Actors:tint={.15f,1,.4f,1};break;
            default:if(object.foliageSurface)tint={.1f,.45f,.15f,1};break;
            }
            const XMFLOAT4 data[]={{float(settings.meshView),16,0,0},tint};
            g_renderer.context->UpdateSubresource(showcaseConstants.Get(),0,nullptr,data,0,0);
            auto* constants=showcaseConstants.Get();g_renderer.context->PSSetConstantBuffers(12,1,&constants);
            g_renderer.context->PSSetShader(showcasePs.Get(),nullptr,0);pixel=true;
        }
    }
    ~DrawScope()
    {
        if(pixel)g_renderer.context->PSSetShader(oldPs.Get(),nullptr,0);
        if(raster)g_renderer.context->RSSetState(oldRaster.Get());
    }
};
struct SceneScope
{
    bool previous;
    SceneScope():previous(drawSceneScope){drawSceneScope=true;}
    ~SceneScope(){drawSceneScope=previous;}
};
inline bool CameraMessage(HWND hwnd,UINT message,WPARAM w,LPARAM l)
{
    if(g_game.flow!=GameFlow::Playing)return false;
    if(PirateGraphics::FlyInput(hwnd,message,w,l,g_game.debugPanelOpen))return true;
    if(!PirateGraphics::flyCamera.enabled || g_game.debugPanelOpen)return false;
    if((message==WM_KEYDOWN||message==WM_KEYUP) && w!=VK_F1 && w!=VK_F2 && w!=VK_ESCAPE)return true;
    return message==WM_MBUTTONDOWN||message==WM_MBUTTONUP||message==WM_XBUTTONDOWN||message==WM_XBUTTONUP;
}
inline void ShutdownShowcase()
{
    PirateGraphics::flyCamera.enabled=false;PirateGraphics::AdvanceCamera(g_renderer.hwnd,0,false);
    waterNoTessVs.Reset();waterDisplacementDs.Reset();fixedHull.Reset();showcasePs.Reset();showcaseScreenPs.Reset();
    showcaseConstants.Reset();showcaseScreenConstants.Reset();showcaseWaterConstants.Reset();screenCopySrv.Reset();screenCopy.Reset();
    for(auto& raster:showcaseRasters)raster.Reset();
}
}
