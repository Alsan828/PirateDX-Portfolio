#include "pirate_platform_dpi.h"

#include <windows.h>

namespace PiratePlatform
{
void InitializeDpiAwareness()
{
    using SetDpiContextFn = BOOL(WINAPI*)(HANDLE);
    const HMODULE user32 = GetModuleHandleW(L"user32.dll");
    const auto setDpiContext =
        user32 ? reinterpret_cast<SetDpiContextFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")) : nullptr;
    if (!setDpiContext || !setDpiContext(reinterpret_cast<HANDLE>(-4)))
    {
        SetProcessDPIAware();
    }
}
} // namespace PiratePlatform
