#pragma once
// SAME once-produced original main Select vector. This is not a full source
// scene, a native upload, or an original-objects/CSM/catalog readiness token.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <type_traits>
#include <vector>

namespace PirateRender
{
struct OriginalTownSelectedBudgetCpu77c
{
    static constexpr std::uint64_t maximumBytes=128ull*1024*1024;
    std::atomic<std::uint64_t> usedBytes{0};
    bool Acquire(std::uint64_t bytes) noexcept
    {
        auto used=usedBytes.load(std::memory_order_relaxed);
        while(bytes<=maximumBytes-used)
            if(usedBytes.compare_exchange_weak(used,used+bytes,std::memory_order_relaxed))return true;
        return false;
    }
    void Release(std::uint64_t bytes) noexcept {usedBytes.fetch_sub(bytes,std::memory_order_relaxed);}
};
inline std::shared_ptr<OriginalTownSelectedBudgetCpu77c> OriginalTownSelectedBudget77c() noexcept
{
    static const auto budget=[]() noexcept -> std::shared_ptr<OriginalTownSelectedBudgetCpu77c> {
        try{return std::make_shared<OriginalTownSelectedBudgetCpu77c>();}
        catch(const std::bad_alloc&){return {};}
    }();
    return budget; // Accounting only; no scene cache/history registry.
}
template<class Object>
struct OriginalTownSelectedFamilyCpu77c
{
    OriginalTownSelectedFamilyCpu77c()=default;
    OriginalTownSelectedFamilyCpu77c(const OriginalTownSelectedFamilyCpu77c&)=delete;
    OriginalTownSelectedFamilyCpu77c& operator=(const OriginalTownSelectedFamilyCpu77c&)=delete;
    std::vector<Object> objects; // The original selected vector MOVED, not cloned.
    std::vector<int> choices; // Exact original group choices; no new selector.
    std::uint64_t geometryGeneration=0,assetLifecycleEpoch=0;
    int islandIndex=-1;
    std::size_t originalObjectCount=0; // Domain size, NOT full source ownership.
    std::shared_ptr<OriginalTownSelectedBudgetCpu77c> budget;
    std::uint64_t retainedBytes=0;
    ~OriginalTownSelectedFamilyCpu77c(){if(budget)budget->Release(retainedBytes);}
};
template<class Object>
inline std::shared_ptr<OriginalTownSelectedFamilyCpu77c<Object>>
RetainOriginalTownSelectedFamilyCpu77c(std::vector<Object>& selected,
    const std::vector<int>& choices,std::uint64_t generation,
    std::uint64_t lifecycle,int islandIndex,std::size_t originalCount) noexcept
{
    using Family=OriginalTownSelectedFamilyCpu77c<Object>;
    static_assert(std::is_nothrow_move_assignable_v<std::vector<Object>>);
    const auto budget=OriginalTownSelectedBudget77c();if(!budget)return {};
    const std::uint64_t choiceBytes=std::uint64_t(choices.size())*sizeof(int);
    const std::uint64_t bytes=sizeof(Family)+std::uint64_t(selected.capacity())*sizeof(Object)+choiceBytes;
    if(!budget->Acquire(bytes))return {};
    std::shared_ptr<Family> family;
    try
    {
        family=std::make_shared<Family>();family->budget=budget;family->retainedBytes=bytes;
        family->choices=choices;
        const auto actualChoiceBytes=std::uint64_t(family->choices.capacity())*sizeof(int);
        if(actualChoiceBytes>choiceBytes)
        {
            const auto extra=actualChoiceBytes-choiceBytes;
            if(!budget->Acquire(extra))return {};
            family->retainedBytes+=extra;
        }
        family->geometryGeneration=generation;family->assetLifecycleEpoch=lifecycle;
        family->islandIndex=islandIndex;family->originalObjectCount=originalCount;
        // All optional allocations/budget failures precede this noexcept move.
        family->objects=std::move(selected);
        return family;
    }
    catch(const std::bad_alloc&){if(!family)budget->Release(bytes);return {};}
}
// The original cache keeps its sole mutable builder to reclaim storage ONLY
// when no const borrower exists. Only const owners escape the actual Select.
// Object scalar fields remain original; the original
// mutable RenderMesh lease-cache behavior is not recast as immutable raw bytes.
// Actual GPU/CPU source payloads keep their existing independent budgets.
}
