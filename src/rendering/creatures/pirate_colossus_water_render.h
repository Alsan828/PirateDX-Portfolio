#pragma once

#include "rendering/effects/pirate_render_weapon_trail_shader.h"
#include <array>
#include <string>
#include <utility>

// Include after the two colossus models, Sky effects and the ordinary mesh
// draw helpers. This auxiliary pass never changes the main colour or depth.
ComPtr<ID3DBlob> CompileShader(const char*,const char*,const char*);
ComPtr<ID3DBlob> CompileShader(const std::string&,const char*,const char*);

namespace PirateColossusWater
{
inline constexpr const char* kBodyMaskShader = R"COLOSSUS_MASK(
float4 PSMain() : SV_TARGET0
{
    return float4(0.0f, 0.0f, 0.0f, 1.0f);
}
)COLOSSUS_MASK";

inline ComPtr<ID3D11Texture2D> texture;
inline ComPtr<ID3D11RenderTargetView> rtv;
inline ComPtr<ID3D11ShaderResourceView> srv;
inline ComPtr<ID3D11PixelShader> maskPs,waterGlowPs;
inline ComPtr<ID3D11BlendState> maskBlend,glowBlend;
inline ComPtr<ID3D11Buffer> drawConstants;
inline UINT width=0,height=0;
inline bool frameReady=false;

inline bool SameMesh(const RenderMesh& object,const RenderMesh& source)
{
    // Empty slots must never identify an unrelated empty Object. Both buffer
    // identities are stable for the generated bodies and dynamic eye trail.
    return source.vertexBuffer && source.indexBuffer &&
        object.vertexBuffer.Get()==source.vertexBuffer.Get() &&
        object.indexBuffer.Get()==source.indexBuffer.Get() &&
        object.indexFormat==source.indexFormat;
}

inline bool IsBody(const Object& object)
{
    if(SameMesh(object.mesh,PirateSkyRavager::Model::jawMesh))return true;
    for(const auto& mesh:PirateSkyRavager::Model::meshes)
        if(SameMesh(object.mesh,mesh))return true;
    for(const auto& mesh:PirateColossusTest::Model::meshes)
        if(SameMesh(object.mesh,mesh))return true;
    return false;
}

inline bool IsGlow(const Object& object)
{
    return SameMesh(object.mesh,PirateSkyRavager::Effects::trailMesh) ||
        SameMesh(object.mesh,PirateSkyRavager::Effects::eyeMesh) ||
        SameMesh(object.mesh,PirateSkyRavager::BiteRender::mesh) ||
        SameMesh(object.mesh,PirateSkyRavager::TailRender::mesh);
}

inline void Release()
{
    frameReady=false;width=height=0;
    srv.Reset();rtv.Reset();texture.Reset();
    maskPs.Reset();waterGlowPs.Reset();maskBlend.Reset();glowBlend.Reset();drawConstants.Reset();
}

inline void Initialize()
{
    if(maskPs && waterGlowPs && maskBlend && glowBlend && drawConstants)return;
    ComPtr<ID3D11PixelShader> nextMaskPs,nextGlowPs;
    ComPtr<ID3D11BlendState> nextMaskBlend,nextGlowBlend;
    ComPtr<ID3D11Buffer> nextConstants;
    const auto maskCode=CompileShader(kBodyMaskShader,"PSMain","ps_5_0");
    const auto glowCode=CompileShader(std::string("#define SKY_UNDERWATER_GLOW 1\n")+
        PirateRender::kOriginalWeaponTrailPixelShader,"PSMain","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(maskCode->GetBufferPointer(),
        maskCode->GetBufferSize(),nullptr,&nextMaskPs),"Colossus water body-mask shader");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(glowCode->GetBufferPointer(),
        glowCode->GetBufferSize(),nullptr,&nextGlowPs),"Colossus underwater glow shader");

    D3D11_BLEND_DESC blend{};
    for(auto& state:blend.RenderTarget) {
        state.SrcBlend=D3D11_BLEND_ONE;state.DestBlend=D3D11_BLEND_ZERO;state.BlendOp=D3D11_BLEND_OP_ADD;
        state.SrcBlendAlpha=D3D11_BLEND_ONE;state.DestBlendAlpha=D3D11_BLEND_ZERO;state.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    }
    blend.RenderTarget[0].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALPHA;
    ThrowIfFailed(g_renderer.device->CreateBlendState(&blend,&nextMaskBlend),"Colossus water body-mask blend");
    auto& target=blend.RenderTarget[0];
    target.BlendEnable=TRUE;
    target.SrcBlend=D3D11_BLEND_SRC_ALPHA;target.DestBlend=D3D11_BLEND_ONE;target.BlendOp=D3D11_BLEND_OP_ADD;
    target.SrcBlendAlpha=D3D11_BLEND_ZERO;target.DestBlendAlpha=D3D11_BLEND_ONE;target.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
    ThrowIfFailed(g_renderer.device->CreateBlendState(&blend,&nextGlowBlend),"Colossus underwater glow blend");

    D3D11_BUFFER_DESC constants{};
    constants.ByteWidth=sizeof(ConstantBuffer);constants.Usage=D3D11_USAGE_DEFAULT;
    constants.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&constants,nullptr,&nextConstants),"Colossus water draw constants");
    maskPs=std::move(nextMaskPs);waterGlowPs=std::move(nextGlowPs);
    maskBlend=std::move(nextMaskBlend);glowBlend=std::move(nextGlowBlend);drawConstants=std::move(nextConstants);
}

inline void EnsureTarget(UINT nextWidth,UINT nextHeight)
{
    if(texture && rtv && srv && width==nextWidth && height==nextHeight)return;
    ComPtr<ID3D11Texture2D> nextTexture;
    ComPtr<ID3D11RenderTargetView> nextRtv;
    ComPtr<ID3D11ShaderResourceView> nextSrv;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=nextWidth;desc.Height=nextHeight;desc.MipLevels=desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&nextTexture),"Colossus water auxiliary texture");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(nextTexture.Get(),nullptr,&nextRtv),"Colossus water auxiliary RTV");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(nextTexture.Get(),nullptr,&nextSrv),"Colossus water auxiliary SRV");
    texture=std::move(nextTexture);rtv=std::move(nextRtv);srv=std::move(nextSrv);
    width=nextWidth;height=nextHeight;
}

// Exact binding restoration also covers an early exception during mesh
// preparation. Per-draw constants use our own buffer, so the previous main b0
// contents and the authored constant-upload cache remain untouched.
class PipelineScope
{
    ID3D11DeviceContext* context;
    std::array<ComPtr<ID3D11RenderTargetView>,D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT> targets;
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11DepthStencilState> depthState;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11GeometryShader> gs;
    ComPtr<ID3D11HullShader> hs;
    ComPtr<ID3D11DomainShader> ds;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> vertex,index,vsConstants,psConstants;
    ComPtr<ID3D11ShaderResourceView> previousAux;
    std::array<D3D11_VIEWPORT,D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE> viewports{};
    UINT viewportCount=static_cast<UINT>(viewports.size()),stride=0,vertexOffset=0,indexOffset=0;
    UINT stencil=0,sampleMask=0;
    DXGI_FORMAT indexFormat=DXGI_FORMAT_UNKNOWN;
    D3D11_PRIMITIVE_TOPOLOGY topology=D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    FLOAT blendFactor[4]{};
    bool showcaseScope;
public:
    PipelineScope():context(g_renderer.context.Get()),showcaseScope(PirateGraphicsDX11::drawSceneScope)
    {
        ID3D11RenderTargetView* raw[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
        context->OMGetRenderTargets(static_cast<UINT>(targets.size()),raw,&depth);
        for(std::size_t i=0;i<targets.size();++i)targets[i].Attach(raw[i]);
        context->OMGetBlendState(&blend,blendFactor,&sampleMask);
        context->OMGetDepthStencilState(&depthState,&stencil);
        context->RSGetState(&raster);context->RSGetViewports(&viewportCount,viewports.data());
        context->VSGetShader(&vs,nullptr,nullptr);context->PSGetShader(&ps,nullptr,nullptr);
        context->GSGetShader(&gs,nullptr,nullptr);context->HSGetShader(&hs,nullptr,nullptr);context->DSGetShader(&ds,nullptr,nullptr);
        context->IAGetInputLayout(&layout);context->IAGetPrimitiveTopology(&topology);
        context->IAGetVertexBuffers(0,1,&vertex,&stride,&vertexOffset);
        context->IAGetIndexBuffer(&index,&indexFormat,&indexOffset);
        context->VSGetConstantBuffers(0,1,&vsConstants);context->PSGetConstantBuffers(0,1,&psConstants);
        context->PSGetShaderResources(17,1,&previousAux);
        ID3D11ShaderResourceView* empty=nullptr;context->PSSetShaderResources(17,1,&empty);
        // DrawPreparedMeshObject's showcase hook must not replace our PS.
        // Raster(false) below still follows the main scene's raster options.
        PirateGraphicsDX11::drawSceneScope=false;
    }
    ~PipelineScope()
    {
        PirateGraphicsDX11::drawSceneScope=showcaseScope;
        ID3D11RenderTargetView* raw[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
        for(std::size_t i=0;i<targets.size();++i)raw[i]=targets[i].Get();
        context->OMSetRenderTargets(static_cast<UINT>(targets.size()),raw,depth.Get());
        context->OMSetBlendState(blend.Get(),blendFactor,sampleMask);context->OMSetDepthStencilState(depthState.Get(),stencil);
        context->RSSetState(raster.Get());context->RSSetViewports(viewportCount,viewports.data());
        context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);
        context->GSSetShader(gs.Get(),nullptr,0);context->HSSetShader(hs.Get(),nullptr,0);context->DSSetShader(ds.Get(),nullptr,0);
        context->IASetInputLayout(layout.Get());context->IASetPrimitiveTopology(topology);
        auto* oldVertex=vertex.Get();context->IASetVertexBuffers(0,1,&oldVertex,&stride,&vertexOffset);
        context->IASetIndexBuffer(index.Get(),indexFormat,indexOffset);
        auto* oldVsConstants=vsConstants.Get();auto* oldPsConstants=psConstants.Get();
        context->VSSetConstantBuffers(0,1,&oldVsConstants);context->PSSetConstantBuffers(0,1,&oldPsConstants);
        auto* oldAux=previousAux.Get();context->PSSetShaderResources(17,1,&oldAux);
    }
    PipelineScope(const PipelineScope&)=delete;
    PipelineScope& operator=(const PipelineScope&)=delete;
};

inline bool VisibleCandidate(const Object& object,const RenderFrustum& frustum,bool glow)
{
    // These exact generated meshes use the ordinary mesh VS, opaque vertex
    // alpha and no authored-material rebinding. Their body flags are zero;
    // eye/trail flags.x=11 does not select the VS sail deformation (0.5..1.5).
    return !object.collisionOnly && !object.firstPersonViewmodel &&
        (glow || PirateGraphics::showcase.dynamicScene) &&
        !object.mesh.authoredSurface && object.mesh.vertexBuffer && object.mesh.indexBuffer &&
        object.mesh.indexCount>0 && PirateGraphicsDX11::AllowObject(object) &&
        IsObjectVisibleInFrustum(object,frustum,glow?.20f:0.0f);
}

inline void Render(const XMMATRIX& view,const XMMATRIX& projection,bool enabled)
{
    frameReady=false;
    if(!enabled || !g_renderer.device || !g_renderer.context || !g_renderer.depthView ||
        !g_renderer.fogDepthState || !g_renderer.meshVs || !g_renderer.inputLayout)return;
    const auto nextWidth=static_cast<UINT>(SceneRenderWidth()),nextHeight=static_cast<UINT>(SceneRenderHeight());
    if(!nextWidth || !nextHeight)return;
    const RenderFrustum frustum=BuildRenderFrustum(view,projection);
    bool hasCandidate=false;
    for(const auto& object:g_dynamicObjects) {
        const bool glow=IsGlow(object);
        if((glow || IsBody(object)) && VisibleCandidate(object,frustum,glow)) {hasCandidate=true;break;}
    }
    if(!hasCandidate)return;
    Initialize();EnsureTarget(nextWidth,nextHeight);
    PipelineScope restore;
    auto* context=g_renderer.context.Get();
    const FLOAT clear[4]{};context->ClearRenderTargetView(rtv.Get(),clear);
    context->OMSetRenderTargets(1,rtv.GetAddressOf(),g_renderer.depthView.Get());
    context->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);
    const D3D11_VIEWPORT viewport{0,0,static_cast<float>(width),static_cast<float>(height),0,1};
    context->RSSetViewports(1,&viewport);context->RSSetState(PirateGraphicsDX11::Raster(false));
    context->IASetInputLayout(g_renderer.inputLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(g_renderer.meshVs.Get(),nullptr,0);
    context->GSSetShader(nullptr,nullptr,0);context->HSSetShader(nullptr,nullptr,0);context->DSSetShader(nullptr,nullptr,0);
    auto* constants=drawConstants.Get();
    context->VSSetConstantBuffers(0,1,&constants);context->PSSetConstantBuffers(0,1,&constants);
    const auto frame=CaptureMeshFrameInputs(view,projection);
    for(int pass=0;pass<2;++pass) {
        const bool glow=pass!=0;
        context->PSSetShader(glow?waterGlowPs.Get():maskPs.Get(),nullptr,0);
        context->OMSetBlendState(glow?glowBlend.Get():maskBlend.Get(),nullptr,0xffffffff);
        for(const auto& object:g_dynamicObjects) {
            if(!(glow?IsGlow(object):IsBody(object)) || !VisibleCandidate(object,frustum,glow))continue;
            ConstantBuffer cb{};
            const XMMATRIX world=PrepareMeshObjectDraw(object,view,projection,true,nullptr,&cb,&frame);
            context->UpdateSubresource(drawConstants.Get(),0,nullptr,&cb,0,0);
            DrawPreparedMeshObject(object,&world);
        }
    }
    frameReady=true;
}

inline ID3D11ShaderResourceView* GetSrv()
{
    return frameReady?srv.Get():nullptr;
}
}
