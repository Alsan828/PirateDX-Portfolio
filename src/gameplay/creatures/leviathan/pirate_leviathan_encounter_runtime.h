#pragma once
#include <utility>

// The NPC borrows immutable mesh/terrain resources and the existing solver.
// All durable actor state has one owner. Outside this scope the globals always
// belong to the player's sea form; NPC contact matrices are published separately.
namespace PirateColossusTest::Encounter
{
struct Runtime
{
    decltype(PirateColossusTest::transformed) sea_transformed{};
    decltype(PirateColossusTest::focusPosition) sea_focusPosition{};
    decltype(PirateColossusTest::viewPosition) sea_viewPosition{};
    decltype(PirateColossusTest::viewReady) sea_viewReady{};
    decltype(Model::world) model_world{};
    decltype(Model::root) model_root{};
    decltype(Model::headPosition) model_headPosition{};
    decltype(Model::cameraTarget) model_cameraTarget{};
    decltype(Model::worldBoundsMin) model_worldBoundsMin{};
    decltype(Model::worldBoundsMax) model_worldBoundsMax{};
    decltype(Model::heading) model_heading{};
    decltype(Model::length) model_length{};
    decltype(Model::headAltitude) model_headAltitude{};
    decltype(Model::highestAltitude) model_highestAltitude{};
    decltype(Model::lowestAltitude) model_lowestAltitude{};
    decltype(Model::lengthIndex) model_lengthIndex{};
    decltype(Model::cameraIndex) model_cameraIndex{};
    decltype(Control::flight) control_flight{};
    decltype(Control::stamina) control_stamina{};
    decltype(Control::flightElapsed) control_flightElapsed{};
    decltype(Control::fallElapsed) control_fallElapsed{};
    decltype(Control::verticalVelocity) control_verticalVelocity{};
    decltype(Control::flightSpread) control_flightSpread{};
    decltype(Control::flightPitch) control_flightPitch{};
    decltype(Control::animationPhase) control_animationPhase{};
    decltype(Control::filteredSurface) control_filteredSurface{};
    decltype(Control::roarTime) control_roarTime{};
    decltype(Control::dismissTime) control_dismissTime{};
    decltype(Control::returnRevealTime) control_returnRevealTime{};
    decltype(Control::motionDrive) control_motionDrive{};
    decltype(Control::motionTurn) control_motionTurn{};
    decltype(Control::lookYaw) control_lookYaw{};
    decltype(Control::lookPitch) control_lookPitch{};
    decltype(Control::launchTime) control_launchTime{};
    decltype(Control::landingTime) control_landingTime{};
    decltype(Control::landingStrength) control_landingStrength{};
    decltype(Control::landingSpeed) control_landingSpeed{};
    decltype(Control::descentBlend) control_descentBlend{};
    decltype(Control::waterRecovery) control_waterRecovery{};
    decltype(Control::flightAction) control_flightAction{};
    decltype(Control::flightActionWeight) control_flightActionWeight{};
    decltype(Control::supportRootY) control_supportRootY{};
    decltype(Control::supportReady) control_supportReady{};
    decltype(Control::groundTravel) control_groundTravel{};
    decltype(Control::onSupport) control_onSupport{};
    decltype(Control::locomotion) control_locomotion{};
    decltype(Control::velocity) control_velocity{};
    decltype(Control::held) control_held{};
    decltype(Control::blocked) control_blocked{};
    decltype(Control::sessionSaved) control_sessionSaved{};
    decltype(Control::cameraReady) control_cameraReady{};
    decltype(Control::orbitYaw) control_orbitYaw{};
    decltype(Control::orbitPitch) control_orbitPitch{};
    decltype(Control::orbitDistance) control_orbitDistance{};
    decltype(Control::orbitZoom) control_orbitZoom{};
    decltype(Control::cameraFocus) control_cameraFocus{};
    decltype(Control::savedCaptainLocal) control_savedCaptainLocal{};
    decltype(Control::savedSteering) control_savedSteering{};
    decltype(Control::savedFirstPerson) control_savedFirstPerson{};
    decltype(Control::savedViewmodel) control_savedViewmodel{};
    decltype(Control::normalNear) control_normalNear{};
    decltype(Control::normalFar) control_normalFar{};
    decltype(Control::normalSpeed) control_normalSpeed{};
    decltype(Control::sessionNear) control_sessionNear{};
    decltype(Control::sessionFar) control_sessionFar{};
    decltype(Control::sessionSpeed) control_sessionSpeed{};
    decltype(Water::breakers) water_breakers{};
    decltype(Water::breakerWakeReset) water_breakerWakeReset{};
    decltype(Water::particles) water_particles{};
    decltype(Water::history) water_history{};
    decltype(Water::contactFrame) water_contactFrame{};
    decltype(Water::previousRoot) water_previousRoot{};
    decltype(Water::previousBoundsMin) water_previousBoundsMin{};
    decltype(Water::previousBoundsMax) water_previousBoundsMax{};
    decltype(Water::previousSampleTime) water_previousSampleTime{};
    decltype(Water::pendingEntrySpeed) water_pendingEntrySpeed{};
    decltype(Water::sinceAir) water_sinceAir{};
    decltype(Water::pendingWaterLanding) water_pendingWaterLanding{};
    decltype(Water::sampleTime) water_sampleTime{};
    decltype(Water::baseline) water_baseline{};
    decltype(Water::previousFlight) water_previousFlight{};
    decltype(Water::cycle) water_cycle{};
    decltype(Water::tookOff) water_tookOff{};
    decltype(Water::landed) water_landed{};
    decltype(Water::seed) water_seed{};
    decltype(Water::takeoffs) water_takeoffs{};
    decltype(Water::landings) water_landings{};
    decltype(Water::packets) water_packets{};
    decltype(LeviathanAudio::state) audio_state{};
    Runtime()=default;
    Runtime(const Runtime&)=delete;
    Runtime& operator=(const Runtime&)=delete;
    void Swap() noexcept
    {
        using std::swap;
        swap(PirateColossusTest::transformed,sea_transformed);
        swap(PirateColossusTest::focusPosition,sea_focusPosition);
        swap(PirateColossusTest::viewPosition,sea_viewPosition);
        swap(PirateColossusTest::viewReady,sea_viewReady);
        swap(Model::world,model_world);
        swap(Model::root,model_root);
        swap(Model::headPosition,model_headPosition);
        swap(Model::cameraTarget,model_cameraTarget);
        swap(Model::worldBoundsMin,model_worldBoundsMin);
        swap(Model::worldBoundsMax,model_worldBoundsMax);
        swap(Model::heading,model_heading);
        swap(Model::length,model_length);
        swap(Model::headAltitude,model_headAltitude);
        swap(Model::highestAltitude,model_highestAltitude);
        swap(Model::lowestAltitude,model_lowestAltitude);
        swap(Model::lengthIndex,model_lengthIndex);
        swap(Model::cameraIndex,model_cameraIndex);
        swap(Control::flight,control_flight);
        swap(Control::stamina,control_stamina);
        swap(Control::flightElapsed,control_flightElapsed);
        swap(Control::fallElapsed,control_fallElapsed);
        swap(Control::verticalVelocity,control_verticalVelocity);
        swap(Control::flightSpread,control_flightSpread);
        swap(Control::flightPitch,control_flightPitch);
        swap(Control::animationPhase,control_animationPhase);
        swap(Control::filteredSurface,control_filteredSurface);
        swap(Control::roarTime,control_roarTime);
        swap(Control::dismissTime,control_dismissTime);
        swap(Control::returnRevealTime,control_returnRevealTime);
        swap(Control::motionDrive,control_motionDrive);
        swap(Control::motionTurn,control_motionTurn);
        swap(Control::lookYaw,control_lookYaw);
        swap(Control::lookPitch,control_lookPitch);
        swap(Control::launchTime,control_launchTime);
        swap(Control::landingTime,control_landingTime);
        swap(Control::landingStrength,control_landingStrength);
        swap(Control::landingSpeed,control_landingSpeed);
        swap(Control::descentBlend,control_descentBlend);
        swap(Control::waterRecovery,control_waterRecovery);
        swap(Control::flightAction,control_flightAction);
        swap(Control::flightActionWeight,control_flightActionWeight);
        swap(Control::supportRootY,control_supportRootY);
        swap(Control::supportReady,control_supportReady);
        swap(Control::groundTravel,control_groundTravel);
        swap(Control::onSupport,control_onSupport);
        swap(Control::locomotion,control_locomotion);
        swap(Control::velocity,control_velocity);
        swap(Control::held,control_held);
        swap(Control::blocked,control_blocked);
        swap(Control::sessionSaved,control_sessionSaved);
        swap(Control::cameraReady,control_cameraReady);
        swap(Control::orbitYaw,control_orbitYaw);
        swap(Control::orbitPitch,control_orbitPitch);
        swap(Control::orbitDistance,control_orbitDistance);
        swap(Control::orbitZoom,control_orbitZoom);
        swap(Control::cameraFocus,control_cameraFocus);
        swap(Control::savedCaptainLocal,control_savedCaptainLocal);
        swap(Control::savedSteering,control_savedSteering);
        swap(Control::savedFirstPerson,control_savedFirstPerson);
        swap(Control::savedViewmodel,control_savedViewmodel);
        swap(Control::normalNear,control_normalNear);
        swap(Control::normalFar,control_normalFar);
        swap(Control::normalSpeed,control_normalSpeed);
        swap(Control::sessionNear,control_sessionNear);
        swap(Control::sessionFar,control_sessionFar);
        swap(Control::sessionSpeed,control_sessionSpeed);
        swap(Water::breakers,water_breakers);
        swap(Water::breakerWakeReset,water_breakerWakeReset);
        swap(Water::particles,water_particles);
        swap(Water::history,water_history);
        swap(Water::contactFrame,water_contactFrame);
        swap(Water::previousRoot,water_previousRoot);
        swap(Water::previousBoundsMin,water_previousBoundsMin);
        swap(Water::previousBoundsMax,water_previousBoundsMax);
        swap(Water::previousSampleTime,water_previousSampleTime);
        swap(Water::pendingEntrySpeed,water_pendingEntrySpeed);
        swap(Water::sinceAir,water_sinceAir);
        swap(Water::pendingWaterLanding,water_pendingWaterLanding);
        swap(Water::sampleTime,water_sampleTime);
        swap(Water::baseline,water_baseline);
        swap(Water::previousFlight,water_previousFlight);
        swap(Water::cycle,water_cycle);
        swap(Water::tookOff,water_tookOff);
        swap(Water::landed,water_landed);
        swap(Water::seed,water_seed);
        swap(Water::takeoffs,water_takeoffs);
        swap(Water::landings,water_landings);
        swap(Water::packets,water_packets);
        swap(LeviathanAudio::state,audio_state);
    }
};
inline Runtime runtime;
class ScopedActor
{
    bool previousRole=false,previousPlayer=false;
    XMFLOAT3 previousAudience{};
public:
    ScopedActor():previousRole(processingNpc),previousPlayer(playerControlled),previousAudience(audiencePosition)
    {
        // No nested NPC scopes: public entry points guard processingNpc.
        playerControlled=PirateControlledCreature::OwnsPlayer();
        audiencePosition=ResolveGameplayRenderEyePosition();
        runtime.Swap();processingNpc=true;
    }
    ~ScopedActor(){runtime.Swap();processingNpc=previousRole;playerControlled=previousPlayer;audiencePosition=previousAudience;}
    ScopedActor(const ScopedActor&)=delete;
    ScopedActor& operator=(const ScopedActor&)=delete;
};
}
