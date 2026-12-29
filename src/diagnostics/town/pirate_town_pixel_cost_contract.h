#pragma once
#include <array>
#include <cstring>
#include <cstddef>
#include <vector>

namespace TownPixelCostContract
{
inline constexpr size_t kBytes=3248, kOffset=108, kEnd=112;
using Bytes=std::array<unsigned char,kBytes>;
inline bool MakeProbe(const Bytes& baseline,Bytes& probe,std::vector<size_t>& differences)
{
    differences.clear();
    float value=0;std::memcpy(&value,baseline.data()+kOffset,sizeof(value));
    if(value!=-7.f)return false;
    probe=baseline;value=3.f;std::memcpy(probe.data()+kOffset,&value,sizeof(value));
    for(size_t i=0;i<kBytes;++i)if(baseline[i]!=probe[i])differences.push_back(i);
    Bytes normalized=probe;value=-7.f;std::memcpy(normalized.data()+kOffset,&value,sizeof(value));
    return normalized==baseline && !differences.empty() &&
        differences.front()>=kOffset && differences.back()<kEnd;
}
}
