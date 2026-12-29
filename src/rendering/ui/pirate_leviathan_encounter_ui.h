#pragma once
#include "gameplay/creatures/colossus/pirate_colossus_test_state.h"
#include "../../../third_party/imgui/imgui.h"

inline void DrawLeviathanEncounterControls()
{
    namespace Sea=PirateColossusTest;
    namespace Sky=PirateSkyRavager;
    using namespace PirateColossusUnits;
    if(!Sea::active || g_game.scene!=SceneKind::WorldMap || g_game.flow!=GameFlow::Playing)return;
    if(!ImGui::CollapsingHeader("Colossus units",ImGuiTreeNodeFlags_DefaultOpen))return;
    ImGui::TextWrapped("Place one of each creature as independent AI units. Your own form is separate; G also opens the form wheel.");
    ImGui::TextUnformatted("Player form");
    if(ImGui::Button("Captain##form"))formRequest=0;
    ImGui::SameLine();if(ImGui::Button("Leviathan##form"))formRequest=1;
    ImGui::SameLine();if(ImGui::Button("Sky Ravager##form"))formRequest=2;
    ImGui::Separator();
    ImGui::Text("Leviathan: %s",Sea::encounterNpcActive?"present":"absent");
    ImGui::BeginDisabled(Sea::encounterNpcActive);
    if(ImGui::Button("Spawn Leviathan"))seaRequest=Request::Spawn;
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button("Remove##sea"))seaRequest=Request::Remove;
    ImGui::BeginDisabled(!Sea::encounterNpcActive);
    ImGui::Checkbox("Wander##sea",&Sea::Encounter::wander);
    ImGui::Checkbox("Repeat breach##sea",&Sea::Encounter::repeatJump);
    ImGui::Checkbox("Repeat roar##sea",&Sea::Encounter::repeatRoar);
    if(ImGui::Button("Breach once"))Sea::Encounter::jumpQueued=true;
    ImGui::SameLine();if(ImGui::Button("Roar once##sea"))Sea::Encounter::roarQueued=true;
    ImGui::EndDisabled();
    const auto& hits=PirateLeviathanCombat::Snapshot();
    ImGui::Text("Cannon hits: %llu | Damage recorded: %llu",
        static_cast<unsigned long long>(hits.hitCount),static_cast<unsigned long long>(hits.damageTaken));
    ImGui::Separator();
    ImGui::Text("Sky Ravager: %s",Sky::Encounter::Active()?"present":"absent");
    ImGui::BeginDisabled(Sky::Encounter::Active());
    if(ImGui::Button("Spawn Sky Ravager"))skyRequest=Request::Spawn;
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button("Remove##sky"))skyRequest=Request::Remove;
    ImGui::BeginDisabled(!Sky::Encounter::Active());
    ImGui::Checkbox("Cruise##sky",&Sky::Encounter::wander);
    ImGui::Checkbox("Repeat roar##sky",&Sky::Encounter::repeatRoar);
    if(ImGui::Button("Dive and rise once"))Sky::Encounter::diveRequested=true;
    ImGui::SameLine();if(ImGui::Button("Roar once##sky"))Sky::Encounter::roarRequested=true;
    ImGui::EndDisabled();
    ImGui::TextDisabled("Sky actions are animation previews; no attack AI yet.");
    ImGui::Separator();
    if(ImGui::Button("Remove all NPCs"))seaRequest=skyRequest=Request::Remove;
    if(Pending())ImGui::TextUnformatted("Pending: close F1 to apply.");
    ImGui::TextWrapped("%s",result);
    ImGui::TextWrapped("Close F1 to resume simulation. A committed player action finishes before a queued form change.");
}
