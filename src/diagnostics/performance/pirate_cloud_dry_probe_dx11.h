#pragma once
// Included inside CloudPathProbe; diagnostic private draws never advance cloud history.
namespace Dry {
inline ComPtr<ID3D11PixelShader> shader;
struct Record {
    uint64_t frame=0,bytes=0,pixels=0,replayMismatch=0,candidateMismatch=0;
    double seconds=0;
    UINT width=0,height=0,format=0;
    std::array<float,4> camera{};
    bool inputs=false,bindings=false,history=false,production=false;
    std::array<std::string,4> files{},hashes{};
};
inline std::vector<Record> records;
inline std::string failure;
inline std::filesystem::path directory;
inline std::string Save(const std::string& name,const std::vector<uint8_t>& bytes){
    const auto path=directory/name;
    if(std::filesystem::exists(path))throw std::runtime_error("Preserve prior dry probe raw output");
    std::ofstream stream(path,std::ios::binary);stream.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    stream.close();if(!stream)throw std::runtime_error("Dry probe raw write incomplete");
    return PerformanceLog::ExeSha256(path);
}
inline uint64_t Difference(const std::vector<uint8_t>& a,const std::vector<uint8_t>& b,UINT stride){
    if(a.size()!=b.size()||a.size()%stride)throw std::runtime_error("Dry comparison descriptor mismatch");
    uint64_t count=0;for(size_t i=0;i<a.size();i+=stride)count+=std::memcmp(a.data()+i,b.data()+i,stride)!=0;return count;
}
inline void Capture(const PostProcessConstantBuffer& constants,UINT mode,bool layerReady){
    if(!PiratePerformanceSuite::CloudDryCheckCapturing()||!failure.empty()||records.size()>=6)return;
    const auto times=PiratePerformanceSuite::CloudDryHighRoute()?std::array<double,6>{6,10,14,18,34,60}:std::array<double,6>{20,30,40,50,60,70};
    const double seconds=PiratePerformanceSuite::CloudCameraProbeSeconds();
    if(seconds<times[records.size()])return;
    if(seconds>times[records.size()]+2){failure="Dry point scheduled sample missed";return;}
    try{
        if(!shader||!layerReady||mode!=3||!PerformanceLog::capture||CloudMaterial::lastUploaded.variant.x!=0.0f)
            throw std::runtime_error("Dry probe requires original unified shared-native composition");
        if(records.empty()){
            directory=PerformanceLog::capture->root/"cloud_dry_v1";
            if(!std::filesystem::create_directory(directory))throw std::runtime_error("Dry probe directory exists");
        }
        PipelineSnapshot saved;auto* c=g_renderer.context.Get();
        D3D11_TEXTURE2D_DESC desc{};g_renderer.atmosphereTexture->GetDesc(&desc);
        if(saved.ps.Get()!=CloudVolume::sharedNativeCompositeShader.Get()||saved.rt[0].Get()!=g_renderer.atmosphereRtv.Get()||saved.depth||
            saved.viewportCount!=1||saved.viewport[0].TopLeftX!=0||saved.viewport[0].TopLeftY!=0||
            saved.viewport[0].Width!=float(desc.Width)||saved.viewport[0].Height!=float(desc.Height)||
            desc.SampleDesc.Count!=1||desc.MipLevels!=1||desc.ArraySize!=1)
            throw std::runtime_error("Dry probe original pipeline descriptor mismatch");
        for(size_t i=1;i<saved.rt.size();++i)if(saved.rt[i])throw std::runtime_error("Dry probe requires original single target");
        if(saved.blend){D3D11_BLEND_DESC blend{};saved.blend->GetDesc(&blend);
            if(blend.RenderTarget[0].BlendEnable||blend.RenderTarget[0].RenderTargetWriteMask!=D3D11_COLOR_WRITE_ENABLE_ALL)
                throw std::runtime_error("Dry private replay requires complete unblended color");}
        if(saved.cb[0].Get()!=g_renderer.postProcessConstants.Get()||saved.cb[2].Get()!=CloudMaterial::buffer.Get()||
            saved.cb[3].Get()!=PirateAtmosphereCutDx11::buffer.Get()||!PirateAtmosphereCutDx11::uploadedValid||
            saved.srv[14].Get()!=CloudVolume::planeNoise.Get()||!saved.srv[14]||
            saved.srv[15].Get()!=CloudVolume::heightNoise.Get()||!saved.srv[15])
            throw std::runtime_error("Dry actual source bindings mismatch");
        Camera::VerifyBuffer(saved.cb[0].Get(),&constants,sizeof(constants));
        Camera::VerifyBuffer(saved.cb[2].Get(),&CloudMaterial::lastUploaded,sizeof(CloudMaterial::lastUploaded));
        Camera::VerifyBuffer(saved.cb[3].Get(),&PirateAtmosphereCutDx11::uploaded,sizeof(PirateAtmosphereCutDx11::uploaded));
        const auto original=Camera::ReadTexture(g_renderer.atmosphereTexture.Get(),desc);
        const auto frame=g_renderer.cloudTemporalFrameIndex,index=uint64_t(CloudVolume::readIndex),cuts=uint64_t(CloudVolume::cuts);
        const bool valid=CloudVolume::valid,accepted=CloudVolume::accepted;
        const auto jitter=CloudVolume::historyJitter;const auto sampling=CloudVolume::samplingConstants;
        auto replay=MakeTarget(desc),candidate=MakeTarget(desc);
        const float zero[4]={0,0,0,0};c->ClearRenderTargetView(replay.rtv.Get(),zero);c->ClearRenderTargetView(candidate.rtv.Get(),zero);
        RestoreScope restore{saved};
        ID3D11RenderTargetView* target=replay.rtv.Get();c->OMSetRenderTargets(1,&target,nullptr);c->DrawIndexed(6,0,0);
        target=candidate.rtv.Get();c->OMSetRenderTargets(1,&target,nullptr);c->PSSetShader(shader.Get(),nullptr,0);c->DrawIndexed(6,0,0);
        restore.Restore();
        const auto replayBytes=Camera::ReadTexture(replay.texture.Get(),desc),candidateBytes=Camera::ReadTexture(candidate.texture.Get(),desc);
        const auto after=Camera::ReadTexture(g_renderer.atmosphereTexture.Get(),desc);
        Record r;r.frame=frame;r.seconds=seconds;r.width=desc.Width;r.height=desc.Height;r.format=UINT(desc.Format);
        r.bytes=original.size();r.pixels=uint64_t(desc.Width)*desc.Height;
        r.camera={constants.cameraPositionTime.x,constants.cameraPositionTime.y,constants.cameraPositionTime.z,constants.cameraPositionTime.w};
        for(float v:r.camera)if(!std::isfinite(v))throw std::runtime_error("Dry actual camera nonfinite");
        r.replayMismatch=Difference(original,replayBytes,PixelBytes(desc.Format));r.candidateMismatch=Difference(original,candidateBytes,PixelBytes(desc.Format));
        r.inputs=true;r.bindings=saved.Same(PipelineSnapshot{});r.production=original==after;
        r.history=frame==g_renderer.cloudTemporalFrameIndex&&index==uint64_t(CloudVolume::readIndex)&&cuts==uint64_t(CloudVolume::cuts)&&
            valid==CloudVolume::valid&&accepted==CloudVolume::accepted&&std::memcmp(&jitter,&CloudVolume::historyJitter,sizeof(jitter))==0&&sampling==CloudVolume::samplingConstants;
        const std::array<const char*,4> kinds{"original","replay","candidate","after"};
        const std::array<const std::vector<uint8_t>*,4> bytes{&original,&replayBytes,&candidateBytes,&after};
        for(size_t k=0;k<4;++k){
            r.files[k]=std::to_string(records.size())+"_"+std::to_string(frame)+"_"+kinds[k]+".raw";
            r.hashes[k]=Save(r.files[k],*bytes[k]);
        }
        records.push_back(std::move(r));
    }catch(const std::exception& error){failure=error.what();}
}
inline bool Healthy(){
    if(!failure.empty()||records.size()!=6)return false;
    for(const auto& r:records)if(!r.inputs||!r.bindings||!r.history||!r.production||r.replayMismatch||r.candidateMismatch)return false;
    return true;
}
inline void Write(std::ostream& out){
    out<<"{\"enabled\":"<<(PiratePerformanceSuite::CloudDryCheckRequested()?"true":"false")
       <<",\"scope\":\"private_same_frame_shared_native_candidate_color_not_path_counts\",\"failure\":"<<std::quoted(failure)<<",\"captures\":[";
    for(size_t i=0;i<records.size();++i){if(i)out<<',';const auto& r=records[i];
        out<<"{\"frame\":"<<r.frame<<",\"route_seconds\":"<<r.seconds<<",\"mode\":3,\"width\":"<<r.width<<",\"height\":"<<r.height
           <<",\"dxgi_format\":"<<r.format<<",\"bytes\":"<<r.bytes<<",\"pixels\":"<<r.pixels
           <<",\"replay_mismatch_pixels\":"<<r.replayMismatch<<",\"candidate_mismatch_pixels\":"<<r.candidateMismatch
           <<",\"inputs_verified\":"<<(r.inputs?"true":"false")<<",\"bindings_unchanged\":"<<(r.bindings?"true":"false")
           <<",\"history_unchanged\":"<<(r.history?"true":"false")<<",\"production_unchanged\":"<<(r.production?"true":"false")
           <<",\"camera_xyzt\":[";for(size_t k=0;k<4;++k){if(k)out<<',';out<<r.camera[k];}
        out<<"],\"files\":[";for(size_t k=0;k<4;++k){if(k)out<<',';out<<std::quoted(r.files[k]);}
        out<<"],\"sha256\":[";for(size_t k=0;k<4;++k){if(k)out<<',';out<<std::quoted(r.hashes[k]);}out<<"]}";
    }
    out<<"]}";
}
}
