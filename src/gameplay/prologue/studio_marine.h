#pragma once
namespace VoyageWaterMaterial {inline bool NearMatches(const WaterConstantBuffer&);}
// Review the world ocean alongside the actors without applying changes to other modes.
namespace PiratePrologue { namespace Marine {
inline bool Inspect(){
    static const bool measure=Review() && TownEnvironmentFlag(L"PIRATEDX_STUDIO_TIMINGS",false);
    return measure && Active();
}
inline std::filesystem::path Profile(){
    // The cinematic launcher can start the first story frame before the validation UI polls.
    wchar_t folder[2048]{};
    const auto n=GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",folder,2048);
    return n && n<2048 && Review()?std::filesystem::path(folder):std::filesystem::path{};
}
struct OceanSample {
    unsigned pixels=0u,grid=0u,hull=0u,domain=0u,mesh=0u;
    float height=0.f,flow=0.f,steps=0.f,quality=0.f,swell=0.f,wake=0.f,focus=0.f,weight=0.f;
};
inline OceanSample cue;
inline void Geometry(const PreparedWaterDraw& draw,ID3D11HullShader* hull,ID3D11DomainShader* domain){
    if(!Inspect() || !draw.worldSea || draw.outer || draw.vertices.Get()==g_renderer.worldSeaHorizonVertices.Get())return;
    const auto& p=draw.constants;
    cue.hull=hull==g_renderer.waterHs.Get()?1u:hull==NearWaterHullMaterial::shader.Get()?2u:3u;
    cue.domain=domain==g_renderer.waterDs.Get()?1u:domain==NearWaterDomainMaterial::shader.Get()?2u:3u;
    cue.mesh=draw.indexCount;
    cue.height=p.cameraPositionTime.y-XMVectorGetW(p.world.r[1]);
    cue.flow=p.waterObjectParams.y;
    cue.steps=p.renderStepControls.x;
    cue.quality=p.waterProfileParams.z;
    cue.swell=p.waterProfileParams.w;
    cue.wake=p.wakeWaveMapParams.w;
    cue.focus=p.leviathanWaterFocus.w;
    cue.weight=p.waterLookWeights.y;
}
inline void Log(std::ostream& csv){
    auto part=[](OceanGpuPass pass){
        const auto& row=g_game.debugOceanGpuPassTimings[size_t(pass)];
        return row.hasTiming && row.executed?row.ms:0.f;
    };
    for(auto pass:{OceanGpuPass::OceanNear,OceanGpuPass::OceanFar,OceanGpuPass::CrestSprayUpdate,OceanGpuPass::OceanCopy,
            OceanGpuPass::Reflection,OceanGpuPass::Wake,OceanGpuPass::CloudVolumeDensitySun,OceanGpuPass::CloudVolumeTemporal,
            OceanGpuPass::AtmosphereComposite,OceanGpuPass::MainSky,OceanGpuPass::ProbeTrace,OceanGpuPass::InteractionV2,
            OceanGpuPass::WaterParticles,OceanGpuPass::TransparentEffects})csv<<','<<part(pass);
    csv<<','<<SceneRenderWidth()<<','<<SceneRenderHeight()<<','<<cue.grid<<','<<cue.pixels<<','<<cue.hull<<','<<cue.domain
       <<','<<cue.mesh<<','<<cue.height<<','<<cue.flow<<','<<cue.steps<<','<<cue.quality<<','<<cue.swell
       <<','<<cue.wake<<','<<cue.focus<<','<<cue.weight;
    cue={};
}
} }


namespace PiratePrologue { namespace Marine {
struct Materials {
    ID3D11Device* device=nullptr;
    ComPtr<ID3D11PixelShader> variant[12];
    bool enable=false;
    unsigned geometry=0u;
    float pixels=0.f;
};
inline Materials lit;
inline void Init(){
    auto* dev=g_renderer.device.Get();if(lit.device==dev || !dev)return;
    lit=Materials{};lit.device=dev;
    lit.enable=true;
    lit.geometry=2;lit.pixels=3.f;
    if(Review()){
        lit.enable=TownEnvironmentFlag(L"PIRATEDX_STUDIO_WATER_OPT",true);
        wchar_t text[28]{};
        if(GetEnvironmentVariableW(L"PIRATEDX_STUDIO_GRID",text,24)>0)lit.geometry=unsigned(std::clamp(_wtoi(text),0,4));
        if(GetEnvironmentVariableW(L"PIRATEDX_STUDIO_PIXELS",text,24)>0)lit.pixels=std::clamp(float(_wtof(text)),.5f,16.f);
    }
    if(!lit.enable)return;
    for(int k:{1,4,7,10}){
        const auto name="Gullhook/SeaLight27/Sea"+std::to_string(k)+".cso";
        std::ifstream f(name,std::ios::binary|std::ios::ate);
        if(!f)continue;
        const auto n=f.tellg();if(n<std::streampos(512)||n>std::streampos(8000000))continue;
        std::vector<char> input(static_cast<size_t>(n));
        f.seekg(0);if(!f.read(input.data(),std::streamsize(n)))continue;
        if(SUCCEEDED(dev->CreatePixelShader(input.data(),input.size(),nullptr,&lit.variant[k])))
            WriteRuntimeDiagnostic("studio_marine",name.c_str());
    }
}
inline bool InStory(){return Active() && Stage()>=0 && Stage()<=9;}
inline bool Near(const PreparedWaterDraw& p){
    return p.worldSea && !p.outer && p.vertices.Get()!=g_renderer.worldSeaHorizonVertices.Get() &&
        !PirateGraphics::showcase.tessellation && PirateGraphics::showcase.displacement==1.f &&
        PirateGraphics::showcase.waterShading && !PirateSkyRavager::Vision::WaterShader() &&
        !PirateGraphics::showcase.wireframe && !PirateGraphics::showcase.waterWireframe;
}
// This material uses the same literal values as NearSource, with a live
// CameraWaterLodEnabled() in place of the ordinary-voyage constant.
inline bool Compatible(const WaterConstantBuffer& original){
    if(original.wakeWaveMapParams.w!=1.f || !(original.waterLodControls.w>=0.f && original.waterLodControls.w<=16777215.f))return false;
    auto checked=original;
    checked.waterLodControls.w=float(unsigned(original.waterLodControls.w)&~32768u);
    return VoyageWaterMaterial::NearMatches(checked);
}
inline bool ReviseDomain(const PreparedWaterDraw& p){
    return lit.geometry>0 && InStory() && Near(p) && NearWaterDomainMaterial::Matches(p.constants);
}
inline bool Surface(PreparedWaterDraw& copy,const PreparedWaterDraw& draw){
    if(lit.geometry<2 || !InStory() || Stage()<6 || Stage()>8 || !Near(draw))return false;
    copy=draw;
    auto& cb=copy.constants;
    cb.underwaterParams.y=std::max(cb.underwaterParams.y,lit.pixels);
    if(lit.geometry>=3){
        cb.underwaterParams.x=float(unsigned(cb.underwaterParams.x) | 8192u | 4096u);
    }
    if(lit.geometry>=4 && cb.waterProfileParams.w==0)cb.waterProfileParams.w=2;
    return true;
}
} }

