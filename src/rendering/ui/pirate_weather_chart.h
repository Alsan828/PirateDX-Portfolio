#pragma once

// Included after the chart icon/HUD helpers. This view only reads weather;
// the ocean and atmospheric simulation remain the authority.
namespace WeatherChart
{
constexpr int kRasterSize = 256;

XMFLOAT3 Mix(const XMFLOAT3& a, const XMFLOAT3& b, float t)
{
    return PirateRender::OriginalWeatherChartMixCpu(a,b,t);
}

XMFLOAT3 RainColor(float value)
{
    return PirateRender::OriginalWeatherChartRainColorCpu(value);
}

void Upload(const WorldMapHudLayout& layout)
{
    if (!g_renderer.weatherChartTexture)
    {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = kRasterSize;
        desc.Height = kRasterSize;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc, nullptr, &g_renderer.weatherChartTexture),
            "Weather chart texture creation failed.");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(g_renderer.weatherChartTexture.Get(), nullptr,
            &g_renderer.weatherChartSrv), "Weather chart view creation failed.");
    }


    OriginalInventoryChartGameFunctionsCpu game;
    const auto pixels=PirateRender::ProduceOriginalWeatherChartRasterCpu(game,layout,g_game.mapWeatherLayer);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(g_renderer.context->Map(g_renderer.weatherChartTexture.Get(),0,
        D3D11_MAP_WRITE_DISCARD,0,&mapped),"Weather chart upload failed.");
    for(int y=0;y<kRasterSize;++y)
        std::memcpy(static_cast<std::uint8_t*>(mapped.pData)+std::size_t(y)*mapped.RowPitch,
            pixels.data()+std::size_t(y)*kRasterSize*4,std::size_t(kRasterSize)*4);
    g_renderer.context->Unmap(g_renderer.weatherChartTexture.Get(),0);
}

// Rotate in physical HUD space so north/east stay correct at any aspect ratio.
void Line(float x,float y,float dx,float dy,const RenderMesh& mesh)
{
    OriginalInventoryChartDrawSinkDx11Cpu draw;
    PirateRender::ProduceOriginalWeatherChartLineCpu(draw,x,y,dx,dy,mesh);
}
}

void DrawWeatherChart(const WorldMapHudLayout& layout)
{
    OriginalInventoryChartGameFunctionsCpu game;OriginalInventoryChartDrawSinkDx11Cpu draw;
    PirateRender::ProduceOriginalDrawWeatherChartCpu(game,draw,layout);
}
