#pragma once

#include "pirate_render_ui_image.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace PirateRenderDX11
{
struct UiTextureResource
{
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    Microsoft::WRL::ComPtr<ID3D11Device> device;
};

// Immediate-thread table. The reverse lookup only bridges old raw-SRV UI
// call sites; it does not own an extra reference or retain released textures.
class UiTextureRegistry
{
    static constexpr auto noSlot = std::numeric_limits<std::uint32_t>::max();
    struct Slot
    {
        UiTextureResource resource;
        PirateRender::ResourceGeneration generation;
        std::uint32_t next = noSlot;
    };
    std::vector<Slot> slots;
    std::unordered_map<ID3D11ShaderResourceView*, PirateRender::TextureHandle> byView;
    std::uint32_t freeHead = noSlot;
public:
    PirateRender::TextureHandle Insert(UiTextureResource resource)
    {
        if (!resource.view || !resource.device || byView.count(resource.view.Get()))
            throw std::runtime_error("Invalid or duplicate UI texture registration.");
        auto index = freeHead;
        if (index == noSlot)
        {
            if (slots.size() >= noSlot) throw std::runtime_error("UI texture table exhausted.");
            index = static_cast<std::uint32_t>(slots.size());
            slots.emplace_back();
        }
        else freeHead = slots[index].next;
        auto& slot = slots[index];
        slot.resource = std::move(resource);
        if (!slot.generation.Acquire()) throw std::runtime_error("UI texture slot not reusable.");
        slot.next = noSlot;
        const PirateRender::TextureHandle handle{index, slot.generation.value};
        try { byView.emplace(slot.resource.view.Get(), handle); }
        catch (...) { Release(handle); throw; }
        return handle;
    }
    const UiTextureResource* Resolve(PirateRender::TextureHandle handle) const noexcept
    {
        if (!handle.IsValid() || handle.slot >= slots.size()) return nullptr;
        const auto& slot = slots[handle.slot];
        return slot.generation.Matches(handle.generation) ? &slot.resource : nullptr;
    }
    PirateRender::TextureHandle Find(ID3D11ShaderResourceView* view) const
    {
        const auto found = byView.find(view);
        return found == byView.end() ? PirateRender::TextureHandle{} : found->second;
    }
    void Release(PirateRender::TextureHandle handle) noexcept
    {
        if (!Resolve(handle)) return;
        auto& slot = slots[handle.slot];
        byView.erase(slot.resource.view.Get());
        slot.resource = {};
        slot.generation.Release(handle.generation);
        if (!slot.generation.value) return;
        slot.next = freeHead;
        freeHead = handle.slot;
    }
};
inline const std::shared_ptr<UiTextureRegistry>& UiTextureTable()
{
    static const auto table = std::make_shared<UiTextureRegistry>();
    return table;
}
struct UiTextureLease
{
    std::shared_ptr<UiTextureRegistry> table;
    PirateRender::TextureHandle handle;
    UiTextureLease() = default;
    UiTextureLease(const UiTextureLease&) = delete;
    UiTextureLease& operator=(const UiTextureLease&) = delete;
    ~UiTextureLease() { if (table) table->Release(handle); }
};

// Renderer-owned static images share their lease on copy, release on the last
// owner, and leave moved-from assets empty. No texture cache survives the owner.
class UiTextureAsset
{
    std::shared_ptr<UiTextureLease> lease;
public:
    UiTextureAsset() = default;
    explicit UiTextureAsset(UiTextureResource resource)
    {
        auto owner = std::make_shared<UiTextureLease>();
        owner->table = UiTextureTable();
        owner->handle = owner->table->Insert(std::move(resource));
        lease = std::move(owner);
    }
    ID3D11ShaderResourceView* Get() const noexcept
    {
        const auto* resource = lease ? lease->table->Resolve(lease->handle) : nullptr;
        return resource ? resource->view.Get() : nullptr;
    }
    explicit operator bool() const noexcept { return Get() != nullptr; }
    void Reset() noexcept { lease.reset(); }
};

inline UiTextureAsset UploadUiTexture(ID3D11Device* device, const PirateRender::UiImageUpload& image)
{
    if (!device || !image.pixels || !image.HasValidSize()) return {};
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = image.width; desc.Height = image.height;
    desc.MipLevels = 1; desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = image.pixels;
    data.SysMemPitch = image.width * 4u;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&desc, &data, &texture))) return {};
    UiTextureResource resource;
    if (FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &resource.view))) return {};
    resource.device = device;
    return UiTextureAsset(std::move(resource));
}
}
