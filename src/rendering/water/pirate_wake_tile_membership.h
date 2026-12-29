#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ShipWakeRender
{
// A small exact set for the common 1-4-tile wake footprint. The caller still
// owns the original unbounded hash set; no tile key is discarded on overflow.
class SmallTileMembership
{
    std::array<std::uint64_t, 4> keys_{};
    std::size_t count_ = 0;
    bool hashed_ = false;

public:
    template<class HashSet>
    void Reset(HashSet& fallback)
    {
        fallback.clear();
        count_ = 0;
        hashed_ = false;
    }

    template<class HashSet>
    bool Insert(std::uint64_t key, HashSet& fallback)
    {
        if (hashed_)
            return fallback.insert(key).second;
        for (std::size_t i = 0; i < count_; ++i)
            if (keys_[i] == key)
                return false;
        if (count_ < keys_.size())
        {
            keys_[count_++] = key;
            return true;
        }
        // Seed every previously accepted key before processing the fifth one.
        // A duplicate after promotion therefore gives the same answer as the
        // original hash-only insertion, including collisions and all 64 bits.
        for (std::uint64_t previous : keys_)
            fallback.insert(previous);
        hashed_ = true;
        return fallback.insert(key).second;
    }
};
}
