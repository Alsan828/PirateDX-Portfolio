#pragma once
#include "rendering/atmosphere/pirate_cloud_brush.h"
#include <cstdio>
#include "pirate_cloud_brush_alternative.h"
#include "pirate_cloud_scene_library.h"

namespace CloudBrushUi
{
inline bool drawn=false;
inline ImVec2 lastPoint{};
inline std::uint64_t geometryRevision=0;
inline int geometryLayer=-1;
inline float draftBase=80,draftDepth=160;
inline void LayerControls()
{
    auto& selected=CloudBrush::activeLayer;
    selected=std::clamp(selected,0,CloudBrush::LayerCount-1);
    char label[96]{};
    const auto caption=[&](int i) {
        const auto& layer=CloudBrush::layout->layers[i];
        std::snprintf(label,sizeof(label),"Layer %d | %.0f .. %.0f m%s",i+1,layer.base,layer.base+layer.depth,
            layer.hasEdits?" *":"");
    };
    caption(selected);
    if(ImGui::BeginCombo("Height layer",label))
    {
        for(int i=0;i<CloudBrush::LayerCount;++i)
        {
            caption(i);
            if(ImGui::Selectable(label,selected==i)){selected=i;CloudBrush::EndStroke();}
        }
        ImGui::EndCombo();
    }
    std::array<int,CloudBrush::LayerCount> order{};
    for(int i=0;i<CloudBrush::LayerCount;++i)order[i]=i;
    std::sort(order.begin(),order.end(),[](int a,int b){
        const auto& layers=CloudBrush::layout->layers;
        return layers[a].base==layers[b].base?a<b:layers[a].base<layers[b].base;
    });
    const int position=int(std::find(order.begin(),order.end(),selected)-order.begin());
    ImGui::BeginDisabled(position==0);
    if(ImGui::Button("Lower layer")){selected=order[position-1];CloudBrush::EndStroke();}
    ImGui::EndDisabled();ImGui::SameLine();
    ImGui::BeginDisabled(position==CloudBrush::LayerCount-1);
    if(ImGui::Button("Upper layer")){selected=order[position+1];CloudBrush::EndStroke();}
    ImGui::EndDisabled();
    if(geometryRevision!=CloudBrush::revision||geometryLayer!=selected)
    {
        draftBase=CloudBrush::layout->layers[selected].base;draftDepth=CloudBrush::layout->layers[selected].depth;
        geometryRevision=CloudBrush::revision;geometryLayer=selected;
    }
    ImGui::SliderFloat("Layer base altitude (m)",&draftBase,0,2000,"%.0f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Layer depth (m)",&draftDepth,24,800,"%.0f",ImGuiSliderFlags_AlwaysClamp);
    if(ImGui::Button("Apply layer height"))CloudBrush::SetLayerHeight(selected,draftBase,draftDepth);
    const auto& layer=CloudBrush::layout->layers[selected];
    ImGui::Text("Editing layer %d / %d | current %.0f .. %.0f m",selected+1,CloudBrush::LayerCount,
        layer.base,layer.base+layer.depth);
    ImGui::TextWrapped("Paint, erase and smooth affect this height layer only. The same map position can hold clouds in several layers. Apply commits the height sliders as one undoable change.");
}
inline void Draw()
{
    if (!ImGui::CollapsingHeader("Cloud brush",ImGuiTreeNodeFlags_DefaultOpen)) return;
    drawn=true;
    const bool busy=PirateGraphicsPresets::Busy();
    const bool legacy=CloudMaterial::Legacy();
    const auto& camera=PirateGraphics::flyCamera;
    const bool cameraReady=(camera.enabled&&camera.initialized)||camera.seedReady;
    const auto& position=(camera.enabled&&camera.initialized?camera.pose:camera.seed).position;
    CloudScenesUi::Draw(busy);
    ImGui::BeginDisabled(busy||legacy);
    ImGui::Checkbox("Enable painted layout",&CloudBrush::enabled);
    ImGui::Checkbox("Paint on cloud map",&CloudBrush::editing);
    if(ImGui::Button("Alternative 1 - spiral storm"))
    {
        std::string error;
        if(!CloudBrushAlternative::LoadOrCreate(error))PirateGraphics::ParameterPresetsUi::Feedback(false,error);
        else PirateGraphics::ParameterPresetsUi::Feedback(true,"Loaded reference cloud alternative 1.");
    }
    ImGui::SliderFloat("Layout rotation (deg/s)",&CloudBrush::rotationSpeed,-2,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();if(ImGui::Button("Reset rotation"))CloudBrush::ResetRotation();
    ImGui::Checkbox("Layout lightning and thunder",&CloudBrush::storm);
    if(CloudBrush::storm)ImGui::SliderFloat("Lightning interval (s)",&CloudBrush::stormInterval,3,60,"%.0f",ImGuiSliderFlags_AlwaysClamp);
    LayerControls();
    if(ImGui::Combo("Cloud type for next strokes",&CloudBrush::cloudType,
        "Current cloud shape\0Fluffy cumulus\0Broken thin cloud\0Wispy strands\0Heavy storm cloud\0"))CloudBrush::EndStroke();
    ImGui::TextWrapped("Each stroke keeps its own cloud type. Different types may share the same height layer; overlap and smoothing blend their shapes. Changing this selector leaves previous strokes unchanged.");
    ImGui::Combo("Brush operation",&CloudBrush::mode,"Paint clouds\0Erase clouds\0Smooth\0");
    ImGui::SliderFloat("Brush radius (m)",&CloudBrush::radius,64,1000,"%.0f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Brush strength",&CloudBrush::strength,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::BeginDisabled(CloudBrush::undo.empty());
    if (ImGui::Button("Undo stroke")) CloudBrush::Undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Clear selected layer")) CloudBrush::Clear(CloudBrush::activeLayer);
    ImGui::SameLine();
    if (ImGui::Button("Clear all layers")) CloudBrush::Clear();
    ImGui::BeginDisabled(!cameraReady);
    if (ImGui::Button("Move all layers to camera"))
    {
        CloudBrush::Move(position[0],position[2]);
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("Drag inside this top-down map. Light colors add clouds and show their type in the selected height band. Blue erases that layer and natural clouds inside that band. Grey leaves it unchanged. The layout is anchored in world space. Esc stops painting. PRESETS / A-B saves all eight layers and their heights.");
    const float size=std::max(128.0f,std::min(ImGui::GetContentRegionAvail().x,360.0f));
    const ImVec2 start=ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##CloudBrushMap",ImVec2(size,size));
    const bool hovered=ImGui::IsItemHovered();
    const bool allowed=!busy&&!legacy&&CloudBrush::enabled&&CloudBrush::editing;
    const ImVec2 mouse=ImGui::GetIO().MousePos;
    const auto world=[&](const ImVec2& point) {
        return ImVec2(CloudBrush::layout->minimumX+(point.x-start.x)*CloudBrush::Span/size,
            CloudBrush::layout->minimumZ+(point.y-start.y)*CloudBrush::Span/size);
    };
    if (allowed&&hovered&&ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        CloudBrush::EndStroke();CloudBrush::stroke=true;lastPoint=world(mouse);
        CloudBrush::Dab(lastPoint.x,lastPoint.y,CloudBrush::strength);
    }
    else if (allowed&&hovered&&ImGui::IsMouseDown(ImGuiMouseButton_Left)&&CloudBrush::stroke)
    {
        const auto point=world(mouse);
        const float dx=point.x-lastPoint.x,dz=point.y-lastPoint.y;
        const float distance=std::sqrt(dx*dx+dz*dz);
        const float spacing=std::max(CloudBrush::Cell*.5f,CloudBrush::radius*.12f);
        const int count=std::max(1,int(std::ceil(distance/spacing)));
        // Cover fast drags with uniformly spaced dabs. Time-weight stationary
        // strokes so holding the mouse behaves the same at different FPS.
        const float amount=1-std::pow(1-CloudBrush::strength,
            distance>=spacing?1.0f:std::clamp(ImGui::GetIO().DeltaTime*12.0f,0.0f,1.0f));
        for (int i=1;i<=count;++i)
        {
            const float t=float(i)/count;
            CloudBrush::Dab(lastPoint.x+dx*t,lastPoint.y+dz*t,amount);
        }
        if (distance>=spacing) lastPoint=point;
    }
    else CloudBrush::EndStroke();

    auto* draw=ImGui::GetWindowDrawList();
    draw->PushClipRect(start,ImVec2(start.x+size,start.y+size),true);
    draw->AddRectFilled(start,ImVec2(start.x+size,start.y+size),IM_COL32(58,63,69,255));
    const float cell=size/CloudBrush::Size;
    const auto& layout=*CloudBrush::layout;
    for (int z=0;z<CloudBrush::Size;++z)
        for (int x=0;x<CloudBrush::Size;++x)
        {
            const float value=layout.layers[CloudBrush::activeLayer].pixels[z*CloudBrush::Size+x];
            if (std::abs(value)<.002f) continue;
            const int alpha=int(std::min(1.0f,std::abs(value))*255);
            const auto ink=CloudBrush::Unpack(layout.layers[CloudBrush::activeLayer].ink[z*CloudBrush::Size+x]);
            const float original=1-ink[0]-ink[1]-ink[2]-ink[3];
            const int red=int(240*original+220*ink[0]+155*ink[1]+205*ink[2]+170*ink[3]);
            const int green=int(239*original+235*ink[0]+200*ink[1]+190*ink[2]+165*ink[3]);
            const int blue=int(225*original+245*ink[0]+205*ink[1]+240*ink[2]+185*ink[3]);
            const auto color=value>0?IM_COL32(red,green,blue,alpha):IM_COL32(45,145,230,alpha);
            const ImVec2 a(start.x+x*cell,start.y+z*cell);
            draw->AddRectFilled(a,ImVec2(a.x+cell+.5f,a.y+cell+.5f),color);
        }
    const float phase=CloudBrush::Phase(g_game.timeSeconds),c=std::cos(phase),s=std::sin(phase);
    const float mx=layout.minimumX+CloudBrush::Span*.5f,mz=layout.minimumZ+CloudBrush::Span*.5f;
    const float dx=position[0]-mx,dz=position[2]-mz;
    const float cx=(mx+c*dx+s*dz-layout.minimumX)/CloudBrush::Span;
    const float cz=(mz-s*dx+c*dz-layout.minimumZ)/CloudBrush::Span;
    if (cameraReady&&cx>=0&&cz>=0&&cx<=1&&cz<=1)
        draw->AddCircleFilled(ImVec2(start.x+cx*size,start.y+cz*size),3,IM_COL32(255,170,55,255));
    if (hovered)
    {
        draw->AddCircle(mouse,CloudBrush::radius*size/CloudBrush::Span,IM_COL32(255,210,80,255),48,1.5f);
        const auto point=world(mouse);
        const float x=point.x-mx,z=point.y-mz;
        ImGui::SetTooltip("World X %.0f  Z %.0f | layer %d | %.0f .. %.0f m | cell 32 m",mx+c*x-s*z,mz+s*x+c*z,CloudBrush::activeLayer+1,
            layout.layers[CloudBrush::activeLayer].base,layout.layers[CloudBrush::activeLayer].base+layout.layers[CloudBrush::activeLayer].depth);
    }
    draw->AddRect(start,ImVec2(start.x+size,start.y+size),IM_COL32(150,150,150,255));
    draw->PopClipRect();
    ImGui::Text("World range X %.0f .. %.0f, Z %.0f .. %.0f",layout.minimumX,layout.minimumX+CloudBrush::Span,
        layout.minimumZ,layout.minimumZ+CloudBrush::Span);
    ImGui::Text("Undo %zu / 32 | layout revision %llu",CloudBrush::undo.size(),
        static_cast<unsigned long long>(CloudBrush::revision));
    ImGui::EndDisabled();
    if (legacy) ImGui::TextWrapped("Select unified clouds in Cloud material tuning to edit this layout.");
    if (!g_game.debugVolumetricCloudsEnabled)
        ImGui::TextWrapped("Enable Volumetric clouds below to display the painted layout.");
}
}
