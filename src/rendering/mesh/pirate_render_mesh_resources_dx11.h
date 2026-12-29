#pragma once

#include "pirate_render_handles.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <utility>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRenderDX11
{
using Microsoft::WRL::ComPtr;
struct MeshResource
{
    ComPtr<ID3D11Buffer> vertices, indices;
    ComPtr<ID3D11Device> device;
    DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
    UINT indexCapacity = 0;
};

// One table shared by HUD and ordinary local static geometry. Only used on the immediate-context thread.
// A free-list reuses empty slots; live COM resources are owned by the table.
struct MeshRegistryStatistics
{
    uint64_t created = 0, imported = 0, live = 0;
};

class MeshRegistry
{
    static constexpr uint32_t noSlot = std::numeric_limits<uint32_t>::max();
    struct Slot
    {
        MeshResource resource;
        PirateRender::ResourceGeneration generation;
        uint32_t nextFree = noSlot;
    };
    std::vector<Slot> slots;
    uint32_t freeHead = noSlot;
    MeshRegistryStatistics statistics;

public:
    const MeshRegistryStatistics& Statistics() const noexcept { return statistics; }

    PirateRender::MeshHandle Insert(MeshResource resource, bool uploaded)
    {
        uint32_t index = freeHead;
        if (index == noSlot)
        {
            if (slots.size() >= noSlot) throw std::runtime_error("Mesh handle table exhausted.");
            index = static_cast<uint32_t>(slots.size());
            slots.emplace_back();
        }
        else freeHead = slots[index].nextFree;
        auto& slot = slots[index];
        slot.resource = std::move(resource);
        if (!slot.generation.Acquire()) throw std::runtime_error("Mesh slot is not reusable.");
        slot.nextFree = noSlot;
        ++statistics.live;
        if (uploaded) ++statistics.created; else ++statistics.imported;
        return {index, slot.generation.value};
    }

    const MeshResource* Resolve(PirateRender::MeshHandle handle) const noexcept
    {
        if (!handle.IsValid() || handle.slot >= slots.size()) return nullptr;
        const auto& slot = slots[handle.slot];
        return slot.generation.Matches(handle.generation) ? &slot.resource : nullptr;
    }

    void Release(PirateRender::MeshHandle handle) noexcept
    {
        if (!Resolve(handle)) return;
        auto& slot = slots[handle.slot];
        slot.resource = {};
        --statistics.live;
        slot.generation.Release(handle.generation);
        // Retire on overflow rather than ever revalidating an ancient handle.
        if (slot.generation.value == 0) return;
        slot.nextFree = freeHead;
        freeHead = handle.slot;
    }
};

inline const std::shared_ptr<MeshRegistry>& MeshTable()
{
    static const auto table = std::make_shared<MeshRegistry>();
    return table;
}

// Stored on legacy RenderMesh while that type still owns its original COM
// fields. Copies share one lease; its last owner releases the table entry.
// Owning the table also makes shutdown independent of static destruction order.
struct MeshLease
{
    std::shared_ptr<MeshRegistry> table;
    PirateRender::MeshHandle handle;
    MeshLease() = default;
    MeshLease(const MeshLease&) = delete;
    MeshLease& operator=(const MeshLease&) = delete;
    ~MeshLease() { if (table) table->Release(handle); }
};

// Both import and creation use the same exception-safe ownership handoff.
inline std::shared_ptr<MeshLease> OwnMesh(MeshResource resource, bool uploaded)
{
    auto lease = std::make_shared<MeshLease>();
    lease->table = MeshTable();
    lease->handle = lease->table->Insert(std::move(resource), uploaded);
    return lease;
}
}
