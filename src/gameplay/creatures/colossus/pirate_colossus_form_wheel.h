#pragma once
#include "pirate_colossus_form_wheel_state.h"

bool ShouldCaptureMouseForGameplay();

namespace PirateColossusFormWheel
{
inline bool Available()
{
    return (!PiratePrologue::Active() || (PiratePrologue::WreckAge()>=0 &&
            PiratePrologue::Stage()>=7 && PiratePrologue::Stage()<9 && (!PiratePrologue::Immersion() || PiratePrologue::story.activate))) &&
        PirateColossusTest::RuntimeEnabled() && g_game.scene==SceneKind::WorldMap &&
        !PirateColossusTest::Control::Modal() && !PirateSkyRavager::Control::AssaultCommitted() && !g_navalWheel.open &&
        !PirateColossusHealth::DefeatPending() && !PlayerCannonActive() &&
        !g_game.seaEncounter.choiceOpen && !IsShipBattleChoiceOpen() &&
        g_game.playerHealth>0 && !PirateVoyage::runtime.personalDeathPending;
}
inline Form Current()
{
    return PirateSkyRavager::OwnsPlayer()?Form::SkyRavager:
        PirateColossusTest::OwnsPlayer()?Form::Leviathan:Form::Captain;
}
inline const wchar_t* Text(const wchar_t* en,const wchar_t* zh,const wchar_t* ja)
{
    return g_gameLanguage==GameLanguage::SimplifiedChinese?zh:
        g_gameLanguage==GameLanguage::Japanese?ja:en;
}
inline void Pointer(HWND hwnd,LPARAM position)
{
    RECT rect{};GetClientRect(hwnd,&rect);
    hovered=Pick(float(GET_X_LPARAM(position)),float(GET_Y_LPARAM(position)),
        float(rect.right-rect.left),float(rect.bottom-rect.top));
}
}

void CloseColossusFormWheel(bool recapture)
{
    using namespace PirateColossusFormWheel;
    if(!open)return;
    open=false;hovered=-1;
    ResetGameKeys();
    PirateGraphics::flyCamera.look=false;
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    if(recapture && g_renderer.hwnd && GetForegroundWindow()==g_renderer.hwnd &&
        ShouldCaptureMouseForGameplay())CaptureMouse(g_renderer.hwnd,true);
}

bool SwitchColossusForm(PirateColossusFormWheel::Form form)
{
    using namespace PirateColossusFormWheel;
    namespace Sea=PirateColossusTest;
    namespace Sky=PirateSkyRavager;
    if(!Available())return false;
    if(PiratePrologue::Active() && PiratePrologue::Stage()==7 && form==Form::SkyRavager) {
        LogMessage(Text(L"Bell needs his Leviathan form here.",L"这里需要贝尔化身海渊巨像。",L"ここではベルが海の巨像に変身する必要がある。"));
        return false;
    }
    if(PiratePrologue::ShipDisabled() && form==Form::Captain)return false;
    const Form previous=Current();
    if(previous==form)return true;
    if((form==Form::Leviathan && !PirateColossusHealth::CanUseSea()) ||
        (form==Form::SkyRavager && !PirateColossusHealth::CanUseSky())) {
        LogMessage(Text(L"This form is defeated. Restart the test to restore its health.",
            L"该巨像血量已耗尽，重新开始测试后恢复。",L"この巨像は戦闘不能です。テストを再開してください。"));
        return false;
    }
    // Active dismissal owns only sea -> captain. Other form switches keep
    // the existing prevalidated, immediate transaction below.
    if(previous==Form::Leviathan && form==Form::Captain)return Sea::Control::RequestDismiss();
    const XMFLOAT3 origin=previous==Form::SkyRavager?Sky::Model::root:
        previous==Form::Leviathan?Sea::Model::root:g_game.captainPosition;
    const float heading=previous==Form::SkyRavager?Sky::Control::heading:
        previous==Form::Leviathan?Sea::Model::heading:
        g_game.mode==PlayerMode::ShipSteering?g_game.shipYaw:g_game.captainYaw;

    // Resolve the target before releasing the current form. Invalid terrain or
    // an unreachable flight altitude must leave the current controller intact.
    if(PiratePrologue::Active() && PiratePrologue::Stage()==8 && previous==Form::SkyRavager && form!=previous)return false;
    Sea::Model::PoseFrame seaPose;
    XMFLOAT3 skyStart{};
    float surface=0;
    if(form==Form::SkyRavager) {
        if(!Sky::Model::ready || !std::isfinite(heading) || !Sky::Control::EntryPosition(
            PiratePrologue::Active() && PiratePrologue::Stage()==8 && previous==Form::Leviathan ?
                PiratePrologue::DepartureOrigin():origin,skyStart)) {
            LogMessage(Text(L"No clear takeoff position here. Move closer to the test sea.",
                L"此处没有可用的起飞空间，请靠近测试海域后再选择。",L"ここでは離陸できません。テスト海域へ戻ってください。"));
            return false;
        }
    } else if(form==Form::Leviathan && previous==Form::SkyRavager) {
        const float length=Sea::Model::Lengths[Sea::Model::lengthIndex];
        if(!Sea::Model::ready || !Sea::Control::SurfaceHeight(origin,heading,length,surface) ||
            !Sea::Control::FloatingPose(origin,heading,length,0,surface,seaPose) ||
            !Sea::Navigation::ValidSupportPose(seaPose)) {
            LogMessage(Text(L"No valid sea-form support here. Choose another position.",
                L"此处无法承托海渊巨像，请换个位置后再选择。",L"この場所では海の形態を支えられません。場所を変えてください。"));
            return false;
        }
    }

    if(form==Form::Leviathan && previous==Form::Captain) {
        Sea::Control::Enter();
        if(!Sea::OwnsPlayer())return false;
    } else {
        if(previous==Form::SkyRavager)LeaveSkyRavagerForm();
        if(previous==Form::Leviathan)Sea::Control::ReturnToShip(form!=Form::Captain);
        if(form==Form::SkyRavager) {
            Sea::inspectSeabed=false;
            Sky::Control::EnterAt(skyStart,heading);
            Sea::BeamCollision::CreateTarget(Sky::Model::root,heading,Sky::Model::cameraTarget);
        } else if(form==Form::Leviathan) {
            // All guards were checked above, with no simulation between checks.
            if(!Sea::Control::EnterPose(seaPose,surface)) {
                Sky::Control::EnterAt(origin,heading);
                return false;
            }
        } else {
            Sea::BeamCollision::ClearTargets();
        }
    }
    if(Sea::navalForms && PirateControlledCreature::OwnsPlayer()) {
        // Release manual helm ownership while leaving the saved return mode
        // with the form transaction. Crew helm orders may keep moving the ship.
        g_game.mode=PlayerMode::DeckWalk;
        g_navalCaptainLocation={};g_navalGrappleShip=-1;g_navalBoarding={};
        UpdateNavalCaptainLocation();
    }
    ResetGameKeys();
    PirateGraphics::returnGameplayInputRequested=form==Form::Captain;
    g_renderer.cloudHistoryValid=false;
    if(form==Form::SkyRavager)Sky::Control::UpdateCamera(0);
    else if(form==Form::Leviathan)Sea::Control::UpdateCamera(0);
    SetWindowTitle();
    return true;
}

bool HandleColossusFormWheelInput(HWND hwnd,UINT message,WPARAM key,LPARAM flags)
{
    using namespace PirateColossusFormWheel;
    const bool focusLost=message==WM_KILLFOCUS || message==WM_CANCELMODE ||
        (message==WM_ACTIVATEAPP && !key);
    if(focusLost || !PirateColossusTest::RuntimeEnabled() || g_game.flow!=GameFlow::Playing) {
        CloseColossusFormWheel(false);return false;
    }
    const bool repeat=(static_cast<uintptr_t>(flags)&(uintptr_t{1}<<30u))!=0;
    if(!open) {
        if(message!=WM_KEYDOWN || key!='G' || !Available() || GetForegroundWindow()!=hwnd)return false;
        if(repeat)return true;
        open=true;hovered=-1;
        PirateColossusTest::Control::SuspendInput();
        PirateSkyRavager::Control::SuspendInput();
        PirateColossusTest::Control::InterruptCaptainActions();
        ResetGameKeys();CaptureMouse(hwnd,false);
        RECT rect{};GetClientRect(hwnd,&rect);
        POINT centre{(rect.right-rect.left)/2,(rect.bottom-rect.top)/2};
        ClientToScreen(hwnd,&centre);SetCursorPos(centre.x,centre.y);
        return true;
    }
    if(message==WM_MOUSEMOVE) {Pointer(hwnd,flags);return true;}
    if(message==WM_RBUTTONDOWN || (message==WM_KEYDOWN && (key==VK_ESCAPE || key=='G'))) {
        if(message==WM_RBUTTONDOWN || !repeat)CloseColossusFormWheel();
        return true;
    }
    if(message==WM_LBUTTONDOWN || (message==WM_KEYDOWN && key==VK_RETURN && !repeat)) {
        if(message==WM_LBUTTONDOWN)Pointer(hwnd,flags);
        const int choice=hovered;
        if(choice>=0 && choice<FormCount) {
            CloseColossusFormWheel(false);
            SwitchColossusForm(Form(choice));
            if(GetForegroundWindow()==hwnd && ShouldCaptureMouseForGameplay())CaptureMouse(hwnd,true);
        }
        return true;
    }
    // Preserve OS shortcuts such as Alt+F4. Only bare F10 is a game key.
    if((message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
        (key!=VK_F10 || (static_cast<uintptr_t>(flags)&(uintptr_t{1}<<29u))!=0))return false;
    // UI-owned input cannot leak into attacks, flight, the ship or observer.
    return message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYDOWN ||
        message==WM_SYSKEYUP || message==WM_CHAR || message==WM_MOUSEWHEEL ||
        message==WM_LBUTTONUP || message==WM_RBUTTONUP ||
        message==WM_MBUTTONDOWN || message==WM_MBUTTONUP ||
        message==WM_XBUTTONDOWN || message==WM_XBUTTONUP;
}
