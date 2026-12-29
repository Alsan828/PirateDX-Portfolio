#pragma once

// UI records requests; the accepted world step consumes them after F1 closes.
// The world, wave history and projectiles remain owned by the original three
// captain/sea/sky branches. Each calls this once, never from rendering.
namespace PirateColossusUnits
{
enum class Request { None, Spawn, Remove };
inline Request seaRequest=Request::None,skyRequest=Request::None;
inline int formRequest=-1;
inline const char* result="G: select your form. F1 / Developer: place independent units.";
inline bool Pending(){return seaRequest!=Request::None || skyRequest!=Request::None || formRequest>=0;}
}

void ResetColossusTestUnits()
{
    using namespace PirateColossusUnits;
    seaRequest=skyRequest=Request::None;formRequest=-1;
    result="G: select your form. F1 / Developer: place independent units.";
    PirateColossusTest::Encounter::Remove();
    PirateSkyRavager::Encounter::Despawn();
}

void ProcessColossusFormRequest(float dt)
{
    namespace Sea=PirateColossusTest;
    namespace Sky=PirateSkyRavager;
    using namespace PirateColossusUnits;
    if(!Sea::RuntimeEnabled() || g_game.scene!=SceneKind::WorldMap || Sea::Control::UiModal() ||
        !std::isfinite(dt) || dt<=0 || !g_renderer.hwnd ||
        (!PiratePerformanceSuite::OwnsGameplayInput() && GetForegroundWindow()!=g_renderer.hwnd))return;
    // A queued form waits for its existing committed action to finish.
    if(formRequest>=0 && !Sea::Control::Modal() && !Sky::Control::AssaultCommitted()) {
        const auto form=static_cast<PirateColossusFormWheel::Form>(formRequest);
        formRequest=-1;
        result=SwitchColossusForm(form)?"Player form selected.":"Form change rejected; check the gameplay message.";
    }
}

void AdvanceColossusTestUnits(float dt)
{
    namespace Sea=PirateColossusTest;
    namespace Sky=PirateSkyRavager;
    using namespace PirateColossusUnits;
    if(!Sea::active || g_game.scene!=SceneKind::WorldMap || Sea::Control::UiModal() ||
        !std::isfinite(dt) || dt<=0 || !g_renderer.hwnd ||
        (!PiratePerformanceSuite::OwnsGameplayInput() && GetForegroundWindow()!=g_renderer.hwnd))return;
    const auto apply=[](Request& request,bool sea) {
        const auto action=request;request=Request::None;
        if(action==Request::Remove) {
            if(sea)Sea::Encounter::Remove();else Sky::Encounter::Despawn();
            result=sea?"Leviathan removed.":"Sky Ravager removed.";
        } else if(action==Request::Spawn) {
            const bool placed=sea?Sea::Encounter::Spawn():Sky::Encounter::Spawn();
            result=placed?(sea?"Leviathan placed.":"Sky Ravager placed."):
                "No safe placement nearby. Move into open water and try again.";
        }
    };
    apply(seaRequest,true);apply(skyRequest,false);
    Sea::Encounter::Advance(dt);
    Sky::Encounter::Advance(dt);
}
