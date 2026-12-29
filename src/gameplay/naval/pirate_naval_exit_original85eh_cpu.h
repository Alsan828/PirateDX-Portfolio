#pragma once
// Game TU only: COMPLETE original PauseClick, NOT SaveClick or a new UI policy.
// Only the original three Naval callback callpoints vary by backend.
#include "diagnostics/scenes/pirate_naval_test_exit_original85ec_cpu.h"
#include "gameplay/ui/pirate_menu_input_host_cpu.h"
void ToggleDebugFpsOverlay(); // Actual Game-TU original; declaration precedes nondependent template use.
namespace PirateMenuInputOriginalCpu {inline void Close(HWND);}
namespace PirateNavalPauseOriginal85ehCpu
{
using PirateMenuInputOriginalCpu::Close;
using PirateMenuInputOriginalCpu::InputHudXFromY;
template<class Backend>
bool PauseClick(Backend& backend, HWND hwnd, const HudPoint& point,bool* applicationClosePosted=nullptr)
{
    if(applicationClosePosted)*applicationClosePosted=false;
    if (!g_game.pauseMenuOpen)
    {
        return false;
    }

    for (int page = 0; page < 3; ++page)
    {
        if (HitRect(point, kPauseMenuContentLeft + page * 0.140f, kPauseMenuTop + 0.122f, 0.132f, 0.046f))
        {
            g_game.pauseMenuTab = page;
            return true;
        }
    }

    if (g_game.pauseMenuTab == 0)
    {
        if (HitRect(point, kPauseMenuContentLeft, kPauseMenuTop + 0.208f, kPauseMenuContentWidth, 0.058f))
        {
            if (g_navalTestFinished) return true;
            Close(hwnd);
            return true;
        }
        if (g_navalTestActive && HitRect(point, kPauseMenuContentLeft, kPauseMenuTop + 0.286f, kPauseMenuContentWidth, 0.052f))
        {
            g_navalTestConfig = g_navalTestRunConfig;
            backend.BeginNavalRestart();
            return true;
        }
        if (g_navalTestActive && HitRect(point, kPauseMenuContentLeft, kPauseMenuTop + 0.354f, kPauseMenuContentWidth, 0.052f))
        {
            backend.LeaveNavalTest(true);
            return true;
        }
        if (HitRect(point, kPauseMenuContentLeft, kPauseMenuTop + PirateUi::PausePackRow(g_navalTestActive), kPauseMenuContentWidth, 0.052f))
        {
            if (g_navalTestFinished) return true;
            g_game.pauseMenuOpen = false;
            g_game.inventoryOpen = true;
            g_game.inventorySelectionReady = false;
            CaptureMouse(hwnd, false);
            return true;
        }
        if (HitRect(point, kPauseMenuContentLeft, kPauseMenuTop + PirateUi::PauseExitRow(g_navalTestActive), kPauseMenuContentWidth, 0.052f))
        {
            if (g_directGameplaySession) {
                const bool posted=PostMessageW(hwnd,WM_CLOSE,0,0)!=FALSE;
                if(applicationClosePosted)*applicationClosePosted=posted;
                return true;
            }
            if (g_navalTestActive) { backend.LeaveNavalTest(false); return true; }
            g_game.pauseMenuOpen = false;
            g_game.inventoryOpen = false;
            g_game.shopOpen = false;
            g_game.saveMenuOpen = false;

            g_game.flow = GameFlow::MainMenu;
            CaptureMouse(hwnd, false);
            LogMessage(L"Returned to main menu.");
            return true;
        }
        return true;
    }

    if (g_game.pauseMenuTab == 2)
    {
        if (!TownGraphicsSettings::CanEdit()) return true;
        for (int choice = 0; choice < 3; ++choice)
        {
            if (HitRect(point, kPauseMenuContentLeft + choice * 0.140f, kPauseMenuTop + 0.220f, 0.132f, 0.046f))
            {
                if (g_townGameplayTestActive && !g_townFormalPerformanceValidation && TownShadowEnvironmentQuality() >= 0) return true;
                g_game.townQuality = choice;
                g_townGameplayTestShadowQuality = -1;
                TownGraphicsSettings::Save();
                return true;
            }
            if (HitRect(point, kPauseMenuContentLeft + choice * 0.140f, kPauseMenuTop + 0.428f, 0.132f, 0.046f))
            {
                if (TownGraphicsSettings::ReflectionTestOverride()) return true;
                g_game.townReflectionPrecision = choice;
                TownGraphicsSettings::Save();
                return true;
            }
        }
        constexpr int cloudChoices[] = {-1, 0, 2, 3};
        for (int choice = 0; choice < 4; ++choice)
            if (HitRect(point, kPauseMenuContentLeft + choice * 0.106f, kPauseMenuTop + 0.324f, 0.098f, 0.046f))
            {
                if (CloudVolume::TestOverrideActive()) return true;
                g_game.townCloudPrecision = cloudChoices[choice];
                TownGraphicsSettings::Save();
                return true;
            }
        for (int choice = -1; choice <= 2; ++choice)
            if (HitRect(point, kPauseMenuContentLeft + (choice + 1) * 0.106f, kPauseMenuTop + 0.532f, 0.098f, 0.046f))
            {
                g_game.townWaterQuality = choice;
                TownGraphicsSettings::Save();
                return true;
            }
        return true;
    }

    const auto adjust = [&](float& value, float amount, float minValue = 0.0f, float maxValue = 1.0f)
    {
        value = std::clamp(value + amount, minValue, maxValue);
    };
    const float left = kPauseMenuContentLeft + InputHudXFromY(0.050f);
    const float width = kPauseMenuContentWidth - InputHudXFromY(0.100f);
    const float minusLeft = left - InputHudXFromY(0.046f);
    const float plusLeft = left + width + InputHudXFromY(0.012f);
    const float buttonWidth = InputHudXFromY(0.034f);
    const auto sliderClick = [&](float top, float& value, float minValue = 0.0f, float maxValue = 1.0f) -> bool
    {
        if (HitRect(point, minusLeft, top + 0.024f, buttonWidth, 0.030f))
        {
            adjust(value, -0.10f, minValue, maxValue);
            return true;
        }
        if (HitRect(point, plusLeft, top + 0.024f, buttonWidth, 0.030f))
        {
            adjust(value, 0.10f, minValue, maxValue);
            return true;
        }
        if (HitRect(point, left, top + 0.024f, width, 0.032f))
        {
            const float ratio = Clamp01((point.x - left) / std::max(width, 0.001f));
            value = minValue + (maxValue - minValue) * ratio;
            return true;
        }
        return false;
    };

    if (sliderClick(kPauseMenuTop + 0.202f, g_game.masterVolume) ||
        sliderClick(kPauseMenuTop + 0.279f, g_game.musicVolume) ||
        sliderClick(kPauseMenuTop + 0.356f, g_game.ambientVolume) ||
        sliderClick(kPauseMenuTop + 0.433f, g_game.mouseSensitivity, 0.45f, 2.0f))
    {
        return true;
}
    if (HitRect(point, kPauseMenuContentLeft, kPauseMenuTop + 0.638f, 0.188f, 0.044f))
    {
        ToggleDebugFpsOverlay();
        return true;
    }
    if (HitRect(point, kPauseMenuContentLeft + 0.210f, kPauseMenuTop + 0.638f, 0.188f, 0.044f))
    {
        g_game.firstPerson = !g_game.firstPerson;
        return true;
    }
    return true;
}
}
