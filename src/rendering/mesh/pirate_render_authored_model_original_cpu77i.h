#pragma once
// Once original decode -> original pre-batch seams -> complete conditional
// batch -> SAME final CPU Asset/material/Part order -> existing GPU sink.
// No DX11 resource, cache, second decode/batch, scene clone or native Ready.
#include "pirate_render_authored_decode_original_cpu77e.h"
#include "pirate_render_authored_asset_source_cpu77b.h"
#include <memory>
#include <utility>

namespace PirateRender
{
struct AuthoredStaticModelOriginalCpu77i
{
    pirate::town::Asset localAsset; // Original local fallback when retention is absent.
    std::shared_ptr<const AuthoredAssetSourceCpu77b> originalSource;
    pirate::town::AuthoredModelProductionCpu77i production;
    const pirate::town::Asset& Asset() const noexcept
    {
        return originalSource ? originalSource->asset : localAsset;
    }
};

// The resource/reflection seam and performance clock seam are invoked at the
// SAME original points. They are synchronous caller closures, never stored.
// Original policy and optional-retention conditions execute at their old points.
template<class AfterDecode, class BeforeBatch, class ShouldBatch,
    class BatchProducer, class ShouldRetain>
inline AuthoredStaticModelOriginalCpu77i LoadAuthoredStaticModelOriginalCpu77i(
    const std::filesystem::path& path, pirate::town::Asset* preparedHlod,
    std::uint64_t verifiedTownSourceSignature,
    AfterDecode afterDecode, BeforeBatch beforeBatch,
    ShouldBatch shouldBatch, BatchProducer batchProducer, ShouldRetain shouldRetain,
    VerifiedDecodedSourceCpu77e* verifiedDecoded=nullptr)
{
    AuthoredStaticModelOriginalCpu77i result;
    result.production.preparedHlod = preparedHlod != nullptr;
    result.localAsset = LoadAuthoredStaticAssetOriginalCpu77e(path,preparedHlod,verifiedDecoded,verifiedTownSourceSignature);
    afterDecode(result.localAsset); // Original reflection/count seam before size/clock/batch.
    result.production.originalParts = result.localAsset.meshes.size();
    beforeBatch(); // Original batchStart, AFTER originalParts.
    if (shouldBatch())
    {
        result.production.batch.emplace();
        batchProducer(result.localAsset, *result.production.batch);
    }
    if (shouldRetain())
        result.originalSource = RetainAuthoredAssetSourceCpu77b(
            result.localAsset, path,
            preparedHlod ? AuthoredAssetInputStageCpu77b::OriginalHlodUploadInput :
                AuthoredAssetInputStageCpu77b::OriginalStaticUploadInput,
            verifiedTownSourceSignature, &result.production);
    return result; // Asset move only; no clone or borrowed stack owner escapes.
}
} // namespace PirateRender
