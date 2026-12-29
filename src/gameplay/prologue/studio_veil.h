#pragma once
// The same scene is rendered once. During a dive retain the linear colour
// which produced stylizedDepth, before the moving surface can cover it.
// Also used at the enemy rail and in the densest section of the climb.
// It is overwritten on every displayed frame and released outside the shots.
namespace PiratePrologue {
inline float FlightMist(float y){
    if(!Active() || Stage()!=8 || g_game.debugCloudDiagnosticView!=0 || g_game.debugCloudRawAtmosphere ||
       g_game.debugWeatherManual)return 0.f;
    return Becoming::ease(y,268.f,428.f)*(1.f-Becoming::ease(y,637.f,808.f));
}
namespace Veil {
struct Surface {
    ID3D11Device* device=nullptr;
    ComPtr<ID3D11Texture2D> scene;
    ComPtr<ID3D11ShaderResourceView> srv;
    UINT w=0,h=0;
    DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
};
inline Surface image;
inline void Preserve(float eye){
    if(((!Below() || eye>=1.18f) && !Witness::cut() && FlightMist(eye)<=0.f) || !g_renderer.lowResTexture){
        if(image.device)image=Surface{};
        return;
    }
    D3D11_TEXTURE2D_DESC d{};g_renderer.lowResTexture->GetDesc(&d);
    auto* dev=g_renderer.device.Get();
    if(image.device!=dev || d.Width!=image.w || d.Height!=image.h || d.Format!=image.format){
        image=Surface{};
        image.device=dev;image.w=d.Width;image.h=d.Height;image.format=d.Format;
        if(d.SampleDesc.Count!=1 || d.MipLevels!=1 || d.ArraySize!=1)return;
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        d.Usage=D3D11_USAGE_DEFAULT;d.CPUAccessFlags=0;d.MiscFlags=0;
        if(FAILED(dev->CreateTexture2D(&d,nullptr,&image.scene)))return;
        D3D11_SHADER_RESOURCE_VIEW_DESC v{};
        if(g_renderer.lowResSrv)g_renderer.lowResSrv->GetDesc(&v);
        if(FAILED(dev->CreateShaderResourceView(image.scene.Get(),g_renderer.lowResSrv?&v:nullptr,&image.srv)))return;
    }
    if(image.srv)g_renderer.context->CopyResource(image.scene.Get(),g_renderer.lowResTexture.Get());
}

// Prebuilt permutations keep the cloud integrator and finite channel optics.
// Use only the program matching the renderer's current mode. Unknown programs,
// custom diagnostics, and missing assets use the original shader.
struct VariantSet {
    ID3D11Device* device=nullptr;
    ComPtr<ID3D11PixelShader> mode[17],inlet,watch;
    ComPtr<ID3D11Buffer> layer;
    bool report=false,offline=false;
    std::string recipe;
    int lastMark=-1;
};
inline VariantSet library;
inline void Prepare(){
    auto* dev=g_renderer.device.Get();
    if(!dev || library.device==dev)return;
    library=VariantSet{};
    library.device=dev;
    library.report=Review();
    library.offline=library.report && TownEnvironmentFlag(L"PIRATEDX_STUDIO_STOCK_FOG",false);
    if(library.offline)return;
    {
        std::ifstream f("Gullhook/Inlet.cso",std::ios::binary|std::ios::ate);
        if(f){
            const auto n=f.tellg();
            if(n>std::streampos(64) && n<std::streampos(33554432)){
                std::vector<char> bytes(static_cast<size_t>(n));f.seekg(0);
                D3D11_BUFFER_DESC d{};
                d.ByteWidth=sizeof(XMFLOAT4);d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
                if(!f.read(bytes.data(),static_cast<std::streamsize>(n)) ||
                   FAILED(dev->CreatePixelShader(bytes.data(),bytes.size(),nullptr,&library.inlet)) ||
                   FAILED(dev->CreateBuffer(&d,nullptr,&library.layer)))
                    WriteRuntimeDiagnostic("studio_weather_error","coastal air");
            }
        }
    }
    {
        std::ifstream f("Gullhook/Watch.cso",std::ios::binary|std::ios::ate);
        if(f){
            const auto n=f.tellg();
            if(n>std::streampos(64) && n<std::streampos(1048576)){
                std::vector<char> bytes(static_cast<size_t>(n));f.seekg(0);
                if(f.read(bytes.data(),static_cast<std::streamsize>(n)) &&
                   SUCCEEDED(dev->CreatePixelShader(bytes.data(),bytes.size(),nullptr,&library.watch))){
                    if(Review())WriteRuntimeDiagnostic("studio_lookout","deck lens prepared");
                }
            }
        }
    }
    library.recipe="E";
    if(library.report && TownEnvironmentFlag(L"PIRATEDX_STUDIO_DEBUG_CR",false))library.recipe="CR";
    for(int i:{11,13,16}){
        std::string name="Gullhook/Lantern"+library.recipe+"/Sky"+std::to_string(i)+".cso";
        std::ifstream f(name,std::ios::binary|std::ios::ate);
        if(!f)continue;
        const auto n=f.tellg();
        if(n<std::streampos(64)||n>std::streampos(33554432))continue;
        std::vector<char> code(static_cast<size_t>(n));
        f.seekg(0);
        if(!f.read(code.data(),static_cast<std::streamsize>(code.size())))continue;
        if(FAILED(dev->CreatePixelShader(code.data(),code.size(),nullptr,&library.mode[i])))
            WriteRuntimeDiagnostic("studio_weather_error",name.c_str());
    }
}
inline bool Wake(){
    return Active() && Stage()==7 && PirateAtmosphereCut::Read().count>0 && !library.offline &&
        library.device==g_renderer.device.Get() && library.mode[11] && library.mode[13] && library.mode[16];
}
inline ID3D11PixelShader* Transfer(ID3D11PixelShader* stock){
    return Wake() && stock==CloudVolume::bankMarineTransfer.Get()?library.mode[13].Get():stock;
}
inline ID3D11PixelShader* Select(ID3D11PixelShader* stock,const PostProcessConstantBuffer& params){
    if(!stock || !Active() || Stage()<2 || Stage()>8 || library.device!=g_renderer.device.Get())return stock;
    if(Stage()<=6 && library.inlet && library.layer && stock==CloudVolume::bankComposite.Get() &&
        !g_game.debugWeatherManual && g_game.debugCloudDiagnosticView==0 && !g_game.debugCloudRawAtmosphere &&
        params.cloudVolumeReconstructionParams.x>=2.f && !CloudBrush::editing &&
        !(CloudBrush::layout && CloudBrush::layout->hasEdits) && !PirateAtmosphereCut::Read().count){
        const float local=Anchorage::local(params.cameraPositionTime.x,params.cameraPositionTime.z);
        if(local>.0001f){
            const XMFLOAT4 controls{Anchorage::mist(),Anchorage::rain(),local,Total()};
            auto* context=g_renderer.context.Get();
            context->UpdateSubresource(library.layer.Get(),0,nullptr,&controls,0,0);
            ID3D11Buffer* channel=library.layer.Get();
            context->PSSetConstantBuffers(12,1,&channel);
            if(library.report){
                const int pulse=Stage()*10000+int(Elapsed()*.7f);
                if(library.lastMark!=pulse){
                    library.lastMark=pulse;
                    const auto& sky=params.atmosphereSkyParams3;
                    char text[231]{};
                    std::snprintf(text,sizeof(text),"stage=%d t=%.2f fog=%.4f rain=%.4f weight=%.4f sky=%.4f,%.4f grid=%.0f",
                        Stage(),Elapsed(),controls.x,controls.y,controls.z,sky.x,sky.y,params.cloudVolumeReconstructionParams.x);
                    WriteRuntimeDiagnostic("inlet",text);
                }
            }
            return library.inlet.Get();
        }
    }
    if(Stage()<6)return stock;
    const auto count=PirateAtmosphereCut::Read().count;
    int id=-1;
    if(stock==CloudVolume::sharedNativeCompositeShader.Get())id=0;
    else if(stock==CloudVolume::compositeShader.Get())id=1;
    else if(stock==g_renderer.atmospherePs.Get())id=2;
    else if(stock==CloudVolume::voyageTowerCompositeShader.Get())id=8;
    else if(stock==CloudVolume::voyageWeatherCompositeShader.Get())id=9;
    else if(stock==CloudVolume::bankComposite.Get())id=11;
    else if(stock==CloudVolume::bankFogComposite.Get())id=16;
    auto* replacement=(Wake() && (id==11||id==16))?library.mode[id].Get():nullptr;
    const int mark=Stage()*10000+int(Elapsed()*2.f);
    if(library.report && mark!=library.lastMark){
        library.lastMark=mark;
        const auto& grid=params.cloudVolumeReconstructionParams;
        char msg[320]{};
        std::snprintf(msg,sizeof msg,"mode=%d volumes=%d variant=%s scene=%d t=%.3f extent=%ux%u grid=%.0f air=%u local=%.0f fog=%.3f flags=%u temporal=%.0f",
            id,int(count),replacement?library.recipe.c_str():"original",Stage(),Elapsed(),unsigned(SceneRenderWidth()),
            unsigned(SceneRenderHeight()),grid.x,(unsigned(grid.w)>>21)&1u,params.localFogControl.x,
            params.atmosphereSkyParams3.x,unsigned(params.cloudDiagnosticParams.w),params.temporalParams0.x);
        WriteRuntimeDiagnostic("studio_weather",msg);
    }
    return replacement?replacement:stock;
}
// In an isolated validation run only, the operator may request a list of
// authored times. Wait for each readback request at its own simulation tick.
// The ordinary validation and display paths are unchanged.
inline bool Metered(){
    static const bool enabled=Review() && TownEnvironmentFlag(L"PIRATEDX_PROLOGUE_FIXED_STEP",false) &&
        TownEnvironmentFlag(L"PIRATEDX_STUDIO_PLATES",false);
    return enabled;
}
inline bool Plate(const std::filesystem::path& root,const std::filesystem::path& request){
    static bool loaded=false;
    static size_t at=0;
    static std::vector<std::pair<int,float>> marks;
    if(!Active())return false;
    if(!loaded){
        loaded=true;
        std::ifstream in(root/L"plates.txt");
        int ch;
        float sec;
        while(in>>ch>>sec && marks.size()<12000u)marks.emplace_back(ch,sec);
    }
    if(at>=marks.size() || marks[at].first!=Stage() || marks[at].second>Elapsed()+.001f)return false;
    const auto limit=GetTickCount64()+6000;
    while(!std::filesystem::exists(request) && GetTickCount64()<limit)Sleep(2);
    if(!std::filesystem::exists(request)){
        at=marks.size();
        WriteRuntimeDiagnostic("studio_plate_error","No pending frame request");
        return false;
    }
    char line[180]{};
    std::snprintf(line,sizeof line,"%u stage=%d requested=%.4f time=%.5f field=%ux%u",unsigned(at),Stage(),
        marks[at].second,Elapsed(),unsigned(SceneRenderWidth()),unsigned(SceneRenderHeight()));
    WriteRuntimeDiagnostic("studio_plate",line);
    ++at;
    return true;
}
inline bool preparedDive=false;
inline bool StormReady();
inline bool FullyBelow(float eye){
    return preparedDive && eye< -1.16f && image.srv && Below();
}
}
}
