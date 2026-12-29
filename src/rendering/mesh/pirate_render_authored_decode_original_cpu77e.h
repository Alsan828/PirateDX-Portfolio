#pragma once
// Shared ORIGINAL decode edge; conditional batching stays at its original
// caller point, after reflection-proxy selection and before the GPU sink.
#include "resources/town/pirate_town_asset_data.h"
#include "resources/town/pirate_town_frozen_source_evidence.h"
#include <filesystem>
#include <optional>
#include <utility>

namespace TownModelReadReuse {inline bool enabled=true;}
namespace PirateRender {
// One verified source, separate from prepared HLOD input. Only Read()
// constructs it; moving consumes the donor, and Consume() is single-use.
class VerifiedDecodedSourceCpu77e {
    pirate::town::Asset asset_;
    std::filesystem::path path_;
    uint64_t signature_=0;
    bool consumed_=false;
    std::optional<pirate::town::FrozenNearSourceEvidence> evidence_;
    VerifiedDecodedSourceCpu77e(pirate::town::Asset asset,std::filesystem::path path,uint64_t signature)
        :asset_(std::move(asset)),path_(std::move(path)),signature_(signature){}
public:
    VerifiedDecodedSourceCpu77e(const VerifiedDecodedSourceCpu77e&)=delete;
    VerifiedDecodedSourceCpu77e& operator=(const VerifiedDecodedSourceCpu77e&)=delete;
    VerifiedDecodedSourceCpu77e& operator=(VerifiedDecodedSourceCpu77e&&)=delete;
    VerifiedDecodedSourceCpu77e(VerifiedDecodedSourceCpu77e&& other)noexcept
        :asset_(std::move(other.asset_)),path_(std::move(other.path_)),signature_(other.signature_),
         consumed_(std::exchange(other.consumed_,true)),evidence_(std::move(other.evidence_)){other.evidence_.reset();}
    static VerifiedDecodedSourceCpu77e Read(const std::filesystem::path& path,uint64_t expected,bool derivedSourceProofRequested=true){
        // Reader dies before downstream reflection/HLOD/texture/GPU work.
        // These are frozen private bytes, not a filesystem atomic snapshot.
        pirate::town::Reader reader(path);
        const auto signature=pirate::town::SourceBytesFnv64(reader.sourceBytes(),path);
        if(signature!=expected)throw std::runtime_error("Goldenwake building/collision revision mismatch: "+path.u8string());
        auto asset=pirate::town::DecodeAsset(reader,path);
        VerifiedDecodedSourceCpu77e result(std::move(asset),path,signature);
        if(TownSourceEvidenceReuse::enabled&&derivedSourceProofRequested)
            result.evidence_.emplace(pirate::town::FrozenNearSourceEvidence(path,signature,reader.sourceBytes()));
        return result;
    }
    const pirate::town::FrozenNearSourceEvidence* Evidence(const std::filesystem::path& path,uint64_t expected)const{
        if(!evidence_)return nullptr;
        if(!consumed_||path!=path_||expected!=signature_)
            throw std::runtime_error("Frozen near source requires the same consumed decode");
        return &*evidence_;
    }
    pirate::town::Asset Consume(const std::filesystem::path& path,uint64_t expected,bool preparedHlod){
        if(consumed_||preparedHlod||path!=path_||expected!=signature_)
            throw std::runtime_error("Verified near source identity/consumption mismatch");
        consumed_=true;return std::move(asset_);
    }
};
inline pirate::town::Asset LoadAuthoredStaticAssetOriginalCpu77e(
    const std::filesystem::path& path,pirate::town::Asset* preparedHlod=nullptr,
    VerifiedDecodedSourceCpu77e* verifiedDecoded=nullptr,uint64_t expectedSignature=0)
{
    if(verifiedDecoded)return verifiedDecoded->Consume(path,expectedSignature,preparedHlod!=nullptr);
    return preparedHlod?std::move(*preparedHlod):pirate::town::LoadAsset(path);
}
}
