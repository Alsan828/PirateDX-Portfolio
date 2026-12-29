#pragma once

// Original AddShopInterior order, independent of RenderMesh or either device.
// Resolving display items and editor scales is a CPU policy supplied by the
// scene owner. This layout is not proof of a live interaction roster, selected
// external weapon/lantern geometry, collision data, or GPU residency.
#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace PirateRender
{
enum class ShopInteriorKindCpu { None, Melee, Ranged, Tavern, Bookstore };
enum class ShopInteriorPropKindCpu
{
    WeaponRack, ItemDisplay, TavernTable, MusicStage, Lantern
};
enum class ShopInteriorScaleTargetCpu { MeleeWeapon, RangedWeapon, Lantern };

struct ShopInteriorPropPlacementCpu
{
    ShopInteriorPropKindCpu kind = ShopInteriorPropKindCpu::WeaponRack;
    int itemIndex = -1;
    std::array<float, 3> localPosition{};
    std::array<float, 3> localScale{1.0f, 1.0f, 1.0f};
    float localYaw = 0.0f;
};

struct ShopInteriorRecruitPlacementCpu
{
    std::array<float, 3> localPosition{};
    int workPrioritySlot = 0;
    int level = 1;
};

struct ShopInteriorLayoutCpu
{
    std::array<ShopInteriorPropPlacementCpu, 7> props{};
    std::size_t propCount = 0;
    std::array<ShopInteriorRecruitPlacementCpu, 3> recruits{};
    std::size_t recruitCount = 0;
};

// Item resolver receives (ranged, clamped tier, original variant). Scale
// resolver receives the target and the same unscaled vector as DX11 did.
template<class ResolveItem, class ResolveScale>
inline ShopInteriorLayoutCpu BuildShopInteriorLayoutCpu(
    ShopInteriorKindCpu kind, int sceneTier, int shopIndex,
    ResolveItem&& resolveItem, ResolveScale&& resolveScale)
{
    ShopInteriorLayoutCpu layout{};
    using Prop = ShopInteriorPropKindCpu;
    using Target = ShopInteriorScaleTargetCpu;
    const auto add = [&](Prop propKind, std::array<float, 3> position,
        std::array<float, 3> scale, float yaw = 0.0f, int item = -1)
    {
        layout.props[layout.propCount++] = {propKind, item, position, scale, yaw};
    };
    const auto lantern = [&](std::array<float, 3> position, float yaw, float scale)
    {
        add(Prop::Lantern, position,
            resolveScale(Target::Lantern, std::array<float, 3>{scale, scale, scale}), yaw);
    };
    constexpr float halfPi = 1.570796327f;
    if (kind == ShopInteriorKindCpu::Melee || kind == ShopInteriorKindCpu::Ranged)
    {
        add(Prop::WeaponRack, {-1.45f, 0.0f, 0.72f}, {0.82f, 0.82f, 0.82f}, halfPi);
        add(Prop::WeaponRack, {1.45f, 0.0f, 0.72f}, {0.82f, 0.82f, 0.82f}, -halfPi);
        const bool ranged = kind == ShopInteriorKindCpu::Ranged;
        const int tier = std::clamp(sceneTier, 1, 4);
        const int offset = shopIndex * 2 + (ranged ? 1 : 0);
        // Preserve catalog resolution order before editor-scale resolution.
        const std::array<int, 4> items{
            resolveItem(ranged, tier, offset), resolveItem(ranged, tier, offset + 1),
            resolveItem(ranged, tier, offset + 2), resolveItem(ranged, tier, offset + 3)};
        const Target target = ranged ? Target::RangedWeapon : Target::MeleeWeapon;
        const std::array<std::array<float, 3>, 4> scales{
            resolveScale(target, std::array<float, 3>{0.72f, 0.72f, 0.72f}),
            resolveScale(target, std::array<float, 3>{0.62f, 0.62f, 0.62f}),
            resolveScale(target, std::array<float, 3>{0.68f, 0.68f, 0.68f}),
            resolveScale(target, std::array<float, 3>{0.58f, 0.58f, 0.58f})};
        add(Prop::ItemDisplay, {-1.45f, 0.26f, 0.72f}, scales[0], ranged ? 0.0f : -0.30f, items[0]);
        add(Prop::ItemDisplay, {-1.05f, 0.22f, 0.72f}, scales[1], ranged ? 0.08f : 0.42f, items[1]);
        add(Prop::ItemDisplay, {1.38f, 0.24f, 0.72f}, scales[2], ranged ? -0.10f : 0.15f, items[2]);
        add(Prop::ItemDisplay, {1.78f, 0.18f, 0.72f}, scales[3], ranged ? 0.12f : -0.48f, items[3]);
        lantern({0.0f, 0.22f, 1.02f}, 0.0f, 0.30f);
    }
    else if (kind == ShopInteriorKindCpu::Tavern)
    {
        add(Prop::TavernTable, {-1.34f, 0.0f, 0.44f}, {0.76f, 0.76f, 0.76f}, 0.25f);
        add(Prop::TavernTable, {1.42f, 0.0f, 0.36f}, {0.76f, 0.76f, 0.76f}, -0.24f);
        add(Prop::MusicStage, {0.0f, 0.0f, 1.02f}, {0.70f, 0.70f, 0.70f});
        lantern({-1.34f, 0.56f, 0.44f}, 0.25f, 0.30f);
        lantern({1.42f, 0.56f, 0.36f}, -0.24f, 0.30f);
        const int levelBase = 1 + (shopIndex % 2);
        layout.recruits[layout.recruitCount++] = {{-0.84f, 0.0f, -0.10f}, shopIndex, levelBase};
        layout.recruits[layout.recruitCount++] = {{0.22f, 0.0f, -0.02f}, shopIndex + 1, levelBase + 1};
        layout.recruits[layout.recruitCount++] = {{0.96f, 0.0f, 0.42f}, shopIndex + 2, levelBase};
    }
    else if (kind == ShopInteriorKindCpu::Bookstore)
    {
        add(Prop::WeaponRack, {-1.38f, 0.0f, 0.68f}, {0.78f, 0.92f, 0.78f}, halfPi);
        add(Prop::WeaponRack, {1.32f, 0.0f, 0.68f}, {0.78f, 0.92f, 0.78f}, -halfPi);
        add(Prop::TavernTable, {0.0f, 0.0f, 0.10f}, {0.72f, 0.72f, 0.72f});
        add(Prop::TavernTable, {0.0f, 0.0f, 1.00f}, {0.60f, 0.60f, 0.60f}, 0.18f);
        lantern({0.72f, 0.54f, 0.12f}, 0.18f, 0.28f);
    }
    return layout;
}

struct ShopInteriorPropTransformCpu
{
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
};

template<class LocalToWorld>
inline ShopInteriorPropTransformCpu TransformShopInteriorPropCpu(
    const std::array<float, 3>& localPosition,
    const std::array<float, 3>& localScale, float localYaw,
    const std::array<float, 3>& shopPosition, float shopYaw, float shopScale,
    LocalToWorld&& localToWorld)
{
    const std::array<float, 3> scaledLocal{
        localPosition[0] * shopScale, localPosition[1] * shopScale,
        localPosition[2] * shopScale};
    return {localToWorld(scaledLocal, shopPosition, shopYaw),
        {0.0f, shopYaw + localYaw, 0.0f},
        {localScale[0] * shopScale, localScale[1] * shopScale, localScale[2] * shopScale}};
}
}
