#pragma once
#include <algorithm>
#include <array>
#include <vector>

// Exact rectangular unions only: never bridge a gap, round coordinates, fill
// an opening, mix stair semantics, or change a slab's top/underside height.
// Solid requires minimum/maximum xyz and walkStep (the GWALK runtime format).
template<class Solid>
size_t MergeTownStaticSolids(std::vector<Solid>& solids)
{
    const size_t original = solids.size();
    const auto key = [](const Solid& s, bool alongX)
    {
        return std::array<float, 5>{s.walkStep ? 1.0f : 0.0f,
            s.minimum.y, s.maximum.y,
            alongX ? s.minimum.z : s.minimum.x,
            alongX ? s.maximum.z : s.maximum.x};
    };
    size_t previous;
    do
    {
        previous = solids.size();
        for (bool alongX : {true, false})
        {
            std::stable_sort(solids.begin(), solids.end(), [&](const Solid& a, const Solid& b)
            {
                const auto ka = key(a, alongX), kb = key(b, alongX);
                if (ka != kb) return ka < kb;
                return (alongX ? a.minimum.x : a.minimum.z) < (alongX ? b.minimum.x : b.minimum.z);
            });
            size_t count = 0;
            for (size_t i = 0; i < solids.size(); ++i)
            {
                if (count && key(solids[count-1], alongX) == key(solids[i], alongX))
                {
                    auto& last = solids[count-1];
                    float& end = alongX ? last.maximum.x : last.maximum.z;
                    const float begin = alongX ? solids[i].minimum.x : solids[i].minimum.z;
                    if (begin <= end)
                    {
                        end = std::max(end, alongX ? solids[i].maximum.x : solids[i].maximum.z);
                        continue;
                    }
                }
                solids[count++] = solids[i];
            }
            solids.resize(count);
        }
    } while (solids.size() < previous);
    // Keep nearby blocks together for the existing contiguous-range index.
    std::stable_sort(solids.begin(), solids.end(), [](const Solid& a, const Solid& b)
    {
        return std::array<float, 3>{a.minimum.x, a.minimum.z, a.minimum.y} <
            std::array<float, 3>{b.minimum.x, b.minimum.z, b.minimum.y};
    });
    return original - solids.size();
}
