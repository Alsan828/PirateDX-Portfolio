// Runs only inside the explicit water/sky diagnostic route.
namespace TowerSeaSubmission
{
using Microsoft::WRL::ComPtr;
struct Record
{
    bool inner=false,hs=false,ds=false,scissor=false;
    unsigned indices=0,indexFormat=0,cull=0,fill=0;
    D3D11_VIEWPORT viewport{};
    D3D11_RECT rect{};
    XMFLOAT4 eye{};
    XMFLOAT4X4 world{};
    D3D11_QUERY_DATA_PIPELINE_STATISTICS counters{};
    UINT64 samples=0;
};
inline std::vector<Record> draws;
struct Scope
{
    ComPtr<ID3D11Query> statistics,visibility;
    Record rec;
    Scope(const PreparedWaterDraw& prepared)
    {
        if(!PiratePerformanceSuite::TowerSeaProbeRequested())return;
        D3D11_QUERY_DESC query{D3D11_QUERY_PIPELINE_STATISTICS,0};
        ThrowIfFailed(g_renderer.device->CreateQuery(&query,&statistics),"Water diagnostics: pipeline counters");
        query.Query=D3D11_QUERY_OCCLUSION;
        ThrowIfFailed(g_renderer.device->CreateQuery(&query,&visibility),"Water diagnostics: samples");
        auto* c=g_renderer.context.Get();
        ComPtr<ID3D11HullShader> hs;ComPtr<ID3D11DomainShader> ds;
        c->HSGetShader(&hs,nullptr,nullptr);c->DSGetShader(&ds,nullptr,nullptr);
        rec.hs=hs.Get()!=nullptr;rec.ds=ds.Get()!=nullptr;
        rec.inner=prepared.worldSea&&!prepared.outer;
        rec.indices=prepared.indexCount;rec.indexFormat=prepared.indexFormat;
        rec.eye=prepared.constants.cameraPositionTime;
        XMStoreFloat4x4(&rec.world,prepared.constants.world);
        UINT count=1;c->RSGetViewports(&count,&rec.viewport);
        count=1;c->RSGetScissorRects(&count,&rec.rect);
        ComPtr<ID3D11RasterizerState> raster;c->RSGetState(&raster);
        D3D11_RASTERIZER_DESC rd{};if(raster)raster->GetDesc(&rd);
        rec.cull=rd.CullMode;rec.fill=rd.FillMode;rec.scissor=rd.ScissorEnable!=FALSE;
        c->Begin(statistics.Get());c->Begin(visibility.Get());
    }
    // Main render thread, explicit visual diagnostic, exact draw completion.
    void Complete()
    {
        if(!statistics)return;
        auto* c=g_renderer.context.Get();c->End(visibility.Get());c->End(statistics.Get());
        HRESULT hr;
        do {hr=c->GetData(visibility.Get(),&rec.samples,sizeof(rec.samples),0);} while(hr==S_FALSE);
        ThrowIfFailed(hr,"Water diagnostics: occlusion readback");
        do {hr=c->GetData(statistics.Get(),&rec.counters,sizeof(rec.counters),0);} while(hr==S_FALSE);
        ThrowIfFailed(hr,"Water diagnostics: pipeline readback");
        draws.push_back(rec);
    }
};
}
