#pragma once

// CPU-only HLOD source identity and asset reader used by DX11.
#include "pirate_town_asset_data.h"
#include "pirate_town_frozen_source_evidence.h"
#include <optional>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace TownHlodReadReuse {inline bool enabled=true;}

namespace pirate::town
{
inline uint32_t HlodFnv32(const std::vector<uint8_t>& bytes)
{
    uint32_t hash=2166136261u;
    for(uint8_t byte:bytes)hash=(hash^byte)*16777619u;
    return hash;
}

inline Asset ReadHlodSource(const std::filesystem::path& source,
    const std::filesystem::path& candidate,const std::filesystem::path& metadata,float& error,
    const FrozenNearSourceEvidence* frozenSource=nullptr,uint64_t expectedSourceSignature=0)
{
    TownLoadObservation::Scope transaction("hlod_read_transaction",source);
    Reader meta(metadata);meta.header("THLOD001");
    const auto sourceHash=meta.scalar<uint32_t>(),sourceSize=meta.scalar<uint32_t>();
    const auto candidateHash=meta.scalar<uint32_t>(),candidateSize=meta.scalar<uint32_t>();
    error=meta.scalar<float>();meta.finish();
    std::optional<Reader> original;
    if(!frozenSource)original.emplace(source);
    Reader optimized(candidate);
    const bool sourceMatches=frozenSource?
        frozenSource->Matches(source,expectedSourceSignature,sourceSize,sourceHash):
        original->sourceBytes().size()==sourceSize&&HlodFnv32(original->sourceBytes())==sourceHash;
    if(!sourceMatches||
        optimized.sourceBytes().size()!=candidateSize||HlodFnv32(optimized.sourceBytes())!=candidateHash||
        !std::isfinite(error)||error<0)
        throw std::runtime_error("Town HLOD identity mismatch");
    // Decode the exact candidate bytes already checked against THLOD.
    // Without sealed near evidence, retain the direct original source Reader.
    auto asset=TownHlodReadReuse::enabled?DecodeAsset(optimized,candidate):LoadAsset(candidate);
    asset.directory=source.parent_path();
    if(asset.meshes.empty())throw std::runtime_error("Empty town HLOD");
    transaction.Finish();return asset;
}

}
