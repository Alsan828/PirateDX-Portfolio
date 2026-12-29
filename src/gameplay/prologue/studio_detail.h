#pragma once
// An extra pair of samples along each axis for the nearest actors, limited
// to the main opaque pass. Ships, clouds, water, shadows and reflections stay
// at their own resolutions. The pose and skin are still evaluated just once.
namespace PiratePrologue::PortraitDetail {
struct Attachments {
    UINT width=0,height=0;
    ComPtr<ID3D11Texture2D> colour,mask,z,prior;
    ComPtr<ID3D11RenderTargetView> colourView,maskView;
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11ShaderResourceView> cInput,mInput,zInput,pInput;
};
struct Layer {
    ID3D11Device* owner=nullptr;
    bool failed=false;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> screen;
    Attachments rt;
};
inline Layer layer;
inline int Mode(){
    static const int choice=[](){
        wchar_t value[8]{};
        if(GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",nullptr,0)
            && GetEnvironmentVariableW(L"PIRATEDX_STUDIO_DETAIL",value,8)==1 &&
            value[0]>=L'0' && value[0]<=L'2')return int(value[0]-L'0');
        return 1;
    }();
    return choice;
}
inline bool Eligible(){
    if(!Active()||!Mode())return false;
    const int stage=Stage();
    return Mode()==2||stage==1||stage==5;
}
inline void Check(HRESULT result,const char* tag){
    if(FAILED(result))throw std::runtime_error(tag);
}
inline std::vector<unsigned char> Binary(const char* file){
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    const auto size=f.tellg();
    if(!f || size<std::streampos(64)||size>std::streampos(524288))throw std::runtime_error(file);
    f.seekg(0);
    std::vector<unsigned char> bytes(static_cast<size_t>(size));
    if(!f.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())))throw std::runtime_error(file);
    return bytes;
}
inline void Pipeline(ID3D11Device* device){
    const auto v=Binary("Gullhook/SheetVS.cso");
    const auto p=Binary("Gullhook/SheetPS.cso");
    Check(device->CreateVertexShader(v.data(),v.size(),nullptr,&layer.vs),"Sheet VS");
    Check(device->CreatePixelShader(p.data(),p.size(),nullptr,&layer.ps),"Sheet PS");
    D3D11_BLEND_DESC blend{};
    blend.IndependentBlendEnable=TRUE;
    for(auto& t:blend.RenderTarget){
        t.SrcBlend=D3D11_BLEND_SRC_ALPHA;t.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;t.BlendOp=D3D11_BLEND_OP_ADD;
        t.SrcBlendAlpha=D3D11_BLEND_ONE;t.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;t.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        t.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    }
    blend.RenderTarget[0].BlendEnable=TRUE;
    Check(device->CreateBlendState(&blend,&layer.blend),"Sheet composite");
    D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;
    Check(device->CreateRasterizerState(&r,&layer.screen),"Sheet RS");
}
inline void Allocate(ID3D11Device* device,D3D11_TEXTURE2D_DESC d){
    layer.rt=Attachments{};
    auto& a=layer.rt;
    a.width=d.Width;a.height=d.Height;
    D3D11_SHADER_RESOURCE_VIEW_DESC depthInput{};
    depthInput.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;depthInput.Format=DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    depthInput.Texture2D.MipLevels=1;
    d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    Check(device->CreateTexture2D(&d,nullptr,&a.prior),"Sheet opaque depth");
    Check(device->CreateShaderResourceView(a.prior.Get(),&depthInput,&a.pInput),"Sheet opaque view");
    d.Width*=2;d.Height*=2;d.BindFlags|=D3D11_BIND_DEPTH_STENCIL;
    Check(device->CreateTexture2D(&d,nullptr,&a.z),"Sheet depth");
    Check(device->CreateShaderResourceView(a.z.Get(),&depthInput,&a.zInput),"Sheet depth input");
    D3D11_DEPTH_STENCIL_VIEW_DESC zview{};zview.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
    zview.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
    Check(device->CreateDepthStencilView(a.z.Get(),&zview,&a.depth),"Sheet DSV");
    // The portrait shader is LDR, including its silhouette. The underlying game target remains linear HDR.
    d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
    auto target=[&](auto& tex,auto& rtv,auto& srv){
        Check(device->CreateTexture2D(&d,nullptr,&tex),"Sheet colour");
        Check(device->CreateRenderTargetView(tex.Get(),nullptr,&rtv),"Sheet RTV");
        Check(device->CreateShaderResourceView(tex.Get(),nullptr,&srv),"Sheet SRV");
    };
    target(a.colour,a.colourView,a.cInput);
    target(a.mask,a.maskView,a.mInput);
    if(Review()){
        char msg[104]{};
        std::snprintf(msg,sizeof msg,"detail=%ux%u mode=%d",d.Width,d.Height,Mode());
        WriteRuntimeDiagnostic("studio_sheet",msg);
    }
}
inline bool Ready(){
    auto* device=g_renderer.device.Get();
    if(layer.owner!=device){layer=Layer{};layer.owner=device;}
    if(layer.failed||!device||!g_renderer.depthTexture)return false;
    D3D11_TEXTURE2D_DESC d{};
    g_renderer.depthTexture->GetDesc(&d);
    if(d.Width*d.Height>2560u*1080u || d.Width>3200 || d.Height>1700 ||
        d.SampleDesc.Count!=1||d.Format!=DXGI_FORMAT_R24G8_TYPELESS || d.MipLevels!=1 || d.ArraySize!=1)return false;
    try{
        if(!layer.ps)Pipeline(device);
        if(d.Width!=layer.rt.width||d.Height!=layer.rt.height)Allocate(device,d);
        return true;
    }catch(const std::exception& e){
        layer=Layer{};layer.owner=device;layer.failed=true;
        WriteRuntimeDiagnostic("studio_sheet_fallback",e.what());
        return false;
    }
}
// Restore all changed bindings after resolving. The queue has already been culled.
inline void Resolve(){
    auto& a=layer.rt;
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11DepthStencilState> depth;
    D3D11_PRIMITIVE_TOPOLOGY topology{};
    UINT sampleMask=0,stencil=0;
    float factor[4]{};
    c->VSGetShader(&vs,nullptr,nullptr);c->PSGetShader(&ps,nullptr,nullptr);
    c->IAGetInputLayout(&layout);c->IAGetPrimitiveTopology(&topology);
    c->RSGetState(&raster);
    c->OMGetBlendState(&blend,factor,&sampleMask);
    c->OMGetDepthStencilState(&depth,&stencil);
    ID3D11ShaderResourceView* saved[4]{};
    c->PSGetShaderResources(0,4,saved);
    ID3D11ShaderResourceView* inputs[]={a.cInput.Get(),a.mInput.Get(),a.zInput.Get(),a.pInput.Get()};
    c->PSSetShaderResources(0,4,inputs);
    c->IASetInputLayout(nullptr);c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(layer.vs.Get(),nullptr,0);c->PSSetShader(layer.ps.Get(),nullptr,0);
    c->RSSetState(layer.screen.Get());
    c->OMSetBlendState(layer.blend.Get(),nullptr,0xffffffff);
    c->OMSetDepthStencilState(g_renderer.depthState.Get(),0);
    c->Draw(3,0);
    c->OMSetDepthStencilState(depth.Get(),stencil);
    c->OMSetBlendState(blend.Get(),factor,sampleMask);
    c->RSSetState(raster.Get());
    c->IASetInputLayout(layout.Get());c->IASetPrimitiveTopology(topology);
    c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
    c->PSSetShaderResources(0,4,saved);
    for(auto* resource:saved)if(resource)resource->Release();
}
inline bool Draw(const std::vector<const Object*>& queue,const XMMATRIX& view,const XMMATRIX& projection){
    if(!Ready())return false;
    auto* c=g_renderer.context.Get();
    auto& a=layer.rt;
    UINT nv=1;D3D11_VIEWPORT vp{};
    c->RSGetViewports(&nv,&vp);
    if(nv!=1||vp.TopLeftX!=0.f||vp.TopLeftY!=0.f||vp.Width!=float(a.width)||vp.Height!=float(a.height))return false;
    const float clear[4]{};
    c->ClearRenderTargetView(a.colourView.Get(),clear);
    c->ClearRenderTargetView(a.maskView.Get(),clear);
    c->ClearDepthStencilView(a.depth.Get(),D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1.f,0);
    ID3D11RenderTargetView* large[]={a.colourView.Get(),a.maskView.Get()};
    c->OMSetRenderTargets(2,large,a.depth.Get());
    auto full=vp;full.Width*=2;full.Height*=2;
    c->RSSetViewports(1,&full);
    c->CopyResource(a.prior.Get(),g_renderer.depthTexture.Get());
    for(const auto* item:queue)DrawObject(*item,view,projection);
    c->RSSetViewports(1,&vp);
    ID3D11RenderTargetView* mainTargets[]={g_renderer.lowResRtv.Get(),g_renderer.stylizedNormalMaskRtv.Get()};
    c->OMSetRenderTargets(2,mainTargets,g_renderer.depthView.Get());
    Resolve();
    if(Review()){
        static int last=-1;
        if(last!=Stage()){
            last=Stage();
            char msg[128]{};
            std::snprintf(msg,sizeof msg,"stage=%d groups=%zu field=%ux%u",last,queue.size(),a.width,a.height);
            WriteRuntimeDiagnostic("studio_detail",msg);
        }
    }
    return true;
}
inline void Prime(){
    if(!Active()){
        if(layer.owner)layer=Layer{};
        return;
    }
    // Load the pipeline during the hidden opening so that shader
    // initialization and allocation do not interrupt the first spoken line.
    if(Mode()&&Stage()==0&&(!layer.ps||layer.owner!=g_renderer.device.Get()))
        Ready();
}
} // namespace PiratePrologue::PortraitDetail

