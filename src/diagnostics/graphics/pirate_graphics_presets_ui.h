#pragma once

#include "pirate_imgui_workbench.h"
#include "pirate_graphics_presets.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace PirateGraphics
{
namespace ParameterPresetsUi
{
inline std::array<char, 65> name{};
inline std::vector<PirateGraphicsPresets::Storage::Entry> entries;
inline bool listRead = false;
inline int selectedEntry = -1;
inline int comparisonBaseline = 0;
inline std::string selectedGroup;
inline std::string directoryText;
inline ImGuiTextFilter filter;
inline std::string message;
inline bool messageSucceeded = false;

inline void Feedback(bool succeeded, const std::string& text)
{
    messageSucceeded = succeeded;
    message = text;
}

inline bool SameValues(const PirateGraphicsPresets::Snapshot& a, const PirateGraphicsPresets::Snapshot& b)
{
    if(!WaterGeometryDetail::Same(a.geometry,b.geometry))return false;
    if(!OceanWaveMotion::Same(a.motion,b.motion))return false;
    if(!OceanCrestTranslucency::Same(a.translucency,b.translucency))return false;
    if (a.empty() || a.size() != b.size() || a.brushType!=b.brushType || !PirateGraphicsPresets::SameBrush(a,b)||
        !PirateGraphicsPresets::SameFlare(a.flare,b.flare))
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (!PirateGraphicsPresets::Equivalent(a[i], b[i]))
            return false;
    return true;
}

inline bool RefreshList(const std::string& preferredFile, std::string& error)
{
    directoryText = PirateGraphicsPresets::Storage::DirectoryText();
    std::string retainedFile = preferredFile;
    if (retainedFile.empty() && selectedEntry >= 0 && selectedEntry < static_cast<int>(entries.size()))
        retainedFile = entries[static_cast<std::size_t>(selectedEntry)].fileName;
    std::vector<PirateGraphicsPresets::Storage::Entry> next;
    listRead = true;
    selectedEntry = -1;
    if (!PirateGraphicsPresets::Storage::List(next, error))
    {
        entries.clear();
        return false;
    }
    entries = std::move(next);
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        RequestPresetNameGlyphs(entries[i].name);
        if (entries[i].fileName == retainedFile)
            selectedEntry = static_cast<int>(i);
    }
    return true;
}

inline void SaveCurrent(bool overwrite)
{
    namespace Presets = PirateGraphicsPresets;
    const auto current = Presets::Capture();
    std::string error;
    if (!Presets::Validate(current, error))
    {
        Feedback(false, "Current parameters cannot be saved: " + error);
        return;
    }
    if (overwrite && (selectedEntry < 0 || selectedEntry >= static_cast<int>(entries.size()) ||
                      !entries[static_cast<std::size_t>(selectedEntry)].valid ||
                      entries[static_cast<std::size_t>(selectedEntry)].name != name.data()))
    {
        Feedback(false, "Select a valid preset with the same name before overwriting it.");
        return;
    }
    const auto document = Presets::ToDocument(current, name.data());
    std::string fileName;
    if (!Presets::Storage::Save(document, overwrite, fileName, error))
    {
        Feedback(false, error);
        return;
    }
    const std::string success = overwrite ? "Replaced the selected preset: " : "Saved a new preset: ";
    if (!RefreshList(fileName, error))
        Feedback(false, success + document.name + ". The file was saved, but refreshing the list failed: " + error);
    else
        Feedback(true, success + document.name);
}

inline void DrawSlots(bool busy)
{
    namespace Presets = PirateGraphicsPresets;
    if (!ImGui::CollapsingHeader("Full parameter A / B", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    ImGui::TextWrapped("Store the complete registered visual settings in A and B, then apply either set. Slots last "
                       "for this session; named presets below keep settings after restart.");
    const auto current = Presets::Capture();
    const bool matchesA = SameValues(current, Presets::slots[0]);
    const bool matchesB = SameValues(current, Presets::slots[1]);
    ImGui::Text("Current settings: %s", matchesA && matchesB ? "match A and B"
                                        : matchesA           ? "match A"
                                        : matchesB           ? "match B"
                                                             : "differ from saved slots");
    ImGui::BeginDisabled(busy);
    for (std::size_t slot = 0; slot < 2; ++slot)
    {
        ImGui::PushID(static_cast<int>(slot));
        ImGui::Text("%c: %s", static_cast<int>('A' + slot), Presets::slots[slot].empty() ? "empty" : "stored");
        ImGui::SameLine();
        if (ImGui::Button(slot == 0 ? "Store current as A" : "Store current as B"))
        {
            std::string error;
            const bool saved = Presets::StoreSlot(slot, error);
            Feedback(saved,
                     saved ? std::string("Stored the complete parameter set in ") + char('A' + slot) + "." : error);
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(Presets::slots[slot].empty());
        if (ImGui::Button(slot == 0 ? "Apply A" : "Apply B"))
        {
            std::string error;
            const bool applied = Presets::ApplySlot(slot, error);
            Feedback(applied, applied ? std::string("Applied parameter set ") + char('A' + slot) + "." : error);
        }
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    if (!Presets::comparisonHeld && ImGui::Button("Hold current comparison view"))
    {
        std::string error;
        const bool held = Presets::BeginComparison(error);
        Feedback(held, held ? "Camera position / orientation and world / daylight are held for comparison." : error);
    }
    ImGui::EndDisabled();
    if (Presets::comparisonHeld)
    {
        ImGui::TextColored(ImVec4(.5f, 1.0f, .6f, 1.0f), "Comparison view is held.");
        if (ImGui::Button("End comparison hold"))
        {
            Presets::EndComparison();
            Feedback(true, "Released the comparison hold. Applied visual settings remain active.");
        }
    }
    ImGui::TextWrapped(
        "Optional hold locks camera position and orientation and freezes world / daylight. FOV stays "
        "a visual parameter you can compare. Available during normal gameplay, outside town visual labs. "
        "Ending the hold restores the original camera mode and position. This is a manual visual "
        "comparison, not an automatic performance measurement.");
}

inline void DrawStoredPresets(bool busy)
{
    namespace Presets = PirateGraphicsPresets;
    if (!ImGui::CollapsingHeader("Named presets on disk", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    if (!listRead && !busy)
    {
        std::string error;
        if (!RefreshList({}, error))
            Feedback(false, error);
    }
    ImGui::BeginDisabled(busy);
    if (ImGui::InputTextWithHint("Preset name", "e.g. Storm / soft clouds", name.data(), name.size()))
        RequestPresetNameGlyphs(name.data());
    ImGui::TextDisabled("Up to 64 UTF-8 bytes. Saving does not change defaults or apply a preset.");
    ImGui::BeginDisabled(name[0] == '\0');
    if (ImGui::Button("Save as new preset"))
        SaveCurrent(false);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Refresh preset list"))
    {
        std::string error;
        const bool refreshed = RefreshList({}, error);
        Feedback(refreshed, refreshed ? "Preset list refreshed." : error);
    }
    const float rowHeight = ImGui::GetTextLineHeightWithSpacing();
    if (ImGui::BeginListBox("Saved presets", ImVec2(-1, rowHeight * 5.5f)))
    {
        if (entries.empty())
            ImGui::TextDisabled(listRead ? "No saved presets." : "List will load after recording ends.");
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            const auto& entry = entries[i];
            ImGui::PushID(entry.fileName.c_str());
            // Keep user names literal, including any ImGui-style ## / ### characters.
            const auto rowPosition = ImGui::GetCursorScreenPos();
            const bool selected = ImGui::Selectable("##preset", selectedEntry == static_cast<int>(i), 0,
                                                    ImVec2(0, ImGui::GetTextLineHeight()));
            const auto nextPosition = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(rowPosition);
            if (!entry.valid)
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, .65f, .45f, 1.0f));
            const std::string label = entry.valid ? entry.name : "[invalid] " + entry.fileName;
            ImGui::TextUnformatted(label.c_str());
            if (!entry.valid)
                ImGui::PopStyleColor();
            ImGui::SetCursorScreenPos(nextPosition);
            if (selected)
            {
                selectedEntry = static_cast<int>(i);
                if (entry.valid)
                {
                    std::snprintf(name.data(), name.size(), "%s", entry.name.c_str());
                    RequestPresetNameGlyphs(entry.name);
                }
            }
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
    const bool validSelection = selectedEntry >= 0 && selectedEntry < static_cast<int>(entries.size()) &&
                                entries[static_cast<std::size_t>(selectedEntry)].valid;
    ImGui::BeginDisabled(!validSelection);
    if (ImGui::Button("Load selected preset"))
    {
        Presets::Storage::Document document;
        Presets::Snapshot candidate;
        std::string error;
        const auto& entry = entries[static_cast<std::size_t>(selectedEntry)];
        const bool loaded = Presets::Storage::Load(entry.fileName, document, error) &&
                            Presets::FromDocument(document, candidate, error) && Presets::Apply(candidate, error);
        Feedback(loaded, loaded ? "Loaded preset: " + document.name : error);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool sameName = validSelection && entries[static_cast<std::size_t>(selectedEntry)].name == name.data();
    ImGui::BeginDisabled(!sameName);
    if (ImGui::Button("Overwrite selected preset"))
        SaveCurrent(true);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Explicitly replaces only the selected valid preset. The name must match exactly.");
    if (selectedEntry >= 0 && selectedEntry < static_cast<int>(entries.size()) &&
        !entries[static_cast<std::size_t>(selectedEntry)].valid)
        ImGui::TextWrapped("Cannot load this file: %s", entries[static_cast<std::size_t>(selectedEntry)].error.c_str());
    ImGui::EndDisabled();
    if (!directoryText.empty())
        ImGui::TextWrapped("Files: %s", directoryText.c_str());
    ImGui::TextWrapped("Only Save writes a preset. Restart restores the game's defaults; load a named preset when "
                       "you want it. Preset files include the complete painted cloud layout and visual parameters. "
                       "Unsupported or invalid files leave current settings unchanged.");
}

inline std::string ValueText(const PirateGraphicsPresets::Field& field, double value)
{
    if (field.kind == PirateGraphicsPresets::Kind::Boolean)
        return value == 0.0 ? "Off" : "On";
    char text[64]{};
    if (field.key == "shipLamps.intensity")
        std::snprintf(text, sizeof(text), "%.2fx", value / ShipLanternTuning::kIntensityAtOneX);
    else
        std::snprintf(text, sizeof(text), field.kind == PirateGraphicsPresets::Kind::Integer ? "%.0f" : "%.7g", value);
    return text;
}

inline void DrawModified(bool busy)
{
    namespace Presets = PirateGraphicsPresets;
    if (!ImGui::CollapsingHeader("Changed parameters", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    {
        const auto currentTranslucency=OceanCrestTranslucency::Values(OceanCrestTranslucency::settings);
        auto baselineTranslucency=OceanCrestTranslucency::Values(OceanCrestTranslucency::Settings{});
        if(comparisonBaseline>0&&!Presets::slots[std::size_t(comparisonBaseline-1)].empty())
            baselineTranslucency=OceanCrestTranslucency::Values(Presets::slots[std::size_t(comparisonBaseline-1)].translucency);
        const auto defaultTranslucency=OceanCrestTranslucency::Values(OceanCrestTranslucency::Settings{});
        for(std::size_t i=0;i<currentTranslucency.size();++i)if(currentTranslucency[i]!=baselineTranslucency[i]){
            ImGui::PushID(int(i)+16200);
            ImGui::Text("Crest translucency / %s: %.2f -> %.2f",OceanCrestTranslucency::labels[i],baselineTranslucency[i],currentTranslucency[i]);
            ImGui::SameLine();ImGui::BeginDisabled(busy);
            if(ImGui::SmallButton("Default")){
                auto value=Presets::Capture();auto numbers=OceanCrestTranslucency::Values(value.translucency);numbers[i]=defaultTranslucency[i];
                value.translucency=OceanCrestTranslucency::FromValues(numbers);std::string error;
                const bool ok=Presets::Apply(value,error);Feedback(ok,ok?"Restored crest translucency parameter.":error);
            }
            ImGui::EndDisabled();ImGui::PopID();
        }
    }
    {
        const auto currentMotion=OceanWaveMotion::Values(OceanWaveMotion::settings);
        auto baselineMotion=OceanWaveMotion::Values(OceanWaveMotion::Settings{});
        if(comparisonBaseline>0&&!Presets::slots[std::size_t(comparisonBaseline-1)].empty())
            baselineMotion=OceanWaveMotion::Values(Presets::slots[std::size_t(comparisonBaseline-1)].motion);
        const auto defaultMotion=OceanWaveMotion::Values(OceanWaveMotion::Settings{});
        for(std::size_t i=0;i<currentMotion.size();++i)if(currentMotion[i]!=baselineMotion[i]){
            ImGui::PushID(int(i)+16100);
            ImGui::Text("Wave motion / %s: %.2f -> %.2f",OceanWaveMotion::labels[i],baselineMotion[i],currentMotion[i]);
            ImGui::SameLine();ImGui::BeginDisabled(busy);
            if(ImGui::SmallButton("Default")){
                auto value=Presets::Capture();auto numbers=OceanWaveMotion::Values(value.motion);numbers[i]=defaultMotion[i];
                value.motion=OceanWaveMotion::FromValues(numbers);std::string error;
                const bool ok=Presets::Apply(value,error);Feedback(ok,ok?"Restored wave motion parameter.":error);
            }
            ImGui::EndDisabled();ImGui::PopID();
        }
    }
    {
        const auto currentGeometry=WaterGeometryDetail::Values(WaterGeometryDetail::settings);
        auto baselineGeometry=WaterGeometryDetail::Values(WaterGeometryDetail::Settings{});
        if(comparisonBaseline>0&&!Presets::slots[std::size_t(comparisonBaseline-1)].empty())
            baselineGeometry=WaterGeometryDetail::Values(Presets::slots[std::size_t(comparisonBaseline-1)].geometry);
        const auto defaultGeometry=WaterGeometryDetail::Values(WaterGeometryDetail::Settings{});
        for(std::size_t i=0;i<currentGeometry.size();++i)if(currentGeometry[i]!=baselineGeometry[i]){
            ImGui::PushID(int(i)+16000);
            ImGui::Text("Water geometry / %s: %.0f -> %.0f",WaterGeometryDetail::labels[i],baselineGeometry[i],currentGeometry[i]);
            ImGui::SameLine();ImGui::BeginDisabled(busy);
            if(ImGui::SmallButton("Default")){
                auto value=Presets::Capture();auto numbers=WaterGeometryDetail::Values(value.geometry);numbers[i]=defaultGeometry[i];
                value.geometry=WaterGeometryDetail::FromValues(numbers);std::string error;
                const bool ok=Presets::Apply(value,error);Feedback(ok,ok?"Restored near-wave parameter.":error);
            }
            ImGui::EndDisabled();ImGui::PopID();
        }
    }

    static const auto fields=[] {
        auto result=Presets::Fields();
        result.insert(result.end(),Presets::FlareFields().begin(),Presets::FlareFields().end());
        return result;
    }();
    const auto currentSnapshot = Presets::Capture();
    const auto defaultsSnapshot = Presets::Defaults();
    const auto displayValues=[](const Presets::Snapshot& snapshot) {
        std::vector<double> result(snapshot.begin(),snapshot.end());
        const auto flare=Presets::FlareValues(snapshot.flare);
        result.insert(result.end(),flare.begin(),flare.end());return result;
    };
    const auto current = displayValues(currentSnapshot);
    const auto defaults = displayValues(defaultsSnapshot);
    if (comparisonBaseline > 0 && Presets::slots[static_cast<std::size_t>(comparisonBaseline - 1)].empty())
        comparisonBaseline = 0;
    static constexpr const char* baselineNames[] = {"Defaults", "Stored A", "Stored B"};
    if (ImGui::BeginCombo("Compare current against", baselineNames[comparisonBaseline]))
    {
        for (int baseline = 0; baseline < 3; ++baseline)
        {
            const bool unavailable = baseline > 0 && Presets::slots[static_cast<std::size_t>(baseline - 1)].empty();
            ImGui::BeginDisabled(unavailable);
            if (ImGui::Selectable(baselineNames[baseline], comparisonBaseline == baseline))
                comparisonBaseline = baseline;
            ImGui::EndDisabled();
        }
        ImGui::EndCombo();
    }
    const auto& baselineSnapshot =
        comparisonBaseline == 0 ? defaultsSnapshot : Presets::slots[static_cast<std::size_t>(comparisonBaseline - 1)];
    const auto baseline=displayValues(baselineSnapshot);
    const bool layoutChanged=!Presets::SameBrush(currentSnapshot,baselineSnapshot);
    const bool layoutNonDefault=!Presets::SameBrush(currentSnapshot,defaultsSnapshot);
    ImGui::Text("Cloud layout: %s",layoutChanged?"differs from comparison":"matches comparison");
    ImGui::BeginDisabled(busy||!layoutChanged);
    if (ImGui::Button("Restore comparison cloud layout"))
    {
        auto values=currentSnapshot;values.brush=baselineSnapshot.brush;
        std::string error;const bool restored=Presets::Apply(values,error);
        Feedback(restored,restored?"Restored cloud layout.":error);
    }
    ImGui::EndDisabled();
    static const auto groups = []()
    {
        std::vector<std::string> result;
        for (const auto& field : Presets::Fields())
            if (std::find(result.begin(), result.end(), field.group) == result.end())
                result.push_back(field.group);
        result.push_back("Lens flare");
        return result;
    }();
    if (ImGui::BeginCombo("Group", selectedGroup.empty() ? "All groups" : selectedGroup.c_str()))
    {
        if (ImGui::Selectable("All groups", selectedGroup.empty()))
            selectedGroup.clear();
        for (const auto& group : groups)
            if (ImGui::Selectable(group.c_str(), selectedGroup == group))
                selectedGroup = group;
        ImGui::EndCombo();
    }
    filter.Draw("Search label / key", -1);
    std::vector<std::size_t> visible;
    std::size_t changedCount = 0, nonDefaultCount = 0;
    for (std::size_t i = 0; i < fields.size(); ++i)
    {
        nonDefaultCount += !Presets::Equivalent(current[i], defaults[i]);
        if (Presets::Equivalent(current[i], baseline[i]))
            continue;
        ++changedCount;
        const auto& field = fields[i];
        if (!selectedGroup.empty() && field.group != selectedGroup)
            continue;
        const std::string searchText = field.group + " " + field.label + " " + field.key;
        if (filter.PassFilter(searchText.c_str()))
            visible.push_back(i);
    }
    ImGui::Text("%zu scalar parameters changed from %s | %zu shown | %zu differ from defaults", changedCount,
                baselineNames[comparisonBaseline], visible.size(), nonDefaultCount);
    ImGui::BeginDisabled(busy || (nonDefaultCount == 0 && !layoutNonDefault && WaterGeometryDetail::IsDefault() &&
        OceanWaveMotion::IsDefault() && OceanCrestTranslucency::IsDefault() && HullWaterLight::IsDefault()));
    if (ImGui::Button("Restore all visual defaults"))
    {
        std::string error;
        const bool restored = Presets::Apply(defaultsSnapshot, error);
        if (restored) HullWaterLight::Reset();
        Feedback(restored,
                 restored ? "Restored all registered visual defaults. Saved presets and A/B slots remain." : error);
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("Each row can restore that parameter to its default, even when comparing against A or B. "
                       "Linked distance controls may adjust together to retain valid ranges.");
    if (visible.empty())
    {
        ImGui::TextDisabled(changedCount ? "No changed parameters match this filter."
                            : layoutChanged ? "Cloud layout differs; scalar parameters match."
                                            : "No differences from this baseline.");
        return;
    }
    const float height = std::min(330.0f * currentDpi, std::max(150.0f, ImGui::GetContentRegionAvail().y));
    if (ImGui::BeginTable("ChangedParameterValues", 5,
                          ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                              ImGuiTableFlags_ScrollY,
                          ImVec2(0, height)))
    {
        ImGui::TableSetupColumn("Parameter", ImGuiTableColumnFlags_WidthStretch, 3.0f);
        ImGui::TableSetupColumn(baselineNames[comparisonBaseline], ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Current", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Default", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Restore", ImGuiTableColumnFlags_WidthFixed, 70.0f * currentDpi);
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableHeadersRow();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(visible.size()));
        while (clipper.Step())
        {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            {
                const std::size_t index = visible[static_cast<std::size_t>(row)];
                const auto& field = fields[index];
                ImGui::PushID(static_cast<int>(index));
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%s / %s", field.group.c_str(), field.label.c_str());
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s\nCurrent %s | default %s", field.key.c_str(),
                        ValueText(field, current[index]).c_str(), ValueText(field, defaults[index]).c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(ValueText(field, baseline[index]).c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(ValueText(field, current[index]).c_str());
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(ValueText(field, defaults[index]).c_str());
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(busy || Presets::Equivalent(current[index], defaults[index]));
                if (ImGui::SmallButton("Default"))
                {
                    std::string error;
                    const bool restored = Presets::ResetField(index, error);
                    Feedback(restored, restored ? "Restored " + field.group + " / " + field.label + "." : error);
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }
        }
        ImGui::EndTable();
    }
}
} // namespace ParameterPresetsUi

inline void DrawParameterPresetsUi()
{
    namespace Presets = PirateGraphicsPresets;
    const bool busy = Presets::Busy();
    ImGui::TextWrapped("One set covers all seven water styles, colors, cloud material, sampling / LOD, lighting, "
                       "weather controls, wind / ship motion, showcase and camera lens settings. Gameplay tools, "
                       "runtime statistics and scene history are excluded. New particle births and motion settling "
                       "need simulation to run; end the hold to inspect them.");
    ImGui::Text("Visual parameters: %zu", Presets::Fields().size()+Presets::FlareFields().size());
    if (busy)
        ImGui::TextColored(ImVec4(1.0f, .8f, .4f, 1.0f),
                           "Parameter changes and preset writes are locked while recording or comparing.");
    ParameterPresetsUi::DrawSlots(busy);
    ParameterPresetsUi::DrawStoredPresets(busy);
    ParameterPresetsUi::DrawModified(busy);
    if (!ParameterPresetsUi::message.empty())
    {
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text, ParameterPresetsUi::messageSucceeded ? ImVec4(.5f, 1.0f, .6f, 1.0f)
                                                                                  : ImVec4(1.0f, .65f, .45f, 1.0f));
        ImGui::TextWrapped("%s", ParameterPresetsUi::message.c_str());
        ImGui::PopStyleColor();
    }
}
} // namespace PirateGraphics
