#pragma once

#include "gameplay/runtime/pirate_voyage_runtime.h"
#include "pirate_cloud_lighting.h"
#include "pirate_cloud_octa_dx11.h"
#include "pirate_sunbreak_volume_dx11.h"
#include "pirate_voyage_composite_recipe.h"
#include "pirate_voyage_trace_recipe.h"
#include "pirate_voyage_cloud_bank_recipe.h"
#include "pirate_voyage_cloud_sampling_recipe.h"
#include "pirate_unified_cloud_noise.h"
#include "pirate_cloud_material.h"
#include "pirate_cloud_brush_dx11.h"
#include "pirate_render_cloud_noise_texture_original_dx11.h"
#include "rendering/presentation/pirate_render_post_policy_original_cpu.h"
#include "rendering/scene/pirate_render_curved_frustum_cpu.h"

bool BeginOceanGpuPass(OceanGpuPass pass);
void EndOceanGpuPass(OceanGpuPass pass, bool executed);

// Weather-driven cloud pipeline; owns all cloud textures and shaders.
namespace CloudVolume
{
// Precipitating updrafts feed condensate outward near the top. Precompute this
// horizontal reach on weather revisions so view and shadow rays need one lookup.
namespace StormOutflow
{
constexpr int Size=48;
using Grid=std::array<float,Size*Size>;
inline Grid previous{},current{};
inline std::array<unsigned char,Size*Size> pixels{};
inline float extent=0;
inline unsigned revision=0,seed=0;
inline int blendStep=-1;
inline bool dirty=true,bound=false;

inline bool Enabled(const CloudMaterial::Constants& material)
{
    return material.variant.x<-.5f && material.middleShape.w>.5f && !FeatherWeather::Active() &&
        !PirateVoyage::authoredAtmosphere && !(CloudBrush::enabled && CloudBrush::layout && CloudBrush::layout->hasEdits);
}
inline ComPtr<ID3D11Device> owner;
inline ComPtr<ID3D11Texture2D> texture;
inline ComPtr<ID3D11ShaderResourceView> view;

template<class Cells>
void Spread(const Cells& cells,float limit,Grid& result)
{
    Grid source{},horizontal{},cloudSupport{};
    const float step=2.f*extent/Size;
    std::array<int,Size> axis{};
    std::array<bool,Size> inside{};
    for(int i=0;i<Size;++i){const float position=-extent+(i+.5f)*step;
        inside[i]=std::abs(position)<=limit;
        axis[i]=std::clamp(int((position/limit+1.f)*.5f*kWeatherFieldResolution),0,kWeatherFieldResolution-1);
    }
    float low=1.f,high=0.f;
    for(int y=0;y<Size;++y)for(int x=0;x<Size;++x){
        const auto& weather=cells[axis[y]*kWeatherFieldResolution+axis[x]];
        const int index=y*Size+x;
        // Storms spread a cloud cap into their moist surroundings. Dry,
        // sparsely clouded air should not inherit an opaque ceiling.
        cloudSupport[index]=SmoothStep01((weather.coverage-.22f)/.26f)*
            SmoothStep01((weather.moisture-.26f)/.22f);
        if(!inside[x] || !inside[y]){low=0.f;continue;}
        const float rain=ResolveRainState(weather,ResolveCloudState(weather)).precipitation;
        const float updraft=.65f*weather.convection+.35f*weather.instability;
        const float value=SmoothStep01((rain-.19f)/.44f)*SmoothStep01((updraft-.19f)/.43f);
        source[index]=value;low=std::min(low,value);high=std::max(high,value);
    }
    if(high-low<.0001f){result.fill(high);return;}
    // A separable Gaussian maximum gives each continuously varying core a
    // spatially decaying envelope without bridges between unrelated dry regions.
    const int reach=std::min(Size-1,int(std::ceil(3700.f/step)));
    std::array<float,Size> falloff{};
    for(int i=0;i<=reach;++i){const float d=i*step/1470.f;falloff[i]=std::exp(-.5f*d*d);}
    for(int y=0;y<Size;++y)for(int x=0;x<Size;++x)
        for(int i=std::max(0,x-reach);i<=std::min(Size-1,x+reach);++i)
            horizontal[y*Size+x]=std::max(horizontal[y*Size+x],source[y*Size+i]*falloff[std::abs(i-x)]);
    for(int y=0;y<Size;++y)for(int x=0;x<Size;++x){
        float peak=0.f;
        for(int i=std::max(0,y-reach);i<=std::min(Size-1,y+reach);++i)
            peak=std::max(peak,horizontal[i*Size+x]*falloff[std::abs(i-y)]);
        const int index=y*Size+x;
        const float supported=std::max(source[index],peak*cloudSupport[index]);
        result[index]=(x==0 || y==0 || x==Size-1 || y==Size-1) ? 0.f : supported;
    }
}

inline void Update()
{
    const float limit=WeatherFieldWorldLimit();
    if(revision!=g_game.weatherFieldRevision || extent!=limit+3800.f || seed!=g_game.worldSeed){
        revision=g_game.weatherFieldRevision;extent=limit+3800.f;seed=g_game.worldSeed;
        Spread(g_game.weatherFieldPrevious,limit,previous);
        Spread(g_game.weatherField,limit,current);
        blendStep=-1;
    }
    const int step=int(std::clamp(WeatherFieldInterpolationWeight(),0.f,1.f)*64.f+.5f);
    if(step==blendStep)return;
    blendStep=step;
    for(size_t i=0;i<pixels.size();++i)
        pixels[i]=static_cast<unsigned char>(255.f*(previous[i]+(current[i]-previous[i])*(step/64.f))+.5f);
    dirty=true;
}

inline float At(float x,float z)
{
    Update();
    const auto grid=[](float p){return std::clamp((.5f+.5f*p/extent)*Size-.5f,0.f,float(Size-1));};
    const float u=grid(x),v=grid(z);
    const int i=int(u),j=int(v),i1=std::min(i+1,Size-1),j1=std::min(j+1,Size-1);
    const float t=u-i,s=v-j;
    const float a=(1.f-t)*pixels[j*Size+i]+t*pixels[j*Size+i1];
    const float b=(1.f-t)*pixels[j1*Size+i]+t*pixels[j1*Size+i1];
    return ((1.f-s)*a+s*b)/255.f;
}

inline void Bind(const CloudMaterial::Constants& material)
{
    auto* c=g_renderer.context.Get();
    if(!Enabled(material)){
        if(bound){
            ID3D11ShaderResourceView* empty=nullptr;
            c->PSSetShaderResources(93,1,&empty);
            bound=false;
        }
        return;
    }
    Update();
    if(owner.Get()!=g_renderer.device.Get()){
        view.Reset();texture.Reset();owner=g_renderer.device;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=Size;desc.Height=Size;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_R8_UNORM;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        ThrowIfFailed(owner->CreateTexture2D(&desc,nullptr,&texture),"Create storm outflow map");
        ThrowIfFailed(owner->CreateShaderResourceView(texture.Get(),nullptr,&view),"Create storm outflow view");
        dirty=true;
    }
    if(dirty){
        ID3D11ShaderResourceView* empty=nullptr;c->PSSetShaderResources(93,1,&empty);
        c->UpdateSubresource(texture.Get(),0,nullptr,pixels.data(),Size,0);dirty=false;
    }
    c->PSSetShaderResources(93,1,view.GetAddressOf());
    bound=true;
}
}

struct Target
{
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11ShaderResourceView> srv;
};
inline ComPtr<ID3D11PixelShader> traceShader, compositeShader, sharedNativeCompositeShader;
inline ComPtr<ID3D11PixelShader> voyageWeatherCompositeShader;
inline ComPtr<ID3D11PixelShader> voyageTowerCompositeShader,voyageTowerTraceShader;
inline ComPtr<ID3D11PixelShader> bankComposite,bankFogComposite,bankTrace,bankMetricTrace,bankMarineTransfer;
// Rebuilds scene-resolution optics from the nine rotating 1/3 trace phases.
inline ComPtr<ID3D11PixelShader> bankInterleave;

inline std::string VoyageBankSource(std::string source)
{
    if(source.empty())return {};
    source=VoyageCloudBankRecipe::Source(std::move(source));
    return source.empty() ? source : VoyageCloudSamplingRecipe::Source(std::move(source));
}

// Keep the generic program byte-for-byte intact for old caches and for frames
// using a different cloud model, a painted field, or a diagnostic view.
inline std::string VoyageTowerSource(std::string source)
{
    struct Member { const char* declaration; const char* renamed; const char* macro; };
    constexpr Member members[]{
        {"float4 cloudVariant;", "float4 sourceCloudVariant;", "#define cloudVariant float4(-1.f, sourceCloudVariant.yzw)"},
        {"float4 cloudBrushDomain;", "float4 sourceCloudBrushDomain;", "#define cloudBrushDomain float4(sourceCloudBrushDomain.xyz, 0.f)"},
        {"float4 cloudDiagnosticParams;", "float4 sourceCloudDiagnosticParams;", "#define cloudDiagnosticParams float4(0.f, sourceCloudDiagnosticParams.yzw)"},
        {"float4 cloudRegimeDebugParams;", "float4 sourceCloudRegimeDebugParams;", "#define cloudRegimeDebugParams float4(0.f, sourceCloudRegimeDebugParams.yzw)"}
    };
    for (const auto& member : members) {
        const size_t declaration=source.find(member.declaration);
        if (declaration==std::string::npos || source.find(member.declaration,declaration+1)!=std::string::npos)
            return {};
        source.replace(declaration,std::strlen(member.declaration),member.renamed);
        const size_t end=source.find("};",declaration);
        if (end==std::string::npos) return {};
        source.insert(end+2,std::string("\n")+member.macro+"\n");
    }
    return source;
}

inline bool VoyageCloudParametersFor(const PostProcessConstantBuffer& post, bool metricMaterial)
{
    // b0 belongs to this draw: the sun map and the sea probe have different
    // y modes. b2 and b7 are the last buffers uploaded to the cloud pass.
    const auto& material=CloudMaterial::lastUploaded;
    if(PirateVoyage::authoredAtmosphere || !g_game.debugCloudVisibilityOptimization ||
        g_game.scene!=SceneKind::WorldMap || g_townVisualLab.enabled || TownPerformanceFeatureScope() ||
        g_game.debugCloudRawAtmosphere || g_game.debugCloudUnErodedBody ||
        !CloudMaterial::uploaded || material.variant.x!=-1.f ||
        CloudBrush::editing || CloudBrush::stroke || (CloudBrush::layout && CloudBrush::layout->hasEdits) ||
        CloudBrushGpu::previous.domain.w!=0.f || post.cloudDistanceLodControls.z!=1.f ||
        post.cloudHighDistanceControls.w<=0.f || post.cloudDiagnosticParams.x!=0.f ||
        post.cloudRegimeDebugParams.x!=0.f || post.cloudRegimeDebugParams.y==12.f)
        return false;
    if(metricMaterial) {
        const auto& s=material.shape0; const auto& e=material.shape1; const auto& l=material.lighting;
        if(WorldCurvature::current.eye.w!=1.f || post.cloudHighDistanceControls.w!=PirateCloudAltitude::WorldUnitsPerMetre ||
            s.x!=0.f || s.y!=1.f || s.z!=1.f || s.w!=1.f || e.x!=0.f || e.y!=1.f || e.z!=1.f ||
            l.x!=1.f || l.y!=1.f || l.z!=1.f || l.w!=1.f) return false;
    }
    return true;
}

inline bool LowVoyageSeaFogFor(const PostProcessConstantBuffer& post)
{
    // The measured low-deck case uses the settled native fog preset and the
    // heavy layered marine medium. The current b0 decides the actual pass.
    return !FeatherWeather::Active() && !g_game.debugWeatherManual &&
        g_game.debugWeatherPreset==5 && g_game.debugWeatherPresetWeights[5]==1.0f &&
        g_game.debugWeatherPresetTransitionAlpha==1.0f && g_game.debugFogProfile==1 &&
        g_game.debugMarineFogRefresh && post.sunsetQualityParams.z>=64.f && post.sunsetQualityParams.z<128.f &&
        post.volumeFogParams.x==1.0f && post.volumeFogParams.z>0.02f && post.volumeFogParams.w==1.0f &&
        post.atmosphereSkyParams3.x>0.0f && post.cameraPositionTime.y>0.0f && post.cameraPositionTime.y<=6.0f;
}

inline ID3D11PixelShader* SharedCompositeFor(const PostProcessConstantBuffer& post)
{
    if(CloudMaterial::lastUploaded.middleShape.w>.5f) {
        if(bankFogComposite && LowVoyageSeaFogFor(post) && VoyageCloudParametersFor(post,VoyageCompositeRecipe::needsMetricMaterial))
            return bankFogComposite.Get();
        if(bankComposite)return bankComposite.Get();
    }
    if(voyageWeatherCompositeShader && LowVoyageSeaFogFor(post) && VoyageCloudParametersFor(post,VoyageCompositeRecipe::needsMetricMaterial))
        return voyageWeatherCompositeShader.Get();
    if (voyageTowerCompositeShader && g_game.debugCloudVisibilityOptimization &&
        CloudMaterial::uploaded && CloudMaterial::lastUploaded.variant.x==-1.f &&
        CloudBrushGpu::previous.domain.w==0.f && post.cloudDiagnosticParams.x==0.f &&
        post.cloudRegimeDebugParams.x==0.f)
        return voyageTowerCompositeShader.Get();
    return sharedNativeCompositeShader.Get();
}

inline ID3D11PixelShader* TraceFor(const PostProcessConstantBuffer& post)
{
    if(CloudMaterial::lastUploaded.middleShape.w>.5f) {
        if(bankMetricTrace && VoyageCloudParametersFor(post,VoyageTowerTraceRecipe::needsMetricMaterial))
            return bankMetricTrace.Get();
        if(bankTrace)return bankTrace.Get();
    }
    if(voyageTowerTraceShader && VoyageCloudParametersFor(post,VoyageTowerTraceRecipe::needsMetricMaterial))
        return voyageTowerTraceShader.Get();
    return traceShader.Get();
}

enum class PublishedStage : unsigned { Atmosphere, Trace, Composite, SharedComposite, Temporal };
inline std::array<ComPtr<ID3D11PixelShader>,5> publishedShaders;
inline void LoadPublishedShaders()
{
    publishedShaders={};
    wchar_t module[32768]{};
    DWORD length=GetModuleFileNameW(nullptr,module,static_cast<DWORD>(std::size(module)));
    if(!length || length>=std::size(module))return;
    const auto cache=std::filesystem::path(module).parent_path()/L"shader_cache";
    const wchar_t* files[]{
        L"8bb0109bcb98dab5_PSAtmosphere_ps_5_0.cso",L"1b29bed7ebdc4ca1_PSCloudVolumeTrace_ps_5_0.cso",
        L"9196c802c99114a2_PSAtmosphereCloudVolume_ps_5_0.cso",L"9c7897fb36b02824_PSAtmosphereCloudVolumeSharedNative_ps_5_0.cso",
        L"65ae5f1782e67db0_PSCloudVolumeTemporal_ps_5_0.cso"};
    decltype(publishedShaders) loaded;
    for(size_t i=0;i<loaded.size();++i){
        std::ifstream file(cache/files[i],std::ios::binary|std::ios::ate);
        const auto bytes=file.tellg();
        if(bytes<32 || bytes>16*1024*1024)return;
        std::vector<char> code(static_cast<size_t>(bytes));
        file.seekg(0);file.read(code.data(),static_cast<std::streamsize>(bytes));
        if(!file || std::memcmp(code.data(),"DXBC",4)!=0 ||
            FAILED(g_renderer.device->CreatePixelShader(code.data(),code.size(),nullptr,loaded[i].GetAddressOf())))return;
    }
    publishedShaders=std::move(loaded);
}
inline ID3D11PixelShader* SelectShader(PublishedStage stage,ID3D11PixelShader* current)
{
    if(SunbreakVolumeDx11::rendering) {
        const auto index=static_cast<unsigned>(stage);
        if(index<SunbreakVolumeDx11::resources.programs.size())return SunbreakVolumeDx11::resources.programs[index].Get();
        return current; // The ordinary temporal shader only reprojects the optical buffers.
    }
    // Distribution retains all five exact R4 blobs. Source-only builds may
    // have only this build's shaders, which also implement the R4 branch.
    if(!g_game.debugCloudVisibilityOptimization && publishedShaders[0])
        return publishedShaders[static_cast<unsigned>(stage)].Get();
    return current;
}
inline Target towerSurfaceTransmission, voyageFarSunTransmission;
inline Target seaCloudProbe,seaCloudFiltered;
inline bool seaCloudProbeValid=false;
inline bool surfaceSunValid=false;
inline XMFLOAT3 seaCloudProbeOrigin{};
inline float seaCloudProbeReferenceHeight=0.0f;
inline std::uint64_t seaCloudProbeWorld=0;
inline bool SeaCloudProbeEnabled()
{
    static const bool enabled=[] {
        wchar_t value[4]{};
        return !(GetEnvironmentVariableW(L"PIRATEDX_TOWER_REFLECTION_AUDIT",value,4)==1 && value[0]==L'0');
    }();
    return enabled && CloudMaterial::TowerCumulus() && (SunbreakVolumeDx11::rendering || g_game.debugVolumetricCloudsEnabled) &&
        PirateGraphics::showcase.atmosphere && PirateGraphics::showcase.clouds &&
        (SunbreakVolumeDx11::rendering || !(CloudBrush::enabled && CloudBrush::layout && CloudBrush::layout->hasEdits));
}
inline bool SeaCloudProbeReady()
{
    return seaCloudProbeValid && seaCloudProbeWorld==g_game.worldSeed && SeaCloudProbeEnabled();
}
inline bool UseSharedNativeTrace()
{
    return PirateGraphics::workbench.cloudSharedNativeTrace && sharedNativeCompositeShader.Get()!=nullptr;
}
inline unsigned divisor=2;
inline int appliedOverride=0;
inline bool TestOverrideActive()
{
    wchar_t value[8]{};
    DWORD n=GetEnvironmentVariableW(L"PIRATEDX_CLOUD_VOLUME_DIVISOR",value,8);
    return g_townGameplayTestActive && !g_townFormalPerformanceValidation && n==1 &&
        (value[0]==L'1' || value[0]==L'2' || value[0]==L'4');
}
// Only fresh, matched GPU timestamp frames can change the cloud budget.
// These queries are produced by the normal render path even with F1 closed.
struct DeckCloudPressure
{
    std::uint64_t source=0,world=0;
    int slow=0,headroom=0,settle=0,sinceRestore=0,failedRestores=0;
    bool eligible=false,coarse=false;
    int frontDeferrals=0;
    float recoveryStartRain=-1.f;
    float measuredFineMs=0.f,referenceCoarseMs=0.f,referenceCoverage=0.f;
    int coarseSamples=0;
    XMFLOAT4 referenceDirection{},referenceEye{};

    void Observe(bool allowed,std::uint64_t seed,std::uint64_t frame,
        bool valid,float totalMs,float pipelineMs,float traceMs,bool autoDeck,float rain,bool dryCumulus,float coverage)
    {
        if(!allowed || !eligible || world!=seed) {
            *this={};
            eligible=allowed;
            world=seed;
            source=valid?frame:0;
            settle=8; // Retire queries from a previous scene or resolution.
            return;
        }
        // A missing/disjoint or late query cannot undo a resolution change.
        // Keep the last accepted source across target recreation.
        if(!valid || frame<=source)return;
        source=frame;
        if(settle>0){--settle;return;}
        const auto& camera=WorldCurvature::current;
        // Only compare views of the same dry cumulus field. A turn to a
        // different sky or sailing into another weather regime permits a retry.
        if(measuredFineMs>0.f) {
            const float dot=referenceDirection.x*camera.forward.x+referenceDirection.y*camera.forward.y+
                referenceDirection.z*camera.forward.z;
            const float dx=camera.eye.x-referenceEye.x,dz=camera.eye.z-referenceEye.z;
            if(!dryCumulus || dot<.95f || dx*dx+dz*dz>160.f*160.f || std::abs(coverage-referenceCoverage)>.10f) {
                measuredFineMs=0.f;coarseSamples=0;
            }
        }
        // On the ordinary voyage the scene scaler targets 60 Hz. Prefer
        // reducing the number of traced pixels when clouds consume that
        // budget, keeping the full view and sunlight sample counts per ray.
        const bool target60=autoDeck && RenderSampling::adaptiveVoyageResolution;
        if(!coarse) {
            if(sinceRestore>0)--sinceRestore;
            // On a rainy deck the native cloud composite can grow before the trace fills its budget.
            const float totalLimit=autoDeck && rain>=.30f && rain<.65f ? 30.f : 31.f;
            // A busy helm also needs time for buoyancy, wake submission and Present.
            // A dominant cloud pass can miss the 30 Hz frame budget before GPU time reaches 31 ms.
            const bool deckOverBudget=autoDeck && totalMs>=22.f && pipelineMs>=10.5f;
            const bool cloudLimited=target60 && totalMs>=12.5f && pipelineMs>=4.5f && traceMs>=1.35f;
            const bool expensive=cloudLimited || (traceMs>=2.4f && (deckOverBudget ||
                (totalMs>=totalLimit && pipelineMs>=std::max(9.f,.32f*totalMs))));
            slow=expensive?slow+1:std::max(0,slow-3);
            if(dryCumulus && expensive && pipelineMs>=16.f) {
                if(measuredFineMs<=0.f) {
                    measuredFineMs=pipelineMs;referenceDirection=camera.forward;
                    referenceEye=camera.eye;referenceCoverage=coverage;
                } else measuredFineMs+=(pipelineMs-measuredFineMs)*.125f;
            }
            // Many expensive frames in this view are full-resolution contour
            // fallbacks. Counting several matching GPU results is sufficient.
            const int slowLimit=dryCumulus && measuredFineMs>=18.f ? 10 : 24;
            if(slow>=slowLimit) {
                coarseSamples=0;
                if(sinceRestore>0)failedRestores=std::min(2,failedRestores+1);
                coarse=true;slow=0;settle=8;headroom=0;frontDeferrals=0;recoveryStartRain=-1.f;
            }
            return;
        }
        // Returning from 1/3 to 1/2 makes 2.25 times as many trace pixels.
        // Leave margin for reconstruction cost and the actual camera motion.
        float predictedHalf=totalMs+1.25f*traceMs;
        // Learn both the trace and the native reconstruction cost. As the
        // current sky becomes cheaper (or GPU throughput changes) this estimate
        // falls with the actual coarse GPU cost and the fine setting can return.
        if(measuredFineMs>0.f && dryCumulus) {
            if(coarseSamples<8) {
                ++coarseSamples;
                referenceCoarseMs=coarseSamples==1 ? pipelineMs :
                    referenceCoarseMs+(pipelineMs-referenceCoarseMs)/float(coarseSamples);
            }
            if(referenceCoarseMs>1.f) {
                float estimatedFineMs=measuredFineMs*pipelineMs/referenceCoarseMs;
                predictedHalf=std::max(predictedHalf,totalMs-pipelineMs+estimatedFineMs);
            }
        }
        const float recoveryLimit=target60 ? 10.5f : 26.f-2.f*float(failedRestores);
        if(headroom==0)recoveryStartRain=autoDeck?rain:-1.f;
        if(!autoDeck)recoveryStartRain=-1.f;
        const bool deckHasHeadroom=!autoDeck || predictedHalf<20.f || pipelineMs+1.25f*traceMs<9.f;
        headroom=predictedHalf<recoveryLimit && deckHasHeadroom ? headroom+1 : std::max(0,headroom-6);
        if(headroom>=180) {
            // A growing front can make native contour reconstruction expensive at half resolution.
            // Recheck genuine GPU headroom after the local precipitation has had time to settle.
            if(frontDeferrals<3 && recoveryStartRain>=0.f && rain>=.30f && rain<.65f &&
                rain-recoveryStartRain>=.06f) {
                ++frontDeferrals;headroom=0;return;
            }
            coarse=false;headroom=0;settle=8;sinceRestore=180;
        }
    }
};
inline DeckCloudPressure deckPressure;
inline bool thirdResolution=false;
inline void UpdateVisibilityBudget(float eyeHeight,float highestViewRayY)
{
    const bool supported=g_game.debugCloudVisibilityOptimization && g_game.debugCloudMetricAltitude &&
        CloudMaterial::TowerCumulus() && !g_game.debugCloudRawAtmosphere && g_game.debugCloudDiagnosticView==0 &&
        g_game.debugCloudMorphologyView==0 && !(CloudBrush::enabled && CloudBrush::layout && CloudBrush::layout->hasEdits);
    const float rain=g_game.localEnvironment.initialized?g_game.localEnvironment.rain.precipitation:0.0f;
    // A wider exit threshold avoids reallocating the history on camera bob or
    // small weather changes. Both modes integrate the same physical volume.
    // Near a dry horizon, coarse cloud samples expose a regular pattern in
    // distant towers while the camera moves. Use the actual corner rays:
    // enter only when even the highest one slopes at least 12 degrees down,
    // leave at 8 degrees to keep small pitch/roll oscillations from toggling.
    const bool descendingView=eyeHeight>(thirdResolution?205.0f:240.0f) &&
        highestViewRayY<(thirdResolution?-.1391731f:-.2079117f);
    // Above the low cloud deck, its small, distant silhouettes require the
    // original spatial sampling. Exit before reaching the 7.2 km ice sheet.
    const float upperHeight=(thirdResolution?6000.f:5700.f)*PirateCloudAltitude::WorldUnitsPerMetre;
    // The flying colossus crosses the cloud layer at speed. At 1/2 resolution
    // its in-cloud views measured ~100 ms of cloud GPU on an RTX 5060, and the
    // pressure controller below resets whenever the view dips into the
    // descending range, so it kept returning to 1/2 for seconds at a time.
    const bool ravagerFlight=RenderSampling::ravagerFlightThirdCloud && PirateSkyRavager::OwnsPlayer();
    thirdResolution=supported && eyeHeight<upperHeight &&
        (descendingView || ravagerFlight || rain>(thirdResolution?.52f:.65f));
    // A low sun can make even broken cloud expensive from deck height.
    // The existing GPU pressure test still controls the resolution change.
    const auto& environment=g_game.localEnvironment;
    const float cover=environment.field.coverage;
    const bool stay=deckPressure.eligible;
    const bool wetSky=cover>=(stay?.37f:.41f) || (cover>=(stay?.22f:.25f) &&
        (rain>=(stay?.09f:.12f) || environment.fog.nearSurfaceDensity>=(stay?.25f:.30f)));
    const bool voyageBanks=CloudMaterial::lastUploaded.middleShape.w>.5f;
    // The scattered voyage sunset has 24% coverage; allow for UNORM field
    // quantization at that boundary. Automatic weather can show a distant
    // front even with clear air at the ship. GPU timings still decide when
    // to change resolution and the existing recovery hysteresis applies.
    const bool sunsetBanks=voyageBanks &&
        lightingHistoryValid && lastLighting.ambientBottom.w>(stay?.10f:.18f) &&
        cover>=(stay?.19f:.23f);
    const bool regionalHorizon=voyageBanks && !g_game.debugWeatherManual &&
        g_game.debugWeatherPresetWeights[0]>.99f && highestViewRayY<.74f;
    const bool belowClouds=eyeHeight>=0.f && eyeHeight<(stay?112.f:90.f)*PirateCloudAltitude::WorldUnitsPerMetre;
    // Looking across the low deck from the air can show many more lit
    // groups than looking up from a ship. Limit this to near-horizontal
    // flight below the high ice, with the same measured GPU budget.
    const bool lowCloudFlight=voyageBanks &&
        eyeHeight>=(stay?260.f:320.f)*PirateCloudAltitude::WorldUnitsPerMetre &&
        eyeHeight<(stay?2350.f:2150.f)*PirateCloudAltitude::WorldUnitsPerMetre &&
        highestViewRayY>(stay?.03f:.08f) && highestViewRayY<(stay?.70f:.62f);
    const bool canAdapt=supported && !thirdResolution && environment.initialized &&
        (!RenderSampling::HalfCloudBelow900Enabled() || SceneRenderHeight()>=900u) &&
        ((belowClouds && (wetSky || sunsetBanks || regionalHorizon)) || lowCloudFlight) &&
        g_game.scene==SceneKind::WorldMap && !g_townVisualLab.enabled && !TownPerformanceFeatureScope() &&
        g_game.debugVolumetricCloudsEnabled && g_game.debugCloudTemporalEnabled && g_game.debugCloudEdgeAA &&
        PirateGraphics::showcase.clouds && PirateGraphics::showcase.atmosphere &&
        CloudComparison::resolutionOverride==0 && !(g_townGameplayTestActive && TestOverrideActive());
    const auto& samples=g_game.debugOceanGpuPassTimings;
    const auto& whole=samples[static_cast<size_t>(OceanGpuPass::FrameTotal)];
    const auto& cloud=samples[static_cast<size_t>(OceanGpuPass::CloudPipeline)];
    const auto& trace=samples[static_cast<size_t>(OceanGpuPass::CloudVolumeDensitySun)];
    const bool fresh=whole.hasTiming && whole.executed && cloud.hasTiming && cloud.executed &&
        trace.hasTiming && trace.executed && whole.sourceFrame!=0 &&
        whole.sourceFrame==cloud.sourceFrame && whole.sourceFrame==trace.sourceFrame &&
        std::isfinite(whole.ms) && std::isfinite(cloud.ms) && std::isfinite(trace.ms);
    const bool autoDeck=voyageBanks && !g_game.debugWeatherManual && g_game.debugWeatherPreset==0 &&
        g_game.debugWeatherPresetWeights[0]==1.f && g_game.debugWeatherPresetTransitionAlpha==1.f &&
        !PirateVoyage::authoredAtmosphere && !FeatherWeather::Active() &&
        !PirateSkyRavager::OwnsPlayer() && !PirateColossusTest::OwnsPlayer() &&
        (g_game.mode==PlayerMode::ShipSteering || (g_game.mode==PlayerMode::DeckWalk && g_game.shipArea==ShipArea::Deck)) &&
        eyeHeight>=0.f && eyeHeight<35.f*PirateCloudAltitude::WorldUnitsPerMetre;
    const bool dryCumulus=voyageBanks && belowClouds && !g_game.debugWeatherManual &&
        (g_game.debugWeatherPreset==0 || g_game.debugWeatherPreset==8) && !PirateVoyage::authoredAtmosphere &&
        !FeatherWeather::Active() && !sunsetBanks && lastLighting.direction.y>.20f &&
        lastLighting.direction.w<.5f && rain<.04f && cover>.22f && cover<.72f && environment.field.moisture<.75f;
    deckPressure.Observe(canAdapt,g_game.worldSeed,whole.sourceFrame,fresh,whole.ms,cloud.ms,trace.ms,autoDeck,rain,
        dryCumulus,cover);
}
inline unsigned RequestedDivisor()
{
    if(CloudComparison::resolutionOverride==1||CloudComparison::resolutionOverride==2)
        return static_cast<unsigned>(CloudComparison::resolutionOverride);
    if (TestOverrideActive())
    {
        wchar_t value[8]{}; GetEnvironmentVariableW(L"PIRATEDX_CLOUD_VOLUME_DIVISOR",value,8);
        return static_cast<unsigned>(value[0]-L'0');
    }
    const bool performanceScope=TownPerformanceFeatureScope();
    if(Frame45::plan.on && Frame45::plan.grid!=0u && !performanceScope &&
        g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap &&
        !PirateTownContent::Enabled() && !PiratePerformanceSuite::Active())
        return Frame45::plan.grid;
    const unsigned original=PirateRender::ResolveOriginalCloudVolumeDivisorAfterScopeCpu(
        performanceScope,performanceScope?TownShadowRequestedQuality():0,g_game.townCloudPrecision);
    // Below a 900-line scene the 1/3 grid becomes too coarse (720p gives 240
    // rows). Half of 810p or 720p traces no more pixels than a third of 1080p
    // and keeps the native contour correction. The flying colossus keeps its
    // fixed 1/3 setting.
    const bool ravagerFlight=RenderSampling::ravagerFlightThirdCloud && PirateSkyRavager::OwnsPlayer();
    // Use the voyage bank's temporally interleaved reconstruction throughout
    // the island. Stay on one grid when panning past the trees and skyline.
    if(PiratePrologue::Anchorage::shore() && !performanceScope && original==2 &&
       g_game.debugCloudVisibilityOptimization && g_game.debugCloudMetricAltitude &&
       g_game.debugCloudTemporalEnabled && g_game.debugCloudEdgeAA && bankInterleave &&
       RenderSampling::ThirdCloudInterleaveEnabled() && CloudMaterial::TowerCumulus() &&
       g_game.debugCloudDiagnosticView==0 && !g_game.debugCloudRawAtmosphere &&
       g_game.debugCloudMorphologyView==0 && !g_game.debugWeatherManual &&
       !(CloudBrush::enabled && CloudBrush::layout && CloudBrush::layout->hasEdits))return 3u;
    const bool squall=PiratePrologue::Active() && (PiratePrologue::Stage()==5 || PiratePrologue::Stage()==6);
    const bool inMaelstrom=PiratePrologue::Active() && PiratePrologue::Stage()==7 &&
        !TownEnvironmentFlag(L"PIRATEDX_STUDIO_HALF_CLOUD",false);
    const bool coarseScene=!squall && !inMaelstrom && RenderSampling::HalfCloudBelow900Enabled() && SceneRenderHeight()<900u && !ravagerFlight;
    return !performanceScope && original==2 && !coarseScene && (thirdResolution || deckPressure.coarse) ? 3u : original;
}
inline bool MakeTarget(Target& target, DXGI_FORMAT format, UINT w, UINT h, bool mipChain=false)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=w; desc.Height=h; desc.MipLevels=mipChain?0:1; desc.ArraySize=1;
    desc.MiscFlags=mipChain?D3D11_RESOURCE_MISC_GENERATE_MIPS:0;
    desc.Format=format; desc.SampleDesc.Count=1; desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    Target next;
    if (FAILED(g_renderer.device->CreateTexture2D(&desc,nullptr,&next.texture)) ||
        FAILED(g_renderer.device->CreateRenderTargetView(next.texture.Get(),nullptr,&next.rtv)) ||
        FAILED(g_renderer.device->CreateShaderResourceView(next.texture.Get(),nullptr,&next.srv))) return false;
    target=std::move(next); return true;
}
// Published only after an active world-water draw. Its lifetime is
// independent of the low-resolution cloud targets and their history.
inline Target seaFlux;
inline bool seaFluxLive=false;
inline bool BeginSeaFlux()
{
    const UINT w=SceneRenderWidth(),h=SceneRenderHeight();
    D3D11_TEXTURE2D_DESC desc{};
    if(seaFlux.texture)seaFlux.texture->GetDesc(&desc);
    if(desc.Width!=w || desc.Height!=h)
        if(!MakeTarget(seaFlux,DXGI_FORMAT_R16G16B16A16_FLOAT,w,h))return false;
    const float clear[4]={};
    g_renderer.context->ClearRenderTargetView(seaFlux.rtv.Get(),clear);
    return true;
}
inline std::array<Target,2> current;
inline Target weatherTransfer,weatherDepth,distantIce;
// Scene-resolution (3x trace size) 1/3 rebuild history: optics and metadata.
inline std::array<std::array<Target,2>,2> interleaveHistory;
inline int interleaveRead=0;
inline bool interleaveValid=false,interleaveActive=false;
inline std::array<std::array<Target,2>,2> history;
inline ComPtr<ID3D11ShaderResourceView> baseNoise, detailNoise, planeNoise, heightNoise;
inline ComPtr<ID3D11SamplerState> sampler;
inline ComPtr<ID3D11PixelShader> temporal;
inline ComPtr<ID3D11Buffer> samplingBuffer;
// Three whole b10 registers. The first two retain their original offsets.
inline std::array<float,12> samplingConstants{};
static_assert(sizeof(samplingConstants)==3*16);
inline bool samplingUploaded=false;
inline XMFLOAT2 historyJitter{};
inline UINT width=0, height=0;
inline int readIndex=0;
inline bool valid=false, effective=false, accepted=false;
inline const char* status="not_initialized";
inline uint64_t cuts=0;

inline void ReleaseSizeResources()
{
    current={}; history={}; weatherTransfer={}; weatherDepth={}; distantIce={};
    interleaveHistory={}; interleaveRead=0; interleaveValid=false; interleaveActive=false;
    width=height=0; readIndex=0; valid=false; effective=false; accepted=false;
    historyJitter={};
}
inline void ApplyResolutionChange()
{
    const unsigned requested=RequestedDivisor();
    if(requested==divisor&&appliedOverride==CloudComparison::resolutionOverride)return;
    ID3D11ShaderResourceView* empty[2]{};
    g_renderer.context->PSSetShaderResources(7,2,empty);
    g_renderer.context->PSSetShaderResources(12,2,empty);
    ReleaseSizeResources();divisor=requested;appliedOverride=CloudComparison::resolutionOverride;lightingHistoryValid=false;
    g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
}
inline void LoadNoise(const wchar_t* filename, UINT expectedSize, ComPtr<ID3D11ShaderResourceView>& srv)
{
    wchar_t module[32768]{};
    const DWORD length=GetModuleFileNameW(nullptr,module,static_cast<DWORD>(std::size(module)));
    if (!length || length>=std::size(module)) throw std::runtime_error("Cloud volume executable path unavailable");
    const auto source=PirateRender::OriginalCloudNoiseCpu::Load(
        std::filesystem::path(module).parent_path()/L"cloud_noise"/filename,expectedSize);
    auto original=PirateRender::CreateOriginalCloudNoiseTextureDx11(
        g_renderer.device.Get(),g_renderer.context.Get(),*source);
    srv=std::move(original.srv);
}
inline void Initialize(ID3DBlob* trace, ID3DBlob* composite, ID3DBlob* blob, ID3DBlob* sharedNative)
{
    seaFlux={};seaFluxLive=false;
    deckPressure={};
    {
        // Launch-time choice of the coarse-cloud mode for same-view comparisons; F1 can still change it.
        wchar_t mode[4]{};
        if(GetEnvironmentVariableW(L"PIRATEDX_THIRD_CLOUD_MODE",mode,4)==1 && mode[0]>=L'0' && mode[0]<=L'3')
            RenderSampling::thirdCloudMode=mode[0]-L'0';
        if(GetEnvironmentVariableW(L"PIRATEDX_CLOUD_HISTORY_MOVING",mode,4)==1 && (mode[0]==L'0' || mode[0]==L'1'))
            RenderSampling::cloudHistoryWhileMoving=mode[0]==L'1';
    }
    InitializeLighting();
    OctaAtlas::Reset();
    CloudMaterial::Initialize();
    CloudBrushGpu::Initialize();
    ReleaseSizeResources(); baseNoise.Reset(); detailNoise.Reset(); planeNoise.Reset(); heightNoise.Reset(); temporal.Reset(); sampler.Reset();
    traceShader.Reset(); compositeShader.Reset(); sharedNativeCompositeShader.Reset();
    voyageFarSunTransmission={};towerSurfaceTransmission={};seaCloudProbe={};seaCloudFiltered={};seaCloudProbeValid=false;surfaceSunValid=false;
    samplingBuffer.Reset();samplingConstants={};samplingUploaded=false;historyJitter={};
    D3D11_BUFFER_DESC samplingDesc{};
    samplingDesc.ByteWidth=sizeof(samplingConstants);samplingDesc.Usage=D3D11_USAGE_DEFAULT;
    samplingDesc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if(FAILED(g_renderer.device->CreateBuffer(&samplingDesc,nullptr,&samplingBuffer)))
        throw std::runtime_error("Cloud sampling constant buffer creation failed");
    if (!trace || !composite ||
        FAILED(g_renderer.device->CreatePixelShader(trace->GetBufferPointer(),trace->GetBufferSize(),nullptr,&traceShader)) ||
        FAILED(g_renderer.device->CreatePixelShader(composite->GetBufferPointer(),composite->GetBufferSize(),nullptr,&compositeShader)))
        throw std::runtime_error("Cloud volume trace/composite shader creation failed");
    // An unavailable trial shader must leave the accepted composite usable.
    if(sharedNative && FAILED(g_renderer.device->CreatePixelShader(sharedNative->GetBufferPointer(),
        sharedNative->GetBufferSize(),nullptr,&sharedNativeCompositeShader)))sharedNativeCompositeShader.Reset();
    LoadNoise(L"base.cvn",64,baseNoise); LoadNoise(L"detail.cvn",32,detailNoise); // Cirrus and discharge light.
    planeNoise=PirateCloudField::UploadMap(g_renderer.device.Get(),g_renderer.context.Get(),*PirateCloudField::LoadMap(L"plane.c2n"));
    heightNoise=PirateCloudField::UploadMap(g_renderer.device.Get(),g_renderer.context.Get(),*PirateCloudField::LoadMap(L"height.c2n"));
    D3D11_SAMPLER_DESC desc{};
    desc.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    desc.AddressU=desc.AddressV=desc.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;
    desc.MaxLOD=D3D11_FLOAT32_MAX;
    if (FAILED(g_renderer.device->CreateSamplerState(&desc,&sampler)) || !blob ||
        FAILED(g_renderer.device->CreatePixelShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&temporal)))
        throw std::runtime_error("Cloud volume shader/sampler creation failed");
    LoadPublishedShaders();
    status="ready";
}
inline bool EnsureTargets()
{
    const UINT w=(SceneRenderWidth()+divisor-1)/divisor, h=(SceneRenderHeight()+divisor-1)/divisor;
    if (width==w && height==h && current[0].srv) return true;
    ReleaseSizeResources();
    // Distance moments need float32; half-float radiance/T is sufficient.
    for (int i=0;i<2;++i)
    {
        auto format=i==0 ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R32G32B32A32_FLOAT;
        if (!MakeTarget(current[i],format,w,h)) { ReleaseSizeResources(); return false; }
        for (auto& pair:history)
            if (!MakeTarget(pair[i],format,w,h)) { ReleaseSizeResources(); return false; }
    }
    width=w; height=h; return true;
}
inline bool EnsureInterleaveTargets()
{
    // One texel per scene pixel. A scene resize releases these with the trace targets.
    if(interleaveHistory[0][0].srv)return true;
    for(auto& pair:interleaveHistory)
        if(!MakeTarget(pair[0],DXGI_FORMAT_R16G16B16A16_FLOAT,SceneRenderWidth(),SceneRenderHeight()) ||
            !MakeTarget(pair[1],DXGI_FORMAT_R32G32B32A32_FLOAT,SceneRenderWidth(),SceneRenderHeight())) {
            interleaveHistory={};return false;
        }
    interleaveRead=0;interleaveValid=false;return true;
}
inline void BindSampling(bool enabled,bool historyAccepted,bool interleave=false,bool interleaveHistoryValid=false,
                         const StormOceanParams* sea=nullptr)
{
    static constexpr float offsets[4][2]={{-.25f,-.25f},{-.25f,.25f},{.25f,.25f},{.25f,-.25f}};
    const unsigned phase=static_cast<unsigned>(g_renderer.cloudTemporalFrameIndex&3u);
    XMFLOAT2 now=enabled ? XMFLOAT2{offsets[phase][0],offsets[phase][1]} : XMFLOAT2{};
    if(enabled && divisor==3) {
        constexpr int grid[9][2]={{0,0},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
        const auto* offset=grid[g_renderer.cloudTemporalFrameIndex%9u];
        now={float(offset[0])/3.0f,float(offset[1])/3.0f};
    }
    const auto previous=historyAccepted ? historyJitter : now;
    std::array<float,12> requested={now.x,now.y,previous.x,previous.y,
        interleave?1.f:0.f,interleave&&interleaveHistoryValid?1.f:0.f,0.f,0.f};
    if(sea) {
        const auto carrier=::OceanCarrierDirection();
        requested[6]=carrier.x;
        requested[7]=carrier.y;
        requested[8]=sea->swellWavelength;
        requested[9]=sea->swellSpeed;
        requested[10]=sea->swellAmplitude;
        requested[11]=sea->swellSteepness;
    }
    auto* c=g_renderer.context.Get();
    if(!samplingUploaded||samplingConstants!=requested)
    {
        samplingConstants=requested;
        c->UpdateSubresource(samplingBuffer.Get(),0,nullptr,samplingConstants.data(),0,0);
        samplingUploaded=true;
    }
    ID3D11Buffer* buffer=samplingBuffer.Get();c->PSSetConstantBuffers(10,1,&buffer);
}
inline void CaptureTowerSurfaceSun(const PostProcessConstantBuffer& cb,bool reflection=false)
{
    // An explicit, fresh diagnostic destination enables a single synchronous
    // readback; presentation and ordinary image captures do not request it.
    const auto destinationFor=[](const wchar_t* variable) {
        wchar_t path[32768]{};
        const DWORD n=GetEnvironmentVariableW(variable,path,32768);
        return n>0 && n<32768 ? std::filesystem::path(path) : std::filesystem::path{};
    };
    static const std::filesystem::path sunDestination=destinationFor(L"PIRATEDX_TOWER_SURFACE_DUMP");
    static const std::filesystem::path probeDestination=destinationFor(L"PIRATEDX_TOWER_PROBE_DUMP");
    const auto& destination=reflection?probeDestination:sunDestination;
    static bool sunCaptured=false,probeCaptured=false;
    bool& captured=reflection?probeCaptured:sunCaptured;
    if(destination.empty() || captured)return;
    captured=true;
    std::error_code ec;
    if(std::filesystem::exists(destination,ec)||ec)return;
    D3D11_TEXTURE2D_DESC desc{};
    auto* source=reflection?seaCloudProbe.texture.Get():towerSurfaceTransmission.texture.Get();
    source->GetDesc(&desc);
    desc.Usage=D3D11_USAGE_STAGING;
    desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readable;
    if(FAILED(g_renderer.device->CreateTexture2D(&desc,nullptr,&readable)))return;
    auto* context=g_renderer.context.Get();
    context->CopyResource(readable.Get(),source);
    D3D11_MAPPED_SUBRESOURCE data{};
    if(FAILED(context->Map(readable.Get(),0,D3D11_MAP_READ,0,&data)))return;
    std::ofstream output(destination,std::ios::binary);
    const auto eye=cb.cameraPositionTime;
    const auto sun=lastLighting.direction;
    output<<(reflection?"PirateDX RGBA16LE sea-cloud optics 1\n":"PirateDX F16LE sun transmission 1\n")<<desc.Width<<' '<<desc.Height<<"\n"
        <<std::setprecision(9)<<eye.x<<' '<<eye.y<<' '<<eye.z<<' '<<cb.volumetricCloudParams1.x<<' '
        <<sun.x<<' '<<sun.y<<' '<<sun.z<<"\n";
    for(UINT row=0;row<desc.Height;++row)
        output.write(reinterpret_cast<const char*>(data.pData)+row*data.RowPitch,desc.Width*(reflection?8:2));
    context->Unmap(readable.Get(),0);
}
inline void DrawTowerMap(PostProcessConstantBuffer& cb,Target& map,UINT width,UINT height)
{
    auto* c=g_renderer.context.Get();
    ComPtr<ID3D11RenderTargetView> saved[2];
    ComPtr<ID3D11DepthStencilView> savedDepth;
    ID3D11RenderTargetView* previous[2]{};
    c->OMGetRenderTargets(2,previous,savedDepth.GetAddressOf());
    for(int i=0;i<2;++i)saved[i].Attach(previous[i]);
    D3D11_VIEWPORT previousViewport{};
    UINT count=1;c->RSGetViewports(&count,&previousViewport);
    D3D11_VIEWPORT mapViewport{0,0,float(width),float(height),0,1};
    auto* rtv=map.rtv.Get();
    c->OMSetRenderTargets(1,&rtv,nullptr);c->RSSetViewports(1,&mapViewport);
    c->UpdateSubresource(g_renderer.postProcessConstants.Get(),0,nullptr,&cb,0,0);
    c->PSSetShader(SelectShader(PublishedStage::Trace,TraceFor(cb)),nullptr,0);c->DrawIndexed(6,0,0);
    c->OMSetRenderTargets(2,previous,savedDepth.Get());c->RSSetViewports(count,&previousViewport);
}
struct TowerMapWeather {
    XMFLOAT4 cloud{},layer{};
    bool CloseTo(const TowerMapWeather& drawn,float baseTolerance) const {
        // Compare to this particular map's last completed draw. The weather
        // target still invalidates both maps at its existing four-Hz cadence.
        return cloud.x==drawn.cloud.x && std::abs(cloud.y-drawn.cloud.y)<=.001f &&
            std::abs(cloud.z-drawn.cloud.z)<=.005f*std::max(std::abs(drawn.cloud.z),.001f) &&
            std::abs(cloud.w-drawn.cloud.w)<=.002f && std::abs(layer.x-drawn.layer.x)<=baseTolerance &&
            std::abs(layer.y-drawn.layer.y)<=.20f && std::abs(layer.w-drawn.layer.w)<=.002f;
    }
};
inline std::uint64_t TowerMapSceneRevision(const PostProcessConstantBuffer& cb,bool& movingWeather)
{
    static CloudMaterial::Constants previousMaterial{};
    static std::array<XMFLOAT4,5> previousOptics{};
    static std::uint64_t weather=0,world=0,cutsEpoch=0,revision=0;
    static bool previousMoving=false;
    static float previousTimeOffset=0;
    const auto material=CloudMaterial::Effective(CloudMaterial::Resolve());
    const bool voyage=material.middleShape.w>.5f;
    movingWeather=voyage && !g_game.debugWeatherManual && g_game.debugWeatherPreset==0 &&
        g_game.debugWeatherPresetWeights[0]==1.f && g_game.debugWeatherPresetTransitionAlpha==1.f;
    const XMFLOAT4 highLayer=cb.cloudHighDistanceControls.z>.5f && cb.cloudRegimeDebugParams.z>.5f
        ? XMFLOAT4{cb.cloudHighDistanceControls.x,cb.cloudHighDistanceControls.y,cb.cloudHighDistanceControls.w,cb.cloudRegimeDebugParams.w}
        : XMFLOAT4{0,0,cb.cloudHighDistanceControls.w,0};
    std::array<XMFLOAT4,5> optics{cb.volumetricCloudParams0,cb.volumetricCloudParams1,
                                       cb.renderStepControls,cb.cloudLodDistanceControls,highLayer};
    if(voyage)optics[1].z=0.f; // Instantaneous wind speed is unused by either R8 map shader.
    if(movingWeather){optics[0]={cb.volumetricCloudParams0.x,0,0,0};optics[1]={};}
    if(!revision || weather!=g_game.weatherFieldRevision || world!=g_game.worldSeed ||
       previousMoving!=movingWeather || (voyage && previousTimeOffset!=g_game.debugWeatherTimeOffset) ||
       cutsEpoch!=PirateAtmosphereCut::epoch || std::memcmp(&material,&previousMaterial,sizeof(material))!=0 ||
       std::memcmp(&optics,&previousOptics,sizeof(optics))!=0 ||
       (PirateColossusTest::RuntimeEnabled() && PirateAtmosphereCut::Read().count!=0)) {
        previousMaterial=material;previousOptics=optics;weather=g_game.weatherFieldRevision;
        previousMoving=movingWeather;previousTimeOffset=g_game.debugWeatherTimeOffset;
        world=g_game.worldSeed;cutsEpoch=PirateAtmosphereCut::epoch;++revision;
    }
    return revision;
}
inline void PrepareSeaCloudProbe(const PostProcessConstantBuffer& cb,std::uint64_t sceneRevision,bool movingWeather)
{
    if(!SeaCloudProbeEnabled() || !traceShader || cb.volumetricCloudParams0.x<.0001f ||
        cb.cloudDiagnosticParams.x!=0) {seaCloudProbeValid=false;return;}
    constexpr UINT width=98,height=50; // 96 x 48 equal-solid-angle texels plus a border.
    static float lastTime=0;
    static LightingConstants previousLight{};
    static TowerMapWeather drawnWeather{};
    static std::uint64_t revision=0;
    const auto& ship=g_game.shipPosition;
    const auto eye=cb.cameraPositionTime;
    bool nearShip=std::hypot(eye.x-ship.x,eye.z-ship.z)<900.0f;
    float x=nearShip?ship.x:eye.x,z=nearShip?ship.z:eye.z;
    XMFLOAT3 origin{std::floor(x/32.0f+.5f)*32.0f,0,std::floor(z/32.0f+.5f)*32.0f};
    const auto material=CloudMaterial::Effective(CloudMaterial::Resolve());
    const auto clouds=cb.volumetricCloudParams1;
    const TowerMapWeather weatherNow{cb.volumetricCloudParams0,clouds};
    if(seaCloudProbeValid && seaCloudProbeWorld==g_game.worldSeed &&
       origin.x==seaCloudProbeOrigin.x && origin.z==seaCloudProbeOrigin.z &&
       cb.cameraPositionTime.w>=lastTime && cb.cameraPositionTime.w-lastTime<.065f &&
       revision==sceneRevision && (!movingWeather || weatherNow.CloseTo(drawnWeather,.50f)) &&
       LightingDistance(previousLight,lastLighting)<.015f)return;
    if(!seaCloudProbe.srv && !MakeTarget(seaCloudProbe,DXGI_FORMAT_R16G16B16A16_FLOAT,width,height)) {
        seaCloudProbeValid=false;return;
    }
    if(!seaCloudFiltered.srv && !MakeTarget(seaCloudFiltered,DXGI_FORMAT_R16G16B16A16_FLOAT,width-2,height-2,true)) {
        seaCloudProbeValid=false;return;
    }
    PostProcessConstantBuffer sky=cb;
    sky.cameraPositionTime={origin.x,origin.y,origin.z,cb.cameraPositionTime.w};
    sky.cloudRegimeDebugParams.y=-21.0f;sky.temporalParams0.w=0;
    ID3D11ShaderResourceView* empty=nullptr;g_renderer.context->PSSetShaderResources(18,1,&empty);
    {
        RenderStageTiming::GpuScope timing(OceanGpuPass::ProbeTrace);
        DrawTowerMap(sky,seaCloudProbe,width,height);
    }
    // Strip the diagnostic border so every mip covers a full periodic azimuth.
    // Filter premultiplied in-scattering and transmission together.
    const D3D11_BOX inner{1,1,0,width-1,height-1,1};
    {
        RenderStageTiming::GpuScope timing(OceanGpuPass::ProbeMips);
        g_renderer.context->CopySubresourceRegion(seaCloudFiltered.texture.Get(),0,0,0,0,seaCloudProbe.texture.Get(),0,&inner);
        g_renderer.context->GenerateMips(seaCloudFiltered.srv.Get());
    }
    CaptureTowerSurfaceSun(sky,true);
    seaCloudProbeValid=true;seaCloudProbeWorld=g_game.worldSeed;seaCloudProbeOrigin=origin;
    seaCloudProbeReferenceHeight=clouds.x+.38f*material.unifiedGeometry.x;
    lastTime=cb.cameraPositionTime.w;previousLight=lastLighting;revision=sceneRevision;drawnWeather=weatherNow;
}
inline void PrepareTowerSurfaceSun(PostProcessConstantBuffer& cb,std::uint64_t sceneRevision,bool movingWeather)
{
    if(!CloudMaterial::TowerCumulus() || !traceShader || (CloudBrush::renderActive && !SunbreakVolumeDx11::rendering) ||
       cb.volumetricCloudParams0.x<.0001f || cb.cloudDiagnosticParams.x!=0 ||
       lastLighting.direction.w>.5f || lastLighting.direction.y<=.045f || lastLighting.direct.w<=.0001f)return;
    // Both controls belong to an isolated visual capture. Default is normal
    // surface shading; 0 captures the same tower scene with the map disabled.
    static const char requestedReview=[] {
        wchar_t value[4]{};
        const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_TOWER_SURFACE_AUDIT",value,4);
        return n==1 && value[0]==L'0'?'0':(n==1 && value[0]==L'2'?'2':'1');
    }();
    const char review=PiratePerformanceSuite::TowerSurfaceReview(requestedReview);
    if(review=='0')return;
    constexpr UINT size=96;
    if(!towerSurfaceTransmission.srv &&
       !MakeTarget(towerSurfaceTransmission,DXGI_FORMAT_R16_FLOAT,size,size))return;
    auto* c=g_renderer.context.Get();
    static std::uint64_t revision=0;
    static XMFLOAT2 center{};
    static XMFLOAT4 eye{},sun{};
    static TowerMapWeather drawnWeather{};
    const auto now=cb.cameraPositionTime,direction=lastLighting.direction;
    const float base=cb.volumetricCloudParams1.x;
    const TowerMapWeather weatherNow{cb.volumetricCloudParams0,cb.volumetricCloudParams1};
    // A base-height change can displace a low-sun shadow much further.
    // Limit displacement to one tenth of its 32-world-unit texel.
    const float baseTolerance=std::min(.50f,3.20f*direction.y);
    const XMFLOAT2 nextCenter{std::floor((now.x+direction.x*base/direction.y)/32.0f+.5f),
                              std::floor((now.z+direction.z*base/direction.y)/32.0f+.5f)};
    const bool reusable=surfaceSunValid && revision==sceneRevision &&
        (!movingWeather || weatherNow.CloseTo(drawnWeather,baseTolerance)) &&
        now.w>=eye.w && now.w-eye.w<.065f && std::abs(now.y-eye.y)<8.0f &&
        center.x==nextCenter.x && center.y==nextCenter.y &&
        std::abs(direction.x-sun.x)+std::abs(direction.y-sun.y)+std::abs(direction.z-sun.z)<.001f;
    // Independent, world-snapped 256-unit grid. Reuse it as the near field
    // advances in 32-unit increments. R8 bank shaders alone consume slot 100.
    ID3D11ShaderResourceView* farView=nullptr;
    if(bankTrace && bankComposite && CloudMaterial::lastUploaded.middleShape.w>.5f &&
       g_game.debugCloudVisibilityOptimization && !SunbreakVolumeDx11::rendering &&
       (voyageFarSunTransmission.srv || MakeTarget(voyageFarSunTransmission,DXGI_FORMAT_R16_FLOAT,64,64))) {
        static std::uint64_t farRevision=0;
        static XMFLOAT2 farCell{};
        static XMFLOAT4 farEye{},farSun{};
        static TowerMapWeather farWeather{};
        const XMFLOAT2 cell{std::floor((now.x+direction.x*base/direction.y)/256.f+.5f),
                            std::floor((now.z+direction.z*base/direction.y)/256.f+.5f)};
        const bool reuseFar=surfaceSunValid && farRevision==sceneRevision &&
            cell.x==farCell.x && cell.y==farCell.y && now.w>=farEye.w && now.w-farEye.w<.45f &&
            std::abs(now.y-farEye.y)<64.f &&
            std::abs(direction.x-farSun.x)+std::abs(direction.y-farSun.y)+std::abs(direction.z-farSun.z)<.003f &&
            (!movingWeather || weatherNow.CloseTo(farWeather,4.f*baseTolerance));
        if(!reuseFar) {
            c->PSSetShaderResources(100,1,&farView);
            cb.cloudRegimeDebugParams.y=-13.f;
            {
                RenderStageTiming::GpuScope timing(OceanGpuPass::FarCloudShadow);
                DrawTowerMap(cb,voyageFarSunTransmission,64,64);
            }
            farCell=cell;farEye=now;farSun=direction;farWeather=weatherNow;farRevision=sceneRevision;
        }
        farView=voyageFarSunTransmission.srv.Get();
    }
    c->PSSetShaderResources(100,1,&farView);
    if(!reusable) {
        ID3D11ShaderResourceView* empty=nullptr;c->PSSetShaderResources(5,1,&empty);
        cb.cloudRegimeDebugParams.y=-11.0f;
        {
            RenderStageTiming::GpuScope timing(OceanGpuPass::NearCloudShadow);
            DrawTowerMap(cb,towerSurfaceTransmission,size,size);
        }
        CaptureTowerSurfaceSun(cb);
        revision=sceneRevision;center=nextCenter;eye=now;sun=direction;surfaceSunValid=true;drawnWeather=weatherNow;
    }
    auto* srv=towerSurfaceTransmission.srv.Get();c->PSSetShaderResources(5,1,&srv);
    cb.cloudRegimeDebugParams.y=review=='2'?12.0f:11.0f;
}
// The transition is shared by all rays, the sea probe and sun map. Shift the
// per-frame copy only after both atlas SRVs are bound. F1 retains its authored
// distances, and missing resources retain the original volume range.
inline void ApplyVoyageAtlasRange(PostProcessConstantBuffer& cb)
{
    const float units=cb.cloudHighDistanceControls.w;
    if(!OctaAtlas::active || units<=0.f)return;
    auto& lod=cb.cloudLodDistanceControls;
    const float reach=std::clamp(lod.x,800.f,3000.f);
    const float fade=std::clamp(lod.y,0.f,reach-100.f);
    const float available=fade-8000.f/6.f;
    if(available<=0.f)return;
    const float clearance=(cb.volumetricCloudParams1.x-cb.cameraPositionTime.y)/units;
    const float below=SmoothStep01((clearance-90.f)/310.f);
    const float sunlight=SmoothStep01((lastLighting.direction.y-.18f)/.24f)*
        (1.f-std::clamp(lastLighting.direction.w,0.f,1.f));
    const float wet=SmoothStep01((std::max(cb.atmosphereSkyParams3.x,cb.atmosphereSkyParams3.y)-.06f)/.34f);
    const float overcast=SmoothStep01((cb.volumetricCloudParams0.y-.64f)/.26f);
    const float shift=available*below*sunlight*(1.f-std::max(wet,overcast));
    if(shift>0.f) {
        lod.x=reach-shift;
        lod.y=fade-shift;
    }
}
inline bool PrepareLayer(PostProcessConstantBuffer& cb, bool acceptHistory, bool temporalEnabled, bool lightningOnly=false)
{
    // Bind even on RAW/native/resource fallback; all cloud entries share b9.
    const bool lightingStable=BindLighting(cb);
    acceptHistory=acceptHistory && lightingStable;
    auto* c=g_renderer.context.Get();
    ID3D11ShaderResourceView* noise[]={baseNoise.Get(),detailNoise.Get()};
    ID3D11ShaderResourceView* maps[]={planeNoise.Get(),heightNoise.Get()};
    c->PSSetShaderResources(10,2,noise); c->PSSetShaderResources(14,2,maps); c->PSSetSamplers(3,1,sampler.GetAddressOf());
    StormOutflow::Bind(CloudMaterial::lastUploaded);
    const bool atlasEligible=OctaAtlas::Requested() && bankTrace && CloudMaterial::lastUploaded.middleShape.w>.5f &&
        !FeatherWeather::Active() && !SunbreakVolumeDx11::rendering && VoyageCloudParametersFor(cb,false);
    if(OctaAtlas::Bind(cb,atlasEligible)) {
        valid=false;acceptHistory=false;seaCloudProbeValid=false;surfaceSunValid=false;
        g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;historyJitter={};
    }
    ApplyVoyageAtlasRange(cb);
    if(CloudMaterial::TowerCumulus()) {
        bool movingWeather=false;
        const auto revision=TowerMapSceneRevision(cb,movingWeather);
        PrepareSeaCloudProbe(cb,revision,movingWeather);PrepareTowerSurfaceSun(cb,revision,movingWeather);
    } else {seaCloudProbeValid=false;surfaceSunValid=false;}
    effective=false; accepted=false;
    const auto nativeFallback=[&](const char* reason) {
        valid=false; status=reason;
        interleaveValid=false; interleaveActive=false;
        BindSampling(false,false);historyJitter={};
        cb.temporalParams0={0,0,0,0};
        c->UpdateSubresource(g_renderer.postProcessConstants.Get(),0,nullptr,&cb,0,0);
        return false;
    };
    const unsigned requested=RequestedDivisor();
    if (requested!=divisor) { ReleaseSizeResources(); divisor=requested; g_renderer.cloudHistoryValid=false; }
    if (divisor==1 && CloudComparison::resolutionOverride==0) { return nativeFallback("native"); }
    if (g_game.debugCloudRawAtmosphere || g_game.debugCloudDiagnosticView!=0)
    { return nativeFallback("native_diagnostic"); }
    if (!EnsureTargets()) { return nativeFallback("native_resource_fallback"); }
    if (!traceShader || !compositeShader) { return nativeFallback("native_shader_fallback"); }
    auto* frameTrace=SelectShader(PublishedStage::Trace,TraceFor(cb));
    // The voyage trace and temporal resolve share the local flash flag.
    // Unmarked paths and shader comparisons retain full-frame rejection.
    static bool previousLocal=false;
    const bool local=frameTrace && (frameTrace==bankTrace.Get() || frameTrace==bankMetricTrace.Get()) &&
        SelectShader(PublishedStage::Temporal,temporal.Get())==temporal.Get() &&
        (static_cast<int>(cb.cloudDiagnosticParams.w+.5f)&32768)!=0 &&
        g_game.debugCloudEdgeAA && temporalEnabled;
    if(local && previousLocal && lightningOnly && lightingStable)acceptHistory=true;
    previousLocal=local;
    accepted=acceptHistory && valid && temporalEnabled;
    // Without reusable curved-view history, rotating four subpixel phases
    // would move cloud edges every frame instead of accumulating antialiasing.
    // Trace a stable current phase until accumulation is safe again.
    const bool stableCurrent = PirateRender::curvedFrustumInputs.enabled && !accepted;
    const bool rotating=g_game.debugCloudEdgeAA && temporalEnabled && divisor>1 && !stableCurrent;
    // Only the voyage bank composites read the rebuilt scene-resolution optics.
    ID3D11PixelShader* rebuildComposite=UseSharedNativeTrace() ?
        SelectShader(PublishedStage::SharedComposite,SharedCompositeFor(cb)) : nullptr;
    const bool interleave=RenderSampling::ThirdCloudInterleaveEnabled() && bankInterleave && divisor==3 && rotating &&
        rebuildComposite && (rebuildComposite==bankComposite.Get() || rebuildComposite==bankFogComposite.Get()) &&
        EnsureInterleaveTargets();
    if(!interleave)interleaveValid=false;
    const bool interleaveHistoryValid=interleave && interleaveValid && accepted;
    interleaveActive=interleave;
    // Use the same packet as the hull queries and displaced water.
    // Pass velocity rather than phase. The camera and surface clocks
    // are already shared, including when the simulation is paused.
    const auto swell=g_game.stormOcean.stormIntensity>.001f ?
        g_game.stormOcean : ::ResolveStormOceanParams(cb.cameraPositionTime.w);
    BindSampling(rotating,accepted,interleave,interleaveHistoryValid,&swell);
    if (stableCurrent) cb.temporalParams0.w=0.0f;
    if (!accepted) ++cuts;
    cb.temporalParams0.y=accepted ? 1.0f : 0.0f;

    auto* frameComposite=SharedCompositeFor(cb);
    // Trace the opaque scene and low clouds at their established precision.
    // A separate field shares distant sky, rain and fog across nearby rays.
    bool cacheWeather=bankMarineTransfer && CloudMaterial::lastUploaded.middleShape.w>.5f &&
        g_game.debugCloudVisibilityOptimization && !SunbreakVolumeDx11::rendering &&
        !PirateVoyage::authoredAtmosphere && UseSharedNativeTrace() && divisor>1 &&
        cb.cloudHighDistanceControls.w>0.f && cb.cameraPositionTime.y>=0.f &&
        cb.cameraPositionTime.y<(Frame45::plan.on?float(Frame45::plan.heightCache):150.f)*cb.cloudHighDistanceControls.w &&
        // The transfer and both reconstruction footprints reject local
        // media with VoyageNearAirLight and an invalid guide sample.
        (cb.localFogControl.x<=8.f || PiratePrologue::Veil::Wake()) &&
        (frameTrace==bankTrace.Get() || frameTrace==bankMetricTrace.Get()) &&
        (frameComposite==bankComposite.Get() || frameComposite==bankFogComposite.Get());
    if(cacheWeather && !weatherTransfer.srv)
        cacheWeather=MakeTarget(weatherTransfer,DXGI_FORMAT_R16G16B16A16_FLOAT,width,height);
    if(cacheWeather && !weatherDepth.srv)
        cacheWeather=MakeTarget(weatherDepth,DXGI_FORMAT_R16G16B16A16_FLOAT,width,height);
    if(cacheWeather && !distantIce.srv)
        cacheWeather=MakeTarget(distantIce,DXGI_FORMAT_R16G16B16A16_FLOAT,width,height);
    unsigned packedWeather=static_cast<unsigned>(cb.cloudVolumeReconstructionParams.w)&~(1u<<21);
    if(cacheWeather)packedWeather|=1u<<21;
    // Diagnostics for isolated QA only. The retail cloud controls are unchanged.
    static const auto budget=[](){
        XMFLOAT2 v{};
        if(!GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",nullptr,0))return v;
        wchar_t val[64]{};
        if(GetEnvironmentVariableW(L"PIRATEDX_STUDIO_CLOUD_SAMPLES",val,63)>0){
            if(swscanf_s(val,L"%f-%f",&v.x,&v.y)==2){
                v.x=std::clamp(v.x*.01f,.5f,2.f);v.y=std::clamp(v.y*.01f,.5f,2.f);
            }else v={};
        }
        return v;
    }();
    const auto controls=cb.renderStepControls;
    const bool auditRay=budget.x>0 && PiratePrologue::Active() && PiratePrologue::Stage()>=6 && PiratePrologue::Stage()<=8;
    if(auditRay){cb.renderStepControls.y=budget.x;cb.renderStepControls.z=budget.y;}
    cb.cloudVolumeReconstructionParams={static_cast<float>(divisor),static_cast<float>(width),static_cast<float>(height),static_cast<float>(packedWeather)};
    c->UpdateSubresource(g_renderer.postProcessConstants.Get(),0,nullptr,&cb,0,0);
    ComPtr<ID3D11RenderTargetView> saved[2];
    ID3D11RenderTargetView* rawSaved[2]{};
    c->OMGetRenderTargets(2,rawSaved,nullptr);
    for(int i=0;i<2;++i) saved[i].Attach(rawSaved[i]);
    D3D11_VIEWPORT viewport{}; UINT viewportCount=1; c->RSGetViewports(&viewportCount,&viewport);
    D3D11_VIEWPORT halfViewport{0,0,static_cast<float>(width),static_cast<float>(height),0,1};
    ID3D11ShaderResourceView* nulls[4]{};
    c->PSSetShaderResources(7,2,nulls); c->PSSetShaderResources(12,2,nulls);
    if(cacheWeather)c->PSSetShaderResources(90,3,nulls);
    ID3D11RenderTargetView* targets[]={current[0].rtv.Get(),current[1].rtv.Get()};
    c->OMSetRenderTargets(2,targets,nullptr);
    c->RSSetViewports(1,&halfViewport);
    BeginOceanGpuPass(OceanGpuPass::CloudVolumeDensitySun);
    c->PSSetShader(frameTrace,nullptr,0); c->DrawIndexed(6,0,0);
    ID3D11ShaderResourceView* resolved[]={current[0].srv.Get(),current[1].srv.Get()};
    if(cacheWeather) {
        ID3D11RenderTargetView* fields[]={weatherTransfer.rtv.Get(),weatherDepth.rtv.Get(),distantIce.rtv.Get()};
        c->OMSetRenderTargets(3,fields,nullptr);
        c->PSSetShaderResources(8,1,&resolved[1]);
        c->PSSetShader(PiratePrologue::Veil::Transfer(bankMarineTransfer.Get()),nullptr,0);
        c->DrawIndexed(6,0,0);
        c->PSSetShaderResources(8,1,nulls);
    }
    EndOceanGpuPass(OceanGpuPass::CloudVolumeDensitySun,true);
    if(auditRay){
        cb.renderStepControls=controls;
        c->UpdateSubresource(g_renderer.postProcessConstants.Get(),0,nullptr,&cb,0,0);
    }
    if (temporalEnabled)
    {
        const int write=1-readIndex;
        ID3D11RenderTargetView* historyTargets[]={history[write][0].rtv.Get(),history[write][1].rtv.Get()};
        c->OMSetRenderTargets(2,historyTargets,nullptr);
        c->PSSetShaderResources(7,2,resolved);
        ID3D11ShaderResourceView* old[]={accepted?history[readIndex][0].srv.Get():nullptr,
                                      accepted?history[readIndex][1].srv.Get():nullptr};
        c->PSSetShaderResources(12,2,old);
        BeginOceanGpuPass(OceanGpuPass::CloudVolumeTemporal);
        c->PSSetShader(SelectShader(PublishedStage::Temporal,temporal.Get()),nullptr,0); c->DrawIndexed(6,0,0);
        EndOceanGpuPass(OceanGpuPass::CloudVolumeTemporal,true);
        c->PSSetShaderResources(7,2,nulls); c->PSSetShaderResources(12,2,nulls);
        resolved[0]=history[write][0].srv.Get(); resolved[1]=history[write][1].srv.Get();
        readIndex=write; valid=true;historyJitter={samplingConstants[0],samplingConstants[1]};
    }
    else valid=false;
    if (interleave)
    {
        // Rebuild scene-resolution optics: this frame's exact ray in each 3x3
        // block plus reprojected history, bounded by the raw neighbouring rays.
        const int write=1-interleaveRead;
        c->PSSetShaderResources(96,2,nulls);
        ID3D11RenderTargetView* rebuiltTargets[]={interleaveHistory[write][0].rtv.Get(),interleaveHistory[write][1].rtv.Get()};
        c->OMSetRenderTargets(2,rebuiltTargets,nullptr);
        D3D11_VIEWPORT sceneExtent{0,0,static_cast<float>(SceneRenderWidth()),static_cast<float>(SceneRenderHeight()),0,1};
        c->RSSetViewports(1,&sceneExtent);
        ID3D11ShaderResourceView* raw[]={current[0].srv.Get(),current[1].srv.Get()};
        c->PSSetShaderResources(7,2,raw);
        ID3D11ShaderResourceView* old[]={interleaveHistoryValid?interleaveHistory[interleaveRead][0].srv.Get():nullptr,
                                      interleaveHistoryValid?interleaveHistory[interleaveRead][1].srv.Get():nullptr};
        c->PSSetShaderResources(12,2,old);
        c->PSSetShaderResources(98,2,resolved);
        c->PSSetShader(bankInterleave.Get(),nullptr,0); c->DrawIndexed(6,0,0);
        c->PSSetShaderResources(7,2,nulls); c->PSSetShaderResources(12,2,nulls); c->PSSetShaderResources(98,2,nulls);
        interleaveRead=write; interleaveValid=true;
    }
    c->OMSetRenderTargets(2,rawSaved,nullptr); c->RSSetViewports(1,&viewport);
    c->PSSetShaderResources(7,2,resolved);
    if (interleave)
    {
        ID3D11ShaderResourceView* rebuilt[]={interleaveHistory[interleaveRead][0].srv.Get(),interleaveHistory[interleaveRead][1].srv.Get()};
        c->PSSetShaderResources(96,2,rebuilt);
    }
    if(cacheWeather) {
        ID3D11ShaderResourceView* air[]={weatherTransfer.srv.Get(),weatherDepth.srv.Get(),distantIce.srv.Get()};
        c->PSSetShaderResources(90,3,air);
    }
    effective=true; status=divisor==1 ? (accepted?"full_history":"full_current") :
        divisor==4 ? (accepted?"quarter_history":"quarter_current") :
        divisor==3 ? (accepted?"third_history":"third_current") : (accepted?"half_history":"half_current");
    return true;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",cloud_volume_schema,cloud_volume_divisor,cloud_volume_width,cloud_volume_height,cloud_volume_effective,cloud_volume_history_accepted,cloud_volume_history_cuts";
    out << ",cloud_light_source,cloud_light_intensity,cloud_light_history_cuts,cloud_height_variation";
    out << ",cloud_octa_requested,cloud_octa_active";
}
inline void WriteCsv(std::ostream& out)
{
    out << ",3," << divisor << ',' << width << ',' << height << ',' << effective << ',' << accepted << ',' << cuts;
    out << ',' << LightingLabel() << ',' << lastLighting.direct.w << ',' << lightingCuts << ',' << heightVariation;
    out << ',' << OctaAtlas::Requested() << ',' << OctaAtlas::active;
}
}
