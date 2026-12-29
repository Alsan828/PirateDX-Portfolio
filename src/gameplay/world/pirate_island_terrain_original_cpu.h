#pragma once
#include "gameplay/world/pirate_gullhook_terrain.h"
// Complete ORIGINAL math, not a generated terrain approximation.
template<class TerrainIsland>
bool IsShipwreckSliceIslandOriginalTerrainCpu(const TerrainIsland& island)
{
    return island.gridX == kShipwreckSliceIslandGridX &&
        island.gridZ == kShipwreckSliceIslandGridZ;
}

template<class TerrainIsland>
inline bool IsRebuiltGoldenwakeOriginalTerrainCpu(const TerrainIsland& island)
{
    return island.kind == IslandKind::Town && island.gridX == kGoldenSliceHomePortGridX &&
        island.gridZ == kGoldenSliceHomePortGridZ;
}

template<class Sources>
IslandPrefabKind TownPrefabForSeedOriginalTerrainCpu(const Sources& sources, uint32_t seed, TownSize size)
{
    const int editorChoice = static_cast<int>(std::round(sources.TownEditorTemplateChoice()));
    if (editorChoice == 2)
    {
        return IslandPrefabKind::TownMarket;
    }
    if (editorChoice == 3)
    {
        return IslandPrefabKind::TownCrossroads;
    }
    if (editorChoice >= 4)
    {
        return IslandPrefabKind::TownTerraces;
    }

    const uint32_t mix = seed ^ (seed >> 11) ^ (seed >> 23) ^ (static_cast<uint32_t>(size) * 0x9E3779B9u);
    switch (mix % 3u)
    {
    case 0: return IslandPrefabKind::TownMarket;
    case 1: return IslandPrefabKind::TownCrossroads;
    default: return IslandPrefabKind::TownTerraces;
    }
}

template<class Sources, class TerrainIsland>
IslandPrefabKind ResolvedTownPrefabKindOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island)
{
    if (island.kind != IslandKind::Town)
    {
        return island.prefabKind;
    }
    if (IsTownPrefabKind(island.prefabKind) && island.prefabKind != IslandPrefabKind::TownHarbor)
    {
        return island.prefabKind;
    }
    return TownPrefabForSeedOriginalTerrainCpu(sources, island.seed, island.townSize);
}

template<class Sources, class TerrainIsland>
float TownLayoutScaleForIslandOriginalTerrainCpu(const Sources&, const TerrainIsland& island)
{
    const float sizeScale = island.townSize == TownSize::Large ? 1.16f : (island.townSize == TownSize::Medium ? 1.04f : 0.92f);
    const float radiusScale = std::clamp(island.radius / 62.0f, 0.82f, 1.28f);
    return std::min(sizeScale, radiusScale);
}

template<class Sources>
void ScaleTownLayoutOriginalTerrainCpu(const Sources& sources, IslandTownLayout& layout, float scale)
{
    const float roadScale = sources.TownEditorRoadScale();
    const float plazaScale = sources.TownEditorPlazaScale();
    const float shopScale = sources.TownEditorShopSpreadScale();
    const float chestScale = sources.TownEditorChestDistanceScale();
    layout.plazaCenter.x *= scale;
    layout.plazaCenter.z *= scale;
    layout.plazaHalf.x *= scale * plazaScale;
    layout.plazaHalf.y *= scale * plazaScale;
    layout.roadA.x *= scale;
    layout.roadA.z *= scale;
    layout.roadB.x *= scale;
    layout.roadB.z *= scale;
    layout.sideRoadA.x *= scale;
    layout.sideRoadA.z *= scale;
    layout.sideRoadB.x *= scale;
    layout.sideRoadB.z *= scale;
    layout.treasureLocal.x *= scale * chestScale;
    layout.treasureLocal.z *= scale * chestScale;
    layout.roadHalfWidth *= scale * roadScale;
    layout.sideRoadHalfWidth *= scale * roadScale;
    for (IslandTownShopPlacement& shop : layout.shops)
    {
        shop.position.x *= scale * shopScale;
        shop.position.z *= scale * shopScale;
        shop.scale *= std::clamp(scale, 0.92f, 1.08f);
    }
}

template<class Sources, class TerrainIsland>
IslandTownLayout MakeTownLayoutOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island)
{
    IslandTownLayout layout;
    layout.prefabKind = ResolvedTownPrefabKindOriginalTerrainCpu(sources, island);
    const float shopScale = island.townSize == TownSize::Small ? 1.05f : 0.98f;

    const bool homePort = island.gridX == kGoldenSliceHomePortGridX &&
        island.gridZ == kGoldenSliceHomePortGridZ;
    if (homePort)
    {
        if (IsRebuiltGoldenwakeOriginalTerrainCpu(island))
        {
            // Street service points from organic_v4 parcel gates (source metres).
            constexpr float s=0.4002247191011236f;
            layout.prefabKind=IslandPrefabKind::TownHarbor;
            layout.plazaCenter={0,0,0}; layout.plazaHalf={1.5f,5.f};
            layout.roadA={0,0,-108*s}; layout.roadB={0,0,51*s};
            layout.sideRoadA={-31.5f*s,0,2*s}; layout.sideRoadB={19*s,0,-29*s};
            layout.roadHalfWidth=1.4f; layout.sideRoadHalfWidth=.6f;
            layout.shops={{
                MakeTownShopPlacement(-3.4f*s,-28.4f*s,-XM_PIDIV2,.4f),
                MakeTownShopPlacement(3.4f*s,-19.4f*s,XM_PIDIV2,.4f),
                MakeTownShopPlacement(-3.0f*s,1*s,-XM_PIDIV2,.4f),
                MakeTownShopPlacement(3.4f*s,9.4f*s,XM_PIDIV2,.4f),
                MakeTownShopPlacement(-3.4f*s,19*s,-XM_PIDIV2,.4f),
                MakeTownShopPlacement(-64*s,-72.4f*s,-kPi,.4f)}};
            return layout;
        }
        layout.prefabKind = IslandPrefabKind::TownHarbor;
        layout.plazaCenter = {0.0f, 0.0f, 8.5f};
        layout.plazaHalf = {13.8f, 9.4f};
        layout.roadA = {0.0f, 0.0f, -island.radius * 0.72f};
        layout.roadB = {0.0f, 0.0f, island.radius * 0.60f};
        layout.sideRoadA = {-island.radius * 0.34f, 0.0f, 8.5f};
        layout.sideRoadB = {island.radius * 0.34f, 0.0f, 8.5f};
        layout.treasureLocal = {0.0f, 0.0f, island.radius * 0.62f};
        layout.roadHalfWidth = 3.4f;
        layout.sideRoadHalfWidth = 2.8f;
        layout.shops = {{
            MakeTownShopPlacement(-10.5f, 2.0f, XM_PIDIV2, 1.05f),
            MakeTownShopPlacement(10.5f, 2.0f, -XM_PIDIV2, 1.02f),
            MakeTownShopPlacement(-10.5f, 12.0f, XM_PIDIV2, 1.05f),
            MakeTownShopPlacement(10.5f, 12.0f, -XM_PIDIV2, 1.02f),
            MakeTownShopPlacement(-5.0f, 20.0f, kPi, 1.00f),
            MakeTownShopPlacement(5.0f, -4.0f, 0.0f, 1.00f),
        }};
        FaceTownShopsTowardPlaza(layout);
        return layout;
    }

    switch (layout.prefabKind)
    {
    case IslandPrefabKind::TownCrossroads:
        layout.plazaCenter = {0.0f, 0.0f, 5.0f};
        layout.plazaHalf = {11.6f, 8.4f};
        layout.roadA = {0.0f, 0.0f, -island.radius * 0.58f};
        layout.roadB = {0.0f, 0.0f, island.radius * 0.55f};
        layout.sideRoadA = {-island.radius * 0.38f, 0.0f, 4.6f};
        layout.sideRoadB = {island.radius * 0.38f, 0.0f, 4.6f};
        layout.treasureLocal = {0.0f, 0.0f, island.radius * 0.62f};
        layout.roadHalfWidth = 2.9f;
        layout.sideRoadHalfWidth = 2.35f;
        layout.shops = {{
            MakeTownShopPlacement(-8.7f, 0.4f, XM_PIDIV2, shopScale),
            MakeTownShopPlacement(8.7f, 0.4f, -XM_PIDIV2, shopScale),
            MakeTownShopPlacement(-8.7f, 9.6f, XM_PIDIV2, shopScale),
            MakeTownShopPlacement(8.7f, 9.6f, -XM_PIDIV2, shopScale),
            MakeTownShopPlacement(-3.9f, 14.6f, kPi, shopScale * 0.98f),
            MakeTownShopPlacement(3.9f, -5.2f, 0.0f, shopScale * 0.98f),
        }};
        break;

    case IslandPrefabKind::TownTerraces:
        layout.plazaCenter = {-1.2f, 0.0f, 8.2f};
        layout.plazaHalf = {12.4f, 7.4f};
        layout.roadA = {-2.0f, 0.0f, -island.radius * 0.54f};
        layout.roadB = {2.8f, 0.0f, island.radius * 0.56f};
        layout.sideRoadA = {-island.radius * 0.34f, 0.0f, 10.4f};
        layout.sideRoadB = {island.radius * 0.24f, 0.0f, 4.8f};
        layout.treasureLocal = {island.radius * 0.18f, 0.0f, island.radius * 0.60f};
        layout.roadHalfWidth = 3.1f;
        layout.sideRoadHalfWidth = 2.25f;
        layout.shops = {{
            MakeTownShopPlacement(-10.2f, 3.0f, XM_PIDIV2, shopScale),
            MakeTownShopPlacement(-4.6f, 14.4f, kPi, shopScale * 0.98f),
            MakeTownShopPlacement(7.2f, 11.0f, -XM_PIDIV2, shopScale),
            MakeTownShopPlacement(10.1f, 1.8f, -XM_PIDIV2, shopScale),
            MakeTownShopPlacement(-8.2f, -4.8f, XM_PIDIV2, shopScale * 0.98f),
            MakeTownShopPlacement(2.2f, -6.4f, 0.0f, shopScale * 0.98f),
        }};
        break;

    case IslandPrefabKind::TownHarbor:
    case IslandPrefabKind::TownMarket:
    default:
        layout.prefabKind = IslandPrefabKind::TownMarket;
        layout.plazaCenter = {0.0f, 0.0f, 8.0f};
        layout.plazaHalf = {12.8f, 8.0f};
        layout.roadA = {0.0f, 0.0f, -island.radius * 0.58f};
        layout.roadB = {0.0f, 0.0f, island.radius * 0.52f};
        layout.sideRoadA = {-island.radius * 0.30f, 0.0f, 8.0f};
        layout.sideRoadB = {island.radius * 0.30f, 0.0f, 8.0f};
        layout.treasureLocal = {0.0f, 0.0f, island.radius * 0.60f};
        layout.roadHalfWidth = 3.0f;
        layout.sideRoadHalfWidth = 2.45f;
        layout.shops = {{
            MakeTownShopPlacement(-9.2f, 4.2f, XM_PIDIV2, shopScale),
            MakeTownShopPlacement(9.2f, 4.2f, -XM_PIDIV2, shopScale),
            MakeTownShopPlacement(-9.2f, 12.6f, XM_PIDIV2, shopScale),
            MakeTownShopPlacement(9.2f, 12.6f, -XM_PIDIV2, shopScale),
            MakeTownShopPlacement(-3.8f, 18.2f, kPi, shopScale * 0.98f),
            MakeTownShopPlacement(3.8f, -1.6f, 0.0f, shopScale * 0.98f),
        }};
        break;
    }

    ScaleTownLayoutOriginalTerrainCpu(sources, layout, TownLayoutScaleForIslandOriginalTerrainCpu(sources, island));
    FaceTownShopsTowardPlaza(layout);
    return layout;
}

template<class Sources, class TerrainIsland>
float TownPathMaskAtLocalOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ)
{
    if (island.kind != IslandKind::Town)
    {
        return 0.0f;
    }

    const IslandTownLayout layout = MakeTownLayoutOriginalTerrainCpu(sources, island);
    const XMFLOAT2 point{localX, localZ};
    const float mainRoadDistance = DistancePointToSegment2D(point, {layout.roadA.x, layout.roadA.z}, {layout.roadB.x, layout.roadB.z});
    const float sideRoadDistance = DistancePointToSegment2D(point, {layout.sideRoadA.x, layout.sideRoadA.z}, {layout.sideRoadB.x, layout.sideRoadB.z});
    const float plazaDx = std::abs(localX - layout.plazaCenter.x) - layout.plazaHalf.x;
    const float plazaDz = std::abs(localZ - layout.plazaCenter.z) - layout.plazaHalf.y;
    const float outsidePlaza = std::max(plazaDx, plazaDz);
    const float roadMask = 1.0f - SmoothStep01((std::min(mainRoadDistance - layout.roadHalfWidth, sideRoadDistance - layout.sideRoadHalfWidth)) / 2.2f);
    const float plazaMask = 1.0f - SmoothStep01(outsidePlaza / 3.2f);
    return Clamp01(std::max(roadMask, plazaMask));
}

template<class Sources, class TerrainIsland>
float TownShopFoundationMaskAtLocalOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ)
{
    if (island.kind != IslandKind::Town)
    {
        return 0.0f;
    }

    const IslandTownLayout layout = MakeTownLayoutOriginalTerrainCpu(sources, island);
    float mask = 0.0f;
    for (const IslandTownShopPlacement& shop : layout.shops)
    {
        const float dx = localX - shop.position.x;
        const float dz = localZ - shop.position.z;
        const float cosine = std::cos(shop.yaw);
        const float sine = std::sin(shop.yaw);
        const float foundationX = dx * cosine - dz * sine;
        const float foundationZ = dx * sine + dz * cosine;
        const float outsideX = std::abs(foundationX) - 2.78f * shop.scale;
        const float outsideZ = std::abs(foundationZ) - 1.58f * shop.scale;
        const float outside = std::max(outsideX, outsideZ);
        const float shopMask = 1.0f - SmoothStep01(std::max(0.0f, outside) / 1.15f);
        mask = std::max(mask, shopMask);
    }
    return Clamp01(mask);
}

template<class Sources, class TerrainIsland>
float IslandHeightAmplitudeOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island)
{
    if (island.kind == IslandKind::Town)
    {
        const float editorHeight = sources.TownEditorHeightScale();
        switch (island.sizeKind)
        {
        case IslandSizeKind::Large:
            return island.radius * 0.056f * editorHeight;
        case IslandSizeKind::Medium:
            return island.radius * 0.044f * editorHeight;
        case IslandSizeKind::Small:
        default:
            return island.radius * 0.034f * editorHeight;
        }
    }

    const float wildHeight = sources.WildEditorHeightScale();
    switch (island.sizeKind)
    {
    case IslandSizeKind::Large:
        return island.radius * (island.boss ? 0.34f : 0.28f) * wildHeight;
    case IslandSizeKind::Medium:
        return island.radius * 0.16f * wildHeight;
    case IslandSizeKind::Small:
    default:
        return island.radius * 0.058f * wildHeight;
    }
}

template<class Sources, class TerrainIsland>
IslandGenerationProfile BuildIslandGenerationProfileOriginalTerrainCpu(const Sources&, const TerrainIsland& island)
{
    IslandGenerationProfile profile;
    const float seedA = static_cast<float>(island.seed & 1023u) / 1023.0f;
    const float seedB = static_cast<float>((island.seed >> 10) & 1023u) / 1023.0f;
    profile.landingAngle = -XM_PIDIV2 + (seedA - 0.5f) * 0.42f;
    profile.heroAngle = profile.landingAngle + XM_PI + (seedB - 0.5f) * 0.34f;

    if (IsShipwreckSliceIslandOriginalTerrainCpu(island))
    {
        profile.archetype = IslandGenerationArchetype::ShipwreckCrescent;
        return profile;
    }
    if (island.kind == IslandKind::Town)
    {
        profile.archetype = IslandGenerationArchetype::TownHarbor;
        return profile;
    }
    if (island.sizeKind == IslandSizeKind::Large)
    {
        profile.archetype = IslandGenerationArchetype::LargeStronghold;
        return profile;
    }
    if (island.kind == IslandKind::Wild && island.sizeKind == IslandSizeKind::Small)
    {
        profile.archetype = IslandGenerationArchetype::SmallCove;
        profile.bayWidth = 0.40f + seedB * 0.12f;
        profile.bayDepth = 0.16f + seedA * 0.07f;
        profile.lobeCount = 3;
        profile.lobes[0] = {{-0.08f, 0.08f}, {0.90f, 0.76f}, (seedA - 0.5f) * 0.24f};
        profile.lobes[1] = {{
            std::cos(profile.heroAngle) * 0.28f,
            std::sin(profile.heroAngle) * 0.28f},
            {0.58f, 0.44f},
            profile.heroAngle + 0.24f};
        profile.lobes[2] = {{
            std::cos(profile.landingAngle + 1.18f) * 0.20f,
            std::sin(profile.landingAngle + 1.18f) * 0.20f},
            {0.43f, 0.34f},
            profile.landingAngle - 0.16f};
    }
    return profile;
}

template<class Sources, class TerrainIsland>
float IslandTerrainOutlineAtAngleOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float angle)
{
    if (IsShipwreckSliceIslandOriginalTerrainCpu(island) || PirateGullhook::IsCove(island))
    {
        const auto angularBell = [angle](float center, float width) -> float
        {
            const float delta = std::atan2(std::sin(angle - center), std::cos(angle - center));
            const float normalized = delta / std::max(width, 0.01f);
            return std::exp(-normalized * normalized);
        };

        // The vertical slice deliberately breaks the legacy circular outline:
        // a broad northern body, an eastern shoulder and a carved southern bay.
        const float northBody = angularBell(XM_PIDIV2, 0.78f) * 0.16f;
        const float eastShoulder = angularBell(0.10f, 0.52f) * 0.12f;
        const float westErosion = angularBell(XM_PI, 0.62f) * 0.07f;
        const float landingBay = angularBell(-XM_PIDIV2, 0.38f) * 0.24f;
        const float brokenCoast = std::sin(angle * 3.0f + 0.70f) * 0.035f + std::sin(angle * 7.0f - 0.35f) * 0.020f;
        return std::clamp(0.94f + northBody + eastShoulder - westErosion - landingBay + brokenCoast, 0.66f, 1.22f);
    }

    const IslandGenerationProfile profile = BuildIslandGenerationProfileOriginalTerrainCpu(sources, island);
    if (profile.archetype == IslandGenerationArchetype::SmallCove)
    {
        float outline = 0.0f;
        for (int i = 0; i < profile.lobeCount; ++i)
        {
            outline = std::max(outline, IslandLobeRayExtent(profile.lobes[static_cast<size_t>(i)], angle));
        }
        const float bayDelta = std::atan2(
            std::sin(angle - profile.landingAngle),
            std::cos(angle - profile.landingAngle));
        const float bayT = bayDelta / std::max(0.01f, profile.bayWidth);
        outline -= std::exp(-bayT * bayT) * profile.bayDepth;
        const float coastNoise =
            std::sin(angle * 4.0f + static_cast<float>(island.seed & 255u) * 0.017f) * 0.025f +
            std::sin(angle * 7.0f + static_cast<float>((island.seed >> 8) & 255u) * 0.023f) * 0.014f;
        return std::clamp(outline + coastNoise, 0.67f, 1.22f);
    }

    return
        1.0f +
        std::sin(angle * 2.0f + static_cast<float>(island.seed & 255u) * 0.013f) * 0.10f +
        std::sin(angle * 5.0f + static_cast<float>((island.seed >> 8) & 255u) * 0.021f) * 0.055f;
}

template<class Sources, class TerrainIsland>
IslandCoastSample SampleIslandCoastAtAngleOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float angle)
{
    if(sources.Omitted(island))return {0,0,0,0};
    if (PirateGullhook::IsCove(island))
    {
        const float coast=PirateGullhook::WaterRadius*IslandTerrainOutlineAtAngleOriginalTerrainCpu(sources,island,angle);
        return {coast*.96f,coast,coast*1.16f,coast*1.32f};
    }
    if (island.stableIslandId)
    {
        const float coast=PirateExploration::Coast(island.explorationLayout,angle);
        return {coast*.96f,coast,coast*1.16f,coast*1.32f};
    }
    if (IsRebuiltGoldenwakeOriginalTerrainCpu(island))
    {
        const float coast=sources.GoldenwakeCoastRadius(angle);
        return {coast,coast,coast+2.f,coast+4.f};
    }
    const float radius = std::max(1.0f, island.radius);
    const float outline = std::max(0.72f, IslandTerrainOutlineAtAngleOriginalTerrainCpu(sources, island, angle));
    IslandCoastSample sample;
    sample.dryRadius = radius * outline * 0.96f;
    sample.waterlineRadius = radius * outline;
    sample.shallowRadius = radius * outline * 1.16f;
    sample.seabedRadius = radius * outline * 1.32f;
    return sample;
}

template<class Sources, class TerrainIsland>
float HomePortMovementTestSlopeLiftOriginalTerrainCpu(const Sources&, const TerrainIsland&, float, float)
{
    return 0.0f;
}

template<class Sources, class TerrainIsland>
float IslandLocalHeightAtOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float localX, float localZ)
{
    if(sources.Omitted(island))return -100.0f;
    if (PirateGullhook::IsCove(island))
    {
        const float coast=PirateGullhook::WaterRadius*IslandTerrainOutlineAtAngleOriginalTerrainCpu(
            sources,island,std::atan2(localZ,localX));
        return PirateGullhook::Height(localX,localZ,coast);
    }
    if(island.stableIslandId)return PirateExploration::Height(island.explorationLayout,{localX,localZ});
    if (IsRebuiltGoldenwakeOriginalTerrainCpu(island)) return sources.GoldenwakeLocalHeightAt(localX,localZ);
    const float radius = std::max(island.radius, 1.0f);
    const float normalizedDistance = std::sqrt(localX * localX + localZ * localZ) / radius;
    const float angle = std::atan2(localZ, localX);
    const float outline = std::max(0.72f, IslandTerrainOutlineAtAngleOriginalTerrainCpu(sources, island, angle));
    const float edgeDistance = normalizedDistance / outline;
    if (edgeDistance > 1.34f)
    {
        return -std::max(1.8f, radius * 0.045f);
    }

    const float beach = SmoothStep01((edgeDistance - 0.52f) / 0.38f);
    const float shoreRamp = 1.0f - SmoothStep01((edgeDistance - 0.82f) / 0.24f);
    const float landMask = 1.0f - SmoothStep01((edgeDistance - 0.94f) / 0.16f);
    const float shorelineSink = SmoothStep01((edgeDistance - 0.86f) / 0.18f);
    const float interior = Clamp01(1.0f - edgeDistance);
    const float ridgeA = std::pow(Clamp01(1.0f - std::abs(localX / radius * 1.65f + std::sin(localZ * 0.045f + island.seed * 0.001f) * 0.32f)), 2.4f);
    const float ridgeB = std::pow(Clamp01(1.0f - std::abs((localX * 0.58f - localZ * 0.82f) / radius * 1.35f)), 3.2f);
    const float rawNoise =
        (Hash01(localX * 0.062f, localZ * 0.062f, static_cast<float>(island.seed & 0xffffu)) - 0.5f) * 0.22f +
        (Hash01(localX * 0.021f, localZ * 0.021f, static_cast<float>((island.seed >> 8) & 0xffffu)) - 0.5f) * 0.36f;
    // A polar mesh has one shared pole at the island centre. Fade stochastic
    // height variation into that pole so it cannot become a spike or dimple
    // surrounded by collision triangles with conflicting slopes.
    const float noise = rawNoise * SmoothStep01(normalizedDistance / 0.16f);
    const float amplitude = IslandHeightAmplitudeOriginalTerrainCpu(sources, island);
    float mountain = std::pow(interior, island.sizeKind == IslandSizeKind::Large ? 0.62f : 1.15f);
    mountain *= 0.55f + ridgeA * 0.55f + ridgeB * 0.38f + noise;
    if (island.sizeKind == IslandSizeKind::Small)
    {
        mountain *= 0.20f;
    }
    else if (island.sizeKind == IslandSizeKind::Medium)
    {
        mountain *= 0.58f;
    }

    const float dryBeachLift = island.sizeKind == IslandSizeKind::Small ? 0.300f : 0.340f;
    const float dryShelfLift = kWorldIslandDryGroundLift * (0.92f + (1.0f - beach) * 0.52f);
    const float innerLift = (1.0f - beach) * (0.075f + radius * 0.0012f);
    const float beachShelf = 0.135f + shoreRamp * (dryBeachLift + dryShelfLift + innerLift - 0.135f);
    const float sandShelf = beachShelf + beach * 0.028f - shorelineSink * 0.010f;
    const float minimumDryHeight = 0.090f + shoreRamp * 0.225f;
    float height = std::max(minimumDryHeight, (sandShelf + mountain * amplitude) * landMask - shorelineSink * 0.004f);
    if (island.kind == IslandKind::Town)
    {
        const float flattenMask = std::max(
            TownPathMaskAtLocalOriginalTerrainCpu(sources, island, localX, localZ),
            TownShopFoundationMaskAtLocalOriginalTerrainCpu(sources, island, localX, localZ));
        if (flattenMask > 0.001f)
        {
            const float plazaHeight = 0.350f + kWorldIslandDryGroundLift * 0.72f + std::max(0.0f, 1.0f - beach) * island.radius * 0.0032f;
            height = height * (1.0f - flattenMask) + plazaHeight * flattenMask;
        }
    }
    else if (IsShipwreckSliceIslandOriginalTerrainCpu(island))
    {
        // This island is intentionally a broad, walkable grass slope.  The old
        // authored ridge amplified the generic ridges/noise into a sharp pile
        // of triangles around the wreck and made the collision surface fragile.
        const float hillX = (localX + radius * 0.06f) / (radius * 0.58f);
        const float hillZ = (localZ - radius * 0.08f) / (radius * 0.62f);
        const float broadHill = std::exp(-(hillX * hillX + hillZ * hillZ) * 1.35f) * radius * 0.032f;
        const float shoulderX = (localX - radius * 0.30f) / (radius * 0.42f);
        const float shoulderZ = (localZ + radius * 0.18f) / (radius * 0.46f);
        const float softShoulder = std::exp(-(shoulderX * shoulderX + shoulderZ * shoulderZ) * 1.65f) * radius * 0.010f;
        height = std::max(minimumDryHeight, sandShelf + (broadHill + softShoulder) * landMask);
    }
    height += HomePortMovementTestSlopeLiftOriginalTerrainCpu(sources, island, localX, localZ) * landMask;

    // The former outer ring dropped vertically from dry sand to the mesh
    // foundation, which made every island read as a cliff.  Shape a continuous
    // intertidal shelf and submerged beach instead.  The walk boundary remains
    // separate, so underwater terrain does not become standable land.
    const float beachBlend = SmoothStep01((edgeDistance - 0.82f) / 0.18f);
    const float waterlineHeight = 0.015f;
    height = height * (1.0f - beachBlend) + waterlineHeight * beachBlend;
    if (edgeDistance > 1.0f)
    {
        const float shallowT = SmoothStep01((edgeDistance - 1.0f) / 0.16f);
        const float seabedT = SmoothStep01((edgeDistance - 1.16f) / 0.16f);
        const float shallowDepth = -0.10f - shallowT * (0.42f + radius * 0.006f);
        const float seabedDepth = -std::max(1.8f, radius * 0.045f);
        height = shallowDepth * (1.0f - seabedT) + seabedDepth * seabedT;
    }
    return height;
}

template<class Sources, class TerrainIsland>
float IslandWorldHeightAtOriginalTerrainCpu(const Sources& sources, const TerrainIsland& island, float worldX, float worldZ)
{
    return IslandLocalHeightAtOriginalTerrainCpu(sources, island, worldX - island.position.x, worldZ - island.position.z);
}

inline float WorldIslandWetQueryReach(float radius) { return radius * 1.62f; }

template<class Sources>
inline float WorldIslandWetAtOriginalTerrainCpu(const Sources& sources, XMFLOAT2 p)
{
    if (sources.Scene() != SceneKind::WorldMap) return 1.0f;
    float wet = 1.0f;
    for (const auto& island : sources.Rows())
    {
        if(sources.Omitted(island))continue;
        const float dx = p.x - island.position.x, dz = p.y - island.position.z;
        // IslandCoastOutline is bounded by 1.22 (legacy: 1.155); seabed
        // radius is outline * 1.32. Beyond 1.62 radii this is strictly dry-work.
        const float maximumReach = WorldIslandWetQueryReach(island.radius);
        if (dx * dx + dz * dz > maximumReach * maximumReach) continue;
        const IslandCoastSample coast = SampleIslandCoastAtAngleOriginalTerrainCpu(sources, island, std::atan2(dz, dx));
        if (dx * dx + dz * dz > coast.seabedRadius * coast.seabedRadius) continue;
        wet = std::min(wet, SmoothStep01((-IslandWorldHeightAtOriginalTerrainCpu(sources, island, p.x, p.y) - 0.04f) / 0.7f));
    }
    return wet;
}
