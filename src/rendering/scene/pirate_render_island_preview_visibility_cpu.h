#pragma once

#include <cstddef>

namespace PirateRender
{
// RebuildDynamicScene calls this only after the island's streamed gate.
// Formal islands retain previews even while their interactions are loaded.
inline bool WorldIslandPreviewLoopEnabledCpu(int islandIndex,
    int loadedInteractionIslandIndex, bool formalIsland) noexcept
{
    return loadedInteractionIslandIndex != islandIndex || formalIsland;
}

template<class IsCollected>
bool WorldIslandPreviewObjectEnabledCpu(int resourceIndex,
    std::size_t resourceCapacity, IsCollected&& isCollected)
{
    return resourceIndex < 0 ||
        static_cast<std::size_t>(resourceIndex) >= resourceCapacity ||
        !isCollected(static_cast<std::size_t>(resourceIndex));
}
}
