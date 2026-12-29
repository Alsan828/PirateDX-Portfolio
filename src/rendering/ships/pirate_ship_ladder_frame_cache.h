#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <tuple>
#include <vector>
#include "gameplay/ships/pirate_ship_ladder_pose.h"

inline const bool g_shipLadderFrameCacheEnabled =
    TownEnvironmentFlag(L"PIRATEDX_SHIP_LADDER_FRAME_CACHE", true);

// Mesh-owned binding indices, with frame values refreshed on every pose update.
// Only the interpolation is shared: the vertex offset and Jacobian are not.
struct ShipLadderFrameCache
{
    struct Sample { int side, sample; float fraction; };
    using Key = std::tuple<int, int, uint32_t>;
    std::vector<Sample> samples;
    std::vector<uint32_t> vertexSlots;
    std::vector<ShipLadderFrame> frames;

    static Key ExactKey(const ShipLadderBinding& binding)
    {
        uint32_t bits;
        static_assert(sizeof(bits) == sizeof(binding.fraction), "Ladder fraction must be binary32");
        std::memcpy(&bits, &binding.fraction, sizeof(bits));
        return {binding.side, binding.sample, bits};
    }
    void Build(const std::vector<ShipLadderBinding>& bindings)
    {
        samples.clear(); vertexSlots.clear(); frames.clear();
        if (std::none_of(bindings.begin(), bindings.end(),
            [](const ShipLadderBinding& b) { return b.node < 0; })) return;
        vertexSlots.resize(bindings.size(), UINT32_MAX);
        std::map<Key, uint32_t> slots;
        for (size_t i = 0; i < bindings.size(); ++i)
        {
            const auto& binding = bindings[i];
            if (binding.node >= 0) continue;
            const auto inserted = slots.emplace(ExactKey(binding), static_cast<uint32_t>(samples.size()));
            if (inserted.second) samples.push_back({binding.side, binding.sample, binding.fraction});
            vertexSlots[i] = inserted.first->second;
        }
        frames.resize(samples.size());
    }
    void Refresh(const std::array<const ShipLadderPose*, 2>& poses)
    {
        for (size_t i = 0; i < samples.size(); ++i)
        {
            const auto& sample = samples[i];
            const auto& pose = *poses[sample.side < 0 ? 0 : 1];
            frames[i] = LadderInterpolate(pose.samples[sample.sample],
                pose.samples[sample.sample + 1], sample.fraction);
        }
    }
    const ShipLadderFrame& ForVertex(size_t index) const
    {
        return frames[vertexSlots[index]];
    }
};
