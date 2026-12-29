#include "pirate_message_pump.h"

#include <windows.h>

namespace PirateMessagePump
{
Result DispatchPendingMessages()
{
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
    {
        // Leave later messages queued so they cannot overwrite the quit signal
        // and resume frame work against a window being destroyed.
        if (message.message == WM_QUIT)
        {
            return Result::Quit;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return Result::Continue;
}
} // namespace PirateMessagePump
