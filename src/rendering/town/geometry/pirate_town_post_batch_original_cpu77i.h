#pragma once
// Complete original static-town CPU batch production. No device/GPU sink.
// Parameters are the ACTUAL original cached policy supplied at the caller point,
// not guessed native defaults or a main/Select certificate.
#include "resources/town/pirate_town_asset_data.h"
#include "pirate_town_static_opening_candidate.h"
#include "rendering/town/pirate_render_town_batch_geometry_original_cpu77h.h"
#include <cctype>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <type_traits>

namespace pirate::town
{
struct TownBatchProductionCpu77i
{
    int profile = 0;
    std::array<float, 3> cellExtent{};
    std::size_t maxVertices = 0;
    std::uint32_t environmentLength = 0;
    bool validEnvironmentValue = false;
    bool assetAligned = false;
    std::uint64_t verifiedOpeningSignature = 0;
    std::size_t sourceParts = 0;
    std::array<float, 3> origin{};
};
struct AuthoredModelProductionCpu77i
{
    std::size_t originalParts = 0;
    bool preparedHlod = false;
    // Absent means the ORIGINAL conditional batch branch did not execute,
    // not an unknown source or evidence of complete native selection.
    std::optional<TownBatchProductionCpu77i> batch;
};

inline bool KeepTownPartIndependent(const Mesh& mesh, const Material& material, uint64_t verifiedSourceSignature = 0)
{
    std::string name = mesh.name;
    std::transform(name.begin(), name.end(), name.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    // TownNoticePartIndex consumes notice_paper_* IDs; doors, shutters and
    // explicitly movable groups also retain identity. Static window frames,
    // lamp housings, hearth stones and signs have no sourceName consumers.
    // Protect transparency by material, not incidental words in a mesh name.
    for (const char* token : {"door", "notice", "shutter", "hinge", "interactive", "movable"})
        if (name.find(token) != std::string::npos)
        {
            if (std::string_view(token) == "door" && TownStaticOpeningCandidate(mesh, verifiedSourceSignature)) continue;
            return true;
        }
    return IsTownThinGlass(material) || material.baseFactor[3] < 1.0f;
}

struct TownBatchNoOrdinalOutputCpu77j {};

template<class Parameters, class OrdinalOutput = TownBatchNoOrdinalOutputCpu77j>
inline TownBatchProductionCpu77i BatchStaticTownMeshesOriginalCpu77i(Asset& asset,
    const Parameters& parameters, uint64_t verifiedSourceSignature = 0,
    OrdinalOutput outputOrdinal77j = {})
{
    // Source-space grid and large-piece thresholds change together per profile,
    // exactly as in the offline parameter study. Explicit profile 0 is the baseline.
    const size_t maxVertices = parameters.maxVertices;
    const size_t sourceParts = asset.meshes.size();
    std::array<float, 3> origin{};
    if (parameters.assetAligned && !asset.meshes.empty())
    {
        origin = asset.meshes.front().boundsMin;
        for (const auto& mesh : asset.meshes)
            for (size_t axis = 0; axis < 3; ++axis)
                origin[axis] = std::min(origin[axis], mesh.boundsMin[axis]);
    }
    using Key = std::tuple<uint32_t, int, int, int>;
    std::map<Key, size_t> batches;
    std::vector<Mesh> output;
    output.reserve(asset.meshes.size());
    for (auto& source : asset.meshes)
    {
        bool independent = KeepTownPartIndependent(source, asset.materials[source.material], verifiedSourceSignature) ||
            source.vertices.size() > maxVertices;
        int cell[3]{};
        for (size_t axis = 0; axis < 3; ++axis)
        {
            const float extent = parameters.cellExtent[axis];
            const float center = source.boundsMin[axis] * 0.5f + source.boundsMax[axis] * 0.5f;
            // Guard conversion even for unusual but finite authored positions.
            const float relativeCenter = center - origin[axis];
            if (source.boundsMax[axis] - source.boundsMin[axis] > extent ||
                !std::isfinite(relativeCenter) || std::abs(relativeCenter) > 1000000.0f)
                independent = true;
            else cell[axis] = static_cast<int>(std::floor(relativeCenter / extent));
        }
        if (independent)
        {
            output.push_back(std::move(source));
            if constexpr (!std::is_same_v<OrdinalOutput, TownBatchNoOrdinalOutputCpu77j>)
                outputOrdinal77j(static_cast<size_t>(&source - asset.meshes.data()), output.size() - 1);
            continue;
        }
        const Key key{source.material, cell[0], cell[1], cell[2]};
        auto found = batches.find(key);
        if (found == batches.end() || output[found->second].vertices.size() + source.vertices.size() > maxVertices)
        {
            batches[key] = output.size();
            output.push_back(std::move(source));
            if constexpr (!std::is_same_v<OrdinalOutput, TownBatchNoOrdinalOutputCpu77j>)
                outputOrdinal77j(static_cast<size_t>(&source - asset.meshes.data()), output.size() - 1);
            continue;
        }
        auto& target = output[found->second];
        const auto offset = static_cast<uint32_t>(target.vertices.size());
        // No welding, quantization, normal regeneration or UV/material changes.
        PirateRender::AppendOriginalTownBatchGeometryCpu77h(
            [&target, &source] {
                target.vertices.insert(target.vertices.end(), source.vertices.begin(), source.vertices.end());
            }, target.indices, source.indices, target.boundsMin, target.boundsMax,
            source.boundsMin, source.boundsMax, offset);
        // A merged group must not masquerade as a single stable object ID.
        target.name = "town_static_batch_" + std::to_string(found->second);
        std::vector<Vertex>().swap(source.vertices);
        std::vector<uint32_t>().swap(source.indices);
        if constexpr (!std::is_same_v<OrdinalOutput, TownBatchNoOrdinalOutputCpu77j>)
            outputOrdinal77j(static_cast<size_t>(&source - asset.meshes.data()), found->second);
    }
    asset.meshes = std::move(output);
    return {parameters.profile, parameters.cellExtent, parameters.maxVertices,
        static_cast<std::uint32_t>(parameters.environmentLength),
        parameters.validEnvironmentValue, parameters.assetAligned,
        verifiedSourceSignature, sourceParts, origin};
}
} // namespace pirate::town
