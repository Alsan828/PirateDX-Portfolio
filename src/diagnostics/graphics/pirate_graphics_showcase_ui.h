#pragma once
#include "pirate_imgui_workbench.h"
#include "pirate_graphics_showcase.h"

namespace PirateGraphics
{
inline void DrawCameraUi(bool supported)
{
    if(!supported)ImGui::TextWrapped("The formal native WorldMap keeps its original camera contracts. Free camera is available in normal gameplay and native authored previews; its native WorldMap adapter must follow the migration owner.");
    ImGui::BeginDisabled(!supported);
    if(ImGui::Checkbox("Free camera (render view only)",&flyCamera.enabled)) {
        flyCamera.initialized=false;flyCamera.look=false;workbench.history={};
    }
    ImGui::TextWrapped("W/A/S/D fly, Q/E down/up, Shift faster, Ctrl slower. Hold RMB outside the tool window to look and move while the panel is open. Close F1 to move freely. Gameplay input is blocked during fly-camera control.");
    ImGui::TextWrapped("Island loading remains anchored to the real player. Flying beyond loaded scenery does not create or teleport gameplay objects.");
    ImGui::SliderFloat("Speed (m/s)",&flyCamera.speed,.1f,200,"%.1f",ImGuiSliderFlags_Logarithmic);
    ImGui::SliderFloat("Camera FOV",&flyCamera.pose.fov,15,120,"%.1f deg");
    ImGui::SliderFloat("Near clip",&flyCamera.nearClip,.01f,2,"%.3f m",ImGuiSliderFlags_Logarithmic);
    ImGui::SliderFloat("Far clip",&flyCamera.farClip,50,4000,"%.0f m",ImGuiSliderFlags_Logarithmic);
    ImGui::InputFloat3("Camera position",flyCamera.pose.position.data());
    if(ImGui::Button("Reset to gameplay / preview camera")){flyCamera.pose=flyCamera.seed;flyCamera.initialized=flyCamera.seedReady;}
    ImGui::SameLine();if(ImGui::Button("Return to original camera")){flyCamera.enabled=false;flyCamera.look=false;}
    ImGui::SeparatorText("Temporary camera bookmarks");
    for(int i=0;i<4;++i) {
        ImGui::PushID(i);ImGui::Text("View %d",i+1);ImGui::SameLine();
        if(ImGui::Button("Store")){flyCamera.bookmarks[i]=flyCamera.enabled?flyCamera.pose:flyCamera.seed;flyCamera.bookmarkValid[i]=flyCamera.seedReady;}
        ImGui::SameLine();ImGui::BeginDisabled(!flyCamera.bookmarkValid[i]);
        if(ImGui::Button("Recall")){flyCamera.pose=flyCamera.bookmarks[i];flyCamera.enabled=true;flyCamera.initialized=true;workbench.history={};}
        ImGui::EndDisabled();ImGui::PopID();
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("Camera settings and bookmarks are transient; no gameplay save is written.");
}
inline void DrawShowcaseUi(bool supported)
{
    if(!supported) {
        ImGui::TextWrapped("The shared demonstration controls are implemented by the normal game's renderer. The formal native WorldMap requires a separate adapter after migration; unconnected switches are intentionally unavailable here.");return;
    }
    auto& s=showcase;bool changed=false;
    if(ImGui::Button("Restore ALL showcase defaults")){ResetShowcase();changed=true;}
    ImGui::SameLine();ImGui::TextDisabled("Inspection overrides; High's production defaults are preserved.");
    if(ImGui::CollapsingHeader("Scene visibility",ImGuiTreeNodeFlags_DefaultOpen)) {
        changed|=ImGui::Checkbox("Own ship + attachments",&s.ownShip);ImGui::SameLine();changed|=ImGui::Checkbox("Other ships",&s.otherShips);
        changed|=ImGui::Checkbox("Captain / boarding crew",&s.actors);ImGui::SameLine();changed|=ImGui::Checkbox("Foliage objects",&s.foliage);
        changed|=ImGui::Checkbox("Authored buildings",&s.authoredBuildings);ImGui::SameLine();changed|=ImGui::Checkbox("Authored glass",&s.glass);
        changed|=ImGui::Checkbox("Static world source lists",&s.staticScene);ImGui::SameLine();changed|=ImGui::Checkbox("Dynamic opaque source list",&s.dynamicScene);
        changed|=ImGui::Checkbox("Particle meshes",&s.particles);ImGui::SameLine();changed|=ImGui::Checkbox("First-person equipment",&s.viewmodel);
        changed|=ImGui::Checkbox("Game HUD",&s.hud);
        ImGui::TextWrapped("Visibility affects drawing only. Physics, collision, ship motion and combat continue. Source groups describe the renderer's lists, not semantic scene recognition.");
    }
    if(ImGui::CollapsingHeader("Geometry / shader demonstrations",ImGuiTreeNodeFlags_DefaultOpen)) {
        changed|=ImGui::Checkbox("Solid-mesh wireframe",&s.wireframe);ImGui::SameLine();changed|=ImGui::Checkbox("Water wireframe",&s.waterWireframe);
        changed|=ImGui::Checkbox("Back-face culling",&s.cullBackFaces);
        static const char* views[]={"Production shading","Flat render-group colors","Primitive IDs (per draw)","Screen-space checker"};
        changed|=ImGui::Combo("Solid pixel shader",&s.meshView,views,4);
        ImGui::TextWrapped("The flat / ID / checker pixel shaders replace material shading. VS geometry and depth remain active. Diagnostic views may bypass packet batching and are not production-performance measurements.");
    }
    if(ImGui::CollapsingHeader("Ocean pipeline: VS / HS / DS / PS",ImGuiTreeNodeFlags_DefaultOpen)) {
        changed|=ImGui::Checkbox("Draw ocean",&s.water);
        static const char* tess[]={"Adaptive HS + DS (production)","Fixed-factor HS + DS","HS + DS bypass: triangle-list VS"};
        changed|=ImGui::Combo("Tessellation stages",&s.tessellation,tess,3);
        if(s.tessellation==1)changed|=ImGui::SliderFloat("Fixed tessellation factor",&s.tessFactor,1,32,"%.1f");
        changed|=ImGui::SliderFloat("Geometry displacement",&s.displacement,0,2,"%.2fx");
        changed|=ImGui::Checkbox("Water pixel shading",&s.waterShading);
        changed|=ImGui::Checkbox("Reflection pass",&s.reflections);ImGui::SameLine();changed|=ImGui::Checkbox("Update wake maps",&s.wakeMaps);
        changed|=ImGui::Checkbox("Shoreline draw",&s.shoreline);
        ImGui::TextWrapped("HS and DS are bypassed together using a valid triangle pipeline. Displacement changes geometry while wave shading and simulation remain active. Disabling wake updates freezes existing history. PS-off uses a solid-color diagnostic shader rather than an invalid missing PS.");
    }
    if(ImGui::CollapsingHeader("Lighting / atmosphere")) {
        changed|=ImGui::Checkbox("Shadow pass",&s.shadows);
        changed|=ImGui::Checkbox("Baked town lighting",&s.bakedLighting);
        changed|=ImGui::Checkbox("Solid direct sunlight",&s.directLight);ImGui::SameLine();changed|=ImGui::Checkbox("Solid ambient term",&s.ambientLight);
        changed|=ImGui::Checkbox("Realtime local lights",&s.localLights);ImGui::SameLine();changed|=ImGui::Checkbox("Depth fog",&s.fog);
        changed|=ImGui::Checkbox("Atmosphere / cloud composition",&s.atmosphere);ImGui::SameLine();changed|=ImGui::Checkbox("Cloud volume",&s.clouds);
        changed|=ImGui::Checkbox("Wind strokes",&s.wind);ImGui::SameLine();changed|=ImGui::Checkbox("Volumetric fire",&s.fire);
        ImGui::TextWrapped("Individual solid-light overrides bypass the combined town lightmap. Ocean and sky retain their own sun and environment terms.");
    }
    if(ImGui::CollapsingHeader("Fullscreen views / presentation")) {
        static const char* views[]={"Final color","Normal / mask RGB","Linearized depth","Raw hardware depth","Luminance false color","CSM split-depth bands (reference)"};
        changed|=ImGui::Combo("Fullscreen output",&s.screenView,views,6);
        changed|=ImGui::SliderFloat("Exposure",&s.exposure,-5,5,"%.2f EV");
        changed|=ImGui::SliderFloat("Gamma",&s.gamma,.25f,3,"%.2f");
        changed|=ImGui::SliderFloat("Saturation",&s.saturation,0,2,"%.2f");
        ImGui::TextWrapped("Color adjustments operate on a copy of the actual final color. Depth bands use current CSM split distances; they do not prove caster coverage or sampled shadow visibility.");
    }
    if(ImGui::CollapsingHeader("Temporary A / B settings")) {
        for(int i=0;i<2;++i) {
            ImGui::PushID(i);ImGui::TextUnformatted(i==0?"Preset A":"Preset B");ImGui::SameLine();
            if(ImGui::Button("Store")){showcasePresets[i]=s;showcasePresetValid[i]=true;}
            ImGui::SameLine();ImGui::BeginDisabled(!showcasePresetValid[i]);
            if(ImGui::Button("Apply")){s=showcasePresets[i];changed=true;}
            ImGui::EndDisabled();ImGui::PopID();
        }
        ImGui::TextWrapped("A/B stores these rendering overrides only. Use a camera bookmark and freeze daylight for comparable views. Weather, actors and simulation may still change; no speedup is asserted.");
    }
    ImGui::Text("Instrumented mesh draws %llu | filtered %llu | source indices %llu",
        static_cast<unsigned long long>(submittedObjects),static_cast<unsigned long long>(filteredObjects),static_cast<unsigned long long>(submittedIndices));
    if(changed){workbench.history={};showcaseChanged=true;}
}
}
