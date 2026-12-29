#pragma once
#include "rendering/atmosphere/pirate_environment_palette.h"
#include "rendering/water/pirate_water_style_tuning.h"

namespace PirateGraphicsDX11
{
inline bool PaletteColorWheel(const char* label,XMFLOAT3& color,const XMFLOAT3& original)
{
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    float srgb[]={WaterStyleTuning::ColorToSrgb(color.x),WaterStyleTuning::ColorToSrgb(color.y),
        WaterStyleTuning::ColorToSrgb(color.z)};
    ImGui::SetNextItemWidth(std::max(1.0f,std::min(260.0f*PirateGraphics::currentDpi,ImGui::GetContentRegionAvail().x)));
    bool changed=ImGui::ColorPicker3("##wheel",srgb,ImGuiColorEditFlags_PickerHueWheel|
        ImGuiColorEditFlags_DisplayRGB|ImGuiColorEditFlags_DisplayHex|ImGuiColorEditFlags_InputRGB|
        ImGuiColorEditFlags_NoAlpha);
    if(changed)color={WaterStyleTuning::ColorFromSrgb(srgb[0]),WaterStyleTuning::ColorFromSrgb(srgb[1]),
        WaterStyleTuning::ColorFromSrgb(srgb[2])};
    if(ImGui::Button("Restore this color")){color=original;changed=true;}
    ImGui::PopID();
    return changed;
}
inline bool WaterBandPaletteControls(int look)
{
    const int count=WaterStyleTuning::PaletteCount(look);
    if(count==0||!ImGui::CollapsingHeader("Style color bands",ImGuiTreeNodeFlags_DefaultOpen))return false;
    static int selected[kWaterRenderLookCount]{};
    const auto index=static_cast<size_t>(std::clamp(look,0,kWaterRenderLookCount-1));
    const char* legacyLabels[]={"Shadow water","Middle water","Lit water","Foam / pale accents"};
    const char* const* labels=WaterStyleTuning::IsInkWash(look)?WaterStyleTuning::inkPaletteNames:legacyLabels;
    auto& colors=WaterStyleTuning::ForLook(look).palette;
    ImGui::PushID("WaterBands");
    ImGui::Combo("Band to edit",&selected[index],labels,count);
    for(int i=0;i<count;++i) {
        if(i)ImGui::SameLine();
        const auto& c=colors[static_cast<size_t>(i)];
        if(ImGui::ColorButton(labels[i],ImVec4(WaterStyleTuning::ColorToSrgb(c.x),
            WaterStyleTuning::ColorToSrgb(c.y),WaterStyleTuning::ColorToSrgb(c.z),1)))selected[index]=i;
    }
    const auto band=static_cast<size_t>(std::clamp(selected[index],0,count-1));
    bool changed=PaletteColorWheel(labels[band],colors[band],WaterStyleTuning::defaults[index].palette[band]);
    if(ImGui::Button("Restore all bands")){WaterStyleTuning::ResetPalette(look);changed=true;}
    ImGui::TextWrapped(WaterStyleTuning::IsInkWash(look)?
        "White paper colors calm water. Dilute ink also tints spray and water sheets.":
        "The water body color shifts the water bands. Foam uses its own pale color. Each style keeps its palette.");
    ImGui::PopID();
    return changed;
}
inline bool CloudPaletteControls()
{
    ImGui::PushID("CloudPalette");
    static int selected=0;
    const char* labels[]={"Normal clouds","Storm clouds"};
    ImGui::Combo("Cloud color to edit",&selected,labels,2);
    auto& tint=selected==0?CloudMaterial::settings.tint:CloudMaterial::settings.stormTint;
    XMFLOAT3 color{tint.x,tint.y,tint.z};
    bool changed=PaletteColorWheel(labels[selected],color,{1,1,1});
    if(changed)tint={color.x,color.y,color.z,1};
    if(ImGui::Button("Restore both cloud colors")) {
        CloudMaterial::settings.tint={1,1,1,1};CloudMaterial::settings.stormTint={1,1,1,1};changed=true;
    }
    ImGui::TextWrapped("White keeps the original cloud colors. Sunlight, self-shadowing and weather still apply. Shape and density are separate.");
    ImGui::PopID();
    return changed;
}
inline bool EnvironmentPaletteControls()
{
    bool changed=false;
    auto& p=EnvironmentPalette::settings;
    if(ImGui::CollapsingHeader("Fog / sky colors")) {
        ImGui::PushID("SkyPalette");
        static int selected=0;
        const char* labels[]={"Fog tint","Day sky tint","Horizon tint","Sunset sky tint","Night sky tint"};
        XMFLOAT3* colors[]={&p.fog,&p.skyDay,&p.skyHorizon,&p.skySunset,&p.skyNight};
        ImGui::Combo("Color to edit",&selected,labels,5);
        changed|=PaletteColorWheel(labels[selected],*colors[selected],{1,1,1});
        if(ImGui::Button("Restore fog and sky colors")){p.fog={1,1,1};EnvironmentPalette::ResetSky();changed=true;}
        ImGui::TextWrapped("White keeps the original palette. These tints follow the day/night cycle and weather. Fog density and visibility stay separate.");
        ImGui::PopID();
    }
    if(ImGui::CollapsingHeader("Sunlight / sea glint colors")) {
        ImGui::PushID("SunPalette");
        static int selected=0;
        const char* labels[]={"Sunlight tint","Sea glint tint"};
        ImGui::Combo("Color to edit",&selected,labels,2);
        changed|=PaletteColorWheel(labels[selected],selected==0?p.sun:p.seaGlint,{1,1,1});
        if(ImGui::Button("Restore sunlight and glint colors")){p.sun={1,1,1};p.seaGlint={1,1,1};changed=true;}
        ImGui::TextWrapped("Sunlight colors scene lighting, cloud light and water highlights. Sea glint adds a water-only tint. White follows the original sun colors; intensity still follows weather and sun height. The sun disc keeps its original appearance.");
        ImGui::PopID();
    }
    if(changed) {
        CloudVolume::valid=false;
        g_renderer.cloudHistoryValid=false;
        g_renderer.cloudTemporalFrameIndex=0;
    }
    return changed;
}
}
