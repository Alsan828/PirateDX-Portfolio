#pragma once
// Include after BOTH original mutable history types. This owns those actual
// producer states from their original process startup, never adopts/clones an
// already resolved default cache. It is NOT a private scene/reset authority.
#include <memory>
#include <stdexcept>

class OriginalWaterHistoryOwnerCpu final
{
    FftOceanHistoryOriginalCpu fft_;
    WeatherCacheHistoryOriginalCpu weather_;
    OriginalWaterHistoryOwnerCpu() = default;
public:
    static const std::shared_ptr<OriginalWaterHistoryOwnerCpu>& OriginalProcessLifetime()
    {
        static const std::shared_ptr<OriginalWaterHistoryOwnerCpu> original(
            new OriginalWaterHistoryOwnerCpu());
        return original;
    }
    OriginalWaterHistoryOwnerCpu(const OriginalWaterHistoryOwnerCpu&) = delete;
    OriginalWaterHistoryOwnerCpu& operator=(const OriginalWaterHistoryOwnerCpu&) = delete;
    FftOceanHistoryOriginalCpu& FftHistory() noexcept {return fft_;}
    WeatherCacheHistoryOriginalCpu& WeatherHistory() noexcept {return weather_;}
};
// ONE original process lifetime. GenerateWorld/LOAD do not reset these histories;
// the original three FFT invalidations still operate on this same owned state.
const std::shared_ptr<OriginalWaterHistoryOwnerCpu>& g_originalWaterHistoryOwnerCpu =
    OriginalWaterHistoryOwnerCpu::OriginalProcessLifetime();
std::shared_ptr<OriginalWaterHistoryOwnerCpu> g_originalWaterHistoryQueryOwnerCpu;
inline const std::shared_ptr<OriginalWaterHistoryOwnerCpu>&
SelectOriginalWaterHistoryProducerOwnerCpu() noexcept
{
    return g_originalWaterHistoryQueryOwnerCpu
        ? g_originalWaterHistoryQueryOwnerCpu : g_originalWaterHistoryOwnerCpu;
}
inline void RequireOriginalWaterHistoryBorrowReleasedCpu()
{
    if(g_originalWaterHistoryQueryOwnerCpu)
        throw std::runtime_error("Original world replacement has an active water history query borrow.");
}
class OriginalWaterHistoryQueryScopeCpu final
{
    std::shared_ptr<OriginalWaterHistoryOwnerCpu> owner_;
public:
    OriginalWaterHistoryQueryScopeCpu() : owner_(g_originalWaterHistoryOwnerCpu)
    {
        RequireOriginalWaterHistoryBorrowReleasedCpu();
        g_originalWaterHistoryQueryOwnerCpu=owner_;
    }
    ~OriginalWaterHistoryQueryScopeCpu()
    {
        // Do not revoke an unrelated owner if an exceptional caller replaced
        // a borrow. Explicit LOAD release first checks exact ownership.
        if(g_originalWaterHistoryQueryOwnerCpu==owner_)
            g_originalWaterHistoryQueryOwnerCpu.reset();
    }
    OriginalWaterHistoryQueryScopeCpu(const OriginalWaterHistoryQueryScopeCpu&) = delete;
    OriginalWaterHistoryQueryScopeCpu& operator=(const OriginalWaterHistoryQueryScopeCpu&) = delete;
    const std::shared_ptr<OriginalWaterHistoryOwnerCpu>& OriginalProducerParent() const noexcept
    {return owner_;}
};
