#pragma once

#include "rendering/scene/pirate_render_sampling.h"
#include "rendering/scene/pirate_render_world_sea_mesh_source.h"
#include "rendering/town/pirate_town_water_quality.h"

namespace PirateGraphicsDX11
{
inline bool OceanLodControls()
{
    auto& settings = RenderSampling::settings;
    const int quality = TownWaterQuality::ActiveQuality();
    const int authoredCap = quality == kOceanQualityHigh ? 4 : quality == kOceanQualityMedium ? 3 : 2;
    bool changed = false;
    ImGui::SeparatorText("Ocean LOD / distance");
    changed |= ImGui::Checkbox("Camera distance / height sea LOD", &g_game.debugGiantHighCameraWaterLod);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip(
        "Use the camera's full 3D distance to the water. Ship-edge and giant-focus subdivisions fade away "
        "when viewed from far away or high above; fine optical waves and distant reflection traces also reduce. "
        "Near detail returns automatically. Does not change physical wave height or buoyancy.");
    ImGui::TextDisabled("Ship detail: 60-220 m | giant focus: 120-300 m | reflection: 180-440 m");
    bool automatic = settings.oceanTessellationCap == 0;
    if (ImGui::Checkbox("Automatic ordinary sea tessellation cap", &automatic))
    {
        settings.oceanTessellationCap = automatic ? 0 : authoredCap;
        changed = true;
    }
    if (!automatic)
        changed |= ImGui::SliderInt("Ordinary sea tessellation cap", &settings.oceanTessellationCap, 1, 16, "%d",
                                    ImGuiSliderFlags_AlwaysClamp);
    changed |= ImGui::SliderFloat("Ordinary sea LOD distance", &settings.oceanLodDistanceScale, .5f, 2.0f, "%.2fx",
                                  ImGuiSliderFlags_AlwaysClamp);
    const auto lod = RenderSampling::WaterLodConstants();
    ImGui::Text("Ordinary cap: %d | automatic cap %d | default distance %.2fx", automatic ? authoredCap : int(lod.x),
                authoredCap, RenderSampling::kDefaultOceanLodDistanceScale);
    ImGui::Text("Edge target 0.72 -> 6.20 m over %.0f -> %.0f m", 28.0f * lod.y, 310.0f * lod.y);
    ImGui::Text("World detail fade %.0f -> %.0f m; projected fade %.0f -> %.0f m", 220.0f * lod.y, 520.0f * lod.y,
                310.0f * lod.y, 680.0f * lod.y);
    ImGui::SeparatorText("Wave geometry / pixel normals");
    auto& relief=WaterGeometryDetail::settings;
    changed|=ImGui::Checkbox("Resolve near waves in geometry",&relief.geometry);
    changed|=ImGui::Checkbox("Per-pixel wave-field lighting normals",&relief.pixelNormals);
    changed|=ImGui::Checkbox("Reuse optical wave bands (default)",&relief.opticalBandReuse);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Evaluate the full, long and middle optical bands in one traversal "
        "(identical octave prefix sums). Default since 2026-11-19 (about -0.6 ms sailing). Uncheck for the original separate evaluations.");
    changed|=ImGui::Checkbox("Full camera water budget (trial)",&relief.cameraBudget);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Apply the existing distance/height policy to ordinary sea, ship-edge "
        "detail and pixel wave-field normals. Keeps per-pixel normals and physical wave heights. Uncheck for the prior budget.");
    changed|=ImGui::SliderInt("Near-wave tessellation cap",&relief.cap,1,8,"%d",ImGuiSliderFlags_AlwaysClamp);
    static constexpr const char* reliefRanges[]={"24 m","36 m","48 m","64 m"};
    if(ImGui::BeginCombo("Near-wave detail radius",reliefRanges[std::clamp(relief.range,0,3)])){
        for(int i=0;i<4;++i)if(ImGui::Selectable(reliefRanges[i],relief.range==i)){relief.range=i;changed=true;}
        ImGui::EndCombo();
    }
    ImGui::TextWrapped("Near geometry resolves the same four wave bands used by vertex displacement. "
        "Pixel normals sample the continuous wave field, never a triangle-wide face normal. "
        "Local subdivision adds GPU geometry work; radius/cap bound that cost. Physical waves and buoyancy are unchanged.");
    if(ImGui::Button("Original geometry / normal comparison")){relief=WaterGeometryDetail::Legacy();changed=true;}
    ImGui::SameLine();
    if(ImGui::Button("Restore wave geometry defaults")){WaterGeometryDetail::Reset();NearWaterOpt::Reset();changed=true;}
    ImGui::SeparatorText("Near-water performance (2026-11-19)");
    changed|=ImGui::SliderFloat("Local tessellation screen floor",&NearWaterOpt::screenEdgePx,0.0f,6.0f,
        NearWaterOpt::screenEdgePx<=0.0f?"Off (original)":"%.1f px",ImGuiSliderFlags_AlwaysClamp);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Stops near-wave, wake and ship-edge subdivision once a triangle edge is "
        "already this many screen pixels long. Ordinary sea LOD, wave heights and buoyancy are unchanged. "
        "0 restores the original subdivision.");
    ImGui::SameLine();
    if(ImGui::SmallButton("Original##nwfloor")){NearWaterOpt::screenEdgePx=0.0f;changed=true;}
    changed|=ImGui::Checkbox("Exact vertex early-outs (default)",&NearWaterOpt::exactVertexGuards);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Skip ship-wake displacement, hull-contact lift and storm swell per vertex "
        "only where they are provably exactly zero (about -1.5 ms sailing). Uncheck for the original evaluation.");
    changed|=ImGui::Checkbox("Wake subdivision only over wake (default)",&NearWaterOpt::wakeCoverageOnly);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Wake tessellation currently covers every edge 80-180 m around the camera. "
        "This keeps it inside the near wake map and non-empty far-wake pages (24 m soft edge). Open water outside the wake "
        "falls back to the ordinary sea LOD plus near-wave detail. Default since 2026-11-19; off = original.");
    changed|=ImGui::Checkbox("Compact ship-edge subdivision (default)",&NearWaterOpt::compactShipEdge);
    if(ImGui::Button("Apply near-water candidate set (= defaults)")){
        NearWaterOpt::screenEdgePx=2.0f;NearWaterOpt::wakeCoverageOnly=true;NearWaterOpt::compactShipEdge=true;changed=true;}
    if(ImGui::IsItemHovered())ImGui::SetTooltip("2 px floor + wake subdivision only over wake + compact ship edge. "
        "Measured about -4 ms of sea GPU time while sailing; may reduce mid-distance geometric detail.");
    ImGui::SameLine();
    if(ImGui::Button("Near-water defaults")){NearWaterOpt::Reset();WaterGeometryDetail::settings.opticalBandReuse=true;
        g_game.debugWaterEmptyWakePageCullingEnabled=true;changed=true;}
    ImGui::SameLine();
    if(ImGui::Button("Original near-water cost")){NearWaterOpt::screenEdgePx=0.0f;NearWaterOpt::wakeCoverageOnly=false;NearWaterOpt::exactVertexGuards=false;
        NearWaterOpt::compactShipEdge=false;WaterGeometryDetail::settings.opticalBandReuse=false;
        g_game.debugWaterEmptyWakePageCullingEnabled=false;changed=true;}
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Exact pre-2026-11-19 sea: no screen floor, no band reuse, no empty-page culling.");
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Ship-edge 0.24 m subdivision fades over 8-28 m from the hull instead of 20-70 m. "
        "Default since 2026-11-19; off = original.");
    ImGui::SeparatorText("Local sea tessellation");
    const auto cap = [&](const char* label, int& value, int automaticCap)
    {
        const bool edited = ImGui::SliderInt(label, &value, 0, 16, value == 0 ? "Auto" : "%d",
                                             ImGuiSliderFlags_AlwaysClamp);
        ImGui::SameLine();
        if (value > 0 || automaticCap > 0) ImGui::TextDisabled("Cap %d", value > 0 ? value : automaticCap);
        else ImGui::TextDisabled("Off at this quality");
        return edited;
    };
    changed |= cap("Wake tessellation cap", settings.wakeTessellationCap,
                   quality == kOceanQualityHigh ? 10 : quality == kOceanQualityMedium ? 8 : 5);
    changed |= cap("Giant focus tessellation cap", settings.giantTessellationCap,
                   quality == kOceanQualityHigh ? 8 : quality == kOceanQualityMedium ? 6 : 4);
    changed |= cap("Ship edge tessellation cap", settings.shipEdgeTessellationCap,
                   quality == kOceanQualityHigh ? 16 : 0);
    ImGui::TextWrapped(
        "The ordinary cap is not the final cap for every patch. Wake, giant-focus and ship-edge "
        "detail use their own ranges, attenuated by camera distance and height when camera LOD is enabled. "
        "Auto follows ocean quality; 1 adds no local subdivisions. Larger LOD distances "
        "keep ordinary geometry detail farther away. Fixed-tessellation Showcase mode has its own control.");
    if (ImGui::TreeNode("Sea coverage reference"))
    {
        constexpr int cells = PirateRender::kFormalWorldSeaMeshCells;
        ImGui::Text("Formal sea: %.0f m radius | %d x %d cells | %d vertices",
                    PirateRender::kFormalWorldSeaMeshHalfSize, cells, cells, (cells + 1) * (cells + 1));
        ImGui::Text("Horizon extension: requested %.0f m / allocated %.0f m", g_renderer.worldSeaHorizonRequestedRadius,
                    g_renderer.worldSeaHorizonRadius);
        ImGui::TextWrapped("Coverage is read-only here. A zero requested extension means the base sea is sufficient. "
                           "The allocated horizon buffer can remain larger than the current request.");
        ImGui::TreePop();
    }
    if (ImGui::Button("Restore ocean steps / LOD"))
    {
        RenderSampling::ResetOcean();
        g_game.debugGiantHighCameraWaterLod = true;
        changed = true;
    }
    return changed;
}

inline bool CloudLodDistanceControls()
{
    auto& settings = RenderSampling::settings;
    bool changed = false;
    ImGui::SeparatorText("Three-tier volume cloud LOD / distance");
    const bool metric=g_game.debugCloudMetricAltitude;
    const auto rangeSlider=[&](const char* label,float& setting,float lo,float hi,float metresPerSetting)
    {
        const float factor=metric ? metresPerSetting*.001f : 1.0f;
        float displayed=setting*factor;
        if(!ImGui::SliderFloat(label,&displayed,lo*factor,hi*factor,metric?"%.1f km":"%.0f units",ImGuiSliderFlags_AlwaysClamp))
            return false;
        setting=std::clamp(displayed/factor,lo,hi);
        return true;
    };
    const float volumeRange=PirateCloudAltitude::VolumeRangeMetresPerSetting;
    const float iceRange=PirateCloudAltitude::IceRangeMetresPerSetting;
    const auto clampDistanceControls = [&]()
    {
        const auto distance = RenderSampling::CloudLodDistanceConstants();
        const auto lod = RenderSampling::CloudDistanceLodConstants();
        settings.cloudFadeStart = distance.y;
        settings.cloudMiddleFarSplit = distance.z;
        settings.cloudNearMiddleSplit = lod.x;
        settings.cloudLodTransitionWidth = lod.y;
    };
    if (rangeSlider("Volume cloud maximum distance",settings.cloudMaxDistance,800,3000,volumeRange))
    {
        clampDistanceControls();
        changed = true;
    }
    changed |= rangeSlider("Volume cloud fade start",settings.cloudFadeStart,0,settings.cloudMaxDistance-100,volumeRange);
    if (ImGui::SliderFloat("Middle / far LOD distance", &settings.cloudMiddleFarSplit, 200, settings.cloudMaxDistance,
                           "%.0f units", ImGuiSliderFlags_AlwaysClamp))
    {
        clampDistanceControls();
        changed = true;
    }
    if (ImGui::SliderFloat("Near / middle LOD distance", &settings.cloudNearMiddleSplit, 100,
                           settings.cloudMiddleFarSplit - 100, "%.0f units", ImGuiSliderFlags_AlwaysClamp))
    {
        clampDistanceControls();
        changed = true;
    }
    const float maximumTransition =
        std::min({200.0f, settings.cloudNearMiddleSplit, settings.cloudMiddleFarSplit - settings.cloudNearMiddleSplit});
    changed |= ImGui::SliderFloat("Detail LOD transition width", &settings.cloudLodTransitionWidth, 20,
                                  maximumTransition, "%.0f units", ImGuiSliderFlags_AlwaysClamp);
    changed |= ImGui::SliderFloat("Cloud noise LOD bias", &settings.cloudNoiseLodBias, -1, 2, "%+.2f",
                                  ImGuiSliderFlags_AlwaysClamp);
    const auto cloud = RenderSampling::CloudLodDistanceConstants();
    const auto tiers = RenderSampling::CloudDistanceLodConstants();
    const float limit=metric?cloud.x*volumeRange*PirateCloudAltitude::WorldUnitsPerMetre:cloud.x;
    ImGui::Text("Near: 0-%.0f | Middle: %.0f-%.0f | Far: %.0f-%.0f world units",tiers.x,tiers.x,cloud.z,cloud.z,limit);
    ImGui::Text("Detail transition width %.0f world units | global LOD bias %+.2f",tiers.y,cloud.w);
    ImGui::TextWrapped(
        "All volume layers use camera-distance LOD: detailed nearby, moderate in the middle, coarse far away. "
        "Far clouds use fewer view/light samples and skip fine noise. Detail blends around both boundaries. "
        "Maximum distance and fade cover low and middle volumes along the camera ray; opaque surfaces can "
        "stop it sooner.");
    ImGui::TextWrapped("Noise LOD varies per sample. Positive bias selects coarser mips; negative bias keeps finer "
                       "detail and can shimmer. This bias covers low/middle noise and layered cirrus; fixed weather "
                       "layout and legacy analytic cirrus keep their own rules.");
    if (rangeSlider("High cirrus maximum distance",settings.cirrusMaxDistance,1000,5000,iceRange))
    {
        settings.cirrusFadeStart = std::min(settings.cirrusFadeStart, settings.cirrusMaxDistance - 100.0f);
        changed = true;
    }
    changed |= rangeSlider("High cirrus fade start",settings.cirrusFadeStart,0,settings.cirrusMaxDistance-100,iceRange);
    ImGui::TextWrapped("High cirrus is a separate analytic layer. These distances limit its ray-to-shell intersection, "
                       "including both layers when layered cirrus is enabled.");
    if (ImGui::TreeNode("Other cloud distance references"))
    {
        ImGui::TextUnformatted("Volume sunlight path: up to 1200 units, clipped by cloud-layer bounds.");
        ImGui::TextUnformatted("Legacy distant-weather admission: 1100 -> 1400; detail transition: 1100 -> 1700.");
        ImGui::TextWrapped("Continuous distant clouds bypasses those legacy density transitions; a separate relief "
                           "response still follows distance. These are separate from distance LOD. Layer "
                           "heights and thickness remain in Clouds / wind.");
        ImGui::TreePop();
    }
    if (ImGui::Button("Restore cloud steps / LOD / distances"))
    {
        RenderSampling::ResetClouds();
        changed = true;
    }
    return changed;
}

inline void SamplingControls()
{
    auto& settings = RenderSampling::settings;
    const bool busy = PerformanceLog::Busy() || CloudComparison::running || PerformanceAbba::running;
    bool changed = false;
    bool atmosphereChanged = false;
    ImGui::TextWrapped("Temporary sampling, LOD and distance controls. Lower detail or shorter distances can change "
                       "the image; higher detail uses more GPU work. Cloud sampling defaults prioritize frame rate.");
    ImGui::BeginDisabled(busy);

    ImGui::SeparatorText("Ocean quality");
    ImGui::Checkbox("Adaptive voyage resolution (60 FPS)", &RenderSampling::adaptiveVoyageResolution);
    ImGui::Checkbox("Flying colossus: 1/3 cloud resolution", &RenderSampling::ravagerFlightThirdCloud);
    {
        const char* thirdCloudModes[] = {"Original 1/3 upscale", "Interleaved 1/3 rebuild",
                                         "Half below 900p", "Interleave + half below 900p"};
        ImGui::Combo("Coarse cloud handling", &RenderSampling::thirdCloudMode, thirdCloudModes, IM_ARRAYSIZE(thirdCloudModes));
        if (ImGui::Checkbox("Keep cloud history while moving", &RenderSampling::cloudHistoryWhileMoving))
        {
            CloudVolume::valid = false; g_renderer.cloudHistoryValid = false; g_renderer.cloudTemporalFrameIndex = 0;
        }
        ImGui::TextDisabled("Clouds 1/%u, %u x %u%s", CloudVolume::divisor, CloudVolume::width, CloudVolume::height,
            CloudVolume::interleaveActive ? ", interleaved rebuild active" : "");
    }
    ImGui::TextDisabled("3D scene %u x %u",SceneRenderWidth(),SceneRenderHeight());
    const char* qualityNames[] = {"High", "Medium", "Low"};
    changed |= ImGui::Combo("Ocean quality", &g_game.debugOceanQuality, qualityNames, IM_ARRAYSIZE(qualityNames));
    ImGui::TextDisabled("Manual steps and tessellation overrides take precedence over the quality tier.");

    ImGui::SeparatorText("Ocean reflection steps");
    bool automaticOcean = settings.oceanReflectionSteps == 0;
    if (ImGui::Checkbox("Automatic ocean steps", &automaticOcean))
    {
        settings.oceanReflectionSteps = automaticOcean ? 0 : RenderSampling::kDefaultOceanReflectionSteps;
        changed = true;
    }
    if (!automaticOcean)
        changed |= ImGui::SliderInt("Reflection search steps", &settings.oceanReflectionSteps, 4, 64, "%d",
                                    ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextWrapped("Controls screen-space reflection searches. The original trace has up to 12 useful samples. A "
                       "manual budget changes sampling density over that same search range. Waves and surface "
                       "tessellation keep their settings. Hits and quality fades can end a search early.");
    changed |= OceanLodControls();

    ImGui::SeparatorText("Volumetric cloud steps");
    ImGui::TextWrapped("Default view density %d%% and light density %d%%. Each distance tier uses its full sampling budget at 100%%.",
                       RenderSampling::kDefaultCloudViewPercent, RenderSampling::kDefaultCloudLightPercent);
    atmosphereChanged |= ImGui::SliderInt("View step density", &settings.cloudViewPercent, 50, 200, "%d%%",
                                          ImGuiSliderFlags_AlwaysClamp);
    atmosphereChanged |= ImGui::SliderInt("Light sampling density", &settings.cloudLightPercent, 50, 200, "%d%%",
                                          ImGuiSliderFlags_AlwaysClamp);
    const int quality = std::clamp(g_game.debugCloudQuality, 0, 2);
    // Rows are Low / Medium / High; columns are camera-distance near / middle / far.
    constexpr int detailedViewCaps[3][3] = {{24, 16, 12}, {40, 24, 16}, {64, 32, 24}};
    constexpr int basicViewCaps[3][3] = {{20, 12, 8}, {32, 16, 12}, {48, 24, 16}};
    constexpr int regularLight[3][3] = {{3, 2, 2}, {4, 3, 2}, {6, 4, 3}};
    constexpr int stormLight[3][3] = {{5, 3, 2}, {7, 4, 2}, {10, 6, 3}};
    const bool stormStructure = g_game.debugCloudStormRework &&
                                ((std::clamp(g_game.debugCloudDevelopment, 0, 3) & 1) != 0) &&
                                (g_game.debugCloudMorphologyView == 0 || g_game.debugCloudMorphologyView == 3);
    const int* viewCaps = g_game.debugCloudLobeDetail ? detailedViewCaps[quality] : basicViewCaps[quality];
    const int* lightCounts = stormStructure ? stormLight[quality] : regularLight[quality];
    if (ImGui::BeginTable("CloudDistanceTierBudgets", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Distance LOD");
        ImGui::TableSetupColumn("Unified cloud view cap");
        ImGui::TableSetupColumn("Unified cloud light");
        ImGui::TableHeadersRow();
        const char* names[] = {"Near: fine", "Middle: moderate", "Far: coarse"};
        for (int tier = 0; tier < 3; ++tier)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(names[tier]);
            ImGui::TableNextColumn();
            ImGui::Text("%d", RenderSampling::ScaledBudget(viewCaps[tier], settings.cloudViewPercent, 1, 192));
            ImGui::TableNextColumn();
            ImGui::Text("%d", RenderSampling::ScaledBudget(lightCounts[tier], settings.cloudLightPercent, 2, 32));
        }
        ImGui::EndTable();
    }
    ImGui::TextWrapped(
        "View steps follow the unified low/middle volume's visible distance. Multipliers cover the whole volume "
        "clouds while preserving the full ray length. High cirrus uses layered sampling rather than ray marching. The "
        "view caps are per distance tier; light counts are per occupied view point. They are budgets, "
        "not measured work; empty or opaque rays can finish early.");
    if (ImGui::Button("Restore default cloud steps"))
    {
        RenderSampling::ResetCloudSteps();
        atmosphereChanged = true;
    }
    atmosphereChanged |= CloudLodDistanceControls();

    ImGui::SeparatorText("Fog light-scattering steps");
    bool automaticFog = settings.fogScatterSteps == 0;
    if (ImGui::Checkbox("Automatic fog scattering steps", &automaticFog))
    {
        settings.fogScatterSteps = automaticFog ? 0 : 16;
        atmosphereChanged = true;
    }
    if (!automaticFog)
        atmosphereChanged |= ImGui::SliderInt("Fog scattering steps", &settings.fogScatterSteps, 4, 64, "%d",
                                              ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextWrapped("Automatic follows fog quality, density and the town profile (7-16 steps). Manual steps "
                       "redistribute samples across the same fog distance; they do not enable disabled fog. Cloud "
                       "light sampling above is separate from fog scattering.");

    if (ImGui::Button("Restore all default steps / LOD / distances"))
    {
        RenderSampling::Reset();
        g_game.debugGiantHighCameraWaterLod = true;
        changed = atmosphereChanged = true;
    }
    ImGui::EndDisabled();
    if (atmosphereChanged)
    {
        CloudVolume::valid = false;
        g_renderer.cloudHistoryValid = false;
        g_renderer.cloudTemporalFrameIndex = 0;
    }
    if (changed || atmosphereChanged)
        PirateGraphics::workbench.history = {};
    ImGui::TextUnformatted(RenderSampling::IsDefault() && g_game.debugGiantHighCameraWaterLod ? "Default sampling, LOD and distances are active."
                                                       : "Custom sampling, LOD or distance overrides are active.");
    ImGui::TextWrapped("Use PRESETS / A-B to store or compare settings. Editing is disabled while "
                       "recording or comparing.");
}
} // namespace PirateGraphicsDX11
