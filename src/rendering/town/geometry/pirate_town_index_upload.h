#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace pirate::town
{
// PTOWN and CPU meshes remain uint32. Only the immutable upload payload narrows.
// Inspect every actual index: vertex count alone neither proves nor rules out
// lossless R16 storage (unused vertices are allowed by the source format).
inline bool TryPackTownIndices16(const std::vector<uint32_t>& source, std::vector<uint16_t>& packed)
{
    packed.clear();
    if (source.empty()) return false;
    for (uint32_t index : source)
        if (index > std::numeric_limits<uint16_t>::max()) return false;
    packed.resize(source.size());
    for (std::size_t i = 0; i < source.size(); ++i) packed[i] = static_cast<uint16_t>(source[i]);
    return true;
}
}
