#pragma once
// Included inside Nightwatch, after the ordinary mesh reader. Unchanged CPU
// evaluation is retained for older packages and a single-shot numerical test.
static_assert(sizeof(Sample)==48 && sizeof(Link)==8 && sizeof(Vertex)==44 && sizeof(AuthoredNormalTangent)==28);
struct alignas(16) FlowBlock {
    XMFLOAT4 motors[SkyMotorCount*2];
    UINT count,offset,kind,home;
    XMFLOAT4 weather;
};
static_assert(sizeof(FlowBlock)==32*(SkyMotorCount+1));
struct StreamKernels {
    bool attempted=false;
    ComPtr<ID3D11ComputeShader> form,canvas;
    ComPtr<ID3D11Buffer> params;
};
inline StreamKernels streamKernels;
inline void ResetStreams(){streamKernels=StreamKernels{};}
inline bool StartStreams(){
    auto& gpu=streamKernels;
    if(gpu.attempted)return gpu.params!=nullptr;
    gpu.attempted=true;
    if(GetEnvironmentVariableW(L"PIRATEDX_STUDIO_CPU",nullptr,0))return false;
    const auto read=[&](const char* file,ComPtr<ID3D11ComputeShader>& shader){
        std::ifstream input(file,std::ios::binary|std::ios::ate);
        if(!input)return false;
        const auto n=input.tellg();
        if(n<std::streampos(64)||n>std::streampos(524288))throw std::runtime_error("Bad fleet shader");
        std::vector<unsigned char> bin(static_cast<size_t>(n));
        input.seekg(0);Read(input,bin.data(),bin.size());
        ThrowIfFailed(owner->CreateComputeShader(bin.data(),bin.size(),nullptr,&shader),"Create fleet motion");
        return true;
    };
    if(!read("Nightwatch/Spirit.cso",gpu.form)||!read("Nightwatch/Tailor.cso",gpu.canvas))return false;
    D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(FlowBlock);d.Usage=D3D11_USAGE_DEFAULT;
    d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(owner->CreateBuffer(&d,nullptr,&gpu.params),"Fleet parameters");
    WriteRuntimeDiagnostic("nightwatch_processor","CS 5.0    cloth and dual-quaternion skin");
    return true;
}
inline void BindChart(Batch& b){
    if(b.chartAttempt)return;
    b.chartAttempt=true;
    if(b.points.empty() || b.links.size()!=b.points.size() || !StartStreams())return;
    const UINT size=UINT(sizeof(Sample)*b.points.size()),bytes=size+UINT(sizeof(Link)*b.links.size());
    std::vector<unsigned char> records(bytes);
    std::memcpy(records.data(),b.points.data(),size);
    std::memcpy(records.data()+size,b.links.data(),bytes-size);
    D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.Usage=D3D11_USAGE_IMMUTABLE;
    d.BindFlags=D3D11_BIND_SHADER_RESOURCE;d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
    D3D11_SUBRESOURCE_DATA data{};data.pSysMem=records.data();
    ComPtr<ID3D11Buffer> buf;
    ThrowIfFailed(owner->CreateBuffer(&d,&data,&buf),"Create fleet source");
    D3D11_SHADER_RESOURCE_VIEW_DESC desc{};desc.Format=DXGI_FORMAT_R32_TYPELESS;
    desc.ViewDimension=D3D11_SRV_DIMENSION_BUFFEREX;desc.BufferEx.NumElements=bytes/4;
    desc.BufferEx.Flags=D3D11_BUFFEREX_SRV_FLAG_RAW;
    ThrowIfFailed(owner->CreateShaderResourceView(buf.Get(),&desc,&b.chart),"Create fleet chart");
}
inline bool MovingFrame(Batch& b,Frame& instance){
    try{
        BindChart(b);
        if(!b.chart)return false;
        const auto write=[&](UINT stride,ComPtr<ID3D11Buffer>& out,int k){
            D3D11_BUFFER_DESC d{};d.ByteWidth=UINT(stride*b.points.size());d.Usage=D3D11_USAGE_DEFAULT;
            d.BindFlags=D3D11_BIND_VERTEX_BUFFER|D3D11_BIND_UNORDERED_ACCESS;
            d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
            ComPtr<ID3D11Buffer> buf;
            ThrowIfFailed(owner->CreateBuffer(&d,nullptr,&buf),"Create fleet draw");
            D3D11_UNORDERED_ACCESS_VIEW_DESC desc{};desc.Format=DXGI_FORMAT_R32_TYPELESS;
            desc.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;desc.Buffer.NumElements=d.ByteWidth/4;
            desc.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_RAW;
            ThrowIfFailed(owner->CreateUnorderedAccessView(buf.Get(),&desc,&instance.moving[k]),"Create fleet UAV");
            out=std::move(buf);
        };
        write(sizeof(Vertex),instance.mesh.vertexBuffer,0);
        if(Skin(b.kind))write(sizeof(AuthoredNormalTangent),instance.surface->normalTangentBuffer,1);
        return true;
    }catch(const std::exception& e){
        for(auto& u:instance.moving)u.Reset();
        WriteRuntimeDiagnostic("nightwatch_cpu",e.what());
        return false;
    }
}
inline void RunStream(const Batch& b,Frame& instance,FlowBlock& block){
    auto* ctx=g_renderer.context.Get();
    block.count=UINT(b.points.size());block.offset=block.count*sizeof(Sample);
    auto& gpu=streamKernels;
    auto* params=gpu.params.Get();
    ID3D11Buffer* none[2]{};UINT zeros[2]{};
    ctx->IASetVertexBuffers(0,2,none,zeros,zeros);
    ctx->UpdateSubresource(params,0,nullptr,&block,0,0);
    auto* view=b.chart.Get();
    ID3D11UnorderedAccessView* outputs[]={instance.moving[0].Get(),instance.moving[1].Get()};
    ctx->CSSetShader(Skin(b.kind)?gpu.form.Get():gpu.canvas.Get(),nullptr,0);
    ctx->CSSetConstantBuffers(0,1,&params);
    ctx->CSSetShaderResources(0,1,&view);
    ctx->CSSetUnorderedAccessViews(0,2,outputs,nullptr);
    ctx->Dispatch((block.count+63u)/64u,1,1);
    ID3D11UnorderedAccessView* empty[2]{};
    ctx->CSSetUnorderedAccessViews(0,2,empty,nullptr);
    view=nullptr;
    ctx->CSSetShaderResources(0,1,&view);
    ctx->CSSetConstantBuffers(0,1,none);
    ctx->CSSetShader(nullptr,nullptr,0);
}
inline float ReadMotion(ID3D11Buffer* target,const void* points,UINT first,UINT count,UINT stride){
    auto* ctx=g_renderer.context.Get();
    D3D11_BUFFER_DESC d{};target->GetDesc(&d);
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=d.MiscFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Buffer> copy;
    ThrowIfFailed(owner->CreateBuffer(&d,nullptr,&copy),"Read fleet");
    ctx->CopyResource(copy.Get(),target);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(ctx->Map(copy.Get(),0,D3D11_MAP_READ,0,&mapped),"Read fleet motion");
    const auto* a=static_cast<const float*>(mapped.pData);
    const auto* r=static_cast<const float*>(points);
    float peak=0.f;
    for(UINT i=first;i<d.ByteWidth/4;i+=stride)for(UINT j=i;j<i+count;++j){
        const float v=std::abs(a[j]-r[j]);peak=std::isfinite(v)?std::max(peak,v):1.e6f;
    }
    ctx->Unmap(copy.Get(),0);
    return peak;
}
template<class Test>inline void CompareFlow(Batch& b,const Frame& instance,unsigned test,Test reference){
    static const bool verify=GetEnvironmentVariableW(L"PIRATEDX_STUDIO_VERIFY",nullptr,0)!=0;
    if(!verify || (b.checks&test))return;
    b.checks|=test;
    const bool skin=Skin(b.kind);
    std::vector<Vertex> p(b.points.size());
    std::vector<AuthoredNormalTangent> normals(skin?b.points.size():0);
    reference(p.data(),normals.data());
    const float xyz=ReadMotion(instance.mesh.vertexBuffer.Get(),p.data(),0,3,11);
    const float color=ReadMotion(instance.mesh.vertexBuffer.Get(),p.data(),3,8,11);
    const float basis=skin?ReadMotion(instance.surface->normalTangentBuffer.Get(),normals.data(),0,7,7):0;
    const bool ok=xyz<(skin?.000015f:.00022f) && color<.00002f && basis<.00004f;
    char note[240]{};
    std::snprintf(note,sizeof note,"%s test=%u n=%zu delta=%.8f color=%.8f normals=%.8f",
        instance.surface->sourceName.c_str(),test,p.size(),xyz,color,basis);
    WriteRuntimeDiagnostic(ok?"nightwatch_checked":"nightwatch_mismatch",note);
    if(!ok)throw std::runtime_error(note);
}

