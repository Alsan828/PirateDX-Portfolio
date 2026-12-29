#pragma once
// Included in GullhookArt::Studio after the binary readers. One immutable lookup per performer.
// A view shares its SRV across instances. Draw buffers stay private until the frame has been submitted.
struct alignas(16) Constants {
    XMMATRIX bone[MaxJoints];
    float amount[MaxKeys];
    uint32_t tables[4],draw[4];
};
static_assert(sizeof(Constants)==6368 && sizeof(Vertex)==44 && sizeof(AuthoredNormalTangent)==28);
struct LensFrame {
    Frame hold;
    ComPtr<ID3D11UnorderedAccessView> stream[3];
};
struct PartPool {
    std::vector<LensFrame> instances;
    bool checked=false;
};
struct AtlasGpu {
    bool tried=false;
    ComPtr<ID3D11ShaderResourceView> data;
    uint32_t tables[4]{};
    std::vector<PartPool> pools;
    std::vector<unsigned> previous;
};
struct SkinKernel {
    bool tried=false;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> cb;
};
inline SkinKernel kernel;
inline AtlasGpu atlases[5];
inline void DropGraphics(){
    kernel=SkinKernel{};
    for(auto& a:atlases)a=AtlasGpu{};
}
inline bool CheckSkin(){
    static const bool review=GetEnvironmentVariableW(L"PIRATEDX_STUDIO_VERIFY",nullptr,0)!=0;
    return review;
}
inline bool StartKernel(){
    if(kernel.tried)return kernel.shader.Get()!=nullptr;
    kernel.tried=true;
    if(GetEnvironmentVariableW(L"PIRATEDX_STUDIO_CPU",nullptr,0)){
        WriteRuntimeDiagnostic("studio_processor","CPU requested");return false;
    }
    try{
        std::ifstream input("Gullhook/StudioSkin.cso",std::ios::binary|std::ios::ate);
        auto n=input.tellg();
        if(!input || n<std::streampos(64) || n>std::streampos(524288))throw std::runtime_error("StudioSkin.cso");
        input.seekg(0);
        std::vector<unsigned char> bin(static_cast<size_t>(n));
        Block(input,bin.data(),bin.size());
        ThrowIfFailed(device->CreateComputeShader(bin.data(),bin.size(),nullptr,&kernel.shader),"Skin CS");
        D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(Constants);d.Usage=D3D11_USAGE_DEFAULT;
        d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ThrowIfFailed(device->CreateBuffer(&d,nullptr,&kernel.cb),"Skin CB");
        WriteRuntimeDiagnostic("studio_processor","CS 5.0    4 influences    48 shapes");
        return true;
    }catch(const std::exception& e){
        kernel.shader.Reset();kernel.cb.Reset();
        WriteRuntimeDiagnostic("studio_cpu",e.what());
        return false;
    }
}
inline void PrepareAtlas(Library& m,AtlasGpu& gpu){
    if(gpu.tried)return;
    gpu.tried=true;
    gpu.pools.resize(m.ranges.size());
    if(!StartKernel())return;
    try{
        struct Interval {uint32_t first=0,n=0;};
        std::vector<Interval> active(m.points.size());
        for(auto& k:m.keys)for(auto& d:k.deltas)++active[d.index].n;
        uint32_t size=0;
        for(auto& it:active){it.first=size;size+=it.n;it.n=0;}
        std::vector<Shift> compressed(size);
        for(size_t i=0;i<m.keys.size();++i){
            for(auto& d:m.keys[i].deltas){
                auto& a=active[d.index];
                compressed[a.first+a.n++]={uint32_t(i),d.d};
            }
        }
        uint32_t offset=0;
        const auto bytes=[&](const auto& v){return uint32_t(v.size()*sizeof(v[0]));};
        gpu.tables[0]=bytes(m.order);
        gpu.tables[1]=gpu.tables[0]+bytes(m.splits);
        gpu.tables[2]=gpu.tables[1]+bytes(m.points);
        gpu.tables[3]=gpu.tables[2]+bytes(active);
        std::vector<unsigned char> records(size_t(gpu.tables[3])+bytes(compressed));
        const auto copy=[&](const auto& v){
            if(!v.empty())std::memcpy(records.data()+offset,v.data(),bytes(v));
            offset+=bytes(v);
        };
        copy(m.order);copy(m.splits);copy(m.points);copy(active);copy(compressed);
        if(offset!=records.size())throw std::runtime_error("Skin offsets");
        D3D11_BUFFER_DESC d{};d.ByteWidth=offset;d.Usage=D3D11_USAGE_IMMUTABLE;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE;d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
        D3D11_SUBRESOURCE_DATA data{};data.pSysMem=records.data();
        ComPtr<ID3D11Buffer> buf;
        ThrowIfFailed(device->CreateBuffer(&d,&data,&buf),"Skin source");
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format=DXGI_FORMAT_R32_TYPELESS;view.ViewDimension=D3D11_SRV_DIMENSION_BUFFEREX;
        view.BufferEx.NumElements=d.ByteWidth/4;view.BufferEx.Flags=D3D11_BUFFEREX_SRV_FLAG_RAW;
        ThrowIfFailed(device->CreateShaderResourceView(buf.Get(),&view,&gpu.data),"Skin SRV");
    }catch(const std::exception& e){
        gpu.data.Reset();
        WriteRuntimeDiagnostic("studio_cpu",e.what());
    }
}
inline void SkinOutput(UINT bytes,ComPtr<ID3D11Buffer>& target,ComPtr<ID3D11UnorderedAccessView>& output){
    D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.Usage=D3D11_USAGE_DEFAULT;
    d.BindFlags=D3D11_BIND_VERTEX_BUFFER|D3D11_BIND_UNORDERED_ACCESS;
    d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
    ThrowIfFailed(device->CreateBuffer(&d,nullptr,target.ReleaseAndGetAddressOf()),"Skin draw buffer");
    D3D11_UNORDERED_ACCESS_VIEW_DESC v{};
    v.Format=DXGI_FORMAT_R32_TYPELESS;v.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
    v.Buffer.NumElements=bytes/4;v.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_RAW;
    ThrowIfFailed(device->CreateUnorderedAccessView(target.Get(),&v,&output),"Skin UAV");
}
inline void AllocateFrame(const Model& model,const Range& r,bool compute,LensFrame& slot){
    auto& f=slot.hold;
    f.mesh=r.mesh;
    f.mesh.originalBufferPair.reset();f.mesh.renderMeshLease.reset();
    f.surface=std::make_shared<AuthoredMeshSurface>(*model.surface);
    f.mesh.authoredSurface=f.surface;
    f.surface->portraitDetail=r.level==0;
    if(f.surface->illustratedSubject&&!GetEnvironmentVariableW(L"PIRATEDX_NO_INK",nullptr,0)){
        f.contour=std::make_shared<AuthoredMeshSurface>(*f.surface);
        f.contour->illustratedContour=true;
    }
    auto buffer=[&](ComPtr<ID3D11Buffer>& dst,UINT index,UINT stride){
        if(compute)SkinOutput(r.count*stride,dst,slot.stream[index]);
        else dst=Stream(r.count*stride,true);
    };
    buffer(f.mesh.vertexBuffer,0,sizeof(Vertex));
    buffer(f.surface->normalTangentBuffer,1,sizeof(AuthoredNormalTangent));
    if(f.contour)buffer(f.contour->normalTangentBuffer,2,sizeof(AuthoredNormalTangent));
    // Use the same bounds on each part to avoid visibility decisions at meshlet boundaries.
    f.mesh.localBoundsCenter={0,.8f,0};
    f.mesh.localBoundsRadius=2.95f;f.mesh.localBoundsMinY=-1.85f;f.mesh.localBoundsMaxY=3.f;
}
inline LensFrame& Slot(AtlasGpu& atlas,const Library& m,const Model& model,size_t index,size_t serial){
    auto& pool=atlas.pools[index].instances;
    while(pool.size()<=serial){
        LensFrame frame;
        try{AllocateFrame(model,m.ranges[index],atlas.data.Get()!=nullptr,frame);}
        catch(const std::exception& err){
            if(!atlas.data)throw;
            WriteRuntimeDiagnostic("studio_cpu",err.what());
            frame=LensFrame{};
            AllocateFrame(model,m.ranges[index],false,frame);
        }
        pool.emplace_back(std::move(frame));
    }
    return pool[serial];
}
inline void DispatchSkin(const Range& batch,const AtlasGpu& gpu,LensFrame& out,Id id,Constants& cb){
    auto* ctx=g_renderer.context.Get();
    cb.draw[0]=batch.start;cb.draw[1]=batch.count;cb.draw[2]=uint32_t(id);cb.draw[3]=(out.hold.contour?1u:0u);
    ID3D11Buffer* clear[2]{};UINT zeros[2]{};
    ctx->IASetVertexBuffers(0,2,clear,zeros,zeros);
    ctx->UpdateSubresource(kernel.cb.Get(),0,nullptr,&cb,0,0);
    ID3D11Buffer* uniform=kernel.cb.Get();
    ID3D11ShaderResourceView* src=gpu.data.Get();
    ID3D11UnorderedAccessView* outputs[3]={out.stream[0].Get(),out.stream[1].Get(),out.stream[2].Get()};
    ctx->CSSetShader(kernel.shader.Get(),nullptr,0);
    ctx->CSSetConstantBuffers(0,1,&uniform);
    ctx->CSSetShaderResources(0,1,&src);
    ctx->CSSetUnorderedAccessViews(0,3,outputs,nullptr);
    ctx->Dispatch((batch.count+63u)/64u,1,1);
    ID3D11UnorderedAccessView* reset[3]{};
    ctx->CSSetUnorderedAccessViews(0,3,reset,nullptr);
    src=nullptr;
    ctx->CSSetShaderResources(0,1,&src);
    ctx->CSSetConstantBuffers(0,1,clear);
    ctx->CSSetShader(nullptr,nullptr,0);
}

