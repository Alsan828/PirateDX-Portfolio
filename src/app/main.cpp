#include "pirate_app.h"

#include "pirate_startup_inline_video.h"
#include "platform/windows/pirate_platform_dpi.h"
#include <filesystem>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    PiratePlatform::InitializeDpiAwareness();
    const int suiteMode = PreparePerformanceSuiteCommandLine();
    if (suiteMode < 0) return 2;
    if (suiteMode == 2) return 0; // Explicit preset authoring: no window, game or GPU.
    const int helperResult = suiteMode ? -1 : RunAutomaticPerformanceFocusHelper(instance);
    if (helperResult >= 0)
    {
        return helperResult;
    }

    wchar_t executable[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    wchar_t skipIntro[2]{};
    const bool skipStartupVideo =
        (GetEnvironmentVariableW(L"PIRATEDX_SKIP_STARTUP_VIDEO", skipIntro, 2) == 1 && skipIntro[0] == L'1') ||
        (GetEnvironmentVariableW(L"PIRATEDX_GULLHOOK_REEL", skipIntro, 2) == 1 && skipIntro[0] == L'1');
    if (!suiteMode && !skipStartupVideo && length && length < MAX_PATH)
    {
        const auto video = std::filesystem::path(executable).parent_path() / L"assets/video/startup_intro.mp4";
        PirateStartupInlineVideo::Start(instance, video.c_str());
    }
    struct StartupVideoLifetime
    {
        ~StartupVideoLifetime()
        {
            PirateStartupInlineVideo::FinalizeStartup();
        }
    } videoLifetime;

    if (PirateStartupInlineVideo::FatalTeardownRequested())
    {
        return -1;
    }
    return RunApplication(instance, showCommand);
}
