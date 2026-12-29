#pragma once
namespace TownShadowGroupVerify
{
template<class Draw> inline void Check(Draw&& drawDepth)
{
    static unsigned frames=0,checks=0;
    if(!TownHlod::shadowVerify||!g_directGameplaySession||!TownHlod::shadowClipRequested||TownHlod::shadowRequested)return;
    if(++frames%180||checks>=3)return;
    ++checks;
    auto* context=g_renderer.context.Get();D3D11_TEXTURE2D_DESC desc{};g_renderer.shadowDepthTexture->GetDesc(&desc);
    if(desc.Format!=DXGI_FORMAT_R24G8_TYPELESS||desc.SampleDesc.Count!=1)throw std::runtime_error("Unsupported shadow verification target");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    ComPtr<ID3D11Texture2D> copies[2];
    for(auto& copy:copies)ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&copy),"Shadow group verification staging failed");
    context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(copies[0].Get(),g_renderer.shadowDepthTexture.Get());
    const auto savedPerf=g_townPerf;const auto savedCounts=TownHlod::shadowCounts;const auto savedCulled=TownHlod::shadowClipCulled;
    TownHlod::shadowForceOriginal=true;drawDepth(g_renderer.shadowDepthView.Get(),false);TownHlod::shadowForceOriginal=false;
    g_townPerf=savedPerf;TownHlod::shadowCounts=savedCounts;TownHlod::shadowClipCulled=savedCulled;
    context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(copies[1].Get(),g_renderer.shadowDepthTexture.Get());
    D3D11_MAPPED_SUBRESOURCE mapped[2]{};
    for(unsigned i=0;i<2;++i)ThrowIfFailed(context->Map(copies[i].Get(),0,D3D11_MAP_READ,0,&mapped[i]),"Shadow group verification read failed");
    uint64_t mismatch=0,covered=0;
    for(UINT y=0;y<desc.Height;++y)for(UINT x=0;x<desc.Width;++x){
        uint32_t a=0,b=0;std::memcpy(&a,static_cast<const char*>(mapped[0].pData)+y*mapped[0].RowPitch+x*4,4);
        std::memcpy(&b,static_cast<const char*>(mapped[1].pData)+y*mapped[1].RowPitch+x*4,4);
        a&=0xffffff;b&=0xffffff;mismatch+=a!=b;covered+=b!=0xffffff;
    }
    for(unsigned i=0;i<2;++i)context->Unmap(copies[i].Get(),0);
    context->OMSetRenderTargets(0,nullptr,g_renderer.shadowDepthView.Get());
    std::ofstream out(TownPerformanceDirectory()/"shadow_group_verification.jsonl",std::ios::app);
    out<<"{\"check\":"<<checks<<",\"width\":"<<desc.Width<<",\"height\":"<<desc.Height<<",\"mismatch_pixels\":"<<mismatch<<",\"original_covered_pixels\":"<<covered<<",\"culled_buildings\":"<<savedCulled<<",\"diagnostic_only\":true}\n";
}
}
