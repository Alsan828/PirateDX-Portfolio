#pragma once

// Owned CPU input for one placed PTOWN model. A graphics backend may upload
// parts from this source after the reader and its temporary Asset are gone.
// The root is explicit: it is the content directory containing "assets/".
#include "pirate_render_authored_scene_instance.h"
#include "pirate_render_authored_static_packet.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace PirateRender
{
struct AuthoredStaticSceneSource
{
    AuthoredStaticSceneInstance instance;
    std::filesystem::path modelPath;
    AuthoredStaticLocalBounds localBounds;
    std::shared_ptr<const AuthoredAssetSourceCpu77b> originalAsset77b;
    // Each packet owns its vertices, basis, indices, material values and map
    // paths. Backends must use IndexData/IndexCount after any vector moves.
    std::vector<AuthoredStaticPartPacket> parts;
};

inline std::filesystem::path ResolveAuthoredSceneModelPath(
    const std::filesystem::path& contentRoot, const std::string& sourceModelPath)
{
    const auto relative = std::filesystem::u8path(sourceModelPath);
    if (contentRoot.empty() || relative.empty() || relative.has_root_path() ||
        relative.extension() != ".ptown")
        throw std::runtime_error("Invalid authored scene model path");
    for (const auto& component : relative)
        if (component == "." || component == "..")
            throw std::runtime_error("Authored scene model path escapes content root");
    return std::filesystem::absolute(contentRoot / relative).lexically_normal();
}

// Match the byte-wise FNV-1a signature checked by the formal Goldenwake
// loader, before creating any GPU resource from this scene instance.
inline std::uint64_t AuthoredSceneSourceSignature(const std::filesystem::path& path)
{
    TownLoadObservation::Scope observation("authored_signature_read_fnv",path);
    std::ifstream source(path, std::ios::binary);
    if (!source) throw std::runtime_error("Missing authored scene model: " + path.u8string());
    std::uint64_t signature = 14695981039346656037ull;
    char bytes[8192];
    while (source)
    {
        source.read(bytes, sizeof(bytes));observation.bytes+=source.gcount();
        for (std::streamsize i = 0; i < source.gcount(); ++i)
            signature = (signature ^ static_cast<std::uint8_t>(bytes[i])) * 1099511628211ull;
    }
    if (source.bad()) throw std::runtime_error("Cannot hash authored scene model: " + path.u8string());
    observation.Finish(true,signature);return signature;
}

inline AuthoredStaticSceneSource LoadAuthoredStaticSceneSource(
    const AuthoredStaticSceneInstance& instance, const std::filesystem::path& contentRoot)
{
    if (instance.instanceId.empty() || !instance.sourceSignature ||
        instance.parts != AuthoredPartSelection::AllSourceParts ||
        !std::isfinite(instance.yaw) || !std::isfinite(instance.uniformScale) ||
        instance.uniformScale <= 0.0f ||
        !std::all_of(instance.worldPosition.begin(), instance.worldPosition.end(),
            [](float value) { return std::isfinite(value); }))
        throw std::runtime_error("Invalid authored static scene instance");

    AuthoredStaticSceneSource result;
    result.instance = instance;
    result.modelPath = ResolveAuthoredSceneModelPath(contentRoot, instance.sourceModelPath);
    if (AuthoredSceneSourceSignature(result.modelPath) != instance.sourceSignature)
        throw std::runtime_error("Authored scene model signature mismatch: " + result.modelPath.u8string());

    // Use the same CPU decoder and part conversion as the formal DX11 loader.
    // No batching or LOD representation is chosen at this boundary.
    auto decodedAsset77b = pirate::town::LoadAsset(result.modelPath);
    result.originalAsset77b = RetainAuthoredAssetSourceCpu77b(decodedAsset77b,
        result.modelPath,AuthoredAssetInputStageCpu77b::DecodedSource,instance.sourceSignature);
    const auto& asset = result.originalAsset77b ? result.originalAsset77b->asset : decodedAsset77b;
    const AuthoredStaticModelPacketView model(asset,result.originalAsset77b);
    result.localBounds = model.LocalBounds();
    if (!result.localBounds.valid || !model.PartCount())
        throw std::runtime_error("Authored scene model has no finite geometry");
    result.parts.reserve(model.PartCount());
    for (std::size_t i = 0; i < model.PartCount(); ++i)
    {
        auto packet = model.Part(i);
        if (packet.vertices.empty() || packet.vertices.size() != packet.basis.size())
            throw std::runtime_error("Invalid authored scene vertex streams");
        packet.OwnIndices();
        result.parts.push_back(std::move(packet));
    }
    return result;
}
} // namespace PirateRender
