#pragma once
#include <cstddef>
#include <type_traits>
#include <vector>

// Single-threaded raw-capacity reuse. Idle storage never owns a live T.
// Borrowers remain ordinary independent vectors; nested borrowers are safe.
namespace PirateRender {
template<class T,std::size_t MaxElements>
class BoundedEmptyVectorStorage {
    static_assert(std::is_nothrow_destructible_v<T>);
    static_assert(MaxElements>0);
    std::vector<T> idle_;
public:
    BoundedEmptyVectorStorage()=default;
    BoundedEmptyVectorStorage(const BoundedEmptyVectorStorage&)=delete;
    BoundedEmptyVectorStorage& operator=(const BoundedEmptyVectorStorage&)=delete;
    std::size_t borrows=0,nonemptyCapacityBorrows=0,returns=0,oversizedReturns=0,peakRetainedCapacity=0;
    bool Take(std::vector<T>& target) noexcept {
        if(!target.empty()||target.capacity()!=0||!idle_.empty())return false;
        ++borrows;if(idle_.capacity())++nonemptyCapacityBorrows;
        // Only a fresh vector may borrow: a preallocated target could otherwise
        // leave an oversized allocation in idle storage after this swap.
        target.swap(idle_);return true;
    }
    void Return(std::vector<T>& source) noexcept {
        source.clear(); // Same release point as the caller's vector destructor.
        ++returns;
        if(source.capacity()>MaxElements){++oversizedReturns;return;}
        if(source.capacity()>idle_.capacity())idle_.swap(source);
        if(idle_.capacity()>peakRetainedCapacity)peakRetainedCapacity=idle_.capacity();
    }
    std::size_t RetainedCapacity()const noexcept{return idle_.capacity();}
    std::size_t RetainedSize()const noexcept{return idle_.size();}
};
}
