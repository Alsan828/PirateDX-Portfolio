#pragma once

#include <array>

namespace PirateRender
{
// One gameplay-frame snapshot for GW03 notice visibility and local motion.
// This contains no renderer or source-model ownership.
struct GoldenwakeNoticeFrameState
{
    bool captured = false;
    std::array<bool, 8> available{};
    float gameTimeSeconds = 0.0f;
    int takingSlot = -1;
    float takingStartedSeconds = 0.0f;
    bool noticeVisualLabView = false;
    int selectedSlot = 0;
};
} // namespace PirateRender
