#include "pirate_camera_impulse.h"
#include "gameplay/environment/pirate_feather_weather_test.h"
#include "rendering/water/pirate_ocean_crest_translucency.h"
#include "gameplay/inventory/pirate_held_item.h"
#include "gameplay/inventory/pirate_held_equipment_sync.h"
#include "gameplay/inventory/pirate_held_assignment.h"
#include "gameplay/inventory/pirate_inventory_placement.h"
#include "rendering/ships/pirate_ship_storm_rig_types.h"
#include "diagnostics/performance/pirate_performance_suite.h"
#include "rendering/effects/pirate_render_wind_visual_cpu.h"
#include "diagnostics/graphics/pirate_graphics_showcase.h"
#include "diagnostics/graphics/pirate_cloud_comparison_state.h"
#include "rendering/effects/pirate_explosion_water_event.h"
#include "rendering/effects/pirate_explosion_water_landing.h"
#include "rendering/effects/pirate_cannon_smoke_motion.h"
#include "rendering/effects/pirate_explosion_water_bubbles.h"
#include "rendering/effects/pirate_explosion_air_splash.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_beam_water_chain.h"
namespace PerformanceAbba { inline bool running=false; }
namespace CloudCutAabb { inline bool running=false; }
#include "rendering/mesh/pirate_render_mesh_packet.h"
#include "rendering/mesh/pirate_render_mesh_upload.h"
#include "rendering/mesh/pirate_render_mesh_factory_original_cpu.h"
#include "rendering/ui/pirate_render_ui_texture_dx11.h"
#include "rendering/scene/pirate_render_world_texture.h"
#include "rendering/scene/pirate_render_shop_interior_layout_cpu.h"
#include "rendering/scene/pirate_render_shop_interior_original_cpu.h"
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_pickup_loot_placement_cpu.h"
#include "rendering/scene/pirate_render_worldmap_pickup_loot_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "rendering/scene/pirate_render_worldmap_foot_actor_cue_cpu.h"
#include "rendering/scene/pirate_render_worldmap_foot_shot_cpu.h"
#include "rendering/scene/pirate_render_worldmap_player_attachment_cpu.h"
#include "rendering/scene/pirate_render_worldmap_captain_pose_cpu.h"
#include "rendering/scene/pirate_render_first_person_viewmodel_cpu.h"
#include "rendering/scene/pirate_render_worldmap_weapon_trail_cpu.h"

constexpr int kRenderWidth = 1920;
constexpr int kRenderHeight = 1080;
constexpr int kWaterReflectionTargetCount = 3;
constexpr int kOceanQualityHigh = 0;
constexpr int kOceanQualityMedium = 1;
constexpr int kOceanQualityLow = 2;
// The atmosphere RGB contains the complete scene, not isolated scattering.
// Keep native scene resolution until scattering/transmittance are separated;
// downsampling this target irreversibly removes ship/rope/water detail.
constexpr int kAtmosphereRenderWidth = kRenderWidth;
constexpr int kAtmosphereRenderHeight = kRenderHeight;
// Fire is already a separate effect layer and retains its established size.
constexpr int kFireVolumeRenderWidth = kRenderWidth / 2;
constexpr int kFireVolumeRenderHeight = kRenderHeight / 2;
// Actual allocated scene extent. Keep the baseline, reflection and virtual HUD
// constants above unchanged; only a complete resource-group publish changes it.
inline UINT g_sceneRenderWidth = kRenderWidth, g_sceneRenderHeight = kRenderHeight;
inline UINT TownConfiguredSceneHeight()
{
    wchar_t value[8]{};
    const DWORD length = GetEnvironmentVariableW(L"PIRATEDX_TOWN_SCENE_HEIGHT", value, 8);
    if (length == 3 && value[0] == L'9' && value[1] == L'0' && value[2] == L'0') return 900;
    if (length == 3 && value[0] == L'8' && value[1] == L'1' && value[2] == L'0') return 810;
    if (length == 3 && value[0] == L'7' && value[1] == L'2' && value[2] == L'0') return 720;
    // Unset, explicit 1080 and all malformed values retain the native baseline.
    return kRenderHeight;
}
inline const UINT g_townSceneConfiguredHeight = TownConfiguredSceneHeight();
inline UINT g_townSceneRequestedHeight = g_townSceneConfiguredHeight;
inline UINT SceneRenderWidth() { return g_sceneRenderWidth; }
inline UINT SceneRenderHeight() { return g_sceneRenderHeight; }
inline UINT SceneFireWidth() { return SceneRenderWidth() / 2; }
inline UINT SceneFireHeight() { return SceneRenderHeight() / 2; }
constexpr int kWindowWidth = 1920;
constexpr int kWindowHeight = 1080;
constexpr float kPi = 3.1415926535f;
constexpr int kWorldGridRadius = 6;
constexpr int kWorldVisibleRadius = 4;
constexpr int kWorldRevealRadius = 1;
constexpr float kWorldGridStep = 420.0f;
constexpr float kWorldLimit = static_cast<float>(kWorldGridRadius) * kWorldGridStep;
constexpr int kInventoryTabItems = 0;
float HudXFromY(float yUnits);
constexpr int kInventoryTabCrew = 1;
constexpr int kInventoryTabChart = 2;
constexpr int kInventoryTabAttributes = 3;
constexpr int kInventoryTabWeaponSkills = 4;
constexpr int kInventoryTabShip = 5;
constexpr float kInventoryTabTop = .102f;
constexpr float kInventoryTabHeight = .065f;
constexpr float kInventoryTabItemsLeft = .331f;
constexpr float kInventoryTabItemsWidth = .088f;
constexpr float kInventoryTabAttributesLeft = .428f;
constexpr float kInventoryTabAttributesWidth = .088f;
constexpr float kInventoryTabShipLeft = .525f;
constexpr float kInventoryTabShipWidth = .088f;
constexpr float kInventoryTabCrewLeft = .622f;
constexpr float kInventoryTabCrewWidth = .088f;
constexpr float kInventoryTabChartLeft = .719f;
constexpr float kInventoryTabChartWidth = .088f;
constexpr float kInventoryTabWeaponSkillsLeft = .816f;
constexpr float kInventoryTabWeaponSkillsWidth = .088f;
constexpr float kTaskDestinationToggleLeft = 0.706f;
constexpr float kTaskDestinationToggleTop = 0.214f;
constexpr float kTaskDestinationToggleWidth = 0.172f;
constexpr float kTaskDestinationToggleHeight = 0.028f;

// The item page uses a fixed inspector and drop target. Keeping these anchors
// beside the tab/grid layout prevents rendering and pointer hit regions from
// drifting apart as the inventory presentation evolves.
constexpr float kInventoryInspectorLeft = 0.688f;
constexpr float kInventoryInspectorTop = 0.316f;
constexpr float kInventoryInspectorWidth = 0.184f;
constexpr float kInventoryInspectorHeight = 0.282f;
// Compact equipment cells on the captain-loadout page.  These coordinates are
// shared by rendering and pointer handling so the cells behave like the quick
// access bar instead of the old full-width cycle buttons.
constexpr float kPlayerEquipmentUiLeft = 0.118f;
constexpr float kPlayerEquipmentUiTop = 0.267f;
constexpr float kPlayerEquipmentUiSlotWidth = 0.046f;
constexpr float kPlayerEquipmentUiSlotHeight = 0.072f;
constexpr float kPlayerEquipmentUiSlotStep = 0.079f;
constexpr float kInventoryActionLeft = 0.716f;
constexpr float kInventoryActionTop = 0.529f;
constexpr float kInventoryActionWidth = 0.197f;
constexpr float kInventoryActionHeight = 0.051f;
constexpr float kInventoryWorldDropLeft = 0.786f;
constexpr float kInventoryWorldDropTop = 0.804f;
constexpr float kInventoryWorldDropWidth = 0.072f;
constexpr float kInventoryWorldDropHeight = 0.038f;


constexpr int kBackpackUiColumns = 8;
constexpr int kBackpackUiRows = 6;
constexpr int kInventoryRecordCount = 128;
constexpr int kInventoryMaxContainerCells = 96;
constexpr int kInventoryContainerBackpack = 0;
constexpr int kInventoryContainerClothing = 1;
constexpr int kInventoryContainerPocketA = 2;
constexpr int kInventoryContainerPocketB = 3;
constexpr int kInventoryContainerShipChest = 4;
constexpr int kInventoryContainerCount = 5;
constexpr float kBackpackUiLeft = 0.421f;
constexpr float kBackpackUiTop = 0.306f;
constexpr float kBackpackUiCellY = 0.038f;
constexpr float kBackpackUiGapY = 0.005f;
constexpr float kLoadoutPackUiCellY = 0.0475f;

float BackpackUiCellX()
{
    return HudXFromY(kBackpackUiCellY);
}

float BackpackUiGapX()
{
    return HudXFromY(kBackpackUiGapY);
}

float InventoryContainerUiLeft(int container)
{
    switch (container)
    {
    // Keep every worn container on its own canvas. The old anchors allowed a
    // six-cell pocket to intrude into the next pocket's frame.
    case kInventoryContainerClothing: return kBackpackUiLeft;
    case kInventoryContainerPocketA: return kBackpackUiLeft + HudXFromY(5 * (kBackpackUiCellY + kBackpackUiGapY) + .024f);
    case kInventoryContainerPocketB: return InventoryContainerUiLeft(kInventoryContainerPocketA) +
        HudXFromY(6 * (kBackpackUiCellY + kBackpackUiGapY) + .024f);
    default: return kBackpackUiLeft;
    }
}

float InventoryContainerUiTop(int container)
{
    return container == kInventoryContainerBackpack ? kBackpackUiTop : 0.656f;
}

int BackpackUiSlotAt(int column, int row)
{
    if (column < 0 || row < 0 || column >= kBackpackUiColumns || row >= kBackpackUiRows)
    {
        return -1;
    }
    const int slot = row * kBackpackUiColumns + column;
    return slot < 24 ? slot : -1;
}

constexpr float kWorldMapZoom = 0.58f;
constexpr float kWorldMapHudCenterX = 0.505f;
constexpr float kWorldMapHudCenterY = 0.467f;
constexpr float kWorldMapHudCell = 0.0680f;
constexpr float kWorldMapHudTile = 0.060f;
constexpr float kWorldMapViewportCells = 5.0f;
constexpr float kWorldMapMinZoom = 0.35f;
constexpr float kWorldMapMaxZoom = 2.50f;
constexpr float kWorldMapHudPanelLeft = 0.085f;
constexpr float kWorldMapHudPanelTop = 0.058f;
constexpr float kWorldMapHudPanelWidth = 0.830f;
constexpr float kWorldMapHudPanelHeight = 0.855f;

struct WorldMapHudLayout
{
    float panelLeft = kWorldMapHudPanelLeft;
    float panelTop = kWorldMapHudPanelTop;
    float panelWidth = kWorldMapHudPanelWidth;
    float panelHeight = kWorldMapHudPanelHeight;
    float centerX = kWorldMapHudCenterX;
    float centerY = kWorldMapHudCenterY;
    float cellY = kWorldMapHudCell * 2.0f;
    float tile = kWorldMapHudTile;
    float viewportCells = kWorldMapViewportCells;
};

struct WorldMapHudViewport
{
    float left = 0.0f;
    float top = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

constexpr WorldMapHudLayout kWorldMapFullHudLayout{
    kWorldMapHudPanelLeft,
    kWorldMapHudPanelTop,
    kWorldMapHudPanelWidth,
    kWorldMapHudPanelHeight,
    kWorldMapHudCenterX,
    kWorldMapHudCenterY,
    kWorldMapHudCell * 2.0f,
    kWorldMapHudTile,
    kWorldMapViewportCells};
constexpr WorldMapHudLayout kWorldMapInventoryHudLayout{
    0.104f,
    0.250f,
    0.792f,
    0.586f,
    0.340f,
    0.520f,
    0.094f,
    0.043f,
    kWorldMapViewportCells};
constexpr float kPauseMenuLeft = 0.245f;
constexpr float kPauseMenuTop = 0.135f;
constexpr float kPauseMenuWidth = 0.510f;
constexpr float kPauseMenuHeight = 0.730f;
constexpr float kPauseMenuContentLeft = 0.292f;
constexpr float kPauseMenuContentWidth = 0.416f;
constexpr float kLandingDeckCenterZ = -24.35f;
constexpr float kLandingRampLocalZ = -1.20f;
constexpr float kLandingRampGapBackZ = -1.92f;
constexpr float kLandingRampGapForwardZ = -0.48f;
constexpr float kLandingRampTopLocalX = 3.22f;
constexpr float kLandingRampBottomLocalX = 5.36f;
// The walkable deck sits on the top face of the authored hull blocks.  The
// former 0.36 value described a hidden plank layer roughly 14 cm below a Brig
// hull top, so actors correctly stood on collision while visibly sinking into
// the ship.  Keep one authoritative upper deck plane instead.
constexpr float kDeckGroundY = 0.50f;
constexpr float kShipInteriorGroundY = -1.10f;
constexpr float kShipShoreContactMargin = 0.70f;
// Visual scale contract: one ship construction cell represents one metre.
// Human-scale island assets are authored in metre-like units, so convert them
// to the ship's world-space metre without changing terrain or gameplay grids.
constexpr float kIslandHumanScaleMetric = 0.70f;
constexpr int kMaxShipProblemStations = 160;
constexpr float kCaptainGroundY = 0.82f;
constexpr float kCaptainVisualScale = 0.627f;
constexpr float kCaptainEyeHeight = 0.98f * kCaptainVisualScale;
// The authored character mesh is rooted at the soles.  Its hat reaches about
// 1.31 model units and its animated arms reach about 0.37 model units from the
// centre.  Keep gameplay capsules derived from those original proportions so
// changing grounding never requires stretching the visible character.
constexpr float kCharacterAuthoredSoleBelowRoot = 0.06f;
constexpr float kCharacterAuthoredHeight = 1.31f + kCharacterAuthoredSoleBelowRoot;
constexpr float kCharacterAuthoredRadius = 0.37f;
constexpr float kCaptainCollisionRadius = kCharacterAuthoredRadius * kCaptainVisualScale;
constexpr float kCaptainCapsuleRadius = kCaptainCollisionRadius;
constexpr float kCaptainCapsuleHeight = kCharacterAuthoredHeight * kCaptainVisualScale;
#include "gameplay/ships/pirate_fixed_ship_geometry.h"
constexpr float kCrewVisualScale = 0.46f;
constexpr float kCrewCapsuleRadius = kCharacterAuthoredRadius * kCrewVisualScale;
constexpr float kCrewCapsuleHeight = kCharacterAuthoredHeight * kCrewVisualScale;
constexpr float kCameraPitchDeadZone = kPi * 25.0f / 180.0f;
constexpr float kCameraPitchLimit = kPi * 0.5f - kCameraPitchDeadZone;
constexpr float kCollisionActorBottomOffset = 0.24f;
constexpr float kCollisionActorHeight = kCaptainCapsuleHeight;

constexpr float CharacterVisualRootLift(float scaleY)
{
    return kCharacterAuthoredSoleBelowRoot * scaleY;
}
constexpr float kGameSecondsPerRealSecond = 60.0f;
constexpr float kGameDaySeconds = 24.0f * 60.0f * 60.0f;
constexpr float kWeatherDayCycleSeconds = kGameDaySeconds;
constexpr float kVoyageStartClockSeconds = (8.0f * 60.0f + 30.0f) * 60.0f;
// Celestial time loops every day, but weather uses the unwrapped game clock.
// Keep the global climate and moving fronts on separate scales: the climate
// supplies several readable passages per day while spatial fronts remain slow
// enough to approach, cover the player, and move away instead of flashing by.
constexpr float kWeatherPatternTimeScale = 1.0f;
constexpr float kWeatherFrontTimeScale = 0.72f;
constexpr float kNaturalWeatherPassageSeconds = 330.0f;
constexpr int kDebugWeatherPresetCount = 13;
constexpr float kDebugWeatherPresetTransitionSeconds = 6.0f;
constexpr int kShopOpenHour = 8;
constexpr int kShopCloseHour = 20;
constexpr float kSeaMeshHalfSize = 420.0f;
constexpr int kSeaMeshCells = 72;
constexpr float kOuterSeaMeshHalfSize = 2800.0f;
constexpr int kOuterSeaMeshCells = 48;
// The sailing scene uses one continuous, non-uniform grid instead of
// overlapping near and far planes.  Its center is dense enough for the ship
// while the outer cells stretch toward the fogged horizon.
constexpr float kWorldSeaMeshHalfSize = 2800.0f;
// The world sea is vertex-displaced by several long waves.  At 128 cells the
// projected height surface still exposed curved triangle bands in reflection
// and refraction, even after normals moved to per-pixel evaluation.  Keep the
// vertex count below the uint16 index limit while substantially increasing
// geometric sampling around the ship and toward the horizon.
// 255x255 vertices remains below the uint16 index limit while giving the
// camera-centred ocean materially better silhouette resolution through the
// 30-150 m band where rolling crests occupy most of the screen.
constexpr int kWorldSeaMeshCells = 254;
constexpr int kOceanGerstnerWaveCount = 4;
constexpr int kMaxWeatherBlobs = 6;
constexpr int kVerdantQuestWeatherBlobIndex = kMaxWeatherBlobs - 1;
constexpr int kMaxLightningEvents = 4;
// Phase-one authoritative weather data. This grid intentionally carries only
// climate/weather-cell scale information; cloud-edge morphology remains a
// shader responsibility in later phases.
constexpr int kWeatherFieldResolution = 128;
constexpr int kWeatherFieldTexelCount = kWeatherFieldResolution * kWeatherFieldResolution;
constexpr float kWeatherFieldUpdateInterval = 0.25f;
constexpr float kVoyageWeatherFieldUpdateInterval = 0.50f;
constexpr float kLegacyWeatherFieldLimit = kWorldLimit + kWorldGridStep * 1.65f;
constexpr float kVoyageWeatherFieldLimit = 1.25f * kLegacyWeatherFieldLimit;
constexpr int kMaxTransientEffectLights = 4;
constexpr int kMaxLocalFogVolumes = 8;
constexpr int kMaxShaderWaterIslands = 8;
constexpr int kMaxShipHullContactRows = 32;
constexpr int kPackedShipHullContactRowCount = kMaxShipHullContactRows / 2;
constexpr int kShadowMapSize = 4096;
constexpr float kShorelineDecalHalfLength = 31.0f;
constexpr float kShorelineDecalSeawardWidth = 9.5f;
// Keep the animated breaker on the intertidal beach.  The old 15 m landward
// sheet let a front at normalizedCross ~= 0.86 travel roughly eleven metres
// inland, visibly washing through dry sand and toward the island interior.
constexpr float kShorelineDecalLandwardWidth = 6.5f;
constexpr int kSkillMaxLevel = 10;
constexpr int kSkillCount = 10;
constexpr int kWeaponSkillMaxLevel = 10;
constexpr int kBaseHeldItemSlotCount = 2;
constexpr int kStandardHeldItemSlotCount = 6;
constexpr int kHeldItemSlotCount = 9;
constexpr int kMaxIslandResourceNodes = 12;
constexpr int kHullDamageSpotCount = 4;
constexpr int kMaxShipBattleEnemyShips = 2;
constexpr float kWorldIslandLoadRadius = 540.0f;
constexpr float kWorldIslandUnloadRadius = 680.0f;
// Render shore break and wet-sand ribbons during the sailing approach instead
// of waiting until the ship is already at the landing interaction radius.
constexpr float kWorldIslandShorelineApproachPadding = 220.0f;
// Keep a broad cache behind the 680 m visual streamer so returning toward a
// recently visited island does not immediately rebuild its GPU resources.
constexpr float kWorldIslandAssetReclaimRadius = kWorldIslandLoadRadius + kWorldGridStep + 160.0f;
constexpr float kWorldIslandInteractionLoadRadius = 115.0f;
constexpr float kWorldIslandInteractionUnloadRadius = 150.0f;
constexpr float kMerchantInteractionRange = 1.45f;
constexpr float kWorldIslandBoardRadiusPadding = 4.0f;
constexpr float kWorldIslandShipReturnRadius = 5.8f;
constexpr float kWorldIslandFallGroundY = -5.0f;
constexpr float kWorldIslandTerrainGroundClearance = 0.045f;
constexpr float kTownPathPatchGroundLift = 0.045f;
constexpr float kWorldIslandDryGroundLift = 0.16f;
constexpr float kWorldIslandMaxWalkStepUp = 0.42f;
constexpr float kWorldIslandWalkableNormalY = 0.48f;
constexpr float kWorldIslandMaxFootHeightDelta = 0.56f;
constexpr float kPlayerJumpBufferDuration = 0.10f;
constexpr float kPlayerCoyoteDuration = 0.09f;
constexpr float kSwimSurfaceOffset = -0.18f;
constexpr float kSwimMinDepth = -2.10f;
constexpr float kSwimMoveSpeed = 2.35f;
constexpr float kFastSwimSpeedMultiplier = 1.60f;
constexpr float kFastSwimStaminaCostPerSecond = 0.12f;
// Shared ground locomotion tuning; abilities, ships and water retain their
// own speeds. Scale the complete walking/running result, including bonuses.
constexpr float kCharacterGroundMoveScale = 0.75f;
constexpr float kSwimVerticalSpeed = 1.65f;
constexpr float kSwimSurfaceRiseSpeed = 6.0f; // Continuous, collision-swept return to the surface.
constexpr float kSwimShoreStandDepth = 0.54f;
constexpr float kWaterStaminaCostPerSecond = 0.005f;
constexpr float kWaterExhaustionDamageInterval = 1.0f;
constexpr int kWaterExhaustionDamage = 2;
constexpr float kWorldShipBoardingInteractionDistance = 2.65f;
constexpr float kWorldShipBoardingHintDistance = 6.0f;
constexpr float kWorldShipBoardingCaptureLongitudinalDistance = 1.55f;
constexpr float kWorldShipBoardingHullSideTolerance = 0.35f;
// Player captains start with the tier-2 sloop. Tier 1 is reserved for novice
// pirate encounters and is not part of the player's opening loadout.
constexpr int kStartingPlayerShipTier = 2;
constexpr float kShipManualMaxSpeed = 10.5f;
constexpr float kShipThrustAcceleration = 3.6f;
constexpr float kShipReverseAcceleration = 1.25f;
constexpr float kShipLinearDrag = 0.42f;
constexpr float kShipQuadraticDrag = 0.030f;
constexpr float kShipRudderTorque = 1.55f;
constexpr float kShipAngularDrag = 1.10f;
constexpr float kShipAngularWaterDrag = 0.090f;
constexpr float kShipMaxAngularVelocity = 1.10f;
constexpr float kDockingMaxSpeed = 2.2f;
constexpr float kDebugShipSpeedMultiplier = 10.0f;
#include "gameplay/ships/pirate_ship_handling_tuning.h"

using Vertex = PirateRender::MeshVertex;



using PirateRender::WeaponTrailKind;
using PirateRender::WeaponTrailElement;
using PirateRender::WeaponTrailSample;
using PirateRender::WeaponTrail;
using PirateRender::kMaxWeaponTrailPoints;
using PirateRender::WeaponTrailPhysicalIndex;
using PirateRender::WeaponTrailSampleAt;

struct MeshColliderBox
{
    XMFLOAT3 center{0.0f, 0.0f, 0.0f};
    XMFLOAT3 half{0.0f, 0.0f, 0.0f};
    bool blocksActors = true;
    bool blocksShots = true;
    bool trigger = false;
};

struct MeshColliderTriangle
{
    XMFLOAT3 a{0.0f, 0.0f, 0.0f};
    XMFLOAT3 b{0.0f, 0.0f, 0.0f};
    XMFLOAT3 c{0.0f, 0.0f, 0.0f};
};

enum class EditorPrimitiveShape
{
    Box,
    Triangle,
    Sphere
};

struct EditorPrimitive
{
    EditorPrimitiveShape shape = EditorPrimitiveShape::Box;
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 half{0.25f, 0.25f, 0.25f};
    XMFLOAT3 rotation{0.0f, 0.0f, 0.0f};
    XMFLOAT3 color{0.70f, 0.70f, 0.64f};
    float alpha = 1.0f;
    bool blocksActors = true;
    bool collisionEnabled = true;
    bool blocksShots = true;
    bool trigger = false;
};

struct ActorCapsule
{
    float radius = kCaptainCapsuleRadius;
    float height = kCaptainCapsuleHeight;
};

// Legacy name retained while individual draw paths move to render packets.
using ConstantBuffer = PirateRender::MeshConstants;

// The wind visualization owns a compact pass buffer and one dynamic instance
// stream.  Keeping these separate from ConstantBuffer avoids rewriting the
// full scene-lighting payload for every short-lived wind stroke.

void SubmitWindVisualDrawItems(
    const std::vector<WindVisualDrawItem>& items,
    const XMMATRIX& view,
    const XMMATRIX& projection,
    float timeSeconds);

struct PostProcessConstantBuffer
{
    XMMATRIX inverseProjection;
    XMMATRIX inverseView;
    XMMATRIX previousViewProjection;
    XMFLOAT4 cameraPositionTime;
    XMFLOAT4 temporalParams0; // enabled, history valid, history weight, reserved
    XMFLOAT4 previousCloudAdvectionParams; // previous low xy, previous high xy
    XMFLOAT4 fogColor;
    XMFLOAT4 fogParams;
    XMFLOAT4 volumeFogParams;
    XMFLOAT4 fogSunDirection;
    XMFLOAT4 fogSunColorIntensity;
    XMFLOAT4 fogAmbientColor;
    XMFLOAT4 fogNoiseParams;
    XMFLOAT4 fogShadowParams;
    XMFLOAT4 fogPhysicalParams;
    XMFLOAT4 localLightPositionRadius;
    XMFLOAT4 localLightColorIntensity;
    XMFLOAT4 localLightParams;
    XMFLOAT4 postFogParams;
    XMFLOAT4 volumetricLightParams;
    XMFLOAT4 volumetricCloudParams0;
    XMFLOAT4 volumetricCloudParams1;
    XMFLOAT4 sunsetQualityParams; // quality, unused y, town fog zero-skip experiment, debug buffer view
    XMFLOAT4 stylizedEdgeParams;
    XMFLOAT4 stylizedCurvatureParams;
    XMFLOAT4 stylizedTuningParams;
    XMFLOAT4 screenWaterParams;
    XMFLOAT4 screenRainParams;
    XMFLOAT4 weatherWindParams;
    XMFLOAT4 lowCloudWindParams; // integrated advection xy, direction xy
    XMFLOAT4 highCloudWindParams; // integrated advection xy, direction xy
    XMFLOAT4 lightningPositionIntensity; // world-space cloud emission center xyz, pulse w
    XMFLOAT4 atmosphereSkyParams0; // base sky rgb, daylight
    XMFLOAT4 atmosphereSkyParams1; // horizon rgb, twilight
    XMFLOAT4 atmosphereSkyParams2; // cloud, storm, night, lightning
    XMFLOAT4 atmosphereSkyParams3; // fog, rain, stars, overcast pressure
    XMFLOAT4 nightSkyParams; // Milky Way visibility, sky rotation sin/cos, moon illumination
    XMFLOAT4 weatherFrontParams; // direction xz, directional influence, local coverage
    XMFLOAT4 weatherFogCellParams; // projected distance, projected radius, density, visibility
    XMFLOAT4 weatherFieldDebugParams; // view, revision, change metric, CPU/GPU upload error
    XMFLOAT4 weatherFieldWorldParams; // world limit, span, inverse span, resolution
    XMFLOAT4 cloudRegimeDebugParams; // isolated generator view, convection skip, high-cloud enable/intensity
    XMFLOAT4 cloudDiagnosticParams; // view, field interpolation alpha, local visibility, shape diagnostic bits
    XMFLOAT4 weatherResolveParams0; // cloud dry/moist, deck moisture/coverage
    XMFLOAT4 weatherResolveParams1; // deck convection suppression, convection base/instability, cumulus base
    XMFLOAT4 weatherResolveParams2; // cumulus deck suppression/instability, condensate moisture range
    XMFLOAT4 weatherResolveParams3; // rain instability range, rain convection range
    XMFLOAT4 weatherResolveParams4; // stratiform moisture range, stratiform instability range
    XMFLOAT4 weatherResolveParams5; // fog moisture range, convection/instability suppression
    XMFLOAT4 weatherResolveParams6; // fog coverage range/suppression, deck moisture gate
    XMFLOAT4 transientEffectLightPositionRadius[kMaxTransientEffectLights];
    XMFLOAT4 transientEffectLightColorIntensity[kMaxTransientEffectLights];
    XMFLOAT4 localFogPositionRadius[kMaxLocalFogVolumes];
    XMFLOAT4 localFogColorDensity[kMaxLocalFogVolumes];
    XMFLOAT4 localFogShapeParams[kMaxLocalFogVolumes];
    XMFLOAT4 localFogControl;
    // screen xy, projected radius, shockwave strength
    XMFLOAT4 explosionScreenParams0;
    // exposure kick, chromatic aberration, style, active
    XMFLOAT4 explosionScreenParams1;
    XMFLOAT4 cloudVolumeReconstructionParams; // xyz: dimensions; w: packed manual rain/fog controls
    // Keep the original b0 register offsets; other live cloud discharges append here.
    XMFLOAT4 lightningAdditionalPositionIntensity[kMaxLightningEvents - 1];
    XMFLOAT4 paletteHorizonTint, paletteSunsetTint, paletteNightTint, paletteSunTint;
    XMFLOAT4 renderStepControls; // SSR override, cloud view/light multipliers, fog override
    XMFLOAT4 cloudLodDistanceControls; // maximum, fade start, middle/far split, noise mip bias
    XMFLOAT4 cloudHighDistanceControls; // cirrus range, fade, cirrocumulus, metric cloud world units per metre
    XMFLOAT4 cloudDistanceLodControls; // near/middle split, transition width, visibility optimization, fog density ceiling
    XMFLOAT4 marineUniformField; // uploaded RGBA16F decoded to float
    XMFLOAT4 marineUniformCloud; // positive cloud mass validates the cached field and regimes
};
static_assert(kMaxLightningEvents == 4, "Cloud lightning supports four simultaneous events");
static_assert(sizeof(PostProcessConstantBuffer) == 108 * 16, "Post b0 contains 108 registers");
static_assert(offsetof(PostProcessConstantBuffer, marineUniformField) == 106 * 16, "Retain existing post registers for the R4 shaders");
static_assert(offsetof(PostProcessConstantBuffer, cloudDistanceLodControls) == 105 * 16,
    "Append cloud distance LOD after the existing post constants");
static_assert(offsetof(PostProcessConstantBuffer, cloudVolumeReconstructionParams) == 94 * 16,
    "Keep the existing final b0 register in place");
static_assert(offsetof(PostProcessConstantBuffer, lightningAdditionalPositionIntensity) == 95 * 16,
    "Additional cloud discharges append after the original b0 registers");

// A fire volume describes the world-space domain.  The renderer samples the
// field through EvaluateFireField in the shader, so a later CFD Texture3D can
// replace the procedural source without changing the ray marcher/compositor.
enum class FireVolumeShape : uint32_t
{
    Plume,
    Blade,
};

struct FireVolume
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f}; // center of the flame base
    float radius = 0.62f;
    XMFLOAT3 endPosition{0.0f, 0.0f, 0.0f}; // blade tip for segment-sourced fire
    FireVolumeShape shape = FireVolumeShape::Plume;
    float height = 1.55f;
    float intensity = 1.0f;
    float extinction = 4.2f;
    float smokeIntensity = 0.0f; // cooling-product density; zero keeps clean flames smoke-free
    float desiredStepLength = 0.040f;
    float minimumStepLength = 0.008f; // Small fixture flames can request finer steps.
    bool townFixture = false; // Separate visible quota; does not displace combat fires.
    bool explosionBurst = false; // Independent quota for multi-lobe blasts.
    XMFLOAT2 wind{0.10f, 0.035f};
    float seed = 0.0f;
    float maxSteps = 48.0f;
    XMFLOAT3 bladeSide{1.0f, 0.0f, 0.0f};
    XMFLOAT3 bladeRootLag{0.0f, 0.0f, 0.0f};
    XMFLOAT3 bladeTipLag{0.0f, 0.0f, 0.0f};
};

// Render-only history: rebuilt on equip, camera/scene changes and discontinuities.
struct BladeFireMotionState
{
    XMFLOAT3 root{};
    XMFLOAT3 tip{};
    XMFLOAT3 direction{0.0f, 1.0f, 0.0f};
    XMFLOAT3 side{1.0f, 0.0f, 0.0f};
    XMFLOAT3 rootLag{};
    XMFLOAT3 tipLag{};
    float time = 0.0f;
    int scene = -1;
    bool firstPerson = false;
    bool valid = false;
    bool touched = false;
};

struct FireVolumeConstantBuffer
{
    XMMATRIX inverseViewProjection;
    XMFLOAT4 cameraPositionTime;
    XMFLOAT4 volumePositionRadius;
    XMFLOAT4 volumeParams0; // height, intensity, extinction, desired world step
    XMFLOAT4 volumeParams1; // wind x/z, seed, max steps
    XMFLOAT4 volumeSegmentEndShape; // segment end xyz, FireVolumeShape
    XMFLOAT4 volumeCombustionParams; // smoke, emission strength, minimum world step, reserved
    XMFLOAT4 renderParams;  // width, height, inverse width, inverse height
    XMFLOAT4 bladeSide;
    XMFLOAT4 bladeRootLag;
    XMFLOAT4 bladeTipLag;
};

struct WaterConstantBuffer
{
    XMMATRIX world;
    XMMATRIX view;
    XMMATRIX projection;
    XMMATRIX inverseProjection;
    XMMATRIX reflectionViewProjection;
    XMMATRIX shipInverseWorld;
    XMFLOAT4 cameraPositionTime;
    XMFLOAT4 waterParams;
    XMFLOAT4 skyColor;
    XMFLOAT4 sunDirection;
    XMFLOAT4 sunColorIntensity;
    XMFLOAT4 waterLightingParams;
    XMFLOAT4 sunGlintParams;
    XMFLOAT4 oceanFlowParams;
    XMFLOAT4 fogColor;
    XMFLOAT4 fogParams;
    XMFLOAT4 volumeFogParams;
    XMFLOAT4 shipWakeParams0;
    XMFLOAT4 shipWakeParams1;
    XMFLOAT4 shipWakeParams2;
    XMFLOAT4 shipDisplacementParams;
    XMFLOAT4 shipHullVerticalParams;
    XMFLOAT4 shipHullContactParams0;
    XMFLOAT4 shipHullContactParams1;
    XMFLOAT4 shipHullContactRows[kPackedShipHullContactRowCount];
    XMFLOAT4 shipUpperHullContactParams0;
    XMFLOAT4 shipUpperHullContactParams1;
    XMFLOAT4 shipUpperHullContactRows[kPackedShipHullContactRowCount];
    XMFLOAT4 fixedShipHullSections[109]; // forward, half width, keel, sheer; authored mesh rows
    XMFLOAT4 waterObjectParams; // height scale, local effects, reserved, half size
    XMFLOAT4 wakeWaveMapParams;
    XMFLOAT4 waterProfileParams; // look, weather UV scale, ocean quality tier, conservative patch culling
    XMFLOAT4 waterLookWeights; // physical, cinematic, painterly, graphic
    XMFLOAT4 waterLookOptical; // slope gain, macro filtering, roughness bias, Fresnel match
    XMFLOAT4 waterLookLighting; // body, sky match, facet specular, glitter
    XMFLOAT4 waterLookAccents; // crest transmission, solar path, illustration strength, pattern scale
    XMFLOAT4 stormSwellData0;
    XMFLOAT4 stormSwellData1;
    XMFLOAT4 gerstnerWaveData0[kOceanGerstnerWaveCount];
    XMFLOAT4 gerstnerWaveData1[kOceanGerstnerWaveCount];
    XMFLOAT4 islandData[kMaxShaderWaterIslands];
    XMFLOAT4 islandShapeData[kMaxShaderWaterIslands];
    XMFLOAT4 weatherResolveParams; // cloud dry/moist coefficients, reserved
    // x: WakeFoamDebugView, y: all ship white disabled, z: historical surface foam enabled,
    // w: bits 0/1 enable hull-entry foam/wet rim; bits 2/3/4 disable crest/residual/crest-edge sea foam.
    XMFLOAT4 wakeFoamDebugParams;
    // xy: far cache centre, z: inverse extent, w: reserved.
    XMFLOAT4 rebuiltWakeMapParams;
    XMMATRIX waterLightViewProjection;
    XMFLOAT4 waterShadowParams; // strength, texel size, softness, enabled
    XMFLOAT4 waterShadowLightDirection;
    XMMATRIX underwaterReflectionViewProjection; // Reserved zeroed ABI space; no underwater pass.
    XMFLOAT4 underwaterParams; // Reserved zeroed ABI space.
    XMFLOAT4 swimmerWakeMapParams; // centre XZ, reciprocal extent, enabled
    XMFLOAT4 leviathanWaterFocus; // centre XZ, broad-wave detail radius, enabled
    XMMATRIX horizonInverseView;
    XMFLOAT4 horizonSkyParams0, horizonSkyParams1, horizonSkyParams2, horizonSkyParams3;
    XMFLOAT4 horizonSunDirectionMoon; // exact post sun direction xyz, moon illumination w
    XMFLOAT4 horizonSunColorReady; // exact post sun RGB, explicit outer-sea palette valid w
    XMFLOAT4 waterBodyColor; // linear RGB base, custom palette enabled w; append to preserve existing offsets
    XMFLOAT4 waterStylePalette[4]; // linear RGB bands; first w enables edited bands
    XMFLOAT4 paletteHorizonTint, paletteSunsetTint, paletteNightTint, paletteSunTint;
    XMFLOAT4 waterSunPathTint;
    XMFLOAT4 renderStepControls;
    XMFLOAT4 waterLodControls; // ordinary cap (0 auto), distance scale, naval reflection breakup, packed local caps
    XMFLOAT4 rainDetailParams; // ocean/puddle strength, optical height (m), radius scale
    XMFLOAT4 rainMotionParams; // ripple lifetime scale, runoff strength/speed, reserved
    XMFLOAT4 waveTuneBands, waveTuneScales, waveTuneGroups, waveTuneShape, waveTuneOptics, waveTuneSeed;
    XMFLOAT4 waveTunePreviousBands, waveTunePreviousScales, waveTunePreviousGroups, waveTunePreviousShape, waveTunePreviousOptics, waveTunePreviousSeed;
    XMFLOAT4 waveTuneTransition;
    XMFLOAT4 waveMotionRate, waveMotionOffset; // evolving-motion candidate; zero = original
    XMFLOAT4 crestTranslucencyParams, crestTranslucencyParams2; // crest-translucency candidate; zero strength = original
    XMFLOAT4 reflectionRippleParams; // ship reflection wave breakup strength; zero = original
};
static_assert(offsetof(WaterConstantBuffer,horizonInverseView)==
    offsetof(WaterConstantBuffer,leviathanWaterFocus)+sizeof(XMFLOAT4));
static_assert(offsetof(WaterConstantBuffer,rainDetailParams)==offsetof(WaterConstantBuffer,waterLodControls)+sizeof(XMFLOAT4));
static_assert(offsetof(WaterConstantBuffer,rainMotionParams)==offsetof(WaterConstantBuffer,rainDetailParams)+sizeof(XMFLOAT4));
static_assert(offsetof(WaterConstantBuffer,waveTuneBands)==offsetof(WaterConstantBuffer,rainMotionParams)+sizeof(XMFLOAT4));
static_assert(offsetof(WaterConstantBuffer,waveMotionRate)==offsetof(WaterConstantBuffer,waveTuneTransition)+sizeof(XMFLOAT4));
static_assert(offsetof(WaterConstantBuffer,crestTranslucencyParams)==offsetof(WaterConstantBuffer,waveMotionOffset)+sizeof(XMFLOAT4));
static_assert(offsetof(WaterConstantBuffer,reflectionRippleParams)==offsetof(WaterConstantBuffer,crestTranslucencyParams2)+sizeof(XMFLOAT4));
static_assert(sizeof(WaterConstantBuffer)==offsetof(WaterConstantBuffer,reflectionRippleParams)+sizeof(XMFLOAT4));


enum class WaterRenderLook : int
{
    Physical = 0,
    Cinematic,
    Painterly,
    Graphic,
    Cel,
    Woodcut,
    Ghost,
    InkWash,
    Count
};

inline constexpr int kWaterRenderLookCount = static_cast<int>(WaterRenderLook::Count);

enum class WakeFoamDebugView : int
{
    Combined = 0,
    Source,
    Churn,
    Shear,
    Filament,
    Residual,
    Age,
    Flow,
    Material,
    Height,
    Slope,
    Aeration,
    Count
};

inline constexpr int kWakeFoamDebugViewCount = static_cast<int>(WakeFoamDebugView::Count);

struct ShorelineConstantBuffer
{
    XMMATRIX world;
    XMMATRIX view;
    XMMATRIX projection;
    XMFLOAT4 cameraPositionTime;
    XMFLOAT4 shorelineParams;
    XMFLOAT4 shorelineWetParams;
    XMFLOAT4 shorelineGeometry;
    XMFLOAT4 shorelineCoastParams;
    XMFLOAT4 skyColor;
    XMFLOAT4 sunDirection;
    XMFLOAT4 sunColorIntensity;
    XMFLOAT4 fogColor;
    XMFLOAT4 fogParams;
};

struct CpuMesh
{
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    std::vector<MeshColliderBox> collisionBoxes;
    std::vector<MeshColliderTriangle> terrainTriangles;
    std::vector<EditorPrimitive> editablePrimitives;
};

namespace TownCompactVertex { struct Payload; }
namespace ReflectionBudget { struct Proxy; }
namespace PirateRenderDX11 { struct MeshLease; }
namespace TownHlod { struct Model; struct Geometry; }
namespace PirateRender { struct AuthoredAssetSourceCpu77b; }
struct AuthoredMeshSurface
{
    bool illustratedSubject = false, illustratedContour = false, portraitDetail = false;
    bool townBuilding = false;
    float baseAlpha = 0.0f; // Original authored vertex alpha, never inferred from names.
    bool townStaticZeroFlags = false; // Loader-owned immutable stream; no preparation callback.
    XMFLOAT3 localBoundsMinimum{}, localBoundsMaximum{}; // Authored asset AABB, retained for conservative town ordering.
    std::string sourceName; // Stable part ID for authored movable groups.
    std::shared_ptr<const PirateRender::AuthoredAssetSourceCpu77b> originalAsset77b;
    std::size_t originalPartOrdinal77b=static_cast<std::size_t>(-1);
    ComPtr<ID3D11Buffer> normalTangentBuffer;
    std::shared_ptr<const ShipStormRig::Surface> stormRig;
    // Actual current part indices during the synchronous sail preparation
    // callback only. The published rig surface releases this temporary owner.
    std::shared_ptr<const std::vector<std::uint32_t>> rigPreparationIndices;
    std::shared_ptr<const TownCompactVertex::Payload> townCompact; // Exact sea-view input; originals remain pinned.
    std::array<ComPtr<ID3D11ShaderResourceView>, 3> textures;
    std::array<PirateRender::WorldTextureRef, 3> worldTextures; // Authored PTEX; raw views above cover legacy overrides.
    XMFLOAT4 surface{0.78f, 0.0f, 1.0f, 0.0f};
    XMFLOAT4 emission{0.0f, 0.0f, 0.0f, 0.0f};
    float modelIndirectGain = 0;
    bool physicalLighting = false;
    bool shipTimberWeathering = false;
    bool shipRopeWeathering = false;
    bool shipBreachCutout = false; // Only the fixed player ship skin, never buildings/insets.
    bool hullWaterLightReceiver = false; // Player hull timber batch, refined by the surface mask.
    bool thinGlass = false; // Single-sheet authored window, drawn after opaque depth.
    // Optional position-only opaque shadow IB. Original vertex/index streams
    // remain authoritative for color, reflections, cutouts and gameplay.
    ComPtr<ID3D11Buffer> shadowPositionIndexBuffer;
    DXGI_FORMAT shadowPositionIndexFormat = DXGI_FORMAT_R32_UINT;
    UINT shadowPositionIndexCount = 0;
};

struct TownOccluderGeometry
{
    std::vector<MeshColliderTriangle> triangles;
    ComPtr<ID3D11Buffer> sourceVertices, sourceIndices;
};

struct RenderMesh
{
    // Selected HUD/static assets register at creation; other migrated meshes import lazily.
    mutable std::shared_ptr<PirateRenderDX11::MeshLease> renderMeshLease;
    std::shared_ptr<const TownHlod::Model> townHlod;
    std::shared_ptr<const TownHlod::Geometry> townHlodGeometry;
    std::shared_ptr<const ReflectionBudget::Proxy> reflectionProxy;
    ComPtr<ID3D11Buffer> vertexBuffer;
    ComPtr<ID3D11Buffer> indexBuffer;
    std::shared_ptr<const std::vector<MeshColliderBox>> collisionBoxes;
    std::shared_ptr<const std::vector<MeshColliderTriangle>> terrainTriangles;
    XMFLOAT3 localBoundsCenter{0.0f, 0.0f, 0.0f};
    float localBoundsMinY = 0.0f;
    float localBoundsMaxY = 0.0f;
    float localBoundsRadius = 0.0f;
    UINT vertexCount = 0;
    UINT indexCount = 0;
    DXGI_FORMAT indexFormat = DXGI_FORMAT_R16_UINT;
    std::shared_ptr<const AuthoredMeshSurface> authoredSurface;
    ShipStormRig::DrawConstants stormRig;
    // Set only by the GWALK loader after uploading its zero-sail-flag stream.
    bool goldenwakeStaticZeroSailFlags = false;
    // Optional immutable GWALK stream. indexBuffer always remains canonical.
    ComPtr<ID3D11Buffer> goldenwakePerformanceIndexBuffer;
    ComPtr<ID3D11Buffer> townLodIndexBuffer, townLodSourceIndexBuffer;
    UINT townLodIndexCount = 0;
    float townLodSourceError = 0.0f;
    std::shared_ptr<const TownOccluderGeometry> townOccluder;
    PirateRender::OriginalRenderMeshFactoryCpu originalBufferFactory{};
    // Immutable witness of the ACTUAL successful CreateRenderMesh pair.
    // Copies share ownership; later buffer overrides cannot match this pair.
    struct OriginalBufferPair
    {
        std::shared_ptr<const PirateRender::OriginalRenderMeshAllocationIdentityCpu> allocation;
        ComPtr<ID3D11Buffer> vertices,indices;
    };
    std::shared_ptr<const OriginalBufferPair> originalBufferPair;
};

inline bool OriginalRenderMeshPairMatchesFactory(const RenderMesh& mesh) noexcept
{
    const auto& pair=mesh.originalBufferPair;
    return pair && mesh.originalBufferFactory.HasAllocationIdentity() &&
        pair->allocation==mesh.originalBufferFactory.allocation && pair->vertices && pair->indices &&
        PirateRender::SameOriginalRenderMeshBufferPairCpu(pair->vertices.Get(),pair->indices.Get(),
            mesh.vertexBuffer.Get(),mesh.indexBuffer.Get());
}

struct MeshIndexBinding
{
    ID3D11Buffer* buffer;
    DXGI_FORMAT format;
};
inline MeshIndexBinding ResolveMeshIndexBinding(const RenderMesh& mesh);

struct Object
{
    RenderMesh mesh;
#include "rendering/scene/pirate_render_original_object_scalar_fields.h"
    PirateGraphics::RenderGroup graphicsGroup=PirateGraphics::RenderGroup::Scene;
    // Transient identity from the live entity's geometry emitter, never mesh colour.
    bool predatorTarget=false;
};

enum class IslandSurfaceKind : uint8_t
{
    None,
    BaseTerrain,
    Beach,
    Grass,
    Rock,
    Platform,
    Bridge,
    RuinFloor,
    CaveFloor,
    CaveWall,
    CaveCeiling,
    SceneCollider
};

struct SceneCollider
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float radius = 1.0f;
    bool box = false;
    float halfX = 1.0f;
    float halfZ = 1.0f;
    float yaw = 0.0f;
    bool door = false;
    bool landingShip = false;
    int shopIndex = -1;
    float centerY = 0.0f;
    float halfY = 999.0f;
    bool heightLimited = false;
    bool blocksActors = true;
    bool blocksShots = true;
    bool trigger = false;
    bool terrainSupport = false;
    bool authoredWalkStep = false; // Town treads retain underside/side solids, but allow step-up.
    bool ownShip = false;
    float pitch = 0.0f;
    float roll = 0.0f;
    uint32_t surfaceId = 0;
    IslandSurfaceKind surfaceKind = IslandSurfaceKind::None;
};

struct WorldShipLocalCollider
{
    XMFLOAT3 center{0.0f, 0.0f, 0.0f};
    XMFLOAT3 half{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    bool blocksActors = true;
    bool blocksShots = true;
    bool trigger = false;
    uint32_t surfaceId = 0;
};

struct SceneTerrainTriangle
{
    XMFLOAT3 a{0.0f, 0.0f, 0.0f};
    XMFLOAT3 b{0.0f, 0.0f, 0.0f};
    XMFLOAT3 c{0.0f, 0.0f, 0.0f};
    float minX = 0.0f;
    float maxX = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    XMFLOAT3 normal{0.0f, 1.0f, 0.0f};
    float normalY = 1.0f;
    uint32_t surfaceId = 0;
    bool landingShip = false;
    IslandSurfaceKind surfaceKind = IslandSurfaceKind::BaseTerrain;
};

enum class IslandSurfaceQueryMask : uint32_t
{
    None = 0,
    Walkable = 1u << 0,
    Solid = 1u << 1,
    Vegetation = 1u << 2,
    Projectile = 1u << 3,
    WeatherExposed = 1u << 4
};

constexpr IslandSurfaceQueryMask operator|(IslandSurfaceQueryMask a, IslandSurfaceQueryMask b)
{
    return static_cast<IslandSurfaceQueryMask>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

bool HasSurfaceQueryMask(IslandSurfaceQueryMask value, IslandSurfaceQueryMask required)
{
    return (static_cast<uint32_t>(value) & static_cast<uint32_t>(required)) != 0;
}

const char* IslandSurfaceKindName(IslandSurfaceKind kind)
{
    switch (kind)
    {
    case IslandSurfaceKind::BaseTerrain: return "BASE TERRAIN";
    case IslandSurfaceKind::Beach: return "BEACH";
    case IslandSurfaceKind::Grass: return "GRASS";
    case IslandSurfaceKind::Rock: return "ROCK";
    case IslandSurfaceKind::Platform: return "PLATFORM";
    case IslandSurfaceKind::Bridge: return "BRIDGE";
    case IslandSurfaceKind::RuinFloor: return "RUIN FLOOR";
    case IslandSurfaceKind::CaveFloor: return "CAVE FLOOR";
    case IslandSurfaceKind::CaveWall: return "CAVE WALL";
    case IslandSurfaceKind::CaveCeiling: return "CAVE CEILING";
    case IslandSurfaceKind::SceneCollider: return "COLLIDER";
    default: return "NONE";
    }
}

struct IslandSurfaceHit
{
    bool hit = false;
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 normal{0.0f, 1.0f, 0.0f};
    uint32_t surfaceId = 0;
    int triangleIndex = -1;
    int colliderIndex = -1;
    IslandSurfaceKind kind = IslandSurfaceKind::None;
    float slopeDegrees = 0.0f;
    bool walkable = false;
    bool solid = false;
    bool vegetationAllowed = false;
    bool receivesWeather = true;
};

struct IslandSurfaceQueryDiagnostics
{
    IslandSurfaceHit hit{};
    int triangleCount = 0;
    int colliderCount = 0;
    int boundsCandidates = 0;
    int triangleTests = 0;
    int colliderTests = 0;
};

struct CharacterSupportState
{
    bool supported = false;
    bool centerSupported = false;
    bool edgeSupport = false;
    bool steep = false;
    IslandSurfaceHit primaryHit{};
    std::array<IslandSurfaceHit, 5> probeHits{};
    XMFLOAT3 averagedNormal{0.0f, 1.0f, 0.0f};
    float supportCoverage = 0.0f;
    float heightSpread = 0.0f;
    float averagedSlopeDegrees = 0.0f;
    float resolvedGroundY = kWorldIslandFallGroundY;
    int supportedProbeCount = 0;
    int triangleCount = 0;
    int colliderCount = 0;
    int boundsCandidates = 0;
    int triangleTests = 0;
    int colliderTests = 0;
};

enum class PlayerMovementDebugMode
{
    Ground,
    Deck,
    Swimming,
    Ladder,
    Dodge,
    Grapple
};

struct PlayerMovementDebugState
{
    XMFLOAT2 rawInput{0.0f, 0.0f};
    XMFLOAT2 desiredDirection{0.0f, 0.0f};
    XMFLOAT2 actualPlanarVelocity{0.0f, 0.0f};
    XMFLOAT3 groundNormal{0.0f, 1.0f, 0.0f};
    float desiredSpeed = 0.0f;
    float actualSpeed = 0.0f;
    float acceleration = 0.0f;
    float deceleration = 0.0f;
    float groundSlopeDegrees = 0.0f;
    float supportCoverage = 0.0f;
    float frameDt = 0.0f;
    float desiredFacingYaw = 0.0f;
    float facingErrorDegrees = 0.0f;
    float turnRateDegrees = 0.0f;
    float leanPitchDegrees = 0.0f;
    float leanRollDegrees = 0.0f;
    float slopeHorizontalScale = 1.0f;
    float stepHeight = 0.0f;
    float stepForwardDistance = 0.0f;
    uint32_t surfaceId = 0;
    bool grounded = false;
    bool running = false;
    bool movingDeck = false;
    bool slopeProjected = false;
    bool stepAttempted = false;
    bool steppedUp = false;
    PlayerMovementDebugMode mode = PlayerMovementDebugMode::Ground;
};

struct SafeGroundState
{
    bool valid = false;
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    uint32_t surfaceId = 0;
    float stableTime = 0.0f;
    float age = 0.0f;
    float unsupportedTime = 0.0f;
    int recoveryCount = 0;
    int lastRecoveryReason = 0; // 0 none, 1 runtime lower bound, 2 invalid below-water walk
};

struct IslandSupportContinuityState
{
    bool valid = false;
    uint32_t surfaceId = 0;
    float groundY = kWorldIslandFallGroundY;
    float age = 0.0f;
};

enum class PlayerMode
{
    // These values select the controlling physical domain, not merely an
    // animation. DeckWalk and IslandWalk retain ownership during their normal
    // airborne phase; Swimming may be entered only at real water contact.
    ShipSteering,
    DeckWalk,
    IslandWalk,
    Swimming
};

// Keep the serialized enum layout; gameplay always selects SurfaceFloating.
enum class PlayerWaterState { SurfaceFloating, Diving };

enum class SceneKind
{
    WorldMap,
    ShipDeck,
    ActionArena
};

enum class ShipBattlePhase
{
    None,
    Sighting,
    Pursuit,
    Preparation,
    Combat,
    Boarding,
    VictoryChoice
};

enum class SeaEncounterChoice { Engage, Evade, Prepare };
enum class FireDoctrine { Balanced, AntiHull, DisableRigging, ClearDeck, HoldFire };
enum class EnemyShipTactic { Raider, Gunner, Rusher };

enum class ShipBattleReward
{
    Destroy,
    Loot
};
bool ApplyNavalVictoryReward(ShipBattleReward reward, int& itemsTaken);

enum class BroadsideSide
{
    Port,
    Starboard
};

enum class EnemyShipRole
{
    Assault,
    Support
};

enum class CannonAmmoKind
{
    Round,
    Chain,
    Grape
};

enum class ShipEncounterFaction
{
    Pirate,
    Merchant
};

enum class GameFlow
{
    MainMenu,
    Editor,
    CaptainName,
    CharacterCreator,
    OriginSelect,
    AspirationSelect,
    SeaValueSelect,
    AdventurePrioritySelect,
    KeepsakeSelect,
    Playing,
    NavalTestSetup
};

// Temporary lab configuration lives outside GameState and is never serialized.
struct NavalTestConfig
{
    int loadout = 0;
    int playerHealth = 100;
    int spawn = 0;
    int crewCount = 6;
    int crewHealth = 100;
    int crewRoles = 0;
    int hull = 100;
    int rigging = 100;
    int cannonPairs = 1;
    int ammunition = 60;
    int materials = 30;
    int enemyCount = 1;
    int enemyTier = 1;
    int enemyTactic = 1;
    int enemyHull = 100;
    int enemyCannons = -1; // Mixed armed / unarmed boarding ships.
    int enemyGuards = 3;
    int enemyWindMage = 0; // Replaces one guard; lab opt-in.
    int boardingAssist = 1;
    int enemyRigging = 100;
    int overboardCrew = 0;
    int seed = 909;
    int distance = 80;
    int side = 0;
    int heading = 0;
    int weather = 1;
    int invulnerable = 0;
    int infiniteSupplies = 0;
    int diagnostics = 1;
    int initialBreaches = 0; // Repair-check preset; shown in the setup summary.
    int playerShipKind = 0;
    int enemyShipKind = 0;
};

NavalTestConfig g_navalTestConfig;
NavalTestConfig g_navalTestRunConfig;
bool g_navalTestActive = false;
bool g_windLabEnabled = false; // Isolated wind session; cleared with naval test isolation.
bool g_navalTestFinished = false;
// Gameplay capability is separate from laboratory isolation/cheats/saves.
// Formal activation is owned by the voyage entry, never by a test preset.
bool g_navalVoyageActive = false;
void ClearFormalNavalSession();
void BeginFormalNavalSession();
void EnsureFormalNavalCombatActors();
void BeginFormalNavalReturn();
bool CanCompleteFormalNavalSession();
PirateProgression::EncounterResolved CurrentFormalNavalOutcome(PirateProgression::EncounterOutcome outcome);
bool NavalRuntimeActive() { return g_navalTestActive || g_navalVoyageActive; }
bool NavalRuntimeFinished() { return g_navalTestActive && g_navalTestFinished; }
enum class NavalTestStage { Battle, Returning, Disengaging, WatchingSink };
NavalTestStage g_navalTestStage = NavalTestStage::Battle;
XMFLOAT3 g_navalDisengageStart{};
float g_navalDisengageStableTime = 0.0f;
void BeginNavalTestReturn();

int g_navalTestPage = 0;
int g_navalTestSelection = 0;
void FinishNavalTest(const wchar_t* message);
void UpdateNavalTestSession(float dt);
bool NavalCannonReady(uint64_t stationId);
int NavalReadyCannonCount(BroadsideSide side);
int NavalStaffedCannonCount(BroadsideSide side);
void ConsumeNavalCannonLoad(uint64_t stationId);

// Golden-slice regression data is deliberately deterministic.  These values
// describe the one hand-authored route used by the VS-0..VS-7 acceptance
// passes; they are not a generic quest-generation API.
constexpr uint32_t kGoldenSliceWorldSeed = 0x00C0FFEEu;
constexpr int kGoldenSliceHomePortGridX = 0;
constexpr int kGoldenSliceHomePortGridZ = -1;

enum class GoldenSliceCheckpoint
{
    HomePort,
    BanditIslandApproach,
    BanditCamp,
    ReturnHome,
    Count
};


struct GoldenSliceDebugState
{
    GoldenSliceCheckpoint preparedCheckpoint = GoldenSliceCheckpoint::HomePort;
    std::array<bool, static_cast<size_t>(GoldenSliceCheckpoint::Count)> reached{};
    float runElapsedSeconds = 0.0f;
    float checkpointElapsedSeconds = 0.0f;
    int prepareCount = 0;
};

enum class NarrativeSpeakerKind
{
    None,
    Self,
    Crew,
    Merchant,
    HarborGuide,
    NoticeBoard,
};

enum class NarrativeAction
{
    None,
    Close,
    OpenShop,
    AskCrewStatus,
    AskCrewWork,
    AcceptOnboardingTraining,
    SkipOnboardingTraining,
    BeginOnboardingBasicAttack,
    BeginOnboardingMaraSparring,
    AcceptFirstContract,
    TurnInFirstContract,
    AcceptStandardCourier,
    AcceptPriorityCourier,
};

struct NarrativeOption
{
    char text[64]{};
    NarrativeAction action = NarrativeAction::None;
};

struct NarrativeState
{
    bool open = false;
    // A dialogue opened with E must wait for that physical press to be
    // released before E/Space/Enter can confirm an option. This also keeps a
    // held confirm key from advancing several dialogue stages via key repeat.
    bool confirmationInputArmed = true;
    NarrativeSpeakerKind speakerKind = NarrativeSpeakerKind::None;
    int subjectIndex = -1;
    int stage = 0;
    char speaker[32]{};
    char text[192]{};
    std::array<NarrativeOption, 3> options{};
    int optionCount = 0;
    int selection = 0;
};

// Thin orchestration state for the B1 opening. Dialogue, actors, combat,
// training targets and objectives remain owned by their existing systems.
enum class OnboardingPhase
{
    Arrival,
    TrainingOffered,
    EscortingToYard,
    BasicAttack,
    Defense,
    Sparring,
    NoticeBoard,
    ContractReady,
    SeaApproach
};

enum OnboardingObjectiveFlag : uint32_t
{
    OnboardingOpeningPlayed = 1u << 0,
    OnboardingBasicAttackCompleted = 1u << 1,
    OnboardingDefenseCompleted = 1u << 2,
    OnboardingSparringCompleted = 1u << 3,
    OnboardingTrainingCompleted = 1u << 4,
    OnboardingTrainingSkipped = 1u << 5,
    OnboardingTrainingAccepted = 1u << 6,
    OnboardingGuideInitialized = 1u << 7,
    OnboardingTrainingYardReached = 1u << 8,
    OnboardingSparringWon = 1u << 9,
    OnboardingSparringLost = 1u << 10,
    OnboardingNoticeBoardRead = 1u << 11,
};

struct OnboardingRuntime
{
    OnboardingPhase phase = OnboardingPhase::SeaApproach;
    uint32_t objectiveFlags = 0;
    int escortWaypoint = 0;
    float elapsedSeconds = 0.0f;
    XMFLOAT3 guidePosition{};
    float guideYaw = kPi;
    bool guideMoving = false;
};

const char* OnboardingPhaseName(OnboardingPhase phase)
{
    switch (phase)
    {
    case OnboardingPhase::Arrival: return "ARRIVAL";
    case OnboardingPhase::TrainingOffered: return "TRAINING OFFERED";
    case OnboardingPhase::EscortingToYard: return "FOLLOW MARA";
    case OnboardingPhase::BasicAttack: return "BASIC ATTACK";
    case OnboardingPhase::Defense: return "DEFENSE";
    case OnboardingPhase::Sparring: return "SPARRING";
    case OnboardingPhase::NoticeBoard: return "NOTICE BOARD";
    case OnboardingPhase::ContractReady: return "CONTRACT READY";
    case OnboardingPhase::SeaApproach: return "GOLDENWAKE APPROACH";
    default: return "UNKNOWN";
    }
}

enum class FirstContractPhase
{
    Offered,
    Accepted,
    AtBanditIsland,
    TrophyRecovered,
    ReturnToGuide,
    Completed
};

enum FirstContractObjectiveFlag : uint32_t
{
    FirstContractBanditsDefeated = 1u << 0,
    FirstContractTrophySecured = 1u << 1,
    FirstContractRaftBoarded = 1u << 2,
    FirstContractHelmTaken = 1u << 3,
    FirstContractChartOpened = 1u << 4,
    FirstContractB2CoastReached = 1u << 5,
    FirstContractB2RaftStopped = 1u << 6,
    FirstContractB2HelmLeft = 1u << 7,
    FirstContractReturnRaftBoarded = 1u << 8,
    FirstContractReturnHelmTaken = 1u << 9,
    FirstContractReturnChartOpened = 1u << 10,
    FirstContractB1CoastReached = 1u << 11,
    FirstContractB1RaftStopped = 1u << 12,
    FirstContractB1HelmLeft = 1u << 13,
};

struct FirstContractRuntime
{
    FirstContractPhase phase = FirstContractPhase::Offered;
    uint32_t objectiveFlags = 0;
    bool rewardClaimed = false;
    bool destinationHintEnabled = true;
    float elapsedSeconds = 0.0f;
    float completionDisplayTimer = 0.0f;
};

enum class SideQuestId : int
{
    DreadcrownHunt,
    BlackfinRaiders,
    VerdantFog,
    CoconutOrder,
    PriorityCourier,
    TownCourier,
    Count
};

enum class SideQuestStatus : int
{
    Available,
    Active,
    ReadyToTurnIn,
    Completed
};

constexpr int kSideQuestCount = static_cast<int>(SideQuestId::Count);

struct SideQuestDefinition
{
    SideQuestId id = SideQuestId::DreadcrownHunt;
    const char* title = "";
    const char* summary = "";
    const char* objective = "";
    int stars = 1;
    int rewardGold = 0;
    int rewardExperience = 0;
    int requiredProgress = 1;
    int targetGridX = 0;
    int targetGridZ = 0;
};

constexpr std::array<SideQuestDefinition, kSideQuestCount> kSideQuestDefinitions{{
    {SideQuestId::DreadcrownHunt, "THE MONSTER OF DREADCROWN", "ENTER DREADCROWN FORT AND SLAY THE MYSTERIOUS TROLL.", "DEFEAT THE DREADCROWN TROLL", 5, 600, 500, 1, 5, 2},
    {SideQuestId::BlackfinRaiders, "BLACKFIN PIRATE CLEANUP", "EXPLORE BLACKFIN ATOLL AND ELIMINATE THE PIRATE CREW.", "DEFEAT THE BLACKFIN PIRATES", 2, 180, 150, 4, -2, -3},
    {SideQuestId::VerdantFog, "FOG OVER VERDANT KEY", "A STRANGE FOG HAS SWALLOWED VERDANT KEY. FIND ITS SOURCE.", "DEFEAT THE SEA WITCH AND TIDE MUTANTS", 3, 320, 260, 4, 1, 5},
    {SideQuestId::CoconutOrder, "FIVE COCONUTS", "THE HARBOR KITCHEN NEEDS FIVE FRESH COCONUTS.", "BRING 5 COCONUTS TO THE NOTICE BOARD", 1, 60, 50, 5, 0, -1},
    {SideQuestId::PriorityCourier, "SEALED PRIORITY CARGO", "A HARBOR FACTOR NEEDS A LOCKED CHEST DELIVERED TO A DISTANT CONTACT.", "DELIVER THE LOCKED CHEST TO THE HARBOR CONTACT", 4, 420, 260, 1, 5, -4},
    {SideQuestId::TownCourier, "HARBOR COURIER", "DELIVER A SEALED PARCEL TO A CONTACT IN ANOTHER TOWN.", "DELIVER THE PARCEL TO THE HARBOR CONTACT", 1, 140, 100, 1, 3, -2},
}};

struct SideQuestRuntime
{
    SideQuestStatus status = SideQuestStatus::Available;
    int progress = 0;
    int targetGridX = 0;
    int targetGridZ = 0;
    int stars = 1;
    float deliveryDistanceSailed = 0.0f;
    bool deliveryEncounterTriggered = false;
    float localWeatherStrength = 0.0f;
    bool localWeatherDissipating = false;
};

struct QuestBoardRuntime
{
    bool open = false;
    bool confirmationInputArmed = true;
    int selection = 0; // 0 is the main contract; side quests begin at 1.
    int trackedSideQuest = -1;
    std::array<SideQuestRuntime, kSideQuestCount> sideQuests{};
};

constexpr float kQuestBoardLeft = 0.055f;
constexpr float kQuestBoardTop = 0.055f;
constexpr float kQuestBoardWidth = 0.890f;
constexpr float kQuestBoardHeight = 0.890f;
constexpr float kQuestBoardListLeft = 0.082f;
constexpr float kQuestBoardListTop = 0.178f;
constexpr float kQuestBoardListWidth = 0.382f;
constexpr float kQuestBoardRowHeight = 0.082f;
constexpr float kQuestBoardRowStep = 0.094f;
constexpr float kQuestBoardTrackLeft = 0.674f;
constexpr float kQuestBoardTrackTop = 0.790f;
constexpr float kQuestBoardActionLeft = 0.674f;
constexpr float kQuestBoardActionTop = 0.850f;
constexpr float kQuestBoardButtonWidth = 0.220f;
constexpr float kQuestBoardButtonHeight = 0.046f;

const SideQuestDefinition& SideQuestDef(SideQuestId id)
{
    return kSideQuestDefinitions[static_cast<size_t>(std::clamp(
        static_cast<int>(id),
        0,
        kSideQuestCount - 1))];
}

bool IsCourierSideQuest(SideQuestId id)
{
    return id == SideQuestId::PriorityCourier || id == SideQuestId::TownCourier;
}

const char* SideQuestStatusName(SideQuestStatus status)
{
    switch (status)
    {
    case SideQuestStatus::Available: return "QUEST AVAILABLE";
    case SideQuestStatus::Active: return "QUEST ACTIVE";
    case SideQuestStatus::ReadyToTurnIn: return "READY TO TURN IN";
    case SideQuestStatus::Completed: return "COMPLETED";
    default: return "QUEST AVAILABLE";
    }
}

const char* FirstContractPhaseName(FirstContractPhase phase)
{
    switch (phase)
    {
    case FirstContractPhase::Offered: return "OFFERED";
    case FirstContractPhase::Accepted: return "SAIL TO GULLHOOK ISLE";
    case FirstContractPhase::AtBanditIsland: return "CLEAR THE BANDIT CAMP";
    case FirstContractPhase::TrophyRecovered: return "TROPHY RECOVERED";
    case FirstContractPhase::ReturnToGuide: return "RETURN TO GOLDENWAKE";
    case FirstContractPhase::Completed: return "COMPLETED";
    default: return "UNKNOWN";
    }
}



enum class EditorTarget
{
    EnemyShip,
    Captain,
    Crew,
    Cannon,
    FoodBarrel,
    RumBarrel,
    RepairCrate,
    Treasure,
    MeleeWeapon,
    RangedWeapon,
    Fire,
    Smoke,
    HitSpark,
    Projectile,
    SeaFog,
    Rain,
    Lantern,
    ShipLadderAccess,
    LandingRampAccess,
    TownIsland,
    WildIsland,
    Count
};



struct EditorTweak
{
    float size = 1.0f;
    XMFLOAT3 shape{1.0f, 1.0f, 1.0f};
    XMFLOAT3 route{1.0f, 1.0f, 1.0f};
};

struct EditorModel
{
    bool overridden = false;
    std::vector<EditorPrimitive> primitives;
};

struct EditorAccessSettings
{
    XMFLOAT3 shipLadderOffset{0.0f, 0.0f, 0.0f};
    float shipLadderRadius = 0.44f;
    float landingRampTopX = kLandingRampTopLocalX;
    float landingRampBottomX = kLandingRampBottomLocalX;
    float landingRampCenterZ = kLandingRampLocalZ;
    float landingRampWidth = kLandingRampGapForwardZ - kLandingRampGapBackZ;
    float landingRampMargin = 0.18f;
    float landingRampTopHandoffBackX = 2.88f;
};



enum class CrewJob
{
    Sailor,
    Gunner,
    Cook,
    Fisher,
    Carpenter,
    Doctor,
    Cleaner
};

enum class CrewWorkPriority
{
    Auto,
    Cannon,
    Cooking,
    Fishing,
    Repair,
    Care,
    Cleaning,
    Watch
};

enum class CrewCommand
{
    Follow,
    Hold,
    Board
};

enum class CrewCommandSquad
{
    All,
    Boarders,
    Guard
};

enum class CrewBehaviorState
{
    FreeAction,
    Follow
};

enum class SkillKind
{
    WeightyStrike,
    StrongBody,
    Cartography,
    EagleEye,
    DeadEye,
    Sailor,
    FirstAid,
    Medicine,
    Fishing,
    Repair,
    Count
};

enum class WeaponSkillId
{
    Unarmed,
    LightBlade,
    Cutlass,
    Axe,
    Long,
    Handgun,
    LongGun,
    Bow,
    Count
};

constexpr int kWeaponSkillCount = static_cast<int>(WeaponSkillId::Count);

struct WeaponSkillProgress
{
    int level = 0;
    float experience = 0.0f;
    int successfulActions = 0;
};

enum class PlayerWeaponAction
{
    Normal,
    ExecutionStrike,
    CutlassCounterSlash,
    CutlassTurningGuard,
    CutlassSpinFinisher,
    CutlassCharge,
    CutlassWaveFinisher,
    AxeHeavyChop,
    AxeHeavyFollowup,
    AxeExecutionChop,
    AxeUppercut,
    AxeWhirlwind,
    LightSpecialThrust,
    LightTurningCut,
    LightSideCut,
    LightPassThrough,
    LightDodgeFlurry,
    UnarmedPush,
    UnarmedKnee,
    UnarmedElbow,
    UnarmedThrow,
    UnarmedFinisher,
    LongBraceThrust,
    LongSweep,
    LongRetreatThrust,
    LongPiercingRush
};

// Stable extension points for authored firearm techniques.  Normal is the
// existing shot; the level slots stay inert until a concrete action definition
// and input transition are added.
enum class PlayerRangedAction
{
    Normal,
    HandgunLevel1,
    HandgunLevel4,
    HandgunLevel7,
    HandgunLevel10,
    LongGunLevel1,
    LongGunLevel4,
    LongGunLevel7,
    LongGunLevel10,
    BowLevel1,
    BowLevel4,
    BowLevel7,
    BowLevel10
};

enum class DeckHazardKind
{
    Fire,
    Smoke
};

enum class ShipStationKind
{
    FoodBarrel,
    RumBarrel,
    FishingRod,
    RepairCrate,
    Cannon,
    Sail,
    Engine,
    Rudder,
    Hammock,
    Galley,
    WashTub,
    MedicineChest,
    Anchor,
    Ballast,
    CargoHold,
    ArmorPlate,
    StorageChest,
    Count
};

constexpr int kShipStationKindCount = static_cast<int>(ShipStationKind::Count);


enum class ShipArea
{
    Deck,
    Interior
};


enum class ShipHullClass
{
    Sloop,
    Brig,
    Frigate,
    Galleon
};

enum class IslandKind
{
    Wild,
    Town
};

enum class IslandPrefabKind
{
    TownHarbor,
    RaiderCamp,
    WildlifeAtoll,
    TribeLagoon,
    BossFort,
    TownMarket,
    TownCrossroads,
    TownTerraces,
    CursedWreck
};

enum class IslandSizeKind
{
    Small,
    Medium,
    Large
};

enum class WildIslandFlavor
{
    EnemyCamp,
    Wildlife,
    Tribe,
    Haunted
};

// Natural ecology is deliberately independent from settlement/gameplay flavor.
// Every island owns exactly one ecosystem; buildings, clothing, and production
// will consume the affinity hooks below as later content layers.
enum class IslandEcosystem
{
    TropicalMeadow,
    PalmJungle,
    DryScrub,
    MangroveWetland,
    RockyHighland,
    StormCoast,
    Count
};

enum class EcosystemArchitectureAffinity
{
    OpenTropical,
    DenseTropical,
    HotDry,
    Wetland,
    Highland,
    StormHardened
};

enum class EcosystemClothingAffinity
{
    LightField,
    HumidForest,
    HotDry,
    WetWeather,
    Highland,
    StormWeather
};

enum class EcosystemProductionAffinity
{
    Fertile,
    Timber,
    Dryland,
    Wetland,
    Mineral,
    Maritime
};

struct IslandEcosystemProfile
{
    const char* name = "TROPICAL MEADOW";
    XMFLOAT3 inlandLow{0.15f, 0.48f, 0.18f};
    XMFLOAT3 inlandMid{0.32f, 0.54f, 0.25f};
    XMFLOAT3 inlandHigh{0.24f, 0.27f, 0.22f};
    XMFLOAT3 beach{0.80f, 0.70f, 0.42f};
    XMFLOAT3 submerged{0.49f, 0.43f, 0.29f};
    XMFLOAT3 foundation{0.22f, 0.24f, 0.20f};
    float palmDensity = 1.0f;
    float palmScale = 1.0f;
    float moisture = 0.5f;
    float rockiness = 0.2f;
    EcosystemArchitectureAffinity architecture = EcosystemArchitectureAffinity::OpenTropical;
    EcosystemClothingAffinity clothing = EcosystemClothingAffinity::LightField;
    EcosystemProductionAffinity production = EcosystemProductionAffinity::Fertile;
};

inline IslandEcosystemProfile IslandEcosystemProfileFor(IslandEcosystem ecosystem)
{
    switch (ecosystem)
    {
    case IslandEcosystem::PalmJungle:
        return {
            "PALM JUNGLE",
            {0.070f, 0.315f, 0.105f}, {0.125f, 0.405f, 0.145f}, {0.145f, 0.245f, 0.160f},
            {0.72f, 0.64f, 0.39f}, {0.37f, 0.39f, 0.25f}, {0.16f, 0.22f, 0.16f},
            1.65f, 1.12f, 0.82f, 0.12f,
            EcosystemArchitectureAffinity::DenseTropical,
            EcosystemClothingAffinity::HumidForest,
            EcosystemProductionAffinity::Timber};
    case IslandEcosystem::DryScrub:
        return {
            "DRY SCRUB",
            {0.32f, 0.34f, 0.13f}, {0.46f, 0.43f, 0.19f}, {0.34f, 0.30f, 0.21f},
            {0.82f, 0.68f, 0.39f}, {0.50f, 0.41f, 0.27f}, {0.29f, 0.25f, 0.20f},
            0.42f, 0.92f, 0.20f, 0.36f,
            EcosystemArchitectureAffinity::HotDry,
            EcosystemClothingAffinity::HotDry,
            EcosystemProductionAffinity::Dryland};
    case IslandEcosystem::MangroveWetland:
        return {
            "MANGROVE WETLAND",
            {0.075f, 0.285f, 0.150f}, {0.135f, 0.375f, 0.205f}, {0.155f, 0.235f, 0.185f},
            {0.53f, 0.51f, 0.31f}, {0.25f, 0.34f, 0.27f}, {0.12f, 0.20f, 0.17f},
            1.22f, 0.96f, 0.96f, 0.08f,
            EcosystemArchitectureAffinity::Wetland,
            EcosystemClothingAffinity::WetWeather,
            EcosystemProductionAffinity::Wetland};
    case IslandEcosystem::RockyHighland:
        return {
            "ROCKY HIGHLAND",
            {0.19f, 0.33f, 0.16f}, {0.29f, 0.39f, 0.22f}, {0.32f, 0.34f, 0.31f},
            {0.73f, 0.65f, 0.43f}, {0.39f, 0.39f, 0.33f}, {0.29f, 0.31f, 0.29f},
            0.48f, 0.94f, 0.42f, 0.92f,
            EcosystemArchitectureAffinity::Highland,
            EcosystemClothingAffinity::Highland,
            EcosystemProductionAffinity::Mineral};
    case IslandEcosystem::StormCoast:
        return {
            "STORM COAST",
            {0.18f, 0.34f, 0.20f}, {0.28f, 0.42f, 0.27f}, {0.27f, 0.31f, 0.30f},
            {0.66f, 0.61f, 0.43f}, {0.31f, 0.37f, 0.34f}, {0.24f, 0.29f, 0.28f},
            0.58f, 0.90f, 0.68f, 0.68f,
            EcosystemArchitectureAffinity::StormHardened,
            EcosystemClothingAffinity::StormWeather,
            EcosystemProductionAffinity::Maritime};
    case IslandEcosystem::TropicalMeadow:
    case IslandEcosystem::Count:
    default:
        return {
            "TROPICAL MEADOW",
            {0.15f, 0.48f, 0.18f}, {0.32f, 0.54f, 0.25f}, {0.24f, 0.27f, 0.22f},
            {0.80f, 0.70f, 0.42f}, {0.49f, 0.43f, 0.29f}, {0.22f, 0.24f, 0.20f},
            0.82f, 1.0f, 0.56f, 0.18f,
            EcosystemArchitectureAffinity::OpenTropical,
            EcosystemClothingAffinity::LightField,
            EcosystemProductionAffinity::Fertile};
    }
}

inline const char* IslandEcosystemName(IslandEcosystem ecosystem)
{
    return IslandEcosystemProfileFor(ecosystem).name;
}

enum class TownSize
{
    Small,
    Medium,
    Large
};

enum class ShopKind
{
    Melee,
    Ranged,
    Tavern,
    General,
    Shipyard,
    Food,
    Trinket,
    Bookstore
};

struct IslandResourceNode
{
    uint64_t siteId = 0; // Nonzero: persistent generated herb site; position is world-space.
    XMFLOAT3 position{0.0f, 0.05f, 0.0f};
    int itemIndex = -1;
    int charges = 0;
    bool collected = false;
};

struct IslandTownShopPlacement
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float yaw = kPi;
    float scale = 1.0f;
};

struct IslandTownLayout
{
    IslandPrefabKind prefabKind = IslandPrefabKind::TownHarbor;
    XMFLOAT3 plazaCenter{0.0f, 0.0f, 0.0f};
    XMFLOAT2 plazaHalf{10.0f, 7.0f};
    XMFLOAT3 roadA{0.0f, 0.0f, -18.0f};
    XMFLOAT3 roadB{0.0f, 0.0f, 24.0f};
    XMFLOAT3 sideRoadA{-16.0f, 0.0f, 4.0f};
    XMFLOAT3 sideRoadB{16.0f, 0.0f, 4.0f};
    XMFLOAT3 treasureLocal{0.0f, 0.0f, 26.0f};
    float roadHalfWidth = 2.7f;
    float sideRoadHalfWidth = 2.2f;
    std::array<IslandTownShopPlacement, 6> shops{};
};

struct Island
{
    uint64_t stableIslandId = 0; // Assigned by an actual layout provider, never a vector index.
    uint32_t placeGenerationVersion = 0;
    int explorationTemplate = -1;
    float explorationBaseRadius = 0;
    PirateExploration::Island explorationLayout{}; // Reconstructed before publishing a loaded world.
    XMFLOAT3 position;
    float radius = 10.0f;
    int gridX = 0;
    int gridZ = 0;
    int tier = 1;
    uint32_t seed = 0;
    bool visited = false;
    bool charted = false;
    bool boss = false;
    bool banditCamp = false;
    IslandKind kind = IslandKind::Wild;
    IslandPrefabKind prefabKind = IslandPrefabKind::RaiderCamp;
    IslandSizeKind sizeKind = IslandSizeKind::Medium;
    WildIslandFlavor flavor = WildIslandFlavor::EnemyCamp;
    IslandEcosystem ecosystem = IslandEcosystem::TropicalMeadow;
    TownSize townSize = TownSize::Small;
    std::array<ShopKind, 6> shops{};
    int shopCount = 0;
    std::array<IslandResourceNode, kMaxIslandResourceNodes> resources{};
    int resourceCount = 0;
    uint32_t destroyedBarrelMask = 0;
};

inline bool IsFormalExplorationIsland(const Island& island) { return island.stableIslandId!=0; }
inline const PirateExploration::Island& ExplorationDescriptor(const Island& island) { return island.explorationLayout; }
inline float WorldIslandStreamDistanceSq(const Island& island,const XMFLOAT3& focus)
{
    const float dx=focus.x-island.position.x,dz=focus.z-island.position.z;
    if(!IsFormalExplorationIsland(island))return dx*dx+dz*dz;
    const float d=std::max(0.f,std::hypot(dx,dz)-island.radius*1.32f);
    return d*d;
}

struct IslandBaselineSample
{
    int gridX = 0;
    int gridZ = 0;
    const char* label = "";
};

constexpr int kFirstContractIslandGridX = 0;
constexpr int kFirstContractIslandGridZ = 1;
constexpr int kShipwreckSliceIslandGridX = 1;
constexpr int kShipwreckSliceIslandGridZ = 0;
// The temporary model-comparison islands were useful during asset selection,
// but they read as duplicated test content beside a new voyage. Keep the
// tooling code available while excluding those islands from the demo world.
constexpr bool kEnableBirthModelShowcaseIslands = false;
constexpr std::array<std::pair<int, int>, 3> kBirthModelShowcaseIslandCells{{
    {-1, 0},
    {1, -1},
    {-1, -1},
}};

int BirthModelShowcaseIslandIndex(const Island& island)
{
    if (!kEnableBirthModelShowcaseIslands)
    {
        return -1;
    }
    for (size_t i = 0; i < kBirthModelShowcaseIslandCells.size(); ++i)
    {
        const auto& cell = kBirthModelShowcaseIslandCells[i];
        if (island.gridX == cell.first && island.gridZ == cell.second)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool IsBirthModelShowcaseIsland(const Island& island)
{
    return BirthModelShowcaseIslandIndex(island) >= 0;
}
static_assert(
    kShipwreckSliceIslandGridX != kFirstContractIslandGridX ||
        kShipwreckSliceIslandGridZ != kFirstContractIslandGridZ,
    "B3 shipwreck island must not replace the first-contract island.");
static_assert(
    kShipwreckSliceIslandGridX != 0 || kShipwreckSliceIslandGridZ != 0,
    "B3 shipwreck island must not occupy the starting grid.");

constexpr std::array<IslandBaselineSample, 6> kIslandBaselineSamples{{
    {0, -1, "GOLDENWAKE HARBOR"},
    {kFirstContractIslandGridX, kFirstContractIslandGridZ, "GULLHOOK ISLE"},
    {kShipwreckSliceIslandGridX, kShipwreckSliceIslandGridZ, "STORMGLASS CAY"},
    {-3, 1, "WESTWIND KEY"},
    {5, 2, "DREADCROWN FORT"},
    {2, -6, "FARWATCH ISLE"},
}};

int IslandBaselineSampleIndex(int gridX, int gridZ)
{
    for (int i = 0; i < static_cast<int>(kIslandBaselineSamples.size()); ++i)
    {
        const IslandBaselineSample& sample = kIslandBaselineSamples[static_cast<size_t>(i)];
        if (sample.gridX == gridX && sample.gridZ == gridZ)
        {
            return i;
        }
    }
    return -1;
}

bool IsShipwreckSliceIsland(const Island& island)
{
    return island.gridX == kShipwreckSliceIslandGridX &&
        island.gridZ == kShipwreckSliceIslandGridZ;
}

float IslandCoastProfile(const Island& island)
{
    if (island.kind == IslandKind::Town)
    {
        return 1.0f; // Harbor sector around the established southern dock/landing side.
    }
    if (IsShipwreckSliceIsland(island))
    {
        return 2.0f;
    }
    if (island.boss || island.prefabKind == IslandPrefabKind::BossFort)
    {
        return 3.0f;
    }
    if (island.prefabKind == IslandPrefabKind::WildlifeAtoll)
    {
        return 4.0f;
    }
    if (island.prefabKind == IslandPrefabKind::TribeLagoon)
    {
        return 5.0f;
    }
    if (island.prefabKind == IslandPrefabKind::CursedWreck)
    {
        return 6.0f;
    }
    return 0.0f;
}

XMFLOAT3 ShipwreckLandingLocal(const Island& island)
{
    return {0.0f, 0.0f, -island.radius * 0.66f};
}

XMFLOAT3 ShipwreckWreckLocal(const Island& island)
{
    return {-island.radius * 0.17f, 0.0f, island.radius * 0.16f};
}

XMFLOAT3 ShipwreckCampLocal(const Island& island)
{
    return {island.radius * 0.22f, 0.0f, island.radius * 0.38f};
}

XMFLOAT3 ShipwreckRewardLocal(const Island& island)
{
    return {-island.radius * 0.08f, 0.0f, island.radius * 0.66f};
}

XMFLOAT3 ShipwreckResourceBranchLocal(const Island& island)
{
    return {-island.radius * 0.50f, 0.0f, island.radius * 0.06f};
}

XMFLOAT3 ShipwreckShortcutLocal(const Island& island)
{
    return {island.radius * 0.46f, 0.0f, -island.radius * 0.10f};
}

struct Captain
{
    XMFLOAT3 position;
    int hull = 100;
    int requiredInfamy = 0;
    int tier = 1;
    bool defeated = false;
    float yaw = 0.0f;
    float reload = 1.5f;
    const wchar_t* name = L"";
};

struct PirateGrid
{
    int gridX = 0;
    int gridZ = 0;
    int tier = 1;
    bool defeated = false;
    uint32_t seed = 0;
    XMFLOAT3 worldPosition{0.0f, 0.0f, 0.0f};
    bool worldPositionInitialized = false;
    bool alerted = false;
    float alertTimer = 0.0f;
    float reload = 1.8f;
};

struct ShipEncounterSpec
{
    uint32_t seed = 0;
    int tier = 1;
    int enemyCount = 1;
    int namedCaptainIndex = -1;
    float openingDistance = 96.0f;
    bool forced = false;
    ShipEncounterFaction faction = ShipEncounterFaction::Pirate;
};

struct SeaEncounterDirectorState
{
    float riskDistance = 0.0f;
    float nextEncounterDistance = 1900.0f;
    float protectionDistance = 600.0f;
    uint32_t rngState = 0;
    uint32_t encounterSerial = 0;
    ShipEncounterSpec pending;
    float sightingTimer = 0.0f;
    float sightingDuration = 12.0f;
    float escapeHoldTimer = 0.0f;
    float preparationTimer = 0.0f;
    bool choiceOpen = false;
};

struct NamedCaptainProgress
{
    int tier = 1;
    int requiredInfamy = 0;
    bool unlocked = false;
    bool defeated = false;
    uint32_t encounterCount = 0;
};

struct BroadsideRuntime
{
    float reload = 0.0f;
    float salvoTimer = 0.0f;
    int pendingShots = 0;
    int targetEnemyIndex = -1;
    CannonAmmoKind loadedAmmo = CannonAmmoKind::Round;
};

struct CharacterAppearance
{
    int hat = 0;
    int beard = 0;
    int shirt = 0;
    int pants = 0;
};

struct CrewStats
{
    int sailors = 3;
    int gunners = 1;
    int swordplay = 1;
    int navigation = 1;
    int morale = 5;
};

struct CrewMember
{
    char name[24]{};
    char bio[96]{};
    CharacterAppearance appearance;
    CrewJob job = CrewJob::Sailor;
    CrewWorkPriority workPriority = CrewWorkPriority::Auto;
    bool followCombat = true;
    bool aboardShip = true;
    bool returningToShip = false;
    bool needsTownRecovery = false; // Severe naval injury; roster/equipment remain owned.
    int level = 1;
    int statPoints = 1;
    int strength = 3;
    int vitality = 3;
    int agility = 3;
    int cunning = 3;
    int luck = 3;
    float hunger = 1.0f;
    float morale = 1.0f;
    int health = 35;
    int maxHealth = 35;
    float workTimer = 0.0f;
    float needTimer = 0.0f;
    float recoveryTimer = 0.0f;
    float returnTimer = 0.0f;
    float bookStudyTimer = 0.0f;
    float skillPracticeTimer = 0.0f;
    float fatigue = 0.0f;
    float deckMoveAnim = 0.0f;
    float deckYaw = 0.0f;
    bool deckMoving = false;
    bool deckClimbingLadder = false;
    ShipArea deckLadderTargetArea = ShipArea::Deck;
    int bookCharges = 0;
    std::array<int, kSkillCount> skills{};
};

// Longer naval exchanges leave time to close, handle lines and board.
constexpr int kNavalHullDurabilityMultiplier = 3;
constexpr int kFixedPlayerCannonMountCount = 4;
constexpr int kFixedPlayerShipMaxHull = 175 * kNavalHullDurabilityMultiplier;
constexpr float kNavalCannonGravity = 6.0f;
constexpr float kNavalCannonLifetime = 8.0f;

struct ShipStats
{
    ShipHullClass hullClass = ShipHullClass::Brig;
    int hull = kFixedPlayerShipMaxHull;
    int maxHull = kFixedPlayerShipMaxHull;
    int cannons = 0;
    int gold = 20;
    int food = 12;
    int rum = 4;
    int fish = 0;
    int fuel = 12;
    int cargoLots = 0;
    int roundShot = 0;
    int chainShot = 0;
    int grapeShot = 0;
    int infamy = 0;
    float cleanliness = 1.0f;
};

struct ShipStation
{
    uint64_t stableId = 0;
    ShipStationKind kind = ShipStationKind::FoodBarrel;
    ShipArea area = ShipArea::Deck;
    XMFLOAT3 position{0.0f, kDeckGroundY, 0.0f};
    float yaw = 0.0f;
    float cooldown = 0.0f;
    float sailOpenAmount = 1.0f;
    float targetSailOpenAmount = 1.0f;
    bool builtIn = false;
    // Runtime mount cooldown survives captain/crew hand-offs; a fresh mount is ready.
    float cannonCooldownRemaining = 0.0f;
    bool cannonLoaded = false; // Warship battery: one committed load per physical gun.
    bool manualCannonHandOff = false;
};

extern bool g_playerCannonInteractHeld;
bool PlayerCannonActive();
bool PlayerCannonOwns(uint64_t stationId);
float PlayerCannonInteractionDistance(size_t index);
bool EnterPlayerCannon(size_t index);
void ExitPlayerCannon(bool notify);
void DiscardPlayerCannon();
bool PlayerCannonAim(uint64_t id,float& yaw,float& pitch);

struct ShipBuoyancyPoint
{
    XMFLOAT3 localPosition{0.0f, 0.0f, 0.0f};
    float buoyancy = 0.0f;
};

struct ShipPhysicsCache
{
    uint64_t signature = 0;
    int moduleCount = 0;
    int hullBlocks = 0;
    int deckBlocks = 0;
    int sailModules = 0;
    int engineModules = 0;
    int rudderModules = 0;
    int ballastModules = 0;
    int cargoModules = 0;
    int armorModules = 0;
    int storageModules = 0;
    int weaponModules = 0;
    int buoyancyPointCount = 0;
    float totalMass = 1.0f;
    float dryMass = 1.0f;
    float waterMass = 0.0f;
    float totalBuoyancy = 1.0f;
    float floatRatio = 1.0f;
    float draft = 0.32f;
    float stability = 1.0f;
    float forwardDrag = 0.42f;
    float sideDrag = 1.60f;
    float angularDrag = 1.10f;
    float propulsion = 1.0f;
    float sailPropulsion = 1.0f;
    float enginePropulsion = 0.0f;
    float steering = 1.0f;
    float propulsionYawBias = 0.0f;
    float maxSpeed = kShipManualMaxSpeed;
    float armorProtection = 0.0f;
    float cargoCapacity = 0.0f;
    float anchorHold = 0.0f;
    float listBalance = 0.0f;
    float trimBalance = 0.0f;
    XMFLOAT3 centerOfMass{0.0f, 0.0f, 0.0f};
    XMFLOAT3 centerOfBuoyancy{0.0f, 0.0f, 0.0f};
    std::array<ShipBuoyancyPoint, 32> buoyancyPoints{};
};

struct BuiltInSailSpec
{
    XMFLOAT3 panelCenter{0.0f, 0.0f, 0.0f};
    float halfWidth = 1.0f;
    float halfHeight = 1.0f;
    XMFLOAT3 color{0.92f, 0.86f, 0.66f};
    float alpha = 0.96f;
    float areaWeight = 1.0f;
};

struct Projectile
{
    XMFLOAT3 position;
    XMFLOAT3 velocity;
    XMFLOAT3 previousPosition;
    float age = 0.0f;
    int damage = 0;
    bool fromPlayer = true;
    size_t captainIndex = 0;
    bool shipBattleShot = false;
    int sourceEnemyIndex = -1;
    int targetEnemyIndex = -1;
    CannonAmmoKind cannonAmmo = CannonAmmoKind::Round;
    // Runtime shot identity: delayed guns resolve their moving mount at ignition.
    uint64_t cannonStationId = 0;
    int cannonGun = 0;
    float cannonSide = 1.0f;
    bool cannonLaunched = false;
    // Aim intent only. Actual body contact, never this flag, grants damage.
    bool cannonTargetsColossus = false;
    XMFLOAT3 cannonBase{0, 0, 0};
    float cannonYaw = 0.0f;
    WeaponTrail trail;
    bool cannonManualAim = false;
    float cannonPitch = 0.0f;
};

struct NavalCannonDischarge
{
    int owner = -1; // -1 player, otherwise enemy index
    uint64_t gun = 0;
    float side = 1.0f;
    float started = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    XMFLOAT3 muzzle{0, 0, 0};
    XMFLOAT3 direction{0, 0, 1};
};

enum class UnitTeam
{
    Player,
    Ally,
    Enemy
};

enum class PlayerDefenseResult
{
    Hit,
    Dodged,
    Blocked,
    Parried,
    GuardBroken
};

enum class FootUnitKind
{
    Pirate,
    PirateGunner,
    PirateBrute,
    PirateRaider,
    PirateSaboteur,
    TrainingDummy,
    HarborWarden,
    Primitive,
    Crab,
    Seabird,
    Troll,
    DrownedDeckhand,
    BilgeCrawler,
    TideMutant,
    AnchorOgre,
    SeaWitch,
    TideTouchedIslander
};

enum class MonsterRole : uint8_t
{
    None,
    LightMelee,
    Pouncer,
    Brute,
    Large,
    Caster,
    Neutral
};

struct MonsterCombatProfile
{
    FootUnitKind kind = FootUnitKind::Pirate;
    const char* name = "ENEMY";
    MonsterRole role = MonsterRole::None;
    int baseHealth = 35;
    int healthPerTier = 10;
    int baseDamage = 6;
    float moveSpeed = 2.4f;
    float collisionRadius = 0.38f;
    float attackRange = 1.15f;
    float attackCooldown = 0.80f;
    float maxPosture = 60.0f;
    float renderScale = 0.48f;
    float experience = 8.0f;
    bool large = false;
    bool neutral = false;
};

struct MonsterAnimationProfile
{
    const char* idle = "assets/animations/piratedx/clips/common/idle.cuberigclip";
    const char* walk = "assets/animations/piratedx/clips/common/walk.cuberigclip";
    const char* run = "assets/animations/piratedx/clips/common/jog.cuberigclip";
    const char* attackA = "assets/animations/piratedx/clips/unarmed/punch_jab.cuberigclip";
    const char* attackB = "assets/animations/piratedx/clips/unarmed/punch_cross.cuberigclip";
    const char* attackC = "assets/animations/piratedx/clips/unarmed/punch_hook.cuberigclip";
    const char* hit = "assets/animations/piratedx/clips/common/hit_chest.cuberigclip";
    const char* death = "assets/animations/piratedx/clips/common/death_01.cuberigclip";
    const char* special = "assets/animations/piratedx/clips/common/interact.cuberigclip";
    float impactA = 0.42f;
    float impactB = 0.46f;
    float impactC = 0.52f;
};

struct MonsterVisualProfile
{
    XMFLOAT3 skin{0.4f, 0.5f, 0.4f};
    XMFLOAT3 cloth{0.1f, 0.2f, 0.2f};
    XMFLOAT3 accent{0.7f, 0.8f, 0.5f};
    float bodyBulk = 1.0f;
    float armLength = 1.0f;
};

bool IsMonsterKind(FootUnitKind kind)
{
    return kind >= FootUnitKind::DrownedDeckhand && kind <= FootUnitKind::TideTouchedIslander;
}

size_t MonsterVisualIndex(FootUnitKind kind)
{
    return static_cast<size_t>(static_cast<int>(kind) - static_cast<int>(FootUnitKind::DrownedDeckhand));
}

const MonsterCombatProfile& MonsterProfile(FootUnitKind kind)
{
    static const MonsterCombatProfile drowned{FootUnitKind::DrownedDeckhand, "DROWNED DECKHAND", MonsterRole::LightMelee, 34, 11, 7, 2.35f, 0.38f, 1.22f, 0.82f, 56.0f, 0.48f, 8.0f, false, false};
    static const MonsterCombatProfile crawler{FootUnitKind::BilgeCrawler, "BILGE CRAWLER", MonsterRole::Pouncer, 27, 9, 8, 3.25f, 0.32f, 1.05f, 1.15f, 42.0f, 0.43f, 9.0f, false, false};
    static const MonsterCombatProfile mutant{FootUnitKind::TideMutant, "TIDE MUTANT", MonsterRole::Brute, 105, 32, 15, 2.65f, 0.52f, 1.72f, 1.18f, 115.0f, 0.66f, 18.0f, false, false};
    static const MonsterCombatProfile ogre{FootUnitKind::AnchorOgre, "ANCHOR OGRE", MonsterRole::Large, 330, 75, 30, 2.25f, 0.76f, 3.55f, 1.45f, 260.0f, 1.08f, 38.0f, true, false};
    static const MonsterCombatProfile witch{FootUnitKind::SeaWitch, "SEA WITCH", MonsterRole::Caster, 82, 22, 13, 2.20f, 0.40f, 10.5f, 1.65f, 82.0f, 0.53f, 20.0f, false, false};
    static const MonsterCombatProfile islander{FootUnitKind::TideTouchedIslander, "TIDE-TOUCHED ISLANDER", MonsterRole::Neutral, 58, 16, 9, 2.45f, 0.40f, 1.30f, 0.92f, 72.0f, 0.51f, 10.0f, false, true};
    static const MonsterCombatProfile none{};
    switch (kind)
    {
    case FootUnitKind::DrownedDeckhand: return drowned;
    case FootUnitKind::BilgeCrawler: return crawler;
    case FootUnitKind::TideMutant: return mutant;
    case FootUnitKind::AnchorOgre: return ogre;
    case FootUnitKind::SeaWitch: return witch;
    case FootUnitKind::TideTouchedIslander: return islander;
    default: return none;
    }
}

const MonsterVisualProfile& MonsterVisuals(FootUnitKind kind)
{
    static const MonsterVisualProfile drowned{{0.24f, 0.43f, 0.39f}, {0.08f, 0.22f, 0.27f}, {0.40f, 0.58f, 0.48f}, 1.0f, 1.0f};
    static const MonsterVisualProfile crawler{{0.43f, 0.50f, 0.30f}, {0.19f, 0.16f, 0.10f}, {0.53f, 0.58f, 0.35f}, 0.82f, 1.35f};
    static const MonsterVisualProfile mutant{{0.24f, 0.52f, 0.31f}, {0.15f, 0.24f, 0.13f}, {0.70f, 0.72f, 0.50f}, 1.24f, 1.0f};
    static const MonsterVisualProfile ogre{{0.30f, 0.40f, 0.23f}, {0.19f, 0.12f, 0.075f}, {0.48f, 0.58f, 0.58f}, 1.48f, 1.0f};
    static const MonsterVisualProfile witch{{0.24f, 0.45f, 0.48f}, {0.10f, 0.08f, 0.22f}, {0.10f, 0.92f, 0.92f}, 0.92f, 1.08f};
    static const MonsterVisualProfile islander{{0.43f, 0.58f, 0.43f}, {0.24f, 0.20f, 0.12f}, {0.72f, 0.82f, 0.52f}, 1.0f, 1.0f};
    static const MonsterVisualProfile none{};
    switch (kind)
    {
    case FootUnitKind::DrownedDeckhand: return drowned;
    case FootUnitKind::BilgeCrawler: return crawler;
    case FootUnitKind::TideMutant: return mutant;
    case FootUnitKind::AnchorOgre: return ogre;
    case FootUnitKind::SeaWitch: return witch;
    case FootUnitKind::TideTouchedIslander: return islander;
    default: return none;
    }
}

bool IsLargeMonsterKind(FootUnitKind kind)
{
    return kind == FootUnitKind::Troll || (IsMonsterKind(kind) && MonsterProfile(kind).large);
}

const MonsterAnimationProfile& MonsterAnimations(FootUnitKind kind)
{
    static const MonsterAnimationProfile drowned{
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_idle.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/walking.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_running.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_punching.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_headbutt.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_kicking.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_reaction_hit.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_stumbling.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_light/zombie_agonizing.cuberigclip",
        0.42f, 0.48f, 0.50f};
    static const MonsterAnimationProfile crawler{
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_idle.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_crawl.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/running_crawl.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_biting.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_biting_2.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_neck_bite.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_dying.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_death.cuberigclip",
        "assets/animations/piratedx/clips/monsters/zombie_scary/zombie_scream.cuberigclip",
        0.48f, 0.50f, 0.54f};
    static const MonsterAnimationProfile mutant{
        "assets/animations/piratedx/clips/monsters/creature/mutant_idle.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_walking.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_run.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_swiping.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_punch.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_jump_attack.cuberigclip",
        "assets/animations/piratedx/clips/common/hit_knockback.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_dying.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature/mutant_roaring.cuberigclip",
        0.46f, 0.48f, 0.58f};
    static const MonsterAnimationProfile ogre{
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_idle.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_walk.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_run.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_slash.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_high_spin_attack.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_jump_attack.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_impact.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/two_handed_sword_death.cuberigclip",
        "assets/animations/piratedx/clips/monsters/greatsword/great_sword_power_up.cuberigclip",
        0.45f, 0.52f, 0.62f};
    static const MonsterAnimationProfile witch{
        "assets/animations/piratedx/clips/monsters/magic/standing_idle.cuberigclip",
        "assets/animations/piratedx/clips/common/walk.cuberigclip",
        "assets/animations/piratedx/clips/common/jog.cuberigclip",
        "assets/animations/piratedx/clips/monsters/magic/standing_1h_magic_attack_01.cuberigclip",
        "assets/animations/piratedx/clips/monsters/magic/standing_2h_magic_attack_01.cuberigclip",
        "assets/animations/piratedx/clips/monsters/magic/standing_2h_magic_area_attack_01.cuberigclip",
        "assets/animations/piratedx/clips/common/hit_chest.cuberigclip",
        "assets/animations/piratedx/clips/common/death_01.cuberigclip",
        "assets/animations/piratedx/clips/monsters/magic/standing_2h_cast_spell_01.cuberigclip",
        0.60f, 0.58f, 0.64f};
    static const MonsterAnimationProfile islander{
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_idle.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_walking.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_run.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_swiping.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_swiping.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_swiping.cuberigclip",
        "assets/animations/piratedx/clips/common/hit_chest.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_dying.cuberigclip",
        "assets/animations/piratedx/clips/monsters/creature_npc/mutant_flexing_muscles.cuberigclip",
        0.48f, 0.48f, 0.48f};
    static const MonsterAnimationProfile none{};
    switch (kind)
    {
    case FootUnitKind::DrownedDeckhand: return drowned;
    case FootUnitKind::BilgeCrawler: return crawler;
    case FootUnitKind::TideMutant: return mutant;
    case FootUnitKind::AnchorOgre: return ogre;
    case FootUnitKind::SeaWitch: return witch;
    case FootUnitKind::TideTouchedIslander: return islander;
    default: return none;
    }
}

enum class GrappleStyle
{
    None,
    Loader,
    SpiderSwing,
    Pathfinder,
    Titanfall
};

enum class WeaponFamily
{
    Unarmed,
    LightBlade,
    Cutlass,
    Heavy,
    Long
};

enum class RangedWeaponFamily
{
    Pistol,
    Musket,
    Carbine,
    DragonGun,
    Bow
};

enum class WeaponHitShape
{
    Arc,
    Thrust
};

struct ItemDef
{
    ItemKind kind = ItemKind::Melee;
    const char* name = "";
    int power = 0;
    float speed = 1.0f;
    int armor = 0;
    int morale = 0;
    int price = 0;
    int tier = 0;
    SkillKind skill = SkillKind::WeightyStrike;
    int studyCharges = 0;
    float studySeconds = 0.0f;
    bool teamSkill = false;
    GrappleStyle grappleStyle = GrappleStyle::None;
    float hungerRestore = 0.0f;
    float hydrationRestore = 0.0f;
    float moraleRestore = 0.0f;
    int maxUses = 1;
};

enum class WeaponAffix : uint32_t
{
    None = 0,
    Fire = 1u << 0,
};

constexpr uint32_t WeaponAffixMask(WeaponAffix affix)
{
    return static_cast<uint32_t>(affix);
}

constexpr int kLanternItemIndex = 42;
constexpr int kRumItemIndex = 7;
constexpr int kTierTwoGrappleItemIndex = 44;
constexpr int kTierFourGrappleItemIndex = 46;
constexpr int kItemCount = 80;
constexpr int kPistolItemIndex = 2;
constexpr int kBreadItemIndex = 9;
constexpr int kSaberItemIndex = 10;
constexpr int kDaggerItemIndex = 38;
constexpr int kPlainShirtItemIndex = 47;
constexpr int kAmmoItemIndex = 53;
constexpr int kAmmoStackLimit = 10;
constexpr int kGrenadoItemIndex = 57;
constexpr int kFirePotItemIndex = 58;
constexpr int kPowderFlaskItemIndex = 59;
constexpr int kThrowableStackLimit = 5;
constexpr int kBowItemIndex = 60;
constexpr int kArrowItemIndex = 61;
constexpr int kCoconutItemIndex = 63;
constexpr int kWatermelonItemIndex = 64;
constexpr int kSmallWaterskinItemIndex = 65;
constexpr int kMediumWaterskinItemIndex = 66;
constexpr int kLargeWaterskinItemIndex = 67;
constexpr int kSmallExperiencePotionItemIndex = 68;
constexpr int kMediumExperiencePotionItemIndex = 69;
constexpr int kLargeExperiencePotionItemIndex = 70;
constexpr int kHealthPotionItemIndex = 71;
constexpr int kFireBottleItemIndex = 72;
constexpr int kLightningBottleItemIndex = 73;
constexpr int kRagePotionItemIndex = 74;
constexpr int kToughnessPotionItemIndex = 75;
constexpr int kStaminaPotionItemIndex = 76;
constexpr int kFireScrollItemIndex = 77;
constexpr int kLightningScrollItemIndex = 78;
constexpr int kGangTokenItemIndex = 79;

struct WeaponActionStep
{
    float range = 1.15f;
    float arcRadians = 1.35f;
    float startupSeconds = 0.06f;
    float hitSeconds = 0.10f;
    float recoverySeconds = 0.54f;
    float damageMultiplier = 1.0f;
    float knockbackMultiplier = 1.0f;
    float staminaCost = 0.04f;
    float lungeDistance = 0.0f;
    WeaponHitShape shape = WeaponHitShape::Arc;
};

struct WeaponActionProfile
{
    WeaponFamily family = WeaponFamily::Unarmed;
    const char* familyName = "UNARMED";
    int comboCount = 1;
    std::array<WeaponActionStep, 4> normal{};
};

struct CharacterStats
{
    int strength = 5;
    int vitality = 5;
    int agility = 5;
    int cunning = 5;
    int luck = 5;
    int level = 1;
    float experience = 0.0f;
    int statPoints = 4;
    std::array<int, kSkillCount> skills{};
    std::array<WeaponSkillProgress, kWeaponSkillCount> weaponSkills{};
};

struct Equipment
{
    int melee = -1;
    int ranged = -1;
    int grapple = -1;
    int trinket = -1;
    int clothing = -1;
    int pocketA = -1;
    int pocketB = -1;
    uint32_t meleeAffixes = 0;
    uint32_t rangedAffixes = 0;
    uint32_t grappleAffixes = 0;
    uint32_t trinketAffixes = 0;
};

uint32_t EquipmentWeaponAffixes(const Equipment& equipment, ItemKind kind)
{
    switch (kind)
    {
    case ItemKind::Melee: return equipment.meleeAffixes;
    case ItemKind::Ranged: return equipment.rangedAffixes;
    case ItemKind::Grapple: return equipment.grappleAffixes;
    case ItemKind::Trinket: return equipment.trinketAffixes;
    default: return 0u;
    }
}

bool EquipmentWeaponHasAffix(const Equipment& equipment, ItemKind kind, WeaponAffix affix)
{
    return (EquipmentWeaponAffixes(equipment, kind) & WeaponAffixMask(affix)) != 0u;
}

enum class CrewCombatLifeState : uint8_t
{
    Active,
    Downed,
    WoundedRetreat,
    Dead
};

enum class NavalRecoveryPhase { None, Falling, Swimming, Climbing };

struct FootUnit
{
    UnitTeam team = UnitTeam::Enemy;
    FootUnitKind kind = FootUnitKind::Pirate;
    int sideQuestId = -1;
    int crewIndex = -1;
    // A live target promoted from a streamed island's hostile preview.
    int skyIslandIndex = -1;
    int skyIslandPreviewSlot = -1;
    // Naval session only: 0 is the player's ship, 1..N are enemy slots.
    // position/yaw stay world-space for combat. Frame is physical attachment;
    // only navalDeckLocal/navalDeckYaw use ship coordinates. Runtime only.
    bool gullhookFlagCaptain = false;
    // Runtime only. Never carry an index across roster rebuilds.
    struct GullhookGait {
        XMFLOAT3 at{};
        float speed=0,phase=0,lateral=0,forward=1,grade=0,turn=0,yaw=0;
        float approach=0;
        int frame=-1;
        bool tracked=false,moving=false;
    } gullhookGait;
    bool navalWindMage = false;
    float navalWindCharge = 0.0f;
    float navalWindRemaining = 0.0f;
    float navalWindCooldown = 2.0f;
    int navalWindObservedHealth = 0;
    int navalHomeShip = -1;
    int navalFrameShip = -1;
    bool navalGangwayCrossing = false;
    float navalGangwayProgress = 1.0f; // Enemy end = 1, player end = 0.
    float navalGangwayLateral = 0.0f;
    int navalGangwayShip = -1; // Explicit bridge identity; independent of roster home.
    int navalBoardingDestination = -1; // Physical deck target, -1 means no transfer.
    bool navalBoardingAdmitted = false;
    const char* navalBoardingWaitReason = nullptr;
    NavalRecoveryPhase navalRecovery = NavalRecoveryPhase::None;
    int navalRecoverySide = 0;
    float navalRecoveryTimer = 0.0f;
    float navalRecoveryDuration = 0.0f;
    float navalRecoveryEntryY = 0.0f;
    float navalFallSpeed = 0.0f;
    XMFLOAT3 navalRecoveryStartLocal{};
    XMFLOAT3 navalDeckLocal{};
    float navalDeckYaw = 0.0f;
    XMFLOAT4X4 navalCarrierWorld{};
    bool navalCarrierValid = false;
    XMFLOAT3 navalGuardPost{};
    std::vector<XMFLOAT3> navalPath;
    float navalRepathTimer = 0.0f;
    int tier = 1;
    XMFLOAT3 position{0.0f, 0.82f, 0.0f};
    XMFLOAT3 commandPosition{0.0f, 0.82f, 0.0f};
    float yaw = 0.0f;
    int health = 35;
    int maxHealth = 35;
    float morale = 1.0f;
    float reload = 0.0f;
    float meleeCooldown = 0.0f;
    float moveAnim = 0.0f;
    float meleeAnim = 0.0f;
    bool meleeCrit = false;
    float rangedAnim = 0.0f;
    float rangedReloadDuration = 0.0f;
    bool moving = false;
    float panicTimer = 0.0f;
    float specialCooldown = 0.0f;
    float windupTimer = 0.0f;
    // Captured alongside windupTimer.  Rendering and off-screen warnings use
    // this authoritative total instead of reconstructing it from enemy kind.
    float windupDuration = 0.0f;
    int specialState = 0;
    int specialTarget = -1;
    bool specialApplied = false;
    float actionStateTimer = 0.0f;
    int attackVariant = 0;
    int attackChainStep = 0;
    // Snapshot the weapon family when an authored melee action begins.  The
    // attack timeline must not change if equipment/AI state is refreshed while
    // the blade is already in flight.
    WeaponFamily meleeActionFamily = WeaponFamily::Cutlass;
    // Basic humanoid melee attacks are sampled on their own 60 Hz combat
    // clock.  The authoritative blade proxy never reads the render trail.
    int meleeAttackSerial = 0;
    // One committed action basis owns facing, target intent and gameplay root
    // drive for the complete attack.  Live AI steering must not overwrite it
    // during Contact, otherwise the rendered blade and swept blade diverge.
    float meleeActionYaw = 0.0f;
    float meleeActionOriginYaw = 0.0f;
    XMFLOAT3 meleeActionTarget{0.0f, 0.0f, 0.0f};
    float meleeActionStartDistance = 0.0f;
    float meleeActionRootDriveApplied = 0.0f;
    bool meleeActionBasisValid = false;
    float meleeContactAccumulator = 0.0f;
    float meleeContactSimulationTime = 0.0f;
    float meleeContactAttackProgress = 0.0f;
    bool meleeContactBaselineValid = false;
    MeleeWeaponSegment meleeLogicPrevious{};
    MeleeWeaponSegment meleeLogicCurrent{};
    MeleeWeaponSegment meleePlayerGuardPrevious{};
    MeleeWeaponSegment meleePlayerGuardCurrent{};
    float meleePlayerGuardYaw = 0.0f;
    MeleeWeaponSegment meleeRenderedBlade{};
    XMFLOAT3 meleePreviousPlayerPosition{0.0f, 0.0f, 0.0f};
    MeleeContactSweepResult meleeClashDebug{};
    MeleeBodySweepResult meleeBodyDebug{};
    WeaponClashEvent meleeClashEvent{};
    int meleeClashResolvedSerial = -1;
    int meleeBodyResolvedSerial = -1;
    bool meleeGuardBrokenThisAttack = false;
    float combatStrafeSide = 1.0f;
    bool introSpecialUsed = false;
    float statusTimer = 0.0f;
    float slowTimer = 0.0f;
    float fireSuppressionTimer = 0.0f;
    float hitReactionTimer = 0.0f;
    float hitReactionDuration = 0.0f;
    float hitReactionYawOffset = 0.0f;
    float hitReactionLean = 0.0f;
    float combatHitStopTimer = 0.0f;
    float deathAnimationTimer = 0.0f;
    // Freeze visual facing on the fatal frame so stale combat turns cannot
    // rotate the corpse while its death animation is playing.
    float deathYaw = 0.0f;
    CrewCombatLifeState crewLifeState = CrewCombatLifeState::Active;
    float downedAnimationTimer = 0.0f;
    float bleedoutRemaining = 0.0f;
    float rescueProgress = 0.0f;
    int rescueClaimCrewIndex = -1; // -2 is the player, -1 is unclaimed.
    bool crewCorpseLootCreated = false;
    float posture = -1.0f;
    float maxPosture = 0.0f;
    float postureRecoveryDelay = 0.0f;
    float staggerTimer = 0.0f;
    bool executionAvailable = false;
    // 1 = standing stagger, 2 = knocked-down execution pose.
    int postureBreakPose = 0;
    float regenAccumulator = 0.0f;
    XMFLOAT3 knockbackVelocity{0.0f, 0.0f, 0.0f};
    bool alive = true;
    bool hostile = true;
    bool aggroOnProximity = false;
    bool dropsLoot = true;
    int lastPlayerMeleeAttackSerial = -1;
    float wanderAngle = 0.0f;
    float wanderTimer = 0.0f;
    float followLastDistance = 999.0f;
    float followStuckTimer = 0.0f;
    float followGrappleCooldown = 0.0f;
    float followGrappleTimer = 0.0f;
    float followGrappleDuration = 0.0f;
    XMFLOAT3 followGrappleStart{0.0f, 0.82f, 0.0f};
    XMFLOAT3 followGrappleEnd{0.0f, 0.82f, 0.0f};
    bool followGrappleActive = false;
    bool shipBattleBoarderGrappleActive = false;
    int ammunition = -1;
    WeaponTrail weaponTrail;
    // Each simulated character owns its grounding history. Rendering must use
    // position.y instead of independently resampling the terrain.
    bool groundHeightValid = false;
    float stableGroundY = 0.0f;
    XMFLOAT3 lastGroundedPosition{0.0f, 0.0f, 0.0f};
};

float FootUnitAttackStartupDuration(const FootUnit& unit)
{
    if (unit.team == UnitTeam::Ally)
    {
        return unit.attackVariant == 2 ? 0.40f : (unit.attackVariant == 1 ? 0.30f : 0.24f);
    }
    if (unit.kind == FootUnitKind::PirateRaider)
    {
        // The opening cut must be readable.  The chained return cut is still
        // faster, but no longer lands inside the player's 160 ms parry window.
        return unit.attackChainStep > 0 ? 0.30f : 0.38f;
    }

    const int variant = std::clamp(unit.attackVariant, 0, 2);
    switch (unit.meleeActionFamily)
    {
    case WeaponFamily::LightBlade:
        return variant == 2 ? 0.52f : (variant == 1 ? 0.44f : 0.38f);
    case WeaponFamily::Heavy:
        return variant == 2 ? 0.88f : (variant == 1 ? 0.80f : 0.72f);
    case WeaponFamily::Long:
        return variant == 2 ? 0.76f : (variant == 1 ? 0.68f : 0.60f);
    case WeaponFamily::Unarmed:
        return variant == 2 ? 0.58f : (variant == 1 ? 0.50f : 0.44f);
    case WeaponFamily::Cutlass:
    default:
        return variant == 2 ? 0.68f : (variant == 1 ? 0.58f : 0.50f);
    }
}

float FootUnitAttackActiveDuration(const FootUnit& unit)
{
    return unit.kind == FootUnitKind::PirateRaider ? 0.10f : (unit.attackVariant == 2 ? 0.14f : 0.12f);
}

float FootUnitAttackRecoveryDuration(const FootUnit& unit)
{
    if (unit.team == UnitTeam::Ally)
    {
        return unit.attackVariant == 2 ? 0.62f : 0.46f;
    }
    return unit.kind == FootUnitKind::PirateRaider ? 0.38f : (unit.attackVariant == 1 ? 0.62f : 0.48f);
}

float FootUnitLegacyWindupDuration(const FootUnit& unit)
{
    if (unit.windupDuration > 0.0f)
        return unit.windupDuration;

    const bool berserk = unit.health > 0 &&
        static_cast<float>(unit.health) <=
            static_cast<float>(std::max(1, unit.maxHealth)) * 0.30f;
    switch (unit.kind)
    {
    case FootUnitKind::PirateBrute: return 0.78f;
    case FootUnitKind::Primitive: return 0.62f;
    case FootUnitKind::Troll:
        switch (unit.specialState)
        {
        case 1: return 0.72f; // Roar
        case 2: return berserk ? 0.82f : 1.08f; // Ground slam
        case 3: return berserk ? 0.42f : 0.58f; // Sweep
        case 4: return berserk ? 0.62f : 0.78f; // Grab
        case 5: return 1.04f; // Rock throw
        default: return 0.58f;
        }
    case FootUnitKind::SeaWitch:
        return unit.attackVariant == 2 ? 1.05f : 0.72f;
    case FootUnitKind::AnchorOgre:
        return berserk
            ? (unit.attackVariant == 2 ? 0.72f : 0.46f)
            : (unit.attackVariant == 2 ? 1.05f : 0.68f);
    case FootUnitKind::TideMutant:
        return unit.specialState == 24 || unit.attackVariant == 2
            ? 0.76f
            : 0.44f;
    case FootUnitKind::BilgeCrawler:
        return unit.specialState == 22 ? 0.28f : 0.36f;
    default:
        return 0.40f;
    }
}

struct SceneRecruit
{
    char name[24]{};
    char bio[96]{};
    CharacterAppearance appearance;
    XMFLOAT3 position{0.0f, 0.82f, 0.0f};
    float yaw = 0.0f;
    CrewWorkPriority workPriority = CrewWorkPriority::Auto;
    int level = 1;
    int cost = 35;
    bool hired = false;
};

struct FootShot
{
    XMFLOAT3 position;
    XMFLOAT3 velocity;
    XMFLOAT3 previousPosition;
    UnitTeam team = UnitTeam::Player;
    float age = 0.0f;
    int damage = 0;
    float knockback = 1.2f;
    bool critical = false;
    bool explosiveArrow = false;
    RangedWeaponFamily family = RangedWeaponFamily::Pistol;
    PlayerRangedAction playerAction = PlayerRangedAction::Normal;
    WeaponSkillId playerSkill = WeaponSkillId::Handgun;
    WeaponTrail trail;
};

struct ShipBattleEnemyShip
{
    bool active = false;
    ShipHullKind hullKind = ShipHullKind::Adventurer;
    // Runtime equipment only: each newly occupied enemy slot starts stowed.
    std::array<bool, 2> boardingLadderDeployed{};
    EnemyShipRole role = EnemyShipRole::Assault;
    BroadsideSide side = BroadsideSide::Port;
    int tier = 1;
    int hull = 100;
    int maxHull = 100;
    int cannons = 1;
    XMFLOAT3 position{0.0f, 0.0f, 26.0f};
    XMFLOAT3 velocity{0.0f, 0.0f, 0.0f};
    // Authoritative pose for both regular encounters and the naval lab.
    // position/velocity above are derived adapters for legacy battle systems.
    XMFLOAT3 worldPosition{0.0f, 0.0f, 0.0f};
    XMFLOAT3 worldVelocity{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float angularVelocity = 0.0f;
    float rigging = 100.0f;
    float maxRigging = 100.0f;
    float morale = 1.0f;
    float fire = 0.0f;
    float flooding = 0.0f;
    EnemyShipTactic tactic = EnemyShipTactic::Raider;
    float approach = 0.0f;
    float reload = 2.0f;
    float sideOffset = 0.0f;
    float rangeZ = 34.0f;
    float targetDistance = 5.8f;
    float contactCooldown = 0.0f;
    float grappleTimer = 0.0f;
    float bobSeed = 0.0f;
    bool grappleLocked = false;
    bool boardersSpawned = false;
    int boardersLaunched = 0;
    float sinkingTimer = 0.0f;
    bool surrendered = false;
    bool fleeing = false;
    bool namedCaptain = false;
    ShipEncounterFaction faction = ShipEncounterFaction::Pirate;
};

struct ShipBattleRuntimeFeedback
{
    float nearestDistance = 9999.0f;
    float nearestRelativeSpeed = 0.0f;
    float collisionWarning = 0.0f;
    float collisionShake = 0.0f;
    float playerGrappleProgress = 0.0f;
    float enemyGrappleProgress = 0.0f;
    int boarderCount = 0;
};

enum class PickupKind
{
    Coin,
    Item,
    QuestItem
};

enum class CoinSize
{
    Small,
    Medium,
    Large
};

enum class AcquisitionNoticeKind { Item, Gold, Supplies };
struct AcquisitionNotice
{
    AcquisitionNoticeKind kind = AcquisitionNoticeKind::Item;
    int itemIndex = -1;
    uint64_t quantity = 0;
    float visibleSeconds = 0.0f;
};

struct ScenePickup
{
    PirateProgression::PlaceId resourcePlace{}; // Transient projection, not serialized.
    uint64_t resourceEpoch = 0; // Invalidated on new world or successful cold load.
    PickupKind kind = PickupKind::Coin;
    CoinSize coinSize = CoinSize::Small;
    XMFLOAT3 position{0.0f, 0.82f, 0.0f};
    int gold = 0;
    int amount = 0;
    int itemIndex = -1;
    int charges = -1;
    uint32_t affixes = 0;
    int sourceIslandIndex = -1;
    int sourceResourceIndex = -1;
    float age = 0.0f;
    float blockedMessageTimer = 0.0f;
    float pickupLockTimer = 0.0f;
    bool collected = false;
};

struct SceneBreakableBarrel
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float scale = 1.0f;
    int sourceIslandIndex = -1;
    int sourceBarrelIndex = -1;
    bool destroyed = false;
};

enum class LootEntryKind
{
    Gold,
    Item
};

struct LootEntry
{
    LootEntryKind kind = LootEntryKind::Gold;
    int itemIndex = -1;
    int amount = 0;
    int charges = 0;
    uint32_t affixes = 0;
    bool revealed = false;
    bool taken = false;
};

struct LootContainer
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    int tier = 1;
    std::array<LootEntry, 8> entries{};
    int entryCount = 0;
    int searchingEntry = -1;
    float searchTimer = 0.0f;
    float searchDuration = 0.0f;
    bool emptied = false;
    bool crewCorpse = false;
    bool suppliesClaimed = false;
    char ownerName[24]{};
};

enum class HitEffectStyle
{
    Impact,
    Guard,
    Parry,
    RangedMuzzle,
    RangedImpact,
    RangedSmoke,
    FleshHit,
    HeavyHit,
    FireHit,
    LightningHit,
    TrollSlam,
    TrollSweep,
    TrollRoar
};

enum class ExplosionStyle : uint8_t
{
    HighExplosive,
    Incendiary,
    Electrical,
    BlackPowder,
    GroundImpact,
    RockImpact
};

enum class ExplosionSurfaceKind : uint8_t
{
    Stone,
    Mud,
    Grass,
    Wood,
    Metal,
    Water
};

// Seconds, shared by simulation, meshes, volumes, lighting and post processing.
// burstDuration remains the independent water-splash envelope.
struct ExplosionTiming
{
    float flash;
    float shockDelay;
    float shockDuration;
    float fireDelay;
    float fireDuration;
    float smokeDelay;
    float smokeDuration;
};

inline ExplosionTiming ExplosionTimingFor(ExplosionStyle style)
{
    switch (style)
    {
    case ExplosionStyle::Incendiary: return {0.075f, 0.030f, 0.34f, 0.025f, 1.45f, 0.18f, 7.4f};
    case ExplosionStyle::Electrical: return {0.045f, 0.018f, 0.26f, 0.000f, 0.00f, 0.10f, 3.6f};
    case ExplosionStyle::BlackPowder: return {0.065f, 0.025f, 0.48f, 0.022f, 0.86f, 0.12f, 8.2f};
    case ExplosionStyle::GroundImpact: return {0.045f, 0.025f, 0.42f, 0.030f, 0.28f, 0.08f, 5.8f};
    case ExplosionStyle::RockImpact: return {0.050f, 0.025f, 0.44f, 0.030f, 0.32f, 0.09f, 6.4f};
    default: return {0.060f, 0.022f, 0.38f, 0.018f, 0.60f, 0.14f, 6.6f};
    }
}

inline float ExplosionShockExpansion(float t, float pressure)
{
    // Fast initial pressure front, slowing as it loses energy.
    const float progress = std::clamp(t, 0.0f, 1.0f);
    return 0.16f + (1.0f - std::pow(1.0f - progress, 2.2f)) * (1.30f + pressure * 0.42f);
}

inline float ExplosionDischargePulse(float age)
{
    if (age < 0.0f) return 0.0f;
    const float main = age < 0.065f ? std::exp(-age * 48.0f) : 0.0f;
    const float returnAge = age - 0.105f;
    const float echoAge = age - 0.225f;
    const float restrike = returnAge >= 0.0f && returnAge < 0.045f ? 0.52f * std::exp(-returnAge * 65.0f) : 0.0f;
    const float echo = echoAge >= 0.0f && echoAge < 0.035f ? 0.20f * std::exp(-echoAge * 85.0f) : 0.0f;
    return std::max(main, std::max(restrike, echo));
}

struct ExplosionEffect
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float duration = 1.8f;
    float radius = 2.0f;
    float yaw = 0.0f;
    ExplosionStyle style = ExplosionStyle::HighExplosive;
    ExplosionSurfaceKind surface = ExplosionSurfaceKind::Stone;
    float burstDuration = 1.8f;
    uint32_t seed = 1u;
    float intensity = 1.0f;
    float heat = 0.7f;
    float pressure = 1.0f;
    float smokeAmount = 0.65f;
    XMFLOAT3 surfaceNormal{0.0f, 1.0f, 0.0f};
    // Cached static receiver; zero radius suppresses floating/ship/water marks.
    XMFLOAT3 residuePosition{0,0,0};
    XMFLOAT3 residueNormal{0,1,0};
    float residueRadius = 0.0f;
    // Physical water contact reuses the splash body without blast presentation.
    bool waterOnly = false;
    bool localContactPlume = false;
    bool secondaryWaterBurst = false;
    bool waterImpulseApplied = false;
    bool waterCollapseApplied = false;
    uint16_t waterBreakupMask = 0;
    uint16_t waterDetachedMask = 0;
    ExplosionWaterContact waterContact;
    bool EmitsBlastLight() const
    {
        return !waterOnly && !(surface == ExplosionSurfaceKind::Water &&
            waterContact.kind == WaterImpactKind::CannonEntry);
    }
    bool soundPlayed = false;
    float soundDelay = 0.0f;
    bool cameraImpulseApplied = false;
    bool needsFirstFrame = true;
};

struct BeamWaterBurstRequest
{
    XMFLOAT3 position{0,0,0};
    float radius=1,yaw=0,pressure=1;
    std::uint32_t seed=1;
    bool visual=true;
    std::uint32_t worldSeed=0;
    XMFLOAT3 ribbonBack{};
};
// An accepted attack cannot be evicted by the optional explosion FX pool.
// Its short simulation record survives form/aim changes, not scene cleanup.
struct BeamWaterPulse
{
    XMFLOAT3 origin{0,0,0};
    std::array<XMFLOAT3,PirateLeviathanBeamWaterChain::kMaxFollowupCount> points{};
    float radius=1,yaw=0,age=0;
    std::uint32_t seed=1,worldSeed=0;
    std::uint8_t next=0,rows=1,openMask=0;
    bool firstFrame=true,visual=true,active=true,originBlocked=false;
};
namespace PirateColossusTest::BeamImpact
{
inline void CollectWaterBursts(float dt,std::vector<BeamWaterBurstRequest>& requests);
inline int ApplyWaterDamage(const XMFLOAT3& point,float radius);
}

enum class ExplosionParticleKind : uint8_t
{
    Debris,
    Ember,
    Smoke,
    SmokeOuter,
    SmokeColumn,
    Dust,
    WaterDrop,
    WaterMist,
    WaterBubble
};

struct ExplosionParticle
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 velocity{0.0f, 0.0f, 0.0f};
    XMFLOAT3 previousPosition{0.0f, 0.0f, 0.0f};
    XMFLOAT3 shape{1.0f, 1.0f, 1.0f};
    float age = 0.0f;
    float lifetime = 1.0f;
    float size = 0.1f;
    float rotation = 0.0f;
    float angularVelocity = 0.0f;
    float gravity = 0.0f;
    float drag = 0.0f;
    float buoyancy = 0.0f;
    float seed = 0.0f;
    float restitution = 0.2f;
    float friction = 0.6f;
    bool impactSound = false;
    bool impacted = false;
    bool settled = false;
    bool needsFirstFrame = true;
    bool primaryVisual = false;
    PirateCannonSmoke::Motion cannonSmoke{};
    ExplosionWaterBubbles::Motion waterBubble{};
    ExplosionAirSplash::Motion airSplash{};
    XMFLOAT3 waterReleaseDirection{0.0f, 1.0f, 0.0f};
    float waterReleaseLength = 0.0f;
    float waterAeration = 0.0f;
    ExplosionParticleKind kind = ExplosionParticleKind::Debris;
    ExplosionSurfaceKind surface = ExplosionSurfaceKind::Stone;
    ExplosionStyle style = ExplosionStyle::HighExplosive;
};

struct TrollRockProjectile
{
    XMFLOAT3 start{0.0f, 0.0f, 0.0f};
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 target{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float duration = 0.78f;
    float yaw = 0.0f;
    int tier = 1;
    UnitTeam team = UnitTeam::Enemy;
};

enum class PlayerThrowableKind : uint8_t
{
    Grenado,
    FirePot,
    PowderFlask,
    FireBottle,
    LightningBottle
};

struct PlayerThrowableProjectile
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 velocity{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    PlayerThrowableKind kind = PlayerThrowableKind::Grenado;
};

struct BurningArea
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float duration = 6.0f;
    float radius = 2.25f;
    float damageTick = 0.0f;
};

struct HitEffect
{
    XMFLOAT3 position;
    XMFLOAT3 color;
    float age = 0.0f;
    float duration = 0.6f;
    float scale = 1.0f;
    bool shipLocal = false;
    HitEffectStyle style = HitEffectStyle::Impact;
    float yaw = 0.0f;
};

enum class WaterWakeKind
{
    SideContact,
    Ripple,
    ImpactSplash,
    DropletLanding
};


struct MonsterSpellProjectile
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 velocity{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float duration = 2.6f;
    float radius = 0.34f;
    int damage = 12;
    UnitTeam team = UnitTeam::Enemy;
};

struct MonsterTidePool
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float age = 0.0f;
    float duration = 5.5f;
    float radius = 2.2f;
    float damageTimer = 0.0f;
    int damage = 7;
    UnitTeam team = UnitTeam::Enemy;
};


struct WakeWaveImpulse
{
    XMFLOAT2 start{0.0f, 0.0f};
    XMFLOAT2 end{0.0f, 0.0f};
    float radius = 1.0f;
    float heightImpulse = 0.0f;
    float velocityImpulse = 0.0f;
    float aeration = 0.0f;
    uint32_t source = 0; // Ship trail by default; independent impacts use their own ID.
};


// Waterline contact meshes move with the hull and emit no airborne GPU grains.
constexpr float kHullWaterContactEffectAge = -2.0f;

enum class ShipSprayKind
{
    Sheet,
    Stream,
    Droplet,
    Mist
};

// Airborne appearance and water-surface deposition are deliberately separate.
// A large visual sheet (most notably a bow breaker) must not automatically
// stamp an equally large block of foam into the persistent wake map.
enum class ShipSprayOrigin
{
    HullSide,
    BowBreak,
    SternReverse,
    BowSlam,
    WaveStrike
};

enum class ShipSprayDepositMode
{
    None,
    Droplet,
    Directional,
    SheetImpact
};

struct ShipSprayParticle
{
    // New spray uses world-space trajectories and its own rendering, not the
    // legacy hull-wide push-out / camera-distance simulation budget.
    bool rebuilt = false;
    uint64_t eventId = 0;
    XMFLOAT3 birthForward{0.0f, 0.0f, 1.0f};
    XMFLOAT3 birthOutward{1.0f, 0.0f, 0.0f};
    float detachTime = 0.0f;
    float nextShedAge = 0.0f;
    bool deposited = false;
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    XMFLOAT3 velocity{0.0f, 0.0f, 0.0f};
    XMFLOAT3 rootLocalPosition{0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float age = 0.0f;
    float duration = 0.7f;
    float width = 0.5f;
    float height = 0.5f;
    float length = 1.0f;
    float curl = 0.4f;
    float intensity = 1.0f;
    float side = 1.0f;
    float phase = 0.0f;
    float taper = 1.0f;
    float shedTimer = 0.0f;
    float impactClass = 0.0f;
    float bowLiftEnergy = 0.0f;
    float bowHeightScale = 1.0f;
    // Transient mist density. Height loss never recovers when a puff falls.
    float mistOpacity = 1.0f;
    float mistSurfaceOffset = 0.0f;
    float mistSurfaceBlend = 1.0f;
    bool surfaceMist = false;
    float landedAge = 0.0f;
    float landedDuration = 0.32f;
    int atlasVariant = 0;
    ShipSprayKind kind = ShipSprayKind::Sheet;
    ShipSprayOrigin origin = ShipSprayOrigin::HullSide;
    ShipSprayDepositMode depositMode = ShipSprayDepositMode::SheetImpact;
    bool bowRoot = false;
    bool landed = false;
};

struct DamageNumber
{
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    int amount = 0;
    float age = 0.0f;
    float duration = 0.85f;
    bool hostile = true;
    bool critical = false;
    bool shipLocal = false;
};

struct DeckHazard
{
    DeckHazardKind kind = DeckHazardKind::Fire;
    XMFLOAT3 position{0.0f, kDeckGroundY, 0.0f};
    float radius = 1.0f;
    float age = 0.0f;
    float duration = 6.0f;
    float intensity = 1.0f;
};

struct WeatherState
{
    float cycle = 0.0f;
    float sunHeight = 0.0f;
    float day = 0.0f;
    float twilight = 0.0f;
    float night = 0.0f;
    float cloudCover = 0.0f;
    float storm = 0.0f;
    float rain = 0.0f;
    float fog = 0.0f;
    float wind = 0.0f;
    float stars = 0.0f;
    float lightning = 0.0f;
    XMFLOAT3 skyColor{0.0f, 0.0f, 0.0f};
    XMFLOAT3 hazeColor{0.0f, 0.0f, 0.0f};
    XMFLOAT3 cloudColor{1.0f, 1.0f, 1.0f};
};

enum class WeatherBlobType
{
    RainCloud,
    StormCloud,
    FogBank,
    StrongWindZone
};

enum class WeatherBlobLifecyclePhase
{
    Birth,
    Growth,
    Mature,
    Decay
};

struct WeatherBlobIntensityProfile
{
    float rain = 0.0f;
    float wind = 0.0f;
    float wave = 0.0f;
    float fog = 0.0f;
    float cloudDarkness = 0.0f;
    float lightning = 0.0f;
    float storm = 0.0f;
};

struct WeatherBlob
{
    WeatherBlobType type = WeatherBlobType::RainCloud;
    XMFLOAT2 center{0.0f, 0.0f};
    XMFLOAT2 velocity{0.0f, 0.0f};
    XMFLOAT2 windDirection{0.0f, 1.0f};
    float radius = 500.0f;
    float innerRadius = 220.0f;
    float rain = 0.0f;
    float wind = 0.0f;
    float wave = 0.0f;
    float fog = 0.0f;
    float cloudDarkness = 0.0f;
    float lightning = 0.0f;
    float storm = 0.0f;
    WeatherBlobIntensityProfile matureIntensity{};
    float matureRadius = 500.0f;
    float matureInnerRatio = 0.40f;
    float lifecycleAge = 0.0f;
    float lifecycleDuration = 420.0f;
    float lifecycleWeight = 1.0f;
    float lifecyclePhase01 = 0.0f;
    float boundaryBreakup = 1.0f;
    WeatherBlobLifecyclePhase lifecyclePhase = WeatherBlobLifecyclePhase::Mature;
    uint32_t lifecycleGeneration = 0;
    uint32_t lifecycleSeed = 0;
    bool questAnchored = false;
};

struct WeatherBlend
{
    float weight = 0.0f;
    float coreWeight = 0.0f;
    float rain = 0.0f;
    float wind = 0.0f;
    float wave = 0.0f;
    float fog = 0.0f;
    float cloudDarkness = 0.0f;
    float lightning = 0.0f;
    float storm = 0.0f;
    XMFLOAT2 windDirection{0.0f, 1.0f};
    int dominantIndex = -1;
    WeatherBlobType dominantType = WeatherBlobType::RainCloud;
    float dominantWeight = 0.0f;
    float dominantDistance = 0.0f;
};

struct LightningEvent
{
    bool active = false;
    bool cloudToGround = false;
    bool authoredCloud = false;
    XMFLOAT2 worldPosition{0.0f, 0.0f};
    float age = 0.0f;
    float duration = 0.72f;
    float intensity = 1.0f;
    float cloudBaseHeight = 62.0f;
    float strikeHeight = 0.0f;
    uint32_t seed = 0;
    bool impactTriggered = false;
    bool impactConsumed = false;
    float impactRadius = 4.0f;
    float impactStrength = 1.0f;
};

struct StormOceanParams
{
    float stormIntensity = 0.0f;
    float swellAmplitude = 0.0f;
    float swellWavelength = 72.0f;
    float swellSpeed = 11.0f;
    float swellSteepness = 0.78f;
    float foamBoost = 0.0f;
    float microNormalBoost = 0.0f;
    float fogBoost = 0.0f;
};


struct Camera
{
    XMFLOAT3 position{0.0f, 6.0f, -18.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
};

struct CloudRegimeWeights
{
    float cumulus = 1.0f;
    float deck = 0.0f;
    float convection = 0.0f;
};

struct WeatherFieldSample
{
    // Coverage is horizontal permission for cloud, not density. Moisture is
    // the available water budget. They are resolved once into cloudMass.
    float coverage = 0.0f;
    float moisture = 0.0f;
    float convection = 0.0f;
    float instability = 0.0f;
    // Uniform inspection overrides carried with the immutable CPU field.
    // GPU RGBA16F still contains only the four weather channels above; the
    // post pass receives these controls separately in a reserved b0 lane.
    float manualRain = -1.0f;
    float manualFog = -1.0f;
};

// These coefficients are the single CPU-side weather contract. The same
// values are uploaded to every weather-aware shader instead of being copied
// as unrelated literals in CPU and HLSL implementations.
struct WeatherResolveParams
{
    float cloudMassDry = 0.30f;
    float cloudMassMoist = 0.70f;
    float deckMoisture = 0.70f;
    float deckCoverage = 0.44f;
    // Deck is a moisture-supported continuous layer. Without this gate even a
    // dry fair-weather field receives enough coverage contribution to connect
    // otherwise isolated cumulus cells into a grey ceiling.
    float deckMoistureGate = 0.38f;
    float deckConvectionSuppression = 0.42f;
    float convectionBase = 0.72f;
    float convectionInstability = 0.28f;
    float cumulusBase = 0.82f;
    float cumulusDeckSuppression = 0.56f;
    float cumulusInstability = 0.22f;
    float condensateMoistureLow = 0.52f;
    float condensateMoistureHigh = 0.96f;
    float rainInstabilityLow = 0.12f;
    float rainInstabilityHigh = 0.42f;
    float rainConvectionLow = 0.08f;
    float rainConvectionHigh = 0.45f;
    float stratiformMoistureLow = 0.84f;
    float stratiformMoistureHigh = 0.98f;
    float stratiformInstabilityLow = 0.16f;
    float stratiformInstabilityHigh = 0.36f;
    float fogMoistureLow = 0.72f;
    float fogMoistureHigh = 0.96f;
    float fogConvectionSuppression = 1.80f;
    float fogInstabilitySuppression = 1.60f;
    float fogCoverageLow = 0.80f;
    float fogCoverageHigh = 0.97f;
    float fogCoverageSuppression = 0.65f;
};

inline constexpr WeatherResolveParams kWeatherResolveParams{};

struct CloudState
{
    float cloudMass = 0.0f;
    float baseHeight = 0.0f;
    float deckThickness = 0.0f;
    float towerTop = 0.0f;
    float density = 0.0f;
    float erosion = 0.0f;
    CloudRegimeWeights regime{};
};

struct HighCloudState
{
    // High cloud is a separate, low-mass optical layer. It is derived from the
    // same authoritative weather channels but never spends the low-cloud
    // BaseMass budget or expands the volumetric ray-march envelope.
    float amount = 0.0f;
    float veil = 0.0f;
    float filament = 0.0f;
    float sunsetResponse = 0.0f;
};

struct RainState
{
    float condensate = 0.0f;
    float precipitationReadiness = 0.0f;
    float precipitation = 0.0f;
    float curtainDensity = 0.0f;
    float visibilityLoss = 0.0f;
    float lightningEligibility = 0.0f;
};

struct FogState
{
    float potential = 0.0f;
    float nearSurfaceDensity = 0.0f;
    float visibilityLoss = 0.0f;
};

struct LightingState
{
    float sunTransmittance = 1.0f;
    float ambientSuppression = 0.0f;
    float cloudShadow = 0.0f;
    float oceanHighlightSuppression = 0.0f;
};

struct WindLayerState
{
    XMFLOAT2 direction{0.0f, 1.0f};
    float speed = 0.0f;
    // Integrated velocity in cloud phase units. Shader domains consume this
    // instead of direction * absolute time, so turning wind cannot rotate the
    // complete cloud field in a single frame.
    XMFLOAT2 advection{0.0f, 0.0f};
};

struct AtmosphericWindState
{
    WindLayerState surface{};
    WindLayerState lowCloud{};
    WindLayerState highCloud{};
    float verticalShearDegrees = 0.0f;
};

struct WeatherFieldProbe
{
    XMFLOAT2 worldPosition{0.0f, 0.0f};
    WeatherFieldSample cpu{};
    WeatherFieldSample gpuUpload{};
    CloudState cloud{};
    CloudState gpuCloud{};
    HighCloudState highCloud{};
    RainState rain{};
    FogState fog{};
    LightingState lighting{};
    AtmosphericWindState wind{};
    float cpuGpuMaxError = 0.0f;
    float resolveMaxError = 0.0f;
    float wrapMaxError = 0.0f;
};

struct LocalEnvironmentState
{
    bool initialized = false;
    WeatherFieldSample field{};
    CloudState cloud{};
    HighCloudState highCloud{};
    RainState rain{};
    FogState fog{};
    LightingState lighting{};
    float targetSurfaceWind = 0.0f;
    float targetSeaEnergy = 0.0f;
    float targetVisibility = 1.0f;
    float targetSailForce = 0.0f;
    float surfaceWind = 0.0f;
    float seaEnergy = 0.0f;
    float visibility = 1.0f;
    float sailForce = 0.0f;
};

struct ShipBuoyancyDebugState
{
    bool valid = false;
    int buoyancyPointCount = 0;
    float averageWater = 0.0f;
    float depthRatio = 0.0f;
    float wavePitch = 0.0f;
    float waveRoll = 0.0f;
    float loadTrim = 0.0f;
    float loadList = 0.0f;
    float targetBob = 0.0f;
    float targetPitch = 0.0f;
    float targetRoll = 0.0f;
    float dynamicWater = 0.0f;
    float waveResponse = 0.0f;
    float loadResponse = 0.0f;
    float rightingScale = 0.0f;
    float bowWater = 0.0f;
    float sternWater = 0.0f;
    float bowCrest = 0.0f;
    float bowImpact = 0.0f;
    float sternWake = 0.0f;
    float bowDepth = 0.0f;
    float midDepth = 0.0f;
    float deckClearance = 0.0f;
    float headSea = 0.0f;
    float bowSubmergeTime = 0.0f;
    float bowLiftAssist = 0.0f;
    float wavePassEnergy = 0.0f;
    float wavePassHeave = 0.0f;
    float wavePassPitch = 0.0f;
    float wavePassRoll = 0.0f;
    float turnRoll = 0.0f;
    float sailHeel = 0.0f;
    float sideWaveRoll = 0.0f;
    float sideImpactRoll = 0.0f;
    float sideImpact = 0.0f;
};

struct ShipWaterContactSample
{
    XMFLOAT3 worldPosition{0.0f, 0.0f, 0.0f};
    XMFLOAT3 waterNormal{0.0f, 1.0f, 0.0f};
    XMFLOAT3 relativeVelocity{0.0f, 0.0f, 0.0f};
    float immersion = 0.0f;
    float normalImpact = 0.0f;
    float tangentialSpeed = 0.0f;
    float crest = 0.0f;
};

struct ShipWaterInteractionState
{
    bool valid = false;
    ShipWaterContactSample bowLeft;
    ShipWaterContactSample bowRight;
    std::array<ShipWaterContactSample, 4> sideLeft{};
    std::array<ShipWaterContactSample, 4> sideRight{};
    ShipWaterContactSample sternLeft;
    ShipWaterContactSample sternRight;
    float forwardSpeed = 0.0f;
    float forwardFroude = 0.0f;
    float turnEnergy = 0.0f;
    float brakingEnergy = 0.0f;
    float waveImpactEnergy = 0.0f;
};

struct ShipSplashContactHistory
{
    XMFLOAT3 position{};
    float depth = 0.0f;
    float emission = 0.0f;
    float cooldown = 0.0f;
    float closingSpeed = 0.0f;
    bool initialized = false;
    bool armed = false;
};

struct ShipSplashRuntime
{
    float cameraImpactCooldown = 0.0f;
    std::array<ShipSplashContactHistory, 12> contacts{};
    XMFLOAT3 previousShipPosition{};
    XMFLOAT3 previousSplashPose{}; // bob, pitch, roll of the rendered hull
    float previousYaw = 0.0f;
    float previousTime = 0.0f;
    uint64_t previousHullHash = 0;
    bool initialized = false;
    uint32_t seed = 0x51A5u;
    uint64_t nextEvent = 1, bowEvents = 0, sideEvents = 0, landings = 0;
    uint64_t emitted = 0;
    uint64_t bowSheets = 0, bowFragments = 0, bowMist = 0, wakeReturns = 0;
    size_t peakParticles = 0;
    float lastImpact = 0.0f, lastClosingSpeed = 0.0f;
    XMFLOAT3 lastImpactPosition{};
    int lastContact = -1;
    bool previewRequested = false;
    bool entryPreviewActive = false;
    float entryPreviewTime = 0.0f;
    ShipSplashContactHistory entryPreview;
    uint64_t entryPreviewEvents = 0;
};



enum class ActionArenaPhase
{
    Combat,
    RewardChoice,
    Preparation,
    Defeat
};

enum class OceanGpuPass : size_t
{
    Reflection,
    Wake,
    Opaque,
    Ocean,
    Shoreline,
    WaterParticles,
    WindVisual,
    AtmosphereRaymarch,
    AtmosphereComposite,
    TransparentEffects,
    WaterProbe, // Independent Stage B parent interval, never inside Ocean.
    // Children of Ocean; excluded from whole-water totals to avoid double counting.
    OceanCopy,
    OceanFar,
    OceanNear,
    CrestSprayUpdate,
    CrestSprayDraw,
    CloudVolumeDensitySun,
    CloudVolumeTemporal,
    Shadow,
    LadderDeform,
    CloudPipeline, // Parent: trace, temporal and full-resolution atmosphere/cloud composition.
    FrameTotal, // Render entry to final HUD/tools; excludes Present/CPU simulation.
    WaterDepthCopy, // Recording-only child of WaterParticles; preserves all older indices.
    WaterOrderedDraw, // Recording-only ordered object submission, excludes crest spray.
    WakeBufferUpload, // Recording-only child of Wake; structured buffers, after CPU preparation.
    WakeMapDraw, // Recording-only child of Wake; bind, clear, map draws and restore.
    WakeNearMapDraw, // Recording-only nonoverlapping children of WakeMapDraw.
    WakeFarMapDraw,
    WakeSwimmerMapDraw,
    RainAirborne, // Recording-only actual rain draws; excludes CPU preparation.
    RainImpacts, // Recording-only rain impact draw submission.
    InteractionV2, // Local heightfield update, separate from the wake maps and the sea draws.
    PlanarSky,
    PlanarScene,
    MainSky,
    ProbeTrace,
    ProbeMips,
    NearCloudShadow,
    FarCloudShadow,
    OceanColorCopy,
    OceanDepthCopy,
    Count
};

constexpr size_t kOceanGpuPassCount = static_cast<size_t>(OceanGpuPass::Count);

struct DebugGpuPassTiming
{
    uint64_t lastMeasuredFrame = 0;
    float lastMeasuredMs = 0;
    uint64_t sourceFrame = 0; // Original Render serial, including invalid/not-executed results.
    float ms = 0.0f;
    float averageMs = 0.0f;
    float peakMs = 0.0f;
    float samplePeakMs = 0.0f;
    float sampleTime = 0.0f;
    bool hasResult = false;
    bool hasTiming = false;
    bool executed = false;
};

constexpr int kWeatherRainImpactBands = 3;
constexpr int kWeatherRainImpactsPerBand = 38;
constexpr int kWeatherRainImpactCandidates = kWeatherRainImpactBands * kWeatherRainImpactsPerBand;
struct WeatherRainImpactAnchor
{
    bool valid = false;
    int cycle = 0;
    XMFLOAT3 position{};
    XMFLOAT2 weatherPosition{};
    float windYaw = 0.0f;
};

struct GameState
{
    PirateProgression::VoyageProgress progression;
    // Authored player rig; persisted with the current save format.
    float fixedShipSailOpen = 1.0f;
    float fixedShipSailTarget = 1.0f;
    GameFlow flow = GameFlow::MainMenu;
    bool actionTestArena = false;
    int actionTestEnemyKindIndex = 0;
    bool actionTestEnemiesAttack = true;
    int actionTestWeaponSkillIndex = static_cast<int>(WeaponSkillId::Cutlass);
    ActionArenaPhase actionArenaPhase = ActionArenaPhase::Combat;
    int actionArenaWave = 0;
    float actionArenaPreparationTimer = 0.0f;
    std::array<int, 3> actionArenaRewardItems{{-1, -1, -1}};
    std::array<int, 3> actionArenaRewardRarities{{0, 0, 0}};
    std::array<int, 3> actionArenaExtraRewardItems{{-1, -1, -1}};
    uint32_t actionArenaRunSeed = 0u;
    uint32_t worldSeed = kGoldenSliceWorldSeed;
    Camera camera;
    CrewStats crew;
    ShipStats ship;
    ShipPhysicsCache shipPhysics;
    CrewCommand crewCommand = CrewCommand::Follow;
    CrewCommandSquad crewCommandSquad = CrewCommandSquad::All;
    bool crewFollowMode = false;
    CrewBehaviorState crewBehaviorState = CrewBehaviorState::FreeAction;
    XMFLOAT3 shipPosition{0.0f, 0.0f, 0.0f};
    XMFLOAT2 shipVelocity{0.0f, 0.0f};
    float shipYaw = 0.0f;
    float shipSpeed = 0.0f;
    float shipAngularVelocity = 0.0f;
    float shipRudder = 0.0f;
    float shipGroundingAmount = 0.0f;
    bool shipGrounded = false;
    int shipGroundedIslandIndex = -1;
    int shipSprayLodLevel = 0;
    int shipSprayLodBudget = 72;
    float shipBuoyancyBob = 0.0f;
    float shipBuoyancyPitch = 0.0f;
    float shipBuoyancyRoll = 0.0f;
    float shipBuoyancyBobVelocity = 0.0f;
    float shipBuoyancyPitchVelocity = 0.0f;
    float shipBuoyancyRollVelocity = 0.0f;
    bool shipBuoyancyInitialized = false;
    ShipBuoyancyDebugState shipBuoyancyDebug;
    ShipWaterInteractionState shipWaterInteraction;
    XMFLOAT4X4 shipWaterPreviousWorld{};
    bool shipWaterPreviousWorldValid = false;
    ShipSplashRuntime shipSplash;
    float shipBowImpact = 0.0f;
    float shipBowImpactImpulse = 0.0f;
    float shipBowImpactCooldown = 0.0f;
    float shipBowSubmergeTimer = 0.0f;
    std::array<bool, 3> shipBowPointAboveWater{};
    float shipSideImpact = 0.0f;
    float shipSideImpactImpulse = 0.0f;
    float shipSideImpactCooldown = 0.0f;
    float shipSideImpactSide = 0.0f;
    std::array<bool, 4> shipSidePointAboveWater{};
    float shipSternDragWake = 0.0f;
    float shipSailEfficiency = 1.0f;
    float shipSailPower01 = 0.0f;
    std::array<float, 4> builtInSailOpenAmounts{1.0f, 1.0f, 1.0f, 1.0f};
    std::array<float, 4> builtInSailTargetOpenAmounts{1.0f, 1.0f, 1.0f, 1.0f};
    int sailHoldTargetKind = 0;
    int sailHoldTargetIndex = -1;
    float sailHoldTimer = 0.0f;
    float sailHoldRequired = 0.75f;
    float sailHoldProgress = 0.0f;
    bool sailHoldConsumed = false;
    bool sailHoldArmed = false;
    float shipEngineFuelAccumulator = 0.0f;
    float shipEngineFuelWarningTimer = 0.0f;
    float shipAnchorDrop = 0.0f;
    bool shipAnchorDeployed = false;
    float shipAnchorWarningTimer = 0.0f;
    float oceanWaveImpact = 0.0f;
    float oceanImpactDrag = 0.0f;
    float oceanLeeway = 0.0f;
    float oceanWaveSet = 0.0f;
    XMFLOAT2 oceanCurrent{0.0f, 0.0f};
    StormOceanParams stormOcean;
    uint32_t weatherSeed = kGoldenSliceWorldSeed;
    std::array<WeatherBlob, kMaxWeatherBlobs> weatherBlobs{};
    int weatherBlobCount = 0;
    WeatherBlend targetWeatherBlend;
    WeatherBlend currentWeatherBlend;
    uint32_t weatherRevision = 0;
    std::array<WeatherFieldSample, kWeatherFieldTexelCount> weatherFieldPrevious{};
    std::array<WeatherFieldSample, kWeatherFieldTexelCount> weatherField{};
    std::array<WeatherFieldSample, kWeatherFieldTexelCount> weatherFieldNext{};
    uint32_t weatherFieldRevision = 0;
    float weatherFieldChangeMetric = 0.0f;
    float weatherFieldUpdateAccumulator = 0.0f;
    float weatherFieldInterpolationAlpha = 1.0f;
    bool weatherFieldTransitionActive = false;
    bool weatherFieldForceImmediate = true;
    bool weatherFieldWide = false;
    float weatherFieldTransitionDuration = kWeatherFieldUpdateInterval;
    bool weatherFieldGpuDirty = true;
    WeatherFieldProbe weatherFieldProbe{};
    LocalEnvironmentState localEnvironment{};
    std::array<LightningEvent, kMaxLightningEvents> lightningEvents{};
    float lightningEventCharge = 0.0f;
    uint32_t lightningEventCounter = 0;
    XMFLOAT2 lightningLastStrikePosition{0.0f, 0.0f};
    bool lightningLastStrikeValid = false;
    float lightningFlashIntensity = 0.0f;
    XMFLOAT2 windDirection{0.0f, 1.0f};
    float windStrength = 0.0f;
    float windGust = 0.0f;
    float windTurbulence = 0.0f;
    AtmosphericWindState atmosphericWind{};
    bool debugWindSimulationPaused = false;
    bool debugWindVisualsEnabled = true;
    bool debugWindVisualAnimationPaused = false;
    float debugWindFrozenSurfaceWind = 0.0f;
    bool debugWindFrozenSurfaceWindValid = false;
    // Experimental visual semantics are independent A/B switches and default
    // off so the authoritative High path remains visually unchanged.
    bool debugWindGustPackets = false;
    bool debugWindHeightLayers = false;
    bool debugWindApparentDirection = false;
    bool debugWindTrailingBias = false;
    bool debugWindIntegratedAdvection = false;
    bool debugWindAnalyticFog = false;
    bool debugWindPostAtmosphere = false;
    bool debugWindPremultipliedAlpha = false;
    bool debugWindDepthBuckets = false;
    bool debugWindAdaptiveCap = false;
    XMFLOAT3 previousShipPosition{0.0f, 0.0f, 0.0f};
    float cannonCooldown = 0.0f;
    SceneKind scene = SceneKind::WorldMap;
    PlayerMode mode = PlayerMode::ShipSteering;
    PlayerWaterState playerWaterState = PlayerWaterState::SurfaceFloating;
    float playerWaterExhaustionTimer = 0.0f;
    ShipArea shipArea = ShipArea::Deck;
    XMFLOAT3 captainLocal{0.0f, 0.76f, -0.85f};
    XMFLOAT3 captainPosition{0.0f, 0.76f, 0.0f};
    float captainYaw = 0.0f;
    float desiredFacingYaw = 0.0f;
    float captainY = 0.82f;
    float jumpVelocity = 0.0f;
    float playerJumpBufferTimer = 0.0f;
    float playerCoyoteTimer = 0.0f;
    float playerJumpAssistDisplayTimer = 0.0f;
    int playerJumpAssistKind = 0; // 0 direct/none, 1 buffered, 2 coyote
    float playerAirborneTimer = 0.0f;
    float playerPeakFallSpeed = 0.0f;
    float playerLandingDisplayTimer = 0.0f;
    float playerLastLandingImpactSpeed = 0.0f;
    int playerLandingKind = 0; // 0 none, 1 light, 2 medium, 3 heavy
    bool playerWasAirborne = false;
    XMFLOAT2 playerPlanarVelocity{0.0f, 0.0f};
    float playerMovementLeanPitch = 0.0f;
    float playerMovementLeanRoll = 0.0f;
    PlayerMovementDebugState playerMovementDebug;
    bool playerJumpAnimationActive = false;
    float playerJumpAnimationTimer = 0.0f;
    float playerLandAnimationTimer = 0.0f;
    float playerLandAnimationDuration = 0.28f;
    float playerSwimAnimationBlend = 0.0f;
    int playerHealth = 100;
    int playerMaxHealth = 100;
    // Visual action clocks are explicit gameplay-to-animation signals. They
    // are transient and never replace health, knockback, or control logic.
    float playerHitReactionTimer = 0.0f;
    float playerHitReactionDuration = 0.3333333f;
    float playerHitReactionWeight = 0.0f;
    float playerHitReactionYawOffset = 0.0f;
    float playerHitReactionPitch = 0.0f;
    float playerHitReactionRoll = 0.0f;
    // First-person damage feedback is a transient presentation signal. Source
    // direction is stored in camera space so the HUD remains readable even
    // when character facing and view facing differ.
    float playerDamageFeedbackTimer = 0.0f;
    float playerDamageFeedbackDuration = 0.0f;
    float playerDamageFeedbackStrength = 0.0f;
    float playerDamageFeedbackFront = 0.0f;
    float playerDamageFeedbackSide = 0.0f;
    bool playerDamageFeedbackRanged = false;
    bool playerDamageFeedbackUnblockable = false;
    float playerDeathAnimTimer = 0.0f;
    float stamina = 1.0f;
    float playerRagePotionTimer = 0.0f;
    float playerToughnessPotionTimer = 0.0f;
    float playerStaminaPotionTimer = 0.0f;
    float playerFireEnchantTimer = 0.0f;
    float playerLightningEnchantTimer = 0.0f;
    XMFLOAT3 weaponArcLightPosition{};
    float weaponArcLightPulse = 0.0f;
    float weaponArcLightFrameTime = -1.0f;
    float playerStaminaWarningTimer = 0.0f;
    float playerHunger = 1.0f;
    float playerHydration = 1.0f;
    float playerStarvationDamageTimer = 0.0f;
    float playerDehydrationDamageTimer = 0.0f;
    float playerStaminaRecoveryDelay = 0.0f;
    float playerMorale = 0.5f;
    float playerReload = 0.0f;
    float playerRangedReloadDuration = 0.0f;
    float playerMeleeCooldown = 0.0f;
    float playerMoveAnim = 0.0f;
    // Display-only locomotion phase. Lives in GameState so new games and loads
    // cannot inherit the previous session's Runner animation cycle.
    float playerVisualMoveInputPhase = 0.0f;
    float playerVisualMoveDisplayPhase = 0.0f;
    bool playerMoving = false;
    float playerRangedAnim = 0.0f;
    // Runtime transaction only; saves never resume a half-finished throw.
    bool playerThrowActive = false;
    bool playerThrowReleased = false;
    int playerThrowItem = -1;
    int playerThrowSlot = -1;
    int playerThrowCharges = 0;
    uint32_t playerThrowAffixes = 0;
    int playerThrowStartHealth = 0;
    int playerThrowIsland = -1;
    SceneKind playerThrowScene = SceneKind::WorldMap;
    PlayerMode playerThrowMode = PlayerMode::IslandWalk;
    XMFLOAT3 playerThrowLastPosition{};
    float playerThrowTimer = 0.0f;
    bool playerItemUseActive = false;
    int playerItemUseInventorySlot = -1;
    int playerItemUseHeldSlot = -1;
    int playerItemUseItemIndex = -1;
    float playerItemUseTimer = 0.0f;
    float playerItemUseDuration = 0.0f;
    int playerItemUseStartHealth = 0;
    SceneKind playerItemUseScene = SceneKind::WorldMap;
    float meleeAnim = 0.0f;
    bool meleeCrit = false;
    bool playerMeleeActive = false;
    bool playerMeleeQueued = false;
    PlayerWeaponAction playerWeaponAction = PlayerWeaponAction::Normal;
    PlayerWeaponAction playerQueuedWeaponAction = PlayerWeaponAction::Normal;
    bool playerWeaponActionQueued = false;
    bool playerNormalAttackHeld = false;
    bool playerSpecialHeld = false;
    bool playerMeleeHitApplied = false;
    bool playerMeleeArmed = false;
    int playerMeleeItemIndex = -1;
    int playerMeleeComboIndex = 0;
    int playerMeleeGraceComboIndex = 0;
    float playerMeleeTimer = 0.0f;
    float playerMeleeDuration = 0.0f;
    float playerMeleeLungeApplied = 0.0f;
    float playerMeleeComboGrace = 0.0f;
    int playerMeleeAttackSerial = 0;
    float playerMeleeSweepProgress = 0.0f;
    XMFLOAT3 playerMeleePreviousSweepOrigin{0.0f, 0.0f, 0.0f};
    float playerMeleePreviousSweepYaw = 0.0f;
    bool playerMeleePreviousSweepPoseValid = false;
    int playerMeleePreviousSweepAttackSerial = -1;
    int playerMeleeAssistTarget = -1;
    float playerMeleeAssistOriginYaw = 0.0f;
    XMFLOAT3 playerRenderedBladeRoot{0.0f, 0.0f, 0.0f};
    XMFLOAT3 playerRenderedBladeTip{0.0f, 0.0f, 0.0f};
    bool playerRenderedBladeValid = false;
    std::array<BladeFireMotionState, 11> bladeFireMotion{}; // player + ten crew slots
    std::array<XMFLOAT3, 11> bladeFireVisualTips{}; // model tips, independent of combat/trails
    bool playerRenderedBladeFirstPerson = false;
    int playerRenderedBladeAttackSerial = -1;
    float playerBladeProxyError = 0.0f;
    float playerAttackInputBufferTimer = 0.0f;
    bool playerSprintAttack = false;
    bool playerSprintAttackBlocked = false;
    float firstPersonLookSwayYaw = 0.0f;
    float firstPersonLookSwayPitch = 0.0f;
    float playerCombatHitStopTimer = 0.0f;
    // Aggregate feedback telemetry only. Actor-local timers own the actual
    // pause; this value must never freeze the whole simulation.
    float combatHitStopTimer = 0.0f;
    CameraImpulse cameraImpulse;
    float combatFeedbackClock = 0.0f;
    bool playerDodgeActive = false;
    float playerDodgeTimer = 0.0f;
    float playerDodgeDuration = 0.32f;
    float playerDodgeDistance = 2.20f;
    float playerDodgeApplied = 0.0f;
    XMFLOAT3 playerDodgeStartPosition{0.0f, 0.0f, 0.0f};
    float playerDodgeStartGroundY = 0.0f;
    float playerDodgeCooldown = 0.0f;
    float playerDodgeInputBufferTimer = 0.0f;
    float playerGuardInputBufferTimer = 0.0f;
    float playerDodgeInvulnerableTimer = 0.0f;
    float playerDodgeCounterWindowTimer = 0.0f;
    XMFLOAT3 playerDodgeDirection{0.0f, 0.0f, -1.0f};
    bool playerGuardActive = false;
    float playerParryWindowTimer = 0.0f;
    float playerGuardBreakTimer = 0.0f;
    float playerGuardBlend = 0.0f;
    float playerGuardImpactTimer = 0.0f;
    float playerParryRecoilTimer = 0.0f;
    float playerParryCounterWindowTimer = 0.0f;
    int playerParryCounterTarget = -1;
    bool playerParryCounterActive = false;
    bool playerParryCounterHit = false;
    bool playerExecutionActive = false;
    int playerExecutionTarget = -1;
    bool playerRangedAiming = false;
    int playerRangedItemIndex = -1;
    PlayerRangedAction playerRangedAction = PlayerRangedAction::Normal;
    PlayerRangedAction playerQueuedRangedAction = PlayerRangedAction::Normal;
    float playerRangedAimBlend = 0.0f;
    float playerRangedRecoil = 0.0f;
    bool playerBowCharging = false;
    float playerBowCharge = 0.0f;
    bool playerBowExplosiveCharging = false;
    float playerBowReleaseTimer = 0.0f;
    float playerBowReleaseStrength = 0.0f;
    HeldWeaponKind heldWeapon = HeldWeaponKind::None;
    float heldWeaponTimer = 0.0f;
    float playerSkillPracticeTimer = 0.0f;
    float playerRecoveryTimer = 0.0f;
    float playerControlLockTimer = 0.0f;
    float playerSlowTimer = 0.0f;
    XMFLOAT3 playerKnockbackVelocity{0.0f, 0.0f, 0.0f};
    float playerGrappleMomentumTimer = 0.0f;
    XMFLOAT3 playerGrappleAnchor{0.0f, kCaptainGroundY, 0.0f};
    XMFLOAT3 playerGrappleStart{0.0f, kCaptainGroundY, 0.0f};
    XMFLOAT3 playerGrappleVelocity{0.0f, 0.0f, 0.0f};
    XMFLOAT3 playerGrappleTip{0.0f, kCaptainGroundY, 0.0f};
    GrappleStyle playerGrappleStyle = GrappleStyle::None;
    float playerGrappleCooldown = 0.0f;
    float playerGrappleCooldownMax = 0.0f;
    float playerGrappleCooldownFlashTimer = 0.0f;
    float playerGrappleTimer = 0.0f;
    float playerGrappleMaxTime = 0.0f;
    float playerGrappleRopeLength = 0.0f;
    float playerGrappleDistanceMoved = 0.0f;
    XMFLOAT3 playerGrappleFireStart{0.0f, kCaptainGroundY, 0.0f};
    XMFLOAT3 playerGrappleFireEnd{0.0f, kCaptainGroundY, 0.0f};
    float playerGrappleFireTimer = 0.0f;
    float playerGrappleFireDuration = 0.0f;
    float playerGrappleRetractTimer = 0.0f;
    float playerGrappleRetractDuration = 0.0f;
    int playerGrappleTargetUnit = -1;
    int playerGrappleHitUnit = -1;
    bool playerGrappleActive = false;
    bool playerGrappleFiring = false;
    bool playerGrappleRetracting = false;
    bool playerGrappleHasAnchor = false;
    bool playerGrappleAutoAnchor = false;
    bool playerGrappleHoldRequired = false;
    bool playerGrapplePullsTarget = false;
    float playerShipEdgeExitIntentTimer = 0.0f;
    bool playerClimbingShipLadder = false;
    // Port/starboard are independent; a new voyage starts with both rolled up.
    std::array<bool, 2> ownShipBoardingLadderDeployed{};
    // Transient town traversal is never serialized; saves wait for a landing.
    struct TownLadderTraversal
    {
        bool active = false, ascending = true, approaching = true;
        int islandIndex = -1;
        uint32_t worldSeed = 0;
        float distance = 0, approachTime = 0, posePhase = 0, poseBlend = 0;
        XMFLOAT3 approachStart{};
    } townLadder;
    float playerBoardShipTimer = 0.0f;
    float playerBoardShipDuration = 0.0f;
    float playerBoardShipSnapDuration = 0.24f;
    int playerBoardShipSide = 1;
    int playerBoardShipTarget = 0; // Runtime ladder owner: own ship 0, enemy slot + 1.
    float playerBoardShipStartYaw = 0.0f;
    XMFLOAT3 playerBoardShipStart{0.0f, kCaptainGroundY, 0.0f};
    XMFLOAT3 playerBoardShipSnap{0.0f, kCaptainGroundY, 0.0f};
    XMFLOAT3 playerBoardShipAttachLocal{}; // Temporary ladder attachment, not saved.
    XMFLOAT3 playerBoardShipEnd{0.0f, kDeckGroundY, 0.0f};
    wchar_t captainName[32]{};
    wchar_t captainNameComposition[32]{};
    bool captainNameNativeEditVisible = false;
    CharacterAppearance appearance;
    int characterCreatorField = 0;
    int selectedOrigin = 0;
    int selectedAspiration = 0;
    int selectedSeaValue = 0;
    int selectedAdventurePriority = 0;
    int selectedKeepsake = 0;
    CharacterStats playerStats;
    Equipment playerEquipment;
    std::vector<PirateProgression::DeathDropBag> deathDropBags;
    uint64_t nextDeathDropId = 1;
    int deathProtectedQuickSlots = 0;
    std::array<int, kInventoryRecordCount> inventory{};
    std::array<int, kInventoryRecordCount> inventoryCharges{};
    std::array<uint32_t, kInventoryRecordCount> inventoryAffixes{};
    std::array<int, kInventoryRecordCount> inventoryGridX{};
    std::array<int, kInventoryRecordCount> inventoryGridY{};
    std::array<bool, kInventoryRecordCount> inventoryGridRotated{};
    std::array<int, kInventoryRecordCount> inventoryContainer{};
    std::array<uint64_t, kInventoryRecordCount> inventoryChestId{};
    std::array<HeldItemSlot, kHeldItemSlotCount> heldItemSlots{};
    int heldItemSlot = 0;
    std::array<Equipment, 10> crewEquipment{};
    std::array<CrewMember, 10> crewMembers{};
    std::array<XMFLOAT3, 10> deckCrewPositions{};
    std::array<ShipArea, 10> deckCrewAreas{};
    int inventorySelection = 0;
    int crewSelection = 0;
    int inventoryTab = kInventoryTabItems;
    int captainAttributeSelection = 0;
    std::array<int, 5> pendingCaptainAttributes{};
    int weaponSkillPageSelection = static_cast<int>(WeaponSkillId::Cutlass);
    bool inventorySelectionReady = false;
    int inventorySelectedEquipmentSlot = -1;
    int inventoryEquipmentLastClickSlot = -1;
    uint64_t inventoryEquipmentLastClickMs = 0;
    bool inventoryDragging = false;
    bool inventoryClickCarry = false;
    bool inventoryDragMoved = false;
    bool inventoryDragOverGrid = false;
    bool inventoryDragFits = false;
    int inventoryDragSourceItem = -1;
    float inventoryPressX = 0.0f;
    float inventoryPressY = 0.0f;
    int inventoryDragSlot = -1;
    int inventoryDragHeldSlot = -1;
    int inventoryDragContainer = kInventoryContainerBackpack;
    bool inventoryDragRotated = false;
    int inventoryDragHoverX = -1;
    int inventoryDragHoverY = -1;
    float inventoryDragPointerX = 0.0f;
    float inventoryDragPointerY = 0.0f;
    float inventoryDragGrabX = 0.5f;
    float inventoryDragGrabY = 0.5f;
    bool inventoryContextOpen = false;
    int inventoryContextSlot = -1;
    int inventoryContextHeldSlot = -1;
    int inventoryContextEquipmentSlot = -1;
    float inventoryContextX = 0.0f;
    float inventoryContextY = 0.0f;
    bool inventoryOpen = false;
    bool storageChestOpen = false;
    uint64_t activeStorageChestId = 0;
    NarrativeState narrative;
    OnboardingRuntime onboarding;
    FirstContractRuntime firstContract;
    QuestBoardRuntime questBoard;
    bool pauseMenuOpen = false;
    int pauseMenuTab = 0;
    int townQuality = 0; // 0 High, 1 Balanced, 2 Performance (experimental).
    int townCloudPrecision = -1; // -1 follow town quality, 0 original, 2 half, 3 quarter.
    int townReflectionPrecision = 0; // 0 original, 1 1440x810, 2 960x540.
    int townWaterQuality = -1; // -1 original; 0 High, 1 Medium, 2 Low, homeport land Performance only.
    float masterVolume = 1.0f;
    float musicVolume = 0.70f;
    float ambientVolume = 1.0f;
    float voiceVolume = 1.0f;
    float mouseSensitivity = 1.0f;
    bool saveMenuOpen = false;
    bool saveMenuLoadMode = false;
    int saveMenuSelection = 0;
    bool shopOpen = false;
    bool shopSellMode = false;
    ShopKind activeShop = ShopKind::General;
    int activeShopTier = 1;
    int activeShopIndex = -1;
    uint32_t activeShopSeed = 0;
    int activeShopPricePercent = 100;
    int activeShopStockCycle = 0;
    char activeShopDialogue[96]{};
    int shopSelection = 0;
    bool shopSelectionReady = false;
    bool shopDragging = false;
    bool shopDragPending = false;
    bool shopDragFromOffer = false;
    int shopDragOfferIndex = -1;
    int shopDragInventorySlot = -1;
    bool shopDragRotated = false;
    int shopDragHoverContainer = -1;
    int shopDragHoverX = -1;
    int shopDragHoverY = -1;
    bool shopDragSnapped = false;
    float shopDragPressX = 0.0f;
    float shopDragPressY = 0.0f;
    float shopDragPointerX = 0.0f;
    float shopDragPointerY = 0.0f;
    float shopDragGrabX = 0.5f;
    float shopDragGrabY = 0.5f;
    int shopHoverOfferIndex = -1;
    int shopHoverInventorySlot = -1;
    int shopStorageContainer = kInventoryContainerBackpack;
    uint64_t shopStorageChestId = 0;
    int shipMaterials = 16;
    std::array<bool, kHullDamageSpotCount> shipBreaches{};
    // Runtime repair generations prevent two workers completing the same job.
    // Not serialized: ongoing repair actions are not resumed from saves.
    std::array<uint64_t, kHullDamageSpotCount> shipRepairRevision{};
    uint64_t playerRepairRevision = 0;
    float shipLeakAccumulator = 0.0f;
    float shipStormStress = 0.0f;
    float shipImpactCooldown = 0.0f;
    int shipDamageStress = 0;
    bool shipBuildSelected = false;
    XMFLOAT3 shipBuildPosition{};
    bool playerRepairing = false;
    float playerRepairTimer = 0.0f;
    float playerRepairDuration = 0.0f;
    int playerRepairSpot = -1;
    int landedIslandIndex = -1;
    XMFLOAT3 townDockPosition{0.0f, 0.75f, -16.5f};
    XMFLOAT3 townTavernPosition{-7.0f, 0.75f, 7.5f};
    std::array<ShopKind, 6> sceneShopKinds{};
    std::array<XMFLOAT3, 6> sceneShopPositions{};
    std::array<float, 6> sceneShopScales{};
    std::array<float, 6> sceneShopYaws{};
    int sceneShopCount = 0;
    int sceneTier = 1;
    std::vector<Island> islands;
    std::vector<Captain> captains;
    std::vector<PirateGrid> pirateGrids;
    SeaEncounterDirectorState seaEncounter;
    std::array<NamedCaptainProgress, 4> namedCaptains{};
    int ordinaryShipVictories = 0;
    int lastSafeTownIslandIndex = -1;
    std::vector<Projectile> projectiles;
    std::vector<NavalCannonDischarge> navalCannonDischarges;
    std::vector<ShipStation> shipStations;
    uint64_t nextShipStationId = 1;
    std::vector<FootUnit> footUnits;
    std::vector<FootShot> footShots;
    std::vector<ScenePickup> scenePickups;
    std::vector<SceneBreakableBarrel> sceneBreakableBarrels;
    std::vector<LootContainer> lootContainers;
    int playerCrewRescueTarget = -1;
    float playerCrewRescueProgress = 0.0f;
    float playerCrewRescueDuration = 0.0f;
    bool playerCrewRescueUsesBandage = false;
    bool lootContainerOpen = false;
    int activeLootContainer = -1;
    std::vector<SceneRecruit> sceneRecruits;
    std::vector<HitEffect> effects;
    std::vector<ExplosionEffect> explosions;
    std::vector<BeamWaterPulse> beamWaterPulses;
    std::vector<ExplosionParticle> explosionParticles;
    ExplosionWaterLanding::Accumulator explosionWaterLandings;
    uint32_t nextExplosionSeed = 1u;
    std::vector<TrollRockProjectile> trollRocks;
    std::vector<MonsterSpellProjectile> monsterSpells;
    std::vector<MonsterTidePool> monsterTidePools;
    std::vector<PlayerThrowableProjectile> playerThrowables;
    std::vector<BurningArea> burningAreas;
    WeaponTrail playerWeaponTrail;
    std::vector<WeaponTrail> detachedWeaponTrails;
    // Sequence used by contact breakup seeds; impacts enter wake history directly.
    uint64_t waterImpactSerial = 0;
    std::vector<ShipSprayParticle> shipSprayParticles;
    std::vector<DamageNumber> damageNumbers;
    std::vector<DeckHazard> deckHazards;
    int pendingRecruitIndex = -1;
    bool shipBattleActive = false;
    bool navalHudHidden = false; // Runtime-only, reset for each encounter.
    ShipBattlePhase shipBattlePhase = ShipBattlePhase::None;
    bool shipBattleScuttling = false; // Runtime reward lock while wrecks submerge.
    std::wstring shipBattleScuttleMessage;
    int activePirateGridIndex = -1;
    std::array<ShipBattleEnemyShip, kMaxShipBattleEnemyShips> enemyShips{};
    int enemyShipCount = 0;
    int boardingEnemyShipIndex = 0;
    int enemyShipTier = 1;
    int enemyShipHull = 100;
    int enemyShipMaxHull = 100;
    int enemyShipCannons = 1;
    XMFLOAT3 enemyShipPosition{0.0f, 0.0f, 26.0f};
    float enemyShipApproach = 0.0f;
    float enemyShipReload = 2.0f;
    float shipBattleTimer = 0.0f;
    FireDoctrine fireDoctrine = FireDoctrine::Balanced;
    BroadsideRuntime portBroadside;
    BroadsideRuntime starboardBroadside;
    float shipBattleEscapeTimer = 0.0f;
    float playerRigging = 100.0f;
    float playerMaxRigging = 100.0f;
    float playerFlooding = 0.0f;
    BroadsideSide selectedBroadsideSide = BroadsideSide::Port;
    CannonAmmoKind selectedCannonAmmo = CannonAmmoKind::Round;
    float cannonCommandCooldown = 0.0f;
    float cannonCrewFatigue = 0.0f;
    float shipBattleFirePressure = 0.0f;
    float shipBattleArrowWarning = 0.0f;
    XMFLOAT3 shipBattleArrowWarningPosition{0.0f, kDeckGroundY, 0.0f};
    ShipBattleRuntimeFeedback shipBattleFeedback;
    float grappleCooldown = 0.0f;
    float grappleTimer = 0.0f;
    float grappleDuration = 0.0f;
    XMFLOAT3 grappleStart{0.0f, kDeckGroundY, 0.0f};
    XMFLOAT3 grappleTarget{0.0f, kDeckGroundY, 0.0f};
    bool grappleActive = false;
    bool shipBattleBoardersSpawned = false;
    bool shipBattleWon = false;
    bool shipBattleLost = false;
    bool enemyHelmSecured = false;
    int mapShipX = 0;
    int mapShipZ = 0;
    int mapSelectedX = 0;
    int mapSelectedZ = 0;
    int mapRevealRadius = kWorldRevealRadius;
    int mapDetailRadius = kWorldRevealRadius;
    bool mapHasSelection = false;
    float mapViewOffsetX = 0.0f;
    float mapViewOffsetZ = 0.0f;
    float mapViewZoom = 1.0f;
    // Transient chart UI only; never serialized into a save slot.
    bool mapWeatherOpen = false;
    int mapWeatherLayer = 0; // 0: composite, 1: clouds, 2: precipitation
    bool mapWeatherHasProbe = false;
    XMFLOAT3 mapWeatherProbePosition{};
    std::vector<std::pair<int, int>> mapRevealedCells;
    int nearbyIslandIndex = -1;
    int autoLoadedWorldIslandIndex = -1;
    int activeWorldIslandIndex = -1;
    XMFLOAT3 cameraDesiredPosition{0.0f, 6.0f, -18.0f};
    bool cameraDesiredInitialized = false;
    // The original third-person follow solver also runs behind the eye view.
    // Melee assistance reads this reference, never the displayed eye position.
    XMFLOAT3 playerThirdPersonCameraPosition{};
    bool playerThirdPersonCameraValid = false;
    bool shipTopDownCamera = false;
    float shipTopDownCameraDistance = 34.0f;
    float shipChaseZoom = 1.0f;
    float warshipChaseCameraDistance = 22.0f;
    float warshipChaseCameraPitch = -.28f;
    bool warshipCameraActive = false;
    bool warshipCameraWasTopDown = false;
    int studyingInventorySlot = -1;
    float studyTimer = 0.0f;
    float studyDuration = 0.0f;
    bool arrivalTransitionActive = false;
    bool arrivalTransitionSceneSwitched = false;
    float arrivalTransitionTimer = 0.0f;
    float arrivalTransitionDuration = 0.8f;
    bool mouseCaptured = false;
    bool firstPerson = true;
    bool cameraOccluded = false;
    float cameraOcclusionAmount = 0.0f;
    bool playerCameraAdaptiveDampingActive = false;
    float playerCameraFollowError = 0.0f;
    float playerCameraFollowSpeed = 0.0f;
    float playerCameraFollowResponse = 0.0f;
    bool playerCameraArmInitialized = false;
    bool playerCameraOcclusionRecoveryActive = false;
    bool playerCameraOcclusionContractedThisFrame = false;
    float playerCameraArmDistance = 0.0f;
    float playerCameraArmTargetDistance = 0.0f;
    bool playerCameraLookAheadActive = false;
    XMFLOAT2 playerCameraLookAheadOffset{0.0f, 0.0f};
    XMFLOAT2 playerCameraLookAheadTarget{0.0f, 0.0f};
    bool playerCameraVerticalAnchorInitialized = false;
    bool playerCameraVerticalDampingActive = false;
    float playerCameraVerticalAnchorY = 0.0f;
    float playerCameraVerticalVelocity = 0.0f;
    float playerCameraVerticalLag = 0.0f;
    bool gameplayCameraFovActive = false;
    float gameplayCameraFovDegrees = 62.0f;
    float gameplayCameraFovTargetDegrees = 62.0f;
    bool cameraHintVisible = false;
    float cameraHintX = 0.5f;
    float cameraHintY = 0.5f;
    bool offscreenAttackWarningVisible = false;
    float offscreenAttackWarningAngle = 0.0f;
    float offscreenAttackWarningUrgency = 0.0f;
    bool offscreenAttackWarningUnblockable = false;
    bool debugCollision = false;
    bool debugIslandSurfaceDiagnostics = true;
    bool debugIslandSafeRecoveryEnabled = true;
    SafeGroundState islandSafeGround{};
    IslandSupportContinuityState islandSupportContinuity{};
    // High-resolution stylized solid pipeline diagnostics. These values are
    // intentionally runtime-only and never enter campaign save data.
    int debugStylizedBufferView = 0; // 0 final, 1 normal, 2 mask, 3 depth
    bool debugStylizedEdgesEnabled = false; // Optional via STYLIZED SOLIDS > EDGE ON/OFF.
    int debugStylizedEdgeMode = 0; // 0 depth + normal, 1 depth only, 2 normal only
    bool debugStylizedConvexLightEnabled = true;
    bool debugStylizedConcaveDarkEnabled = true;
    float debugStylizedDepthThreshold = 0.0065f;
    float debugStylizedNormalThreshold = 0.105f;
    float debugStylizedEdgeStrength = 1.0f;
    float debugStylizedConvexStrength = 0.115f;
    float debugStylizedConcaveStrength = 0.22f;
    int debugStylizedVirtualGrid = 1;
    bool actionDebugVisible = false;
    bool actionDebugPaused = false;
    bool actionDebugStepRequested = false;
    // -1 keeps normal selection; 0/1/2 locks the next humanoid enemy attack.
    int actionDebugForcedEnemyVariant = -1;
    // WM_KEYDOWN can be routed to an IME/child control after focus changes.
    // These latches let the arena reconcile physical key edges once per frame
    // without applying a hotkey twice when the window message did arrive.
    std::array<bool, 7> actionArenaHotkeyPhysicalHeld{};
      bool debugPanelOpen = false;
      // The debug workbench is intentionally transient development state.  It is
      // not serialized: opening a fresh run always starts on the overview page.
      int debugPanelPage = 0;
      float debugPanelScroll = 0.0f;
    bool debugPlayerPlanarSmoothingEnabled = true;
    bool debugPlayerFacingSmoothingEnabled = true;
    bool debugPlayerMovementLeanEnabled = true;
    bool debugPlayerSlopeProjectionEnabled = true;
    bool debugPlayerStepUpEnabled = true;
    bool debugPlayerJumpForgivenessEnabled = true;
    bool debugPlayerLandingFeedbackEnabled = true;
    bool debugPlayerCameraDampingEnabled = true;
    bool debugPlayerCameraOcclusionRecoveryEnabled = true;
    bool debugPlayerCameraLookAheadEnabled = true;
    bool debugPlayerCameraVerticalDampingEnabled = true;
    bool debugGameplayCameraFovEnabled = true;
    GoldenSliceDebugState goldenSliceDebug;
    bool debugShipSpeed10x = false;
    bool debugWorldTime10x = false;
    bool debugCaptainInvincible = false;
    float debugEncumbranceRatio = 0.0f;
    float debugTimeScale = 1.0f;
    bool debugSprayHighlight = false;
    float debugSprayColorGain = 0.8f;
    float debugSprayAlphaGain = 0.8f;
    bool debugFpsVisible = false;
    float debugFps = 0.0f;
    float debugFrameTimeMs = 0.0f;
    float debugAverageFrameTimeMs = 0.0f;
    float debugFrameTimeMaxMs = 0.0f;
    float debugFpsSampleTime = 0.0f;
    float debugFrameTimeSampleMaxMs = 0.0f;
    int debugFpsSampleFrames = 0;
    float debugShipWaterCpuMs = 0.0f;
    float debugShipWaterCpuAverageMs = 0.0f;
    float debugShipWaterCpuPeakMs = 0.0f;
    float debugShipWaterContactCpuMs = 0.0f;
    float debugShipWaterSprayCpuMs = 0.0f;
    float debugShipWaterWakeCpuMs = 0.0f;
    float debugFftOceanCpuMs = 0.0f;
    float debugFftOceanCpuAverageMs = 0.0f;
    float debugFftOceanCpuPeakMs = 0.0f;
    float debugFftOceanCpuSamplePeakMs = 0.0f;
    float debugFftOceanCpuSampleTime = 0.0f;
    uint32_t debugShipWaterCacheQueries = 0;
    uint32_t debugShipWaterCacheHits = 0;
    uint32_t debugShipWaterCacheSamples = 0;
    uint32_t debugShipWaterCacheOverflows = 0;
    float debugShipWaterCpuSamplePeakMs = 0.0f;
    float debugShipWaterCpuSampleTime = 0.0f;
    float debugShipWaterGpuMs = 0.0f;
    float debugShipWaterGpuAverageMs = 0.0f;
    float debugShipWaterGpuPeakMs = 0.0f;
    float debugShipWaterGpuSamplePeakMs = 0.0f;
    float debugShipWaterGpuSampleTime = 0.0f;
    std::array<DebugGpuPassTiming, kOceanGpuPassCount> debugOceanGpuPassTimings{};
    uint32_t debugOceanGpuQueriesPending = 0;
    float debugWindVisualCpuMs = 0.0f;
    float debugWindVisualCpuAverageMs = 0.0f;
    float debugWindVisualCpuPeakMs = 0.0f;
    float debugWindVisualCpuSamplePeakMs = 0.0f;
    float debugWindVisualCpuSampleTime = 0.0f;
    uint32_t debugWindVisualActiveCount = 0;
    uint32_t debugWindVisualVisibleCount = 0;
    uint32_t debugWindVisualDrawCalls = 0;
    uint32_t debugWindVisualMeshSwitches = 0;
    uint32_t debugWindVisualConstantUpdates = 0;
    uint32_t debugWindVisualVertices = 0;
    uint32_t debugWindVisualTriangles = 0;
    float debugWindVisualSpawnRate = 0.0f;
    float debugWindVisualAverageLifetime = 0.0f;
    float debugWindVisualAverageScreenSize = 0.0f;
    float debugWindVisualOverdrawEstimate = 0.0f;
    bool debugFireBloomEnabled = true;
    float debugFireBloomStrength = 0.08f;
    bool debugBladeFireBrightEnabled = true;
    float debugBladeFireEmissionStrength = 1.0f;
    float debugFireGpuMs = 0.0f;
    float debugFireGpuAverageMs = 0.0f;
    float debugFireGpuPeakMs = 0.0f;
    float debugFireGpuSamplePeakMs = 0.0f;
    float debugFireGpuSampleTime = 0.0f;
    uint32_t debugFireVolumeCount = 0;
    float debugFireDesiredStepLength = 0.0f;
    uint32_t debugFireMaxSteps = 0;
    int debugIslandStreamLastStage = -1;
    int debugIslandStreamLastIsland = -1;
    float debugIslandStreamLastCpuMs = 0.0f;
    float debugIslandStreamPeakCpuMs = 0.0f;
    std::array<float, 7> debugIslandStreamStagePeakCpuMs{};
    // Per-subsystem CPU timings (ms) captured each frame to locate the cause
    // of the movement frame-time spike. Smoothed with a light EMA so a single
    // spike does not hide which system stays hot while the ship sails.
    float debugSysSteeringCpuMs = 0.0f;
    float debugSysTerrainCpuMs = 0.0f;
    float debugSysBuoyancyCpuMs = 0.0f;
    float debugSysWaterContactCpuMs = 0.0f;
    float debugSysSprayCpuMs = 0.0f;
    float debugSysWakeCpuMs = 0.0f;
    float debugSysStreamCpuMs = 0.0f;
    float debugSysUpdateGameCpuMs = 0.0f;
    float debugSysRenderCpuMs = 0.0f;
    // Render pass breakdown (ms on the CPU timeline). Present includes the
    // vsync/GPU-queue wait, so a large value there with small earlier passes
    // means the GPU is saturated; a large earlier pass means CPU-side draw
    // submission for that stage is the hotspot.
    float debugPassRebuildCpuMs = 0.0f;
    float debugPassShadowCpuMs = 0.0f;
    float debugPassReflectCpuMs = 0.0f;
    float debugPassWakeCpuMs = 0.0f;
    float debugPassSceneCpuMs = 0.0f;
    float debugPassWaterCpuMs = 0.0f;
    float debugPassOceanCpuMs = 0.0f;
    float debugPassShorelineCpuMs = 0.0f;
    float debugPassWaterParticlesCpuMs = 0.0f;
    float debugPassPostCpuMs = 0.0f;
    float debugPassPresentCpuMs = 0.0f;
    float screenWaterSplash = 0.0f;
    float screenWaterWetness = 0.0f;
    float screenWaterSide = 0.0f;
    float screenWaterSeed = 0.0f;
    float rainExposure = 1.0f;
    float rainExposureTarget = 1.0f;
    // Transient render anchors; never serialized. A live ripple stays at its
    // birth location when the camera turns or moves.
    std::array<WeatherRainImpactAnchor, kWeatherRainImpactCandidates> rainImpactAnchors{};
    SceneKind rainImpactScene{};
    float rainImpactLastTime = -1.0f;
    // Persistent environmental moisture. Rain changes this state over time;
    // render materials consume it instead of reading instantaneous rain.
    float surfaceWetness = 0.0f;
    float surfaceWetnessRainInput = 0.0f;
    float surfaceWetnessDryingRate = 0.0f;
    float surfacePuddleAmount = 0.0f;
    int debugWeatherPreset = 0;
    bool weatherPresetUsesVoyageClock = false;
    std::array<float, kDebugWeatherPresetCount> debugWeatherPresetWeights{1.0f};
    std::array<float, kDebugWeatherPresetCount> debugWeatherPresetTransitionSource{1.0f};
    float debugWeatherPresetTransitionAlpha = 1.0f;
    float debugWeatherTimeOffset = 0.0f;
    bool debugWeatherManual = false;
    float debugWeatherTimeOfDay = 0.50f;
    float debugWeatherCloudCover = 0.08f;
    float debugWeatherRain = 0.0f;
    float debugWeatherFog = 0.03f;
    float debugWeatherWind = 0.22f;
    float debugWeatherStorm = 0.0f;
    float debugWeatherMoisture = 0.36f; // cloud water, independent of cloud coverage
    bool debugCloudLightningEnabled = true;
    float debugCloudLightningDensity = 3.0f; // original rate multiplier; 3 is the accepted UI 100% default
    int debugWeatherFieldView = 0; // 0 final, 1 coverage, 2 moisture, 3 convection, 4 instability
    int debugCloudMorphologyView = 0; // 0 combined, 1 cumulus, 2 deck, 3 convection, 4 high cloud, 5 cumulus cells
    int debugCloudDiagnosticView = 0; // 0..9 existing; 10 direct, 11 fill, 12 relief, 13 ambient, 14 multiple, 15 emission
    int debugCloudDiagnosticPage = 0; // basic, sampling, lighting
    bool debugCloudDiagnosticFrozen = false; // explicit world/time freeze for fixed-cloud comparisons
    bool debugCloudUnErodedBody = false; // bypass erosion only; preserve regime and organization authority
    bool debugCloudRawAtmosphere = false; // bypass temporal/spatial reconstruction and presentation FXAA
    int debugCloudQuality = 2; // 0 Low, 1 Medium, 2 High; independent from fog/sunset quality
    int debugCloudDevelopment = 3; // accepted default: shape + lighting; 0/1/2 are transient comparisons
    bool debugCloudContinuousDistance = true; // accepted default: ordinary clouds continue into the far field
    bool debugCloudEdgeAA = true; // accepted default: subpixel reconstruction + native contour correction
    bool debugCloudCutReconstructionCandidate = true; // accepted: reuse current half-resolution cut interiors
    bool debugCloudSingleNativeSample = true; // accepted: one fixed native ray instead of two subpixel rays
    bool debugCloudBeamReconstruction = true; // accepted: reuse fresh half-resolution beam-lit cloud interiors
    bool debugCloudLayoutEmptySkip = false; // trial: reject proven-empty regional layout before shape/detail noise
    bool debugCloudLobeDetail = true; // accepted default: bounded density lobes and filtered distant relief
    bool debugCloudCirrusRework = true; // accepted default: layered, filtered ice-cloud filaments
    bool debugCloudCirrocumulus = true; // Cellular ice clouds on the upper cirrus sheet.
    bool debugCloudMetricAltitude = true;
    bool debugCloudVisibilityOptimization = true;
    bool debugCloudStormRework = true; // accepted default: shared weather-driven vertical structure
    bool debugCloudStormTopTrim = true; // accepted lower storm crown; off restores Ocean-02
    bool debugCloudStormDepthLimit = true; // accepted: ordinary depth, without CPU/shader storm expansion
    bool debugCloudBankAltitude = true; // baseline regional vertical translation of existing cloud banks
    bool debugCloudBankHeightSpread = true; // trial: independent broad elevations; off keeps accepted bank heights
    bool debugSunGlintEnabled = true;
    float debugSunGlintIntensity = 1.0f;
    float debugSunGlintPath = 1.0f;
    float debugSunGlintSparkle = 1.0f;
    static constexpr bool kDefaultSunCrestGlint = true;
    bool debugSunCrestGlint = kDefaultSunCrestGlint;
    int debugWaterRenderLook = static_cast<int>(WaterRenderLook::Cinematic);
    // Ocean quality is transient development state and is intentionally not
    // serialized. High is authoritative/default; Medium and Low are explicit
    // performance choices for reflection resolution and SSR distance LOD.
    int debugOceanQuality = kOceanQualityHigh;
    bool debugSwimmerWaterEnabled = true;
    bool debugShorelineEnabled = true;
    float debugShorelineSpeed = 1.0f;
    float debugShorelineRunup = 1.0f;
    float debugShorelineFoam = 1.0f;
    float debugShorelineWet = 1.0f;
    bool debugShipWakeEmissionEnabled = true;
    bool debugStormWakeDisabled = true; // Storms hide ship trails; keep independent bow/side breaking spray.
    // The dynamic wave field is the production ship wake. Keep it enabled by
    // default; the older analytic wake shader is intentionally retired.
    bool debugShipWakeWaveFieldEnabled = true;
    bool debugWaterPatchCullingEnabled = true;
    bool debugWaterEmptyWakePageCullingEnabled = true; // 2026-11-19 default
    bool debugGiantHighCameraWaterLod = true; // Camera-distance/height sea detail; retain the stored preset key.
    uint32_t debugShipWakeWaveImpulseSerial = 0;
    float debugShipWakeWaveImpulseSign = 1.0f;
    bool debugShipWakeMapFrozen = false;
    bool debugShipSprayEnabled = true;
    bool debugRebuiltShipSplashEnabled = true;
    bool debugShipWaveHullResponse = true;
    bool debugShipSplashContacts = false;
    bool debugShipSplashImpacts = true;
    bool debugShipSplashDeposit = true;
    // Transient visual inspection. Keep trajectories/contact/deposition alive
    // when hiding a layer, so a comparison does not change its parent event.
    bool debugShipBowSheets = true;
    bool debugShipBowDroplets = true;
    bool debugShipBowMist = true;
    bool debugShipWaterlineMist = true;
    float debugShipBowSprayLift = 0.80f;
    float debugShipMistDensity = 0.30f;
    float debugShipBowMistOpacity = 0.40f;
    bool debugShipHullContactFoamEnabled = true; // Legacy graphics preset field for the removed surface decals.
    bool debugDynamicWakeFoamEnabled = true;
    bool debugShipHullEntryFoamEnabled = true;
    bool debugShipHullWetRimEnabled = true;
    bool debugAllShipWhiteDisabled = false;
    int debugWakeFoamView = static_cast<int>(WakeFoamDebugView::Combined);
    bool debugShipLocalWaterDisplacementEnabled = true;
    float debugWindVisualDensity = 0.55f;
    float debugWindVisualSpeed = 1.0f; // Readable world-space drift; does not scale physical wind.
    bool debugSceneLightingEnabled = true;
    bool debugSceneShadowsEnabled = true;
    float debugNightDarkness = 1.0f;
    bool debugPbrMaterialsEnabled = true;
    bool debugMaterialWearEnabled = true;
    // Heavy fog is the production default. The lite profile remains available
    // from the debug menu for performance comparisons.
    int debugFogProfile = 1;
    bool debugMarineFogRefresh = true;
    bool debugVolumetricLightEnabled = true;
    bool debugVolumetricCloudsEnabled = true;
    bool debugCloudTemporalEnabled = true;
    int debugSunsetFxQuality = 1;
    int debugItemIndex = 0;
    float timeSeconds = 0.0f;
    float gameTimeSeconds = kVoyageStartClockSeconds;
    bool keys[256]{};
    // One-shot gameplay actions also keep a physical edge latch. WM_KEYDOWN
    // can be redirected to an IME/child control even while mouse-look and the
    // interaction HUD continue updating normally.
    bool playerInteractPhysicalHeld = false;
    bool playerJumpPhysicalHeld = false;
    POINT lastMouse{};
    wchar_t message[128]{};
    float messageTimer = 0.0f;
    // Presentation only: new worlds/loads start empty; never serialized.
    std::vector<AcquisitionNotice> acquisitionNotices;
};

struct GameSettingsSnapshot
{
    float masterVolume = 1.0f;
    float musicVolume = 0.70f;
    float ambientVolume = 1.0f;
    float mouseSensitivity = 1.0f;
    bool debugFpsVisible = false;
    int townQuality = 0;
    int townCloudPrecision = -1;
    int townReflectionPrecision = 0;
    int townWaterQuality = -1;
};

extern GameState g_game;

bool IsInventoryChartTabOpen()
{
    return g_game.inventoryOpen && g_game.inventoryTab == kInventoryTabChart;
}

bool IsCabinChartOpen();
bool IsWorldMapUiOpen()
{
    return IsInventoryChartTabOpen()||IsCabinChartOpen();
}

const WorldMapHudLayout& ActiveWorldMapHudLayout()
{
    if(IsCabinChartOpen())return kWorldMapFullHudLayout;
    return IsInventoryChartTabOpen() ? kWorldMapInventoryHudLayout : kWorldMapFullHudLayout;
}

#include "rendering/ui/pirate_render_inventory_chart_view_cpu.h"
PirateRender::OriginalChartViewCpu CaptureOriginalChartViewCpu(float actualAspect)
{
    return {g_game.shipPosition,g_game.mapViewOffsetX,g_game.mapViewOffsetZ,g_game.mapViewZoom,
        actualAspect,kWorldMapMinZoom,kWorldMapMaxZoom,kWorldGridStep};
}

float WorldMapHudCellY(const WorldMapHudLayout& layout)
{
    return PirateRender::OriginalWorldMapHudCellYCpu(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout);
}

float WorldMapHudCellX(const WorldMapHudLayout& layout)
{
    return PirateRender::OriginalWorldMapHudCellXCpu(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout);
}

XMFLOAT3 WorldMapViewCenterWorld()
{
    return PirateRender::OriginalWorldMapViewCenterWorldCpu(CaptureOriginalChartViewCpu(HudXFromY(1.0f)));
}

WorldMapHudViewport WorldMapViewportForLayout(const WorldMapHudLayout& layout)
{
    return PirateRender::OriginalWorldMapViewportForLayoutCpu<WorldMapHudLayout,WorldMapHudViewport>(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout);
}

WorldMapHudViewport WorldMapModeButton(const WorldMapHudLayout& layout, int index)
{
    return PirateRender::OriginalWorldMapModeButtonCpu<WorldMapHudLayout,WorldMapHudViewport>(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout,index);
}

WorldMapHudViewport WorldMapWeatherLayerButton(const WorldMapHudLayout& layout, int index)
{
    return PirateRender::OriginalWorldMapWeatherLayerButtonCpu<WorldMapHudLayout,WorldMapHudViewport>(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout,index);
}

WorldMapHudViewport WorldMapWeatherOverviewButton(const WorldMapHudLayout& layout)
{
    return PirateRender::OriginalWorldMapWeatherOverviewButtonCpu<WorldMapHudLayout,WorldMapHudViewport>(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout);
}

XMFLOAT2 WorldMapWorldToHud(const WorldMapHudLayout& layout, const XMFLOAT3& worldPosition)
{
    return PirateRender::OriginalWorldMapWorldToHudCpu(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout,worldPosition);
}

XMFLOAT3 WorldMapHudToWorld(const WorldMapHudLayout& layout, const XMFLOAT2& hudPosition)
{
    return PirateRender::OriginalWorldMapHudToWorldCpu(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout,hudPosition);
}

bool IsInsideWorldMapViewport(const WorldMapHudLayout& layout, const XMFLOAT2& hudPosition)
{
    return PirateRender::OriginalIsInsideWorldMapViewportCpu<WorldMapHudLayout,WorldMapHudViewport>(CaptureOriginalChartViewCpu(HudXFromY(1.0f)),layout,hudPosition);
}

GameSettingsSnapshot CaptureGameSettings()
{
    return {
        g_game.masterVolume,
        g_game.musicVolume,
        g_game.ambientVolume,
        g_game.mouseSensitivity,
        g_game.debugFpsVisible,
        g_game.townQuality,
        g_game.townCloudPrecision,
        g_game.townReflectionPrecision,
        g_game.townWaterQuality};
}

void ApplyGameSettings(const GameSettingsSnapshot& settings)
{
    g_game.masterVolume = std::clamp(settings.masterVolume, 0.0f, 1.0f);
    g_game.musicVolume = std::clamp(settings.musicVolume, 0.0f, 1.0f);
    g_game.ambientVolume = std::clamp(settings.ambientVolume, 0.0f, 1.0f);
    g_game.mouseSensitivity = std::clamp(settings.mouseSensitivity, 0.45f, 2.0f);
    g_game.debugFpsVisible = settings.debugFpsVisible;
    g_game.townQuality = std::clamp(settings.townQuality, 0, 2);
    g_game.townCloudPrecision = settings.townCloudPrecision == 0 || settings.townCloudPrecision == 2 ||
        settings.townCloudPrecision == 3 ? settings.townCloudPrecision : -1;
    g_game.townReflectionPrecision = std::clamp(settings.townReflectionPrecision, 0, 2);
    g_game.townWaterQuality = std::clamp(settings.townWaterQuality, -1, 2);
}

struct Renderer
{
    HWND hwnd = nullptr;
    UINT width = 1280;
    UINT height = 720;
    bool startupMusicPlayerReady = false;

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> swapChain;
    ComPtr<ID3D11RenderTargetView> backBufferRtv;
    ComPtr<ID3D11Texture2D> depthTexture;
    ComPtr<ID3D11DepthStencilView> depthView;
    ComPtr<ID3D11ShaderResourceView> depthSrv;
    static constexpr int kDebugCenterDepthReadbackCount = 3;
    ComPtr<ID3D11Texture2D> debugCenterDepthReadback[kDebugCenterDepthReadbackCount];
    bool debugCenterDepthReadbackIssued[kDebugCenterDepthReadbackCount]{};
    float debugCenterDepthProjection33[kDebugCenterDepthReadbackCount]{};
    float debugCenterDepthProjection43[kDebugCenterDepthReadbackCount]{};
    int debugCenterDepthReadbackWriteIndex = 0;
    float debugCenterDepthMeters = 0.0f;
    float debugCenterDepthLastSampleTime = -1.0f;
    bool debugCenterDepthHit = false;
    ComPtr<ID3D11Texture2D> sprayAtlasTexture;
    ComPtr<ID3D11ShaderResourceView> sprayAtlasSrv;
    PirateRenderDX11::UiTextureAsset menuOceanBackgroundSrv;
    PirateRenderDX11::UiTextureAsset menuShipLayerSrv;
    PirateRenderDX11::UiTextureAsset menuLogoSrv;
    PirateRenderDX11::UiTextureAsset menuFrameSrv;
    PirateRenderDX11::UiTextureAsset captainLogbookSrv;
    // Full-screen snapshots used as the front/back faces of a turning book
    // leaf. They let the exposed sheet underneath already show the target page.
    ComPtr<ID3D11Texture2D> characterBookTurnOldTexture;
    ComPtr<ID3D11ShaderResourceView> characterBookTurnOldSrv;
    PirateRenderDX11::UiTextureAsset uiPanelFrameSrv;
    PirateRenderDX11::UiTextureAsset uiSlotFrameSrv;
    std::array<PirateRenderDX11::UiTextureAsset, 5> actionArenaRewardFrameSrvs;
    PirateRenderDX11::UiTextureAsset uiStatusRingSrv;
    std::array<PirateRenderDX11::UiTextureAsset, 4> minimapMarkerSrvs;
    std::array<PirateRenderDX11::UiTextureAsset, 2> questDestinationPointerSrvs;
    PirateRenderDX11::UiTextureAsset uiControlIconsSrv;
    PirateRenderDX11::UiTextureAsset uiMenuIconsSrv;
    PirateRenderDX11::UiTextureAsset uiUnifiedIconsSrv;
    PirateRenderDX11::UiTextureAsset uiUnifiedIconsLightSrv;
    std::array<PirateRenderDX11::UiTextureAsset, 5> uiCharacterChoiceIconSrvs;
    PirateRenderDX11::UiTextureAsset uiEquipmentIconsSrv;
    PirateRenderDX11::UiTextureAsset uiBookChoiceNumbersSrv;
    PirateRenderDX11::UiTextureAsset uiBookChoiceArrowsSrv;
    PirateRenderDX11::UiTextureAsset uiBookChoiceArrowsGoldSrv;
    PirateRenderDX11::UiTextureAsset uiBookPageArrowSrv;
    PirateRenderDX11::UiTextureAsset uiBookRedoArrowSrv;
    PirateRenderDX11::UiTextureAsset uiGangTokenIconSrv;

    ComPtr<ID3D11Texture2D> lowResTexture;
    ComPtr<ID3D11RenderTargetView> lowResRtv;
    ComPtr<ID3D11ShaderResourceView> lowResSrv;
    ComPtr<ID3D11Texture2D> stylizedNormalMaskTexture;
    ComPtr<ID3D11RenderTargetView> stylizedNormalMaskRtv;
    ComPtr<ID3D11ShaderResourceView> stylizedNormalMaskSrv;
    ComPtr<ID3D11Texture2D> stylizedDepthTexture;
    ComPtr<ID3D11ShaderResourceView> stylizedDepthSrv;
    ComPtr<ID3D11Texture2D> postProcessTexture;
    ComPtr<ID3D11RenderTargetView> postProcessRtv;
    ComPtr<ID3D11ShaderResourceView> postProcessSrv;
    ComPtr<ID3D11Texture2D> atmosphereTexture;
    ComPtr<ID3D11RenderTargetView> atmosphereRtv;
    ComPtr<ID3D11ShaderResourceView> atmosphereSrv;
    // 0/1: blur ping-pong; 2: retained tight halo for two-scale bloom.
    std::array<ComPtr<ID3D11Texture2D>, 3> fireBloomTextures;
    std::array<ComPtr<ID3D11RenderTargetView>, 3> fireBloomRtvs;
    std::array<ComPtr<ID3D11ShaderResourceView>, 3> fireBloomSrvs;
    ComPtr<ID3D11Texture2D> fireVolumeTexture;
    ComPtr<ID3D11RenderTargetView> fireVolumeRtv;
    ComPtr<ID3D11ShaderResourceView> fireVolumeSrv;
    ComPtr<ID3D11Texture2D> fireHeatTexture;
    ComPtr<ID3D11RenderTargetView> fireHeatRtv;
    ComPtr<ID3D11ShaderResourceView> fireHeatSrv;
    bool cloudHistoryValid = false;
    uint64_t cloudTemporalFrameIndex = 0;
    XMFLOAT4X4 previousCloudViewProjection{};
    XMFLOAT3 previousCloudCameraPosition{0.0f, 0.0f, 0.0f};
    XMFLOAT3 previousCloudForward{0.0f, 0.0f, 1.0f};
    XMFLOAT2 previousCloudLowAdvection{0.0f, 0.0f};
    XMFLOAT2 previousCloudHighAdvection{0.0f, 0.0f};
    uint32_t previousCloudWeatherRevision = 0;
    float previousCloudLightning = 0.0f;
    int previousCloudFlow = -1;
    int previousCloudScene = -1;
    int previousCloudMode = -1;
    ComPtr<ID3D11Texture2D> weatherFieldTexture;
    ComPtr<ID3D11Texture2D> weatherChartTexture;
    ComPtr<ID3D11ShaderResourceView> weatherChartSrv;
    ComPtr<ID3D11ShaderResourceView> weatherFieldSrv;
    uint32_t uploadedWeatherFieldRevision = 0;
    ComPtr<ID3D11Texture2D> waterSceneTexture;
    ComPtr<ID3D11ShaderResourceView> waterSceneSrv;
    ComPtr<ID3D11Texture2D> waterDepthTexture;
    ComPtr<ID3D11ShaderResourceView> waterDepthSrv;
    // Reflection targets follow OceanQuality: full, three-quarter and half resolution.
    std::array<ComPtr<ID3D11Texture2D>, kWaterReflectionTargetCount> waterReflectionTexture;
    std::array<ComPtr<ID3D11RenderTargetView>, kWaterReflectionTargetCount> waterReflectionRtv;
    std::array<ComPtr<ID3D11ShaderResourceView>, kWaterReflectionTargetCount> waterReflectionSrv;
    std::array<ComPtr<ID3D11Texture2D>, kWaterReflectionTargetCount> waterReflectionDepthTexture;
    std::array<ComPtr<ID3D11DepthStencilView>, kWaterReflectionTargetCount> waterReflectionDepthView;
    std::array<ComPtr<ID3D11ShaderResourceView>, kWaterReflectionTargetCount> waterReflectionDepthSrv;
    ComPtr<ID3D11Texture2D> shadowDepthTexture;
    ComPtr<ID3D11DepthStencilView> shadowDepthView; // Alias of array layer zero for resource readiness.
    std::array<ComPtr<ID3D11DepthStencilView>, 3> shadowCascadeViews;
    ComPtr<ID3D11ShaderResourceView> shadowDepthSrv;
    ComPtr<ID3D11SamplerState> pointSampler;
    ComPtr<ID3D11SamplerState> linearSampler;
    ComPtr<ID3D11SamplerState> weatherFieldSampler;
    ComPtr<ID3D11SamplerState> shadowSampler;
    ComPtr<ID3D11SamplerState> shadowComparisonSampler;

    ComPtr<ID3D11VertexShader> meshVs;
    ComPtr<ID3D11VertexShader> windVisualVs;
    ComPtr<ID3D11VertexShader> menuBackgroundVs;
    ComPtr<ID3D11PixelShader> meshPs;
    ComPtr<ID3D11PixelShader> windVisualPs;
    ComPtr<ID3D11PixelShader> menuBackgroundPs;
    ComPtr<ID3D11PixelShader> weaponTrailPs;
    ComPtr<ID3D11PixelShader> shipSprayPs;
    ComPtr<ID3D11PixelShader> softWaterParticlePs;
    ComPtr<ID3D11VertexShader> waterParticleBatchVs;
    ComPtr<ID3D11PixelShader> waterParticleBatchSoftPs, waterParticleBatchRibbonPs;
    ComPtr<ID3D11Buffer> waterParticleBatchConstants;
    ComPtr<ID3D11PixelShader> cannonSmokePs;
    ComPtr<ID3D11PixelShader> cannonSmokeReflectionPs;
    ComPtr<ID3D11PixelShader> waterBubblePs;
    ComPtr<ID3D11PixelShader> explosionAirSplashPs;
    ComPtr<ID3D11Buffer> cannonSmokeLightingConstants;
    ComPtr<ID3D11VertexShader> shadowVs;
    ComPtr<ID3D11VertexShader> waterTessVs;
    ComPtr<ID3D11HullShader> waterHs;
    ComPtr<ID3D11DomainShader> waterDs;
    ComPtr<ID3D11PixelShader> waterPs;
    ComPtr<ID3D11VertexShader> shorelineVs;
    ComPtr<ID3D11PixelShader> shorelinePs;
    ComPtr<ID3D11VertexShader> blitVs;
    ComPtr<ID3D11PixelShader> blitPs;
    ComPtr<ID3D11PixelShader> atmospherePs;
    ComPtr<ID3D11PixelShader> fireVolumePs;
    ComPtr<ID3D11PixelShader> fireCompositePs;
    ComPtr<ID3D11PixelShader> fireBloomPs;
    ComPtr<ID3D11InputLayout> inputLayout;
    ComPtr<ID3D11InputLayout> windVisualInputLayout;
    ComPtr<ID3D11InputLayout> menuBackgroundInputLayout;
    ComPtr<ID3D11InputLayout> blitInputLayout;
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11Buffer> windVisualConstants;
    ComPtr<ID3D11Buffer> windVisualInstanceBuffer;
    ComPtr<ID3D11Buffer> waterConstants;
    // Additional far sea only; the original world-sea mesh is never resized.
    ComPtr<ID3D11Buffer> worldSeaHorizonVertices,worldSeaHorizonIndices;
    UINT worldSeaHorizonIndexCount=0;
    float worldSeaHorizonRadius=0,worldSeaHorizonRequestedRadius=0;
    ComPtr<ID3D11Buffer> shorelineConstants;
    ComPtr<ID3D11Buffer> postProcessConstants;
    ComPtr<ID3D11Buffer> fireVolumeConstants;
    ComPtr<ID3D11Buffer> quadVertexBuffer;
    ComPtr<ID3D11Buffer> menuBackgroundVertexBuffer;
    ComPtr<ID3D11Buffer> quadIndexBuffer;
    ComPtr<ID3D11BlendState> alphaBlendState;
    ComPtr<ID3D11BlendState> additiveBlendState;
    ComPtr<ID3D11BlendState> fadeBlendState;
    ComPtr<ID3D11BlendState> premultipliedBlendState;
    ComPtr<ID3D11RasterizerState> rasterState;
    ComPtr<ID3D11RasterizerState> fireRasterState;
    ComPtr<ID3D11RasterizerState> shadowRasterState;
    ComPtr<ID3D11DepthStencilState> depthState;
    ComPtr<ID3D11DepthStencilState> fogDepthState;
    ComPtr<ID3D11DepthStencilState> hudDepthState;
    ComPtr<ID3D11Texture2D> viewmodelDepthTexture;
    ComPtr<ID3D11DepthStencilView> viewmodelDepthView;
    static constexpr int kOceanGpuQueryCount = 4;
    std::array<ComPtr<ID3D11Query>, kOceanGpuQueryCount> oceanGpuDisjointQueries;
    std::array<std::array<ComPtr<ID3D11Query>, kOceanGpuPassCount>, kOceanGpuQueryCount> oceanGpuStartQueries;
    std::array<std::array<ComPtr<ID3D11Query>, kOceanGpuPassCount>, kOceanGpuQueryCount> oceanGpuEndQueries;
    std::array<std::array<bool, kOceanGpuPassCount>, kOceanGpuQueryCount> oceanGpuPassMeasured{};
    std::array<bool, kOceanGpuQueryCount> oceanGpuQueryIssued{};
    std::array<uint64_t, kOceanGpuQueryCount> oceanGpuSourceFrames{};
    std::array<uint64_t, kOceanGpuQueryCount> oceanGpuWaterProbeFrames{}; // Existing Stage B/query serial.
    int oceanGpuQueryWriteIndex = 0;
    int oceanGpuQueryActiveIndex = -1;
    OceanGpuPass oceanGpuActivePass = OceanGpuPass::Count;
    static constexpr int kFireGpuQueryCount = 4;
    std::array<ComPtr<ID3D11Query>, kFireGpuQueryCount> fireGpuDisjointQueries;
    std::array<ComPtr<ID3D11Query>, kFireGpuQueryCount> fireGpuStartQueries;
    std::array<ComPtr<ID3D11Query>, kFireGpuQueryCount> fireGpuEndQueries;
    std::array<bool, kFireGpuQueryCount> fireGpuQueryIssued{};
    int fireGpuQueryWriteIndex = 0;
    int fireGpuQueryActiveIndex = -1;
};

Renderer g_renderer;
GameState g_game;
#include "gameplay/cabin/pirate_cabin_menu_state.h"

XMFLOAT4 g_renderFogColor{0.0f, 0.0f, 0.0f, 1.0f};
XMFLOAT4 g_renderFogParams{0.0f, 1.0f, 0.0f, 0.0f};
XMFLOAT4 g_renderFogSunDirection{0.0f, 1.0f, 0.0f, 0.0f};
XMFLOAT4 g_renderFogSunColorIntensity{1.0f, 0.95f, 0.82f, 0.0f};
XMFLOAT4 g_renderFogAmbientColor{0.42f, 0.50f, 0.62f, 0.18f};
XMFLOAT4 g_renderFogNoiseParams{0.045f, 0.115f, 0.0f, 0.0f};
XMFLOAT4 g_renderFogShadowParams{0.18f, 0.55f, 0.0f, 0.0f};
XMFLOAT4 g_renderFogPhysicalParams{0.0020f, 8.0f, -0.08f, 0.62f};
XMFLOAT4 g_renderLocalLightPositionRadius{0.0f, 0.0f, 0.0f, 0.0f};
XMFLOAT4 g_renderLocalLightColorIntensity{1.0f, 0.58f, 0.20f, 0.0f};
XMFLOAT4 g_renderLocalLightParams{0.0f, 0.0f, 0.0f, 0.0f};
std::array<XMFLOAT4, kMaxTransientEffectLights> g_transientEffectLightPositionRadius{};
std::array<XMFLOAT4, kMaxTransientEffectLights> g_transientEffectLightColorIntensity{};
std::array<XMFLOAT4, kMaxLocalFogVolumes> g_localFogPositionRadius{};
std::array<XMFLOAT4, kMaxLocalFogVolumes> g_localFogColorDensity{};
std::array<XMFLOAT4, kMaxLocalFogVolumes> g_localFogShapeParams{};
XMFLOAT4 g_localFogControl{};
XMFLOAT3 g_renderCameraPosition{0.0f, 0.0f, 0.0f};
// Reserved clip state; ordinary and above-water passes keep it disabled.
XMFLOAT2 g_renderWaterClip{0.0f, 0.0f}; // signed side, plane Y
XMMATRIX g_renderLightViewProjection = XMMatrixIdentity();
XMFLOAT4 g_renderSceneLightDirection{0.0f, 1.0f, 0.0f, 0.0f};
XMFLOAT4 g_renderSceneLightColorIntensity{1.0f, 0.95f, 0.82f, 0.0f};
XMFLOAT4 g_renderSceneLightingParams{0.0f, 0.0f, 0.0f, 0.08f};
XMFLOAT4 g_renderSceneMaterialParams{1.0f, 1.0f, 0.0f, 1.0f};
XMFLOAT4 g_renderSceneCloudShadowParams{0.0f, 0.0f, 0.018f, 0.0f};
XMFLOAT4 g_renderVolumetricLightParams{1.0f, 1.0f, 0.0f, 0.0f};
XMFLOAT4 g_renderVolumetricCloudParams0{1.0f, 0.35f, 0.45f, 0.0f};
XMFLOAT4 g_renderVolumetricCloudParams1{46.0f, 34.0f, 0.48f, 0.0f};

bool DebugHeavyFogProfile()
{
    return g_game.debugFogProfile == 1;
}

bool DebugThinFogProfile()
{
    return g_game.debugFogProfile == 2;
}


int DebugSunsetFxQuality()
{
    return std::clamp(g_game.debugSunsetFxQuality, 0, 2);
}

const char* DebugSunsetFxQualityName(int quality)
{
    switch (std::clamp(quality, 0, 2))
    {
    case 0: return "LOW";
    case 2: return "HIGH";
    default: return "MED";
    }
}

bool IsPhysicalKeyDown(int key)
{
    // The explicit suite owns gameplay input inside the game. Never reconcile
    // its commands against an unrelated foreground application's keyboard.
    if(PiratePerformanceSuite::OwnsGameplayInput())return PiratePerformanceSuite::KeyDown(key);
    if(PirateGraphics::flyCamera.enabled||CloudComparison::running||PerformanceAbba::running||CloudCutAabb::running||PirateGraphics::workbench.open)return false;
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

bool IsGameplayPhysicalKeyDown(int key)
{
    // UI detail inspection and raw release reconciliation retain the real
    // sample. Only gameplay consumers obey the modal's sticky batch ownership.
    return IsPhysicalKeyDown(key);
}

void ClearPlayerThrowAction();

void ResetGameKeys()
{
    ClearPlayerThrowAction();
    std::fill(std::begin(g_game.keys), std::end(g_game.keys), false);
}

void SetGameKey(WPARAM key, bool down)
{
    if (key < std::size(g_game.keys))
    {
        g_game.keys[key] = down;
    }

    if (key == VK_SHIFT || key == VK_LSHIFT || key == VK_RSHIFT)
    {
        g_game.keys[VK_SHIFT] = down || IsPhysicalKeyDown(VK_LSHIFT) || IsPhysicalKeyDown(VK_RSHIFT);
    }
}

constexpr float kPlayerRunMinimumForwardAlignment = 0.573576f; // cos(55 degrees)

bool PlayerRunDirectionAllowedFromInput()
{
    const float forwardInput =
        (g_game.keys['W'] ? 1.0f : 0.0f) -
        (g_game.keys['S'] ? 1.0f : 0.0f);
    const float rightInput =
        (g_game.keys['D'] ? 1.0f : 0.0f) -
        (g_game.keys['A'] ? 1.0f : 0.0f);
    const float inputLength = std::sqrt(
        forwardInput * forwardInput + rightInput * rightInput);
    if (inputLength <= 0.001f)
    {
        return false;
    }

    // Sprinting is camera-relative and only supports the forward 110-degree
    // cone. W+A/W+D remain valid, while pure strafing and every backward
    // combination automatically fall back to the normal movement speed.
    return forwardInput / inputLength >= kPlayerRunMinimumForwardAlignment;
}

// Reconcile continuous controls against the DX11 gameplay window.
bool HasDx11InputOwner(){return g_renderer.hwnd&&g_renderer.device&&g_renderer.context;}
bool Dx11GameplayWindowFocused()
{
    const HWND active=GetForegroundWindow();
    return g_renderer.hwnd&&(active==g_renderer.hwnd||IsChild(g_renderer.hwnd,active));
}
const char* HelmInputBlockReason()
{
    if(!HasDx11InputOwner())return "gameplay window unavailable";
    if(g_game.flow!=GameFlow::Playing)return "not playing";
    if(!PiratePerformanceSuite::OwnsGameplayInput()&&!Dx11GameplayWindowFocused())return "window not focused";
    if(CloudComparison::running||PerformanceAbba::running||CloudCutAabb::running)return "automatic comparison owns input";
    if(PirateGraphics::flyCamera.enabled)return "free camera owns input";
    if(g_game.debugPanelOpen)return "F1 panel owns input";
    if(g_cabinMenu.open||g_game.narrative.open||g_game.pauseMenuOpen||g_game.inventoryOpen||
        g_game.shopOpen||g_game.lootContainerOpen||g_game.saveMenuOpen)return "gameplay menu owns input";
    if(g_game.mode!=PlayerMode::ShipSteering)return "captain is not at helm";
    return nullptr;
}
void ReconcileDx11HelmKeys()
{
    if(!HasDx11InputOwner())return;
    const int keys[5]={'W','A','S','D',VK_SPACE};
    PirateGraphics::helmPhysicalKeys=PirateGraphics::helmGameKeys=0;
    const char* blocked=HelmInputBlockReason();
    for(unsigned i=0;i<5;++i) {
        const bool automated=PiratePerformanceSuite::OwnsGameplayInput();
        const bool physical=!automated&&Dx11GameplayWindowFocused()&&(GetAsyncKeyState(keys[i])&0x8000)!=0;
        if(physical)PirateGraphics::helmPhysicalKeys|=1u<<i;
        g_game.keys[keys[i]]=!blocked&&(automated?PiratePerformanceSuite::KeyDown(keys[i]):physical);
        if(g_game.keys[keys[i]])PirateGraphics::helmGameKeys|=1u<<i;
    }
}

void SyncRealtimeGameKeys()
{
    if(PirateGraphics::flyCamera.enabled||CloudComparison::running||PerformanceAbba::running||CloudCutAabb::running||g_game.debugPanelOpen||PirateGraphics::workbench.open){ResetGameKeys();return;}
    if (!g_renderer.hwnd || (!PiratePerformanceSuite::OwnsGameplayInput()&&GetForegroundWindow() != g_renderer.hwnd))
    {
        if(HasDx11InputOwner())ResetGameKeys();
        return;
    }

    // Only continuous controls belong in this poll. One-shot actions such as
    // jump use WM_KEYDOWN's transition bit; polling Space here could mark it
    // down before that message was handled and suppress every jump attempt.
    const int realtimeKeys[] = {'W', 'A', 'S', 'D', 'E', VK_LSHIFT, VK_RSHIFT};
    for (const int key : realtimeKeys)
    {
        g_game.keys[key] = IsPhysicalKeyDown(key);
    }
    g_game.keys[VK_SHIFT] = g_game.keys[VK_LSHIFT] || g_game.keys[VK_RSHIFT] || IsPhysicalKeyDown(VK_SHIFT);
}

// Shared by scenes/audio before pirate_simulation.h supplies the definitions.
float Length3D(const XMFLOAT3& value);
XMFLOAT3 Normalize3D(const XMFLOAT3& value, const XMFLOAT3& fallback = {0.0f, 0.0f, 1.0f});
XMFLOAT3 Add3D(const XMFLOAT3& a, const XMFLOAT3& b);
XMFLOAT3 Sub3D(const XMFLOAT3& a, const XMFLOAT3& b);
XMFLOAT3 Scale3D(const XMFLOAT3& value, float scale);
void AddWaterWake(WaterWakeKind kind, const XMFLOAT3& position, float yaw,
    float duration, float intensity, float width, float length, uint32_t source = 0);

int ActiveCrewCount();
int ReadyCannonCrewCount();
int ActiveCannonCrewCount(BroadsideSide side);
float CannonCrewEfficiency(BroadsideSide side);
void FireShipBattleCannon(int commandedTarget = -1);
void TriggerCameraImpulse(
    CameraImpulseKind kind,
    float amplitude,
    float frequency,
    float duration,
    float lateralBias = 0.0f);
void CycleBroadsideSide();
void CycleCannonAmmo();
void OrderCannonReload();
void ToggleCrewFollowMode();
void CycleCrewCommandSquad();
void SetCrewGuardZoneHere();
void OrderCrewBoarding();
int AssignBoardingCommandPositions();
void SpawnShipBattleCrew();
void BeginShipBattleVictory();
bool HasShipBattleEnemiesAlive();
bool HasActiveCombatThreat();
bool HasUnresolvedCrewCasualties();
bool BeginPlayerCrewRescue(int target);
void UpdateCrewCasualties(float dt);
void FinalizeAllPermanentCrewDeaths();
void SyncActiveAllyFootUnitsToCrew();
int FindNearestLootContainer(float maxDistance);
void OpenLootContainer(int index);
int FindNearestScenePickup(float maxDistance);
bool CollectScenePickup(int index);
const char* ScenePickupInteractionLabel(const ScenePickup& pickup);
bool AddInventoryItem(int itemIndex, int charges = -1, uint32_t affixes = 0u);
bool PlayerFireEnchantActive();
void SyncPlayerEquipmentFromHeldItem();
void CaptureMouse(HWND hwnd, bool capture);
bool ShouldCaptureMouseForGameplay();
void EndPlayerGuard();
void EndPlayerRangedAim();
XMFLOAT3 HomePortGuideWorldPosition();
bool HomePortNoticeBoardIsAvailable();
bool HomePortContractWorkIsAvailable();
XMFLOAT3 HomePortNoticeBoardWorldPosition();
bool BeginHomePortNoticeBoardNarrative();
bool HarborCourierDispatcherIsAvailable();
XMFLOAT3 HarborCourierDispatcherWorldPosition();
bool BeginHarborCourierDispatcherNarrative();
void CloseQuestBoard(bool restoreMouse = true);
bool ActivateSelectedQuestBoardEntry();
void ToggleSelectedQuestTracking();
void UpdateSideQuestRuntime(float dt);
void NotifySideQuestUnitDefeated(const FootUnit& unit);
bool CompleteCourierDelivery(SideQuestId id);
bool QuestCourierContactIsAvailable(SideQuestId id);
XMFLOAT3 QuestCourierContactWorldPosition(SideQuestId id);
void BeginShipEncounter(const ShipEncounterSpec& spec);
void UpdateOnboardingRuntime(float dt);

bool IsOnboardingMaraSparring();

void UpdateFirstContractRuntime(float dt);
void NotifyFirstContractBanditDefeated(const XMFLOAT3& proofPosition);
void SpawnFirstContractTrophyPickup(const XMFLOAT3& position);
bool SecureFirstContractTrophy();
const RenderMesh& SharedShopBuildingMesh(ShopKind kind);
EditorAccessSettings CurrentEditorAccessSettings();
float LandingRampGapBackZ();
float LandingRampGapForwardZ();
std::vector<Object> g_staticObjects;
std::vector<Object> g_shipDeckObjects;
std::vector<Object> g_dynamicObjects;
// First-person full body/equipment: consumed only by directional-shadow fitting/drawing.
std::vector<Object> g_playerShadowObjects;
std::vector<Object> g_waterObjects;
std::vector<Object> g_shorelineDecalObjects;
std::vector<FireVolume> g_fireVolumes;

namespace PirateWorldData { struct GoldenwakeBuildingInstanceSourceCpu76b; }

struct WorldIslandInstance
{
    int islandIndex = -1;
    bool assetsBuilt = false;
    // Changes on each completed build or release within this world. Pair with
    // the world scene generation when comparing instances across world resets.
    uint64_t assetLifecycleEpoch = 0;
    int assetBuildStage = 0;
    uint32_t assetBuildSeed = 0;
    int generatedModuleCount = 0;
    int rejectedModuleSlotCount = 0;
    bool streamed = false;
    XMFLOAT3 boundsCenter{0.0f, 0.0f, 0.0f};
    float boundsRadius = 0.0f;
    CpuMesh pendingTerrainCpu;
    CpuMesh pendingShorelineCpu;
    std::future<CpuMesh> pendingTerrainJob;
    std::future<CpuMesh> pendingShorelineJob;
    Object shorelineObject;
    std::vector<Object> objects;
    // CPU instance metadata only; no DX11/native GPU ownership or HLOD-ready claim.
    std::shared_ptr<const PirateWorldData::GoldenwakeBuildingInstanceSourceCpu76b> goldenwakeBuildingInstances76b;
    // Transient models that only exist while this island owns the active
    // interaction set (shop interiors, counters, lanterns, and similar props).
    std::vector<Object> interactionObjects;
    std::vector<Object> previewObjects;
    std::vector<int> previewResourceIndices;
    struct HostilePreview { std::size_t objectIndex; FootUnitKind kind; };
    std::vector<HostilePreview> skyHostilePreviews;
    bool skyHostilesActivated = false;
};

std::vector<WorldIslandInstance> g_worldIslandInstances;
int g_loadedWorldIslandInteractions = -1;
std::vector<Object>* ActiveWorldIslandInteractionObjectSink()
{
    if (g_loadedWorldIslandInteractions < 0)
    {
        return nullptr;
    }
    for (WorldIslandInstance& instance : g_worldIslandInstances)
    {
        if (instance.islandIndex == g_loadedWorldIslandInteractions)
        {
            return &instance.interactionObjects;
        }
    }
    return nullptr;
}
float g_worldIslandReclaimCooldown = 0.0f;
float g_worldIslandBuildStreamCooldown = 0.0f;
float g_worldIslandStreamWarmupTimer = 0.0f;
std::vector<SceneCollider> g_sceneColliders;
std::vector<WorldShipLocalCollider> g_worldShipLocalColliders;
uint64_t g_worldShipLocalColliderRevision = 0;
std::vector<SceneCollider> g_worldShipColliders;
std::vector<SceneTerrainTriangle> g_sceneTerrainTriangles;
constexpr int kSurfaceSpatialGridSize = 32;
constexpr int kTownSurfaceSpatialGridSize = 128;
struct SurfaceSpatialIndex
{
    uint64_t collisionVersion = 0;
    int resolution = kSurfaceSpatialGridSize;
    float minX = 0.0f;
    float maxX = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    float cellWidth = 1.0f;
    float cellDepth = 1.0f;
    std::vector<std::vector<int>> cells;
};
SurfaceSpatialIndex g_surfaceSpatialIndex;
int g_sceneCollisionWorldIslandIndex = -1;
uint32_t g_nextSceneSurfaceId = 1;
uint64_t g_sceneCollisionVersion = 1;
inline bool g_townCollisionIndexActive = false;
uint64_t g_sceneTerrainDebugVersion = 0;

XMFLOAT3 PlayerGrappleMuzzlePosition();

void ClearSceneCollision()
{
    g_townCollisionIndexActive = false;
    g_sceneColliders.clear();
    g_worldShipLocalColliders.clear();
    g_worldShipColliders.clear();
    g_sceneTerrainTriangles.clear();
    g_sceneCollisionWorldIslandIndex = -1;
    // Collision data is rebuilt frequently (world-island walking currently
    // refreshes it every simulation tick).  Keep generated surface ids stable
    // for a deterministic rebuild so support continuity can actually retain
    // the same triangle/collider instead of seeing a brand-new surface each
    // frame.
    g_nextSceneSurfaceId = 1;
    ++g_sceneCollisionVersion;
}

size_t SceneColliderCount()
{
    return g_sceneColliders.size() + g_worldShipColliders.size();
}

bool SceneCollidersEmpty()
{
    return g_sceneColliders.empty() && g_worldShipColliders.empty();
}

const SceneCollider& SceneColliderAt(size_t index)
{
    return index < g_sceneColliders.size()
        ? g_sceneColliders[index]
        : g_worldShipColliders[index - g_sceneColliders.size()];
}

#include "gameplay/world/pirate_town_collision_index.h"

const std::array<EditorTweak, static_cast<size_t>(EditorTarget::Count)> g_editorTweaks{};
const std::array<EditorModel, static_cast<size_t>(EditorTarget::Count)> g_editorModels{};
std::array<std::vector<EditorPrimitive>, static_cast<size_t>(EditorTarget::Count)> g_editorDefaultPrimitives{};
EditorAccessSettings g_editorAccessSettings{};






RenderMesh g_captainShipMesh;
RenderMesh g_merchantShipMesh;
RenderMesh g_distantEnemyShipMesh;
RenderMesh g_distantShipContactMesh;
RenderMesh g_pirateShipFlagMesh;
RenderMesh g_merchantShipFlagMesh;
RenderMesh g_treasureMesh;
RenderMesh g_homePortMarketDressingMesh;
RenderMesh g_seaMesh;
RenderMesh g_outerSeaMesh;
RenderMesh g_worldSeaMesh;
RenderMesh g_palmTrunkMesh;
RenderMesh g_shipwreckLandmarkMesh;
RenderMesh g_shipwreckBeachDebrisMesh;
RenderMesh g_shipwreckCampSignalMesh;
RenderMesh g_islandMarkerMesh;
RenderMesh g_playerShotMesh;
RenderMesh g_enemyShotMesh;
RenderMesh g_firearmShotMesh;
RenderMesh g_hitEffectMesh;
RenderMesh g_shipFoamMesh;
RenderMesh g_shipRippleMesh;
RenderMesh g_shipSpraySheetMesh;
std::array<RenderMesh, 3> g_shipImpactWaterMeshes;
RenderMesh g_shipImpactStreamMesh;
RenderMesh g_shipSprayStreamMesh;
RenderMesh g_shipSprayDropletMesh;
RenderMesh g_shipSprayMistMesh;
std::array<RenderMesh, 2> g_shipSideRibbonMeshes;
using PirateRender::kWeaponTrailRenderMeshCount;
std::array<RenderMesh, kWeaponTrailRenderMeshCount> g_weaponTrailMeshes;
RenderMesh g_deckFireMesh;
RenderMesh g_deckSmokeMesh;
RenderMesh g_grappleLineMesh;
std::array<std::shared_ptr<const PirateRender::WorldFootActorPrimitiveGeometryCpu>,8>
    g_footActorPrimitiveGeometryCpu;
std::array<std::shared_ptr<const PirateRender::WorldFootActorCueGeometryCpu>,PirateRender::kWorldFootActorCueKindsCpu>
    g_footActorCueGeometryCpu;
std::array<std::shared_ptr<const PirateRender::WorldFootShotGeometryCpu>,PirateRender::kWorldFootShotMeshKindsCpu>
    g_footShotGeometryCpu;
RenderMesh g_bowStringMesh;
RenderMesh g_firstPersonBowMesh;
RenderMesh g_firstPersonArrowMesh;
std::array<RenderMesh, 10> g_crewCharacterMeshes;
std::array<RenderMesh, 10> g_recruitCharacterMeshes;
constexpr size_t kHumanVisualPartCount = 16;
using HumanVisualMeshes = std::array<RenderMesh, kHumanVisualPartCount>;
std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu> g_merchantSceneHumanGeometryCpu;
std::array<std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>, 10>
    g_recruitSceneHumanGeometryCpu;
enum class HumanBakedClip : uint8_t
{
    Idle,
    Walk,
    Run,
    SwordSlash,
    Punch,
    GunShoot,
    Hit,
    Death,
    Count
};
constexpr size_t kHumanBakedClipCount = static_cast<size_t>(HumanBakedClip::Count);
using HumanBakedAnimationMeshes = std::array<std::vector<RenderMesh>, kHumanBakedClipCount>;
std::array<HumanVisualMeshes, 4> g_humanModelProfileMeshes;
std::array<RenderMesh, 4> g_humanModelStaticMeshes;
std::array<HumanBakedAnimationMeshes, 4> g_humanModelAnimationMeshes;

std::array<HumanVisualMeshes, 10> g_recruitCubeRigMeshes;
RenderMesh g_merchantCharacterMesh;
HumanVisualMeshes g_merchantCubeRigMeshes;
RenderMesh g_captainMesh;
RenderMesh g_captainArmMesh;
HumanVisualMeshes g_captainCubeRigMeshes;
std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu> g_captainRigidBodyGeometryCpu;
HumanVisualMeshes g_enemyCubeRigMeshes;
constexpr size_t kMonsterVisualKindCount = 6;
std::array<std::array<RenderMesh, 10>, kMonsterVisualKindCount> g_monsterCubeRigMeshes;
std::array<RenderMesh, kMonsterVisualKindCount> g_monsterPreviewMeshes;
std::array<HumanVisualMeshes, 10> g_crewCubeRigMeshes;
std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu> g_enemyFootActorBodyGeometryCpu;
std::array<std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>, 10>
    g_crewFootActorBodyGeometryCpu;
std::array<std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>, kMonsterVisualKindCount>
    g_monsterFootActorBodyGeometryCpu;
RenderMesh g_enemyCrewMesh;
RenderMesh g_trollMesh;
RenderMesh g_trollArmMesh;
RenderMesh g_trollLegMesh;
RenderMesh g_trollBerserkEyeMesh;
RenderMesh g_trollShockwaveMesh;
RenderMesh g_trollSweepTrailMesh;
RenderMesh g_anchorBladeMesh;
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> g_anchorBladeGeometryCpu;
RenderMesh g_monsterSpellMesh;
RenderMesh g_monsterTidePoolMesh;
RenderMesh g_firstPersonHeavyTrailMesh;
RenderMesh g_firstPersonThrustTrailMesh;
RenderMesh g_firstPersonGuardFlashMesh;
RenderMesh g_trainingDummyMesh;
RenderMesh g_shipLadderMesh;
RenderMesh g_foodBarrelMesh;
RenderMesh g_rumBarrelMesh;
RenderMesh g_fishingRodMesh;
RenderMesh g_repairCrateMesh;
RenderMesh g_cannonStationMesh;
RenderMesh g_navalCannonCarriageMesh;
RenderMesh g_navalCannonBarrelMesh;
RenderMesh g_navalRoundShotMesh;
RenderMesh g_navalChainShotMesh;
RenderMesh g_navalGrapeShotMesh;
RenderMesh g_navalMuzzleFlameMesh;
RenderMesh g_sailStationMesh;
RenderMesh g_engineStationMesh;
RenderMesh g_rudderStationMesh;
RenderMesh g_anchorStationMesh;
RenderMesh g_hammockMesh;
RenderMesh g_galleyMesh;
RenderMesh g_washTubMesh;
RenderMesh g_medicineChestMesh;
RenderMesh g_storageChestMesh;
RenderMesh g_lootChestMesh;
RenderMesh g_landingRampMesh;
RenderMesh g_landingMarkerMesh;
std::array<RenderMesh, 4> g_lootTierMarkerMeshes;
constexpr size_t kMerchantShopMarkerCount = static_cast<size_t>(ShopKind::Bookstore) + 1;
std::array<RenderMesh, kMerchantShopMarkerCount> g_merchantShopMarkerMeshes;
std::array<std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>,
    kMerchantShopMarkerCount> g_merchantShopMarkerGeometryCpu;
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> g_coinMarkerGeometryCpu;
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> g_landingMarkerGeometryCpu;
RenderMesh g_hudDarkMesh;
RenderMesh g_hudGoldMesh;
RenderMesh g_hudCrewMesh;
RenderMesh g_hudHungerMesh;
RenderMesh g_hudHullMesh;
RenderMesh g_hudReloadMesh;
RenderMesh g_hudEnemyMesh;
RenderMesh g_hudKeyActiveMesh;
RenderMesh g_hudStaminaMesh;
RenderMesh g_hudMoraleMesh;
RenderMesh g_hudPanelMesh;
RenderMesh g_hudPanelRaisedMesh;
RenderMesh g_hudGridCellMesh;
RenderMesh g_hudGridDisabledMesh;
RenderMesh g_hudBrassDimMesh;
RenderMesh g_hudRarityCommonMesh;
RenderMesh g_hudRarityUncommonMesh;
RenderMesh g_hudRarityRareMesh;
RenderMesh g_hudRarityEpicMesh;
RenderMesh g_hudFogDimMesh;
RenderMesh g_hudFadeMesh;
RenderMesh g_hudChartSeaMesh;
RenderMesh g_hudChartSeaDeepMesh;
RenderMesh g_hudChartGridMesh;
RenderMesh g_hudChartInkMesh;
RenderMesh g_hudChartFoamMesh;
RenderMesh g_captainNameTextMesh;
RenderMesh g_captainNameCompositionMesh;
float g_captainNameTextAspect = 0.0f;
float g_captainNameCompositionAspect = 0.0f;
RenderMesh g_coinMarkerMesh;
RenderMesh g_itemPickupMesh;
RenderMesh g_foodPickupMesh;
RenderMesh g_tradeGoodPickupMesh;
RenderMesh g_crabMesh;
RenderMesh g_seabirdMesh;
RenderMesh g_primitiveMesh;
RenderMesh g_primitiveHostileMesh;
RenderMesh g_shopDoorMesh;
std::array<RenderMesh, 8> g_shopBuildingMeshes;
RenderMesh g_weaponRackMesh;
RenderMesh g_meleeDisplayMesh;
RenderMesh g_rangedDisplayMesh;
RenderMesh g_lanternMesh;
std::array<RenderMesh, kItemCount> g_itemDisplayMeshes;
std::array<RenderMesh, kItemCount> g_itemIconMeshes;
std::array<std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>, kItemCount> g_itemIconGeometryOriginalCpu{};
std::array<bool, kItemCount> g_itemIconSourceObservedCpu{};
std::array<RenderMesh, 5> g_hudStatusIconMeshes;
std::array<RenderMesh, 10> g_hudMapIconMeshes;
std::array<RenderMesh, kItemCount> g_itemInventoryIconMeshes;
RenderMesh g_meleeSlashMesh;
RenderMesh g_combatImpactCoreMesh;
RenderMesh g_combatImpactShardMesh;
RenderMesh g_combatSmokePuffMesh;
RenderMesh g_combatGuardArcMesh;
RenderMesh g_parryFlashMesh;
RenderMesh g_parryRingMesh;
RenderMesh g_menuMusicDiscMesh;
RenderMesh g_parryCueMesh;
RenderMesh g_meleeSoftLockMesh;
RenderMesh g_attackWarningMesh;
RenderMesh g_attackWarningHaloMesh;
RenderMesh g_attackWarningSlashMesh;
RenderMesh g_attackWarningSparkMesh;
RenderMesh g_unblockableWarningMesh;
RenderMesh g_trollDangerVolumeMesh;
RenderMesh g_trollDustRingMesh;
RenderMesh g_trollSweepImpactMesh;
RenderMesh g_trollDebrisMesh;
RenderMesh g_explosionStoneDebrisMesh;
RenderMesh g_explosionSmokeCoreMesh;
RenderMesh g_explosionSmokeOuterMesh;
RenderMesh g_explosionWaterMistMesh;
RenderMesh g_explosionDustMesh;
RenderMesh g_explosionSparkTrailMesh;
RenderMesh g_explosionFlashMesh;
RenderMesh g_explosionMudDebrisMesh;
RenderMesh g_explosionGrassDebrisMesh;
RenderMesh g_explosionWoodDebrisMesh;
RenderMesh g_explosionMetalDebrisMesh;
RenderMesh g_explosionWaterMesh;
RenderMesh g_explosionStoneTraceMesh;
RenderMesh g_explosionMudTraceMesh;
RenderMesh g_explosionGrassTraceMesh;
RenderMesh g_explosionElectricRingMesh;
RenderMesh g_actionTestGroundMesh;
RenderMesh g_actionTestWallMesh;

struct IslandCatalogDefinition
{
    const char* id = "";
    const char* name = "";
    const char* meshPath = "";
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float scale = 1.0f;
};

enum class IslandAssetCategory : uint8_t
{
    Rock,
    Cliff,
    Vegetation,
    Traversal,
    Structure,
    StoryProp
};

enum class IslandAssetCollision : uint8_t
{
    None,
    Bounds,
    Walkable
};

enum IslandAssetZone : uint32_t
{
    IslandZoneBeach = 1u << 0,
    IslandZoneLowland = 1u << 1,
    IslandZoneHighland = 1u << 2,
    IslandZoneCliff = 1u << 3,
    IslandZoneWaterEdge = 1u << 4,
    IslandZonePath = 1u << 5,
    IslandZonePoi = 1u << 6
};

enum IslandAssetRole : uint32_t
{
    IslandRoleDressing = 1u << 0,
    IslandRoleBoundary = 1u << 1,
    IslandRoleCover = 1u << 2,
    IslandRoleTraversal = 1u << 3,
    IslandRoleLandmark = 1u << 4,
    IslandRoleGateway = 1u << 5,
    IslandRoleStory = 1u << 6
};

struct IslandAssetProfile
{
    IslandAssetCategory category = IslandAssetCategory::Rock;
    IslandAssetCollision collision = IslandAssetCollision::Bounds;
    uint32_t zoneMask = IslandZoneBeach | IslandZoneLowland;
    uint32_t roleMask = IslandRoleDressing;
    float footprintRadius = 1.0f;
    float clearanceRadius = 1.2f;
    float minScale = 0.85f;
    float maxScale = 1.15f;
    float minSlopeDegrees = 0.0f;
    float maxSlopeDegrees = 24.0f;
    float verticalOffset = 0.0f;
    float spawnWeight = 1.0f;
    int minTier = 1;
    int maxTier = 5;
    bool randomYaw = true;
    bool alignToSurface = false;
    bool blocksVegetation = true;
    bool windResponsive = false;
};

constexpr size_t kIslandCatalogAssetCount = 48;
std::array<RenderMesh, kIslandCatalogAssetCount> g_islandCatalogMeshes{};
// A fresh actual BuildIslandCatalogMeshes attempt replaces this generation.
// It is not a completed catalog, resource-ready or empty-F5 certificate.
std::shared_ptr<const PirateRender::OriginalRenderMeshCatalogGenerationCpu> g_islandCatalogFactoryGeneration;
std::array<RenderMesh, kIslandCatalogAssetCount> g_islandCatalogLabelMeshes{};
std::array<RenderMesh, 2> g_externalIslandBodyMeshes{};
int g_islandCatalogLoadedCount = 0;
int g_islandCatalogMetadataErrorCount = 0;
RenderMesh g_tavernTableMesh;
RenderMesh g_musicStageMesh;
RenderMesh g_weatherRainMesh;
RenderMesh g_weatherRainRippleMesh;
RenderMesh g_weatherStarMesh;
std::array<RenderMesh, 4> g_weatherLightningBoltMeshes;
std::array<RenderMesh, 4> g_weatherLightningGlowMeshes;
std::array<RenderMesh, 4> g_weatherLightningLeaderMeshes;
std::array<RenderMesh, static_cast<size_t>(WindVisualStrokeKind::Count)> g_windVisualStrokeMeshes;
RenderMesh g_sunMesh;
RenderMesh g_sunGlowMesh;
RenderMesh g_sunHaloMesh;
RenderMesh g_sunAtmosphereHaloMesh;
RenderMesh g_sunGlareMesh;
std::array<RenderMesh, 8> g_moonPhaseMeshes;
RenderMesh g_moonGlowMesh;
RenderMesh g_moonHaloMesh;
RenderMesh g_colliderDebugMesh;
RenderMesh g_capsuleDebugMesh;
RenderMesh g_sceneTerrainDebugMesh;
RenderMesh g_meleeDebugEnemyPreviousMesh;
RenderMesh g_meleeDebugEnemyCurrentMesh;
RenderMesh g_meleeDebugPlayerPreviousMesh;
RenderMesh g_meleeDebugPlayerCurrentMesh;
RenderMesh g_meleeDebugContactMesh;
RenderMesh g_meleeDebugRenderedMesh;
RenderMesh g_meleeDebugPlayerRenderedMesh;
RenderMesh g_editorSelectionMesh;
RenderMesh g_editorHandleXMesh;
RenderMesh g_editorHandleYMesh;
RenderMesh g_editorHandleZMesh;
RenderMesh g_editorPreviewMesh;
constexpr std::array<ItemDef, kItemCount> kItems{{
    {ItemKind::Melee, "STICK", 5, 1.12f, 0, 0, 6, 0},
    {ItemKind::Melee, "CUTLASS", 13, 1.04f, 0, 0, 42, 1},
    {ItemKind::Ranged, "PISTOL", 14, 1.06f, 0, 0, 55, 1},
    {ItemKind::Trinket, "ROSARY", 0, 1.00f, 2, 1, 38, 1},
    {ItemKind::Melee, "BOARD AXE", 16, 0.84f, 0, 0, 58, 1},
    {ItemKind::Ranged, "MUSKET", 18, 0.82f, 0, 0, 82, 1},
    {ItemKind::Trinket, "DICE", 0, 1.00f, 1, 3, 66, 2},
    {ItemKind::Consumable, "RUM", 0, 1.00f, 0, 4, 10, 0, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.0f, 0.0f, 0.35f, 1},
    {ItemKind::Consumable, "BANDAGE", 0, 1.00f, 0, 0, 14, 0},
    {ItemKind::Consumable, "BREAD", 0, 1.00f, 0, 0, 7, 0, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.35f, 0.0f, 0.08f, 1},
    {ItemKind::Melee, "SABER", 31, 0.96f, 0, 0, 150, 2},
    {ItemKind::Ranged, "CARBINE", 32, 0.78f, 0, 0, 170, 3},
    {ItemKind::Trinket, "SEA CHARM", 0, 1.00f, 3, 4, 145, 3},
    {ItemKind::Melee, "KINGS BLADE", 43, 0.92f, 0, 0, 260, 4},
    {ItemKind::Ranged, "DRAGON GUN", 44, 0.70f, 0, 0, 290, 4},
    {ItemKind::Book, "DECK AXE FORMS", 0, 1.00f, 0, 0, 52, 1, SkillKind::WeightyStrike, 3, 18.0f, false},
    {ItemKind::Book, "CUTLASS COUNTERS", 0, 1.00f, 0, 0, 58, 1, SkillKind::StrongBody, 3, 20.0f, false},
    {ItemKind::Book, "TREASURE MAP", 0, 1.00f, 0, 0, 64, 1, SkillKind::Cartography, 3, 20.0f, true},
    {ItemKind::Book, "HORIZON NOTES", 0, 1.00f, 0, 0, 64, 1, SkillKind::EagleEye, 3, 18.0f, true},
    {ItemKind::Book, "PISTOL DRILLS", 0, 1.00f, 0, 0, 78, 2, SkillKind::DeadEye, 3, 22.0f, false},
    {ItemKind::Book, "SEAMAN'S GUIDE", 0, 1.00f, 0, 0, 70, 2, SkillKind::Sailor, 3, 20.0f, true},
    {ItemKind::Book, "FIELD AID", 0, 1.00f, 0, 0, 76, 2, SkillKind::FirstAid, 3, 20.0f, true},
    {ItemKind::Book, "MEDICAL JOURNAL", 0, 1.00f, 0, 0, 92, 3, SkillKind::Medicine, 3, 24.0f, true},
    {ItemKind::Book, "FISHING ALMANAC", 0, 1.00f, 0, 0, 54, 1, SkillKind::Fishing, 3, 16.0f, true},
    {ItemKind::Book, "REPAIR MANUAL", 0, 1.00f, 0, 0, 68, 1, SkillKind::Repair, 3, 18.0f, false},
    {ItemKind::TradeGood, "SPICE SACK", 0, 1.00f, 0, 0, 24, 1},
    {ItemKind::TradeGood, "DYE SHELLS", 0, 1.00f, 0, 0, 32, 1},
    {ItemKind::TradeGood, "HERB BUNDLE", 0, 1.00f, 0, 0, 46, 2},
    {ItemKind::TradeGood, "CARVED IDOL", 0, 1.00f, 0, 0, 72, 3},
    {ItemKind::TradeGood, "OLD RELIC", 0, 1.00f, 0, 0, 116, 4},
    {ItemKind::TradeGood, "GLASS BEADS", 0, 1.00f, 0, 0, 18, 1},
    {ItemKind::TradeGood, "COCOA CRATE", 0, 1.00f, 0, 0, 54, 2},
    {ItemKind::TradeGood, "PEARL STRING", 0, 1.00f, 0, 0, 82, 2},
    {ItemKind::TradeGood, "SILK BOLT", 0, 1.00f, 0, 0, 96, 3},
    {ItemKind::TradeGood, "NAVIGATOR TOOLS", 0, 1.00f, 0, 0, 132, 3},
    {ItemKind::TradeGood, "JADE MASK", 0, 1.00f, 0, 0, 188, 4},
    {ItemKind::TradeGood, "SAFFRON CHEST", 0, 1.00f, 0, 0, 220, 4},
    {ItemKind::TradeGood, "CLOCKWORK PARTS", 0, 1.00f, 0, 0, 250, 4},
    {ItemKind::Melee, "DAGGER", 10, 1.30f, 0, 0, 36, 1},
    {ItemKind::Melee, "BOARDING PIKE", 15, 0.92f, 0, 0, 62, 1},
    {ItemKind::Melee, "DUELING DAGGER", 26, 1.34f, 0, 0, 138, 3},
    {ItemKind::Melee, "WHALER HARPOON", 39, 0.78f, 0, 0, 245, 4},
    {ItemKind::Trinket, "BRASS LANTERN", 0, 1.00f, 0, 1, 34, 1},
    {ItemKind::Grapple, "LOADER CLAW", 18, 1.10f, 0, 0, 82, 1, SkillKind::StrongBody, 0, 0.0f, false, GrappleStyle::Loader},
    {ItemKind::Grapple, "SKYHOOK WEB", 10, 1.00f, 0, 0, 128, 2, SkillKind::Sailor, 0, 0.0f, false, GrappleStyle::SpiderSwing},
    {ItemKind::Grapple, "PATHFINDER HOOK", 13, 1.18f, 0, 0, 176, 3, SkillKind::EagleEye, 0, 0.0f, false, GrappleStyle::Pathfinder},
    {ItemKind::Grapple, "PILOT GRAPPLE", 16, 1.24f, 0, 0, 238, 4, SkillKind::Sailor, 0, 0.0f, false, GrappleStyle::Titanfall},
    {ItemKind::Clothing, "PLAIN SHIRT", 0, 1.00f, 0, 0, 8, 0},
    {ItemKind::Clothing, "SAILOR LONGCOAT", 10, 1.00f, 1, 1, 82, 2},
    {ItemKind::Clothing, "CAPTAIN COAT", 14, 1.00f, 2, 2, 190, 4},
    {ItemKind::Pocket, "TOOL BELT", 6, 1.00f, 0, 0, 44, 1},
    {ItemKind::Pocket, "DOUBLE POUCH", 10, 1.00f, 0, 0, 88, 2},
    {ItemKind::Pocket, "AMMO POUCH", 4, 1.00f, 0, 0, 34, 1},
    {ItemKind::Ammo, "PISTOL AMMO", 0, 1.00f, 0, 0, 3, 1},
    {ItemKind::Book, "BOARDING PIKE FORMS", 0, 1.00f, 0, 0, 74, 2, SkillKind::WeightyStrike, 3, 21.0f, false},
    {ItemKind::Book, "SHORT BLADE FOOTWORK", 0, 1.00f, 0, 0, 62, 1, SkillKind::StrongBody, 3, 19.0f, false},
    {ItemKind::Book, "DOCKSIDE BRAWLING", 0, 1.00f, 0, 0, 48, 1, SkillKind::StrongBody, 3, 17.0f, false},
    {ItemKind::Throwable, "GRENADO", 42, 1.00f, 0, 0, 32, 2},
    {ItemKind::Throwable, "FIRE POT", 18, 1.00f, 0, 0, 38, 2},
    {ItemKind::Throwable, "POWDER FLASK", 55, 1.00f, 0, 0, 46, 3},
    {ItemKind::Ranged, "HUNTING BOW", 17, 0.94f, 0, 0, 72, 1},
    {ItemKind::Ammo, "ARROWS", 0, 1.00f, 0, 0, 2, 1},
    {ItemKind::Book, "POWDER ARROW MANUAL", 0, 1.00f, 0, 0, 86, 2, SkillKind::DeadEye, 3, 23.0f, false},
    {ItemKind::Consumable, "COCONUT", 0, 1.00f, 0, 0, 6, 1, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.20f, 0.24f, 0.02f, 1},
    {ItemKind::Consumable, "WATERMELON", 0, 1.00f, 0, 0, 12, 1, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.14f, 0.22f, 0.02f, 3},
    {ItemKind::Consumable, "SMALL WATERSKIN", 0, 1.00f, 0, 0, 9, 1, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.0f, 0.36f, 0.0f, 1},
    {ItemKind::Consumable, "MEDIUM WATERSKIN", 0, 1.00f, 0, 0, 17, 1, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.0f, 0.36f, 0.0f, 2},
    {ItemKind::Consumable, "LARGE WATERSKIN", 0, 1.00f, 0, 0, 26, 2, SkillKind::WeightyStrike, 0, 0.0f, false, GrappleStyle::None, 0.0f, 0.36f, 0.0f, 3},
    {ItemKind::Consumable, "SMALL EXPERIENCE POTION", 0, 1.00f, 0, 0, 14, 0},
    {ItemKind::Consumable, "MEDIUM EXPERIENCE POTION", 0, 1.00f, 0, 0, 34, 1},
    {ItemKind::Consumable, "LARGE EXPERIENCE POTION", 0, 1.00f, 0, 0, 92, 3},
    {ItemKind::Consumable, "HEALTH POTION", 0, 1.00f, 0, 0, 28, 1},
    {ItemKind::Throwable, "FIRE BOTTLE", 24, 1.00f, 0, 0, 44, 2},
    {ItemKind::Throwable, "LIGHTNING BOTTLE", 36, 1.00f, 0, 0, 68, 3},
    {ItemKind::Consumable, "RAGE POTION", 0, 1.00f, 0, 0, 86, 3},
    {ItemKind::Consumable, "TOUGHNESS POTION", 0, 1.00f, 0, 0, 86, 3},
    {ItemKind::Consumable, "STAMINA POTION", 0, 1.00f, 0, 0, 58, 2},
    {ItemKind::Consumable, "FIRE SCROLL", 0, 1.00f, 0, 0, 102, 3},
    {ItemKind::Consumable, "LIGHTNING SCROLL", 0, 1.00f, 0, 0, 148, 4},
    {ItemKind::QuestItem, "GANG TOKEN", 0, 1.00f, 0, 0, 0, 2},
}};

constexpr std::array<float, kItemCount> kItemWeightsKg{{
    1.4f, 2.1f, 1.5f, 0.3f, 3.4f, 5.2f, 0.2f, 0.7f, 0.2f, 0.2f,
    2.4f, 4.4f, 0.5f, 2.8f, 5.8f, 1.1f, 1.2f, 1.4f, 0.9f, 0.8f,
    1.1f, 0.9f, 1.3f, 1.0f, 1.2f, 3.0f, 2.2f, 1.8f, 4.5f, 7.0f,
    1.4f, 7.5f, 0.8f, 3.2f, 6.0f, 3.6f, 9.0f, 12.0f, 0.8f, 4.2f,
    0.9f, 6.2f, 1.0f, 4.3f, 2.5f, 3.2f, 3.6f, 1.8f, 2.6f, 3.4f,
    1.2f, 1.6f, 0.5f, 1.0f, 0.8f, 0.7f, 0.65f, 0.80f, 0.72f, 1.15f, 0.08f, 0.7f,
    0.65f, 2.4f, 0.55f, 0.85f, 1.15f,
    0.18f, 0.24f, 0.34f, 0.26f, 0.48f, 0.50f, 0.25f, 0.30f, 0.24f, 0.12f, 0.12f,
    0.0f, 0.6f}};

float ItemWeightKg(int itemIndex)
{
    return itemIndex >= 0 && itemIndex < kItemCount
        ? kItemWeightsKg[static_cast<size_t>(itemIndex)]
        : 0.0f;
}

int WearableStorageCells(int itemIndex)
{
    if (itemIndex < 0 || itemIndex >= static_cast<int>(kItems.size()))
    {
        return 0;
    }
    const ItemDef& item = kItems[static_cast<size_t>(itemIndex)];
    return item.kind == ItemKind::Clothing || item.kind == ItemKind::Pocket ? std::max(0, item.power) : 0;
}

int WearableQuickSlotBonus(int itemIndex)
{
    switch (itemIndex)
    {
    case 47: return 0; // Rough coat: storage focused.
    case 48: return 1;
    case 49: return 2;
    case 50: return 2; // Tool belt: low capacity, fast access.
    case 51: return 1;
    case 52: return 1;
    default: return 0;
    }
}

int HeldItemSlotCountForWearables(int clothing, int pocketA, int pocketB)
{
    return std::clamp(
        kBaseHeldItemSlotCount +
            WearableQuickSlotBonus(clothing) +
            WearableQuickSlotBonus(pocketA) +
            WearableQuickSlotBonus(pocketB),
        kBaseHeldItemSlotCount,
        kStandardHeldItemSlotCount);
}

template<class OriginalState>
int PlayerHeldItemSlotCountOriginalCpu(const OriginalState& state, bool navalTestActive)
{
    if (state.actionTestArena || navalTestActive)
    {
        return kHeldItemSlotCount;
    }
    int count = HeldItemSlotCountForWearables(
        state.playerEquipment.clothing,
        state.playerEquipment.pocketA,
        state.playerEquipment.pocketB);
    // Losing a belt on death must not hide the protected items it enabled.
    // Empty extra slots disappear as surviving quick items are removed.
    for (int i = count; i < std::min(state.deathProtectedQuickSlots, kHeldItemSlotCount); ++i)
        if (state.heldItemSlots[static_cast<size_t>(i)].kind != HeldItemSlotKind::Empty) count = i + 1;
    return count;
}

int PlayerHeldItemSlotCount()
{
    return PlayerHeldItemSlotCountOriginalCpu(g_game,g_navalTestActive);
}

bool CanReduceHeldItemSlotsTo(int newCount)
{
    for (int i = std::clamp(newCount, 0, kHeldItemSlotCount); i < kHeldItemSlotCount; ++i)
    {
        if (g_game.heldItemSlots[static_cast<size_t>(i)].kind != HeldItemSlotKind::Empty) return false;
    }
    return true;
}

const char* WearableStorageShapeName(int itemIndex)
{
    switch (itemIndex)
    {
    case 47: return "TWIN SQUARE POCKETS";
    case 48: return "U SHAPED LOWER POCKETS";
    case 49: return "T SHAPED INNER POCKETS";
    case 50: return "LONG TOOL STRIP";
    case 51: return "TWIN L SHAPED POUCHES";
    case 52: return "SQUARE POUCH";
    default: return "NO STORAGE";
    }
}

int InventoryContainerWearableItem(int container)
{
    switch (container)
    {
    case kInventoryContainerClothing: return g_game.playerEquipment.clothing;
    case kInventoryContainerPocketA: return g_game.playerEquipment.pocketA;
    case kInventoryContainerPocketB: return g_game.playerEquipment.pocketB;
    default: return -1;
    }
}

ItemGridSize InventoryContainerGridSize(int container)
{
    if (container == kInventoryContainerBackpack) return {8, 6};
    if (container == kInventoryContainerShipChest)
    {
        const auto station = std::find_if(
            g_game.shipStations.begin(),
            g_game.shipStations.end(),
            [](const ShipStation& value)
            {
                return value.kind == ShipStationKind::StorageChest &&
                    value.stableId == g_game.activeStorageChestId;
            });
        if (station != g_game.shipStations.end() && station->builtIn)
        {
            switch (g_game.ship.hullClass)
            {
            case ShipHullClass::Sloop: return {6, 4};
            case ShipHullClass::Brig: return {8, 5};
            case ShipHullClass::Frigate: return {10, 6};
            case ShipHullClass::Galleon: return {12, 8};
            default: return {6, 4};
            }
        }
        return {10, 8};
    }
    switch (InventoryContainerWearableItem(container))
    {
    case 47: return {4, 2};
    case 48: return {5, 3};
    case 49: return {5, 3};
    case 50: return {6, 1};
    case 51: return {5, 3};
    case 52: return {2, 2};
    default: return {0, 0};
    }
}

bool InventoryContainerCellActive(int container, int x, int y)
{
    const ItemGridSize bounds = InventoryContainerGridSize(container);
    if (x < 0 || y < 0 || x >= bounds.width || y >= bounds.height) return false;
    if (container == kInventoryContainerBackpack || container == kInventoryContainerShipChest) return true;
    switch (InventoryContainerWearableItem(container))
    {
    case 47: return true;
    case 48: return y == 2 || x == 0 || x == 4;
    case 49: return y == 0 || x == 2;
    case 50: return true;
    case 51: return (x <= 1 && (x == 0 || y == 2)) || (x >= 3 && (x == 4 || y == 0));
    case 52: return true;
    default: return false;
    }
}

bool InventorySlotMatchesContainer(int slot, int container)
{
    if (slot < 0 || slot >= static_cast<int>(g_game.inventory.size()) ||
        g_game.inventoryContainer[static_cast<size_t>(slot)] != container)
    {
        return false;
    }
    const uint64_t visibleChestId = g_game.storageChestOpen
        ? g_game.activeStorageChestId
        : (g_game.shopOpen ? g_game.shopStorageChestId : g_game.activeStorageChestId);
    return container != kInventoryContainerShipChest ||
        (visibleChestId != 0 && g_game.inventoryChestId[static_cast<size_t>(slot)] == visibleChestId);
}

bool InventoryUiContainerVisible(int container)
{
    if (g_game.storageChestOpen)
    {
        return container >= kInventoryContainerBackpack && container <= kInventoryContainerShipChest;
    }
    return container >= kInventoryContainerBackpack && container <= kInventoryContainerPocketB;
}

constexpr float kShipChestUiLeft=.104f;
constexpr float kWornStorageUiLeft=.414f;
constexpr float kShipPackUiLeft=.650f;

float InventoryContainerUiCellY(int container,float aspectX)
{
    if (g_game.storageChestOpen)
    {
        // The same square pitch drives the grids, item footprints, mouse hit tests and drag targets.
        // Leave a gutter before worn gear even with the 12-column built-in chest at 4:3.
        const int columns=std::max(kBackpackUiColumns,InventoryContainerGridSize(kInventoryContainerShipChest).width);
        constexpr float available=kWornStorageUiLeft-kShipChestUiLeft-.024f;
        const float pitch=(available/std::max(.001f,aspectX)+kBackpackUiGapY)/columns;
        return std::clamp(pitch-kBackpackUiGapY,.009f,kBackpackUiCellY);
    }
    if (container != kInventoryContainerBackpack) return kBackpackUiCellY;
    // Preserve square cells while keeping the eight-column bag clear of the inspector.
    constexpr float maxWidth = kInventoryActionLeft - kBackpackUiLeft - .023f;
    const float maxCell = (maxWidth/std::max(aspectX,.001f) - (kBackpackUiColumns-1)*kBackpackUiGapY)/kBackpackUiColumns;
    return std::min(kLoadoutPackUiCellY,maxCell);
}

float ActiveInventoryContainerUiLeft(int container)
{
    if (g_game.storageChestOpen)
    {
        switch (container)
        {
        case kInventoryContainerShipChest: return kShipChestUiLeft;
        case kInventoryContainerClothing:
        case kInventoryContainerPocketA:
        case kInventoryContainerPocketB: return kWornStorageUiLeft;
        case kInventoryContainerBackpack: return kShipPackUiLeft;
        default: return kShipPackUiLeft;
        }
    }
    return InventoryContainerUiLeft(container);
}

float ActiveInventoryContainerUiTop(int container)
{
    if (g_game.storageChestOpen)
    {
        switch (container)
        {
        case kInventoryContainerClothing: return 0.300f;
        case kInventoryContainerPocketA: return 0.462f;
        case kInventoryContainerPocketB: return 0.624f;
        default: return 0.300f;
        }
    }
    return InventoryContainerUiTop(container);
}

bool IsValidItemIndex(int itemIndex);

bool StorageChestHasItems(uint64_t chestId)
{
    if (chestId == 0) return false;
    for (size_t slot = 0; slot < g_game.inventory.size(); ++slot)
    {
        if (IsValidItemIndex(g_game.inventory[slot]) &&
            g_game.inventoryContainer[slot] == kInventoryContainerShipChest &&
            g_game.inventoryChestId[slot] == chestId)
        {
            return true;
        }
    }
    return false;
}

bool StorageChestExists(uint64_t chestId)
{
    if (chestId == 0) return false;
    return std::any_of(
        g_game.shipStations.begin(),
        g_game.shipStations.end(),
        [chestId](const ShipStation& station)
        {
            return station.kind == ShipStationKind::StorageChest && station.stableId == chestId;
});
}

bool InventoryContainerHasItems(int container, int ignoredSlot = -1)
{
    for (int slot = 0; slot < static_cast<int>(g_game.inventory.size()); ++slot)
    {
        if (slot != ignoredSlot && g_game.inventory[static_cast<size_t>(slot)] >= 0 &&
            InventorySlotMatchesContainer(slot, container))
        {
            return true;
}
    }
    return false;
}

ItemGridSize ItemBackpackGridSize(int itemIndex)
{
    if (itemIndex < 0 || itemIndex >= static_cast<int>(kItems.size())) return {};
    if (itemIndex == 27 || itemIndex == 45) return {2, 2};
    if (itemIndex == 34 || itemIndex == 35) return {3, 2};
    const ItemDef& item = kItems[static_cast<size_t>(itemIndex)];
    switch (item.kind)
    {
    case ItemKind::Melee:
        if (itemIndex == 38 || itemIndex == 40) return {1, 2};
        if (itemIndex == 39) return {1, 5};
        if (itemIndex == 41) return {2, 5};
        return item.power >= 20 ? ItemGridSize{2, 4} : ItemGridSize{1, 4};
    case ItemKind::Ranged:
        return itemIndex == 2 ? ItemGridSize{2, 2} : (item.tier >= 4 ? ItemGridSize{2, 5} : ItemGridSize{2, 4});
    case ItemKind::Grapple:
        return itemIndex == 44 ? ItemGridSize{2, 2} : ItemGridSize{2, 3};
    case ItemKind::Trinket:
        return itemIndex == kLanternItemIndex ? ItemGridSize{2, 2} : ItemGridSize{1, 1};
    case ItemKind::Consumable:
        return itemIndex == 7 ? ItemGridSize{1, 2} : ItemGridSize{1, 1};
    case ItemKind::Ammo:
        return {1, 1};
    case ItemKind::Throwable:
        return {1, 1};
    case ItemKind::Book:
        return {2, 2};
    case ItemKind::TradeGood:
        return item.price >= 180 ? ItemGridSize{3, 3} : (item.price >= 70 ? ItemGridSize{2, 3} : ItemGridSize{2, 2});
    case ItemKind::Clothing:
        return {3, 3};
    case ItemKind::Pocket:
        return {2, 2};
    case ItemKind::QuestItem:
        return {2, 2};
    default:
        return {};
    }
}

ItemGridSize InventorySlotGridSize(int slot)
{
    if (slot < 0 || slot >= static_cast<int>(g_game.inventory.size())) return {};
    ItemGridSize size = ItemBackpackGridSize(g_game.inventory[static_cast<size_t>(slot)]);
    if (g_game.inventoryGridRotated[static_cast<size_t>(slot)]) std::swap(size.width, size.height);
    return size;
}

bool InventoryPlacementFitsInContainerRotation(int slot, int container, int gridX, int gridY, bool rotated, int ignoredSlot = -1)
{
    if (slot < 0 || slot >= static_cast<int>(g_game.inventory.size()) || g_game.inventory[static_cast<size_t>(slot)] < 0 || g_game.inventory[static_cast<size_t>(slot)] >= kItemCount) return false;
    if (container == kInventoryContainerShipChest &&
        kItems[static_cast<size_t>(g_game.inventory[static_cast<size_t>(slot)])].kind == ItemKind::QuestItem)
    {
        return false;
    }
    ItemGridSize size = ItemBackpackGridSize(g_game.inventory[static_cast<size_t>(slot)]);
    if (rotated) std::swap(size.width, size.height);
    return PirateInventoryPlacement::FitsRectangle(
        {g_game.inventory.data(), g_game.inventoryGridX.data(), g_game.inventoryGridY.data(), g_game.inventory.size()},
        kItemCount, size, container, gridX, gridY, slot, ignoredSlot,
        InventoryContainerCellActive, InventorySlotMatchesContainer, InventorySlotGridSize);
}
bool InventoryPlacementFitsInContainer(int slot, int container, int gridX, int gridY, int ignoredSlot = -1)
{
    // Preserve the original short-circuit before accessing the rotation array.
    if(slot<0||slot>=static_cast<int>(g_game.inventory.size()))return false;
    return InventoryPlacementFitsInContainerRotation(slot,container,gridX,gridY,
        g_game.inventoryGridRotated[static_cast<size_t>(slot)],ignoredSlot);
}

bool InventoryPlacementFits(int slot, int gridX, int gridY, int ignoredSlot = -1)
{
    return InventoryPlacementFitsInContainer(
        slot,
        g_game.inventoryContainer[static_cast<size_t>(slot)],
        gridX,
        gridY,
        ignoredSlot);
}

bool BackpackItemPlacementFits(int itemIndex, bool rotated, int gridX, int gridY, int container = kInventoryContainerBackpack)
{
    ItemGridSize size = ItemBackpackGridSize(itemIndex);
    if (rotated) std::swap(size.width, size.height);
    return PirateInventoryPlacement::FitsRectangle(
        {g_game.inventory.data(), g_game.inventoryGridX.data(), g_game.inventoryGridY.data(), g_game.inventory.size()},
        kItemCount, size, container, gridX, gridY, -1, -1,
        InventoryContainerCellActive, InventorySlotMatchesContainer, InventorySlotGridSize);
}

int InventorySlotAtGridCell(int gridX, int gridY, int container = kInventoryContainerBackpack)
{
    return PirateInventoryPlacement::RecordAtCell(
        {g_game.inventory.data(), g_game.inventoryGridX.data(), g_game.inventoryGridY.data(), g_game.inventory.size()},
        kItemCount, container, gridX, gridY, InventorySlotMatchesContainer, InventorySlotGridSize);
}

bool TryPlaceInventorySlotFirstFit(int slot)
{
    if (slot < 0 || slot >= static_cast<int>(g_game.inventory.size()) ||
        g_game.inventory[static_cast<size_t>(slot)] < 0 ||
        g_game.inventory[static_cast<size_t>(slot)] >= kItemCount)
    {
        return false;
    }

    const int container = g_game.inventoryContainer[static_cast<size_t>(slot)];
    const ItemGridSize containerSize = InventoryContainerGridSize(container);
    return PirateInventoryPlacement::TryPlaceFirstFit(
        {g_game.inventoryGridX[static_cast<size_t>(slot)],
            g_game.inventoryGridY[static_cast<size_t>(slot)],
            g_game.inventoryGridRotated[static_cast<size_t>(slot)]},
        slot, containerSize, InventorySlotGridSize, InventoryPlacementFits);
}

void AutoArrangeLegacyInventoryGrid()
{
    std::array<std::array<bool, kInventoryMaxContainerCells>, kInventoryContainerCount> occupied{};
    for (int slot = 0; slot < static_cast<int>(g_game.inventory.size()); ++slot)
    {
        if (g_game.inventory[static_cast<size_t>(slot)] < 0 || g_game.inventory[static_cast<size_t>(slot)] >= kItemCount) continue;
        ItemGridSize size = InventorySlotGridSize(slot);
        const int container = std::clamp(g_game.inventoryContainer[static_cast<size_t>(slot)], 0, kInventoryContainerCount - 1);
        if (container == kInventoryContainerShipChest)
        {
            continue;
        }
        const ItemGridSize containerSize = InventoryContainerGridSize(container);
        bool placed = false;
        for (int rotation = 0; rotation < 2 && !placed; ++rotation)
        {
            g_game.inventoryGridRotated[static_cast<size_t>(slot)] = rotation != 0;
            size = InventorySlotGridSize(slot);
            for (int y = 0; y + size.height <= containerSize.height && !placed; ++y)
            {
                for (int x = 0; x + size.width <= containerSize.width; ++x)
                {
                    bool free = true;
                    for (int cy = 0; cy < size.height && free; ++cy)
                        for (int cx = 0; cx < size.width; ++cx)
                            if (!InventoryContainerCellActive(container, x + cx, y + cy) ||
                                occupied[static_cast<size_t>(container)][static_cast<size_t>((y + cy) * containerSize.width + x + cx)]) { free = false; break; }
                    if (!free) continue;
                    g_game.inventoryGridX[static_cast<size_t>(slot)] = x;
                    g_game.inventoryGridY[static_cast<size_t>(slot)] = y;
                    for (int cy = 0; cy < size.height; ++cy)
                        for (int cx = 0; cx < size.width; ++cx)
                            occupied[static_cast<size_t>(container)][static_cast<size_t>((y + cy) * containerSize.width + x + cx)] = true;
                    placed = true;
                    break;
                }
            }
        }
        if (!placed)
        {
            g_game.inventoryGridX[static_cast<size_t>(slot)] = -20;
            g_game.inventoryGridY[static_cast<size_t>(slot)] = -20;
            g_game.inventoryGridRotated[static_cast<size_t>(slot)] = false;
        }
    }
}

constexpr std::array<const char*, 12> kCrewNames{{
    "MARA",
    "FINN",
    "LOWE",
    "BESS",
    "TOMA",
    "NELL",
    "KITO",
    "ROOK",
    "SABLE",
    "IVAN",
    "PAX",
    "MIRA",
}};

constexpr std::array<const char*, 12> kCrewBios{{
    "CAN READ CLOUDS LIKE MAPS",
    "LAUGHS FIRST AND SWINGS SECOND",
    "KEEPS THE CANNONS CLEAN",
    "KNOWS EVERY TAVERN SONG",
    "PATCHES HULL AND TEMPERS",
    "NEVER WASTES A BISCUIT",
    "FOLLOWS ORDERS BUT QUESTIONS LUCK",
    "SLEEPS BESIDE THE RUM BARREL",
    "COUNTS COINS BY MOONLIGHT",
    "WANTS A REAL LEGEND TO SERVE",
    "FIXES NETS WITH FAST HANDS",
    "WRITES NAMES IN THE SHIP LOG",
}};

float Random01(uint32_t& seed)
{
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>((seed >> 8) & 0x00FFFFFF) / static_cast<float>(0x01000000);
}

uint32_t FreshRuntimeSeed()
{
    // Procedural content remains deterministic after a run starts, but a new
    // run must not restart from the same compile-time seed. Mix both clocks,
    // the process id, and a per-process sequence so rapid resets also differ.
    static uint64_t sequence = 0;
    const uint64_t wallClock = static_cast<uint64_t>(
        std::chrono::system_clock::now().time_since_epoch().count());
    const uint64_t steadyClock = static_cast<uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    uint64_t value = wallClock ^ (steadyClock + 0x9E3779B97F4A7C15ull);
    value ^= static_cast<uint64_t>(GetCurrentProcessId()) << 32;
    value ^= (++sequence) * 0xD1B54A32D192ED03ull;

    // SplitMix64 finalizer folds nearby clock values into unrelated roots.
    value ^= value >> 30;
    value *= 0xBF58476D1CE4E5B9ull;
    value ^= value >> 27;
    value *= 0x94D049BB133111EBull;
    value ^= value >> 31;
    uint32_t seed = static_cast<uint32_t>(value ^ (value >> 32));
    if (seed == 0u || seed == kGoldenSliceWorldSeed)
    {
        seed ^= 0xA511E9B3u;
    }
    return seed;
}

float RandomRange(uint32_t& seed, float minValue, float maxValue)
{
    return minValue + (maxValue - minValue) * Random01(seed);
}

float Length2D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

float LengthSq2D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return dx * dx + dz * dz;
}

float Length2D(const XMFLOAT2& value)
{
    return std::sqrt(value.x * value.x + value.y * value.y);
}

float DistancePointToSegment2D(const XMFLOAT2& point, const XMFLOAT2& a, const XMFLOAT2& b)
{
    const float abx = b.x - a.x;
    const float abz = b.y - a.y;
    const float lengthSq = abx * abx + abz * abz;
    if (lengthSq <= 0.00001f)
    {
        const float dx = point.x - a.x;
        const float dz = point.y - a.y;
        return std::sqrt(dx * dx + dz * dz);
    }

    const float t = std::clamp(((point.x - a.x) * abx + (point.y - a.y) * abz) / lengthSq, 0.0f, 1.0f);
    const float closestX = a.x + abx * t;
    const float closestZ = a.y + abz * t;
    const float dx = point.x - closestX;
    const float dz = point.y - closestZ;
    return std::sqrt(dx * dx + dz * dz);
}

XMFLOAT3 Color(float r, float g, float b)
{
    return XMFLOAT3(r, g, b);
}

XMFLOAT3 LerpColor(const XMFLOAT3& a, const XMFLOAT3& b, float t)
{
    const float clamped = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return XMFLOAT3(
        a.x + (b.x - a.x) * clamped,
        a.y + (b.y - a.y) * clamped,
        a.z + (b.z - a.z) * clamped);
}

float Clamp01(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

XMFLOAT2 Normalize2D(const XMFLOAT2& value, const XMFLOAT2& fallback = {0.0f, 1.0f})
{
    const float length = std::sqrt(value.x * value.x + value.y * value.y);
    if (length <= 0.0001f)
    {
        return fallback;
    }
    return {value.x / length, value.y / length};
}

XMFLOAT2 Lerp2D(const XMFLOAT2& a, const XMFLOAT2& b, float t)
{
    const float clamped = Clamp01(t);
    return {
        a.x + (b.x - a.x) * clamped,
        a.y + (b.y - a.y) * clamped};
}













const EditorTweak& ConstEditorTweakFor(EditorTarget target)
{
    return g_editorTweaks[static_cast<size_t>(target)];
}









void SanitizeEditorTweak(EditorTweak& tweak)
{
    tweak.size = std::clamp(tweak.size, 0.10f, 4.00f);
    tweak.shape.x = std::clamp(tweak.shape.x, 0.10f, 4.00f);
    tweak.shape.y = std::clamp(tweak.shape.y, 0.10f, 4.00f);
    tweak.shape.z = std::clamp(tweak.shape.z, 0.10f, 4.00f);
    tweak.route.x = std::clamp(tweak.route.x, 0.10f, 4.00f);
    tweak.route.y = std::clamp(tweak.route.y, 0.10f, 4.00f);
    tweak.route.z = std::clamp(tweak.route.z, 0.10f, 4.00f);
}

EditorTweak IslandEditorTweak(EditorTarget target)
{
    EditorTweak tweak = ConstEditorTweakFor(target);
    SanitizeEditorTweak(tweak);
    return tweak;
}

float TownEditorTemplateChoice()
{
    return IslandEditorTweak(EditorTarget::TownIsland).size;
}

float TownEditorHeightScale()
{
    return IslandEditorTweak(EditorTarget::TownIsland).shape.x;
}

float TownEditorTreeScale()
{
    return IslandEditorTweak(EditorTarget::TownIsland).shape.y;
}

float TownEditorRoadScale()
{
    return IslandEditorTweak(EditorTarget::TownIsland).shape.z;
}

float TownEditorPlazaScale()
{
    return IslandEditorTweak(EditorTarget::TownIsland).route.x;
}

float TownEditorShopSpreadScale()
{
    return IslandEditorTweak(EditorTarget::TownIsland).route.y;
}

float TownEditorChestDistanceScale()
{
    return IslandEditorTweak(EditorTarget::TownIsland).route.z;
}

float WildEditorHeightScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).size;
}

float WildEditorTreeScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).shape.x;
}

float WildEditorShoreScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).shape.y;
}

float WildEditorCampDistanceScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).shape.z;
}

float WildEditorChestDistanceScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).route.x;
}

float WildEditorLifeScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).route.y;
}

float WildEditorDetailScale()
{
    return IslandEditorTweak(EditorTarget::WildIsland).route.z;
}

void SanitizeEditorPrimitive(EditorPrimitive& primitive)
{
    primitive.half.x = std::clamp(primitive.half.x, 0.015f, 12.0f);
    primitive.half.y = std::clamp(primitive.half.y, 0.015f, 12.0f);
    primitive.half.z = std::clamp(primitive.half.z, 0.015f, 12.0f);
    primitive.position.x = std::clamp(primitive.position.x, -24.0f, 24.0f);
    primitive.position.y = std::clamp(primitive.position.y, -12.0f, 24.0f);
    primitive.position.z = std::clamp(primitive.position.z, -24.0f, 24.0f);
    const auto normalizeAngle = [](float angle) -> float
    {
        while (angle > kPi)
        {
            angle -= XM_2PI;
        }
        while (angle < -kPi)
        {
            angle += XM_2PI;
        }
        return angle;
    };
    primitive.rotation.x = normalizeAngle(primitive.rotation.x);
    primitive.rotation.y = normalizeAngle(primitive.rotation.y);
    primitive.rotation.z = normalizeAngle(primitive.rotation.z);
    primitive.color.x = Clamp01(primitive.color.x);
    primitive.color.y = Clamp01(primitive.color.y);
    primitive.color.z = Clamp01(primitive.color.z);
    primitive.alpha = std::clamp(primitive.alpha, 0.05f, 1.0f);
}

void SanitizeEditorAccessSettings(EditorAccessSettings& settings)
{
    settings.shipLadderOffset.x = std::clamp(settings.shipLadderOffset.x, -2.0f, 2.0f);
    settings.shipLadderOffset.y = std::clamp(settings.shipLadderOffset.y, -1.0f, 1.0f);
    settings.shipLadderOffset.z = std::clamp(settings.shipLadderOffset.z, -2.0f, 2.0f);
    settings.shipLadderRadius = std::clamp(settings.shipLadderRadius, 0.18f, 1.20f);
    settings.landingRampTopX = std::clamp(settings.landingRampTopX, 2.20f, 4.80f);
    settings.landingRampBottomX = std::clamp(settings.landingRampBottomX, settings.landingRampTopX + 0.45f, 7.20f);
    settings.landingRampCenterZ = std::clamp(settings.landingRampCenterZ, -3.20f, 1.20f);
    settings.landingRampWidth = std::clamp(settings.landingRampWidth, 0.52f, 2.80f);
    settings.landingRampMargin = std::clamp(settings.landingRampMargin, 0.02f, 0.55f);
    settings.landingRampTopHandoffBackX = std::clamp(settings.landingRampTopHandoffBackX, 1.70f, settings.landingRampTopX + 0.20f);
}







const EditorModel& ConstEditorModelFor(EditorTarget target)
{
    return g_editorModels[static_cast<size_t>(target)];
}





















































#include "rendering/animation/pirate_walk_editor_scale_original_cpu.h"

XMFLOAT3 ApplyEditorScale(const XMFLOAT3& baseScale, EditorTarget target)
{
    EditorScaleDefaultSourcesCpu sources;
    return ApplyEditorScaleOriginalCpu(baseScale,target,sources);
}



float EditorRouteA(EditorTarget target)
{
    return ConstEditorTweakFor(target).route.x;
}

float EditorRouteB(EditorTarget target)
{
    return ConstEditorTweakFor(target).route.y;
}

float EditorRouteC(EditorTarget target)
{
    return ConstEditorTweakFor(target).route.z;
}























const char* ShipHullClassName(ShipHullClass hullClass)
{
    switch (hullClass)
    {
    case ShipHullClass::Sloop: return "RAFT";
    case ShipHullClass::Brig: return "SLOOP";
    case ShipHullClass::Frigate: return "BRIG";
    case ShipHullClass::Galleon: return "BRIG+";
    default: return "RAFT";
    }
}

int ShipHullClassRank(ShipHullClass hullClass)
{
    switch (hullClass)
    {
    case ShipHullClass::Sloop: return 0;
    case ShipHullClass::Brig: return 1;
    case ShipHullClass::Frigate: return 2;
    case ShipHullClass::Galleon: return 3;
    default: return 0;
    }
}

bool IsMinimalShipHull(ShipHullClass hullClass)
{
    return hullClass == ShipHullClass::Sloop;
}

bool IsMinimalShipStationAllowed(ShipStationKind kind)
{
    return kind == ShipStationKind::Cannon || kind == ShipStationKind::FishingRod ||
        kind == ShipStationKind::RepairCrate ||
        kind == ShipStationKind::Sail ||
        kind == ShipStationKind::Engine ||
        kind == ShipStationKind::Rudder ||
        kind == ShipStationKind::Anchor ||
        kind == ShipStationKind::Ballast ||
        kind == ShipStationKind::CargoHold ||
        kind == ShipStationKind::ArmorPlate ||
        kind == ShipStationKind::FoodBarrel ||
        kind == ShipStationKind::RumBarrel ||
        kind == ShipStationKind::StorageChest;
}

ShipHullClass ShipHullClassForTier(int tier)
{
    switch (std::clamp(tier, 1, 4))
    {
    case 1: return ShipHullClass::Sloop;
    case 2: return ShipHullClass::Brig;
    case 3: return ShipHullClass::Frigate;
    default: return ShipHullClass::Galleon;
    }
}

int BaseShipMaxHull(ShipHullClass hullClass)
{
    switch (hullClass)
    {
    case ShipHullClass::Sloop: return 80;
    case ShipHullClass::Brig: return 175;
    case ShipHullClass::Frigate: return 240;
    case ShipHullClass::Galleon: return 280;
    default: return 80;
    }
}


int BaseShipCannonSlots(ShipHullClass hullClass)
{
    switch (hullClass)
    {
    case ShipHullClass::Sloop: return 0;
    case ShipHullClass::Brig: return 4;
    case ShipHullClass::Frigate: return 6;
    case ShipHullClass::Galleon: return 7;
    default: return 0;
    }
}


// Gameplay calibration for the authored unarmed player ship. Enemy hull classes
// continue to use their own templates; player upgrades/slot counts are retired.
void ConfigureFixedPlayerShip(ShipStats& ship)
{
    ship.hullClass = ShipHullClass::Brig;
    ship.maxHull = kFixedPlayerShipMaxHull;
    ship.hull = std::clamp(ship.hull, 0, ship.maxHull);
    ship.cannons = 0;
    ship.roundShot = ship.chainShot = ship.grapeShot = 0;
}


struct ShipAreaBounds
{
    float minX = -3.50f;
    float maxX = 3.50f;
    float minZ = -4.55f;
    float maxZ = 3.35f;
};

struct ShipLayout
{
    ShipAreaBounds deck;
    ShipAreaBounds interior;
    XMFLOAT3 deckHatch{0.0f, kDeckGroundY, -4.05f};
    XMFLOAT3 interiorHatch{0.0f, kShipInteriorGroundY, -3.45f};
    int interiorRooms = 2;
};

const char* ShipAreaName(ShipArea area)
{
    return area == ShipArea::Interior ? "CABIN" : "DECK";
}

float ShipAreaGroundY(ShipArea area)
{
    return area == ShipArea::Interior ? kShipInteriorGroundY : kDeckGroundY;
}

float ShipVisualFreeboardOffset(ShipHullClass)
{
    return 0.0f;
}

float ShipHullBottomThickness(ShipHullClass hullClass)
{
    return hullClass == ShipHullClass::Sloop ? 0.0f : 0.18f;
}

float ShipHullBottomThickness()
{
    return ShipHullBottomThickness(g_game.ship.hullClass);
}

float ShipHullPhysicsLocalY()
{
    return 0.0f;
}

float ShipVisualFreeboardOffset()
{
    return ShipVisualFreeboardOffset(g_game.ship.hullClass);
}

ShipLayout ShipLayoutForHull(ShipHullClass hullClass)
{
    const int rank = std::min(ShipHullClassRank(hullClass), 2);
    ShipLayout layout;
    if (hullClass == ShipHullClass::Sloop)
    {
        layout.deck = {-2.65f, 2.65f, -3.30f, 2.35f};
        layout.interior = {-1.20f, 1.20f, -1.20f, 1.20f};
        layout.deckHatch = {0.0f, kDeckGroundY, layout.deck.minZ + 0.42f};
        layout.interiorHatch = {0.0f, kShipInteriorGroundY, 0.0f};
        layout.interiorRooms = 0;
        return layout;
    }

    if (hullClass == ShipHullClass::Brig)
    {
        layout.deck = {-3.18f, 3.18f, -4.28f, 3.12f};
        layout.interior = {-1.20f, 1.20f, -1.20f, 1.20f};
        layout.deckHatch = {0.0f, kDeckGroundY, layout.deck.minZ + 0.72f};
        layout.interiorHatch = {0.0f, kShipInteriorGroundY, 0.0f};
        layout.interiorRooms = 0;
        return layout;
    }

    const float sizeRank = static_cast<float>(rank - 1);
    layout.deck = {
        -3.72f - sizeRank * 0.42f,
        3.72f + sizeRank * 0.42f,
        -4.95f - sizeRank * 0.70f,
        3.62f + sizeRank * 0.68f};
    layout.interior = {
        -2.72f - sizeRank * 0.48f,
        2.72f + sizeRank * 0.48f,
        -3.95f - sizeRank * 0.72f,
        2.52f + sizeRank * 0.56f};
    layout.deckHatch = {0.0f, kDeckGroundY, layout.deck.minZ + 0.52f};
    layout.interiorHatch = {0.0f, kShipInteriorGroundY, layout.interior.minZ + 0.46f};
    layout.interiorRooms = 3 + rank;
    return layout;
}


ShipLayout CurrentShipLayout()
{
    {
        ShipLayout layout;
        const float width = (OwnShipIsWarship() ? 4.32f : 2.42f)*kFixedShipAssetScale;
        layout.deck = {-width, width, ShipHullStern(g_ownShipHullKind), ShipHullBow(g_ownShipHullKind)};
        layout.interior = layout.deck;
        layout.interiorRooms = 0;
        return layout;
    }
}

std::vector<BuiltInSailSpec> BuiltInSailSpecsForCurrentShip()
{
    const ShipLayout layout = CurrentShipLayout();
    const ShipAreaBounds deck = layout.deck;
    const int visualRank = std::min(ShipHullClassRank(g_game.ship.hullClass), 2);
    const bool raftHull = g_game.ship.hullClass == ShipHullClass::Sloop;
    const bool minimalHull = IsMinimalShipHull(g_game.ship.hullClass);
    const float deckSternZ = deck.minZ - 1.20f;
    const float deckBowZ = deck.maxZ + 0.92f;
    const float deckCenterZ = (deckSternZ + deckBowZ) * 0.5f;
    const XMFLOAT3 sail = {0.92f, 0.86f, 0.66f};
    std::vector<BuiltInSailSpec> specs;
    specs.reserve(3);

    const auto addSail = [&](float x, float z, float mastHeight, float sailHalfWidth, float sailHalfHeight, XMFLOAT3 sailColor)
    {
        BuiltInSailSpec spec;
        spec.panelCenter = {x, 0.62f + mastHeight * 0.62f, z + 0.13f};
        spec.halfWidth = sailHalfWidth;
        spec.halfHeight = sailHalfHeight;
        spec.color = sailColor;
        spec.alpha = 0.96f;
        spec.areaWeight = std::max(0.10f, sailHalfWidth * sailHalfHeight * 4.0f);
        specs.push_back(spec);
    };

    if (raftHull)
    {
        addSail(0.0f, deckCenterZ - 0.10f, 2.85f, 1.65f, 0.88f, {0.86f, 0.90f, 0.98f});
    }
    else if (minimalHull)
    {
        addSail(0.0f, deckCenterZ + 0.05f, 3.60f, 1.48f, 0.95f, sail);
    }
    else if (visualRank >= 2)
    {
        addSail(0.0f, deckCenterZ - 1.10f, 4.05f, 1.75f, 1.10f, {0.07f, 0.075f, 0.080f});
        addSail(0.0f, deckCenterZ + 2.15f, 2.75f, 1.05f, 0.72f, {0.08f, 0.085f, 0.090f});
    }
    else
    {
        addSail(0.0f, deckCenterZ + 0.05f, 3.55f, 1.40f, 0.92f, sail);
    }

    return specs;
}

int BuiltInSailCount()
{
    return std::min(static_cast<int>(BuiltInSailSpecsForCurrentShip().size()), static_cast<int>(g_game.builtInSailOpenAmounts.size()));
}

void ResetAllBuiltInSails()
{
    for (float& open : g_game.builtInSailOpenAmounts)
    {
        open = 1.0f;
    }
    for (float& targetOpen : g_game.builtInSailTargetOpenAmounts)
    {
        targetOpen = 1.0f;
    }
}

#include "rendering/scene/pirate_shared_sail_normalize_original85ex_cpu.h"
void NormalizeSailRuntimeState()
{
    PirateSharedSailNormalizeOriginal85exCpu::NormalizeSailRuntimeState(g_game,BuiltInSailCount());
}

XMFLOAT3 ShipHelmLocalPosition()
{
    return ShipHullHelmLocalPosition(g_ownShipHullKind);
}

float ShipHullWaterlineHalfWidthAtZ(float localZ)
{
    if (OwnShipIsWarship()) return ShipHullHalfWidthAtZ(g_ownShipHullKind,localZ);
    {
        const float z = localZ/kFixedShipAssetScale;
        const auto& rows = pirate::fixed_ship::kWaterline;
        for (size_t i=1; i<std::size(rows); ++i)
        {
            if (z >= rows[i-1].forward && z <= rows[i].forward)
            {
                const float t = (z-rows[i-1].forward)/(rows[i].forward-rows[i-1].forward);
                return (rows[i-1].halfWidth*(1.0f-t)+rows[i].halfWidth*t)*kFixedShipAssetScale;
            }
        }
        return 0.0f;
    }
}

float ShipHullWaterlineBowZ()
{
    return ShipHullBow(g_ownShipHullKind);
}

float ShipHullWaterlineSternZ()
{
    return ShipHullStern(g_ownShipHullKind);
}

bool IsInsideShipHullWaterlineLocal(const XMFLOAT3& local, float margin = 0.0f)
{
    const float bowZ = ShipHullWaterlineBowZ();
    const float sternZ = ShipHullWaterlineSternZ();
    if (local.z < sternZ - margin || local.z > bowZ + margin)
    {
        return false;
    }
    const float halfWidth = ShipHullWaterlineHalfWidthAtZ(local.z) + margin;
    return std::abs(local.x) <= halfWidth;
}

ShipAreaBounds ShipWalkBounds(ShipArea area)
{
    const ShipLayout layout = CurrentShipLayout();
    return area == ShipArea::Interior ? layout.interior : layout.deck;
}

XMFLOAT3 ShipAreaHatchPosition(ShipArea area)
{
    const ShipLayout layout = CurrentShipLayout();
    return area == ShipArea::Interior ? layout.interiorHatch : layout.deckHatch;
}

XMFLOAT3 ShipLadderPosition()
{
    const ShipLayout layout = CurrentShipLayout();
    return {
        (layout.deckHatch.x + layout.interiorHatch.x) * 0.5f + g_editorAccessSettings.shipLadderOffset.x,
        (kDeckGroundY + kShipInteriorGroundY) * 0.5f + g_editorAccessSettings.shipLadderOffset.y,
        (layout.deckHatch.z + layout.interiorHatch.z) * 0.5f + 0.18f + g_editorAccessSettings.shipLadderOffset.z};
}

XMFLOAT3 ShipLadderTopPosition()
{
    XMFLOAT3 position = ShipLadderPosition();
    position.y = kDeckGroundY;
    return position;
}

XMFLOAT3 ShipLadderBottomPosition()
{
    XMFLOAT3 position = ShipLadderPosition();
    position.y = kShipInteriorGroundY;
    return position;
}

float ShipLadderRadius()
{
    EditorAccessSettings settings = g_editorAccessSettings;
    SanitizeEditorAccessSettings(settings);
    return settings.shipLadderRadius;
}

bool ShipHasSideBoardingLadders()
{
    return true;
}

bool ShipBoardingLadderDeployed(int ship, int side)
{
    if (side != -1 && side != 1) return false;
    const size_t index = side < 0 ? 0 : 1;
    if (ship == 0) return g_game.ownShipBoardingLadderDeployed[index];
    return ship > 0 && ship <= kMaxShipBattleEnemyShips &&
        g_game.enemyShips[static_cast<size_t>(ship - 1)].boardingLadderDeployed[index];
}

float ShipSideLadderTopLocalY()
{
    return ShipHullBoardingTop(g_ownShipHullKind,1).y*kFixedShipAssetScale;
}

float ShipSideLadderBottomLocalY()
{
    return ShipHullBoardingLower(g_ownShipHullKind,1).y*kFixedShipAssetScale;
}

float ShipSideLadderCenterLocalY()
{
    return (ShipSideLadderTopLocalY() + ShipSideLadderBottomLocalY()) * 0.5f;
}

float ShipSideLadderHalfHeight()
{
    return std::max(0.28f, (ShipSideLadderTopLocalY() - ShipSideLadderBottomLocalY()) * 0.5f);
}

float ShipSideLadderBoardingSnapLocalY()
{
    return ShipSideLadderBottomLocalY();
}

XMFLOAT3 ShipSideLadderLocalPosition(int side)
{
    {
        XMFLOAT3 p = FixedShipPoint(ShipHullBoardingTop(g_ownShipHullKind,side));
        p.y = ShipSideLadderCenterLocalY();
        return p;
    }
}

float ShipSideLadderLocalYaw(int side)
{
    return side < 0 ? XM_PIDIV2 : -XM_PIDIV2;
}

ShipArea ShipAreaForY(float y)
{
    (void)y;
    return ShipArea::Deck;
}

bool IsNearShipLadderXZ(const XMFLOAT3& position, float radius)
{
    const XMFLOAT3 ladder = ShipLadderPosition();
    const float dx = position.x - ladder.x;
    const float dz = position.z - ladder.z;
    return dx * dx + dz * dz <= radius * radius;
}


bool StationAllowedInShipAreaForHull(ShipHullClass hullClass, ShipStationKind kind, ShipArea area)
{
    if (area != ShipArea::Deck)
    {
        return false;
    }
    if (IsMinimalShipHull(hullClass))
    {
        return area == ShipArea::Deck && IsMinimalShipStationAllowed(kind);
    }

    switch (kind)
    {
    case ShipStationKind::Cannon:
    case ShipStationKind::FishingRod:
    case ShipStationKind::Sail:
    case ShipStationKind::Engine:
    case ShipStationKind::Rudder:
    case ShipStationKind::Anchor:
        return area == ShipArea::Deck;
    case ShipStationKind::RepairCrate:
    case ShipStationKind::Ballast:
    case ShipStationKind::CargoHold:
    case ShipStationKind::ArmorPlate:
        return true;
    case ShipStationKind::FoodBarrel:
    case ShipStationKind::RumBarrel:
    case ShipStationKind::Hammock:
    case ShipStationKind::Galley:
    case ShipStationKind::WashTub:
    case ShipStationKind::MedicineChest:
    case ShipStationKind::StorageChest:
        return true;
    default:
        return true;
    }
}

bool StationAllowedInShipArea(ShipStationKind kind, ShipArea area)
{
    return StationAllowedInShipAreaForHull(g_game.ship.hullClass, kind, area);
}

bool IsShipStationAvailableForCurrentHull(const ShipStation& station)
{
    if (station.builtIn && station.area == ShipArea::Deck &&
        station.kind == ShipStationKind::Cannon) return true;
    return station.kind == ShipStationKind::StorageChest && station.area == ShipArea::Deck;
}


float NormalizeShipStationYaw(float yaw)
{
    while (yaw > kPi)
    {
        yaw -= kPi * 2.0f;
    }
    while (yaw < -kPi)
    {
        yaw += kPi * 2.0f;
    }
    return yaw;
}

float DefaultShipStationYaw(ShipStationKind kind, const XMFLOAT3& position)
{
    switch (kind)
    {
    case ShipStationKind::Cannon:
    case ShipStationKind::FishingRod:
        return position.x > 0.0f ? -XM_PIDIV2 : XM_PIDIV2;
    case ShipStationKind::Engine:
    case ShipStationKind::Rudder:
        return kPi;
    case ShipStationKind::Anchor:
        return position.x > 0.0f ? -XM_PIDIV2 : XM_PIDIV2;
    case ShipStationKind::Sail:
        return 0.0f;
    default:
        return 0.0f;
    }
}

void NormalizeShipStation(ShipStation& station)
{
    station.yaw = NormalizeShipStationYaw(station.yaw);
    station.cooldown = std::max(0.0f, station.cooldown);
    station.sailOpenAmount = Clamp01(station.sailOpenAmount);
    station.targetSailOpenAmount = Clamp01(station.targetSailOpenAmount);
    if (station.kind != ShipStationKind::Sail)
    {
        station.sailOpenAmount = 1.0f;
        station.targetSailOpenAmount = 1.0f;
    }
}

ShipStation MakeShipStationWithYaw(ShipStationKind kind, ShipArea area, const XMFLOAT3& position, float yaw, float cooldown = 0.0f)
{
    ShipStation station;
    station.stableId = g_game.nextShipStationId++;
    station.kind = kind;
    station.area = area;
    station.position = position;
    station.yaw = yaw;
    station.cooldown = cooldown;
    NormalizeShipStation(station);
    return station;
}

ShipStation MakeShipStation(ShipStationKind kind, ShipArea area, const XMFLOAT3& position, float cooldown = 0.0f)
{
    return MakeShipStationWithYaw(kind, area, position, DefaultShipStationYaw(kind, position), cooldown);
}










int MaxHull()
{
    return std::max(1,g_game.ship.maxHull);
}


float ShipHullDamage01()
{
    return 1.0f-Clamp01(static_cast<float>(g_game.ship.hull)/MaxHull());
}


float ShipArmorProtection01();
void RegisterShipBreach(int damage, const XMFLOAT3& localPosition);

int ApplyPlayerShipHullDamage(int damage, const XMFLOAT3& localPosition, int minimumHull = 0)
{
    if (g_navalTestActive && g_navalTestRunConfig.invulnerable) return 0;
    const float armor = ShipArmorProtection01();
    const int appliedDamage = std::max(0, static_cast<int>(std::ceil(static_cast<float>(damage) * (1.0f - armor))));
    if (appliedDamage <= 0)
    {
        return 0;
    }
    const int hullBefore = g_game.ship.hull;
    g_game.ship.hull = std::max(minimumHull, g_game.ship.hull - appliedDamage);
    const int actualDamage = std::max(0, hullBefore - g_game.ship.hull);
    RegisterShipBreach(actualDamage, localPosition);

    g_game.shipPhysics.signature = 0;
    return actualDamage;
}


int CountShipStations(ShipStationKind kind)
{
    int count = 0;
    for (const ShipStation& station : g_game.shipStations)
    {
        if (station.kind == kind && IsShipStationAvailableForCurrentHull(station))
        {
            ++count;
        }
    }
    return count;
}

int MountedCannonCount()
{
    return CountShipStations(ShipStationKind::Cannon);
}


int ShipCargoHoldModuleCount()
{
    return CountShipStations(ShipStationKind::CargoHold);
}


int ShipAnchorModuleCount()
{
    return CountShipStations(ShipStationKind::Anchor);
}

float ShipCargoCapacity()
{
    return 80.0f;
}

int InventoryTradeGoodCount()
{
    int count = 0;
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        const int itemIndex = g_game.inventory[i];
        if (itemIndex >= 0 &&
            itemIndex < static_cast<int>(kItems.size()) &&
            g_game.inventoryContainer[i] >= kInventoryContainerBackpack &&
            g_game.inventoryContainer[i] <= kInventoryContainerPocketB &&
            kItems[static_cast<size_t>(itemIndex)].kind == ItemKind::TradeGood)
        {
            ++count;
        }
    }
    return count;
}

int CarriedInventorySlotAtDisplayIndex(int displayIndex)
{
    if (displayIndex < 0) return -1;
    int current = 0;
    for (int slot = 0; slot < static_cast<int>(g_game.inventory.size()); ++slot)
    {
        if (!IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot)]) ||
            g_game.inventoryContainer[static_cast<size_t>(slot)] < kInventoryContainerBackpack ||
            g_game.inventoryContainer[static_cast<size_t>(slot)] > kInventoryContainerPocketB)
        {
            continue;
        }
        if (current++ == displayIndex) return slot;
    }
    return -1;
}

float ShipCargoLoadRatio()
{
    const float capacity = std::max(1.0f, ShipCargoCapacity());
    return Clamp01(static_cast<float>(InventoryTradeGoodCount() + std::max(0, g_game.ship.cargoLots)) / capacity);
}

float ShipCargoMass()
{
    // Cargo/hold weight is intentionally disabled for the current inventory
    // pass.  Re-enable a calculated mass here when ship-load handling returns.
    return 0.0f;
}

float ShipWaterIngressMass(float totalBuoyancy)
{
    const float damage01 = ShipHullDamage01();
    if (damage01 <= 0.001f)
    {
        return 0.0f;
    }
    return damage01 * damage01 * std::max(1.0f, totalBuoyancy) * 0.22f;
}

float ShipArmorProtection01()
{
    return 0.0f;
}

float ShipBallastStabilityBonus()
{
    return 0.0f;
}

bool CannonMatchesBroadside(const ShipStation& station, BroadsideSide side)
{
    if (station.kind != ShipStationKind::Cannon)
    {
        return false;
    }
    if (std::abs(station.position.x) < 0.10f)
    {
        return true;
    }
    return side == BroadsideSide::Port ? station.position.x < 0.0f : station.position.x > 0.0f;
}

int ShipStationCapacityLimit()
{
    return 0;
}

int ShipCannonSlotLimit()
{
    return OwnShipIsWarship() ? 38 : kFixedPlayerCannonMountCount;
}

int MountedCannonCountForSide(BroadsideSide side)
{
    int count = 0;
    for (const ShipStation& station : g_game.shipStations)
    {
        if (IsShipStationAvailableForCurrentHull(station) && CannonMatchesBroadside(station, side))
        {
            ++count;
        }
    }
    return std::min(count, ShipCannonSlotLimit());
}

void RefreshMountedCannons()
{
    g_game.ship.cannons = MountedCannonCount();
}

void ClampShipDerivedStats()
{

    g_game.shipArea = ShipArea::Deck;
    const int crewCount = std::min(g_game.crew.sailors, static_cast<int>(g_game.crewMembers.size()));
    for (int i = 0; i < crewCount; ++i)
    {
        g_game.deckCrewAreas[static_cast<size_t>(i)] = ShipArea::Deck;
        if (!NavalRuntimeActive()) g_game.deckCrewPositions[static_cast<size_t>(i)].y = kDeckGroundY;
        g_game.crewMembers[static_cast<size_t>(i)].deckClimbingLadder = false;
        g_game.crewMembers[static_cast<size_t>(i)].deckLadderTargetArea = ShipArea::Deck;
    }
    // Derived-stat refresh may cap damage, but must never revive a sunk ship.
    g_game.ship.hull = std::clamp(g_game.ship.hull, 0, MaxHull());
    RefreshMountedCannons();
    g_game.shipPhysics.signature = 0;
}


float CannonReloadSeconds()
{
    if (NavalRuntimeActive()) return 3.0f; // Physical crew task owns loading.
    const float workBonus = 1.0f + static_cast<float>(g_game.playerStats.strength + g_game.playerStats.vitality + g_game.playerStats.cunning) * 0.012f;
    const float fatiguePenalty = 1.0f + Clamp01(g_game.cannonCrewFatigue) * 0.55f;
    const float crewBonus = CannonCrewEfficiency(g_game.selectedBroadsideSide);
    return std::max(0.75f, (3.0f - crewBonus * 0.16f) / workBonus * fatiguePenalty);
}

int& CannonAmmoStock(CannonAmmoKind ammo)
{
    switch (ammo)
    {
    case CannonAmmoKind::Chain: return g_game.ship.chainShot;
    case CannonAmmoKind::Grape: return g_game.ship.grapeShot;
    case CannonAmmoKind::Round:
    default: return g_game.ship.roundShot;
    }
}

uint64_t ShipPhysicsSignature()
{
    // One authored configuration supplies the player ship handling cache.
    return 0x4649584544534831ull + static_cast<uint64_t>(g_ownShipHullKind);
}


void RebuildShipPhysicsCache()
{
    {
        ShipPhysicsCache cache;
        cache.signature = ShipPhysicsSignature();
        const auto& handling=ShipHandlingForHull(g_ownShipHullKind);
        // Initial handling calibration, not a physical mass measurement.
        cache.dryMass = cache.totalMass = handling.dryMass;
        cache.totalBuoyancy = handling.buoyancy;
        cache.floatRatio = cache.totalBuoyancy / cache.totalMass;
        cache.draft = 0.0f;
        for (const auto& section : ShipHullSections(g_ownShipHullKind))
            cache.draft = std::max(cache.draft, -section.bottom * kFixedShipAssetScale);
        cache.sailModules = OwnShipIsWarship() ? 3 : 1;
        cache.rudderModules = 1;
        cache.sailPropulsion = cache.propulsion = 1.0f;
        cache.enginePropulsion = 0.0f;
        cache.steering = handling.steering;
        cache.stability = handling.stability;
        cache.forwardDrag = handling.forwardDrag;
        cache.sideDrag = handling.sideDrag;
        cache.angularDrag = handling.angularDrag;
        cache.maxSpeed = handling.maxSpeed;
        cache.anchorHold = 1.0f;
        g_game.shipPhysics = cache;
        return;
    }
}

const ShipPhysicsCache& EnsureShipPhysicsCache()
{
    const uint64_t signature = ShipPhysicsSignature();
    if (g_game.shipPhysics.signature != signature)
    {
        RebuildShipPhysicsCache();
    }
    return g_game.shipPhysics;
}

void SyncShipVelocityFromScalarSpeed()
{
    const float speedSq = g_game.shipVelocity.x * g_game.shipVelocity.x + g_game.shipVelocity.y * g_game.shipVelocity.y;
    if (speedSq > 0.0004f || std::abs(g_game.shipSpeed) <= 0.0004f)
    {
        return;
    }
    g_game.shipVelocity = {std::sin(g_game.shipYaw) * g_game.shipSpeed, std::cos(g_game.shipYaw) * g_game.shipSpeed};
}

void StopShipMotion()
{
    g_game.shipVelocity = {0.0f, 0.0f};
    g_game.shipSpeed = 0.0f;
    g_game.shipAngularVelocity = 0.0f;
    g_game.shipRudder = 0.0f;
}

float ShipVelocityMagnitude()
{
    return std::sqrt(g_game.shipVelocity.x * g_game.shipVelocity.x + g_game.shipVelocity.y * g_game.shipVelocity.y);
}


float ShipStormVulnerability01(const ShipPhysicsCache& cache)
{
    const float buoyancyRisk = Clamp01((1.18f - cache.floatRatio) / 0.34f);
    const float draftRisk = Clamp01((cache.draft - 0.58f) / 0.48f);
    const float stabilityRisk = Clamp01((0.78f - cache.stability) / 0.28f);
    const float listRisk = Clamp01((std::abs(cache.listBalance) - 0.18f) / 0.54f);
    const float trimRisk = Clamp01((std::abs(cache.trimBalance) - 0.34f) / 0.82f);
    const float damagedHullRisk = Clamp01(ShipHullDamage01());

    return Clamp01(
        buoyancyRisk * 0.26f +
        draftRisk * 0.18f +
        stabilityRisk * 0.14f +
        listRisk * 0.08f +
        trimRisk * 0.06f +
        damagedHullRisk * 0.18f);
}

float ShipStormVulnerability01()
{

    return ShipStormVulnerability01(EnsureShipPhysicsCache());
}

float ShipStormDamageScale(const ShipPhysicsCache& cache, float vulnerability)
{
    (void)cache;
    return std::clamp(0.78f + vulnerability * 1.16f, 0.72f, 2.08f);
}

const char* ShipStormRiskLabel(float vulnerability)
{
    if (vulnerability >= 0.82f)
    {
        return "CRITICAL";
    }
    if (vulnerability >= 0.62f)
    {
        return "HIGH";
    }
    if (vulnerability >= 0.36f)
    {
        return "MED";
    }
    return "LOW";
}

const wchar_t* ShipStormRiskLabelW(float vulnerability)
{
    if (vulnerability >= 0.82f)
    {
        return L"critical";
    }
    if (vulnerability >= 0.62f)
    {
        return L"high";
    }
    if (vulnerability >= 0.36f)
    {
        return L"medium";
    }
    return L"low";
}


const char* ShipPhysicsDiagnosticText()
{
    return MountedCannonCount() > 0 ? "FIXED HULL / ONE SAIL / MOUNTED CANNONS" :
        "FIXED HULL / ONE SAIL / NO CANNONS";
}

const char* ShipPhysicsWarningText()
{
    if (g_game.ship.hull < MaxHull() / 3) return "HULL DAMAGED";
    if (ShipCargoLoadRatio() > 0.92f) return "CARGO FULL";
    return "BALANCED";
}

const ItemDef& Item(int index)
{
    return kItems[static_cast<size_t>(std::clamp(index, 0, static_cast<int>(kItems.size()) - 1))];
}

bool IsValidItemIndex(int itemIndex);
const char* StationName(ShipStationKind kind);

const char* WeaponFamilyName(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::Unarmed: return "UNARMED";
    case WeaponFamily::LightBlade: return "LIGHT BLADE";
    case WeaponFamily::Cutlass: return "CUTLASS";
    case WeaponFamily::Heavy: return "HEAVY";
    case WeaponFamily::Long: return "LONG";
    default: return "UNARMED";
    }
}

WeaponFamily MeleeWeaponFamily(const ItemDef& item, bool armed)
{
    if (!armed || item.kind != ItemKind::Melee)
    {
        return WeaponFamily::Unarmed;
    }

    if (std::strstr(item.name, "DAGGER"))
    {
        return WeaponFamily::LightBlade;
    }
    if (std::strstr(item.name, "AXE"))
    {
        return WeaponFamily::Heavy;
    }
    if (std::strstr(item.name, "STICK") ||
        std::strstr(item.name, "PIKE") ||
        std::strstr(item.name, "HARPOON"))
    {
        return WeaponFamily::Long;
}
    return WeaponFamily::Cutlass;
}

WeaponSkillId WeaponSkillForMelee(const ItemDef& item, bool armed)
{
    if (!armed || item.kind != ItemKind::Melee) return WeaponSkillId::Unarmed;
    if (std::strstr(item.name, "AXE")) return WeaponSkillId::Axe;
    switch (MeleeWeaponFamily(item, armed))
    {
    case WeaponFamily::LightBlade: return WeaponSkillId::LightBlade;
    case WeaponFamily::Cutlass: return WeaponSkillId::Cutlass;
    case WeaponFamily::Long: return WeaponSkillId::Long;
    case WeaponFamily::Heavy: return WeaponSkillId::Axe;
    case WeaponFamily::Unarmed:
    default: return WeaponSkillId::Unarmed;
    }
}

int WeaponSkillIndex(WeaponSkillId skill)
{
    return std::clamp(static_cast<int>(skill), 0, kWeaponSkillCount - 1);
}

WeaponSkillProgress& PlayerWeaponSkill(WeaponSkillId skill)
{
    return g_game.playerStats.weaponSkills[static_cast<size_t>(WeaponSkillIndex(skill))];
}

const WeaponSkillProgress& PlayerWeaponSkillProgress(WeaponSkillId skill)
{
    return g_game.playerStats.weaponSkills[static_cast<size_t>(WeaponSkillIndex(skill))];
}

const char* WeaponSkillName(WeaponSkillId skill)
{
    switch (skill)
    {
    case WeaponSkillId::Unarmed: return "UNARMED";
    case WeaponSkillId::LightBlade: return "LIGHT BLADE";
    case WeaponSkillId::Cutlass: return "CUTLASS";
    case WeaponSkillId::Axe: return "AXE";
    case WeaponSkillId::Long: return "LONG WEAPON";
    case WeaponSkillId::Handgun: return "HANDGUN";
    case WeaponSkillId::LongGun: return "LONG GUN";
    case WeaponSkillId::Bow: return "BOW";
    default: return "WEAPON";
    }
}

float WeaponSkillExperienceForNextLevel(int level)
{
    return 18.0f + static_cast<float>(std::max(0, level - 1)) * 11.0f;
}

bool PlayerHasWeaponSkillLevel(WeaponSkillId skill, int level)
{
    return PlayerWeaponSkillProgress(skill).level >= level;
}

const char* WeaponSkillUnlockName(WeaponSkillId skill, int level)
{
    if (level == 1)
    {
        switch (skill)
        {
        case WeaponSkillId::Cutlass: return "COUNTER SLASH";
        case WeaponSkillId::Axe: return "HEAVY FOLLOWUP";
        case WeaponSkillId::LightBlade: return "TURNING CUT";
        case WeaponSkillId::Long: return "BRACE THRUST";
        case WeaponSkillId::Unarmed: return "KNEE STRIKE";
        default: return "TECHNIQUE SLOT";
        }
    }
    if (level == 4)
    {
        switch (skill)
        {
        case WeaponSkillId::Cutlass: return "TURNING GUARD";
        case WeaponSkillId::Axe: return "EXECUTION CHOP";
        case WeaponSkillId::LightBlade: return "SIDE CUT";
        case WeaponSkillId::Long: return "LONG SWEEP";
        case WeaponSkillId::Unarmed: return "ELBOW STRIKE";
        default: return "TECHNIQUE SLOT";
        }
    }
    if (level == 7)
    {
        switch (skill)
        {
        case WeaponSkillId::Cutlass: return "SPIN FINISHER";
        case WeaponSkillId::Axe: return "AXE UPPERCUT";
        case WeaponSkillId::LightBlade: return "PASS THROUGH";
        case WeaponSkillId::Long: return "RETREAT THRUST";
        case WeaponSkillId::Unarmed: return "DECK THROW";
        default: return "TECHNIQUE SLOT";
        }
    }
    if (level == 10)
    {
        switch (skill)
        {
        case WeaponSkillId::Cutlass: return "WAVE FINISHER";
        case WeaponSkillId::Axe: return "WHIRLWIND";
        case WeaponSkillId::LightBlade: return "DODGE FLURRY";
        case WeaponSkillId::Long: return "PIERCING RUSH";
        case WeaponSkillId::Unarmed: return "BRAWLER FINISHER";
        default: return "TECHNIQUE SLOT";
        }
    }
    return nullptr;
}

void ShowWeaponSkillProgressMessage(WeaponSkillId skill, int level)
{
    const char* unlock = WeaponSkillUnlockName(skill, level);
    if (unlock)
    {
        std::swprintf(g_game.message, std::size(g_game.message), L"%hs level %d: %hs unlocked.", WeaponSkillName(skill), level, unlock);
    }
    else
    {
        std::swprintf(g_game.message, std::size(g_game.message), L"%hs reached level %d.", WeaponSkillName(skill), level);
    }
    g_game.messageTimer = 4.0f;
}

bool LearnWeaponSkill(WeaponSkillId skill)
{
    WeaponSkillProgress& progress = PlayerWeaponSkill(skill);
    if (progress.level > 0) return false;
    progress.level = 1;
    progress.experience = 0.0f;
    progress.successfulActions = 0;
    ShowWeaponSkillProgressMessage(skill, 1);
    return true;
}

void GainWeaponSkillExperience(WeaponSkillId skill, float amount)
{
    WeaponSkillProgress& progress = PlayerWeaponSkill(skill);
    if (progress.level <= 0 || progress.level >= kWeaponSkillMaxLevel || amount <= 0.0f) return;
    progress.experience += amount;
    while (progress.level < kWeaponSkillMaxLevel)
    {
        const float needed = WeaponSkillExperienceForNextLevel(progress.level);
        if (progress.experience < needed) break;
        progress.experience -= needed;
        ++progress.level;
        ShowWeaponSkillProgressMessage(skill, progress.level);
    }
}

bool IsWeaponTechniqueBook(const ItemDef& item)
{
    return item.kind == ItemKind::Book &&
        (item.skill == SkillKind::StrongBody || item.skill == SkillKind::WeightyStrike || item.skill == SkillKind::DeadEye);
}

WeaponSkillId WeaponSkillFromBook(const ItemDef& item)
{
    if (std::strstr(item.name, "DOCKSIDE BRAWLING")) return WeaponSkillId::Unarmed;
    if (std::strstr(item.name, "SHORT BLADE")) return WeaponSkillId::LightBlade;
    if (std::strstr(item.name, "BOARDING PIKE")) return WeaponSkillId::Long;
    if (std::strstr(item.name, "DECK AXE")) return WeaponSkillId::Axe;
    if (std::strstr(item.name, "CUTLASS")) return WeaponSkillId::Cutlass;
    if (std::strstr(item.name, "PISTOL")) return WeaponSkillId::Handgun;
    if (std::strstr(item.name, "POWDER ARROW")) return WeaponSkillId::Bow;
    if (item.skill == SkillKind::StrongBody) return WeaponSkillId::Cutlass;
    if (item.skill == SkillKind::WeightyStrike) return WeaponSkillId::Axe;
    return WeaponSkillId::Handgun;
}

const char* PlayerWeaponActionName(PlayerWeaponAction action)
{
    switch (action)
    {
    case PlayerWeaponAction::ExecutionStrike: return "EXECUTION";
    case PlayerWeaponAction::CutlassCounterSlash: return "COUNTER SLASH";
    case PlayerWeaponAction::CutlassTurningGuard: return "TURNING GUARD";
    case PlayerWeaponAction::CutlassSpinFinisher: return "SPIN FINISHER";
    case PlayerWeaponAction::CutlassCharge: return "WAVE CHARGE";
    case PlayerWeaponAction::CutlassWaveFinisher: return "WAVE FINISHER";
    case PlayerWeaponAction::AxeHeavyChop: return "HEAVY CHOP";
    case PlayerWeaponAction::AxeHeavyFollowup: return "HEAVY FOLLOWUP";
    case PlayerWeaponAction::AxeExecutionChop: return "EXECUTION CHOP";
    case PlayerWeaponAction::AxeUppercut: return "AXE UPPERCUT";
    case PlayerWeaponAction::AxeWhirlwind: return "WHIRLWIND";
    case PlayerWeaponAction::LightSpecialThrust: return "DOWNWARD THRUST";
    case PlayerWeaponAction::LightTurningCut: return "TURNING CUT";
    case PlayerWeaponAction::LightSideCut: return "SIDE CUT";
    case PlayerWeaponAction::LightPassThrough: return "PASS THROUGH";
    case PlayerWeaponAction::LightDodgeFlurry: return "DODGE FLURRY";
    case PlayerWeaponAction::UnarmedPush: return "SHOVE";
    case PlayerWeaponAction::UnarmedKnee: return "KNEE STRIKE";
    case PlayerWeaponAction::UnarmedElbow: return "ELBOW STRIKE";
    case PlayerWeaponAction::UnarmedThrow: return "DECK THROW";
    case PlayerWeaponAction::UnarmedFinisher: return "BRAWLER FINISHER";
    case PlayerWeaponAction::LongBraceThrust: return "BRACE THRUST";
    case PlayerWeaponAction::LongSweep: return "LONG SWEEP";
    case PlayerWeaponAction::LongRetreatThrust: return "RETREAT THRUST";
    case PlayerWeaponAction::LongPiercingRush: return "PIERCING RUSH";
    default: return "NORMAL";
    }
}

const WeaponActionStep& MeleeActionStep(const ItemDef& item, bool armed, int comboIndex);

bool PlayerWeaponActionDealsDamage(PlayerWeaponAction action)
{
    return action != PlayerWeaponAction::CutlassCharge;
}

const WeaponActionStep& PlayerWeaponActionStep(PlayerWeaponAction action, const ItemDef& item, bool armed, int comboIndex)
{
    static const WeaponActionStep execution{2.72f, 1.18f, 0.0f, 0.22f, 1.46f, 1.82f, 2.05f, 0.20f, 0.58f, WeaponHitShape::Arc};
    static const WeaponActionStep cutlassCounter{2.30f, 1.48f, 0.07f, 0.12f, 0.58f, 1.12f, 1.35f, 0.08f, 0.18f, WeaponHitShape::Arc};
    static const WeaponActionStep cutlassTurning{2.42f, 1.86f, 0.11f, 0.14f, 0.70f, 1.18f, 1.42f, 0.09f, 0.30f, WeaponHitShape::Arc};
    static const WeaponActionStep cutlassSpin{2.58f, 5.75f, 0.18f, 0.22f, 0.88f, 1.24f, 1.85f, 0.14f, 0.05f, WeaponHitShape::Arc};
    static const WeaponActionStep cutlassCharge{0.10f, 0.10f, 60.0f, 0.01f, 0.01f, 0.0f, 0.0f, 0.0f, 0.0f, WeaponHitShape::Arc};
    static const WeaponActionStep cutlassWave{5.20f, 0.52f, 0.24f, 0.18f, 1.02f, 1.42f, 1.62f, 0.22f, 0.10f, WeaponHitShape::Thrust};
    static const WeaponActionStep axeHeavy{2.46f, 2.18f, 0.30f, 0.18f, 1.10f, 1.46f, 1.85f, 0.16f, 0.02f, WeaponHitShape::Arc};
    static const WeaponActionStep axeFollow{2.62f, 2.45f, 0.17f, 0.18f, 0.92f, 1.30f, 1.72f, 0.13f, 0.34f, WeaponHitShape::Arc};
    static const WeaponActionStep axeExecution{2.55f, 1.34f, 0.28f, 0.16f, 1.16f, 1.58f, 2.10f, 0.18f, 0.04f, WeaponHitShape::Arc};
    static const WeaponActionStep axeUppercut{2.38f, 1.62f, 0.20f, 0.17f, 1.02f, 1.38f, 1.92f, 0.15f, 0.18f, WeaponHitShape::Arc};
    static const WeaponActionStep axeWhirlwind{2.72f, 5.90f, 0.24f, 0.24f, 1.22f, 1.52f, 2.28f, 0.24f, 0.02f, WeaponHitShape::Arc};
    // The light blade's former third normal beat is now its RMB action. Keep
    // the same reach, timing and lunge so promoting it out of the combo does
    // not change when the downward point actually makes contact.
    static const WeaponActionStep lightSpecial{1.88f, 0.54f, 0.07f, 0.10f, 0.64f, 0.98f, 0.88f, 0.06f, 0.08f, WeaponHitShape::Thrust};
    static const WeaponActionStep lightTurning{2.08f, 1.68f, 0.06f, 0.10f, 0.54f, 0.86f, 0.84f, 0.06f, 0.18f, WeaponHitShape::Arc};
    static const WeaponActionStep lightSide{2.20f, 1.52f, 0.07f, 0.10f, 0.58f, 0.90f, 0.90f, 0.07f, 0.30f, WeaponHitShape::Arc};
    static const WeaponActionStep lightPass{2.42f, 0.62f, 0.10f, 0.12f, 0.66f, 0.98f, 1.06f, 0.09f, 0.82f, WeaponHitShape::Thrust};
    static const WeaponActionStep lightFlurry{2.34f, 2.88f, 0.14f, 0.20f, 0.76f, 1.12f, 1.28f, 0.13f, 0.56f, WeaponHitShape::Arc};
    static const WeaponActionStep unarmedPush{1.42f, 1.18f, 0.09f, 0.12f, 0.54f, 0.62f, 2.55f, 0.06f, 0.18f, WeaponHitShape::Arc};
    static const WeaponActionStep unarmedKnee{1.34f, 0.92f, 0.07f, 0.10f, 0.48f, 1.42f, 1.10f, 0.07f, 0.24f, WeaponHitShape::Thrust};
    static const WeaponActionStep unarmedElbow{1.38f, 1.12f, 0.06f, 0.10f, 0.50f, 1.34f, 1.28f, 0.07f, 0.20f, WeaponHitShape::Arc};
    static const WeaponActionStep unarmedThrow{1.28f, 0.86f, 0.14f, 0.14f, 0.76f, 1.18f, 3.20f, 0.12f, 0.08f, WeaponHitShape::Arc};
    static const WeaponActionStep unarmedFinisher{1.56f, 2.20f, 0.12f, 0.22f, 0.88f, 2.24f, 1.58f, 0.16f, 0.34f, WeaponHitShape::Arc};
    static const WeaponActionStep longBraceThrust{3.34f, 0.58f, 0.12f, 0.14f, 0.84f, 1.18f, 1.10f, 0.09f, 0.62f, WeaponHitShape::Thrust};
    static const WeaponActionStep longSweep{3.02f, 3.62f, 0.15f, 0.18f, 1.02f, 1.26f, 1.38f, 0.12f, 0.18f, WeaponHitShape::Arc};
    static const WeaponActionStep longRetreatThrust{3.18f, 0.72f, 0.13f, 0.15f, 0.90f, 1.20f, 1.20f, 0.10f, -0.46f, WeaponHitShape::Thrust};
    static const WeaponActionStep longPiercingRush{4.10f, 0.46f, 0.22f, 0.18f, 1.12f, 1.48f, 1.62f, 0.18f, 1.38f, WeaponHitShape::Thrust};
    switch (action)
    {
    case PlayerWeaponAction::ExecutionStrike: return execution;
    case PlayerWeaponAction::CutlassCounterSlash: return cutlassCounter;
    case PlayerWeaponAction::CutlassTurningGuard: return cutlassTurning;
    case PlayerWeaponAction::CutlassSpinFinisher: return cutlassSpin;
    case PlayerWeaponAction::CutlassCharge: return cutlassCharge;
    case PlayerWeaponAction::CutlassWaveFinisher: return cutlassWave;
    case PlayerWeaponAction::AxeHeavyChop: return axeHeavy;
    case PlayerWeaponAction::AxeHeavyFollowup: return axeFollow;
    case PlayerWeaponAction::AxeExecutionChop: return axeExecution;
    case PlayerWeaponAction::AxeUppercut: return axeUppercut;
    case PlayerWeaponAction::AxeWhirlwind: return axeWhirlwind;
    case PlayerWeaponAction::LightSpecialThrust: return lightSpecial;
    case PlayerWeaponAction::LightTurningCut: return lightTurning;
    case PlayerWeaponAction::LightSideCut: return lightSide;
    case PlayerWeaponAction::LightPassThrough: return lightPass;
    case PlayerWeaponAction::LightDodgeFlurry: return lightFlurry;
    case PlayerWeaponAction::UnarmedPush: return unarmedPush;
    case PlayerWeaponAction::UnarmedKnee: return unarmedKnee;
    case PlayerWeaponAction::UnarmedElbow: return unarmedElbow;
    case PlayerWeaponAction::UnarmedThrow: return unarmedThrow;
    case PlayerWeaponAction::UnarmedFinisher: return unarmedFinisher;
    case PlayerWeaponAction::LongBraceThrust: return longBraceThrust;
    case PlayerWeaponAction::LongSweep: return longSweep;
    case PlayerWeaponAction::LongRetreatThrust: return longRetreatThrust;
    case PlayerWeaponAction::LongPiercingRush: return longPiercingRush;
    case PlayerWeaponAction::Normal:
    default: return MeleeActionStep(item, armed, comboIndex);
    }
}

const WeaponActionProfile& WeaponProfile(WeaponFamily family)
{
    static const WeaponActionProfile unarmed{
        WeaponFamily::Unarmed,
        "UNARMED",
        3,
        {{
            {1.28f, 1.35f, 0.09f, 0.07f, 0.45f, 0.72f, 0.65f, 0.03f, 0.12f, WeaponHitShape::Arc},
            {1.32f, 1.40f, 0.10f, 0.07f, 0.46f, 0.78f, 0.70f, 0.03f, 0.14f, WeaponHitShape::Arc},
            {1.38f, 1.45f, 0.14f, 0.09f, 0.52f, 0.95f, 0.95f, 0.05f, 0.18f, WeaponHitShape::Arc},
        }}};
    static const WeaponActionProfile lightBlade{
        WeaponFamily::LightBlade,
        "LIGHT BLADE",
        2,
        {{
            {1.70f, 1.30f, 0.05f, 0.08f, 0.54f, 0.82f, 0.70f, 0.04f, 0.04f, WeaponHitShape::Arc},
            {1.72f, 1.38f, 0.05f, 0.08f, 0.56f, 0.86f, 0.72f, 0.04f, 0.04f, WeaponHitShape::Arc},
            {},
        }}};
    static const WeaponActionProfile cutlass{
        WeaponFamily::Cutlass,
        "CUTLASS",
        3,
        {{
            {2.20f, 1.62f, 0.11f, 0.11f, 0.72f, 1.00f, 0.95f, 0.05f, 0.03f, WeaponHitShape::Arc},
            {2.25f, 1.72f, 0.10f, 0.12f, 0.76f, 1.06f, 1.00f, 0.06f, 0.04f, WeaponHitShape::Arc},
            {2.38f, 1.88f, 0.16f, 0.14f, 0.92f, 1.24f, 1.28f, 0.09f, 0.08f, WeaponHitShape::Arc},
        }}};
    static const WeaponActionProfile heavy{
        WeaponFamily::Heavy,
        "HEAVY",
        2,
        {{
            {2.18f, 2.05f, 0.16f, 0.16f, 1.12f, 1.18f, 1.38f, 0.10f, 0.03f, WeaponHitShape::Arc},
            {2.42f, 2.22f, 0.22f, 0.18f, 1.35f, 1.42f, 1.70f, 0.14f, 0.08f, WeaponHitShape::Arc},
            {},
        }}};
    static const WeaponActionProfile longWeapon{
        WeaponFamily::Long,
        "LONG",
        2,
        {{
            {2.82f, 0.82f, 0.12f, 0.12f, 0.98f, 0.96f, 1.08f, 0.07f, 0.08f, WeaponHitShape::Thrust},
            {3.05f, 0.72f, 0.15f, 0.14f, 1.12f, 1.12f, 1.20f, 0.09f, 0.13f, WeaponHitShape::Thrust},
            {},
        }}};

    switch (family)
    {
    case WeaponFamily::LightBlade: return lightBlade;
    case WeaponFamily::Cutlass: return cutlass;
    case WeaponFamily::Heavy: return heavy;
    case WeaponFamily::Long: return longWeapon;
    case WeaponFamily::Unarmed:
    default: return unarmed;
    }
}

const WeaponActionProfile& MeleeActionProfile(const ItemDef& item, bool armed)
{
    return WeaponProfile(MeleeWeaponFamily(item, armed));
}

const WeaponActionStep& MeleeActionStep(const ItemDef& item, bool armed, int comboIndex = 0)
{
    const WeaponActionProfile& profile = MeleeActionProfile(item, armed);
    const int index = std::clamp(comboIndex, 0, std::max(1, profile.comboCount) - 1);
    return profile.normal[static_cast<size_t>(index)];
}

template<class OriginalState>
float PlayerAttackSpeedMultiplierOriginalCpu(const OriginalState& state)
{
    return state.playerRagePotionTimer > 0.0f ? 2.0f : 1.0f;
}

float PlayerAttackSpeedMultiplier()
{
    return PlayerAttackSpeedMultiplierOriginalCpu(g_game);
}

int EnchantedPlayerWeaponDamage(int baseDamage)
{
    float multiplier = 1.0f;
    if (PlayerFireEnchantActive()) multiplier += 0.25f;
    if (g_game.playerLightningEnchantTimer > 0.0f) multiplier += 0.25f;
    return std::max(1, static_cast<int>(std::round(static_cast<float>(baseDamage) * multiplier)));
}

float MeleeRecoverySeconds(const ItemDef& item, bool armed, const WeaponActionStep& step)
{
    const float speed = armed ? item.speed : 1.25f;
    const float speedFactor = std::max(0.35f, speed + static_cast<float>(g_game.playerStats.agility) * 0.025f);
    return std::max(0.14f, step.recoverySeconds / speedFactor / PlayerAttackSpeedMultiplier());
}

template<class OriginalState>
float PlayerMeleeStartupRateOriginalCpu(const OriginalState& state)
{
    return std::min(1.22f, 1.0f + static_cast<float>(state.playerStats.agility) * 0.012f);
}

float PlayerMeleeStartupRate()
{
    return PlayerMeleeStartupRateOriginalCpu(g_game);
}

template<class OriginalState>
float PlayerMeleeStartupSecondsOriginalCpu(const OriginalState& state, const WeaponActionStep& step)
{
    return step.startupSeconds / PlayerMeleeStartupRateOriginalCpu(state) / PlayerAttackSpeedMultiplierOriginalCpu(state);
}

float PlayerMeleeStartupSeconds(const WeaponActionStep& step)
{
    return PlayerMeleeStartupSecondsOriginalCpu(g_game, step);
}

template<class OriginalState>
float PlayerMeleeActiveSecondsOriginalCpu(const OriginalState& state, const WeaponActionStep& step)
{
    return step.hitSeconds /
        std::min(1.12f, 1.0f + static_cast<float>(state.playerStats.agility) * 0.006f) /
        PlayerAttackSpeedMultiplierOriginalCpu(state);
}

float PlayerMeleeActiveSeconds(const WeaponActionStep& step)
{
    return PlayerMeleeActiveSecondsOriginalCpu(g_game, step);
}

float MeleeActionDurationSeconds(const ItemDef& item, bool armed, const WeaponActionStep& step)
{
    return PlayerMeleeStartupSeconds(step) + PlayerMeleeActiveSeconds(step) + MeleeRecoverySeconds(item, armed, step);
}

float PlayerMeleeCancelThresholdSeconds(bool dodgeCancel)
{
    if (!g_game.playerMeleeActive)
    {
        return 0.0f;
    }
    // Finishers and counters are explicit commitments. Letting either action
    // cancel would erase the risk that justifies their stronger payoff.
    if (g_game.playerExecutionActive || g_game.playerParryCounterActive)
    {
        return std::numeric_limits<float>::max();
    }
    // Charging is non-damaging and intentionally remains interruptible after
    // its first clear visual beat.
    if (g_game.playerWeaponAction == PlayerWeaponAction::CutlassCharge)
    {
        return 0.10f;
    }

    const bool armed = g_game.playerMeleeArmed && IsValidItemIndex(g_game.playerMeleeItemIndex) &&
        Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
    const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
    const WeaponActionStep& step = PlayerWeaponActionStep(
        g_game.playerWeaponAction,
        melee,
        armed,
        g_game.playerMeleeComboIndex);
    const float activeEnd = PlayerMeleeStartupSeconds(step) + PlayerMeleeActiveSeconds(step);
    const float recovery = MeleeRecoverySeconds(melee, armed, step);
    const WeaponFamily family = MeleeWeaponFamily(melee, armed);

    float recoveryFraction = 0.0f;
    if (dodgeCancel)
    {
        switch (family)
        {
        case WeaponFamily::LightBlade: recoveryFraction = 0.00f; break;
        case WeaponFamily::Unarmed: recoveryFraction = 0.04f; break;
        case WeaponFamily::Cutlass: recoveryFraction = 0.12f; break;
        case WeaponFamily::Long: recoveryFraction = 0.26f; break;
        case WeaponFamily::Heavy: recoveryFraction = 0.42f; break;
        }
    }
    else
    {
        switch (family)
        {
        case WeaponFamily::Cutlass: recoveryFraction = 0.12f; break;
        case WeaponFamily::LightBlade: recoveryFraction = 0.18f; break;
        case WeaponFamily::Unarmed: recoveryFraction = 0.24f; break;
        case WeaponFamily::Long: recoveryFraction = 0.30f; break;
        case WeaponFamily::Heavy: recoveryFraction = 0.48f; break;
        }
    }
    return activeEnd + recovery * recoveryFraction;
}

bool CanPlayerMeleeCancelToDodge()
{
    return !g_game.playerMeleeActive ||
        g_game.playerMeleeTimer >= PlayerMeleeCancelThresholdSeconds(true);
}

bool CanPlayerMeleeCancelToGuard()
{
    return !g_game.playerMeleeActive ||
        g_game.playerMeleeTimer >= PlayerMeleeCancelThresholdSeconds(false);
}

bool HasPlayerMelee();

float PlayerMeleeMovementScale()
{
    if (!g_game.playerMeleeActive)
    {
        return 1.0f;
    }
    if (g_game.playerExecutionActive)
    {
        return 0.0f;
    }
    const bool armed = g_game.playerMeleeArmed && IsValidItemIndex(g_game.playerMeleeItemIndex) && Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
    const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
    const WeaponActionStep& step = PlayerWeaponActionStep(g_game.playerWeaponAction, melee, armed, g_game.playerMeleeComboIndex);
    // Mixamo melee clips are authored as complete full-body actions. Player
    // locomotion must not slide underneath them. Forward commitment remains
    // simulation-owned through step.lungeDistance; input returns only during
    // recovery so collision and authored motion stay synchronized.
    constexpr float committedScale = 0.0f;
    const float timer = g_game.playerMeleeTimer;
    const float startupSeconds = PlayerMeleeStartupSeconds(step);
    const float activeSeconds = PlayerMeleeActiveSeconds(step);
    if (timer < startupSeconds)
    {
        const float startupT = Clamp01(timer / std::max(startupSeconds, 0.001f));
        // Commit early enough that tapping attack while running cannot carry a
        // full walking stride through the wind-up.
        const float commitT = Clamp01(startupT / 0.62f);
        const float smoothStartup = commitT * commitT * (3.0f - 2.0f * commitT);
        return 1.0f + (committedScale - 1.0f) * smoothStartup;
    }
    const float activeEnd = startupSeconds + activeSeconds;
    if (timer <= activeEnd)
    {
        return committedScale;
    }
    const float recoveryT = Clamp01((timer - activeEnd) / std::max(g_game.playerMeleeDuration - activeEnd, 0.001f));
    const float smoothRecovery = recoveryT * recoveryT * (3.0f - 2.0f * recoveryT);
    return committedScale + (1.0f - committedScale) * smoothRecovery;
}

bool PlayerUsesCutlassGuard()
{
    if (!HasPlayerMelee()) return false;
    return WeaponSkillForMelee(Item(g_game.playerEquipment.melee), true) == WeaponSkillId::Cutlass;
}

template<class OriginalState>
float MeleeHitMomentSecondsOriginalCpu(const OriginalState& state, const WeaponActionStep& step)
{
    return PlayerMeleeStartupSecondsOriginalCpu(state, step) + PlayerMeleeActiveSecondsOriginalCpu(state, step) * 0.50f;
}

float MeleeHitMomentSeconds(const WeaponActionStep& step)
{
    return MeleeHitMomentSecondsOriginalCpu(g_game, step);
}

float MeleeComboQueueStartSeconds(const WeaponActionStep& step)
{
    return std::max(0.02f, PlayerMeleeStartupSeconds(step) * 0.45f);
}

float MeleeComboQueueEndSeconds(const ItemDef& item, bool armed, const WeaponActionStep& step)
{
    return PlayerMeleeStartupSeconds(step) + PlayerMeleeActiveSeconds(step) + MeleeRecoverySeconds(item, armed, step) * 0.96f;
}

float MeleeComboGraceSeconds(const ItemDef& item, bool armed, const WeaponActionStep& step)
{
    (void)item;
    (void)armed;
    return std::max(0.16f, std::min(0.30f, step.recoverySeconds * 0.32f));
}

int CurrentShopTier()
{
    return std::clamp(g_game.activeShopTier, 1, 4);
}

#include "gameplay/inventory/pirate_player_held_selection_original_cpu.h"

bool HasPlayerMelee()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return HasPlayerMeleeOriginalCpu(sources);
}

bool HasPlayerRanged()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return HasPlayerRangedOriginalCpu(sources);
}

bool HasPlayerGrapple()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return HasPlayerGrappleOriginalCpu(sources);
}

bool IsValidInventorySlotIndex(int slotIndex)
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return IsValidInventorySlotIndexOriginalCpu(sources, slotIndex);
}

bool IsValidHeldItemSlotIndex(int slotIndex)
{
    return slotIndex >= 0 && slotIndex < PlayerHeldItemSlotCount();
}

HeldItemSlot& CurrentHeldItemSlot()
{
    return g_game.heldItemSlots[static_cast<size_t>(std::clamp(g_game.heldItemSlot, 0, PlayerHeldItemSlotCount() - 1))];
}

const HeldItemSlot& CurrentHeldItemSlotConst()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return CurrentHeldItemSlotConstOriginalCpu(sources);
}

bool HeldItemSlotHasValidItem(const HeldItemSlot& slot)
{
    if (slot.kind == HeldItemSlotKind::InventoryItem)
    {
        return IsValidInventorySlotIndex(slot.index) && IsValidItemIndex(g_game.inventory[static_cast<size_t>(slot.index)]);
    }
    if (slot.kind == HeldItemSlotKind::EquippedItem)
    {
        return IsValidItemIndex(slot.index);
    }
    return false;
}

int HeldItemIndex(const HeldItemSlot& slot)
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return HeldItemIndexOriginalCpu(sources, slot);
}

uint32_t HeldItemAffixes(const HeldItemSlot& slot)
{
    return PirateHeldSelection::ReadAffixes(slot, g_game.inventoryAffixes.data(), g_game.inventory.size());
}

uint32_t ActivePlayerWeaponAffixes()
{
    const HeldItemSlot& slot = CurrentHeldItemSlotConst();
    const int itemIndex = HeldItemIndex(slot);
    if (!IsValidItemIndex(itemIndex) ||
        (Item(itemIndex).kind != ItemKind::Melee && Item(itemIndex).kind != ItemKind::Ranged))
    {
        return 0u;
    }
    return HeldItemAffixes(slot);
}

bool PlayerWeaponHasAffix(WeaponAffix affix)
{
    return (ActivePlayerWeaponAffixes() & WeaponAffixMask(affix)) != 0u;
}

bool PlayerFireEnchantActive()
{
    return PlayerWeaponHasAffix(WeaponAffix::Fire) || g_game.playerFireEnchantTimer > 0.0f;
}

bool AddAffixToActivePlayerMeleeWeapon(WeaponAffix affix)
{
    HeldItemSlot& slot = CurrentHeldItemSlot();
    const int itemIndex = HeldItemIndex(slot);
    if (!IsValidItemIndex(itemIndex) || Item(itemIndex).kind != ItemKind::Melee)
    {
        return false;
    }
    const uint32_t mask = WeaponAffixMask(affix);
    if ((HeldItemAffixes(slot) & mask) != 0u)
    {
        return false;
    }
    if (!PirateHeldSelection::TryAddAffix(slot, g_game.inventoryAffixes.data(), g_game.inventory.size(), mask))
    {
        return false;
    }
    SyncPlayerEquipmentFromHeldItem();
    return true;
}

ItemKind HeldInventoryItemKind(const HeldItemSlot& slot)
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return HeldInventoryItemKindOriginalCpu(sources, slot);
}

const char* HeldSlotLabel(const HeldItemSlot& slot)
{
    if (slot.kind == HeldItemSlotKind::InventoryItem)
    {
        const int itemIndex = HeldItemIndex(slot);
        return itemIndex >= 0 ? Item(itemIndex).name : "EMPTY";
    }
    if (slot.kind == HeldItemSlotKind::EquippedItem)
    {
        return IsValidItemIndex(slot.index) ? Item(slot.index).name : "EMPTY";
    }
    return "EMPTY";
}

void SanitizeHeldItemSlot(HeldItemSlot& slot)
{
    PirateHeldSelection::SanitizeSlot(slot, {
        g_game.inventory.data(),
        g_game.inventoryContainer.data(),
        g_game.inventory.size(),
        kItems.size(),
        kInventoryContainerShipChest});
}

void SanitizeHeldItemSlots()
{
    g_game.heldItemSlot = std::clamp(g_game.heldItemSlot, 0, PlayerHeldItemSlotCount() - 1);
    for (HeldItemSlot& slot : g_game.heldItemSlots)
    {
        SanitizeHeldItemSlot(slot);
    }
}

void SyncPlayerEquipmentFromHeldItem()
{
    SanitizeHeldItemSlots();
    const HeldItemSlot& slot = CurrentHeldItemSlotConst();
    const int itemIndex = HeldItemIndex(slot);
    PirateHeldEquipmentSync::ItemView itemView;
    itemView.index = itemIndex;
    if (itemIndex >= 0)
    {
        const ItemDef& item = Item(itemIndex);
        itemView.kind = item.kind;
        itemView.name = item.name;
    }
    const auto decision = PirateHeldEquipmentSync::Evaluate(itemView, kItems.size());
    PirateHeldEquipmentSync::Apply(decision,
        {g_game.playerBowCharging, g_game.playerBowCharge, g_game.playerBowExplosiveCharging,
            g_game.playerBowReleaseTimer, g_game.playerBowReleaseStrength},
        {g_game.playerRangedAiming, g_game.heldWeapon, g_game.heldWeaponTimer,
            g_game.playerEquipment.melee, g_game.playerEquipment.meleeAffixes,
            g_game.playerEquipment.ranged, g_game.playerEquipment.rangedAffixes,
            g_game.playerRangedItemIndex, g_game.playerReload, g_game.playerRangedAnim},
        slot, g_game.inventoryAffixes.data(), g_game.inventory.size());
}

bool AssignInventorySlotToHeldSlot(int heldSlotIndex, int inventorySlotIndex, bool makeActive = true)
{
    if (!IsValidHeldItemSlotIndex(heldSlotIndex) || !IsValidInventorySlotIndex(inventorySlotIndex))
    {
        return false;
    }
    const int itemIndex = g_game.inventory[static_cast<size_t>(inventorySlotIndex)];
    if (!IsValidItemIndex(itemIndex))
    {
        return false;
    }
    if (Item(itemIndex).kind == ItemKind::Grapple ||
        Item(itemIndex).kind == ItemKind::QuestItem)
    {
        // Grapples have a dedicated equipment slot; quest proof stays in the
        // carried grid until its contract consumes it.
        return false;
    }

    const auto placePrevious = [](int recordIndex, int container, int gridX, int gridY)
    {
        bool oldItemPlaced = InventoryPlacementFitsInContainer(recordIndex, container, gridX, gridY);
        if (!oldItemPlaced)
        {
            oldItemPlaced = TryPlaceInventorySlotFirstFit(recordIndex);
        }
        return oldItemPlaced;
    };
    HeldItemSlot& handSlot = g_game.heldItemSlots[static_cast<size_t>(heldSlotIndex)];
    if (!PirateHeldAssignment::TryAssign(handSlot,
        {g_game.inventory[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryCharges[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryAffixes[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryGridX[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryGridY[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryGridRotated[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryContainer[static_cast<size_t>(inventorySlotIndex)],
            g_game.inventoryChestId[static_cast<size_t>(inventorySlotIndex)]},
        inventorySlotIndex, itemIndex, kItems.size(), placePrevious))
    {
        return false;
    }
    if (makeActive)
    {
        g_game.heldItemSlot = heldSlotIndex;
    }
    SyncPlayerEquipmentFromHeldItem();
    return true;
}


// CMU 033_01 source 4.00..5.30 at 1.3x; over-shoulder release at source 4.70.
constexpr float kPlayerThrowPlaybackRate = 1.30f;
constexpr float kPlayerThrowDuration = 1.30f / kPlayerThrowPlaybackRate;
constexpr float kPlayerThrowReleaseTime = 0.70f / kPlayerThrowPlaybackRate;

void ClearPlayerThrowAction()
{
    g_game.playerThrowActive = false;
    g_game.playerThrowReleased = false;
    g_game.playerThrowItem = -1;
    g_game.playerThrowSlot = -1;
    g_game.playerThrowTimer = 0.0f;
}

void ClearPlayerItemUseAction()
{
    g_game.playerItemUseActive = false;
    g_game.playerItemUseInventorySlot = -1;
    g_game.playerItemUseHeldSlot = -1;
    g_game.playerItemUseItemIndex = -1;
    g_game.playerItemUseTimer = 0.0f;
    g_game.playerItemUseDuration = 0.0f;
    g_game.playerItemUseStartHealth = 0;
}

void SelectHeldItemSlot(int slotIndex)
{
    if (!IsValidHeldItemSlotIndex(slotIndex))
    {
        return;
    }
    if (slotIndex != g_game.heldItemSlot) ClearPlayerThrowAction();
    if (slotIndex != g_game.heldItemSlot && g_game.playerItemUseActive)
    {
        // Changing the active hand is the explicit cancel path for a use that
        // has not reached its completion frame. The source item stays intact.
        ClearPlayerItemUseAction();
    }
    g_game.heldItemSlot = slotIndex;
    SyncPlayerEquipmentFromHeldItem();
}

void CycleHeldItemSlot(int delta)
{
    const int slotCount = PlayerHeldItemSlotCount();
    const int current = std::clamp(g_game.heldItemSlot, 0, slotCount - 1);
    int next = (current + delta) % slotCount;
    if (next < 0)
    {
        next += slotCount;
    }
    SelectHeldItemSlot(next);
}

int FindInventorySlotForItemKind(ItemKind kind)
{
    for (int i = 0; i < static_cast<int>(g_game.inventory.size()); ++i)
    {
        const int itemIndex = g_game.inventory[static_cast<size_t>(i)];
        if (IsValidItemIndex(itemIndex) && Item(itemIndex).kind == kind)
        {
            return i;
        }
    }
    return -1;
}

int FindInventorySlotForExactItem(int wantedItem)
{
    for (int i = 0; i < static_cast<int>(g_game.inventory.size()); ++i)
    {
        if (g_game.inventory[static_cast<size_t>(i)] == wantedItem)
        {
            return i;
        }
    }
    return -1;
}

void InitializeDefaultHeldItemSlots()
{
    g_game.heldItemSlots.fill({});
    g_game.heldItemSlot = 0;

    int nextSlot = 0;
    const auto addEquippedItem = [&](int itemIndex, uint32_t affixes)
    {
        if (itemIndex >= 0 && itemIndex < static_cast<int>(kItems.size()) &&
            nextSlot < PlayerHeldItemSlotCount())
        {
            g_game.heldItemSlots[static_cast<size_t>(nextSlot++)] = {
                HeldItemSlotKind::EquippedItem,
                itemIndex,
                0,
                affixes};
        }
    };
    addEquippedItem(g_game.playerEquipment.melee, g_game.playerEquipment.meleeAffixes);
    addEquippedItem(g_game.playerEquipment.ranged, g_game.playerEquipment.rangedAffixes);

    SyncPlayerEquipmentFromHeldItem();
}

const ItemDef& PlayerGrappleItem()
{
    return HasPlayerGrapple() ? Item(g_game.playerEquipment.grapple) : kItems[43];
}

const char* GrappleStyleName(GrappleStyle style)
{
    switch (style)
    {
    case GrappleStyle::Loader: return "LOADER";
    case GrappleStyle::SpiderSwing: return "SPIDER";
    case GrappleStyle::Pathfinder: return "PATH";
    case GrappleStyle::Titanfall: return "PILOT";
    case GrappleStyle::None:
    default: return "NONE";
    }
}

bool PlayerInventoryHasItem(int itemIndex)
{
    for (int slot : g_game.inventory)
    {
        if (slot == itemIndex)
        {
            return true;
        }
    }
    return false;
}

bool PlayerHasLantern()
{
    return HeldItemIndex(CurrentHeldItemSlotConst()) == kLanternItemIndex;
}

bool IsValidItemIndex(int itemIndex)
{
    return itemIndex >= 0 && itemIndex < static_cast<int>(kItems.size());
}

const RenderMesh& ItemDisplayMesh(int itemIndex)
{
    if (IsValidItemIndex(itemIndex))
    {
        const RenderMesh& mesh = g_itemDisplayMeshes[static_cast<size_t>(itemIndex)];
        if (mesh.indexCount > 0)
        {
            return mesh;
        }

        const ItemDef& item = Item(itemIndex);
        if (itemIndex == kLanternItemIndex)
        {
            return g_lanternMesh;
        }
        if (item.kind == ItemKind::Melee)
        {
            return g_meleeDisplayMesh;
        }
        if (item.kind == ItemKind::Ranged)
        {
            return g_rangedDisplayMesh;
        }
        if (item.kind == ItemKind::Grapple)
        {
            return g_itemIconMeshes[static_cast<size_t>(itemIndex)];
        }
    }
    return g_itemPickupMesh;
}

const RenderMesh& ItemUseDisplayMesh(int itemIndex)
{
    if (IsValidItemIndex(itemIndex))
    {
        const RenderMesh& icon = g_itemIconMeshes[static_cast<size_t>(itemIndex)];
        if (icon.indexCount > 0)
        {
            return icon;
        }
    }
    return ItemDisplayMesh(itemIndex);
}

const RenderMesh& MeleeDisplayMeshForItem(int itemIndex)
{
    return IsValidItemIndex(itemIndex) && Item(itemIndex).kind == ItemKind::Melee
        ? ItemDisplayMesh(itemIndex)
        : g_meleeDisplayMesh;
}

const RenderMesh& RangedDisplayMeshForItem(int itemIndex)
{
    return IsValidItemIndex(itemIndex) && Item(itemIndex).kind == ItemKind::Ranged
        ? ItemDisplayMesh(itemIndex)
        : g_rangedDisplayMesh;
}

bool IsWorldSurfaceFloating();

bool PlayerWaterBlocksWeapons()
{
    return g_game.mode == PlayerMode::Swimming && !IsWorldSurfaceFloating();
}

bool IsPlayerHoldingMeleeWeapon()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return IsPlayerHoldingMeleeWeaponOriginalCpu(sources);
}

bool IsPlayerHoldingRangedWeapon()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return IsPlayerHoldingRangedWeaponOriginalCpu(sources);
}

bool IsPlayerHoldingGrapple()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return IsPlayerHoldingGrappleOriginalCpu(sources);
}

int ActiveCrewCount();
int PlayerMaxHealth();
int CrewMaxHealth(const CrewMember& member);
int SkillIndex(SkillKind skill)
{
    return std::clamp(static_cast<int>(skill), 0, static_cast<int>(SkillKind::Count) - 1);
}

const char* SkillName(SkillKind skill)
{
    switch (skill)
    {
    case SkillKind::WeightyStrike: return "WEIGHTY STRIKE";
    case SkillKind::StrongBody: return "STRONG BODY";
    case SkillKind::Cartography: return "CARTOGRAPHY";
    case SkillKind::EagleEye: return "EAGLE EYE";
    case SkillKind::DeadEye: return "DEAD EYE";
    case SkillKind::Sailor: return "SAILOR";
    case SkillKind::FirstAid: return "FIRST AID";
    case SkillKind::Medicine: return "MEDICINE";
    case SkillKind::Fishing: return "FISHING";
    case SkillKind::Repair: return "REPAIR";
    default: return "SKILL";
    }
}

const char* SkillDescription(SkillKind skill)
{
    switch (skill)
    {
    case SkillKind::WeightyStrike: return "MORE KNOCKBACK ON MELEE HITS";
    case SkillKind::StrongBody: return "MORE MAX HEALTH";
    case SkillKind::Cartography: return "MORE SAIL RANGE";
    case SkillKind::EagleEye: return "MORE DETAIL VISION";
    case SkillKind::DeadEye: return "MORE RANGED CRIT";
    case SkillKind::Sailor: return "FASTER GRID TRAVEL";
    case SkillKind::FirstAid: return "CHEAPER FATAL DAMAGE RECOVERY";
    case SkillKind::Medicine: return "FASTER OUT OF COMBAT RECOVERY";
    case SkillKind::Fishing: return "UNLOCK FISHING AND SPEED IT UP";
    case SkillKind::Repair: return "PATCH HULL DAMAGE FASTER";
    default: return "";
    }
}

int SkillLevel(const std::array<int, kSkillCount>& skills, SkillKind skill)
{
    return skills[static_cast<size_t>(SkillIndex(skill))];
}

int PlayerSkillLevel(SkillKind skill)
{
    return SkillLevel(g_game.playerStats.skills, skill);
}

int CrewSkillLevel(const CrewMember& member, SkillKind skill)
{
    return SkillLevel(member.skills, skill);
}

int PartySkillLevel(SkillKind skill)
{
    int best = PlayerSkillLevel(skill);
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.health > 0)
        {
            best = std::max(best, CrewSkillLevel(member, skill));
        }
    }
    return best;
}

bool LearnSkill(std::array<int, kSkillCount>& skills, SkillKind skill, int amount = 1)
{
    const int index = SkillIndex(skill);
    const int previous = skills[static_cast<size_t>(index)];
    skills[static_cast<size_t>(index)] = std::min(kSkillMaxLevel, previous + std::max(1, amount));
    return skills[static_cast<size_t>(index)] != previous;
}

void RecalculateSkillDerivedState()
{
    const int oldPlayerMax = g_game.playerMaxHealth;
    const std::array<int, 10> oldCrewMax{
        g_game.crewMembers[0].maxHealth,
        g_game.crewMembers[1].maxHealth,
        g_game.crewMembers[2].maxHealth,
        g_game.crewMembers[3].maxHealth,
        g_game.crewMembers[4].maxHealth,
        g_game.crewMembers[5].maxHealth,
        g_game.crewMembers[6].maxHealth,
        g_game.crewMembers[7].maxHealth,
        g_game.crewMembers[8].maxHealth,
        g_game.crewMembers[9].maxHealth};

    g_game.mapRevealRadius = std::max(1, 1 + PartySkillLevel(SkillKind::Cartography) / 3);
    g_game.mapDetailRadius = std::max(1, 1 + PartySkillLevel(SkillKind::EagleEye) / 3);

    g_game.playerMaxHealth = PlayerMaxHealth();
    if (g_game.playerMaxHealth != oldPlayerMax)
    {
        g_game.playerHealth = std::clamp(g_game.playerHealth + std::max(0, g_game.playerMaxHealth - oldPlayerMax), 0, g_game.playerMaxHealth);
    }

    for (size_t i = 0; i < g_game.crewMembers.size(); ++i)
    {
        CrewMember& member = g_game.crewMembers[i];
        const int previousMax = oldCrewMax[i];
        member.maxHealth = CrewMaxHealth(member);
        if (member.maxHealth != previousMax && !member.needsTownRecovery)
        {
            member.health = std::clamp(member.health + std::max(0, member.maxHealth - previousMax), 0, member.maxHealth);
        }
    }

}

bool LearnSkill(CharacterStats& stats, SkillKind skill, int amount = 1)
{
    if (!LearnSkill(stats.skills, skill, amount))
    {
        return false;
    }
    RecalculateSkillDerivedState();
    return true;
}

bool LearnSkill(CrewMember& member, SkillKind skill, int amount = 1)
{
    if (!LearnSkill(member.skills, skill, amount))
    {
        return false;
    }
    RecalculateSkillDerivedState();
    return true;
}

int PlayerArmor()
{
    const ItemDef& trinket = Item(g_game.playerEquipment.trinket);
    const ItemDef& clothing = Item(g_game.playerEquipment.clothing);
    return g_game.playerStats.vitality / 2 +
        (trinket.kind == ItemKind::Trinket ? trinket.armor : 0) +
        (clothing.kind == ItemKind::Clothing ? clothing.armor : 0);
}

bool PlayerIsHungry()
{
    return g_game.playerHunger < 0.25f;
}

bool PlayerIsThirsty()
{
    return g_game.playerHydration < 0.30f;
}

int DefaultItemCharges(int itemIndex)
{
    if (itemIndex < 0 || itemIndex >= kItemCount)
    {
        return 0;
    }
    const ItemDef& item = kItems[static_cast<size_t>(itemIndex)];
    if (item.kind == ItemKind::Book)
    {
        return 1;
    }
    if (item.kind == ItemKind::Ammo)
    {
        return kAmmoStackLimit;
    }
    if (item.kind == ItemKind::Throwable)
    {
        return kThrowableStackLimit;
    }
    return item.kind == ItemKind::Consumable ? std::max(1, item.maxUses) : 0;
}

int ConsumableUsesRemaining(int itemIndex, int charges)
{
    if (itemIndex < 0 || itemIndex >= kItemCount ||
        kItems[static_cast<size_t>(itemIndex)].kind != ItemKind::Consumable)
    {
        return 0;
    }
    return std::clamp(
        charges > 0 ? charges : 1,
        1,
        std::max(1, kItems[static_cast<size_t>(itemIndex)].maxUses));
}

bool PlayerIsStarving()
{
    return g_game.playerHunger <= 0.0f;
}

bool PlayerIsDehydrated()
{
    return g_game.playerHydration <= 0.0f;
}

float PlayerHungerMoveScale()
{
    return PlayerIsHungry() ? 0.88f : 1.0f;
}

float PlayerHungerCarryScale()
{
    return PlayerIsHungry() ? 0.80f : 1.0f;
}

float PlayerHungerStaminaRecoveryScale()
{
    return PlayerIsHungry() ? 0.50f : 1.0f;
}

float PlayerCarryCapacityKg()
{
    return (18.0f + static_cast<float>(g_game.playerStats.strength) * 3.0f) * PlayerHungerCarryScale();
}

float PlayerActualCarriedWeightKg()
{
    float total = 0.0f;
    for (size_t i = 0; i < g_game.inventory.size(); ++i)
    {
        const int itemIndex = g_game.inventory[i];
        const int container = g_game.inventoryContainer[i];
        if (!IsValidItemIndex(itemIndex) || container < kInventoryContainerBackpack || container > kInventoryContainerPocketB)
        {
            continue;
        }
        const int quantity = Item(itemIndex).kind == ItemKind::Ammo
            ? std::clamp(g_game.inventoryCharges[i], 0, kAmmoStackLimit)
            : 1;
        total += ItemWeightKg(itemIndex) * static_cast<float>(quantity);
    }
    for (const HeldItemSlot& slot : g_game.heldItemSlots)
    {
        if (slot.kind == HeldItemSlotKind::EquippedItem)
        {
            const int quantity = IsValidItemIndex(slot.index) && Item(slot.index).kind == ItemKind::Ammo
                ? std::clamp(slot.charges, 0, kAmmoStackLimit)
                : 1;
            total += ItemWeightKg(slot.index) * static_cast<float>(quantity);
        }
    }
    total += ItemWeightKg(g_game.playerEquipment.grapple);
    total += ItemWeightKg(g_game.playerEquipment.trinket);
    total += ItemWeightKg(g_game.playerEquipment.clothing);
    total += ItemWeightKg(g_game.playerEquipment.pocketA);
    total += ItemWeightKg(g_game.playerEquipment.pocketB);
    return total;
}

void EnsureShipStationStableIds(std::vector<ShipStation>& stations, uint64_t& nextId)
{
    nextId = std::max<uint64_t>(1, nextId);
    for (ShipStation& station : stations)
    {
        if (station.stableId == 0) station.stableId = nextId++;
        else nextId = std::max(nextId, station.stableId + 1);
    }
}

float PlayerCarriedWeightKg()
{
    if (g_game.debugEncumbranceRatio > 0.0f)
    {
        return PlayerCarryCapacityKg() * g_game.debugEncumbranceRatio;
    }
    return PlayerActualCarriedWeightKg();
}

float PlayerEncumbranceRatio()
{
    // Naval test loadouts must never restrict movement or traversal.
    if (g_navalTestActive) return 0.0f;
    return PlayerCarriedWeightKg() / std::max(1.0f, PlayerCarryCapacityKg());
}

float PlayerEncumbranceMoveScale()
{
    const float ratio = PlayerEncumbranceRatio();
    if (ratio <= 1.0f) return 1.0f;
    if (ratio < 1.5f) return 1.0f - (ratio - 1.0f) * 0.50f;
    if (ratio < 2.0f) return 0.75f - (ratio - 1.5f) * 1.50f;
    return 0.0f;
}

float PlayerEncumbranceStaminaCostScale()
{
    const float ratio = PlayerEncumbranceRatio();
    if (ratio <= 1.0f) return 1.0f;
    return 1.0f + std::min(ratio - 1.0f, 0.5f) * 1.60f;
}

float PlayerEncumbranceJumpScale()
{
    const float ratio = PlayerEncumbranceRatio();
    if (ratio <= 1.0f) return 1.0f;
    if (ratio >= 1.8f) return 0.0f;
    return 1.0f - (ratio - 1.0f) / 0.8f;
}

float PlayerGrappleMobilityScale()
{
    const float ratio = PlayerEncumbranceRatio();
    if (ratio <= 1.0f) return 1.0f;
    if (ratio < 1.5f) return 1.0f - (ratio - 1.0f) * 0.36f;
    if (ratio < 2.0f) return 0.82f - (ratio - 1.5f) * 0.94f;
    return 0.20f;
}

float PlayerGrappleCooldownWeightScale()
{
    return 1.0f + 0.35f * Clamp01(PlayerEncumbranceRatio() - 1.0f);
}

int PlayerMaxHealth()
{
    return 78 + g_game.playerStats.strength * 3 + g_game.playerStats.vitality * 7;
}

float EffectivePlayerMorale()
{
    const int worn = g_game.playerEquipment.trinket;
    const int bonus = IsValidItemIndex(worn) && Item(worn).kind == ItemKind::Trinket ? Item(worn).morale : 0;
    return Clamp01(g_game.playerMorale + .01f * bonus);
}

float PlayerMoraleIntensity()
{
    // Fifty percent is neutral. Every morale point contributes continuously
    // instead of crossing a hidden breakpoint into a hard control lock.
    return std::clamp((EffectivePlayerMorale() - 0.5f) * 2.0f, -1.0f, 1.0f);
}

float PlayerMoraleMoveScale()
{
    return 1.0f + PlayerMoraleIntensity() * 0.12f;
}

float PlayerMoraleStaminaRecoveryScale()
{
    return 1.0f + PlayerMoraleIntensity() * 0.30f;
}

float PlayerMoveBonus()
{
    return (1.0f + static_cast<float>(g_game.playerStats.agility) * 0.018f) *
        PlayerMoraleMoveScale();
}

float PlayerMaxStamina()
{
    return 1.0f + static_cast<float>(g_game.playerStats.vitality) * 0.025f;
}

float PlayerStaminaRecoveryMultiplier()
{
    return (1.0f + static_cast<float>(g_game.playerStats.vitality) * 0.030f) *
        PlayerHungerStaminaRecoveryScale() *
        PlayerMoraleStaminaRecoveryScale();
}

void SpendPlayerStamina(float amount)
{
    if (amount <= 0.0f) return;
    if (g_game.playerStaminaPotionTimer > 0.0f)
    {
        g_game.stamina = PlayerMaxStamina();
        g_game.playerStaminaRecoveryDelay = 0.0f;
        return;
    }
    g_game.stamina = std::max(0.0f, g_game.stamina - amount);
    g_game.playerStaminaRecoveryDelay = 0.65f;
}

constexpr float kPlayerAttackStaminaCostScale = 0.7f;

float PlayerMeleeStaminaCost(const ItemDef& item, bool armed, const WeaponActionStep& step)
{
    float maximumStaminaFraction = 0.27f;
    switch (MeleeWeaponFamily(item, armed))
    {
    case WeaponFamily::LightBlade: maximumStaminaFraction = 0.27f; break;
    case WeaponFamily::Cutlass: maximumStaminaFraction = 0.30f; break;
    case WeaponFamily::Heavy: maximumStaminaFraction = 0.36f; break;
    case WeaponFamily::Long: maximumStaminaFraction = 0.32f; break;
    case WeaponFamily::Unarmed: maximumStaminaFraction = 0.25f; break;
    }
    const float hungerCostScale = PlayerIsHungry() ? 1.15f : 1.0f;
    return std::max(step.staminaCost * 2.40f, PlayerMaxStamina() * maximumStaminaFraction) *
        hungerCostScale * kPlayerAttackStaminaCostScale;
}

float PlayerGuardStaminaCostMultiplier()
{
    return 1.0f / (1.0f + static_cast<float>(g_game.playerStats.strength) * 0.022f + static_cast<float>(g_game.playerStats.vitality) * 0.030f);
}

float PlayerPostureDamageMultiplier()
{
    return 1.0f + static_cast<float>(g_game.playerStats.strength) * 0.035f;
}

float PlayerExecutionDamageMultiplier()
{
    return 1.0f + static_cast<float>(g_game.playerStats.cunning) * 0.045f;
}

float PlayerDodgeDistanceMultiplier()
{
    return std::min(1.30f, 1.0f + static_cast<float>(g_game.playerStats.agility) * 0.020f);
}

float PlayerXpBonus()
{
    return 1.0f + static_cast<float>(g_game.playerStats.cunning) * 0.035f;
}

float PlayerCritChance()
{
    return std::min(0.42f, 0.04f + static_cast<float>(g_game.playerStats.luck) * 0.018f);
}

float PlayerRangedCritChance()
{
    return std::min(0.60f, PlayerCritChance());
}

float CrewRangedCritChance(const CrewMember& member)
{
    return std::min(0.60f, 0.03f + static_cast<float>(member.luck) * 0.012f + static_cast<float>(CrewSkillLevel(member, SkillKind::DeadEye)) * 0.018f);
}

float PlayerSocialBonus()
{
    return 1.0f + static_cast<float>(g_game.playerStats.cunning + g_game.playerStats.luck) * 0.025f;
}

float PlayerWorkBonus()
{
    return 1.0f + static_cast<float>(g_game.playerStats.strength + g_game.playerStats.vitality + g_game.playerStats.cunning) * 0.012f;
}

XMFLOAT3 ShirtColorByIndex(int index)
{
    constexpr std::array<XMFLOAT3, 5> colors{
        XMFLOAT3{0.12f, 0.16f, 0.20f},
        XMFLOAT3{0.72f, 0.18f, 0.08f},
        XMFLOAT3{0.13f, 0.28f, 0.55f},
        XMFLOAT3{0.12f, 0.52f, 0.25f},
        XMFLOAT3{0.78f, 0.64f, 0.20f}};
    return colors[static_cast<size_t>(index % static_cast<int>(colors.size()))];
}

XMFLOAT3 PantsColorByIndex(int index)
{
    constexpr std::array<XMFLOAT3, 5> colors{
        XMFLOAT3{0.11f, 0.08f, 0.05f},
        XMFLOAT3{0.06f, 0.06f, 0.09f},
        XMFLOAT3{0.18f, 0.10f, 0.04f},
        XMFLOAT3{0.10f, 0.20f, 0.34f},
        XMFLOAT3{0.36f, 0.20f, 0.08f}};
    return colors[static_cast<size_t>(index % static_cast<int>(colors.size()))];
}

XMFLOAT3 HatColorByIndex(int index)
{
    constexpr std::array<XMFLOAT3, 4> colors{
        XMFLOAT3{0.04f, 0.035f, 0.03f},
        XMFLOAT3{0.60f, 0.08f, 0.05f},
        XMFLOAT3{0.08f, 0.30f, 0.52f},
        XMFLOAT3{0.78f, 0.64f, 0.20f}};
    return colors[static_cast<size_t>(index % static_cast<int>(colors.size()))];
}

XMFLOAT3 BeardColorByIndex(int index)
{
    constexpr std::array<XMFLOAT3, 4> colors{
        XMFLOAT3{0.77f, 0.58f, 0.38f},
        XMFLOAT3{0.10f, 0.055f, 0.025f},
        XMFLOAT3{0.18f, 0.10f, 0.04f},
        XMFLOAT3{0.04f, 0.035f, 0.03f}};
    return colors[static_cast<size_t>(index % static_cast<int>(colors.size()))];
}

XMFLOAT3 ShirtColor()
{
    return ShirtColorByIndex(g_game.appearance.shirt);
}

XMFLOAT3 PantsColor()
{
    return PantsColorByIndex(g_game.appearance.pants);
}

const char* JobName(CrewJob job)
{
    switch (job)
    {
    case CrewJob::Sailor: return "SAILOR";
    case CrewJob::Gunner: return "GUNNER";
    case CrewJob::Cook: return "COOK";
    case CrewJob::Fisher: return "FISHER";
    case CrewJob::Carpenter: return "CARP";
    case CrewJob::Doctor: return "DOCTOR";
    case CrewJob::Cleaner: return "CLEAN";
    default: return "SAILOR";
    }
}

const char* WorkPriorityName(CrewWorkPriority priority)
{
    switch (priority)
    {
    case CrewWorkPriority::Auto: return "AUTO";
    case CrewWorkPriority::Cannon: return "CANNON";
    case CrewWorkPriority::Cooking: return "COOK";
    case CrewWorkPriority::Fishing: return "FISH";
    case CrewWorkPriority::Repair: return "REPAIR";
    case CrewWorkPriority::Care: return "CARE";
    case CrewWorkPriority::Cleaning: return "CLEANING";
    case CrewWorkPriority::Watch: return "WATCH";
    default: return "AUTO";
    }
}

const wchar_t* WorkPriorityNameW(CrewWorkPriority priority)
{
    switch (priority)
    {
    case CrewWorkPriority::Auto: return L"Auto";
    case CrewWorkPriority::Cannon: return L"Cannon";
    case CrewWorkPriority::Cooking: return L"Cooking";
    case CrewWorkPriority::Fishing: return L"Fishing";
    case CrewWorkPriority::Repair: return L"Repair";
    case CrewWorkPriority::Care: return L"Care";
    case CrewWorkPriority::Cleaning: return L"Cleaning";
    case CrewWorkPriority::Watch: return L"Watch";
    default: return L"Auto";
    }
}

CrewWorkPriority LegacyJobToWorkPriority(CrewJob job)
{
    switch (job)
    {
    case CrewJob::Gunner: return CrewWorkPriority::Cannon;
    case CrewJob::Cook: return CrewWorkPriority::Cooking;
    case CrewJob::Fisher: return CrewWorkPriority::Fishing;
    case CrewJob::Carpenter: return CrewWorkPriority::Repair;
    case CrewJob::Doctor: return CrewWorkPriority::Care;
    case CrewJob::Cleaner: return CrewWorkPriority::Cleaning;
    case CrewJob::Sailor:
    default:
        return CrewWorkPriority::Auto;
    }
}

void NameCrewMember(CrewMember& member, int seedIndex, CrewWorkPriority priority = CrewWorkPriority::Auto)
{
    const size_t nameIndex = static_cast<size_t>(std::abs(seedIndex)) % kCrewNames.size();
    const size_t bioIndex = (nameIndex + static_cast<size_t>(priority) * 2u) % kCrewBios.size();
    std::snprintf(member.name, sizeof(member.name), "%s", kCrewNames[nameIndex]);
    std::snprintf(member.bio, sizeof(member.bio), "%s", kCrewBios[bioIndex]);
}

CharacterAppearance CrewAppearanceFromSeed(int seedIndex)
{
    const int seed = std::abs(seedIndex);
    CharacterAppearance appearance;
    appearance.hat = seed % 4;
    appearance.beard = (seed / 3 + 1) % 4;
    appearance.shirt = (seed / 5 + 2) % 5;
    appearance.pants = (seed / 7 + 3) % 5;
    return appearance;
}

int CrewMaxHealth(const CrewMember& member)
{
    const float strongBodyBonus = 1.0f + static_cast<float>(CrewSkillLevel(member, SkillKind::StrongBody)) * 0.10f;
    return static_cast<int>((24 + member.level * 5 + member.vitality * 4) * strongBodyBonus + 0.5f);
}

int CrewMeleeBonus(const CrewMember& member)
{
    return member.strength + std::max(0, member.level - 1);
}

int CrewRangedBonus(const CrewMember& member)
{
    return member.cunning + member.agility / 2 + std::max(0, member.level - 1);
}

float CrewWorkBonus(const CrewMember& member)
{
    const float hungerScale = member.hunger < 0.25f ? 0.72f : 1.0f;
    return (1.0f + static_cast<float>(member.strength + member.vitality + member.cunning) * 0.018f + static_cast<float>(member.level - 1) * 0.04f) * hungerScale;
}

float CrewSpeedBonus(const CrewMember& member)
{
    const float hungerScale = member.hunger < 0.25f ? 0.82f : 1.0f;
    return (1.0f + static_cast<float>(member.agility) * 0.025f) * hungerScale;
}

bool CrewIsHungry(const CrewMember& member)
{
    return member.hunger < 0.25f;
}

bool CrewIsStarving(const CrewMember& member)
{
    return member.hunger <= 0.0f;
}

float CrewHungerCombatScale(const CrewMember& member)
{
    return CrewIsHungry(member) ? 0.80f : 1.0f;
}

int ApplyCrewHungerToDamage(int damage, const CrewMember* member)
{
    return member
        ? std::max(1, static_cast<int>(std::round(static_cast<float>(damage) * CrewHungerCombatScale(*member))))
        : damage;
}

float WeightyStrikeMultiplier(int skillLevel)
{
    return 1.0f + static_cast<float>(std::clamp(skillLevel, 0, kSkillMaxLevel)) * 0.10f;
}

float SailorTravelMultiplier()
{
    int best = 0;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.health > 0 && member.aboardShip && !member.returningToShip)
        {
            best = std::max(best, CrewSkillLevel(member, SkillKind::Sailor));
        }
    }
    return 1.0f + static_cast<float>(std::clamp(best, 0, kSkillMaxLevel)) * 0.02f;
}

int BestAboardSailorIndex()
{
    int bestIndex = -1;
    int bestSkill = 0;
    for (int i = 0; i < ActiveCrewCount(); ++i)
    {
        const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
        if (member.health <= 0 || !member.aboardShip || member.returningToShip)
        {
            continue;
        }
        const int skill = CrewSkillLevel(member, SkillKind::Sailor);
        if (skill > bestSkill)
        {
            bestSkill = skill;
            bestIndex = i;
        }
    }
    return bestIndex;
}

float FirstAidChance()
{
    return std::min(1.0f, static_cast<float>(PartySkillLevel(SkillKind::FirstAid)) * 0.10f);
}

float MedicineRecoveryInterval()
{
    return std::max(0.45f, 4.0f - static_cast<float>(PartySkillLevel(SkillKind::Medicine)) * 0.25f);
}

int FishingYieldBonus()
{
    return PartySkillLevel(SkillKind::Fishing) / 4;
}

float FishingCooldownSeconds()
{
    return std::max(0.55f, 2.4f - static_cast<float>(PartySkillLevel(SkillKind::Fishing)) * 0.18f);
}

float RepairActionSeconds(int repairSkill)
{
    return std::max(0.85f, 5.2f - static_cast<float>(std::max(0, repairSkill)) * 0.36f);
}

int HullRepairAmount(int repairSkill)
{
    return 14 + std::max(0, repairSkill) * 2;
}

const char* StationName(ShipStationKind kind)
{
    switch (kind)
    {
    case ShipStationKind::FoodBarrel: return "FOOD";
    case ShipStationKind::RumBarrel: return "RUM";
    case ShipStationKind::FishingRod: return "FISH";
    case ShipStationKind::RepairCrate: return "REPAIR";
    case ShipStationKind::Cannon: return "CANNON";
    case ShipStationKind::Sail: return "SAIL";
    case ShipStationKind::Engine: return "ENGINE";
    case ShipStationKind::Rudder: return "RUDDER";
    case ShipStationKind::Hammock: return "HAMMOCK";
    case ShipStationKind::Galley: return "GALLEY";
    case ShipStationKind::WashTub: return "WASH";
    case ShipStationKind::MedicineChest: return "MEDICINE";
    case ShipStationKind::Anchor: return "ANCHOR";
    case ShipStationKind::Ballast: return "BALLAST";
    case ShipStationKind::CargoHold: return "CARGO";
    case ShipStationKind::ArmorPlate: return "ARMOR";
    case ShipStationKind::StorageChest: return "CHEST";
    default: return "STATION";
    }
}


const char* TownSizeName(TownSize size)
{
    switch (size)
    {
    case TownSize::Small: return "SMALL";
    case TownSize::Medium: return "MEDIUM";
    case TownSize::Large: return "LARGE";
    default: return "SMALL";
    }
}

const char* ShopName(ShopKind kind)
{
    switch (kind)
    {
    case ShopKind::Melee: return "MELEE WEAPONS";
    case ShopKind::Ranged: return "RANGED WEAPONS";
    case ShopKind::Tavern: return "TAVERN";
    case ShopKind::General: return "GENERAL STORE";
    case ShopKind::Shipyard: return "SHIPYARD";
    case ShopKind::Food: return "FOOD SHOP";
    case ShopKind::Trinket: return "TRINKETS";
    case ShopKind::Bookstore: return "BOOKSTORE";
    default: return "SHOP";
    }
}

float GameClockSeconds()
{
    float seconds = std::fmod(g_game.gameTimeSeconds, kGameDaySeconds);
    if (seconds < 0.0f)
    {
        seconds += kGameDaySeconds;
    }
    return seconds;
}

int GameDay()
{
    return 1 + std::max(0, static_cast<int>(g_game.gameTimeSeconds / kGameDaySeconds));
}

int GameHour()
{
    return static_cast<int>(GameClockSeconds() / 3600.0f) % 24;
}

int GameMinute()
{
    return static_cast<int>(GameClockSeconds() / 60.0f) % 60;
}

void FormatGameClock(char* line, size_t lineSize)
{
    std::snprintf(line, lineSize, "DAY %d %02d:%02d", GameDay(), GameHour(), GameMinute());
}

bool IsGameNight()
{
    const int hour = GameHour();
    return hour < 6 || hour >= 18;
}

bool IsShopOpenNow(ShopKind kind)
{
    if (kind == ShopKind::Tavern)
    {
        return true;
    }
    const int hour = GameHour();
    return hour >= kShopOpenHour && hour < kShopCloseHour;
}

const char* IslandKindName(IslandKind kind)
{
    switch (kind)
    {
    case IslandKind::Town: return "TOWN";
    case IslandKind::Wild: return "WILD";
    default: return "ISLAND";
    }
}

const char* WildIslandFlavorName(WildIslandFlavor flavor)
{
    switch (flavor)
    {
    case WildIslandFlavor::EnemyCamp: return "CAMP";
    case WildIslandFlavor::Wildlife: return "WILDLIFE";
    case WildIslandFlavor::Tribe: return "TRIBE";
    case WildIslandFlavor::Haunted: return "HAUNTED";
    default: return "WILD";
    }
}

bool IsTownPrefabKind(IslandPrefabKind kind)
{
    return kind == IslandPrefabKind::TownHarbor ||
        kind == IslandPrefabKind::TownMarket ||
        kind == IslandPrefabKind::TownCrossroads ||
        kind == IslandPrefabKind::TownTerraces;
}

#include "gameplay/world/pirate_island_terrain_original_declarations_cpu.h"

IslandPrefabKind TownPrefabForSeed(uint32_t seed, TownSize size)
{
    return TownPrefabForSeedOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, seed, size);
}

IslandPrefabKind IslandPrefabFor(const Island& island)
{
    if (island.boss)
    {
        return island.flavor == WildIslandFlavor::Haunted ? IslandPrefabKind::CursedWreck : IslandPrefabKind::BossFort;
    }
    if (island.kind == IslandKind::Town)
    {
        return TownPrefabForSeed(island.seed, island.townSize);
    }

    switch (island.flavor)
    {
    case WildIslandFlavor::Haunted: return IslandPrefabKind::CursedWreck;
    case WildIslandFlavor::Wildlife: return IslandPrefabKind::WildlifeAtoll;
    case WildIslandFlavor::Tribe: return IslandPrefabKind::TribeLagoon;
    case WildIslandFlavor::EnemyCamp:
    default: return IslandPrefabKind::RaiderCamp;
    }
}

const char* IslandPrefabName(IslandPrefabKind kind)
{
    switch (kind)
    {
    case IslandPrefabKind::TownHarbor: return "TOWN HARBOR";
    case IslandPrefabKind::TownMarket: return "MARKET TOWN";
    case IslandPrefabKind::TownCrossroads: return "CROSSROAD TOWN";
    case IslandPrefabKind::TownTerraces: return "TERRACE TOWN";
    case IslandPrefabKind::RaiderCamp: return "RAIDER CAMP";
    case IslandPrefabKind::WildlifeAtoll: return "WILDLIFE ATOLL";
    case IslandPrefabKind::TribeLagoon: return "TRIBE LAGOON";
    case IslandPrefabKind::BossFort: return "BOSS FORT";
    case IslandPrefabKind::CursedWreck: return "CURSED WRECK";
    default: return "ISLAND";
    }
}

float SmoothStep01(float value);

IslandTownShopPlacement MakeTownShopPlacement(float x, float z, float yaw, float scale = 1.0f)
{
    IslandTownShopPlacement placement;
    placement.position = {x, 0.0f, z};
    placement.yaw = yaw;
    placement.scale = scale * kIslandHumanScaleMetric;
    return placement;
}

const char* IslandDisplayName(const Island& island)
{
    struct NamedIsland
    {
        int gridX;
        int gridZ;
        const char* name;
    };
    constexpr std::array<NamedIsland, 13> names{{
        {0, -1, "GOLDENWAKE HARBOR"},
        {kFirstContractIslandGridX, kFirstContractIslandGridZ, "GULLHOOK ISLE"},
        {kShipwreckSliceIslandGridX, kShipwreckSliceIslandGridZ, "STORMGLASS CAY"},
        {-3, 1, "WESTWIND KEY"},
        {3, -2, "SUNSPILL HARBOR"},
        {-2, -3, "BLACKFIN ATOLL"},
        {5, 2, "DREADCROWN FORT"},
        {-5, -1, "LANTERN REEF"},
        {1, 5, "VERDANT KEY"},
        {-1, -5, "MOONWAKE ISLE"},
        {5, -4, "REDTIDE CAY"},
        {-5, 4, "WHISPERING SHOAL"},
        {2, -6, "WAYFARER HARBOR"},
    }};
    for (const NamedIsland& namedIsland : names)
    {
        if (island.gridX == namedIsland.gridX && island.gridZ == namedIsland.gridZ)
        {
            return namedIsland.name;
        }
    }
    return island.kind == IslandKind::Town ? "WAYFARER HARBOR" : "NAMELESS ISLE";
}

IslandPrefabKind ResolvedTownPrefabKind(const Island& island)
{
    return ResolvedTownPrefabKindOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island);
}

float TownLayoutScaleForIsland(const Island& island)
{
    return TownLayoutScaleForIslandOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island);
}

void ScaleTownLayout(IslandTownLayout& layout, float scale)
{
    ScaleTownLayoutOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, layout, scale);
}

void FaceTownShopsTowardPlaza(IslandTownLayout& layout)
{
    for (IslandTownShopPlacement& shop : layout.shops)
    {
        // Shop fronts and doors are authored on local -Z. Aim that axis at
        // the town centre so layout yaws cannot accidentally expose the backs.
        shop.yaw = std::atan2(
            shop.position.x - layout.plazaCenter.x,
            shop.position.z - layout.plazaCenter.z);
    }
}

// Closed legacy observation field; the tutorial mentor has been retired.
constexpr bool kHomePortMaraEnabled = false;
inline bool IsRebuiltGoldenwake(const Island& island)
{
    return island.kind == IslandKind::Town && island.gridX == kGoldenSliceHomePortGridX &&
        island.gridZ == kGoldenSliceHomePortGridZ;
}
// Content scope is independent of view/player mode: an ordinary voyage never
// loads towns, even while walking or when the old observation flag is changed.
inline bool OceanInspectionOmitsHomePort()
{
    return !PirateTownContent::Enabled();
}
inline bool IslandOmittedForOceanInspection(const Island& island)
{
    return OceanInspectionOmitsHomePort() && island.kind == IslandKind::Town;
}
inline float GoldenwakeLocalHeightAt(float x, float z);
inline bool GoldenwakeContainsLocal(float x, float z, float margin);
inline float GoldenwakeCoastRadius(float angle);

IslandTownLayout MakeTownLayout(const Island& island)
{
    return MakeTownLayoutOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island);
}

IslandTownShopPlacement TownShopPlacement(const Island& island, int shopIndex)
{
    const IslandTownLayout layout = MakeTownLayout(island);
    return layout.shops[static_cast<size_t>(std::clamp(shopIndex, 0, static_cast<int>(layout.shops.size()) - 1))];
}

float TownPathMaskAtLocal(const Island& island, float localX, float localZ)
{
    return TownPathMaskAtLocalOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, localX, localZ);
}

float TownShopFoundationMaskAtLocal(const Island& island, float localX, float localZ)
{
    return TownShopFoundationMaskAtLocalOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, localX, localZ);
}

float TownPathKeepoutAtLocal(const Island& island, float localX, float localZ)
{
    if (island.kind != IslandKind::Town)
    {
        return 0.0f;
    }

    const IslandTownLayout layout = MakeTownLayout(island);
    const XMFLOAT2 point{localX, localZ};
    const float mainRoadDistance = DistancePointToSegment2D(point, {layout.roadA.x, layout.roadA.z}, {layout.roadB.x, layout.roadB.z});
    const float sideRoadDistance = DistancePointToSegment2D(point, {layout.sideRoadA.x, layout.sideRoadA.z}, {layout.sideRoadB.x, layout.sideRoadB.z});
    const float plazaDx = std::abs(localX - layout.plazaCenter.x) - (layout.plazaHalf.x + 2.5f);
    const float plazaDz = std::abs(localZ - layout.plazaCenter.z) - (layout.plazaHalf.y + 2.5f);
    const float outsidePlaza = std::max(plazaDx, plazaDz);
    const float pathDistance = std::min(mainRoadDistance - (layout.roadHalfWidth + 1.8f), sideRoadDistance - (layout.sideRoadHalfWidth + 1.8f));
    const float shopFoundationMask = TownShopFoundationMaskAtLocal(island, localX, localZ);
    return Clamp01(std::max({
        1.0f - SmoothStep01(pathDistance / 2.4f),
        1.0f - SmoothStep01(outsidePlaza / 2.6f),
        shopFoundationMask}));
}

const char* BroadsideSideName(BroadsideSide side)
{
    return side == BroadsideSide::Port ? "PORT" : "STARBOARD";
}

const char* ShipBattlePhaseName(ShipBattlePhase phase)
{
    switch (phase)
    {
    case ShipBattlePhase::Sighting: return "SIGHTING";
    case ShipBattlePhase::Pursuit: return "PURSUIT";
    case ShipBattlePhase::Preparation: return "PREPARE";
    case ShipBattlePhase::Combat: return "COMBAT";
    case ShipBattlePhase::Boarding: return "BOARDING";
    case ShipBattlePhase::VictoryChoice: return "VICTORY";
    default: return "NONE";
    }
}

const char* EnemyShipRoleName(EnemyShipRole role)
{
    return role == EnemyShipRole::Support ? "SUPPORT" : "ASSAULT";
}

const char* CannonAmmoName(CannonAmmoKind ammo)
{
    switch (ammo)
    {
    case CannonAmmoKind::Round: return "ROUND";
    case CannonAmmoKind::Chain: return "CHAIN";
    case CannonAmmoKind::Grape: return "GRAPE";
    default: return "ROUND";
    }
}

const char* CrewCommandSquadName(CrewCommandSquad squad)
{
    switch (squad)
    {
    case CrewCommandSquad::All: return "ALL";
    case CrewCommandSquad::Boarders: return "BOARDERS";
    case CrewCommandSquad::Guard: return "GUARD";
    default: return "ALL";
    }
}

CrewCommandSquad CrewMemberDefaultSquad(const CrewMember& member)
{
    switch (member.workPriority)
    {
    case CrewWorkPriority::Cannon:
    case CrewWorkPriority::Cooking:
    case CrewWorkPriority::Care:
    case CrewWorkPriority::Cleaning:
    case CrewWorkPriority::Watch:
        return CrewCommandSquad::Guard;
    case CrewWorkPriority::Auto:
    case CrewWorkPriority::Fishing:
    case CrewWorkPriority::Repair:
    default:
        return CrewCommandSquad::Boarders;
    }
}

bool CrewMemberMatchesCommandSquad(int crewIndex)
{
    if (g_game.crewCommandSquad == CrewCommandSquad::All)
    {
        return true;
    }
    if (crewIndex < 0 || crewIndex >= ActiveCrewCount())
    {
        return false;
    }
    return CrewMemberDefaultSquad(g_game.crewMembers[static_cast<size_t>(crewIndex)]) == g_game.crewCommandSquad;
}

bool FootUnitMatchesCommandSquad(const FootUnit& unit)
{
    return unit.team == UnitTeam::Ally && CrewMemberMatchesCommandSquad(unit.crewIndex);
}

const char* CrewCommandName(CrewCommand command)
{
    switch (command)
    {
    case CrewCommand::Follow: return "FOLLOW";
    case CrewCommand::Hold: return "HOLD";
    case CrewCommand::Board: return "BOARD";
    default: return "FOLLOW";
    }
}

const wchar_t* CrewCommandLog(CrewCommand command)
{
    switch (command)
    {
    case CrewCommand::Follow: return L"Crew order: follow the captain.";
    case CrewCommand::Hold: return L"Crew order: hold this position.";
    case CrewCommand::Board: return L"Crew order: board and press the attack.";
    default: return L"Crew order changed.";
    }
}

int GridDistance(int ax, int az, int bx, int bz)
{
    return std::max(std::abs(ax - bx), std::abs(az - bz));
}

int GridStepDistance(int ax, int az, int bx, int bz)
{
    return std::abs(ax - bx) + std::abs(az - bz);
}

int GridDistanceSq(int ax, int az, int bx, int bz)
{
    const int dx = ax - bx;
    const int dz = az - bz;
    return dx * dx + dz * dz;
}

XMFLOAT3 GridToWorldPosition(int gridX, int gridZ)
{
    return {static_cast<float>(gridX) * kWorldGridStep, 0.0f, static_cast<float>(gridZ) * kWorldGridStep};
}

XMFLOAT3 PirateGridSeededWorldPosition(const PirateGrid& pirate)
{
    const XMFLOAT3 cell = GridToWorldPosition(pirate.gridX, pirate.gridZ);
    uint32_t seed = pirate.seed ^ 0x3C6EF372u;
    const float angle = RandomRange(seed, 0.0f, XM_2PI);
    const float radius = RandomRange(seed, 58.0f, 138.0f);
    return {
        std::clamp(cell.x + std::sin(angle) * radius, -kWorldLimit, kWorldLimit),
        0.0f,
        std::clamp(cell.z + std::cos(angle) * radius, -kWorldLimit, kWorldLimit)};
}

XMFLOAT3 PirateGridWorldPosition(const PirateGrid& pirate)
{
    return pirate.worldPositionInitialized ? pirate.worldPosition : PirateGridSeededWorldPosition(pirate);
}

const char* WeatherBlobTypeName(WeatherBlobType type)
{
    switch (type)
    {
    case WeatherBlobType::RainCloud: return "RAIN CLOUD";
    case WeatherBlobType::StormCloud: return "STORM CLOUD";
    case WeatherBlobType::FogBank: return "FOG BANK";
    case WeatherBlobType::StrongWindZone: return "WIND BELT";
    default: return "WEATHER";
    }
}

WeatherBlob MakeWeatherBlob(
    WeatherBlobType type,
    int gridX,
    int gridZ,
    float offsetX,
    float offsetZ,
    float radius,
    float innerRatio,
    float moveAngle,
    float moveSpeed,
    uint32_t& seed)
{
    WeatherBlob blob{};
    blob.type = type;
    const XMFLOAT3 gridCenter = GridToWorldPosition(gridX, gridZ);
    blob.center = {
        gridCenter.x + offsetX * kWorldGridStep,
        gridCenter.z + offsetZ * kWorldGridStep};
    blob.radius = radius;
    blob.innerRadius = std::clamp(radius * innerRatio, radius * 0.18f, radius * 0.82f);
    blob.velocity = {std::sin(moveAngle) * moveSpeed, std::cos(moveAngle) * moveSpeed};
    const float windAngle = moveAngle + RandomRange(seed, -0.65f, 0.65f);
    blob.windDirection = Normalize2D({std::sin(windAngle), std::cos(windAngle)});

    switch (type)
    {
    case WeatherBlobType::RainCloud:
        blob.rain = 0.58f;
        blob.wind = 0.34f;
        blob.wave = 0.22f;
        blob.fog = 0.18f;
        blob.cloudDarkness = 0.50f;
        blob.lightning = 0.08f;
        blob.storm = 0.18f;
        break;
    case WeatherBlobType::StormCloud:
        blob.rain = 1.00f;
        blob.wind = 0.78f;
        blob.wave = 0.82f;
        blob.fog = 0.34f;
        blob.cloudDarkness = 0.92f;
        blob.lightning = 1.00f;
        blob.storm = 1.00f;
        break;
    case WeatherBlobType::FogBank:
        blob.rain = 0.08f;
        blob.wind = 0.16f;
        blob.wave = 0.06f;
        blob.fog = 0.92f;
        blob.cloudDarkness = 0.30f;
        blob.lightning = 0.0f;
        blob.storm = 0.04f;
        break;
    case WeatherBlobType::StrongWindZone:
        blob.rain = 0.04f;
        blob.wind = 0.92f;
        blob.wave = 0.38f;
        blob.fog = 0.04f;
        blob.cloudDarkness = 0.18f;
        blob.lightning = 0.02f;
        blob.storm = 0.22f;
        break;
    default:
        break;
    }

    blob.matureIntensity = {
        blob.rain,
        blob.wind,
        blob.wave,
        blob.fog,
        blob.cloudDarkness,
        blob.lightning,
        blob.storm};
    blob.matureRadius = blob.radius;
    blob.matureInnerRatio = blob.innerRadius / std::max(blob.radius, 1.0f);
    blob.lifecycleSeed = seed ^ 0x9E3779B9u;

    return blob;
}

std::pair<float, float> WeatherBlobLifecycleDurationRange(WeatherBlobType type)
{
    switch (type)
    {
    case WeatherBlobType::StormCloud: return {300.0f, 420.0f};
    case WeatherBlobType::RainCloud: return {280.0f, 400.0f};
    case WeatherBlobType::FogBank: return {360.0f, 520.0f};
    case WeatherBlobType::StrongWindZone: return {260.0f, 360.0f};
    default: return {320.0f, 440.0f};
    }
}

void ApplyWeatherBlobLifecycleState(WeatherBlob& blob)
{
    constexpr float kBirthEnd = 0.14f;
    constexpr float kGrowthEnd = 0.38f;
    constexpr float kMatureEnd = 0.70f;
    const float life = Clamp01(blob.lifecycleAge / std::max(blob.lifecycleDuration, 0.001f));

    float radiusScale = 1.0f;
    float coreScale = 1.0f;
    float cloudScale = 1.0f;
    float rainScale = 1.0f;
    float windScale = 1.0f;
    float waveScale = 1.0f;
    float fogScale = 1.0f;
    float lightningScale = 1.0f;
    float stormScale = 1.0f;

    if (life < kBirthEnd)
    {
        const float phase = SmoothStep01(life / kBirthEnd);
        blob.lifecyclePhase = WeatherBlobLifecyclePhase::Birth;
        blob.lifecyclePhase01 = phase;
        blob.lifecycleWeight = SmoothStep01(phase) * 0.56f;
        radiusScale = 0.28f + phase * 0.40f;
        coreScale = 0.58f + phase * 0.24f;
        cloudScale = 0.16f + phase * 0.42f;
        rainScale = phase * phase * 0.18f;
        windScale = 0.24f + phase * 0.38f;
        waveScale = 0.18f + phase * 0.30f;
        fogScale = 0.22f + phase * 0.42f;
        lightningScale = 0.0f;
        stormScale = phase * phase * 0.22f;
        blob.boundaryBreakup = 1.35f - phase * 0.52f;
    }
    else if (life < kGrowthEnd)
    {
        const float phase = SmoothStep01((life - kBirthEnd) / (kGrowthEnd - kBirthEnd));
        blob.lifecyclePhase = WeatherBlobLifecyclePhase::Growth;
        blob.lifecyclePhase01 = phase;
        blob.lifecycleWeight = 0.56f + phase * 0.44f;
        radiusScale = 0.68f + phase * 0.32f;
        coreScale = 0.82f + phase * 0.18f;
        cloudScale = 0.58f + phase * 0.42f;
        rainScale = 0.18f + phase * 0.78f;
        windScale = 0.62f + phase * 0.38f;
        waveScale = 0.48f + phase * 0.50f;
        fogScale = 0.64f + phase * 0.36f;
        lightningScale = SmoothStep01((phase - 0.48f) / 0.52f) * 0.72f;
        stormScale = 0.22f + phase * 0.78f;
        blob.boundaryBreakup = 0.83f + phase * 0.17f;
    }
    else if (life < kMatureEnd)
    {
        const float phase = (life - kGrowthEnd) / (kMatureEnd - kGrowthEnd);
        const float breathing = std::sin(phase * XM_2PI) * 0.018f;
        blob.lifecyclePhase = WeatherBlobLifecyclePhase::Mature;
        blob.lifecyclePhase01 = Clamp01(phase);
        blob.lifecycleWeight = 1.0f;
        radiusScale = 1.0f + breathing;
        blob.boundaryBreakup = 1.0f + std::sin(phase * XM_2PI + 1.7f) * 0.06f;
    }
    else
    {
        const float phase = SmoothStep01((life - kMatureEnd) / (1.0f - kMatureEnd));
        blob.lifecyclePhase = WeatherBlobLifecyclePhase::Decay;
        blob.lifecyclePhase01 = phase;
        blob.lifecycleWeight = 1.0f - SmoothStep01(phase);
        // The dying cell spreads while its coherent core collapses. Moisture
        // and cloud mass outlive precipitation, leaving a broken deck instead
        // of making the entire system disappear at once.
        radiusScale = 1.0f + phase * 0.18f;
        coreScale = 1.0f - phase * 0.62f;
        cloudScale = 1.0f - phase * 0.58f;
        rainScale = 1.0f - SmoothStep01(phase / 0.74f);
        windScale = 1.0f - phase * 0.48f;
        waveScale = 1.0f - phase * 0.62f;
        fogScale = 1.0f - phase * 0.36f;
        lightningScale = 1.0f - SmoothStep01(phase / 0.42f);
        stormScale = 1.0f - phase * 0.80f;
        blob.boundaryBreakup = 1.0f + phase * 1.20f;
    }

    blob.radius = std::max(blob.matureRadius * radiusScale, 18.0f);
    const float innerRatio = std::clamp(
        blob.matureInnerRatio * coreScale,
        0.10f,
        0.82f);
    blob.innerRadius = blob.radius * innerRatio;
    blob.rain = Clamp01(blob.matureIntensity.rain * rainScale);
    blob.wind = Clamp01(blob.matureIntensity.wind * windScale);
    blob.wave = Clamp01(blob.matureIntensity.wave * waveScale);
    blob.fog = Clamp01(blob.matureIntensity.fog * fogScale);
    blob.cloudDarkness = Clamp01(blob.matureIntensity.cloudDarkness * cloudScale);
    blob.lightning = Clamp01(blob.matureIntensity.lightning * lightningScale);
    blob.storm = Clamp01(blob.matureIntensity.storm * stormScale);
}

float WeatherBlobMotionLimit(const WeatherBlob& blob)
{
    // Visible presets may change while the underlying seeded systems continue to travel.
    return !blob.questAnchored && g_game.scene==SceneKind::WorldMap && !PirateVoyage::authoredAtmosphere ?
        kVoyageWeatherFieldLimit : kLegacyWeatherFieldLimit;
}
void WrapWeatherBlobCenter(WeatherBlob& blob)
{
    const float limit = WeatherBlobMotionLimit(blob);
    const float span = limit * 2.0f;
    const auto wrap = [limit, span](float value)
    {
        float wrapped = std::fmod(value + limit, span);
        if (wrapped < 0.0f)
        {
            wrapped += span;
        }
        return wrapped - limit;
    };
    blob.center.x = wrap(blob.center.x);
    blob.center.y = wrap(blob.center.y);
}

void RecycleWeatherBlobLifecycle(WeatherBlob& blob, int blobIndex)
{
    ++blob.lifecycleGeneration;
    uint32_t seed = g_game.weatherSeed ^
        (static_cast<uint32_t>(blobIndex) + 1u) * 0x9E3779B9u ^
        (blob.lifecycleGeneration + 1u) * 0x85EBCA6Bu ^
        blob.lifecycleSeed;
    const float limit = WeatherBlobMotionLimit(blob) * 0.94f;
    blob.center = {
        RandomRange(seed, -limit, limit),
        RandomRange(seed, -limit, limit)};

    float radiusMin = 520.0f;
    float radiusMax = 720.0f;
    float innerRatio = 0.32f;
    float speedMin = 1.05f;
    float speedMax = 1.70f;
    switch (blob.type)
    {
    case WeatherBlobType::StormCloud:
        radiusMin = 680.0f;
        radiusMax = 860.0f;
        innerRatio = 0.36f;
        speedMin = 1.65f;
        speedMax = 2.45f;
        break;
    case WeatherBlobType::FogBank:
        radiusMin = 560.0f;
        radiusMax = 760.0f;
        innerRatio = 0.42f;
        speedMin = 0.45f;
        speedMax = 0.82f;
        break;
    case WeatherBlobType::StrongWindZone:
        radiusMin = 620.0f;
        radiusMax = 820.0f;
        innerRatio = 0.30f;
        speedMin = 1.90f;
        speedMax = 2.80f;
        break;
    case WeatherBlobType::RainCloud:
    default:
        break;
    }

    blob.matureRadius = RandomRange(seed, radiusMin, radiusMax);
    blob.matureInnerRatio = innerRatio;
    const float angle = RandomRange(seed, -XM_PI, XM_PI);
    const float speed = RandomRange(seed, speedMin, speedMax) * kWeatherFrontTimeScale;
    blob.velocity = {std::sin(angle) * speed, std::cos(angle) * speed};
    const float windAngle = angle + RandomRange(seed, -0.65f, 0.65f);
    blob.windDirection = Normalize2D({std::sin(windAngle), std::cos(windAngle)});
    const std::pair<float, float> durationRange = WeatherBlobLifecycleDurationRange(blob.type);
    blob.lifecycleDuration = RandomRange(seed, durationRange.first, durationRange.second);
    blob.lifecycleAge = 0.0f;
    blob.lifecycleSeed = seed;
    ApplyWeatherBlobLifecycleState(blob);
    WrapWeatherBlobCenter(blob);
}

XMFLOAT2 WeatherBlobWrappedDelta(const WeatherBlob& blob, const XMFLOAT2& worldXZ)
{
    const float limit = g_game.weatherFieldWide && !blob.questAnchored ? kVoyageWeatherFieldLimit : kLegacyWeatherFieldLimit;
    const float span = limit * 2.0f;
    const auto nearestDelta = [span](float value)
    {
        float wrapped = std::fmod(value + span * 0.5f, span);
        if (wrapped < 0.0f)
        {
            wrapped += span;
        }
        return wrapped - span * 0.5f;
    };
    return {
        nearestDelta(worldXZ.x - blob.center.x),
        nearestDelta(worldXZ.y - blob.center.y)};
}

struct WeatherBlobShapeSample
{
    float weight = 0.0f;
    float coreWeight = 0.0f;
    float worldDistance = 0.0f;
    float rainWeight = 0.0f;
};

// Prepared only for one synchronous weather-field rebuild, never across frames.
struct WeatherBlobShapeParameters
{
    XMFLOAT2 direction{}, crossDirection{};
    float frontScale, tailScale, lateralScale;
    float boundaryNoise, frontSharpness, salt, innerRatio, typeWeight;
    bool rainFront;
};

WeatherBlobShapeParameters PrepareWeatherBlobShape(const WeatherBlob& blob)
{
    const XMFLOAT2 motionDirection = Normalize2D(blob.velocity, blob.windDirection);
    const XMFLOAT2 shapeDirection = Normalize2D({
        motionDirection.x * 0.72f + blob.windDirection.x * 0.28f,
        motionDirection.y * 0.72f + blob.windDirection.y * 0.28f}, motionDirection);
    float frontLength = 0.94f;
    float tailLength = 1.24f;
    float halfWidth = 0.84f;
    float boundaryNoise = 0.16f;
    float frontSharpness = 1.14f;
    switch (blob.type)
    {
    case WeatherBlobType::StormCloud:
        frontLength = 0.82f;
        tailLength = 1.38f;
        halfWidth = 0.76f;
        boundaryNoise = 0.14f;
        frontSharpness = 1.42f;
        break;
    case WeatherBlobType::RainCloud:
        frontLength = 0.92f;
        tailLength = 1.26f;
        halfWidth = 0.82f;
        boundaryNoise = 0.18f;
        frontSharpness = 1.24f;
        break;
    case WeatherBlobType::FogBank:
        frontLength = 1.08f;
        tailLength = 1.22f;
        halfWidth = 1.08f;
        boundaryNoise = 0.22f;
        frontSharpness = 0.92f;
        break;
    case WeatherBlobType::StrongWindZone:
        frontLength = 0.86f;
        tailLength = 1.58f;
        halfWidth = 0.58f;
        boundaryNoise = 0.12f;
        frontSharpness = 1.18f;
        break;
    default:
        break;
    }

    // Rain systems carry an elongated moist shield and a shorter advancing
    // face. Keep storm objectives, photo skies and authored weather at their
    // recorded scales. The AUTO contribution still fades with the preset mix.
    const bool rainFront = (blob.type == WeatherBlobType::RainCloud || blob.type == WeatherBlobType::StormCloud) &&
        !blob.questAnchored && g_game.scene == SceneKind::WorldMap && !g_game.debugWeatherManual &&
        !PirateVoyage::authoredAtmosphere && !FeatherWeather::Active() && g_game.debugWeatherPresetWeights[0] > 0.f;
    if (rainFront)
    {
        const bool squall = blob.type == WeatherBlobType::StormCloud;
        // Spread the lifting front across the wind and leave a longer,
        // moist wake behind it. The lifecycle still supplies the actual
        // radius and strength of an emerging or dissipating system.
        frontLength = squall ? 1.76f : 1.86f;
        tailLength = squall ? 2.80f : 2.90f;
        halfWidth = squall ? 2.88f : 2.68f;
        // Wrapped coordinates choose the closest copy of the cell. Keep even
        // the spreading edge of a dying front inside half the world period.
        const float distortion = boundaryNoise * std::clamp(blob.boundaryBreakup, .45f, 2.40f);
        const float halfPeriod = kWorldLimit + kWorldGridStep * 1.65f;
        const float maxScale = (halfPeriod - 1.f) / std::max(1.f, blob.radius * (1.f + distortion));
        frontLength = std::min(frontLength, maxScale);
        tailLength = std::min(tailLength, maxScale);
        halfWidth = std::min(halfWidth, maxScale);
    }
    return {
        shapeDirection, {shapeDirection.y, -shapeDirection.x},
        blob.radius * frontLength, blob.radius * tailLength, blob.radius * halfWidth,
        boundaryNoise * std::clamp(blob.boundaryBreakup, 0.45f, 2.40f), frontSharpness,
        blob.radius * 0.0071f + blob.windDirection.x * 3.7f + blob.windDirection.y * 5.3f,
        Clamp01(blob.innerRadius / std::max(blob.radius, 1.0f)),
        blob.questAnchored ? 1.0f : (blob.type == WeatherBlobType::StormCloud ? 0.82f : 1.0f), rainFront};
}

WeatherBlobShapeSample SampleWeatherBlobShapeDelta(
    const WeatherBlob& blob, const XMFLOAT2& delta, const WeatherBlobShapeParameters& parameters)
{
    const float along = delta.x * parameters.direction.x + delta.y * parameters.direction.y;
    const float across = delta.x * parameters.crossDirection.x + delta.y * parameters.crossDirection.y;
    const float longitudinalScale = along >= 0.0f ? parameters.frontScale : parameters.tailScale;
    const float lateralScale = parameters.lateralScale;
    const float localAlong = along / std::max(longitudinalScale, 1.0f);
    const float localAcross = across / std::max(lateralScale, 1.0f);
    float shapedDistance = std::sqrt(localAlong * localAlong + localAcross * localAcross);

    // Stable low-frequency distortion in weather-local space. Two oblique
    // waves avoid the scalloped edge of a single radial sine.
    const float salt = parameters.salt;
    const float noiseA = std::sin(localAlong * 5.2f + localAcross * 3.1f + salt);
    const float noiseB = std::sin(localAlong * -2.7f + localAcross * 6.4f - salt * 1.37f);
    const float edgeScale = std::max(0.64f, 1.0f + (noiseA * 0.62f + noiseB * 0.38f) * parameters.boundaryNoise);
    shapedDistance /= edgeScale;

    const float innerRatio = parameters.innerRatio;
    const float edgeT = Clamp01((shapedDistance - innerRatio) / std::max(0.08f, 1.0f - innerRatio));
    float weight = 1.0f - SmoothStep01(edgeT);
    if (parameters.rainFront)
    {
        const float forward = SmoothStep01((localAlong + .22f) / .44f);
        weight = std::pow(Clamp01(weight), .88f + (parameters.frontSharpness-.88f)*forward);
    }
    else if (along >= 0.0f)
    {
        weight = std::pow(Clamp01(weight), parameters.frontSharpness);
    }
    else
    {
        weight = std::pow(Clamp01(weight), 0.88f);
    }

    WeatherBlobShapeSample sample;
    const float typeWeight = parameters.typeWeight;
    sample.weight = Clamp01(weight * typeWeight * blob.lifecycleWeight);
    sample.coreWeight = Clamp01(
        (1.0f - shapedDistance / std::max(innerRatio, 0.08f)) *
        typeWeight * blob.lifecycleWeight);
    sample.worldDistance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
    sample.rainWeight = sample.weight;
    if (parameters.rainFront && weight > 0.0f)
    {
        // Bent bands of ascending air leave rain shafts and quieter pockets
        // inside one connected shield. The two existing local waves move
        // with the system. The trailing edge loses lift before losing cloud.
        const float band = 1.0f - 2.0f * noiseB * noiseB;
        const float shaft = SmoothStep01(.52f + .48f * band + .19f * noiseA);
        const float leading = SmoothStep01((localAlong + .70f) / 1.04f);
        // A broad, bowed line of lift connects the stronger rain shafts.
        // It stays inside the cloud shield and moves with its weather cell.
        const float frontOffset = localAlong - (.04f + .18f * noiseA);
        const float frontalLift = 1.f - SmoothStep01((std::abs(frontOffset) - .16f) / .63f);
        const float release = .48f + .52f * shaft + .32f * frontalLift + .10f * leading;
        sample.rainWeight = Clamp01(sample.weight * release);
    }
    return sample;
}

WeatherBlobShapeSample SampleWeatherBlobShape(
    const WeatherBlob& blob, const XMFLOAT2& worldXZ, const WeatherBlobShapeParameters& parameters)
{
    return SampleWeatherBlobShapeDelta(blob, WeatherBlobWrappedDelta(blob, worldXZ), parameters);
}

WeatherBlobShapeSample SampleWeatherBlobShape(const WeatherBlob& blob, const XMFLOAT2& worldXZ)
{
    return SampleWeatherBlobShape(blob, worldXZ, PrepareWeatherBlobShape(blob));
}

float WeatherBlobWeightAt(const WeatherBlob& blob, const XMFLOAT2& worldXZ)
{
    return SampleWeatherBlobShape(blob, worldXZ).weight;
}

WeatherBlend SampleWeatherBlobsAt(const XMFLOAT2& worldXZ)
{
    WeatherBlend blend{};
    float remainingCoverage = 1.0f;
    float remainingWeather = 1.0f;
    float scalarWeight = 0.0f;
    float rainSum = 0.0f;
    float waveSum = 0.0f;
    float fogSum = 0.0f;
    float cloudDarknessSum = 0.0f;
    WeatherBlobIntensityProfile anchoredMinimum{};
    XMFLOAT2 windVectorSum{0.0f, 0.0f};
    for (int i = 0; i < g_game.weatherBlobCount && i < kMaxWeatherBlobs; ++i)
    {
        const WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(i)];
        const WeatherBlobShapeSample shape = SampleWeatherBlobShape(blob, worldXZ);
        const float weight = shape.weight;
        if (weight <= 0.0001f)
        {
            continue;
        }

        const float coreWeight = shape.coreWeight;
        const float visualCoverage = Clamp01(weight * (0.42f + blob.cloudDarkness * 0.58f));
        remainingCoverage *= 1.0f - visualCoverage;
        remainingWeather *= 1.0f - weight;
        blend.coreWeight = std::max(blend.coreWeight, coreWeight);
        scalarWeight += weight;
        rainSum += blob.rain * shape.rainWeight;
        waveSum += blob.wave * weight;
        fogSum += blob.fog * weight;
        cloudDarknessSum += blob.cloudDarkness * weight;
        windVectorSum.x += blob.windDirection.x * blob.wind * weight;
        windVectorSum.y += blob.windDirection.y * blob.wind * weight;
        if (blob.questAnchored)
        {
            anchoredMinimum.rain = std::max(anchoredMinimum.rain, blob.rain * weight);
            anchoredMinimum.wind = std::max(anchoredMinimum.wind, blob.wind * weight);
            anchoredMinimum.wave = std::max(anchoredMinimum.wave, blob.wave * weight);
            anchoredMinimum.fog = std::max(anchoredMinimum.fog, blob.fog * weight);
            anchoredMinimum.cloudDarkness = std::max(
                anchoredMinimum.cloudDarkness,
                blob.cloudDarkness * weight);
            anchoredMinimum.lightning = std::max(
                anchoredMinimum.lightning,
                blob.lightning * weight);
            anchoredMinimum.storm = std::max(anchoredMinimum.storm, blob.storm * weight);
        }

        // Storm and lightning describe coherent cells, not additive material.
        // The strongest overlapping core wins instead of two rain bands
        // manufacturing a full thunderstorm between them.
        blend.storm = std::max(blend.storm, blob.storm * shape.rainWeight);
        blend.lightning = std::max(blend.lightning, blob.lightning * shape.rainWeight);

        if (weight > blend.dominantWeight)
        {
            blend.dominantWeight = weight;
            blend.dominantIndex = i;
            blend.dominantType = blob.type;
            blend.dominantDistance = shape.worldDistance;
        }
    }

    blend.weight = Clamp01(1.0f - remainingCoverage);
    const float weatherEnvelope = Clamp01(1.0f - remainingWeather);
    if (scalarWeight > 0.0001f)
    {
        const float inverseWeight = 1.0f / scalarWeight;
        blend.rain = Clamp01(rainSum * inverseWeight * weatherEnvelope);
        blend.wave = Clamp01(waveSum * inverseWeight * weatherEnvelope);
        blend.fog = Clamp01(fogSum * inverseWeight * weatherEnvelope);
        blend.cloudDarkness = Clamp01(cloudDarknessSum * inverseWeight * weatherEnvelope);

        const float windVectorLength = std::sqrt(
            windVectorSum.x * windVectorSum.x +
            windVectorSum.y * windVectorSum.y);
        blend.wind = Clamp01(windVectorLength * inverseWeight * weatherEnvelope);
        blend.windDirection = windVectorLength > 0.0001f
            ? XMFLOAT2{windVectorSum.x / windVectorLength, windVectorSum.y / windVectorLength}
            : XMFLOAT2{0.0f, 1.0f};
    }
    else
    {
        blend.windDirection = {0.0f, 1.0f};
    }
    blend.rain = std::max(blend.rain, anchoredMinimum.rain);
    blend.wind = std::max(blend.wind, anchoredMinimum.wind);
    blend.wave = std::max(blend.wave, anchoredMinimum.wave);
    blend.fog = std::max(blend.fog, anchoredMinimum.fog);
    blend.cloudDarkness = std::max(
        blend.cloudDarkness,
        anchoredMinimum.cloudDarkness);
    blend.lightning = std::max(blend.lightning, anchoredMinimum.lightning);
    blend.storm = std::max(blend.storm, anchoredMinimum.storm);
    return blend;
}

WeatherBlend SampleWeatherBlobsAt(const XMFLOAT3& worldPosition)
{
    return SampleWeatherBlobsAt({worldPosition.x, worldPosition.z});
}

float WeatherFieldWorldLimit()
{
    // This describes the grid actually published to both CPU and GPU consumers.
    return g_game.weatherFieldWide ? kVoyageWeatherFieldLimit : kLegacyWeatherFieldLimit;
}

bool WantsWideWeatherField()
{
    return g_game.scene==SceneKind::WorldMap && !PirateVoyage::authoredAtmosphere &&
        !FeatherWeather::Active() && !g_game.debugWeatherManual && g_game.debugWeatherPresetWeights[0]>0.f;
}

float WeatherFieldRefreshInterval()
{
    if(!g_game.weatherFieldWide || g_game.debugWeatherPresetWeights[0]!=1.f ||
        g_game.debugWeatherPresetTransitionAlpha<1.f)return kWeatherFieldUpdateInterval;
    // A local quest can fade in the normal atlas without moving the other weather systems.
    for(int i=0;i<g_game.weatherBlobCount;++i)
        if(g_game.weatherBlobs[i].questAnchored)return kWeatherFieldUpdateInterval;
    return kVoyageWeatherFieldUpdateInterval;
}

float WrapWeatherFieldCoordinate(float value)
{
    const float limit = WeatherFieldWorldLimit();
    const float span = limit * 2.0f;
    float wrapped = std::fmod(value + limit, span);
    if (wrapped < 0.0f)
    {
        wrapped += span;
    }
    return wrapped - limit;
}

float DebugWeatherPresetWeight(int preset)
{
    if (preset < 0 || preset >= kDebugWeatherPresetCount)
    {
        return 0.0f;
    }
    return Clamp01(g_game.debugWeatherPresetWeights[static_cast<size_t>(preset)]);
}

// The source overload also supports value-owned weather snapshots: template
// consumers must not consult the live global state behind a captured frame.
template<class State>
float DebugRainTestPresetWeightForState(const State& state)
{
    if (state.debugWeatherManual) return 0.0f;
    float weight = 0.0f;
    for (int preset = 10; preset <= 12; ++preset)
        weight += Clamp01(state.debugWeatherPresetWeights[static_cast<size_t>(preset)]);
    return Clamp01(weight);
}

float DebugRainTestPresetWeight()
{
    return DebugRainTestPresetWeightForState(g_game);
}

WeatherFieldSample DebugWeatherPresetFieldSample(int preset)
{
    switch (preset)
    {
    case 1: return {0.00f, 0.18f, 0.01f, 0.06f}; // CLEAR: cloud-free noon
    case 2:
        // The photo layer carries the high ice. The low weather field must be clear
        // for sunlight, cloud shadows, rain eligibility and water reflections.
        if (FeatherWeather::Active()) return {0.0f, 0.18f, 0.0f, 0.06f};
        return {0.24f, 0.30f, 0.02f, 0.12f}; // low-sun scattered cloud
    case 3: return {0.14f, 0.22f, 0.01f, 0.08f}; // clear night with a few clouds
    // Sustained rain owns a broad, moisture-heavy overhead Deck. Keep
    // convection below the storm regime so the canopy does not become a
    // thunder tower or reach the authored lightning-event threshold.
    case 4: return {0.82f, 0.98f, 0.20f, 0.42f};
    case 5: return {0.30f, 0.98f, 0.01f, 0.03f}; // calm dawn fog, no release energy
    case 6: return {0.99f, 0.98f, 1.00f, 1.00f}; // midday storm and heavy rain
    case 7: return {0.58f, 0.46f, 0.32f, 0.78f}; // dry, windy night storm
    case 8: return {0.46f, 0.36f, 0.00f, 0.18f}; // bright midday, separated fair-weather cumulus
    case 9: return {0.94f, 0.94f, 0.08f, 0.18f}; // broad humid daytime ceiling, no rain/storm energy
    // Rain inspection is independent of convective storm energy. Explicit
    // rain/fog channels also feed the post shader's existing packed controls.
    case 10: return {0.70f, 0.98f, 0.0f, 0.0f, 0.20f, 0.04f};
    case 11: return {0.88f, 0.98f, 0.0f, 0.0f, 0.65f, 0.06f};
    case 12: return {0.98f, 0.98f, 0.0f, 0.0f, 1.00f, 0.10f};
    default: return {};
    }
}

CloudState ResolveCloudState(const WeatherFieldSample& weather);
RainState ResolveRainState(const WeatherFieldSample& weather, const CloudState& cloud);
FogState ResolveFogState(const WeatherFieldSample& weather);

// All 128 rows and columns use the identical wrapped coordinate and blob state
// for one synchronous rebuild. Values stored here are the original float results.
struct WeatherFieldGridInputs
{
    std::array<float,kWeatherFieldResolution> coordinate;
    std::array<std::array<XMFLOAT2,kWeatherFieldResolution>,kMaxWeatherBlobs> delta;
    std::array<float,kMaxWeatherBlobs> outerRadius;
    bool pureAuto;

    void Prepare(float limit, float span, const std::array<WeatherBlobShapeParameters,kMaxWeatherBlobs>& shapes)
    {
        pureAuto = !g_game.debugWeatherManual && DebugWeatherPresetWeight(0) == 1.f &&
            DebugRainTestPresetWeight() == 0.f;
        for(int p=1; pureAuto && p<kDebugWeatherPresetCount; ++p) {
            const float w=DebugWeatherPresetWeight(p);
            pureAuto = w == 0.f && !std::signbit(w);
        }
        for(int n=0;n<kWeatherFieldResolution;++n)
            coordinate[n]=WrapWeatherFieldCoordinate(
                -limit + (static_cast<float>(n)+.5f)*span/static_cast<float>(kWeatherFieldResolution));
        for(int i=0;i<g_game.weatherBlobCount && i<kMaxWeatherBlobs;++i) {
            const auto& b=g_game.weatherBlobs[i];
            const auto& p=shapes[i];
            outerRadius[i]=std::numeric_limits<float>::infinity();
            const float lengthSquared=p.direction.x*p.direction.x+p.direction.y*p.direction.y;
            // The along/across basis is orthogonal. Edge displacement never exceeds
            // 1+|boundaryNoise|. The inner edge can exceed 1 when its .08 floor applies.
            // Admit controlled finite inputs only. The 2% guard exceeds the permitted
            // basis length error and all float rounding in this normalized range.
            if(std::isfinite(b.center.x) && std::isfinite(b.center.y) &&
                lengthSquared>=.99f && lengthSquared<=1.01f &&
                p.crossDirection.x==p.direction.y && p.crossDirection.y==-p.direction.x &&
                std::isfinite(b.lifecycleWeight) && b.lifecycleWeight>=0.f && b.lifecycleWeight<=2.f &&
                std::isfinite(p.typeWeight) && p.typeWeight>=0.f && p.typeWeight<=2.f &&
                std::isfinite(p.salt) && std::abs(p.salt)<1.e7f &&
                p.innerRatio>=0.f && p.innerRatio<=1.f && std::abs(p.boundaryNoise)<=1.f &&
                p.frontSharpness>=.1f && p.frontSharpness<=4.f &&
                p.frontScale>=0.f && p.frontScale<=1.e6f && p.tailScale>=0.f && p.tailScale<=1.e6f &&
                p.lateralScale>=0.f && p.lateralScale<=1.e6f) {
                const float extent=std::max({1.f,p.frontScale,p.tailScale,p.lateralScale});
                const float fullEdge=p.innerRatio+std::max(.08f,1.f-p.innerRatio);
                outerRadius[i]=extent*(1.f+std::abs(p.boundaryNoise))*fullEdge*1.02f+1.f;
            }
            for(int n=0;n<kWeatherFieldResolution;++n)
                delta[i][n]=WeatherBlobWrappedDelta(b,{coordinate[n],coordinate[n]});
        }
    }
};

WeatherFieldSample SampleWeatherFieldSourceAt(
    const XMFLOAT2& worldXZ,
    const std::array<WeatherBlobShapeParameters, kMaxWeatherBlobs>& blobShapes,
    const WeatherFieldGridInputs* grid=nullptr, int column=0, int row=0)
{
    const float clock = GameClockSeconds();
    const float seedPhase = static_cast<float>(g_game.weatherSeed & 0xffffu) * 0.000091f;
    const float x = grid ? grid->coordinate[column] : WrapWeatherFieldCoordinate(worldXZ.x);
    const float z = grid ? grid->coordinate[row] : WrapWeatherFieldCoordinate(worldXZ.y);

    // Two broad, slowly moving waves are the climate scale. Their wavelengths
    // are deliberately much larger than a cloud edge; this field must never
    // become a second morphology/noise texture.
    const float climateA = std::sin(x * 0.00043f + z * 0.00027f + clock * 0.000013f + seedPhase);
    const float climateB = std::sin(x * -0.00021f + z * 0.00049f - clock * 0.000009f - seedPhase * 1.31f);
    const float climate = Clamp01(0.5f + climateA * 0.31f + climateB * 0.19f);
    WeatherFieldSample sample{};
    sample.coverage = 0.07f + climate * 0.22f;
    sample.moisture = 0.14f + climate * 0.28f;
    sample.convection = Clamp01((climate - 0.70f) * 0.12f);
    sample.instability = 0.05f + Clamp01(0.5f + climateA * 0.5f) * 0.09f;
    float strongestConvectiveCell = 0.0f;
    float secondConvectiveCell = 0.0f;
    // Weather-cell scale is authored by the existing moving blobs. Channel
    // union preserves coherent cells without additive overlap inventing a new
    // storm between them.
    for (int i = 0; i < g_game.weatherBlobCount && i < kMaxWeatherBlobs; ++i)
    {
        const WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(i)];
        WeatherBlobShapeSample shape;
        if(grid) {
            const XMFLOAT2 delta{grid->delta[i][column].x,grid->delta[i][row].y};
            const float radius=grid->outerRadius[i];
            if(std::abs(delta.x)>radius || std::abs(delta.y)>radius) continue;
            shape=SampleWeatherBlobShapeDelta(blob,delta,blobShapes[i]);
        } else {
            shape=SampleWeatherBlobShape(blob,{x,z},blobShapes[i]);
        }
        const float weight=shape.weight;
        if (weight <= 0.0001f)
        {
            continue;
        }

        const float cellCoverage = Clamp01((0.30f + blob.cloudDarkness * 0.70f) * weight);
        const float waterWeight = blobShapes[i].rainFront ? .61f*weight + .39f*shape.rainWeight : weight;
        const float storedWater = blob.rain * (blobShapes[i].rainFront ? .76f : .62f) +
            blob.fog * .48f + blob.cloudDarkness * .38f;
        const float cellMoisture = Clamp01(storedWater * waterWeight);
        const float cellConvection = Clamp01((blob.storm * 0.78f + blob.lightning * 0.42f) * shape.rainWeight);
        // Wind zones enter the authoritative field as instability/energy;
        // downstream ocean and sail consumers never need the blob itself.
        const float cellInstability = Clamp01((blob.storm * 0.58f + blob.wind * 0.55f + blob.rain * 0.22f) * weight);
        sample.coverage = 1.0f - (1.0f - sample.coverage) * (1.0f - cellCoverage);
        sample.moisture = 1.0f - (1.0f - sample.moisture) * (1.0f - cellMoisture);
        sample.convection = std::max(sample.convection, cellConvection);
        sample.instability = std::max(sample.instability, cellInstability);
        const float interactionCandidate = cellConvection *
            SmoothStep01((cellMoisture - 0.18f) / 0.52f);
        if (interactionCandidate > strongestConvectiveCell)
        {
            secondConvectiveCell = strongestConvectiveCell;
            strongestConvectiveCell = interactionCandidate;
        }
        else if (interactionCandidate > secondConvectiveCell)
        {
            secondConvectiveCell = interactionCandidate;
        }
    }

    // Two genuinely convective, moist cells may reinforce their shared edge.
    // Requiring a strong second contribution prevents overlapping fog, wind or
    // ordinary rain cells from manufacturing a thunderstorm between them.
    const float cellInteraction = secondConvectiveCell *
        SmoothStep01((secondConvectiveCell - 0.10f) / 0.42f);
    sample.convection = std::max(
        sample.convection,
        Clamp01(strongestConvectiveCell + cellInteraction * 0.20f));
    sample.instability = std::max(
        sample.instability,
        Clamp01(strongestConvectiveCell * 0.72f + cellInteraction * 0.16f));
    // Give the bay a cool, stable marine layer. Resolve the same four
    // channels on the CPU and GPU. Precipitation stays below the release
    // threshold until the relic has left the altar.
    if(PiratePrologue::Active() && !g_game.debugWeatherManual){
        using namespace PiratePrologue::Anchorage;
        const float w=local(worldXZ.x,worldXZ.y);
        if(w>0.f){
            const float haze=mist(),shower=rain();
            const float band=std::sin(worldXZ.x*.0075f+.0048f*(worldXZ.y-420.f));
            const auto fade=[&](float& v,float next){v+=(next-v)*w;};
            fade(sample.coverage,.902f+.018f*band+.045f*shower);
            fade(sample.moisture,.704f+.007f*band+.136f*haze+.079f*shower);
            fade(sample.convection,.035f+.169f*shower);
            fade(sample.instability,.092f+.201f*shower);
        }
    }

    if (g_game.debugWeatherManual)
    {
        // Manual CLOUD is the authoritative regional amount. Using max()
        // preserved the automatic .07-.29 climate floor, so CLOUD=0 still
        // rendered a full background cloud field and 35/41% diverged sharply.
        // Keep rain/fog/storm as independent controls below.
        sample.coverage = Clamp01(g_game.debugWeatherCloudCover);
        // Rain needs release energy; feeding moisture alone instead made the
        // Rain slider produce calm ground fog. Do not retain AUTO cell floors.
        sample.moisture = std::max({Clamp01(g_game.debugWeatherMoisture),
            Clamp01(g_game.debugWeatherRain)*.98f,Clamp01(g_game.debugWeatherFog)*.98f});
        sample.convection = Clamp01(std::max(g_game.debugWeatherStorm,g_game.debugWeatherRain*.30f));
        sample.instability = Clamp01(std::max(g_game.debugWeatherStorm*.72f,g_game.debugWeatherRain*.58f)+
            g_game.debugWeatherWind*.08f*(1.0f-Clamp01(g_game.debugWeatherFog)));
        // Match the post shader's 0.1-percent encoding. Manual rain/fog are
        // independent inspection effects, not a second automatic weather law.
        sample.manualRain = std::round(Clamp01(g_game.debugWeatherRain)*1000.0f)*.001f;
        sample.manualFog = std::round(Clamp01(g_game.debugWeatherFog)*1000.0f)*.001f;
    }
    sample.coverage = Clamp01(sample.coverage);
    sample.moisture = Clamp01(sample.moisture);
    sample.convection = Clamp01(sample.convection);
    sample.instability = Clamp01(sample.instability);

    // Preset selection is a target, not a discontinuous replacement. Blend the
    // spatial AUTO field and all authored profiles with one normalized weight
    // vector so cloud, rain, fog, wind and ocean consumers cross the same
    // intermediate Weather Field. A new selection can interrupt an in-flight
    // transition without jumping back to an older preset.
    if (grid && grid->pureAuto) {
        // All 12 finite authored profiles add +0 to the existing AUTO channels.
        // Add the zero once to retain even the original signed-zero behavior.
        sample.coverage=Clamp01(sample.coverage+0.f);
        sample.moisture=Clamp01(sample.moisture+0.f);
        sample.convection=Clamp01(sample.convection+0.f);
        sample.instability=Clamp01(sample.instability+0.f);
        return sample;
    }
    if (!g_game.debugWeatherManual)
    {
        const float rainTestWeight = DebugRainTestPresetWeight();
        float authoredRain = 0.0f, authoredFog = 0.0f;
        WeatherFieldSample blended{
            sample.coverage * DebugWeatherPresetWeight(0),
            sample.moisture * DebugWeatherPresetWeight(0),
            sample.convection * DebugWeatherPresetWeight(0),
            sample.instability * DebugWeatherPresetWeight(0)};
        for (int preset = 1; preset < kDebugWeatherPresetCount; ++preset)
        {
            const float weight = DebugWeatherPresetWeight(preset);
            const WeatherFieldSample profile = DebugWeatherPresetFieldSample(preset);
            blended.coverage += profile.coverage * weight;
            blended.moisture += profile.moisture * weight;
            blended.convection += profile.convection * weight;
            blended.instability += profile.instability * weight;
            if (profile.manualRain >= 0.0f && profile.manualFog >= 0.0f)
            {
                authoredRain += profile.manualRain * weight;
                authoredFog += profile.manualFog * weight;
            }
        }
        sample = {
            Clamp01(blended.coverage),
            Clamp01(blended.moisture),
            Clamp01(blended.convection),
            Clamp01(blended.instability)};
        if (rainTestWeight > 0.0f)
        {
            const float ordinaryRain = ResolveRainState(sample, ResolveCloudState(sample)).precipitation;
            const float ordinaryFog = ResolveFogState(sample).nearSurfaceDensity;
            // Preserve both authored channels instead of dropping them when
            // constructing the blended four-channel field. Quantization is
            // shared with the post control packing; complete test profiles
            // resolve exactly to 20/65/100 percent rain and their low fog.
            sample.manualRain = std::round(Clamp01(ordinaryRain * (1.0f - rainTestWeight) +
                authoredRain) * 1000.0f) * 0.001f;
            sample.manualFog = std::round(Clamp01(ordinaryFog * (1.0f - rainTestWeight) +
                authoredFog) * 1000.0f) * 0.001f;
        }
    }
    return sample;
}

CloudState ResolveCloudState(const WeatherFieldSample& weather)
{
    CloudState cloud{};
    // Coverage and moisture are consumed exactly once here. Later morphology
    // generators receive cloudMass and may only distribute it.
    const WeatherResolveParams& p = kWeatherResolveParams;
    cloud.cloudMass = Clamp01(weather.coverage * (p.cloudMassDry + weather.moisture * p.cloudMassMoist));
    cloud.baseHeight = 52.0f - weather.moisture * 18.0f;
    cloud.deckThickness = 18.0f + weather.moisture * 34.0f;
    cloud.towerTop = cloud.baseHeight + 38.0f + weather.convection * 128.0f;
    cloud.density = Clamp01(0.28f + cloud.cloudMass * 0.72f);
    cloud.erosion = Clamp01(0.68f - weather.moisture * 0.42f + weather.instability * 0.18f);

    cloud.regime.convection = Clamp01(weather.convection * (p.convectionBase + weather.instability * p.convectionInstability));
    const float deckHumidity = SmoothStep01((weather.moisture - p.deckMoistureGate) /
        std::max(0.0001f, 1.0f - p.deckMoistureGate));
    cloud.regime.deck = Clamp01((weather.moisture * p.deckMoisture + weather.coverage * p.deckCoverage) *
        deckHumidity -
        cloud.regime.convection * p.deckConvectionSuppression);
    cloud.regime.cumulus = Clamp01(p.cumulusBase - cloud.regime.deck * p.cumulusDeckSuppression +
        weather.instability * p.cumulusInstability);
    const float total = std::max(0.0001f, cloud.regime.cumulus + cloud.regime.deck + cloud.regime.convection);
    cloud.regime.cumulus /= total;
    cloud.regime.deck /= total;
    cloud.regime.convection /= total;
    return cloud;
}

HighCloudState ResolveHighCloudState(const WeatherFieldSample& weather)
{
    HighCloudState high{};
    // Moisture supplies the thin ice-cloud mass while instability and broad
    // coverage describe the approaching upper-level system. A small
    // non-convective contribution keeps fair-weather cirrus possible without
    // coupling it to the low-cloud density budget.
    const float precursor = Clamp01(
        weather.moisture * 0.42f +
        weather.instability * 0.34f +
        (1.0f - weather.convection) * 0.12f +
        weather.coverage * 0.12f);
    // Zero authoritative cloud cover means no cirrus either; fade continuously
    // so preset transitions and weather-field interpolation do not pop.
    high.amount = SmoothStep01((precursor - 0.08f) / 0.62f) *
        SmoothStep01(weather.coverage / 0.12f);
    high.veil = high.amount * Clamp01(weather.moisture * 0.62f + weather.coverage * 0.38f);
    high.filament = high.amount * (1.0f - high.veil * 0.38f) *
        (0.58f + weather.instability * 0.42f);
    high.sunsetResponse = high.amount * Clamp01(
        0.56f + weather.instability * 0.24f + weather.moisture * 0.20f);
    return high;
}

RainState ResolveRainState(const WeatherFieldSample& weather, const CloudState& cloud)
{
    RainState rain{};
    const WeatherResolveParams& p = kWeatherResolveParams;
    const float moistureStorage = SmoothStep01(
        (weather.moisture - p.condensateMoistureLow) /
        std::max(p.condensateMoistureHigh - p.condensateMoistureLow, 0.001f));
    const float condensate = cloud.cloudMass * moistureStorage;
    const float deepRelease =
        SmoothStep01((weather.instability - p.rainInstabilityLow) /
            std::max(p.rainInstabilityHigh - p.rainInstabilityLow, 0.001f)) * 0.45f +
        SmoothStep01((weather.convection - p.rainConvectionLow) /
            std::max(p.rainConvectionHigh - p.rainConvectionLow, 0.001f)) * 0.55f;
    const float stratiformRelease =
        SmoothStep01((weather.moisture - p.stratiformMoistureLow) /
            std::max(p.stratiformMoistureHigh - p.stratiformMoistureLow, 0.001f)) *
        SmoothStep01((weather.instability - p.stratiformInstabilityLow) /
            std::max(p.stratiformInstabilityHigh - p.stratiformInstabilityLow, 0.001f)) * 0.28f;
    const float precipitationReadiness = Clamp01(deepRelease + stratiformRelease);
    rain.condensate = condensate;
    rain.precipitationReadiness = precipitationReadiness;
    rain.precipitation = Clamp01(condensate * precipitationReadiness * (0.55f + weather.coverage * 0.45f));
    if (weather.manualRain >= 0.0f) rain.precipitation = Clamp01(weather.manualRain);
    rain.curtainDensity = Clamp01(rain.precipitation * (0.68f + weather.moisture * 0.32f));
    rain.visibilityLoss = Clamp01(rain.curtainDensity * 0.74f + cloud.cloudMass * 0.12f);
    rain.lightningEligibility = Clamp01(weather.convection * weather.instability * moistureStorage);
    return rain;
}

FogState ResolveFogState(const WeatherFieldSample& weather)
{
    const WeatherResolveParams& p = kWeatherResolveParams;
    FogState fog{};
    const float moisture = SmoothStep01(
        (weather.moisture - p.fogMoistureLow) /
        std::max(p.fogMoistureHigh - p.fogMoistureLow, 0.001f));
    const float calm = Clamp01(1.0f - weather.convection * p.fogConvectionSuppression -
        weather.instability * p.fogInstabilitySuppression);
    const float coveragePenalty = SmoothStep01(
        (weather.coverage - p.fogCoverageLow) /
        std::max(p.fogCoverageHigh - p.fogCoverageLow, 0.001f)) * p.fogCoverageSuppression;
    fog.potential = Clamp01(moisture * calm * (1.0f - coveragePenalty));
    fog.nearSurfaceDensity = Clamp01(fog.potential * (0.55f + weather.moisture * 0.45f));
    if (weather.manualFog >= 0.0f) fog.potential = fog.nearSurfaceDensity = Clamp01(weather.manualFog);
    fog.visibilityLoss = Clamp01(fog.nearSurfaceDensity * 0.82f);
    return fog;
}

LightingState ResolveLightingState(const WeatherFieldSample& weather, const CloudState& cloud, const RainState& rain)
{
    LightingState lighting{};
    lighting.cloudShadow = Clamp01(cloud.cloudMass * (0.52f + weather.moisture * 0.34f + weather.convection * 0.14f));
    lighting.sunTransmittance = Clamp01(1.0f - lighting.cloudShadow * 0.88f - rain.precipitation * 0.12f);
    lighting.ambientSuppression = Clamp01(lighting.cloudShadow * 0.58f + rain.visibilityLoss * 0.26f);
    lighting.oceanHighlightSuppression = Clamp01(lighting.cloudShadow * 0.72f + rain.precipitation * 0.18f);
    return lighting;
}

int WrapWeatherFieldIndex(int index)
{
    int wrapped = index % kWeatherFieldResolution;
    return wrapped < 0 ? wrapped + kWeatherFieldResolution : wrapped;
}

WeatherFieldSample LerpWeatherFieldSample(const WeatherFieldSample& a, const WeatherFieldSample& b, float t)
{
    return {
        a.coverage + (b.coverage - a.coverage) * t,
        a.moisture + (b.moisture - a.moisture) * t,
        a.convection + (b.convection - a.convection) * t,
        a.instability + (b.instability - a.instability) * t,
        b.manualRain < 0.0f ? -1.0f : (a.manualRain < 0.0f ? b.manualRain : a.manualRain+(b.manualRain-a.manualRain)*t),
        b.manualFog < 0.0f ? -1.0f : (a.manualFog < 0.0f ? b.manualFog : a.manualFog+(b.manualFog-a.manualFog)*t)};
}

float WeatherFieldInterpolationWeight()
{
    return SmoothStep01(g_game.weatherFieldInterpolationAlpha);
}

WeatherFieldSample BlendedWeatherFieldTexel(size_t index)
{
    return LerpWeatherFieldSample(
        g_game.weatherFieldPrevious[index],
        g_game.weatherField[index],
        WeatherFieldInterpolationWeight());
}

float WeatherFieldLookupCoordinate(float coordinate)
{
    if(!g_game.weatherFieldWide)return WrapWeatherFieldCoordinate(coordinate);
    // The metric voyage shaders hold the last texel outside the simulated domain.
    const float edge=kVoyageWeatherFieldLimit*(1.f-1.f/static_cast<float>(kWeatherFieldResolution));
    return std::clamp(coordinate,-edge,edge);
}

inline WeatherFieldSample CovePrecipitation(WeatherFieldSample sample,const XMFLOAT2& xz){
    if(!PiratePrologue::Active() || g_game.debugWeatherManual || sample.manualRain>=0.f)return sample;
    const float w=PiratePrologue::Anchorage::local(xz.x,xz.y);
    if(w<=.0001f)return sample;
    // Use the existing independent fog/rain lanes after spatial interpolation.
    // The same sample drives sky, audio, screen rain, splashes and wetness.
    const float shower=PiratePrologue::Anchorage::rain();
    const float haze=PiratePrologue::Anchorage::mist();
    const float r=w<1.f?ResolveRainState(sample,ResolveCloudState(sample)).precipitation:0.f;
    const float f=w<1.f?ResolveFogState(sample).nearSurfaceDensity:0.f;
    sample.manualRain=r+(.416f*shower-r)*w;
    sample.manualFog=f+(.019f+.20f*haze+.048f*shower-f)*w;
    return sample;
}
WeatherFieldSample SampleWeatherFieldCpu(const XMFLOAT2& worldXZ)
{
    const float limit = WeatherFieldWorldLimit();
    const float span = limit * 2.0f;
    const float u = (WeatherFieldLookupCoordinate(worldXZ.x) + limit) / span;
    const float v = (WeatherFieldLookupCoordinate(worldXZ.y) + limit) / span;
    const float gridX = u * static_cast<float>(kWeatherFieldResolution) - 0.5f;
    const float gridY = v * static_cast<float>(kWeatherFieldResolution) - 0.5f;
    const int x0 = static_cast<int>(std::floor(gridX));
    const int y0 = static_cast<int>(std::floor(gridY));
    const float tx = gridX - std::floor(gridX);
    const float ty = gridY - std::floor(gridY);
    const auto texel = [](int xIndex, int yIndex)
    {
        const int x = WrapWeatherFieldIndex(xIndex);
        const int y = WrapWeatherFieldIndex(yIndex);
        return BlendedWeatherFieldTexel(static_cast<size_t>(y * kWeatherFieldResolution + x));
    };
    const WeatherFieldSample top = LerpWeatherFieldSample(texel(x0, y0), texel(x0 + 1, y0), tx);
    const WeatherFieldSample bottom = LerpWeatherFieldSample(texel(x0, y0 + 1), texel(x0 + 1, y0 + 1), tx);
    return CovePrecipitation(LerpWeatherFieldSample(top, bottom, ty),worldXZ);
}

uint16_t WeatherFloatToHalf(float value)
{
    value = Clamp01(value);
    if (value < 0.00006103515625f)
    {
        return 0u;
    }
    uint32_t bits = 0u;
    std::memcpy(&bits, &value, sizeof(bits));
    bits += 0x00001000u;
    return static_cast<uint16_t>(((bits - 0x38000000u) >> 13u) & 0x7fffu);
}

float WeatherHalfToFloat(uint16_t value)
{
    if (value == 0u)
    {
        return 0.0f;
    }
    const uint32_t exponent = (static_cast<uint32_t>(value) >> 10u) & 0x1fu;
    const uint32_t mantissa = static_cast<uint32_t>(value) & 0x03ffu;
    uint32_t bits = ((exponent + 112u) << 23u) | (mantissa << 13u);
    float result = 0.0f;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

WeatherFieldSample QuantizeWeatherFieldSampleForGpu(const WeatherFieldSample& sample)
{
    return {
        WeatherHalfToFloat(WeatherFloatToHalf(sample.coverage)),
        WeatherHalfToFloat(WeatherFloatToHalf(sample.moisture)),
        WeatherHalfToFloat(WeatherFloatToHalf(sample.convection)),
        WeatherHalfToFloat(WeatherFloatToHalf(sample.instability)),sample.manualRain,sample.manualFog};
}

WeatherFieldSample SampleWeatherFieldGpuUploadMirror(const XMFLOAT2& worldXZ)
{
    const float limit = WeatherFieldWorldLimit();
    const float span = limit * 2.0f;
    const float u = (WeatherFieldLookupCoordinate(worldXZ.x) + limit) / span;
    const float v = (WeatherFieldLookupCoordinate(worldXZ.y) + limit) / span;
    const float gridX = u * static_cast<float>(kWeatherFieldResolution) - 0.5f;
    const float gridY = v * static_cast<float>(kWeatherFieldResolution) - 0.5f;
    const int x0 = static_cast<int>(std::floor(gridX));
    const int y0 = static_cast<int>(std::floor(gridY));
    const float tx = gridX - std::floor(gridX);
    const float ty = gridY - std::floor(gridY);
    const auto texel = [](int xIndex, int yIndex)
    {
        const int x = WrapWeatherFieldIndex(xIndex);
        const int y = WrapWeatherFieldIndex(yIndex);
        return QuantizeWeatherFieldSampleForGpu(
            BlendedWeatherFieldTexel(static_cast<size_t>(y * kWeatherFieldResolution + x)));
    };
    const WeatherFieldSample top = LerpWeatherFieldSample(texel(x0, y0), texel(x0 + 1, y0), tx);
    const WeatherFieldSample bottom = LerpWeatherFieldSample(texel(x0, y0 + 1), texel(x0 + 1, y0 + 1), tx);
    return CovePrecipitation(LerpWeatherFieldSample(top, bottom, ty),worldXZ);
}

XMFLOAT3 WeatherSampleFocusPosition();

void UpdateWeatherFieldProbe()
{
    const XMFLOAT3 focus = WeatherSampleFocusPosition();
    WeatherFieldProbe probe{};
    probe.worldPosition = {focus.x, focus.z};
    probe.cpu = SampleWeatherFieldCpu(probe.worldPosition);
    probe.gpuUpload = SampleWeatherFieldGpuUploadMirror(probe.worldPosition);
    probe.cloud = ResolveCloudState(probe.cpu);
    probe.gpuCloud = ResolveCloudState(probe.gpuUpload);
    probe.highCloud = ResolveHighCloudState(probe.cpu);
    probe.rain = ResolveRainState(probe.cpu, probe.cloud);
    probe.fog = ResolveFogState(probe.cpu);
    probe.lighting = ResolveLightingState(probe.cpu, probe.cloud, probe.rain);
    probe.wind = g_game.atmosphericWind;
    probe.cpuGpuMaxError = std::max({
        std::abs(probe.cpu.coverage - probe.gpuUpload.coverage),
        std::abs(probe.cpu.moisture - probe.gpuUpload.moisture),
        std::abs(probe.cpu.convection - probe.gpuUpload.convection),
        std::abs(probe.cpu.instability - probe.gpuUpload.instability)});
    probe.resolveMaxError = std::max({
        std::abs(probe.cloud.cloudMass - probe.gpuCloud.cloudMass),
        std::abs(probe.cloud.regime.cumulus - probe.gpuCloud.regime.cumulus),
        std::abs(probe.cloud.regime.deck - probe.gpuCloud.regime.deck),
        std::abs(probe.cloud.regime.convection - probe.gpuCloud.regime.convection)});
    const float span = WeatherFieldWorldLimit() * 2.0f;
    const float referenceX=g_game.weatherFieldWide ? WeatherFieldWorldLimit() : probe.worldPosition.x;
    const float referenceZ=g_game.weatherFieldWide ? -WeatherFieldWorldLimit() : probe.worldPosition.y;
    const auto edgeX=g_game.weatherFieldWide ? SampleWeatherFieldCpu({referenceX,probe.worldPosition.y}) : probe.cpu;
    const auto edgeZ=g_game.weatherFieldWide ? SampleWeatherFieldCpu({probe.worldPosition.x,referenceZ}) : probe.cpu;
    const WeatherFieldSample wrappedX = SampleWeatherFieldCpu({referenceX + span, probe.worldPosition.y});
    const WeatherFieldSample wrappedZ = SampleWeatherFieldCpu({probe.worldPosition.x, referenceZ - span});
    probe.wrapMaxError = std::max({
        std::abs(edgeX.coverage - wrappedX.coverage),
        std::abs(edgeX.moisture - wrappedX.moisture),
        std::abs(edgeX.convection - wrappedX.convection),
        std::abs(edgeX.instability - wrappedX.instability),
        std::abs(edgeZ.coverage - wrappedZ.coverage),
        std::abs(edgeZ.moisture - wrappedZ.moisture),
        std::abs(edgeZ.convection - wrappedZ.convection),
        std::abs(edgeZ.instability - wrappedZ.instability)});
    g_game.weatherFieldProbe = probe;
}

// P20: the spatial AUTO contribution is exactly zero for manual weather or
// authored presets with AUTO weight zero. Reuse one original source result
// only within this synchronous grid rebuild; transitions/AUTO retain the grid.
namespace WeatherFieldUniformReuse {
inline bool enabled=true,validate=false;
inline std::uint64_t grids=0,uniformGrids=0,checks=0,failures=0;
inline bool Bounded(float value,float bound=100000000.f){return std::isfinite(value)&&std::abs(value)<=bound;}
inline bool Eligible(const std::array<WeatherBlobShapeParameters,kMaxWeatherBlobs>& shapes){
    if(g_game.debugWeatherManual)return true; // all six channels overwritten
    if(DebugWeatherPresetWeight(0)!=0.f||!Bounded(GameClockSeconds(),1.e9f)||!Bounded(WeatherFieldWorldLimit(),1.e6f))return false;
    // Bound the original discarded spatial arithmetic away from NaN/overflow.
    // Malformed/non-finite inputs keep the original per-texel path.
    for(int i=0;i<g_game.weatherBlobCount&&i<kMaxWeatherBlobs;++i){
        const auto& b=g_game.weatherBlobs[static_cast<size_t>(i)];const auto& p=shapes[static_cast<size_t>(i)];
        const float values[]{b.center.x,b.center.y,b.cloudDarkness,b.rain,b.fog,b.storm,b.lightning,b.wind,b.lifecycleWeight,
            p.direction.x,p.direction.y,p.crossDirection.x,p.crossDirection.y,p.frontScale,p.tailScale,p.lateralScale,
            p.boundaryNoise,p.frontSharpness,p.salt,p.innerRatio,p.typeWeight};
        for(float v:values)if(!Bounded(v))return false;
    }
    return true;
}
inline bool Same(const WeatherFieldSample& a,const WeatherFieldSample& b){
    const float av[]{a.coverage,a.moisture,a.convection,a.instability,a.manualRain,a.manualFog};
    const float bv[]{b.coverage,b.moisture,b.convection,b.instability,b.manualRain,b.manualFog};
    return std::memcmp(av,bv,sizeof(av))==0;
}
}
void RebuildWeatherField()
{
    const bool wide=WantsWideWeatherField();
    if(wide!=g_game.weatherFieldWide) {
        // Texel indices now denote different world positions. Do not blend old coordinates into the new grid.
        g_game.weatherFieldWide=wide;
        g_game.weatherFieldForceImmediate=true;
    }
    g_game.weatherFieldTransitionDuration=WeatherFieldRefreshInterval();
    const float limit = WeatherFieldWorldLimit();
    const float span = limit * 2.0f;
    double differenceSum = 0.0;
    float differenceMax = 0.0f;
    const bool forceImmediate = g_game.weatherFieldForceImmediate || g_game.weatherFieldRevision == 0u;
    bool gpuQuantizedChange = forceImmediate;
    const float displayBlend = WeatherFieldInterpolationWeight();
    // Blob inputs are unchanged throughout this synchronous grid evaluation.
    // Prepare per-blob shape constants once instead of at every texel.
    std::array<WeatherBlobShapeParameters, kMaxWeatherBlobs> blobShapes{};
    for (int i = 0; i < g_game.weatherBlobCount && i < kMaxWeatherBlobs; ++i)
        blobShapes[static_cast<size_t>(i)] = PrepareWeatherBlobShape(g_game.weatherBlobs[static_cast<size_t>(i)]);
    ++WeatherFieldUniformReuse::grids;
    const bool uniform=WeatherFieldUniformReuse::enabled&&WeatherFieldUniformReuse::Eligible(blobShapes);
    WeatherFieldSample uniformTarget{};
    if(uniform){
        const float first=-limit+.5f*span/static_cast<float>(kWeatherFieldResolution);
        uniformTarget=SampleWeatherFieldSourceAt({first,first},blobShapes);
        ++WeatherFieldUniformReuse::uniformGrids;
    }
    WeatherFieldGridInputs grid;
    const bool sparse=!uniform && WeatherFieldUniformReuse::enabled;
    if(sparse)grid.Prepare(limit,span,blobShapes);
    auto& nextField = g_game.weatherFieldNext;
    // A settled uniform target still owns the scratch grid, even when its
    // GPU revision stays fixed. Compare all six channels across the real field.
    if (uniform && !forceImmediate && !WeatherFieldUniformReuse::validate &&
        std::isfinite(uniformTarget.coverage) && std::isfinite(uniformTarget.moisture) &&
        std::isfinite(uniformTarget.convection) && std::isfinite(uniformTarget.instability) &&
        std::isfinite(uniformTarget.manualRain) && std::isfinite(uniformTarget.manualFog) &&
        WeatherFieldUniformReuse::Same(g_game.weatherField.front(), uniformTarget))
    {
        static_assert(sizeof(WeatherFieldSample) == 6 * sizeof(float));
        nextField.fill(uniformTarget);
        const size_t bytes = nextField.size() * sizeof(WeatherFieldSample);
        if (std::memcmp(g_game.weatherField.data(), nextField.data(), bytes) == 0)
        {
            g_game.weatherFieldChangeMetric = 0.f;
            g_game.weatherFieldForceImmediate = false;
            UpdateWeatherFieldProbe();
            return;
        }
    }
    for (int y = 0; y < kWeatherFieldResolution; ++y)
    {
        for (int x = 0; x < kWeatherFieldResolution; ++x)
        {
            const XMFLOAT2 worldXZ{
                -limit + (static_cast<float>(x) + 0.5f) * span / static_cast<float>(kWeatherFieldResolution),
                -limit + (static_cast<float>(y) + 0.5f) * span / static_cast<float>(kWeatherFieldResolution)};
            const size_t index = static_cast<size_t>(y * kWeatherFieldResolution + x);
            const WeatherFieldSample previousTarget = g_game.weatherField[index];
            WeatherFieldSample next=uniform?uniformTarget:SampleWeatherFieldSourceAt(worldXZ,blobShapes,sparse?&grid:nullptr,x,y);
            if((uniform||sparse)&&WeatherFieldUniformReuse::validate){
                const auto original=SampleWeatherFieldSourceAt(worldXZ,blobShapes);
                ++WeatherFieldUniformReuse::checks;
                if(!WeatherFieldUniformReuse::Same(next,original))++WeatherFieldUniformReuse::failures;
                next=original; // checks publish the untouched original state
            }
            nextField[index] = next;
            const float difference = std::max({
                std::abs(next.coverage - previousTarget.coverage),
                std::abs(next.moisture - previousTarget.moisture),
                std::abs(next.convection - previousTarget.convection),
                std::abs(next.instability - previousTarget.instability)});
            differenceSum += static_cast<double>(difference);
            differenceMax = std::max(differenceMax, difference);
            gpuQuantizedChange = gpuQuantizedChange ||
                WeatherFloatToHalf(previousTarget.coverage) != WeatherFloatToHalf(next.coverage) ||
                WeatherFloatToHalf(previousTarget.moisture) != WeatherFloatToHalf(next.moisture) ||
                WeatherFloatToHalf(previousTarget.convection) != WeatherFloatToHalf(next.convection) ||
                WeatherFloatToHalf(previousTarget.instability) != WeatherFloatToHalf(next.instability) ||
                previousTarget.manualRain != next.manualRain || previousTarget.manualFog != next.manualFog;
        }
    }
    const float averageDifference = static_cast<float>(differenceSum / static_cast<double>(kWeatherFieldTexelCount));
    g_game.weatherFieldChangeMetric = Clamp01(averageDifference * 0.65f + differenceMax * 0.35f);
    // A static debug preset previously discarded and rewrote the complete GPU
    // texture every 250 ms even though every half-float texel was identical.
    // Publish when either the texture or the packed rain/fog controls change.
    // CPU field storage owns those controls even though the texture stays RGBA.
    if (gpuQuantizedChange)
    {
        for (size_t index = 0; index < kWeatherFieldTexelCount; ++index)
        {
            const WeatherFieldSample previousDisplay = LerpWeatherFieldSample(
                g_game.weatherFieldPrevious[index], g_game.weatherField[index], displayBlend);
            g_game.weatherFieldPrevious[index] = forceImmediate ? nextField[index] : previousDisplay;
            g_game.weatherField[index] = nextField[index];
        }
        ++g_game.weatherFieldRevision;
        g_game.weatherFieldInterpolationAlpha = forceImmediate ? 1.0f : 0.0f;
        g_game.weatherFieldTransitionActive = !forceImmediate;
        g_game.weatherFieldGpuDirty = true;
    }
    g_game.weatherFieldForceImmediate = false;
    UpdateWeatherFieldProbe();
}

void UpdateWeatherField(float dt)
{
    if (g_game.debugWeatherPresetTransitionAlpha < 1.0f)
    {
        g_game.debugWeatherPresetTransitionAlpha = std::min(
            1.0f,
            g_game.debugWeatherPresetTransitionAlpha +
                std::max(dt, 0.0f) / kDebugWeatherPresetTransitionSeconds);
        const float blend = SmoothStep01(g_game.debugWeatherPresetTransitionAlpha);
        const int target = std::clamp(g_game.debugWeatherPreset, 0, kDebugWeatherPresetCount - 1);
        for (int preset = 0; preset < kDebugWeatherPresetCount; ++preset)
        {
            const float targetWeight = preset == target ? 1.0f : 0.0f;
            g_game.debugWeatherPresetWeights[static_cast<size_t>(preset)] =
                g_game.debugWeatherPresetTransitionSource[static_cast<size_t>(preset)] * (1.0f - blend) +
                targetWeight * blend;
        }
        if (g_game.debugWeatherPresetTransitionAlpha >= 1.0f)
        {
            g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
        }
    }
    if (g_game.weatherFieldTransitionActive)
    {
        // CPU queries and the packed upload use the same interpolation every rendered frame.
        const float kTransitionDuration = g_game.weatherFieldTransitionDuration;
        g_game.weatherFieldInterpolationAlpha = std::min(
            1.0f,
            g_game.weatherFieldInterpolationAlpha + std::max(dt, 0.0f) / kTransitionDuration);
        g_game.weatherFieldGpuDirty = true;
        if (g_game.weatherFieldInterpolationAlpha >= 1.0f)
        {
            g_game.weatherFieldTransitionActive = false;
        }
    }
    g_game.weatherFieldUpdateAccumulator += std::max(dt, 0.0f);
    const float interval=WeatherFieldRefreshInterval();
    if (g_game.weatherFieldForceImmediate || g_game.weatherFieldRevision==0u ||
        WantsWideWeatherField()!=g_game.weatherFieldWide || g_game.weatherFieldUpdateAccumulator>=interval)
    {
        g_game.weatherFieldUpdateAccumulator = std::fmod(g_game.weatherFieldUpdateAccumulator, interval);
        RebuildWeatherField();
    }
    else
    {
        UpdateWeatherFieldProbe();
    }
}

const char* WeatherBlobLifecyclePhaseName(WeatherBlobLifecyclePhase phase)
{
    switch (phase)
    {
    case WeatherBlobLifecyclePhase::Birth: return "BIRTH";
    case WeatherBlobLifecyclePhase::Growth: return "GROWTH";
    case WeatherBlobLifecyclePhase::Mature: return "MATURE";
    case WeatherBlobLifecyclePhase::Decay: return "DECAY";
    default: return "CELL";
    }
}

XMFLOAT3 WeatherSampleFocusPosition()
{
    if (PirateControlledCreature::OwnsPlayer()) return PirateControlledCreature::FocusPosition();
    // World-map walking uses true world coordinates, so weather should follow
    // the player instead of remaining attached to the ship left offshore.
    if (g_game.scene == SceneKind::WorldMap &&
        g_game.mode == PlayerMode::IslandWalk &&
        g_game.activeWorldIslandIndex >= 0 &&
        static_cast<size_t>(g_game.activeWorldIslandIndex) < g_game.islands.size())
    {
        return g_game.captainPosition;
    }

    return g_game.shipPosition;
}

WeatherBlend CurrentWeatherBlobBlend()
{
    return g_game.currentWeatherBlend;
}

WeatherBlend TargetWeatherBlobBlend()
{
    const XMFLOAT3 focus3 = WeatherSampleFocusPosition();
    const XMFLOAT2 focus{focus3.x, focus3.z};
    WeatherBlend blend = SampleWeatherBlobsAt(focus);

    // Read a short distance into each cell's future position.  This is the gust
    // front and falling light that announce incoming weather; precipitation,
    // lightning and wave energy continue to use the cell's current footprint.
    // Sampling a moved proxy keeps the forecast consistent with the authored
    // asymmetric blob shape instead of inventing a second circular trigger.
    for (int i = 0; i < g_game.weatherBlobCount && i < kMaxWeatherBlobs; ++i)
    {
        const WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(i)];
        const WeatherBlobShapeSample currentShape = SampleWeatherBlobShape(blob, focus);
        WeatherBlob forecastBlob = blob;
        const float speed = std::sqrt(blob.velocity.x * blob.velocity.x + blob.velocity.y * blob.velocity.y);
        const float leadSeconds = 72.0f + speed * 34.0f;
        forecastBlob.center.x += blob.velocity.x * leadSeconds;
        forecastBlob.center.y += blob.velocity.y * leadSeconds;
        WrapWeatherBlobCenter(forecastBlob);
        const WeatherBlobShapeSample forecastShape = SampleWeatherBlobShape(forecastBlob, focus);
        const float precursor = Clamp01(std::max(forecastShape.weight - currentShape.weight, 0.0f));
        if (precursor <= 0.001f)
        {
            continue;
        }

        const float stormFront = Clamp01(blob.storm * 0.72f + blob.rain * 0.28f);
        blend.weight = std::max(blend.weight, precursor * (0.30f + stormFront * 0.34f));
        blend.wind = std::max(blend.wind, blob.wind * precursor * (0.54f + stormFront * 0.24f));
        blend.cloudDarkness = std::max(blend.cloudDarkness, blob.cloudDarkness * precursor * (0.42f + stormFront * 0.28f));
        blend.fog = std::max(blend.fog, blob.fog * precursor * 0.14f);
        blend.storm = std::max(blend.storm, blob.storm * precursor * 0.10f);
        if (forecastShape.weight > blend.dominantWeight + 0.08f)
        {
            blend.dominantIndex = i;
            blend.dominantType = blob.type;
            blend.dominantWeight = forecastShape.weight;
            blend.dominantDistance = currentShape.worldDistance;
        }
    }
    return blend;
}

float ApproachWeatherValue(float current, float target, float dt, float response)
{
    const float blend = 1.0f - std::exp(-std::max(dt, 0.0f) * std::max(response, 0.001f));
    return current + (target - current) * blend;
}

void SmoothCurrentWeatherBlend(float dt)
{
    const WeatherBlend& target = g_game.targetWeatherBlend;
    WeatherBlend& current = g_game.currentWeatherBlend;
    current.weight = ApproachWeatherValue(current.weight, target.weight, dt, 0.28f);
    current.coreWeight = ApproachWeatherValue(current.coreWeight, target.coreWeight, dt, 0.34f);
    current.rain = ApproachWeatherValue(current.rain, target.rain, dt, 0.62f);
    current.wind = ApproachWeatherValue(current.wind, target.wind, dt, 0.48f);
    current.wave = ApproachWeatherValue(current.wave, target.wave, dt, 0.20f);
    current.fog = ApproachWeatherValue(current.fog, target.fog, dt, 0.16f);
    current.cloudDarkness = ApproachWeatherValue(current.cloudDarkness, target.cloudDarkness, dt, 0.20f);
    current.lightning = ApproachWeatherValue(current.lightning, target.lightning, dt, 0.80f);
    current.storm = ApproachWeatherValue(current.storm, target.storm, dt, 0.34f);

    const float directionBlend = 1.0f - std::exp(-std::max(dt, 0.0f) * (0.22f + target.wind * 0.46f));
    current.windDirection = Normalize2D({
        current.windDirection.x + (target.windDirection.x - current.windDirection.x) * directionBlend,
        current.windDirection.y + (target.windDirection.y - current.windDirection.y) * directionBlend}, target.windDirection);

    const bool sameDominant = current.dominantIndex == target.dominantIndex;
    if (sameDominant ||
        current.dominantIndex < 0 ||
        target.dominantWeight > current.dominantWeight + 0.08f ||
        current.dominantWeight < 0.10f)
    {
        current.dominantIndex = target.dominantIndex;
        current.dominantType = target.dominantType;
    }
    current.dominantWeight = ApproachWeatherValue(current.dominantWeight, target.dominantWeight, dt, 0.36f);
    current.dominantDistance = ApproachWeatherValue(current.dominantDistance, target.dominantDistance, dt, 0.50f);
}

float LightningPulseEnvelope(const LightningEvent& event)
{
    if (!event.active || event.duration <= 0.001f)
    {
        return 0.0f;
    }
    const float t = event.age / event.duration;
    const auto pulse = [](float time, float center, float halfWidth)
    {
        return 1.0f - SmoothStep01(std::abs(time - center) / std::max(halfWidth, 0.001f));
    };
    const float variationA = float((event.seed >> 8) & 255u) / 255.0f;
    const float variationB = float((event.seed >> 16) & 255u) / 255.0f;
    const float first = .12f + variationA*.08f;
    const float leader = pulse(t, first-.07f, .035f)*.16f;
    const float discharge = pulse(t, first, .075f);
    const float restrikeA = pulse(t, .34f+variationB*.12f, .055f)*.68f;
    const float restrikeB = pulse(t, .65f+variationA*.10f, .050f)*.38f;
    const float tail = t>first ? std::exp(-(t-first)*12.0f)*.08f : 0.0f;
    return Clamp01((std::max(std::max(leader, discharge), std::max(restrikeA, restrikeB))+tail)*event.intensity);
}

float LightningLeaderEnvelope(const LightningEvent& event)
{
    if (!event.active)
    {
        return 0.0f;
    }
    return (1.0f - SmoothStep01(event.age / 0.105f)) * event.intensity;
}

float LightningAfterglowEnvelope(const LightningEvent& event)
{
    if (!event.active || event.age < 0.12f)
    {
        return 0.0f;
    }
    return (1.0f - SmoothStep01((event.age - 0.12f) / 0.58f)) * event.intensity;
}

float LightningHash01(uint32_t index, uint32_t salt)
{
    uint32_t value = index * 0x9E3779B9u ^ salt * 0x85EBCA6Bu ^ 0xC2B2AE35u;
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return static_cast<float>(value & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

XMFLOAT2 LightningEventWorldDelta(const LightningEvent& event, const XMFLOAT3& focus)
{
    WeatherBlob proxy{};
    proxy.center = event.worldPosition;
    return WeatherBlobWrappedDelta(proxy, {focus.x, focus.z});
}

XMFLOAT3 LightningEventScenePosition(const LightningEvent& event, const XMFLOAT3& sceneAnchor)
{
    if(event.authoredCloud)return {event.worldPosition.x,event.strikeHeight,event.worldPosition.y};
    const XMFLOAT2 delta = LightningEventWorldDelta(event, WeatherSampleFocusPosition());
    // WrappedDelta points from the discharge to the focus. Subtract it to
    // render in the selected cloud bank, including across the world seam.
    return {
        sceneAnchor.x - delta.x,
        event.strikeHeight,
        sceneAnchor.z - delta.y};
}

void SpawnLightningEvent(float stormSignal, bool preview = false)
{
    if (!g_game.debugCloudLightningEnabled || g_game.debugCloudLightningDensity <= 0.0f)
        return;
    LightningEvent* slot = nullptr;
    for (LightningEvent& event : g_game.lightningEvents)
    {
        if (!event.active)
        {
            slot = &event;
            break;
        }
    }
    if (!slot)
    {
        // Let each real discharge finish instead of replacing its later pulses.
        return;
    }

    const uint32_t eventIndex = ++g_game.lightningEventCounter;
    const uint32_t positionSeed = eventIndex ^ (g_game.weatherSeed * 0x85EBCA6Bu);
    const XMFLOAT3 focus = WeatherSampleFocusPosition();
    const XMFLOAT2 focusXZ{focus.x, focus.z};
    std::array<int, kMaxWeatherBlobs> nearbyBlobs{};
    int nearbyBlobCount = 0;
    if (!preview && !g_game.debugWeatherManual)
    {
        for (int i = 0; i < std::min(g_game.weatherBlobCount, kMaxWeatherBlobs); ++i)
        {
            const WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(i)];
            const XMFLOAT2 delta = WeatherBlobWrappedDelta(blob, focusXZ);
            const float reach = 2200.0f + blob.radius;
            if (delta.x * delta.x + delta.y * delta.y <= reach * reach)
                nearbyBlobs[static_cast<size_t>(nearbyBlobCount++)] = i;
        }
    }

    // Mix nearby cloud banks with the full local sky. Weighted reservoir choice
    // lets eligible parts of a cell flash instead of always choosing its core.
    // Every natural proposal is still licensed by the authoritative weather field.
    XMFLOAT2 strikePosition = focusXZ;
    float totalWeight = 0.0f;
    for (int candidateIndex = 0; candidateIndex < 16; ++candidateIndex)
    {
        const uint32_t candidateSalt = static_cast<uint32_t>(candidateIndex);
        XMFLOAT2 center = focusXZ;
        float angle = LightningHash01(positionSeed, 1220u + candidateSalt) * XM_2PI;
        float radial = 180.0f + std::sqrt(LightningHash01(positionSeed, 1240u + candidateSalt)) * 1600.0f;
        if (preview)
        {
            // A manual preview covers several directions ahead without changing
            // weather or manufacturing cloud density at the selected positions.
            angle = g_game.camera.yaw + (LightningHash01(positionSeed, 1220u + candidateSalt) * 2.0f - 1.0f) * .65f;
            radial = 350.0f + LightningHash01(positionSeed, 1240u + candidateSalt) * 500.0f;
        }
        else if (candidateIndex >= 8 && nearbyBlobCount > 0)
        {
            const size_t nearbyIndex = static_cast<size_t>(
                (eventIndex % static_cast<uint32_t>(nearbyBlobCount) + static_cast<uint32_t>(candidateIndex - 8)) %
                static_cast<uint32_t>(nearbyBlobCount));
            const WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(nearbyBlobs[nearbyIndex])];
            center = blob.center;
            radial = blob.radius * std::sqrt(LightningHash01(positionSeed, 1240u + candidateSalt)) * .90f;
        }
        WeatherBlob candidateProxy{};
        candidateProxy.center = {
            center.x + std::sin(angle) * radial,
            center.y + std::cos(angle) * radial};
        WrapWeatherBlobCenter(candidateProxy);
        const XMFLOAT2 focusDelta = WeatherBlobWrappedDelta(candidateProxy, focusXZ);
        if (focusDelta.x * focusDelta.x + focusDelta.y * focusDelta.y > 2200.0f * 2200.0f)
            continue;
        float weight = 1.0f;
        if (!preview)
        {
            const WeatherFieldSample field = SampleWeatherFieldCpu(candidateProxy.center);
            const CloudState cloud = ResolveCloudState(field);
            const RainState rain = ResolveRainState(field, cloud);
            if (rain.lightningEligibility <= .12f || field.coverage < .35f)
                continue;
            weight = rain.lightningEligibility;
        }
        float nearestDistanceSquared = 250.0f * 250.0f;
        if (g_game.lightningLastStrikeValid)
        {
            const XMFLOAT2 delta = WeatherBlobWrappedDelta(candidateProxy, g_game.lightningLastStrikePosition);
            nearestDistanceSquared = std::min(nearestDistanceSquared, delta.x * delta.x + delta.y * delta.y);
        }
        for (const LightningEvent& event : g_game.lightningEvents)
        {
            if (!event.active || event.authoredCloud)
                continue;
            const XMFLOAT2 delta = WeatherBlobWrappedDelta(candidateProxy, event.worldPosition);
            nearestDistanceSquared = std::min(nearestDistanceSquared, delta.x * delta.x + delta.y * delta.y);
        }
        weight *= .15f + .85f * SmoothStep01(std::sqrt(nearestDistanceSquared) / 250.0f);
        totalWeight += weight;
        if (LightningHash01(positionSeed, 1260u + candidateSalt) * totalWeight < weight)
            strikePosition = candidateProxy.center;
    }
    if (totalWeight <= 0.0f)
        return;

    *slot = {};
    slot->active = true;
    slot->cloudToGround = false; // Weather now uses intra-cloud emission only.
    slot->worldPosition = strikePosition;
    WeatherBlob positionProxy{};
    positionProxy.center = slot->worldPosition;
    WrapWeatherBlobCenter(positionProxy);
    slot->worldPosition = positionProxy.center;
    g_game.lightningLastStrikePosition = slot->worldPosition;
    g_game.lightningLastStrikeValid = true;
    slot->duration = 0.66f + LightningHash01(eventIndex, 1204u) * 0.26f;
    slot->intensity = 0.72f + stormSignal * 0.34f + LightningHash01(eventIndex, 1205u) * 0.18f;
    slot->seed = eventIndex * 0x9E3779B9u + 0x7F4A7C15u;
    if (preview)
        slot->age = slot->duration*(.12f+float((slot->seed>>8)&255u)/255.0f*.08f);
}

void UpdateLightningEvents(float dt)
{
    g_game.lightningFlashIntensity = 0.0f;
    const float density = std::clamp(g_game.debugCloudLightningDensity, 0.0f, 3.0f);
    if (!g_game.debugCloudLightningEnabled || density <= 0.0f)
    {
        g_game.lightningEvents = {};
        g_game.lightningEventCharge = 0.0f;
        return;
    }
    const XMFLOAT3 focus = WeatherSampleFocusPosition();
    for (LightningEvent& event : g_game.lightningEvents)
    {
        if (!event.active)
        {
            continue;
        }
        event.age += std::max(dt, 0.0f);
        // No global sky/sea exposure pulse and no cosmetic ground explosion.
        // The cloud material integrates the event's local emissive field.
        if (event.age >= event.duration)
        {
            event.active = false;
        }
    }

    // Keep the regional storm active at sea. Above the player, a nearby
    // discharge fills the whole frame when the camera enters the cloud.
    // Leave old events to decay. Never build up a burst to play later.
    if (PiratePrologue::Active() && !g_game.debugWeatherManual)
    {
        const int chapter = PiratePrologue::Stage();
        const bool closeShot = chapter == 7 &&
            (PiratePrologue::Crest() < 8.64f || PiratePrologue::story.returnBegan);
        const bool shore = PiratePrologue::Anchorage::shore() ||
            (chapter == 6 && PiratePrologue::story.fromShore && PiratePrologue::Elapsed() < 12.f);
        if (shore || closeShot || chapter >= 8)
        {
            g_game.lightningEventCharge = 0.f;
            return;
        }
    }
    const WeatherFieldSample focusField = SampleWeatherFieldCpu({focus.x, focus.z});
    const CloudState focusCloud = ResolveCloudState(focusField);
    const RainState focusRain = ResolveRainState(focusField, focusCloud);
    float stormSignal = g_game.debugWeatherManual ? Clamp01(g_game.debugWeatherStorm) : focusRain.lightningEligibility;
    if (!g_game.debugWeatherManual && g_game.targetWeatherBlend.dominantIndex >= 0 &&
        g_game.targetWeatherBlend.dominantIndex < g_game.weatherBlobCount)
    {
        const WeatherBlob& dominant = g_game.weatherBlobs[static_cast<size_t>(g_game.targetWeatherBlend.dominantIndex)];
        const XMFLOAT2 delta = WeatherBlobWrappedDelta(dominant, {focus.x, focus.z});
        if (delta.x * delta.x + delta.y * delta.y <= 2200.0f * 2200.0f)
        {
            const WeatherFieldSample cellField = SampleWeatherFieldCpu(dominant.center);
            const CloudState cellCloud = ResolveCloudState(cellField);
            const RainState cellRain = ResolveRainState(cellField, cellCloud);
            stormSignal = std::max(
                stormSignal,
                cellRain.lightningEligibility * Clamp01(0.48f + g_game.targetWeatherBlend.dominantWeight * 0.52f));
        }
    }
    stormSignal = Clamp01(stormSignal);
    if (stormSignal <= 0.12f)
    {
        g_game.lightningEventCharge = 0.0f;
        return;
    }
    // Integrate the current rate so changing storm strength affects scheduling
    // immediately. A long background frame cannot queue a catch-up flash burst.
    const float stepDt = std::clamp(dt, 0.0f, .25f);
    const float severity = SmoothStep01((stormSignal - .12f) / .88f);
    const float rate = 1.0f / 12.0f + (1.25f - 1.0f / 12.0f) * severity * severity;
    const float threshold = .75f + .75f * LightningHash01(g_game.lightningEventCounter, 1211u);
    g_game.lightningEventCharge += stepDt * rate * density;
    if (g_game.lightningEventCharge >= threshold)
    {
        // One attempt per frame; a full pool or empty field discards its credit.
        g_game.lightningEventCharge = 0.0f;
        SpawnLightningEvent(stormSignal);
    }
}

XMFLOAT2 OceanWindDirection(float gameClockSeconds);

void InitializeWeatherBlobs()
{
    uint32_t seed = g_game.weatherSeed ^ 0xA6C8F135u;
    g_game.weatherBlobCount = kMaxWeatherBlobs;
    // Offset the whole system on the wrapped field so the initial fronts
    // keep their spacing while their positions relative to port can vary.
    XMFLOAT2 fieldOffset{};
    if (!PiratePerformanceSuite::Active())
    {
        uint32_t placementSeed = g_game.weatherSeed ^ 0x9E3779B9u;
        const float limit = WeatherBlobMotionLimit(WeatherBlob{});
        fieldOffset = {RandomRange(placementSeed, -limit, limit), RandomRange(placementSeed, -limit, limit)};
    }
    const std::array<std::pair<int, int>, kMaxWeatherBlobs> cells{{
        {-4, -2},
        {3, -3},
        {-2, 4},
        {4, 2},
        {-5, 3},
        {1, 5},
    }};
    std::array<WeatherBlobType, kMaxWeatherBlobs> types{{
        WeatherBlobType::StormCloud,
        WeatherBlobType::RainCloud,
        WeatherBlobType::FogBank,
        WeatherBlobType::StrongWindZone,
        WeatherBlobType::RainCloud,
        WeatherBlobType::StormCloud,
    }};
    // Preserve the authored mix while assigning it to different regions for
    // each weather seed, so the same map sectors need not share a weather type.
    for (int i = kMaxWeatherBlobs - 1; i > 0; --i)
    {
        const int j = std::min(i, static_cast<int>(Random01(seed) * static_cast<float>(i + 1)));
        std::swap(types[static_cast<size_t>(i)], types[static_cast<size_t>(j)]);
    }

    for (int i = 0; i < kMaxWeatherBlobs; ++i)
    {
        const WeatherBlobType type = types[static_cast<size_t>(i)];
        const float offsetX = RandomRange(seed, -0.34f, 0.34f);
        const float offsetZ = RandomRange(seed, -0.34f, 0.34f);
        const float angle = RandomRange(seed, -XM_PI, XM_PI);
        float radius = 0.0f;
        float innerRatio = 0.0f;
        float speed = 0.0f;
        switch (type)
        {
        case WeatherBlobType::StormCloud:
            radius = RandomRange(seed, 680.0f, 860.0f);
            innerRatio = 0.36f;
            speed = RandomRange(seed, 1.65f, 2.45f);
            break;
        case WeatherBlobType::RainCloud:
            radius = RandomRange(seed, 520.0f, 720.0f);
            innerRatio = 0.32f;
            speed = RandomRange(seed, 1.05f, 1.70f);
            break;
        case WeatherBlobType::FogBank:
            radius = RandomRange(seed, 560.0f, 760.0f);
            innerRatio = 0.42f;
            speed = RandomRange(seed, 0.45f, 0.82f);
            break;
        case WeatherBlobType::StrongWindZone:
        default:
            radius = RandomRange(seed, 620.0f, 820.0f);
            innerRatio = 0.30f;
            speed = RandomRange(seed, 1.90f, 2.80f);
            break;
        }
        speed *= kWeatherFrontTimeScale;

        const auto& cell = cells[static_cast<size_t>(i)];
        g_game.weatherBlobs[static_cast<size_t>(i)] = MakeWeatherBlob(
            type,
            cell.first,
            cell.second,
            offsetX,
            offsetZ,
            radius,
            innerRatio,
            angle,
            speed,
            seed);
        WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(i)];
        const std::pair<float, float> durationRange = WeatherBlobLifecycleDurationRange(blob.type);
        blob.lifecycleDuration = RandomRange(seed, durationRange.first, durationRange.second);
        // Distribute the initial cells across the four phases deterministically
        // so a new world does not begin with six simultaneous births.
        const float phaseOffset = std::fmod(
            0.11f + static_cast<float>(i) * 0.173f + RandomRange(seed, 0.0f, 0.12f),
            0.94f);
        blob.lifecycleAge = blob.lifecycleDuration * phaseOffset;
        blob.lifecycleGeneration = 0;
        blob.lifecycleSeed = seed ^
            (static_cast<uint32_t>(i) + 1u) * 0xC2B2AE35u;
        ApplyWeatherBlobLifecycleState(blob);
        blob.center.x += fieldOffset.x + blob.velocity.x * g_game.timeSeconds;
        blob.center.y += fieldOffset.y + blob.velocity.y * g_game.timeSeconds;
        WrapWeatherBlobCenter(blob);
    }

    g_game.targetWeatherBlend = TargetWeatherBlobBlend();
    g_game.currentWeatherBlend = g_game.targetWeatherBlend;
    // Wave directions use this runtime vector directly. Starting from the
    // generic north vector and easing toward the sampled weather direction
    // rotates the entire wave phase field, which looks like extremely fast
    // water motion far from the world origin.
    g_game.windDirection = OceanWindDirection(GameClockSeconds());
    g_game.windStrength = Clamp01(g_game.currentWeatherBlend.wind);
    g_game.windGust = 0.0f;
    g_game.windTurbulence = Clamp01(
        g_game.currentWeatherBlend.wind * 0.22f +
        g_game.currentWeatherBlend.storm * 0.56f +
        g_game.currentWeatherBlend.rain * 0.10f);
    ++g_game.weatherRevision;
    g_game.weatherFieldUpdateAccumulator = 0.0f;
    g_game.weatherFieldForceImmediate = true;
    RebuildWeatherField();
}

void UpdateWeatherBlobs(float dt)
{
    if (g_game.weatherBlobCount <= 0)
    {
        InitializeWeatherBlobs();
    }

    for (int i = 0; i < g_game.weatherBlobCount && i < kMaxWeatherBlobs; ++i)
    {
        WeatherBlob& blob = g_game.weatherBlobs[static_cast<size_t>(i)];
        if (blob.questAnchored)
        {
            continue;
        }
        float remainingDt = std::max(dt, 0.0f);
        for (int lifecycleStep = 0; lifecycleStep < 4 && remainingDt > 0.000001f; ++lifecycleStep)
        {
            const float timeToRecycle = std::max(
                blob.lifecycleDuration - blob.lifecycleAge,
                0.0f);
            const float stepDt = std::min(remainingDt, timeToRecycle);
            blob.center.x += blob.velocity.x * stepDt;
            blob.center.y += blob.velocity.y * stepDt;
            blob.lifecycleAge += stepDt;
            remainingDt -= stepDt;
            WrapWeatherBlobCenter(blob);

            if (blob.lifecycleAge + 0.0001f >= blob.lifecycleDuration)
            {
                // Decay reaches zero before the deterministic reposition, so
                // recycling cannot teleport a visible cloud or rain region.
                RecycleWeatherBlobLifecycle(blob, i);
                continue;
            }
            break;
        }
        ApplyWeatherBlobLifecycleState(blob);
    }

    g_game.targetWeatherBlend = TargetWeatherBlobBlend();
    SmoothCurrentWeatherBlend(dt);
    UpdateLightningEvents(dt);
    ++g_game.weatherRevision;
    UpdateWeatherField(dt);
}

std::pair<int, int> WorldToGridPosition(const XMFLOAT3& position)
{
    const int gridX = static_cast<int>(std::round(position.x / kWorldGridStep));
    const int gridZ = static_cast<int>(std::round(position.z / kWorldGridStep));
    return {
        std::clamp(gridX, -kWorldGridRadius, kWorldGridRadius),
        std::clamp(gridZ, -kWorldGridRadius, kWorldGridRadius)};
}

void SyncShipGridFromWorldPosition()
{
    const auto grid = WorldToGridPosition(g_game.shipPosition);
    g_game.mapShipX = grid.first;
    g_game.mapShipZ = grid.second;
}

bool IsGridInsideWorld(int gridX, int gridZ)
{
    return std::abs(gridX) <= kWorldGridRadius && std::abs(gridZ) <= kWorldGridRadius;
}

void SyncWorldMapViewToShip()
{
    SyncShipGridFromWorldPosition();
    g_game.mapViewOffsetX = 0.0f;
    g_game.mapViewOffsetZ = 0.0f;
    g_game.mapViewZoom = 1.0f;
}

int IslandIndexAtGrid(int gridX, int gridZ)
{
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        const Island& island = g_game.islands[i];
        if (island.gridX == gridX && island.gridZ == gridZ)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int PirateGridIndexAtGrid(int gridX, int gridZ)
{
    for (size_t i = 0; i < g_game.pirateGrids.size(); ++i)
    {
        const PirateGrid& pirate = g_game.pirateGrids[i];
        if (!pirate.defeated && pirate.gridX == gridX && pirate.gridZ == gridZ)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool IsActivePirateGrid(int gridX, int gridZ)
{
    return PirateGridIndexAtGrid(gridX, gridZ) >= 0;
}

bool IsShipBattleActive()
{
    return g_game.shipBattleActive && g_game.shipBattlePhase != ShipBattlePhase::None;
}

bool NavalRuntimeBattlePhase()
{
    if (g_navalTestActive) return g_navalTestStage == NavalTestStage::Battle;
    return g_navalVoyageActive && IsShipBattleActive() &&
        (g_game.shipBattlePhase == ShipBattlePhase::Combat || g_game.shipBattlePhase == ShipBattlePhase::Boarding);
}

bool IsNavalHudHidden()
{
    return g_game.flow == GameFlow::Playing && IsShipBattleActive() && g_game.navalHudHidden;
}

bool IsShipBattleChoiceOpen()
{
    return !g_navalTestActive && !g_game.shipBattleScuttling && IsShipBattleActive() &&
        g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice && CanCompleteFormalNavalSession();
}

float ShipBattleEnemyDistance(const ShipBattleEnemyShip& enemy)
{
    return std::sqrt(enemy.position.x * enemy.position.x + enemy.position.z * enemy.position.z);
}

bool IsShipBattleEnemySinking(const ShipBattleEnemyShip& enemy)
{
    return enemy.hull <= 0 || enemy.sinkingTimer > 0.0f;
}

bool IsShipBattleEnemyInGrappleRange(const ShipBattleEnemyShip& enemy)
{
    return !IsShipBattleEnemySinking(enemy) &&
        ShipBattleEnemyDistance(enemy) <= enemy.targetDistance + 1.8f;
}

int ActiveShipBattleEnemyCount()
{
    int count = 0;
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (enemy.active && !IsShipBattleEnemySinking(enemy) && !enemy.surrendered)
        {
            ++count;
        }
    }
    return std::clamp(count, 0, kMaxShipBattleEnemyShips);
}

int AssaultShipBattleEnemyIndex()
{
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(i)];
        if (enemy.active && enemy.role == EnemyShipRole::Assault)
        {
            return i;
        }
    }
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        if (g_game.enemyShips[static_cast<size_t>(i)].active)
        {
            return i;
        }
    }
    return -1;
}

int ShipBattleEnemyIndexForSide(BroadsideSide side)
{
    int best = -1;
    float bestDistance = 9999.0f;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(i)];
        if (!enemy.active || IsShipBattleEnemySinking(enemy))
        {
            continue;
        }
        if (enemy.side == side)
        {
            const float distance = ShipBattleEnemyDistance(enemy);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = i;
            }
        }
    }
    return best;
}

ShipBattleEnemyShip* ActiveShipBattleEnemy(int index)
{
    if (index < 0 || index >= kMaxShipBattleEnemyShips)
    {
        return nullptr;
    }
    ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(index)];
    return enemy.active ? &enemy : nullptr;
}

const ShipBattleEnemyShip* ActiveShipBattleEnemy(int index, const GameState& state)
{
    if (index < 0 || index >= kMaxShipBattleEnemyShips)
    {
        return nullptr;
    }
    const ShipBattleEnemyShip& enemy = state.enemyShips[static_cast<size_t>(index)];
    return enemy.active ? &enemy : nullptr;
}

float ShipBattleSideSign(BroadsideSide side)
{
    return side == BroadsideSide::Port ? -1.0f : 1.0f;
}

float ShipBattleWaveBob(float seed, float timeSeconds)
{
    return std::sin(timeSeconds * 1.75f + seed) * 0.20f +
        std::sin(timeSeconds * 3.10f + seed * 0.57f) * 0.06f;
}

float ShipBattleWaveRoll(float seed, float timeSeconds)
{
    return std::sin(timeSeconds * 1.25f + seed * 0.81f) * 0.060f +
        std::sin(timeSeconds * 2.40f + seed) * 0.025f;
}

void SyncPrimaryEnemyShipFields()
{
    const int index = AssaultShipBattleEnemyIndex();
    const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(index, g_game);
    if (!enemy)
    {
        g_game.enemyShipTier = 1;
        g_game.enemyShipHull = 0;
        g_game.enemyShipMaxHull = 1;
        g_game.enemyShipCannons = 0;
        g_game.enemyShipPosition = {0.0f, 0.0f, 26.0f};
        g_game.enemyShipApproach = 0.0f;
        g_game.enemyShipReload = 0.0f;
        g_game.enemyShipCount = 0;
        return;
    }

    g_game.boardingEnemyShipIndex = index;
    g_game.enemyShipTier = enemy->tier;
    g_game.enemyShipHull = enemy->hull;
    g_game.enemyShipMaxHull = enemy->maxHull;
    g_game.enemyShipCannons = enemy->cannons;
    g_game.enemyShipPosition = enemy->position;
    g_game.enemyShipApproach = enemy->approach;
    g_game.enemyShipReload = enemy->reload;
    g_game.enemyShipCount = ActiveShipBattleEnemyCount();
}

bool IsShipBattleCrewFighter(const CrewMember& member)
{
    return !member.needsTownRecovery && member.health > 0 && member.workPriority != CrewWorkPriority::Cannon;
}

bool HasAliveAllyFootUnitForCrew(int crewIndex)
{
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive && unit.team == UnitTeam::Ally && unit.crewIndex == crewIndex)
        {
            return true;
        }
    }
    return false;
}

bool HasExplicitMapReveal(int gridX, int gridZ)
{
    return std::any_of(
        g_game.mapRevealedCells.begin(),
        g_game.mapRevealedCells.end(),
        [gridX, gridZ](const std::pair<int, int>& reveal)
        {
            return reveal.first == gridX && reveal.second == gridZ;
        });
}

void RevealMapGrid(int gridX, int gridZ)
{
    if (!IsGridInsideWorld(gridX, gridZ) || HasExplicitMapReveal(gridX, gridZ))
    {
        return;
    }
    g_game.mapRevealedCells.emplace_back(gridX, gridZ);
}

bool IsGridCharted(int gridX, int gridZ)
{
    if (HasExplicitMapReveal(gridX, gridZ))
    {
        return true;
    }

    const int radiusSq = g_game.mapRevealRadius * g_game.mapRevealRadius;
    if (GridDistanceSq(g_game.mapShipX, g_game.mapShipZ, gridX, gridZ) <= radiusSq) return true;
    const int islandIndex = IslandIndexAtGrid(gridX, gridZ);
    if (islandIndex >= 0)
    {
        return g_game.islands[static_cast<size_t>(islandIndex)].charted ||
            g_game.islands[static_cast<size_t>(islandIndex)].visited;
    }
    return false;
}

bool IsGridKnown(int gridX, int gridZ)
{
    if (HasExplicitMapReveal(gridX, gridZ))
    {
        return true;
    }

    if (GridDistanceSq(g_game.mapShipX, g_game.mapShipZ, gridX, gridZ) <= g_game.mapDetailRadius * g_game.mapDetailRadius)
    {
        return true;
    }
    const int islandIndex = IslandIndexAtGrid(gridX, gridZ);
    return islandIndex >= 0 && g_game.islands[static_cast<size_t>(islandIndex)].visited;
}

bool IsGridPreviouslyExplored(int gridX, int gridZ)
{
    if (!IsGridInsideWorld(gridX, gridZ))
    {
        return false;
    }
    if (HasExplicitMapReveal(gridX, gridZ))
    {
        return true;
    }
    const int islandIndex = IslandIndexAtGrid(gridX, gridZ);
    return islandIndex >= 0 && g_game.islands[static_cast<size_t>(islandIndex)].visited;
}

bool IsWorldMapPositionCurrentlyVisible(const XMFLOAT3& worldPosition)
{
    const float radius = static_cast<float>(std::max(1, g_game.mapRevealRadius)) * kWorldGridStep;
    const float dx = worldPosition.x - g_game.shipPosition.x;
    const float dz = worldPosition.z - g_game.shipPosition.z;
    return dx * dx + dz * dz <= radius * radius;
}

bool IsWorldMapPositionPreviouslyExplored(const XMFLOAT3& worldPosition)
{
    constexpr float kExploredDiscRadiusCells = 0.72f;
    const float radius = kWorldGridStep * kExploredDiscRadiusCells;
    const float radiusSq = radius * radius;
    for (const std::pair<int, int>& reveal : g_game.mapRevealedCells)
    {
        const XMFLOAT3 revealCenter = GridToWorldPosition(reveal.first, reveal.second);
        const float dx = worldPosition.x - revealCenter.x;
        const float dz = worldPosition.z - revealCenter.z;
        if (dx * dx + dz * dz <= radiusSq)
        {
            return true;
        }
    }

    const auto grid = WorldToGridPosition(worldPosition);
    return IsGridPreviouslyExplored(grid.first, grid.second);
}

int TierFromGrid(int gridX, int gridZ)
{
    const int distance = GridDistance(0, 0, gridX, gridZ);
    if (distance <= 1) return 1;
    if (distance <= 3) return 2;
    if (distance <= 5) return 3;
    return 4;
}

int ItemIndexForTier(ItemKind kind, int tier, int variant = 0)
{
    const int clampedTier = std::clamp(tier, 0, 4);
    int seen = 0;
    int fallback = -1;
    for (int i = 0; i < static_cast<int>(kItems.size()); ++i)
    {
        const ItemDef& item = kItems[static_cast<size_t>(i)];
        if (item.kind != kind)
        {
            continue;
        }
        if (item.tier <= clampedTier)
        {
            fallback = i;
        }
        if (item.tier == clampedTier)
        {
            if (seen == variant)
            {
                return i;
            }
            ++seen;
        }
    }
    return fallback >= 0 ? fallback : 0;
}

int ItemVariantCountForTier(ItemKind kind, int tier)
{
    const int clampedTier = std::clamp(tier, 0, 4);
    int count = 0;
    for (const ItemDef& item : kItems)
    {
        if (item.kind == kind && item.tier == clampedTier)
        {
            ++count;
        }
    }
    return count;
}

int DisplayWeaponItemIndex(ItemKind kind, int tier, int variant)
{
    std::array<int, kItemCount> candidates{};
    int count = 0;
    const int clampedTier = std::clamp(tier, 1, 4);
    for (int i = 0; i < static_cast<int>(kItems.size()); ++i)
    {
        const ItemDef& item = kItems[static_cast<size_t>(i)];
        if (item.kind == kind && item.tier <= clampedTier)
        {
            candidates[static_cast<size_t>(count++)] = i;
        }
    }
    if (count <= 0)
    {
        return kind == ItemKind::Ranged ? 2 : 0;
    }
    int wrapped = variant % count;
    if (wrapped < 0)
    {
        wrapped += count;
    }
    return candidates[static_cast<size_t>(wrapped)];
}

int FootUnitMeleeDisplayItemIndex(FootUnitKind kind, int tier)
{
    switch (kind)
    {
    case FootUnitKind::PirateRaider:
        return tier >= 3 ? 40 : 38;
    case FootUnitKind::PirateSaboteur:
        return 38;
    case FootUnitKind::PirateBrute:
    case FootUnitKind::Troll:
        return 4;
    case FootUnitKind::Primitive:
        return tier >= 4 ? 41 : 39;
    case FootUnitKind::Pirate:
    case FootUnitKind::PirateGunner:
    default:
        return DisplayWeaponItemIndex(ItemKind::Melee, tier, tier);
    }
}

int FootUnitRangedDisplayItemIndex(FootUnitKind kind, int tier)
{
    if (kind == FootUnitKind::PirateGunner)
    {
        return DisplayWeaponItemIndex(ItemKind::Ranged, tier, tier);
    }
    if (tier >= 4)
    {
        return 14;
    }
    return DisplayWeaponItemIndex(ItemKind::Ranged, tier, 0);
}

enum class ShopOfferType
{
    Item,
    Food,
    Rum,
    Fuel,
    ShipMaterials,
    Repair,
    CannonInstall,
    RoundShot,
    ChainShot,
    GrapeShot
};

struct ShopOffer
{
    ShopOfferType type = ShopOfferType::Item;
    int itemIndex = -1;
    int amount = 1;
    int price = 0;
    const char* label = "";
    int stock = 1;
};

struct ShopGridPlacement
{
    int x = 0;
    int y = 0;
    int width = 1;
    int height = 1;
};

bool BuyNavalShipyardOffer(const ShopOffer& offer);
bool IsNavalShipyardOffer(ShopOfferType type)
{
    return type == ShopOfferType::CannonInstall || type == ShopOfferType::RoundShot ||
        type == ShopOfferType::ChainShot || type == ShopOfferType::GrapeShot;
}
constexpr int kShipyardAmmoLimit = 999;

constexpr int kShopGridColumns = 10;
constexpr int kShopGridRows = 8;
constexpr float kShopGridLeft = 0.108f;
constexpr float kShopGridTop = 0.286f;
constexpr float kShopGridCellY = 0.042f;
constexpr float kShopGridGapY = 0.004f;
constexpr float kShopPackLeft = 0.590f;
constexpr float kShopPackTop = 0.286f;
constexpr float kShopDeliveryLeft = 0.108f;
constexpr float kShopDeliveryTop = 0.676f;
constexpr float kShopDeliveryWidth = 0.400f;
constexpr float kShopDeliveryHeight = 0.058f;

uint64_t BuiltInStorageChestId()
{
    const auto chest = std::find_if(
        g_game.shipStations.begin(),
        g_game.shipStations.end(),
        [](const ShipStation& station)
        {
            return station.kind == ShipStationKind::StorageChest && station.area == ShipArea::Deck;
        });
    return chest != g_game.shipStations.end() ? chest->stableId : 0;
}

int ShopStorageContainer()
{
    return std::clamp(g_game.shopStorageContainer, kInventoryContainerBackpack, kInventoryContainerShipChest);
}

bool ShopStorageContainerAvailable(int container)
{
    if (container == kInventoryContainerBackpack) return true;
    if (container == kInventoryContainerShipChest) return g_game.shopStorageChestId != 0;
    return InventoryContainerGridSize(container).width > 0;
}

bool InventorySlotMatchesShopStorage(int slot)
{
    const int container = ShopStorageContainer();
    if (slot < 0 || slot >= static_cast<int>(g_game.inventory.size()) ||
        g_game.inventoryContainer[static_cast<size_t>(slot)] != container)
    {
        return false;
    }
    return container != kInventoryContainerShipChest ||
        g_game.inventoryChestId[static_cast<size_t>(slot)] == g_game.shopStorageChestId;
}

const char* ShopStorageContainerName(int container)
{
    switch (container)
    {
    case kInventoryContainerBackpack: return "PACK";
    case kInventoryContainerClothing: return "CLOTH";
    case kInventoryContainerPocketA: return "POCKET A";
    case kInventoryContainerPocketB: return "POCKET B";
    case kInventoryContainerShipChest: return "SHIP";
    default: return "PACK";
    }
}

float ShopGridCellX() { return HudXFromY(kShopGridCellY);
}
float ShopGridGapX() { return HudXFromY(kShopGridGapY);
}

std::vector<ShopGridPlacement> BuildShopGridPlacements(const std::vector<ShopOffer>& offers)
{
    std::array<bool, kShopGridColumns * kShopGridRows> occupied{};
    std::vector<ShopGridPlacement> placements(offers.size());
    for (size_t i = 0; i < offers.size(); ++i)
    {
        ItemGridSize size = offers[i].type == ShopOfferType::Item
            ? ItemBackpackGridSize(offers[i].itemIndex)
            : ItemGridSize{2, 1};
        size.width = std::clamp(size.width, 1, kShopGridColumns);
        size.height = std::clamp(size.height, 1, kShopGridRows);
        bool placed = false;
        for (int y = 0; y + size.height <= kShopGridRows && !placed; ++y)
        {
            for (int x = 0; x + size.width <= kShopGridColumns; ++x)
            {
                bool free = true;
                for (int cy = 0; cy < size.height && free; ++cy)
                    for (int cx = 0; cx < size.width; ++cx)
                        if (occupied[static_cast<size_t>((y + cy) * kShopGridColumns + x + cx)]) { free = false; break; }
                if (!free) continue;
                placements[i] = {x, y, size.width, size.height};
                for (int cy = 0; cy < size.height; ++cy)
                    for (int cx = 0; cx < size.width; ++cx)
                        occupied[static_cast<size_t>((y + cy) * kShopGridColumns + x + cx)] = true;
                placed = true;
                break;
            }
        }
        if (!placed) placements[i] = {static_cast<int>(i % kShopGridColumns), kShopGridRows - 1, 1, 1};
    }
    return placements;
}

uint32_t MixShopSeed(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return value;
}

int CurrentShopStockCycle()
{
    return std::max(0, static_cast<int>(g_game.gameTimeSeconds / kGameDaySeconds));
}

uint32_t SceneShopSeed(int shopIndex, ShopKind kind)
{
    uint32_t seed = g_game.worldSeed;
    seed ^= static_cast<uint32_t>((g_game.mapShipX + 64) * 73856093);
    seed ^= static_cast<uint32_t>((g_game.mapShipZ + 64) * 19349663);
    seed ^= static_cast<uint32_t>((shopIndex + 1) * 83492791);
    seed ^= static_cast<uint32_t>(static_cast<int>(kind) * 2654435761u);
    seed ^= static_cast<uint32_t>((CurrentShopStockCycle() + 1) * 97531);
    return MixShopSeed(seed);
}

int ShopPricePercentFromSeed(uint32_t seed, ShopKind kind)
{
    seed ^= static_cast<uint32_t>(static_cast<int>(kind) * 0x9e3779b9u);
    const int swing = static_cast<int>(MixShopSeed(seed) % 31u) - 12;
    int percent = 100 + swing;
    if (kind == ShopKind::Shipyard)
    {
        percent += 8;
    }
    else if (kind == ShopKind::Tavern || kind == ShopKind::Food)
    {
        percent -= 3;
    }
    return std::clamp(percent, 82, 128);
}

int ShopBuyPrice(int basePrice)
{
    return std::max(1, (std::max(1, basePrice) * std::max(20, g_game.activeShopPricePercent) + 50) / 100);
}

int TradeGoodDemandPercent(int itemIndex)
{
    const ItemDef& item = Item(itemIndex);
    if (item.kind != ItemKind::TradeGood)
    {
        return 50;
    }

    uint32_t seed = g_game.activeShopSeed ^ static_cast<uint32_t>((itemIndex + 7) * 1103515245u);
    int demand = 62 + static_cast<int>(MixShopSeed(seed) % 82u);
    if (g_game.activeShop == ShopKind::General || g_game.activeShop == ShopKind::Tavern)
    {
        demand += 8;
    }
    else if (g_game.activeShop == ShopKind::Food)
    {
        demand += item.tier <= 2 ? 10 : -4;
    }
    else if (g_game.activeShop == ShopKind::Shipyard)
    {
        demand -= 10;
    }
    return std::clamp(demand, 45, 155);
}

int ItemSellPrice(int itemIndex)
{
    if (itemIndex < 0)
    {
        return 0;
    }
    const ItemDef& item = Item(itemIndex);
    if (item.kind == ItemKind::TradeGood)
    {
        const int holdBonus = static_cast<int>(std::round(static_cast<float>(ShipCargoHoldModuleCount()) * 3.5f));
        const int loadPenalty = static_cast<int>(std::round(ShipCargoLoadRatio() * 6.0f));
        const int adjustedDemand = std::clamp(TradeGoodDemandPercent(itemIndex) + holdBonus - loadPenalty, 45, 168);
        return std::max(1, (item.price * adjustedDemand + 50) / 100);
    }
    return std::max(1, item.price / 2);
}

void ShuffleItemIndices(std::vector<int>& indices, uint32_t seed)
{
    for (size_t i = 0; i < indices.size(); ++i)
    {
        const size_t remaining = indices.size() - i;
        const size_t j = i + static_cast<size_t>(RandomRange(seed, 0.0f, static_cast<float>(remaining)));
        std::swap(indices[i], indices[std::min(j, indices.size() - 1)]);
    }
}

std::vector<ShopOffer> ItemOffersForShopTier(ItemKind kind, int tier, int stockLimit = 6)
{
    std::vector<ShopOffer> offers;
    std::vector<int> candidates;
    const int clampedTier = std::clamp(tier, 1, 4);
    for (int i = 0; i < static_cast<int>(kItems.size()); ++i)
    {
        const ItemDef& item = kItems[static_cast<size_t>(i)];
        if (item.kind == kind && item.tier > 0 && item.tier <= clampedTier)
        {
            candidates.push_back(i);
        }
    }

    ShuffleItemIndices(candidates, g_game.activeShopSeed ^ static_cast<uint32_t>(static_cast<int>(kind) * 0x45d9f3bu));
    const int count = std::min(std::max(1, stockLimit), static_cast<int>(candidates.size()));
    for (int i = 0; i < count; ++i)
    {
        const int itemIndex = candidates[static_cast<size_t>(i)];
        const ItemDef& item = Item(itemIndex);
        offers.push_back({ShopOfferType::Item, itemIndex, 1, ShopBuyPrice(item.price), item.name});
    }
    return offers;
}

bool IsHomePortShopContext()
{
    if (g_game.activeWorldIslandIndex < 0 ||
        g_game.activeWorldIslandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return false;
    }
    const Island& island = g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)];
    return island.gridX == kGoldenSliceHomePortGridX &&
        island.gridZ == kGoldenSliceHomePortGridZ;
}

std::vector<ShopOffer> BuildHomePortArmoryOffers()
{
    // The first town is authored onboarding content, not a random economy
    // roll. One affordable representative of every combat route is always
    // visible so the player's first weapon is a deliberate purchase.
    constexpr std::array<int, 7> starterWeapons{{
        1,  // cutlass
        38, // dagger
        4,  // axe
        39, // boarding pike
        2,  // pistol
        5,  // musket
        kBowItemIndex
    }};
    std::vector<ShopOffer> offers;
    offers.reserve(starterWeapons.size() + 2);
    for (int itemIndex : starterWeapons)
    {
        const ItemDef& item = Item(itemIndex);
        offers.push_back({
            ShopOfferType::Item,
            itemIndex,
            1,
            ShopBuyPrice(item.price),
            item.name});
    }
    offers.push_back({ShopOfferType::Item, kAmmoItemIndex,
        kAmmoStackLimit, ShopBuyPrice(Item(kAmmoItemIndex).price * kAmmoStackLimit), "PISTOL AMMO"});
    offers.push_back({ShopOfferType::Item, kArrowItemIndex,
        kAmmoStackLimit, ShopBuyPrice(Item(kArrowItemIndex).price * kAmmoStackLimit), "ARROW BUNDLE"});
    return offers;
}

std::vector<ShopOffer> BuildShopOffers(ShopKind shop)
{
    if (shop == ShopKind::Melee && IsHomePortShopContext())
    {
        return BuildHomePortArmoryOffers();
    }
    const int tier = CurrentShopTier();
    switch (shop)
    {
    case ShopKind::Melee:
        return ItemOffersForShopTier(ItemKind::Melee, tier, 5);
    case ShopKind::Ranged:
    {
        std::vector<ShopOffer> offers = ItemOffersForShopTier(ItemKind::Ranged, tier, 5);
        offers.push_back({ShopOfferType::Item, kArrowItemIndex, kAmmoStackLimit, ShopBuyPrice(Item(kArrowItemIndex).price * kAmmoStackLimit), "ARROW BUNDLE"});
        return offers;
    }
    case ShopKind::Tavern:
        return {
            {ShopOfferType::Item, kRumItemIndex, 1, ShopBuyPrice(Item(kRumItemIndex).price), Item(kRumItemIndex).name},
            {ShopOfferType::Rum, -1, 2 + tier, ShopBuyPrice(12 + tier * 4), "RUM STOCK"},
            {ShopOfferType::Item, ItemIndexForTier(ItemKind::TradeGood, std::min(tier, 2), static_cast<int>(g_game.activeShopSeed % 2u)), 1, ShopBuyPrice(Item(ItemIndexForTier(ItemKind::TradeGood, std::min(tier, 2), static_cast<int>(g_game.activeShopSeed % 2u))).price), Item(ItemIndexForTier(ItemKind::TradeGood, std::min(tier, 2), static_cast<int>(g_game.activeShopSeed % 2u))).name}};
    case ShopKind::General:
    {
        std::vector<ShopOffer> offers{
            {ShopOfferType::ShipMaterials, -1, 6, ShopBuyPrice(36), "UNIVERSAL SUPPLIES"},
            {ShopOfferType::Item, 8, 1, ShopBuyPrice(Item(8).price), Item(8).name},
            {ShopOfferType::Item, 9, 1, ShopBuyPrice(Item(9).price), Item(9).name},
            {ShopOfferType::Item, 7, 1, ShopBuyPrice(Item(7).price), Item(7).name},
            {ShopOfferType::Item, kCoconutItemIndex, 1, ShopBuyPrice(Item(kCoconutItemIndex).price), Item(kCoconutItemIndex).name},
            {ShopOfferType::Item, kMediumWaterskinItemIndex, 1, ShopBuyPrice(Item(kMediumWaterskinItemIndex).price), Item(kMediumWaterskinItemIndex).name},
            {ShopOfferType::Fuel, -1, 8 + tier * 3, ShopBuyPrice(16 + tier * 6), "FUEL CASK"},

        };
        std::vector<ShopOffer> books = ItemOffersForShopTier(ItemKind::Book, std::min(tier, 2), 2);
        std::vector<ShopOffer> grapples = ItemOffersForShopTier(ItemKind::Grapple, tier, 2);
        std::vector<ShopOffer> clothing = ItemOffersForShopTier(ItemKind::Clothing, tier, 1);
        std::vector<ShopOffer> pockets = ItemOffersForShopTier(ItemKind::Pocket, tier, 2);
        std::vector<ShopOffer> goods = ItemOffersForShopTier(ItemKind::TradeGood, tier, 1);
        std::vector<ShopOffer> throwables = ItemOffersForShopTier(ItemKind::Throwable, tier, 3);
        offers.insert(offers.end(), books.begin(), books.end());
        offers.insert(offers.end(), grapples.begin(), grapples.end());
        offers.insert(offers.end(), clothing.begin(), clothing.end());
        offers.insert(offers.end(), pockets.begin(), pockets.end());
        offers.insert(offers.end(), goods.begin(), goods.end());
        offers.insert(offers.end(), throwables.begin(), throwables.end());
        return offers;
    }
    case ShopKind::Bookstore:
        return ItemOffersForShopTier(ItemKind::Book, tier, 6);
    case ShopKind::Shipyard:
        return {
            {ShopOfferType::CannonInstall, -1, 1, ShopBuyPrice(120), "INSTALL CANNON"},
            {ShopOfferType::RoundShot, -1, 10, ShopBuyPrice(20), "ROUND SHOT"},
            {ShopOfferType::ChainShot, -1, 10, ShopBuyPrice(30), "CHAIN SHOT"},
            {ShopOfferType::GrapeShot, -1, 10, ShopBuyPrice(25), "GRAPE SHOT"},
            {ShopOfferType::ShipMaterials, -1, 6, ShopBuyPrice(36), "UNIVERSAL SUPPLIES"},
            {ShopOfferType::Fuel, -1, 12 + tier * 5, ShopBuyPrice(20 + tier * 8), "ENGINE FUEL"},
            {ShopOfferType::Item, ItemIndexForTier(ItemKind::Grapple, tier, 0), 1, ShopBuyPrice(Item(ItemIndexForTier(ItemKind::Grapple, tier, 0)).price), Item(ItemIndexForTier(ItemKind::Grapple, tier, 0)).name},

        };
    case ShopKind::Food:
        return {
            {ShopOfferType::Item, 9, 1, ShopBuyPrice(Item(9).price), Item(9).name},
            {ShopOfferType::Item, kCoconutItemIndex, 1, ShopBuyPrice(Item(kCoconutItemIndex).price), Item(kCoconutItemIndex).name},
            {ShopOfferType::Item, kWatermelonItemIndex, 1, ShopBuyPrice(Item(kWatermelonItemIndex).price), Item(kWatermelonItemIndex).name},
            {ShopOfferType::Item, kSmallWaterskinItemIndex, 1, ShopBuyPrice(Item(kSmallWaterskinItemIndex).price), Item(kSmallWaterskinItemIndex).name},
            {ShopOfferType::Item, kMediumWaterskinItemIndex, 1, ShopBuyPrice(Item(kMediumWaterskinItemIndex).price), Item(kMediumWaterskinItemIndex).name},
            {ShopOfferType::Item, kLargeWaterskinItemIndex, 1, ShopBuyPrice(Item(kLargeWaterskinItemIndex).price), Item(kLargeWaterskinItemIndex).name},
            {ShopOfferType::Food, -1, 4 + tier * 2, ShopBuyPrice(14 + tier * 5), "FOOD STOCK"},
            {ShopOfferType::Fuel, -1, 6 + tier * 2, ShopBuyPrice(14 + tier * 5), "LAMP OIL"},

        };
    case ShopKind::Trinket:
    {
        std::vector<ShopOffer> offers = ItemOffersForShopTier(ItemKind::Trinket, tier, 4);
        std::vector<ShopOffer> clothing = ItemOffersForShopTier(ItemKind::Clothing, tier, 2);
        std::vector<ShopOffer> pockets = ItemOffersForShopTier(ItemKind::Pocket, tier, 3);
        offers.insert(offers.end(), clothing.begin(), clothing.end());
        offers.insert(offers.end(), pockets.begin(), pockets.end());
        return offers;
    }
    default:
        return {};
    }
}

struct OriginalShopOfferCacheCpu
{
    bool valid = false;
    ShopKind shop = ShopKind::General;
    int tier = -1;
    int pricePercent = -1;
    uint32_t seed = 0;
    std::vector<ShopOffer> offers;
};
std::vector<OriginalShopOfferCacheCpu>& OriginalShopOfferCachesCpu()
{
    static std::vector<OriginalShopOfferCacheCpu> caches;
    return caches;
}
std::vector<ShopOffer>& ShopOffers(ShopKind shop)
{
    auto& caches=OriginalShopOfferCachesCpu();
    const int tier = CurrentShopTier();
    const int pricePercent = g_game.activeShopPricePercent;
    const uint32_t seed = g_game.activeShopSeed;
    for (OriginalShopOfferCacheCpu& cache : caches)
    {
        if (cache.valid && cache.shop == shop && cache.tier == tier &&
            cache.pricePercent == pricePercent && cache.seed == seed)
        {
            return cache.offers;
        }
    }

    OriginalShopOfferCacheCpu cache;
    cache.offers = BuildShopOffers(shop);
    cache.shop = shop;
    cache.tier = tier;
    cache.pricePercent = pricePercent;
    cache.seed = seed;
    cache.valid = true;
    caches.push_back(std::move(cache));
    return caches.back().offers;
}
const std::vector<ShopOffer>& ReadOnlyExistingShopOffersCpu(ShopKind shop)
{
    const int tier=CurrentShopTier();
    const int pricePercent=g_game.activeShopPricePercent;
    const uint32_t seed=g_game.activeShopSeed;
    for(const auto& cache:OriginalShopOfferCachesCpu())
        if(cache.valid&&cache.shop==shop&&cache.tier==tier&&cache.pricePercent==pricePercent&&cache.seed==seed)
            return cache.offers;
    // Close never constructs stock or changes an original cache transaction.
    throw std::runtime_error("Original Shop offer cache changed after the once-render producer.");
}

bool ShopOfferInStock(const ShopOffer& offer)
{
    if (offer.type == ShopOfferType::CannonInstall) return MountedCannonCount() < ShipCannonSlotLimit();
    if (offer.type == ShopOfferType::RoundShot) return g_game.ship.roundShot <= kShipyardAmmoLimit - offer.amount;
    if (offer.type == ShopOfferType::ChainShot) return g_game.ship.chainShot <= kShipyardAmmoLimit - offer.amount;
    if (offer.type == ShopOfferType::GrapeShot) return g_game.ship.grapeShot <= kShipyardAmmoLimit - offer.amount;
    return offer.stock > 0;
}

void ConsumeShopOfferStock(int offerIndex)
{
    std::vector<ShopOffer>& offers = ShopOffers(g_game.activeShop);
    if (offerIndex >= 0 && offerIndex < static_cast<int>(offers.size()))
    {
        ShopOffer& offer = offers[static_cast<size_t>(offerIndex)];
        // Ship services are repeatable; installed mounts and the ammo account
        // are the ownership/capacity authority, independent of UI cache life.
        if (IsNavalShipyardOffer(offer.type)) return;
        offer.stock = std::max(0, offer.stock - 1);
    }
}

bool ShopHasKind(const Island& island, ShopKind kind)
{
    for (int i = 0; i < island.shopCount; ++i)
    {
        if (island.shops[static_cast<size_t>(i)] == kind)
        {
            return true;
        }
    }
    return false;
}

int FindSceneShopIndex(ShopKind kind)
{
    for (int i = 0; i < g_game.sceneShopCount; ++i)
    {
        if (g_game.sceneShopKinds[static_cast<size_t>(i)] == kind)
        {
            return i;
        }
    }
    return -1;
}

void AssignTownShops(Island& island, uint32_t& seed)
{
    if (island.gridX == kGoldenSliceHomePortGridX &&
        island.gridZ == kGoldenSliceHomePortGridZ)
    {
        island.shopCount = 6;
        island.shops = {{
            ShopKind::Melee,
            ShopKind::General,
            ShopKind::Tavern,
            ShopKind::Food,
            ShopKind::Ranged,
            ShopKind::Shipyard}};
        return;
    }
    std::array<ShopKind, 8> pool{
        ShopKind::Melee,
        ShopKind::Ranged,
        ShopKind::Tavern,
        ShopKind::General,
        ShopKind::Shipyard,
        ShopKind::Food,
        ShopKind::Trinket,
        ShopKind::Bookstore};

    for (size_t i = 0; i < pool.size(); ++i)
    {
        const size_t j = i + static_cast<size_t>(RandomRange(seed, 0.0f, static_cast<float>(pool.size() - i)));
        std::swap(pool[i], pool[std::min(j, pool.size() - 1)]);
    }

    int count = 1;
    switch (island.townSize)
    {
    case TownSize::Small: count = 1 + static_cast<int>(RandomRange(seed, 0.0f, 2.0f)); break;
    case TownSize::Medium: count = 3 + static_cast<int>(RandomRange(seed, 0.0f, 2.0f)); break;
    case TownSize::Large: count = 5 + static_cast<int>(RandomRange(seed, 0.0f, 2.0f)); break;
    default: count = 1; break;
    }

    island.shopCount = std::clamp(count, 1, static_cast<int>(island.shops.size()));
    for (int i = 0; i < island.shopCount; ++i)
    {
        island.shops[static_cast<size_t>(i)] = pool[static_cast<size_t>(i)];
    }
}

CrewWorkPriority NextWorkPriority(CrewWorkPriority priority)
{
    switch (priority)
    {
    case CrewWorkPriority::Auto: return CrewWorkPriority::Cannon;
    case CrewWorkPriority::Cannon: return CrewWorkPriority::Cooking;
    case CrewWorkPriority::Cooking: return CrewWorkPriority::Fishing;
    case CrewWorkPriority::Fishing: return CrewWorkPriority::Repair;
    case CrewWorkPriority::Repair: return CrewWorkPriority::Care;
    case CrewWorkPriority::Care: return CrewWorkPriority::Cleaning;
    case CrewWorkPriority::Cleaning: return CrewWorkPriority::Watch;
    case CrewWorkPriority::Watch: return CrewWorkPriority::Auto;
    default: return CrewWorkPriority::Auto;
    }
}

void GainExperience(float amount)
{
    g_game.playerStats.experience += amount * PlayerXpBonus();
    float needed = 40.0f + static_cast<float>(g_game.playerStats.level - 1) * 22.0f;
    while (g_game.playerStats.experience >= needed)
    {
        g_game.playerStats.experience -= needed;
        ++g_game.playerStats.level;
        g_game.playerStats.statPoints += 2;
        needed = 40.0f + static_cast<float>(g_game.playerStats.level - 1) * 22.0f;
    }
}

XMFLOAT3 ShipForward(float yaw)
{
    return XMFLOAT3(std::sin(yaw), 0.0f, std::cos(yaw));
}

XMFLOAT3 ShipRight(float yaw)
{
    return XMFLOAT3(std::cos(yaw), 0.0f, -std::sin(yaw));
}

float WrapAngle(float angle)
{
    angle = std::fmod(angle + kPi, kPi * 2.0f);
    if (angle < 0.0f)
    {
        angle += kPi * 2.0f;
    }
    return angle - kPi;
}

float ClampCameraPitch(float pitch)
{
    return std::clamp(pitch, -kCameraPitchLimit, kCameraPitchLimit);
}

XMFLOAT3 CameraForward(float yaw, float pitch)
{
    const float cp = std::cos(pitch);
    return XMFLOAT3(std::sin(yaw) * cp, std::sin(pitch), std::cos(yaw) * cp);
}

XMFLOAT3 CameraUp(float yaw, float pitch)
{
    const XMFLOAT3 forwardFloat = CameraForward(yaw, pitch);
    const XMVECTOR forward = XMLoadFloat3(&forwardFloat);
    const XMFLOAT3 rightFloat = ShipRight(yaw);
    const XMVECTOR right = XMLoadFloat3(&rightFloat);
    XMFLOAT3 up{};
    XMStoreFloat3(&up, XMVector3Normalize(XMVector3Cross(forward, right)));
    return up;
}

float CharacterRenderYaw(float yaw)
{
    return yaw + kPi;
}

XMFLOAT3 ShipLocalToWorld(const XMFLOAT3& local, const XMFLOAT3& origin, float yaw)
{
    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 right = ShipRight(yaw);
    return {
        origin.x + right.x * local.x + forward.x * local.z,
        origin.y + local.y,
        origin.z + right.z * local.x + forward.z * local.z};
}

float SeaWaveHeightAt(float x, float z, float timeSeconds);
float SeaWaveCrestAt(float x, float z, float timeSeconds);
float SeaWaveIntensity(float timeSeconds);
float ShipPhysicsWaveHeightAt(float x, float z, float timeSeconds);
float ShipPhysicsWaveCrestAt(float x, float z, float timeSeconds);
float OceanWaveSetAt(float x, float z, float timeSeconds);

struct ShipVisualPose
{
    float bob = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
};

#include "gameplay/ships/pirate_ship_visual_placement_original_cpu.h"

namespace Tidebreak { inline bool Active(); inline bool InStory(); void ApplyStoryPose(const ShipBattleEnemyShip&,XMFLOAT3&,bool); void PlayerPose(ShipVisualPose&); void OtherVesselPosition(XMFLOAT3&); void OtherVesselRotation(XMFLOAT3&); }
ShipVisualPose CurrentShipVisualPose()
{
    auto pose=CurrentShipVisualPoseOriginalCpu(g_game);
    Tidebreak::PlayerPose(pose);
    return pose;
}

XMMATRIX ShipVisualRotationMatrix(float yaw)
{
    return ShipVisualRotationMatrixOriginalCpu(ShipVisualPlacementDefaultSourcesCpu{},yaw);
}

XMMATRIX ShipVisualWorldMatrix(const XMFLOAT3& origin, float yaw)
{
    return ShipVisualWorldMatrixOriginalCpu(ShipVisualPlacementDefaultSourcesCpu{},origin,yaw);
}

XMMATRIX ShipVisualObjectWorldMatrix(const Object& object, const XMMATRIX& shipWorld);

XMMATRIX ShipVisualObjectWorldMatrix(const Object& object, const XMFLOAT3& origin, float yaw)
{
    return ShipVisualObjectWorldMatrix(object, ShipVisualWorldMatrix(origin, yaw));
}

XMMATRIX ShipVisualObjectWorldMatrix(const Object& object, const XMMATRIX& shipWorld)
{
    const XMMATRIX scale = XMMatrixScaling(object.scale.x, object.scale.y, object.scale.z);
    const XMMATRIX localRotation = XMMatrixRotationRollPitchYaw(
        object.rotation.x,
        object.rotation.y,
        object.rotation.z);
    const XMMATRIX localTranslation = XMMatrixTranslation(
        object.position.x,
        object.position.y,
        object.position.z);
    return scale * localRotation * localTranslation * shipWorld;
}

XMFLOAT3 ShipVisualLocalToWorld(const XMFLOAT3& local, const XMFLOAT3& origin, float yaw)
{
    return ShipVisualLocalToWorldOriginalCpu(ShipVisualPlacementDefaultSourcesCpu{},local,origin,yaw);
}

XMFLOAT3 ShipVisualWorldToLocal(const XMFLOAT3& world, const XMFLOAT3& origin, float yaw)
{
    return ShipVisualWorldToLocalOriginalCpu(ShipVisualPlacementDefaultSourcesCpu{},world,origin,yaw);
}

bool IsInsideShipHullWaterlineWorld(const XMFLOAT3& world, float margin = 0.0f)
{
    return IsInsideShipHullWaterlineLocal(
        ShipVisualWorldToLocal(world, g_game.shipPosition, g_game.shipYaw),
        margin);
}

bool FixedShipWorldSupport(const XMFLOAT3& position, float maxY, float& outGroundY)
{
    const XMMATRIX world = ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw);
    static ShipHullSupportCache cache;
    cache.Refresh(g_ownShipHullKind,world);
    float best = -1e30f, lowest = 1e30f;
    bool found = cache.Query(position,maxY,best,lowest);
    {
        NavalPerformanceTimer timer(g_navalPerformance.railMs);
        static ShipHullRailSupportCache railCache;
        railCache.Refresh(g_ownShipHullKind,world);
        float railBest, railLowest;
        if (railCache.Query(position,maxY,railBest,railLowest))
        { best = std::max(best,railBest); found = true; }
        lowest = std::min(lowest,railLowest);
    }
    // Never step up through the bottom of the ship. Above the lowest deck,
    // allow the caller's full step height so a frame crossing two risers works.
    if (position.y < lowest-0.10f) return false;
    if (found) outGroundY = best;
    return found;
}

#include "gameplay/naval/pirate_naval_decks.h"
#include "gameplay/naval/pirate_naval_connection.h"

float WorldDeckGroundYAtLocal(const XMFLOAT3& local)
{
    {
        XMFLOAT3 support = local;
        FixedShipLocalWalkSupport(local, local.y+0.10f, support.y);
        return ShipVisualLocalToWorld(support, g_game.shipPosition, g_game.shipYaw).y;
    }
}

float WorldDeckGroundYAtWorldXZ(const XMFLOAT3& worldPosition)
{
    {
        float height = worldPosition.y;
        FixedShipWorldSupport(worldPosition, worldPosition.y+0.10f, height);
        return height;
    }
}

XMFLOAT3 WorldDirectionToShipLocal(const XMFLOAT3& direction, float yaw)
{
    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 right = ShipRight(yaw);
    return {
        direction.x * right.x + direction.z * right.z,
        0.0f,
        direction.x * forward.x + direction.z * forward.z};
}

XMFLOAT3 Direction2D(const XMFLOAT3& from, const XMFLOAT3& to)
{
    const float dx = to.x - from.x;
    const float dz = to.z - from.z;
    const float length = std::sqrt(dx * dx + dz * dz);
    if (length < 0.001f)
    {
        return XMFLOAT3(0.0f, 0.0f, 1.0f);
    }
    return XMFLOAT3(dx / length, 0.0f, dz / length);
}

EditorAccessSettings CurrentEditorAccessSettings()
{
    EditorAccessSettings settings = g_editorAccessSettings;
    SanitizeEditorAccessSettings(settings);
    return settings;
}

float LandingRampGapBackZ()
{
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    return settings.landingRampCenterZ - settings.landingRampWidth * 0.5f;
}

float LandingRampGapForwardZ()
{
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    return settings.landingRampCenterZ + settings.landingRampWidth * 0.5f;
}

XMFLOAT3 LandingRampTopExitLocal()
{
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    return {settings.landingRampTopX, kDeckGroundY, settings.landingRampCenterZ};
}

XMFLOAT3 LandingRampBottomExitLocal()
{
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    return {settings.landingRampBottomX, 0.0f, settings.landingRampCenterZ};
}

XMFLOAT3 LandingRampRenderLocal()
{
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    return {(settings.landingRampTopX + settings.landingRampBottomX) * 0.5f, 0.0f, settings.landingRampCenterZ};
}

float LandingRampRenderYaw()
{
    return 0.0f;
}

float LandingRampSurfaceT(const XMFLOAT3& local)
{
    const EditorAccessSettings settings = CurrentEditorAccessSettings();
    const float span = std::max(0.001f, settings.landingRampBottomX - settings.landingRampTopX);
    return Clamp01((settings.landingRampBottomX - local.x) / span);
}

float LandingRampLocalGroundY(const XMFLOAT3& local)
{
    return LandingRampSurfaceT(local) * kDeckGroundY;
}

float Dot2D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return a.x * b.x + a.z * b.z;
}

float Cross2D(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return a.x * b.z - a.z * b.x;
}

bool IsWorldIslandWalk()
{
    return g_game.scene == SceneKind::WorldMap &&
        g_game.mode == PlayerMode::IslandWalk &&
        g_game.activeWorldIslandIndex >= 0 &&
        g_game.activeWorldIslandIndex < static_cast<int>(g_game.islands.size());
}

bool IsIslandInteractionScene()
{
    return IsWorldIslandWalk();
}

bool HasLoadedWorldIslandInteractions()
{
    return g_loadedWorldIslandInteractions >= 0 &&
        g_loadedWorldIslandInteractions < static_cast<int>(g_game.islands.size());
}

template<class OriginalState>
bool IsWorldDeckWalkOriginalCpu(const OriginalState& state)
{
    return state.scene == SceneKind::WorldMap && state.mode == PlayerMode::DeckWalk;
}

bool IsWorldDeckWalk()
{
    return IsWorldDeckWalkOriginalCpu(g_game);
}

bool IsWorldSwimming()
{
    return g_game.scene == SceneKind::WorldMap && g_game.mode == PlayerMode::Swimming;
}

bool IsInsideWorldShipDeckPosition(const XMFLOAT3& position, float margin);

bool IsActiveWorldIslandTown()
{
    return IsWorldIslandWalk() &&
        g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)].kind == IslandKind::Town;
}

bool IsOnLandingDeck(const XMFLOAT3& position)
{
    // DeckWalk is an input/state mode, not proof that the actor still has ship
    // support after crossing the rail opening.
    return IsWorldDeckWalk() && IsInsideWorldShipDeckPosition(position, 0.04f);
}

bool IsInsideWorldShipDeckLocal(const XMFLOAT3& local, float margin = 0.0f)
{
    (void)margin;
    float ground = 0.0f;
    return FixedShipLocalWalkSupport(local, 1e30f, ground);
}

bool NearestWorldShipDeckLocal(const XMFLOAT3& local, float maxDistance, XMFLOAT3& outLocal)
{
    {
        // Used by boarding/grapple recovery, never snap onto an upper floor
        // through a ceiling. Find nearby supported points at the actor's level.
        bool found = false;
        float best = maxDistance*maxDistance;
        for (const auto& tri : ShipHullSupportTriangles(g_ownShipHullKind))
        {
            const XMFLOAT3 a = FixedShipPoint(tri.a), b = FixedShipPoint(tri.b), c = FixedShipPoint(tri.c);
            XMFLOAT3 p{(a.x+b.x+c.x)/3.0f, (a.y+b.y+c.y)/3.0f, (a.z+b.z+c.z)/3.0f};
            float directY = 0.0f;
            if (FixedShipTriangleHeight(local, a, b, c, directY)) p = {local.x,directY,local.z};
            const float d = (p.x-local.x)*(p.x-local.x)+(p.z-local.z)*(p.z-local.z);
            if (d <= best && p.y <= local.y+0.10f) { best=d; outLocal=p; found=true; }
        }
        return found;
    }
}

float SceneSupportGroundY(const XMFLOAT3& position, float fallbackY, float actorRadius = kCaptainCollisionRadius);
float IslandWorldHeightAt(const Island& island, float worldX, float worldZ);
bool IsValidWorldIslandIndex(int islandIndex);
bool WorldPositionInsideIslandTerrain(const Island& island, const XMFLOAT3& position, float extraRadius);
int NearestWorldIslandAt(const XMFLOAT3& position, float extraRadius);
int ActiveWorldTerrainIslandAt(const XMFLOAT3& position, float extraRadius);
bool ClampPositionToWorldIslandTerrain(XMFLOAT3& position, int islandIndex, float actorRadius, float captureMargin);
bool WorldIslandSurfaceSupportAt(
    const XMFLOAT3& position,
    float actorRadius,
    float maxY,
    float& outGroundY,
    CharacterSupportState* outSupport = nullptr,
    bool updateContinuity = false);

bool IsInsideWorldShipDeckPosition(const XMFLOAT3& position, float margin = 0.0f)
{
    if (g_game.scene != SceneKind::WorldMap)
    {
        return false;
    }
    const XMFLOAT3 local = ShipVisualWorldToLocal(position, g_game.shipPosition, g_game.shipYaw);
    return IsInsideWorldShipDeckLocal(local, margin);
}

float PlayerWaterSurfaceY(const XMFLOAT3& position)
{
    return SeaWaveHeightAt(position.x, position.z, g_game.timeSeconds);
}

float PlayerSwimDecisionWaterY(const XMFLOAT3& position)
{
    const float visualWater = PlayerWaterSurfaceY(position);
    const float filteredWater = ShipPhysicsWaveHeightAt(position.x, position.z, g_game.timeSeconds);
    const float calmWaterline = 0.030f + SeaWaveIntensity(g_game.timeSeconds) * 0.060f;
    return std::min(visualWater - 0.08f, std::min(filteredWater + 0.04f, calmWaterline));
}

bool IsWorldSwimmingInWater()
{
    if (!IsWorldSwimming() || g_game.playerClimbingShipLadder)
    {
        return false;
    }
    const float waterContactY =
        PlayerWaterSurfaceY(g_game.captainPosition) +
        kSwimSurfaceOffset + 0.03f;
    return g_game.captainPosition.y <= waterContactY;
}

bool IsWorldSurfaceFloating()
{
    return IsWorldSwimmingInWater() &&
        g_game.playerWaterState == PlayerWaterState::SurfaceFloating &&
        g_game.captainPosition.y >= PlayerWaterSurfaceY(g_game.captainPosition) + kSwimSurfaceOffset - 0.35f;
}

bool IsShipDeckInteraction()
{
    return (g_game.scene == SceneKind::ShipDeck && g_game.shipArea == ShipArea::Deck) ||
        IsWorldDeckWalk();
}

template<class OriginalState>
bool IsLocalCombatSceneOriginalCpu(const OriginalState& state)
{
    return state.scene == SceneKind::ShipDeck ||
        state.scene == SceneKind::ActionArena;
}

bool IsLocalCombatScene()
{
    return IsLocalCombatSceneOriginalCpu(g_game);
}

XMFLOAT3 ShipStationScenePosition(const ShipStation& station)
{
    return g_game.scene == SceneKind::WorldMap
        ? ShipVisualLocalToWorld(station.position,g_game.shipPosition,g_game.shipYaw) : station.position;
}

float ShipStationLocalYaw(const ShipStation& station)
{
    return NormalizeShipStationYaw(station.yaw);
}

float ShipStationSceneYaw(const ShipStation& station)
{
    const float localYaw = ShipStationLocalYaw(station);
    if (g_game.scene == SceneKind::WorldMap)
    {
    return g_game.shipYaw + localYaw;
    }
    return localYaw;
}

void ConstrainIslandWalkPosition(XMFLOAT3& position, float actorRadius = kCaptainCollisionRadius)
{
    (void)position;
    (void)actorRadius;
}

void ConstrainShipAreaWalkPosition(XMFLOAT3& position)
{
    (void)position;
}

float SceneVisualGroundY(const XMFLOAT3& position)
{
    TownVisualGroundTimer visualGroundTimer;
    float groundY = 0.02f;
    if (g_game.scene == SceneKind::WorldMap)
    {
        const int islandIndex = ActiveWorldTerrainIslandAt(position, 4.0f);
        if (islandIndex >= 0)
        {
            groundY = std::max(
                groundY,
                IslandWorldHeightAt(g_game.islands[static_cast<size_t>(islandIndex)], position.x, position.z));
        }
    }
    if (IsIslandInteractionScene())
    {
        groundY = SceneSupportGroundY(position, groundY);
    }
    return groundY;
}

int ActiveHullDamageSpotCount()
{
    return static_cast<int>(std::count(g_game.shipBreaches.begin(), g_game.shipBreaches.end(), true));
}


XMFLOAT3 HullDamageSpotLocal(int index)
{
    // Bottom breaches are serviced through reachable deck access points.
    static constexpr pirate::fixed_ship::Point anchors[] = {
        {-0.65f,1.35f,0.15f},{0.65f,1.35f,3.55f},
        {-0.65f,1.35f,-0.85f},{0.65f,1.35f,1.25f}};
    XMFLOAT3 p = FixedShipPoint(anchors[std::clamp(index,0,kHullDamageSpotCount-1)]);
    float ground = p.y;
    if (FixedShipLocalSupport(p,100.0f,ground)) p.y = ground+0.012f;
    return p;
}

XMFLOAT3 HullDamageSpotScenePosition(int index)
{
    XMFLOAT3 position = HullDamageSpotLocal(index);
    if (g_game.scene == SceneKind::WorldMap)
    {
        position = ShipVisualLocalToWorld(position, g_game.shipPosition, g_game.shipYaw);
    }
    return position;
}

int NearestHullDamageSpot(const XMFLOAT3& from, float maxDistance)
{
    int best = -1;
    float bestDistance = maxDistance;
    for (int i=0; i<kHullDamageSpotCount; ++i)
    {
        const bool routineRepair = i==0 && ActiveHullDamageSpotCount()==0 && g_game.ship.hull<MaxHull();
        if (!g_game.shipBreaches[i] && !routineRepair) continue;
        const XMFLOAT3 p = HullDamageSpotScenePosition(i);
        const float dx=from.x-p.x, dy=from.y-p.y, dz=from.z-p.z;
        const float distance = std::sqrt(dx*dx+dy*dy+dz*dz);
        if (distance<bestDistance) { bestDistance=distance; best=i; }
    }
    return best;
}

XMFLOAT3 SceneLocalToWorld(const XMFLOAT3& local, const XMFLOAT3& origin, float yaw)
{
    return ShipLocalToWorld(local, origin, yaw);
}

void AddSceneBoxCollider(
    const XMFLOAT3& position,
    float halfX,
    float halfZ,
    float yaw = 0.0f,
    bool door = false,
    int shopIndex = -1,
    float halfY = 999.0f,
    bool heightLimited = false,
    bool landingShip = false,
    bool blocksActors = true,
    bool blocksShots = true,
    bool terrainSupport = false,
    bool ownShip = false,
    bool trigger = false,
    IslandSurfaceKind surfaceKind = IslandSurfaceKind::None,
    float pitch = 0.0f,
    float roll = 0.0f)
{
    SceneCollider collider;
    collider.position = position;
    collider.box = true;
    collider.halfX = halfX;
    collider.halfZ = halfZ;
    collider.yaw = yaw;
    collider.door = door;
    collider.landingShip = landingShip;
    collider.shopIndex = shopIndex;
    collider.centerY = position.y;
    collider.halfY = std::max(0.0f, halfY);
    collider.heightLimited = heightLimited;
    collider.blocksActors = blocksActors;
    collider.blocksShots = blocksShots;
    collider.trigger = trigger;
    collider.terrainSupport = terrainSupport;
    collider.ownShip = ownShip;
    collider.pitch = pitch;
    collider.roll = roll;
    collider.surfaceId = g_nextSceneSurfaceId++;
    collider.surfaceKind = surfaceKind != IslandSurfaceKind::None
        ? surfaceKind
        : (landingShip || ownShip
            ? IslandSurfaceKind::Bridge
            : (terrainSupport ? IslandSurfaceKind::RuinFloor : IslandSurfaceKind::Platform));
    g_sceneColliders.push_back(collider);
}

void AddSceneObjectColliderBoxCpu(const MeshColliderBox& box,
    const XMFLOAT3& position, float yaw, const XMFLOAT3& scale,
    bool door = false, int shopIndex = -1, bool landingShip = false)
{
    const XMFLOAT3 scaledCenter{
        box.center.x * scale.x, box.center.y * scale.y, box.center.z * scale.z};
    const XMFLOAT3 worldCenter = SceneLocalToWorld(scaledCenter, position, yaw);
    const float halfX = std::abs(box.half.x * scale.x);
    const float halfY = std::abs(box.half.y * scale.y);
    const float halfZ = std::abs(box.half.z * scale.z);
    if (halfX <= 0.001f || halfY <= 0.001f || halfZ <= 0.001f)
    {
        return;
    }
    AddSceneBoxCollider(worldCenter, halfX, halfZ, yaw, door, shopIndex,
        halfY, true, landingShip, box.blocksActors, box.blocksShots,
        false, false, box.trigger);
}

void AddSceneObjectColliders(const Object& object, bool door = false, int shopIndex = -1, bool landingShip = false)
{
    if (!object.mesh.collisionBoxes) return;
    for (const MeshColliderBox& box : *object.mesh.collisionBoxes)
    {
        AddSceneObjectColliderBoxCpu(box, object.position, object.rotation.y,
            object.scale, door, shopIndex, landingShip);
    }
}

XMFLOAT3 TransformSceneLocalPointCpu(const XMFLOAT3& position, float yaw,
    const XMFLOAT3& scale, const XMFLOAT3& local)
{
    const XMFLOAT3 scaled{
        local.x * scale.x, local.y * scale.y, local.z * scale.z};
    return SceneLocalToWorld(scaled, position, yaw);
}

XMFLOAT3 TransformObjectLocalPoint(const Object& object, const XMFLOAT3& local)
{
    return TransformSceneLocalPointCpu(object.position, object.rotation.y,
        object.scale, local);
}

void AddSceneTerrainTriangle(const XMFLOAT3& a, const XMFLOAT3& b, const XMFLOAT3& c, bool landingShip = false)
{
    SceneTerrainTriangle triangle;
    triangle.a = a;
    triangle.b = b;
    triangle.c = c;
    triangle.minX = std::min({a.x, b.x, c.x});
    triangle.maxX = std::max({a.x, b.x, c.x});
    triangle.minZ = std::min({a.z, b.z, c.z});
    triangle.maxZ = std::max({a.z, b.z, c.z});
    const float abx = b.x - a.x;
    const float aby = b.y - a.y;
    const float abz = b.z - a.z;
    const float acx = c.x - a.x;
    const float acy = c.y - a.y;
    const float acz = c.z - a.z;
    const float nx = aby * acz - abz * acy;
    const float ny = abz * acx - abx * acz;
    const float nz = abx * acy - aby * acx;
    const float normalLength = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (normalLength > 0.00001f)
    {
        const float normalSign = ny < 0.0f ? -1.0f : 1.0f;
        triangle.normal = {
            nx / normalLength * normalSign,
            ny / normalLength * normalSign,
            nz / normalLength * normalSign};
        triangle.normalY = triangle.normal.y;
    }
    else
    {
        triangle.normal = {0.0f, 0.0f, 0.0f};
        triangle.normalY = 0.0f;
    }
    triangle.surfaceId = g_nextSceneSurfaceId++;
    triangle.landingShip = landingShip;
    triangle.surfaceKind = landingShip ? IslandSurfaceKind::Bridge : IslandSurfaceKind::BaseTerrain;
    g_sceneTerrainTriangles.push_back(triangle);
    ++g_sceneCollisionVersion;
}

void AddSceneObjectTerrainTriangles(const Object& object, bool landingShip = false)
{
    if (!object.mesh.terrainTriangles)
    {
        return;
    }

    for (const MeshColliderTriangle& triangle : *object.mesh.terrainTriangles)
    {
        AddSceneTerrainTriangle(
            TransformObjectLocalPoint(object, triangle.a),
            TransformObjectLocalPoint(object, triangle.b),
            TransformObjectLocalPoint(object, triangle.c),
            landingShip);
    }
}

const RenderMesh& ShipStationMesh(ShipStationKind kind);
EditorTarget EditorTargetForShipStation(ShipStationKind kind);

bool IsRenderMesh(const RenderMesh& mesh, const RenderMesh& target)
{
    return PirateRender::SameOriginalRenderMeshBufferPairCpu(mesh.vertexBuffer.Get(),mesh.indexBuffer.Get(),
        target.vertexBuffer.Get(),target.indexBuffer.Get());
}

void AddVisualShipObjectColliders(const Object& object)
{
    if (!object.mesh.collisionBoxes)
    {
        return;
    }

    for (const MeshColliderBox& box : *object.mesh.collisionBoxes)
    {
        const XMFLOAT3 scaledCenter{
            box.center.x * object.scale.x,
            box.center.y * object.scale.y,
            box.center.z * object.scale.z};
        const XMFLOAT3 shipLocalCenter = SceneLocalToWorld(scaledCenter, object.position, object.rotation.y);
        const float halfX = std::abs(box.half.x * object.scale.x);
        const float halfY = std::abs(box.half.y * object.scale.y);
        const float halfZ = std::abs(box.half.z * object.scale.z);
        if (halfX <= 0.001f || halfY <= 0.001f || halfZ <= 0.001f)
        {
            continue;
        }

        WorldShipLocalCollider collider;
        collider.center = shipLocalCenter;
        collider.half = {halfX, halfY, halfZ};
        collider.yaw = object.rotation.y;
        collider.blocksActors = box.blocksActors;
        collider.blocksShots = box.blocksShots;
        collider.trigger = box.trigger;
        collider.surfaceId = g_nextSceneSurfaceId++;
        g_worldShipLocalColliders.push_back(collider);
        ++g_worldShipLocalColliderRevision;
    }
}

void UpdateWorldShipDeckColliderTransforms()
{
    if (g_worldShipColliders.size() != g_worldShipLocalColliders.size())
    {
        g_worldShipColliders.resize(g_worldShipLocalColliders.size());
    }

    const ShipVisualPose pose = CurrentShipVisualPose();
    for (size_t i = 0; i < g_worldShipLocalColliders.size(); ++i)
    {
        const WorldShipLocalCollider& local = g_worldShipLocalColliders[i];
        SceneCollider& world = g_worldShipColliders[i];
        world = {};
        world.position = ShipVisualLocalToWorld(local.center, g_game.shipPosition, g_game.shipYaw);
        world.box = true;
        world.halfX = local.half.x;
        world.halfZ = local.half.z;
        world.yaw = g_game.shipYaw + local.yaw;
        world.centerY = world.position.y;
        world.halfY = local.half.y;
        world.heightLimited = true;
        world.blocksActors = local.blocksActors;
        world.blocksShots = local.blocksShots;
        world.trigger = local.trigger;
        world.ownShip = true;
        world.pitch = pose.pitch;
        world.roll = -pose.roll;
        world.surfaceId = local.surfaceId;
        world.surfaceKind = IslandSurfaceKind::Bridge;
    }
}

void AddWorldShipDeckColliders()
{
    ++g_worldShipLocalColliderRevision;
    g_worldShipLocalColliders.clear();
    g_worldShipColliders.clear();
    {
        for (const auto& box : ShipHullObstacles(g_ownShipHullKind))
        {
            WorldShipLocalCollider collider;
            collider.center = FixedShipPoint(box.center);
            collider.half = FixedShipPoint(box.half);
            collider.yaw = box.yaw;
            collider.blocksActors = true;
            collider.blocksShots = true;
            collider.trigger = false;
            collider.surfaceId = g_nextSceneSurfaceId++;
            g_worldShipLocalColliders.push_back(collider);
        }
        // Invisible bow stop, before the narrow rising tip loses walk support.
        // Does not overlap either boarding gate and does not block projectiles.
        WorldShipLocalCollider bowStop;
        bowStop.center = FixedShipPoint({0.0f, 2.15f, 4.65f});
        bowStop.center.z += 0.40f; // A little more room at the bow; keep the stop solid.
        bowStop.half = FixedShipPoint({1.60f, 0.90f, 0.07f});
        bowStop.blocksActors = true;
        bowStop.blocksShots = false;
        bowStop.trigger = false;
        bowStop.surfaceId = g_nextSceneSurfaceId++;
        if (!OwnShipIsWarship()) g_worldShipLocalColliders.push_back(bowStop);
        for (int side : {-1,1})
        {
            const auto gate = ShipHullBoardingGateObstacle(g_ownShipHullKind,side,ShipBoardingLadderDeployed(0,side));
            WorldShipLocalCollider collider;
            collider.center = FixedShipPoint(gate.center);
            collider.half = FixedShipPoint(gate.half);
            collider.yaw = gate.yaw;
            collider.blocksActors = true;
            collider.blocksShots = true;
            collider.surfaceId = g_nextSceneSurfaceId++;
            g_worldShipLocalColliders.push_back(collider);
        }
        for (const ShipStation& station : g_game.shipStations)
        {
            if (!IsShipStationAvailableForCurrentHull(station)) continue;
            if (OwnShipIsWarship() && station.kind==ShipStationKind::Cannon) continue;
            Object object;
                object.mesh=ShipStationMesh(station.kind);
            object.position=station.position;
            object.rotation={0.0f,station.yaw,0.0f};
            object.scale={0.5f,0.5f,0.5f};
            AddVisualShipObjectColliders(object);
        }
        UpdateWorldShipDeckColliderTransforms();
    }
}


void AddShipDeckObstacleColliders(const Object& object, bool landingShip = false, ShipArea surfaceArea = ShipArea::Deck)
{
    (void)surfaceArea;
    if (!object.mesh.collisionBoxes)
    {
        return;
    }

    for (const MeshColliderBox& box : *object.mesh.collisionBoxes)
    {
        const XMFLOAT3 scaledCenter{
            box.center.x * object.scale.x,
            box.center.y * object.scale.y,
            box.center.z * object.scale.z};
        const XMFLOAT3 worldCenter = SceneLocalToWorld(scaledCenter, object.position, object.rotation.y);
        const float halfX = std::abs(box.half.x * object.scale.x);
        const float halfY = std::abs(box.half.y * object.scale.y);
        const float halfZ = std::abs(box.half.z * object.scale.z);
        if (halfX <= 0.001f || halfY <= 0.001f || halfZ <= 0.001f)
        {
            continue;
        }

        AddSceneBoxCollider(
            worldCenter,
            halfX,
            halfZ,
            object.rotation.y,
            false,
            -1,
            halfY,
            true,
            landingShip,
            box.blocksActors,
            box.blocksShots,
            false,
            false,
            box.trigger);
    }
}

const RenderMesh& ShipStationMesh(ShipStationKind kind)
{
    switch (kind)
    {
    case ShipStationKind::FoodBarrel: return g_foodBarrelMesh;
    case ShipStationKind::RumBarrel: return g_rumBarrelMesh;
    case ShipStationKind::FishingRod: return g_fishingRodMesh;
    case ShipStationKind::RepairCrate: return g_repairCrateMesh;
    case ShipStationKind::Cannon: return g_cannonStationMesh;
    case ShipStationKind::Sail: return g_sailStationMesh;
    case ShipStationKind::Engine: return g_engineStationMesh;
    case ShipStationKind::Rudder: return g_rudderStationMesh;
    case ShipStationKind::Anchor: return g_anchorStationMesh;
    case ShipStationKind::Hammock: return g_hammockMesh;
    case ShipStationKind::Galley: return g_galleyMesh;
    case ShipStationKind::WashTub: return g_washTubMesh;
    case ShipStationKind::MedicineChest: return g_medicineChestMesh;
    case ShipStationKind::Ballast: return g_cannonStationMesh;
    case ShipStationKind::CargoHold: return g_foodBarrelMesh;
    case ShipStationKind::ArmorPlate: return g_repairCrateMesh;
    case ShipStationKind::StorageChest: return g_storageChestMesh;
    default: return g_foodBarrelMesh;
    }
}

EditorTarget EditorTargetForShipStation(ShipStationKind kind)
{
    switch (kind)
    {
    case ShipStationKind::FoodBarrel: return EditorTarget::FoodBarrel;
    case ShipStationKind::RumBarrel: return EditorTarget::RumBarrel;
    case ShipStationKind::RepairCrate: return EditorTarget::RepairCrate;
    case ShipStationKind::Cannon: return EditorTarget::Cannon;
    case ShipStationKind::Sail:
    case ShipStationKind::Engine:
    case ShipStationKind::Rudder:
    case ShipStationKind::FishingRod:
        return EditorTarget::FoodBarrel;
    default: return EditorTarget::FoodBarrel;
    }
}

Object MakeShipStationCollisionObject(const ShipStation& station)
{
    Object stationObject;
    stationObject.mesh = ShipStationMesh(station.kind);
    stationObject.position = station.position;

    const float localYaw = ShipStationLocalYaw(station);
    stationObject.rotation = {0.0f, localYaw, 0.0f};
    stationObject.scale = {0.5f, 0.5f, 0.5f};
    return stationObject;
}

#include "gameplay/ships/pirate_ship_deck_collision_original85ea_cpu.h"
struct OriginalShipDeckCollisionBackend85eaCpu
{
    const auto& ShipObjects()const{return g_shipDeckObjects;}
    Object MakeStationObject(const ShipStation& station)const{return ::MakeShipStationCollisionObject(station);}
    void AddShipStationModelColliders(){PirateShipDeckCollisionOriginal85eaCpu::AddShipStationModelColliders(*this);}
};
void AddShipStationModelColliders()
{
    OriginalShipDeckCollisionBackend85eaCpu backend;
    PirateShipDeckCollisionOriginal85eaCpu::AddShipStationModelColliders(backend);
}

void AddSceneShopProp(RenderMesh mesh,
    const XMFLOAT3& shopPosition, float shopYaw, float shopScale,
    const XMFLOAT3& localPosition, const XMFLOAT3& localScale, float localYaw)
{
    Object prop;
    prop.mesh = mesh;
    const auto transform = PirateRender::TransformShopInteriorPropCpu(
        {localPosition.x, localPosition.y, localPosition.z},
        {localScale.x, localScale.y, localScale.z}, localYaw,
        {shopPosition.x, shopPosition.y, shopPosition.z}, shopYaw, shopScale,
        [](const auto& local, const auto& origin, float yaw)
        {
            const XMFLOAT3 world = SceneLocalToWorld(
                {local[0], local[1], local[2]}, {origin[0], origin[1], origin[2]}, yaw);
            return std::array<float, 3>{world.x, world.y, world.z};
        });
    prop.position = {transform.position[0], transform.position[1], transform.position[2]};
    prop.rotation = {transform.rotation[0], transform.rotation[1], transform.rotation[2]};
    prop.scale = {transform.scale[0], transform.scale[1], transform.scale[2]};
    if (auto* interactionObjects = ActiveWorldIslandInteractionObjectSink())
        interactionObjects->push_back(prop);
    AddSceneObjectColliders(prop);
}

const wchar_t* JobNameW(CrewJob job)
{
    switch (job)
    {
    case CrewJob::Sailor: return L"Sailor";
    case CrewJob::Gunner: return L"Gunner";
    case CrewJob::Cook: return L"Cook";
    case CrewJob::Fisher: return L"Fisher";
    case CrewJob::Carpenter: return L"Carpenter";
    case CrewJob::Doctor: return L"Doctor";
    case CrewJob::Cleaner: return L"Cleaner";
    default: return L"Sailor";
    }
}

CrewWorkPriority TavernRecruitWorkPriority(int slot)
{
    switch (slot % 6)
    {
    case 0: return CrewWorkPriority::Auto;
    case 1: return CrewWorkPriority::Cannon;
    case 2: return CrewWorkPriority::Cooking;
    case 3: return CrewWorkPriority::Repair;
    case 4: return CrewWorkPriority::Fishing;
    default: return CrewWorkPriority::Care;
    }
}

int RecruitCost(CrewWorkPriority priority, int level)
{
    int cost = 24 + level * level * 11 + level * 8;
    if (priority == CrewWorkPriority::Cannon || priority == CrewWorkPriority::Care)
    {
        cost += 18;
    }
    else if (priority == CrewWorkPriority::Repair)
    {
        cost += 10;
    }
    return cost;
}

void NameSceneRecruit(SceneRecruit& recruit, int seedIndex)
{
    const size_t nameIndex = static_cast<size_t>(std::abs(seedIndex)) % kCrewNames.size();
    const size_t bioIndex = (nameIndex + static_cast<size_t>(recruit.workPriority) * 2u + static_cast<size_t>(recruit.level)) % kCrewBios.size();
    std::snprintf(recruit.name, sizeof(recruit.name), "%s", kCrewNames[nameIndex]);
    std::snprintf(recruit.bio, sizeof(recruit.bio), "%s", kCrewBios[bioIndex]);
    recruit.appearance = CrewAppearanceFromSeed(seedIndex + recruit.level * 17 + static_cast<int>(recruit.workPriority) * 23);
}

void AddSceneRecruit(const XMFLOAT3& shopPosition, float shopYaw, float shopScale, const XMFLOAT3& localPosition, CrewWorkPriority priority, int level)
{
    SceneRecruit recruit;
    recruit.position = SceneLocalToWorld({localPosition.x * shopScale, 0.02f, localPosition.z * shopScale}, shopPosition, shopYaw);
    recruit.yaw = shopYaw + kPi;
    recruit.workPriority = priority;
    recruit.level = std::max(1, level);
    recruit.cost = RecruitCost(priority, recruit.level);
    NameSceneRecruit(recruit, static_cast<int>(g_game.sceneRecruits.size()) + level * 3 + static_cast<int>(priority) * 5);
    g_game.sceneRecruits.push_back(recruit);
}

PirateRender::ShopInteriorLayoutCpu MakeSceneShopInteriorLayoutCpu(
    ShopKind kind, int sceneTier, int shopIndex)
{
    using Kind = PirateRender::ShopInteriorKindCpu;
    Kind cpuKind = Kind::None;
    switch (kind)
    {
    case ShopKind::Melee: cpuKind = Kind::Melee; break;
    case ShopKind::Ranged: cpuKind = Kind::Ranged; break;
    case ShopKind::Tavern: cpuKind = Kind::Tavern; break;
    case ShopKind::Bookstore: cpuKind = Kind::Bookstore; break;
    default: break;
    }
    return PirateRender::BuildShopInteriorLayoutCpu(cpuKind, sceneTier, shopIndex,
        [](bool ranged, int tier, int variant)
        {
            return DisplayWeaponItemIndex(ranged ? ItemKind::Ranged : ItemKind::Melee,
                tier, variant);
        },
        [](PirateRender::ShopInteriorScaleTargetCpu target, const auto& scale)
        {
            EditorTarget editorTarget = EditorTarget::Lantern;
            if (target == PirateRender::ShopInteriorScaleTargetCpu::MeleeWeapon)
                editorTarget = EditorTarget::MeleeWeapon;
            else if (target == PirateRender::ShopInteriorScaleTargetCpu::RangedWeapon)
                editorTarget = EditorTarget::RangedWeapon;
            const XMFLOAT3 adjusted = ApplyEditorScale(
                {scale[0], scale[1], scale[2]}, editorTarget);
            return std::array<float, 3>{adjusted.x, adjusted.y, adjusted.z};
        });
}

void AddShopInterior(ShopKind kind, const XMFLOAT3& position, float yaw, float scale, int shopIndex)
{
    const auto layout = MakeSceneShopInteriorLayoutCpu(kind, g_game.sceneTier, shopIndex);
    for (std::size_t i = 0; i < layout.propCount; ++i)
    {
        const auto& placement = layout.props[i];
        const RenderMesh* mesh = nullptr;
        switch (placement.kind)
        {
        case PirateRender::ShopInteriorPropKindCpu::WeaponRack: mesh = &g_weaponRackMesh; break;
        case PirateRender::ShopInteriorPropKindCpu::ItemDisplay: mesh = &ItemDisplayMesh(placement.itemIndex); break;
        case PirateRender::ShopInteriorPropKindCpu::TavernTable: mesh = &g_tavernTableMesh; break;
        case PirateRender::ShopInteriorPropKindCpu::MusicStage: mesh = &g_musicStageMesh; break;
        case PirateRender::ShopInteriorPropKindCpu::Lantern: mesh = &g_lanternMesh; break;
        }
        if (!mesh) throw std::runtime_error("Shop interior has an unknown CPU prop kind.");
        AddSceneShopProp(*mesh,
            position, yaw, scale,
            {placement.localPosition[0], placement.localPosition[1], placement.localPosition[2]},
            {placement.localScale[0], placement.localScale[1], placement.localScale[2]}, placement.localYaw);
    }
    // Recruitment follows all props, retaining live name/appearance indexing
    // and the original AddSceneRecruit height and yaw policy.
    for (std::size_t i = 0; i < layout.recruitCount; ++i)
    {
        const auto& recruit = layout.recruits[i];
        AddSceneRecruit(position, yaw, scale,
            {recruit.localPosition[0], recruit.localPosition[1], recruit.localPosition[2]},
            TavernRecruitWorkPriority(recruit.workPrioritySlot), recruit.level);
    }
}

bool SceneUsesRebuiltGoldenwakeShops()
{
    return g_game.scene==SceneKind::WorldMap && g_loadedWorldIslandInteractions>=0 &&
        g_loadedWorldIslandInteractions<static_cast<int>(g_game.islands.size()) &&
        IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(g_loadedWorldIslandInteractions)]);
}

XMFLOAT3 ShopDoorPosition(int shopIndex)
{
    if (shopIndex < 0 || shopIndex >= g_game.sceneShopCount)
    {
        return {0.0f, 0.0f, 0.0f};
    }

    const XMFLOAT3 shopPosition = g_game.sceneShopPositions[static_cast<size_t>(shopIndex)];
    if (SceneUsesRebuiltGoldenwakeShops()) return shopPosition;
    const float scale = g_game.sceneShopScales[static_cast<size_t>(shopIndex)];
    const float yaw = g_game.sceneShopYaws[static_cast<size_t>(shopIndex)];
    return SceneLocalToWorld({0.0f, 0.0f, -1.42f * scale}, shopPosition, yaw);
}

XMFLOAT3 ShopMerchantPosition(int shopIndex)
{
    if (shopIndex < 0 || shopIndex >= g_game.sceneShopCount)
    {
        return {0.0f, 0.0f, 0.0f};
    }

    const XMFLOAT3 shopPosition = g_game.sceneShopPositions[static_cast<size_t>(shopIndex)];
    if (SceneUsesRebuiltGoldenwakeShops()) return shopPosition;
    const float scale = g_game.sceneShopScales[static_cast<size_t>(shopIndex)];
    const float yaw = g_game.sceneShopYaws[static_cast<size_t>(shopIndex)];
    // Stand beside the front door instead of inside the shop's rear wall.
    return SceneLocalToWorld({1.18f * scale, 0.0f, -1.82f * scale}, shopPosition, yaw);
}

bool IsShopDoorOpen(int shopIndex)
{
    if (shopIndex < 0 || shopIndex >= g_game.sceneShopCount)
    {
        return false;
    }
    return Length2D(g_game.captainPosition, ShopDoorPosition(shopIndex)) < 1.35f ||
        Length2D(g_game.captainPosition, ShopMerchantPosition(shopIndex)) < kMerchantInteractionRange;
}

void RebuildShipDeckColliders()
{
    OriginalShipDeckCollisionBackend85eaCpu backend;
    PirateShipDeckCollisionOriginal85eaCpu::RebuildShipDeckColliders(backend);
}

bool IsSceneColliderActive(const SceneCollider& collider)
{
    if (collider.door && IsShopDoorOpen(collider.shopIndex))
    {
        return false;
    }
    return true;
}

bool SceneColliderContainsXZ(const SceneCollider& collider, const XMFLOAT3& position, float margin = 0.0f)
{
    if (collider.box)
    {
        const XMFLOAT3 local = WorldDirectionToShipLocal({position.x - collider.position.x, 0.0f, position.z - collider.position.z}, collider.yaw);
        const float closestX = std::clamp(local.x, -collider.halfX, collider.halfX);
        const float closestZ = std::clamp(local.z, -collider.halfZ, collider.halfZ);
        const float dx = local.x - closestX;
        const float dz = local.z - closestZ;
        const float radius = std::max(0.0f, margin);
        if (radius > 0.0f)
        {
            return dx * dx + dz * dz <= radius * radius;
        }
        return std::abs(local.x) <= collider.halfX &&
            std::abs(local.z) <= collider.halfZ;
    }

    const float minimum = collider.radius + margin;
    const float dx = position.x - collider.position.x;
    const float dz = position.z - collider.position.z;
    return dx * dx + dz * dz <= minimum * minimum;
}

bool SceneColliderContainsY(const SceneCollider& collider, float y)
{
    if (!collider.heightLimited)
    {
        return true;
    }
    return y >= collider.centerY - collider.halfY &&
        y <= collider.centerY + collider.halfY;
}

float SceneColliderTopY(const SceneCollider& collider)
{
    return collider.heightLimited ? collider.centerY + collider.halfY : collider.position.y;
}

inline bool TownPreviewHasRainCover(const XMFLOAT3& position);

bool ScenePointHasRainCover(const XMFLOAT3& position)
{
    if (TownPreviewHasRainCover(position)) return true;
    TownCollisionCursor candidates;
    size_t colliderIndex = 0;
    while (candidates.Next(position, 0.02f, colliderIndex))
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        if (collider.trigger || !collider.heightLimited || !IsSceneColliderActive(collider))
        {
            continue;
        }
        const float bottomY = collider.centerY - collider.halfY;
        const float topY = collider.centerY + collider.halfY;
        if (topY <= position.y + 0.22f || bottomY <= position.y + 0.10f)
        {
            continue;
        }
        if (SceneColliderContainsXZ(collider, position, 0.02f))
        {
            return true;
        }
    }
    return false;
}

float RainExposureAt(const XMFLOAT3& position)
{
    constexpr float sampleOffset = 0.46f;
    const std::array<XMFLOAT2, 5> offsets{{
        {0.0f, 0.0f},
        {sampleOffset, 0.0f},
        {-sampleOffset, 0.0f},
        {0.0f, sampleOffset},
        {0.0f, -sampleOffset}}};
    float uncovered = 0.0f;
    for (const XMFLOAT2& offset : offsets)
    {
        const XMFLOAT3 sample{position.x + offset.x, position.y, position.z + offset.y};
        uncovered += ScenePointHasRainCover(sample) ? 0.0f : 1.0f;
    }
    return uncovered / static_cast<float>(offsets.size());
}

void UpdateRainExposure(float dt)
{
    XMFLOAT3 focus = g_game.firstPerson ? g_game.camera.position : g_game.captainPosition;
    focus.y += g_game.firstPerson ? 0.0f : 0.65f;
    if (PirateControlledCreature::OwnsPlayer()) focus=PirateControlledCreature::ViewPosition();
    g_game.rainExposureTarget = RainExposureAt(focus);
    const float response = g_game.rainExposureTarget < g_game.rainExposure ? 8.5f : 2.4f;
    const float blend = 1.0f - std::exp(-std::max(dt, 0.0f) * response);
    g_game.rainExposure += (g_game.rainExposureTarget - g_game.rainExposure) * blend;
    g_game.rainExposure = Clamp01(g_game.rainExposure);
}

bool SceneBoxCapsuleOverlapXZ(
    const SceneCollider& collider,
    const XMFLOAT3& position,
    float radius,
    XMFLOAT3* outPushWorld = nullptr)
{
    const XMFLOAT3 local = WorldDirectionToShipLocal({position.x - collider.position.x, 0.0f, position.z - collider.position.z}, collider.yaw);
    const float closestX = std::clamp(local.x, -collider.halfX, collider.halfX);
    const float closestZ = std::clamp(local.z, -collider.halfZ, collider.halfZ);
    float dx = local.x - closestX;
    float dz = local.z - closestZ;
    float distanceSq = dx * dx + dz * dz;
    const float safeRadius = std::max(0.0f, radius);

    XMFLOAT3 pushLocal{0.0f, 0.0f, 0.0f};
    if (distanceSq > 0.000001f)
    {
        if (distanceSq >= safeRadius * safeRadius)
        {
            return false;
        }
        const float distance = std::sqrt(distanceSq);
        const float push = safeRadius - distance;
        pushLocal.x = dx / distance * push;
        pushLocal.z = dz / distance * push;
    }
    else
    {
        if (std::abs(local.x) > collider.halfX || std::abs(local.z) > collider.halfZ)
        {
            if (safeRadius <= 0.0f)
            {
                return false;
            }
            if (std::abs(local.x) > collider.halfX)
            {
                const float sign = local.x >= 0.0f ? 1.0f : -1.0f;
                pushLocal.x = sign * (safeRadius - std::abs(local.x - closestX));
            }
            if (std::abs(local.z) > collider.halfZ)
            {
                const float sign = local.z >= 0.0f ? 1.0f : -1.0f;
                pushLocal.z = sign * (safeRadius - std::abs(local.z - closestZ));
            }
        }
        else
        {
            const float pushLeft = local.x + collider.halfX + safeRadius;
            const float pushRight = collider.halfX - local.x + safeRadius;
            const float pushBack = local.z + collider.halfZ + safeRadius;
            const float pushForward = collider.halfZ - local.z + safeRadius;
            const float push = std::min(std::min(pushLeft, pushRight), std::min(pushBack, pushForward));
            if (push == pushLeft)
            {
                pushLocal.x = -pushLeft;
            }
            else if (push == pushRight)
            {
                pushLocal.x = pushRight;
            }
            else if (push == pushBack)
            {
                pushLocal.z = -pushBack;
            }
            else
            {
                pushLocal.z = pushForward;
            }
        }
    }

    if (outPushWorld)
    {
        const XMFLOAT3 resolvedWorld = SceneLocalToWorld({local.x + pushLocal.x, 0.0f, local.z + pushLocal.z}, collider.position, collider.yaw);
        outPushWorld->x = resolvedWorld.x - position.x;
        outPushWorld->y = 0.0f;
        outPushWorld->z = resolvedWorld.z - position.z;
    }
    return true;
}

ActorCapsule CaptainCapsule()
{
    return {kCaptainCapsuleRadius, kCaptainCapsuleHeight};
}

ActorCapsule CrewCapsule()
{
    return {kCrewCapsuleRadius, kCrewCapsuleHeight};
}

bool SceneTerrainTriangleHeightAt(
    const SceneTerrainTriangle& triangle,
    const XMFLOAT3& position,
    float margin,
    float& outY,
    bool requireWalkable = true)
{
    if (requireWalkable && triangle.normalY < kWorldIslandWalkableNormalY)
    {
        return false;
    }

    if (position.x < triangle.minX - margin || position.x > triangle.maxX + margin ||
        position.z < triangle.minZ - margin || position.z > triangle.maxZ + margin)
    {
        return false;
    }

    const float v0x = triangle.b.x - triangle.a.x;
    const float v0z = triangle.b.z - triangle.a.z;
    const float v1x = triangle.c.x - triangle.a.x;
    const float v1z = triangle.c.z - triangle.a.z;
    const float v2x = position.x - triangle.a.x;
    const float v2z = position.z - triangle.a.z;
    const float denom = v0x * v1z - v1x * v0z;
    if (std::abs(denom) <= 0.00001f)
    {
        return false;
    }

    const float u = (v2x * v1z - v1x * v2z) / denom;
    const float v = (v0x * v2z - v2x * v0z) / denom;
    const float w = 1.0f - u - v;
    // Exact zero-margin geometry queries need no edge lengths. Keep signed
    // zero and retain the original expression/order for every nonzero margin.
    float barycentricMargin = margin;
    if (margin != 0.0f)
    {
        const float edge0 = std::sqrt(v0x * v0x + v0z * v0z);
        const float edge1x = triangle.c.x - triangle.b.x;
        const float edge1z = triangle.c.z - triangle.b.z;
        const float edge1 = std::sqrt(edge1x * edge1x + edge1z * edge1z);
        const float edge2x = triangle.a.x - triangle.c.x;
        const float edge2z = triangle.a.z - triangle.c.z;
        const float edge2 = std::sqrt(edge2x * edge2x + edge2z * edge2z);
        const float maxEdge = std::max({edge0, edge1, edge2, 0.001f});
        barycentricMargin = std::min(0.08f, margin / maxEdge);
    }
    if (u < -barycentricMargin || v < -barycentricMargin || w < -barycentricMargin)
    {
        return false;
    }

    outY = triangle.a.y * w + triangle.b.y * u + triangle.c.y * v + kWorldIslandTerrainGroundClearance;
    return true;
}

void EnsureSceneSurfaceSpatialIndex()
{
    const int resolution = g_townCollisionIndexActive ? kTownSurfaceSpatialGridSize : kSurfaceSpatialGridSize;
    if (g_surfaceSpatialIndex.collisionVersion != g_sceneCollisionVersion ||
        g_surfaceSpatialIndex.resolution != resolution)
    {
        for (auto& cell : g_surfaceSpatialIndex.cells)
        {
            cell.clear();
        }
        g_surfaceSpatialIndex.resolution = resolution;
        g_surfaceSpatialIndex.cells.resize(static_cast<size_t>(resolution * resolution));
        if (!g_sceneTerrainTriangles.empty())
        {
            float minX = g_sceneTerrainTriangles.front().minX;
            float maxX = g_sceneTerrainTriangles.front().maxX;
            float minZ = g_sceneTerrainTriangles.front().minZ;
            float maxZ = g_sceneTerrainTriangles.front().maxZ;
            for (const SceneTerrainTriangle& triangle : g_sceneTerrainTriangles)
            {
                minX = std::min(minX, triangle.minX);
                maxX = std::max(maxX, triangle.maxX);
                minZ = std::min(minZ, triangle.minZ);
                maxZ = std::max(maxZ, triangle.maxZ);
            }
            g_surfaceSpatialIndex.minX = minX;
            g_surfaceSpatialIndex.maxX = maxX;
            g_surfaceSpatialIndex.minZ = minZ;
            g_surfaceSpatialIndex.maxZ = maxZ;
            g_surfaceSpatialIndex.cellWidth = std::max(0.01f, (maxX - minX) / static_cast<float>(resolution));
            g_surfaceSpatialIndex.cellDepth = std::max(0.01f, (maxZ - minZ) / static_cast<float>(resolution));
            const auto cellX = [&](float x)
            {
                return std::clamp(static_cast<int>((x - minX) / g_surfaceSpatialIndex.cellWidth), 0, resolution - 1);
            };
            const auto cellZ = [&](float z)
            {
                return std::clamp(static_cast<int>((z - minZ) / g_surfaceSpatialIndex.cellDepth), 0, resolution - 1);
            };
            for (int triangleIndex = 0; triangleIndex < static_cast<int>(g_sceneTerrainTriangles.size()); ++triangleIndex)
            {
                const SceneTerrainTriangle& triangle = g_sceneTerrainTriangles[static_cast<size_t>(triangleIndex)];
                for (int z = cellZ(triangle.minZ); z <= cellZ(triangle.maxZ); ++z)
                {
                    for (int x = cellX(triangle.minX); x <= cellX(triangle.maxX); ++x)
                    {
                        g_surfaceSpatialIndex.cells[static_cast<size_t>(z * resolution + x)].push_back(triangleIndex);
                    }
                }
            }
        }
        g_surfaceSpatialIndex.collisionVersion = g_sceneCollisionVersion;
    }
}

// Query every cell touched by the complete footprint, including margin across
// cell boundaries. Sorting restores the linear triangle order and removes a
// triangle duplicated across cells; the narrow phase is unchanged.
void CollectSceneSurfaceCandidates(float minX, float maxX, float minZ, float maxZ,
    std::vector<int>& candidates)
{
    candidates.clear();
    EnsureSceneSurfaceSpatialIndex();
    if (g_sceneTerrainTriangles.empty()) return;
    const auto& grid = g_surfaceSpatialIndex;
    if (maxX < grid.minX || minX > grid.maxX || maxZ < grid.minZ || minZ > grid.maxZ) return;
    const auto cellX = [&](float x)
    {
        return static_cast<int>(std::clamp((x - grid.minX) / grid.cellWidth,
            0.0f, static_cast<float>(grid.resolution - 1)));
    };
    const auto cellZ = [&](float z)
    {
        return static_cast<int>(std::clamp((z - grid.minZ) / grid.cellDepth,
            0.0f, static_cast<float>(grid.resolution - 1)));
    };
    const int x0 = cellX(minX), x1 = cellX(maxX), z0 = cellZ(minZ), z1 = cellZ(maxZ);
    if (x0 == x1 && z0 == z1)
    {
        // Build inserts each triangle once per cell, in original index order.
        candidates = grid.cells[static_cast<size_t>(z0 * grid.resolution + x0)];
        return;
    }
    for (int z = z0; z <= z1; ++z)
        for (int x = x0; x <= x1; ++x)
        {
            const auto& cell = grid.cells[static_cast<size_t>(z * grid.resolution + x)];
            candidates.insert(candidates.end(), cell.begin(), cell.end());
        }
    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());
}

#include "gameplay/world/pirate_town_ground_triangle_cache.h"

IslandSurfaceQueryDiagnostics QueryIslandSurfaceDown(
    const XMFLOAT3& position,
    float margin,
    float maxY,
    IslandSurfaceQueryMask mask,
    uint32_t preferredSurfaceId = 0,
    bool includeColliders = true)
{
    IslandSurfaceQueryDiagnostics diagnostics;
    diagnostics.triangleCount = static_cast<int>(g_sceneTerrainTriangles.size());
    diagnostics.colliderCount = static_cast<int>(SceneColliderCount());
    float bestY = -1.0e30f;
    IslandSurfaceHit preferredHit{};
    EnsureSceneSurfaceSpatialIndex();

    const auto triangleCache = TownGroundTriangleCache::Lookup(position, margin, maxY, mask, preferredSurfaceId);
    if (triangleCache.hit)
    {
        bestY = triangleCache.value.bestY; diagnostics.hit = triangleCache.value.hit;
        preferredHit = triangleCache.value.preferred;
        diagnostics.boundsCandidates = triangleCache.value.bounds;
        diagnostics.triangleTests = triangleCache.value.tests;
    }
    else
    {

    const std::vector<int>* triangleCandidates = nullptr;
    thread_local std::vector<int> townTriangleCandidates;
    if (g_townCollisionIndexActive && !g_townCollisionLinear &&
        std::isfinite(position.x) && std::isfinite(position.z) && std::isfinite(margin))
    {
        // The query margin may reach across several cells, even when the
        // centre lies outside the terrain bounds. Keep every possible hit.
        const float safeMargin = std::max(0.0f, margin);
        const float pad = safeMargin + 0.0001f + 0.000002f *
            (std::abs(position.x) + std::abs(position.z) + safeMargin);
        CollectSceneSurfaceCandidates(position.x - pad, position.x + pad,
            position.z - pad, position.z + pad, townTriangleCandidates);
        triangleCandidates = &townTriangleCandidates;
    }
    else if (!g_townCollisionIndexActive && !g_sceneTerrainTriangles.empty() &&
        position.x >= g_surfaceSpatialIndex.minX && position.x <= g_surfaceSpatialIndex.maxX &&
        position.z >= g_surfaceSpatialIndex.minZ && position.z <= g_surfaceSpatialIndex.maxZ)
    {
        const int x = std::clamp(static_cast<int>((position.x - g_surfaceSpatialIndex.minX) / g_surfaceSpatialIndex.cellWidth), 0, kSurfaceSpatialGridSize - 1);
        const int z = std::clamp(static_cast<int>((position.z - g_surfaceSpatialIndex.minZ) / g_surfaceSpatialIndex.cellDepth), 0, kSurfaceSpatialGridSize - 1);
        triangleCandidates = &g_surfaceSpatialIndex.cells[static_cast<size_t>(z * kSurfaceSpatialGridSize + x)];
    }

    const size_t candidateCount = triangleCandidates ? triangleCandidates->size() : g_sceneTerrainTriangles.size();
    for (size_t candidateIndex = 0; candidateIndex < candidateCount; ++candidateIndex)
    {
        const size_t triangleIndex = triangleCandidates
            ? static_cast<size_t>((*triangleCandidates)[candidateIndex])
            : candidateIndex;
        const SceneTerrainTriangle& triangle = g_sceneTerrainTriangles[triangleIndex];
        if (position.x < triangle.minX - margin || position.x > triangle.maxX + margin ||
            position.z < triangle.minZ - margin || position.z > triangle.maxZ + margin)
        {
            continue;
        }

        ++diagnostics.boundsCandidates;
        ++diagnostics.triangleTests;
        float surfaceY = 0.0f;
        if (!SceneTerrainTriangleHeightAt(triangle, position, margin, surfaceY, false) || surfaceY > maxY)
        {
            continue;
        }
        const bool walkable = triangle.normalY >= kWorldIslandWalkableNormalY;
        const bool vegetationAllowed = walkable && triangle.surfaceKind != IslandSurfaceKind::Bridge;
        if ((HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Walkable) && !walkable) ||
            (HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Vegetation) && !vegetationAllowed))
        {
            continue;
        }

        // Only these two cases can retain this hit. Preserve all geometry and
        // diagnostic counts above; avoid constructing attributes for discarded hits.
        if ((preferredSurfaceId == 0 || triangle.surfaceId != preferredSurfaceId) && !(surfaceY > bestY))
        {
            continue;
        }

        IslandSurfaceHit hit;
        hit.hit = true;
        hit.position = {position.x, surfaceY, position.z};
        hit.normal = triangle.normal;
        hit.surfaceId = triangle.surfaceId;
        hit.triangleIndex = static_cast<int>(triangleIndex);
        hit.kind = triangle.surfaceKind;
        hit.slopeDegrees = std::acos(std::clamp(triangle.normal.y, 0.0f, 1.0f)) * (180.0f / kPi);
        hit.walkable = walkable;
        hit.solid = true;
        hit.vegetationAllowed = vegetationAllowed;
        hit.receivesWeather = true;
        if (preferredSurfaceId != 0 && hit.surfaceId == preferredSurfaceId)
        {
            preferredHit = hit;
        }
        if (surfaceY > bestY)
        {
            bestY = surfaceY;
            diagnostics.hit = hit;
        }
    }

        TownGroundTriangleCache::Computed(candidateCount, diagnostics.triangleTests, triangleCache.enabled);
        TownGroundTriangleCache::Store(triangleCache, {bestY, diagnostics.hit, preferredHit,
            diagnostics.boundsCandidates, diagnostics.triangleTests, candidateCount});
    }

    if (includeColliders)
    {
        TownCollisionCursor candidates;
        size_t colliderIndex = 0;
        while (candidates.Next(position, margin, colliderIndex))
        {
            const SceneCollider& collider = SceneColliderAt(colliderIndex);
            if (collider.trigger || !IsSceneColliderActive(collider) ||
                !SceneColliderContainsXZ(collider, position, margin))
            {
                continue;
            }

            ++diagnostics.boundsCandidates;
            ++diagnostics.colliderTests;
            constexpr bool walkable = true;
            constexpr bool solid = true;
            if ((HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Walkable) && !walkable) ||
                (HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Solid) && !solid) ||
                ((HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Walkable) ||
                    HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Solid)) &&
                    !collider.blocksActors) ||
                (HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Projectile) && !collider.blocksShots) ||
                HasSurfaceQueryMask(mask, IslandSurfaceQueryMask::Vegetation))
            {
                continue;
            }

            const float surfaceY = SceneColliderTopY(collider);
            if (surfaceY > maxY)
            {
                continue;
            }

            IslandSurfaceHit hit;
            hit.hit = true;
            hit.position = {position.x, surfaceY, position.z};
            hit.normal = {0.0f, 1.0f, 0.0f};
            hit.surfaceId = collider.surfaceId;
            hit.triangleIndex = -1;
            hit.colliderIndex = static_cast<int>(colliderIndex);
            hit.kind = collider.surfaceKind;
            hit.slopeDegrees = 0.0f;
            hit.walkable = walkable;
            hit.solid = solid;
            hit.vegetationAllowed = false;
            hit.receivesWeather = true;
            if (preferredSurfaceId != 0 && hit.surfaceId == preferredSurfaceId)
            {
                preferredHit = hit;
            }
            if (surfaceY > bestY)
            {
                bestY = surfaceY;
                diagnostics.hit = hit;
            }
        }
    }

    if (preferredHit.hit)
    {
        diagnostics.hit = preferredHit;
    }

    if (triangleCache.hit && TownGroundTriangleCache::validationRequested)
    {
        TownGroundTriangleCache::ValidationScope validationScope;
        const auto original = QueryIslandSurfaceDown(position, margin, maxY, mask, preferredSurfaceId, includeColliders);
        TownGroundTriangleCache::Check(diagnostics, original);
        if (TownGroundTriangleCache::failed) return original;
    }

    return diagnostics;
}

IslandSurfaceQueryDiagnostics QueryIslandSurfaceDiagnostics(
    const XMFLOAT3& position,
    float margin,
    float maxY,
    uint32_t preferredSurfaceId = 0)
{
    return QueryIslandSurfaceDown(
        position,
        margin,
        maxY,
        IslandSurfaceQueryMask::Walkable,
        preferredSurfaceId);
}

CharacterSupportState QueryCharacterSupportDiagnostics(
    const XMFLOAT3& position,
    float actorRadius,
    float maxY,
    uint32_t preferredSurfaceId = 0)
{
    CharacterSupportState support;
    actorRadius = std::max(0.0f, actorRadius);
    const float footSample = std::max(0.10f, actorRadius * 0.58f);
    const float queryMargin = std::max(0.045f, actorRadius * 0.18f);
    const XMFLOAT3 probePositions[] = {
        position,
        {position.x + footSample, position.y, position.z},
        {position.x - footSample, position.y, position.z},
        {position.x, position.y, position.z + footSample},
        {position.x, position.y, position.z - footSample}};

    float lowestY = 1.0e30f;
    float highestY = -1.0e30f;
    XMFLOAT3 normalSum{0.0f, 0.0f, 0.0f};
    for (size_t probeIndex = 0; probeIndex < std::size(probePositions); ++probeIndex)
    {
        // The centre probe owns the actor height and must not use the generous
        // edge margin.  Extending the previous triangle beneath the centre
        // made adjacent slope triangles compete every frame, which showed up
        // as vertical crawling and a slow downhill drift while standing still.
        const float probeMargin = probeIndex == 0 ? 0.001f : queryMargin;
        const IslandSurfaceQueryDiagnostics diagnostics = QueryIslandSurfaceDiagnostics(
            probePositions[probeIndex],
            probeMargin,
            maxY,
            preferredSurfaceId);
        support.triangleCount = std::max(support.triangleCount, diagnostics.triangleCount);
        support.colliderCount = std::max(support.colliderCount, diagnostics.colliderCount);
        support.boundsCandidates += diagnostics.boundsCandidates;
        support.triangleTests += diagnostics.triangleTests;
        support.colliderTests += diagnostics.colliderTests;
        support.probeHits[probeIndex] = diagnostics.hit;
        if (!diagnostics.hit.hit)
        {
            continue;
        }

        if (probeIndex == 0)
        {
            support.centerSupported = true;
            support.primaryHit = diagnostics.hit;
        }
        ++support.supportedProbeCount;
        lowestY = std::min(lowestY, diagnostics.hit.position.y);
        highestY = std::max(highestY, diagnostics.hit.position.y);
        normalSum.x += diagnostics.hit.normal.x;
        normalSum.y += diagnostics.hit.normal.y;
        normalSum.z += diagnostics.hit.normal.z;
    }

    support.supportCoverage = static_cast<float>(support.supportedProbeCount) / 5.0f;
    if (support.supportedProbeCount > 0)
    {
        support.heightSpread = highestY - lowestY;
        const float normalLength = std::sqrt(
            normalSum.x * normalSum.x +
            normalSum.y * normalSum.y +
            normalSum.z * normalSum.z);
        if (normalLength > 0.00001f)
        {
            support.averagedNormal = {
                normalSum.x / normalLength,
                normalSum.y / normalLength,
                normalSum.z / normalLength};
        }
        support.averagedSlopeDegrees = std::acos(std::clamp(support.averagedNormal.y, 0.0f, 1.0f)) * (180.0f / kPi);
    }

    support.steep = support.supportedProbeCount > 0 && support.averagedNormal.y < kWorldIslandWalkableNormalY;
    support.edgeSupport = support.centerSupported && support.supportedProbeCount < 5;
    support.supported =
        support.centerSupported &&
        support.supportedProbeCount >= 3 &&
        support.heightSpread <= kWorldIslandMaxFootHeightDelta &&
        !support.steep;
    // The actor origin belongs on the exact surface directly below its centre.
    // Peripheral probes decide whether the capsule has enough support; mixing
    // their different slope heights into Y makes the actor permanently chase
    // an offset surface and produces vertical crawling on inclines.
    if (support.centerSupported)
    {
        support.resolvedGroundY = support.primaryHit.position.y;
    }
    return support;
}

bool WorldIslandSurfaceSupportAt(
    const XMFLOAT3& position,
    float actorRadius,
    float maxY,
    float& outGroundY,
    CharacterSupportState* outSupport,
    bool updateContinuity)
{
    if (g_game.scene != SceneKind::WorldMap)
    {
        return false;
    }

    int supportIslandIndex = g_game.activeWorldIslandIndex;
    if (!IsValidWorldIslandIndex(supportIslandIndex))
    {
        const int candidate = ActiveWorldTerrainIslandAt(position, actorRadius * 1.4f);
        if (candidate == g_game.autoLoadedWorldIslandIndex ||
            candidate == g_loadedWorldIslandInteractions)
        {
            supportIslandIndex = candidate;
        }
    }
    if (!IsValidWorldIslandIndex(supportIslandIndex) ||
        (g_sceneTerrainTriangles.empty() && SceneCollidersEmpty()))
    {
        return false;
    }

    IslandSupportContinuityState& continuity = g_game.islandSupportContinuity;
    CharacterSupportState support = QueryCharacterSupportDiagnostics(
        position,
        actorRadius,
        maxY,
        continuity.valid ? continuity.surfaceId : 0);
    if (outSupport)
    {
        *outSupport = support;
    }
    if (!support.supported)
    {
        if (updateContinuity)
        {
            continuity.age += 1.0f / 60.0f;
            if (continuity.age > 0.30f)
            {
                continuity.valid = false;
                continuity.surfaceId = 0;
                continuity.groundY = kWorldIslandFallGroundY;
            }
        }
        return false;
    }

    outGroundY = support.resolvedGroundY;
    if (updateContinuity)
    {
        // Triangle interpolation and multi-probe coverage can differ by a few
        // millimetres between adjacent frames even on visually flat ground.
        // Keep tiny changes still, and damp ordinary slope travel, while large
        // authored steps remain immediate.
        if (continuity.valid && g_game.jumpVelocity == 0.0f)
        {
            const float groundDelta = outGroundY - continuity.groundY;
            if (std::abs(groundDelta) <= 0.006f)
            {
                outGroundY = continuity.groundY;
            }
            // Once outside the noise dead zone, both uphill and downhill
            // movement follow the centre hit immediately. Delayed downhill
            // correction creates a false airborne state and repeated gravity
            // re-entry on an otherwise walkable slope.
            support.resolvedGroundY = outGroundY;
        }
        continuity.valid = support.primaryHit.hit;
        continuity.surfaceId = support.primaryHit.surfaceId;
        continuity.groundY = outGroundY;
        continuity.age = 0.0f;
    }
    return true;
}

float WorldIslandFallbackGroundY(const XMFLOAT3& position, float fallbackY, float actorRadius)
{
    if (g_game.scene != SceneKind::WorldMap)
    {
        return fallbackY;
    }

    const int islandIndex = ActiveWorldTerrainIslandAt(position, std::max(0.0f, actorRadius * 0.55f));
    if (!IsValidWorldIslandIndex(islandIndex))
    {
        return fallbackY;
    }

    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    (void)actorRadius;
    return std::max(
        fallbackY,
        IslandWorldHeightAt(island, position.x, position.z) + kWorldIslandTerrainGroundClearance);
}

float SceneSupportGroundY(const XMFLOAT3& position, float fallbackY, float actorRadius)
{
    constexpr float kSupportStepUpTolerance = 0.22f;
    constexpr float kTerrainStepUpTolerance = kWorldIslandMaxWalkStepUp;
    const bool worldIslandTerrain = g_game.scene == SceneKind::WorldMap && !g_sceneTerrainTriangles.empty();
    float groundY = worldIslandTerrain ? fallbackY : WorldIslandFallbackGroundY(position, fallbackY, actorRadius);
    bool foundSupport = false;
    for (size_t colliderIndex = 0; colliderIndex < SceneColliderCount(); ++colliderIndex)
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        if (worldIslandTerrain && IsWorldIslandWalk())
        {
            break;
        }
        if (collider.trigger || !collider.blocksActors ||
            !IsSceneColliderActive(collider) || !SceneColliderContainsXZ(collider, position, actorRadius))
        {
            continue;
        }

        const float topY = SceneColliderTopY(collider);
        const float stepTolerance = collider.terrainSupport ? kTerrainStepUpTolerance : kSupportStepUpTolerance;
        if (topY > groundY && topY <= position.y + stepTolerance)
        {
            groundY = topY;
            foundSupport = true;
        }
    }
    if (worldIslandTerrain)
    {
        float terrainY = groundY;
        const float maxTerrainY = std::max(position.y + kTerrainStepUpTolerance, fallbackY + kTerrainStepUpTolerance);
        if (WorldIslandSurfaceSupportAt(position, actorRadius, maxTerrainY, terrainY))
        {
            return foundSupport ? std::max(groundY, terrainY) : terrainY;
        }
        return foundSupport ? groundY : fallbackY;
    }

    const float footSample = std::max(0.08f, actorRadius * 0.92f);
    const float diagonalSample = footSample * 0.70710678f;
    const XMFLOAT3 samples[] = {
        position,
        {position.x + footSample, position.y, position.z},
        {position.x - footSample, position.y, position.z},
        {position.x, position.y, position.z + footSample},
        {position.x, position.y, position.z - footSample},
        {position.x + diagonalSample, position.y, position.z + diagonalSample},
        {position.x - diagonalSample, position.y, position.z + diagonalSample},
        {position.x + diagonalSample, position.y, position.z - diagonalSample},
        {position.x - diagonalSample, position.y, position.z - diagonalSample}};
    const float triangleMargin = std::max(0.055f, actorRadius * 0.22f);
    for (const SceneTerrainTriangle& triangle : g_sceneTerrainTriangles)
    {
        for (const XMFLOAT3& sample : samples)
        {
            float terrainY = fallbackY;
            if (!SceneTerrainTriangleHeightAt(triangle, sample, triangleMargin, terrainY))
            {
                continue;
            }
            if (terrainY > groundY && terrainY <= position.y + kTerrainStepUpTolerance)
            {
                groundY = terrainY;
            }
        }
    }
    return groundY;
}

bool SceneActorSupportGroundY(const XMFLOAT3& position, const ActorCapsule& actor, float maxY, float& outGroundY)
{
    const float actorRadius = std::max(0.0f, actor.radius);
    bool found = false;
    float bestY = -1.0e30f;
    TownCollisionCursor colliderCandidates;
    size_t colliderIndex = 0;
    while (colliderCandidates.Next(position, actorRadius, colliderIndex))
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        if (collider.ownShip) continue;
        if (collider.trigger || !collider.blocksActors ||
            !IsSceneColliderActive(collider) || !SceneColliderContainsXZ(collider, position, actorRadius))
        {
            continue;
        }

        const float topY = SceneColliderTopY(collider);
        if (topY > maxY)
        {
            continue;
        }
        // A support surface must already be at (or just below) the actor's
        // feet.  The former step-up window also accepted the top of a rail
        // while the captain was beside/below it.  On the first rising frame
        // that rail became the selected "ground"; the moving-deck projection
        // then put the captain back on the deck, which looked like a downward
        // crush.  Rails and other boxes remain fully blocking and standable:
        // once the captain is above their top, they are valid support again.
        if (topY > position.y + 0.10f)
        {
            continue;
        }
        if (!found || topY > bestY)
        {
            found = true;
            bestY = topY;
        }
    }
    colliderCandidates.Finish();

    const float footSample = std::max(0.08f, actorRadius * 0.92f);
    const float diagonalSample = footSample * 0.70710678f;
    const XMFLOAT3 samples[] = {
        position,
        {position.x + footSample, position.y, position.z},
        {position.x - footSample, position.y, position.z},
        {position.x, position.y, position.z + footSample},
        {position.x, position.y, position.z - footSample},
        {position.x + diagonalSample, position.y, position.z + diagonalSample},
        {position.x - diagonalSample, position.y, position.z + diagonalSample},
        {position.x + diagonalSample, position.y, position.z - diagonalSample},
        {position.x - diagonalSample, position.y, position.z - diagonalSample}};
    const float triangleMargin = std::max(0.055f, actorRadius * 0.22f);
    const bool indexed = g_townCollisionIndexActive && !g_townCollisionLinear &&
        std::isfinite(position.x) && std::isfinite(position.z) && std::isfinite(actorRadius);
    thread_local std::vector<int> terrainCandidates;
    if (indexed)
    {
        float minX = position.x, maxX = position.x, minZ = position.z, maxZ = position.z;
        for (const XMFLOAT3& sample : samples)
        {
            minX = std::min(minX, sample.x); maxX = std::max(maxX, sample.x);
            minZ = std::min(minZ, sample.z); maxZ = std::max(maxZ, sample.z);
        }
        // Bounds use the actual rounded sample coordinates. Extra broad-phase
        // padding covers inverse-bound arithmetic at large world coordinates;
        // it never changes HeightAt's original narrow-phase margin.
        const float pad = triangleMargin + 0.0001f + 0.000002f *
            (std::abs(minX) + std::abs(maxX) + std::abs(minZ) + std::abs(maxZ) + triangleMargin);
        CollectSceneSurfaceCandidates(minX - pad, maxX + pad, minZ - pad, maxZ + pad, terrainCandidates);
    }
    const size_t terrainCount = indexed ? terrainCandidates.size() : g_sceneTerrainTriangles.size();
    for (size_t candidateIndex = 0; candidateIndex < terrainCount; ++candidateIndex)
    {
        const auto& triangle = g_sceneTerrainTriangles[indexed
            ? static_cast<size_t>(terrainCandidates[candidateIndex]) : candidateIndex];
        for (const XMFLOAT3& sample : samples)
        {
            float terrainY = kWorldIslandFallGroundY;
            if (!SceneTerrainTriangleHeightAt(triangle, sample, triangleMargin, terrainY) || terrainY > maxY)
            {
                continue;
            }
            if (!found || terrainY > bestY)
            {
                found = true;
                bestY = terrainY;
            }
        }
    }

    if (found)
    {
        outGroundY = bestY;
    }
    return found;
}

bool SceneActorSupportGroundY(const XMFLOAT3& position, float actorRadius, float maxY, float& outGroundY)
{
    return SceneActorSupportGroundY(position, {actorRadius, kCaptainCapsuleHeight}, maxY, outGroundY);
}

bool WorldShipDeckSupportGroundY(const XMFLOAT3& position, const ActorCapsule&, float maxY, float& outGroundY)
{
    if (g_game.scene != SceneKind::WorldMap)
    {
        return false;
    }
    return FixedShipWorldSupport(position, maxY, outGroundY);
}

bool WorldShipDeckSupportGroundY(const XMFLOAT3& position, float actorRadius, float maxY, float& outGroundY)
{
    return WorldShipDeckSupportGroundY(position, {actorRadius, kCaptainCapsuleHeight}, maxY, outGroundY);
}

bool WorldIslandTerrainSupportGroundY(const XMFLOAT3& position, float actorRadius, float maxY, float& outGroundY)
{
    return WorldIslandSurfaceSupportAt(position, actorRadius, maxY, outGroundY);
}

bool ScenePointHitsSolid(const XMFLOAT3& position, float radius = 0.0f)
{
    if (NavalGangwayPointSolid(position, radius)) return true;
    if (NavalEnemyPointSolid(position, radius)) return true;
    if (!IsIslandInteractionScene() && !HasLoadedWorldIslandInteractions() && !IsLocalCombatScene() && !IsWorldDeckWalk() && !IsWorldSwimming())
    {
        return false;
    }

    TownCollisionCursor candidates;
    size_t colliderIndex = 0;
    while (candidates.Next(position, radius, colliderIndex))
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        if (collider.trigger || !collider.blocksShots || !IsSceneColliderActive(collider))
        {
            continue;
        }
        if (!SceneColliderContainsY(collider, position.y) || !SceneColliderContainsXZ(collider, position, radius))
        {
            continue;
        }
        return true;
    }
    return false;
}

bool SceneSegmentHitsSolid(const XMFLOAT3& from, const XMFLOAT3& to, float radius, XMFLOAT3* impact = nullptr)
{
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    const float dz = to.z - from.z;
    const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
    const int steps = std::max(1, static_cast<int>(std::ceil(length / 0.16f)));
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const XMFLOAT3 point{
            from.x + dx * t,
            from.y + dy * t,
            from.z + dz * t};
        if (ScenePointHitsSolid(point, radius))
        {
            if (impact)
            {
                *impact = point;
            }
            return true;
        }
    }
    return false;
}

#include "gameplay/world/pirate_town_vertical_collision.h"

void ResolveSceneCollisions(XMFLOAT3& position, const ActorCapsule& actor)
{
    if (NavalRuntimeActive()) ResolveNavalEnemyActorCollision(position, actor);
    if (!IsIslandInteractionScene() && !HasLoadedWorldIslandInteractions() && !IsLocalCombatScene() && !IsWorldDeckWalk() && !IsWorldSwimming())
    {
        return;
    }

    const float actorRadius = std::max(0.0f, actor.radius);
    const float actorHeight = std::max(actor.radius * 2.0f, actor.height);
    TownCollisionCursor candidates;
    size_t colliderIndex = 0;
    while (candidates.Next(position, actorRadius, colliderIndex))
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        if (collider.trigger || !collider.blocksActors || !IsSceneColliderActive(collider))
        {
            continue;
        }
        if (collider.heightLimited)
        {
            const float actorBottom = position.y;
            const float actorTop = position.y + actorHeight;
            const float colliderBottom = collider.centerY - collider.halfY;
            const float colliderTop = collider.centerY + collider.halfY;
            if (actorTop <= colliderBottom || actorBottom >= colliderTop - 0.02f)
            {
                continue;
            }
            // Solid boxes use a rounded top edge matching the actor
            // capsule. Treat feet within one capsule-radius of the top as a
            // top contact, otherwise narrow roofs and wheel crossbars push the
            // actor sideways before a landing frame can recognize support.
            // Authored town treads allow the existing step-up height so the
            // forward capsule edge does not catch several narrow steps ahead.
            const float topContactBand = collider.authoredWalkStep
                ? std::max(kWorldIslandMaxWalkStepUp, actorRadius + 0.04f)
                : std::max(0.10f, actorRadius + 0.04f);
            if (actorBottom >= colliderTop - topContactBand)
            {
                continue;
            }
        }

        if (collider.box)
        {
            XMFLOAT3 push{};
            if (!SceneBoxCapsuleOverlapXZ(collider, position, actorRadius, &push))
            {
                continue;
            }
            position.x += push.x;
            position.z += push.z;
            continue;
        }

        const float minimum = actorRadius + collider.radius;
        const float dx = position.x - collider.position.x;
        const float dz = position.z - collider.position.z;
        const float distanceSq = dx * dx + dz * dz;
        if (distanceSq <= 0.0001f || distanceSq >= minimum * minimum)
        {
            continue;
        }

        const float distance = std::sqrt(distanceSq);
        const float push = minimum - distance;
        position.x += dx / distance * push;
        position.z += dz / distance * push;
    }
    candidates.Finish();
    const float actorY = position.y;
    if (IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
    {
        ConstrainIslandWalkPosition(position, actorRadius);
        position.y = actorY;
    }
    else if (g_game.scene == SceneKind::ShipDeck)
    {
        ConstrainShipAreaWalkPosition(position);
        position.y = actorY;
    }
}

void ResolveSceneCollisions(XMFLOAT3& position, float actorRadius)
{
    ResolveSceneCollisions(position, {actorRadius, kCaptainCapsuleHeight});
}

void MoveSceneCapsuleHorizontal(XMFLOAT3& position, const XMFLOAT3& delta, const ActorCapsule& actor)
{
    const float distance = std::sqrt(delta.x * delta.x + delta.z * delta.z);
    if (distance <= 0.0001f)
    {
        ResolveSceneCollisions(position, actor);
        return;
    }

    // Do not let a long dodge, knockback impulse, or low-frame-rate movement
    // jump across a thin wall.  The old twelve-step cap stopped honoring the
    // capsule-sized sampling distance for sufficiently large deltas.
    const int steps = std::clamp(static_cast<int>(std::ceil(distance / std::max(0.06f, actor.radius * 0.60f))), 1, 64);
    const float stepX = delta.x / static_cast<float>(steps);
    const float stepZ = delta.z / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i)
    {
        position.x += stepX;
        position.z += stepZ;
        ResolveSceneCollisions(position, actor);
    }
}

void MoveCaptainCapsuleHorizontal(const XMFLOAT3& delta)
{
    if (PirateLeviathanContact::Active() && g_game.scene == SceneKind::WorldMap)
    {
        PirateLeviathanRider::MoveHorizontal(delta);
        return;
    }
    MoveSceneCapsuleHorizontal(g_game.captainPosition, delta, CaptainCapsule());
}

float MeleeKnockbackForceForStep(const ItemDef& weapon, bool armed, const WeaponActionStep& step)
{
    const float weaponWeight = armed ? static_cast<float>(weapon.power) * 0.035f + (1.15f - weapon.speed) * 0.85f : 0.35f;
    return (2.0f + weaponWeight + static_cast<float>(g_game.playerStats.strength) * 0.13f) *
        step.knockbackMultiplier;
}

float MeleeKnockbackForce(const ItemDef& weapon, bool armed)
{
    return MeleeKnockbackForceForStep(weapon, armed, MeleeActionStep(weapon, armed));
}

float RangedKnockbackForce(const ItemDef& weapon)
{
    return 1.25f + static_cast<float>(weapon.power) * 0.030f + static_cast<float>(g_game.playerStats.cunning) * 0.045f;
}

RangedWeaponFamily RangedFamily(const ItemDef& weapon)
{
    if (std::strstr(weapon.name, "BOW")) return RangedWeaponFamily::Bow;
    if (std::strstr(weapon.name, "DRAGON")) return RangedWeaponFamily::DragonGun;
    if (std::strstr(weapon.name, "MUSKET")) return RangedWeaponFamily::Musket;
    if (std::strstr(weapon.name, "CARBINE")) return RangedWeaponFamily::Carbine;
    return RangedWeaponFamily::Pistol;
}

WeaponSkillId WeaponSkillForRanged(const ItemDef& weapon)
{
    if (RangedFamily(weapon) == RangedWeaponFamily::Bow) return WeaponSkillId::Bow;
    return RangedFamily(weapon) == RangedWeaponFamily::Pistol
        ? WeaponSkillId::Handgun
        : WeaponSkillId::LongGun;
}

bool IsHandgunAction(PlayerRangedAction action)
{
    return action >= PlayerRangedAction::HandgunLevel1 && action <= PlayerRangedAction::HandgunLevel10;
}

bool IsLongGunAction(PlayerRangedAction action)
{
    return action >= PlayerRangedAction::LongGunLevel1 && action <= PlayerRangedAction::LongGunLevel10;
}

bool IsBowAction(PlayerRangedAction action)
{
    return action >= PlayerRangedAction::BowLevel1 && action <= PlayerRangedAction::BowLevel10;
}

int RequiredWeaponSkillLevel(PlayerRangedAction action)
{
    switch (action)
    {
    case PlayerRangedAction::HandgunLevel1:
    case PlayerRangedAction::LongGunLevel1:
    case PlayerRangedAction::BowLevel1: return 1;
    case PlayerRangedAction::HandgunLevel4:
    case PlayerRangedAction::LongGunLevel4:
    case PlayerRangedAction::BowLevel4: return 4;
    case PlayerRangedAction::HandgunLevel7:
    case PlayerRangedAction::LongGunLevel7:
    case PlayerRangedAction::BowLevel7: return 7;
    case PlayerRangedAction::HandgunLevel10:
    case PlayerRangedAction::LongGunLevel10:
    case PlayerRangedAction::BowLevel10: return 10;
    case PlayerRangedAction::Normal:
    default: return 0;
    }
}


bool IsRangedActionCompatible(PlayerRangedAction action, const ItemDef& weapon)
{
    if (action == PlayerRangedAction::Normal) return true;
    const WeaponSkillId skill = WeaponSkillForRanged(weapon);
    return (skill == WeaponSkillId::Handgun && IsHandgunAction(action)) ||
        (skill == WeaponSkillId::LongGun && IsLongGunAction(action)) ||
        (skill == WeaponSkillId::Bow && IsBowAction(action));
}

float RangedProjectileSpeed(RangedWeaponFamily family)
{
    switch (family)
    {
    case RangedWeaponFamily::Musket: return 34.0f;
    case RangedWeaponFamily::Carbine: return 31.0f;
    case RangedWeaponFamily::DragonGun: return 25.0f;
    case RangedWeaponFamily::Bow: return 22.0f;
    case RangedWeaponFamily::Pistol:
    default: return 27.0f;
    }
}

float RangedRecoilStrength(RangedWeaponFamily family)
{
    switch (family)
    {
    case RangedWeaponFamily::Musket: return 1.18f;
    case RangedWeaponFamily::Carbine: return 0.72f;
    case RangedWeaponFamily::DragonGun: return 1.48f;
    case RangedWeaponFamily::Bow: return 0.18f;
    case RangedWeaponFamily::Pistol:
    default: return 0.92f;
    }
}

void AddKnockback(XMFLOAT3& velocity, const XMFLOAT3& targetPosition, const XMFLOAT3& sourcePosition, float force)
{
    XMFLOAT3 direction = Direction2D(sourcePosition, targetPosition);
    velocity.x += direction.x * force;
    velocity.z += direction.z * force;
}

XMFLOAT3 CaptainWorldPositionFromShipLocal()
{
    return CaptainWorldPositionFromShipLocalOriginalCpu(ShipVisualPlacementDefaultSourcesCpu{},g_game);
}

void SyncCaptainShipLocalFromWorld(const XMFLOAT3& worldPosition)
{
    const XMFLOAT3 local = ShipVisualWorldToLocal(worldPosition, g_game.shipPosition, g_game.shipYaw);
    g_game.captainLocal = local;
    g_game.captainY = local.y;
}

void SyncCaptainWorldFromShipLocal()
{
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
}

#include "rendering/animation/pirate_captain_placement_original_cpu.h"

XMFLOAT3 CaptainWorldPosition()
{
    const CaptainPlacementDefaultSourcesCpu sources;
    return CaptainWorldPositionOriginalCpu(sources);
}

float CurrentWalkGroundY();

XMFLOAT3 CaptainVisualBasePosition()
{
    const CaptainPlacementDefaultSourcesCpu sources;
    return CaptainVisualBasePositionOriginalCpu(sources);
}

XMFLOAT3 GameplayCameraLookAtPosition()
{
    const XMFLOAT3 forward = CameraForward(g_game.camera.yaw, g_game.camera.pitch);
    const bool characterWalkCamera =
        IsLocalCombatScene() || IsWorldDeckWalk() ||
        g_game.mode == PlayerMode::IslandWalk ||
        g_game.mode == PlayerMode::Swimming;
    if ((g_game.firstPerson && characterWalkCamera) ||
        g_game.mode == PlayerMode::ShipSteering)
    {
        return {
            g_game.camera.position.x + forward.x * 10.0f,
            g_game.camera.position.y + forward.y * 10.0f,
            g_game.camera.position.z + forward.z * 10.0f};
    }

    const XMFLOAT3 target = CaptainVisualBasePosition();
    const float targetHeight = characterWalkCamera
        ? kCaptainEyeHeight + 0.16f
        : 1.1f;
    return {target.x, target.y + targetHeight, target.z};
}

XMFLOAT3 GameplayCameraCenterDirection()
{
    const XMFLOAT3 at = GameplayCameraLookAtPosition();
    const XMFLOAT3 delta{
        at.x - g_game.camera.position.x,
        at.y - g_game.camera.position.y,
        at.z - g_game.camera.position.z};
    const float length = std::sqrt(
        delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    if (length <= 0.001f)
        return CameraForward(g_game.camera.yaw, g_game.camera.pitch);
    return {delta.x / length, delta.y / length, delta.z / length};
}

float PlayerLanternYaw()
{
    return g_game.mode == PlayerMode::ShipSteering ? g_game.shipYaw : g_game.captainYaw;
}

XMFLOAT3 PlayerLanternThirdPersonPosition(float timeSeconds)
{
    const float yaw = PlayerLanternYaw();
    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 right = ShipRight(yaw);
    XMFLOAT3 position = CaptainVisualBasePosition();
    const float sway = std::sin(timeSeconds * 2.7f + position.x * 0.11f + position.z * 0.07f) * 0.045f;
    position.x += right.x * 0.36f + forward.x * 0.18f;
    position.y += 0.88f + sway;
    position.z += right.z * 0.36f + forward.z * 0.18f;
    return position;
}

XMFLOAT3 PlayerLanternWorldPosition(float timeSeconds)
{
    if (g_game.firstPerson && (IsLocalCombatScene() || IsWorldDeckWalk() || g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::Swimming))
    {
        const XMFLOAT3 forward = CameraForward(g_game.camera.yaw, g_game.camera.pitch);
        const XMFLOAT3 right = ShipRight(g_game.camera.yaw);
        const XMFLOAT3 up = CameraUp(g_game.camera.yaw, g_game.camera.pitch);
        const float sway = std::sin(timeSeconds * 2.4f) * 0.035f;
        return {
            g_game.camera.position.x + forward.x * 0.64f + right.x * 0.30f + up.x * (-0.24f + sway),
            g_game.camera.position.y + forward.y * 0.64f + right.y * 0.30f + up.y * (-0.24f + sway),
            g_game.camera.position.z + forward.z * 0.64f + right.z * 0.30f + up.z * (-0.24f + sway)};
    }

    return PlayerLanternThirdPersonPosition(timeSeconds);
}

#include "gameplay/combat/pirate_grapple_muzzle_original_cpu.h"

XMFLOAT3 PlayerGrappleMuzzlePosition()
{
    PlayerGrappleMuzzleDefaultSourcesCpu sources;
    return PlayerGrappleMuzzlePositionOriginalCpu(sources);
}

XMFLOAT3 InteractionPosition()
{
    return CaptainWorldPosition();
}

bool IsWalkMode()
{
    return IsWalkModeOriginalCpu(g_game);
}

enum class SailInteractionTargetKind
{
    None,
    BuiltIn,
    Station,
    FixedMain,
};

struct SailInteractionTarget
{
    SailInteractionTargetKind kind = SailInteractionTargetKind::None;
    int index = -1;
    XMFLOAT3 position{0.0f, 0.0f, 0.0f};
    float openAmount = 1.0f;
};

float Length3DLocal(const XMFLOAT3& value)
{
    return std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
}

XMFLOAT3 Normalize3DLocal(const XMFLOAT3& value, const XMFLOAT3& fallback = {0.0f, 0.0f, 1.0f})
{
    const float length = Length3DLocal(value);
    if (length < 0.001f)
    {
        return fallback;
    }
    return {value.x / length, value.y / length, value.z / length};
}

float Dot3DLocal(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

bool FindLookedAtSailInteractionTarget(SailInteractionTarget& target)
{
    target = {};
    if (!IsShipDeckInteraction() || g_game.shipArea != ShipArea::Deck)
    {
        return false;
    }

    const XMFLOAT3 actor = CaptainWorldPosition();
    const XMFLOAT3 aim = Normalize3DLocal(CameraForward(g_game.camera.yaw, g_game.camera.pitch));
    {
        // Reach the main-sail tackle at the mast, not the canvas high overhead.
        const XMFLOAT3 center = ShipVisualLocalToWorld(FixedShipPoint(
            OwnShipIsWarship() ? pirate::fixed_ship::Point{1.55f,4.10f,0.0f} : pirate::fixed_ship::Point{0.0f,2.10f,0.20f}),
            g_game.shipPosition,g_game.shipYaw);
        const XMFLOAT3 delta{center.x-actor.x,center.y-actor.y,center.z-actor.z};
        if (!IsWorldDeckWalk() || Length3DLocal(delta)>1.30f ||
            Dot3DLocal(Normalize3DLocal(delta),aim)<0.45f) return false;
        target.kind = SailInteractionTargetKind::FixedMain;
        target.index = 0;
        target.position = center;
        target.openAmount = g_game.fixedShipSailOpen;
        return true;
    }
}

bool HasLookedAtSailInteractionTarget()
{
    SailInteractionTarget target;
    return FindLookedAtSailInteractionTarget(target);
}

void ResetSailHoldInteraction()
{
    g_game.sailHoldTargetKind = 0;
    g_game.sailHoldTargetIndex = -1;
    g_game.sailHoldTimer = 0.0f;
    g_game.sailHoldProgress = 0.0f;
    g_game.sailHoldArmed = false;
}

void ReleaseSailHoldInteraction()
{
    ResetSailHoldInteraction();
    g_game.sailHoldConsumed = false;
}

float CurrentWalkGroundYWithoutLeviathan()
{
    if (g_game.scene == SceneKind::ActionArena)
    {
        // The arena has one authored flat walk plane. It is intentionally not
        // registered as a blocking ship-deck box, so its support must not be
        // inferred from ship areas or nearby wall collider tops.
        return kDeckGroundY;
    }
    if (IsLocalCombatScene())
    {
        return SceneSupportGroundY(g_game.captainPosition, ShipAreaGroundY(ShipAreaForY(g_game.captainY)));
    }
    if (IsWorldDeckWalk() || IsWorldIslandWalk())
    {
        // Airborne town actors can land only on a surface already below their
        // feet. Step-up reach is reserved for grounded walking.
        const float supportMaxY = g_game.captainPosition.y +
            ((g_townCollisionIndexActive && IsWorldIslandWalk() && g_game.jumpVelocity != 0.0f)
                ? 0.0f : kWorldIslandMaxWalkStepUp);
        float groundY = kWorldIslandFallGroundY;
        int enemyDeck = -1;
        if (NavalGangwaySupport(g_game.captainPosition,
            supportMaxY, groundY)) return groundY;
        if (NavalEnemyDeckSupport(g_game.captainPosition,
            supportMaxY, groundY, enemyDeck)) return groundY;
        if (WorldShipDeckSupportGroundY(
            g_game.captainPosition,
            CaptainCapsule(),
            supportMaxY,
            groundY))
        {
            return groundY;
}
        if (WorldIslandTerrainSupportGroundY(
            g_game.captainPosition,
            kCaptainCollisionRadius,
            supportMaxY,
            groundY))
        {
            return groundY;
        }
        if (SceneActorSupportGroundY(
            g_game.captainPosition,
            CaptainCapsule(),
            supportMaxY,
            groundY))
        {
            return groundY;
}
        return kWorldIslandFallGroundY;
    }
    if (IsWorldSwimming())
    {
        return PlayerWaterSurfaceY(g_game.captainPosition) + kSwimSurfaceOffset;
    }
    return kCaptainGroundY;
}

float CurrentWalkGroundY()
{
    const float groundY = CurrentWalkGroundYWithoutLeviathan();
    if (IsWorldDeckWalk() || IsWorldIslandWalk())
    {
        PirateLeviathanRider::Contact support;
        const float reach = g_game.jumpVelocity == 0.0f ? kWorldIslandMaxWalkStepUp : 0.0f;
        if (PirateLeviathanRider::Ground(g_game.captainPosition, g_game.captainPosition.y + reach, support))
            return std::max(groundY, support.point.y);
    }
    return groundY;
}

bool AreEnemies(UnitTeam a, UnitTeam b)
{
    if (a == UnitTeam::Enemy)
    {
        return b == UnitTeam::Player || b == UnitTeam::Ally;
    }
    return b == UnitTeam::Enemy;
}

bool IsHostileToCrew(const FootUnit& unit)
{
    return unit.alive && unit.team == UnitTeam::Enemy && unit.hostile;
}

bool HasAliveLandingEnemy()
{
    if (!IsIslandInteractionScene())
    {
        return false;
    }
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (IsHostileToCrew(unit))
        {
            return true;
        }
    }
    return false;
}

float RandomFromPosition(const XMFLOAT3& p, float salt)
{
    const float value = std::sin(p.x * 12.9898f + p.z * 78.233f + salt * 37.719f) * 43758.5453f;
    return value - std::floor(value);
}

float Hash01(float x, float z, float salt)
{
    const float value = std::sin(x * 12.9898f + z * 78.233f + salt * 37.719f) * 43758.5453f;
    return value - std::floor(value);
}

float SmoothStep01(float value)
{
    value = Clamp01(value);
    return value * value * (3.0f - 2.0f * value);
}

float IslandHeightAmplitude(const Island& island)
{
    return IslandHeightAmplitudeOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island);
}

enum class IslandGenerationArchetype : uint8_t
{
    LegacyRound,
    SmallCove,
    ShipwreckCrescent,
    TownHarbor,
    LargeStronghold
};

struct IslandShapeLobe
{
    XMFLOAT2 center{0.0f, 0.0f};
    XMFLOAT2 axes{1.0f, 1.0f};
    float rotation = 0.0f;
};

struct IslandGenerationProfile
{
    IslandGenerationArchetype archetype = IslandGenerationArchetype::LegacyRound;
    std::array<IslandShapeLobe, 3> lobes{};
    int lobeCount = 0;
    float landingAngle = -XM_PIDIV2;
    float bayWidth = 0.45f;
    float bayDepth = 0.0f;
    float heroAngle = XM_PIDIV2;
};

IslandGenerationProfile BuildIslandGenerationProfile(const Island& island)
{
    return BuildIslandGenerationProfileOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island);
}

float IslandLobeRayExtent(const IslandShapeLobe& lobe, float angle)
{
    const float dx = std::cos(angle);
    const float dz = std::sin(angle);
    const float c = std::cos(lobe.rotation);
    const float s = std::sin(lobe.rotation);
    const float localDx = c * dx + s * dz;
    const float localDz = -s * dx + c * dz;
    const float localCx = c * lobe.center.x + s * lobe.center.y;
    const float localCz = -s * lobe.center.x + c * lobe.center.y;
    const float invAx2 = 1.0f / std::max(0.01f, lobe.axes.x * lobe.axes.x);
    const float invAz2 = 1.0f / std::max(0.01f, lobe.axes.y * lobe.axes.y);
    const float a = localDx * localDx * invAx2 + localDz * localDz * invAz2;
    const float b = -2.0f * (localDx * localCx * invAx2 + localDz * localCz * invAz2);
    const float cTerm = localCx * localCx * invAx2 + localCz * localCz * invAz2 - 1.0f;
    const float discriminant = b * b - 4.0f * a * cTerm;
    if (discriminant <= 0.0f || a <= 0.0001f)
    {
        return 0.0f;
    }
    return std::max(0.0f, (-b + std::sqrt(discriminant)) / (2.0f * a));
}

float IslandTerrainOutlineAtAngle(const Island& island, float angle)
{
    return IslandTerrainOutlineAtAngleOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, angle);
}

struct IslandCoastSample
{
    float dryRadius = 1.0f;
    float waterlineRadius = 1.0f;
    float shallowRadius = 1.0f;
    float seabedRadius = 1.0f;
};

IslandCoastSample SampleIslandCoastAtAngle(const Island& island, float angle)
{
    if(IslandOmittedForOceanInspection(island))return {0,0,0,0};
    return SampleIslandCoastAtAngleOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, angle);
}

float IslandCoastSignedDistance(const Island& island, float localX, float localZ)
{
    const float angle = std::atan2(localZ, localX);
    const IslandCoastSample coast = SampleIslandCoastAtAngle(island, angle);
    return std::sqrt(localX * localX + localZ * localZ) - coast.waterlineRadius;
}

float IslandTerrainWalkRadiusAtAngle(const Island& island, float angle)
{
    return SampleIslandCoastAtAngle(island, angle).dryRadius;
}

float IslandTerrainRadiusAtPosition(const Island& island, const XMFLOAT3& position)
{
    const float angle = std::atan2(position.z - island.position.z, position.x - island.position.x);
    return IslandTerrainWalkRadiusAtAngle(island, angle);
}

float HomePortMovementTestSlopeLift(const Island& island, float localX, float localZ)
{
    return HomePortMovementTestSlopeLiftOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, localX, localZ);
}

float IslandLocalHeightAt(const Island& island, float localX, float localZ)
{
    if(IslandOmittedForOceanInspection(island))return -100.0f;
    return IslandLocalHeightAtOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, localX, localZ);
}

float IslandWorldHeightAt(const Island& island, float worldX, float worldZ)
{
    return IslandWorldHeightAtOriginalTerrainCpu(IslandTerrainDefaultSourcesCpu{}, island, worldX, worldZ);
}

#include "gameplay/world/pirate_island_terrain_original_cpu.h"

struct IslandTraversalLayout
{
    XMFLOAT3 landingLocal{0.0f, 0.0f, 0.0f};
    XMFLOAT3 pathMidLocal{0.0f, 0.0f, 0.0f};
    XMFLOAT3 poiLocal{0.0f, 0.0f, 0.0f};
    XMFLOAT3 landmarkLocal{0.0f, 0.0f, 0.0f};
    float pathHalfWidth = 2.2f;
    float poiClearanceRadius = 4.0f;
};

XMFLOAT3 IslandLayoutPointAt(
    const Island& island,
    float angle,
    float dryRadiusRatio)
{
    const float dryRadius =
        SampleIslandCoastAtAngle(island, angle).dryRadius * dryRadiusRatio;
    const float localX = std::cos(angle) * dryRadius;
    const float localZ = std::sin(angle) * dryRadius;
    return {localX, IslandLocalHeightAt(island, localX, localZ), localZ};
}

IslandTraversalLayout BuildIslandTraversalLayout(const Island& island)
{
    const IslandGenerationProfile generation = BuildIslandGenerationProfile(island);
    IslandTraversalLayout layout;
    layout.pathHalfWidth = std::clamp(island.radius * 0.070f, 1.8f, 3.2f);
    layout.poiClearanceRadius = std::clamp(island.radius * 0.125f, 3.4f, 6.5f);

    const float landingAngle = generation.landingAngle;
    const float poiAngle = landingAngle + XM_PI +
        std::atan2(
            std::sin(generation.heroAngle - landingAngle - XM_PI),
            std::cos(generation.heroAngle - landingAngle - XM_PI)) * 0.48f;
    layout.landingLocal = IslandLayoutPointAt(island, landingAngle, 0.82f);
    layout.pathMidLocal = IslandLayoutPointAt(
        island,
        landingAngle + std::atan2(
            std::sin(poiAngle - landingAngle),
            std::cos(poiAngle - landingAngle)) * 0.46f,
        0.30f);
    layout.poiLocal = IslandLayoutPointAt(island, poiAngle, 0.38f);
    layout.landmarkLocal = IslandLayoutPointAt(island, generation.heroAngle, 0.66f);
    return layout;
}

float DistanceToIslandPathSegment(
    const XMFLOAT3& point,
    const XMFLOAT3& a,
    const XMFLOAT3& b)
{
    const float abX = b.x - a.x;
    const float abZ = b.z - a.z;
    const float lengthSq = abX * abX + abZ * abZ;
    if (lengthSq <= 0.0001f)
    {
        const float dx = point.x - a.x;
        const float dz = point.z - a.z;
        return std::sqrt(dx * dx + dz * dz);
    }
    const float t = std::clamp(
        ((point.x - a.x) * abX + (point.z - a.z) * abZ) / lengthSq,
        0.0f,
        1.0f);
    const float dx = point.x - (a.x + abX * t);
    const float dz = point.z - (a.z + abZ * t);
    return std::sqrt(dx * dx + dz * dz);
}

float DistanceToIslandMainPath(
    const IslandTraversalLayout& layout,
    const XMFLOAT3& point)
{
    return std::min(
        DistanceToIslandPathSegment(point, layout.landingLocal, layout.pathMidLocal),
        DistanceToIslandPathSegment(point, layout.pathMidLocal, layout.poiLocal));
}

float IslandTerrainSlopeDegreesAt(
    const Island& island,
    float localX,
    float localZ,
    float sampleDistance = 0.8f)
{
    const float step = std::max(0.25f, sampleDistance);
    const float gradientX =
        (IslandLocalHeightAt(island, localX + step, localZ) -
            IslandLocalHeightAt(island, localX - step, localZ)) /
        (step * 2.0f);
    const float gradientZ =
        (IslandLocalHeightAt(island, localX, localZ + step) -
            IslandLocalHeightAt(island, localX, localZ - step)) /
        (step * 2.0f);
    return std::atan(std::sqrt(gradientX * gradientX + gradientZ * gradientZ)) *
        (180.0f / XM_PI);
}

bool IsValidWorldIslandIndex(int islandIndex)
{
    return islandIndex >= 0 && islandIndex < static_cast<int>(g_game.islands.size());
}

bool WorldPositionInsideIslandTerrain(const Island& island, const XMFLOAT3& position, float extraRadius)
{
    if (IslandOmittedForOceanInspection(island)) return false;
    if (IsRebuiltGoldenwake(island))
        return GoldenwakeContainsLocal(position.x-island.position.x,position.z-island.position.z,extraRadius);
    const float dx = position.x - island.position.x;
    const float dz = position.z - island.position.z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    return distance <= IslandTerrainRadiusAtPosition(island, position) + extraRadius;
}

int ActiveWorldTerrainIslandAt(const XMFLOAT3& position, float extraRadius)
{
    const int preferred[] = {
        g_game.activeWorldIslandIndex,
        g_game.autoLoadedWorldIslandIndex,
        g_loadedWorldIslandInteractions};
    for (const int islandIndex : preferred)
    {
        if (!IsValidWorldIslandIndex(islandIndex))
        {
            continue;
        }
        if (WorldPositionInsideIslandTerrain(g_game.islands[static_cast<size_t>(islandIndex)], position, extraRadius))
        {
            return islandIndex;
        }
    }

    int best = -1;
    float bestDistance = 999999.0f;
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        const Island& island = g_game.islands[i];
        if (!WorldPositionInsideIslandTerrain(island, position, extraRadius))
        {
            continue;
        }

        const float distance = Length2D(position, island.position);
        if (distance < bestDistance)
        {
            best = static_cast<int>(i);
            bestDistance = distance;
        }
    }
    return best;
}

bool ClampPositionToWorldIslandTerrain(XMFLOAT3& position, int islandIndex, float actorRadius, float captureMargin)
{
    if (!IsValidWorldIslandIndex(islandIndex))
    {
        return false;
    }

    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    // Mesh support and the normal actor solver handle authored edges and piers.
    if (IslandOmittedForOceanInspection(island)) return false;
    // A radial clamp would drag the player off the new south dock.
    if (IsRebuiltGoldenwake(island))
        return GoldenwakeContainsLocal(position.x-island.position.x,position.z-island.position.z,captureMargin);
    const float dx = position.x - island.position.x;
    const float dz = position.z - island.position.z;
    const float distanceSq = dx * dx + dz * dz;
    if (distanceSq <= 0.0001f)
    {
        return true;
    }

    const float distance = std::sqrt(distanceSq);
    const float angle = std::atan2(dz, dx);
    const float terrainRadius = IslandTerrainWalkRadiusAtAngle(island, angle);
    if (distance > terrainRadius + std::max(0.0f, captureMargin))
    {
        return false;
    }

    const float maxDistance = std::max(0.55f, terrainRadius - actorRadius * 1.55f);
    if (distance > maxDistance)
    {
        position.x = island.position.x + dx / distance * maxDistance;
        position.z = island.position.z + dz / distance * maxDistance;
    }
    return true;
}

int NearestWorldIslandAt(const XMFLOAT3& position, float extraRadius)
{
    int best = -1;
    float bestDistance = 999999.0f;
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        const Island& island = g_game.islands[i];
        const float distance = Length2D(position, island.position);
        if (distance <= island.radius * 1.18f + extraRadius && distance < bestDistance)
        {
            best = static_cast<int>(i);
            bestDistance = distance;
        }
    }
    return best;
}

float GroundY()
{
    return kCaptainGroundY;
}

float DeckGroundY()
{
    return kDeckGroundY;
}

const wchar_t* ModeName()
{
    if (g_game.shipBattleActive)
    {
        return L"Ship Battle";
    }
    if (g_game.scene == SceneKind::ShipDeck)
    {
        return L"Ship Deck";
    }
    if (g_game.scene == SceneKind::ActionArena)
    {
        return L"Arena";
    }
    switch (g_game.mode)
    {
    case PlayerMode::ShipSteering:
        return L"Ship";
    case PlayerMode::DeckWalk:
        return L"Deck";
    case PlayerMode::IslandWalk:
        return L"Island";
    case PlayerMode::Swimming:
        return g_game.playerClimbingShipLadder ? L"Climbing" :
            (IsWorldSurfaceFloating() ? (g_game.playerMoving ? L"Swimming" : L"Floating") :
                (IsWorldSwimmingInWater() ? L"Resurfacing" : L"Airborne"));
    default:
        return L"";
    }
}
