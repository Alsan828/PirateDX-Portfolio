#include "pirate_app.h"

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <directxmath.h>
#include <imm.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <xaudio2.h>
  
#include <algorithm>
#include <atomic>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <fstream>
#include <future>
#include <iomanip>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <stdexcept>
#include <utility>
#include <vector>

using Microsoft::WRL::ComPtr;
using namespace DirectX;

#include "diagnostics/pirate_runtime_log.h"
#include "rendering/scene/pirate_frame45.h"
#include "gameplay/prologue/director.h"
#include "diagnostics/performance/pirate_performance_suite.h"

#include "rendering/town/pirate_town_release_defaults.h"
#include "gameplay/inventory/pirate_inventory_model.h"
#include "gameplay/combat/pirate_melee_contact.h"
#include "diagnostics/town/pirate_town_performance.h"
#include "diagnostics/scenes/pirate_town_test_state.h"
#include "gameplay/creatures/colossus/pirate_colossus_test_state.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_contact.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_rider_state.h"
#include "gameplay/creatures/pirate_controlled_creature_state.h"
#include "gameplay/creatures/pirate_player_colossus_contact.h"
#include "gameplay/creatures/colossus/pirate_colossus_form_wheel_state.h"
#include "gameplay/runtime/pirate_voyage_runtime.h"
#include "gameplay/inventory/pirate_death_drop_state.h"
#include "gameplay/progression/pirate_progression_state.h"
#include "gameplay/world/pirate_exploration_island.h"
#include "gameplay/runtime/pirate_state.h"
#include "gameplay/tidebreak/duel.h"
#include "diagnostics/performance/pirate_render_stage_timing.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_combat_state.h"
#include "gameplay/naval/pirate_player_cannon_state.h"
#include "diagnostics/scenes/pirate_town_aboard_environment.h"
#include "gameplay/ships/pirate_ship_maintenance.h"
#include "resources/town/pirate_town_assets.h"
#include "gameplay/ui/pirate_localization.h"
#include "gameplay/inventory/pirate_pickup_notifications.h"
#include "rendering/animation/pirate_cuberig.h"
#include "rendering/animation/pirate_character_action_player.h"
#include "rendering/animation/pirate_arena_character_actions.h"
#include "gameplay/combat/pirate_humanoid_action.h"
#include "rendering/mesh/pirate_meshes.h"
#include "rendering/ui/pirate_render_menu_music_disc_source85w_cpu.h"
#include "rendering/ui/pirate_menu_music_geometry_adapter85v_cpu.inl"
#include "resources/props/pirate_throwable_models.h"
#include "resources/models/pirate_island_assets.h"
#include "rendering/mesh/pirate_authored_material.h"
#include "resources/streaming/pirate_authored_mesh_streaming.h"
#include "resources/ships/pirate_ship_asset.h"
#include "gameplay/naval/pirate_naval_cannon.h"
#include "rendering/mesh/nightwatch_motion.h"
#include "resources/ships/pirate_enemy_ship_asset.h"
#include "gameplay/naval/pirate_naval_ladders.h"
#include "rendering/ships/pirate_ship_maintenance_visuals.h"
#include "rendering/town/lighting/pirate_town_lighting.h"
#include "rendering/town/lighting/pirate_town_baked_lighting.h"
#include "gameplay/scenes/pirate_town_preview.h"
#include "gameplay/world/pirate_town_notices.h"
#include "gameplay/world/pirate_goldenwake_world.h"
#include "resources/streaming/pirate_world_model_streaming.h"
#include "gameplay/world/pirate_town_ladders.h"
#include "diagnostics/scenes/pirate_goldenwake_walk_lab.h"
#include "diagnostics/scenes/pirate_town_world_light_lab.h"
#include "rendering/animation/pirate_humanoid_rig.h"
#include "rendering/animation/pirate_polygon_arena.h"
inline void ResetRebuiltShipWake();
inline void AddRebuiltShipSplashObjects();
namespace SwimmerWater { inline void Reset(); inline void AddObjects(); }
#include "diagnostics/graphics/pirate_graphics_showcase_dx11.h"
#include "diagnostics/performance/pirate_naval_salvo_probe.h"
#include "gameplay/scenes/pirate_scenes.h"
#include "audio/pirate_audio.h"
#include "rendering/water/pirate_ship_wake.h"
#include "rendering/water/pirate_swimmer_water.h"
#include "gameplay/runtime/pirate_interactions.h"
#include "gameplay/cabin/pirate_cabin_menu.h"
#include "gameplay/world/pirate_narrative.h"
#include "gameplay/naval/pirate_naval_actors.h"
#include "gameplay/naval/pirate_naval_casualties.h"
#include "gameplay/naval/pirate_naval_equipment.h"
#include "gameplay/combat/pirate_combat_inventory.h"
#include "gameplay/naval/pirate_naval_motion_ownership.h"
#include "gameplay/naval/pirate_naval_crew.h"
#include "gameplay/naval/pirate_naval_guards.h"
#include "gameplay/naval/pirate_naval_windmage.h"
#include "gameplay/naval/pirate_naval_director.h"
#include "gameplay/naval/pirate_player_cannon.h"
#include "gameplay/naval/pirate_naval_boarders.h"
#include "gameplay/naval/pirate_naval_mooring.h"
#include "gameplay/naval/pirate_naval_recovery.h"
#include "gameplay/naval/pirate_naval_session.h"
void ApplyNavalHelmReplay(float& throttle, float& rudder);
#include "gameplay/runtime/pirate_simulation.h"
#include "rendering/water/pirate_ship_splash_render.h"
#include "diagnostics/scenes/pirate_naval_test.h"
#include "diagnostics/scenes/pirate_naval_connection_lab.h"
#include "gameplay/progression/pirate_naval_progression.h"
void DiscardPendingNavalHelmReplay();
#include "gameplay/runtime/pirate_save.h"
#include "gameplay/progression/pirate_progression_runtime.h"
#include "gameplay/progression/pirate_progression_economy.h"
#include "diagnostics/scenes/pirate_naval_helm_replay.h"
#include "diagnostics/scenes/pirate_naval_voyage_trace.h"
#include "rendering/effects/pirate_wind_visuals.h"
#include "diagnostics/scenes/pirate_wind_lab.h"
#include "rendering/water/pirate_ship_wake_render.h"
#include "rendering/water/pirate_crest_spray.h"
// The cloud pipeline definition follows the test-scene producers in this TU.
namespace CloudVolume { extern bool heightVariation; }
#include "gameplay/creatures/colossus/pirate_colossus_test.h"
#include "gameplay/creatures/sky_ravager/pirate_sky_ravager.h"
#include "gameplay/creatures/colossus/pirate_colossus_form_wheel.h"
#include "gameplay/creatures/colossus/pirate_colossus_form_wheel_input.h"
#include "gameplay/creatures/sky_ravager/pirate_sky_ravager_encounter.h"
#include "gameplay/creatures/colossus/pirate_colossus_test_units.h"
#include "gameplay/naval/pirate_naval_colossus_forms.h"
#include "gameplay/naval/pirate_naval_colossus_simulation.h"
#include "gameplay/creatures/colossus/pirate_colossus_health_runtime.h"
#include "rendering/mesh/pirate_gullhook_surface.h"
#include "rendering/pirate_ui_render.h"
#include "pirate_input_app.h"
#include "gameplay/prologue/landing.h"
#include "gameplay/prologue/talisman.h"
#include "gameplay/prologue/abyss.h"
#include "gameplay/prologue/battle.h"
#include "gameplay/prologue/riders.h"
#include "gameplay/prologue/cinema.h"
#include "gameplay/prologue/tales.h"
#include "gameplay/prologue/runtime.h"
#include "gameplay/tidebreak/runtime.h"
#include "gameplay/tidebreak/damage.h"
#include "gameplay/tidebreak/wreck.h"
#include "gameplay/tidebreak/hud.h"
#include "gameplay/tidebreak/crossing.h"

#define PIRATEDX_PERFORMANCE_SUITE_IMPLEMENTATION
#include "diagnostics/performance/pirate_performance_suite.h"
#undef PIRATEDX_PERFORMANCE_SUITE_IMPLEMENTATION

namespace PirateRender
{
std::filesystem::path ResolveOriginalTownHlodAssetPathCpu77l(const char* path)
{
    return std::filesystem::u8path(ResolveCubeRigAssetPath(path));
}
}
