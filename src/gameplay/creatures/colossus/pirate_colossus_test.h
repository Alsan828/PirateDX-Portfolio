#pragma once
#include "pirate_colossus_seabed.h"

namespace PirateColossusTest
{
inline RenderMesh seabedMesh;
inline PirateColossusSeabed::Config seabedConfig;

inline PirateColossusSeabed::SurfaceSample SurfaceAt(float x, float z)
{
    if (!active || g_game.islands.empty()) return {};
    return PirateColossusSeabed::Sample(g_game.islands.front(), seabedConfig, x, z,
        SampleIslandCoastAtAngle, IslandLocalHeightAt);
}
}

// First active form follows the leviathan concept. Humanoid sources remain
// archived at their original paths and are not compiled into this entry.
#include "gameplay/creatures/leviathan/pirate_leviathan_beam_state.h"
#include "rendering/animation/pirate_leviathan_model_instance.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_navigation.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_water.h"
#include "rendering/creatures/pirate_leviathan_water_render.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_beam_collision.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_beam.h"
#include "rendering/creatures/pirate_leviathan_beam_render.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_controller.h"
#include "gameplay/creatures/leviathan/pirate_leviathan_encounter.h"

void EndColossusTest()
{
    PirateColossusHealth::EndSession();
    g_game.beamWaterPulses.clear();
    EndNavalColossusForms();
    ResetColossusTestUnits();
    PirateLeviathanCombat::Reset();
    CloseColossusFormWheel(false);
    ShutdownSkyRavagerForm();
    if (!PirateColossusTest::active) return;
    PirateColossusTest::Control::ReturnToShip();
    PirateColossusTest::Control::Shutdown();
    PirateColossusTest::encounterMode=false;PirateColossusTest::Encounter::Reset();
    PirateColossusTest::BeamCollision::ClearTargets();
    PirateAtmosphereCut::Reset();
    PirateColossusTest::active = false;
    PirateColossusTest::inspectSeabed = false;
    PirateColossusTest::Contacts::Clear();
    PirateColossusTest::BeamCollision::Clear();
    PirateColossusTest::BeamRender::Clear();
    PirateColossusTest::WaterRender::Clear();
    PirateColossusTest::Model::Clear();
    PirateColossusTest::Navigation::Clear();
    PirateColossusTest::seabedMesh = {};
    ClearBuiltSceneObjects();
    ResetWorldModelStreamingDx11();
    g_worldIslandInstances.clear();
    g_loadedWorldIslandInteractions = -1;
    ClearSceneCollision();
    PirateGraphics::flyCamera.enabled = false;
    PirateGraphics::flyCamera.look = false;
    PirateGraphics::flyCamera.seedReady = false;
    PirateGraphics::flyCamera.rawX = PirateGraphics::flyCamera.rawY = 0;
    ShipAudio::Silence();
    ResetGameKeys();
}

void PrepareColossusTestWorld()
{
    EndColossusTest();
    PirateColossusTest::encounterMode=false;PirateColossusTest::Encounter::Reset();
    PirateColossusTest::active = true; // Isolation precedes all resets/builds.
    PirateAtmosphereCut::Reset();
    g_navalTestActive = false;
    g_navalTestFinished = false;
    g_windLabEnabled = false;
    g_navalConnectionLabHeld = false;
    ResetNavalDirector();
    ShipAudio::Silence();
    GenerateWorld(PirateColossusTest::WorldSeed);

    // Reuse one existing ordinary island's local shape. Only this temporary
    // scene is recentered; accepted islands and the normal world stay intact.
    const auto sample = std::find_if(g_game.islands.begin(), g_game.islands.end(),
        [](const Island& island) {
            return island.kind == IslandKind::Wild && !island.boss && !island.banditCamp &&
                !(island.gridX == kShipwreckSliceIslandGridX && island.gridZ == kShipwreckSliceIslandGridZ);
        });
    if (sample == g_game.islands.end())
        throw std::runtime_error("Colossus test requires an existing non-town sample island.");
    Island island = *sample;
    island.position.x = island.position.z = 0.0f;
    island.gridX = island.gridZ = 0;
    island.charted = island.visited = true;
    g_game.islands.assign(1, island);
    PirateHarvest::Reset(); // Old generated catalog indices no longer apply.
    g_game.captains.clear();
    g_game.pirateGrids.clear();
    g_game.footUnits.clear();
    g_game.crew.sailors = g_game.crew.gunners = 0;
    g_game.shipPosition = {0.0f, 0.0f, -island.radius - 220.0f};
    g_game.shipYaw = 0.0f;
    StopShipMotion();
    g_game.shipAnchorDeployed = false;
    g_game.shipAnchorDrop = 0.0f;
    SyncShipGridFromWorldPosition();
    g_game.onboarding.phase = OnboardingPhase::ContractReady;
    g_game.firstContract.phase = FirstContractPhase::Completed;
    g_game.gameTimeSeconds = kVoyageStartClockSeconds;
    PirateColossusTest::seabedConfig = {};
    PirateColossusTest::seabedConfig.worldSeed = PirateColossusTest::WorldSeed;
    ResetGameKeys();
}

void PrepareColossusEncounterWorld()
{
    PrepareColossusTestWorld();
    PirateColossusTest::encounterMode=true;
}

void StartPreparedColossusTest()
{
    if (!PirateColossusTest::active || g_game.islands.size() != 1)
        throw std::runtime_error("Colossus test world was not prepared.");
    const Island& island = g_game.islands.front();
    auto source = IsFormalExplorationIsland(island)
        ? PirateColossusSeabed::BuildMesh<192, 120>(island, PirateColossusTest::seabedConfig,
            PirateColossusTest::SeabedRadius, SampleIslandCoastAtAngle, IslandLocalHeightAt)
        : PirateColossusSeabed::BuildMesh<96, 120>(island, PirateColossusTest::seabedConfig,
            PirateColossusTest::SeabedRadius, SampleIslandCoastAtAngle, IslandLocalHeightAt);
    CpuMesh mesh;
    PirateColossusTest::Model::floorSource = std::move(source);
    mesh.vertices = PirateColossusTest::Model::floorSource.vertices;
    mesh.indices = PirateColossusTest::Model::floorSource.indices;
    PirateColossusTest::seabedMesh = CreateRenderMesh(std::move(mesh));

    PirateVoyage::ResetForNewGame();
    ResetCabinMenuSession();
    ResetNarrativeState();
    g_game.flow = GameFlow::Playing;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.scene = SceneKind::WorldMap;
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
    g_game.captainY = g_game.captainPosition.y;
    EnterShipSteering();
    g_game.camera.yaw = g_game.shipYaw;
    g_game.cameraDesiredInitialized = false;
    g_game.playerThirdPersonCameraValid = false;
    // Entry defaults: automatic weather for transformation, storm for sailing
    // encounters. Seed the whole field now, before the first playable frame.
    const int weatherPreset = PirateColossusTest::encounterMode ? 6 : 0;
    g_game.debugWeatherManual = false;
    g_game.weatherPresetUsesVoyageClock = weatherPreset != 0;
    g_game.debugWeatherPreset = weatherPreset;
    g_game.debugWeatherPresetWeights.fill(0.0f);
    g_game.debugWeatherPresetWeights[weatherPreset] = 1.0f;
    g_game.debugWeatherPresetTransitionSource = g_game.debugWeatherPresetWeights;
    g_game.debugWeatherPresetTransitionAlpha = 1.0f;
    g_game.weatherFieldForceImmediate = true;
    RebuildWeatherField();
    g_game.targetWeatherBlend = TargetWeatherBlobBlend();
    g_game.currentWeatherBlend = g_game.targetWeatherBlend;
    g_game.windDirection = OceanWindDirection(GameClockSeconds());
    g_game.windStrength = Clamp01(g_game.currentWeatherBlend.wind);
    ++g_game.weatherRevision;
    InvalidateOriginalFftOcean();
    RebuildCaptainAppearanceMesh();
    PirateColossusTest::Model::Initialize();
    PirateColossusTest::Navigation::Initialize();
    if (!PirateColossusTest::BeamCollision::Initialize())
        throw std::runtime_error("Leviathan beam collision sources could not be prepared.");
    PirateColossusTest::WaterRender::Initialize();
    PirateColossusTest::BeamRender::Initialize();
    if (!PirateColossusTest::BeamRender::ready)
        throw std::runtime_error("Leviathan beam meshes could not be prepared.");
    PirateColossusTest::Control::Initialize();
    PrepareSkyRavagerForm();
    PirateColossusHealth::ResetSession();
    if(PirateColossusTest::encounterMode && !PirateColossusTest::Encounter::Spawn())
        throw std::runtime_error("Encounter leviathan could not be placed safely.");
    PirateColossusTest::Control::RecordTransformationDecision("session_ready");
    RebuildShipDeckColliders();
    AddWorldShipDeckColliders();
    MarkCurrentGridVisited();
    ResetGameKeys();
    if (g_renderer.hwnd) CaptureMouse(g_renderer.hwnd, true);
    if(PirateColossusTest::encounterMode)LogMessage(L"Colossus encounter: G selects your form. F1 / Developer / Colossus units spawns sea and flying NPCs. Close F1 to apply requests.");
    else LogMessage(L"Colossus test: G opens the form wheel. Choose Captain, Leviathan or Sky Ravager. Left click confirms; G / Esc cancels.");
    LogMessage(PirateColossusTest::Beam::mode==PirateColossusTest::Beam::FireMode::Pulse
        ? L"Leviathan beam: single pulse (0.18 s), one hit per click."
        : L"Leviathan beam: sustained (1.8 s).");
    SetWindowTitle();
}

void AddColossusSeabedForCamera(const XMFLOAT3& eye)
{
    using namespace PirateColossusTest;
    if (!RuntimeEnabled() || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || !seabedMesh.vertexBuffer ||
        (!navalForms && g_game.islands.empty())) return;

    // Use the final render camera and the local water surface. On the air side
    // the finite floor could leak through refraction as a distant hard edge.
    if (!inspectSeabed && !(eye.y < PlayerWaterSurfaceY(eye) - 0.15f)) return;

    Object seabed;
    seabed.mesh = seabedMesh;
    seabed.position = navalForms ? Model::navalFloorOrigin : g_game.islands.front().position;
    seabed.excludeFromWaterReflection = true;
    seabed.directionalShadowDisabled = true;
    seabed.distantAtmosphereClass = inspectSeabed ? 0.0f : 0.48f;
    g_dynamicObjects.push_back(std::move(seabed));
}

void AddColossusTestSceneObjects()
{
    if(PirateColossusTest::navalForms) {
        if(g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap) {
            const auto first=g_dynamicObjects.size();
            PirateColossusTest::Model::AppendObjects();
            if(PiratePrologue::Lifting())PiratePrologue::AdjustBreach(first);
            PirateColossusTest::WaterRender::AddObjects(ResolveGameplayRenderEyePosition());
            PirateColossusTest::BeamRender::AddObjects(ResolveGameplayRenderEyePosition());
        }
        return;
    }
    if (!PirateColossusTest::active || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || !PirateColossusTest::seabedMesh.vertexBuffer ||
        g_game.islands.empty()) return;
    PirateColossusTest::Encounter::AppendObjects(ResolveGameplayRenderEyePosition());
    PirateColossusTest::Model::AppendObjects();
    PirateColossusTest::WaterRender::AddObjects(ResolveGameplayRenderEyePosition());
    PirateColossusTest::BeamRender::AddObjects(ResolveGameplayRenderEyePosition());
}
