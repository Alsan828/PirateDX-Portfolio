#pragma once

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

// Include after Sky control, ordinary mesh preparation and the colossus
// auxiliary pass. Private targets hold unoccluded hostile geometry and the
// depth-tested HDR contribution of Sky's own eyes/bite. Neither pass writes
// scene colour/depth or the shared authored-material constant/upload cache.
namespace PirateSkyRavager::Vision
{
inline constexpr float Range=600.0f;
inline constexpr const char* kMaskShader = R"SKY_VISION_MASK(
cbuffer MaskMaterial : register(b1)
{
    float4 maskMaterial; // base texture present, alpha cutoff, reserved
};
Texture2D baseTexture : register(t0);
SamplerState baseSampler : register(s0);
struct MaskInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float2 uv : TEXCOORD4;
};
float4 PSMain(MaskInput input) : SV_TARGET0
{
    float alpha=input.color.a;
    if(maskMaterial.x>0.5f)alpha*=baseTexture.Sample(baseSampler,input.uv).a;
    clip(alpha-maskMaterial.y);
    return float4(1,1,1,1);
}
)SKY_VISION_MASK";

// Appended to the unchanged assembled blit shader for one private final-pass
// entry. Atmosphere and water keep their existing shaders and cache identities.
inline constexpr const char* kPresentationShader = R"SKY_PREY_PRESENT(
Texture2D<float> skyPredatorMask : register(t5);
Texture2D<float4> skyPredatorGlow : register(t6);
float3 SkyVisionDisplayColor(float3 hdr,float2 uv,float2 explosionUv)
{
    hdr=ApplyScreenWater(hdr,uv);
    hdr=ApplyWeatherExposureAndGrade(hdr);
    hdr=ApplyExplosionPresentation(hdr,uv,explosionUv);
    float3 mapped=AcesFilm(max(hdr,0.0f));
    if(volumeFogParams.w>2.125f)
        mapped=float3(mapped.r<=.0031308f?mapped.r*12.92f:1.055f*pow(mapped.r,1.0f/2.4f)-.055f,
            mapped.g<=.0031308f?mapped.g*12.92f:1.055f*pow(mapped.g,1.0f/2.4f)-.055f,
            mapped.b<=.0031308f?mapped.b*12.92f:1.055f*pow(mapped.b,1.0f/2.4f)-.055f);
    return mapped;
}
float4 PSPreyVision(VSOut input) : SV_TARGET
{
    float4 color=EvaluatePostProcessColor(input);
    float2 uv=ExplosionDistortedUv(input.uv);
    float3 contribution=0;
    float4 glow=skyPredatorGlow.SampleLevel(sceneSampler,uv,0);
    if(cloudDiagnosticParams.x<.5f &&
        weatherFieldDebugParams.x<.5f && sunsetQualityParams.w<.5f)
    {
        float3 hdr=((int)(cloudDiagnosticParams.w+.5f)&4)!=0
            ?sceneTexture.Sample(sceneSampler,uv).rgb:ApplyPresentationFxaa(uv);
        // Subtract only the actual additive light before calculating its
        // display-space contribution. Never restore the coloured background
        // under a rectangle/coverage mask, or add the grey light a second time.
        float3 withoutGlow=SkyVisionDisplayColor(max(hdr-max(glow.rgb,0),0),input.uv,uv);
        contribution=any(glow.rgb>0)?clamp(color.rgb-withoutGlow,0,max(color.rgb,0)):float3(0,0,0);
    }
    uint maskWidth,maskHeight;
    skyPredatorMask.GetDimensions(maskWidth,maskHeight);
    float2 stepUv=1.5f/max(float2(maskWidth,maskHeight),float2(1,1));
    float mask=saturate(skyPredatorMask.SampleLevel(sceneSampler,uv,0));
    float spread=mask;
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv+float2(stepUv.x,0)),0));
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv-float2(stepUv.x,0)),0));
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv+float2(0,stepUv.y)),0));
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv-float2(0,stepUv.y)),0));
    float2 diagonal=stepUv*0.70710678f;
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv+diagonal),0));
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv-diagonal),0));
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv+float2(diagonal.x,-diagonal.y)),0));
    spread=max(spread,skyPredatorMask.SampleLevel(sceneSampler,saturate(uv+float2(-diagonal.x,diagonal.y)),0));
    float gray=dot(max(color.rgb-contribution,0),float3(.2126f,.7152f,.0722f));
    float edge=smoothstep(0,1,saturate(spread-mask));
    color.rgb=lerp(gray.xxx,float3(.95f,.025f,.015f),mask);
    color.rgb=lerp(color.rgb,float3(1.0f,.065f,.025f),edge*.65f);
    color.rgb+=contribution;
    return color;
}
)SKY_PREY_PRESENT";

// Only the private water PS changes. The ordinary water source, its VS/HS/DS,
// and every atmosphere/cache identity stay byte-for-byte unchanged. Keep these
// five literals available to the source-bound precompiler in the same order.
inline constexpr const char* kWaterFunctionOriginal=R"SKY_WATER_OLD(float4 PSMain(VSOut input,out float4 solarFlux : SV_TARGET1) : SV_TARGET0
{)SKY_WATER_OLD";
inline constexpr const char* kWaterFunctionReplacement=R"SKY_WATER_NEW(float4 SkyVisionWaterColor(VSOut input,bool includeGlow,out bool hasGlow)
{
    float4 solarFlux=0;
    hasGlow=false;)SKY_WATER_NEW";
inline constexpr const char* kWaterGlowOriginal=R"SKY_GLOW_OLD(refraction += colossusWaterTexture.SampleLevel(sceneSampler, refractUv, 0).rgb;)SKY_GLOW_OLD";
inline constexpr const char* kWaterGlowReplacement=R"SKY_GLOW_NEW(float3 skyTransmittedGlow=colossusWaterTexture.SampleLevel(sceneSampler,refractUv,0).rgb;
    hasGlow=any(skyTransmittedGlow>0);
    if(includeGlow)refraction+=skyTransmittedGlow;)SKY_GLOW_NEW";
inline constexpr const char* kWaterEntryShader=R"SKY_WATER_ENTRY(
struct SkyVisionWaterOutput
{
    float4 color : SV_TARGET0;
    float4 glow : SV_TARGET2;
};
SkyVisionWaterOutput PSPreyWater(VSOut input)
{
    SkyVisionWaterOutput output;
    bool hasGlow;
    output.color=SkyVisionWaterColor(input,true,hasGlow);
    // Preserve derivative validity across the thin light footprint: the water
    // path contains gradients and discard. Evaluate both with uniform control
    // flow so neither divergent derivatives nor forced-flatten restrictions
    // alter the result. The compiler may share the identical optics prefix.
    bool ignored;
    float3 withoutGlow=SkyVisionWaterColor(input,false,ignored).rgb;
    float3 contribution=hasGlow?max(output.color.rgb-withoutGlow,0):float3(0,0,0);
    output.glow=float4(contribution,any(contribution>0)?1.0f:0.0f);
    return output;
}
)SKY_WATER_ENTRY";

inline std::string BuildWaterShaderSource(std::string source)
{
    const auto replaceOnce=[&](const char* before,const char* after) {
        const std::string anchor=before;
        const auto at=source.find(anchor);
        if(at==std::string::npos || source.find(anchor,at+anchor.size())!=std::string::npos)
            throw std::runtime_error("Sky vision water source contract changed");
        source.replace(at,anchor.size(),after);
    };
    replaceOnce(kWaterFunctionOriginal,kWaterFunctionReplacement);
    replaceOnce(kWaterGlowOriginal,kWaterGlowReplacement);
    return source+kWaterEntryShader;
}

inline ComPtr<ID3D11Texture2D> texture;
inline ComPtr<ID3D11RenderTargetView> rtv;
inline ComPtr<ID3D11ShaderResourceView> srv;
inline ComPtr<ID3D11Texture2D> glowTexture;
inline ComPtr<ID3D11RenderTargetView> glowRtv;
inline ComPtr<ID3D11ShaderResourceView> glowSrv;
inline ComPtr<ID3D11PixelShader> maskPs,presentationPs,waterPs;
inline ComPtr<ID3D11Buffer> drawConstants,materialConstants;
inline ComPtr<ID3D11DepthStencilState> depthDisabled;
inline ComPtr<ID3D11BlendState> overwriteBlend,glowBlend;
inline ComPtr<ID3D11RasterizerState> solidRaster;
inline UINT width=0,height=0;
inline bool frameReady=false,worldFrameReady=false;

inline bool Active()
{
    const auto& camera=PirateGraphics::flyCamera;
    return Control::predatorVision && OwnsPlayer() && PirateColossusTest::RuntimeEnabled() &&
        g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap &&
        Model::ready && Model::Finite(Model::root) && viewReady && Control::cameraReady &&
        camera.enabled && camera.initialized &&
        std::isfinite(camera.pose.position[0]) && std::isfinite(camera.pose.position[1]) &&
        std::isfinite(camera.pose.position[2]) && std::isfinite(camera.pose.yaw) &&
        std::isfinite(camera.pose.pitch) && std::isfinite(camera.pose.fov) &&
        camera.pose.fov>0 && camera.pose.fov<180 && std::isfinite(camera.nearClip) &&
        std::isfinite(camera.farClip) && camera.nearClip>0 && camera.farClip>camera.nearClip;
}

inline void Release()
{
    frameReady=worldFrameReady=false;width=height=0;
    srv.Reset();rtv.Reset();texture.Reset();maskPs.Reset();presentationPs.Reset();waterPs.Reset();
    glowSrv.Reset();glowRtv.Reset();glowTexture.Reset();
    drawConstants.Reset();materialConstants.Reset();
    depthDisabled.Reset();overwriteBlend.Reset();glowBlend.Reset();solidRaster.Reset();
}

inline void Initialize()
{
    if(maskPs && drawConstants && materialConstants && depthDisabled && overwriteBlend && glowBlend && solidRaster)return;
    if(!g_renderer.device)return;
    ComPtr<ID3D11PixelShader> nextPs;
    ComPtr<ID3D11Buffer> nextDraw,nextMaterial;
    ComPtr<ID3D11DepthStencilState> nextDepth;
    ComPtr<ID3D11BlendState> nextBlend,nextGlowBlend;
    ComPtr<ID3D11RasterizerState> nextRaster;
    const auto code=CompileShader(kMaskShader,"PSMain","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),
        nullptr,&nextPs),"Sky predator target mask shader");
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth=sizeof(ConstantBuffer);buffer.Usage=D3D11_USAGE_DEFAULT;
    buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&buffer,nullptr,&nextDraw),"Sky predator draw constants");
    buffer.ByteWidth=sizeof(XMFLOAT4);
    ThrowIfFailed(g_renderer.device->CreateBuffer(&buffer,nullptr,&nextMaterial),"Sky predator mask material");
    D3D11_DEPTH_STENCIL_DESC depth{};
    depth.DepthEnable=FALSE;depth.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
    depth.DepthFunc=D3D11_COMPARISON_ALWAYS;
    depth.StencilReadMask=D3D11_DEFAULT_STENCIL_READ_MASK;depth.StencilWriteMask=D3D11_DEFAULT_STENCIL_WRITE_MASK;
    depth.FrontFace={D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_STENCIL_OP_KEEP,D3D11_COMPARISON_ALWAYS};
    depth.BackFace=depth.FrontFace;
    ThrowIfFailed(g_renderer.device->CreateDepthStencilState(&depth,&nextDepth),"Sky predator mask depth state");
    D3D11_BLEND_DESC blend{};
    for(auto& target:blend.RenderTarget) {
        target.SrcBlend=D3D11_BLEND_ONE;target.DestBlend=D3D11_BLEND_ZERO;target.BlendOp=D3D11_BLEND_OP_ADD;
        target.SrcBlendAlpha=D3D11_BLEND_ONE;target.DestBlendAlpha=D3D11_BLEND_ZERO;target.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    }
    blend.RenderTarget[0].RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED;
    ThrowIfFailed(g_renderer.device->CreateBlendState(&blend,&nextBlend),"Sky predator mask blend");
    auto& light=blend.RenderTarget[0];
    light.BlendEnable=TRUE;light.SrcBlend=D3D11_BLEND_SRC_ALPHA;light.DestBlend=D3D11_BLEND_ONE;
    light.SrcBlendAlpha=D3D11_BLEND_ONE;light.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;
    light.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    ThrowIfFailed(g_renderer.device->CreateBlendState(&blend,&nextGlowBlend),"Sky predator own-light blend");
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode=D3D11_FILL_SOLID;raster.CullMode=D3D11_CULL_NONE;raster.DepthClipEnable=TRUE;
    ThrowIfFailed(g_renderer.device->CreateRasterizerState(&raster,&nextRaster),"Sky predator mask rasterizer");
    maskPs=std::move(nextPs);drawConstants=std::move(nextDraw);materialConstants=std::move(nextMaterial);
    depthDisabled=std::move(nextDepth);overwriteBlend=std::move(nextBlend);
    glowBlend=std::move(nextGlowBlend);solidRaster=std::move(nextRaster);
}

inline void InitializePresentation(const std::string& blitShader)
{
    ComPtr<ID3D11PixelShader> next;
    const auto code=CompileShader(blitShader+kPresentationShader,"PSPreyVision","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),
        nullptr,&next),"Sky predator presentation shader");
    presentationPs=std::move(next);
}
inline ID3D11PixelShader* PresentationShader() {return presentationPs.Get();}

inline void InitializeWater(const std::string& waterShader)
{
    ComPtr<ID3D11PixelShader> next;
    const auto code=CompileShader(BuildWaterShaderSource(waterShader),"PSPreyWater","ps_5_0");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),
        nullptr,&next),"Sky predator water-contribution shader");
    waterPs=std::move(next);
}

inline void EnsureTarget(UINT nextWidth,UINT nextHeight)
{
    if(texture && rtv && srv && glowTexture && glowRtv && glowSrv && width==nextWidth && height==nextHeight)return;
    ComPtr<ID3D11Texture2D> nextTexture,nextGlowTexture;
    ComPtr<ID3D11RenderTargetView> nextRtv,nextGlowRtv;
    ComPtr<ID3D11ShaderResourceView> nextSrv,nextGlowSrv;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=nextWidth;desc.Height=nextHeight;desc.MipLevels=desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R8_UNORM;desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&nextTexture),"Sky predator mask texture");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(nextTexture.Get(),nullptr,&nextRtv),"Sky predator mask RTV");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(nextTexture.Get(),nullptr,&nextSrv),"Sky predator mask SRV");
    desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&nextGlowTexture),"Sky predator own-light texture");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(nextGlowTexture.Get(),nullptr,&nextGlowRtv),"Sky predator own-light RTV");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(nextGlowTexture.Get(),nullptr,&nextGlowSrv),"Sky predator own-light SRV");
    texture=std::move(nextTexture);rtv=std::move(nextRtv);srv=std::move(nextSrv);width=nextWidth;height=nextHeight;
    glowTexture=std::move(nextGlowTexture);glowRtv=std::move(nextGlowRtv);glowSrv=std::move(nextGlowSrv);
}

// Call once after the frame camera is committed and before any main-water
// drawing. Water writes its final visible contribution with ordinary overwrite
// blending; the subsequent depth-tested late pass adds only light above it.
inline void BeginWorldFrame(bool enabled)
{
    frameReady=worldFrameReady=false;
    if(!enabled || !Active() || !g_renderer.device || !g_renderer.context)return;
    const auto nextWidth=static_cast<UINT>(SceneRenderWidth()),nextHeight=static_cast<UINT>(SceneRenderHeight());
    if(!nextWidth || !nextHeight)return;
    Initialize();EnsureTarget(nextWidth,nextHeight);
    auto* context=g_renderer.context.Get();
    ComPtr<ID3D11ShaderResourceView> previous;
    context->PSGetShaderResources(6,1,&previous);
    ID3D11ShaderResourceView* empty=nullptr;context->PSSetShaderResources(6,1,&empty);
    const FLOAT clear[4]{};context->ClearRenderTargetView(glowRtv.Get(),clear);
    auto* restore=previous.Get();context->PSSetShaderResources(6,1,&restore);
    worldFrameReady=true;
}
inline ID3D11PixelShader* WaterShader() {return worldFrameReady?waterPs.Get():nullptr;}
inline ID3D11RenderTargetView* WaterGlowTarget() {return worldFrameReady?glowRtv.Get():nullptr;}

// Construct before PipelineScope: its destructor restores the original RTV
// before this scope restores the mask's final-composite t5 SRV binding.
class ExtraBindings
{
    ID3D11DeviceContext* context;
    ComPtr<ID3D11Buffer> material;
    ComPtr<ID3D11ShaderResourceView> base,mask,glow;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11Predicate> predicate;
    BOOL predicateValue=FALSE;
public:
    ExtraBindings():context(g_renderer.context.Get())
    {
        context->PSGetConstantBuffers(1,1,&material);
        context->PSGetShaderResources(0,1,&base);context->PSGetShaderResources(5,1,&mask);
        context->PSGetShaderResources(6,1,&glow);
        context->PSGetSamplers(0,1,&sampler);context->GetPredication(&predicate,&predicateValue);
        ID3D11ShaderResourceView* empty=nullptr;context->PSSetShaderResources(5,1,&empty);
        context->PSSetShaderResources(6,1,&empty);
        context->SetPredication(nullptr,FALSE);
    }
    ~ExtraBindings()
    {
        auto* oldMaterial=material.Get();auto* oldBase=base.Get();auto* oldMask=mask.Get();auto* oldGlow=glow.Get();
        auto* oldSampler=sampler.Get();
        context->PSSetConstantBuffers(1,1,&oldMaterial);
        context->PSSetShaderResources(0,1,&oldBase);context->PSSetShaderResources(5,1,&oldMask);
        context->PSSetShaderResources(6,1,&oldGlow);
        context->PSSetSamplers(0,1,&oldSampler);context->SetPredication(predicate.Get(),predicateValue);
    }
    ExtraBindings(const ExtraBindings&)=delete;
    ExtraBindings& operator=(const ExtraBindings&)=delete;
};

inline bool Candidate(const Object& object,const RenderFrustum& frustum)
{
    if(!object.predatorTarget || object.collisionOnly || object.firstPersonViewmodel ||
        !object.mesh.vertexBuffer || !object.mesh.indexBuffer || !object.mesh.indexCount)return false;
    XMFLOAT3 center{};float radius=0;
    if(!ObjectWorldBoundsSphere(object,center,radius) || !Model::Finite(center) || !std::isfinite(radius))return false;
    const auto delta=Model::Sub(center,Model::root);
    // World bounds include authored ship worldOverride; their Object.position
    // can remain at zero. No scene depth, occlusion or showcase filtering here.
    return Model::Dot(delta,delta)<=Range*Range && IsSphereVisibleInFrustum(frustum,center,radius);
}

inline void Render(const XMMATRIX& view,const XMMATRIX& projection,bool enabled)
{
    frameReady=false;
    if(!enabled || !Active() || !g_renderer.device || !g_renderer.context ||
        !g_renderer.meshVs || !g_renderer.inputLayout)return;
    const auto nextWidth=static_cast<UINT>(SceneRenderWidth()),nextHeight=static_cast<UINT>(SceneRenderHeight());
    if(!nextWidth || !nextHeight)return;
    // BeginWorldFrame clears before water. Never erase its refracted light here.
    if(!worldFrameReady || width!=nextWidth || height!=nextHeight)return;
    ExtraBindings restoreExtra;
    PirateColossusWater::PipelineScope restorePipeline;
    auto* context=g_renderer.context.Get();
    const FLOAT clear[4]{};context->ClearRenderTargetView(rtv.Get(),clear);
    context->OMSetRenderTargets(1,rtv.GetAddressOf(),nullptr);
    context->OMSetDepthStencilState(depthDisabled.Get(),0);
    context->OMSetBlendState(overwriteBlend.Get(),nullptr,0xffffffff);
    const D3D11_VIEWPORT viewport{0,0,static_cast<float>(width),static_cast<float>(height),0,1};
    context->RSSetViewports(1,&viewport);context->RSSetState(solidRaster.Get());
    context->IASetInputLayout(g_renderer.inputLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(g_renderer.meshVs.Get(),nullptr,0);context->PSSetShader(maskPs.Get(),nullptr,0);
    context->GSSetShader(nullptr,nullptr,0);context->HSSetShader(nullptr,nullptr,0);context->DSSetShader(nullptr,nullptr,0);
    auto* constants=drawConstants.Get();auto* material=materialConstants.Get();auto* sampler=g_authoredMaterial.sampler.Get();
    context->VSSetConstantBuffers(0,1,&constants);context->PSSetConstantBuffers(0,1,&constants);
    context->PSSetConstantBuffers(1,1,&material);context->PSSetSamplers(0,1,&sampler);
    const auto frame=CaptureMeshFrameInputs(view,projection);
    const auto frustum=BuildRenderFrustum(view,projection);
    for(const auto& object:g_dynamicObjects) {
        if(!Candidate(object,frustum))continue;
        ConstantBuffer cb{};
        PrepareMeshObjectDraw(object,view,projection,true,nullptr,&cb,&frame);
        context->UpdateSubresource(drawConstants.Get(),0,nullptr,&cb,0,0);
        const auto* source=object.mesh.authoredSurface.get();
        auto* base=source?ResolveAuthoredTextureDX11(*source,0):nullptr;
        const XMFLOAT4 alpha{base?1.0f:0.0f,source?std::max(.01f,source->surface.w):.01f,0,0};
        context->UpdateSubresource(materialConstants.Get(),0,nullptr,&alpha,0,0);
        context->PSSetShaderResources(0,1,&base);
        // The main VS retains real sail/body deformation; raw draw avoids
        // authored/inspection helpers replacing the mask shader or constants.
        context->DrawIndexed(object.mesh.indexCount,0,0);
    }
    if(g_renderer.depthView && g_renderer.fogDepthState && g_renderer.weaponTrailPs) {
        // Unlike prey silhouettes, own light obeys exactly the late scene
        // depth test. The source shader and blend multiply alpha only once.
        context->OMSetRenderTargets(1,glowRtv.GetAddressOf(),g_renderer.depthView.Get());
        context->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);
        context->OMSetBlendState(glowBlend.Get(),nullptr,0xffffffff);
        context->RSSetState(PirateGraphicsDX11::Raster(false));
        context->PSSetShader(g_renderer.weaponTrailPs.Get(),nullptr,0);
        for(const auto& object:g_dynamicObjects) {
            if(!object.renderAfterWeather || !object.additiveBlended ||
                !PirateColossusWater::IsGlow(object) ||
                !PirateColossusWater::VisibleCandidate(object,frustum,true))continue;
            ConstantBuffer cb{};
            PrepareMeshObjectDraw(object,view,projection,true,nullptr,&cb,&frame);
            context->UpdateSubresource(drawConstants.Get(),0,nullptr,&cb,0,0);
            context->DrawIndexed(object.mesh.indexCount,0,0);
        }
    }
    // Active vision still desaturates the world when there are no targets.
    frameReady=true;
}

inline ID3D11ShaderResourceView* GetSrv() {return frameReady?srv.Get():nullptr;}
inline ID3D11ShaderResourceView* GetGlowSrv() {return frameReady?glowSrv.Get():nullptr;}
inline bool FrameReady() {return frameReady;}
} // namespace PirateSkyRavager::Vision
