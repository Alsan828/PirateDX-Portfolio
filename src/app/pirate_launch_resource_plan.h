#pragma once

#include <array>
#include <cstdint>

enum class DeferredLaunchKind
{
    None,
    NewGame,
    ActionTest,
    NavalTest,
    TownTest,
    ColossusTest,
    ColossusEncounter,
};

namespace PirateLaunch
{
enum class ResourceCategory
{
    SharedArt,
    ShipScene,
    WorldScene,
    None,
};

enum class SharedArtBatch
{
    None,
    WorldAndCombat,
    CharactersAndEffects,
    ShipArt,
    WeatherAndInterface,
};

// These are the live GameState inputs read by the existing builders. The plan
// does not yet own CPU mesh data or make any of these builders backend free.
enum ResourceInput : std::uint32_t
{
    NoGameInput = 0,
    CaptainAppearance = 1u << 0,
    CrewAppearances = 1u << 1,
    ShipState = 1u << 2,
    GeneratedWorld = 1u << 3,
    ShipPosition = 1u << 4,
};

enum class BackendDependency
{
    None,
    GraphicsResources,
};

struct ResourceStage
{
    ResourceCategory category = ResourceCategory::None;
    SharedArtBatch sharedBatch = SharedArtBatch::None;
    std::uint32_t gameInputs = NoGameInput;
    BackendDependency backend = BackendDependency::None;
    float loadingProgress = 0.0f;
    const wchar_t* loadingText = L"";
};

struct ResourcePlan
{
    DeferredLaunchKind kind = DeferredLaunchKind::None;
    std::uint32_t worldSeed = 0u;
    std::array<ResourceStage, 6> stages{};
};

inline ResourcePlan MakeResourcePlan(DeferredLaunchKind kind, std::uint32_t worldSeed)
{
    ResourcePlan plan{};
    plan.kind = kind;
    plan.worldSeed = worldSeed;
    plan.stages = {{
        {ResourceCategory::SharedArt, SharedArtBatch::WorldAndCombat,
            ShipState, BackendDependency::GraphicsResources,
            0.10f, L"Loading world and combat art..."},
        {ResourceCategory::SharedArt, SharedArtBatch::CharactersAndEffects,
            CaptainAppearance | ShipState, BackendDependency::GraphicsResources,
            0.30f, L"Loading characters and effects..."},
        {ResourceCategory::SharedArt, SharedArtBatch::ShipArt,
            CrewAppearances | ShipState, BackendDependency::GraphicsResources,
            0.48f, L"Loading ship art..."},
        {ResourceCategory::SharedArt, SharedArtBatch::WeatherAndInterface,
            ShipState, BackendDependency::GraphicsResources,
            0.64f, L"Loading weather and interface art..."},
        {ResourceCategory::ShipScene, SharedArtBatch::None,
            ShipState, BackendDependency::GraphicsResources,
            0.74f, L"Preparing the ship..."},
        kind == DeferredLaunchKind::ActionTest
            ? ResourceStage{ResourceCategory::None, SharedArtBatch::None,
                NoGameInput, BackendDependency::None,
                0.90f, L"Preparing the action arena..."}
            : ResourceStage{ResourceCategory::WorldScene, SharedArtBatch::None,
                GeneratedWorld | ShipPosition, BackendDependency::GraphicsResources,
                0.82f, L"Preparing the world..."},
    }};
    return plan;
}
} // namespace PirateLaunch
