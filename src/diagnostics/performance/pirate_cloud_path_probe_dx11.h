#pragma once
#include "pirate_cloud_path_probe_shader.h"
#include "pirate_cloud_camera_probe_shader.h"
#include "pirate_cloud_dry_zero_shader.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

// Diagnostic-only draws on already-bound inputs. No Prepare/Bind/Commit calls.
namespace PiratePerformanceSuite { namespace TowerViews { inline bool CloudHeightCaptureDue(); } }
namespace CloudPathProbe {
struct HeightDrawInputs {
    std::array<ComPtr<ID3D11Buffer>,10> cb;
    std::array<ComPtr<ID3D11ShaderResourceView>,34> srv;
    std::array<ComPtr<ID3D11SamplerState>,16> sampler;
    PostProcessConstantBuffer submitted{};
    bool ready=false;
    void Capture(const PostProcessConstantBuffer& constants,bool layerReady){
        ready=false;
        if(!layerReady)throw std::runtime_error("Missing cloud layer during altitude measurement");
        submitted=constants;
        auto* context=g_renderer.context.Get();
        for(UINT slot:{0u,2u,7u,8u,9u}){
            ComPtr<ID3D11Buffer> bound;context->PSGetConstantBuffers(slot,1,bound.GetAddressOf());
            if(!bound){cb[slot].Reset();continue;}
            if(!cb[slot]){
                D3D11_BUFFER_DESC desc{};bound->GetDesc(&desc);
                desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;desc.Usage=D3D11_USAGE_DEFAULT;desc.CPUAccessFlags=0;desc.MiscFlags=0;
                if(FAILED(g_renderer.device->CreateBuffer(&desc,nullptr,cb[slot].GetAddressOf())))throw std::runtime_error("Cloud height constant snapshot allocation");
            }
            context->CopyResource(cb[slot].Get(),bound.Get());
        }
        for(UINT slot:{4u,10u,11u,14u,15u,32u,33u})
            context->PSGetShaderResources(slot,1,srv[slot].ReleaseAndGetAddressOf());
        for(UINT slot:{2u,3u,15u})context->PSGetSamplers(slot,1,sampler[slot].ReleaseAndGetAddressOf());
        if(!cb[0]||!cb[2]||!cb[8]||!cb[9]||!srv[4]||!srv[10]||!srv[11]||!srv[14]||!srv[15]||!sampler[2]||!sampler[3])
            throw std::runtime_error("Incomplete real atmospheric draw inputs during cloud height audit");
        ready=true;
    }
};
inline HeightDrawInputs heightInputs;

inline std::array<ComPtr<ID3D11PixelShader>,3> shaders;
inline constexpr size_t maximumCaptures=6;
struct Record {
    UINT width=0,height=0,mode=0,format=0,divisor=0;
    uint64_t frame=0,pixels=0,colorMismatch=0,invalid=0,otherCallsPixels=0,overflowPixels=0;
    std::array<uint64_t,12> reasons{},colorMismatchReasons{};
    uint64_t originalReplayMismatch=0;
    std::array<uint64_t,4> mismatchChannels{},maximumHalfCodeDelta{};
    std::vector<std::array<uint32_t,14>> mismatchExamples;
    std::array<uint64_t,4> view{},sun{};
    uint64_t positiveOpacity=0,opaqueOpacity=0,cutBeamOverlap=0;
    double opacitySum=0,weightedDistanceSum=0;
    std::array<float,6> cameraProbe{};
    std::array<float,4> camera{};
    bool legacy=false,bindingsUnchanged=false,cpuHistoryUnchanged=false,historyAccepted=false;
    bool freshMetadataAvailable=false;
    uint64_t freshPixels=0,freshInvalid=0,freshValid=0,freshPositive=0,freshOpaque=0;
    double freshOpacitySum=0;
    std::string layerStatus,metadataSource;
};
inline std::vector<Record> records;
inline std::string failure;
inline std::chrono::steady_clock::time_point lastCapture{};
struct Target {ComPtr<ID3D11Texture2D> texture,staging;ComPtr<ID3D11RenderTargetView> rtv;};
inline Target color,paths,counters;
inline ComPtr<ID3D11Texture2D> originalStaging,originalReplayStaging,freshStaging;
inline D3D11_TEXTURE2D_DESC targetDesc{},freshDesc{};
inline void Check(HRESULT hr,const char* message){if(FAILED(hr))throw std::runtime_error(message);}
inline UINT PixelBytes(DXGI_FORMAT format){
    if(format==DXGI_FORMAT_R16G16B16A16_FLOAT)return 8;
    if(format==DXGI_FORMAT_R8G8B8A8_UNORM)return 4;
    if(format==DXGI_FORMAT_R32G32B32A32_FLOAT||format==DXGI_FORMAT_R32G32B32A32_UINT)return 16;
    throw std::runtime_error("Cloud probe color format unsupported");
}
inline ComPtr<ID3D11Texture2D> MakeStaging(D3D11_TEXTURE2D_DESC desc){
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    ComPtr<ID3D11Texture2D> result;
    Check(g_renderer.device->CreateTexture2D(&desc,nullptr,&result),"Cloud probe staging allocation failed");return result;
}
inline Target MakeTarget(D3D11_TEXTURE2D_DESC desc){
    desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_RENDER_TARGET;desc.CPUAccessFlags=0;desc.MiscFlags=0;
    Target result;Check(g_renderer.device->CreateTexture2D(&desc,nullptr,&result.texture),"Cloud probe target allocation failed");
    Check(g_renderer.device->CreateRenderTargetView(result.texture.Get(),nullptr,&result.rtv),"Cloud probe RTV allocation failed");
    result.staging=MakeStaging(desc);return result;
}
inline void EnsureTargets(){
    D3D11_TEXTURE2D_DESC desc{};g_renderer.atmosphereTexture->GetDesc(&desc);
    if(desc.SampleDesc.Count!=1||desc.ArraySize!=1||desc.MipLevels!=1||!desc.Width||!desc.Height)
        throw std::runtime_error("Cloud probe requires a single-sample complete scene target");
    PixelBytes(desc.Format);
    if(color.texture&&desc.Width==targetDesc.Width&&desc.Height==targetDesc.Height&&desc.Format==targetDesc.Format)return;
    color=MakeTarget(desc);originalStaging=MakeStaging(desc);originalReplayStaging=MakeStaging(desc);targetDesc=desc;
    desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;paths=MakeTarget(desc);
    desc.Format=DXGI_FORMAT_R32G32B32A32_UINT;counters=MakeTarget(desc);
}
struct PipelineSnapshot {
    ComPtr<ID3D11PixelShader> ps;
    std::array<ComPtr<ID3D11RenderTargetView>,8> rt;
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11BlendState> blend;
    FLOAT factors[4]{};UINT mask=0;
    std::array<ComPtr<ID3D11Buffer>,14> cb;
    std::array<ComPtr<ID3D11ShaderResourceView>,128> srv;
    std::array<ComPtr<ID3D11SamplerState>,16> sampler;
    std::array<D3D11_VIEWPORT,D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE> viewport{};
    UINT viewportCount=UINT(viewport.size());
    PipelineSnapshot(){
        auto* c=g_renderer.context.Get();UINT classes=0;c->PSGetShader(&ps,nullptr,&classes);
        if(classes)throw std::runtime_error("Cloud probe does not support dynamic PS linkage");
        ID3D11RenderTargetView* raw[8]{};c->OMGetRenderTargets(8,raw,&depth);for(size_t i=0;i<rt.size();++i)rt[i].Attach(raw[i]);
        c->OMGetBlendState(&blend,factors,&mask);
        ID3D11UnorderedAccessView* rawUav[8]{};c->OMGetRenderTargetsAndUnorderedAccessViews(0,nullptr,nullptr,0,8,rawUav);
        bool hasUav=false;for(auto* value:rawUav)if(value){hasUav=true;value->Release();}
        if(hasUav)throw std::runtime_error("Cloud probe requires the original UAV-free post pass");
        ID3D11Buffer* rawCb[14]{};c->PSGetConstantBuffers(0,14,rawCb);for(size_t i=0;i<cb.size();++i)cb[i].Attach(rawCb[i]);
        ID3D11ShaderResourceView* rawSrv[128]{};c->PSGetShaderResources(0,128,rawSrv);for(size_t i=0;i<srv.size();++i)srv[i].Attach(rawSrv[i]);
        ID3D11SamplerState* rawSampler[16]{};c->PSGetSamplers(0,16,rawSampler);for(size_t i=0;i<sampler.size();++i)sampler[i].Attach(rawSampler[i]);
        c->RSGetViewports(&viewportCount,viewport.data());
    }
    void Restore()const noexcept{
        auto* c=g_renderer.context.Get();ID3D11RenderTargetView* raw[8]{};for(size_t i=0;i<rt.size();++i)raw[i]=rt[i].Get();
        c->OMSetRenderTargets(8,raw,depth.Get());c->OMSetBlendState(blend.Get(),factors,mask);c->PSSetShader(ps.Get(),nullptr,0);
    }
    bool Same(const PipelineSnapshot& b)const{
        if(ps.Get()!=b.ps.Get()||depth.Get()!=b.depth.Get()||blend.Get()!=b.blend.Get()||mask!=b.mask||
            std::memcmp(factors,b.factors,sizeof(factors))||viewportCount!=b.viewportCount||
            std::memcmp(viewport.data(),b.viewport.data(),viewportCount*sizeof(D3D11_VIEWPORT)))return false;
        for(size_t i=0;i<rt.size();++i)if(rt[i].Get()!=b.rt[i].Get())return false;
        for(size_t i=0;i<cb.size();++i)if(cb[i].Get()!=b.cb[i].Get())return false;
        for(size_t i=0;i<srv.size();++i)if(srv[i].Get()!=b.srv[i].Get())return false;
        for(size_t i=0;i<sampler.size();++i)if(sampler[i].Get()!=b.sampler[i].Get())return false;
        return true;
    }
};
struct RestoreScope {const PipelineSnapshot& saved;bool active=true;~RestoreScope(){if(active)saved.Restore();}void Restore(){saved.Restore();active=false;}};
struct Mapped {
    ID3D11Texture2D* texture=nullptr;D3D11_MAPPED_SUBRESOURCE data{};
    explicit Mapped(ID3D11Texture2D* value):texture(value){Check(g_renderer.context->Map(texture,0,D3D11_MAP_READ,0,&data),"Cloud probe readback map failed");}
    ~Mapped(){g_renderer.context->Unmap(texture,0);}
    const uint8_t* Row(UINT y)const{return static_cast<const uint8_t*>(data.pData)+size_t(y)*data.RowPitch;}
};
// This helper is nested in CloudPathProbe and shares only the readback primitives.
#include "pirate_cloud_metadata_probe_dx11.h"
#include "pirate_cloud_camera_probe_dx11.h"
#include "pirate_cloud_dry_probe_dx11.h"
inline void Capture(const PostProcessConstantBuffer& constants,UINT mode,bool layerReady){
    if(PiratePerformanceSuite::TowerViews::CloudHeightCaptureDue())heightInputs.Capture(constants,layerReady);
    if(PiratePerformanceSuite::CloudDryCheckRequested()){Dry::Capture(constants,mode,layerReady);return;}
    if(PiratePerformanceSuite::CloudCameraProbeRequested()){Camera::Capture(constants,mode,layerReady);return;}
    if(PiratePerformanceSuite::CloudMetadataProbeRequested()){Metadata::Capture(constants,mode,layerReady);return;}
    if(!PiratePerformanceSuite::CloudPathProbeCapturing()||!failure.empty()||records.size()>=maximumCaptures)return;
    const auto now=std::chrono::steady_clock::now();
    if(!records.empty()&&std::chrono::duration<double>(now-lastCapture).count()<3.0)return;
    lastCapture=now;
    try{
        const size_t shaderIndex=mode==0?0:mode==2?1:mode==3?2:3;
        if(shaderIndex>=shaders.size()||!shaders[shaderIndex])throw std::runtime_error("Cloud probe selected shader missing");
        EnsureTargets();PipelineSnapshot saved;
        if(saved.viewportCount!=1||saved.viewport[0].TopLeftX!=0||saved.viewport[0].TopLeftY!=0||
            saved.viewport[0].Width!=float(targetDesc.Width)||saved.viewport[0].Height!=float(targetDesc.Height)||
            saved.rt[0].Get()!=g_renderer.atmosphereRtv.Get()||saved.depth)
            throw std::runtime_error("Cloud probe scene output/viewport mismatch");
        const auto frameBefore=g_renderer.cloudTemporalFrameIndex;
        const auto cloudIndex=CloudVolume::readIndex;const auto cloudCuts=CloudVolume::cuts;
        const bool cloudValid=CloudVolume::valid,cloudAccepted=CloudVolume::accepted;
        const auto jitter=CloudVolume::historyJitter;const auto sampling=CloudVolume::samplingConstants;
        Record record;record.width=targetDesc.Width;record.height=targetDesc.Height;record.mode=mode;
        record.format=targetDesc.Format;record.divisor=CloudVolume::divisor;record.frame=frameBefore;
        record.camera={constants.cameraPositionTime.x,constants.cameraPositionTime.y,constants.cameraPositionTime.z,constants.cameraPositionTime.w};
        record.layerStatus=CloudVolume::status;record.historyAccepted=cloudAccepted;
        const auto* boundMetadata=saved.srv[8].Get();
        record.metadataSource=boundMetadata&&boundMetadata==CloudVolume::current[1].srv.Get()?"current_trace":
            boundMetadata&&boundMetadata==CloudVolume::history[0][1].srv.Get()?"history_output_0":
            boundMetadata&&boundMetadata==CloudVolume::history[1][1].srv.Get()?"history_output_1":"unbound_or_other";
        auto* c=g_renderer.context.Get();D3D11_BLEND_DESC blendDesc{};
        const D3D11_RENDER_TARGET_BLEND_DESC disabled{FALSE,D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_OP_ADD,
            D3D11_BLEND_ONE,D3D11_BLEND_ZERO,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};
        if(saved.blend)saved.blend->GetDesc(&blendDesc);else for(auto& target:blendDesc.RenderTarget)target=disabled;
        blendDesc.IndependentBlendEnable=TRUE;
        for(size_t i=1;i<8;++i)blendDesc.RenderTarget[i]=disabled;
        ComPtr<ID3D11BlendState> probeBlend;Check(g_renderer.device->CreateBlendState(&blendDesc,&probeBlend),"Cloud probe blend creation failed");
        const float black[4]={0,0,0,1},sentinel[4]={-1,-1,-1,-1},zero[4]={};
        c->ClearRenderTargetView(color.rtv.Get(),black);c->ClearRenderTargetView(paths.rtv.Get(),sentinel);c->ClearRenderTargetView(counters.rtv.Get(),zero);
        RestoreScope restore{saved};
        // Control draw: exact original bytecode, same inputs and original blend.
        // Copy before reusing color so this also diagnoses replay/state errors.
        ID3D11RenderTargetView* originalReplayTargets[]={color.rtv.Get()};
        c->OMSetRenderTargets(1,originalReplayTargets,nullptr);
        c->OMSetBlendState(saved.blend.Get(),saved.factors,saved.mask);
        c->PSSetShader(saved.ps.Get(),nullptr,0);c->DrawIndexed(6,0,0);
        c->CopyResource(originalReplayStaging.Get(),color.texture.Get());
        c->ClearRenderTargetView(color.rtv.Get(),black);
        ID3D11RenderTargetView* targets[]={color.rtv.Get(),paths.rtv.Get(),counters.rtv.Get()};
        c->OMSetRenderTargets(3,targets,nullptr);c->OMSetBlendState(probeBlend.Get(),saved.factors,saved.mask);
        c->PSSetShader(shaders[shaderIndex].Get(),nullptr,0);c->DrawIndexed(6,0,0);restore.Restore();
        PipelineSnapshot after;record.bindingsUnchanged=saved.Same(after);
        record.cpuHistoryUnchanged=frameBefore==g_renderer.cloudTemporalFrameIndex&&cloudIndex==CloudVolume::readIndex&&cloudCuts==CloudVolume::cuts&&
            cloudValid==CloudVolume::valid&&cloudAccepted==CloudVolume::accepted&&std::memcmp(&jitter,&CloudVolume::historyJitter,sizeof(jitter))==0&&sampling==CloudVolume::samplingConstants;
        c->CopyResource(originalStaging.Get(),g_renderer.atmosphereTexture.Get());c->CopyResource(color.staging.Get(),color.texture.Get());
        c->CopyResource(paths.staging.Get(),paths.texture.Get());c->CopyResource(counters.staging.Get(),counters.texture.Get());
        {
            Mapped original(originalStaging.Get()),replay(originalReplayStaging.Get()),copy(color.staging.Get()),path(paths.staging.Get()),count(counters.staging.Get());
            const UINT pixelBytes=PixelBytes(targetDesc.Format);
            for(UINT y=0;y<record.height;++y)for(UINT x=0;x<record.width;++x){
                ++record.pixels;
                const auto* originalPixel=original.Row(y)+size_t(x)*pixelBytes;
                const auto* copyPixel=copy.Row(y)+size_t(x)*pixelBytes;
                const auto* replayPixel=replay.Row(y)+size_t(x)*pixelBytes;
                const bool colorMismatch=std::memcmp(originalPixel,copyPixel,pixelBytes)!=0;
                record.colorMismatch+=colorMismatch;
                record.originalReplayMismatch+=std::memcmp(originalPixel,replayPixel,pixelBytes)!=0;
                if(colorMismatch&&targetDesc.Format==DXGI_FORMAT_R16G16B16A16_FLOAT){
                    const auto* a=reinterpret_cast<const uint16_t*>(originalPixel);
                    const auto* b=reinterpret_cast<const uint16_t*>(copyPixel);
                    const auto* r=reinterpret_cast<const uint16_t*>(replayPixel);
                    for(size_t channel=0;channel<4;++channel){
                        record.mismatchChannels[channel]+=a[channel]!=b[channel];
                        const uint64_t delta=a[channel]>b[channel]?a[channel]-b[channel]:b[channel]-a[channel];
                        record.maximumHalfCodeDelta[channel]=std::max(record.maximumHalfCodeDelta[channel],delta);
                    }
                    if(record.mismatchExamples.size()<8){
                        std::array<uint32_t,14> example{x,y};
                        for(size_t channel=0;channel<4;++channel){example[2+channel]=a[channel];example[6+channel]=b[channel];example[10+channel]=r[channel];}
                        record.mismatchExamples.push_back(example);
                    }
                }
                const auto* p=reinterpret_cast<const float*>(path.Row(y))+size_t(x)*4;
                const auto* raw=reinterpret_cast<const uint32_t*>(count.Row(y))+size_t(x)*4;
                if(!std::isfinite(p[0])||p[0]<1||p[0]>8191||std::floor(p[0])!=p[0]||!std::isfinite(p[1])||!std::isfinite(p[2])||!std::isfinite(p[3])){++record.invalid;continue;}
                const auto code=uint32_t(p[0]),reason=code&255u;
                if(reason>=record.reasons.size()){++record.invalid;continue;}
                ++record.reasons[reason];record.colorMismatchReasons[reason]+=colorMismatch;record.cutBeamOverlap+=((code>>8)&3u)==3u;
                record.otherCallsPixels+=(code&1024u)!=0;record.legacy|=(code&2048u)!=0;record.overflowPixels+=(code&4096u)!=0;
                const std::array<uint32_t,4> view{raw[0]&65535u,raw[0]>>16,raw[1]&65535u,raw[1]>>16};
                const std::array<uint32_t,4> sun{raw[2]&65535u,raw[2]>>16,raw[3]&65535u,raw[3]>>16};
                for(const auto& values:{view,sun})if(values[2]>values[1]||values[3]>values[1]||values[1]>values[0])++record.invalid;
                for(size_t i=0;i<4;++i){record.view[i]+=view[i];record.sun[i]+=sun[i];}
                if(reason==10&&(view[0]||sun[0]))++record.invalid;
                record.positiveOpacity+=p[1]>.0001f;record.opaqueOpacity+=p[1]>.9f;record.opacitySum+=p[1];record.weightedDistanceSum+=p[2];
                if(y==0&&x<6)record.cameraProbe[x]=p[3];
            }
        }
        if(layerReady&&CloudVolume::current[1].texture){
            D3D11_TEXTURE2D_DESC desc{};CloudVolume::current[1].texture->GetDesc(&desc);
            if(desc.Format!=DXGI_FORMAT_R32G32B32A32_FLOAT||desc.SampleDesc.Count!=1)throw std::runtime_error("Cloud fresh metadata format mismatch");
            if(!freshStaging||desc.Width!=freshDesc.Width||desc.Height!=freshDesc.Height){freshStaging=MakeStaging(desc);freshDesc=desc;}
            c->CopyResource(freshStaging.Get(),CloudVolume::current[1].texture.Get());Mapped fresh(freshStaging.Get());record.freshMetadataAvailable=true;
            for(UINT y=0;y<desc.Height;++y)for(UINT x=0;x<desc.Width;++x){
                const auto* p=reinterpret_cast<const float*>(fresh.Row(y))+size_t(x)*4;++record.freshPixels;
                if(!std::isfinite(p[0])||!std::isfinite(p[3])||p[3]<0){++record.freshInvalid;continue;}
                ++record.freshValid;record.freshPositive+=p[0]>.0001f;record.freshOpaque+=p[0]>.9f;record.freshOpacitySum+=p[0];
            }
        }
        records.push_back(std::move(record));
    }catch(const std::exception& error){failure=error.what();}
}
inline bool Healthy(){
    if(!failure.empty()||records.size()!=maximumCaptures)return false;
    for(const auto& r:records){uint64_t reasons=0;for(auto n:r.reasons)reasons+=n;
        if(r.colorMismatch||r.originalReplayMismatch||r.invalid||r.otherCallsPixels||r.overflowPixels||!r.bindingsUnchanged||!r.cpuHistoryUnchanged||reasons!=r.pixels||r.pixels!=uint64_t(r.width)*r.height)return false;
    }
    return true;
}
template<class T,size_t N>inline void Array(std::ostream& out,const std::array<T,N>& values){out<<'[';for(size_t i=0;i<N;++i){if(i)out<<',';out<<values[i];}out<<']';}
inline void Write(std::ostream& out){
    out<<"{\"enabled\":"<<(PiratePerformanceSuite::CloudPathProbeRequested()?"true":"false")<<",\"scope\":\"composite_native_unified_calls_only\",\"failure\":"<<std::quoted(failure)<<",\"captures\":[";
    for(size_t n=0;n<records.size();++n){if(n)out<<',';const auto& r=records[n];
        out<<"{\"width\":"<<r.width<<",\"height\":"<<r.height<<",\"mode\":"<<r.mode<<",\"format\":"<<r.format<<",\"divisor\":"<<r.divisor<<",\"frame\":"<<r.frame
           <<",\"pixels\":"<<r.pixels<<",\"color_mismatch_pixels\":"<<r.colorMismatch<<",\"invalid\":"<<r.invalid<<",\"other_call_pixels\":"<<r.otherCallsPixels<<",\"overflow_pixels\":"<<r.overflowPixels
           <<",\"bindings_unchanged\":"<<(r.bindingsUnchanged?"true":"false")<<",\"cpu_history_unchanged\":"<<(r.cpuHistoryUnchanged?"true":"false")
           <<",\"legacy\":"<<(r.legacy?"true":"false")<<",\"unified_counters_applicable\":"<<(r.legacy?"false":"true")<<",\"history_accepted\":"<<(r.historyAccepted?"true":"false")
           <<",\"layer_status\":"<<std::quoted(r.layerStatus)<<",\"bound_metadata_source\":"<<std::quoted(r.metadataSource)<<",\"reason_counts\":";Array(out,r.reasons);
        out<<",\"original_replay_mismatch_pixels\":"<<r.originalReplayMismatch<<",\"color_mismatch_reason_counts\":";Array(out,r.colorMismatchReasons);
        out<<",\"half_mismatch_channels\":";Array(out,r.mismatchChannels);out<<",\"maximum_half_code_delta\":";Array(out,r.maximumHalfCodeDelta);
        out<<",\"half_mismatch_examples_xy_original_probe_replay\":[";for(size_t i=0;i<r.mismatchExamples.size();++i){if(i)out<<',';Array(out,r.mismatchExamples[i]);}out<<']';
        out<<",\"view_call_detail_bodyzero_finalzero\":";Array(out,r.view);out<<",\"sun_call_detail_bodyzero_finalzero\":";Array(out,r.sun);
        out<<",\"positive_opacity_pixels\":"<<r.positiveOpacity<<",\"opaque_opacity_pixels\":"<<r.opaqueOpacity<<",\"opacity_sum\":"<<r.opacitySum<<",\"opacity_weighted_ray_distance_sum\":"<<r.weightedDistanceSum<<",\"cut_beam_overlap\":"<<r.cutBeamOverlap;
        out<<",\"camera_xyzt\":";Array(out,r.camera);out<<",\"camera_raw_cut_density_h_bounds_residual\":";Array(out,r.cameraProbe);
        out<<",\"fresh_metadata_available\":"<<(r.freshMetadataAvailable?"true":"false")<<",\"fresh_pixels\":"<<r.freshPixels<<",\"fresh_invalid\":"<<r.freshInvalid<<",\"fresh_valid\":"<<r.freshValid<<",\"fresh_positive\":"<<r.freshPositive<<",\"fresh_opaque\":"<<r.freshOpaque<<",\"fresh_opacity_sum\":"<<r.freshOpacitySum<<'}';
    }
    out<<"]}";
}
}
