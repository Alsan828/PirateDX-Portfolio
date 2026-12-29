#pragma once
#include "pirate_whitewater_shader.h"
#include "pirate_sea_microstructure.h"
#include "pirate_wind_sea.h"
#include "pirate_vessel_wash.h"
#include "pirate_spray_volume.h"
#include "pirate_breaker_flight.h"
#include "pirate_water_visibility.h"

// The sheet is visual geometry. The shipping sea, hull probes and navigation
// continue to share the original displacement surface. No CPU map per frame.
namespace Whitewater {
constexpr UINT N=400;
constexpr float Cell=.50f;
// One coarse cell contains four rows and four columns of short foam.
// Keep the origins on the same material lattice when the camera travels.
constexpr UINT FoamSide=640;
static_assert(FoamSide%8==0 && FoamSide%4==0);
constexpr UINT SprayCount=2*16384;
constexpr UINT WashCapacity=SprayCount+2*2*64*24;
static_assert(SprayCount==32768 && WashCapacity%64==0);
static_assert(N%8==0);
struct Texture {
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11UnorderedAccessView> uav;
    void Init(ID3D11Device* d,DXGI_FORMAT format=DXGI_FORMAT_R16G16B16A16_FLOAT,UINT side=N) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=desc.Height=side;
        desc.Format=format;
        desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
        ThrowIfFailed(d->CreateTexture2D(&desc,nullptr,&texture),"Whitewater atlas");
        ThrowIfFailed(d->CreateShaderResourceView(texture.Get(),nullptr,&srv),"Whitewater SRV");
        ThrowIfFailed(d->CreateUnorderedAccessView(texture.Get(),nullptr,&uav),"Whitewater UAV");
    }
};
struct Page { Texture shape,state,stream,shear,froth,rim; Texture injection; };
struct Body {
    XMFLOAT4 centre,axis,motion,rates;
};
struct Frame {
    XMFLOAT4 grid,advance,flow,strength,options,material;
    Body bodies[2];
    XMFLOAT4 lighting,development,transport,seaState,jets,orbit,flux,shortFront,breakup;
    XMFLOAT4 microgrid,froth,facetReturn;
    std::array<XMFLOAT4,4> discharges;
    XMFLOAT4 flashLobe;
};
static_assert(offsetof(Frame,discharges)==416 && sizeof(Frame)==496);
// Reflected ceiling, subsurface return, directional spread, wet-film density.
inline XMFLOAT4 optics{1.97f,.79f,.85f,.78f};
// Strength of the middle band, liquid fold, plume and forward scatter.
inline XMFLOAT4 development{1.f,1.f,1.f,1.f};
// Deep diffuse attenuation, combed wash, low lip, directional sky return.
inline XMFLOAT4 transport{.84f,.93f,1.f,.95f};
// Facet occlusion, spectral return, breaker streaks, forward scattering.
inline XMFLOAT4 seaState{.90f,1.f,1.f,1.f};
// Bow flow, fine spray, outflow return, surface entrainment.
inline XMFLOAT4 jets{1.f,1.f,1.f,1.f};
// Chop, secondary swell, lateral displacement, slope correction.
inline XMFLOAT4 orbit{1.14f,1.46f,1.f,1.f};
// Deep-water transmission, glancing paths, film drainage, short fetch.
inline XMFLOAT4 flux{.92f,1.f,.91f,.88f};
// Glancing facets, sub-grid spill, subsurface aeration, thinning.
inline XMFLOAT4 shortFront{.32f,.16f,.29f,.38f};
// Intersecting crests, rolling sheet, detached spray and trailing aeration.
inline XMFLOAT4 breakup{.91f,.91f,1.f,.92f};
// Short breaker deposition, residue lifetime, surface return, air below.
inline XMFLOAT4 froth{1.f,1.f,1.f,1.f};
// Wind facet weight, broad arc, small facets, transmitted edge.
inline XMFLOAT4 facetReturn{1.f,.91f,.88f,.87f};
inline Frame frame{};
inline std::array<Page,2> page;
inline Texture landing;
inline ComPtr<ID3D11ComputeShader> sampleCs,traceCs,breakCs;
inline ComPtr<ID3D11ComputeShader> frothCs;
inline ComPtr<ID3D11VertexShader> curlVs;
inline ComPtr<ID3D11PixelShader> curlPs;
inline ComPtr<ID3D11ComputeShader> vesselWashCs,vesselAirCs;
inline ComPtr<ID3D11VertexShader> vesselVs;
inline ComPtr<ID3D11PixelShader> vesselPs;
inline ComPtr<ID3D11Buffer> airborne;
inline ComPtr<ID3D11UnorderedAccessView> airborneWrite;
inline ComPtr<ID3D11ShaderResourceView> airborneRead;
inline ComPtr<ID3D11Buffer> constants,waterData,stageData,segments,args;
inline ComPtr<ID3D11Buffer> turningData,crownArgs;
inline ComPtr<ID3D11VertexShader> crownVs;
inline ComPtr<ID3D11PixelShader> crownPs;
// Additional rise, rotation, extinction and skirt density on heavy seas.
inline XMFLOAT4 turning{1.f,1.f,1.f,1.f};
inline ComPtr<ID3D11UnorderedAccessView> append;
inline ComPtr<ID3D11ShaderResourceView> segmentsSrv;
inline ComPtr<ID3D11RasterizerState> raster;
inline UINT index=0;
inline bool surfaceOptics=true;
inline bool enabled=true,impacts=true,curls=true,heavySeas=true,valid=false,ready=false;
inline float gain=1.f,lastTime=0;
inline XMFLOAT2 origin{},velocity{};
inline double driftX=0,driftZ=0;
inline int preset=0;
inline std::uint32_t seed=0,weather=0;
inline std::uint64_t updates=0,resets=0,revision=0,serial=0,lastFrame=0;
inline void Reset(){valid=ready=false;SprayVolume::valid=BreakerFlight::valid=false;}
inline void BeginFrame() {
    ++serial;ready=false;
    if(!enabled || !PirateGraphics::showcase.water || g_game.flow!=GameFlow::Playing ||
       g_game.scene!=SceneKind::WorldMap)Reset();
}
inline void Release() {
    SprayVolume::Release();
    BreakerFlight::Release();
    SeaVisibility::Release();
    Reset();WindSea::Release();AeratedSea::Release();page={};landing={};append.Reset();segmentsSrv.Reset();segments.Reset();args.Reset();
    constants.Reset();waterData.Reset();stageData.Reset();turningData.Reset();raster.Reset();
    sampleCs.Reset();traceCs.Reset();breakCs.Reset();curlVs.Reset();curlPs.Reset();
    frothCs.Reset();crownArgs.Reset();crownVs.Reset();crownPs.Reset();
    vesselWashCs.Reset();vesselAirCs.Reset();vesselVs.Reset();vesselPs.Reset();
    airborneWrite.Reset();airborneRead.Reset();airborne.Reset();
}
inline void Initialize(const std::string& computeSource,const std::string& source) {
    auto* d=g_renderer.device.Get();
    SprayVolume::Init(d,source+kSpraySuspension);
    SeaVisibility::Init(d,source+SeaVisibility::kVisibleSurface);
    const auto sample=CompileShader(computeSource,"CSWhiteSurface","cs_5_0");
    const auto trace=CompileShader(computeSource,"CSWhiteTrace","cs_5_0");
    const auto transfer=CompileShader(computeSource,"CSWhiteBreak","cs_5_0");
    const auto micro=CompileShader(computeSource,"CSWhiteFroth","cs_5_0");
    const auto vs=CompileShader(source,"VSWhiteCurl","vs_5_0");
    const auto ps=CompileShader(source,"PSWhiteCurl","ps_5_0");
    const auto crownShape=CompileShader(source,"VSWhiteCrown","vs_5_0");
    const auto crownLight=CompileShader(source,"PSWhiteCrown","ps_5_0");
    ThrowIfFailed(d->CreateVertexShader(crownShape->GetBufferPointer(),crownShape->GetBufferSize(),nullptr,&crownVs),"Volume crest VS");
    ThrowIfFailed(d->CreatePixelShader(crownLight->GetBufferPointer(),crownLight->GetBufferSize(),nullptr,&crownPs),"Volume crest PS");
    const std::string vesselSource=source+kVesselWash;
    BreakerFlight::Init(d,vesselSource+kBreakerFlight);
    const auto vesselWash=CompileShader(vesselSource,"CSVesselWake","cs_5_0");
    const auto vesselAir=CompileShader(vesselSource,"CSVesselAir","cs_5_0");
    const auto airVs=CompileShader(vesselSource,"VSVesselAir","vs_5_0");
    const auto airPs=CompileShader(vesselSource,"PSVesselAir","ps_5_0");
    ThrowIfFailed(d->CreateComputeShader(vesselWash->GetBufferPointer(),vesselWash->GetBufferSize(),nullptr,&vesselWashCs),"Vessel surface CS");
    ThrowIfFailed(d->CreateComputeShader(vesselAir->GetBufferPointer(),vesselAir->GetBufferSize(),nullptr,&vesselAirCs),"Vessel spray CS");
    ThrowIfFailed(d->CreateVertexShader(airVs->GetBufferPointer(),airVs->GetBufferSize(),nullptr,&vesselVs),"Vessel spray VS");
    ThrowIfFailed(d->CreatePixelShader(airPs->GetBufferPointer(),airPs->GetBufferSize(),nullptr,&vesselPs),"Vessel spray PS");
    ThrowIfFailed(d->CreateComputeShader(sample->GetBufferPointer(),sample->GetBufferSize(),nullptr,&sampleCs),"Whitewater surface CS");
    ThrowIfFailed(d->CreateComputeShader(trace->GetBufferPointer(),trace->GetBufferSize(),nullptr,&traceCs),"Whitewater contact CS");
    ThrowIfFailed(d->CreateComputeShader(transfer->GetBufferPointer(),transfer->GetBufferSize(),nullptr,&breakCs),"Whitewater transport CS");
    ThrowIfFailed(d->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&curlVs),"Whitewater lip VS");
    ThrowIfFailed(d->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&curlPs),"Whitewater lip PS");
    ThrowIfFailed(d->CreateComputeShader(micro->GetBufferPointer(),micro->GetBufferSize(),nullptr,&frothCs),"Short breaker CS");
    for(auto& layer:page){
        layer.shape.Init(d);layer.state.Init(d);layer.stream.Init(d);layer.shear.Init(d);
        layer.rim.Init(d);
        layer.injection.Init(d,DXGI_FORMAT_R16G16_FLOAT);
        layer.froth.Init(d,DXGI_FORMAT_R16G16B16A16_FLOAT,FoamSide);
    }
    landing.Init(d,DXGI_FORMAT_R32_UINT);
    AeratedSea::Init(d);
    WindSea::Init(d);
    D3D11_BUFFER_DESC bd{};
    bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    bd.ByteWidth=sizeof(Frame);
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&constants),"Whitewater frame");
    bd.ByteWidth=sizeof(WaterConstantBuffer);
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&waterData),"Whitewater scene");
    bd.ByteWidth=16;
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&stageData),"Whitewater stage");
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&turningData),"Whitewater breaking lip");
    bd={};
    bd.StructureByteStride=sizeof(XMFLOAT4)*4;bd.ByteWidth=bd.StructureByteStride*N*N;
    bd.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    bd.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_UNORDERED_ACCESS;
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&segments),"Whitewater edges");
    D3D11_UNORDERED_ACCESS_VIEW_DESC ad{};
    ad.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;ad.Buffer.NumElements=N*N;
    ad.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_APPEND;
    ThrowIfFailed(d->CreateUnorderedAccessView(segments.Get(),&ad,&append),"Whitewater append");
    ThrowIfFailed(d->CreateShaderResourceView(segments.Get(),nullptr,&segmentsSrv),"Whitewater edges SRV");
    bd.StructureByteStride=sizeof(XMFLOAT4)*3;bd.ByteWidth=bd.StructureByteStride*WashCapacity;
    ThrowIfFailed(d->CreateBuffer(&bd,nullptr,&airborne),"Vessel spray parcels");
    ad.Buffer.NumElements=WashCapacity;ad.Buffer.Flags=0;
    ThrowIfFailed(d->CreateUnorderedAccessView(airborne.Get(),&ad,&airborneWrite),"Vessel spray CS output");
    ThrowIfFailed(d->CreateShaderResourceView(airborne.Get(),nullptr,&airborneRead),"Vessel spray draw input");
    bd={};bd.ByteWidth=16;bd.MiscFlags=D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
    // Three short sections resolve the curl along each contour cell.
    // Each has 15 pairs for the fold, two connector vertices and five
    // pairs for the veil. Two degenerate vertices separate the sections.
    const UINT initial[4]={3*42+2*2,0,0,0};
    D3D11_SUBRESOURCE_DATA init{};init.pSysMem=initial;
    ThrowIfFailed(d->CreateBuffer(&bd,&init,&args),"Whitewater indirect draw");
    const UINT crowns[4]={4*36,0,0,0};
    init.pSysMem=crowns;
    ThrowIfFailed(d->CreateBuffer(&bd,&init,&crownArgs),"Whitewater crown draw");
    D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
    ThrowIfFailed(d->CreateRasterizerState(&rd,&raster),"Whitewater two-sided rasterizer");
}

// Keep the resolved short waves in the domain and pixel stages for exactly
// the same draws. Null b2 means disabled,
// including outer-sea and non-voyage draws which have no surface packet.
struct Bindings {
    ComPtr<ID3D11Buffer> cb;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11ShaderResourceView> priorFilm;
    ComPtr<ID3D11ShaderResourceView> priorShape;
    ComPtr<ID3D11ShaderResourceView> priorWind;
    ComPtr<ID3D11ShaderResourceView> priorStream,priorShear;
    ComPtr<ID3D11ShaderResourceView> priorFroth;
    ComPtr<ID3D11SamplerState> priorSampler;
    ComPtr<ID3D11Buffer> priorDomainFrame;
    ComPtr<ID3D11ShaderResourceView> priorDomainWave;
    ComPtr<ID3D11SamplerState> priorDomainSampler;
    ComPtr<ID3D11Buffer> priorVertexFrame;
    ComPtr<ID3D11ShaderResourceView> priorVertexWave;
    ComPtr<ID3D11SamplerState> priorVertexSampler;
    Bindings() {
        auto* c=g_renderer.context.Get();
        c->PSGetConstantBuffers(2,1,&cb);c->PSGetShaderResources(40,1,&srv);
        c->PSGetShaderResources(45,1,&priorFilm);
        c->PSGetShaderResources(41,1,&priorShape);
        c->PSGetShaderResources(46,1,&priorWind);
        c->PSGetShaderResources(47,1,&priorStream);
        c->PSGetShaderResources(53,1,&priorShear);
        c->PSGetShaderResources(56,1,&priorFroth);
        c->PSGetSamplers(12,1,&priorSampler);
        c->DSGetConstantBuffers(2,1,&priorDomainFrame);
        c->DSGetShaderResources(46,1,&priorDomainWave);
        c->DSGetSamplers(12,1,&priorDomainSampler);
        c->VSGetConstantBuffers(2,1,&priorVertexFrame);
        c->VSGetShaderResources(46,1,&priorVertexWave);
        c->VSGetSamplers(12,1,&priorVertexSampler);
        ID3D11Buffer* none=nullptr;ID3D11ShaderResourceView* empty=nullptr;
        c->DSSetConstantBuffers(2,1,&none);c->DSSetShaderResources(46,1,&empty);
        c->VSSetConstantBuffers(2,1,&none);c->VSSetShaderResources(46,1,&empty);
        c->PSSetConstantBuffers(2,1,&none);c->PSSetShaderResources(40,1,&empty);
        c->PSSetShaderResources(41,1,&empty);
        c->PSSetShaderResources(46,1,&empty);
        c->PSSetShaderResources(47,1,&empty);
        c->PSSetShaderResources(53,1,&empty);
        c->PSSetShaderResources(56,1,&empty);
    }
    void Bind() {
        if(!ready)return;
        auto* c=g_renderer.context.Get();auto* data=constants.Get();auto* map=page[index].state.srv.Get();
        c->PSSetConstantBuffers(2,1,&data);c->PSSetShaderResources(40,1,&map);
        c->PSSetShaderResources(45,1,AeratedSea::cells.GetAddressOf());
        if(frame.material.x>0.f){
            c->PSSetShaderResources(41,1,page[index].shape.srv.GetAddressOf());
            c->PSSetShaderResources(53,1,page[index].shear.srv.GetAddressOf());
            if(frame.froth.x>0.f)c->PSSetShaderResources(56,1,page[index].froth.srv.GetAddressOf());
            c->PSSetShaderResources(46,1,WindSea::surface.read.GetAddressOf());
            c->DSSetConstantBuffers(2,1,&data);
            c->DSSetShaderResources(46,1,WindSea::surface.read.GetAddressOf());
            c->DSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
            c->VSSetConstantBuffers(2,1,&data);
            c->VSSetShaderResources(46,1,WindSea::surface.read.GetAddressOf());
            c->VSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
        }
        if(frame.material.y>0.f)c->PSSetShaderResources(47,1,page[index].stream.srv.GetAddressOf());
        c->PSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
    }
    ~Bindings() {
        auto* c=g_renderer.context.Get();
        c->PSSetConstantBuffers(2,1,cb.GetAddressOf());c->PSSetShaderResources(40,1,srv.GetAddressOf());
        c->PSSetShaderResources(45,1,priorFilm.GetAddressOf());
        c->PSSetShaderResources(41,1,priorShape.GetAddressOf());
        c->PSSetShaderResources(46,1,priorWind.GetAddressOf());
        c->PSSetShaderResources(47,1,priorStream.GetAddressOf());
        c->PSSetShaderResources(53,1,priorShear.GetAddressOf());
        c->PSSetShaderResources(56,1,priorFroth.GetAddressOf());
        c->PSSetSamplers(12,1,priorSampler.GetAddressOf());
        c->DSSetConstantBuffers(2,1,priorDomainFrame.GetAddressOf());
        c->DSSetShaderResources(46,1,priorDomainWave.GetAddressOf());
        c->DSSetSamplers(12,1,priorDomainSampler.GetAddressOf());
        c->VSSetConstantBuffers(2,1,priorVertexFrame.GetAddressOf());
        c->VSSetShaderResources(46,1,priorVertexWave.GetAddressOf());
        c->VSSetSamplers(12,1,priorVertexSampler.GetAddressOf());
    }
};
struct ComputeInputs {
    ComPtr<ID3D11Buffer> cb;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11ShaderResourceView> oldLanding;
    ComPtr<ID3D11ShaderResourceView> oldSpectrum;
    ComPtr<ID3D11SamplerState> oldWrap;
    ComputeInputs() {
        auto* c=g_renderer.context.Get();
        c->CSGetConstantBuffers(2,1,&cb);c->CSGetShaderResources(40,1,&srv);
        auto* data=ready?constants.Get():nullptr;auto* map=ready?page[index].state.srv.Get():nullptr;
        c->CSSetConstantBuffers(2,1,&data);c->CSSetShaderResources(40,1,&map);
        c->CSGetShaderResources(44,1,&oldLanding);
        auto* touch=ready?landing.srv.Get():nullptr;c->CSSetShaderResources(44,1,&touch);
        // New spray samples the displaced mesh at its birth. Keep the FFT
        // and wrapping sampler bound for that calculation as well as the
        // grid and the ocean draw. Live droplets have their own position.
        c->CSGetShaderResources(46,1,&oldSpectrum);c->CSGetSamplers(12,1,&oldWrap);
        if(ready&&frame.material.x>0.f) {
            c->CSSetShaderResources(46,1,WindSea::surface.read.GetAddressOf());
            c->CSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
        }
    }
    ~ComputeInputs() {
        auto* c=g_renderer.context.Get();
        c->CSSetConstantBuffers(2,1,cb.GetAddressOf());c->CSSetShaderResources(40,1,srv.GetAddressOf());
        c->CSSetShaderResources(44,1,oldLanding.GetAddressOf());
        c->CSSetShaderResources(46,1,oldSpectrum.GetAddressOf());
        c->CSSetSamplers(12,1,oldWrap.GetAddressOf());
    }
};

inline void Dispatch(ID3D11ShaderResourceView* const* inputs,float wx,float wz,float now) {
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11ComputeShader> oldCs;
    ComPtr<ID3D11SamplerState> oldSampler;
    ComPtr<ID3D11Buffer> old0,old2,old12;
    ID3D11ShaderResourceView* oldInputs[24]{};
    ID3D11ShaderResourceView* oldExtra[3]{};
    ComPtr<ID3D11ShaderResourceView> oldLanding;
    c->CSGetShaderResources(44,1,&oldLanding);
    ID3D11UnorderedAccessView* oldUav[3]{};
    ComPtr<ID3D11ShaderResourceView> oldStream,oldWind;
    ComPtr<ID3D11SamplerState> oldWrap;
    c->CSGetShaderResources(47,1,&oldStream);c->CSGetShaderResources(46,1,&oldWind);
    c->CSGetSamplers(12,1,&oldWrap);
    c->CSGetShader(&oldCs,nullptr,nullptr);c->CSGetSamplers(0,1,&oldSampler);
    c->CSGetConstantBuffers(0,1,&old0);c->CSGetConstantBuffers(2,1,&old2);c->CSGetConstantBuffers(12,1,&old12);
    c->CSGetShaderResources(0,24,oldInputs);c->CSGetShaderResources(40,3,oldExtra);
    c->CSGetUnorderedAccessViews(2,3,oldUav);
    if(frame.material.x>0.f)WindSea::Update(c,wx,wz,now);
    c->CSSetConstantBuffers(0,1,waterData.GetAddressOf());
    c->CSSetConstantBuffers(2,1,constants.GetAddressOf());
    c->CSSetConstantBuffers(12,1,stageData.GetAddressOf());
    auto* sampler=g_renderer.linearSampler.Get();c->CSSetSamplers(0,1,&sampler);
    c->CSSetShaderResources(0,24,inputs);
    const UINT next=1-index;
    auto& fresh=page[next];auto& old=page[index];
    if(frame.material.x>0.f){
        c->CSSetShaderResources(46,1,WindSea::surface.read.GetAddressOf());
        c->CSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
    }
    c->CSSetUnorderedAccessViews(2,1,fresh.shape.uav.GetAddressOf(),nullptr);
    c->CSSetShader(sampleCs.Get(),nullptr,0);c->Dispatch(N/8,N/8,1);
    // Trace and stamp the actual sheet endpoints first. No cross-thread
    // reads from the stamp UAV until a separate dispatch consumes it.
    const UINT zero[4]{};
    c->ClearUnorderedAccessViewUint(landing.uav.Get(),zero);
    ID3D11UnorderedAccessView* writes[]={landing.uav.Get(),append.Get()};
    const UINT counts[]={UINT(-1),0};
    c->CSSetUnorderedAccessViews(2,2,writes,counts);
    ID3D11ShaderResourceView* reads[]={old.state.srv.Get(),fresh.shape.srv.Get(),old.shape.srv.Get()};
    c->CSSetShaderResources(40,3,reads);
    if(frame.strength.y>0.f){
        // One previous contour per material edge, never screen history.
        // U1 is private to this dispatch. Save and restore both bindings.
        ComPtr<ID3D11ShaderResourceView> priorRim;
        ComPtr<ID3D11UnorderedAccessView> priorEdges;
        c->CSGetShaderResources(59,1,&priorRim);
        c->CSGetUnorderedAccessViews(1,1,&priorEdges);
        c->CSSetShaderResources(59,1,old.rim.srv.GetAddressOf());
        c->CSSetUnorderedAccessViews(1,1,fresh.rim.uav.GetAddressOf(),nullptr);
        c->CSSetShader(traceCs.Get(),nullptr,0);c->Dispatch(N/8,N/8,1);
        c->CSSetUnorderedAccessViews(1,1,priorEdges.GetAddressOf(),nullptr);
        c->CSSetShaderResources(59,1,priorRim.GetAddressOf());
    } else {
        const float flat[4]{};
        c->ClearUnorderedAccessViewFloat(fresh.rim.uav.Get(),flat);
    }
    if(frame.material.y>0.f) {
        c->CSSetUnorderedAccessViews(4,1,airborneWrite.GetAddressOf(),nullptr);
        c->CSSetShader(vesselAirCs.Get(),nullptr,0);c->Dispatch(WashCapacity/64,1,1);
    }
    if(frame.material.x>.001f && frame.options.w>.001f && frame.strength.y>.001f &&
       frame.development.y>.001f && PirateGraphics::showcase.particles) {
        BreakerFlight::Advance(c,frame.advance.w>.5f);
    } else BreakerFlight::valid=false;
    ID3D11UnorderedAccessView* transfer[]={fresh.state.uav.Get(),nullptr,nullptr};
    c->CSSetUnorderedAccessViews(2,3,transfer,nullptr);
    c->CSSetShaderResources(44,1,landing.srv.GetAddressOf());
    ComPtr<ID3D11ShaderResourceView> incoming;
    ComPtr<ID3D11UnorderedAccessView> output;
    c->CSGetShaderResources(60,1,&incoming);
    c->CSGetUnorderedAccessViews(1,1,&output);
    c->CSSetShaderResources(60,1,old.injection.srv.GetAddressOf());
    c->CSSetUnorderedAccessViews(1,1,fresh.injection.uav.GetAddressOf(),nullptr);
    ComPtr<ID3D11ShaderResourceView> shearInput;
    ComPtr<ID3D11UnorderedAccessView> shearOutput;
    c->CSGetShaderResources(53,1,&shearInput);
    c->CSGetUnorderedAccessViews(7,1,&shearOutput);
    c->CSSetShaderResources(53,1,old.shear.srv.GetAddressOf());
    c->CSSetUnorderedAccessViews(7,1,fresh.shear.uav.GetAddressOf(),nullptr);
    c->CSSetShader(breakCs.Get(),nullptr,0);c->Dispatch(N/8,N/8,1);
    c->CSSetUnorderedAccessViews(7,1,shearOutput.GetAddressOf(),nullptr);
    c->CSSetShaderResources(53,1,shearInput.GetAddressOf());
    c->CSSetUnorderedAccessViews(1,1,output.GetAddressOf(),nullptr);
    c->CSSetShaderResources(60,1,fresh.injection.srv.GetAddressOf());
    if(frame.froth.x>0.f) {
        // UAV 2 was the coarse foam. Switch it to the fine destination
        // before re-binding the completed coarse field as a source.
        ComPtr<ID3D11ShaderResourceView> saved;
        c->CSGetShaderResources(56,1,&saved);
        c->CSSetUnorderedAccessViews(2,1,fresh.froth.uav.GetAddressOf(),nullptr);
        c->CSSetShaderResources(40,1,fresh.state.srv.GetAddressOf());
        c->CSSetShaderResources(56,1,old.froth.srv.GetAddressOf());
        c->CSSetShader(frothCs.Get(),nullptr,0);
        c->Dispatch(FoamSide/8,FoamSide/8,1);
        c->CSSetShaderResources(56,1,saved.GetAddressOf());
        c->CSSetShaderResources(40,1,old.state.srv.GetAddressOf());
    }
    if(frame.material.y>0.f) {
        c->CSSetShaderResources(47,1,old.stream.srv.GetAddressOf());
        c->CSSetUnorderedAccessViews(2,1,fresh.stream.uav.GetAddressOf(),nullptr);
        c->CSSetShader(vesselWashCs.Get(),nullptr,0);c->Dispatch(N/8,N/8,1);
    }
    c->CSSetUnorderedAccessViews(2,3,oldUav,nullptr);
    if(frame.material.x>.001f && frame.options.w>.5f && frame.strength.y>.001f &&
       frame.development.z>.001f && PirateGraphics::showcase.particles) {
        SprayVolume::Step(c,fresh.state.srv.Get(),frame.material.y>0.f?fresh.stream.srv.Get():nullptr,
                          frame.advance.w>.5f,frame.froth.x>0.f?fresh.froth.srv.Get():nullptr);
    } else SprayVolume::valid=false;
    c->CSSetShaderResources(47,1,oldStream.GetAddressOf());c->CSSetShaderResources(46,1,oldWind.GetAddressOf());
    c->CSSetSamplers(12,1,oldWrap.GetAddressOf());
    c->CSSetShaderResources(60,1,incoming.GetAddressOf());
    c->CSSetShaderResources(44,1,oldLanding.GetAddressOf());
    c->CSSetShaderResources(40,3,oldExtra);c->CSSetShaderResources(0,24,oldInputs);
    c->CSSetShader(oldCs.Get(),nullptr,0);c->CSSetSamplers(0,1,oldSampler.GetAddressOf());
    c->CSSetConstantBuffers(0,1,old0.GetAddressOf());c->CSSetConstantBuffers(2,1,old2.GetAddressOf());c->CSSetConstantBuffers(12,1,old12.GetAddressOf());
    for(auto* res:oldInputs)if(res)res->Release();
    for(auto* res:oldExtra)if(res)res->Release();
    for(auto* res:oldUav)if(res)res->Release();
    if(frame.options.x>0) {
        c->CopyStructureCount(args.Get(),4,append.Get());
        c->CopyStructureCount(crownArgs.Get(),4,append.Get());
    }
    index=next;
}
inline Body Waterplane(const XMMATRIX& pose,const XMFLOAT2& speed,const Body& last,float dt,float weight){
    // Rigid motion of the waterplane is measured from the actual drawn
    // hull, including the independently lagged heave, pitch and roll.
    XMFLOAT3 up,f,p;
    XMStoreFloat3(&p,pose.r[3]);XMStoreFloat3(&up,pose.r[1]);XMStoreFloat3(&f,pose.r[2]);
    const float inv=1.f/std::sqrt(std::max(.001f,f.x*f.x+f.z*f.z));
    const float fx=f.x*inv,fz=f.z*inv;
    const float sy=-1.f/std::max(.48f,up.y);
    Body body{};
    body.centre={p.x,p.z,p.y,weight};
    body.axis={fx,fz,(up.x*fx+up.z*fz)*sy,(up.x*fz-up.z*fx)*sy};
    body.motion={speed.x,speed.y,0,speed.x*fx+speed.y*fz};
    if(last.centre.w>0 && dt>.0001f){
        const float t=1.f-std::exp(-17.f*dt);
        auto velocityOf=[&](float h,float before,float prev,float limit){
            return prev+t*(std::clamp((h-before)/dt,-limit,limit)-prev);
        };
        body.motion.z=velocityOf(p.y,last.centre.z,last.motion.z,6.5f);
        body.rates={velocityOf(body.axis.z,last.axis.z,last.rates.x,1.2f),
                    velocityOf(body.axis.w,last.axis.w,last.rates.y,1.7f),
                    velocityOf(fx*last.axis.y-fz*last.axis.x,0,last.rates.z,1.9f),0};
    } else if(last.centre.w>0 && dt==0) {
        body.motion.z=last.motion.z;body.rates=last.rates;
    }
    return body;
}
inline void Advance(const WaterConstantBuffer& water,ID3D11ShaderResourceView* const* inputs,
                    const std::array<XMFLOAT4,4>& discharges,float cloudDepth) {
    if(!sampleCs||!enabled||g_game.flow!=GameFlow::Playing||g_game.scene!=SceneKind::WorldMap)return;
    if(lastFrame==serial&&ready)return;
    const auto& eye=water.cameraPositionTime;
    SprayVolume::path.Track(eye.w,water.waterLightingParams.x);
    const float altitude=eye.y-XMVectorGetW(water.world.r[1]);
    const float amount=SmoothStep01((.64f*water.waterLightingParams.x+.36f*water.waterParams.x+
        .65f*water.waterLightingParams.z-.31f)/.53f);
    const float extent=1.f-SmoothStep01((altitude-75.f)/48.f);
    const auto& settings=PirateGraphics::showcase;
    if(amount<=0 || extent<=0 || water.waterLookWeights.y<.5f || settings.displacement<=0 ||
       !std::isfinite(eye.w)||!std::isfinite(eye.x)||!std::isfinite(eye.z)) { Reset();return; }
    const XMFLOAT2 start{std::floor(eye.x/Cell)-N/2.f,std::floor(eye.z/Cell)-N/2.f};
    const float elapsed=eye.w-lastTime;
    const XMFLOAT2 shift{start.x-origin.x,start.y-origin.y};
    const bool reuse=valid && elapsed>=0 && elapsed<=.30f &&
        seed==g_game.worldSeed && weather==g_game.weatherSeed && preset==g_game.debugWeatherPreset &&
        revision==OceanWaveTuning::geometryRevision && std::abs(shift.x)<N-4.f && std::abs(shift.y)<N-4.f;
    if(!reuse){++resets;driftX=driftZ=0.;}
    const float dt=reuse?elapsed:0;
    // The camera can move on a paused world. The history stays on the
    // fixed lattice, independent of the camera orientation or projection.
    const auto& flow=water.oceanFlowParams;
    const float wx=flow.z+.001f,wz=flow.w;
    const float drag=(.10f+.39f*amount)/std::sqrt(std::max(.000001f,wx*wx+wz*wz));
    const XMFLOAT2 v{flow.x*.62f+wx*drag,flow.y*.62f+wz*drag};
    const float dx=.5f*dt*(velocity.x+v.x),dz=.5f*dt*(velocity.y+v.y);
    driftX+=dx;driftZ+=dz;
    const bool drawSheet=settings.waterShading && !settings.wireframe && !settings.waterWireframe &&
        water.wakeFoamDebugParams.x<.5f && settings.displacement>.01f;
    const float lip=((curls || impacts) && drawSheet && !(int(water.wakeFoamDebugParams.w+.5f)&(4|32|64|384)))?
        (1-SmoothStep01((altitude-24.f)/34.f))*amount:0.f;
    // Independent of the GUI gain: changing foam density must not turn
    // calm water into a gale. Preserve the same altitude and debug gates.
    const float heavy=(heavySeas && drawSheet) ? extent*SmoothStep01((
        .64f*water.waterLightingParams.x+.36f*water.waterParams.x+
        .65f*water.waterLightingParams.z-.55f)/.44f) : 0.f;
    const Frame prior=frame;
    const bool ships=Tidebreak::Active() && !Tidebreak::InStory() && drawSheet && heavy>.001f &&
                     Nightwatch::Enabled() && settings.oceanSpindrift;
    const bool continueWash=ships && reuse && prior.material.y>.001f;
    frame={{start.x*Cell,start.y*Cell,Cell,1.f/(Cell*N)},
           {reuse?shift.x:0,reuse?shift.y:0,dt,reuse?1.f:0.f},
           {float(driftX),float(driftZ),dx,dz},
           {extent*amount,lip,amount*gain,1},
           {curls?lip:0.f,impacts?lip:0.f,heavy,settings.oceanSpindrift?1.f:0.f},
            {surfaceOptics?heavy:0.f,ships?heavy:0.f,continueWash?1.f:0.f,OceanQuery::Math::WorldSeaBaseHeight},
            {},optics,development,transport,seaState,jets,orbit,flux,shortFront,breakup,
            {float(FoamSide),Cell*.25f,4.f/(Cell*FoamSide),0.f},froth,facetReturn,discharges,
            {std::max(110.f,.95f*cloudDepth),.95f,.038f,.23f}};
    // Thin only the airborne spray in a low tracking shot. Keep the
    // crest, foam history, contact wash and distant weather at full gain.
    if(ships)frame.development.z*=.62f+.38f*SmoothStep01((altitude-5.f)/13.f);
    frame.froth.x*=frame.material.x*(1.f-SmoothStep01((altitude-28.f)/30.f));
    frame.microgrid.w=reuse && prior.froth.x>0.f && std::abs(shift.x)<FoamSide*.25f-2.f &&
                       std::abs(shift.y)<FoamSide*.25f-2.f ? 1.f : 0.f;
    if(ships){
        const auto& other=g_game.enemyShips[0];
        const auto fading=1.f-SmoothStep01((Tidebreak::duel.resultTime-.3f)/2.9f);
        frame.bodies[0]=Waterplane(ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw),
            g_game.shipVelocity,continueWash?prior.bodies[0]:Body{},dt,Tidebreak::duel.result<0?fading:1.f);
        if(other.active && other.hullKind==ShipHullKind::Warship)
            frame.bodies[1]=Waterplane(NavalEnemyWorldMatrix(other),
                {other.worldVelocity.x,other.worldVelocity.z},continueWash?prior.bodies[1]:Body{},dt,
                Tidebreak::duel.result>0?fading:1.f);
    }
    auto* c=g_renderer.context.Get();
    const XMFLOAT4 stage{settings.tessFactor,settings.displacement,0,0};
    c->UpdateSubresource(constants.Get(),0,nullptr,&frame,0,0);
    c->UpdateSubresource(waterData.Get(),0,nullptr,&water,0,0);
    c->UpdateSubresource(stageData.Get(),0,nullptr,&stage,0,0);
    Dispatch(inputs,wx,wz,eye.w);
    velocity=v;lastFrame=serial;lastTime=eye.w;seed=g_game.worldSeed;
    preset=g_game.debugWeatherPreset;weather=g_game.weatherSeed;origin=start;
    revision=OceanWaveTuning::geometryRevision;valid=ready=true;++updates;
}

// The enclosing spray pass has already bound the resolved scene depth
// at t1, disabled culling, and selected the water camera and alpha blend.
inline void DrawCrown(ID3D11DeviceContext* c) {
    if(!ready || !crownArgs || frame.options.x<=0 || frame.material.x<=.001f ||
       turning.x<.001f || !CloudVolume::baseNoise)return;
    ComPtr<ID3D11Buffer> vs2,ps2,vs6,ps6;
    ComPtr<ID3D11ShaderResourceView> edges,noise,waterShape;
    ComPtr<ID3D11SamplerState> prior,priorSurfaceSampler;
    c->VSGetConstantBuffers(2,1,&vs2);c->PSGetConstantBuffers(2,1,&ps2);
    c->VSGetConstantBuffers(6,1,&vs6);c->PSGetConstantBuffers(6,1,&ps6);
    c->VSGetShaderResources(43,1,&edges);c->PSGetShaderResources(58,1,&noise);
    c->PSGetSamplers(12,1,&prior);
    c->VSGetShaderResources(41,1,&waterShape);c->VSGetSamplers(0,1,&priorSurfaceSampler);
    c->VSSetConstantBuffers(2,1,constants.GetAddressOf());
    c->PSSetConstantBuffers(2,1,constants.GetAddressOf());
    c->VSSetConstantBuffers(6,1,turningData.GetAddressOf());
    c->PSSetConstantBuffers(6,1,turningData.GetAddressOf());
    c->VSSetShaderResources(41,1,page[index].shape.srv.GetAddressOf());
    c->VSSetSamplers(0,1,g_renderer.linearSampler.GetAddressOf());
    c->VSSetShaderResources(43,1,segmentsSrv.GetAddressOf());
    c->PSSetShaderResources(58,1,CloudVolume::baseNoise.GetAddressOf());
    c->PSSetSamplers(12,1,AeratedSea::wrap.GetAddressOf());
    c->VSSetShader(crownVs.Get(),nullptr,0);c->PSSetShader(crownPs.Get(),nullptr,0);
    c->DrawInstancedIndirect(crownArgs.Get(),0);
    c->VSSetShaderResources(41,1,waterShape.GetAddressOf());
    c->VSSetSamplers(0,1,priorSurfaceSampler.GetAddressOf());
    c->VSSetShaderResources(43,1,edges.GetAddressOf());c->PSSetShaderResources(58,1,noise.GetAddressOf());
    c->PSSetSamplers(12,1,prior.GetAddressOf());
    c->VSSetConstantBuffers(2,1,vs2.GetAddressOf());c->PSSetConstantBuffers(2,1,ps2.GetAddressOf());
    c->VSSetConstantBuffers(6,1,vs6.GetAddressOf());c->PSSetConstantBuffers(6,1,ps6.GetAddressOf());
}

inline void Draw() {
    if(!ready||frame.options.x<=0.f)return;
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11HullShader> hs;ComPtr<ID3D11DomainShader> ds;ComPtr<ID3D11GeometryShader> gs;
    ComPtr<ID3D11InputLayout> layout;ComPtr<ID3D11RasterizerState> rs;
    ComPtr<ID3D11DepthStencilState> depth;ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11Buffer> vs0,ps0,vs2;
    ComPtr<ID3D11ShaderResourceView> vs43;
    D3D11_PRIMITIVE_TOPOLOGY topology{};UINT stencil=0,mask=0;FLOAT factors[4]{};
    c->VSGetShader(&vs,nullptr,nullptr);c->PSGetShader(&ps,nullptr,nullptr);
    c->HSGetShader(&hs,nullptr,nullptr);c->DSGetShader(&ds,nullptr,nullptr);c->GSGetShader(&gs,nullptr,nullptr);
    c->IAGetInputLayout(&layout);c->IAGetPrimitiveTopology(&topology);
    c->RSGetState(&rs);c->OMGetDepthStencilState(&depth,&stencil);c->OMGetBlendState(&blend,factors,&mask);
    c->VSGetConstantBuffers(0,1,&vs0);c->PSGetConstantBuffers(0,1,&ps0);c->VSGetConstantBuffers(2,1,&vs2);
    c->VSGetShaderResources(43,1,&vs43);
    c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    c->HSSetShader(nullptr,nullptr,0);c->DSSetShader(nullptr,nullptr,0);c->GSSetShader(nullptr,nullptr,0);
    c->RSSetState(raster.Get());c->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);
    c->OMSetBlendState(g_renderer.alphaBlendState.Get(),nullptr,0xffffffff);
    c->VSSetConstantBuffers(0,1,waterData.GetAddressOf());c->PSSetConstantBuffers(0,1,waterData.GetAddressOf());
    c->VSSetConstantBuffers(2,1,constants.GetAddressOf());
    c->VSSetShaderResources(43,1,segmentsSrv.GetAddressOf());
    ComPtr<ID3D11ShaderResourceView> previousInjection;
    c->PSGetShaderResources(60,1,&previousInjection);
    c->PSSetShaderResources(60,1,page[index].injection.srv.GetAddressOf());
    c->VSSetShader(curlVs.Get(),nullptr,0);c->PSSetShader(curlPs.Get(),nullptr,0);
    ComPtr<ID3D11Buffer> vertexTurn,pixelTurn;
    c->VSGetConstantBuffers(6,1,&vertexTurn);c->PSGetConstantBuffers(6,1,&pixelTurn);
    c->UpdateSubresource(turningData.Get(),0,nullptr,&turning,0,0);
    c->VSSetConstantBuffers(6,1,turningData.GetAddressOf());
    c->PSSetConstantBuffers(6,1,turningData.GetAddressOf());
    c->DrawInstancedIndirect(args.Get(),0);
    c->VSSetConstantBuffers(6,1,vertexTurn.GetAddressOf());
    c->PSSetShaderResources(60,1,previousInjection.GetAddressOf());
    c->PSSetConstantBuffers(6,1,pixelTurn.GetAddressOf());
    if(frame.material.y>0.f){
        ComPtr<ID3D11ShaderResourceView> priorSpray;
        c->VSGetShaderResources(48,1,&priorSpray);
        c->VSSetShaderResources(48,1,airborneRead.GetAddressOf());
        c->VSSetShader(vesselVs.Get(),nullptr,0);c->PSSetShader(vesselPs.Get(),nullptr,0);
        c->DrawInstanced(4,WashCapacity,0,0);
        c->VSSetShaderResources(48,1,priorSpray.GetAddressOf());
    }
    c->VSSetShaderResources(43,1,vs43.GetAddressOf());
    c->VSSetConstantBuffers(0,1,vs0.GetAddressOf());c->PSSetConstantBuffers(0,1,ps0.GetAddressOf());
    c->VSSetConstantBuffers(2,1,vs2.GetAddressOf());
    c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
    c->HSSetShader(hs.Get(),nullptr,0);c->DSSetShader(ds.Get(),nullptr,0);c->GSSetShader(gs.Get(),nullptr,0);
    c->IASetInputLayout(layout.Get());c->IASetPrimitiveTopology(topology);
    c->RSSetState(rs.Get());c->OMSetDepthStencilState(depth.Get(),stencil);c->OMSetBlendState(blend.Get(),factors,mask);
}
}
