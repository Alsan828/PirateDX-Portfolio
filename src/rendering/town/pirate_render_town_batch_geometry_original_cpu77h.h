#pragma once
// Shared actual append stage of the two existing once batch producers.
// Their selection/profile/material/first-seen policies remain separate.
// This is NOT one common completed Object/model family or native Select proof.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace PirateRender
{
template<class AppendStreams>
inline void AppendOriginalTownBatchGeometryCpu77h(AppendStreams appendStreams,
    std::vector<std::uint32_t>& targetIndices,const std::vector<std::uint32_t>& sourceIndices,
    std::array<float,3>& targetMin,std::array<float,3>& targetMax,
    const std::array<float,3>& sourceMin,const std::array<float,3>& sourceMax,
    std::uint32_t vertexOffset)
{
    // Synchronous caller-owned original inserts, no borrowed view escapes.
    // Default: copy original48B. Native: move original44B then basis28B.
    // Do not reserve or add validation: original allocation/failure order stays.
    appendStreams();
    for (std::uint32_t index : sourceIndices) targetIndices.push_back(index + vertexOffset);
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        targetMin[axis] = std::min(targetMin[axis], sourceMin[axis]);
        targetMax[axis] = std::max(targetMax[axis], sourceMax[axis]);
    }
}
} // namespace PirateRender
