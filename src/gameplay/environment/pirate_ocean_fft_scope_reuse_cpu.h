#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>

// Four immutable, genuinely computed payloads per explicit caller scope.
// This helper never performs the producer's hit decision or publishes history.
template<class Generation>
class FftPayloadScopeCpu
{
public:
    struct Key {
        const void* history=nullptr;
        const void* spectrum=nullptr;
        const void* weather=nullptr;
        std::array<float,6> values{};
        bool Valid() const noexcept {
            if(!history||!spectrum||!weather)return false;
            for(float value:values)if(!std::isfinite(value))return false;
            return true;
        }
        bool Same(const Key& other) const noexcept {
            return history==other.history&&spectrum==other.spectrum&&weather==other.weather&&
                std::memcmp(values.data(),other.values.data(),sizeof(values))==0;
        }
    };
private:
    struct Entry {Key key;std::shared_ptr<const Generation> generation;};
    std::array<Entry,4> entries_{};
    std::size_t size_=0;
    inline static thread_local FftPayloadScopeCpu* active_=nullptr;
    FftPayloadScopeCpu* previous_=nullptr;
public:
    explicit FftPayloadScopeCpu(bool enabled) noexcept : previous_(active_) {
        active_=enabled?this:nullptr;
    }
    ~FftPayloadScopeCpu(){entries_={};active_=previous_;}
    FftPayloadScopeCpu(const FftPayloadScopeCpu&)=delete;
    FftPayloadScopeCpu& operator=(const FftPayloadScopeCpu&)=delete;
    static FftPayloadScopeCpu* Current() noexcept {return active_;}
    const Generation* Find(const Key& key) const noexcept {
        if(!key.Valid())return nullptr;
        for(std::size_t i=0;i<size_;++i)if(entries_[i].key.Same(key))return entries_[i].generation.get();
        return nullptr;
    }
    void Remember(const Key& key,const std::shared_ptr<const Generation>& generation) noexcept {
        if(!generation||size_==entries_.size()||!key.Valid())return;
        for(std::size_t i=0;i<size_;++i)if(entries_[i].key.Same(key))return;
        entries_[size_++]={key,generation};
    }
};
