#pragma once
#include "pirate_crest_spray_shader.h"
#include "pirate_whitewater.h"

// Airborne crest particles only: no water material, foam history or physics feedback.
namespace CrestSpray
{
constexpr UINT ParticleCount=16384;
constexpr UINT VerticesPerParticle=48; // eight airborne drops per spray parcel, five wisps plus two storm haze fragments for mist
struct Frame {XMFLOAT4 domain,step,options,tuning,air,breaking,sea;};
static_assert(sizeof(Frame)==112);
struct Particles {
    ComPtr<ID3D11Buffer> resource;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11UnorderedAccessView> uav;
};
inline std::array<Particles,2> particles;
inline ComPtr<ID3D11ComputeShader> sprayCs;
inline ComPtr<ID3D11VertexShader> sprayVs;
inline ComPtr<ID3D11PixelShader> sprayPs;
inline ComPtr<ID3D11Buffer> constants,waterConstants,stageConstants;
inline ComPtr<ID3D11RasterizerState> raster;
inline ComPtr<ID3D11Buffer> counterBuffer;
inline ComPtr<ID3D11UnorderedAccessView> counterUav;
struct Readback {
    ComPtr<ID3D11Buffer> staging;
    ComPtr<ID3D11Query> completed;
    std::uint64_t sourceFrame=0,generation=0;
    bool pending=false;
};
struct CounterSnapshot {
    std::array<UINT,8> values{};
    std::uint64_t sourceFrame=0;
    bool valid=false;
};
inline std::array<Readback,3> readbacks;
inline CounterSnapshot counterSnapshot;
inline std::uint64_t generation=0;
inline void PollCounters()
{
    auto* c=g_renderer.context.Get();if(!c)return;
    for(auto& slot:readbacks) {
        if(!slot.pending)continue;
        BOOL done=FALSE;
        if(c->GetData(slot.completed.Get(),&done,sizeof(done),D3D11_ASYNC_GETDATA_DONOTFLUSH)!=S_OK||!done)continue;
        if(slot.generation!=generation){slot.pending=false;continue;}
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if(FAILED(c->Map(slot.staging.Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&mapped)))continue;
        if(!counterSnapshot.valid||slot.sourceFrame>counterSnapshot.sourceFrame) {
            std::memcpy(counterSnapshot.values.data(),mapped.pData,sizeof(UINT)*8);
            counterSnapshot.sourceFrame=slot.sourceFrame;counterSnapshot.valid=true;
        }
        c->Unmap(slot.staging.Get(),0);slot.pending=false;
    }
}
inline Frame frame{};
inline UINT current=0;
inline bool valid=false,frameValid=false,resetRequested=true,compositeBreaking=false;
inline std::uint64_t serial=0,updatedSerial=0,updates=0,resets=0,oceanEpoch=0,waveGeometryRevision=0;
inline uint32_t seed=0;
inline int preset=0;
inline float previousTime=0;
inline XMFLOAT2 previousCenter{};
inline void QueueCounters()
{
    auto* c=g_renderer.context.Get();
    for(auto& slot:readbacks)if(!slot.pending) {
        c->CopyResource(slot.staging.Get(),counterBuffer.Get());c->End(slot.completed.Get());
        slot.sourceFrame=serial;slot.generation=generation;slot.pending=true;break;
    }
}
inline void Unbind()
{
    if(!g_renderer.context)return;
    auto* c=g_renderer.context.Get();ID3D11ShaderResourceView* empty=nullptr;
    c->VSSetShaderResources(25,1,&empty);c->CSSetShaderResources(25,1,&empty);
    ID3D11UnorderedAccessView* outputs[2]{};c->CSSetUnorderedAccessViews(0,2,outputs,nullptr);
}
inline void ResetParticles(){resetRequested=true;counterSnapshot.valid=false;++generation;}
inline void BeginFrame()
{
    ++serial;frameValid=false;PollCounters();
    Whitewater::BeginFrame();
    if(g_game.flow!=GameFlow::Playing||g_game.scene!=SceneKind::WorldMap||!PirateGraphics::showcase.water)
        {if(!resetRequested)ResetParticles();counterSnapshot.valid=false;}
}
inline bool CanDraw()
{
    const auto& s=PirateGraphics::showcase;
    return frameValid&&valid&&updatedSerial==serial&&s.water&&s.particles&&
        (s.oceanCrestSpray||s.oceanSpindrift)&&s.crestSprayDensity>0;
}
inline void Release()
{
    Whitewater::Release();
    Unbind();particles={};sprayCs.Reset();sprayVs.Reset();sprayPs.Reset();
    constants.Reset();waterConstants.Reset();stageConstants.Reset();raster.Reset();
    counterUav.Reset();counterBuffer.Reset();readbacks={};counterSnapshot={};++generation;
    valid=frameValid=false;resetRequested=true;compositeBreaking=false;
}
inline void Initialize(const std::string& waterSource)
{
    // The supplied canonical water source already owns the shared curvature
    // prefix. Reuse it once so runtime and offline particle stages have one ABI.
    if(waterSource.find("float3 WorldCurvatureRenderPoint(")==std::string::npos)
        throw std::runtime_error("Crest spray requires the shared world projection source.");
    Release();const std::string source=waterSource+kCrestSprayGpuSimulation+kCrestCompositeBreakerShader+kCrestSprayGpuShader+kWhitewaterShader;
    // Only the compute entry retains bounded loops. Draw stages keep
    // their exact source/cache identities and already compiled bytecode.
    std::string computeSource=source;
    const std::string loopHint=kCrestComputeLoopOriginal;
    if(computeSource.find(loopHint)==std::string::npos)
        throw std::runtime_error("Crest compute loop contract changed.");
    for(size_t loopAt=computeSource.find(loopHint);loopAt!=std::string::npos;
        loopAt=computeSource.find(loopHint,loopAt))
        computeSource.replace(loopAt,loopHint.size(),kCrestComputeLoopReplacement);
    Whitewater::Initialize(computeSource,source);
    const auto cs=CompileShader(computeSource,"CSCrestSpray","cs_5_0");
    const auto vs=CompileShader(source,"VSCrestSpray","vs_5_0");
    const auto ps=CompileShader(source,"PSCrestSpray","ps_5_0");
    auto* d=g_renderer.device.Get();
    ThrowIfFailed(d->CreateComputeShader(cs->GetBufferPointer(),cs->GetBufferSize(),nullptr,&sprayCs),"Crest spray CS");
    ThrowIfFailed(d->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&sprayVs),"Crest spray VS");
    ThrowIfFailed(d->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&sprayPs),"Crest spray PS");
    D3D11_BUFFER_DESC bd{};bd.StructureByteStride=sizeof(float)*14;
    bd.ByteWidth=ParticleCount*bd.StructureByteStride;
    bd.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    bd.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    for(auto& p:particles) {
        ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&p.resource),"Crest spray particle buffer");
        ThrowIfFailed(d->CreateShaderResourceView(p.resource.Get(),nullptr,&p.srv),"Crest spray SRV");
        ThrowIfFailed(d->CreateUnorderedAccessView(p.resource.Get(),nullptr,&p.uav),"Crest spray UAV");
    }
    bd.ByteWidth=8*sizeof(UINT);bd.StructureByteStride=sizeof(UINT);bd.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&counterBuffer),"Crest spray counters");
    ThrowIfFailed(d->CreateUnorderedAccessView(counterBuffer.Get(),nullptr,&counterUav),"Crest spray counter UAV");
    D3D11_BUFFER_DESC staging{};staging.ByteWidth=8*sizeof(UINT);staging.Usage=D3D11_USAGE_STAGING;
    staging.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    const D3D11_QUERY_DESC event{D3D11_QUERY_EVENT,0};
    for(auto& slot:readbacks) {
        ThrowIfFailed(d->CreateBuffer(&staging,nullptr,&slot.staging),"Crest spray counter readback");
        ThrowIfFailed(d->CreateQuery(&event,&slot.completed),"Crest spray readback event");
    }
    bd={};bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;bd.ByteWidth=sizeof(Frame);
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&constants),"Crest spray frame constants");
    bd.ByteWidth=sizeof(WaterConstantBuffer);
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&waterConstants),"Crest spray water constants");
    bd.ByteWidth=16;ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&stageConstants),"Crest spray stage constants");
    D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
    ThrowIfFailed(d->CreateRasterizerState(&rd,&raster),"Crest spray raster");
}

// Preserve the compute bindings of unrelated passes, including hidden UAV counters.
struct ComputeScope
{
    ComPtr<ID3D11ComputeShader> shader;
    std::array<ComPtr<ID3D11Buffer>,14> cb;
    std::array<ComPtr<ID3D11ShaderResourceView>,26> srv;
    std::array<ComPtr<ID3D11UnorderedAccessView>,2> uav;
    ComPtr<ID3D11SamplerState> sampler;
    ComputeScope()
    {
        auto* c=g_renderer.context.Get();c->CSGetShader(&shader,nullptr,nullptr);
        for(UINT i=0;i<cb.size();++i)c->CSGetConstantBuffers(i,1,&cb[i]);
        for(UINT i=0;i<srv.size();++i)c->CSGetShaderResources(i,1,&srv[i]);
        for(UINT i=0;i<uav.size();++i)c->CSGetUnorderedAccessViews(i,1,&uav[i]);
        c->CSGetSamplers(0,1,&sampler);
    }
    ~ComputeScope()
    {
        auto* c=g_renderer.context.Get();Unbind();c->CSSetShader(shader.Get(),nullptr,0);
        for(UINT i=0;i<cb.size();++i){auto* p=cb[i].Get();c->CSSetConstantBuffers(i,1,&p);}
        for(UINT i=0;i<srv.size();++i){auto* p=srv[i].Get();c->CSSetShaderResources(i,1,&p);}
        for(UINT i=0;i<uav.size();++i){auto* p=uav[i].Get();c->CSSetUnorderedAccessViews(i,1,&p,nullptr);}
        auto* p=sampler.Get();c->CSSetSamplers(0,1,&p);
    }
};
inline void Update(const WaterConstantBuffer& water,ID3D11ShaderResourceView* const* waterSrvs)
{
    if(!sprayCs||updatedSerial==serial||g_game.flow!=GameFlow::Playing||
        g_game.scene!=SceneKind::WorldMap||!PirateGraphics::showcase.water)return;
    auto* c=g_renderer.context.Get();const auto& s=PirateGraphics::showcase;
    if(!s.particles||(!s.oceanCrestSpray&&!s.oceanSpindrift)||s.crestSprayDensity<=0) {
        if(!resetRequested)ResetParticles();
        valid=false;counterSnapshot.valid=false;return; // No hidden foam or particle dispatch.
    }
    const float time=water.cameraPositionTime.w;
    const XMFLOAT2 center{water.cameraPositionTime.x,water.cameraPositionTime.z};
    // Soften only crest spray and wind-blown spindrift in ordinary rain.
    // Keep rain's release energy separate from the manual Storm control;
    // automatic weather uses the same convection/instability product as the
    // local storm resolver, sampled at this water frame's camera position.
    const float rain=Clamp01(water.waterParams.y);
    float rainOnly=0;
    if(rain>.02f) {
        float stormRestore=0;
        if(g_game.debugWeatherManual)
            stormRestore=SmoothStep01(Clamp01(g_game.debugWeatherStorm)/.65f);
        else {
            const auto field=SampleWeatherFieldCpu(center);
            stormRestore=SmoothStep01((Clamp01(field.convection*field.instability)-.20f)/.45f);
        }
        rainOnly=SmoothStep01((rain-.02f)/.63f)*(1.f-stormRestore);
    }
    const float rainDensityScale=1.f-.60f*rainOnly;
    // In the high, wide blockade shot several mist sheets can stack
    // between the lens and the boats. Attenuate only this presentation.
    // This leaves the player's spray controls and the spray history intact.
    const bool blockadeShot=PiratePrologue::Auto() && PiratePrologue::Stage()==6;
    const float rainOpacityScale=(1.f-.28f*rainOnly)*(blockadeShot?.29f:1.f);
    float dt=valid?time-previousTime:0;
    const bool discontinuity=!std::isfinite(dt)||dt<0||dt>.25f||
        std::abs(center.x-previousCenter.x)>60||std::abs(center.y-previousCenter.y)>60;
    const bool epochChanged=OceanQuery::epoch!=oceanEpoch&&time!=previousTime;
    const bool waveChanged=waveGeometryRevision!=OceanWaveTuning::geometryRevision;
    // Every entry point (F1, both A/B systems and presets) reaches this check.
    // Numeric controls affect future births; only source-mode changes discard
    // incompatible particle history here.
    const bool sourceChanged=compositeBreaking!=s.crestCompositeBreaking;
    const bool reset=resetRequested||!valid||discontinuity||seed!=g_game.worldSeed||preset!=g_game.debugWeatherPreset||epochChanged||waveChanged||sourceChanged;
    ComputeScope restore;Unbind();
    if(reset) {
        const UINT zero[4]{};
        for(auto& p:particles)c->ClearUnorderedAccessViewUint(p.uav.Get(),zero);
        dt=0;++resets;++generation;counterSnapshot.valid=false;
    }
    frame={{center.x,center.y,60,float(g_game.worldSeed&0x00ffffffu)},
        {time,dt,std::clamp(s.crestSprayDensity,0.f,6.f)*rainDensityScale,reset?1.f:0.f},
        {s.oceanCrestSpray?1.f:0.f,s.oceanSpindrift?1.f:0.f,
         std::clamp(s.crestSpraySize,.25f,3.f),std::clamp(s.crestSprayLifetime,.4f,2.f)},
        {std::clamp(s.crestSprayWind,0.f,2.f),.30f-.275f*std::clamp(s.crestSpraySensitivity,0.f,1.f),Whitewater::ready?Whitewater::frame.strength.x:0.f,
         std::clamp(s.crestSprayOpacity,0.f,2.f)*rainOpacityScale},
        {g_game.windDirection.x,g_game.windDirection.y,3.f+5.f*Clamp01(g_game.windStrength)+2.f*Clamp01(g_game.windGust),
         SmoothStep01(water.stormSwellData1.z/.16f)},
        {s.crestCompositeBreaking?1.f:0.f,
         OceanWaveTuning::Bounded(s.crestBreakingSlope,.02f,.60f,.10f),
         OceanWaveTuning::Bounded(s.crestCompressionResponse,0.f,1.f,.75f),
         OceanWaveTuning::Bounded(s.crestForwardRatio,0.f,1.f,.70f)},
        {Whitewater::ready?Whitewater::frame.options.z:0.f,Whitewater::ready?Whitewater::frame.material.x:0.f,
         (Whitewater::ready && SprayVolume::valid)?Whitewater::frame.material.x:0.f,0}};
    c->UpdateSubresource(constants.Get(),0,nullptr,&frame,0,0);
    c->UpdateSubresource(waterConstants.Get(),0,nullptr,&water,0,0);
    const XMFLOAT4 stage{s.tessFactor,s.displacement,0,0};
    c->UpdateSubresource(stageConstants.Get(),0,nullptr,&stage,0,0);
    auto* cb=constants.Get();c->CSSetConstantBuffers(13,1,&cb);
    cb=waterConstants.Get();c->CSSetConstantBuffers(0,1,&cb);
    cb=stageConstants.Get();c->CSSetConstantBuffers(12,1,&cb);
    c->CSSetShaderResources(0,24,waterSrvs);
    auto* sampler=g_renderer.linearSampler.Get();c->CSSetSamplers(0,1,&sampler);
    const UINT next=1-current;
    auto* source=particles[current].srv.Get();c->CSSetShaderResources(25,1,&source);
    const UINT zeroCounters[4]{};c->ClearUnorderedAccessViewUint(counterUav.Get(),zeroCounters);
    ID3D11UnorderedAccessView* outputs[2]={counterUav.Get(),particles[next].uav.Get()};
    c->CSSetUnorderedAccessViews(0,2,outputs,nullptr);
    Whitewater::ComputeInputs whiteInputs;
    c->CSSetShader(sprayCs.Get(),nullptr,0);c->Dispatch(ParticleCount/64,1,1);
    Unbind();QueueCounters();current=next;valid=frameValid=true;resetRequested=false;updatedSerial=serial;++updates;
    previousCenter=center;previousTime=time;seed=g_game.worldSeed;preset=g_game.debugWeatherPreset;
    oceanEpoch=OceanQuery::epoch;waveGeometryRevision=OceanWaveTuning::geometryRevision;
    compositeBreaking=s.crestCompositeBreaking;
}

inline void Draw(ID3D11ShaderResourceView* softDepth)
{
    if(!CanDraw())return;
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11VertexShader> oldVs;ComPtr<ID3D11PixelShader> oldPs;
    ComPtr<ID3D11HullShader> oldHs;ComPtr<ID3D11DomainShader> oldDs;ComPtr<ID3D11GeometryShader> oldGs;
    ComPtr<ID3D11InputLayout> layout;ComPtr<ID3D11BlendState> blend;ComPtr<ID3D11DepthStencilState> depth;
    ComPtr<ID3D11RasterizerState> oldRaster;D3D11_PRIMITIVE_TOPOLOGY topology{};
    ComPtr<ID3D11Buffer> vs0,ps0,vs13;ComPtr<ID3D11ShaderResourceView> vs25,ps1;
    FLOAT blendFactor[4]{};UINT sampleMask=0,stencil=0;
    c->VSGetShader(&oldVs,nullptr,nullptr);c->PSGetShader(&oldPs,nullptr,nullptr);
    c->HSGetShader(&oldHs,nullptr,nullptr);c->DSGetShader(&oldDs,nullptr,nullptr);c->GSGetShader(&oldGs,nullptr,nullptr);
    c->IAGetInputLayout(&layout);c->IAGetPrimitiveTopology(&topology);
    c->OMGetBlendState(&blend,blendFactor,&sampleMask);c->OMGetDepthStencilState(&depth,&stencil);c->RSGetState(&oldRaster);
    c->VSGetConstantBuffers(0,1,&vs0);c->PSGetConstantBuffers(0,1,&ps0);c->VSGetConstantBuffers(13,1,&vs13);
    c->VSGetShaderResources(25,1,&vs25);c->PSGetShaderResources(1,1,&ps1);
    c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->HSSetShader(nullptr,nullptr,0);c->DSSetShader(nullptr,nullptr,0);c->GSSetShader(nullptr,nullptr,0);
    c->VSSetShader(sprayVs.Get(),nullptr,0);c->PSSetShader(sprayPs.Get(),nullptr,0);
    auto* cb=waterConstants.Get();c->VSSetConstantBuffers(0,1,&cb);c->PSSetConstantBuffers(0,1,&cb);
    cb=constants.Get();c->VSSetConstantBuffers(13,1,&cb);
    auto* srv=particles[current].srv.Get();c->VSSetShaderResources(25,1,&srv);
    srv=softDepth;c->PSSetShaderResources(1,1,&srv);
    c->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffff);
    c->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);c->RSSetState(raster.Get());
    if(Whitewater::ready && (SprayVolume::valid || BreakerFlight::valid) && softDepth){
        Whitewater::DrawCrown(c);
        BreakerFlight::Draw(c,Whitewater::constants.Get());
        SprayVolume::Draw(c,Whitewater::constants.Get());
        c->VSSetShader(sprayVs.Get(),nullptr,0);c->PSSetShader(sprayPs.Get(),nullptr,0);
    }
    // Fixed slot budget; no readback or invented live-particle count.
    c->DrawInstanced(VerticesPerParticle,ParticleCount,0,0);
    srv=vs25.Get();c->VSSetShaderResources(25,1,&srv);srv=ps1.Get();c->PSSetShaderResources(1,1,&srv);
    cb=vs0.Get();c->VSSetConstantBuffers(0,1,&cb);cb=ps0.Get();c->PSSetConstantBuffers(0,1,&cb);
    cb=vs13.Get();c->VSSetConstantBuffers(13,1,&cb);
    c->VSSetShader(oldVs.Get(),nullptr,0);c->PSSetShader(oldPs.Get(),nullptr,0);
    c->HSSetShader(oldHs.Get(),nullptr,0);c->DSSetShader(oldDs.Get(),nullptr,0);c->GSSetShader(oldGs.Get(),nullptr,0);
    c->IASetInputLayout(layout.Get());c->IASetPrimitiveTopology(topology);
    c->OMSetBlendState(blend.Get(),blendFactor,sampleMask);c->OMSetDepthStencilState(depth.Get(),stencil);c->RSSetState(oldRaster.Get());
}
}
