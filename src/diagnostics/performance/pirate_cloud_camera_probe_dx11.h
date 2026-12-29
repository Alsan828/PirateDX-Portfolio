#pragma once
// Draft: included inside CloudPathProbe after its readback/pipeline helpers.
namespace Camera {
inline ComPtr<ID3D11PixelShader> shader;
struct Record {
    uint64_t frame=0,colorBytes=0;
    double routeSeconds=0;
    UINT mode=0,width=0,height=0,format=0;
    std::array<float,4> camera{},density{},support{};
    bool inputsVerified=false,bindingsUnchanged=false,historyUnchanged=false,colorUnchanged=false;
    std::string beforeFile,afterFile,beforeHash,afterHash,pointFile,pointHash;
};
inline std::vector<Record> records;
inline std::string failure;
inline constexpr std::array<double,6> sampleSeconds{6,10,14,18,34,60};
inline std::filesystem::path directory;
inline void VerifyBuffer(ID3D11Buffer* input,const void* expected,size_t bytes)
{
    if(!input)throw std::runtime_error("Camera probe constant buffer absent");
    D3D11_BUFFER_DESC desc{};input->GetDesc(&desc);
    if(desc.ByteWidth!=bytes)throw std::runtime_error("Camera probe constant size mismatch");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    ComPtr<ID3D11Buffer> staging;
    Check(g_renderer.device->CreateBuffer(&desc,nullptr,&staging),"Camera constant staging failed");
    auto* c=g_renderer.context.Get();c->CopyResource(staging.Get(),input);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Check(c->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),"Camera constant map failed");
    const bool same=std::memcmp(mapped.pData,expected,bytes)==0;c->Unmap(staging.Get(),0);
    if(!same)throw std::runtime_error("Camera actual GPU constant bytes differ from submitted CPU constants");
}
inline std::vector<uint8_t> ReadTexture(ID3D11Texture2D* texture,const D3D11_TEXTURE2D_DESC& desc)
{
    auto staging=MakeStaging(desc);g_renderer.context->CopyResource(staging.Get(),texture);
    const size_t rowBytes=size_t(desc.Width)*PixelBytes(desc.Format);
    std::vector<uint8_t> bytes(rowBytes*desc.Height);
    Mapped mapped(staging.Get());if(mapped.data.RowPitch<rowBytes)throw std::runtime_error("Camera raw row pitch mismatch");
    for(UINT y=0;y<desc.Height;++y)std::memcpy(bytes.data()+size_t(y)*rowBytes,mapped.Row(y),rowBytes);
    return bytes;
}
inline std::string Save(const std::string& file,const uint8_t* data,size_t bytes)
{
    const auto path=directory/file;
    if(std::filesystem::exists(path))throw std::runtime_error("Preserve previous camera probe output");
    std::ofstream stream(path,std::ios::binary);stream.write(reinterpret_cast<const char*>(data),std::streamsize(bytes));
    stream.close();if(!stream)throw std::runtime_error("Camera probe raw write incomplete");
    return PerformanceLog::ExeSha256(path);
}
struct Restore {
    const PipelineSnapshot& saved;bool active=true;
    void Now()noexcept{saved.Restore();g_renderer.context->RSSetViewports(saved.viewportCount,saved.viewport.data());active=false;}
    ~Restore(){if(active)Now();}
};
inline void Capture(const PostProcessConstantBuffer& constants,UINT mode,bool layerReady)
{
    if(!PiratePerformanceSuite::CloudCameraProbeCapturing()||!failure.empty()||records.size()>=6)return;
    const double routeSeconds=PiratePerformanceSuite::CloudCameraProbeSeconds();
    if(routeSeconds<sampleSeconds[records.size()])return;
    if(routeSeconds>sampleSeconds[records.size()]+2){failure="Camera point scheduled sample missed";return;}
    try{
        if(!shader||!layerReady||(mode!=2&&mode!=3)||!PerformanceLog::capture||CloudMaterial::lastUploaded.variant.x!=0.0f)
            throw std::runtime_error("Camera density probe requires original unified cloud pipeline");
        if(records.empty()){
            directory=PerformanceLog::capture->root/"cloud_camera_v1";
            if(!std::filesystem::create_directory(directory))throw std::runtime_error("Camera probe directory exists");
        }
        PipelineSnapshot saved;auto* c=g_renderer.context.Get();
        if(saved.cb[0].Get()!=g_renderer.postProcessConstants.Get()||saved.cb[2].Get()!=CloudMaterial::buffer.Get()||
            saved.cb[3].Get()!=PirateAtmosphereCutDx11::buffer.Get()||
            saved.srv[4].Get()!=g_renderer.weatherFieldSrv.Get()||!saved.srv[4]||
            saved.srv[14].Get()!=CloudVolume::planeNoise.Get()||!saved.srv[14]||
            saved.srv[15].Get()!=CloudVolume::heightNoise.Get()||!saved.srv[15]||
            saved.sampler[2].Get()!=g_renderer.weatherFieldSampler.Get()||!saved.sampler[2]||
            saved.sampler[3].Get()!=CloudVolume::sampler.Get()||!saved.sampler[3])
            throw std::runtime_error("Camera density original input bindings mismatch");
        VerifyBuffer(saved.cb[0].Get(),&constants,sizeof(constants));
        VerifyBuffer(saved.cb[2].Get(),&CloudMaterial::lastUploaded,sizeof(CloudMaterial::lastUploaded));
        if(!PirateAtmosphereCutDx11::uploadedValid)throw std::runtime_error("Camera cut constants absent");
        VerifyBuffer(saved.cb[3].Get(),&PirateAtmosphereCutDx11::uploaded,sizeof(PirateAtmosphereCutDx11::uploaded));
        ComPtr<ID3D11RasterizerState> raster;c->RSGetState(&raster);
        if(raster){D3D11_RASTERIZER_DESC state{};raster->GetDesc(&state);if(state.ScissorEnable)throw std::runtime_error("Camera probe rejects scissor pipeline");}
        ComPtr<ID3D11Resource> originalTarget;if(saved.rt[0])saved.rt[0]->GetResource(&originalTarget);
        if(originalTarget.Get()!=g_renderer.atmosphereTexture.Get())throw std::runtime_error("Camera probe original target mismatch");
        for(size_t i=1;i<saved.rt.size();++i)if(saved.rt[i])throw std::runtime_error("Camera probe requires original single target");
        D3D11_TEXTURE2D_DESC originalDesc{};g_renderer.atmosphereTexture->GetDesc(&originalDesc);
        if(originalDesc.SampleDesc.Count!=1||originalDesc.MipLevels!=1||originalDesc.ArraySize!=1)
            throw std::runtime_error("Camera probe original target descriptor unsupported");
        const auto before=ReadTexture(g_renderer.atmosphereTexture.Get(),originalDesc);
        const auto frame=g_renderer.cloudTemporalFrameIndex,index=uint64_t(CloudVolume::readIndex),cuts=uint64_t(CloudVolume::cuts);
        const bool valid=CloudVolume::valid,accepted=CloudVolume::accepted;
        const auto jitter=CloudVolume::historyJitter;const auto sampling=CloudVolume::samplingConstants;
        D3D11_TEXTURE2D_DESC desc{};desc.Width=desc.Height=desc.MipLevels=desc.ArraySize=1;desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
        auto density=MakeTarget(desc),support=MakeTarget(desc);
        const float sentinel[4]={-123456,-123456,-123456,-123456};
        c->ClearRenderTargetView(density.rtv.Get(),sentinel);c->ClearRenderTargetView(support.rtv.Get(),sentinel);
        Restore restore{saved};ID3D11RenderTargetView* targets[]={density.rtv.Get(),support.rtv.Get()};
        c->OMSetRenderTargets(2,targets,nullptr);c->OMSetBlendState(nullptr,nullptr,0xffffffffu);
        const D3D11_VIEWPORT viewport{0,0,1,1,0,1};c->RSSetViewports(1,&viewport);
        c->PSSetShader(shader.Get(),nullptr,0);c->DrawIndexed(6,0,0);restore.Now();
        const auto densityBytes=ReadTexture(density.texture.Get(),desc),supportBytes=ReadTexture(support.texture.Get(),desc);
        const auto after=ReadTexture(g_renderer.atmosphereTexture.Get(),originalDesc);
        Record r;r.frame=frame;r.routeSeconds=routeSeconds;r.mode=mode;r.width=originalDesc.Width;r.height=originalDesc.Height;r.format=UINT(originalDesc.Format);
        r.camera={constants.cameraPositionTime.x,constants.cameraPositionTime.y,constants.cameraPositionTime.z,constants.cameraPositionTime.w};
        std::memcpy(r.density.data(),densityBytes.data(),16);std::memcpy(r.support.data(),supportBytes.data(),16);
        for(const auto& values:{r.camera,r.density,r.support})for(float value:values)if(!std::isfinite(value))throw std::runtime_error("Camera probe returned nonfinite output");
        if(r.density[0]<0||r.density[1]<0||r.density[3]<0||r.density[3]>1||r.support[1]<=r.support[0]||r.support[2]!=0||r.support[3]!=1)
            throw std::runtime_error("Camera density output range/entry mismatch");
        r.inputsVerified=true;r.bindingsUnchanged=saved.Same(PipelineSnapshot{});r.colorUnchanged=before==after;r.colorBytes=before.size();
        r.historyUnchanged=frame==g_renderer.cloudTemporalFrameIndex&&index==uint64_t(CloudVolume::readIndex)&&cuts==uint64_t(CloudVolume::cuts)&&
            valid==CloudVolume::valid&&accepted==CloudVolume::accepted&&std::memcmp(&jitter,&CloudVolume::historyJitter,sizeof(jitter))==0&&sampling==CloudVolume::samplingConstants;
        const auto stem=std::to_string(records.size())+"_"+std::to_string(frame);
        r.beforeFile=stem+"_before.raw";r.afterFile=stem+"_after.raw";r.pointFile=stem+"_point.rgba32f";
        r.beforeHash=Save(r.beforeFile,before.data(),before.size());r.afterHash=Save(r.afterFile,after.data(),after.size());
        std::array<float,8> point{};std::memcpy(point.data(),r.density.data(),16);std::memcpy(point.data()+4,r.support.data(),16);
        r.pointHash=Save(r.pointFile,reinterpret_cast<const uint8_t*>(point.data()),sizeof(point));
        records.push_back(std::move(r));
    }catch(const std::exception& error){failure=error.what();}
}
inline bool Healthy(){
    if(!failure.empty()||records.size()!=6)return false;
    for(const auto& r:records)if(!r.inputsVerified||!r.bindingsUnchanged||!r.historyUnchanged||!r.colorUnchanged||r.beforeHash!=r.afterHash)return false;
    return true;
}
inline void Write(std::ostream& out)
{
    out<<"{\"enabled\":"<<(PiratePerformanceSuite::CloudCameraProbeRequested()?"true":"false")
       <<",\"scope\":\"camera_point_density_lod0_private_draw_not_native_path_counts\",\"failure\":"<<std::quoted(failure)
       <<",\"footprint\":0,\"lod\":[0,0],\"captures\":[";
    for(size_t i=0;i<records.size();++i){if(i)out<<',';const auto& r=records[i];
        out<<"{\"frame\":"<<r.frame<<",\"route_seconds\":"<<r.routeSeconds<<",\"mode\":"<<r.mode<<",\"width\":"<<r.width<<",\"height\":"<<r.height<<",\"dxgi_format\":"<<r.format
           <<",\"inputs_verified\":"<<(r.inputsVerified?"true":"false")<<",\"bindings_unchanged\":"<<(r.bindingsUnchanged?"true":"false")
           <<",\"history_unchanged\":"<<(r.historyUnchanged?"true":"false")<<",\"color_unchanged\":"<<(r.colorUnchanged?"true":"false")
           <<",\"color_bytes\":"<<r.colorBytes<<",\"camera_xyzt\":[";
        for(size_t k=0;k<4;++k){if(k)out<<',';out<<r.camera[k];}
        out<<"],\"point_values\":[";
        for(size_t k=0;k<8;++k){if(k)out<<',';out<<(k<4?r.density[k]:r.support[k-4]);}
        out<<"],\"before_file\":"<<std::quoted(r.beforeFile)<<",\"before_sha256\":"<<std::quoted(r.beforeHash)
           <<",\"after_file\":"<<std::quoted(r.afterFile)<<",\"after_sha256\":"<<std::quoted(r.afterHash)
           <<",\"point_file\":"<<std::quoted(r.pointFile)<<",\"point_sha256\":"<<std::quoted(r.pointHash)<<'}';
    }
    out<<"]}";
}
}
