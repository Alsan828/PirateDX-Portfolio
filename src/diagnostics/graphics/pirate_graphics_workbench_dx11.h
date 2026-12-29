#pragma once
#include "pirate_imgui_workbench.h"
#include "pirate_graphics_inspect_shader.h"
#include "rendering/ships/pirate_ship_lantern_motion.h"
#include "../../../third_party/imgui/backends/imgui_impl_dx11.h"
#include <dxgi1_4.h>
#include "pirate_graphics_showcase_ui.h"
#include "rendering/ui/pirate_leviathan_encounter_ui.h"
#include "pirate_palette_workbench_dx11.h"
#include "pirate_sampling_workbench_dx11.h"
#include "pirate_graphics_presets_ui.h"
#include "pirate_cloud_brush_ui.h"
#include "rendering/water/pirate_ocean_interaction_v2_controls.h"
#include "pirate_ocean_wave_workbench.h"
#include "pirate_rain_workbench_ui.h"
#include "diagnostics/performance/pirate_visual_equivalent_candidates_ui.h"

void SetDebugWaterRenderLook(int);
void SetDebugWeatherPreset(int);
void ShiftDebugWeatherTime(float);
void ResetDebugWeatherSliders();
void ApplyDebugWeatherSliders();
void SetDebugFogProfile(int);
void ResetDebugSunGlint();
void ToggleDebugPbrMaterials();
void ToggleDebugMaterialWear();
void ToggleDebugVolumetricClouds();
void ToggleDebugCloudTemporal();
void AddDebugItem();
void AddDebugWearableSet();
void AddDebugShipSupplies();
void ToggleDebugShipSpeed10x();
void ToggleDebugWorldTime10x();
void ToggleDebugCaptainInvincible();
void CaptureMouse(HWND, bool);

namespace PirateGraphicsDX11
{
inline bool initialized = false;
inline void PresentationControls()
{
    ImGui::BeginDisabled(PerformanceLog::Busy()||CloudComparison::running||PerformanceAbba::running);
    ImGui::Checkbox("Vertical sync (VSync)",&PirateGraphics::workbench.dx11VerticalSync);
    ImGui::EndDisabled();
    ImGui::TextDisabled("Default on. Changes apply next frame; resets to on at restart.");
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Off allows unsynchronized display when supported and may show screen tearing. Driver limits may still apply. Set before recording.");
    if(SUCCEEDED(Dx11Presentation::state.queueResult))
        ImGui::TextDisabled("Frame queue: 1 by default. Steady queue compares 3 versus 1.");
    else
        ImGui::TextDisabled("Frame queue default unavailable (0x%08X); observed: %u.",
            static_cast<unsigned>(Dx11Presentation::state.queueResult),Dx11Presentation::state.startupQueueLimit);
}
inline void CloudRenderPathControls()
{
    const bool optimized = g_game.debugCloudVisibilityOptimization;
    const bool cjk = false;
    ImGui::BeginDisabled(PirateGraphicsPresets::Busy() || CloudCutAabb::running);
    if (ImGui::RadioButton(cjk ? PirateGraphics::optimizedCloudsLabel : "Optimized clouds", optimized))
        PirateGraphicsPresets::SetCloudVisibilityOptimization(true);
    ImGui::SameLine();
    if (ImGui::RadioButton(cjk ? PirateGraphics::originalCloudsLabel : "Original clouds (R4)", !optimized))
        PirateGraphicsPresets::SetCloudVisibilityOptimization(false);
    ImGui::Checkbox("Distant octahedral clouds",&CloudVolume::OctaAtlas::Requested());
    if(CloudVolume::OctaAtlas::Requested()) {
        if(CloudVolume::OctaAtlas::error)ImGui::TextWrapped("%s",CloudVolume::OctaAtlas::error);
        else ImGui::TextDisabled("%s",CloudVolume::OctaAtlas::active ?
            "Hybrid R8 clouds active" : "Available in the optimized R8 voyage");
        if(CloudVolume::OctaAtlas::active) {
            ImGui::Checkbox("Color distant cloud families",&CloudVolume::OctaAtlas::showFamilies);
            if(CloudVolume::OctaAtlas::showFamilies)
                ImGui::TextDisabled("Orange: low growth   Green: medium   Violet: tall");
        }
    }
    ImGui::EndDisabled();
}
inline void CloudComposeControls()
{
    const bool available=CloudVolume::sharedNativeCompositeShader.Get()!=nullptr;
    ImGui::BeginDisabled(PerformanceLog::Busy()||CloudComparison::running||PerformanceAbba::running||!available);
    ImGui::Checkbox("Cloud shared native trace (default)",&PirateGraphics::workbench.cloudSharedNativeTrace);
    ImGui::EndDisabled();
    ImGui::TextDisabled(available?"Default on. Turn off for comparison with identical VSync and camera.":"Optimized shader unavailable; using compatible cloud composite.");
}
inline void CloudMaterialPercent(const char* label,float& value,float lower,float upper,const char* hint=nullptr)
{
    float percent=value*100.0f;
    if(ImGui::SliderFloat(label,&percent,lower*100.0f,upper*100.0f,"%.0f%%",ImGuiSliderFlags_AlwaysClamp))
        value=percent*.01f;
    if(hint&&ImGui::IsItemHovered())ImGui::SetTooltip("%s",hint);
}
inline void UnifiedCloudControls()
{
    if(!ImGui::TreeNodeEx("Unified low / middle clouds",ImGuiTreeNodeFlags_DefaultOpen))return;
    auto& material=CloudMaterial::settings;
    struct Control {float* value;float neutral,minimum,maximum;};
    const std::array<Control,17> controls{{
        {&material.unifiedGeometry.x,480.0f,80.0f,800.0f},
        {&material.unifiedGeometry.y,1200.0f,300.0f,4000.0f},
        {&material.unifiedGeometry.z,0.8f,0.0f,1.0f},
        {&material.unifiedGeometry.w,0.22f,0.08f,0.5f},
        {&material.unifiedHumidity.x,0.65f,0.0f,0.98f},
        {&material.unifiedHumidity.y,0.9f,0.01f,1.0f},
        {&material.unifiedHumidity.z,0.82f,0.3f,0.95f},
        {&material.unifiedHumidity.w,0.95f,0.0f,1.0f},
        {&material.unifiedShape.x,0.75f,0.0f,1.0f},
        {&material.unifiedShape.y,0.4f,0.0f,0.65f},
        {&material.unifiedShape.z,0.12f,0.02f,0.3f},
        {&material.unifiedShape.w,0.12f,0.0f,0.3f},
        {&material.shape1.w,1.0f,0.25f,4.0f},
        {&material.shape0.z,1.0f,0.0f,3.0f},
        {&material.variant.y,.65f,0.0f,1.0f},
        {&material.variant.z,.65f,0.0f,1.0f},
        {&material.variant.w,.35f,0.0f,1.0f},
    }};
    for(std::size_t i=0;i<controls.size();++i) {
        const auto& control=controls[i];ImGui::PushID(static_cast<int>(i));
        const float before=*control.value;
        if(i<2)ImGui::SliderFloat(PirateGraphics::UnifiedCloudLabel(i),control.value,control.minimum,control.maximum,"%.0f units",ImGuiSliderFlags_AlwaysClamp);
        else if(i==12||i==13)ImGui::SliderFloat(PirateGraphics::UnifiedCloudLabel(i),control.value,control.minimum,control.maximum,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        else CloudMaterialPercent(PirateGraphics::UnifiedCloudLabel(i),*control.value,control.minimum,control.maximum);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",PirateGraphics::unifiedCloudUiText[i].hint);
        ImGui::SameLine();if(ImGui::SmallButton("Reset"))*control.value=control.neutral;
        if(*control.value!=before && i==4)
            material.unifiedHumidity.y=std::max(material.unifiedHumidity.y,material.unifiedHumidity.x+.01f);
        if(*control.value!=before && i==5)
            material.unifiedHumidity.x=std::min(material.unifiedHumidity.x,material.unifiedHumidity.y-.01f);
        ImGui::PopID();
    }
    if(ImGui::Button("Reset unified cloud shape")) {
        const CloudMaterial::Constants defaults{};
        material.unifiedGeometry=defaults.unifiedGeometry;material.unifiedHumidity=defaults.unifiedHumidity;
        material.unifiedShape=defaults.unifiedShape;
        material.shape1.w=defaults.shape1.w;material.shape0.z=defaults.shape0.z;
        material.variant.y=defaults.variant.y;material.variant.z=defaults.variant.z;material.variant.w=defaults.variant.w;
    }
    ImGui::TextWrapped("Low humidity: separated clouds at varied heights. High humidity: a connected thick deck. Local weather coverage still controls cloud presence. PRESETS / A-B includes every parameter.");
    ImGui::TreePop();
}
inline void LegacyCloudControls()
{
    if(!ImGui::TreeNodeEx("Legacy low + independent middle",ImGuiTreeNodeFlags_DefaultOpen))return;
    ImGui::TextWrapped("Original 3D-noise low clouds and independent middle clouds. Each layer retains its own density and sunlight integral. Settings are separate from the unified recipe.");
    for(const auto& field:PirateGraphicsPresets::Fields()) {
        if(field.group!="Legacy cloud material")continue;
        ImGui::PushID(field.key.c_str());
        double next=field.read();bool changed=false;
        if(field.kind==PirateGraphicsPresets::Kind::Boolean) {
            bool enabled=next>=.5;changed=ImGui::Checkbox(field.label.c_str(),&enabled);next=enabled?1:0;
        } else if(field.kind==PirateGraphicsPresets::Kind::Integer) {
            int value=static_cast<int>(next);
            changed=ImGui::SliderInt(field.label.c_str(),&value,static_cast<int>(field.minimum),static_cast<int>(field.maximum));next=value;
        } else {
            float value=static_cast<float>(next);
            changed=ImGui::SliderFloat(field.label.c_str(),&value,static_cast<float>(field.minimum),static_cast<float>(field.maximum),"%.3f",ImGuiSliderFlags_AlwaysClamp);next=value;
        }
        if(changed)field.write(next);
        ImGui::SameLine();if(ImGui::SmallButton("Reset"))field.write(field.defaultValue);
        ImGui::PopID();
    }
    if(ImGui::Button("Restore legacy cloud parameters"))
        for(const auto& field:PirateGraphicsPresets::Fields())if(field.group=="Legacy cloud material")field.write(field.defaultValue);
    ImGui::TreePop();
}
inline void CloudMaterialTuningControls()
{
    if(!ImGui::CollapsingHeader("Cloud material tuning",ImGuiTreeNodeFlags_DefaultOpen))return;
    const bool busy=PerformanceLog::Busy()||CloudComparison::running||PerformanceAbba::running||CloudCutAabb::running;
    static double materialCopiedUntil=0.0;
    ImGui::Text("Current material: %s",CloudMaterial::Neutral()?"default":"tuned");
    if(busy)ImGui::TextDisabled("Material editing is locked while recording or comparing.");
    ImGui::BeginDisabled(busy);
    auto& material=CloudMaterial::settings;
    if(ImGui::Button(false?"新版：湿度连续云层":"New: humidity-driven unified clouds"))CloudMaterial::SelectLegacy(false);
    ImGui::SameLine();
    if(ImGui::Button(false?"一键回退旧版":"Revert to legacy clouds"))CloudMaterial::SelectLegacy(true);
    bool towerCumulus=CloudMaterial::TowerCumulus();
    if(ImGui::Checkbox(false?PirateGraphics::towerCumulusLabel:"Tower cumulus",&towerCumulus))
        CloudMaterial::SelectTowerCumulus(towerCumulus);
    const bool legacy=CloudMaterial::Legacy();
    const char* model=legacy?"LEGACY low + independent middle":"Unified humidity-driven";
    if(towerCumulus)model="Tower cumulus";
    ImGui::TextColored(ImVec4(.65f,.85f,1,1),"Cloud algorithm: %s",model);
    ImGui::TextWrapped("Switching preserves both parameter sets and clears cloud history. Save a named preset to keep both sets and the selected algorithm after restart.");
    if(legacy)LegacyCloudControls();
    if(!legacy) {
    UnifiedCloudControls();
    if(ImGui::TreeNodeEx("Shape / edges",ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Base shape bias",&material.shape0.x,-.15f,.15f,"%+.3f",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Positive bias shrinks the base cloud shape; negative bias fills it. Zero keeps the accepted shape.");
        CloudMaterialPercent("Base shape contrast",material.shape0.y,.5f,1.5f,"Changes the base shape's contrast around its existing boundary. 100% keeps the accepted balance.");
        CloudMaterialPercent("Edge breakup",material.shape0.w,0.0f,2.0f,"Scales medium cloud-edge lobes. Uses the same two maps with height-varying detail.");
        ImGui::SliderFloat("Erosion bias",&material.shape1.x,-.25f,.25f,"%+.3f",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Positive bias opens more fine pockets; negative bias fills them. Cloud interiors remain connected.");
        CloudMaterialPercent("Erosion strength",material.shape1.y,0.0f,2.0f,"Carves fine pockets and wisps into the cloud shell. Zero disables this erosion; edge lobes remain separately adjustable.");
        CloudMaterialPercent("Cloud density",material.shape1.z,0.0f,2.0f,"Cloud-only optical density. This does not change the weather's cloud coverage, humidity or precipitation. Zero removes this cloud optical density for inspection.");
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Light / shadow")) {
        CloudPaletteControls();
        CloudMaterialPercent("Sun shadow depth",material.lighting.x,.25f,2.0f,"Scales light extinction through the cloud. Higher values strengthen self-shadowing.");
        CloudMaterialPercent("Ambient fill",material.lighting.y,0.0f,2.0f,"Scales the existing sky and ambient fill inside clouds.");
        CloudMaterialPercent("Multiple scattering fill",material.lighting.z,0.0f,2.0f,"Scales the existing multiple-scattering fill; no extra light-ray samples are added.");
        CloudMaterialPercent("Rim focus",material.lighting.w,.5f,1.1f,"Adjusts the existing forward-scattering rim. 100% keeps the accepted lighting response.");
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Lightning light")) {
        CloudMaterialPercent("Lightning core brightness",material.lightning.x,0.0f,2.0f,"Brightness of the existing cloud-internal lightning core. Frequency is controlled separately below.");
        CloudMaterialPercent("Lightning cloud fill",material.lightning.y,0.0f,2.0f,"Brightness of the existing lightning fill inside the cloud. This does not change flash density or placement.");
        ImGui::TreePop();
    }
    } // unified controls
    if(ImGui::TreeNode("Compare material")) {
        static constexpr const char* storeLabels[]={"Store A","Store B"};
        static constexpr const char* loadLabels[]={"Load A","Load B"};
        for(std::size_t slot=0;slot<CloudMaterial::slots.size();++slot) {
            ImGui::Text("Slot %c: %s",static_cast<int>('A'+slot),CloudMaterial::slotValid[slot]?"saved":"empty");
            ImGui::SameLine();
            if(ImGui::Button(storeLabels[slot]))CloudMaterial::Store(slot);
            ImGui::SameLine();
            ImGui::BeginDisabled(!CloudMaterial::slotValid[slot]);
            if(ImGui::Button(loadLabels[slot]))CloudMaterial::Load(slot);
            ImGui::EndDisabled();
        }
        if(ImGui::Button("Clear slots"))CloudMaterial::ClearSlots();
        ImGui::TextWrapped("A/B slots keep only material values for this session. Loading does not change weather or camera. Clearing slots leaves the current material unchanged. Slots are not defaults and are not written to disk; copy JSON below to keep values after exit.");
        ImGui::TreePop();
    }
    if(ImGui::Button("Restore material only"))CloudMaterial::Reset();
    ImGui::SameLine();
    if(ImGui::Button("Copy material values")) {
        const auto text=CloudMaterial::SnapshotText();ImGui::SetClipboardText(text.c_str());
        materialCopiedUntil=ImGui::GetTime()+3.0;
    }
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Copy the current material as JSON to share or keep after exit. Session slots are not included, and defaults stay unchanged.");
    ImGui::EndDisabled();
    if(ImGui::GetTime()<materialCopiedUntil)ImGui::TextColored(ImVec4(.5f,1.0f,.6f,1.0f),"Material JSON copied.");
    ImGui::TextWrapped("Edits apply next frame and invalidate cloud history. Restore material only resets both banks and selects the new algorithm. Save named presets explicitly to keep changes.");
    ImGui::TextWrapped("Each selected recipe supplies matching view and sunlight density. Use world freeze for fixed-cloud comparisons.");
}
inline ComPtr<ID3D11VertexShader> inspectVs;
inline ComPtr<ID3D11PixelShader> inspectPs;
inline ComPtr<ID3D11Buffer> inspectConstants;
inline ComPtr<ID3D11Texture2D> previewTexture;
inline ComPtr<ID3D11RenderTargetView> previewRtv;
inline ComPtr<ID3D11ShaderResourceView> previewSrv;
inline XMFLOAT4X4 inverseViewProjection{};
inline bool cameraReady = false;
struct PickedObject
{
    bool valid = false;
    std::string group, name;
    UINT vertices = 0, indices = 0;
    XMFLOAT3 position{}, center{};
    float radius = 0;
    XMFLOAT4 surface{};
    bool authored = false, reflection = false, shadow = false, glass = false;
    std::array<bool, 3> maps{};
};
inline PickedObject picked;
inline constexpr std::array<const char*, 12> BufferNames{{"Scene color", "Main depth (raw)",
    "Normal / mask", "Water reflection", "CSM shadow array (raw)", "Weather field",
    "Cloud color", "Cloud transmittance", "Cloud history", "Near wake density",
    "Water scene copy", "Fire volume"}};
inline ID3D11ShaderResourceView* BufferView(int index)
{
    switch(index) {
    case 0: return g_renderer.postProcessSrv.Get();
    case 1: return g_renderer.depthSrv.Get();
    case 2: return g_renderer.stylizedNormalMaskSrv.Get();
    case 3: return g_renderer.waterReflectionSrv[ActiveWaterReflectionTargetIndex()].Get();
    case 4: return g_renderer.shadowDepthSrv.Get();
    case 5: return g_renderer.weatherFieldSrv.Get();
    case 6: return CloudVolume::current[0].srv.Get();
    case 7: return CloudVolume::current[1].srv.Get();
    case 8: return CloudVolume::history[CloudVolume::readIndex][0].srv.Get();
    case 9: return ShipWakeRender::resources.nearMap.srv[0].Get();
    case 10: return g_renderer.waterSceneSrv.Get();
    case 11: return g_renderer.fireVolumeSrv.Get();
    default: return nullptr;
    }
}
inline void Pick(float x, float y)
{
    picked = {};
    if (!cameraReady) return;
    const auto viewport=PirateRender::ResolveOriginalPresentationViewportCpu(
        g_renderer.width,g_renderer.height,SceneRenderWidth(),SceneRenderHeight());
    float sceneX=0,sceneY=0;
    if(!PirateRender::OriginalPresentationClientToUvCpu(x*float(g_renderer.width),
        y*float(g_renderer.height),viewport,sceneX,sceneY))return;
    x=sceneX;y=sceneY;
    const auto inverse = XMLoadFloat4x4(&inverseViewProjection);
    const auto nearPoint = XMVector3TransformCoord(XMVectorSet(2*x-1, 1-2*y, 0, 1), inverse);
    const auto farPoint = XMVector3TransformCoord(XMVectorSet(2*x-1, 1-2*y, 1, 1), inverse);
    const auto direction = XMVector3Normalize(farPoint - nearPoint);
    float nearest = FLT_MAX;
    const auto inspect = [&](const std::vector<Object>& objects, const char* group) {
        for (const auto& object : objects) {
            if (object.collisionOnly || object.firstPersonViewmodel || !AllowObject(object)) continue;
            XMFLOAT3 center{}; float radius = 0;
            if (!ObjectWorldBoundsSphere(object, center, radius)) continue;
            // Transform the ray into the source's local space. Keeping the
            // direction unnormalized preserves its distance in world units.
            XMVECTOR determinant{};
            const auto inverseWorld=XMMatrixInverse(&determinant,ObjectWorld(object));
            if(std::abs(XMVectorGetX(determinant))<1e-8f)continue;
            XMFLOAT3 origin{},ray{};
            XMStoreFloat3(&origin,XMVector3TransformCoord(nearPoint,inverseWorld));
            XMStoreFloat3(&ray,XMVector3TransformNormal(direction,inverseWorld));
            const auto& mesh=object.mesh;
            XMFLOAT3 minimum{mesh.localBoundsCenter.x-mesh.localBoundsRadius,mesh.localBoundsMinY,
                mesh.localBoundsCenter.z-mesh.localBoundsRadius};
            XMFLOAT3 maximum{mesh.localBoundsCenter.x+mesh.localBoundsRadius,mesh.localBoundsMaxY,
                mesh.localBoundsCenter.z+mesh.localBoundsRadius};
            if(mesh.authoredSurface){minimum=mesh.authoredSurface->localBoundsMinimum;maximum=mesh.authoredSurface->localBoundsMaximum;}
            float distance=0,exit=FLT_MAX;
            const float origins[]={origin.x,origin.y,origin.z},rays[]={ray.x,ray.y,ray.z};
            const float minima[]={minimum.x,minimum.y,minimum.z},maxima[]={maximum.x,maximum.y,maximum.z};
            bool hit=true;
            for(int axis=0;axis<3;++axis) {
                if(std::abs(rays[axis])<1e-7f){if(origins[axis]<minima[axis]||origins[axis]>maxima[axis])hit=false;continue;}
                float first=(minima[axis]-origins[axis])/rays[axis],last=(maxima[axis]-origins[axis])/rays[axis];
                if(first>last)std::swap(first,last);distance=std::max(distance,first);exit=std::min(exit,last);
                if(distance>exit)hit=false;
            }
            if(!hit||exit<0||distance>=nearest)continue;
            nearest = distance; picked.valid = true; picked.group = group;
            picked.name = object.mesh.authoredSurface ? object.mesh.authoredSurface->sourceName : "Procedural mesh";
            picked.vertices=object.mesh.vertexCount; picked.indices=object.mesh.indexCount;
            picked.position=object.position; picked.center=center; picked.radius=radius;
            picked.reflection=!object.excludeFromWaterReflection;
            picked.shadow=!object.directionalShadowDisabled;
            picked.authored=static_cast<bool>(object.mesh.authoredSurface);
            if (picked.authored) {
                const auto& material = *object.mesh.authoredSurface;
                picked.surface=material.surface; picked.glass=material.thinGlass;
                for (std::size_t i=0;i<3;++i) picked.maps[i]=HasAuthoredTexture(material,static_cast<std::uint32_t>(i));
            }
        }
    };
    if(PirateGraphics::showcase.staticScene)inspect(g_staticObjects,"Static scene");
    if(PirateGraphics::showcase.dynamicScene)inspect(g_dynamicObjects,"Dynamic scene");
    if(g_game.scene==SceneKind::ShipDeck)inspect(g_shipDeckObjects,"Ship deck");
    if(PirateGraphics::showcase.staticScene) for (const auto& island:g_worldIslandInstances) {
        inspect(island.objects,"Streamed island"); inspect(island.interactionObjects,"Island interaction");
    }
}
inline void Initialize()
{
    if (initialized) return;
    PirateGraphics::CreateUi(g_renderer.hwnd);
    if (!ImGui_ImplDX11_Init(g_renderer.device.Get(),g_renderer.context.Get())) {
        ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext();
        throw std::runtime_error("Graphics workbench DX11 initialization failed.");
    }
    initialized = true;
}
inline void Shutdown()
{
    CloudCutAabb::Shutdown();
    PerformanceAbba::Shutdown();
    CloudComparison::Cancel("Capture stopped during renderer shutdown; partial results retained");
    PirateGraphicsPresets::EndComparison();
    ShutdownShowcase();
    CrestSpray::Release();
    if (!initialized) return;
    ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); initialized=false;
    inspectVs.Reset();inspectPs.Reset();inspectConstants.Reset();previewSrv.Reset();previewRtv.Reset();previewTexture.Reset();
}
inline void EnsureInspectPipeline()
{
    if (!inspectVs) {
        const auto vs=CompileShader(kGraphicsInspectShader,"VSInspect","vs_5_0");
        const auto ps=CompileShader(kGraphicsInspectShader,"PSInspect","ps_5_0");
        ThrowIfFailed(g_renderer.device->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&inspectVs),"Workbench preview VS");
        ThrowIfFailed(g_renderer.device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&inspectPs),"Workbench preview PS");
        D3D11_BUFFER_DESC cb{};cb.ByteWidth=16;cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ThrowIfFailed(g_renderer.device->CreateBuffer(&cb,nullptr,&inspectConstants),"Workbench preview constants");
    }
}
inline void MakePreview(ID3D11ShaderResourceView* source, bool arrayTexture)
{
    if (!source) return;
    EnsureInspectPipeline();
    D3D11_SHADER_RESOURCE_VIEW_DESC view{};source->GetDesc(&view);
    ComPtr<ID3D11Resource> resource;source->GetResource(&resource);
    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(resource.As(&texture))) return;
    D3D11_TEXTURE2D_DESC sourceDesc{};texture->GetDesc(&sourceDesc);
    const UINT w=std::min(768u,sourceDesc.Width),h=std::max(1u,UINT(double(w)*sourceDesc.Height/sourceDesc.Width));
    D3D11_TEXTURE2D_DESC previous{};if(previewTexture)previewTexture->GetDesc(&previous);
    if (!previewTexture || previous.Width!=w || previous.Height!=h) {
        previewSrv.Reset();previewRtv.Reset();previewTexture.Reset();
        D3D11_TEXTURE2D_DESC desc{};desc.Width=w;desc.Height=h;desc.MipLevels=desc.ArraySize=1;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&previewTexture),"Workbench preview texture");
        ThrowIfFailed(g_renderer.device->CreateRenderTargetView(previewTexture.Get(),nullptr,&previewRtv),"Workbench preview target");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(previewTexture.Get(),nullptr,&previewSrv),"Workbench preview view");
    }
    auto* context=g_renderer.context.Get();
    ComPtr<ID3D11RenderTargetView> previousRtv;ComPtr<ID3D11DepthStencilView> previousDsv;
    context->OMGetRenderTargets(1,&previousRtv,&previousDsv);
    UINT viewportCount=1;D3D11_VIEWPORT previousViewport{};context->RSGetViewports(&viewportCount,&previousViewport);
    auto* rtv=previewRtv.Get();context->OMSetRenderTargets(1,&rtv,nullptr);
    const D3D11_VIEWPORT viewport{0,0,float(w),float(h),0,1};context->RSSetViewports(1,&viewport);
    const XMFLOAT4 parameters{float(PirateGraphics::workbench.channel),arrayTexture?1.f:0.f,float(PirateGraphics::workbench.cascade),0};
    context->UpdateSubresource(inspectConstants.Get(),0,nullptr,&parameters,0,0);
    auto* cb=inspectConstants.Get();context->PSSetConstantBuffers(12,1,&cb);
    auto* source2D=arrayTexture?nullptr:source;auto* sourceArray=arrayTexture?source:nullptr;
    context->PSSetShaderResources(3,1,&source2D);context->PSSetShaderResources(4,1,&sourceArray);
    context->VSSetShader(inspectVs.Get(),nullptr,0);context->PSSetShader(inspectPs.Get(),nullptr,0);
    context->IASetInputLayout(g_renderer.menuBackgroundInputLayout.Get());
    const std::array<PirateRender::UiImageVertex,6> vertices{{{{-1,1},{0,0}},{{1,1},{1,0}},{{1,-1},{1,1}},{{-1,1},{0,0}},{{1,-1},{1,1}},{{-1,-1},{0,1}}}};
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(context->Map(g_renderer.menuBackgroundVertexBuffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Workbench preview vertices");
    std::memcpy(mapped.pData,vertices.data(),sizeof(vertices));context->Unmap(g_renderer.menuBackgroundVertexBuffer.Get(),0);
    UINT stride=sizeof(PirateRender::UiImageVertex),offset=0;auto* vb=g_renderer.menuBackgroundVertexBuffer.Get();
    context->IASetVertexBuffers(0,1,&vb,&stride,&offset);context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    auto* sampler=g_renderer.linearSampler.Get();context->PSSetSamplers(1,1,&sampler);
    context->OMSetBlendState(nullptr,nullptr,0xffffffff);context->RSSetState(g_renderer.rasterState.Get());
    context->Draw(6,0);
    ID3D11ShaderResourceView* empty[2]{};context->PSSetShaderResources(3,2,empty);
    auto* restoreRtv=previousRtv.Get();context->OMSetRenderTargets(1,&restoreRtv,previousDsv.Get());context->RSSetViewports(1,&previousViewport);
}
inline void Preview(int index)
{
    auto* source=BufferView(index);
    if (!source) { ImGui::TextDisabled("Not allocated in this scene."); return; }
    ComPtr<ID3D11Resource> resource;source->GetResource(&resource);ComPtr<ID3D11Texture2D> texture;
    if(FAILED(resource.As(&texture)))return;
    D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
    ImGui::Text("%u x %u | format %u | %u mip(s) | %u layer(s)",desc.Width,desc.Height,unsigned(desc.Format),desc.MipLevels,desc.ArraySize);
    static const char* channels[]={"RGB","R","G","B","A"};
    ImGui::Combo("Channel",&PirateGraphics::workbench.channel,channels,5);
    if(index==4)ImGui::SliderInt("Cascade",&PirateGraphics::workbench.cascade,0,2);
    MakePreview(source,index==4);
    if(previewSrv) {
        const float width=std::min(ImGui::GetContentRegionAvail().x,768.0f*PirateGraphics::currentDpi);
        // Weather rows increase toward world +Z; the chart places +Z north/up.
        const ImVec2 uv0=index==5?ImVec2(0,1):ImVec2(0,0);
        const ImVec2 uv1=index==5?ImVec2(1,0):ImVec2(1,1);
        ImGui::Image((ImTextureID)(uintptr_t)previewSrv.Get(),ImVec2(width,width*desc.Height/desc.Width),uv0,uv1);
    }
    if(index==5)ImGui::TextDisabled("Map orientation: N (+Z) up, E (+X) right.");
    ImGui::TextDisabled("Raw resource view. Depth is non-linear; channel values are not color corrected.");
}
inline void PassTable()
{
    using namespace RenderStageTiming;
    ImGui::TextWrapped("Keep the view still. Compares the same near-water material with the SSR trace on and off.");
    if (Ssr::state == Ssr::State::Sampling) {
        ImGui::Text("SSR comparison: %d / %d matched groups", Ssr::groups, Ssr::groupsNeeded);
        if (ImGui::Button("Cancel comparison")) Ssr::state = Ssr::State::Idle;
    } else {
        if (PerformanceLog::ObservingCpu() || PerformanceAbba::running)
            ImGui::TextDisabled("Pause performance recording to compare SSR.");
        else if (ImGui::Button("Measure near-water SSR")) Ssr::Start();
        if (Ssr::state == Ssr::State::Complete)
            ImGui::Text("Near-water SSR estimate (on - off): %+.3f ms", Ssr::estimate);
        if (Ssr::state == Ssr::State::Incomplete)
            ImGui::TextDisabled("Insufficient matching sea draws. Retry with visible near water.");
    }
    ImGui::SeparatorText("Texture updates on CPU");
    if (ImGui::BeginTable("Texture CPU timings",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_Borders)) {
        ImGui::TableSetupColumn("Stage");ImGui::TableSetupColumn("Last CPU ms");ImGui::TableSetupColumn("CPU source frame");ImGui::TableHeadersRow();
        const char* labels[]={"Weather field pack + upload","Hull wave field incl. upload","  Hull texture submission"};
        static_assert(std::size(labels)==size_t(CpuStage::Count));
        for(size_t i=0;i<std::size(labels);++i) {
            ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(labels[i]);
            ImGui::TableNextColumn();if(cpu[i].frame)ImGui::Text("%.3f",cpu[i].ms);else ImGui::TextDisabled("No sample yet");
            ImGui::TableNextColumn();if(cpu[i].frame)ImGui::Text("%llu",(unsigned long long)cpu[i].frame);else ImGui::TextDisabled("--");
        }
        ImGui::EndTable();
    }
    struct Row { const char* name; OceanGpuPass gpu; float cpu; bool child; };
    const Row rows[]={
        {"Whole Render GPU (parent)",OceanGpuPass::FrameTotal,-1,false},
        {"Cloud pipeline incl. atmosphere (parent)",OceanGpuPass::CloudPipeline,-1,false},
        {"Shadows",OceanGpuPass::Shadow,g_game.debugPassShadowCpuMs,false},
        {"Planar reflection (parent)",OceanGpuPass::Reflection,g_game.debugPassReflectCpuMs,false},
        {"  Planar sky",OceanGpuPass::PlanarSky,-1,true},
        {"  Planar scene geometry",OceanGpuPass::PlanarScene,-1,true},
        {"Wake maps",OceanGpuPass::Wake,g_game.debugPassWakeCpuMs,false},
        {"  Wake buffer upload",OceanGpuPass::WakeBufferUpload,-1,true},
        {"  Near wake texture",OceanGpuPass::WakeNearMapDraw,-1,true},
        {"  Far wake tiles",OceanGpuPass::WakeFarMapDraw,-1,true},
        {"  Swimmer wake texture",OceanGpuPass::WakeSwimmerMapDraw,-1,true},
        {"Main sky background",OceanGpuPass::MainSky,-1,false},
        {"Sea sky probe trace",OceanGpuPass::ProbeTrace,-1,false},
        {"Sea sky probe copy + mips",OceanGpuPass::ProbeMips,-1,false},
        {"Near cloud shadow texture",OceanGpuPass::NearCloudShadow,-1,false},
        {"Far cloud shadow texture",OceanGpuPass::FarCloudShadow,-1,false},
        {"Local wave simulation",OceanGpuPass::InteractionV2,-1,false},
        {"Opaque scene",OceanGpuPass::Opaque,g_game.debugPassSceneCpuMs,false},
        {"Ocean (parent)",OceanGpuPass::Ocean,g_game.debugPassOceanCpuMs,false},
        {"  Copy (child)",OceanGpuPass::OceanCopy,-1,true},
        {"    Scene color copy",OceanGpuPass::OceanColorCopy,-1,true},
        {"    Scene depth copy",OceanGpuPass::OceanDepthCopy,-1,true},
        {"  Far (child)",OceanGpuPass::OceanFar,-1,true},
        {"  Near (child)",OceanGpuPass::OceanNear,-1,true},
        {"  Crest spray update (child)",OceanGpuPass::CrestSprayUpdate,-1,true},
        {"Shoreline",OceanGpuPass::Shoreline,g_game.debugPassShorelineCpuMs,false},
        {"Water particles",OceanGpuPass::WaterParticles,g_game.debugPassWaterParticlesCpuMs,false},
        {"  Crest spray / spindrift (child)",OceanGpuPass::CrestSprayDraw,-1,true},
        {"Transparent effects",OceanGpuPass::TransparentEffects,-1,false},
        {"Wind strokes",OceanGpuPass::WindVisual,g_game.debugWindVisualCpuMs,false},
        {"Cloud density / sun",OceanGpuPass::CloudVolumeDensitySun,-1,false},
        {"Cloud temporal",OceanGpuPass::CloudVolumeTemporal,-1,false},
        {PirateGraphics::showcase.atmosphere?"Atmosphere raymarch":"Atmosphere copy (bypass)",OceanGpuPass::AtmosphereRaymarch,-1,false},
        {"Atmosphere composite",OceanGpuPass::AtmosphereComposite,-1,false},
        {"Water visibility probe",OceanGpuPass::WaterProbe,-1,false},
        {"Ladder deform",OceanGpuPass::LadderDeform,-1,false}};
    if(ImGui::BeginTable("Pass timings",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_Borders|ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Stage");ImGui::TableSetupColumn("CPU ms");ImGui::TableSetupColumn("GPU ms");ImGui::TableSetupColumn("GPU source frame");ImGui::TableSetupColumn("Status");ImGui::TableHeadersRow();
        for(const auto& row:rows) {
            const auto& t=g_game.debugOceanGpuPassTimings[static_cast<std::size_t>(row.gpu)];
            ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(row.name);
            ImGui::TableNextColumn();if(row.cpu>=0)ImGui::Text("%.3f",row.cpu);else ImGui::TextDisabled("Not collected");
            ImGui::TableNextColumn();if(t.hasResult&&t.executed&&t.hasTiming)ImGui::Text("%.3f",t.ms);
            else if(!t.executed && t.lastMeasuredFrame) ImGui::TextDisabled("Last %.3f (#%llu)",t.lastMeasuredMs,(unsigned long long)t.lastMeasuredFrame);
            else ImGui::TextDisabled("--");
            ImGui::TableNextColumn();if(t.hasResult)ImGui::Text("%llu",static_cast<unsigned long long>(t.sourceFrame));else ImGui::TextDisabled("--");
            ImGui::TableNextColumn();ImGui::TextUnformatted(!t.hasResult?"Pending":!t.executed?"Skipped":!t.hasTiming?"Invalid query":row.child?"Child interval":"Measured");
        }ImGui::EndTable();
    }
    ImGui::TextWrapped("CPU values describe submission work. GPU results arrive asynchronously and retain their source frame. Parent and child intervals must not be added together. Whole Render GPU covers resource updates through HUD/tools; excludes Present/VSync and CPU simulation.");
}
inline void HelmInputDiagnostics()
{
    ImGui::SeparatorText("Gameplay / helm input");
    const char* blocked=HelmInputBlockReason();
    ImGui::Text("Input owner: %s",blocked?blocked:"gameplay");
    ImGui::Text("Helm raw W/A/S/D/Space: %u%u%u%u%u | accepted: %u%u%u%u%u",
        (PirateGraphics::helmPhysicalKeys>>0)&1u,(PirateGraphics::helmPhysicalKeys>>1)&1u,
        (PirateGraphics::helmPhysicalKeys>>2)&1u,(PirateGraphics::helmPhysicalKeys>>3)&1u,(PirateGraphics::helmPhysicalKeys>>4)&1u,
        (PirateGraphics::helmGameKeys>>0)&1u,(PirateGraphics::helmGameKeys>>1)&1u,
        (PirateGraphics::helmGameKeys>>2)&1u,(PirateGraphics::helmGameKeys>>3)&1u,(PirateGraphics::helmGameKeys>>4)&1u);
    ImGui::Text("Throttle %.1f | rudder %.1f | simulation dt %.4f | %s",
        PirateGraphics::helmThrottle,PirateGraphics::helmRudder,PirateGraphics::helmDt,PirateGraphics::helmDriveBlock);
    ImGui::Text("Helm consumed this frame: %s",PirateGraphics::helmConsumedThisFrame?"yes":"no");
    ImGui::Text("Sail %.0f%% | anchor %.0f%% | forward speed %.2f",
        ShipSailOpenFactor()*100,g_game.shipAnchorDrop*100,g_game.shipSpeed);
    if(ImGui::Button("Return to gameplay controls"))PirateGraphics::returnGameplayInputRequested=true;
    ImGui::TextWrapped("This closes inspection, exits free camera and unfreezes diagnostic time. It preserves gameplay menus, helm mode, sails, collisions and saves. F2 shows accepted input while F1 is closed.");
}
inline void Overview()
{
    ImGui::Text("Active backend: Direct3D 11");
    PresentationControls();
    PerformanceLog::DrawUi();
    HelmInputDiagnostics();
    ImGui::Text("Viewport: %u x %u physical pixels",g_renderer.width,g_renderer.height);
    ImGui::Text("Ocean quality: %s",g_game.debugOceanQuality==0?"High":g_game.debugOceanQuality==1?"Medium":"Low");
    ImGui::Text("Town geometry: %s | buildings %zu | baked atlas %.1f MiB",
        g_goldenwakeWorld.loaded?"loaded (test scene)":"unloaded",g_goldenwakeWorld.buildings.size(),
        double(TownBakedLighting::textureBytes)/(1024.0*1024.0));
    ImGui::Text("Production island building budget: %u",PirateTownContent::MaxBuildingsPerIsland);
    ImGui::Text("Scene: %s | Frame interval: %.2f ms | %.1f FPS",g_game.scene==SceneKind::WorldMap?"World map":"Local",g_game.debugFrameTimeMs,g_game.debugFps);
    ImGui::Text("CPU simulation %.3f ms | render + Present %.3f ms",g_game.debugSysUpdateGameCpuMs,g_game.debugSysRenderCpuMs);
    ComPtr<IDXGIDevice> dxgi;ComPtr<IDXGIAdapter> adapter;
    if(SUCCEEDED(g_renderer.device.As(&dxgi))&&SUCCEEDED(dxgi->GetAdapter(&adapter))) {
        DXGI_ADAPTER_DESC desc{};adapter->GetDesc(&desc);
        char name[256]{};WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,name,sizeof(name),nullptr,nullptr);ImGui::Text("Adapter: %s",name);
    }
    ImGui::Text("Debug layer: %s",(g_renderer.device->GetCreationFlags()&D3D11_CREATE_DEVICE_DEBUG)?"Enabled":"Disabled");
    ImGui::SeparatorText("Rendering techniques");
    ImGui::BulletText("Three-cascade directional shadows; authored and procedural geometry");
    ImGui::BulletText("Tessellated ocean, scene reflection, shoreline, persistent wake maps");
    ImGui::BulletText("Weather-driven volumetric clouds and temporal reconstruction");
    ImGui::BulletText("Streaming islands, HLOD and authored material texture registries");
    ImGui::TextWrapped("This workbench inspects the main game's actual Direct3D 11 device and rendering resources. F1 closes the panel; Camera returns control to the original gameplay view.");
    PirateGraphics::FramePlot();
}
inline void Lighting()
{
    if(ImGui::CollapsingHeader("Lens flare",ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::BeginDisabled(PirateGraphicsPresets::Busy());
        auto& flare=LensFlare::settings;
        ImGui::Checkbox("Lens flare enabled",&flare.enabled);
        ImGui::BeginDisabled(!flare.enabled);
        ImGui::SliderFloat("Flare intensity",&flare.intensity,0,5,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Flare ghost size",&flare.ghostSize,.25f,3,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Flare color strength",&flare.colorStrength,0,2,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Sun glare strength",&flare.glareStrength,0,3,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Rainbow ring strength",&flare.ringStrength,0,3,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        ImGui::EndDisabled();
        if(ImGui::Button("Restore lens flare defaults"))flare={};
        ImGui::TextWrapped("Colored lens ghosts follow the sun and fade with cloud and scene occlusion. Sun glint controls reflections on the sea. A/B slots and named visual presets include these lens settings.");
        ImGui::EndDisabled();
    }
    ImGui::Checkbox("Scene lighting",&g_game.debugSceneLightingEnabled);
    ImGui::SameLine();ImGui::Checkbox("Directional shadows",&g_game.debugSceneShadowsEnabled);
    bool pbr=g_game.debugPbrMaterialsEnabled;if(ImGui::Checkbox("PBR materials",&pbr))ToggleDebugPbrMaterials();
    ImGui::SameLine();bool wear=g_game.debugMaterialWearEnabled;if(ImGui::Checkbox("Material wear",&wear))ToggleDebugMaterialWear();
    ImGui::SliderFloat("Night darkness",&g_game.debugNightDarkness,0.1f,4.0f);
    if(ImGui::CollapsingHeader("Ship lanterns",ImGuiTreeNodeFlags_DefaultOpen)) {
        auto& lamps=ShipLanternTuning::settings;
        constexpr float oneX = ShipLanternTuning::kIntensityAtOneX;
        constexpr float maxIntensity = ShipLanternTuning::kMaxIntensity;
        float lampBrightness = lamps.intensity / oneX;
        if (ImGui::SliderFloat("Ship lamp brightness", &lampBrightness, 0.0f, maxIntensity / oneX,
            "%.2fx", ImGuiSliderFlags_AlwaysClamp))
            lamps.intensity = std::clamp(lampBrightness * oneX, 0.0f, maxIntensity);
        ImGui::Checkbox("Bow lantern swing",&lamps.swingEnabled);
        ImGui::SliderFloat("Bow swing amplitude",&lamps.swingDegrees,0.0f,24.0f,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Bow swing speed",&lamps.swingSpeed,.25f,2.0f,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::Button("Restore ship lantern defaults"))lamps=ShipLanternTuning::Settings{};
        ImGui::TextWrapped("Brightness scales the ship lamps. The bow lantern swings around its upper hanger; its light follows the lamp.");
    }
    ImGui::Text("CSM ready: %s | %u cascades | map %u",ShadowCSM::ready?"yes":"no",3u,ShadowCSM::kSize);
    if(ImGui::TreeNode("Shadow map inspection")){Preview(4);ImGui::TreePop();}
    if(ImGui::CollapsingHeader("Stylized material / post processing")) {
        ImGui::Checkbox("Edges",&g_game.debugStylizedEdgesEnabled);
        ImGui::SliderFloat("Edge strength",&g_game.debugStylizedEdgeStrength,0,2.5f);
        ImGui::Checkbox("Convex highlights",&g_game.debugStylizedConvexLightEnabled);
        ImGui::Checkbox("Concave darkening",&g_game.debugStylizedConcaveDarkEnabled);
        ImGui::Checkbox("Fire bloom",&g_game.debugFireBloomEnabled);
        ImGui::SliderFloat("Fire bloom strength",&g_game.debugFireBloomStrength,0,5);
    }
}
inline void WaterContactDiagnostics()
{
    if(!ImGui::CollapsingHeader("Wave / hull contact diagnostics"))return;
    if(!OceanQuery::Active()||!g_game.shipWaterInteraction.valid){ImGui::TextDisabled("Available in the WorldMap ship scene.");return;}
    ImGui::Checkbox("Show hull / water contact markers",&OceanQuery::showContacts);
    ImGui::Text("Wave snapshot %llu | epoch %llu | t %.3f",(unsigned long long)OceanQuery::sequence,
        (unsigned long long)OceanQuery::epoch,OceanQuery::current.time);
    ImGui::Text("Hull support target %.3f | actual %.3f | lag %.3f",
        OceanQuery::supportTargetHeight,g_game.shipPosition.y+g_game.shipBuoyancyBob,
        g_game.shipPosition.y+g_game.shipBuoyancyBob-OceanQuery::supportTargetHeight);
    ImGui::Text("Height evaluations %llu | emitted splash particles %llu",
        (unsigned long long)OceanQuery::heightQueries,(unsigned long long)g_game.shipSplash.emitted);
    ImGui::Text("Impact attempts %llu | disabled %llu | dry mask %llu | no hull intersection %llu",
        (unsigned long long)ShipSplash::impactAttempts,(unsigned long long)ShipSplash::impactDisabled,
        (unsigned long long)ShipSplash::impactDry,(unsigned long long)ShipSplash::impactNoIntersection);
    if(ImGui::Button("Reset impact rejection counters"))ShipSplash::impactAttempts=ShipSplash::impactDisabled=ShipSplash::impactDry=ShipSplash::impactNoIntersection=0;
    ImGui::TextDisabled("Attempt counters also include user-triggered splash previews.");
    ImGui::TextWrapped("CPU ambient geometric reference, not a GPU readback. Excludes ship displacement, hull lift, wake textures and distant camera curvature. Yellow: hull sample. Cyan: reference water. Markers draw over the scene.");
    if(PirateGraphics::showcase.displacement!=1.f)ImGui::TextColored(ImVec4(1,.65f,.2f,1),"Displacement override is active: reference comparison is not supported.");
    if(ImGui::BeginTable("WaterContacts",6,ImGuiTableFlags_Borders|ImGuiTableFlags_RowBg)){
        for(auto title:{"Point","Hull-water gap","Closing m/s","Armed","Cooldown","Reference"})ImGui::TableSetupColumn(title);
        ImGui::TableHeadersRow();const auto contacts=ShipSplash::Contacts();
        for(int i=0;i<12;++i){const auto& point=contacts[i].worldPosition;
            const auto& entry=CachedShipWaterFrameEntry(point.x,point.z);const auto& h=g_game.shipSplash.contacts[i];
            ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::Text("%d",i);
            ImGui::TableNextColumn();ImGui::Text("%.3f",point.y-entry.physics.height);
            ImGui::TableNextColumn();ImGui::Text("%.3f",h.closingSpeed);
            ImGui::TableNextColumn();ImGui::TextUnformatted(h.armed?"Yes":"No");
            ImGui::TableNextColumn();ImGui::Text("%.3f",h.cooldown);
            const bool inner=entry.innerReference&&std::hypot(point.x-g_renderCameraPosition.x,point.z-g_renderCameraPosition.z)<36.f;
            ImGui::TableNextColumn();ImGui::TextUnformatted(!entry.queryValid?"Invalid":inner?"Inner":"Outside inner range");}
        ImGui::EndTable();
    }
    ImGui::TextWrapped("High-frequency shader noise can differ between CPU and GPU intrinsics. The inner-range flag assumes default displacement and no distant curvature; it is not measured GPU agreement.");
}
inline void DrawWaterContactMarkers()
{
    if(!OceanQuery::showContacts||!OceanQuery::Active()||!g_game.shipWaterInteraction.valid||!cameraReady)return;
    const auto vp=XMMatrixInverse(nullptr,XMLoadFloat4x4(&inverseViewProjection));
    const auto size=ImGui::GetIO().DisplaySize;
    const auto project=[&](XMFLOAT3 p,ImVec2& out){XMFLOAT4 c;
        XMStoreFloat4(&c,XMVector4Transform(XMVectorSet(p.x,p.y,p.z,1),vp));
        if(c.w<=.01f||c.z<0||c.z>c.w)return false;
        out={(c.x/c.w*.5f+.5f)*size.x,(.5f-c.y/c.w*.5f)*size.y};return true;};
    auto* draw=ImGui::GetBackgroundDrawList();const auto contacts=ShipSplash::Contacts();
    for(int i=0;i<12;++i){const auto point=contacts[i].worldPosition;
        auto water=point;water.y=CachedShipPhysicsWaveHeightAt(point.x,point.z);ImVec2 a,b;
        if(!project(point,a)||!project(water,b))continue;
        draw->AddLine(a,b,IM_COL32(255,130,40,230),1.5f);
        draw->AddCircleFilled(a,3,IM_COL32(255,230,40,255));draw->AddCircleFilled(b,3,IM_COL32(30,230,255,255));}
}
inline void Environment()
{
    if(ImGui::BeginTabBar("EnvironmentTabs")) {
        if(ImGui::BeginTabItem("Ocean")) {
            ImGui::BeginDisabled(PirateGraphicsPresets::Busy());
            if (ImGui::Checkbox("Round Seascape long and mid crests", &OceanWaveTuning::settings.roundSeascapeTips))
                OceanWaveTuning::Commit(g_game.timeSeconds, true);
            if (ImGui::Checkbox("Seascape long swell", &OceanWaveTuning::settings.seascapeLongSwell))
                OceanWaveTuning::Commit(g_game.timeSeconds, true);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Toggle the Seascape base octave on the sea surface and in ship buoyancy queries.");
            ImGui::EndDisabled();
            ImGui::TextUnformatted("High is the visual reference. These are temporary inspection controls.");
            if (OceanInspectionOmitsHomePort())
                ImGui::TextDisabled("Ocean focus: town content is unloaded. Use the Main menu Town test entry.");
            if (ImGui::CollapsingHeader("Ocean Interaction V2"))
            {
                namespace LocalWaves = OceanInteractionV2Controls;
                if (ImGui::Checkbox("Enable local waves", &LocalWaves::enabled))
                    LocalWaves::pulseRequested = false;
                ImGui::BeginDisabled(!LocalWaves::enabled);
                ImGui::SliderInt("Simulation rate", &LocalWaves::hz, 30, 120, "%d Hz", ImGuiSliderFlags_AlwaysClamp);
                if (ImGui::Button("Drop a test pulse")) LocalWaves::pulseRequested = true;
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Place a single wave 15 m to starboard of the ship.");
                ImGui::Checkbox("Optimize shading with visible local waves", &LocalWaves::autoShadeLocalWaves);
                ImGui::Checkbox("Bow and stern disturbances", &LocalWaves::shipSources);
                ImGui::Checkbox("Cannon and leviathan contacts", &LocalWaves::contactSources);
                ImGui::BeginDisabled(!LocalWaves::contactSources);
                ImGui::Checkbox("Contact foam and splash", &LocalWaves::contactFoamSpray);
                ImGui::EndDisabled();
                ImGui::EndDisabled();
                ImGui::TextDisabled("256 x 256 cells, 64 m across");
                ImGui::Checkbox("Optimize active wake shading", &LocalWaves::activeWakeMaterial);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Use the optimized material on matching wakes even when local waves are off.");
                ImGui::Checkbox("Follow turning wake", &LocalWaves::followTurningWake);
                ImGui::Checkbox("Depth-scaled waterline refraction", &LocalWaves::waterlineRefraction);
                ImGui::Checkbox("Filter distant sea shimmer", &LocalWaves::distantSampling);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Filter subpixel colour variation on the aerial sea shading grid.");
                if (!LocalWaves::error.empty()) ImGui::TextWrapped("%s", LocalWaves::error.c_str());
            }
            HelmInputDiagnostics();
            WaterContactDiagnostics();
            ImGui::Checkbox("Sun glint",&g_game.debugSunGlintEnabled);
            ImGui::SliderFloat("Glint intensity",&g_game.debugSunGlintIntensity,0,10);
            ImGui::BeginDisabled(!g_game.debugSunGlintEnabled);
            ImGui::SliderFloat("Glint path multiplier", &g_game.debugSunGlintPath, 0.0f, 3.0f);
            ImGui::SliderFloat("Glint sparkle multiplier", &g_game.debugSunGlintSparkle, 0.0f, 3.0f);
            ImGui::Checkbox("Crest-linked sun sparkle boost", &g_game.debugSunCrestGlint);
            ImGui::EndDisabled();
            if (ImGui::Button("Restore sun glint defaults")) ResetDebugSunGlint();
            if (ImGui::TreeNode("Hull water light"))
            {
                ImGui::Checkbox("Enable hull wave reflections", &HullWaterLight::settings.enabled);
                if (HullWaterLight::WantsField() && !HullWaterLight::shader)
                    ImGui::TextDisabled("Matching hull light shader is unavailable.");
                ImGui::BeginDisabled(!HullWaterLight::settings.enabled);
                ImGui::SliderFloat("Hull reflection strength", &HullWaterLight::settings.strength, 0.0f, 4.0f);
                ImGui::SliderFloat("Reflection height (m)", &HullWaterLight::settings.heightLimit, 0.5f, 3.5f);
                ImGui::EndDisabled();
                ImGui::Checkbox("Enable underwater caustics (candidate)", &HullWaterLight::settings.refractionEnabled);
                ImGui::BeginDisabled(!HullWaterLight::settings.refractionEnabled);
                ImGui::SliderFloat("Underwater caustic strength", &HullWaterLight::settings.refractionStrength, 0.0f, 4.0f);
                ImGui::SliderFloat("Caustic depth (m)", &HullWaterLight::settings.refractionDepthLimit, 0.25f, 3.0f);
                ImGui::EndDisabled();
                ImGui::Checkbox("Use full wave field (comparison)", &HullWaterLight::settings.fullWaveField);
                ImGui::SliderFloat("Ship reflection ripple", &HullWaterLight::settings.reflectionRipple, 0.0f, 3.0f);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Waves bend the ship's mirrored image in the sea. 0 restores the original still mirror.");
                if (ImGui::Button("Restore hull water light defaults")) HullWaterLight::Reset();
                ImGui::TreePop();
            }
            OceanWaveTuningControls();
            ImGui::SeparatorText("Sea foam layers");
            bool seaFoamChanged=ImGui::Checkbox("Align crest geometry / transmission / caps",&PirateGraphics::showcase.crestAlignment);
            seaFoamChanged|=ImGui::Checkbox("Unified crest color / foam scale",&PirateGraphics::showcase.crestUnifiedAppearance);
            static const char* crestViews[]={"Shaded","Geometry carrier","Thin shoulder","Breaking cap"};
            seaFoamChanged|=ImGui::Combo("Crest diagnostic",&PirateGraphics::showcase.crestDiagnostic,crestViews,4);
            ImGui::TextWrapped("Alignment and appearance can be compared independently. Crest edge retains its existing signals, breakup and color path. Diagnostics show the current near-water carrier, before lighting/fog.");
            if(PirateGraphics::showcase.crestDiagnostic==1)ImGui::TextWrapped("R: normalized macro elevation | G: geometric macro slope | B: four-octave detail height. No wake or hull lift in this carrier.");
            if(PirateGraphics::showcase.crestUnifiedAppearance)ImGui::TextWrapped("Crest appearance: 1.6 x 3.2 m packets, 0.55 x 1.1 m breakup, 0.18 m bubble detail; unresolved bubbles integrate in the distance.");
            seaFoamChanged|=ImGui::Checkbox("Wave crest foam",&PirateGraphics::showcase.oceanCrestFoam);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Breaking foam: sea energy and local wave height, steepness and direction control current whitecaps.");
            seaFoamChanged|=ImGui::Checkbox("Residual sea foam",&PirateGraphics::showcase.oceanResidualFoam);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Aged foam and reconstructed foam left by recent breakers.");
            seaFoamChanged|=ImGui::Checkbox("Crest edge foam",&PirateGraphics::showcase.oceanCrestLace);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Fine white lace on steep, breaking wave lips.");
            if(seaFoamChanged) {
                PirateGraphics::workbench.history={};PirateGraphics::showcaseChanged=true;
            }
            ImGui::TextWrapped("Sea foam layers are independent. Ship and shoreline foam have separate controls below.");
            ImGui::SeparatorText("Breaking waves / SeaLight R27");
            ImGui::TextDisabled("Scene %u x %u",SceneRenderWidth(),SceneRenderHeight());
            if(ImGui::Checkbox("World-space whitewater",&Whitewater::enabled))Whitewater::Reset();
            if(ImGui::Checkbox("Breaking crests",&Whitewater::heavySeas))Whitewater::Reset();
            ImGui::Checkbox("Surface texture and spray",&Whitewater::surfaceOptics);
            ImGui::Checkbox("Curling wave lips",&Whitewater::curls);
            ImGui::Checkbox("Lip impact foam and spray",&Whitewater::impacts);
            ImGui::SliderFloat("Whitewater gain",&Whitewater::gain,.25f,1.65f,"%.2f");
            ImGui::TextDisabled("Live grid %u x %u   Updates %llu   Resets %llu",Whitewater::N,Whitewater::N,
                (unsigned long long)Whitewater::updates,(unsigned long long)Whitewater::resets);
            ImGui::SeparatorText("Wave crest spray");
            ImGui::TextDisabled("Composite-wave breaking controls are in the Wave shape section above.");
            ImGui::BeginDisabled(PirateGraphicsPresets::Busy());
            auto& spray=PirateGraphics::showcase;
            bool sprayChanged=ImGui::Checkbox("Crest spray",&spray.oceanCrestSpray);
            sprayChanged|=ImGui::Checkbox("Wind-blown spindrift",&spray.oceanSpindrift);
            sprayChanged|=ImGui::SliderFloat("Spray density",&spray.crestSprayDensity,0,6,"%.2f");
            sprayChanged|=ImGui::SliderFloat("Spray size",&spray.crestSpraySize,.25f,3,"%.2fx");
            sprayChanged|=ImGui::SliderFloat("Spray lifetime",&spray.crestSprayLifetime,.4f,2,"%.2fx");
            sprayChanged|=ImGui::SliderFloat("Spray wind drift",&spray.crestSprayWind,0,2,"%.2fx");
            sprayChanged|=ImGui::SliderFloat("Emission sensitivity",&spray.crestSpraySensitivity,0,1,"%.2f");
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Higher sensitivity emits from more breaking crests. This control increases emission when raised.");
            sprayChanged|=ImGui::SliderFloat("Spray opacity",&spray.crestSprayOpacity,0,2,"%.2fx");
            if(sprayChanged){PirateGraphics::workbench.history={};PirateGraphics::showcaseChanged=true;}
            if(ImGui::Button("Clear crest spray"))CrestSpray::ResetParticles();
            ImGui::EndDisabled();
            ImGui::Text("GPU spray: %s | updates %llu | resets %llu",
                CrestSpray::CanDraw()?"active":"inactive",
                (unsigned long long)CrestSpray::updates,(unsigned long long)CrestSpray::resets);
            const auto& counts=CrestSpray::counterSnapshot;
            if(counts.valid) {
                const UINT classified=counts.values[2]+counts.values[7];
                ImGui::Text("GPU live %u | jets %u | drops %u | mist %u | born %u",
                    counts.values[0],counts.values[7],counts.values[0]>classified?counts.values[0]-classified:0,
                    counts.values[2],counts.values[1]);
                ImGui::Text("Last completed source frame %llu",(unsigned long long)counts.sourceFrame);
                ImGui::Text("Queried packets %u | breaking packets %u | hull-rejected particles %u",
                    counts.values[3],counts.values[4],counts.values[5]);
            } else ImGui::TextDisabled("GPU counts: pending / inactive");
            ImGui::TextWrapped("Airborne crest jets, droplets and mist. Connected water fingers tear into beads; compact drops do not flip at their apex. Weak-wind launch and lifetime are fixed at birth. 16384 slots / 60 m emission radius. GPU counts arrive asynchronously. These airborne layers are separate from surface Crest edge foam.");
            ImGui::SeparatorText("Shoreline / ship interaction");
            ImGui::Checkbox("Shoreline",&g_game.debugShorelineEnabled);
            ImGui::SliderFloat("Shoreline run-up",&g_game.debugShorelineRunup,0,10);
            ImGui::Checkbox("Wake source emission",&g_game.debugShipWakeEmissionEnabled);
            ImGui::Checkbox("Disable ship trails in storms (trial)",&g_game.debugStormWakeDisabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Keep bow/side spray; stop ship trail history in storms. Turn off and sail a few seconds to rebuild trails for comparison.");
            ImGui::Text("Storm ship trails: %s",ShipWake::StormTrailsSuppressed(g_game)?"stopped":"normal");
            ImGui::Checkbox("Freeze wake history",&g_game.debugShipWakeMapFrozen);
            ImGui::Checkbox("Wake wave field",&g_game.debugShipWakeWaveFieldEnabled);
            ImGui::Checkbox("Cannon ripple budget (trial)",&ShipWake::cannonRippleBudgetEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Sea battle only. Merge nearby cannon entries within 60 ms; cap active groups at 16. Individual splash and audio remain.");
            if(ShipWake::cannonRippleBudgetEnabled) {
                const auto& ripples=ShipWake::state.cannonRipples;
                const auto live=std::count_if(ripples.liveUntil.begin(),ripples.liveUntil.end(),
                    [](double until){return until>ShipWake::state.time;});
                ImGui::Text("Cannon ripple groups %d / %d | merged hits %llu | skipped groups %llu",
                    int(live),int(ShipWake::CannonRippleBudget::kMaxLive),
                    static_cast<unsigned long long>(ripples.merged),static_cast<unsigned long long>(ripples.skipped));
            }
            ImGui::Checkbox("Cull redundant far wake (trial)",&ShipWakeRender::cullFarCoveredByNear);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Skip far-map copies fully covered by the near map. Preserve wake history and all visible detail. Turn off for comparison.");
            ImGui::Checkbox("Wake grouping (default)",&ShipWakeRender::mrtSplitEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Enabled by default. Turn off for comparison. All High wake details remain enabled; restart returns to on.");
            ImGui::Checkbox("Wake classification reuse (default)",&ShipWakeRender::mrtAppendMasksEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Reuse wake classification during preparation. Turn off to compare CPU cost; High detail stays unchanged.");
            ImGui::Checkbox("Sea colossus contact index (default)",&PirateColossusTest::Contacts::pairIndexEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Skip separated segment pairs while preserving contact output. Turn off for comparison.");
            ImGui::Checkbox("Sky glow water directions (default)",&PirateSkyRavager::Effects::waterDirectionsEnabled);
            ImGui::Checkbox("Sky bubble FFT reuse (default)",&FftOceanScopedReuse::enabled);
            ImGui::Checkbox("Converged water query reuse (default)",&OceanQuery::ConvergedGerstner::enabled);
            ImGui::Checkbox("Cannon water direction reuse (default)",&PirateCannonWater::enabled);
            if(ImGui::Checkbox("Preloaded cannon audio (default)",&ExplosionPcmAudio::enabled)&&ExplosionPcmAudio::enabled)WarmExplosionSfxAudio();
            ImGui::Checkbox("Uniform weather grid reuse (default)",&WeatherFieldUniformReuse::enabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Reuse identical authored/manual weather targets. Natural weather and transitions keep their spatial updates. Turn off for comparison.");
            ImGui::Checkbox("Cull offscreen sea patches (default)",&g_game.debugWaterPatchCullingEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Skip only patches whose full displaced bounds are outside the view. Visible detail and wake history stay unchanged. Turn off for comparison.");
            ImGui::Checkbox("Empty far-wake page culling (default)",&g_game.debugWaterEmptyWakePageCullingEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Empty far-wake pages only. Near and swimmer wakes stay protected. Requires the default patch culling above. Default since 2026-11-19 (about -0.2 ms sailing); uncheck for the original.");
            ImGui::TextDisabled("Cached far-wake pages: %llu / %llu",
                static_cast<unsigned long long>(ShipWakeRender::resources.tiles.size()),
                static_cast<unsigned long long>(ShipWakeRender::resources.pageSize)*ShipWakeRender::resources.pageSize);
            ImGui::Checkbox("Camera distance / height sea LOD",&g_game.debugGiantHighCameraWaterLod);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Reduce ship-edge and giant-focus subdivisions, fine optical waves and distant reflection traces by camera distance including height. Near detail returns automatically. Physical waves and buoyancy stay unchanged. Turn off for comparison.");
            ImGui::Checkbox("Skip hidden sea shading (trial)",&WaterOccludedPixel::mainSeaRequested);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Skip sea shading behind solid objects. Keep ship-edge water and reflections. Turn off for comparison.");
            ImGui::Text("Sea pixel cull: %s",WaterOccludedPixel::mainSeaReason);
            ImGui::Checkbox("Dynamic wake foam",&g_game.debugDynamicWakeFoamEnabled);
            ImGui::Checkbox("Fresh wake foam", &ShipWakeRender::freshWakeFoam);
            ImGui::Checkbox("Segmented sweep wake", &ShipWakeRender::segmentedSweepWake);
            if(ImGui::Checkbox("Spray",&g_game.debugShipSprayEnabled)&&!g_game.debugShipSprayEnabled)g_game.shipSprayParticles.clear();
            if(ImGui::CollapsingHeader("Bow breaking / droplets / mist")) {
                ImGui::Checkbox("Bow water sheets",&g_game.debugShipBowSheets);
                ImGui::SameLine();ImGui::Checkbox("Bow jets / droplets",&g_game.debugShipBowDroplets);
                ImGui::SameLine();ImGui::Checkbox("Ship wind mist",&g_game.debugShipBowMist);
                ImGui::Checkbox("Waterline mist",&g_game.debugShipWaterlineMist);
                ImGui::SliderFloat("Bow spray lift (new births)",&g_game.debugShipBowSprayLift,.1f,2,"%.2fx");
                ImGui::SliderFloat("Ship mist density (new births)",&g_game.debugShipMistDensity,0,4,"%.2fx");
                ImGui::SliderFloat("Ship mist opacity",&g_game.debugShipBowMistOpacity,0,2,"%.2fx");
                ImGui::Checkbox("Ship re-entry events",&g_game.debugShipSplashImpacts);
                ImGui::SameLine();ImGui::Checkbox("Ship splash wake deposits",&g_game.debugShipSplashDeposit);
                std::array<size_t,4> live{};
                size_t lowMist=0;
                for(const auto& p:g_game.shipSprayParticles)
                    if(p.rebuilt&&p.age>=0&&(ShipSplash::BowWhitewater(p.origin)||ShipSplash::ShipMist(p))) {
                        ++live[static_cast<size_t>(p.kind)];
                        if(p.surfaceMist)++lowMist;
                    }
                ImGui::Text("Bow sheets %zu | jets %zu | droplets %zu | ship mist %zu",live[0],live[1],live[2],live[3]);
                ImGui::Text("Waterline mist %zu | airborne mist %zu",lowMist,live[3]-lowMist);
                ImGui::TextWrapped("Airborne spray mist thins as it rises. Mist that settles onto the water follows the local waves as it fades.");
                const auto& splash=g_game.shipSplash;
                ImGui::Text("Bow emitted sheets %llu | fragments %llu | mist %llu | ship wake returns %llu",
                    (unsigned long long)splash.bowSheets,(unsigned long long)splash.bowFragments,
                    (unsigned long long)splash.bowMist,(unsigned long long)splash.wakeReturns);
                ImGui::Text("Real bow entries %llu | side entries %llu | latest closing %.2f m/s",
                    (unsigned long long)splash.bowEvents,(unsigned long long)splash.sideEvents,splash.lastClosingSpeed);
                ImGui::TextWrapped("WorldMap player ship. Layer switches hide drawing while keeping contact, trajectories and wake return alive. Live counts include hidden layers. Closing wave contact strengthens an advancing bow; dry roots stop emitting. Crest spray has its own controls above. ShipDeck / battle adapters remain separate.");
            }
            ImGui::Checkbox("Inspect water without ship foam",&g_game.debugAllShipWhiteDisabled);
            ImGui::BeginDisabled(PirateGraphicsPresets::Busy());
            if(ImGui::Button("Restore ocean inspection defaults")) {
                ShipWakeRender::freshWakeFoam = ShipWakeRender::kFreshWakeFoamDefault;
                ShipWakeRender::segmentedSweepWake = ShipWakeRender::kSegmentedSweepWakeDefault;
                HullWaterLight::Reset();
                PirateGraphics::ResetCrestBreaking(PirateGraphics::showcase);
                RenderSampling::ResetOcean();
                ResetDebugSunGlint();g_game.debugShorelineEnabled=true;g_game.debugShorelineSpeed=1;
                PirateGraphics::showcase.oceanCrestSpray=true;PirateGraphics::showcase.oceanSpindrift=true;
                PirateGraphics::showcase.crestSprayDensity=1;PirateGraphics::showcase.crestSpraySize=1;
                PirateGraphics::showcase.crestSprayLifetime=1;PirateGraphics::showcase.crestSprayWind=1;
                PirateGraphics::showcase.crestSpraySensitivity=.75f;PirateGraphics::showcase.crestSprayOpacity=1;CrestSpray::ResetParticles();
                PirateGraphics::showcase.oceanCrestFoam=true;
                PirateGraphics::showcase.crestAlignment=true;PirateGraphics::showcase.crestUnifiedAppearance=true;
                PirateGraphics::showcase.crestDiagnostic=0;
                PirateGraphics::showcase.oceanResidualFoam=true;PirateGraphics::showcase.oceanCrestLace=true;
                PirateGraphics::workbench.history={};PirateGraphics::showcaseChanged=true;
                g_game.debugShorelineRunup=1;g_game.debugShorelineFoam=1;g_game.debugShorelineWet=1;
                g_game.debugShipWakeEmissionEnabled=true;
                ShipWake::cannonRippleBudgetEnabled=false;
                PirateGraphics::navalReflectionBreakupEnabled=false;
                PirateGraphics::warshipReflectionLodEnabled=PirateGraphics::kWarshipReflectionLodDefault;
                ShipWakeRender::mrtSplitEnabled=true;
                ShipWakeRender::mrtAppendMasksEnabled=true;
                PirateColossusTest::Contacts::pairIndexEnabled=true;
                PirateSkyRavager::Effects::waterDirectionsEnabled=true;
                FftOceanScopedReuse::enabled=true;
                OceanQuery::ConvergedGerstner::enabled=true;
                WeatherFieldUniformReuse::enabled=true;
                ExplosionPcmAudio::enabled=true;WarmExplosionSfxAudio();
                PirateCannonWater::enabled=true;
                g_game.debugStormWakeDisabled=true;
                g_game.debugShipWakeMapFrozen=false;g_game.debugAllShipWhiteDisabled=false;g_game.debugDynamicWakeFoamEnabled=true;
                g_game.debugWaterPatchCullingEnabled=true;
                g_game.debugWaterEmptyWakePageCullingEnabled=true;
                g_game.debugGiantHighCameraWaterLod=true;
                g_game.debugShipSprayEnabled=true;
                g_game.debugShipWaterlineMist=true;
                g_game.debugShipBowSheets=g_game.debugShipBowDroplets=g_game.debugShipBowMist=true;
                g_game.debugShipBowSprayLift=.80f;g_game.debugShipMistDensity=.30f;g_game.debugShipBowMistOpacity=.40f;
                g_game.debugShipSplashImpacts=g_game.debugShipSplashDeposit=true;
            }
            ImGui::EndDisabled();
            ImGui::Text("Foam view %d (project-defined views)",g_game.debugWakeFoamView);
            if(ImGui::Button("Next foam diagnostic"))g_game.debugWakeFoamView=(g_game.debugWakeFoamView+1)%kWakeFoamDebugViewCount;
            ImGui::Checkbox("Naval reflection breakup (trial)",&PirateGraphics::navalReflectionBreakupEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Sea battle only. Soften long solid reflections at low angles while keeping the waterline reflection anchored.");
            ImGui::Checkbox("Warship reflection LOD",&PirateGraphics::warshipReflectionLodEnabled);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Skip thin rigging batches in distant warship reflections. Keep hull, masts and sails.");
            if(PirateGraphics::warshipReflectionLodEnabled)
                ImGui::Text("Warship LOD: %llu triangles skipped in last reflection pass",
                    static_cast<unsigned long long>(PirateGraphics::warshipReflectionLodSkippedIndices / 3));
            if(ImGui::TreeNode("Reflection buffer")){Preview(3);ImGui::TreePop();}
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Style")) {
            ImGui::SeparatorText("Water surface style");
            ImGui::BeginDisabled(PerformanceLog::Busy()||CloudComparison::running||PerformanceAbba::running);
            static const char* looks[]={"Physical / Natural physical","Cinematic / Maritime cinema",
                "Painterly / Painted adventure","Graphic / Low-poly graphic",
                "Cel / Animated ocean","Woodcut / Ukiyo-e ocean","Ghost / Bioluminescent sea",
                "Ink Wash / Ink on paper"};
            static_assert(std::size(looks)==kWaterRenderLookCount,"Water styles must match WaterRenderLook");
            int look=g_game.debugWaterRenderLook;
            bool changed=ImGui::Combo("Ocean look",&look,looks,kWaterRenderLookCount);
            if(changed)SetDebugWaterRenderLook(look);
            if(ImGui::Button("Reset selected style")) {
                WaterStyleTuning::Reset(look);
                changed=true;
            }
            ImGui::SameLine();
            if(ImGui::Button("Restore Cinematic (default)")) {
                look=static_cast<int>(WaterRenderLook::Cinematic);
                WaterStyleTuning::Reset(look);
                SetDebugWaterRenderLook(look);
                changed=true;
            }
            auto& style=WaterStyleTuning::ForLook(look);
            const auto slider=[&](const char* label,float& value,float minimum,float maximum,const char* help) {
                const bool edited=ImGui::SliderFloat(label,&value,minimum,maximum,"%.3f",ImGuiSliderFlags_AlwaysClamp);
                if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",help);
                return edited;
            };
            if(WaterStyleTuning::IsInkWash(look)) {
                ImGui::SeparatorText("Ink wash");
                if(ImGui::Button("Bold wash")) {
                    style.inkWash={};
                    changed=true;
                }
                ImGui::SameLine();
                if(ImGui::Button("Soft wash")) {
                    style.inkWash={};
                    style.inkWash.paperShare=.72f;
                    style.inkWash.density=1.0f;
                    style.inkWash.wetEdge=.76f;
                    style.inkWash.reflection=.19f;
                    changed=true;
                }
                ImGui::SameLine();
                if(ImGui::Button("Dramatic wash")) {
                    style.inkWash={};
                    style.inkWash.paperShare=.51f;
                    style.inkWash.density=1.82f;
                    style.inkWash.wetEdge=.43f;
                    style.inkWash.reflection=.075f;
                    changed=true;
                }
                for(size_t index=0;index<6;++index) {
                    const auto& control=WaterStyleTuning::inkWashControls[index];
                    changed|=slider(control.label,style.inkWash.*control.member,control.minimum,control.maximum,control.help);
                }
                if(ImGui::TreeNode("Ink wash interactions and blending")) {
                    for(size_t index=6;index<std::size(WaterStyleTuning::inkWashControls);++index) {
                        const auto& control=WaterStyleTuning::inkWashControls[index];
                        changed|=slider(control.label,style.inkWash.*control.member,control.minimum,control.maximum,control.help);
                    }
                    ImGui::TreePop();
                }
            }
            ImGui::SeparatorText("Surface / reflections");
            changed|=slider("Fine-wave normal strength",style.optical.x,0,3,"Overall Seascape normal strength, including its long base waves. Does not change wave height.");
            changed|=ImGui::Checkbox("Reduce long-wave normal bands",&style.reduceLongWaveNormals);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Optional optical correction for long moving normal bands. Separates the Seascape base octave from the shorter ripples. Wave height, buoyancy and crest spray stay unchanged. Off restores the original normal.");
            ImGui::BeginDisabled(!style.reduceLongWaveNormals);
            changed|=slider("Long-wave normal strength",style.longWaveNormalStrength,0,1,
                "0 removes the Seascape base octave from the optical height; 1 restores it. Shorter octaves keep their amplitudes and normalization. Independent of Enhanced waves and crest-shape candidates.");
            ImGui::EndDisabled();
            changed|=ImGui::Checkbox("Reduce mid-wave normal bands",&style.reduceMidWaveNormals);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Independently reduce the Seascape middle octave in the optical normal. Keeps wave height, buoyancy and crest spray. Off restores the original middle-wave normal.");
            ImGui::BeginDisabled(!style.reduceMidWaveNormals);
            changed|=slider("Mid-wave normal strength",style.midWaveNormalStrength,0,1,
                "0 removes the middle octave from the optical height; 1 restores it. Long-wave and fine-wave contributions keep their own controls. Independent of Enhanced waves.");
            ImGui::EndDisabled();
            if((style.reduceLongWaveNormals||style.reduceMidWaveNormals)&&style.optical.x<=0.0f) {
                ImGui::TextWrapped("Overall normal strength is zero. Restore it to see the shorter ripples and compare the long/mid-wave controls.");
                if(ImGui::Button("Restore fine-wave normal strength")) {
                    style.optical.x=WaterStyleTuning::defaults[static_cast<size_t>(look)].optical.x;
                    changed=true;
                }
            }
            changed|=slider("Normal smoothing",style.optical.y,0,1,"Blend toward smoother large-scale surface normals.");
            changed|=slider("Roughness offset",style.optical.z,-.25f,.50f,"Higher values broaden highlights; lower values sharpen them.");
            changed|=slider("Grazing reflection compression",style.optical.w,0,1,"Reduce the dominance of reflection at shallow viewing angles.");
            ImGui::SeparatorText("Color / highlights");
            float bodyColor[]={WaterStyleTuning::ColorToSrgb(style.bodyColor.x),
                WaterStyleTuning::ColorToSrgb(style.bodyColor.y),WaterStyleTuning::ColorToSrgb(style.bodyColor.z)};
            ImGui::SetNextItemWidth(std::min(260.0f*PirateGraphics::currentDpi,ImGui::GetContentRegionAvail().x));
            if(ImGui::ColorPicker3("Water body color",bodyColor,ImGuiColorEditFlags_PickerHueWheel|
                ImGuiColorEditFlags_DisplayRGB|ImGuiColorEditFlags_DisplayHex|ImGuiColorEditFlags_NoAlpha)) {
                style.bodyColor={WaterStyleTuning::ColorFromSrgb(bodyColor[0]),
                    WaterStyleTuning::ColorFromSrgb(bodyColor[1]),WaterStyleTuning::ColorFromSrgb(bodyColor[2])};
                changed=true;
            }
            if(ImGui::Button("Reset body color")) {
                style.bodyColor=WaterStyleTuning::defaults[static_cast<size_t>(look)].bodyColor;
                changed=true;
            }
            ImGui::TextWrapped("Choose the water's base color. Lighting, reflections and foam keep their own colors.");
            changed|=WaterBandPaletteControls(look);
            changed|=slider("Sky color match",style.lighting.y,0,1,"Blend reflected sky toward this style's authored sky color.");
            changed|=slider("Wave highlights",style.lighting.z,0,3,"Strength of directional highlights on wave faces.");
            changed|=slider("Glitter",style.lighting.w,0,3,"Strength of fine glints across the water surface.");
            ImGui::SeparatorText("Crest / sunlight");
            changed|=slider("Crest transmission",style.accents.x,0,3,"Backlit color transmitted through wave crests.");
            changed|=slider("Sun reflection path",style.accents.y,0,3,"Strength of the existing sunlight path across the water.");
            if(WaterStyleTuning::HasArtControls(look)) {
                ImGui::SeparatorText("Wave artwork");
                changed|=slider("Illustration strength",style.accents.z,0,1,"Overall strength of graphic bands, shaped reflections, wave marks and sculpted foam. Surface optics and foam palette retain their style settings.");
                changed|=slider("Pattern scale",style.accents.w,.25f,6,"World-space stroke size. Larger values make broader patterns. Fine distant strokes fade to avoid flickering.");
                changed|=slider("Palette strength",style.illustration.x,0,1,"Blend the authored color bands into the water. Each illustrated style has its own palette.");
                changed|=slider("Color band hardness",style.illustration.y,0,1,"Sharpen the transition between broad wave-face color bands.");
                changed|=slider("Wave stroke strength",style.illustration.z,0,2,"Brush marks for Painterly, facet contrast for Graphic, bright arcs for Cel, engraving for Woodcut.");
                changed|=slider("Foam graphic strength",style.illustration.w,0,2,"Strength of bold foam silhouettes and their internal graphic detail.");
                ImGui::TextWrapped(look==static_cast<int>(WaterRenderLook::Painterly)
                    ? "Layered teal gouache, broad brush strokes and warm broken foam."
                    : look==static_cast<int>(WaterRenderLook::Graphic)
                    ? "Clean polygon facets, deep blue planes and restrained mint foam."
                    : look==static_cast<int>(WaterRenderLook::Cel)
                    ? "Sapphire shadows, tapered cyan arcs and bright graphic foam."
                    : "Deep indigo water, varied hooked engraving and ivory foam shapes.");
            }
            if(look==static_cast<int>(WaterRenderLook::Ghost)) {
                ImGui::SeparatorText("Bioluminescence / disturbance glow");
                changed|=slider("Glow intensity",style.ghostIntensity,0,8,"HDR emission from water disturbance. Zero disables all ghost emission.");
                changed|=slider("Wake glow",style.ghostWake,0,5,"Broken luminous veins follow the existing turbulent foam history, including shared impact foam.");
                changed|=slider("Cannon splash glow",style.ghostImpact,0,5,"Short central flashes and broken expanding rims at actual cannon entries and water blasts.");
                changed|=slider("Colossus emergence glow",style.ghostExit,0,5,"Additional light at actual emerging skin / water-line contacts.");
                changed|=slider("Afterglow seconds",style.ghostDecay,.5f,12,"Impact light fades within this time. Wake light also follows the existing foam lifetime.");
                changed|=slider("Impact glow spread",style.ghostSpread,.5f,4,"Scale the luminous water patch around each real contact.");
                ImGui::SeparatorText("Blue emergence stars");
                changed|=slider("Emergence star brightness",style.ghostStarIntensity,0,12,"Small luminous stars inside actual emergence patches. Zero leaves only the soft glow.");
                changed|=slider("Emergence star spacing (m)",style.ghostStarSpacing,.5f,5,"Near-water world spacing. Farther away, stable coarser layers keep individual points visible.");
                changed|=slider("Emergence star size",style.ghostStarSize,.025f,.12f,"World-space star radius relative to spacing, with a projected pixel minimum.");
                changed|=slider("Minimum star radius (px)",style.ghostStarMinPixels,1,4,"Minimum visible star-core radius in rendered pixels. Stars remain anchored to the water.");
                changed|=slider("Emergence soft glow",style.ghostExitVeil,0,1,"Broad blue light beneath the stars. Lower values separate bright points from the background.");
                const auto& defaults=WaterStyleTuning::defaults[static_cast<size_t>(look)];
                if(ImGui::TreeNode("Glow colors")) {
                    changed|=PaletteColorWheel("Wake glow color",style.ghostWakeColor,defaults.ghostWakeColor);
                    changed|=PaletteColorWheel("Cannon glow color",style.ghostImpactColor,defaults.ghostImpactColor);
                    changed|=PaletteColorWheel("Colossus glow color",style.ghostExitColor,defaults.ghostExitColor);
                    ImGui::TreePop();
                }
                ImGui::TextWrapped("Best seen at night. Impacts are recorded while Ghost is selected; old events are not replayed. Emission is fogged with the water surface.");
            }
            if(ImGui::CollapsingHeader("Cloud colors"))changed|=CloudPaletteControls();
            changed|=EnvironmentPaletteControls();
            if(changed)PirateGraphics::workbench.history={};
            ImGui::EndDisabled();
            ImGui::TextWrapped("Colors update immediately. Wave motion, weather and ocean quality keep their current settings.");
            ImGui::TextWrapped("Use Environment to link the sky, clouds and air to this ocean look. The color controls here are shared palette adjustments.");
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Environment")) {
            using namespace EnvironmentStyle;
            ImGui::BeginDisabled(PerformanceLog::Busy() || PerformanceAbba::running || CloudComparison::running);
            ImGui::Checkbox("Original environment comparison",&originalEnvironment);
            ImGui::Checkbox("Follow ocean look",&followWater);
            ImGui::BeginDisabled(followWater);
            ImGui::Combo("Environment look",&independentLook,"Original / Cinematic\0Ink Wash\0");
            ImGui::EndDisabled();
            ImGui::TextWrapped("Ink Wash is the first paired environment. Other ocean looks use the original environment.");
            if (ImGui::TreeNode("Component overrides")) {
                const char* partNames[]={"Cloud look","Sky look","Air look"};
                for (int i=0;i<PartCount;++i) {
                    int selected=overrides[i]+1;
                    if (ImGui::Combo(partNames[i],&selected,"Follow environment\0Original\0Ink Wash\0"))
                        overrides[i]=selected-1;
                }
                ImGui::TreePop();
            }
            if (CloudMaterial::Legacy())
                ImGui::TextWrapped("Legacy low and middle clouds keep their own shape and material. The current sky and air still light the scene.");
            ImGui::SeparatorText("Ink Wash");
            ImGui::SliderFloat("Cloud strength",&ink.strength[Cloud],0,1);
            ImGui::SliderFloat("Sky strength",&ink.strength[Sky],0,1);
            ImGui::SliderFloat("Air strength",&ink.strength[Air],0,1);
            ImGui::SliderFloat("Blank space between clouds",&ink.reserve,0,1);
            ImGui::SliderFloat("Wet edge softness",&ink.wetEdge,0,1);
            ImGui::SliderFloat("Pigment",&ink.pigment,0,1);
            if (ImGui::Button("Pale ink / Reset Ink Wash")) ink=inkDefaults;
            ImGui::SameLine();
            if (ImGui::Button("Open sky")) { ink=inkDefaults; ink.reserve=.9f; ink.pigment=.42f; }
            ImGui::SameLine();
            if (ImGui::Button("Deep wash")) { ink=inkDefaults; ink.reserve=.26f; ink.pigment=.88f; ink.wetEdge=.8f; }
            ImGui::EndDisabled();
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Steps / LOD")) {
            SamplingControls();
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Clouds / wind")) {
            CloudRenderPathControls();
            CloudBrushUi::Draw();
            ImGui::SeparatorText("Ordinary clouds");
            bool clouds=g_game.debugVolumetricCloudsEnabled;if(ImGui::Checkbox("Volumetric clouds",&clouds))ToggleDebugVolumetricClouds();
            bool temporal=g_game.debugCloudTemporalEnabled;if(ImGui::Checkbox("Cloud temporal reconstruction",&temporal))ToggleDebugCloudTemporal();
            ImGui::BeginDisabled(CloudComparison::running);
            bool enhancedLighting=(g_game.debugCloudDevelopment&2)!=0;
            bool developmentChanged=ImGui::Checkbox("Cloud lighting enhancement",&enhancedLighting);
            if(developmentChanged)g_game.debugCloudDevelopment=enhancedLighting?3:1;
            ImGui::BeginDisabled(PerformanceLog::Busy()||PerformanceAbba::running);
            if(ImGui::Button("Restore default clouds")) {
                CloudMaterial::Reset();
                CloudBrush::enabled=false;CloudBrush::editing=false;CloudBrush::EndStroke();
                RenderSampling::ResetClouds();
                g_game.debugCloudDevelopment=3;
                g_game.debugCloudContinuousDistance=true;
                g_game.debugCloudEdgeAA=true;g_game.debugCloudLobeDetail=true;
                g_game.debugCloudCutReconstructionCandidate=true;
                g_game.debugCloudSingleNativeSample=true;
                g_game.debugCloudBeamReconstruction=true;
                g_game.debugCloudLayoutEmptySkip=false;
                g_game.debugCloudCirrusRework=true;g_game.debugCloudStormRework=true;
                g_game.debugCloudCirrocumulus=true;
                g_game.debugCloudMetricAltitude=true;
                PirateGraphicsPresets::SetCloudVisibilityOptimization(true);
                g_game.debugCloudStormTopTrim=true;
                g_game.debugCloudStormDepthLimit=true;
                g_game.debugCloudBankAltitude=true;
                g_game.debugCloudBankHeightSpread=true;
                g_game.debugCloudLightningEnabled=true;g_game.debugCloudLightningDensity=3.0f;
                g_game.lightningEventCharge=0;
                g_game.debugCloudTemporalEnabled=true;
                PirateGraphics::workbench.cloudSharedNativeTrace=true;
                developmentChanged=true;
            }
            ImGui::EndDisabled();
            developmentChanged|=ImGui::Checkbox("Continuous distant clouds (default)",&g_game.debugCloudContinuousDistance);
            developmentChanged|=ImGui::Checkbox("Cloud contour AA (default)",&g_game.debugCloudEdgeAA);
            ImGui::BeginDisabled(PerformanceLog::Busy()||PerformanceAbba::running);
            developmentChanged|=ImGui::Checkbox("Cloud cut reconstruction (default)",&g_game.debugCloudCutReconstructionCandidate);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Accepted default: reuses fresh half-resolution cloud interiors around holes. Keeps cloud-edge correction. Turn off to compare the previous cut rendering.");
            developmentChanged|=ImGui::Checkbox("Single native cloud sample (default)",&g_game.debugCloudSingleNativeSample);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Accepted default: one stable ray for native cloud edges and fallbacks. Keeps cloud shape, lighting and ray steps. Turn off to compare the previous two-ray rendering.");
            ImGui::BeginDisabled(!g_game.debugCloudCutReconstructionCandidate);
            developmentChanged|=ImGui::Checkbox("Fresh beam reconstruction (default)",&g_game.debugCloudBeamReconstruction);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Reuses this frame's half-resolution cloud lighting while firing. Keeps cut/beam history rejection, foreground checks and cloud-edge correction. Accepted as the default after visual AABB review. Turn off to compare, or use the Fresh beam reconstruction AABB option.");
            ImGui::EndDisabled();
            ImGui::EndDisabled();
            developmentChanged|=ImGui::Checkbox("Dense cloud view sampling (default)",&g_game.debugCloudLobeDetail);
            developmentChanged|=ImGui::Checkbox("Layered cirrus (default)",&g_game.debugCloudCirrusRework);
            developmentChanged|=ImGui::Checkbox(false?PirateGraphics::cloudAltitudeLabel:"Physical cloud altitudes",
                &g_game.debugCloudMetricAltitude);
            ImGui::BeginDisabled(!g_game.debugCloudCirrusRework || PirateGraphicsPresets::Busy());
            ImGui::Checkbox(false?PirateGraphics::cirrocumulusLabel:"High cirrocumulus",&g_game.debugCloudCirrocumulus);
            ImGui::EndDisabled();
            developmentChanged|=ImGui::Checkbox("Storm light sampling budget",&g_game.debugCloudStormRework);
            if(developmentChanged) {
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            ImGui::EndDisabled();
            ImGui::TextWrapped("Low and middle clouds share two noise maps, one density field and one temporal history. Humidity controls the transition from separate groups to a thick deck. Restore default clouds resets the new controls too.");
            if(g_game.debugCloudEdgeAA||g_game.debugCloudLobeDetail)
                ImGui::TextWrapped("Contour AA smooths cloud edges. Dense sampling raises the unified volume view budget. Cloud shape is controlled by the parameters below.");
            ImGui::BeginDisabled(CloudComparison::running||PerformanceAbba::running||PerformanceLog::Busy());
            if(ImGui::Checkbox("Freeze entire world for cloud inspection",&g_game.debugCloudDiagnosticFrozen)){g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;}
            ImGui::EndDisabled();
            CloudMaterialTuningControls();
            static const char* views[]={"Shaded","Cost","Density","View transmittance","Light transmittance","Optical depth","GPU flags","Layout / humidity / height","Edge maps / body","Sampling","Direct light","Fill light","Local light","Ambient","Multiple scattering","Cloud emission"};
            if(ImGui::Combo("Cloud diagnostic",&g_game.debugCloudDiagnosticView,views,16)){g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;}
            ImGui::SeparatorText("Cloud lightning");
            ImGui::BeginDisabled(CloudComparison::running||PerformanceAbba::running||PerformanceLog::Busy()||!g_game.debugVolumetricCloudsEnabled);
            bool lightningChanged=ImGui::Checkbox("Cloud lightning",&g_game.debugCloudLightningEnabled);
            ImGui::BeginDisabled(!g_game.debugCloudLightningEnabled);
            float lightningPercent=g_game.debugCloudLightningDensity*(100.0f/3.0f);
            if(ImGui::SliderFloat("Lightning density",&lightningPercent,0,100,"%.0f%%",ImGuiSliderFlags_AlwaysClamp)) {
                g_game.debugCloudLightningDensity=(lightningPercent/100.0f)*3.0f;lightningChanged=true;
            }
            ImGui::EndDisabled();
            if(lightningChanged) {
                g_game.lightningEventCharge=0;
                if(!g_game.debugCloudLightningEnabled||g_game.debugCloudLightningDensity<=0) {
                    g_game.lightningEvents={};g_game.lightningFlashIntensity=0;
                }
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            ImGui::TextWrapped("100% is the default storm-driven frequency. 0% or disabling Cloud lightning stops all flashes. Density changes frequency only, not brightness or weather. Restart and Restore default clouds reset to on / 100%.");
            ImGui::BeginDisabled(!g_game.debugCloudLightningEnabled||g_game.debugCloudLightningDensity<=0);
            if(ImGui::Button("Preview cloud lightning")) {
                g_game.lightningEvents={};
                for(int i=0;i<3;++i)SpawnLightningEvent(1.0f,true);
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            ImGui::SameLine();
            if(ImGui::Button("Clear cloud lightning")) {
                g_game.lightningEvents={};g_game.lightningFlashIntensity=0;
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            ImGui::EndDisabled();
            ImGui::TextWrapped("Cloud lightning emits from inside the volume. Preview places three flashes in different areas ahead; they need clouds there. Storm strength controls natural flash frequency. Freeze holds the preview at its peak. Clear removes active flashes.");
            ImGui::EndDisabled();
            ImGui::Text("Cloud target %u x %u | history %s | cuts %llu",CloudVolume::width,CloudVolume::height,CloudVolume::valid?"valid":"invalid",static_cast<unsigned long long>(CloudVolume::cuts));
            ImGui::BeginDisabled(PerformanceLog::Busy());
            CloudComparison::DrawUi();
            ImGui::EndDisabled();
            ImGui::SeparatorText("Ship sails and rigging");
            ImGui::TextUnformatted("Storm rig revision 2");
            auto& rig=ShipStormRig::controls;
            ImGui::Checkbox("Ship wind motion",&rig.enabled);
            ImGui::Checkbox("Sail motion",&rig.sails);ImGui::SameLine();ImGui::Checkbox("Rope motion",&rig.ropes);
            ImGui::Checkbox("Freeze ship wind motion",&rig.freeze);
            ImGui::Checkbox("Show rig binding weights",&rig.showBindings);
            ImGui::SliderFloat("Sail belly motion",&rig.belly,0,2,"%.2fx");
            ImGui::SliderFloat("Sail edge flutter",&rig.edges,0,2,"%.2fx");
            ImGui::SliderFloat("Taut rope vibration",&rig.tight,0,2,"%.2fx");
            ImGui::SliderFloat("Loose rope swing",&rig.loose,0,2,"%.2fx");
            ImGui::SliderFloat("Wind response speed",&rig.responseSpeed,.25f,3,"%.2fx");
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Higher values follow changes in wind direction and load faster. Default 1 keeps revision 2 motion.");
            ImGui::SliderFloat("Motion settling damping",&rig.settlingDamping,.25f,3,"%.2fx");
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Higher values let wind load and flutter strength settle faster after the wind weakens. Does not change rope vibration frequency.");
            if(ImGui::Button("Restore ship wind motion"))rig={};
            ImGui::Text("Prepared: %u sail parts | %u rope curves | %u vertices (cumulative)",
                ShipStormRig::loadedSails,ShipStormRig::loadedRopes,ShipStormRig::loadedVertices);
            const auto& rigFrame=ShipStormRig::frameStatus;
            ImGui::Text("Bindings this frame: main %u sails / %u rope batches | reflected %u / %u | shadow %u / %u",
                rigFrame.submitted[0][0],rigFrame.submitted[0][1],rigFrame.submitted[1][0],rigFrame.submitted[1][1],
                rigFrame.submitted[2][0],rigFrame.submitted[2][1]);
            const auto& rigGeometry=rigFrame.geometry[0];
            ImGui::Text("Bound vertices: main %llu | reflected %llu | shadow %llu (summed per binding)",
                static_cast<unsigned long long>(rigGeometry.vertices),
                static_cast<unsigned long long>(rigFrame.geometry[1].vertices),
                static_cast<unsigned long long>(rigFrame.geometry[2].vertices));
            ImGui::Text("Main binding weights: %llu movable / %llu zero | %llu rope curves / %llu reference segments",
                static_cast<unsigned long long>(rigGeometry.movableVertices),
                static_cast<unsigned long long>(rigGeometry.vertices-rigGeometry.movableVertices),
                static_cast<unsigned long long>(rigGeometry.ropeCurves),static_cast<unsigned long long>(rigGeometry.referenceSegments));
            ImGui::Text("Conservative culling extension: sail %.3f | rope %.3f (source units)",
                rigGeometry.sailEnvelope,rigGeometry.ropeEnvelope);
            ImGui::TextWrapped("Weight counts describe bound geometry, including seam copies; disabled or calm motion may still have nonzero weights. Reference segments precede runtime mesh subdivision. Culling extensions are bounds, not measured GPU displacement or fixed-point error. Reflections and shadow cascades may reuse or repeat bindings.");
            if(rigFrame.hasOwnShip)ImGui::Text("Own ship: wind %.2f | storm %.2f | gust %.2f | turbulence %.2f | sail %.2f | time %.2f",
                rigFrame.ownShip.wind.w,rigFrame.ownShip.response.y,rigFrame.ownShip.weather.x,
                rigFrame.ownShip.weather.y,rigFrame.ownShip.weather.w,rigFrame.ownShip.weather.z);
            ImGui::TextWrapped("Binding view: green pins, red free sail, orange rope span. Wind controls are visual only. Use Weather / time presets for calm and storm comparisons.");
            ImGui::SeparatorText("Wind strokes");
            if(ImGui::Checkbox("Wind visuals",&g_game.debugWindVisualsEnabled)&&!g_game.debugWindVisualsEnabled)ResetWindVisualRuntime(g_game.timeSeconds);
            ImGui::Checkbox("Pause stroke motion",&g_game.debugWindVisualAnimationPaused);
            ImGui::SliderFloat("Stroke density",&g_game.debugWindVisualDensity,0,3);
            ImGui::SliderFloat("Stroke speed",&g_game.debugWindVisualSpeed,0,3);
            ImGui::Text("Active %u | visible %u | draw calls %u | triangles %u",g_game.debugWindVisualActiveCount,g_game.debugWindVisualVisibleCount,g_game.debugWindVisualDrawCalls,g_game.debugWindVisualTriangles);
            ImGui::Text("CPU %.3f ms | average lifetime %.2f s",g_game.debugWindVisualCpuMs,g_game.debugWindVisualAverageLifetime);
            ImGui::Text("Overdraw estimate %.4f (estimate, not a GPU counter)",g_game.debugWindVisualOverdrawEstimate);
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Weather / time")) {
            ImGui::BeginDisabled(CloudComparison::running||PerformanceAbba::running||PerformanceLog::Busy());
            static const char* presets[]={"Auto","Clear","Sunset","Night","Rain","Fog","Storm","Night storm","Cloudy day","Overcast",
                "Light rain / calm sea","Heavy rain / calm sea","Rainstorm / calm sea"};
            static_assert(std::size(presets)==kDebugWeatherPresetCount,"Workbench weather presets must match the CPU field profiles");
            using PhotoMode = FeatherWeather::Mode;
            const auto photo = FeatherWeather::mode;
            const bool cjk=false;
            const char* featherLabel=cjk?PirateGraphics::featherWeatherLabel:"Feather sky test";
            const char* sunbreakLabel=cjk?PirateGraphics::sunbreakWeatherLabel:"Sunlit cloud break test";
            const char* volumeLabel=cjk?PirateGraphics::sunbreakVolumeLabel:"Sunlit cloud break (volumetric)";
            const int preset=std::clamp(g_game.debugWeatherPreset,0,kDebugWeatherPresetCount-1);
            if(ImGui::BeginCombo("Weather preset",photo==PhotoMode::SunbreakVolume?volumeLabel:photo==PhotoMode::Sunbreak?sunbreakLabel:photo==PhotoMode::Feather?featherLabel:presets[preset])) {
                for(int i=0;i<kDebugWeatherPresetCount;++i) {
                    const bool selected=photo==PhotoMode::Off && i==preset;
                    if(ImGui::Selectable(presets[i],selected))SetDebugWeatherPreset(i);
                    if(selected)ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            ImGui::BeginDisabled(!CanEnableFeatherWeatherTest());
            if(ImGui::Button(featherLabel)) SetVoyagePhotoWeather(PhotoMode::Feather);
            ImGui::SameLine();
            if(ImGui::Button(sunbreakLabel)) SetVoyagePhotoWeather(PhotoMode::Sunbreak);
            if(ImGui::Button(volumeLabel)) SetVoyagePhotoWeather(PhotoMode::SunbreakVolume);
            if(photo==PhotoMode::SunbreakVolume) {
                if(PirateSkyRavager::OwnsPlayer()) {
                    ImGui::TextWrapped("%s",cjk?PirateGraphics::sunbreakCreatureGuide:
                        "Climb toward the thick bank ahead and to the right. Close F1, aim with the mouse, hold W to fly and Space to climb.");
                } else if(!PirateControlledCreature::OwnsPlayer()) {
                    auto& camera=PirateGraphics::flyCamera;
                    if(!camera.enabled && ImGui::Button(cjk?PirateGraphics::sunbreakFlightLabel:"Fly through clouds")) {
                        camera.enabled=true;camera.initialized=false;camera.look=false;
                        FeatherWeather::ownsTrialCamera=true;
                    } else if(FeatherWeather::ownsTrialCamera && camera.enabled &&
                        ImGui::Button(cjk?PirateGraphics::sunbreakLandLabel:"Return to ship camera")) {
                        camera.enabled=false;camera.look=false;FeatherWeather::ownsTrialCamera=false;
                    }
                    ImGui::TextWrapped("%s",cjk?PirateGraphics::sunbreakFlightGuide:
                        "Climb toward the thick bank ahead and to the right. Close F1, hold RMB to look, W to fly, E to climb and Shift to accelerate.");
                }
            }
            ImGui::EndDisabled();
            if(photo!=PhotoMode::Off && ImGui::Button(cjk?PirateGraphics::restoreFeatherWeatherLabel:"Restore previous weather"))
                SetVoyagePhotoWeather(PhotoMode::Off);
            if(FeatherWeather::resourceError)
                ImGui::TextWrapped("%s",cjk?PirateGraphics::featherWeatherError:"Unable to load the selected sky resources.");
            if (ImGui::Checkbox(false ? PirateGraphics::marineFogLabel : "Layered sea fog",
                                &g_game.debugMarineFogRefresh))
                PirateGraphicsPresets::ClearRenderHistory();
            ImGui::Checkbox("Freeze daylight clock",&PirateGraphics::workbench.freezeDaylight);
            if(ImGui::Button("Daylight -30 min"))ShiftDebugWeatherTime(-30);
            ImGui::SameLine();if(ImGui::Button("Daylight +30 min"))ShiftDebugWeatherTime(30);
            if(ImGui::Button("Restore automatic weather")) {
                SetDebugWeatherPreset(0);PirateGraphics::workbench.freezeDaylight=false;g_game.debugCloudDiagnosticFrozen=false;
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            ImGui::SeparatorText("Weather percentages");
            const auto weather=WeatherStateAtTime(GameClockSeconds());
            const auto focus=WeatherSampleFocusPosition();
            const auto field=SampleWeatherFieldCpu({focus.x,focus.z});
            const bool manual=g_game.debugWeatherManual;
            float hours=24.0f*(manual?g_game.debugWeatherTimeOfDay:weather.cycle);
            float percentages[]={
                100.0f*(manual?g_game.debugWeatherCloudCover:weather.cloudCover),
                100.0f*(manual?g_game.debugWeatherRain:weather.rain),
                100.0f*(manual?g_game.debugWeatherFog:weather.fog),
                100.0f*(manual?g_game.debugWeatherWind:weather.wind),
                100.0f*(manual?g_game.debugWeatherStorm:weather.storm),
                100.0f*(manual?g_game.debugWeatherMoisture:field.moisture)};
            ImGui::Text("Control: %s",manual?"Manual percentages":"Weather preset / automatic");
            ImGui::TextWrapped("Drag a slider to take manual control. Ctrl+click a value to type a percentage.");
            bool weatherChanged=ImGui::SliderFloat("Time of day",&hours,0,23.99f,"%.2f h",ImGuiSliderFlags_AlwaysClamp);
            const char* labels[]={"Cloud amount","Rain","Fog","Wind","Storm strength","Humidity"};
            static_assert(std::size(labels)==std::size(percentages),"Weather slider labels/values must match");
            for(int i=0;i<6;++i)
                weatherChanged|=ImGui::SliderFloat(labels[i],&percentages[i],0,100,"%.0f%%",ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextUnformatted("Cloud amount:");ImGui::SameLine();
            for(int amount:{0,25,50,75,100}) {
                char label[12];std::snprintf(label,sizeof(label),"%d%%",amount);
                if(ImGui::SmallButton(label)){percentages[0]=float(amount);weatherChanged=true;}
                if(amount!=100)ImGui::SameLine();
            }
            if(weatherChanged) {
                g_game.debugWeatherTimeOfDay=hours/24.0f;
                g_game.debugWeatherCloudCover=percentages[0]*.01f;
                g_game.debugWeatherRain=percentages[1]*.01f;
                g_game.debugWeatherFog=percentages[2]*.01f;
                g_game.debugWeatherWind=percentages[3]*.01f;
                g_game.debugWeatherStorm=percentages[4]*.01f;
                g_game.debugWeatherMoisture=percentages[5]*.01f;
                ApplyDebugWeatherSliders();
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            if(ImGui::Button("Reset manual sliders")) {
                ResetDebugWeatherSliders();
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            if(ImGui::Checkbox("Freeze world / cloud motion",&g_game.debugCloudDiagnosticFrozen)) {
                CloudVolume::valid=false;g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
            }
            ImGui::EndDisabled();
            const auto actualCloud=ResolveCloudState(field);
            const auto actualRain=ResolveRainState(field,actualCloud);
            const auto actualFog=ResolveFogState(field);
            ImGui::Text("Result: rain %.0f%% | fog %.0f%% | humidity %.0f%%",100.0f*actualRain.precipitation,100.0f*actualFog.nearSurfaceDensity,100.0f*field.moisture);
            ImGui::Text("Daylight %02d:%02d",int(GameClockSeconds()/3600)%24,int(GameClockSeconds()/60)%60);
            ImGui::Text("Weather CPU revision %u | uploaded revision %u",g_game.weatherFieldRevision,g_renderer.uploadedWeatherFieldRevision);
            if(ImGui::TreeNode("Weather field texture")){Preview(5);ImGui::TreePop();}
            ImGui::EndTabItem();
        }ImGui::EndTabBar();
    }
}
inline void Resources()
{
    ImGui::Text("Static list %zu | dynamic %zu | water %zu | streamed islands %zu",g_staticObjects.size(),g_dynamicObjects.size(),g_waterObjects.size(),g_worldIslandInstances.size());
    const auto& meshes=PirateRenderDX11::MeshTable()->Statistics();
    ImGui::Text("DX11 mesh registry: live %llu | created %llu | imported %llu",static_cast<unsigned long long>(meshes.live),static_cast<unsigned long long>(meshes.created),static_cast<unsigned long long>(meshes.imported));
    ImGui::Text("HLOD groups %llu | selected %llu | culled %llu | submitted draws %llu",static_cast<unsigned long long>(TownHlod::counts.groups),static_cast<unsigned long long>(TownHlod::counts.selected),static_cast<unsigned long long>(TownHlod::counts.culled),static_cast<unsigned long long>(TownHlod::counts.draws));
    ComPtr<IDXGIDevice> dxgi;ComPtr<IDXGIAdapter> adapter;ComPtr<IDXGIAdapter3> adapter3;
    if(SUCCEEDED(g_renderer.device.As(&dxgi))&&SUCCEEDED(dxgi->GetAdapter(&adapter))&&SUCCEEDED(adapter.As(&adapter3))) {
        DXGI_QUERY_VIDEO_MEMORY_INFO memory{};
        if(SUCCEEDED(adapter3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&memory)))
            ImGui::Text("DXGI local memory usage %.1f MiB / budget %.1f MiB",double(memory.CurrentUsage)/(1024*1024),double(memory.Budget)/(1024*1024));
    }
    ImGui::TextDisabled("Resource values come from this process's Direct3D 11 renderer.");
    ImGui::SeparatorText("Object inspection");
    if(ImGui::Button("Pick object in scene"))PirateGraphics::workbench.picking=true;
    ImGui::SameLine();if(ImGui::Button("Clear selection"))picked={};
    ImGui::TextWrapped("Picking uses visible scene lists and conservative bounds, not per-pixel triangle hits. The result is a snapshot of the selected source mesh.");
    if(!picked.valid){ImGui::TextDisabled("No object selected.");return;}
    ImGui::Text("Source: %s | %s",picked.group.c_str(),picked.name.c_str());
    ImGui::Text("Vertices %u | indices %u | source triangles %u",picked.vertices,picked.indices,picked.indices/3);
    ImGui::Text("Position %.2f %.2f %.2f | bounds radius %.2f",picked.center.x,picked.center.y,picked.center.z,picked.radius);
    ImGui::Text("Reflection eligible %s | shadow eligible %s | glass %s",picked.reflection?"yes":"no",picked.shadow?"yes":"no",picked.glass?"yes":"no");
    if(picked.authored) {
        ImGui::Text("Material surface %.3f %.3f %.3f %.3f",picked.surface.x,picked.surface.y,picked.surface.z,picked.surface.w);
        ImGui::Text("Base map %s | normal %s | surface map %s",picked.maps[0]?"present":"absent",picked.maps[1]?"present":"absent",picked.maps[2]?"present":"absent");
    }
    ImGui::TextDisabled("Per-object GPU cost and exact LOD draw selection are not collected.");
}
inline void Developer()
{
    DrawLeviathanEncounterControls();
    ImGui::TextWrapped("Development-only gameplay tools. These modify the live session; use a temporary test profile.");
    ImGui::Checkbox("Collision diagnostics",&g_game.debugCollision);
    bool speed=g_game.debugShipSpeed10x;if(ImGui::Checkbox("Ship speed 10x",&speed))ToggleDebugShipSpeed10x();
    bool time=g_game.debugWorldTime10x;if(ImGui::Checkbox("World clock 10x",&time))ToggleDebugWorldTime10x();
    bool god=g_game.debugCaptainInvincible;if(ImGui::Checkbox("Captain invincible",&god))ToggleDebugCaptainInvincible();
    if(ImGui::CollapsingHeader("Camera / movement")) {
        ImGui::Checkbox("Camera damping",&g_game.debugPlayerCameraDampingEnabled);
        ImGui::Checkbox("Camera look ahead",&g_game.debugPlayerCameraLookAheadEnabled);
        if(ImGui::Checkbox("Camera vertical damping",&g_game.debugPlayerCameraVerticalDampingEnabled))g_game.playerCameraVerticalAnchorInitialized=false;
        if(ImGui::Checkbox("Camera arm recovery",&g_game.debugPlayerCameraOcclusionRecoveryEnabled))g_game.playerCameraArmInitialized=false;
        ImGui::Checkbox("Movement smoothing",&g_game.debugPlayerPlanarSmoothingEnabled);
        if(ImGui::Checkbox("Facing smoothing",&g_game.debugPlayerFacingSmoothingEnabled))g_game.desiredFacingYaw=g_game.captainYaw;
        ImGui::Checkbox("Movement lean",&g_game.debugPlayerMovementLeanEnabled);
        ImGui::Checkbox("Slope projection",&g_game.debugPlayerSlopeProjectionEnabled);
        ImGui::Checkbox("Step-up",&g_game.debugPlayerStepUpEnabled);
        if(ImGui::Checkbox("Jump assist",&g_game.debugPlayerJumpForgivenessEnabled)){g_game.playerJumpBufferTimer=0;g_game.playerCoyoteTimer=0;}
    }
    if(ImGui::CollapsingHeader("Ship / inventory")) {
        if(ImGui::Button("Repair hull")){g_game.ship.hull=MaxHull();ClampShipDerivedStats();}
        ImGui::SameLine();if(ImGui::Button("Supplies +5"))AddDebugShipSupplies();
        if(ImGui::Button("Gold +100"))g_game.ship.gold+=100;
        ImGui::SliderInt("Item index",&g_game.debugItemIndex,0,int(kItems.size())-1);
        if(ImGui::Button("Add selected item"))AddDebugItem();ImGui::SameLine();if(ImGui::Button("Add wearable set"))AddDebugWearableSet();
    }

}
}

void RenderGraphicsWorkbenchDX11()
{
    PirateGraphics::RequestRainWorkbenchGlyphs();
    PirateGraphicsPresets::Tick();
    auto& work=PirateGraphics::workbench;
    CloudBrushUi::drawn=false;
    work.compact=g_game.debugFpsVisible;
    if(!Tidebreak::Playable()&&!g_game.debugPanelOpen&&!work.compact&&!OceanQuery::showContacts&&!PerformanceAbba::running&&!CloudCutAabb::running&&!PirateGraphicsPresets::comparisonHeld) {
        CloudBrush::EndStroke();return;
    }
    PirateGraphicsDX11::Initialize();PirateGraphics::UpdateDpi(g_renderer.hwnd);
    if(PirateGraphics::presetNameGlyphsDirty) {
        ImGui_ImplDX11_InvalidateDeviceObjects();
        PirateGraphics::LoadWorkbenchFonts();
    }
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
    if(Tidebreak::Playable() && !g_game.pauseMenuOpen) Tidebreak::Draw();
    PerformanceAbba::DrawOverlay();
    CloudCutAabb::DrawOverlay();
    if(work.picking&&g_game.debugPanelOpen) {
        ImGui::SetNextWindowPos(ImVec2(20,20));
        ImGui::Begin("Pick scene object",nullptr,ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextUnformatted("Click the scene to inspect an object's bounds. Esc cancels.");ImGui::End();
    } else if((WorkbenchLanguage::active=g_game.debugPanelOpen)&&PirateGraphics::BeginWorkbench(g_game.debugPanelOpen,g_game.debugPanelPage,"Direct3D 11")) {
        switch(PirateGraphics::ClampPage(g_game.debugPanelPage)) {
        case 0:PirateGraphicsDX11::Overview();break;
        case 1:
            PirateGraphics::FramePlot();
            PirateGraphicsDX11::PassTable();
            PirateGraphicsDX11::CloudRenderPathControls();PirateGraphicsDX11::PresentationControls();PirateGraphicsDX11::CloudComposeControls();
            PirateGraphics::DrawVisualEquivalentCandidatesUi();
            CloudCutAabb::DrawUi();PerformanceLog::DrawUi();PerformanceAbba::DrawUi();
            ImGui::Text("Present CPU %.3f ms (includes waiting) | query slots pending %u",g_game.debugPassPresentCpuMs,g_game.debugOceanGpuQueriesPending);break;
        case 2: {
            ImGui::TextWrapped("Actual rendering resources; availability depends on this scene. GPU timings retain their source frame.");
            if(ImGui::BeginCombo("Resource",PirateGraphicsDX11::BufferNames[work.buffer])) {
                for(int i=0;i<int(PirateGraphicsDX11::BufferNames.size());++i)
                    if(ImGui::Selectable(PirateGraphicsDX11::BufferNames[i],work.buffer==i))work.buffer=i;
                ImGui::EndCombo();
            }
            PirateGraphicsDX11::Preview(work.buffer);
            if(ImGui::CollapsingHeader("Recorded GPU stages"))PirateGraphicsDX11::PassTable();break;
        }
        case 3:PirateGraphicsDX11::Lighting();break;
        case 4:PirateGraphicsDX11::Environment();break;
        case 5:PirateGraphicsDX11::Resources();break;
        case 6:PirateGraphicsDX11::Developer();break;
        case 7:ImGui::BeginDisabled(PirateGraphicsPresets::Busy());PirateGraphics::DrawShowcaseUi(true);ImGui::EndDisabled();break;
        case 8:ImGui::BeginDisabled(PirateGraphicsPresets::comparisonHeld);PirateGraphics::DrawCameraUi(true);ImGui::EndDisabled();
            if(PirateGraphicsPresets::comparisonHeld)ImGui::TextWrapped("The manual parameter comparison holds this camera. Change FOV through a stored parameter set, or end the hold to move again.");break;
        case 9:PirateGraphics::DrawParameterPresetsUi();break;
        case 10:PirateGraphics::DrawRainWorkbenchUi();break;
        }PirateGraphics::EndWorkbench();
    }
    WorkbenchLanguage::active=false;
    if(PirateGraphicsPresets::comparisonHeld&&!g_game.debugPanelOpen) {
        ImGui::SetNextWindowPos(ImVec2(15,115),ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(.85f);
        ImGui::Begin("Parameter comparison held",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextUnformatted("World paused; camera position and orientation held. F1: full controls.");
        for(std::size_t slot=0;slot<2;++slot) {
            ImGui::PushID(int(slot));ImGui::BeginDisabled(PirateGraphicsPresets::slots[slot].empty()||PirateGraphicsPresets::Busy());
            if(ImGui::Button(slot==0?"Apply A":"Apply B")) {
                std::string error;const bool applied=PirateGraphicsPresets::ApplySlot(slot,error);
                PirateGraphics::ParameterPresetsUi::Feedback(applied,applied?(slot==0?"Applied A":"Applied B"):error);
            }
            ImGui::EndDisabled();ImGui::PopID();ImGui::SameLine();
        }
        if(ImGui::Button("End held comparison"))PirateGraphicsPresets::EndComparison();
        ImGui::End();
    }
    g_game.debugFpsVisible=work.compact;
    if(work.compact) {
        const bool creatureControl=PirateControlledCreature::OwnsPlayer();
        ImGui::SetNextWindowPos(ImVec2(creatureControl?15:ImGui::GetIO().DisplaySize.x-15,15),
            ImGuiCond_Always,ImVec2(creatureControl?0.0f:1.0f,0));
        ImGui::SetNextWindowBgAlpha(.72f);
        ImGui::Begin("Frame telemetry",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoSavedSettings);
        ImGui::Text("DX11 | %.1f FPS | %.2f ms | P99 %.2f",g_game.debugFps,g_game.debugFrameTimeMs,work.history.Percentile(.99f));
        ImGui::Text("CPU update %.2f | render %.2f",g_game.debugSysUpdateGameCpuMs,g_game.debugSysRenderCpuMs);
        if(g_game.mode==PlayerMode::ShipSteering && !creatureControl) {
            const char* blocked=HelmInputBlockReason();
            ImGui::Text("Helm %s | keys %X | throttle %.1f | rudder %.1f",
                blocked?blocked:"gameplay",PirateGraphics::helmGameKeys,PirateGraphics::helmThrottle,PirateGraphics::helmRudder);
            if(std::strcmp(PirateGraphics::helmDriveBlock,"none")!=0)
                ImGui::Text("Drive: %s",PirateGraphics::helmDriveBlock);
        }
        const auto& frame=g_game.debugOceanGpuPassTimings[size_t(OceanGpuPass::FrameTotal)];
        if(frame.hasTiming)ImGui::Text("Render GPU %.3f ms (excludes Present), source %llu",frame.ms,static_cast<unsigned long long>(frame.sourceFrame));
        else ImGui::TextUnformatted("Render GPU: pending / unavailable");
        ImGui::End();
    }
    PirateGraphicsDX11::DrawWaterContactMarkers();
    ImGui::Render();ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if(!g_game.debugPanelOpen)work.picking=false;
    if(!CloudBrushUi::drawn)CloudBrush::EndStroke();
    // Creature orbit cameras share the fly-camera pose, but own gameplay mouse capture.
    if(PirateGraphics::flyCamera.enabled && !PirateControlledCreature::OwnsPlayer() &&
        g_game.mouseCaptured)CaptureMouse(g_renderer.hwnd,false);
}

void CaptureGraphicsWorkbenchCamera(const XMMATRIX& view,const XMMATRIX& projection)
{
    XMStoreFloat4x4(&PirateGraphicsDX11::inverseViewProjection,XMMatrixInverse(nullptr,view*projection));
    PirateGraphicsDX11::cameraReady=true;
}

#include "pirate_graphics_showcase_present_dx11.h"
