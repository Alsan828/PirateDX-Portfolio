#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iomanip>
#include <locale>
#include <sstream>
#include "pirate_environment_style.h"
#include "gameplay/environment/pirate_feather_weather_test.h"
#include "gameplay/runtime/pirate_voyage_runtime.h"
#include "diagnostics/graphics/pirate_graphics_workbench.h"
#include "pirate_cloud_brush.h"

// Retained material banks for unified and legacy low/middle cloud recipes;
// weather, layer controls and the shared post-process layout stay separate.
namespace CloudMaterial
{
struct alignas(16) Constants
{
    XMFLOAT4 shape0{0,1,1,1}; // shape bias, contrast, wisp evolution speed, boundary curl
    XMFLOAT4 shape1{0,1,1,1}; // erosion bias, erosion strength, optical density, edge detail size
    XMFLOAT4 lighting{1,1,1,1}; // light-path shadow, ambient fill, multi-scatter, phase focus
    XMFLOAT4 tint{1,1,1,1};
    XMFLOAT4 stormTint{1,1,1,1};
    XMFLOAT4 lightning{1,1,1,0}; // core radiance, fill radiance, reserved, reserved
    XMFLOAT4 unifiedGeometry{480,1200,.8f,.22f}; // depth, map tile size, altitude variation, dry thickness
    XMFLOAT4 unifiedHumidity{.65f,.90f,.82f,.95f}; // transition start/end, wet thickness, wet fill
    XMFLOAT4 unifiedShape{.75f,.40f,.12f,.12f}; // upper cloud amount, height separation, softness, edge relief
    XMFLOAT4 legacyShape0{0,1,1,1}; // shape bias, contrast, secondary lobes, boundary curl
    XMFLOAT4 legacyShape1{0,1,1,1}; // erosion bias, erosion strength, optical density, detail size
    XMFLOAT4 legacyLighting{1,1,1,1}; // light-path shadow, ambient fill, multi-scatter, phase focus
    XMFLOAT4 legacyTint{1,1,1,1};
    XMFLOAT4 legacyStormTint{1,1,1,1};
    XMFLOAT4 legacyLightning{1,1,1,0}; // core radiance, fill radiance, medium cloud groups (default 1), reserved
    XMFLOAT4 middleLayer{1,240,320,.55f}; // enabled, base height, available height range, amount
    XMFLOAT4 middleShape{0,.65f,1,0}; // type: 0 Auto, 1 Altocumulus, 2 Altostratus; density, size, reserved
    XMFLOAT4 middleLighting0{0,1,1,1}; // enable, blend, self-shadow, multiple-scatter gain
    XMFLOAT4 middleLighting1{1,.35f,.75f,1}; // sky fill, local relief, forward weight, near-light sampling
    XMFLOAT4 middleLighting2{.5f,.5f,.65f,-.12f}; // order weight, extinction/anisotropy decay, forward/back g
    XMFLOAT4 middleDetail0{0,1,.86f,1.6f}; // enable, blend, primary lobe width, vertical separation
    XMFLOAT4 middleDetail1{1,1.25f,.85f,1.2f}; // broad amplitude, edge breakup, detail size, erosion
    XMFLOAT4 variant{-1,.65f,.65f,.35f}; // model (-1 tower cumulus, 0 unified, 1 legacy); height erosion, thin wisps, bottom occlusion
};
static_assert(sizeof(Constants)==368 && offsetof(Constants,unifiedGeometry)==96 &&
    offsetof(Constants,unifiedHumidity)==112 && offsetof(Constants,unifiedShape)==128 && offsetof(Constants,legacyShape0)==144 &&
    offsetof(Constants,middleLayer)==240 && offsetof(Constants,variant)==352,
    "Cloud material CPU/HLSL layout mismatch");
inline Constants settings{},lastUploaded{};
// Manual comparisons live only in this process, outside the 368-byte GPU layout.
inline std::array<Constants,2> slots{};
inline std::array<bool,2> slotValid{};
inline ComPtr<ID3D11Buffer> buffer;
inline bool uploaded=false;
inline bool voyageBankProgramsReady=false;
inline uint64_t revisions=0;

inline float Bounded(float value,float neutral,float minimum,float maximum)
{
    return std::isfinite(value) ? std::clamp(value,minimum,maximum) : neutral;
}
inline Constants Resolve()
{
    Constants value=settings;
    value.shape0={Bounded(value.shape0.x,0,-.15f,.15f),Bounded(value.shape0.y,1,.5f,1.5f),
        Bounded(value.shape0.z,1,0,3),Bounded(value.shape0.w,1,0,2)};
    value.shape1={Bounded(value.shape1.x,0,-.25f,.25f),Bounded(value.shape1.y,1,0,2),
        Bounded(value.shape1.z,1,0,2),Bounded(value.shape1.w,1,.25f,4)};
    value.lighting={Bounded(value.lighting.x,1,.25f,2),Bounded(value.lighting.y,1,0,2),
        Bounded(value.lighting.z,1,0,2),Bounded(value.lighting.w,1,.5f,1.1f)};
    for (auto* color:{&value.tint,&value.stormTint})
        *color={Bounded(color->x,1,0,2),Bounded(color->y,1,0,2),Bounded(color->z,1,0,2),1};
    value.lightning={Bounded(value.lightning.x,1,0,2),Bounded(value.lightning.y,1,0,2),
        Bounded(value.lightning.z,1,0,1)>=.5f ? 1.0f : 0.0f,0};
    value.unifiedGeometry={Bounded(value.unifiedGeometry.x,480,80,800),
        Bounded(value.unifiedGeometry.y,1200,300,4000),Bounded(value.unifiedGeometry.z,.8f,0,1),
        Bounded(value.unifiedGeometry.w,.22f,.08f,.5f)};
    const float start=Bounded(value.unifiedHumidity.x,.65f,0,.98f);
    value.unifiedHumidity={start,Bounded(value.unifiedHumidity.y,.90f,start+.01f,1),
        Bounded(value.unifiedHumidity.z,.82f,.3f,.95f),Bounded(value.unifiedHumidity.w,.95f,0,1)};
    value.unifiedShape={Bounded(value.unifiedShape.x,.75f,0,1),Bounded(value.unifiedShape.y,.40f,0,.65f),
        Bounded(value.unifiedShape.z,.12f,.02f,.3f),Bounded(value.unifiedShape.w,.12f,0,.3f)};
    value.legacyShape0={Bounded(value.legacyShape0.x,0,-.15f,.15f),Bounded(value.legacyShape0.y,1,.5f,1.5f),
        Bounded(value.legacyShape0.z,1,0,2),Bounded(value.legacyShape0.w,1,0,2)};
    value.legacyShape1={Bounded(value.legacyShape1.x,0,-.25f,.25f),Bounded(value.legacyShape1.y,1,0,2),
        Bounded(value.legacyShape1.z,1,0,2),Bounded(value.legacyShape1.w,1,.5f,2)};
    value.legacyLighting={Bounded(value.legacyLighting.x,1,.25f,2),Bounded(value.legacyLighting.y,1,0,2),
        Bounded(value.legacyLighting.z,1,0,2),Bounded(value.legacyLighting.w,1,.5f,1.1f)};
    for (auto* color:{&value.legacyTint,&value.legacyStormTint})
        *color={Bounded(color->x,1,0,2),Bounded(color->y,1,0,2),Bounded(color->z,1,0,2),1};
    value.legacyLightning={Bounded(value.legacyLightning.x,1,0,2),Bounded(value.legacyLightning.y,1,0,2),
        Bounded(value.legacyLightning.z,1,0,1)>=.5f ? 1.0f : 0.0f,0};
    value.middleLayer={Bounded(value.middleLayer.x,1,0,1)>=.5f ? 1.0f : 0.0f,
        Bounded(value.middleLayer.y,240,240,390),Bounded(value.middleLayer.z,320,24,360),
        Bounded(value.middleLayer.w,.55f,0,1)};
    value.middleShape={std::round(Bounded(value.middleShape.x,0,0,2)),
        Bounded(value.middleShape.y,.65f,0,1.5f),Bounded(value.middleShape.z,1,.5f,2),0};
    value.middleLighting0={Bounded(value.middleLighting0.x,0,0,1)>=.5f ? 1.0f : 0.0f,
        Bounded(value.middleLighting0.y,1,0,1),Bounded(value.middleLighting0.z,1,.25f,2),
        Bounded(value.middleLighting0.w,1,0,2)};
    value.middleLighting1={Bounded(value.middleLighting1.x,1,0,2),
        Bounded(value.middleLighting1.y,.35f,0,1),Bounded(value.middleLighting1.z,.75f,0,1),
        Bounded(value.middleLighting1.w,1,0,1)};
    value.middleLighting2={Bounded(value.middleLighting2.x,.5f,0,.8f),
        Bounded(value.middleLighting2.y,.5f,.1f,1),Bounded(value.middleLighting2.z,.65f,.1f,.85f),
        Bounded(value.middleLighting2.w,-.12f,-.5f,0)};
    value.middleDetail0={Bounded(value.middleDetail0.x,0,0,1)>=.5f ? 1.0f : 0.0f,
        Bounded(value.middleDetail0.y,1,0,1),Bounded(value.middleDetail0.z,.86f,.7f,1),
        Bounded(value.middleDetail0.w,1.6f,1,2)};
    value.middleDetail1={Bounded(value.middleDetail1.x,1,0,1),
        Bounded(value.middleDetail1.y,1.25f,0,1.5f),Bounded(value.middleDetail1.z,.85f,.5f,2),
        Bounded(value.middleDetail1.w,1.2f,0,2)};
    value.variant={std::round(Bounded(value.variant.x,Constants{}.variant.x,-1,1)),
        Bounded(value.variant.y,.65f,0,1),Bounded(value.variant.z,.65f,0,1),Bounded(value.variant.w,.35f,0,1)};
    return value;
}
inline bool Legacy() { return !FeatherWeather::Volume() && settings.variant.x>=.5f; }
inline bool TowerCumulus() { return FeatherWeather::Volume() || settings.variant.x<-.5f; }
inline Constants Effective(Constants value)
{
    if(FeatherWeather::Volume())return Constants{};
    // This transient bit selects the matching CPU contact field. It is never
    // serialized into a cloud material or applied to an authored sky.
    value.middleShape.w=voyageBankProgramsReady && value.variant.x<-.5f &&
        g_game.scene==SceneKind::WorldMap && g_game.debugCloudVisibilityOptimization &&
        !PirateVoyage::authoredAtmosphere && !FeatherWeather::Active() &&
        !CloudBrush::editing && !CloudBrush::stroke && !(CloudBrush::layout && CloudBrush::layout->hasEdits) &&
        g_game.debugCloudDiagnosticView==0 && g_game.debugCloudMorphologyView==0 &&
        !g_game.debugCloudRawAtmosphere && !g_game.debugCloudUnErodedBody &&
        PirateGraphics::workbench.cloudSharedNativeTrace ? 1.f : 0.f;
    const float style=EnvironmentStyle::active[EnvironmentStyle::Cloud];
    if (style==0.0f || value.variant.x>=.5f) return value;
    const float reserve=style*EnvironmentStyle::Unit(EnvironmentStyle::ink.reserve);
    const float wetEdge=style*EnvironmentStyle::Unit(EnvironmentStyle::ink.wetEdge);
    const float pigment=EnvironmentStyle::CloudPigment();
    const auto blend=[](float from,float to,float amount) { return from+(to-from)*amount; };
    value.unifiedGeometry.y=blend(value.unifiedGeometry.y,1800.0f,style);
    value.unifiedGeometry.w=blend(value.unifiedGeometry.w,.135f,reserve);
    value.unifiedShape.x=blend(value.unifiedShape.x,.54f,reserve);
    value.unifiedShape.z=blend(value.unifiedShape.z,.22f,wetEdge);
    value.shape1.w=blend(value.shape1.w,1.55f,wetEdge);
    // Preserve the illumination gradient and avoid a weather lookup solely
    // for pigment by applying the same response to both tint endpoints.
    for (auto* tint:{&value.tint,&value.stormTint})
    {
        tint->x*=1.0f-.57f*pigment;
        tint->y*=1.0f-.54f*pigment;
        tint->z*=1.0f-.49f*pigment;
    }
    return value;
}
inline void SelectLegacy(bool legacy) { settings.variant.x=legacy?1.0f:0.0f; }
inline void SelectTowerCumulus(bool enabled) { settings.variant.x=enabled?-1.0f:0.0f; }
inline const char* ModelName(const Constants& value)
{
    if(value.variant.x<-.5f)return "tower_cumulus_v1";
    return value.variant.x>=.5f?"legacy_low_and_middle_v1":"unified_height_erosion_wisps_v3";
}
inline void Reset() { settings=Constants{}; }
inline bool Neutral()
{
    const auto current=Resolve();
    const Constants neutral{};
    std::array<float,sizeof(Constants)/sizeof(float)> currentValues{},neutralValues{};
    std::memcpy(currentValues.data(),&current,sizeof(Constants));
    std::memcpy(neutralValues.data(),&neutral,sizeof(Constants));
    return currentValues==neutralValues;
}
inline bool Store(std::size_t slot)
{
    if(slot>=slots.size())return false;
    slots[slot]=Resolve();slotValid[slot]=true;
    return true;
}
inline bool Load(std::size_t slot)
{
    if(slot>=slots.size()||!slotValid[slot])return false;
    settings=slots[slot];
    return true;
}
inline void ClearSlots() { slots={};slotValid={}; }
inline std::string SnapshotText()
{
    const auto value=Resolve();
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text<<std::setprecision(6)<<"{\n  \"cloud_material_version\": 11";
    const auto number=[&](const char* name,float field) { text<<",\n  \""<<name<<"\": "<<field; };
    number("cloud_algorithm",value.variant.x);
    number("height_erosion",value.variant.y);
    number("thin_wisp_retention",value.variant.z);
    number("bottom_occlusion",value.variant.w);
    std::array<float,sizeof(Constants)/sizeof(float)> parameters{};
    std::memcpy(parameters.data(),&value,sizeof(value));
    text<<",\n  "<<char(34)<<"all_parameters"<<char(34)<<": [";
    for(std::size_t i=0;i<parameters.size();++i){if(i)text<<',';text<<parameters[i];}
    text<<']';
    number("shape_bias",value.shape0.x);number("shape_contrast",value.shape0.y);
    number("edge_breakup",value.shape0.w);
    number("edge_detail_size",value.shape1.w);
    number("wisp_evolution_speed",value.shape0.z);
    number("erosion_bias",value.shape1.x);number("erosion_strength",value.shape1.y);
    number("density",value.shape1.z);
    number("unifiedGeometry_x",value.unifiedGeometry.x);
    number("unifiedGeometry_y",value.unifiedGeometry.y);
    number("unifiedGeometry_z",value.unifiedGeometry.z);
    number("unifiedGeometry_w",value.unifiedGeometry.w);
    number("unifiedHumidity_x",value.unifiedHumidity.x);
    number("unifiedHumidity_y",value.unifiedHumidity.y);
    number("unifiedHumidity_z",value.unifiedHumidity.z);
    number("unifiedHumidity_w",value.unifiedHumidity.w);
    number("unifiedShape_x",value.unifiedShape.x);
    number("unifiedShape_y",value.unifiedShape.y);
    number("unifiedShape_z",value.unifiedShape.z);
    number("unifiedShape_w",value.unifiedShape.w);
    number("shadow_depth",value.lighting.x);
    number("ambient_fill",value.lighting.y);number("multiple_scattering",value.lighting.z);
    number("rim_focus",value.lighting.w);
    text<<",\n  \"normal_tint\": ["<<value.tint.x<<", "<<value.tint.y<<", "<<value.tint.z<<"]"
        <<",\n  \"storm_tint\": ["<<value.stormTint.x<<", "<<value.stormTint.y<<", "<<value.stormTint.z<<"]";
    number("lightning_core",value.lightning.x);number("lightning_fill",value.lightning.y);
    text<<"\n}\n";
    return text.str();
}
inline void Initialize()
{
    buffer.Reset();uploaded=false;
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(Constants);desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if(FAILED(g_renderer.device->CreateBuffer(&desc,nullptr,&buffer)))
        throw std::runtime_error("Cloud material constant buffer creation failed");
}
inline bool Prepare()
{
    settings=Resolve();
    Constants effective=Effective(settings);
    // Fixed presets are spatially uniform when AUTO reaches zero. There is
    // then no distant precipitation in excess of that at the observer.
    // This GPU-only bit never becomes part of a saved material.
    effective.lightning.w=TowerCumulus() && g_game.debugWeatherPresetWeights[0]>0.0001f ? 1.0f : 0.0f;
    // Ordinary regional lighting tests this lane against 0.5. In voyage AUTO
    // it also carries an exact 22-bit integer for the high-air phase and fade.
    if(effective.middleShape.w>.5f && !g_game.debugWeatherManual && effective.lightning.w>.5f) {
        const unsigned phase=(g_game.weatherSeed*2654435761u)>>20;
        const unsigned weight=static_cast<unsigned>(std::round(std::clamp(g_game.debugWeatherPresetWeights[0],0.f,1.f)*1023.f));
        effective.lightning.w=static_cast<float>(2u+(phase<<10)+weight);
    }
    const bool changed=!uploaded || std::memcmp(&effective,&lastUploaded,sizeof(Constants))!=0;
    if(changed)
    {
        Constants gpu=effective;
        if(Legacy()) {
            gpu.shape0=settings.legacyShape0;
            gpu.shape1=settings.legacyShape1;
            gpu.lighting=settings.legacyLighting;
            gpu.tint=settings.legacyTint;
            gpu.stormTint=settings.legacyStormTint;
            gpu.lightning=settings.legacyLightning;
        }
        g_renderer.context->UpdateSubresource(buffer.Get(),0,nullptr,&gpu,0,0);
        lastUploaded=effective;uploaded=true;++revisions;
    }
    return changed;
}
inline void Bind()
{
    ID3D11Buffer* cb=buffer.Get();
    g_renderer.context->PSSetConstantBuffers(2,1,&cb);
}
inline void Unbind()
{
    ID3D11Buffer* empty=nullptr;
    g_renderer.context->PSSetConstantBuffers(2,1,&empty);
}
}
