#pragma once

namespace PiratePlatform
{
// Call before creating any HWND. The manifest remains the primary DPI policy.
void InitializeDpiAwareness();
} // namespace PiratePlatform
