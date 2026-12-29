#pragma once
#include "pirate_town_asset_reader.h"
#include <limits>
#include <utility>

namespace PirateRender {class VerifiedDecodedSourceCpu77e;}
namespace TownSourceEvidenceReuse {inline bool enabled=true;}
namespace pirate::town {
// Only a successfully decoded, FNV64-verified near source may mint this proof.
// It owns identity, never Reader bytes or a borrowed caller path.
class FrozenNearSourceEvidence {
    std::filesystem::path path_;
    uint64_t signature_=0;
    uint32_t bytes_=0,fnv32_=0;
    friend class PirateRender::VerifiedDecodedSourceCpu77e;
    FrozenNearSourceEvidence(const std::filesystem::path& path,uint64_t signature,
        const std::vector<uint8_t>& bytes):path_(path),signature_(signature){
        if(bytes.empty()||bytes.size()>std::numeric_limits<uint32_t>::max())
            throw std::runtime_error("Frozen near source size invalid");
        TownLoadObservation::Scope observation("memory_fnv32",path);observation.bytes=bytes.size();
        bytes_=static_cast<uint32_t>(bytes.size());fnv32_=2166136261u;
        for(uint8_t byte:bytes)fnv32_=(fnv32_^byte)*16777619u;
        observation.Finish(true,fnv32_);
    }
public:
    FrozenNearSourceEvidence(const FrozenNearSourceEvidence&)=delete;
    FrozenNearSourceEvidence(FrozenNearSourceEvidence&&)=default;
    const std::filesystem::path& Path()const noexcept{return path_;}
    uint64_t Signature()const noexcept{return signature_;}
    uint32_t Bytes()const noexcept{return bytes_;}
    uint32_t Fnv32()const noexcept{return fnv32_;}
    bool Matches(const std::filesystem::path& path,uint64_t expected,
        uint32_t bytes,uint32_t fnv32)const{
        TownLoadObservation::Scope observation("frozen_source_identity_check",path);
        const bool match=!path_.empty()&&path==path_&&expected==signature_&&bytes==bytes_&&fnv32==fnv32_;
        observation.Finish(match,signature_);return match;
    }
};
}
