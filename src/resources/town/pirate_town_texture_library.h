#pragma once
#include "pirate_town_assets.h"
#include "pirate_town_texture_source.h"
#include "rendering/scene/pirate_render_world_texture_dx11.h"
#include <set>

namespace pirate::town
{
// CPU-only value handed from the private decoder to the main-thread library.
struct PreparedTextureImage
{
    std::filesystem::path source, selected;
    TextureSourceResolver::Stamp sourceStamp, selectedStamp;
    uint32_t kind = 0;
    TextureImage image;
    TexturePtexIdentityCpu75b identity;
};

inline std::string PreparedTextureCacheKey(const std::filesystem::path& selected,
    uint32_t kind, const TextureSourceResolver::Stamp& stamp)
{
    return selected.generic_u8string()+":"+std::to_string(kind)+":"+
        std::to_string(stamp.size)+":"+std::to_string(stamp.time);
}

// One load transaction owns the cache. Meshes retain shared texture leases;
// finishing the transaction does not keep an extra global GPU resource pool.
class TextureLibrary
{
public:
    explicit TextureLibrary(ID3D11Device* device, bool completeTownTransaction = false)
        : device_(device), sourceResolver_([] {
            return std::filesystem::u8path(ResolveCubeRigAssetPath(
                "assets/models/town_kit/shared_runtime/textures.ptshare"));
        }, completeTownTransaction) {observationId_=TownLoadObservation::LibraryBegin(reinterpret_cast<uintptr_t>(device_));}
    ~TextureLibrary(){TownLoadObservation::LibraryEnd(observationId_,reinterpret_cast<uintptr_t>(device_));}

    size_t requests() const { return requests_; }
    size_t uploads() const { return textures_.size(); }
    const std::shared_ptr<TexturePtexSourceBudgetCpu75b>& sourceBudget75b() const noexcept
    { return sourceBudget75b_; }

    // Copy only CPU resolver/cache identities; no GPU object or live library
    // is accessed by the worker after these main-thread snapshots are made.
    TextureSourceResolver sourceResolverSnapshot() const { return sourceResolver_; }
    std::set<std::string> preparedCacheKeys() const
    {
        std::set<std::string> result;
        for (const auto& entry:textures_) result.insert(entry.first);
        return result;
    }
    bool belongsToDevice(ID3D11Device* device) const noexcept { return device_==device; }

    PirateRender::WorldTextureRef loadPrepared(PreparedTextureImage& prepared)
    {
        ++requests_;
        TownLoadObservation::LibraryScope observationScope(observationId_);
        const auto same=[](const auto& a,const auto& b) {
            return a.exists==b.exists && a.size==b.size && a.time==b.time;
        };
        if (!same(TextureSourceResolver::stamp(prepared.source),prepared.sourceStamp) ||
            !same(TextureSourceResolver::stamp(prepared.selected),prepared.selectedStamp))
            throw std::runtime_error("Town texture changed during incremental loading");
        const auto key=PreparedTextureCacheKey(prepared.selected,prepared.kind,prepared.selectedStamp);
        auto cached=textures_.find(key);
        TownLoadObservation::Request(prepared.selected,prepared.kind,reinterpret_cast<uintptr_t>(device_),cached!=textures_.end(),true);
        if (cached==textures_.end())
        {
            if (prepared.image.mips.empty() || prepared.image.kind!=prepared.kind)
                throw std::runtime_error("Prepared town texture lost its decoded image");
            std::shared_ptr<const TexturePtexSourceCpu75b> source75b;
            auto view=UploadTextureImage(device_,prepared.selected,prepared.image,
                prepared.identity,&source75b,sourceBudget75b_);
            cached=textures_.emplace(key,PirateRenderDX11::OwnWorldTexture(
                device_,std::move(view),prepared.kind,std::move(source75b))).first;
        }
        return cached->second;
    }

    PirateRender::WorldTextureRef load(const std::filesystem::path& source, uint32_t kind)
    {
        ++requests_;
        TownLoadObservation::LibraryScope observationScope(observationId_);
        const auto selected = resolve(source, kind);
        const auto selectedStamp = TextureSourceResolver::stamp(selected);
        const auto key = selected.generic_u8string() + ":" + std::to_string(kind) + ":" +
            std::to_string(selectedStamp.size) + ":" + std::to_string(selectedStamp.time);
        auto cached = textures_.find(key);
        TownLoadObservation::Request(selected,kind,reinterpret_cast<uintptr_t>(device_),cached!=textures_.end(),false);
        if (cached == textures_.end())
        {
            std::shared_ptr<const TexturePtexSourceCpu75b> source75b;
            auto view = LoadTexture(device_, selected, kind, &source75b, sourceBudget75b_);
            cached = textures_.emplace(key, PirateRenderDX11::OwnWorldTexture(
                device_, std::move(view), kind, std::move(source75b))).first;
        }
        return cached->second;
    }

    // Lighting dependency checks need the same selected bytes as mesh loading.
    // Kind 3 resolves a file for signature verification without uploading it.
    std::filesystem::path resolve(const std::filesystem::path& source, uint32_t kind = 3)
    {
        return sourceResolver_.resolve(source, kind);
    }

private:
    ID3D11Device* device_;
    size_t requests_ = 0;
    uint64_t observationId_=0;
    std::map<std::string, PirateRender::WorldTextureRef> textures_;
    TextureSourceResolver sourceResolver_;
    std::shared_ptr<TexturePtexSourceBudgetCpu75b> sourceBudget75b_ = MakeTexturePtexSourceBudgetCpu75b();
};
} // namespace pirate::town
