#pragma once

#include "pirate_render_world_texture.h"
#include "diagnostics/performance/pirate_town_load_observation.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PirateRenderDX11
{
struct WorldTextureResource
{
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    std::uint32_t kind = 0; // PTEX 0: sRGB base, 1: linear normal, 2: linear ORM.
};

// Immediate-context table. Only the table owns the SRV; transaction caches,
// surfaces and packets share leases rather than duplicating COM ownership.
class WorldTextureRegistry
{
    static constexpr auto noSlot = std::numeric_limits<std::uint32_t>::max();
    struct Slot
    {
        WorldTextureResource resource;
        PirateRender::ResourceGeneration generation;
        std::uint32_t nextFree = noSlot;
    };
    const std::uint64_t identity = PirateRender::NextWorldTextureRegistryId();
    std::vector<Slot> slots;
    std::uint32_t freeHead = noSlot;
public:
    PirateRender::WorldTextureHandle Insert(WorldTextureResource resource)
    {
        if (!resource.view || !resource.device || resource.kind > 2)
            throw std::runtime_error("Invalid world PTEX registration.");
        Microsoft::WRL::ComPtr<ID3D11Device> viewDevice;
        resource.view->GetDevice(&viewDevice);
        if (viewDevice.Get() != resource.device.Get())
            throw std::runtime_error("World PTEX belongs to a different DX11 device.");
        auto index = freeHead;
        if (index == noSlot)
        {
            if (slots.size() >= noSlot) throw std::runtime_error("World texture table exhausted.");
            index = static_cast<std::uint32_t>(slots.size());
            slots.emplace_back();
            if (!slots.back().generation.Acquire())
            {
                slots.pop_back();
                throw std::runtime_error("World texture slot is not reusable.");
            }
        }
        else
        {
            if (!slots[index].generation.Acquire()) throw std::runtime_error("World texture slot is not reusable.");
            freeHead = slots[index].nextFree;
        }
        auto& slot = slots[index];
        slot.resource = std::move(resource);
        TownLoadObservation::Register(reinterpret_cast<uintptr_t>(slot.resource.view.Get()));
        slot.nextFree = noSlot;
        return {identity, index, slot.generation.value};
    }
    const WorldTextureResource* Resolve(PirateRender::WorldTextureHandle handle) const noexcept
    {
        if (!handle.IsValid() || handle.registry != identity || handle.slot >= slots.size()) return nullptr;
        const auto& slot = slots[handle.slot];
        return slot.generation.Matches(handle.generation) ? &slot.resource : nullptr;
    }
    void Release(PirateRender::WorldTextureHandle handle) noexcept
    {
        if (!Resolve(handle)) return;
        auto& slot = slots[handle.slot];
        TownLoadObservation::Release(reinterpret_cast<uintptr_t>(slot.resource.view.Get()));
        slot.resource = {};
        slot.generation.Release(handle.generation);
        if (!slot.generation.value) return;
        slot.nextFree = freeHead;
        freeHead = handle.slot;
    }
};

inline const std::shared_ptr<WorldTextureRegistry>& WorldTextureTable()
{
    static const auto table = std::make_shared<WorldTextureRegistry>();
    return table;
}

struct WorldTextureLeaseDX11 final : PirateRender::WorldTextureLease
{
    std::shared_ptr<WorldTextureRegistry> table;
    ~WorldTextureLeaseDX11() override { if (table) table->Release(handle); }
};

inline PirateRender::WorldTextureRef OwnWorldTexture(ID3D11Device* device,
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view, std::uint32_t kind,
    std::shared_ptr<const pirate::town::TexturePtexSourceCpu75b> ptexSource75b = {})
{
    WorldTextureResource resource;
    resource.view = std::move(view);
    resource.device = device;
    resource.kind = kind;
    auto owner = std::make_shared<WorldTextureLeaseDX11>();
    owner->table = WorldTextureTable();
    owner->handle = owner->table->Insert(std::move(resource));
    owner->ptexSource75b = std::move(ptexSource75b);
    return {std::move(owner)};
}

inline ID3D11ShaderResourceView* ResolveWorldTextureView(const PirateRender::WorldTextureRef& ref,
    ID3D11Device* device, std::uint32_t kind)
{
    if (!ref) return nullptr;
    const auto* resource = WorldTextureTable()->Resolve(ref.Handle());
    if (!resource || resource->device.Get() != device || resource->kind != kind)
        throw std::runtime_error("Stale or mismatched world PTEX handle.");
    return resource->view.Get();
}
}
