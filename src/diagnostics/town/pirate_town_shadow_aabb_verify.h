#pragma once
// Quality-only same-frame depth comparison. No simulation or CSM Prepare
// between draws. Ordinary cache ownership/bindings follow both normal draws.
namespace TownShadowAabb {
inline uint64_t validationFrames=0;
inline bool checkThisFrame=false;
inline void BeginFrame(){checkThisFrame=validate&&checks<8&&++validationFrames%120==0;}
template<class Draw> inline void Render(Draw&& draw)
{
    if(!checkThisFrame){draw();return;}
    if(TownShadowProvenanceDX11::requested||TownPipelineStatistics::requested||TownPixelCostProbe::requested||
       TownShadowPositionCapture::requested||TownShadowXYCull::captureRequested||TownHlod::shadowVerify)
        throw std::runtime_error("AABB verification conflicts with another shadow capture");
    auto* context=g_renderer.context.Get();
    D3D11_TEXTURE2D_DESC desc{};g_renderer.shadowDepthTexture->GetDesc(&desc);
    if(desc.Format!=DXGI_FORMAT_R24G8_TYPELESS||desc.SampleDesc.Count!=1||desc.ArraySize!=3||desc.MipLevels!=1||
       desc.Width!=ShadowCSM::kSize||desc.Height!=ShadowCSM::kSize)
        throw std::runtime_error("AABB verification target differs from three D24 cascades");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    ComPtr<ID3D11Texture2D> copies[2];
    for(auto& copy:copies)ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&copy),"AABB verification staging failed");
    const auto perf=g_townPerf;const auto submission=TownSubmissionObservation::current;
    const bool originalEnabled=enabled;
    enabled=false;draw();
    if(!g_waterSceneShadowReady)throw std::runtime_error("AABB verification missing original shadows");
    context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(copies[0].Get(),g_renderer.shadowDepthTexture.Get());
    // Numeric observation only; never restore GPU binding/material cache state.
    g_townPerf=perf;TownSubmissionObservation::current=submission;
    const auto before=counts;
    enabled=true;draw();
    if(!g_waterSceneShadowReady)throw std::runtime_error("AABB verification missing candidate shadows");
    context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(copies[1].Get(),g_renderer.shadowDepthTexture.Get());
    enabled=originalEnabled;
    ++checks;
    std::ofstream out(TownPerformanceDirectory()/"shadow_aabb_verification.jsonl",std::ios::app);
    for(unsigned layer=0;layer<3;++layer){
        D3D11_MAPPED_SUBRESOURCE mapped[2]{};
        ThrowIfFailed(context->Map(copies[0].Get(),layer,D3D11_MAP_READ,0,&mapped[0]),"AABB original depth read failed");
        const HRESULT mappedCandidate=context->Map(copies[1].Get(),layer,D3D11_MAP_READ,0,&mapped[1]);
        if(FAILED(mappedCandidate)){context->Unmap(copies[0].Get(),layer);ThrowIfFailed(mappedCandidate,"AABB candidate depth read failed");}
        uint64_t different=0,nonempty=0;
        for(UINT y=0;y<desc.Height;++y)for(UINT x=0;x<desc.Width;++x){
            uint32_t a=0,b=0;
            std::memcpy(&a,static_cast<const char*>(mapped[0].pData)+size_t(y)*mapped[0].RowPitch+x*4,4);
            std::memcpy(&b,static_cast<const char*>(mapped[1].pData)+size_t(y)*mapped[1].RowPitch+x*4,4);
            a&=0xffffff;b&=0xffffff;different+=a!=b;nonempty+=a!=0xffffff;
        }
        for(unsigned i=0;i<2;++i)context->Unmap(copies[i].Get(),layer);
        mismatches+=different;covered[layer]+=nonempty;pixels+=uint64_t(desc.Width)*desc.Height;
        out<<"{\"check\":"<<checks<<",\"layer\":"<<layer<<",\"mismatch_pixels\":"<<different
           <<",\"original_covered_pixels\":"<<nonempty<<",\"skipped_draws\":"<<counts[layer].skipped-before[layer].skipped
           <<",\"skipped_indices\":"<<counts[layer].indices-before[layer].indices
           <<",\"checkpoint\":"<<g_townGameplayTestCheckpoint<<",\"clock_seconds\":"<<g_game.gameTimeSeconds
           <<",\"diagnostic_only\":true,\"performance_evidence_eligible\":false}\n";
    }
    out.flush();
    if(mismatches)throw std::runtime_error("AABB verification changed actual shadow depth");
}
}
