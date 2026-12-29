#pragma once

// Actual transient interactionObjects producer and its initial/clear/reclaim
// events. Missing DX11 arrays or a negative loaded index never create an empty
// source. Completed originals survive until the original producer clears them.
#include "pirate_render_shop_interior_original_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PirateRender
{
struct WorldIslandInteractionIdentityCpu
{
    int islandIndex = -1;
    std::uint32_t islandSeed = 0;
    std::uint64_t stableIslandId = 0;
    std::array<float, 3> position{};
    float radius = 0.0f;
    bool operator==(const WorldIslandInteractionIdentityCpu& b) const noexcept
    { return islandIndex == b.islandIndex && islandSeed == b.islandSeed && stableIslandId == b.stableIslandId && position == b.position && radius == b.radius; }
};
enum class WorldIslandInteractionProducerEventCpu : std::uint8_t
{ InitializedEmpty, AllListsCleared, PreparationCompleted, AssetReclaimed };
struct WorldIslandInteractionOriginalRowCpu
{
    WorldIslandInteractionIdentityCpu identity{};
    WorldIslandInteractionProducerEventCpu event = WorldIslandInteractionProducerEventCpu::InitializedEmpty;
    std::uint64_t producerRevision = 0;
    ShopInteriorOriginalFrameCpu originals{};
};
struct WorldIslandInteractionOriginalFrameCpu
{
    bool captured = false;
    std::uint32_t worldSeed = 0;
    std::uint64_t producerWorldEpoch = 0, sceneGeneration = 0, renderOwnerSerial = 0, characterSceneEpoch = 0;
    float simulationTimeSeconds = 0.0f, gameClockSeconds = 0.0f;
    int loadedIslandIndex = -1;
    std::vector<WorldIslandInteractionOriginalRowCpu> islands;
};
inline std::uint64_t WorldIslandInteractionOriginalFrameSignatureCpu(const WorldIslandInteractionOriginalFrameCpu& frame) noexcept
{
    if (!frame.captured || !frame.worldSeed || !frame.producerWorldEpoch || !frame.sceneGeneration || !frame.renderOwnerSerial ||
        !frame.characterSceneEpoch || !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        frame.islands.empty() || frame.islands.size() > 4096 || frame.loadedIslandIndex < -1 ||
        (frame.loadedIslandIndex >= 0 && std::size_t(frame.loadedIslandIndex) >= frame.islands.size())) return 0;
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&](const auto value) { ShopInteriorHashBytesCpu(hash, &value, sizeof(value)); };
    add(frame.worldSeed); add(frame.producerWorldEpoch); add(frame.sceneGeneration); add(frame.renderOwnerSerial);
    add(frame.characterSceneEpoch); add(frame.simulationTimeSeconds); add(frame.gameClockSeconds); add(frame.loadedIslandIndex);
    add(std::uint64_t(frame.islands.size()));
    std::size_t nonemptyLists = 0;
    for (std::size_t i = 0; i < frame.islands.size(); ++i)
    {
        const auto& row = frame.islands[i]; const auto& source = row.originals; const auto& id = row.identity;
        const auto signature = ShopInteriorOriginalFrameSignatureCpu(source);
        if (!signature || id.islandIndex != int(i) || !row.producerRevision || source.worldSeed != frame.worldSeed ||
            source.islandIndex != id.islandIndex || source.islandSeed != id.islandSeed ||
            source.simulationTimeSeconds != frame.simulationTimeSeconds || source.gameClockSeconds != frame.gameClockSeconds ||
            !std::isfinite(id.radius) || id.radius <= 0.0f ||
            !std::all_of(id.position.begin(), id.position.end(), [](float v) { return std::isfinite(v); })) return 0;
        switch (row.event)
        {
        case WorldIslandInteractionProducerEventCpu::InitializedEmpty:
        case WorldIslandInteractionProducerEventCpu::AllListsCleared:
        case WorldIslandInteractionProducerEventCpu::AssetReclaimed:
            if (!source.objects.empty()) return 0;
            break;
        case WorldIslandInteractionProducerEventCpu::PreparationCompleted: break;
        default: return 0;
        }
        if (!source.objects.empty() && ++nonemptyLists > 1) return 0; // Original Prepare clears every island first.
        if (id.islandIndex == frame.loadedIslandIndex && row.event != WorldIslandInteractionProducerEventCpu::PreparationCompleted) return 0;
        add(id.islandIndex); add(id.islandSeed); add(id.stableIslandId); add(id.radius);
        for (float value : id.position) add(value);
        add(row.event); add(row.producerRevision); add(signature);
    }
    return hash ? hash : 1;
}
class WorldIslandInteractionOriginalOwnerCpu final
{
public:
    void Invalidate() noexcept { worldSeed_ = 0; worldEpoch_ = 0; pending_ = false; islands_.clear(); }
    bool Initialized() const noexcept { return worldSeed_ != 0; }
    void InitializeEmptyProducer(std::uint32_t seed, const std::vector<WorldIslandInteractionIdentityCpu>& catalog)
    {
        Invalidate(); RequireCatalog(seed, catalog);
        const auto revision = NextRevision();
        std::vector<WorldIslandInteractionOriginalRowCpu> rows; rows.reserve(catalog.size());
        for (const auto& id : catalog) rows.push_back(EmptyRow(seed, id, revision, WorldIslandInteractionProducerEventCpu::InitializedEmpty));
        islands_ = std::move(rows); worldSeed_ = seed; worldEpoch_ = revision;
    }
    void BeginAllListsCleared(std::uint32_t seed, const std::vector<WorldIslandInteractionIdentityCpu>& catalog)
    {
        RequireCurrentCatalog(seed, catalog);
        if (pending_) throw std::runtime_error("Island interaction producer is already preparing.");
        pending_ = true; // Failed completion cannot publish an old list.
        const auto revision = NextRevision();
        for (auto& row : islands_) row = EmptyRow(worldSeed_, row.identity, revision, WorldIslandInteractionProducerEventCpu::AllListsCleared);
    }
    void CompletePreparation(int loaded, const ShopInteriorOriginalFrameCpu& actual)
    {
        if (!pending_ || loaded < -1 || (loaded >= 0 && std::size_t(loaded) >= islands_.size()))
            throw std::runtime_error("Island interaction preparation has no complete producer boundary.");
        if (loaded < 0)
        {
            if (actual.captured || !actual.objects.empty()) throw std::runtime_error("Cleared interaction producer retained an active source.");
        }
        else
        {
            auto& row = islands_[std::size_t(loaded)];
            if (actual.worldSeed != worldSeed_ || actual.islandIndex != loaded || actual.islandSeed != row.identity.islandSeed ||
                !ShopInteriorOriginalFrameSignatureCpu(actual)) throw std::runtime_error("Completed interaction producer lost its actual originals.");
            row.originals = actual; row.event = WorldIslandInteractionProducerEventCpu::PreparationCompleted;
        }
        pending_ = false;
    }
    void ClearReclaimedList(int index)
    {
        if (!Initialized()) return;
        try
        {
            if (pending_ || index < 0 || std::size_t(index) >= islands_.size())
                throw std::runtime_error("Interaction reclaim has no actual catalog producer.");
            auto& row = islands_[std::size_t(index)];
            row = EmptyRow(worldSeed_, row.identity, NextRevision(), WorldIslandInteractionProducerEventCpu::AssetReclaimed);
        }
        catch (...)
        {
            Invalidate(); // Actual Object swap has already happened; no old source can survive a failed event.
            throw;
        }
    }
    WorldIslandInteractionOriginalFrameCpu Capture(std::uint32_t seed, const std::vector<WorldIslandInteractionIdentityCpu>& catalog,
        std::uint64_t generation, std::uint64_t serial, std::uint64_t characterEpoch, float time, float clock,
        int loaded, const ShopInteriorOriginalFrameCpu& active) const
    {
        RequireCurrentCatalog(seed, catalog);
        if (pending_) throw std::runtime_error("Partial interaction preparation cannot be captured.");
        if (loaded >= 0 && (std::size_t(loaded) >= islands_.size() ||
            islands_[std::size_t(loaded)].event != WorldIslandInteractionProducerEventCpu::PreparationCompleted ||
            !ShopInteriorOriginalFrameSignatureCpu(active) || ShopInteriorOriginalFrameSignatureCpu(active) !=
                ShopInteriorOriginalFrameSignatureCpu(islands_[std::size_t(loaded)].originals)))
            throw std::runtime_error("Live interaction producer changed outside its completed preparation.");
        WorldIslandInteractionOriginalFrameCpu result;
        result.worldSeed = worldSeed_; result.producerWorldEpoch = worldEpoch_; result.sceneGeneration = generation;
        result.renderOwnerSerial = serial; result.characterSceneEpoch = characterEpoch;
        result.simulationTimeSeconds = time; result.gameClockSeconds = clock; result.loadedIslandIndex = loaded; result.islands = islands_;
        for (auto& row : result.islands) { row.originals.simulationTimeSeconds = time; row.originals.gameClockSeconds = clock; }
        result.captured = true;
        if (!WorldIslandInteractionOriginalFrameSignatureCpu(result)) throw std::runtime_error("Whole interaction producer lost its ordered frame traversal.");
        return result;
    }
private:
    static void RequireCatalog(std::uint32_t seed, const std::vector<WorldIslandInteractionIdentityCpu>& catalog)
    {
        if (!seed || catalog.empty() || catalog.size() > 4096) throw std::runtime_error("Interaction producer has an invalid world catalog.");
        for (std::size_t i = 0; i < catalog.size(); ++i)
            if (catalog[i].islandIndex != int(i) || !std::isfinite(catalog[i].radius) || catalog[i].radius <= 0.0f ||
                !std::all_of(catalog[i].position.begin(), catalog[i].position.end(), [](float v) { return std::isfinite(v); }))
                throw std::runtime_error("Interaction producer changed original catalog order.");
    }
    void RequireCurrentCatalog(std::uint32_t seed, const std::vector<WorldIslandInteractionIdentityCpu>& catalog) const
    {
        RequireCatalog(seed, catalog);
        if (seed != worldSeed_ || !worldEpoch_ || catalog.size() != islands_.size()) throw std::runtime_error("Interaction producer belongs to another world.");
        for (std::size_t i = 0; i < catalog.size(); ++i)
            if (!(catalog[i] == islands_[i].identity)) throw std::runtime_error("Interaction producer has a stale island identity.");
    }
    static WorldIslandInteractionOriginalRowCpu EmptyRow(std::uint32_t seed, const WorldIslandInteractionIdentityCpu& id,
        std::uint64_t revision, WorldIslandInteractionProducerEventCpu event)
    {
        WorldIslandInteractionOriginalRowCpu row;
        row.identity = id; row.producerRevision = revision; row.event = event;
        row.originals.captured = true; row.originals.worldSeed = seed; row.originals.islandIndex = id.islandIndex;
        row.originals.islandSeed = id.islandSeed; row.originals.sourceEpoch = revision;
        return row;
    }
    std::uint64_t NextRevision()
    {
        if (nextRevision_ == std::numeric_limits<std::uint64_t>::max()) throw std::runtime_error("Interaction producer epoch exhausted.");
        return ++nextRevision_;
    }
    std::uint32_t worldSeed_ = 0;
    std::uint64_t worldEpoch_ = 0, nextRevision_ = 0;
    bool pending_ = false;
    std::vector<WorldIslandInteractionOriginalRowCpu> islands_;
};
}
