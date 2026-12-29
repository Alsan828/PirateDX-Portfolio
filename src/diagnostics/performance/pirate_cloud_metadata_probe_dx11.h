#pragma once
// Included inside CloudPathProbe, after PipelineSnapshot and Mapped.
// Copies original outputs only. Never binds, draws, recompiles or advances history.
namespace Metadata {
struct Image {
    UINT width=0,height=0;
    uint64_t pixels=0,nonfinite=0,rejected=0,malformed=0,valid=0,positive=0,opaque=0;
    double opacitySum=0,momentSum=0;
    std::string file,sha256;
};
struct CaptureRecord {
    uint64_t frame=0;
    UINT mode=0,divisor=0;
    bool bindingsUnchanged=false,historyUnchanged=false,historyAccepted=false;
    std::array<float,4> camera{};
    std::string boundSource,status;
    Image current,bound;
};
inline std::vector<CaptureRecord> captures;
inline std::string failure;
inline std::chrono::steady_clock::time_point last{};
inline std::filesystem::path directory;
inline Image ReadOriginal(ID3D11Texture2D* texture,const std::string& file)
{
    if(!texture)throw std::runtime_error("Cloud original metadata absent");
    D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
    if(desc.Format!=DXGI_FORMAT_R32G32B32A32_FLOAT||desc.SampleDesc.Count!=1||
       desc.ArraySize!=1||desc.MipLevels!=1||!desc.Width||!desc.Height||
       desc.Width!=CloudVolume::width||desc.Height!=CloudVolume::height)
        throw std::runtime_error("Cloud original metadata descriptor mismatch");
    ComPtr<ID3D11Device> owner;texture->GetDevice(&owner);
    if(owner.Get()!=g_renderer.device.Get())throw std::runtime_error("Cloud metadata device mismatch");
    auto staging=MakeStaging(desc);
    g_renderer.context->CopyResource(staging.Get(),texture);
    Image result;result.width=desc.Width;result.height=desc.Height;result.file=file;
    const auto path=directory/file;
    if(std::filesystem::exists(path))throw std::runtime_error("Preserve previous cloud metadata output");
    {
        std::ofstream out(path,std::ios::binary);
        if(!out)throw std::runtime_error("Cannot write cloud metadata output");
        Mapped mapped(staging.Get());
        if(mapped.data.RowPitch<size_t(desc.Width)*16)throw std::runtime_error("Cloud metadata row pitch too short");
        for(UINT y=0;y<desc.Height;++y){
            const auto* row=mapped.Row(y);
            out.write(reinterpret_cast<const char*>(row),std::streamsize(desc.Width)*16);
            for(UINT x=0;x<desc.Width;++x){
                std::array<float,4> p{};std::memcpy(p.data(),row+size_t(x)*16,16);++result.pixels;
                if(!std::isfinite(p[0])||!std::isfinite(p[1])||!std::isfinite(p[2])||!std::isfinite(p[3])){++result.nonfinite;continue;}
                // Negative participation is an authored rejected block, not corrupt data.
                if(p[3]<0){++result.rejected;continue;}
                if(p[0]<0||p[0]>1||p[1]<0){++result.malformed;continue;}
                ++result.valid;result.positive+=p[0]>.0001f;result.opaque+=p[0]>.9f;
                result.opacitySum+=p[0];result.momentSum+=p[1];
            }
        }
        out.close();if(!out)throw std::runtime_error("Cloud metadata output incomplete");
    }
    result.sha256=PerformanceLog::ExeSha256(path);
    return result;
}
inline void Capture(const PostProcessConstantBuffer& constants,UINT mode,bool layerReady)
{
    if(!PiratePerformanceSuite::CloudMetadataProbeCapturing()||!failure.empty()||captures.size()>=6)return;
    const auto now=std::chrono::steady_clock::now();
    if(!captures.empty()&&std::chrono::duration<double>(now-last).count()<3)return;
    last=now;
    try{
        if(!layerReady||(mode!=2&&mode!=3)||!PerformanceLog::capture)
            throw std::runtime_error("No fresh original cloud trace in this frame");
        if(captures.empty()){
            directory=PerformanceLog::capture->root/"cloud_metadata_v1";
            if(!std::filesystem::create_directory(directory))throw std::runtime_error("Cloud metadata output already exists");
        }
        PipelineSnapshot saved;
        const auto frame=g_renderer.cloudTemporalFrameIndex;const auto index=CloudVolume::readIndex;
        const auto cuts=CloudVolume::cuts;const bool valid=CloudVolume::valid,accepted=CloudVolume::accepted;
        const auto jitter=CloudVolume::historyJitter;const auto sampling=CloudVolume::samplingConstants;
        const auto* bound=saved.srv[8].Get();ID3D11Texture2D* texture=nullptr;
        CaptureRecord record;record.frame=frame;record.mode=mode;record.divisor=CloudVolume::divisor;
        record.status=CloudVolume::status;record.historyAccepted=accepted;
        record.camera={constants.cameraPositionTime.x,constants.cameraPositionTime.y,constants.cameraPositionTime.z,constants.cameraPositionTime.w};
        for(float value:record.camera)if(!std::isfinite(value))throw std::runtime_error("Cloud camera constants nonfinite");
        if(bound&&bound==CloudVolume::current[1].srv.Get()){record.boundSource="current_trace";texture=CloudVolume::current[1].texture.Get();}
        for(int i=0;i<2;++i)if(bound&&bound==CloudVolume::history[i][1].srv.Get()){
            record.boundSource="history_output_"+std::to_string(i);texture=CloudVolume::history[i][1].texture.Get();}
        if(!texture)throw std::runtime_error("Composite bound metadata source unknown");
        const auto capturePrefix=std::to_string(captures.size())+"_"+std::to_string(frame);
        record.current=ReadOriginal(CloudVolume::current[1].texture.Get(),capturePrefix+"_current.rgba32f");
        record.bound=ReadOriginal(texture,capturePrefix+"_bound.rgba32f");
        record.bindingsUnchanged=saved.Same(PipelineSnapshot{});
        record.historyUnchanged=frame==g_renderer.cloudTemporalFrameIndex&&index==CloudVolume::readIndex&&cuts==CloudVolume::cuts&&
            valid==CloudVolume::valid&&accepted==CloudVolume::accepted&&std::memcmp(&jitter,&CloudVolume::historyJitter,sizeof(jitter))==0&&sampling==CloudVolume::samplingConstants;
        captures.push_back(std::move(record));
    }catch(const std::exception& error){failure=error.what();}
}
inline bool Healthy()
{
    if(!failure.empty()||captures.size()!=6)return false;
    for(const auto& r:captures){
        if(!r.bindingsUnchanged||!r.historyUnchanged)return false;
        for(const auto* p:{&r.current,&r.bound})if(p->pixels!=uint64_t(p->width)*p->height||p->nonfinite||p->malformed||
            p->valid+p->rejected!=p->pixels||!p->valid||p->sha256.size()!=64)return false;
    }
    return true;
}
inline void WriteImage(std::ostream& out,const Image& p)
{
    out<<"{\"width\":"<<p.width<<",\"height\":"<<p.height<<",\"pixels\":"<<p.pixels
       <<",\"nonfinite\":"<<p.nonfinite<<",\"rejected_blocks\":"<<p.rejected<<",\"malformed\":"<<p.malformed
       <<",\"valid\":"<<p.valid<<",\"opacity_above_0_0001\":"<<p.positive<<",\"opacity_above_0_9\":"<<p.opaque
       <<",\"opacity_sum\":"<<p.opacitySum<<",\"opacity_distance_moment_sum\":"<<p.momentSum
       <<",\"file\":"<<std::quoted(p.file)<<",\"sha256\":"<<std::quoted(p.sha256)<<'}';
}
inline void Write(std::ostream& out)
{
    out<<"{\"enabled\":"<<(PiratePerformanceSuite::CloudMetadataProbeRequested()?"true":"false")
       <<",\"scope\":\"original_current_and_bound_integrated_ray_opacity_not_camera_density\",\"failure\":"<<std::quoted(failure)<<",\"captures\":[";
    for(size_t i=0;i<captures.size();++i){if(i)out<<',';const auto& r=captures[i];
        out<<"{\"frame\":"<<r.frame<<",\"mode\":"<<r.mode<<",\"divisor\":"<<r.divisor
           <<",\"bindings_unchanged\":"<<(r.bindingsUnchanged?"true":"false")<<",\"history_unchanged\":"<<(r.historyUnchanged?"true":"false")
           <<",\"history_accepted\":"<<(r.historyAccepted?"true":"false")<<",\"status\":"<<std::quoted(r.status)
           <<",\"bound_source\":"<<std::quoted(r.boundSource)<<",\"camera_xyzt\":[";
        for(size_t k=0;k<r.camera.size();++k){if(k)out<<',';out<<r.camera[k];}
        out<<"],\"current\":";WriteImage(out,r.current);out<<",\"bound\":";WriteImage(out,r.bound);out<<'}';
    }
    out<<"]}";
}
}
