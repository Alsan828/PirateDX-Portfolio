#pragma once
#include "rendering/ui/pirate_ui_style.h"
#include "app/pirate_development_menu_policy.h"
// Shared ordinary MainMenu hit order; the retired review/arena entries are absent.
namespace PirateMainMenuInputOriginalCpu
{
enum class Intent { None, NewVoyage,
    NavalSetup, TownTest, ColossusTest, ColossusEncounter, English, Chinese, Japanese, Quit };
struct Selection { Intent intent=Intent::None; };
inline Selection SelectClick(const HudPoint& point,float menuUiOffset)
{
    const auto hit=[&](PirateUi::MainAction action){ const auto r=PirateUi::MainMenuRect(action,menuUiOffset,kMainMenuLowerControlsLift);return r.Contains(point.x,point.y); };
    if(hit(PirateUi::MainAction::NewVoyage))return {Intent::NewVoyage};
    if(hit(PirateUi::MainAction::Transform))return {Intent::ColossusTest};
    if(hit(PirateUi::MainAction::Encounter))return {Intent::ColossusEncounter};
    if(hit(PirateUi::MainAction::Naval))return {Intent::NavalSetup};
    if(kShowTownTestMenuEntry && hit(PirateUi::MainAction::Town))return {Intent::TownTest};
    if(hit(PirateUi::MainAction::English))return {Intent::English};
    if(hit(PirateUi::MainAction::Chinese))return {Intent::Chinese};
    if(hit(PirateUi::MainAction::Japanese))return {Intent::Japanese};
    if(hit(PirateUi::MainAction::Quit))return {Intent::Quit};
    return {};
}
inline bool ApplyPresentation(Intent intent)
{
    switch(intent) {
    case Intent::English:SetGameLanguage(GameLanguage::English);return true;
    case Intent::Chinese:SetGameLanguage(GameLanguage::SimplifiedChinese);return true;
    case Intent::Japanese:SetGameLanguage(GameLanguage::Japanese);return true;
    default:return false;
    }
}
}
