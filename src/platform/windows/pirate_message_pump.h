#pragma once

namespace PirateMessagePump
{
enum class Result
{
    Continue,
    Quit
};

// Dispatch the calling UI thread's pending messages without waiting. Quit
// stops the drain immediately; the caller owns frame work and shutdown.
Result DispatchPendingMessages();
} // namespace PirateMessagePump
